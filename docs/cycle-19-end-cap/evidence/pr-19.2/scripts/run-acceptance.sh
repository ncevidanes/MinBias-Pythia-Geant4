#!/usr/bin/env bash
# Aceite do PR 19.2 (evidence/pr-19.2/criteria.txt). A = 3119ae7, B = head
# do PR, no worktree W, no disco interno.
source <home>/miniforge3/bin/activate ambiente_fisica
H=<home>/minbias-work
R=$H/repo
W=$H/acc-wt
E=$H/acceptance/pr-19.2
L=$H/acc192
A_REF=3119ae7ddf86900fb4886af72126667fa100a29b
B_REF=$(git -C $R rev-parse cycle-19.2-cellid-subdetector)
[ -d $W ] || git -C $R worktree add -q --detach $W $A_REF
[ -z "$(git -C $W status --porcelain)" ] || { echo WORKTREE_SUJO > $E/acceptance.end; exit 1; }
mkdir -p $E/A $E/B $W/outputs
# c5.conf fica em config/ para que pythia_config = pythia_minbias.cmnd
# resolva para o .cmnd versionado do próprio worktree.
date -Is > $E/acceptance.start

runcase() {
  local side=$1 name=$2 out=$3; shift 3
  (cd $W && /usr/bin/time -v ./build/pythia_geant "$@" --output $W/outputs/acc-$out.root > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$out.root $E/$side/$name.root
  mv $W/outputs/acc-$out.root.manifest.txt $E/$side/$name.root.manifest.txt
}
PROD="--config config/production.conf --events 20 --mu 50"

for side in A B; do
  ref=$A_REF; [ $side = B ] && ref=$B_REF
  git -C $W checkout -q --detach $ref
  git -C $W rev-parse HEAD > $E/$side/commit.txt
  (cd $W && ./minbias build --jobs 4 > $E/$side/build.log 2>&1) || { echo BUILD_${side}_FAIL > $E/acceptance.end; exit 1; }
  (cd $W && ./build/cell_map > $E/$side/cell_map.csv 2> $E/$side/cell_map.err; echo "exit=$?" >> $E/$side/cell_map.err)
  cp $L/c5.conf $W/config/acc-c5.conf
  ( runcase $side c1 c1 --config config/smoke.conf
    runcase $side c4 c4 --config validation/cycle-06/single_particle.conf
    runcase $side c5 c5 --config config/acc-c5.conf ) &
  runcase $side c2 c2 $PROD &
  wait
  rm -f $W/config/acc-c5.conf
done
# B: C3 com saída acc-c2.root (procedimento do Ciclo 15).
runcase B c3 c2 $PROD --threads 2
# B: G6, production.conf com endcap_calorimeters = false, saída acc-c2.root.
{ cat $W/config/production.conf; echo "endcap_calorimeters = false"; } > $W/config/acc-c2off.conf
runcase B c2off c2 --config config/acc-c2off.conf --events 20 --mu 50
# B: G7, dry run com true e com valor não booleano.
for v in true sim; do
  { cat $W/config/production.conf; echo "endcap_calorimeters = $v"; } > $W/config/acc-g7.conf
  (cd $W && ./build/pythia_geant --config config/acc-g7.conf --dry-run > $E/B/g7-$v.log 2>&1; echo "exit=$?" >> $E/B/g7-$v.log)
done
rm -f $W/config/acc-c2off.conf $W/config/acc-g7.conf

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\",\"$4\")" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{ for c in c1 c2 c4 c5; do cmpr "A $c contra B $c" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
  cmpr "A c2 contra B c2off" $E/A/c2.root $E/B/c2off.root git_commit,git_describe,normalized_config; } > $E/compare.txt
python3 $L/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
{ for c in c1 c2 c4 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt && echo IGUAL; done
  echo "== A c2 contra B c2off (só a linha config pode diferir)"; diff $E/A/c2.root.manifest.txt $E/B/c2off.root.manifest.txt; echo "diff_exit=$?"; } > $E/manifest-diff.txt
{ cmp $E/A/cell_map.csv $E/B/cell_map.csv && echo "CELL_MAP_IDENTICO linhas=$(wc -l < $E/B/cell_map.csv)"; sha256sum $E/A/cell_map.csv $E/B/cell_map.csv; } > $E/cell-map-compare.txt
{
  for f in c1 c2 c4 c5; do echo "== A/$f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/A/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in c1 c2 c3 c4 c5 c2off; do echo "== B/$f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/B/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
git -C $W status --short > $E/B/worktree-status.txt
date -Is > $E/acceptance.end
