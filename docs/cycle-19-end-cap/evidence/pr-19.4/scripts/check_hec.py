"""Critérios I7, I8, I9 e I10 do PR 19.4 (evidence/pr-19.4/criteria.txt).

Uso: check_hec.py scan.csv scan_19_3.csv map_plain_B.csv map_endcap_A.csv
     map_endcap_B.csv arquivo.root:tipo:eta ... --mb mb.root
"""
import csv
import sys
from collections import Counter, defaultdict

import ROOT  # noqa: E402

results = []
HEC = ("HEC1", "HEC2", "HEC3", "HEC4")
EMEC = ("EMEC1", "EMEC2", "EMEC3")


def check(label, ok, detail=""):
    results.append(ok)
    print(f"{'PASS' if ok else 'FAIL'}: {label} {detail}".rstrip())


def read_scan(path):
    table = defaultdict(dict)
    for row in csv.DictReader(open(path)):
        table[round(float(row["eta"]), 4)][row["sampling"]] = (
            float(row["x0"]), float(row["lambda"]))
    return table


def material_checks(path, reference_path):
    scan = read_scan(path)
    reference = read_scan(reference_path)
    for eta in sorted(scan):
        v = scan[eta]
        lam = [v.get(s, (0.0, 0.0))[1] for s in HEC]
        print(f"eta={eta:.2f} " + " ".join(
            f"{s}={x:.3f}" for s, x in zip(HEC, lam)) +
            f" HEC_lambda={sum(lam):.3f}")
    points = [2.0, 2.2, 2.4, 2.6, 2.8]
    bad = [(e, round(sum(scan[e].get(s, (0, 0))[1] for s in HEC), 3))
           for e in points
           if not 8.3 <= sum(scan[e].get(s, (0, 0))[1] for s in HEC) <= 11.3]
    check("I7 HEC de 8,3 a 11,3 lambda em 2,0 a 2,8", not bad, str(bad))
    empty = [(e, s) for e in points for s in HEC
             if not scan[e].get(s, (0, 0))[1] > 0.0]
    check("I7 cada seção do HEC com lambda > 0", not empty, str(empty))
    diffs = []
    for eta, v in reference.items():
        for s in EMEC:
            a = v.get(s, (0.0, 0.0))[0]
            b = scan.get(eta, {}).get(s, (0.0, 0.0))[0]
            if eta not in scan or abs(a - b) > 0.001:
                diffs.append((eta, s, a, b))
    check("I7 X0 do EMEC igual ao do aceite do PR 19.3",
          not diffs and len(reference) > 0,
          f"pontos={len(reference)} diferenças={diffs[:5]}")


def map_checks(plain_path, endcap_a_path, endcap_b_path):
    plain = list(csv.reader(open(plain_path)))[1:]
    endcap_a = list(csv.reader(open(endcap_a_path)))[1:]
    endcap_b = list(csv.reader(open(endcap_b_path)))[1:]
    plain_ids = {r[0] for r in plain}
    check("I8 linhas do barril iguais",
          [r for r in endcap_b if r[0] in plain_ids] == plain)
    old_a = [r for r in endcap_a if r[0] not in plain_ids]
    old_b = [r for r in endcap_b
             if r[0] not in plain_ids and 10 <= int(r[2]) <= 13]
    check("I8 amostradores 10 a 13 iguais aos de A", old_a == old_b,
          f"A={len(old_a)} B={len(old_b)}")
    ids = [r[0] for r in endcap_b]
    check("I8 sem cell_id repetido", len(ids) == len(set(ids)))
    per = Counter(int(r[2]) for r in endcap_b if r[0] not in plain_ids)
    hec = {s: per[s] for s in (14, 15, 16, 17)}
    check("I8 1536, 1472, 1408 e 1280 no HEC",
          hec == {14: 1536, 15: 1472, 16: 1408, 17: 1280}, str(hec))
    check("I8 5696 no HEC", sum(hec.values()) == 5696, str(sum(hec.values())))
    check("I8 subdetector 3 no HEC",
          all(r[1] == "3" for r in endcap_b if int(r[2]) >= 14))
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
    scan, reference, plain, endcap_a, endcap_b = argv[1:6]
    rest = argv[6:]
    mb = rest[rest.index("--mb") + 1]
    singles = rest[:rest.index("--mb")]
    material_checks(scan, reference)
    valid = map_checks(plain, endcap_a, endcap_b)
    missing = 0
    total_hits = 0
    for path in [s.split(":")[0] for s in singles] + [mb]:
        h = hits(path)
        total_hits += len(h)
        missing += sum(1 for row in h if row[0] not in valid)
    check("I9 todo cell_id no mapa --endcap", missing == 0,
          f"hits={total_hits} fora={missing}")
    for item in singles:
        path, kind, eta = item.split(":")
        h = hits(path)
        energy = sum(r[3] for r in h)
        emec = sum(r[3] for r in h if r[1] == 2)
        hec = sum(r[3] for r in h if r[1] == 3)
        hec1 = sum(r[3] for r in h if r[2] == 14)
        per = {s: round(sum(r[3] for r in h if r[2] == s), 1)
               for s in range(10, 18)}
        print(f"{kind} eta={eta} energia visível {energy:.1f} MeV, por "
              f"amostrador {per}")
        if kind == "e":
            fraction = emec / energy if energy > 0 else 0.0
            check(f"I10 elétron eta={eta} fração no EMEC >= 0,95",
                  fraction >= 0.95, f"{fraction:.5f}")
        else:
            fraction = (emec + hec) / energy if energy > 0 else 0.0
            check(f"I10 píon eta={eta} fração no EMEC + HEC >= 0,90",
                  fraction >= 0.90,
                  f"{fraction:.5f} (HEC {hec:.1f} de {energy:.1f} MeV)")
            check(f"I10 píon eta={eta} HEC1 e HEC > 0",
                  hec1 > 0.0 and hec > 0.0,
                  f"HEC1 {hec1:.1f} MeV, HEC {hec:.1f} MeV")
    print("I7_I10_RESULT=" + ("PASS" if all(results) else "FAIL"))
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
