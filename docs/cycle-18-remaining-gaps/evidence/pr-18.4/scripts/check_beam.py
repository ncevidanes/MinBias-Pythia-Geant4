#!/usr/bin/env python3
"""Aceite do PR 18.4 com as chaves ligadas (criteria.txt, L1 a L3).

Uso: check_beam.py L.root L.log L0.root L0.log
"""
import math
import re
import sys

import numpy as np
import uproot

SIGMA = {"x": 0.0065, "y": 0.0065, "z": 33.0, "t": 0.15}
CENTRE = {"x": -0.75, "y": -0.62, "z": 3.0, "t": 0.5}
RHO = 0.5
ALPHA = 160e-6
SQRT_S = 14000.0

LINE = re.compile(
    r"\[BC (\d+)\] região luminosa: interação (\d+) vértice (\S+) (\S+) (\S+) mm "
    r"(\S+) ns beta (\S+)")

results = []


def info(name, ok, detail):
    print(f"INFO {'ok' if ok else 'DIFERE'} {name} (auxiliar, fora dos critérios): {detail}")


def check(name, ok, detail):
    results.append(ok)
    print(f"{'PASS' if ok else 'FAIL'} {name}: {detail}")


def read_log(path):
    rows = []
    with open(path, encoding="utf-8") as handle:
        for text in handle:
            match = LINE.search(text)
            if match:
                rows.append([float(v) for v in match.groups()])
    return np.array(rows)


def main():
    l_root, l_log, l0_root, l0_log = sys.argv[1:5]
    log = read_log(l_log)
    log0 = read_log(l0_log)
    n = len(log)
    print(f"N = {n} linhas no log de L, {len(log0)} no de L0")

    events = uproot.open(l_root)["events"].arrays(
        ["bcid", "n_interactions_generated"], library="np")
    generated = int(events["n_interactions_generated"].sum())
    bcids = sorted(set(int(b) for b in log[:, 0]))
    check("L1 contagem", n == generated and bcids == list(range(20)),
          f"N = {n}, soma de n_interactions_generated = {generated}, "
          f"BCIDs do log {bcids[0]} a {bcids[-1]} ({len(bcids)})")

    for column, axis in zip((2, 3, 4, 5), ("x", "y", "z", "t")):
        values = log[:, column]
        mean = values.mean()
        std = values.std(ddof=1)
        tol_mean = 3 * SIGMA[axis] / math.sqrt(n)
        tol_std = 3 * SIGMA[axis] / math.sqrt(2 * n)
        check(f"L1 média {axis}", abs(mean - CENTRE[axis]) <= tol_mean,
              f"{mean:.6g} contra {CENTRE[axis]}, |dif| = "
              f"{abs(mean - CENTRE[axis]):.3g}, tolerância {tol_mean:.3g}")
        check(f"L1 sigma {axis}", abs(std - SIGMA[axis]) <= tol_std,
              f"{std:.6g} contra {SIGMA[axis]}, |dif| = "
              f"{abs(std - SIGMA[axis]):.3g}, tolerância {tol_std:.3g}")

    r = np.corrcoef(log[:, 4], log[:, 5])[0, 1]
    tol_r = 3 * (1 - RHO**2) / math.sqrt(n)
    check("L2 correlação z-t", abs(r - RHO) <= tol_r,
          f"r = {r:.6g} contra {RHO}, |dif| = {abs(r - RHO):.3g}, "
          f"tolerância {tol_r:.3g}")

    betas = np.unique(log[:, 6])
    beta = float(betas[0])
    check("L3 beta", len(betas) == 1 and
          abs(beta / math.sin(ALPHA) - 1) <= 1e-7 and
          bool(np.all(log0[:, 6] == 0.0)),
          f"{len(betas)} valor(es) distinto(s), beta = {beta!r}, "
          f"beta/sin(alfa) - 1 = {beta / math.sin(ALPHA) - 1:.3g}, "
          f"L0 com beta 0 em {int(np.sum(log0[:, 6] == 0.0))} de {len(log0)}")
    info("vértices de L e L0 iguais",
          log.shape == log0.shape and np.array_equal(log[:, :6], log0[:, :6]),
          "bcid, interação e vértice linha a linha")

    keys = ["bcid", "subevent", "index", "pdg", "status", "is_final"]
    kin = ["px_gev", "py_gev", "pz_gev", "energy_gev",
           "x_prod_mm", "y_prod_mm", "z_prod_mm", "t_prod_mm_over_c"]
    g = uproot.open(l_root)["generator"].arrays(keys + kin, library="np")
    g0 = uproot.open(l0_root)["generator"].arrays(keys + kin, library="np")
    same_rows = len(g["bcid"]) == len(g0["bcid"]) and all(
        np.array_equal(g[k], g0[k]) for k in keys)
    check("L3 linhas da generator", same_rows,
          f"{len(g['bcid'])} linhas em L, {len(g0['bcid'])} em L0")
    if not same_rows:
        return finish()

    gamma = 1.0 / math.sqrt(1.0 - beta * beta)
    px0, py0, pz0, e0 = (g0[c] for c in kin[:4])
    expected = {
        "px_gev": px0,
        "py_gev": gamma * (py0 + beta * e0),
        "pz_gev": pz0,
        "energy_gev": gamma * (e0 + beta * py0),
    }
    worst = 0.0
    ok = True
    for column, value in expected.items():
        diff = np.abs(g[column] - value)
        tol = 1e-12 * np.abs(e0) + 1e-15
        ok = ok and bool(np.all(diff <= tol))
        worst = max(worst, float(np.max(diff / tol)))
    check("L3 momento por partícula", ok,
          f"maior |dif| / tolerância = {worst:.3g}")

    x0, y0, z0, t0 = (g0[c] for c in kin[4:])
    expected_v = {
        "x_prod_mm": x0,
        "y_prod_mm": gamma * (y0 + beta * t0),
        "z_prod_mm": z0,
        "t_prod_mm_over_c": gamma * (t0 + beta * y0),
    }
    worst = 0.0
    ok = True
    for column, value in expected_v.items():
        diff = np.abs(g[column] - value)
        tol = 1e-12 * (np.abs(y0) + np.abs(t0)) + 1e-15
        ok = ok and bool(np.all(diff <= tol))
        worst = max(worst, float(np.max(diff / tol)))
    check("L3 vértice de produção por partícula", ok,
          f"maior |dif| / tolerância = {worst:.3g}")

    final = g["is_final"] == 1
    target = (0.0, gamma * beta * SQRT_S, 0.0, gamma * SQRT_S)
    tol = 1e-8 * SQRT_S
    worst = 0.0
    count = 0
    pairs = sorted(set(zip(g["bcid"][final].tolist(),
                           g["subevent"][final].tolist())))
    order = np.lexsort((g["subevent"], g["bcid"]))
    bc_s = np.stack([g["bcid"][order], g["subevent"][order]], axis=1)
    starts = np.flatnonzero(np.r_[True, np.any(bc_s[1:] != bc_s[:-1], axis=1)])
    ends = np.r_[starts[1:], len(order)]
    for start, end in zip(starts, ends):
        rows = order[start:end]
        rows = rows[final[rows]]
        sums = [g[c][rows].sum() for c in kin[:4]]
        worst = max(worst, max(abs(s - t) for s, t in zip(sums, target)))
        count += 1
    check("L3 momento total por interação",
          worst <= tol and count == n and count == len(pairs),
          f"{count} interações, maior |dif| = {worst:.3g} GeV, "
          f"tolerância {tol:.3g} GeV")
    return finish()


def finish():
    print("CHECK_BEAM_RESULT=" + ("PASS" if all(results) else "FAIL"))
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
