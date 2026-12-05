#!/usr/bin/env bash
# Producao Ciclo 14, tentativa 3: fila $1 (0, 1 ou 2) roda os blocos k com k % 3 == $1, em sequencia.
# Cada bloco tem 100 BCs e grava logs/block-NN.end com o codigo de saida.
# Bloco com block-NN.root e .end com exit=0 e pulado, entao relancar a fila retoma do bloco seguinte.
source ~/miniforge3/bin/activate ambiente_fisica
set -u
P=<repo>
L=$P/outputs/cycle14-production
cd $P
lane=$1
for k in $(seq $lane 3 29); do
  n=$(printf %02d $k)
  if [ -f $L/block-$n.root ] && grep -q '^exit=0 ' $L/logs/block-$n.end 2>/dev/null; then continue; fi
  rm -f $L/.block-$n.root.partial.root
  echo "start $(date -Is)" > $L/logs/block-$n.begin
  /usr/bin/time -v ./build/pythia_geant --config $L/config/block-$n.conf > $L/logs/block-$n.log 2> $L/logs/block-$n.time
  echo "exit=$? $(date -Is)" > $L/logs/block-$n.end
done
echo "lane $lane done $(date -Is)" > $L/logs/lane-$lane.end
