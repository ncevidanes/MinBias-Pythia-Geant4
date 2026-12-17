#!/usr/bin/env python3
"""Seção de choque inelástica fiducial (xi = M_X^2/s > 1e-6) a 13 TeV (PR 18.2, C2).

Uso: fiducial.py ARQUIVO.cmnd SEMENTE EVENTOS
M_X: a maior massa invariante dos dois sistemas separados pelo maior gap de
rapidez entre as partículas do estado final (arXiv:1606.02625, resumo).
"""
import math
import sys

import pythia8

cmnd, seed, n_events = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
ECM = 13000.0
p = pythia8.Pythia("", True)
assert p.readFile(cmnd), "readFile falhou"
for s in (f"Beams:eCM = {ECM}", f"Random:seed = {seed}", "Next:numberCount = 0"):
    assert p.readString(s), s
assert p.init(), "init falhou"

def mass2(parts):
    e = px = py = pz = 0.0
    for q in parts:
        e += q.e(); px += q.px(); py += q.py(); pz += q.pz()
    return max(e * e - px * px - py * py - pz * pz, 0.0)

accepted = generated = 0
for _ in range(n_events):
    if not p.next():
        continue
    generated += 1
    fs = sorted((q for q in p.event if q.isFinal()), key=lambda q: q.y())
    ys = [q.y() for q in fs]
    k = max(range(len(fs) - 1), key=lambda j: ys[j + 1] - ys[j])
    m2 = max(mass2(fs[:k + 1]), mass2(fs[k + 1:]))
    if m2 / (ECM * ECM) > 1e-6:
        accepted += 1
info = p.infoPython()
print(f"FIDUCIAL cmnd={cmnd.rsplit('/', 1)[-1]} seed={seed} generated={generated} "
      f"accepted={accepted} sigmaGen_mb={info.sigmaGen():.6f} sigmaErr_mb={info.sigmaErr():.6f}")
