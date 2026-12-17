#!/usr/bin/env bash
# PR 18.2, C3: Monash contra A3 no simulador, 20 BCs (0 a 19), mu = 50, sementes da produção.
source ~/miniforge3/bin/activate ambiente_fisica
R=<scratch>/repo
E=<disco>/Doutorado/Pythia/cycle18-acceptance/pr-18.2
cd $R
git rev-parse HEAD > $E/commit.txt
./minbias build --jobs 4 > $E/build.log 2>&1; echo "build_exit=$?" >> $E/build.log
date -Is > $E/c3.start
for f in 0 10; do
  for t in monash a3; do
    systemd-run --user --scope -q -p MemoryMax=2G -p MemorySwapMax=0 /usr/bin/time -v ./minbias run --config $E/$t-$f.conf > $E/$t-$f.log 2> $E/$t-$f.time &
  done
  wait
done
date -Is > $E/c3.end
python3 -I <scratch>/a3/compare.py $E/monash-0.root $E/monash-10.root -- $E/a3-0.root $E/a3-10.root > $E/compare.txt 2>&1
