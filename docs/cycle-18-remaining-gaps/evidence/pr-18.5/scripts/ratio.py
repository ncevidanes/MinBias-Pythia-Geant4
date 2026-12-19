"""M5 do PR 18.5: razão das constantes com material pelas sem material."""
import csv
import sys


def table(path):
    return {r["subdetector"]: r for r in csv.DictReader(
        line for line in open(path) if not line.startswith("#"))}


def points(path):
    return {(r["pdg"], r["energy_gev"], r["eta"]): r for r in csv.DictReader(
        line for line in open(path) if not line.startswith("#"))}


base, mat, base_pts, mat_pts = sys.argv[1:5]
b, m = table(base), table(mat)
for sub, name in (("0", "LAr"), ("1", "Tile")):
    cb, cm = float(b[sub]["constant"]), float(m[sub]["constant"])
    sb, sm = float(b[sub]["stat_uncertainty"]), float(m[sub]["stat_uncertainty"])
    r = cm / cb
    print(f"RATIO_{name.upper()} sem={cb:.6f}+-{sb:.6f} com={cm:.6f}+-{sm:.6f} "
          f"razao={r:.4f}+-{r * ((sb / cb) ** 2 + (sm / cm) ** 2) ** 0.5:.4f}")
print("pdg,energy_gev,eta,c_sem,c_com,razao")
pb, pm = points(base_pts), points(mat_pts)
key = lambda k: (int(k[0]), float(k[1]), float(k[2]))
for k in sorted(pb, key=key):
    cb, cm = float(pb[k]["constant"]), float(pm[k]["constant"])
    print(f"{k[0]},{k[1]},{k[2]},{cb:.6f},{cm:.6f},{cm / cb:.4f}")
