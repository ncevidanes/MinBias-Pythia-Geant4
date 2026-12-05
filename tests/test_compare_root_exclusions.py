#!/usr/bin/env python3
"""Testa a lista opcional de exclusão de metadata em scripts/compare_root.C.

Gera arquivos ROOT pequenos com as quatro árvores comparadas (events, hits,
generator, metadata) e executa o macro com e sem exclusões.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
COMPARE_MACRO = PROJECT_DIR / "scripts" / "compare_root.C"

WRITER_MACRO = r"""
#include <TFile.h>
#include <TTree.h>
#include <cstring>

void write_fixture(const char* path, const char* commit, const char* describe,
                   int threads, double edep) {
  TFile file(path, "RECREATE");

  TTree events("events", "events");
  int bcid = 0;
  double totalEdep = 0.0;
  events.Branch("bcid", &bcid, "bcid/I");
  events.Branch("total_edep_mev", &totalEdep, "total_edep_mev/D");
  for (int index = 0; index < 3; ++index) {
    bcid = index;
    totalEdep = edep + index;
    events.Fill();
  }

  TTree hits("hits", "hits");
  int cell = 0;
  hits.Branch("cell_id", &cell, "cell_id/I");
  for (int index = 0; index < 2; ++index) {
    cell = 10 + index;
    hits.Fill();
  }

  TTree generator("generator", "generator");
  int pdg = 0;
  generator.Branch("pdg", &pdg, "pdg/I");

  TTree metadata("metadata", "metadata");
  char commitText[64];
  char describeText[64];
  char configText[64];
  int threadCount = threads;
  std::strncpy(commitText, commit, sizeof(commitText) - 1);
  commitText[sizeof(commitText) - 1] = '\0';
  std::strncpy(describeText, describe, sizeof(describeText) - 1);
  describeText[sizeof(describeText) - 1] = '\0';
  std::strncpy(configText, "config/production.conf", sizeof(configText) - 1);
  configText[sizeof(configText) - 1] = '\0';
  metadata.Branch("git_commit", commitText, "git_commit/C");
  metadata.Branch("git_describe", describeText, "git_describe/C");
  metadata.Branch("threads", &threadCount, "threads/I");
  metadata.Branch("config_file", configText, "config_file/C");
  metadata.Fill();

  file.Write();
  file.Close();
}
"""


def run_root(root: str, expression: str, workdir: Path) -> str:
    result = subprocess.run(
        [root, "-l", "-b", "-q", expression],
        cwd=workdir,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        check=False,
    )
    return result.stdout


def compare(root: str, workdir: Path, left: Path, right: Path,
            excluded: str | None = None) -> str:
    arguments = f'"{left}","{right}"'
    if excluded is not None:
        arguments += f',"{excluded}"'
    return run_root(root, f"{COMPARE_MACRO}({arguments})", workdir)


def result_line(output: str) -> str:
    lines = [line for line in output.splitlines()
             if line.startswith("COMPARE_RESULT=")]
    return lines[-1] if lines else ""


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default="root")
    args = parser.parse_args()

    failures: list[str] = []

    with tempfile.TemporaryDirectory() as temporary:
        workdir = Path(temporary)
        writer = workdir / "write_fixture.C"
        writer.write_text(WRITER_MACRO, encoding="utf-8")

        fixtures = {
            "a": ("aaaa", "tag-a", 1, 100.0),
            "a_copy": ("aaaa", "tag-a", 1, 100.0),
            "b": ("bbbb", "tag-b", 1, 100.0),
            "b_threads": ("bbbb", "tag-b", 2, 100.0),
            "b_physics": ("bbbb", "tag-b", 1, 100.5),
        }
        paths: dict[str, Path] = {}
        for name, (commit, describe, threads, edep) in fixtures.items():
            path = workdir / f"{name}.root"
            output = run_root(
                args.root,
                f'{writer}("{path}","{commit}","{describe}",{threads},{edep})',
                workdir,
            )
            if not path.is_file():
                print(output, file=sys.stderr)
                print(f"FAIL: fixture {name} não foi criado", file=sys.stderr)
                return 1
            paths[name] = path

        cases = [
            ("A contra A, sem exclusão", "a", "a_copy", None, "PASS", None),
            ("A contra B, sem exclusão", "a", "b", None, "FAIL", None),
            ("A contra B, argumento vazio", "a", "b", "", "FAIL", None),
            ("A contra B, excluindo git_commit e git_describe", "a", "b",
             "git_commit,git_describe", "PASS",
             "COMPARE_EXCLUDED_METADATA=git_commit,git_describe"),
            ("espaços em volta dos nomes", "a", "b",
             " git_describe , git_commit ", "PASS",
             "COMPARE_EXCLUDED_METADATA=git_commit,git_describe"),
            ("excluindo só git_commit", "a", "b", "git_commit", "FAIL", None),
            ("threads diferente não é coberto pela exclusão de git_*", "a",
             "b_threads", "git_commit,git_describe", "FAIL", None),
            ("threads incluído na exclusão", "a", "b_threads",
             "git_commit,git_describe,threads", "PASS", None),
            ("diferença em events não é afetada pela exclusão", "a",
             "b_physics", "git_commit,git_describe", "FAIL", None),
            ("branch de events na lista de exclusão é rejeitado", "a", "b_physics",
             "git_commit,git_describe,total_edep_mev", "FAIL", None),
            ("nome inexistente na exclusão", "a", "a_copy", "nao_existe",
             "FAIL", None),
        ]

        for label, left, right, excluded, expected, extra in cases:
            output = compare(args.root, workdir, paths[left], paths[right],
                             excluded)
            line = result_line(output)
            ok = line.startswith(f"COMPARE_RESULT={expected}")
            if extra is not None and extra not in output.splitlines():
                ok = False
            if ok:
                print(f"PASS: {label}")
            else:
                failures.append(label)
                print(f"FAIL: {label}\n--- saída ---\n{output}",
                      file=sys.stderr)

    if failures:
        print(f"{len(failures)} caso(s) falharam", file=sys.stderr)
        return 1
    print("COMPARE_ROOT_EXCLUSIONS_TEST=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
