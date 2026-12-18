#!/usr/bin/env bash
# Aceite do PR 18.4a (evidence/pr-18.4a/criteria.txt). A = a16ddff, B = head
# do PR, no worktree W, no disco interno.
source <home>/miniforge3/bin/activate ambiente_fisica
H=<home>/minbias-work
R=$H/repo
W=$H/acc-wt
E=$H/acceptance/pr-18.4a
L=$H/acc184a
A_REF=a16ddff2694c3ab859cee4e22a515f987d60f688
B_REF=$(git -C $R rev-parse cycle-18.4a-solenoid-time-cut)
[ -d $W ] || git -C $R worktree add -q --detach $W $A_REF
[ -z "$(git -C $W status --porcelain)" ] || { echo WORKTREE_SUJO > $E/acceptance.end; exit 1; }
mkdir -p $E/A $E/B $W/outputs
cp $L/c5.conf $W/outputs/acc-c5.conf
cp $R/docs/cycle-18-remaining-gaps/evidence/pr-18.4a/single_particle_material.conf $W/outputs/acc-material.conf
date -Is > $E/acceptance.start

runcase() {
  local side=$1 name=$2; shift 2
  (cd $W && /usr/bin/time -v ./build/pythia_geant "$@" --output $W/outputs/acc-$name.root > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$name.root $E/$side/$name.root
  mv $W/outputs/acc-$name.root.manifest.txt $E/$side/$name.root.manifest.txt
}
PROD="--config config/production.conf --events 20 --mu 50"
SP="--config outputs/acc-material.conf --generator-mode single_particle --particle-phi 0.3 --events 400 --threads 1"

for side in A B; do
  ref=$A_REF; [ $side = B ] && ref=$B_REF
  git -C $W checkout -q --detach $ref
  git -C $W rev-parse HEAD > $E/$side/commit.txt
  (cd $W && ./minbias build --jobs 4 > $E/$side/build.log 2>&1) || { echo BUILD_${side}_FAIL > $E/acceptance.end; exit 1; }
  ( runcase $side c1 --config config/smoke.conf
    runcase $side c4 --config validation/cycle-06/single_particle.conf
    runcase $side c5 --config outputs/acc-c5.conf
    runcase $side f6e $SP --particle-pdg 11 --particle-kinetic-energy-gev 10 --particle-eta 0.7 --seed 1708
    runcase $side f6p $SP --particle-pdg 211 --particle-kinetic-energy-gev 10 --particle-eta 0.2 --seed 1722 ) &
  runcase $side c2 $PROD &
  wait
done
start=$(date +%s)
(cd $W && timeout -s KILL 300 ./build/pythia_geant --config outputs/acc-material.conf --generator-mode single_particle --particle-pdg 11 --particle-kinetic-energy-gev 100 --particle-eta 0.7 --particle-phi 0.3 --events 1 --first-bcid 106 --threads 1 --seed 1714 --output $W/outputs/acc-f7.root > $E/B/f7.log 2>&1)
echo "exit=$? segundos=$(( $(date +%s) - start ))" > $E/B/f7.time
mv $W/outputs/acc-f7.root* $E/B/ 2>/dev/null
runcase B c3 $PROD --threads 2

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\",\"git_commit,git_describe\")" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{ for c in c1 c2 c4 c5 f6e f6p; do cmpr "A $c contra B $c" $E/A/$c.root $E/B/$c.root; done; } > $E/compare.txt
python3 $L/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
{ for c in c1 c2 c4 c5 f6e f6p; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt && echo IGUAL; done; } > $E/manifest-diff.txt
{
  for c in c1 c2 c3 c4 c5 f6e f6p f7; do echo "== B $c: $(grep -c '\] corte de tempo no campo' $E/B/$c.log) linhas de corte por BC, $(grep -c '^Corte de tempo no campo' $E/B/$c.log) linha de início"; done
  grep '\] corte de tempo no campo' $E/B/f7.log
} > $E/time-cut-lines.txt
{
  for f in A/c1 A/c2 A/c4 A/c5 A/f6e A/f6p; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in B/c1 B/c2 B/c3 B/c4 B/c5 B/f6e B/f6p; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
rm -f $W/outputs/acc-c5.conf $W/outputs/acc-material.conf
git -C $W status --short > $E/B/worktree-status.txt
date -Is > $E/acceptance.end
