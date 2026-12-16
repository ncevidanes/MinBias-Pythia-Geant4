# Auditoria de release do `master` depois do Ciclo 17

`scripts/audit_release.sh` foi executado em 2026-12-16, das 14:52 às 14:58,
no `master` `3496d7b` (merge do PR 44, revisão 2 do contrato), num worktree
limpo e com o `HEAD` igual a `origin/master`. É o primeiro `master` com as
quatro lacunas do Ciclo 17 resolvidas e com o gate da revisão 2 fechado.
O PR 17.6, que traz este registro, só muda documentação.

| Etapa | Resultado |
|---|---|
| CTest | 43 testes, 0 falhas, 254,72 s |
| `audit_root.C` nos dois smokes | `AUDIT_RESULT=PASS`, esquema 4, 3 eventos, 40949 hits |
| `compare_root.C` entre os dois smokes | `COMPARE_RESULT=PASS` |
| Todas as etapas, inclusive a higiene do `git archive` | `A4_RESULT=PASS commit=3496d7b76fb36f4e2f63808abd2a25977d646677`, saída 0, cerca de 6 min |

Os smokes têm os mesmos 40949 hits das auditorias de `14248f8` e `309dffe`.
O `describe` é `cycle-16-gaps-11-12-23-g3496d7b`: o Ciclo 17 ainda não tem
tag.

Log completo: `evidence/release-audit-3496d7b/audit-release-master-3496d7b.txt`.
Os caminhos locais aparecem como `<worktree>` e `<home>`.
