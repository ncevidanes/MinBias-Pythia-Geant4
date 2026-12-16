# Ciclo 17: lacunas 1, 5, 7 e 10

## Status

Concluído em 2026-12-16; o fechamento está em `README.md`, nesta pasta.
O texto abaixo é o plano como foi aprovado no PR 17.0. As decisões de
desenho foram tomadas pelo responsável em 2026-12-15; as decisões tomadas
durante os PRs estão nos registros de cada um.

Commit de base: `fe689ab` (merge do PR #38, auditoria de release depois do
Ciclo 16). A numeração das lacunas é a da seção 2 de
`docs/plano-reorganizacao.md`.

## 1. Decisões

| Lacuna | Decisão | Toca o contrato? |
|---|---|---|
| 1. Pile-up fora do tempo | Overlay offline: uma ferramenta nova soma, para cada BC alvo, os hits dos BCs vizinhos com o tempo deslocado. O simulador não muda. | Não |
| 5. Só energia visível | Constantes de calibração offline, medidas com o modo de partícula única que já existe, e uma ferramenta que as aplica. A saída do simulador continua em energia visível. | Não |
| 7. Sem campo nem material à frente | Campo solenoidal uniforme e um cilindro de material antes do PSB, ambos por chaves novas do `.conf`, desligados por padrão. | Sim, revisão 2 |
| 10. μ constante | Chave nova `mu_profile` com o μ de cada BCID num arquivo de texto. Sem a chave, vale o μ constante de hoje. | Sim, revisão 2 |

As lacunas 2, 3, 4, 8 e 9 ficam fora deste ciclo.

## 2. O que já existe e é aproveitado

Verificado no código em `fe689ab`:

- os hits guardam `bcid`, `time_mean_ns` (média ponderada pela energia) e
  `time_first_ns` por `(bcid, subevento, célula)` (`include/RootSchema.hh`,
  `src/EventState.cc`);
- a tabela `events` tem `mu_configured` por BC (`src/RootOutput.cc`), hoje
  sempre igual a `mean_interactions`;
- o número de interações de cada BC é sorteado por `DrawStablePoisson` com
  semente derivada do BCID (`src/PrimaryGeneratorAction.cc`). Trocar a média
  por uma média por BCID não muda a identidade aleatória;
- `minbias inspect --blocks` (PR 16.2) confere que os blocos de entrada de
  uma ferramenta offline são contíguos e do mesmo commit;
- o modo `single_particle` dispara uma partícula da origem com energia, η e
  φ fixos (`validation/cycle-06/`);
- só as camadas ativas são sensíveis (`DetectorConstruction::ConstructSDandField`).
  A "sampling fraction" dos Ciclos 6.3 a 6.5 é a fração da energia
  depositada em cada sampling, não a razão entre energia visível e energia
  total.

## 3. Desenho por lacuna

### Lacuna 1: overlay offline

Entrada: um ou mais arquivos de produção que passem em
`minbias inspect --blocks`. Parâmetros: BCs antes e depois do alvo (`k₋`,
`k₊`) e espaçamento entre bunches, 25 ns por padrão.

Para cada BC alvo `n` e cada vizinho `m` de `n − k₋` a `n + k₊`, os hits de
`m` entram com `offset = m − n` e com os dois tempos deslocados em
`offset × espaçamento`. Os subeventos de um mesmo BC são somados por célula.
A saída é um arquivo ROOT novo com uma árvore `overlay`
(`target_bcid`, `offset`, célula, `edep_mev`, `time_mean_ns`,
`time_first_ns`) e uma árvore de metadados com os parâmetros, os arquivos
de entrada e o `git_commit` deles. Os arquivos de produção não são
alterados.

Os BCs alvo cuja janela sai do intervalo disponível não são escritos. A
ferramenta informa quantos foram omitidos.

Forma de pulso, ruído e janela de integração continuam com a ferramenta de
digitização (decisão D3 do plano de reorganização). O overlay entrega a
energia por célula, por BC de origem e com o tempo relativo ao BC alvo.

A decidir no PR 17.1: o overlay vira o subcomando `minbias overlay` ou fica
como macro chamado diretamente. A seção 3 do plano de reorganização fixou
quatro subcomandos.

### Lacuna 5: constantes de calibração offline

Medição com o modo `single_particle`, sem mudar o simulador:

- LAr: elétrons em alguns valores de energia e de η dentro da aceitação
  do LAr (|η| ≤ 1.6 em `src/Sampling.cc`). A
  constante é `E_feixe / <E_visível>` somada nos samplings do LAr. A
  linearidade entre as energias é registrada;
- Tile: a decidir no PR 17.2. Elétrons disparados da origem chegam ao Tile
  depois do LAr, então a medição direta da escala EM do Tile não é possível
  com o modo atual. As opções são: múons (sinal de MIP), píons com a
  escala hadrônica declarada como tal, ou um modo de partícula com posição
  de origem configurável, que tocaria arquivos do contrato.

Saída: uma tabela versionada (por exemplo `config/calibration-em-scale.csv`)
com constante, incerteza estatística, energias, η, commit e configuração da
medição; e uma ferramenta que lê um arquivo de hits e escreve a energia na
escala EM. A tabela vale para a geometria e a lista de física do contrato.
Se o PR 17.4 for usado com material à frente, a tabela deve ser refeita
para essa configuração.

### Lacuna 7: campo magnético e material à frente

Chaves novas, todas opcionais:

- `solenoid_field_tesla` (0 desliga), `solenoid_radius_mm`,
  `solenoid_half_length_mm`: campo axial uniforme num volume de vácuo
  centrado na origem, com `G4UniformMagField` no gerenciador de campo
  desse volume;
- `upstream_material` (nome NIST do Geant4, vazio desliga),
  `upstream_inner_radius_mm`, `upstream_thickness_mm`,
  `upstream_half_length_mm`: um cilindro de material entre a origem e o
  PSB.

A validação recusa volumes que se sobreponham ao PSB (r = 1460 mm) ou entre
si. Os valores de referência do ATLAS (campo do solenoide, raio,
comprimento e espessura de material à frente do calorímetro em
comprimentos de radiação) entram no PR 17.4 com a fonte citada. Hoje não
estão conferidos, e por isso este plano não os fixa.

### Lacuna 10: perfil de μ por BCID

`mu_profile = caminho`. O arquivo tem uma linha `bcid mu` por BCID, com
comentários `#`. A validação exige `interaction_mode = poisson`, μ finito e
não negativo, BCIDs sem repetição e cobertura de todos os BCIDs da
execução. μ = 0 representa um bunch vazio. A coluna `mu_configured` passa a
gravar o μ do BCID. `mean_interactions` continua obrigatória e é ignorada
quando há perfil, o que fica registrado no manifesto.

### Proveniência e esquema nas lacunas 7 e 10

O esquema ROOT continua o 4. As chaves novas só aparecem em
`normalized_config` e no manifesto quando estão ativas. Com isso, uma
configuração que não as usa gera exatamente o mesmo manifesto e a mesma
`metadata` de antes, e o C1 a C5 do critério do Ciclo 15 podem ser
comparados sem exclusões além de `git_commit` e `git_describe`. Com
`mu_profile`, o manifesto também grava o SHA-256 do arquivo de perfil.

## 4. Contrato: revisão 2

Os PRs 17.3 e 17.4 mudam arquivos do inventário de 19
(`evidence/revision-1/physics-contract-files.sha256`):
`include/Configuration.hh`, `src/Configuration.cc`,
`src/PrimaryGeneratorAction.cc`, `src/RootOutput.cc` (17.3) e
`src/DetectorConstruction.cc` (17.4). Pela regra de `gate-closure.md`, isso
exige uma revisão do contrato antes de outra produção.

Proposta: uma revisão 2 só, no PR 17.5, cobrindo os dois. Entre o merge do
17.3 e o fechamento do gate da revisão 2, o `master` não fica autorizado
para produção nominal. A revisão 2 declara que o perfil nominal não muda:
`config/production.conf` e `config/pythia_minbias.cmnd` mantêm os hashes,
as chaves novas ficam desligadas, e o inventário ganha os arquivos novos
que passarem a fazer parte da física. O gate é refeito como na revisão 1:
inventário, os 13 testes do contrato, dry run de `production.conf` e
ambiente.

Uma produção com campo, material ou perfil de μ seria um perfil novo, com
contrato próprio. Não faz parte deste ciclo.

## 5. Sequência de PRs

| PR | Conteúdo | Prova |
|---|---|---|
| 17.0 | Este plano | Só documentação |
| 17.1 | Lacuna 1: ferramenta de overlay, testes sintéticos | Ver seção 6 |
| 17.2 | Lacuna 5: medição, tabela de constantes, ferramenta que as aplica | Ver seção 6 |
| 17.3 | Lacuna 10: `mu_profile` | Ver seção 6 |
| 17.4 | Lacuna 7: campo e material opcionais | Ver seção 6 |
| 17.5 | Revisão 2 do contrato e gate refeito | Inventário novo, 13 testes do contrato, dry run |
| 17.6 | Fechamento: plano de reorganização atualizado, README do ciclo, auditoria de release | Só documentação e `audit_release.sh` |

Os PRs 17.1 e 17.2 são independentes dos demais. O 17.4 vem depois do 17.3
porque os dois mexem em `Configuration`.

## 6. Critério de aceite

Em todo PR: CTest completo com zero falhas e contagem declarada; os quatro
checks do CI; contagens de testes, de arquivos C/C++ do lightweight e da
baseline de cobertura atualizadas onde mudarem.

PRs 17.1 e 17.2, sem mudança no simulador:

- `git diff` vazio em `src/`, `include/`, `app/` e `config/production.conf`
  em relação à base, e `sha256sum -c` do inventário da revisão 1 aprovado;
- 17.1: conservação (a soma de `edep_mev` no overlay, por BC de origem, é
  igual à soma dos hits daquele BC), deslocamento de tempo exato em
  múltiplos do espaçamento, omissão correta nas bordas, falha com blocos
  não contíguos; execução sobre blocos gerados localmente e sobre um trecho
  da produção do Ciclo 14, com tempo e memória medidos;
- 17.2: constantes com incerteza estatística declarada; fechamento (a
  ferramenta aplicada aos próprios arquivos de medição devolve a energia do
  feixe dentro da incerteza); evidência da linearidade.

PRs 17.3 e 17.4, com as chaves novas desligadas:

- C1 a C5 do critério do Ciclo 15, A = `fe689ab` contra B = head do PR, com
  `events`, `hits`, `generator`, `metadata` e manifesto idênticos fora de
  `git_commit` e `git_describe`.

PR 17.3, com a chave ligada:

- perfil constante igual a 50 em todos os BCIDs reproduz o C2 bit a bit em
  `events`, `hits` e `generator`;
- BCIDs com μ = 0 têm zero interações e zero hits;
- `mu_configured` igual ao perfil em todos os BCs;
- perfis inválidos (BCID repetido ou ausente, μ negativo, modo `fixed`)
  recusados com mensagem própria.

PR 17.4, com as chaves ligadas:

- campo: píons de partícula única em η = 0, com pT abaixo e acima do limiar
  em que a hélice alcança o raio do PSB. Abaixo, nenhum depósito; acima, o
  desvio em φ dos depósitos compatível com o valor analítico;
- material: elétrons perdem energia visível de forma compatível com a
  espessura em comprimentos de radiação;
- configurações inválidas (sobreposição com o PSB, material inexistente)
  recusadas.

## 7. Riscos

- O overlay multiplica os dados por `k₋ + k₊ + 1`. A soma por célula reduz o
  volume em relação aos hits por subevento, mas o tamanho final só será
  conhecido no PR 17.1.
- Com campo, partículas de baixo pT circulam até sair do volume ou ser
  descartadas, e o custo de CPU por BC pode subir. O PR 17.4 mede isso.
- A medição do Tile na lacuna 5 depende de uma decisão física ainda aberta.
