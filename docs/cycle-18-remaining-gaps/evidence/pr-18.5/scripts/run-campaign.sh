#!/bin/bash
# Campanha de calibração com material do PR 18.5: o procedimento do PR 17.2
# com evidence/pr-18.5/single_particle_material.conf.
R=<home>/minbias-work/repo
O=<home>/minbias-work/acceptance/pr-18.5/campaign
C=docs/cycle-18-remaining-gaps/evidence/pr-18.5/single_particle_material.conf
source <home>/miniforge3/bin/activate ambiente_fisica
cd $R
mkdir -p $O
echo "commit: $(git rev-parse HEAD) build: $(grep kGitCommit build/generated/BuildInfo.hh | cut -d'"' -f2)"
date -Is
seed=1700
for pdg in 11 211; do
  for energy in 1 3 10 30 100; do
    for eta in 0.2 0.7 1.2; do
      seed=$((seed + 1))
      name="p${pdg}_e${energy}_eta${eta}"
      start=$(date +%s)
      /usr/bin/time -v ./build/pythia_geant --config $C \
        --generator-mode single_particle --particle-pdg $pdg \
        --particle-kinetic-energy-gev $energy --particle-eta $eta --particle-phi 0.3 \
        --events 400 --threads 2 --seed $seed --output $O/$name.root > $O/$name.log 2> $O/$name.time
      code=$?
      echo "$name seed=$seed exit=$code segundos=$(( $(date +%s) - start )) rss_kb=$(grep -oP 'Maximum resident set size \(kbytes\): \K\d+' $O/$name.time)"
    done
  done
done
date -Is
