# Ciclo 19: lacuna 8, calorímetros do end-cap

## Status

Proposta, para revisão no PR 19.0. Nenhum código foi escrito. As decisões
de desenho abaixo foram tomadas pelo responsável em 2026-12-19. Os pontos
marcados como "a decidir" precisam de resposta antes do PR que os usa.

Commit de base: `9b7d8cb` (merge do PR #54, fechamento do Ciclo 18, tag
`cycle-18-remaining-gaps`). A numeração das lacunas é a da seção 2 de
`docs/plano-reorganizacao.md`. O ponto de partida é
`docs/cycle-18-remaining-gaps/lacuna-8-escopo.md`.

## 1. Decisões

| Ponto | Decisão |
|---|---|
| Perfil | A geometria do end-cap entra por uma chave opcional, desligada por padrão e no `production.conf`. Com a chave desligada, a saída fica idêntica à de hoje. |
| EMEC e HEC | Discos em camadas planas de absorvedor e LAr, empilhados em z. É a mesma simplificação do barril, que não tem acordeão. |
| FCal | Células em x × y, como no ATLAS (tabela 1.3 de JINST 3 S08003). |
| Fonte das posições em z e dos raios que faltam | ATLAS Liquid Argon Calorimeter Technical Design Report, CERN/LHCC 96-41, baixado pelo responsável, como nos PRs 17.4 e 18.2. |

Fica fora deste ciclo, como nos anteriores, um contrato para produção com
a chave ligada. Uma produção com o end-cap é um perfil novo.

## 2. O que já existe

Verificado no código em `9b7d8cb`:

- `Sampling` (`include/Sampling.hh`) descreve um cilindro em camadas
  radiais: número de camadas, espessuras de absorvedor e de ativo, raio
  interno, meia altura e centro em z, passos em η e φ e |η| máximo.
  `MakeBarrelSamplings` (`src/Sampling.cc`) monta os dez amostradores;
- `DetectorConstruction::Construct` cria um `G4Tubs` por camada e recusa
  um amostrador com raio interno abaixo de
  `Configuration::kCalorimeterInnerRadiusMm` (1460 mm), usado na
  validação do campo e do material. O EMEC começa em 330 mm e vai falhar
  nessa checagem;
- o mundo é um cilindro de 6000 mm de raio e 10000 mm de meia altura
  (`include/Configuration.hh`), o que já contém o FCal, a cerca de 4,7 m do
  ponto de interação (JINST 3 S08003, seção 5.3.3.1, p. 129);
- o `cell_id` tem 23 bits: 4 de amostrador (os mais altos), 1 de lado, 10
  de η e 8 de φ (`src/CellSegmentation.cc`);
- `Subdetector` tem `LAr` e `Tile`; as tabelas de calibração têm uma
  constante por subdetector;
- `max_abs_eta` é limitado a 1,8 em `Configuration::Validate`;
- `minbias cells` e `build/cell_map` (PR 18.1) escrevem o mapa de células a
  partir de `CellSegmentation`.

## 3. Desenho

### Chave

`endcap_calorimeters = true|false`, falso por padrão. Desligada, nenhum
volume novo é criado, o limite de `max_abs_eta` continua 1,8 e o texto
normalizado e o manifesto não mudam. Ligada, o limite sobe para 4,9.

### Geometria

Cada amostrador do end-cap é um disco em z, dos dois lados, com camadas
de absorvedor e LAr empilhadas em z entre um raio interno e um externo.
`Sampling` ganha o tipo de geometria (cilindro ou disco) e a posição da
face da frente; os amostradores do barril não mudam.

Amostradores novos (JINST 3 S08003, tabela 1.3, p. 9; seções 5.2.3,
p. 116, e 5.3.2, p. 126):

| Amostrador | \|η\| | Absorvedor e ativo, pela fonte |
|---|---|---|
| Presampler do end-cap | 1,5 a 1,8 | só LAr, duas camadas de 2 mm (seção 5.2.3, p. 117) |
| EMEC 1, 2 e 3 | 1,375 a 3,2; a terceira camada só de 1,5 a 2,5 | chumbo de 1,7 mm até \|η\| = 2,5 e de 2,2 mm acima (seção 5.2.1, p. 113); o gap de LAr vem do TDR |
| HEC 1 a 4 | 1,5 a 3,2 | cobre de 25 mm (HEC1) e 50 mm (HEC2), 8,5 mm de LAr; raio externo 2030 mm, interno 372 ou 475 mm |
| FCal 1 a 3 | 3,1 a 4,9 | cobre (FCal1) e tungstênio (FCal2 e 3), gaps de 0,269, 0,376 e 0,508 mm; módulos de 45 cm (tabela 5.4, p. 130) |

A decidir no PR 19.1, depois de ler o TDR: as posições em z das faces de
cada roda e módulo, os raios do FCal e o gap de LAr do EMEC. O EMEC real
tem gap variável com o raio, por causa do acordeão; o valor usado e a
razão dele ficam registrados.

A decidir no PR 19.5: como representar o FCal em camadas. A estrutura real
é uma matriz de metal com eletrodos de haste e tubo paralelos ao feixe. A
proposta é camadas planas com a mesma fração de LAr da fonte.

### Segmentação e `cell_id`

O campo do amostrador passa de 4 para 5 bits, crescendo para cima. Os
`cell_id` de hoje mantêm o valor. EMEC, HEC e presampler do end-cap usam
η × φ, com os passos da tabela 1.3. O FCal usa x × y, num segundo esquema
de endereçamento dentro do mesmo `cell_id`, com os passos da tabela 1.3 e
as bordas mais finas. O mapa de células ganha as colunas de x e y.

A decidir no PR 19.2: se `Subdetector` ganha valores novos (EMEC, HEC,
FCal) ou se continua `LAr`, com a distinção por amostrador. Isso define
quantas constantes de calibração haverá.

### Calibração

`minbias calibrate` mede as constantes dos subdetectores novos com a chave
ligada, como no PR 17.2, e grava uma tabela nova. As tabelas de hoje não
mudam.

## 4. Contrato: revisão 4

Mudam arquivos do inventário da revisão 3: pelo menos `include/Sampling.hh`,
`src/Sampling.cc`, `include/CellSegmentation.hh`, `src/CellSegmentation.cc`,
`src/DetectorConstruction.cc`, `include/Configuration.hh` e
`src/Configuration.cc`. Se as colunas de `hits` mudarem, também
`include/RootSchema.hh` e `src/RootOutput.cc`, e o esquema passa a 5; a
proposta é não mudar `hits`, porque o `cell_id` já identifica a célula e o
mapa traz x e y.

Uma revisão 4 só, no PR 19.7, como nos Ciclos 17 e 18. Entre o primeiro
merge que muda o inventário e o gate da revisão 4, o `master` não fica
autorizado para produção nominal. A revisão 4 declara que o perfil nominal
não muda, e o gate é refeito como na revisão 3.

## 5. Sequência de PRs

| PR | Conteúdo | Prova |
|---|---|---|
| 19.0 | Este plano | Só documentação |
| 19.1 | Fonte: tabela de geometria do end-cap com cada valor citado do TDR e do JINST | Só documentação |
| 19.2 | `Sampling` com discos, `cell_id` de 5 bits, chave `endcap_calorimeters` sem volumes novos | Chave desligada idêntica; `cell_id` do barril inalterado |
| 19.3 | Presampler do end-cap e EMEC | Ver seção 6 |
| 19.4 | HEC | Ver seção 6 |
| 19.5 | FCal, com endereçamento x × y e colunas novas no mapa | Ver seção 6 |
| 19.6 | Constantes de calibração do end-cap | Fechamento como no 17.2 |
| 19.7 | Revisão 4 do contrato e gate refeito | Inventário novo, testes do contrato, dry run |
| 19.8 | Fechamento: plano de reorganização, README do ciclo, auditoria de release | Só documentação e `audit_release.sh` |

O 19.1 vem antes de qualquer código, porque as posições em z não estão no
JINST. Se o TDR não trouxer algum valor, o PR para e leva a questão ao
responsável.

## 6. Critério de aceite

Em todo PR: CTest completo com zero falhas e contagem declarada; os quatro
checks do CI quando o PR muda código; contagens de testes, de arquivos
C/C++ do lightweight e da baseline de cobertura atualizadas onde mudarem.

PRs 19.2 a 19.5, com a chave desligada:

- C1 a C5 do critério do Ciclo 15, A = `9b7d8cb` contra B = head do PR,
  com `events`, `hits`, `generator`, `metadata` e manifesto idênticos fora
  de `git_commit` e `git_describe`;
- `cell_id` de todas as células do barril iguais aos de `9b7d8cb`, pelo
  mapa de células.

PRs 19.3 a 19.5, com a chave ligada:

- nenhuma sobreposição de volumes com `check_overlaps`;
- espessura em X0 e em λ de cada amostrador novo, medida no Geant4 ao
  longo de raios em η fixos, igual à da fonte dentro de uma tolerância
  fixada no PR antes de rodar (por exemplo, EMEC de 24 a 38 X0 entre
  |η| = 1,475 e 2,5, seção 5.2.3, p. 116; FCal1 com 27,6 X0 e 2,66 λ,
  tabela 5.4, p. 130);
- mapa de células: número de células por amostrador igual ao calculado
  da granularidade, sem `cell_id` repetido, e cada hit numa célula do
  mapa;
- varredura em η com partícula única: depósito no subdetector esperado em
  cada faixa da tabela 1.3;
- tempo e memória de um BC de minimum bias com μ = 50 e |η| ≤ 4,9,
  medidos e registrados, sem critério de valor.

Os critérios com a chave ligada ficam fixados antes de rodar. Se um
critério se mostrar mal escolhido depois de ver os dados, o PR registra a
falha e leva a decisão ao responsável antes de qualquer critério novo.

## 7. Riscos

- O TDR é de 1996 e pode diferir da construção final. Quando o JINST, de
  2008, trouxer o mesmo valor, vale o JINST, e a diferença fica
  registrada.
- A região frontal tem fluxo e energia muito maiores que o barril. O
  tempo por BC pode crescer muito com a chave ligada; o 19.5 mede antes de
  qualquer produção.
- Discos planos sem acordeão e um FCal em camadas mudam a resposta em
  relação ao ATLAS; a geometria vale como simplificação, como a do barril.
- O EMEC e o HEC começam em raio menor que o PSB. A checagem de raio
  mínimo em `DetectorConstruction` e a validação do campo e do material
  (PR 17.4) precisam distinguir o barril do end-cap, sem mudar o
  comportamento com a chave desligada.
