#!/usr/bin/env python3
"""Testa scripts/apply_calibration.C, que aplica as constantes de calibração.

Gera arquivos ROOT pequenos com a árvore hits (como a produção) ou overlay
(como minbias overlay) e a árvore de metadados correspondente, aplica uma
tabela de constantes e confere linha a linha que as colunas originais foram
copiadas e que edep_calibrated_mev é edep_mev vezes a constante do
subdetector. Também confere as recusas de tabela e de entrada.
"""

from __future__ import annotations

import argparse
import math
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
MACRO = PROJECT_DIR / "scripts" / "apply_calibration.C"

WRITER_MACRO = r"""
#include <TFile.h>
#include <TTree.h>

// tree: "hits", "overlay", "both" ou "none"; badDetector acrescenta uma
// linha com subdetector 2; calibrated acrescenta edep_calibrated_mev.
void write_fixture(const char* path, const char* tree, int badDetector,
                   int calibrated, int withMetadata) {
  TFile file(path, "RECREATE");
  const std::string kind = tree;
  auto fill = [&](const char* name, const char* metaName) {
    TTree* t = new TTree(name, name);
    int bcid = 0, subdetector = 0;
    double cell = 0, edep = 0, extra = 0;
    t->Branch("bcid", &bcid, "bcid/I");
    t->Branch("cell_id", &cell, "cell_id/D");
    t->Branch("subdetector", &subdetector, "subdetector/I");
    t->Branch("edep_mev", &edep, "edep_mev/D");
    if (calibrated) t->Branch("edep_calibrated_mev", &extra, "edep_calibrated_mev/D");
    for (int i = 0; i < 9; ++i) {
      bcid = i / 3;
      cell = 1000.0 + i;
      subdetector = i % 2;
      edep = 0.5 + 1.25 * i;
      t->Fill();
    }
    if (badDetector) {
      subdetector = 2;
      t->Fill();
    }
    t->Write();
    if (withMetadata) {
      TTree* m = new TTree(metaName, metaName);
      int marker = 42;
      m->Branch("marker", &marker, "marker/I");
      m->Fill();
      m->Write();
    }
  };
  if (kind == "hits" || kind == "both") fill("hits", "metadata");
  if (kind == "overlay" || kind == "both") fill("overlay", "overlay_metadata");
  if (kind == "none") {
    TTree t("events", "events");
    int x = 0;
    t.Branch("x", &x, "x/I");
    t.Fill();
    t.Write();
  }
  file.Close();
}
"""

DUMP_MACRO = r"""
#include <TFile.h>
#include <TTree.h>
#include <cstdio>
#include <string>

void dump(const char* path, const char* name, const char* metaName) {
  TFile file(path, "READ");
  auto* t = file.Get<TTree>(name);
  int bcid = 0, subdetector = 0;
  double cell = 0, edep = 0, calibrated = 0;
  t->SetBranchAddress("bcid", &bcid);
  t->SetBranchAddress("cell_id", &cell);
  t->SetBranchAddress("subdetector", &subdetector);
  t->SetBranchAddress("edep_mev", &edep);
  t->SetBranchAddress("edep_calibrated_mev", &calibrated);
  for (Long64_t i = 0; i < t->GetEntries(); ++i) {
    t->GetEntry(i);
    std::printf("ROW %d %.17g %d %.17g %.17g\n", bcid, cell, subdetector, edep,
                calibrated);
  }
  auto* m = file.Get<TTree>(metaName);
  int marker = 0;
  m->SetBranchAddress("marker", &marker);
  m->GetEntry(0);
  std::printf("MARKER %d\n", marker);
  auto* c = file.Get<TTree>("calibration_metadata");
  double lar = 0, tile = 0;
  std::string* tree = nullptr;
  std::string* hash = nullptr;
  std::string* larScale = nullptr;
  std::string* tileScale = nullptr;
  c->SetBranchAddress("lar_constant", &lar);
  c->SetBranchAddress("tile_constant", &tile);
  c->SetBranchAddress("calibrated_tree", &tree);
  c->SetBranchAddress("table_sha256", &hash);
  c->SetBranchAddress("lar_scale", &larScale);
  c->SetBranchAddress("tile_scale", &tileScale);
  c->GetEntry(0);
  std::printf("CAL tree=%s lar=%.17g %s tile=%.17g %s hash=%s\n", tree->c_str(),
              lar, larScale->c_str(), tile, tileScale->c_str(), hash->c_str());
}
"""

VALID_TABLE = ("# constantes de teste\n"
               "subdetector,scale,constant,stat_uncertainty\n"
               "0,em,4.25,0.01\n"
               "1,hadronic,9.5,0.2\n")

BAD_TABLES = {
    "cabeçalho errado": ("subdetector,constant\n0,4\n1,9\n",
                         "cabeçalho da tabela inesperado"),
    "sem Tile": ("subdetector,scale,constant,stat_uncertainty\n0,em,4,0\n",
                 "subdetectores 0 e 1"),
    "subdetector repetido": ("subdetector,scale,constant,stat_uncertainty\n"
                             "0,em,4,0\n0,em,5,0\n1,hadronic,9,0\n",
                             "subdetector repetido"),
    "constante negativa": ("subdetector,scale,constant,stat_uncertainty\n"
                           "0,em,-4,0\n1,hadronic,9,0\n",
                           "constante inválida"),
    "constante zero": ("subdetector,scale,constant,stat_uncertainty\n"
                       "0,em,0,0\n1,hadronic,9,0\n", "constante inválida"),
    "número inválido": ("subdetector,scale,constant,stat_uncertainty\n"
                        "0,em,4x,0\n1,hadronic,9,0\n", "número inválido"),
    "coluna a mais": ("subdetector,scale,constant,stat_uncertainty\n"
                      "0,em,4,0,7\n1,hadronic,9,0\n", "malformada"),
    "subdetector desconhecido": ("subdetector,scale,constant,stat_uncertainty\n"
                                 "0,em,4,0\n1,hadronic,9,0\n2,x,1,0\n",
                                 "subdetector desconhecido"),
}


def run_root(root: str, expression: str, workdir: Path) -> str:
    result = subprocess.run(
        [root, "-l", "-b", "-q", expression], cwd=workdir,
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        check=False)
    return result.stdout


def expected_rows() -> list[tuple]:
    constants = {0: 4.25, 1: 9.5}
    rows = []
    for i in range(9):
        subdetector = i % 2
        edep = 0.5 + 1.25 * i
        rows.append((i // 3, 1000.0 + i, subdetector, edep,
                     edep * constants[subdetector]))
    return rows


def parse_rows(output: str) -> list[tuple]:
    rows = []
    for line in output.splitlines():
        if line.startswith("ROW "):
            v = line.split()[1:]
            rows.append((int(v[0]), float(v[1]), int(v[2]), float(v[3]),
                         float(v[4])))
    return rows


def same_rows(actual: list[tuple], expected: list[tuple]) -> bool:
    return len(actual) == len(expected) and all(
        a[:3] == e[:3] and math.isclose(a[3], e[3], rel_tol=1e-15)
        and math.isclose(a[4], e[4], rel_tol=1e-15)
        for a, e in zip(actual, expected))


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
        dumper = workdir / "dump.C"
        dumper.write_text(DUMP_MACRO, encoding="utf-8")
        table = workdir / "table.csv"
        table.write_text(VALID_TABLE, encoding="utf-8")

        def fixture(name: str, tree: str, bad: int = 0, calibrated: int = 0,
                    metadata: int = 1) -> Path:
            path = workdir / f"{name}.root"
            output = run_root(
                args.root,
                f'{writer}("{path}","{tree}",{bad},{calibrated},{metadata})',
                workdir)
            if not path.is_file():
                raise RuntimeError(f"fixture {name} não foi criado:\n{output}")
            return path

        def apply(name: str, source: Path, table_path: Path) -> tuple[str, Path]:
            out = workdir / f"{name}.out.root"
            output = run_root(
                args.root,
                f'{MACRO}("{source}","{out}","{table_path}","h4sh","test")',
                workdir)
            return output, out

        for tree, meta in (("hits", "metadata"), ("overlay", "overlay_metadata")):
            source = fixture(tree, tree)
            output, out = apply(tree, source, table)
            dump = run_root(args.root, f'{dumper}("{out}","{tree}","{meta}")',
                            workdir) if out.exists() else ""
            ok = ("CALIBRATION_RESULT=PASS" in output
                  and same_rows(parse_rows(dump), expected_rows())
                  and "MARKER 42" in dump
                  and f"CAL tree={tree} lar=4.25 em tile=9.5 hadronic hash=h4sh"
                      in dump)
            report(f"árvore {tree} calibrada linha a linha", ok, output + dump)

        good = fixture("good", "hits")
        for index, (label, (content, message)) in enumerate(BAD_TABLES.items()):
            bad_table = workdir / f"bad{index}.csv"
            bad_table.write_text(content, encoding="utf-8")
            output, out = apply(f"badtable{index}", good, bad_table)
            report(f"tabela recusada: {label}",
                   "CALIBRATION_RESULT=FAIL" in output and message in output
                   and not out.exists(), output)

        inputs = [
            ("hits e overlay no mesmo arquivo", fixture("both", "both"),
             "exatamente uma das árvores"),
            ("nem hits nem overlay", fixture("none", "none"),
             "exatamente uma das árvores"),
            ("sem árvore de metadados", fixture("nometa", "hits", metadata=0),
             "árvore ausente: metadata"),
            ("entrada já calibrada", fixture("calibrated", "hits", calibrated=1),
             "já está calibrada"),
            ("subdetector sem constante nos dados",
             fixture("baddet", "hits", bad=1), "subdetector sem constante: 2"),
            ("arquivo inexistente", workdir / "missing.root",
             "não pôde ser aberto"),
        ]
        for index, (label, source, message) in enumerate(inputs):
            output, out = apply(f"badinput{index}", source, table)
            partial = Path(str(out) + ".partial")
            report(f"entrada recusada: {label}",
                   "CALIBRATION_RESULT=FAIL" in output and message in output
                   and not out.exists() and not partial.exists(), output)

        output, out = apply("hits", good, table)
        report("saída já existente é recusada",
               "CALIBRATION_RESULT=FAIL" in output and "já existe" in output,
               output)

    if failures:
        print(f"{len(failures)} caso(s) falharam", file=sys.stderr)
        return 1
    print("APPLY_CALIBRATION_TEST=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
