# Ciclo 17.5: revisão 2 do contrato físico

## Situação do gate

FECHADO. Depois de ler a evidência abaixo, o responsável pelo projeto
declarou em 2026-12-16 que o gate da revisão 2 passou. A declaração foi feita
antes do merge do PR 17.5.

A autorização vale para qualquer commit em que os 19 arquivos tenham os
hashes de `evidence/revision-2/physics-contract-files.sha256`. No `master`, o
primeiro desses commits é o merge do PR 17.4 (`cc3f458`); a autorização
passa a valer com o merge deste registro.

## Motivo

Os PRs 17.3 e 17.4 mudaram 5 dos 19 arquivos do inventário da revisão 1
(`evidence/revision-1/physics-contract-files.sha256`), e a revisão 1 diz
que qualquer mudança nesses arquivos exige a revisão 2.

| PR | Lacuna | Arquivos do inventário |
|---|---|---|
| 17.3 (`docs/cycle-17-open-gaps/pr-17.3.md`) | 10, `mu_profile` | `include/Configuration.hh`, `src/Configuration.cc`, `src/PrimaryGeneratorAction.cc`, `src/RootOutput.cc` |
| 17.4 (`docs/cycle-17-open-gaps/pr-17.4.md`) | 7, campo e material | `include/Configuration.hh`, `src/Configuration.cc`, `src/DetectorConstruction.cc` |

Dos itens da regra de autorização de `physics-contract.md`, as mudanças
tocam a distribuição de pile-up (`mu_profile` dá um μ por BCID) e a
geometria (campo solenoidal e cilindro de material opcionais). As duas
entram por chaves novas do `.conf`, desligadas por padrão. Energia,
processos, política de sementes, lista de física, corte de produção,
aceitação, esquema ROOT e região do feixe não mudam. O esquema ROOT
continua na versão 4: a coluna `mu_configured` de `events` passa a gravar
o μ do BCID, que é o μ constante quando não há perfil.

## O que esta revisão autoriza

O perfil nominal não muda. `config/production.conf` e
`config/pythia_minbias.cmnd` mantêm os hashes citados em
`physics-contract.md` e não usam as chaves novas. A autorização vale para
produção com esse perfil.

Uma produção com `mu_profile`, campo ou material é um perfil novo, com
contrato próprio, e não fica autorizada por esta revisão.

## O que não muda

`physics-contract.md`, `gate-closure.md`, `contract-revision-1.md` e os
arquivos de `evidence/` fora de `revision-2/` ficam como estão. Quem lê o
contrato deve ler, em ordem, `physics-contract.md`, `gate-closure.md`,
`contract-revision-1.md` e esta revisão.

A produção do Ciclo 14 (`production.md`) foi feita no commit `51240a8` e
não é afetada.

## Novo inventário

`evidence/revision-2/physics-contract-files.sha256` lista os mesmos 19
arquivos da revisão 1, por decisão do responsável no PR 17.5: nenhum
arquivo novo do simulador foi criado no Ciclo 17. As ferramentas novas
(`scripts/overlay_bcs.C`, `scripts/apply_calibration.C`,
`config/calibration.csv`) só leem a saída e ficam fora.
`include/DetectorConstruction.hh`, que ganhou só o ponteiro para o volume
do solenoide, continua fora, como na revisão 1.

Os 14 arquivos que não mudaram têm o mesmo hash da revisão 1. Os 5 que
mudaram:

| Arquivo | Revisão 1 | Revisão 2 |
|---|---|---|
| `include/Configuration.hh` | `22570e69...2719` | `cebf4898...c160` |
| `src/Configuration.cc` | `cecc34c5...d67c` | `1250d0fa...27bd` |
| `src/PrimaryGeneratorAction.cc` | `06d15b81...9792` | `3efce687...c061` |
| `src/RootOutput.cc` | `5affb5f4...b8c1` | `2e0e9901...11a8` |
| `src/DetectorConstruction.cc` | `caf6fe19...be9b` | `408e17ae...d77b` |

Os hashes da revisão 2 são os do `master` em `cc3f458`, o merge do PR
17.4. `evidence/revision-2/revision-1-check-at-cc3f458.txt` mostra o
`sha256sum -c` da revisão 1 nesse commit: falham exatamente esses 5.

## Gate refeito

Executado em 2026-12-16, no `master` em `cc3f458`, em worktree limpo, com
build novo.

| Item | Arquivo em `evidence/revision-2/` | Resultado |
|---|---|---|
| Inventário | `physics-contract-files.sha256` | 19 arquivos; os hashes conferem com `git show cc3f458:<arquivo>` |
| CTest do contrato, os mesmos 13 testes do Ciclo 14.1 | `production-contract-ctest.txt` | 13 aprovados, 0 falhas, 147,43 s |
| Dry run de `config/production.conf` | `production-dry-run.txt` | saída 0, `FTFP_BERT_ATL`, sem simulação; byte a byte igual ao da revisão 1 depois de trocar o caminho local por `<worktree>` |
| Ambiente | `environment.txt` | PYTHIA 8.312, Geant4 11.3.2, ROOT 6.36.06, CMake 4.2.3, os mesmos da revisão 1 |

Os caminhos locais aparecem como `<worktree>`.

A prova de que a física não mudou com as chaves desligadas está nos
aceites dos PRs 17.3 e 17.4: os casos C1 a C5 do critério do Ciclo 15,
gerados em `fe689ab` e no head de cada PR, têm `events`, `hits`,
`generator`, `metadata` e manifesto idênticos fora de `git_commit` e
`git_describe`, e o C3 com 2 threads é idêntico por chave ao C2.

## Validade

Depois da declaração do fechamento, a autorização vale para os 19 arquivos
com os hashes de `evidence/revision-2/physics-contract-files.sha256`. Uma
mudança posterior em qualquer um deles exige a revisão 3.
