#!/usr/bin/env python3
"""Lista as chaves de normalized_config que diferem entre dois ROOT.

Uso: normalized_config_diff.py a.root b.root chave1,chave2
PASS se o conjunto de chaves diferentes for exatamente o permitido.
"""
import json, sys
import uproot

def parse(path):
    v = uproot.open(path)["metadata"].arrays(["normalized_config"], library="np")["normalized_config"][0]
    text = v.decode() if isinstance(v, bytes) else str(v)
    out = {}
    for line in text.splitlines():
        key, _, value = line.partition("=")
        out[key.strip()] = value.strip()
    return out

a, b = parse(sys.argv[1]), parse(sys.argv[2])
allowed = set(sys.argv[3].split(",")) if len(sys.argv) > 3 and sys.argv[3] else set()
differ = sorted(k for k in a.keys() | b.keys() if a.get(k) != b.get(k))
rep = {"a": sys.argv[1], "b": sys.argv[2], "differing_keys": differ,
       "values": {k: [a.get(k), b.get(k)] for k in differ}, "expected": sorted(allowed)}
rep["NC_RESULT"] = "PASS" if set(differ) == allowed else "FAIL"
print(json.dumps(rep, indent=2))
