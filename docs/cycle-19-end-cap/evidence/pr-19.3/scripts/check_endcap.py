"""Critérios H7, H8, H9 e H10 do PR 19.3 (evidence/pr-19.3/criteria.txt).

Uso: check_endcap.py scan.csv map_plain.csv map_endcap.csv e1.root:eta ...
     --mb mb.root
"""
import csv
import sys
from collections import Counter, defaultdict

import ROOT  # noqa: E402

results = []


def check(label, ok, detail=""):
    results.append(ok)
    print(f"{'PASS' if ok else 'FAIL'}: {label} {detail}".rstrip())


def x0_checks(path):
    x0 = defaultdict(dict)
    for row in csv.DictReader(open(path)):
        x0[round(float(row["eta"]), 4)][row["sampling"]] = float(row["x0"])
    total = {eta: sum(v.get(s, 0.0) for s in ("EMEC1", "EMEC2", "EMEC3"))
             for eta, v in x0.items()}
    for eta in sorted(total):
        v = x0[eta]
        print(f"eta={eta:.2f} EMEC1={v.get('EMEC1', 0):.3f} "
              f"EMEC2={v.get('EMEC2', 0):.3f} EMEC3={v.get('EMEC3', 0):.3f} "
              f"total={total[eta]:.3f}")
    outer = [round(1.5 + 0.05 * i, 4) for i in range(19)] + [2.45]
    outer = sorted(set(outer))
    inner = [round(2.55 + 0.05 * i, 4) for i in range(13)]
    check("H7 eta=1,5 em [20,4; 27,6]", 20.4 <= total[1.5] <= 27.6,
          f"{total[1.5]:.3f}")
    check("H7 eta=2,45 em [32,3; 43,7]", 32.3 <= total[2.45] <= 43.7,
          f"{total[2.45]:.3f}")
    drops = [(a, b) for a, b in zip(outer, outer[1:])
             if total[b] < total[a] - 0.5]
    check("H7 roda externa sem queda maior que 0,5 X0", not drops, str(drops))
    bad = [e for e in inner if not 22.1 <= total[e] <= 41.4]
    check("H7 roda interna em [22,1; 41,4]", not bad, str(bad))
    drops = [(a, b) for a, b in zip(inner, inner[1:])
             if total[b] < total[a] - 0.5]
    check("H7 roda interna sem queda maior que 0,5 X0", not drops, str(drops))
    bad1 = [e for e in outer if e >= 1.6 - 1e-9
            and not 5.0 <= x0[e].get("EMEC1", 0) <= 7.0]
    bad12 = [e for e in outer if e >= 1.6 - 1e-9
             and not 22.5 <= x0[e].get("EMEC1", 0) + x0[e].get("EMEC2", 0)
             <= 25.5]
    badi = [e for e in inner if not 22.5 <= x0[e].get("EMEC1", 0) <= 25.5]
    check("H7 EMEC1 de 5 a 7 X0 (externa, 1,6 a 2,45)", not bad1, str(bad1))
    check("H7 EMEC1+EMEC2 de 22,5 a 25,5 X0 (externa)", not bad12, str(bad12))
    check("H7 EMEC1 de 22,5 a 25,5 X0 (interna)", not badi, str(badi))


def map_checks(plain_path, endcap_path):
    plain = list(csv.reader(open(plain_path)))[1:]
    endcap = list(csv.reader(open(endcap_path)))[1:]
    plain_ids = {r[0] for r in plain}
    check("H8 linhas do barril iguais",
          [r for r in endcap if r[0] in plain_ids] == plain)
    ids = [r[0] for r in endcap]
    check("H8 sem cell_id repetido", len(ids) == len(set(ids)))
    per = Counter(int(r[2]) for r in endcap if r[0] not in plain_ids)
    check("H8 1536 no presampler do end-cap", per[10] == 1536, str(per[10]))
    emec = per[11] + per[12] + per[13]
    check("H8 62208 no EMEC", emec == 62208, str(emec))
    return {int(i) for i in ids}


def hits(path):
    f = ROOT.TFile.Open(path)
    t = f.Get("hits")
    rows = []
    for h in t:
        rows.append((int(h.cell_id), int(h.subdetector), int(h.sampling),
                     float(h.edep_mev)))
    f.Close()
    return rows


def main(argv):
    scan, plain, endcap = argv[1:4]
    rest = argv[4:]
    mb = rest[rest.index("--mb") + 1]
    singles = rest[:rest.index("--mb")]
    x0_checks(scan)
    valid = map_checks(plain, endcap)
    missing = 0
    total_hits = 0
    for path in [s.split(":")[0] for s in singles] + [mb]:
        h = hits(path)
        total_hits += len(h)
        missing += sum(1 for row in h if row[0] not in valid)
    check("H9 todo cell_id no mapa --endcap", missing == 0,
          f"hits={total_hits} fora={missing}")
    for item in singles:
        path, eta = item.split(":")
        h = hits(path)
        energy = sum(r[3] for r in h)
        emec = sum(r[3] for r in h if r[1] == 2)
        fraction = emec / energy if energy > 0 else 0.0
        check(f"H10 eta={eta} fração no EMEC >= 0,95", fraction >= 0.95,
              f"{fraction:.5f} (EMEC {emec:.1f} de {energy:.1f} MeV)")
        if eta == "1.65":
            pse = sum(r[3] for r in h if r[2] == 10)
            check("H10 eta=1,65 presampler do end-cap > 0", pse > 0.0,
                  f"{pse:.3f} MeV")
    print("H7_H10_RESULT=" + ("PASS" if all(results) else "FAIL"))
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
