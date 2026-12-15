#!/usr/bin/env python3
"""Testa scripts/overlay_bcs.C, o overlay offline de BCs vizinhos.

Gera arquivos ROOT pequenos com events, hits e metadata a partir de hits
definidos aqui, roda o macro e compara cada linha da árvore overlay com o
resultado calculado em Python: soma por célula dos subeventos, média de
tempo ponderada pela energia, mínimo do primeiro tempo e deslocamento de
offset * espaçamento. Também confere as recusas.
"""

from __future__ import annotations

import argparse
import math
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
MACRO = PROJECT_DIR / "scripts" / "overlay_bcs.C"

WRITER_MACRO = r"""
#include <TFile.h>
#include <TTree.h>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

void write_fixture(const char* path, int first, int last, const char* commit,
                   const char* rowsFile) {
  TFile file(path, "RECREATE");
  TTree events("events", "events");
  int bcid = 0;
  events.Branch("bcid", &bcid, "bcid/I");
  for (bcid = first; bcid <= last; ++bcid) {
    events.Fill();
  }

  TTree hits("hits", "hits");
  int hb = 0, subdetector = 0, sampling = 0, side = 0, eta = 0, phi = 0;
  double cell = 0, etac = 0, phic = 0, edep = 0, tmean = 0, tfirst = 0;
  hits.Branch("bcid", &hb, "bcid/I");
  hits.Branch("cell_id", &cell, "cell_id/D");
  hits.Branch("subdetector", &subdetector, "subdetector/I");
  hits.Branch("sampling", &sampling, "sampling/I");
  hits.Branch("side", &side, "side/I");
  hits.Branch("eta_index", &eta, "eta_index/I");
  hits.Branch("phi_index", &phi, "phi_index/I");
  hits.Branch("eta_center", &etac, "eta_center/D");
  hits.Branch("phi_center", &phic, "phi_center/D");
  hits.Branch("edep_mev", &edep, "edep_mev/D");
  hits.Branch("time_mean_ns", &tmean, "time_mean_ns/D");
  hits.Branch("time_first_ns", &tfirst, "time_first_ns/D");
  std::ifstream rows(rowsFile);
  std::string line;
  while (std::getline(rows, line)) {
    std::istringstream in(line);
    if (in >> hb >> cell >> subdetector >> sampling >> side >> eta >> phi
           >> etac >> phic >> edep >> tmean >> tfirst) {
      hits.Fill();
    }
  }

  TTree metadata("metadata", "metadata");
  char commitText[64];
  std::strncpy(commitText, commit, sizeof(commitText) - 1);
  commitText[sizeof(commitText) - 1] = '\0';
  metadata.Branch("git_commit", commitText, "git_commit/C");
  metadata.Fill();
  file.Write();
  file.Close();
}
"""

DUMP_MACRO = r"""
#include <TFile.h>
#include <TTree.h>
#include <cstdio>
#include <string>

void dump_overlay(const char* path) {
  TFile file(path, "READ");
  auto* tree = file.Get<TTree>("overlay");
  int target = 0, offset = 0, source = 0, subdetector = 0, sampling = 0;
  int side = 0, eta = 0, phi = 0;
  double cell = 0, etac = 0, phic = 0, edep = 0, tmean = 0, tfirst = 0;
  tree->SetBranchAddress("target_bcid", &target);
  tree->SetBranchAddress("offset", &offset);
  tree->SetBranchAddress("source_bcid", &source);
  tree->SetBranchAddress("cell_id", &cell);
  tree->SetBranchAddress("subdetector", &subdetector);
  tree->SetBranchAddress("sampling", &sampling);
  tree->SetBranchAddress("side", &side);
  tree->SetBranchAddress("eta_index", &eta);
  tree->SetBranchAddress("phi_index", &phi);
  tree->SetBranchAddress("eta_center", &etac);
  tree->SetBranchAddress("phi_center", &phic);
  tree->SetBranchAddress("edep_mev", &edep);
  tree->SetBranchAddress("time_mean_ns", &tmean);
  tree->SetBranchAddress("time_first_ns", &tfirst);
  for (Long64_t i = 0; i < tree->GetEntries(); ++i) {
    tree->GetEntry(i);
    std::printf("ROW %d %d %d %.17g %d %d %d %d %d %.17g %.17g %.17g %.17g %.17g\n",
                target, offset, source, cell, subdetector, sampling, side, eta,
                phi, etac, phic, edep, tmean, tfirst);
  }
  auto* meta = file.Get<TTree>("overlay_metadata");
  long long targets = 0, omitted = 0;
  std::string* commit = nullptr;
  meta->SetBranchAddress("targets", &targets);
  meta->SetBranchAddress("omitted_targets", &omitted);
  meta->SetBranchAddress("input_git_commit", &commit);
  meta->GetEntry(0);
  std::printf("META targets=%lld omitted=%lld commit=%s\n", targets, omitted,
              commit->c_str());
}
"""


def cell_row(bcid: int, cell: int, edep: float, tmean: float,
             tfirst: float) -> tuple:
    # cell_id, subdetector, sampling, side, eta_index, phi_index e centros
    # derivados do número da célula, para que a cópia possa ser conferida.
    return (bcid, float(cell), cell % 2, cell % 10, 1 if cell % 3 else -1,
            cell // 10, cell % 7, cell / 1000.0, -cell / 2000.0, edep, tmean,
            tfirst)


def make_hits(first: int, last: int) -> list[tuple]:
    """Dois subeventos por célula; o BC 3 não tem hits."""
    rows = []
    for bcid in range(first, last + 1):
        if bcid == 3:
            continue
        rows.append(cell_row(bcid, 101, 1.0 + bcid, 3.0, 2.0))
        rows.append(cell_row(bcid, 101, 2.0, 5.5, 1.5 + bcid))
        rows.append(cell_row(bcid, 230 + bcid % 2, 10.0 * (bcid + 1), 7.25,
                             6.0))
    return rows


def expected_rows(rows: list[tuple], first: int, last: int, before: int,
                  after: int, spacing: float) -> list[tuple]:
    cells: dict[int, dict[float, list]] = defaultdict(dict)
    for row in rows:
        bcid, cell = row[0], row[1]
        entry = cells[bcid].get(cell)
        if entry is None:
            cells[bcid][cell] = [list(row[2:9]), row[9], row[9] * row[10],
                                 row[11]]
        else:
            entry[1] += row[9]
            entry[2] += row[9] * row[10]
            entry[3] = min(entry[3], row[11])
    result = []
    for target in range(first + before, last - after + 1):
        for source in range(target - before, target + after + 1):
            offset = source - target
            for cell in sorted(cells[source]):
                fields, edep, energy_time, tfirst = cells[source][cell]
                result.append((target, offset, source, cell, *fields, edep,
                               energy_time / edep + offset * spacing,
                               tfirst + offset * spacing))
    return result


def parse_rows(output: str) -> list[tuple]:
    rows = []
    for line in output.splitlines():
        if line.startswith("ROW "):
            values = line.split()[1:]
            rows.append(tuple(int(v) for v in values[:3])
                        + (float(values[3]),)
                        + tuple(int(v) for v in values[4:9])
                        + tuple(float(v) for v in values[9:]))
    return rows


def same_rows(actual: list[tuple], expected: list[tuple]) -> bool:
    if len(actual) != len(expected):
        return False
    for a, e in zip(actual, expected):
        for x, y in zip(a, e):
            if isinstance(y, float):
                if not math.isclose(x, y, rel_tol=1e-12, abs_tol=1e-12):
                    return False
            elif x != y:
                return False
    return True


def run_root(root: str, expression: str, workdir: Path) -> str:
    result = subprocess.run(
        [root, "-l", "-b", "-q", expression], cwd=workdir,
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        check=False)
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default="root")
    args = parser.parse_args()

    failures: list[str] = []

    def report(label: str, ok: bool, output: str) -> None:
        if ok:
            print(f"PASS: {label}")
        else:
            failures.append(label)
            print(f"FAIL: {label}\n--- saída ---\n{output}", file=sys.stderr)

    with tempfile.TemporaryDirectory() as temporary:
        workdir = Path(temporary)
        writer = workdir / "write_fixture.C"
        writer.write_text(WRITER_MACRO, encoding="utf-8")
        dumper = workdir / "dump_overlay.C"
        dumper.write_text(DUMP_MACRO, encoding="utf-8")

        def fixture(name: str, first: int, last: int, commit: str,
                    rows: list[tuple]) -> Path:
            rows_file = workdir / f"{name}.txt"
            rows_file.write_text(
                "".join(" ".join(repr(v) for v in row) + "\n" for row in rows),
                encoding="utf-8")
            path = workdir / f"{name}.root"
            output = run_root(
                args.root,
                f'{writer}("{path}",{first},{last},"{commit}","{rows_file}")',
                workdir)
            if not path.is_file():
                raise RuntimeError(f"fixture {name} não foi criado:\n{output}")
            return path

        hits = make_hits(0, 6)
        low = fixture("low", 0, 3, "aaaa",
                      [r for r in hits if r[0] <= 3])
        high = fixture("high", 4, 6, "aaaa",
                       [r for r in hits if r[0] >= 4])
        # Hits do mesmo bloco intercalados entre BCs, como pode ocorrer com
        # threads > 1: cada BC vira vários trechos de entradas.
        high_rows = [r for r in hits if r[0] >= 4]
        interleaved = fixture("interleaved", 4, 6, "aaaa",
                              high_rows[::2] + high_rows[1::2])
        other = fixture("other", 4, 6, "bbbb", high_rows)
        gap = fixture("gap", 5, 6, "aaaa", [r for r in hits if r[0] >= 5])

        def overlay(name: str, inputs: list[Path], before: str, after: str,
                    spacing: str) -> tuple[str, Path]:
            listing = workdir / f"{name}.list"
            listing.write_text("".join(f"{p}\n" for p in inputs),
                               encoding="utf-8")
            out = workdir / f"{name}.root"
            output = run_root(
                args.root,
                f'{MACRO}("{listing}","{out}","{before}","{after}",'
                f'"{spacing}","test")', workdir)
            return output, out

        valid = [
            ("dois blocos, 1 antes e 2 depois", [high, low], 1, 2, 25.0),
            ("hits intercalados entre BCs", [low, interleaved], 1, 2, 25.0),
            ("janela nula reproduz a soma por célula", [low, high], 0, 0, 25.0),
            ("espaçamento de 12,5 ns", [low, high], 2, 1, 12.5),
        ]
        for index, (label, inputs, before, after, spacing) in enumerate(valid):
            output, out = overlay(f"valid{index}", inputs, str(before),
                                  str(after), f"{spacing:g}")
            dump = run_root(args.root, f'{dumper}("{out}")', workdir)
            expected = expected_rows(hits, 0, 6, before, after, spacing)
            targets = 7 - before - after
            ok = ("OVERLAY_RESULT=PASS" in output
                  and same_rows(parse_rows(dump), expected)
                  and f"META targets={targets} omitted={7 - targets} "
                      "commit=aaaa" in dump)
            report(label, ok, output + dump)

        invalid = [
            ("janela maior que a produção", [low, high], "4", "3", "25",
             "a janela é maior que a produção"),
            ("commits diferentes", [low, other], "1", "1", "25",
             "git_commit difere"),
            ("BCIDs não contíguos", [low, gap], "1", "1", "25",
             "não são contíguos"),
            ("BCID repetido", [low, low], "1", "1", "25", "BCID repetido"),
            ("antes negativo", [low], "-1", "1", "25",
             "inteiros não negativos"),
            ("espaçamento zero", [low], "1", "1", "0",
             "número positivo"),
            ("arquivo inexistente", [workdir / "missing.root"], "1", "1",
             "25", "não pôde ser aberto"),
        ]
        for index, (label, inputs, before, after, spacing, text) in enumerate(
                invalid):
            output, out = overlay(f"invalid{index}", inputs, before, after,
                                  spacing)
            report(label, "OVERLAY_RESULT=FAIL" in output and text in output
                   and not out.exists(), output)

        output, out = overlay("valid0", [low, high], "1", "1", "25")
        report("saída já existente é recusada",
               "OVERLAY_RESULT=FAIL" in output
               and "não pôde ser criada" in output, output)

    if failures:
        print(f"{len(failures)} caso(s) falharam", file=sys.stderr)
        return 1
    print("OVERLAY_TEST=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
