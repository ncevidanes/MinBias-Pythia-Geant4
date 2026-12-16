#!/usr/bin/env python3
"""Confere uma saída com mu_profile (P2) contra o perfil e contra o C2.

Uso: check_profile.py p2.root c2.root perfil.txt

- mu_configured igual ao μ do perfil em todos os BCs;
- BCs com μ = 0: zero interações pedidas e geradas, zero hits, energia 0;
- BCs com μ = 50: linha de events (fora de run e event) e hits daquele BCID
  idênticos aos do C2, rodado com --mu 50 sem perfil;
- os demais BCs: só registrados.
"""
import sys
import numpy as np
import uproot

p2, c2 = uproot.open(sys.argv[1]), uproot.open(sys.argv[2])
profile = {}
for line in open(sys.argv[3]):
    line = line.split("#")[0].split()
    if line:
        profile[int(line[0])] = float(line[1])

LOCAL = {"run", "event"}
def table(f, name):
    t = f[name]
    cols = [k for k in t.keys() if k not in LOCAL]
    return cols, t.arrays(cols, library="np")

ecols, ep = table(p2, "events")
_, ec = table(c2, "events")
hcols, hp = table(p2, "hits")
_, hc = table(c2, "hits")
failures = []
counts = {"zero": 0, "fifty": 0, "other": 0}

def hits_of(h, bcid):
    mask = h["bcid"] == bcid
    rows = np.stack([h[c][mask].astype(float) for c in hcols], axis=1)
    order = np.lexsort([rows[:, hcols.index(k)] for k in ("cell_id", "subevent")])
    return rows[order]

for i, bcid in enumerate(ep["bcid"]):
    mu = profile[int(bcid)]
    if ep["mu_configured"][i] != mu:
        failures.append(f"bcid {bcid}: mu_configured {ep['mu_configured'][i]} != {mu}")
    nhits = int(np.sum(hp["bcid"] == bcid))
    req, gen = int(ep["n_interactions_requested"][i]), int(ep["n_interactions_generated"][i])
    print(f"BC bcid={bcid} mu={mu:g} requested={req} generated={gen} hits={nhits} "
          f"edep_mev={ep['total_edep_mev'][i]:.6g}")
    if mu == 0.0:
        counts["zero"] += 1
        if req or gen or nhits or ep["total_edep_mev"][i] != 0.0:
            failures.append(f"bcid {bcid}: μ = 0 com interações ou hits")
    elif mu == 50.0:
        counts["fifty"] += 1
        j = np.flatnonzero(ec["bcid"] == bcid)
        if len(j) != 1:
            failures.append(f"bcid {bcid}: ausente do C2")
            continue
        j = j[0]
        for c in ecols:
            if ep[c][i] != ec[c][j]:
                failures.append(f"bcid {bcid}: events.{c} {ep[c][i]} != {ec[c][j]}")
        a, b = hits_of(hp, bcid), hits_of(hc, bcid)
        if a.shape != b.shape or not np.array_equal(a, b):
            failures.append(f"bcid {bcid}: hits diferentes do C2 ({a.shape} contra {b.shape})")
    else:
        counts["other"] += 1

print(f"PROFILE_CHECK bcs={len(ep['bcid'])} mu_zero={counts['zero']} "
      f"mu_50_vs_c2={counts['fifty']} other={counts['other']}")
for f in failures:
    print("[FAIL]", f)
print("PROFILE_CHECK_RESULT=" + ("PASS" if not failures else "FAIL"))
