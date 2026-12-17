#!/usr/bin/env python3
"""Comparação Monash contra A3 no simulador (PR 18.2, C3), sem critério sobre o valor.

Uso: compare.py MONASH.root [...] -- A3.root [...]
"""
import sys

import numpy as np
import pythia8
import uproot

pdt = pythia8.Pythia("", False).particleData
charge_cache = {}

def charged(pdg):
    out = np.empty(len(pdg), bool)
    for i, c in enumerate(pdg):
        if c not in charge_cache:
            charge_cache[c] = pdt.charge(int(c)) != 0
        out[i] = charge_cache[c]
    return out

def stats(files):
    ev = [uproot.open(f)["events"].arrays(["bcid", "n_interactions_generated", "total_edep_mev"], library="np") for f in files]
    bcid = np.concatenate([e["bcid"] for e in ev])
    nint = np.concatenate([e["n_interactions_generated"] for e in ev]).astype(float)
    edep = np.concatenate([e["total_edep_mev"] for e in ev])
    nfin = nch = nch_acc = 0
    eta_hist = np.zeros(36)
    for f in files:
        g = uproot.open(f)["generator"].arrays(["pdg", "is_final", "eta"], library="np")
        fin = g["is_final"].astype(bool)
        ch = charged(g["pdg"][fin])
        eta = g["eta"][fin][ch]
        nfin += fin.sum(); nch += ch.sum()
        acc = np.abs(eta) < 1.8
        nch_acc += acc.sum()
        eta_hist += np.histogram(eta, bins=36, range=(-1.8, 1.8))[0]
    n = nint.sum()
    return dict(bcs=len(bcid), interactions=int(n), final_per_int=nfin / n,
                charged_per_int=nch / n, dnch_deta_acc=nch_acc / n / 3.6,
                edep_per_bc_gev=edep.mean() / 1e3, edep_per_bc_sd_gev=edep.std(ddof=1) / 1e3,
                edep_per_int_gev=edep.sum() / n / 1e3, eta_hist=eta_hist / n / 0.1)

i = sys.argv.index("--")
m, a = stats(sys.argv[1:i]), stats(sys.argv[i + 1:])
print(f"{'grandeza':28s} {'Monash':>12s} {'A3':>12s} {'A3/Monash':>10s}")
for k in ("bcs", "interactions", "final_per_int", "charged_per_int", "dnch_deta_acc",
          "edep_per_bc_gev", "edep_per_bc_sd_gev", "edep_per_int_gev"):
    r = a[k] / m[k] if m[k] else float("nan")
    print(f"{k:28s} {m[k]:12.4f} {a[k]:12.4f} {r:10.4f}")
print("dNch/deta por interação, bins de 0,1 em eta de -1,8 a 1,8 (Monash; A3):")
for lo, x, y in zip(np.arange(-1.8, 1.8, 0.1), m["eta_hist"], a["eta_hist"]):
    print(f"  {lo:+.1f} {x:8.4f} {y:8.4f}")
