#!/usr/bin/env python3
"""Emenda 2 do contrato do Ciclo 15: compara dois CSV byte a byte depois de remover uma coluna.

Uso: compare_csv_without_column.py a.csv b.csv coluna
Imprime CSV_RESULT=PASS se o cabecalho e todas as linhas coincidem fora da coluna dada, e
diz se a coluna existe e se difere.
"""
import csv, io, sys

def load(path):
    with open(path, newline="") as f:
        return list(csv.reader(f))

a, b, col = load(sys.argv[1]), load(sys.argv[2]), sys.argv[3]
if col not in a[0] or col not in b[0]:
    print(f"CSV_RESULT=FAIL coluna {col} ausente"); sys.exit(1)
ia, ib = a[0].index(col), b[0].index(col)
strip = lambda rows, i: [r[:i] + r[i + 1:] for r in rows]
same_rest = strip(a, ia) == strip(b, ib)
col_differs = [r[ia] for r in a[1:]] != [r[ib] for r in b[1:]]
print(f"linhas={len(a) - 1},{len(b) - 1} coluna_{col}_difere={col_differs}")
print("CSV_RESULT=" + ("PASS" if same_rest else "FAIL"))
sys.exit(0 if same_rest else 1)
