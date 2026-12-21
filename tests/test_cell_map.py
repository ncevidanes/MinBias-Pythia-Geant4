#!/usr/bin/env python3
"""Testa build/cell_map, o mapa de células do calorímetro (lacuna 4).

Roda o executável e confere: cabeçalho e formato; cell_id único, dentro dos
24 bits do empacotamento e em ordem crescente; centros dentro das faixas e
lado igual ao sinal de η; o total de células endereçáveis e de
instrumentadas; e a coluna instrumented contra a faixa de η do cilindro em
dois amostradores, calculada aqui de forma independente.
"""

from __future__ import annotations

import argparse
import csv
import io
import math
import subprocess
import sys
from collections import Counter

HEADER = ("cell_id,subdetector,sampling,side,eta_index,phi_index,eta_min,"
          "eta_max,phi_min,phi_max,eta_center,phi_center,instrumented")

# Contagens do mapa em 2026-12-16 (PR 18.1). Mudam só se a segmentação ou
# a geometria em src/Sampling.cc mudarem.
EXPECTED_CELLS = 134144
EXPECTED_INSTRUMENTED = 123008

# Amostradores de barril centrados em z = 0, com os valores de
# src/Sampling.cc: (sampling, rMin em mm, meia altura em mm). Uma célula é
# instrumentada se o menor |η| dela for menor que asinh(meia altura / rMin).
BARREL_CHECKS = ((1, 1500.0, 3400.0), (4, 2283.0, 3024.0))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", required=True)
    args = parser.parse_args()

    failures: list[str] = []

    def check(label: str, ok: bool, detail: str = "") -> None:
        if ok:
            print(f"PASS: {label}")
        else:
            failures.append(label)
            print(f"FAIL: {label} {detail}", file=sys.stderr)

    result = subprocess.run([args.binary], stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, text=True, check=False)
    check("código de saída 0", result.returncode == 0, result.stderr)
    lines = result.stdout.splitlines()
    check("cabeçalho", bool(lines) and lines[0] == HEADER,
          lines[0] if lines else "")
    rows = list(csv.reader(io.StringIO(result.stdout)))[1:]
    check("13 colunas por linha", all(len(row) == 13 for row in rows))

    ids = [int(row[0]) for row in rows]
    check("cell_id em ordem crescente e sem repetição",
          all(a < b for a, b in zip(ids, ids[1:])))
    check("cell_id dentro de 24 bits",
          all(0 <= value < (1 << 24) for value in ids))

    bad_geometry = []
    for row in rows:
        side = int(row[3])
        eta_min, eta_max, phi_min, phi_max, eta_c, phi_c = (
            float(value) for value in row[6:12])
        if not (eta_min <= eta_c <= eta_max and phi_min <= phi_c <= phi_max
                and eta_min < eta_max and phi_min < phi_max):
            bad_geometry.append(row[0])
        elif (side > 0) != (eta_c > 0.0) or row[12] not in ("0", "1"):
            bad_geometry.append(row[0])
    check("centros dentro das faixas e lado igual ao sinal de η",
          not bad_geometry, ", ".join(bad_geometry[:5]))

    instrumented = Counter(row[12] for row in rows)
    check(f"{EXPECTED_CELLS} células endereçáveis",
          len(rows) == EXPECTED_CELLS, str(len(rows)))
    check(f"{EXPECTED_INSTRUMENTED} células instrumentadas",
          instrumented["1"] == EXPECTED_INSTRUMENTED, str(instrumented["1"]))

    for sampling, r_min, half_z in BARREL_CHECKS:
        limit = math.asinh(half_z / r_min)
        wrong = []
        for row in rows:
            if int(row[2]) != sampling:
                continue
            eta_min, eta_max = float(row[6]), float(row[7])
            lowest = 0.0 if eta_min < 0.0 < eta_max else min(abs(eta_min),
                                                              abs(eta_max))
            expected = "1" if lowest < limit else "0"
            if row[12] != expected:
                wrong.append(row[0])
        check(f"instrumented no amostrador {sampling} contra |η| < "
              f"{limit:.4f}", not wrong, ", ".join(wrong[:5]))

    # --endcap (PR 19.3): o barril fica igual e entram o presampler do
    # end-cap e o EMEC, com os canais da tabela 1.3 do JINST 3 S08003, e o
    # HEC (PR 19.4).
    endcap = subprocess.run([args.binary, "--endcap"], stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, text=True, check=False)
    check("--endcap: código de saída 0", endcap.returncode == 0,
          endcap.stderr)
    endcap_rows = list(csv.reader(io.StringIO(endcap.stdout)))[1:]
    barrel_ids = set(ids)
    check("--endcap: linhas do barril iguais",
          [row for row in endcap_rows if int(row[0]) in barrel_ids] == rows)
    endcap_ids = [int(row[0]) for row in endcap_rows]
    check("--endcap: cell_id sem repetição",
          len(endcap_ids) == len(set(endcap_ids)))
    per_sampling = Counter(int(row[2]) for row in endcap_rows
                           if int(row[0]) not in barrel_ids)
    check("--endcap: células por amostrador (1536 no presampler)",
          per_sampling == Counter({10: 1536, 11: 28544, 12: 23424,
                                   13: 10240, 14: 1536, 15: 1472,
                                   16: 1408, 17: 1280}), str(per_sampling))
    check("--endcap: 62208 células no EMEC",
          per_sampling[11] + per_sampling[12] + per_sampling[13] == 62208)
    # HEC (PR 19.4): faixas por seção tiradas da geometria, 5696 células
    # contra 5632 canais da tabela 1.3.
    check("--endcap: 5696 células no HEC",
          sum(per_sampling[s] for s in (14, 15, 16, 17)) == 5696)
    check("--endcap: subdetector 2 no EMEC e 3 no HEC",
          all(row[1] == ("3" if int(row[2]) >= 14 else "2")
              for row in endcap_rows if int(row[0]) not in barrel_ids))
    rejected = subprocess.run([args.binary, "--hec"], stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, text=True, check=False)
    check("opção desconhecida recusada", rejected.returncode == 2)

    if failures:
        print(f"{len(failures)} caso(s) falharam", file=sys.stderr)
        return 1
    print("CELL_MAP_TEST=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
