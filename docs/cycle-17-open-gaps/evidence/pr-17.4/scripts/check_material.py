#!/usr/bin/env python3
"""Confere o material à frente com elétrons de 10 GeV (PR 17.4).

Uso: check_material.py DIR (com mat-none.root e mat-{G4_Al,G4_Fe}-F.root).

Critério da segunda amostra, fixado depois da primeira e antes de rodar
esta: a energia no PSB por evento (LAr puro, à frente do EMB; a medida da
energia perdida no material, como no presampler do ATLAS) cresce a mais de
3σ em cada passo t/X0 = 0 → 0,25 → 0,5 → 1 → 2, para G4_Al e G4_Fe. A razão
Fe/Al em cada espessura é só informada. A energia visível total por grupo de
amostradores também é só informada: na primeira amostra ela não caiu com
t/X0, porque o PSB ganha energia quando o chuveiro começa antes.
"""
import math
import pathlib
import sys

import numpy as np
import uproot

d = pathlib.Path(sys.argv[1])


def load(name):
    f = uproot.open(d / f"{name}.root")
    ev = f["events"].arrays(["event", "total_edep_mev"], library="np")
    h = f["hits"].arrays(["event", "sampling", "edep_mev"], library="np")
    index = {int(e): i for i, e in enumerate(ev["event"])}
    psb = np.zeros(len(ev["event"]))
    groups = {"PSB": 0.0, "EMB1-3": 0.0, "Tile": 0.0}
    for e, s, x in zip(h["event"], h["sampling"], h["edep_mev"]):
        if s == 0:
            psb[index[int(e)]] += x
    n = len(psb)
    for key, mask in (("PSB", h["sampling"] == 0), ("EMB1-3", (h["sampling"] >= 1) & (h["sampling"] <= 3)), ("Tile", h["sampling"] >= 4)):
        groups[key] = h["edep_mev"][mask].sum() / n
    return psb.mean(), psb.std(ddof=1) / math.sqrt(n), n, groups, ev["total_edep_mev"].mean()


failures = []
none = load("mat-none")
print(f"sem material: eventos={none[2]} PSB={none[0]:.3f} ± {none[1]:.3f} MeV grupos={ {k: round(v, 2) for k, v in none[3].items()} } total={none[4]:.2f}")
results = {}
for mat in ("G4_Al", "G4_Fe"):
    previous = none
    for f in ("0.25", "0.5", "1", "2"):
        cur = load(f"mat-{mat}-{f}")
        results[(mat, f)] = cur
        step = (cur[0] - previous[0]) / math.hypot(cur[1], previous[1])
        ok = step > 3.0
        print(f"{mat} t={f} X0: eventos={cur[2]} PSB={cur[0]:.3f} ± {cur[1]:.3f} MeV passo={step:+.1f}σ "
              f"{'OK' if ok else 'FALHA'} grupos={ {k: round(v, 2) for k, v in cur[3].items()} } total={cur[4]:.2f}")
        if not ok:
            failures.append(f"{mat}: PSB não cresce >3σ em t = {f} X0 ({step:+.1f}σ)")
        previous = cur
for f in ("0.25", "0.5", "1", "2"):
    a, b = results[("G4_Al", f)], results[("G4_Fe", f)]
    print(f"t={f} X0: Fe/Al = {b[0] / a[0]:.3f} (informativo)")
for f in failures:
    print("[FAIL]", f)
print("MATERIAL_CHECK_RESULT=" + ("PASS" if not failures else "FAIL"))
