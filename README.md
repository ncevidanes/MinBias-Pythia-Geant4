# PYTHIA → Geant4 em uma única execução

[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.21862454.svg)](https://doi.org/10.5281/zenodo.21862454)

Este projeto substitui o fluxo provisório

```text
PYTHIA → CSV → Geant4 → CSV
```

por um fluxo em memória:

```text
PYTHIA 8 → primárias Geant4 → calorímetro de amostragem → ROOT
```

O simulador é operado pelo comando `minbias`, na raiz do repositório, com
sete subcomandos: `build`, `run`, `check`, `inspect`, `overlay`, `calibrate` e `cells`.
Internamente, cada
classe continua tendo uma responsabilidade: configuração, geração, geometria,
transporte, scoring e persistência.

## O que a simulação representa

- Colisões `pp` a 14 TeV.
- Minimum-bias **inelástico** com `SoftQCD:inelastic = on`.
- Um evento Geant4 corresponde a um bunch crossing.
- Em modo `poisson`, o número de interações é
  \(N_{\mathrm{int}}\sim\mathrm{Poisson}(\mu)\).
- A passagem PYTHIA → Geant4 ocorre diretamente em memória.
- A lista de física padrão é `FTFP_BERT_ATL`, selecionada pelo
  `G4PhysListFactory`.
- A saída é ROOT pelo sistema de análise do próprio Geant4.

## Limite científico da geometria

A geometria fornecida é uma implementação **ATLAS/Lorenzetti-like** do barrel:
PSB, EMB1–EMB3, TileCal1–TileCal3 e TileExt1–TileExt3. Ela usa os materiais
NIST do Geant4 e os parâmetros do exemplo Lorenzetti disponibilizado no
projeto. Ela não deve ser descrita como a geometria oficial completa do ATLAS.
EMEC e HEC não estão implementados nesta versão; por isso a configuração
limita a geração transportada a `|eta| <= 1.8`. Por padrão não há campo
magnético nem material antes do PSB; um campo solenoidal uniforme e um
cilindro de material podem ser ligados no `.conf` (seção "Campo solenoidal
e material à frente").

## Dependências

- compilador com suporte a C++20; o simulador permanece em C++17 e o
  analisador ROOT é compilado em C++20;
- CMake 3.20 ou superior;
- Python 3 para validar os arquivos de configuração;
- PYTHIA 8 com `pythia8-config` no `PATH`;
- ROOT 6 com `root-config` no `PATH`;
- Geant4 11.2 ou superior, compilado com suporte a ROOT para a saída `.root`.

O código é compatível com o ambiente já observado no projeto:
PYTHIA 8.312 e Geant4 11.3.2. As versões efetivamente carregadas são gravadas
na TTree `metadata` e devem permanecer também no log de cada campanha.

## Comandos

Ative o ambiente que contém PYTHIA, Geant4 e ROOT. A partir da raiz do
repositório:

```bash
./minbias build
./minbias check
./minbias run --events 100 --mu 10 --output outputs/teste_mu10.root
./minbias inspect outputs/teste_mu10.root
```

`./minbias --help` e `./minbias SUBCOMANDO --help` listam as opções.

### `minbias build`

Reconfigura o CMake e compila em `build/`, sempre. O commit gravado no
binário (`build/generated/BuildInfo.hh`) é o do `HEAD` no momento da
compilação; desde o PR 16.1 isso vale também para `cmake --build` sem
reconfigurar, e `git_describe` termina em `-dirty` quando a árvore tem
mudanças não commitadas. `--jobs N` controla o paralelismo da compilação; o padrão é 2,
para reduzir o risco de falta de memória.

### `minbias run`

Executa `build/pythia_geant` sem compilar. Recusa-se a executar, com saída 2,
se `build/` não existir ou se o commit do build for diferente do `HEAD`; nesse
caso, rode `minbias build` antes.

| Opção | Efeito |
|---|---|
| `--config ARQUIVO` | arquivo `.conf`; o padrão é `config/production.conf` |
| `--events N` | número de bunch crossings |
| `--first-bcid N` | BCID do primeiro bunch crossing; o padrão vem do `.conf` |
| `--mu MU` | média de interações; força `interaction_mode = poisson` |
| `--seed N` | `seed_base` |
| `--threads N` | threads do Geant4 |
| `--output ARQUIVO` | arquivo ROOT de saída |
| `--dry-run` | valida e imprime a configuração efetiva, sem simular |

Sem opções, `minbias run` executa a produção nominal de
`config/production.conf`: 3000 bunch crossings com μ = 50. Os demais
parâmetros, entre eles lista de física, corte de produção, sigmas do feixe e
transporte de neutrinos, mudam só pelo arquivo `.conf`.

As sementes de cada bunch crossing derivam de `seed_base` e do BCID, não da
posição do BC na execução (seção "Reprodutibilidade"). Por isso uma produção
pode ser dividida em blocos com `--first-bcid` e `--events`: o bloco
`--first-bcid 100 --events 100` reproduz os BCIDs 100 a 199 de uma execução
única com a mesma configuração. `minbias inspect --blocks` confere se um
conjunto de blocos forma uma produção só.

Caminhos dentro do `.conf` são resolvidos a partir da pasta do próprio
`.conf`. Caminhos passados em `--config` e `--output` são resolvidos a partir
do diretório corrente.

#### Perfil de μ por BCID

A chave opcional `mu_profile = ARQUIVO`, só no `.conf`, dá um μ para cada
BCID (lacuna 10). O arquivo tem uma linha `bcid mu` por BCID, com
comentários `#`:

```text
# bcid mu
0 50.0
1 0      # bunch vazio
2 48.5
```

O perfil exige `generator_mode = pythia` e `interaction_mode = poisson`, μ
finito e não negativo, BCIDs sem repetição e todos os BCIDs da execução
presentes; o arquivo pode ter BCIDs a mais. Com μ = 0 o BC não tem
interações nem hits. A coluna `mu_configured` de `events` grava o μ do BCID.
`mean_interactions` continua obrigatória e é ignorada, assim como `--mu`;
`normalized_config` e o manifesto ganham `mu_profile`, `mu_profile_sha256` e
`mean_interactions_ignored = true`. Sem a chave, nada muda. Como a
validação do `.conf` acontece antes das opções da linha de comando, o perfil
precisa cobrir também o intervalo de BCIDs do próprio `.conf`.

Uma produção com perfil é um perfil novo, fora do contrato do Ciclo 14.

#### Campo solenoidal e material à frente

Chaves opcionais, só no `.conf`, desligadas por padrão (lacuna 7):

```text
solenoid_field_tesla = 2.0        # 0 ou ausente desliga
solenoid_radius_mm = 1200
solenoid_half_length_mm = 2900
upstream_material = G4_Al         # nome NIST do Geant4; ausente desliga
upstream_inner_radius_mm = 1100
upstream_thickness_mm = 50
upstream_half_length_mm = 2800
```

O solenoide é um volume de vácuo centrado na origem com campo axial
uniforme; fora dele não há campo. O material é um cilindro oco centrado na
origem. Os dois precisam terminar antes do PSB (r ≤ 1460 mm) e caber no
mundo (meia altura ≤ 10000 mm); o raio interno do material é positivo. Se o
cilindro de material estiver inteiro dentro do volume do solenoide, ele fica
nesse volume e sente o campo (`upstream_in_field = true`); se estiver todo
fora do raio do solenoide, não sente; sobreposição parcial é recusada. As
chaves de geometria sem a chave que liga (`solenoid_field_tesla` diferente
de 0, `upstream_material`) são recusadas.

Com as chaves ligadas, `normalized_config` e o manifesto ganham as linhas
correspondentes depois de `production_cut_mm`; sem elas, nada muda. O log
da execução imprime o X0 do material e a espessura em X0. Um nome de
material que o Geant4 não conhece só é recusado no início da simulação, não
no dry run.

Com o solenoide ligado, uma partícula carregada num volume com campo é
morta quando o tempo global passa de 10000 ns (PR 18.4a). Sem isso, um
elétron de baixa energia com momento quase todo transversal pode girar no
vácuo do solenoide sem fim, e o Geant4 não o trata como looper. O corte é
fixo, sem chave. O log imprime uma linha por BC com o número de partículas
mortas e a energia cinética delas; com o solenoide desligado, nada muda.

Valores de referência do ATLAS, de ATLAS Collaboration, *The ATLAS
Experiment at the CERN Large Hadron Collider*, JINST 3 (2008) S08003:

| Grandeza | Valor | Onde |
|---|---|---|
| Campo axial do solenoide | 2 T (1,998 T no centro, a 7,730 kA) | seção 2.1.1, p. 20 |
| Diâmetros interno e externo do solenoide | 2,46 m e 2,56 m | seção 2.1.1, p. 20; tabela 2.1, p. 21 |
| Comprimento axial do solenoide | 5,8 m | seção 2.1.1, p. 20; tabela 2.1, p. 21 |
| Material do conjunto do solenoide | ~0,66 X0 em incidência normal | seção 2.1.1, p. 20 |
| Envelope do detector interno | R < 1150 mm, \|z\| < 3512 mm | tabela 1.2, p. 7 |
| Material até a saída do TRT, η = 0 | 0,469 X0 (R = 1081 mm) | tabela 4.15, p. 107 |
| Material antes do presampler, η ≈ 0 | 1,8 a 2,0 X0, lido do gráfico | figura 5.1, p. 111 |

Em `solenoid_*`, isso dá `solenoid_radius_mm = 1230` (o raio interno) e
`solenoid_half_length_mm = 2900`. O material do ATLAS está distribuído em
raio; um cilindro único com a mesma espessura em X0 é uma aproximação, e a
escolha do material e do raio do cilindro não vem da fonte.

Uma produção com campo ou material é um perfil novo, fora do contrato do
Ciclo 14.

#### Tune A3

`config/pythia_minbias_a3.cmnd` é o `pythia_minbias.cmnd` com o tune A3 do
ATLAS (lacuna 9), com os parâmetros da tabela 5 de ATL-PHYS-PUB-2016-017
traduzidos para os nomes do PYTHIA 8.312. Para usá-lo, aponte
`pythia_config` para ele num `.conf`; a produção continua com o Monash,
padrão do PYTHIA. No PYTHIA 8.312 o A3 não reproduz a seção de choque
inelástica fiducial que a nota publica a 13 TeV (73,5 mb contra 69,9 mb); no
PYTHIA 8.186, a versão da nota, os mesmos parâmetros dão 69,9 mb
(`docs/cycle-18-remaining-gaps/pr-18.2.md`). Uma produção com o A3 é um
perfil novo, fora do contrato do Ciclo 14.

#### Janela de integração

```text
time_window_min_ns = 0
time_window_max_ns = 150
```

As duas chaves andam juntas (lacuna 2); sem elas nada muda. Com elas, o
detector sensível descarta todo passo cujo tempo global, no ponto inicial do
passo, fica fora de `[min, max]`. O tempo é o mesmo de `time_first_ns`:
contado a partir do cruzamento, com o vértice sorteado por
`beam_sigma_t_ns`. O descarte acontece depois da aceitação em η e da
segmentação, então só conta energia que entraria numa célula. O ROOT não
ganha coluna: o log informa, em todo BC, a energia e o número de passos
descartados (`[BC n] janela de tempo: descartados ... MeV em ... passos`).
Mínimo maior que o máximo, valor não finito e uma chave sem a outra são
recusados.

O simulador não tem pile-up fora do tempo: cada BC é transportado sozinho.
A janela corta só a cauda tardia do próprio BC. Valores do ATLAS para
comparar, todos de fonte pública:

| Valor | O que é | Fonte |
|---|---|---|
| 150,5 ns | Tile, digitização: sub-hits com tempo acima disso são ignorados (`MaxHitTime`) | Athena `216c815`, `TileCalorimeter/TileSimAlgs/TileSimAlgs/TileHitVecToCntTool.h`, L151 |
| sem corte | LAr, Geant4: hits tardios não são descartados; acima de 100 ns vão todos para o último bin de tempo | Athena `216c815`, `LArCalorimeter/LArG4/LArG4Code/src/LArG4SimpleSD.cc`, `getTimeBin` |
| 150 ns | Geant4 do ATLAS: nêutrons removidos 150 ns depois da interação primária (corte de tracking, não de hit) | arXiv:1005.4568, seção 5.5 |
| 7 × 25 ns | Tile, leitura: sete amostras espaçadas de 25 ns | arXiv:1007.5423, seções 2 e 3.2 |
| cerca de 460 ns | LAr, leitura: tempo de deriva dos elétrons no calorímetro EM | arXiv:0912.2642, seção 3.4.3 |

As janelas de pile-up da digitização do Athena (LAr EM de −751 a +101 ns,
Tile de −200 a +150 ns, nos mesmos arquivos de configuração) dizem quais
cruzamentos vizinhos entram no BC; elas não têm equivalente aqui. Uma
produção com janela é um perfil novo, fora do contrato do Ciclo 14.

#### Região luminosa

```text
beam_mean_x_mm = -0.75                # centro; ausentes ou 0, nada muda
beam_mean_y_mm = -0.62
beam_mean_z_mm = 0
beam_mean_t_ns = 0
beam_zt_correlation = 0.5             # exige beam_sigma_z_mm e beam_sigma_t_ns > 0
beam_half_crossing_angle_urad = 160   # meio-ângulo, com sinal
beam_crossing_plane = y               # x ou y; só junto com o ângulo
```

Chaves opcionais da lacuna 3, todas desligadas por padrão. O vértice de cada
interação continua vindo dos quatro sorteios gaussianos de `beam_sigma_*`,
sem sorteio novo. O centro é somado a eles. Com correlação ρ, o tempo passa
a ser `ρ (σ_t / σ_z) g_z + √(1 − ρ²) g_t`, o que mantém σ_t e dá
correlação ρ entre z e t. O cruzamento leva o evento do PYTHIA do centro de
massa para o laboratório por um boost no eixo do plano, com
`γβ = v tan α`, em que v = |p|/E dos feixes no centro de massa. Cada feixe
sai inclinado de α no plano escolhido, e α positivo inclina os momentos
para o lado positivo do eixo. O boost vale para momentos e vértices de
produção e acontece antes da auditoria e do corte em η, então a árvore
`generator` e a aceitação já estão no laboratório. O ângulo só vale com
`generator_mode = pythia`.

O ROOT não ganha coluna. Com qualquer chave ligada, o log tem uma linha por
interação, `[BC n] região luminosa: interação k vértice x y z mm t ns beta β`.
São recusados: valor não finito, ρ fora de [−1, 1], ρ sem os dois sigmas,
ângulo sem plano ou plano sem ângulo, plano diferente de x e y, e |α| ≥ π/2.

Referências do ATLAS em Run 3 (fontes em
`docs/cycle-18-remaining-gaps/evidence/pr-18.4/sources.txt`):

| Grandeza | Valor | Fonte |
|---|---|---|
| Centro da região luminosa, x e y | cerca de −0,75 e −0,63 mm, lidos do gráfico | ATLAS, TWiki `BeamSpotPublicResults`, pp 2024 a 13,6 TeV |
| Centro em z | entre −10 e +12 mm ao longo do ano, lido do gráfico | idem |
| σ_x e σ_y | cerca de 6,5 a 8 µm, lidos do gráfico | idem |
| σ_z | cerca de 33 mm (β* = 30 cm) e 35 mm (β* = 36 cm), lidos do gráfico | idem |
| Meio-ângulo no IP1 | 160 µrad, vertical: para baixo em 2022 e 2023, para cima em 2024 | arXiv:2603.21878 (SND@LHC), seção 3 |
| Plano no IP1 em 2025 | horizontal, sem o valor do ângulo na fonte | idem |

Não achei em fonte pública o σ_t da região luminosa do ATLAS em Run 3 nem uma
correlação z-t medida. A fonte do ângulo diz "para cima" e "para baixo" sem
definir o eixo nem o feixe de referência, então não sei qual sinal de α aqui
corresponde a cada caso. Uma produção com qualquer dessas chaves é um
perfil novo, fora do contrato do Ciclo 14.

### `minbias check`

Confere as ferramentas no `PATH` e o commit do build, valida
`config/production.conf` e `config/smoke.conf`, faz o dry-run da produção,
executa o smoke duas vezes com a mesma semente e exige manifestos idênticos,
`AUDIT_RESULT=PASS` nos dois arquivos e igualdade bit a bit entre eles.
Termina com `CHECK_RESULT=PASS commit=<SHA>`. Os arquivos ficam em
`outputs/minbias-check-<data>/`.

`minbias check --full` acrescenta o CTest completo e
`scripts/audit_release.sh`. A auditoria de release só roda com a árvore limpa
e o `HEAD` igual a `origin/master`.

### `minbias inspect`

```bash
./minbias inspect outputs/teste_mu10.root
./minbias inspect depois.root --against antes.root
./minbias inspect --blocks outputs/block-*.root
```

Executa `scripts/inspect_root.C` e `scripts/audit_root.C`. Com `--against`,
compara os dois arquivos com `scripts/compare_root.C`: `events`, `hits` e
`generator` precisam ser idênticos bit a bit, e `metadata` também, exceto
`git_commit` e `git_describe`. Termina com `INSPECT_RESULT=PASS` ou `FAIL`.

Com `--blocks`, executa `scripts/check_blocks.C` sobre os arquivos, em
qualquer ordem, e verifica se formam uma produção dividida com
`--first-bcid`:

- cada bloco cobre exatamente os BCIDs `first_bcid` a
  `first_bcid + events - 1` em `events`, e `hits` e `generator` não têm BCID
  fora desse intervalo;
- ordenados por `first_bcid`, os blocos são contíguos, sem lacuna nem
  sobreposição;
- `metadata` é igual em todos, inclusive `git_commit` e `git_describe`,
  exceto `events`, `first_bcid`, `threads`, `output_file`, `config_file` e as
  linhas correspondentes de `normalized_config`.

Lê só a coluna `bcid` e a `metadata`, sem carregar os arquivos na memória, e
não junta os blocos num arquivo. Não substitui `audit_root.C`, que confere o
esquema de cada arquivo.

### `minbias overlay`

```bash
./minbias overlay outputs/block-*.root --before 2 --after 1 \
    --output outputs/overlay-2-1.root
```

Soma, para cada BC alvo, os depósitos dos BCs vizinhos, de `--before` BCs
antes a `--after` BCs depois (pile-up fora do tempo, lacuna 1). Primeiro
roda `scripts/check_blocks.C` e só segue se os arquivos formarem uma
produção única; depois roda `scripts/overlay_bcs.C`.

A saída é um arquivo ROOT novo; os arquivos de produção não mudam. A árvore
`overlay` tem uma linha por BC alvo, BC de origem e célula: `target_bcid`,
`offset` (origem menos alvo), `source_bcid`, as colunas de célula de `hits`,
`edep_mev` somada nos subeventos, `time_mean_ns` (média ponderada pela
energia) e `time_first_ns`. Os dois tempos ficam no relógio do BC alvo: o
macro soma `offset × --spacing-ns` (25 ns por padrão). A árvore
`overlay_metadata` guarda a janela, o espaçamento, os arquivos de entrada, o
commit deles e o da ferramenta.

BCs alvo cuja janela sai da produção não são escritos; a contagem aparece
em `OVERLAY_TARGETS`. Forma de pulso, ruído e janela de integração ficam
com a ferramenta de digitização. Termina com `OVERLAY_RESULT=PASS` ou
`FAIL`. A saída não pode existir.

### `minbias calibrate`

```bash
./minbias calibrate outputs/overlay-2-1.root \
    --output outputs/overlay-2-1-calibrado.root
```

Aplica as constantes de calibração offline (lacuna 5) a um arquivo de
produção (árvore `hits`) ou a uma saída de `minbias overlay` (árvore
`overlay`), com `scripts/apply_calibration.C`. A saída é um arquivo ROOT
novo, com a árvore de entrada mais a coluna `edep_calibrated_mev`
(`edep_mev` vezes a constante do subdetector), a árvore de metadados da
entrada e `calibration_metadata`, com as constantes, as escalas, o sha256 da
tabela e o commit da ferramenta. A saída do simulador continua em energia
visível; o arquivo de entrada não muda.

A tabela padrão é `config/calibration.csv`; `--table` aceita outra no mesmo
formato. As constantes foram medidas com partícula única no commit
`4013795`: LAr na escala EM, com elétrons de 1 a 100 GeV e |η| de 0,2 a 1,2
(4,154, com dispersão de 6,2% entre os pontos); Tile na escala hadrônica,
com píons de 10 GeV (11,88). A tabela por ponto está em
`config/calibration-points.csv` e foi gerada por
`scripts/calibration_constants.py`. A tabela vale para a geometria e a lista
de física do contrato. Termina com `CALIBRATE_RESULT=PASS` ou `FAIL`. A
saída não pode existir.

Para produções com o solenoide e o material à frente ligados (seção "Campo
solenoidal e material à frente"), há uma segunda tabela,
`config/calibration-material.csv`, medida no commit `634eb1a` com o mesmo
procedimento e a configuração
`docs/cycle-18-remaining-gaps/evidence/pr-18.5/single_particle_material.conf`:
2 T, raio 1230 mm, meia altura 2900 mm, e um cilindro de G4_Al de 1,9 X0
(169,03 mm) com raio interno 1250 mm, fora do campo. A espessura vem da
leitura da figura 5.1 de JINST 3 (2008) S08003 feita no PR 17.4; o
material e o raio são uma escolha, não vêm da fonte. Use-a com
`--table config/calibration-material.csv`. LAr: 5,022, contra 4,154 sem
material; Tile: 11,44, contra 11,88. A constante do LAr varia muito com a
energia e com η (dispersão de 104% entre os pontos), porque o elétron de
baixa energia perde boa parte dela no material antes do calorímetro: a
resposta calibrada vai de 0,49 (1 GeV, η 1,2) a 1,20 (100 GeV, η 1,2). Uma
constante só não descreve bem essa perda. A tabela por ponto está em
`config/calibration-material-points.csv`, e o registro em
`docs/cycle-18-remaining-gaps/pr-18.5.md`.

### `minbias cells`

```bash
./minbias cells outputs/block-*.root --output outputs/cells.root
```

Soma os hits de uma produção por bunch crossing e célula (lacuna 4) e grava
o mapa de células, sem mudar o simulador. Os blocos passam antes por
`minbias inspect --blocks`; o mapa vem de `build/cell_map`, que usa o mesmo
código de segmentação do simulador, e o build precisa ser do commit atual.
O macro `scripts/cells_bcs.C` escreve três árvores:

- `cells`: uma linha por `(bcid, célula)` com depósito, com `cell_id`
  inteiro, os índices da célula, `edep_mev` somado nos subeventos,
  `time_mean_ns` ponderado pela energia, `time_first_ns` mínimo e `n_hits`;
- `cell_map`: as 134.144 células endereçáveis pela segmentação, com faixas
  e centros em η e φ e a coluna `instrumented`. Ela diz se a faixa de η da
  célula cruza a do volume do amostrador; 123.008 cruzam. As outras existem
  na segmentação mas ficam fora do cilindro, por exemplo o EMB1 entre
  |η| = 1,557 e 1,6;
- `cells_metadata`: entradas, commits e contagens, inclusive
  `hits_in_uninstrumented_cells`.

Um hit com `cell_id` fora do mapa ou com índices diferentes dos do mapa faz
a ferramenta falhar sem saída. Termina com `CELLS_RESULT=PASS` ou `FAIL`.
A saída não pode existir.

### Chamada direta e `run.sh`

`build/pythia_geant --help` lista todas as opções do binário, inclusive
`--physics-list`, `--production-cut-mm`, `--generator-mode` e
`--particle-*`, que o `minbias` não expõe. Elas continuam no binário porque as
campanhas históricas as usam. `run.sh` também continua no repositório, como
motor dessas campanhas. Para uso novo, prefira `minbias`.

## Saída ROOT

O arquivo contém quatro TTrees:

| TTree | Conteúdo |
|---|---|
| `events` | metadados do bunch crossing, \(\mu\), interações sorteadas/geradas, falhas, contagens de partículas e seed event-stable do transporte Geant4 |
| `hits` | energia depositada por `(evento, subevento, célula)`, tempo médio ponderado por energia e maior contribuição individual |
| `generator` | registro do gerador para auditoria; preenchido somente com `generator_audit = true` |
| `metadata` | uma entrada por execução com configuração normalizada, política de sementes, versões e proveniência |

Campos principais de `hits`:

```text
run, event, bcid, subevent, cell_id, subdetector, sampling,
side, eta_index, phi_index, eta_center, phi_center,
edep_mev, time_mean_ns, time_first_ns,
leading_pdg, leading_track_id, leading_parent_id
```

A TTree `metadata` em `schema_version = 4` possui uma entrada e 48 branches:

```text
schema_version, project_version, git_commit, git_describe,
root_version, geant4_version, pythia_version,
run, events, first_bcid, threads,
seed_base, geant4_master_seed,
seed_policy, seed_identity, seed_mixer,
pythia_initialization_seed, pythia_seed_max, pythia_reseed_scope,
interaction_mode, mean_interactions, fixed_interactions,
pythia_config, physics_list, production_cut_mm,
beam_sigma_x_mm, beam_sigma_y_mm, beam_sigma_z_mm, beam_sigma_t_ns,
max_abs_eta, transport_neutrinos, generator_audit, check_overlaps,
print_every, config_file, output_file, normalized_config,
generator_mode, single_particle_pdg,
single_particle_kinetic_energy_gev, single_particle_eta, single_particle_phi,
geant4_transport_seed_policy, geant4_transport_seed_identity,
geant4_transport_seed_mixer, geant4_transport_seed_stream,
geant4_transport_seed_max, geant4_transport_reseed_scope
```

A TTree `events` inclui `geant4_transport_seed`, o seed efetivamente instalado para o transporte Geant4 daquele BCID.

Isso permite auditar o arquivo ROOT sem depender do diretório em que a
simulação foi executada.

Mapeamento de `sampling`:

| Código | Sampling |
|---:|---|
| 0 | PSB |
| 1 | EMB1 |
| 2 | EMB2 |
| 3 | EMB3 |
| 4 | TileCal1 |
| 5 | TileCal2 |
| 6 | TileCal3 |
| 7 | TileExt1 |
| 8 | TileExt2 |
| 9 | TileExt3 |

## Validação

O simulador foi validado em ciclos. Os scripts, testes e arquivos `.conf` de
cada ciclo ficam em `validation/cycle-XX/`, e os relatórios e evidências em
`docs/cycle-*`. A tabela de ciclos, com o commit de cada campanha e a pasta
correspondente, está em [`validation/README.md`](validation/README.md). O
protocolo de validação está em [`docs/VALIDATION.md`](docs/VALIDATION.md).

O modo de partícula única (elétrons, fótons e píons em energia, eta e phi
fixos) é um modo de validação: continua no binário e é acessível por
`./minbias run --config validation/cycle-06/single_particle.conf`. O
analisador `single_particle_analyzer` é compilado junto com o simulador; o uso
está em `validation/README.md`.

O contrato físico da produção vigente é o do Ciclo 14, em
[`docs/cycle-14-minimum-bias-physics-production/`](docs/cycle-14-minimum-bias-physics-production/).

## Reprodutibilidade

A identidade científica global de um bunch crossing é `bcid`. O campo `event` é local à execução e pode reiniciar em zero entre jobs particionados.

A geração primária e o transporte Geant4 usam a política `event-stable-v1` com mixer `splitmix64-v1`.

A geração PYTHIA deriva suas sementes de `(seed_base, bcid, subevent, stream)`.
O transporte Geant4 deriva seu seed de `(seed_base, bcid, transport-event stream)`.

O seed de transporte é instalado em `EventAction::BeginOfEventAction`, depois da geração das primárias e antes do tracking.

Worker, número de threads, job, ordem dos shards e `eventId` local não participam da identidade científica do RNG.

O Ciclo 11 validou igualdade canônica de `events`, `hits` e `generator` para execução monolítica versus particionada, rerun exato, ordem inversa dos shards, 1T versus 2T, topologias mistas, interações fixas, Poisson e beam smearing não nulo.

O contrato validado é `(seed_base, bcid, physics configuration) -> mesmo resultado científico canônico` dentro da matriz do Ciclo 11.

Seeds-base distintas continuam produzindo realizações físicas distintas.

As evidências estão em `docs/cycle-11-partition-stable-production/`.

Além da TTree `metadata`, o programa grava `<saida>.manifest.txt` como representação legível da configuração resolvida.

## Operação, falhas e qualidade

Os contratos de publicação transacional, interrupção por sinais, limpeza em falha e recuperação de artefatos residuais estão em `docs/operations/failure-contracts.md`.

Os contratos canônicos de build, CTest, warnings, testes negativos, `clang-format`, `clang-tidy` e coverage estão em `docs/operations/quality-gates.md`.

A organização dos workflows de integração contínua está documentada em `docs/continuous-integration.md`.

## Auditoria de release

Antes de criar uma tag de release, faça o commit da candidata, mantenha a
árvore rastreada limpa e execute a auditoria integrada:

```bash
./scripts/audit_release.sh
```

Ela realiza build limpo, toda a suíte CTest registrada, dry runs, duas execuções
smoke com a mesma semente, auditoria das quatro TTrees, comparação exata do
conteúdo ROOT e inspeção do arquivo-fonte produzido por `git archive`. As
evidências são gravadas sob `outputs/`, que não é versionado.

Leia também:

- `docs/operations/failure-contracts.md`;
- `docs/operations/quality-gates.md`;
- `docs/continuous-integration.md`;
- `docs/ARCHITECTURE.md`;
- `docs/VALIDATION.md`;
- `validation/README.md`;
- `docs/plano-reorganizacao.md`;
- `docs/PROVENANCE_AUDIT.md`;
- `docs/LICENSE_AUDIT.md`;
- `docs/CITATION_AUDIT.md`;
- `docs/ZENODO_AUDIT.md`;
- `docs/TECHNICAL_AUDIT.md`;
- `THIRD_PARTY_NOTICES.md`.

## Referências técnicas

- [PYTHIA 8](https://pythia.org/) e o exemplo oficial
  [`main327`](https://www.pythia.org/latest-manual/examples/main327.html),
  que usa `SoftQCD:inelastic`;
- [Geant4 Book for Application Developers](https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/index.html);
- [exemplos calorimétricos B4 do Geant4](https://geant4.web.cern.ch/documentation/pipelines/master/bfad_html/ForApplicationDevelopers/Examples/BasicCodes.html);
- [guia oficial da lista FTFP_BERT](https://geant4.web.cern.ch/documentation/dev/plg_html/PhysicsListGuide/reference_PL/FTFP_BERT.html);
- [Lorenzetti](https://github.com/lorenzetti-ufrj-br/lorenzetti), usado
  como referência para a estrutura modular e os parâmetros da geometria
  simplificada, e M. V. Araújo et al., *Lorenzetti Showers - A
  general-purpose framework for supporting signal reconstruction and
  triggering with calorimeters*, Computer Physics Communications 286 (2023),
  108671, [doi:10.1016/j.cpc.2023.108671](https://doi.org/10.1016/j.cpc.2023.108671).

## Como citar

O arquivo `CITATION.cff` contém os metadados canônicos. Para reproduzir ou
discutir especificamente a primeira release, use o DOI da versão `v0.1.0`:

> Assis, N. C. N. (2026). *MinBias-Pythia-Geant4* (Version v0.1.0)
> [Computer software]. Zenodo.
> <https://doi.org/10.5281/zenodo.21862455>

O DOI conceitual <https://doi.org/10.5281/zenodo.21862454> representa o projeto
e direciona para sua versão mais recente. O DOI específico acima identifica o
artefato imutável de `v0.1.0`. A cadeia de publicação e as verificações do
registro estão documentadas em `docs/ZENODO_AUDIT.md`.

A citação deste software não substitui a citação do artigo do Lorenzetti quando
os parâmetros da geometria derivada forem relevantes para o trabalho. Consulte
`THIRD_PARTY_NOTICES.md` para a atribuição completa.

## Licença e atribuição

Copyright (C) 2026 Nelson Cevidanes Nascimento de Assis.

O código deste repositório é distribuído sob a **GNU General Public License
v3.0 only**, identificada por `GPL-3.0-only`. Consulte o arquivo `LICENSE`.

Os parâmetros de amostragem em `src/Sampling.cc` foram derivados do exemplo de
geometria ATLAS do Lorenzetti, especificamente de
`geometry/ATLAS/python/ECAL.py` e `TILE.py` no commit
`5929bb15ff193bc63305f8201be7b2eb207d1557`. Eles foram convertidos para
milímetros, simplificados para construção direta no Geant4 e modificados onde
documentado. Nenhum arquivo-fonte do Lorenzetti é incluído literalmente.

PYTHIA, Geant4, ROOT e CMake são projetos independentes, não são incorporados
a este repositório e permanecem sujeitos às respectivas licenças. A análise
detalhada está em `docs/LICENSE_AUDIT.md`.

## Guia de execução do simulador

Para configurar e executar o simulador pela linha de comando, consulte o guia LaTeX completo:

- [Guia de configuração e execução](docs/user-guide/guia_execucao_simulador.tex)
