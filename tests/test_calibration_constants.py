#!/usr/bin/env python3
"""Testa a medição das constantes de calibração (lacuna 5, Ciclo 17).

Gera arquivos ROOT pequenos no formato da saída de partícula única
(metadata, events e hits) com depósitos escolhidos e confere:

- scripts/calibration_response.C: soma por evento e por subdetector,
  eventos sem hit com zero, e as recusas;
- scripts/calibration_constants.py: constantes e incertezas contra um
  cálculo independente feito aqui (a incerteza por derivada numérica, não
  pela fórmula do script), a tabela lida por scripts/apply_calibration.C e
  as recusas.
"""

from __future__ import annotations

import argparse
import math
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
RESPONSE = PROJECT_DIR / "scripts" / "calibration_response.C"
CONSTANTS = PROJECT_DIR / "scripts" / "calibration_constants.py"
APPLY = PROJECT_DIR / "scripts" / "apply_calibration.C"

COMMIT = "c0ffee0000000000000000000000000000000000"

# spec: "bcid:subdetector:edep;..." ; events: bcids de 0 a events-1.
WRITER_MACRO = r"""
#include <TFile.h>
#include <TTree.h>
#include <cstdio>
#include <cstring>
#include <string>

void write_point(const char* path, const char* mode, const char* commit,
                 int pdg, double energy, double eta, int events,
                 const char* spec, int withMetadata, int repeatEvent) {
  TFile file(path, "RECREATE");
  if (withMetadata) {
    TTree* m = new TTree("metadata", "metadata");
    char modeText[64];
    char commitText[64];
    std::strncpy(modeText, mode, sizeof(modeText) - 1);
    modeText[sizeof(modeText) - 1] = 0;
    std::strncpy(commitText, commit, sizeof(commitText) - 1);
    commitText[sizeof(commitText) - 1] = 0;
    double phi = 0.3;
    m->Branch("generator_mode", modeText, "generator_mode/C");
    m->Branch("single_particle_pdg", &pdg, "single_particle_pdg/I");
    m->Branch("single_particle_kinetic_energy_gev", &energy,
              "single_particle_kinetic_energy_gev/D");
    m->Branch("single_particle_eta", &eta, "single_particle_eta/D");
    m->Branch("single_particle_phi", &phi, "single_particle_phi/D");
    m->Branch("git_commit", commitText, "git_commit/C");
    m->Fill();
    m->Write();
  }
  TTree* e = new TTree("events", "events");
  int bcid = 0;
  e->Branch("bcid", &bcid, "bcid/I");
  for (bcid = 0; bcid < events; ++bcid) e->Fill();
  if (repeatEvent) {
    bcid = 0;
    e->Fill();
  }
  e->Write();
  TTree* h = new TTree("hits", "hits");
  int hitBcid = 0, subdetector = 0;
  double edep = 0;
  h->Branch("bcid", &hitBcid, "bcid/I");
  h->Branch("subdetector", &subdetector, "subdetector/I");
  h->Branch("edep_mev", &edep, "edep_mev/D");
  std::string text = spec;
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find(';', start);
    if (end == std::string::npos) end = text.size();
    std::string item = text.substr(start, end - start);
    if (std::sscanf(item.c_str(), "%d:%d:%lf", &hitBcid, &subdetector, &edep) == 3)
      h->Fill();
    start = end + 1;
  }
  h->Write();
  file.Close();
}
"""


def run(command: list[str], workdir: Path) -> subprocess.CompletedProcess:
    return subprocess.run(command, cwd=workdir, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, check=False)


def spec(events: list[tuple[float, float]]) -> str:
    """Um hit de LAr e um de Tile por evento, divididos em dois para testar
    a soma; depósito zero não gera hit."""
    items = []
    for bcid, (lar, tile) in enumerate(events):
        if lar:
            items += [f"{bcid}:0:{lar * 0.25!r}", f"{bcid}:0:{lar * 0.75!r}"]
        if tile:
            items.append(f"{bcid}:1:{tile!r}")
    return ";".join(items)


def mean(xs: list[float]) -> float:
    return sum(xs) / len(xs)


def covariance(xs: list[float], ys: list[float]) -> float:
    mx, my = mean(xs), mean(ys)
    return sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / (len(xs) - 1)


def propagated(function, means: list[float], samples: list[list[float]]) -> float:
    """Incerteza de function(médias) por derivada numérica e covariância das
    médias."""
    n = len(samples[0])
    gradient = []
    for index, value in enumerate(means):
        step = 1e-6 * abs(value)
        up = list(means)
        down = list(means)
        up[index] += step
        down[index] -= step
        gradient.append((function(*up) - function(*down)) / (2 * step))
    variance = sum(gradient[i] * gradient[j] * covariance(samples[i], samples[j])
                   for i in range(len(means)) for j in range(len(means))) / n
    return math.sqrt(variance)


# Pontos válidos: (nome, pdg, E em GeV, eta, eventos como (L, T) em MeV).
ELECTRONS = [
    ("e1", 11, 1.0, 0.2, [(250.0, 0.0), (238.0, 1.5), (247.0, 0.0),
                          (0.0, 0.0)]),
    ("e2", 11, 2.0, 0.7, [(470.0, 2.0), (492.0, 0.0), (481.0, 3.0)]),
]
PIONS = [
    ("p10a", 211, 10.0, 0.2, [(900.0, 520.0), (1400.0, 380.0),
                              (600.0, 700.0), (1100.0, 455.0)]),
    ("p10b", 211, 10.0, 1.2, [(1300.0, 400.0), (1000.0, 520.0),
                              (1500.0, 350.0)]),
    ("p5", 211, 5.0, 0.7, [(500.0, 250.0), (700.0, 180.0), (450.0, 300.0)]),
]


def expected_constants(reference_gev: float) -> dict:
    lar_points = []
    for _, _, energy, _, events in ELECTRONS:
        lar = [e[0] for e in events]
        e_mev = energy * 1000.0
        value = e_mev / mean(lar)
        error = propagated(lambda ml, e_mev=e_mev: e_mev / ml, [mean(lar)],
                           [lar])
        lar_points.append((value, error))
    c_lar = mean([p[0] for p in lar_points])
    lar_stat = math.sqrt(sum(p[1] ** 2 for p in lar_points)) / len(lar_points)
    tile_points = []
    for _, _, energy, _, events in PIONS:
        if energy != reference_gev:
            continue
        lar = [e[0] for e in events]
        tile = [e[1] for e in events]
        e_mev = energy * 1000.0

        def c_tile(ml, mt, e_mev=e_mev):
            return (e_mev - c_lar * ml) / mt

        tile_points.append((c_tile(mean(lar), mean(tile)),
                            propagated(c_tile, [mean(lar), mean(tile)],
                                       [lar, tile])))
    c_t = mean([p[0] for p in tile_points])
    tile_stat = math.sqrt(sum(p[1] ** 2 for p in tile_points)) / len(tile_points)
    return {0: (c_lar, lar_stat), 1: (c_t, tile_stat)}


def read_table(path: Path) -> dict:
    rows = {}
    lines = [line for line in path.read_text(encoding="utf-8").splitlines()
             if not line.startswith("#")]
    if lines[0] != "subdetector,scale,constant,stat_uncertainty":
        raise ValueError(lines[0])
    for line in lines[1:]:
        sd, scale, constant, stat = line.split(",")
        rows[int(sd)] = (scale, float(constant), float(stat))
    return rows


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
        writer = workdir / "write_point.C"
        writer.write_text(WRITER_MACRO, encoding="utf-8")

        def point(name: str, pdg: int, energy: float, eta: float,
                  events: list[tuple[float, float]], mode: str = "single_particle",
                  commit: str = COMMIT, raw_spec: str | None = None,
                  metadata: int = 1, repeat: int = 0) -> Path:
            path = workdir / f"{name}.root"
            hits = spec(events) if raw_spec is None else raw_spec
            output = run([args.root, "-l", "-b", "-q",
                          f'{writer}("{path}","{mode}","{commit}",{pdg},'
                          f'{energy!r},{eta!r},{len(events)},"{hits}",'
                          f'{metadata},{repeat})'], workdir).stdout
            if not path.is_file():
                raise RuntimeError(f"fixture {name} não foi criado:\n{output}")
            return path

        def response(path: Path) -> str:
            return run([args.root, "-l", "-b", "-q", f'{RESPONSE}("{path}")'],
                       workdir).stdout

        # calibration_response.C
        events = [(250.0, 0.0), (238.0, 1.5), (0.0, 0.0), (0.0, 7.25)]
        source = point("resp", 11, 1.0, 0.2, events)
        output = response(source)
        lines = [line for line in output.splitlines()
                 if line.startswith("RESPONSE_EVENT")]
        parsed = [tuple(float(field.split("=")[1]) for field in line.split()[1:])
                  for line in lines]
        expected = [(float(b), lar, tile) for b, (lar, tile) in enumerate(events)]
        ok = (len(parsed) == len(expected)
              and all(p[0] == e[0] and math.isclose(p[1], e[1], abs_tol=1e-12)
                      and math.isclose(p[2], e[2], abs_tol=1e-12)
                      for p, e in zip(parsed, expected))
              and f"pdg=11 energy_gev=1 eta=0.20000000000000001 phi=0.29999999999999999 commit={COMMIT}" in output
              and "mode=single_particle" in output
              and "RESPONSE_RESULT=PASS events=4" in output)
        report("resposta por evento, com evento vazio", ok, output)

        bad_inputs = [
            ("subdetector desconhecido",
             point("r_sd", 11, 1.0, 0.2, [(1.0, 0.0)], raw_spec="0:2:1.0"),
             "subdetector desconhecido: 2"),
            ("hit fora de events",
             point("r_out", 11, 1.0, 0.2, [(1.0, 0.0)], raw_spec="5:0:1.0"),
             "hit com bcid 5 fora de events"),
            ("bcid repetido em events",
             point("r_rep", 11, 1.0, 0.2, [(1.0, 0.0), (2.0, 0.0)], repeat=1),
             "bcid repetido em events: 0"),
            ("sem metadata",
             point("r_meta", 11, 1.0, 0.2, [(1.0, 0.0)], metadata=0),
             "metadata ausente"),
            ("arquivo inexistente", workdir / "nao_existe.root",
             "não pôde ser aberto"),
        ]
        for label, path, message in bad_inputs:
            output = response(path)
            report(f"resposta recusada: {label}",
                   "RESPONSE_RESULT=FAIL" in output and message in output
                   and "RESPONSE_RESULT=PASS" not in output, output)

        # calibration_constants.py
        valid = [point(*entry) for entry in ELECTRONS + PIONS]

        def constants(name: str, files: list[Path], reference: float = 10.0,
                      measurement: str = "teste") -> tuple[subprocess.CompletedProcess,
                                                         Path, Path]:
            points = workdir / f"{name}.points.csv"
            table = workdir / f"{name}.table.csv"
            result = run([sys.executable, "-B", str(CONSTANTS), "--root",
                          args.root, "--tile-reference-gev", repr(reference),
                          "--measurement", measurement, "--points", str(points),
                          "--table", str(table)] + [str(f) for f in files],
                         workdir)
            return result, points, table

        result, points, table = constants("ok", valid)
        expected_table = expected_constants(10.0)
        ok = result.returncode == 0 and table.is_file() and points.is_file()
        if ok:
            rows = read_table(table)
            text = table.read_text(encoding="utf-8")
            ok = (set(rows) == {0, 1} and rows[0][0] == "em"
                  and rows[1][0] == "hadronic"
                  and all(math.isclose(rows[sd][1], expected_table[sd][0],
                                       rel_tol=2e-6)
                          and math.isclose(rows[sd][2], expected_table[sd][1],
                                           rel_tol=1e-4, abs_tol=2e-6)
                          for sd in (0, 1))
                  and f"commit {COMMIT}" in text and "# Medição: teste" in text
                  and len(points.read_text().splitlines()) == 6)
        report("constantes e incertezas contra cálculo independente", ok,
               result.stdout + (table.read_text() if table.is_file() else ""))

        applied = workdir / "applied.root"
        output = run([args.root, "-l", "-b", "-q",
                      f'{APPLY}("{valid[0]}","{applied}","{table}","h","t")'],
                     workdir).stdout
        report("tabela gerada é aceita por apply_calibration.C",
               "CALIBRATION_RESULT=PASS" in output and applied.is_file(), output)

        result, _, _ = constants("ok", valid)
        report("saída já existente é recusada",
               result.returncode == 1 and "saída já existe" in result.stdout,
               result.stdout)

        bad_sets = [
            ("commits diferentes",
             valid + [point("other", 11, 3.0, 0.2, [(700.0, 0.0), (710.0, 0.0)],
                            commit="beef")], 10.0, "commits diferentes"),
            ("sem píon na referência", valid, 20.0, "nenhum píon com 20.0 GeV"),
            ("sem elétron", valid[2:], 10.0, "nenhum ponto de elétron"),
            ("modo do gerador", valid + [
                point("mb", 11, 1.0, 0.2, [(1.0, 0.0), (2.0, 0.0)],
                      mode="minimum_bias")], 10.0, "não é de partícula única"),
            ("PDG fora da calibração", valid + [
                point("mu", 13, 10.0, 0.2, [(300.0, 400.0), (310.0, 390.0)])],
             10.0, "PDG não usado na calibração: [13]"),
            ("um evento só", valid + [point("one", 11, 4.0, 0.2, [(900.0, 0.0)])],
             10.0, "menos de 2 eventos"),
            ("píon sem Tile", valid + [
                point("notile", 211, 10.0, 0.7, [(9000.0, 0.0), (9100.0, 0.0)])],
             10.0, "sem energia no Tile"),
            ("arquivo ilegível", valid + [workdir / "nao_existe.root"], 10.0,
             "resposta não lida"),
        ]
        for index, (label, files, reference, message) in enumerate(bad_sets):
            result, points, table = constants(f"bad{index}", files, reference)
            report(f"constantes recusadas: {label}",
                   result.returncode == 1 and message in result.stdout
                   and "CALIBRATION_CONSTANTS_RESULT=FAIL" in result.stdout
                   and not points.exists() and not table.exists(),
                   result.stdout)

        result, points, table = constants("multiline", valid,
                                          measurement="a\nb")
        report("descrição da medição com mais de uma linha é recusada",
               result.returncode == 2 and not table.exists(), result.stdout)

    if failures:
        print(f"{len(failures)} caso(s) falharam", file=sys.stderr)
        return 1
    print("CALIBRATION_CONSTANTS_TEST=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
