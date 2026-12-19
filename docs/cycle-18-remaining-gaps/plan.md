# Ciclo 18: lacunas 2, 3, 4 e 9, e calibração com material

## Status

Concluído em 2026-12-19; o fechamento está em `README.md`, nesta pasta, e
o escopo da lacuna 8 em `lacuna-8-escopo.md`. O texto abaixo é o plano como
foi aprovado no PR 18.0, mais o PR 18.4a, que entrou depois. As decisões de
desenho foram tomadas pelo responsável em 2026-12-16; as decisões tomadas
durante os PRs estão nos registros de cada um.

Commit de base: `bbca563` (merge do PR #45, fechamento do Ciclo 17, tag
`cycle-17-open-gaps`). A numeração das lacunas é a da seção 2 de
`docs/plano-reorganizacao.md`.

## 1. Decisões

| Lacuna | Decisão | Toca o contrato? |
|---|---|---|
| 2. Sem janela de integração temporal | Chave opcional no simulador, desligada por padrão, que descarta depósitos fora de uma janela de tempo. | Sim, revisão 3 |
| 3. Região luminosa parcial | Chaves opcionais para centro, ângulo de cruzamento e correlação z–t, com padrão igual ao de hoje. Valores do ATLAS só como referência citada. | Sim, revisão 3 |
| 4. Saída por célula e por BC parcial | Ferramenta offline: soma por `(BC, célula)` com `cell_id` inteiro e um mapa de células. O simulador e o esquema ROOT não mudam. | Não |
| 9. Tune do PYTHIA não fixado | Arquivo `.cmnd` novo com o tune A3 do ATLAS, com os parâmetros citados da fonte. `config/pythia_minbias.cmnd` não muda. | Não, enquanto o A3 não for usado em produção |
| Pendência do Ciclo 17 | Segunda tabela de constantes de calibração, medida com campo e material de referência. | Não |

A lacuna 8 (cobertura só até \|η\| ≤ 1,8) fica para um ciclo próprio, depois
deste: EMEC, HEC e FCal são geometria nova inteira. Este ciclo só registra o
escopo e as fontes que aquele ciclo vai precisar (seção 3).

Ficam fora deste ciclo, por decisão do responsável: a medição do overlay
na produção inteira e um contrato para produção com as chaves novas
ligadas. Uma produção com A3, janela, região luminosa nova, `mu_profile`,
campo ou material continua sendo um perfil novo, com contrato próprio.

## 2. O que já existe e é aproveitado

Verificado no código em `bbca563`:

- `CalorimeterSD::ProcessHits` (`src/CalorimeterSD.cc`) passa
  `preStep->GetGlobalTime()` a `EventState::RecordDeposit` sem corte de
  tempo. Cada hit guarda a média de tempo ponderada pela energia e o
  primeiro tempo por `(bcid, subevento, célula)`, então um corte offline
  não separa um depósito atrasado dos demais da mesma célula;
- `src/CalorimeterSD.cc` não está no inventário do contrato;
  `include/Configuration.hh`, `src/Configuration.cc`,
  `include/EventState.hh`, `src/PrimaryGeneratorAction.cc`,
  `include/SeedPolicy.hh` e `src/RootOutput.cc` estão;
- o vértice de cada subevento usa quatro sorteios gaussianos independentes
  (`SeedStream::kVertexX` a `kVertexT` em `include/SeedPolicy.hh`), centrados
  em zero, com `beam_sigma_{x,y,z}_mm` e `beam_sigma_t_ns`, todos 0 por
  padrão e no `production.conf`;
- `hits` tem `cell_id` como coluna double, mais `subdetector`, `sampling`,
  `side`, `eta_index`, `phi_index`, `eta_center` e `phi_center`
  (`src/RootOutput.cc`). A segmentação está em `src/CellSegmentation.cc` e
  `src/Sampling.cc`;
- `minbias overlay` (PR 17.1) já soma subeventos por célula dentro de um BC
  e confere os blocos de entrada com `minbias inspect --blocks`;
- `config/pythia_minbias.cmnd` não tem `Tune:pp`. Conferido no
  `Tunes.xml` do PYTHIA 8.312 instalado: o padrão é `Tune:pp = 14`, o
  Monash 2013. Os modos prontos do ATLAS vão do A2 (7 e 8) ao A14 (19 a 32);
  não há modo A3. Isso fecha o "a conferir" da lacuna 9 no plano de
  reorganização;
- as chaves `solenoid_*` e `upstream_*` (PR 17.4) e a medição de
  calibração com `minbias calibrate` (PR 17.2).

## 3. Desenho por lacuna

### Lacuna 4: soma por BC e mapa de células (offline)

Um subcomando novo, por exemplo `minbias cells`, lê uma produção que passe
em `minbias inspect --blocks` e escreve um arquivo ROOT com:

- uma árvore com uma linha por `(bcid, célula)` com depósito: `cell_id`
  inteiro, `edep_mev` somado nos subeventos, `time_mean_ns` ponderado pela
  energia e `time_first_ns` mínimo;
- uma árvore com o mapa de todas as células do detector, com ou sem
  depósito: `cell_id`, subdetector, sampling, lado, índices e centros em η
  e φ, gerada a partir de `CellSegmentation`;
- metadados com os arquivos de entrada e o `git_commit` deles.

A decidir no PR 18.1: se o mapa é gerado por um executável C++ que liga
`CellSegmentation` (o mesmo código do simulador) ou lido de um arquivo
versionado. A primeira opção evita duas fontes da verdade.

### Lacuna 9: tune A3

Um arquivo novo, por exemplo `config/pythia_minbias_a3.cmnd`, igual ao
`pythia_minbias.cmnd` mais os parâmetros do A3. Os parâmetros e o PDF vêm
da nota pública do ATLAS que define o A3, citada com seção e página; o
responsável baixa a fonte, como no PR 17.4. Se o PDF do A3 não for um
conjunto interno do PYTHIA 8.312, o PR para e leva a questão ao
responsável, porque LHAPDF seria uma dependência nova.

A comparação Monash contra A3 usa o próprio simulador, com o mesmo número
de BCs e sementes: multiplicidade de partículas geradas por interação,
dN/dη das partículas carregadas na aceitação e energia visível por BC. O
resultado é registrado, sem critério de aceitação sobre o valor, porque a
diferença entre os tunes é o que se quer medir. O critério é que o A3
reproduza os valores de referência que a própria nota do ATLAS publicar,
se ela os trouxer; a decidir no PR 18.2, depois de ler a fonte.

### Lacuna 2: janela de integração

Chaves opcionais `time_window_min_ns` e `time_window_max_ns`. Sem elas, nada
muda. Com elas, `CalorimeterSD::ProcessHits` descarta passos com tempo
global fora de `[min, max]`. O tempo de referência é o do passo, como o
`time_first_ns` de hoje.

A decidir no PR 18.3:

- se o descarte é contado: um contador de energia descartada por BC na
  tabela `events` muda o esquema ROOT para a versão 5; sem coluna, o
  descarte só aparece no log;
- os valores de referência: a janela de leitura do LAr e do Tile do ATLAS,
  citados da fonte, só no README.

### Lacuna 3: região luminosa

Chaves opcionais, com padrão igual ao comportamento de hoje:

- `beam_mean_{x,y,z}_mm` e `beam_mean_t_ns`: centro da região luminosa;
- `beam_crossing_angle_urad` e o plano do cruzamento: o evento do PYTHIA é
  levado do referencial do centro de massa para o do laboratório;
- correlação z–t: a decidir no PR 18.4, entre um coeficiente de correlação
  aplicado aos dois sorteios gaussianos existentes e um modelo a partir do
  comprimento dos bunches.

Nenhum sorteio novo é feito com as chaves desligadas, então a identidade
aleatória de hoje se mantém. Se um modelo precisar de sorteio novo, ele
ganha um `SeedStream` próprio. Os valores do ATLAS em Run 3 (tamanho e
posição da região luminosa, ângulo de cruzamento) entram no README com a
fonte citada, sem mudar o `production.conf`.

### Calibração com material

`minbias calibrate` mede uma segunda tabela, por exemplo
`config/calibration-material.csv`, com as chaves do PR 17.4 ligadas nos
valores de referência do README (2 T, raio 1230 mm, meia altura 2900 mm) e
o material à frente.

A decidir no PR 18.5: o material e o raio do cilindro, que a fonte não dá.
O README do PR 17.4 propõe uma espessura de 1,8 a 2,0 X0 à frente do
presampler em η ≈ 0, lida da figura 5.1 de JINST 3 (2008) S08003. A
tabela registra a escolha, como a do PR 17.2.

### Lacuna 8: escopo para o ciclo seguinte

O PR de fechamento registra, sem código: os subdetectores (EMEC, HEC,
FCal), as faixas de η, os dados de geometria e segmentação que precisam
vir de fonte citada e os arquivos do contrato que mudariam
(`src/Sampling.cc`, `src/CellSegmentation.cc`,
`src/DetectorConstruction.cc`, `include/Sampling.hh`,
`include/CellSegmentation.hh`).

## 4. Contrato: revisão 3

Os PRs 18.3 e 18.4 mudam arquivos do inventário da revisão 2
(`docs/cycle-14-minimum-bias-physics-production/evidence/revision-2/physics-contract-files.sha256`):
pelo menos `include/Configuration.hh` e `src/Configuration.cc`, e no 18.4
também `src/PrimaryGeneratorAction.cc`. Se o 18.3 acrescentar a coluna de
energia descartada, `include/EventState.hh`, `include/RootSchema.hh` e
`src/RootOutput.cc` também mudam, e o esquema passa a 5.

Como no Ciclo 17: uma revisão 3 só, no PR 18.6, cobrindo os dois. Entre o
merge do 18.3 e o fechamento do gate da revisão 3, o `master` não fica
autorizado para produção nominal. A revisão 3 declara que o perfil nominal
não muda: `config/production.conf` e `config/pythia_minbias.cmnd` mantêm os
hashes e as chaves novas ficam desligadas. O gate é refeito como na
revisão 2: inventário, os 13 testes do contrato, dry run de
`production.conf` e ambiente, e fecha com a declaração do responsável.

Se o esquema passar a 5, o gate inclui `root_schema_contract` com o esquema
novo, e a revisão 3 diz o que muda para quem lê a produção do Ciclo 14.

## 5. Sequência de PRs

| PR | Conteúdo | Prova |
|---|---|---|
| 18.0 | Este plano | Só documentação |
| 18.1 | Lacuna 4: `minbias cells` e mapa de células | Ver seção 6 |
| 18.2 | Lacuna 9: `.cmnd` do A3 e comparação com Monash | Ver seção 6 |
| 18.3 | Lacuna 2: janela de integração | Ver seção 6 |
| 18.4 | Lacuna 3: região luminosa | Ver seção 6 |
| 18.4a | Corte de tempo no campo do solenoide | `evidence/pr-18.4a/criteria.txt` |
| 18.5 | Calibração com campo e material | Ver seção 6 |
| 18.6 | Revisão 3 do contrato e gate refeito | Inventário novo, 13 testes do contrato, dry run |
| 18.7 | Fechamento: plano de reorganização atualizado, escopo da lacuna 8, README do ciclo, auditoria de release | Só documentação e `audit_release.sh` |

Os PRs 18.1, 18.2 e 18.5 não mudam o simulador e são independentes entre
si. O 18.4 vem depois do 18.3 porque os dois mexem em `Configuration`.

O 18.4a entrou depois do plano: a primeira campanha do 18.5 travou num
evento com o solenoide ligado (`pr-18.4a.md`). Ele muda o simulador só com
o solenoide ligado e vem antes do 18.5, que roda sobre o `master` com o
corte.

## 6. Critério de aceite

Em todo PR: CTest completo com zero falhas e contagem declarada; os quatro
checks do CI quando o PR muda código; contagens de testes, de arquivos
C/C++ do lightweight e da baseline de cobertura atualizadas onde mudarem.

PRs 18.1, 18.2 e 18.5, sem mudança no simulador:

- `git diff` vazio em `src/`, `include/`, `app/`, `config/production.conf`
  e `config/pythia_minbias.cmnd` em relação à base, e `sha256sum -c` do
  inventário da revisão 2 aprovado;
- 18.1: conservação (a soma de `edep_mev` por BC na saída é igual à soma
  dos hits daquele BC), `cell_id` inteiro igual ao double de entrada, o
  mapa com o número de células que a segmentação declara e sem `cell_id`
  repetido, e falha com blocos não contíguos; execução sobre um trecho da
  produção do Ciclo 14, com tempo e memória medidos;
- 18.2: o PYTHIA imprime, em `Init:showChangedSettings`, exatamente os
  parâmetros do A3 da fonte; a comparação Monash contra A3 registrada;
- 18.5: o fechamento como no 17.2 (a ferramenta aplicada aos próprios
  arquivos de medição devolve a energia do feixe dentro da incerteza), e a
  diferença para a tabela sem material registrada.

PRs 18.3 e 18.4, com as chaves novas desligadas:

- C1 a C5 do critério do Ciclo 15, A = `bbca563` contra B = head do PR,
  com `events`, `hits`, `generator`, `metadata` e manifesto idênticos fora
  de `git_commit` e `git_describe`. Se o esquema mudar no 18.3, a
  comparação exclui só o que a mudança de esquema explica, declarado antes
  de rodar.

PR 18.3, com a chave ligada:

- janela larga o bastante para conter todos os depósitos: saída igual à
  sem janela;
- janela estreita: nenhum hit com `time_first_ns` fora dela, e a energia
  total menor ou igual à sem janela, BC a BC;
- configurações inválidas (mínimo maior que o máximo, valor não finito)
  recusadas.

PR 18.4, com as chaves ligadas:

- centro deslocado: a média dos vértices sorteados igual ao centro, dentro
  da incerteza estatística;
- ângulo de cruzamento: o momento total dos produtos de cada interação no
  laboratório igual ao esperado pela transformação, dentro da precisão
  numérica;
- correlação z–t: o coeficiente medido nos vértices igual ao configurado,
  dentro da incerteza;
- configurações inválidas recusadas.

Os critérios com chaves ligadas ficam fixados antes de rodar, como no
Ciclo 17. Se um critério se mostrar mal escolhido depois de ver os dados, o
PR registra a falha e leva a decisão ao responsável antes de qualquer
critério novo.

## 7. Riscos

- O PDF do A3 pode não ser um conjunto interno do PYTHIA 8.312; nesse caso
  o PR 18.2 para e a decisão volta ao responsável.
- Uma janela de tempo pode mudar o esquema ROOT; a decisão fica para o PR
  18.3 e, se for pelo esquema 5, a revisão 3 cresce.
- O ângulo de cruzamento muda o momento das partículas geradas, e a
  comparação com a produção do Ciclo 14 deixa de valer com a chave ligada.
- A segunda tabela de calibração depende de escolhas de material que a
  fonte não dá; ela vale só para a configuração registrada.
