#!/bin/bash
# Aceite do PR 17.1 num trecho da produção do Ciclo 14.
S=<scratch>
P=<disco>/Doutorado/Pythia/PythiaGeantOneStage_V06/outputs/cycle14-production
O=<disco>/Doutorado/Pythia/cycle17-acceptance/pr-17.1
source ~/miniforge3/bin/activate ambiente_fisica
mkdir -p $O; rm -f $O/*.root
cd $S/repo
echo "commit da ferramenta: $(git rev-parse HEAD)"; date -Is
echo "== overlay dos blocos 00 e 01, 2 antes e 1 depois"
/usr/bin/time -f "tempo=%e s memoria_max=%M kB" ./minbias overlay $P/block-01.root $P/block-00.root \
  --before 2 --after 1 --output $O/overlay-00-01.root > $O/overlay.log 2> $O/overlay.time; echo "exit=$?"
grep -E "BLOCKS_RESULT|OVERLAY_" $O/overlay.log; tail -1 $O/overlay.time
ls -l $O/overlay-00-01.root | awk '{print "tamanho_saida=" $5 " bytes"}'
du -cb $P/block-00.root $P/block-01.root | tail -1 | awk '{print "tamanho_entrada=" $1 " bytes"}'
echo "== conservação e tempo contra os hits originais"
printf "$P/block-00.root\n$P/block-01.root\n" > $O/hits.list
/usr/bin/time -f "tempo=%e s memoria_max=%M kB" root -l -b -q "$S/acc171/verify_overlay.C+(\"$O/overlay-00-01.root\",\"$O/hits.list\")" 2>&1 | grep -E "^VERIFY|tempo="
echo "== controle negativo: blocos 00 e 02 (lacuna 100 a 199)"
./minbias overlay $P/block-00.root $P/block-02.root --before 1 --after 1 --output $O/gap.root > $O/gap.log 2>&1; echo "exit=$?"
grep -E "^\[FAIL\]|BLOCKS_RESULT|OVERLAY_RESULT" $O/gap.log; test -e $O/gap.root && echo "saida criada" || echo "nenhuma saida criada"
date -Is
