# Geometria do end-cap: valores e fontes (PR 19.1)

Tabela de cada valor que os PRs 19.3 a 19.5 vão usar, com a fonte. Este PR
não traz código. As decisões do plano (`plan.md`) valem aqui: discos em
camadas planas empilhadas em z, FCal em x × y, chave desligada por padrão.

## Fontes

- **JINST**: ATLAS Collaboration, *The ATLAS Experiment at the CERN Large
  Hadron Collider*, JINST 3 (2008) S08003. É o mesmo PDF do PR 17.4.
  As páginas citadas são as do rodapé do artigo.
- **TDR**: ATLAS Collaboration, *ATLAS Liquid Argon Calorimeter Technical
  Design Report*, CERN/LHCC 96-41, 15 de dezembro de 1996, CDS 331061.
  O PDF foi baixado pelo responsável e é a edição corrigida. Ela avisa que a
  paginação difere um pouco da primeira edição; as páginas citadas são as
  desta. O capítulo 7, do EMEC, não tem camada de texto no PDF e foi lido
  como imagem; o PDF só traz as p. 223 a 249 dele, o que cobre tudo o que é
  citado aqui (`evidence/pr-19.1/sources.txt`).

Os sha256 dos dois PDFs estão em `evidence/pr-19.1/sources.txt`.

Regras de escolha, pelo plano e pelas decisões do responsável em
2026-12-19:

- quando as duas fontes trazem o mesmo valor, vale o JINST, que é de 2008,
  e a diferença fica na seção "Divergências";
- quando o TDR dá o valor em mais de uma condição, vale o frio, de
  operação; quando dá só um valor, ele é tomado como o nominal;
- o HEC começa onde o TDR diz, com as espessuras do JINST.

## Presampler do end-cap

| Grandeza | Valor | Fonte |
|---|---|---|
| \|η\| | 1,5 a 1,8 | JINST, tabela 1.3, p. 9 |
| Posição em z | 3625 mm | TDR, seção 7.4, p. 248 |
| Raios da região ativa | 1232 a 1700 mm | TDR, seção 7.4, p. 248 |
| LAr ativo | duas camadas de 2 mm | JINST, seção 5.2.3, p. 117 |
| Granularidade | Δη × Δφ = 0,025 × 0,1 | JINST, tabela 1.3, p. 9 |

Os raios em z = 3625 mm dão |η| = 1,80 e 1,50. Isso é uma conta
(asinh(z/r)), não está na fonte.

## EMEC

| Grandeza | Valor | Fonte |
|---|---|---|
| \|η\| | 1,375 a 3,2; espessura completa de 1,475 a 3,2 | TDR, seção 7.1, p. 224; JINST, seção 1.3.1, p. 8 |
| Face da frente do volume ativo | z = 3704 mm | TDR, seção 7.1, p. 224 |
| Profundidade do volume ativo | 510 mm | TDR, seção 7.1, p. 224 |
| Raio externo do volume ativo | 2034 mm | TDR, seção 7.1, p. 224 |
| Borda interna | cone de 4,7°, raio de 302 mm na face da frente | TDR, seção 7.1, p. 224 |
| Fronteira entre as rodas | \|η\| = 2,5, fenda de cerca de 3 mm | TDR, seção 7.1, p. 225; JINST, seção 5.2.3, p. 116 |
| Chumbo | 1,7 mm na roda externa, 2,2 mm na interna | JINST, seção 5.2.1, p. 113; TDR, seções 7.1 e 7.2.1, p. 225 e 228 |
| Aço inox | duas folhas de 0,2 mm por absorvedor | JINST, seção 5.2.1, p. 113; TDR, seção 7.2.1, p. 228 |
| Adesivo de fibra de vidro (prepreg) | duas camadas de 0,15 mm por absorvedor | TDR, seção 7.1, p. 225 |
| Gap de LAr | 0,9 a 2,7 mm na roda externa, 1,5 a 2,7 mm na interna, crescendo com o raio | TDR, seção 7.1, p. 226 |
| Camadas em profundidade | 3 de 1,5 a 2,5; 2 de 1,375 a 1,5 e de 2,5 a 3,2 | JINST, tabela 1.3, p. 9 |
| Fronteiras em profundidade, roda externa | primeira e segunda em cerca de 6 X0, contando o material à frente; a segunda termina depois de 24 X0 | TDR, seção 7.1, p. 226 |
| Primeira camada da roda interna | 24 X0 | TDR, seção 7.1, p. 226 |
| Espessura total | de 24 a 38 X0 entre \|η\| = 1,475 e 2,5; de 26 a 36 X0 entre 2,5 e 3,2 | JINST, seção 5.2.3, p. 116 |
| Granularidade | a da tabela 1.3 | JINST, tabela 1.3, p. 9; igual à das tabelas 7-1 e 7-2 do TDR, p. 226 e 227 |

Contas, não da fonte: a borda interna em z = 3704 mm e r = 302 mm dá
η = 3,20, então o cone de 4,7° é a linha de η = 3,2. O raio externo de
2034 mm dá η = 1,361 na face da frente e 1,475 na de trás (z = 4214 mm),
de acordo com a faixa de espessura completa.

Limitação para o PR 19.3. Num disco de composição constante, a espessura
em X0 ao longo de um raio projetivo cai devagar quando |η| sobe. O ATLAS vai
de 24 a 38 X0 porque o gap de LAr fica menor quando o raio diminui.
Representar isso exige gaps diferentes por faixa de raio. A escolha fica para o 19.3, com o critério
de X0 fixado antes de rodar.

## HEC

| Grandeza | Valor | Fonte |
|---|---|---|
| \|η\| | 1,5 a 3,2 | JINST, tabela 1.3, p. 9 |
| Frente do HEC | z = 4262 mm | TDR, tabela 8-1, p. 280 |
| HEC1 | placa da frente de 12,5 mm e 24 placas de 25 mm de cobre, 24 gaps de 8,5 mm; 816,5 mm | JINST, seção 5.3.2.1, p. 126; figura 5.15, p. 127 |
| Espaço entre as rodas | 40,5 mm | JINST, figura 5.15, p. 127, e TDR, figura 8-1, p. 279 (1818 − 816,5 − 961) |
| HEC2 | placa da frente de 25 mm e 16 placas de 50 mm de cobre, 16 gaps de 8,5 mm; 961 mm | JINST, seção 5.3.2.1, p. 126; figura 5.15, p. 127 |
| Raio externo do cobre | 2030 mm | JINST, seção 5.3.2.1, p. 126; TDR, tabela 8-1, p. 280 |
| Raio interno do cobre | 372 mm nas nove primeiras placas do HEC1, 475 mm nas demais | JINST, seção 5.3.2.1, p. 126; TDR, tabela 8-1, p. 280 |
| Fração de amostragem | 4,4% no HEC1, 2,2% no HEC2 | JINST, seção 5.3.2.1, p. 126 |
| Seções de leitura | 4: duas por roda | JINST, seção 1.3.2, p. 10 |
| Primeira seção do HEC1 | gaps 1 a 8 | JINST, figura 5.15, p. 127; TDR, seção 8.2, p. 281 |
| Granularidade | 0,1 × 0,1 até \|η\| = 2,5; 0,2 × 0,2 acima | JINST, tabela 1.3, p. 9 |

Posições que saem dessas escolhas: o HEC1 vai de 4262 a 5078,5 mm e o
HEC2 de 5119 a 6080 mm. As nove placas de raio 372 mm terminam em
4542,5 mm, antes da frente do FCal1.

Dedução, não verificada: a segunda roda é lida em duas seções de 8 gaps.
O JINST diz que cada roda tem duas seções e que cada célula soma oito ou
dezesseis pads (seção 5.3.2.1, p. 128). O HEC1 tem 24 gaps, 8 + 16, e o HEC2
tem 16, o que dá 8 + 8. O TDR, de 1996, lê o HEC2 numa seção só.

## FCal

| Grandeza | FCal1 | FCal2 | FCal3 | Fonte |
|---|---|---|---|---|
| Face da frente (frio) | 4668,5 mm | 5123 mm | 5597,5 mm | TDR, tabela 9-1, p. 326 |
| Face de trás (frio) | 5120 mm | 5573 mm | 6047,5 mm | TDR, tabela 9-1, p. 326 |
| Raio externo (frio) | 455 mm | 455 mm | 455 mm | TDR, tabela 9-1, p. 326 |
| Raio interno | 72 mm | 79 mm | 86 mm | TDR, tabela 9-1, p. 326 |
| Absorvedor | cobre | tungstênio | tungstênio | JINST, tabela 5.4, p. 130 |
| Gap de LAr | 0,269 mm | 0,376 mm | 0,508 mm | JINST, tabela 5.4, p. 130 |
| Espaçamento entre tubos | 7,5 mm | 8,179 mm | 9,0 mm | TDR, tabela 9-1, p. 326 |
| Diâmetro da linha média do gap | 5,00 mm | 5,125 mm | 6,00 mm | TDR, tabela 9-1, p. 326 |
| X0 | 27,6 | 91,3 | 89,2 | JINST, tabela 5.4, p. 130 |
| λ | 2,66 | 3,68 | 3,60 | JINST, tabela 5.4, p. 130 |
| Granularidade x × y | 3,0 × 2,6 cm | 3,3 × 4,2 cm | 5,4 × 4,7 cm | JINST, tabela 1.3, p. 9 |
| Faixa com a granularidade da linha acima | 3,15 a 4,30 | 3,24 a 4,50 | 3,32 a 4,60 | JINST, tabela 1.3, p. 9 |

Fora dessa faixa, até 3,10, 3,20 ou 3,29 por dentro do raio e até 4,83, 4,81
ou 4,75 por fora, a granularidade é cerca de quatro vezes mais fina (JINST,
tabela 1.3, p. 9). O FCal2 e o FCal3 têm placas de cobre de 2,35 cm nas duas
pontas (JINST, seção 5.3.3.2, p. 131).

Dedução, não verificada: a fração de LAr de cada módulo. Ela é a área do
anel do gap, π × diâmetro × gap, sobre a área da célula de uma rede
triangular de tubos, (√3/2) × espaçamento². Dá 8,7% no FCal1, 10,4% no
FCal2 e 13,7% no FCal3. A conta mistura o gap do JINST com o diâmetro e o
espaçamento do TDR, e supõe a rede triangular que a figura 5.20 do JINST
(p. 131) sugere. Ela serve de ponto de partida para o PR 19.5, que decide
como representar o FCal em camadas.

## Divergências entre as fontes

| Grandeza | TDR (1996) | JINST (2008) | Usado |
|---|---|---|---|
| Presampler do end-cap, LAr ativo | 6 mm, com o desenho ainda em aberto (seção 7.4, p. 248) | duas camadas de 2 mm (p. 117) | JINST |
| Roda do EMEC, raios externo e interno | 2077 mm na temperatura ambiente (p. 223); ativo de 302 a 2034 mm | 2098 e 330 mm na temperatura ambiente (p. 116) | TDR, para o volume ativo; o JINST não dá o volume ativo |
| Espessura da roda do EMEC | 632 mm na temperatura ambiente; ativo de 510 mm | 63 cm (p. 116) | TDR, para o volume ativo |
| Extensão do HEC em z | 4262 a 6120 mm, 1858 mm (tabela 8-1, p. 280); 1818 mm de cobre na figura 8-1 (p. 279) | 1818 mm de cobre (figura 5.15, p. 127) | frente da tabela 8-1 e espessuras da figura; os 40 mm da tabela 8-1 além do cobre ficam como estrutura fora do modelo |
| Seções de leitura do HEC2 | uma (p. 281) | duas (p. 10) | JINST |
| Gap do FCal | 0,250, 0,375 e 0,400 mm (tabela 9-1) | 0,269, 0,376 e 0,508 mm (tabela 5.4) | JINST |
| Eletrodos do FCal | 12000, 10000 e 8000 | 12260, 10200 e 8224 | JINST, só para registro; o modelo não usa |
| Frente do FCal | 4668,5 mm, frio | cerca de 4,7 m (p. 129) | TDR |

## O que a fonte não dá

- O gap de LAr do EMEC em cada raio: o TDR dá só a faixa. O PR 19.3
  decide a representação.
- A posição em z das fronteiras entre as camadas do EMEC: a fonte as dá
  em X0. O PR 19.3 converte com o X0 da composição usada e registra a
  conta.
- A estrutura em volta do FCal (tubo de suporte, plugue de blindagem) e a
  dos criostatos. Elas ficam fora do modelo, como no barril.
