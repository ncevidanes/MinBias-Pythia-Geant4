# Ciclo 14.1: revisão 1 do contrato físico

## Situação do gate

FECHADO. Depois de ler a evidência abaixo, o responsável pelo projeto
declarou em 2026-12-06 que o gate da revisão 1 passou. A declaração foi feita
antes do merge do PR 15.7.

A autorização vale para qualquer commit em que os 19 arquivos tenham os
hashes de `evidence/revision-1/physics-contract-files.sha256`. No `master`, o
primeiro desses commits é o merge do PR 15.7.

## Motivo

O PR 15.7 acrescenta a opção `--first-bcid N` a `app/main.cc` e a
`minbias run`. `app/main.cc` consta do inventário de 19 arquivos do contrato
(`evidence/physics-contract-files.sha256`), e `gate-closure.md` diz que
qualquer mudança nesses arquivos exige nova revisão do contrato antes de
outra produção. Esta é essa revisão.

A mudança em `app/main.cc` só lê a opção da linha de comando e a guarda em
`Configuration::firstBcid`, o mesmo campo que `first_bcid` do `.conf`
preenche. A validação do intervalo de BCIDs continua em
`Configuration::Validate`. Nenhum dos itens listados na regra de autorização
de `physics-contract.md` (energia, processos, distribuição de pile-up,
política de sementes, lista de física, corte de produção, aceitação,
geometria, esquema ROOT, região do feixe) muda.

## O que não muda

`physics-contract.md`, `gate-closure.md` e os arquivos de `evidence/` fora de
`revision-1/` ficam como estão. `physics-contract.md` e o inventário antigo
constam de `evidence/freeze-candidate-artifacts.sha256`, e editá-los quebraria
esse inventário. Quem lê o contrato deve ler, em ordem, `physics-contract.md`,
`gate-closure.md` e esta revisão.

A produção do Ciclo 14 (`production.md`) foi feita no commit `51240a8`,
coberto pela autorização de `gate-closure.md`, e não é afetada.

## Novo inventário

`evidence/revision-1/physics-contract-files.sha256` lista os mesmos 19
arquivos. Os 18 que não são `app/main.cc` têm o mesmo hash do inventário
anterior. `app/main.cc` passa de `6077a92d...4279` para
`c5186e8f...1b4e`. Os hashes de `config/production.conf` e
`config/pythia_minbias.cmnd` citados em `physics-contract.md` continuam
valendo.

## Gate refeito

Executado em 2026-12-06, no commit `8fc62cf` (branch
`cycle-15.7-first-bcid`), em worktree limpo, dentro do aceite do PR 15.7.

| Item | Arquivo em `evidence/revision-1/` | Resultado |
|---|---|---|
| Inventário | `physics-contract-files.sha256` | 19 `OK` no commit do PR |
| CTest do contrato, os mesmos 13 testes do Ciclo 14.1 | `production-contract-ctest.txt` | 13 aprovados, 0 falhas, 158,72 s |
| Dry run de `config/production.conf` | `production-dry-run.txt` | saída 0, `FTFP_BERT_ATL`, sem simulação; igual ao do Ciclo 14.1 exceto pelos caminhos e pela linha `exit=0` acrescentada pelo roteiro |
| Ambiente | `environment.txt` | PYTHIA 8.312, Geant4 11.3.2, ROOT 6.36.06, CMake 4.2.3, os mesmos do Ciclo 14.1 |

Os caminhos locais aparecem como `<worktree>`.

O aceite do PR 15.7 (`docs/cycle-15-reorganization/pr-15.7.md`) traz a
prova de que a física não mudou. Os casos C1 a C7 dão saída idêntica à da
tag `cycle-14.1-pre-reorganization`, com as exclusões de metadados da seção 5
do plano. Os BCIDs 0 a 39 e 95 a 104 gerados pelo binário novo, com e sem
`--first-bcid`, têm as árvores `events` e `hits` idênticas às entradas
correspondentes da produção do Ciclo 14.

## Validade

Depois da declaração do fechamento, a autorização vale para os 19 arquivos
com os hashes de `evidence/revision-1/physics-contract-files.sha256`. Uma
mudança posterior em qualquer um deles exige a revisão 2.
