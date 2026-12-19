# Lacuna 8: escopo para um ciclo próprio

A lacuna 8 de `docs/plano-reorganizacao.md` é a cobertura limitada a
|η| ≤ 1,8, sem EMEC, HEC e FCal. O plano do Ciclo 18 (`plan.md`, seções 1
e 3) a deixou para um ciclo próprio, porque os três são geometria nova
inteira. Este registro não traz código; ele junta o que aquele ciclo vai
precisar.

## O que o simulador tem hoje

Verificado no código em `6901014`:

- dez amostradores, todos cilindros coaxiais (`src/Sampling.cc`): PSB,
  EMB1 a EMB3, TileCal1 a TileCal3 e TileExt1 a TileExt3, estes nos dois
  lados. Cada um é descrito por raio interno, meia altura, centro em z,
  passo em η e em φ e |η| máximo;
- `Subdetector` tem dois valores, `LAr` e `Tile` (`include/Sampling.hh`);
- o `cell_id` empacota 4 bits de amostrador, 1 de lado, 10 de índice em η
  e 8 de índice em φ, 23 bits ao todo, com um `static_assert` sobre esse
  total (`src/CellSegmentation.cc`, `include/CellSegmentation.hh`);
- `Configuration::Validate` recusa `max_abs_eta` acima de 1,8
  (`src/Configuration.cc`);
- `config/calibration.csv` e `config/calibration-material.csv` têm uma
  constante por subdetector, LAr e Tile.

## O que falta, pela fonte

ATLAS Collaboration, *The ATLAS Experiment at the CERN Large Hadron
Collider*, JINST 3 (2008) S08003. É o mesmo PDF do PR 17.4, com o sha256
registrado em `docs/cycle-17-open-gaps/evidence/pr-17.4/sources.txt`
(c31b45ed…). As páginas são as do rodapé do artigo.

| Subdetector | Faixa em \|η\| | Camadas | Granularidade | Onde |
|---|---|---|---|---|
| Presampler do end-cap | 1,5 a 1,8 | 1 | 0,025 × 0,1 | tabela 1.3, p. 9 |
| EMEC, roda externa | 1,375 a 2,5 | 3 (2 em 1,375 a 1,5) | de 0,025/8 × 0,1 a 0,050 × 0,025, conforme a camada e o η | tabela 1.3, p. 9; seção 1.3.1, p. 8 |
| EMEC, roda interna | 2,5 a 3,2 | 2 | 0,1 × 0,1 | tabela 1.3, p. 9; seção 1.3.1, p. 8 |
| HEC | 1,5 a 3,2 | 4 | 0,1 × 0,1 até 2,5; 0,2 × 0,2 acima | tabela 1.3, p. 9; seção 1.3.2, p. 10 |
| FCal | 3,1 a 4,9 | 3 (FCal1, FCal2, FCal3) | em x × y: FCal1 3,0 × 2,6 cm, FCal2 3,3 × 4,2 cm, FCal3 5,4 × 4,7 cm, cerca de quatro vezes mais fina nas bordas | tabela 1.3, p. 9 |

Da seção 1.3.2 (p. 10) e da tabela 5.4 (p. 130):

- HEC: duas rodas por end-cap, cada uma com dois segmentos em
  profundidade; placas de cobre de 25 mm na roda mais próxima do ponto de
  interação e de 50 mm na outra, com 8,5 mm de LAr entre elas; raio
  externo de 2,03 m e raio interno de 0,475 m, ou 0,372 m na região que
  sobrepõe o FCal;
- FCal: três módulos por end-cap, de 45 cm de profundidade cada; FCal1 de
  cobre, FCal2 e FCal3 de tungstênio; gaps de LAr de 0,269, 0,376 e
  0,508 mm; a face da frente fica recuada cerca de 1,2 m em relação à do
  calorímetro EM.

Faltam na fonte acima, e vão precisar de outra fonte citada: as posições
em z de cada roda e de cada módulo, a espessura do chumbo do EMEC em
função de η e a geometria da roda do EMEC em acordeão. O capítulo 5 do
mesmo artigo é o primeiro lugar a procurar; isso não foi feito aqui.

## O que muda no código

Dedução, a partir do código atual e da tabela acima; nada foi testado:

- os amostradores novos são discos ou cones em z, não cilindros em raio.
  `Sampling` e `DetectorConstruction` precisam de outro tipo de volume;
- presampler do end-cap, EMEC, HEC e FCal somam 11 amostradores novos
  (1 + 3 + 4 + 3), contando o lado à parte, como hoje. Com os 10 de hoje
  são 21, acima dos 16 que cabem em 4 bits. O `cell_id` cresce e o
  `static_assert` de 23 bits muda. O amostrador ocupa os bits mais altos;
  se o campo só crescer para cima, os `cell_id` de hoje mantêm o valor;
- o FCal é segmentado em x × y, não em η × φ. `CellSegmentation` precisa de
  um segundo esquema de endereçamento, e o mapa de células do PR 18.1
  (`build/cell_map`) precisa de colunas para ele;
- o limite de `max_abs_eta` sobe de 1,8 para até 4,9;
- as tabelas de calibração precisam de constantes para os subdetectores
  novos, medidas como no PR 17.2 e no 18.5.

Arquivos do inventário da revisão 3
(`docs/cycle-14-minimum-bias-physics-production/evidence/revision-3/physics-contract-files.sha256`)
que mudariam: `include/Sampling.hh`, `src/Sampling.cc`,
`include/CellSegmentation.hh`, `src/CellSegmentation.cc`,
`src/DetectorConstruction.cc` e `src/Configuration.cc`. Se o tipo do
`cell_id` ou as colunas de `hits` mudarem, também `include/RootSchema.hh` e
`src/RootOutput.cc`, e o esquema ROOT passa a 5. Isso pede uma revisão 4 do
contrato.

## O que fica para o ciclo decidir

- se a geometria nova entra por chave, desligada no perfil nominal, como
  nos Ciclos 17 e 18, ou se muda o perfil nominal. A segunda opção muda a
  física da produção do Ciclo 14 e invalida a comparação com ela;
- se o `cell_id` do barril precisa manter o valor de hoje, o que restringe
  o novo empacotamento;
- a fonte para as posições em z e para o EMEC.
