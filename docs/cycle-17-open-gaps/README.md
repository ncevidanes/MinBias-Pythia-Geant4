# Ciclo 17: lacunas 1, 5, 7 e 10

Concluído em 2026-12-16. Resolve quatro lacunas da seção 2 de
`docs/plano-reorganizacao.md`, pelo plano aprovado no PR 17.0 (`plan.md`).
Duas ficaram fora do simulador; duas mudaram o simulador por chaves
opcionais e passaram pela revisão 2 do contrato.

| PR | Conteúdo | Merge | Registro |
|---|---|---|---|
| 17.0 (#39) | Plano | `69dee70` | `plan.md` |
| 17.1 (#40) | Lacuna 1: `minbias overlay`, pile-up fora do tempo offline | `4013795` | `pr-17.1.md` |
| 17.2 (#41) | Lacuna 5: constantes de calibração e `minbias calibrate` | `af60ac5` | `pr-17.2.md` |
| 17.3 (#42) | Lacuna 10: `mu_profile`, μ por BCID | `16835ea` | `pr-17.3.md` |
| 17.4 (#43) | Lacuna 7: campo solenoidal e material à frente | `cc3f458` | `pr-17.4.md` |
| 17.5 (#44) | Revisão 2 do contrato e gate refeito | `3496d7b` | `pr-17.5.md` e `contract-revision-2.md` |
| 17.6 | Este fechamento e a auditoria de release do `master` `3496d7b` (A4 PASS, CTest 43) | | `release-audit-3496d7b.md` |

## Resultado

- Lacuna 1: o overlay soma, para cada BC alvo, os hits dos BCs vizinhos com
  o tempo deslocado. Conferido contra os hits originais em dois blocos da
  produção do Ciclo 14 (788 pares de offset e BC de origem, diferença
  relativa máxima de 4,3e-14 na energia).
- Lacuna 5: `config/calibration.csv` com uma constante para o LAr
  (4,154 ± 0,002, escala EM) e uma para o Tile (11,88 ± 0,09, escala
  hadrônica). A dependência em energia e η, de cerca de 6% no LAr, fica
  registrada como não linearidade.
- Lacuna 10: `mu_profile` lê um μ por BCID de um arquivo de texto e grava o
  SHA-256 dele no manifesto. Um perfil constante igual a 50 dá a mesma
  saída do μ = 50 constante, fora dos metadados que registram a
  configuração.
- Lacuna 7: campo axial uniforme e um cilindro de material NIST antes do
  PSB. Os valores de referência do ATLAS estão no README, citados de
  JINST 3 (2008) S08003. O aceite com as chaves ligadas precisou de uma
  segunda amostra: a primeira falhou em critérios mal escolhidos, e a
  falha e o diagnóstico ficaram no registro.
- Contrato: a revisão 2 mantém os 19 arquivos do inventário, 5 com hash
  novo. O gate foi declarado fechado pelo responsável em 2026-12-16. Ela
  autoriza só o perfil nominal; produção com `mu_profile`, campo ou
  material exige contrato próprio.

Com as chaves novas desligadas, os PRs 17.3 e 17.4 deram C1 a C5 idênticos
aos de `fe689ab` fora de `git_commit` e `git_describe`. Os PRs 17.1 e 17.2
não mudaram `src/`, `include/`, `app/` nem `config/production.conf`.

Contagens, de `docs/operations/quality-gates.md`:

| Item | Antes do Ciclo 17 (`fe689ab`) | Depois |
|---|---|---|
| Testes do CTest | 40 | 43 |
| Arquivos C/C++ rastreados | 54 | 54 |
| Testes do lightweight | 27 | 27 |
| Unidades do clang-tidy | 19 | 19 |
| Cobertura global de linhas | 937/1935 | 1121/2183 |
| Cobertura global de ramos | 1243/3830 | 1547/4687 |

## O que fica para depois

- As constantes de calibração foram medidas sem campo e sem material; com
  as chaves do PR 17.4 ligadas, a tabela precisa ser refeita.
- O overlay da produção inteira foi estimado e não medido: cerca de 27 GB
  e 1 hora com a janela de 4 BCs.
- Um perfil de produção com `mu_profile`, campo ou material precisa de
  contrato próprio.
- Continuam abertas as lacunas 2, 3, 4, 8 e 9. A 2, a 3, a 4 e a 9 mudam a
  física e exigem a revisão 3 do contrato.
