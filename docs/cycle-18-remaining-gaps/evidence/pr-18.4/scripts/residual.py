"""Resíduo de conservação de momento por interação, partículas finais, em L0 e L."""
import sys, numpy as np, uproot
for label, path, target in (("L0", sys.argv[1], None), ("L", sys.argv[2], "boost")):
    g = uproot.open(path)["generator"].arrays(["bcid","subevent","is_final","px_gev","py_gev","pz_gev","energy_gev"], library="np")
    f = g["is_final"] == 1
    key = g["bcid"][f].astype(np.int64) * 1000 + g["subevent"][f]
    uniq, inv = np.unique(key, return_inverse=True)
    sums = {c: np.bincount(inv, weights=g[c][f]) for c in ("px_gev","py_gev","pz_gev","energy_gev")}
    beta = 0.00015999999788002627 if target else 0.0
    gam = 1/np.sqrt(1-beta**2)
    exp = {"px_gev": 0.0, "py_gev": gam*beta*14000.0, "pz_gev": 0.0, "energy_gev": gam*14000.0}
    dev = np.max(np.abs(np.stack([sums[c]-exp[c] for c in exp])), axis=0)
    worst = np.argsort(dev)[-3:][::-1]
    print(f"{label}: {len(uniq)} interações; |dif| máx {dev.max():.3g} GeV; mediana {np.median(dev):.3g}; acima de 1.4e-4 GeV: {(dev>1.4e-4).sum()}")
    for w in worst:
        print(f"   bcid {uniq[w]//1000} sub {uniq[w]%1000}: " + " ".join(f"{c}={sums[c][w]-exp[c]:+.3g}" for c in exp))
