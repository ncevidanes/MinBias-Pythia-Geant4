#!/usr/bin/env python3
"""Compara dois ROOT indexando pelas chaves globais, como o comparador do Ciclo 11.

events por bcid; hits por (bcid, subevent, cell_id); generator por todas as colunas. run e event
excluidos (indices locais). metadata comparada fora das exclusoes dadas; se normalized_config
estiver excluido, ele ainda precisa coincidir depois de remover a linha threads. Para C3 (threads = 2), em que
a ordem de gravacao depende do escalonamento das threads. Uso: compare_keyed.py a.root b.root excl1,excl2
"""
import json, sys
import numpy as np
import uproot

a, b = uproot.open(sys.argv[1]), uproot.open(sys.argv[2])
excl = set(sys.argv[3].split(",")) if len(sys.argv) > 3 and sys.argv[3] else set()
LOCAL = {"run", "event"}
KEYS = {"events": ["bcid"], "hits": ["bcid", "subevent", "cell_id"]}
rep = {"a": sys.argv[1], "b": sys.argv[2], "metadata_excluded": sorted(excl), "trees": {}}
ok = True
for name in ("events", "hits", "generator"):
    ta, tb = a[name], b[name]
    br = [k for k in ta.keys() if k not in LOCAL]
    xa, xb = ta.arrays(br, library="np"), tb.arrays(br, library="np")
    n = len(xa[br[0]]) if br else 0
    res = {"entries": [int(ta.num_entries), int(tb.num_entries)], "same_branches": ta.keys() == tb.keys()}
    keys = KEYS.get(name, br)
    if n and ta.num_entries == tb.num_entries:
        oa = np.lexsort([xa[k] for k in reversed(keys)])
        ob = np.lexsort([xb[k] for k in reversed(keys)])
        ka = np.stack([xa[k][oa] for k in keys], axis=1)
        res["unique_keys"] = bool(len(np.unique(ka, axis=0)) == n)
        diff = [k for k in br if xa[k][oa].tobytes() != xb[k][ob].tobytes()]
        res["order_identical"] = bool(np.array_equal(oa, ob))
    else:
        diff = [] if ta.num_entries == tb.num_entries == 0 else ["<entries>"]
    res["differing_branches"] = diff
    res["equal"] = res["same_branches"] and not diff
    ok &= res["equal"]
    rep["trees"][name] = res
ma = {k: v[0] for k, v in a["metadata"].arrays(library="np").items()}
mb = {k: v[0] for k, v in b["metadata"].arrays(library="np").items()}
md = sorted(k for k in ma if k not in excl and str(ma[k]) != str(mb.get(k)))
rep["metadata_differences"] = md
if "normalized_config" in excl:
    # Emenda 1 do contrato: normalized_config precisa coincidir fora da linha threads.
    def strip_threads(v):
        text = v.decode() if isinstance(v, bytes) else str(v)
        return [l for l in text.splitlines() if l.split("=")[0].strip() != "threads"]
    same = strip_threads(ma["normalized_config"]) == strip_threads(mb["normalized_config"])
    rep["normalized_config_equal_without_threads"] = same
    ok &= same
ok &= not md
rep["KEYED_RESULT"] = "PASS" if ok else "FAIL"
print(json.dumps(rep, indent=2))
