"""Fechamento da calibração: lê os arquivos calibrados por minbias calibrate.

Independente de calibration_response.C: soma edep_calibrated_mev por evento
(eventos sem hit contam zero), confere edep_calibrated_mev = edep_mev * c por
linha e compara a média com a energia cinética do feixe.
"""
import math, re, sys
from pathlib import Path
import ROOT

table, closure_dir, campaign_dir = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
consts = {}
for line in table.read_text().splitlines():
    if line.startswith("#") or line.startswith("subdetector"):
        continue
    sd, _, c, _ = line.split(",")
    consts[int(sd)] = float(c)

rows = []
worst_row = 0.0
for path in sorted(closure_dir.glob("p*.cal.root")):
    m = re.match(r"p(\d+)_e(\d+)_eta(\d+\.\d+)\.cal\.root$", path.name)
    pdg, e_gev, eta = int(m[1]), float(m[2]), float(m[3])
    f = ROOT.TFile.Open(str(path))
    meta = f.Get("calibration_metadata"); meta.GetEntry(0)
    assert abs(meta.lar_constant - consts[0]) < 1e-12 and abs(meta.tile_constant - consts[1]) < 1e-12
    sums = {}
    src = ROOT.TFile.Open(str(campaign_dir / path.name.replace(".cal.root", ".root")))
    for e in src.Get("events"):
        sums[e.bcid] = 0.0
    src.Close()
    hits = f.Get("hits")
    for h in hits:
        c = consts[h.subdetector]
        ref = h.edep_mev * c
        if ref != 0:
            worst_row = max(worst_row, abs(h.edep_calibrated_mev - ref) / abs(ref))
        sums[h.bcid] += h.edep_calibrated_mev
    f.Close()
    vals = list(sums.values()); n = len(vals)
    mean = sum(vals) / n
    sd = math.sqrt(sum((v - mean) ** 2 for v in vals) / (n - 1))
    e_mev = e_gev * 1000.0
    rows.append((pdg, e_gev, eta, n, mean / e_mev, sd / math.sqrt(n) / e_mev))

print("pdg,energy_gev,eta,events,response,stat")
for r in rows:
    print(f"{r[0]},{r[1]:g},{r[2]:g},{r[3]},{r[4]:.5f},{r[5]:.5f}")
el = [r for r in rows if r[0] == 11]
pi10 = [r for r in rows if r[0] == 211 and r[1] == 10]
def avg(rs):
    m = sum(r[4] for r in rs) / len(rs)
    s = math.sqrt(sum(r[5] ** 2 for r in rs)) / len(rs)
    return m, s
me, se = avg(el); mp, sp = avg(pi10)
import csv
pts = [x for x in csv.DictReader(open(sys.argv[4])) if x["pdg"] == "11"]
expected = sum((consts[0] * float(x["mean_lar_mev"]) + consts[1] * float(x["mean_tile_mev"]))
               / (float(x["energy_gev"]) * 1000) for x in pts) / len(pts)
print(f"CLOSURE_ELECTRON_EXPECTED from_points={expected:.6f} diff={me-expected:.2e}")
print(f"CLOSURE_ROW max_rel_diff={worst_row:.3g}")
print(f"CLOSURE_ELECTRON mean_response={me:.5f} stat={se:.5f} max_dev={max(abs(r[4]-1) for r in el):.4f} points={len(el)}")
print(f"CLOSURE_PION10 mean_response={mp:.5f} stat={sp:.5f} pull={(mp-1)/sp:.2f} points={len(pi10)}")
ok = worst_row < 1e-12 and abs(mp - 1) < 2 * sp and abs(me - expected) < 1e-5
print("CLOSURE_RESULT=" + ("PASS" if ok else "FAIL"))
