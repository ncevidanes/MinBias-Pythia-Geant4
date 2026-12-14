# Ciclo 15: fechamento da reorganização

## Situação

Concluído em 2026-12-14. Todos os PRs da seção 6 de
`docs/plano-reorganizacao.md` foram mergeados, inclusive o PR 15.7, que era
opcional. A produção nominal rodou na tag `cycle-14.1-pre-reorganization`
antes do PR 15.1, como manda a decisão D4.

## PRs

| PR | GitHub | Merge | Data | Registro |
|---|---|---|---|---|
| 15.0 | #22 | `764088a` | 2026-11-27 | `contract.md`, `gate-closure.md` do Ciclo 14 |
| Produção do Ciclo 14 | #24 | `64458be` | 2026-12-05 | `docs/cycle-14-minimum-bias-physics-production/production.md` |
| 15.1 | #26 | `b20c493` | 2026-12-05 | `pr-15.1.md` |
| 15.2 | #27 | `8194a57` | 2026-12-05 | `pr-15.2.md` |
| 15.3 | #28 | `8449422` | 2026-12-05 | `pr-15.3.md` |
| 15.4 | #29 | `895415d` | 2026-12-06 | `pr-15.4.md` |
| 15.5 | #30 | `0b93690` | 2026-12-06 | `pr-15.5.md` |
| 15.6 | #31 | `305650d` | 2026-12-06 | `pr-15.6.md` |
| 15.7 | #32 | `14248f8` | 2026-12-06 | `pr-15.7.md` |
| Auditoria do `master` `14248f8` | #33 | `2304990` | 2026-12-14 | `release-audit-14248f8.md` |

O PR #25 só tirou um script da contagem de C++ do CI e não faz parte da
sequência.

## Resultado

- Interface: `minbias` com `build`, `run`, `check` e `inspect`. `run.sh`
  ficou como motor das campanhas históricas dos Ciclos 6.3, 6.4 e 6.6.
- Núcleo e validação separados: `config/`, `scripts/` e `tests/` contêm só o
  que a seção 1 do plano classifica como núcleo; os Ciclos 6 a 11 estão em
  `validation/cycle-NN/`, com o índice em `validation/README.md`.
- Produção em blocos: `--first-bcid` no binário e em `minbias run`.
- Equivalência: os casos deram saída idêntica à da tag, com as exclusões de
  metadados de `contract.md`: C1 e C2 no PR 15.1, C1 a C5 nos PRs 15.2 e
  15.3, C1 a C7 nos PRs 15.4 e 15.7. Nos PRs 15.2, 15.3, 15.4 e 15.7, os
  BCIDs refeitos bateram com a produção do Ciclo 14.
- Contrato físico: só `app/main.cc` mudou entre os 19 arquivos do
  inventário, no PR 15.7. A revisão 1
  (`docs/cycle-14-minimum-bias-physics-production/contract-revision-1.md`)
  teve o gate declarado fechado em 2026-12-06. O `master` a partir de
  `14248f8` está autorizado para produção.
- Auditoria de release: passa no `master` desde o PR 15.6. Falhava desde o
  PR 15.1 por causa dos arquivos `builds.txt`, renomeados no PR 15.6.

Contagens no fim do ciclo, de `docs/operations/quality-gates.md`:

| Item | Antes do Ciclo 15 | Depois |
|---|---|---|
| Testes do CTest | 36 | 38 |
| Arquivos C/C++ rastreados | 54 | 54 |
| Testes do lightweight | 27 | 27 |
| Cobertura global de linhas | 932/1931 | 937/1935 |
| Cobertura global de ramos | 1232/3822 | 1243/3830 |

## O que fica para depois

As lacunas da seção 2 do plano continuam abertas, exceto as duas abaixo:

- a lacuna 6 (digitização) saiu do escopo pela decisão D3;
- a lacuna 11 foi resolvida pela metade: a produção pode ser dividida com
  `--first-bcid`, mas não há ferramenta que junte os blocos e confira a
  continuidade dos BCIDs.

As lacunas 1 a 4, 7 e 9 mudam a física e exigem a revisão 2 do contrato. As
lacunas 5, 8, 10, 11 e 12 ficam para ciclos posteriores.
