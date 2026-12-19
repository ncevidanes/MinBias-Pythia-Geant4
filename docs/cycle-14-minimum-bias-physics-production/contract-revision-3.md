# Ciclo 18.6: revisão 3 do contrato físico

## Situação do gate

ABERTO. A evidência abaixo está completa. O gate só fecha com a declaração
do responsável pelo projeto, registrada aqui antes do merge do PR 18.6.
Até lá, o `master` não fica autorizado para produção nominal.

Depois da declaração, a autorização vale para qualquer commit em que os 19
arquivos tenham os hashes de
`evidence/revision-3/physics-contract-files.sha256`. No `master`, o
primeiro desses commits é o merge do PR 18.4a (`634eb1a`). A autorização
passa a valer com o merge deste registro.

## Motivo

Os PRs 18.3, 18.4 e 18.4a mudaram 6 dos 19 arquivos do inventário da
revisão 2 (`evidence/revision-2/physics-contract-files.sha256`). A revisão
2 diz que qualquer mudança nesses arquivos exige a revisão 3.

| PR | O que muda | Arquivos do inventário |
|---|---|---|
| 18.3 (`docs/cycle-18-remaining-gaps/pr-18.3.md`) | lacuna 2, janela de integração opcional | `include/Configuration.hh`, `include/EventState.hh`, `src/Configuration.cc`, `src/EventAction.cc`, `src/DetectorConstruction.cc` |
| 18.4 (`pr-18.4.md`) | lacuna 3, região luminosa opcional | `include/Configuration.hh`, `src/Configuration.cc`, `src/PrimaryGeneratorAction.cc` |
| 18.4a (`pr-18.4a.md`) | corte de tempo no campo do solenoide | `include/Configuration.hh`, `include/EventState.hh`, `src/Configuration.cc`, `src/EventAction.cc`, `src/DetectorConstruction.cc` |

Dos itens da regra de autorização de `physics-contract.md`, as mudanças
tocam três coisas:
- a aceitação em tempo (a janela descarta depósitos fora dela);
- a região do feixe (centro, correlação z-t e ângulo de cruzamento);
- o transporte com o solenoide ligado (partícula carregada morta depois de
  10 µs no campo).

As três entram por chaves do `.conf` desligadas por padrão. O corte do
18.4a só existe com o solenoide ligado, que já era uma chave desligada
desde o PR 17.4. Com as chaves desligadas, energia, processos, política de
sementes, lista de física, corte de produção, aceitação, esquema ROOT e
região do feixe não mudam. Nenhum sorteio novo é feito, e o esquema ROOT
continua na versão 4.

## O que esta revisão autoriza

O perfil nominal não muda. `config/production.conf` e
`config/pythia_minbias.cmnd` mantêm os hashes da revisão 2 e não usam as
chaves novas. A autorização vale para produção com esse perfil.

Uma produção com qualquer uma das chaves abaixo é um perfil novo, com
contrato próprio, e não fica autorizada por esta revisão:
- janela de integração;
- região luminosa;
- `mu_profile`;
- campo ou material;
- o `.cmnd` do A3 (`config/pythia_minbias_a3.cmnd`, PR 18.2).

## O que não muda

`physics-contract.md`, `gate-closure.md`, `contract-revision-1.md`,
`contract-revision-2.md` e os arquivos de `evidence/` fora de
`revision-3/` ficam como estão. Quem lê o contrato deve ler, em ordem,
`physics-contract.md`, `gate-closure.md`, `contract-revision-1.md`,
`contract-revision-2.md` e esta revisão.

A produção do Ciclo 14 (`production.md`) foi feita no commit `51240a8` e
não é afetada.

## Novo inventário

`evidence/revision-3/physics-contract-files.sha256` lista os mesmos 19
arquivos das revisões 1 e 2, por decisão do responsável no PR 18.6.

Outros arquivos do simulador mudaram ou foram criados no Ciclo 18 e ficam
fora do inventário, como nas revisões anteriores:
- `include/CalorimeterSD.hh` e `src/CalorimeterSD.cc` (18.3);
- `src/EventState.cc` (18.3 e 18.4a);
- `include/SteppingAction.hh` e `src/SteppingAction.cc` (novos no 18.4a);
- `src/ActionInitialization.cc` (18.4a).

Com as chaves desligadas, todos eles fazem o mesmo que antes. A prova é a
cadeia de aceites descrita abaixo.

As tabelas e configurações novas também ficam fora, também por decisão do
responsável:
- `config/calibration-material.csv` e
  `config/calibration-material-points.csv` (18.5), que só são lidas por
  `minbias calibrate`;
- `config/pythia_minbias_a3.cmnd` (18.2), que é perfil alternativo.

Os 13 arquivos que não mudaram têm o mesmo hash da revisão 2. Os 6 que
mudaram:

| Arquivo | Revisão 2 | Revisão 3 |
|---|---|---|
| `include/Configuration.hh` | `cebf4898...c160` | `31d35fd8...aba0` |
| `include/EventState.hh` | `179c2bef...5ab9` | `2f3e338e...ce66` |
| `src/Configuration.cc` | `1250d0fa...27bd` | `16e19240...bbdd` |
| `src/PrimaryGeneratorAction.cc` | `3efce687...c061` | `fcb14e8b...88b0` |
| `src/EventAction.cc` | `642a843d...44d8` | `b59f656c...74e1` |
| `src/DetectorConstruction.cc` | `408e17ae...d77b` | `7e980e8e...c28b` |

Os hashes da revisão 3 são os do `master` em `88bd93f`, o merge do PR
18.5, e conferem com `git show 88bd93f:<arquivo>`. Eles são iguais aos de
`634eb1a`, porque o PR 18.5 não muda o simulador.
`evidence/revision-3/revision-2-check-at-88bd93f.txt` mostra o
`sha256sum -c` da revisão 2 nesse commit: falham exatamente esses 6.

## Gate refeito

Executado em 2026-12-19, de 15:51 a 15:54, no `master` em `88bd93f`, em
worktree novo e limpo, com build novo
(`docs/cycle-18-remaining-gaps/evidence/pr-18.6/scripts/run-gate.sh`).

| Item | Arquivo em `evidence/revision-3/` | Resultado |
|---|---|---|
| Inventário | `physics-contract-files.sha256` | 19 arquivos; 6 com hash novo, os previstos |
| CTest do contrato, os mesmos 13 testes do Ciclo 14.1 | `production-contract-ctest.txt` | 13 aprovados, 0 falhas, 125,67 s |
| Dry run de `config/production.conf` | `production-dry-run.txt` | saída 0, `FTFP_BERT_ATL`, sem simulação; byte a byte igual ao da revisão 2 depois de trocar o caminho local por `<worktree>` |
| Ambiente | `environment.txt` | PYTHIA 8.312, Geant4 11.3.2, ROOT 6.36.06, CMake 4.2.3, os mesmos da revisão 2 |

O dry run igual mostra que o texto normalizado de `production.conf` não
ganhou nenhuma linha: as chaves novas só aparecem quando ligadas.

## Física com as chaves desligadas

A prova está nos aceites dos PRs do Ciclo 18. Neles, os casos C1 a C5 do
critério do Ciclo 15 têm `events`, `hits`, `generator`, `metadata` e
manifesto idênticos fora de `git_commit` e `git_describe`. O C3, com 2
threads, é idêntico por chave ao C2. A cadeia cobre o caminho inteiro da
revisão 2 até o `master` atual:

| Trecho | Como |
|---|---|
| `cc3f458` (revisão 2) para `bbca563` | sem diff em `src/`, `include/`, `app/`, `CMakeLists.txt`, `production.conf` e `pythia_minbias.cmnd` |
| `bbca563` para o head do 18.4 (`1c26906`, com o 18.3) | aceite do PR 18.4, A = `bbca563` |
| `1c26906` para `a16ddff` | sem diff nos mesmos caminhos |
| `a16ddff` para `a41ffea` (head do 18.4a) | aceite do PR 18.4a |
| `a41ffea` para `88bd93f` | sem diff nos mesmos caminhos |

O aceite do 18.3 também comparou `bbca563` com o head do 18.3, e deu o
mesmo resultado.

## Validade

Depois da declaração do fechamento, a autorização vale para os 19 arquivos
com os hashes de `evidence/revision-3/physics-contract-files.sha256`. Uma
mudança posterior em qualquer um deles exige a revisão 4.
