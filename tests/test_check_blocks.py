#!/usr/bin/env python3
"""Testa scripts/check_blocks.C, o verificador de produção em blocos.

Gera arquivos ROOT pequenos com as árvores e as colunas que o macro lê
(bcid em events, hits e generator; metadata com os campos de proveniência e
de configuração) e confere o resultado em casos válidos e inválidos.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
MACRO = PROJECT_DIR / "scripts" / "check_blocks.C"

WRITER_MACRO = r"""
#include <TFile.h>
#include <TTree.h>
#include <cstdio>
#include <cstring>
#include <string>

void Copy(char* target, std::size_t size, const std::string& text) {
  std::strncpy(target, text.c_str(), size - 1);
  target[size - 1] = '\0';
}

void write_fixture(const char* path, int first, int events, const char* commit,
                   double mu, int threads, int reversed, int hitOffset,
                   int duplicate) {
  TFile file(path, "RECREATE");

  TTree eventsTree("events", "events");
  int bcid = 0;
  eventsTree.Branch("bcid", &bcid, "bcid/I");
  for (int index = 0; index < events; ++index) {
    bcid = reversed ? first + events - 1 - index : first + index;
    if (duplicate && index == events - 1) {
      bcid = first;
    }
    eventsTree.Fill();
  }

  TTree hits("hits", "hits");
  int hitBcid = 0;
  hits.Branch("bcid", &hitBcid, "bcid/I");
  for (int index = 0; index < events; ++index) {
    hitBcid = first + index;
    hits.Fill();
  }
  if (hitOffset != 0) {
    hitBcid = first + events - 1 + hitOffset;
    hits.Fill();
  }

  TTree generator("generator", "generator");
  int generatorBcid = first;
  generator.Branch("bcid", &generatorBcid, "bcid/I");
  generator.Fill();

  char normalized[512];
  std::snprintf(normalized, sizeof(normalized),
                "config = \"/x/block-%d.conf\"\nevents = %d\nfirst_bcid = %d\n"
                "threads = %d\nmean_interactions = %g\noutput = \"%s\"\n",
                first, events, first, threads, mu, path);

  TTree metadata("metadata", "metadata");
  char commitText[64];
  char describeText[64];
  char normalizedText[512];
  char outputText[256];
  char configText[64];
  int eventCount = events;
  int firstBcid = first;
  int threadCount = threads;
  double meanInteractions = mu;
  Copy(commitText, sizeof(commitText), commit);
  Copy(describeText, sizeof(describeText), std::string("tag-") + commit);
  Copy(normalizedText, sizeof(normalizedText), normalized);
  Copy(outputText, sizeof(outputText), path);
  Copy(configText, sizeof(configText), "/x/block-" + std::to_string(first) + ".conf");
  metadata.Branch("git_commit", commitText, "git_commit/C");
  metadata.Branch("git_describe", describeText, "git_describe/C");
  metadata.Branch("events", &eventCount, "events/I");
  metadata.Branch("first_bcid", &firstBcid, "first_bcid/I");
  metadata.Branch("threads", &threadCount, "threads/I");
  metadata.Branch("mean_interactions", &meanInteractions, "mean_interactions/D");
  metadata.Branch("config_file", configText, "config_file/C");
  metadata.Branch("output_file", outputText, "output_file/C");
  metadata.Branch("normalized_config", normalizedText, "normalized_config/C");
  metadata.Fill();

  file.Write();
  file.Close();
}
"""

# nome: (first, events, commit, mu, threads, reversed, hitOffset, duplicate)
FIXTURES = {
    "b0": (0, 3, "aaaa", 50.0, 1, 0, 0, 0),
    "b3": (3, 3, "aaaa", 50.0, 1, 0, 0, 0),
    "b6": (6, 2, "aaaa", 50.0, 1, 0, 0, 0),
    "b3_threads": (3, 3, "aaaa", 50.0, 2, 1, 0, 0),
    "b4": (4, 3, "aaaa", 50.0, 1, 0, 0, 0),
    "b3_commit": (3, 3, "bbbb", 50.0, 1, 0, 0, 0),
    "b3_mu": (3, 3, "aaaa", 60.0, 1, 0, 0, 0),
    "b3_hit_outside": (3, 3, "aaaa", 50.0, 1, 0, 1, 0),
    "b3_duplicate": (3, 3, "aaaa", 50.0, 1, 0, 0, 1),
}

# rótulo, blocos (nomes ou caminhos), resultado esperado, texto esperado
CASES = [
    ("três blocos fora de ordem", ["b6", "b0", "b3"], "PASS",
     "BLOCKS_RESULT=PASS blocks=3 bcids=8"),
    ("um bloco só", ["b0"], "PASS", "BLOCKS_RANGE=0..2"),
    ("bloco com threads 2 e events em ordem inversa", ["b0", "b3_threads", "b6"],
     "PASS", "BLOCKS_RANGE=0..7"),
    ("lacuna", ["b0", "b6"], "FAIL", "lacuna: BCIDs 3 a 5"),
    ("sobreposição", ["b0", "b3", "b4"], "FAIL", "sobreposição"),
    ("arquivo repetido", ["b0", "b0"], "FAIL", "a lista repete um arquivo"),
    ("commit diferente", ["b0", "b3_commit"], "FAIL", "metadata.git_commit difere"),
    ("mu diferente", ["b0", "b3_mu"], "FAIL", "metadata.mean_interactions difere"),
    ("hit fora do intervalo do bloco", ["b0", "b3_hit_outside"], "FAIL",
     "hits.bcid = 6"),
    ("BCID repetido em events", ["b0", "b3_duplicate"], "FAIL",
     "events.bcid não cobre exatamente 3 a 5"),
    ("arquivo inexistente", ["b0", "missing"], "FAIL", "não pôde ser aberto"),
    ("lista vazia", [], "FAIL", "lista vazia"),
]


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
    with tempfile.TemporaryDirectory() as temporary:
        workdir = Path(temporary)
        writer = workdir / "write_fixture.C"
        writer.write_text(WRITER_MACRO, encoding="utf-8")

        paths: dict[str, Path] = {"missing": workdir / "missing.root"}
        for name, values in FIXTURES.items():
            path = workdir / f"{name}.root"
            numbers = ",".join(
                f'"{value}"' if isinstance(value, str) else str(value)
                for value in values)
            output = run_root(args.root, f'{writer}("{path}",{numbers})',
                              workdir)
            if not path.is_file():
                print(output, file=sys.stderr)
                print(f"FAIL: fixture {name} não foi criado", file=sys.stderr)
                return 1
            paths[name] = path

        for index, (label, names, expected, text) in enumerate(CASES):
            listing = workdir / f"list-{index}.txt"
            listing.write_text(
                "".join(f"{paths[name]}\n" for name in names), encoding="utf-8")
            output = run_root(args.root, f'{MACRO}("{listing}")', workdir)
            results = [line for line in output.splitlines()
                       if line.startswith("BLOCKS_RESULT=")]
            ok = (bool(results)
                  and results[-1].startswith(f"BLOCKS_RESULT={expected}")
                  and text in output)
            if ok:
                print(f"PASS: {label}")
            else:
                failures.append(label)
                print(f"FAIL: {label}\n--- saída ---\n{output}", file=sys.stderr)

    if failures:
        print(f"{len(failures)} caso(s) falharam", file=sys.stderr)
        return 1
    print("CHECK_BLOCKS_TEST=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
