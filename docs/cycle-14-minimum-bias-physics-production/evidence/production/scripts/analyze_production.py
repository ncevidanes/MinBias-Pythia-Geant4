#!/usr/bin/env python3
"""Producao Ciclo 14: resumo fisico por BC de todos os blocos, cobertura de BCID e mensagens do PYTHIA.

Uso: analyze_production.py <dir_producao>. Le block-NN.root (arvore events, via uproot) e logs/block-NN.log.
"""
import collections, json, math, re, sys
from pathlib import Path
import numpy as np
import uproot

d = Path(sys.argv[1])
cols = ["bcid", "n_interactions_requested", "n_interactions_generated",
        "generation_failures", "generator_particles", "transported_particles",
        "unknown_pdg_particles", "total_edep_mev", "unlineaged_steps",
        "segmentation_failures"]
blocks = sorted(d.glob("block-??.root"))
data = {c: [] for c in cols}
per_block = []
for p in blocks:
    a = uproot.open(p)["events"].arrays(cols, library="np")
    for c in cols:
        data[c].append(a[c].astype(float))
    per_block.append({"file": p.name, "bcs": int(len(a["bcid"])),
                      "bcid_min": int(a["bcid"].min()), "bcid_max": int(a["bcid"].max())})
data = {c: np.concatenate(v) for c, v in data.items()}

def stats(v):
    return {"n": int(len(v)), "mean": float(v.mean()), "var": float(v.var(ddof=1)),
            "sd": float(v.std(ddof=1)), "min": float(v.min()), "max": float(v.max()),
            "sum": float(v.sum())}

bc = np.sort(data["bcid"].astype(np.int64))
out = {"blocks": len(blocks), "bcs": int(len(bc)),
       "bcid_coverage": {"min": int(bc[0]), "max": int(bc[-1]),
                          "unique": int(len(np.unique(bc))),
                          "contiguous_0_2999": bool(np.array_equal(bc, np.arange(3000)))},
       "per_block": per_block,
       "summary": {c: stats(data[c]) for c in cols if c != "bcid"}}
n = data["n_interactions_requested"]; mu = 50.0; N = len(n)
out["poisson_mu50"] = {"mean": float(n.mean()), "var": float(n.var(ddof=1)),
                       "mean_pull": float((n.mean() - mu) / math.sqrt(mu / N)),
                       "dispersion_index": float(n.var(ddof=1) / n.mean()),
                       "dispersion_sigma": float(math.sqrt(2 / (N - 1))),
                       "dispersion_pull": float((n.var(ddof=1) / n.mean() - 1) / math.sqrt(2 / (N - 1)))}
out["interactions_generated_equals_requested"] = bool(np.array_equal(
    data["n_interactions_generated"], data["n_interactions_requested"]))
msgs = collections.Counter()
for p in sorted((d / "logs").glob("block-??.log")):
    for line in p.read_text(errors="replace").splitlines():
        m = re.search(r"PYTHIA (Error|Warning|Abort)[^:]*?in ([^:]+::[^:]+):", line)
        if m:
            msgs[f"{m.group(1)} {m.group(2)}"] += 1
out["pythia_messages_first_occurrence_lines"] = dict(msgs.most_common())
print(json.dumps(out, indent=2, sort_keys=True))
