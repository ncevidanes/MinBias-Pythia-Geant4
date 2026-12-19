# Auditoria de release do `master` depois do Ciclo 18

`scripts/audit_release.sh` foi executado em 2026-12-19, das 19:31 às 19:40,
no `master` `6901014` (merge do PR 53, revisão 3 do contrato), num worktree
limpo e com o `HEAD` igual a `origin/master`. É o primeiro `master` com o
gate da revisão 3 fechado. O PR 18.7, que traz este registro, só muda
documentação.

| Etapa | Resultado |
|---|---|
| CTest | 45 testes, 0 falhas, 407,39 s |
| `audit_root.C` nos dois smokes | `AUDIT_RESULT=PASS`, esquema 4, 3 eventos, 40949 hits |
| `compare_root.C` entre os dois smokes | `COMPARE_RESULT=PASS` |
| Todas as etapas, inclusive a higiene do `git archive` | `A4_RESULT=PASS commit=6901014780b20e0c8fb1b0f66e877c576ae3ebbd`, saída 0, 9 min 21 s |

Os smokes têm os mesmos 40949 hits das auditorias de `14248f8`, `309dffe` e
`3496d7b`: o perfil nominal não mudou no Ciclo 18. O `describe` é
`cycle-17-open-gaps-32-g6901014`: o Ciclo 18 ainda não tem tag.

O CTest levou 407 s, contra 255 s na auditoria de `3496d7b`; a causa não
foi investigada. Esta auditoria rodou sob `systemd-run` com teto de 5 GB de
memória, o que não havia na de `3496d7b`.

Log completo: `evidence/release-audit-6901014/audit-release-master-6901014.txt`,
com uma linha de início e uma de fim acrescentadas. Os caminhos locais
aparecem como `<worktree>` e `<home>`.
