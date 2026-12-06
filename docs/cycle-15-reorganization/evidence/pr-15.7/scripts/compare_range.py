#!/usr/bin/env python3
"""Compara um arquivo com BCIDs [lo, hi) com as mesmas entradas de um ou mais arquivos de producao.

Generaliza compare_prefix.py (PR 15.2) para intervalos que nao comecam em zero e que podem
atravessar arquivos de producao (blocos). Arvores events e hits identicas bit a bit na ordem
de gravacao, com run e event excluidos (indices locais, como em GLOBAL_FIELDS do Ciclo 11).
Exige que, em cada arquivo de producao, as entradas com BCID em [lo, hi) sejam contiguas.
Uso: compare_range.py candidato.root producao1.root [producao2.root ...]
"""
import json, sys
import numpy as np
import uproot

LOCAL = {"run", "event"}
STEP = 1_000_000
cand = uproot.open(sys.argv[1])
prods = [uproot.open(p) for p in sys.argv[2:]]
report = {"candidate": sys.argv[1], "production": sys.argv[2:], "trees": {}}
ok = True

ev_bcid = cand["events"]["bcid"].array(library="np")
lo, hi = int(ev_bcid.min()), int(ev_bcid.max()) + 1
report["bcids"] = [lo, hi - 1]
report["candidate_bcids_contiguous"] = bool(
    np.array_equal(np.sort(ev_bcid.astype(np.int64)), np.arange(lo, hi)))
ok &= report["candidate_bcids_contiguous"]


def segments(tree_name):
    """(arquivo, inicio, fim) das entradas com BCID em [lo, hi), e se sao contiguas."""
    segs, contiguous = [], True
    for f in prods:
        t = f[tree_name]
        total = int(t.num_entries)
        idx = []
        for s in range(0, total, STEP):
            b = t["bcid"].array(entry_start=s, entry_stop=min(s + STEP, total), library="np")
            sel = np.nonzero((b >= lo) & (b < hi))[0]
            if sel.size:
                idx.append(sel + s)
        if idx:
            idx = np.concatenate(idx)
            start, stop = int(idx[0]), int(idx[-1]) + 1
            contiguous &= idx.size == stop - start
            segs.append((f, start, stop))
    return segs, contiguous


def read(segs, tree_name, branches, s, e):
    """Entradas [s, e) da concatenacao dos segmentos."""
    parts, offset = [], 0
    for f, a, b in segs:
        n = b - a
        if e > offset and s < offset + n:
            ls, le = max(s - offset, 0), min(e - offset, n)
            parts.append(f[tree_name].arrays(branches, entry_start=a + ls, entry_stop=a + le, library="np"))
        offset += n
    return {k: np.concatenate([p[k] for p in parts]) for k in branches}


for name in ("events", "hits"):
    ct = cand[name]
    segs, contiguous = segments(name)
    branches = [b for b in ct.keys() if b not in LOCAL]
    n = int(ct.num_entries)
    nprod = sum(b - a for _, a, b in segs)
    res = {
        "entries_candidate": n,
        "entries_production": nprod,
        "production_segments": [[f.file_path, a, b] for f, a, b in segs],
        "production_contiguous": bool(contiguous),
        "branch_sets_equal": all(list(ct.keys()) == list(f[name].keys()) for f in prods),
    }
    diff = []
    if n == nprod:
        for s in range(0, n, STEP):
            e = min(s + STEP, n)
            a = ct.arrays(branches, entry_start=s, entry_stop=e, library="np")
            b = read(segs, name, branches, s, e)
            for k in branches:
                if a[k].dtype != b[k].dtype or a[k].tobytes() != b[k].tobytes():
                    if k not in diff:
                        diff.append(k)
    res["differing_branches"] = diff
    res["equal"] = (res["branch_sets_equal"] and contiguous and n == nprod and not diff)
    ok &= res["equal"]
    report["trees"][name] = res

report["result"] = "PASS" if ok else "FAIL"
print(json.dumps(report, indent=2))
sys.exit(0 if ok else 1)
