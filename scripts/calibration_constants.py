#!/usr/bin/env python3
"""Constantes de calibração a partir de arquivos de partícula única.

Lacuna 5 do Ciclo 17. Para cada arquivo, roda scripts/calibration_response.C
e obtém a energia visível por evento no LAr (L) e no Tile (T). E é a energia
cinética da partícula, em MeV.

- Elétrons (PDG 11), por ponto: c_LAr = E / média(L), escala EM. O
  vazamento para o Tile não entra no numerador; a fração T/(L+T) é
  registrada.
- Píons (PDG 211), por ponto: c_Tile = (E - c_LAr * média(L)) / média(T),
  escala hadrônica, com o c_LAr adotado. Incerteza estatística pelo método
  delta, com a covariância entre L e T; a incerteza de c_LAr não é
  propagada e é registrada à parte.

Constante adotada:

- c_LAr: média simples dos pontos de elétron; a dispersão entre pontos
  (maior desvio relativo) é registrada como não linearidade;
- c_Tile: média simples dos pontos de píon com a energia de referência
  pedida (--tile-reference-gev), em todos os η medidos.

Escreve a tabela por ponto (--points) e a tabela de constantes (--table) no
formato lido por scripts/apply_calibration.C.
"""

from __future__ import annotations

import argparse
import hashlib
import math
import re
import subprocess
import sys
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
MACRO = PROJECT_DIR / "scripts" / "calibration_response.C"

POINT = re.compile(
    r"^RESPONSE_POINT mode=(\S+) pdg=(\S+) energy_gev=(\S+) eta=(\S+) "
    r"phi=(\S+) commit=(\S+)$")
EVENT = re.compile(r"^RESPONSE_EVENT bcid=(-?\d+) lar_mev=(\S+) tile_mev=(\S+)$")


class CalibrationError(Exception):
    pass


def read_point(root: str, path: Path) -> dict:
    result = subprocess.run(
        [root, "-l", "-b", "-q", f'{MACRO}("{path}")'],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        check=False)
    point = None
    lar: list[float] = []
    tile: list[float] = []
    passed = False
    for line in result.stdout.splitlines():
        if match := POINT.match(line):
            point = match.groups()
        elif match := EVENT.match(line):
            lar.append(float(match.group(2)))
            tile.append(float(match.group(3)))
        elif line.startswith("RESPONSE_RESULT=PASS"):
            passed = True
    if not passed or point is None:
        raise CalibrationError(f"resposta não lida de {path}:\n{result.stdout}")
    mode, pdg, energy, eta, phi, commit = point
    if mode != "single_particle":
        raise CalibrationError(f"{path} não é de partícula única ({mode})")
    if len(lar) < 2:
        raise CalibrationError(f"{path} tem menos de 2 eventos")
    return {"file": path.name, "pdg": int(float(pdg)),
            "energy_gev": float(energy), "eta": float(eta), "phi": float(phi),
            "commit": commit, "lar": lar, "tile": tile}


def moments(xs: list[float], ys: list[float]) -> tuple[float, float, float,
                                                       float, float]:
    n = len(xs)
    mx = sum(xs) / n
    my = sum(ys) / n
    vx = sum((x - mx) ** 2 for x in xs) / (n - 1)
    vy = sum((y - my) ** 2 for y in ys) / (n - 1)
    cxy = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / (n - 1)
    return mx, my, vx, vy, cxy


def electron_row(point: dict) -> dict:
    n = len(point["lar"])
    energy = point["energy_gev"] * 1000.0
    ml, mt, vl, _, _ = moments(point["lar"], point["tile"])
    constant = energy / ml
    uncertainty = constant * math.sqrt(vl / n) / ml
    return {**point, "n": n, "mean_lar": ml, "mean_tile": mt,
            "tile_fraction": mt / (ml + mt), "constant": constant,
            "uncertainty": uncertainty}


def pion_row(point: dict, lar_constant: float) -> dict:
    n = len(point["lar"])
    energy = point["energy_gev"] * 1000.0
    ml, mt, vl, vt, clt = moments(point["lar"], point["tile"])
    if mt <= 0.0:
        raise CalibrationError(f"{point['file']} sem energia no Tile")
    x = energy - lar_constant * ml
    constant = x / mt
    var_x = lar_constant ** 2 * vl
    cov_xy = -lar_constant * clt
    variance = (var_x / mt ** 2 + x ** 2 * vt / mt ** 4
                - 2.0 * x * cov_xy / mt ** 3) / n
    return {**point, "n": n, "mean_lar": ml, "mean_tile": mt,
            "tile_fraction": mt / (ml + mt), "constant": constant,
            "uncertainty": math.sqrt(max(variance, 0.0))}


def mean_constant(rows: list[dict]) -> tuple[float, float, float]:
    """Média simples, incerteza estatística dela e maior desvio relativo."""
    values = [row["constant"] for row in rows]
    mean = sum(values) / len(values)
    stat = math.sqrt(sum(row["uncertainty"] ** 2 for row in rows)) / len(rows)
    spread = max(abs(v - mean) / mean for v in values)
    return mean, stat, spread


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("files", nargs="+", type=Path, metavar="ARQUIVO")
    parser.add_argument("--root", default="root")
    parser.add_argument("--tile-reference-gev", type=float, required=True)
    parser.add_argument("--points", type=Path, required=True)
    parser.add_argument("--table", type=Path, required=True)
    parser.add_argument("--measurement", required=True,
                        help="descrição da medição, gravada como comentário")
    args = parser.parse_args(argv)
    if "\n" in args.measurement or "\r" in args.measurement:
        parser.error("--measurement deve ter uma linha só")

    for output in (args.points, args.table):
        if output.exists():
            print(f"[FAIL] saída já existe: {output}", file=sys.stderr)
            print("CALIBRATION_CONSTANTS_RESULT=FAIL")
            return 1

    try:
        points = [read_point(args.root, path) for path in sorted(args.files)]
        commits = {point["commit"] for point in points}
        if len(commits) != 1:
            raise CalibrationError(f"arquivos de commits diferentes: {commits}")
        electrons = [electron_row(p) for p in points if p["pdg"] == 11]
        if not electrons:
            raise CalibrationError("nenhum ponto de elétron")
        lar, lar_stat, lar_spread = mean_constant(electrons)
        pions = [pion_row(p, lar) for p in points if p["pdg"] == 211]
        reference = [row for row in pions
                     if math.isclose(row["energy_gev"], args.tile_reference_gev)]
        if not reference:
            raise CalibrationError(
                f"nenhum píon com {args.tile_reference_gev} GeV")
        others = sorted({p["pdg"] for p in points} - {11, 211})
        if others:
            raise CalibrationError(f"PDG não usado na calibração: {others}")
        tile, tile_stat, tile_spread = mean_constant(reference)
    except CalibrationError as error:
        print(f"[FAIL] {error}", file=sys.stderr)
        print("CALIBRATION_CONSTANTS_RESULT=FAIL")
        return 1

    commit = commits.pop()
    with args.points.open("w", encoding="utf-8") as output:
        output.write("pdg,energy_gev,eta,events,mean_lar_mev,mean_tile_mev,"
                     "tile_fraction,constant,stat_uncertainty,file\n")
        for row in electrons + pions:
            output.write(
                f"{row['pdg']},{row['energy_gev']:g},{row['eta']:g},"
                f"{row['n']},{row['mean_lar']:.6f},{row['mean_tile']:.6f},"
                f"{row['tile_fraction']:.6g},{row['constant']:.6f},"
                f"{row['uncertainty']:.6f},{row['file']}\n")
    points_hash = hashlib.sha256(args.points.read_bytes()).hexdigest()
    with args.table.open("w", encoding="utf-8") as output:
        output.write(
            "# Constantes de calibração (lacuna 5, Ciclo 17).\n"
            f"# Medidas com partícula única no commit {commit}.\n"
            f"# Medição: {args.measurement}\n"
            "# Energia de referência: energia cinética da partícula.\n"
            "# LAr: escala EM, média simples de "
            f"{len(electrons)} pontos de elétron; maior desvio relativo "
            f"entre pontos {lar_spread:.4f}.\n"
            "# Tile: escala hadrônica, píons de "
            f"{args.tile_reference_gev:g} GeV, média de {len(reference)} "
            f"valores de eta; maior desvio relativo {tile_spread:.4f}; a parte\n"
            "# do píon no LAr é corrigida com a constante EM, sem correção e/h.\n"
            "# Vale para a geometria e a lista de física do contrato; com material\n"
            "# à frente (PR 17.4) a tabela deve ser refeita.\n"
            f"# Tabela por ponto: sha256 {points_hash}.\n"
            "subdetector,scale,constant,stat_uncertainty\n"
            f"0,em,{lar:.6f},{lar_stat:.6f}\n"
            f"1,hadronic,{tile:.6f},{tile_stat:.6f}\n")
    print(f"CALIBRATION_LAR constant={lar:.6f} stat={lar_stat:.6f} "
          f"spread={lar_spread:.4f} points={len(electrons)}")
    print(f"CALIBRATION_TILE constant={tile:.6f} stat={tile_stat:.6f} "
          f"spread={tile_spread:.4f} points={len(reference)} "
          f"reference_gev={args.tile_reference_gev:g}")
    print("CALIBRATION_CONSTANTS_RESULT=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
