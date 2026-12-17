#!/usr/bin/env python3
"""Critérios W1 e W2 do PR 18.3 (evidence/pr-18.3/criteria.txt).

Uso: check_window.py c2.root w1.root w1.log w2.root w2.log
"""
import re
import sys

import numpy as np
import uproot

c2_path, w1_path, w1_log, w2_path, w2_log = sys.argv[1:6]
LO, HI = 0.0, 25.0
LINE = re.compile(r"\[BC (\d+)\] janela de tempo: descartados (\S+) MeV em (\d+) passos")


def discards(log):
    out = {}
    with open(log, encoding="utf-8") as f:
        for line in f:
            m = LINE.search(line)
            if m:
                bc = int(m.group(1))
                if bc in out:
                    raise SystemExit(f"BC {bc} repetido em {log}")
                out[bc] = (float(m.group(2)), int(m.group(3)))
    return out


def events(path):
    t = uproot.open(path)["events"].arrays(library="np")
    order = np.argsort(t["bcid"])
    return {k: v[order] for k, v in t.items()}


results = []


def check(name, ok, detail=""):
    results.append(ok)
    print(f"{'PASS' if ok else 'FAIL'} {name}{': ' + detail if detail else ''}")


c2 = events(c2_path)
bcids = [int(b) for b in c2["bcid"]]
check("C2 de B tem 20 BCs, 0 a 19", bcids == list(range(20)), str(bcids))

# W1: log com 0 descartado em todo BC (a comparação do ROOT fica em compare.txt).
d1 = discards(w1_log)
check("W1: log com uma linha por BC", sorted(d1) == bcids, str(sorted(d1)))
check("W1: 0 MeV e 0 passos descartados em todos os BCs",
      all(v == (0.0, 0) for v in d1.values()),
      str({k: v for k, v in d1.items() if v != (0.0, 0)}))

# W2
w2 = events(w2_path)
check("W2: mesmos BCIDs", list(w2["bcid"]) == list(c2["bcid"]))
for col in ("n_interactions_requested", "n_interactions_generated", "mu_configured"):
    check(f"W2: {col} igual ao C2", np.array_equal(w2[col], c2[col]))

hits = uproot.open(w2_path)["hits"].arrays(["time_first_ns", "time_mean_ns"], library="np")
for col in ("time_first_ns", "time_mean_ns"):
    v = hits[col]
    outside = int(np.count_nonzero((v < LO) | (v > HI)))
    check(f"W2: nenhum hit com {col} fora de [0, 25]", outside == 0,
          f"{outside} fora; min {v.min():.17g}, max {v.max():.17g}, n = {len(v)}")

ga = uproot.open(c2_path)["generator"]
gb = uproot.open(w2_path)["generator"]
cols = [k for k in ga.keys() if k not in ("run", "event")]
xa, xb = ga.arrays(cols, library="np"), gb.arrays(cols, library="np")
oa = np.lexsort([xa["bcid"], xa["subevent"], xa["index"]][::-1])
ob = np.lexsort([xb["bcid"], xb["subevent"], xb["index"]][::-1])
diff = [k for k in cols if xa[k][oa].tobytes() != xb[k][ob].tobytes()]
check("W2: tabela generator igual ao C2", ga.num_entries == gb.num_entries and not diff, str(diff))

e_c2, e_w2 = c2["total_edep_mev"], w2["total_edep_mev"]
check("W2: energia por BC menor ou igual à do C2 em todos os BCs",
      bool(np.all(e_w2 <= e_c2)))
d2 = discards(w2_log)
check("W2: log com uma linha por BC", sorted(d2) == bcids, str(sorted(d2)))
disc = np.array([d2[b][0] for b in bcids])
check("W2: energia descartada maior que zero em pelo menos um BC",
      bool(np.any(disc > 0)), f"{int(np.count_nonzero(disc > 0))} de {len(bcids)} BCs")
rel = np.abs((e_c2 - e_w2) - disc) / np.maximum(e_c2, 1e-300)
check("W2: E(C2) - E(W2) igual ao descartado do log, 1e-6 relativo",
      bool(np.all(rel <= 1e-6)), f"maior desvio relativo {rel.max():.3g}")

print()
print("bcid  E_C2_MeV  E_W2_MeV  descartado_MeV  passos  fração_descartada")
for i, b in enumerate(bcids):
    print(f"{b:4d}  {e_c2[i]:.6f}  {e_w2[i]:.6f}  {disc[i]:.6f}  {d2[b][1]}  "
          f"{disc[i] / e_c2[i] if e_c2[i] else 0:.6f}")
print(f"total  {e_c2.sum():.6f}  {e_w2.sum():.6f}  {disc.sum():.6f}  "
      f"fração {disc.sum() / e_c2.sum():.6f}")
print()
print("WINDOW_CHECK_RESULT=" + ("PASS" if all(results) else "FAIL"))
