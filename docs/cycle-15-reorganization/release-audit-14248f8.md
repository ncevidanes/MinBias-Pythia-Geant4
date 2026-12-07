# Auditoria de release do `master` depois do PR 15.7

`scripts/audit_release.sh` foi executado em 2026-12-06, das 22:33 às 22:37,
no `master` `14248f8` (merge do PR 15.7), no worktree de aceite limpo e com o
`HEAD` igual a `origin/master`. É o primeiro `master` que tem `--first-bcid` e
a revisão 1 do contrato do Ciclo 14.1.

| Etapa | Resultado |
|---|---|
| CTest | 38 testes, 0 falhas, 172,96 s |
| `audit_root.C` nos dois smokes | `AUDIT_RESULT=PASS`, esquema 4, 3 eventos, 40949 hits |
| `compare_root.C` entre os dois smokes | `COMPARE_RESULT=PASS` |
| Todas as etapas, inclusive a higiene do `git archive` | `A4_RESULT=PASS commit=14248f86c62dec6ad10820e0fa4e3385eb9bcdf1`, saída 0 |

Log completo: `evidence/release-audit-14248f8/audit-release-master-14248f8.txt`.
Os caminhos locais aparecem como `<worktree>` e `<disco>`.

A auditoria anterior, no `master` `305650d`, está registrada em `pr-15.7.md`.
