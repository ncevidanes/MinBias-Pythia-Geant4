#!/bin/bash
# Campanha de calibração do PR 17.2: elétrons e pi+ de partícula única.
S=<scratch>
O=<disco>/BackUp_Nelson/Doutorado/Pythia/cycle17-acceptance/pr-17.2/campaign
source <home>/miniforge3/bin/activate ambiente_fisica
cd $S/repo
echo "commit: $(git rev-parse HEAD) build: $(grep kGitCommit build/generated/BuildInfo.hh | cut -d'"' -f2)"
date -Is
seed=1700
for pdg in 11 211; do
  for energy in 1 3 10 30 100; do
    for eta in 0.2 0.7 1.2; do
      seed=$((seed + 1))
      name="p${pdg}_e${energy}_eta${eta}"
      start=$(date +%s)
      ./build/pythia_geant --config validation/cycle-06/single_particle.conf \
        --generator-mode single_particle --particle-pdg $pdg \
        --particle-kinetic-energy-gev $energy --particle-eta $eta --particle-phi 0.3 \
        --events 400 --threads 2 --seed $seed --output $O/$name.root > $O/$name.log 2>&1
      code=$?
      echo "$name seed=$seed exit=$code segundos=$(( $(date +%s) - start ))"
    done
  done
done
date -Is
