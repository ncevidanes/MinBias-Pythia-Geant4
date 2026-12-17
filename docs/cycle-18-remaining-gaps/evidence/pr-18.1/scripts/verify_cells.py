#!/usr/bin/env python3
"""Confere a saída de minbias cells contra os hits de entrada (PR 18.1).

Uso: verify_cells.py SAÍDA.root ENTRADA.root [ENTRADA.root ...]

Independente do macro: lê os hits com uproot em partes, agrupa por
(bcid, cell_id) com numpy e compara com a árvore cells linha a linha
(energia, média de tempo ponderada, primeiro tempo, número de hits e
índices). Confere também a soma de energia por BC, que cell_id é inteiro e
está no mapa, que todo hit cai em célula instrumentada, e o mapa: cell_id
único, 134144 células, 123008 instrumentadas.

Lê em fatias de BCS_PER_SLICE BCs para caber na memória: os hits de cada
entrada e a árvore cells estão ordenados por bcid (a conferência falha se
os hits não estiverem), e cada fatia de hits é comparada com a fatia
correspondente da saída.
"""
import sys

import numpy as np
import uproot

BCS_PER_SLICE = 10
INDEX = ("subdetector", "sampling", "side", "eta_index", "phi_index")
HIT_COLS = ["bcid", "cell_id", *INDEX, "edep_mev", "time_mean_ns",
            "time_first_ns"]

failures = []


def group(b, c, e, et, tf, n, idx_min, idx_max):
    """Reduz linhas por (bcid, cell_id). Devolve arrays agregados."""
    order = np.lexsort((c, b))
    b, c, e, et, tf, n = b[order], c[order], e[order], et[order], tf[order], n[order]
    idx_min = {k: v[order] for k, v in idx_min.items()}
    idx_max = {k: v[order] for k, v in idx_max.items()}
    new = np.ones(len(b), bool)
    new[1:] = (b[1:] != b[:-1]) | (c[1:] != c[:-1])
    s = np.flatnonzero(new)
    return (b[s], c[s], np.add.reduceat(e, s), np.add.reduceat(et, s),
            np.minimum.reduceat(tf, s), np.add.reduceat(n, s),
            {k: np.minimum.reduceat(v, s) for k, v in idx_min.items()},
            {k: np.maximum.reduceat(v, s) for k, v in idx_max.items()})


out = uproot.open(sys.argv[1])
cells_tree = out["cells"]
out_bcid = cells_tree["bcid"].array(library="np")
if np.any(np.diff(out_bcid) < 0):
    failures.append("saída fora de ordem de bcid")

m = out["cell_map"].arrays(["cell_id", "instrumented", *INDEX], library="np")
map_ids = m["cell_id"]
n_instr = int(m["instrumented"].sum())
print(f"mapa: células={len(map_ids)} instrumentadas={n_instr}")
if (len(np.unique(map_ids)) != len(map_ids) or len(map_ids) != 134144
        or n_instr != 123008 or np.any(np.diff(map_ids.astype(np.int64)) <= 0)):
    failures.append("mapa com contagem inesperada, fora de ordem ou cell_id repetido")

total_hits = total_rows = 0
unins_cells = set()
max_rel = {"edep_mev": 0.0, "time_mean_ns": 0.0, "time_first_ns": 0.0}
max_rel_bc = 0.0
map_i64 = map_ids.astype(np.int64)
for path in sys.argv[2:]:
    hits_tree = uproot.open(path)["hits"]
    hit_bcid = hits_tree["bcid"].array(library="np")
    if np.any(np.diff(hit_bcid) < 0):
        failures.append(f"hits fora de ordem de bcid em {path}; a conferência por fatias não se aplica")
        continue
    total_hits += len(hit_bcid)
    bcs = np.unique(hit_bcid)
    print(f"{path.rsplit('/', 1)[-1]}: bcid={bcs[0]}..{bcs[-1]} hits={len(hit_bcid)}")
    for k0 in range(0, len(bcs), BCS_PER_SLICE):
        first, last = bcs[k0], bcs[min(k0 + BCS_PER_SLICE, len(bcs)) - 1]
        a = int(np.searchsorted(hit_bcid, first, "left"))
        z = int(np.searchsorted(hit_bcid, last, "right"))
        h = hits_tree.arrays(HIT_COLS, entry_start=a, entry_stop=z, library="np")
        cell = h["cell_id"]
        if not np.all(np.floor(cell) == cell):
            failures.append(f"cell_id não inteiro em {path}")
        idx = {k: h[k].astype(np.int32) for k in INDEX}
        e0 = h["edep_mev"]
        b, c, e, et, tf, n, mins, maxs = group(
            h["bcid"].astype(np.int64), cell.astype(np.int64), e0,
            e0 * h["time_mean_ns"], h["time_first_ns"],
            np.ones(len(e0), np.int64), idx, idx)
        del h
        for k in INDEX:
            if np.any(mins[k] != maxs[k]):
                failures.append(f"{k} varia dentro de uma célula em {path}")
        lo = int(np.searchsorted(out_bcid, first, "left"))
        hi = int(np.searchsorted(out_bcid, last, "right"))
        total_rows += hi - lo
        if hi - lo != len(b):
            failures.append(f"número de linhas difere nos BCs {first}..{last}")
            continue
        got = cells_tree.arrays(entry_start=lo, entry_stop=hi, library="np")
        for k, v in (("bcid", b), ("cell_id", c), ("n_hits", n)):
            if not np.array_equal(got[k].astype(np.int64), v):
                failures.append(f"{k} difere nos BCs {first}..{last}")
        for k in INDEX:
            if not np.array_equal(got[k].astype(np.int64), mins[k].astype(np.int64)):
                failures.append(f"{k} difere nos BCs {first}..{last}")
        for k, v in (("edep_mev", e), ("time_mean_ns", et / e),
                     ("time_first_ns", tf)):
            rel = float((np.abs(got[k] - v) / np.maximum(np.abs(v), 1e-300)).max())
            max_rel[k] = max(max_rel[k], rel)
        ub, inv = np.unique(b, return_inverse=True)
        s_in = np.bincount(inv, weights=e)
        s_out = np.bincount(inv, weights=got["edep_mev"])
        max_rel_bc = max(max_rel_bc, float((np.abs(s_out - s_in) / s_in).max()))
        uc = np.unique(c)
        pos = np.searchsorted(map_i64, uc)
        ok = (pos < len(map_i64)) & (map_i64[np.minimum(pos, len(map_i64) - 1)] == uc)
        if not ok.all():
            failures.append(f"cell_id fora do mapa nos BCs {first}..{last}")
        else:
            unins_cells.update(uc[~m["instrumented"][pos]].tolist())
        del got
    del hit_bcid

print(f"hits={total_hits} linhas_saida_conferidas={total_rows} linhas_saida_total={len(out_bcid)}")
if total_rows != len(out_bcid):
    failures.append("a saída tem linhas fora dos BCs das entradas")
for k, v in max_rel.items():
    print(f"{k}: diferença relativa máxima {v:.3g}")
print(f"soma por BC: diferença relativa máxima {max_rel_bc:.3g}")
if max_rel["time_first_ns"] != 0.0:
    failures.append("time_first_ns difere")
if max_rel["edep_mev"] > 1e-12 or max_rel["time_mean_ns"] > 1e-12:
    failures.append("energia ou tempo médio diferem além de 1e-12")
if max_rel_bc > 1e-12:
    failures.append("soma de energia por BC difere além de 1e-12")
print(f"células com hit fora do volume instrumentado: {len(unins_cells)}")
if unins_cells:
    failures.append("hit em célula não instrumentada")
meta = out["cells_metadata"].arrays(library="np")
print("metadata: bcs={} bcs_with_deposit={} hits_read={} hits_in_uninstrumented_cells={}".format(
    int(meta["bcs"][0]), int(meta["bcs_with_deposit"][0]), int(meta["hits_read"][0]),
    int(meta["hits_in_uninstrumented_cells"][0])))
if int(meta["hits_read"][0]) != total_hits:
    failures.append("hits_read difere")
for f in failures:
    print("[FAIL]", f)
print("VERIFY_CELLS_RESULT=" + ("PASS" if not failures else "FAIL"))
sys.exit(1 if failures else 0)
