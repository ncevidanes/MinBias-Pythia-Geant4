# Auditoria de release do `master` depois do Ciclo 16

`scripts/audit_release.sh` foi executado em 2026-12-15, das 18:32 às 18:37,
no `master` `309dffe` (merge do PR 37, tag `cycle-16-gaps-11-12`), num
worktree limpo e com o `HEAD` igual a `origin/master`. É o primeiro `master`
com o `BuildInfo.hh` gerado no build (PR 16.1) e com
`minbias inspect --blocks` (PR 16.2).

| Etapa | Resultado |
|---|---|
| CTest | 40 testes, 0 falhas, 174,61 s |
| `audit_root.C` nos dois smokes | `AUDIT_RESULT=PASS`, esquema 4, 3 eventos, 40949 hits |
| `compare_root.C` entre os dois smokes | `COMPARE_RESULT=PASS` |
| Todas as etapas, inclusive a higiene do `git archive` | `A4_RESULT=PASS commit=309dffe5764810858f9fd16f18418359b0d705ba`, saída 0, 273 s |

Os smokes têm os mesmos 40949 hits da auditoria anterior, em `14248f8`
(`docs/cycle-15-reorganization/release-audit-14248f8.md`).

Log completo: `evidence/release-audit-309dffe/audit-release-master-309dffe.txt`.
Os caminhos locais aparecem como `<worktree>` e `<scratch>`.
