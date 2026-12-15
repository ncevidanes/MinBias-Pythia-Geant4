# Ciclo 16: lacunas 11 e 12

Concluído em 2026-12-15. Fecha as duas lacunas operacionais que o Ciclo 15
deixou abertas (`docs/cycle-15-reorganization/closure.md`). Nenhum dos dois
PRs muda a física: o inventário de revisão 1 do contrato do Ciclo 14.1 segue
válido.

| PR | Lacuna | Merge | Registro |
|---|---|---|---|
| 16.1 (#35) | 12: `BuildInfo.hh` regenerado a cada build, reescrito só quando muda | `0fcb3e8` | `pr-16.1.md` |
| 16.2 (#36) | 11: `minbias inspect --blocks`, verificador de produção em blocos | `2ca560c` | `pr-16.2.md` |

Aceite, decidido antes dos PRs:

- por PR: CTest completo (39 no 16.1, 40 no 16.2), os quatro checks do CI e um
  teste próprio de proveniência ou de blocos;
- no 16.1, C1 e C4 de `fdce54c` contra o PR, idênticos fora de `git_commit` e
  `git_describe`;
- no 16.2, o verificador nos 30 blocos da produção do Ciclo 14 (PASS, BCIDs 0
  a 2999) e três controles negativos (bloco ausente, bloco repetido, bloco de
  outro commit), todos FAIL com a mensagem esperada.

O 16.2 não tocou no simulador, e por isso não teve comparação C1 e C4.

Continuam abertas as lacunas 1 a 5 e 7 a 10 da seção 2 do plano. As lacunas
1 a 4, 7 e 9 exigem a revisão 2 do contrato.
