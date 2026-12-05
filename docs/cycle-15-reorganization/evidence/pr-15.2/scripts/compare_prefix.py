#!/usr/bin/env python3
"""Compara um arquivo de N BCs (BCID 0 a N-1) com as N primeiras entradas de um arquivo de producao.

Decisao D4 do plano: subconjunto de BCIDs refeito contra a producao nominal. Arvores events e hits
identicas bit a bit na ordem de gravacao, com run e event excluidos (indices locais, como em
GLOBAL_FIELDS do Ciclo 11). Uso: compare_prefix.py candidato.root producao.root
"""
import json, sys
import numpy as np
import uproot

LOCAL = {"run", "event"}
cand, prod = uproot.open(sys.argv[1]), uproot.open(sys.argv[2])
report = {"candidate": sys.argv[1], "production": sys.argv[2], "trees": {}}
ok = True
ne = int(cand["events"].num_entries)
ev_bcid = cand["events"]["bcid"].array(library="np")
report["bcids"] = [int(ev_bcid.min()), int(ev_bcid.max())] if ne else []
for name in ("events", "hits"):
    ct, pt = cand[name], prod[name]
    branches = [b for b in ct.keys() if b not in LOCAL]
    n = int(ct.num_entries)
    res = {"entries_candidate": n, "branch_sets_equal": list(ct.keys()) == list(pt.keys())}
    if name == "hits" and n < pt.num_entries:
        nxt = pt["bcid"].array(entry_start=n, entry_stop=n + 1, library="np")
        res["next_production_bcid"] = float(nxt[0])
        res["boundary_ok"] = bool(nxt[0] >= ne)
    diff = []
    step = 1_000_000
    for s in range(0, n, step):
        e = min(s + step, n)
        a = ct.arrays(branches, entry_start=s, entry_stop=e, library="np")
        b = pt.arrays(branches, entry_start=s, entry_stop=e, library="np")
        for k in branches:
            if a[k].dtype != b[k].dtype or a[k].tobytes() != b[k].tobytes():
                if k not in diff:
                    diff.append(k)
    res["differing_branches"] = diff
    res["equal"] = res["branch_sets_equal"] and not diff and res.get("boundary_ok", True)
    ok &= res["equal"]
    report["trees"][name] = res
report["PREFIX_RESULT"] = "PASS" if ok else "FAIL"
print(json.dumps(report, indent=2))
