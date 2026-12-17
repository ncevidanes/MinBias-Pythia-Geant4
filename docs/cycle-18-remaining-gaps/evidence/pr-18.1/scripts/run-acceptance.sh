#!/usr/bin/env bash
# Aceite do PR 18.1 na produção do Ciclo 14 (blocos 00 e 01; lacuna com 00 e 02).
source ~/miniforge3/bin/activate ambiente_fisica
R=<scratch>/repo
A=<scratch>/acc181
P=<disco>/Doutorado/Pythia/PythiaGeantOneStage_V06/outputs/cycle14-production
E=<disco>/Doutorado/Pythia/cycle18-acceptance/pr-18.1
mkdir -p $E
cd $R
git rev-parse HEAD > $E/commit.txt; git status --short > $E/worktree-status.txt
date -Is > $E/acceptance.start
./minbias build --jobs 4 > $E/build.log 2>&1; echo "build_exit=$?" >> $E/build.log
ls -l $P/block-00.root $P/block-01.root $P/block-02.root > $E/inputs.txt
(cd $P && sha256sum block-00.root block-01.root block-02.root) >> $E/inputs.txt
/usr/bin/time -v ./minbias cells $P/block-00.root $P/block-01.root --output $E/cells-00-01.root > $E/cells-00-01.log 2> $E/cells-00-01.time; echo "exit=$?" >> $E/cells-00-01.time
/usr/bin/time -v python3 -I $A/verify_cells.py $E/cells-00-01.root $P/block-00.root $P/block-01.root > $E/verify-00-01.txt 2> $E/verify-00-01.time; echo "exit=$?" >> $E/verify-00-01.time
./minbias cells $P/block-00.root $P/block-02.root --output $E/cells-00-02.root > $E/cells-00-02.log 2>&1; echo "exit=$?" >> $E/cells-00-02.log
ls -l $E/cells-00-01.root > $E/outputs.txt; ls $E/cells-00-02.root* >> $E/outputs.txt 2>&1
date -Is > $E/acceptance.end
