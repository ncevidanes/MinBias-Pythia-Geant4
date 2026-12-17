#!/usr/bin/env python3
"""Testa scripts/cells_bcs.C, a soma por BC e o mapa de células (lacuna 4).

Gera arquivos ROOT pequenos com events, hits e metadata e um mapa de
células pequeno, roda o macro e compara cada linha da árvore cells com a
soma calculada em Python: energia somada nos subeventos, média de tempo
ponderada pela energia, mínimo do primeiro tempo e número de hits. Confere
a árvore cell_map, as contagens de cells_metadata e as recusas.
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
MACRO = PROJECT_DIR / "scripts" / "cells_bcs.C"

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

void dump_cells(const char* path) {
  TFile file(path, "READ");
  auto* tree = file.Get<TTree>("cells");
  int bcid = 0, subdetector = 0, sampling = 0, side = 0, eta = 0, phi = 0;
  int hits = 0;
  ULong64_t cell = 0;
  double edep = 0, tmean = 0, tfirst = 0;
  tree->SetBranchAddress("bcid", &bcid);
  tree->SetBranchAddress("cell_id", &cell);
  tree->SetBranchAddress("subdetector", &subdetector);
  tree->SetBranchAddress("sampling", &sampling);
  tree->SetBranchAddress("side", &side);
  tree->SetBranchAddress("eta_index", &eta);
  tree->SetBranchAddress("phi_index", &phi);
  tree->SetBranchAddress("edep_mev", &edep);
  tree->SetBranchAddress("time_mean_ns", &tmean);
  tree->SetBranchAddress("time_first_ns", &tfirst);
  tree->SetBranchAddress("n_hits", &hits);
  for (Long64_t i = 0; i < tree->GetEntries(); ++i) {
    tree->GetEntry(i);
    std::printf("ROW %d %llu %d %d %d %d %d %.17g %.17g %.17g %d\n", bcid,
                static_cast<unsigned long long>(cell), subdetector, sampling,
                side, eta, phi, edep, tmean, tfirst, hits);
  }
  auto* map = file.Get<TTree>("cell_map");
  ULong64_t id = 0;
  Bool_t instrumented = false;
  double etac = 0;
  map->SetBranchAddress("cell_id", &id);
  map->SetBranchAddress("instrumented", &instrumented);
  map->SetBranchAddress("eta_center", &etac);
  for (Long64_t i = 0; i < map->GetEntries(); ++i) {
    map->GetEntry(i);
    std::printf("MAP %llu %d %.17g\n", static_cast<unsigned long long>(id),
                instrumented ? 1 : 0, etac);
  }
  auto* meta = file.Get<TTree>("cells_metadata");
  long long bcs = 0, withDeposit = 0, read = 0, outside = 0, cells = 0;
  long long instrumentedCells = 0;
  std::string* commit = nullptr;
  meta->SetBranchAddress("bcs", &bcs);
  meta->SetBranchAddress("bcs_with_deposit", &withDeposit);
  meta->SetBranchAddress("hits_read", &read);
  meta->SetBranchAddress("hits_in_uninstrumented_cells", &outside);
  meta->SetBranchAddress("map_cells", &cells);
  meta->SetBranchAddress("map_instrumented_cells", &instrumentedCells);
  meta->SetBranchAddress("input_git_commit", &commit);
  meta->GetEntry(0);
  std::printf("META bcs=%lld with_deposit=%lld hits=%lld outside=%lld "
              "cells=%lld instrumented=%lld commit=%s\n", bcs, withDeposit,
              read, outside, cells, instrumentedCells, commit->c_str());
}
"""

HEADER = ("cell_id,subdetector,sampling,side,eta_index,phi_index,eta_min,"
          "eta_max,phi_min,phi_max,eta_center,phi_center,instrumented")


def map_cell(cell: int) -> dict:
    """Índices derivados do número da célula; a célula 400 não é instrumentada."""
    side = 1 if cell % 3 else -1
    eta_c = side * cell / 1000.0
    return {
        "subdetector": cell % 2, "sampling": cell % 10, "side": side,
        "eta": cell // 10, "phi": cell % 7, "eta_min": eta_c - 0.0005,
        "eta_max": eta_c + 0.0005, "phi_min": -0.5, "phi_max": 0.5,
        "eta_c": eta_c, "phi_c": 0.0, "instrumented": 0 if cell == 400 else 1,
    }


MAP_CELLS = (101, 230, 231, 400, 512)


def map_text(cells=MAP_CELLS, header: str = HEADER) -> str:
    lines = [header]
    for cell in cells:
        m = map_cell(cell)
        lines.append(",".join(str(v) for v in (
            cell, m["subdetector"], m["sampling"], m["side"], m["eta"],
            m["phi"], repr(m["eta_min"]), repr(m["eta_max"]),
            repr(m["phi_min"]), repr(m["phi_max"]), repr(m["eta_c"]),
            repr(m["phi_c"]), m["instrumented"])))
    return "\n".join(lines) + "\n"


def hit(bcid: int, cell: int, edep: float, tmean: float, tfirst: float,
        cell_value: float | None = None, eta: int | None = None) -> tuple:
    m = map_cell(cell)
    return (bcid, float(cell) if cell_value is None else cell_value,
            m["subdetector"], m["sampling"], m["side"],
            m["eta"] if eta is None else eta, m["phi"], m["eta_c"], 0.0, edep,
            tmean, tfirst)


def make_hits(first: int, last: int) -> list[tuple]:
    """Dois subeventos na célula 101; o BC 3 não tem hits; o BC 5 tem um hit
    numa célula não instrumentada."""
    rows = []
    for bcid in range(first, last + 1):
        if bcid == 3:
            continue
        rows.append(hit(bcid, 101, 1.0 + bcid, 3.0, 2.0))
        rows.append(hit(bcid, 101, 2.0, 5.5, 1.5 + bcid))
        rows.append(hit(bcid, 230 + bcid % 2, 10.0 * (bcid + 1), 7.25, 6.0))
        if bcid == 5:
            rows.append(hit(bcid, 400, 0.5, 9.0, 8.5))
    return rows


def expected_rows(rows: list[tuple]) -> list[tuple]:
    sums: dict[tuple[int, int], list] = {}
    for row in rows:
        key = (row[0], int(row[1]))
        entry = sums.setdefault(key, [0.0, 0.0, math.inf, 0])
        entry[0] += row[9]
        entry[1] += row[9] * row[10]
        entry[2] = min(entry[2], row[11])
        entry[3] += 1
    result = []
    for (bcid, cell), (edep, energy_time, tfirst, hits) in sorted(sums.items()):
        m = map_cell(cell)
        result.append((bcid, cell, m["subdetector"], m["sampling"], m["side"],
                       m["eta"], m["phi"], edep, energy_time / edep, tfirst,
                       hits))
    return result


def parse_rows(output: str) -> list[tuple]:
    rows = []
    for line in output.splitlines():
        if line.startswith("ROW "):
            v = line.split()[1:]
            rows.append(tuple(int(x) for x in v[:7])
                        + tuple(float(x) for x in v[7:10]) + (int(v[10]),))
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
        dumper = workdir / "dump_cells.C"
        dumper.write_text(DUMP_MACRO, encoding="utf-8")
        good_map = workdir / "map.csv"
        good_map.write_text(map_text(), encoding="utf-8")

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
        low = fixture("low", 0, 3, "aaaa", [r for r in hits if r[0] <= 3])
        high_rows = [r for r in hits if r[0] >= 4]
        high = fixture("high", 4, 6, "aaaa", high_rows)
        interleaved = fixture("interleaved", 4, 6, "aaaa",
                              high_rows[::2] + high_rows[1::2])
        other = fixture("other", 4, 6, "bbbb", high_rows)
        gap = fixture("gap", 5, 6, "aaaa", [r for r in hits if r[0] >= 5])
        unknown = fixture("unknown", 4, 6, "aaaa",
                          high_rows + [hit(6, 777, 1.0, 1.0, 1.0)])
        mismatch = fixture("mismatch", 4, 6, "aaaa",
                           high_rows + [hit(6, 512, 1.0, 1.0, 1.0, eta=3)])
        fraction = fixture("fraction", 4, 6, "aaaa",
                           high_rows + [hit(6, 512, 1.0, 1.0, 1.0,
                                            cell_value=512.5)])

        def cells(name: str, inputs: list[Path],
                  mapping: Path = good_map) -> tuple[str, Path]:
            listing = workdir / f"{name}.list"
            listing.write_text("".join(f"{p}\n" for p in inputs),
                               encoding="utf-8")
            out = workdir / f"{name}.root"
            output = run_root(
                args.root, f'{MACRO}("{listing}","{mapping}","{out}","test")',
                workdir)
            return output, out

        expected = expected_rows(hits)
        meta = ("META bcs=7 with_deposit=6 hits=19 outside=1 cells=5 "
                "instrumented=4 commit=aaaa")
        for index, (label, inputs) in enumerate((
                ("dois blocos fora de ordem", [high, low]),
                ("hits intercalados entre BCs", [low, interleaved]))):
            output, out = cells(f"valid{index}", inputs)
            dump = run_root(args.root, f'{dumper}("{out}")', workdir)
            map_lines = [line for line in dump.splitlines()
                         if line.startswith("MAP ")]
            ok = ("CELLS_RESULT=PASS" in output
                  and same_rows(parse_rows(dump), expected)
                  and meta in dump and len(map_lines) == len(MAP_CELLS)
                  and "MAP 400 0 " in dump and "MAP 101 1 " in dump)
            report(label, ok, output + dump)

        def bad_map(name: str, text: str) -> Path:
            path = workdir / f"{name}.csv"
            path.write_text(text, encoding="utf-8")
            return path

        invalid = [
            ("cell_id ausente do mapa", [low, unknown], good_map,
             "ausente do mapa"),
            ("índices diferentes do mapa", [low, mismatch], good_map,
             "diferem do mapa"),
            ("cell_id não inteiro", [low, fraction], good_map,
             "não inteiro"),
            ("commits diferentes", [low, other], good_map, "git_commit difere"),
            ("BCIDs não contíguos", [low, gap], good_map, "não são contíguos"),
            ("BCID repetido", [low, low], good_map, "BCID repetido"),
            ("arquivo inexistente", [workdir / "missing.root"], good_map,
             "não pôde ser aberto"),
            ("cabeçalho do mapa errado", [low, high],
             bad_map("header", map_text(header="cell_id")),
             "cabeçalho do mapa"),
            ("cell_id repetido no mapa", [low, high],
             bad_map("repeated", map_text(MAP_CELLS + (101,))),
             "repetido no mapa"),
            ("mapa vazio", [low, high], bad_map("empty", HEADER + "\n"),
             "mapa vazio"),
            ("mapa inexistente", [low, high], workdir / "missing.csv",
             "não pôde ser lido"),
        ]
        for index, (label, inputs, mapping, text) in enumerate(invalid):
            output, out = cells(f"invalid{index}", inputs, mapping)
            partial = Path(str(out) + ".partial")
            report(label, "CELLS_RESULT=FAIL" in output and text in output
                   and not out.exists() and not partial.exists(), output)

        output, out = cells("valid0", [low, high])
        report("saída já existente é recusada",
               "CELLS_RESULT=FAIL" in output and "já existe" in output,
               output)

    if failures:
        print(f"{len(failures)} caso(s) falharam", file=sys.stderr)
        return 1
    print("CELLS_TEST=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
