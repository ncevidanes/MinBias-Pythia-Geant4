#!/usr/bin/env python3
"""Confere o campo do solenoide com píons de partícula única (PR 17.4).

Uso: check_field.py DIR (com field-{plus,minus}-P.root, nofield-plus-1.0.root
e samplings.txt).

Critério da segunda amostra, fixado depois da primeira e antes de rodar
esta. Campo B = 2 T em r < R = 1460 mm, sem material. Abaixo do limiar
p > 0,3 B R / 2 = 0,4377 GeV: nenhum hit com leading_track_id = 1 (o píon
primário); o total de hits, com produtos de decaimento, é registrado. Acima:
só com os hits do primário (leading_track_id = 1), em PSB, EMB1, EMB2 e
EMB3, a média de phi_center ponderada pela energia fica a menos de uma
célula (deltaPhi) do φ analítico no raio médio do amostrador, com π+ em φ
negativo e π− em positivo. Controle sem campo: |φ| menor que uma célula.
Na primeira amostra a média usava todos os hits e era puxada pelo
retroespalhamento hadrônico espalhado pelo PSB.
"""
import math
import pathlib
import sys

import numpy as np
import uproot

d = pathlib.Path(sys.argv[1])
B, R = 2.0, 1460.0  # T, mm
C = 0.299792458  # GeV / (T m)
samplings = {}
for line in open(pathlib.Path(__file__).with_name("samplings.txt")):
    sid, name, rmin, rmax, _, _, dphi = line.split()
    samplings.setdefault(int(sid), (name, 0.5 * (float(rmin) + float(rmax)), float(dphi)))
threshold = C * B * (R / 1000.0) / 2.0
print(f"limiar p_T = {threshold:.4f} GeV")


def phi_analytic(p, charge, r):
    """φ no raio r (mm) de uma partícula que sai da origem em φ = 0, η = 0."""
    rc = p / (C * B) * 1000.0  # mm
    if 2.0 * rc <= R:
        return None
    alpha = math.asin(min(r, R) / (2.0 * rc))
    if r <= R:
        return -charge * alpha
    a = math.asin(R / (2.0 * rc))
    px, py = R * math.cos(-charge * a), R * math.sin(-charge * a)
    ux, uy = math.cos(-2.0 * charge * a), math.sin(-2.0 * charge * a)
    b = px * ux + py * uy
    lam = -b + math.sqrt(b * b - (R * R - r * r))
    return math.atan2(py + lam * uy, px + lam * ux)


failures = []


def check(name, p, charge, field=True):
    f = uproot.open(d / f"{name}.root")
    h = f["hits"].arrays(["sampling", "phi_center", "edep_mev", "leading_track_id"], library="np")
    nev = f["events"].num_entries
    if field and p < threshold:
        primary = int(np.sum(h["leading_track_id"] == 1))
        print(f"{name}: abaixo do limiar, eventos={nev} hits={len(h['edep_mev'])} "
              f"hits_do_primário={primary} edep_total_mev={h['edep_mev'].sum():.6g}")
        if primary:
            failures.append(f"{name}: {primary} hits do píon primário abaixo do limiar")
        return
    for sid in (0, 1, 2, 3):
        sname, r, dphi = samplings[sid]
        m = (h["sampling"] == sid) & (h["leading_track_id"] == 1)
        e = h["edep_mev"][m]
        if e.sum() <= 0:
            failures.append(f"{name}: sem energia em {sname}")
            continue
        mean = float(np.sum(h["phi_center"][m] * e) / e.sum())
        expected = phi_analytic(p, charge, r) if field else 0.0
        diff = mean - expected
        ok = abs(diff) <= dphi and (not field or math.copysign(1, mean) == -charge)
        print(f"{name}: {sname} r={r:.1f} mm φ_medido={mean:+.5f} φ_analítico={expected:+.5f} "
              f"diferença={diff:+.5f} célula={dphi:.5f} hits={int(m.sum())} {'OK' if ok else 'FALHA'}")
        if not ok:
            failures.append(f"{name}: {sname} φ {mean:+.5f} contra {expected:+.5f}")


for p in ("0.30", "0.40", "0.60", "1.0", "3.0"):
    for q, charge in (("plus", 1), ("minus", -1)):
        check(f"field-{q}-{p}", float(p), charge)
check("nofield-plus-1.0", 1.0, 1, field=False)
for f in failures:
    print("[FAIL]", f)
print("FIELD_CHECK_RESULT=" + ("PASS" if not failures else "FAIL"))
