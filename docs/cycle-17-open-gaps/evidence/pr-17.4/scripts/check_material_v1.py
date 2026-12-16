#!/usr/bin/env python3
"""Confere o material à frente com elétrons de 10 GeV (PR 17.4).

Uso: check_material.py DIR (com mat-none.root e mat-{G4_Al,G4_Fe}-F.root).

Perda relativa de energia visível L(t) = 1 − ⟨E(t)⟩/⟨E(0)⟩, com E a
total_edep_mev do evento. Critério, fixado antes de rodar: para cada
material, L cresce de forma estrita com t/X0 em 0,25, 0,5, 1 e 2; em cada
espessura, |L_Al − L_Fe| ≤ 2σ, com σ estatístico das duas médias.
"""
import math
import pathlib
import sys

import numpy as np
import uproot

d = pathlib.Path(sys.argv[1])


def energy(name):
    return uproot.open(d / f"{name}.root")["events"]["total_edep_mev"].array(library="np")


e0 = energy("mat-none")
m0 = e0.mean()
print(f"sem material: eventos={len(e0)} ⟨E⟩={m0:.3f} MeV σ/√n={e0.std(ddof=1) / math.sqrt(len(e0)):.3f}")
failures = []
loss = {}
for mat in ("G4_Al", "G4_Fe"):
    previous = None
    for f in ("0.25", "0.5", "1", "2"):
        e = energy(f"mat-{mat}-{f}")
        mean, err = e.mean(), e.std(ddof=1) / math.sqrt(len(e))
        l = 1.0 - mean / m0
        le = math.hypot(err / m0, mean * (e0.std(ddof=1) / math.sqrt(len(e0))) / m0**2)
        loss[(mat, f)] = (mean, err, l, le)
        print(f"{mat} t={f} X0: eventos={len(e)} ⟨E⟩={mean:.3f} ± {err:.3f} MeV L={l:.5f} ± {le:.5f}")
        if previous is not None and not l > previous:
            failures.append(f"{mat}: L não cresce em t = {f} X0")
        previous = l
for f in ("0.25", "0.5", "1", "2"):
    (ma, ea, la, _), (mf, ef, lf, _) = loss[("G4_Al", f)], loss[("G4_Fe", f)]
    diff = la - lf
    sigma = math.hypot(ea, ef) / m0
    ok = abs(diff) <= 2.0 * sigma
    print(f"t={f} X0: L_Al − L_Fe = {diff:+.5f}, σ = {sigma:.5f}, {abs(diff) / sigma:.2f}σ {'OK' if ok else 'FALHA'}")
    if not ok:
        failures.append(f"t = {f} X0: Al e Fe diferem {abs(diff) / sigma:.2f}σ")
for f in failures:
    print("[FAIL]", f)
print("MATERIAL_CHECK_RESULT=" + ("PASS" if not failures else "FAIL"))
