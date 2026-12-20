#!/usr/bin/env bash
# Aceite do PR 19.3 (evidence/pr-19.3/criteria.txt). A = 7d97c71, B = head
# do PR, no worktree W, no disco interno.
source <home>/miniforge3/bin/activate ambiente_fisica
H=<home>/minbias-work
R=$H/repo
W=$H/acc-wt
E=$H/acceptance/pr-19.3
L=$H/acc193
A_REF=7d97c716c8ee56823916a501e3a6d034106250ad
B_REF=$(git -C $R rev-parse cycle-19.3-emec)
[ -d $W ] || git -C $R worktree add -q --detach $W $A_REF
[ -z "$(git -C $W status --porcelain)" ] || { echo WORKTREE_SUJO > $E/acceptance.end; exit 1; }
mkdir -p $E/A $E/B $W/outputs
[ -z "$(ls -A $W/outputs)" ] || { echo OUTPUTS_SUJO > $E/acceptance.end; exit 1; }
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

# B, chave ligada.
(cd $W && ./build/cell_map --endcap > $E/B/cell_map_endcap.csv 2> $E/B/cell_map_endcap.err; echo "exit=$?" >> $E/B/cell_map_endcap.err)
ETAS=1.5,1.55,1.6,1.65,1.7,1.75,1.8,1.85,1.9,1.95,2.0,2.05,2.1,2.15,2.2,2.25,2.3,2.35,2.4,2.45,2.55,2.6,2.65,2.7,2.75,2.8,2.85,2.9,2.95,3.0,3.05,3.1,3.15
(cd $W && ./build/material_scan --config validation/cycle-19/endcap_single_electron.conf --eta $ETAS --phi 0.3 --output $E/B/material_scan.csv > $E/B/material_scan.log 2>&1; echo "exit=$?" >> $E/B/material_scan.log)
SINGLES=""
for eta in 1.65 2.0 2.3 2.8 3.0; do
  sed "s/^single_particle_eta = .*/single_particle_eta = $eta/" $W/validation/cycle-19/endcap_single_electron.conf > $W/validation/cycle-19/acc-e$eta.conf
  runcase B e$eta e$eta --config validation/cycle-19/acc-e$eta.conf --events 20
  rm -f $W/validation/cycle-19/acc-e$eta.conf
  SINGLES="$SINGLES $E/B/e$eta.root:$eta"
done
{ cat $W/config/production.conf; echo "endcap_calorimeters = true"; } | sed 's/^max_abs_eta = .*/max_abs_eta = 4.9/' > $W/config/acc-mb-endcap.conf
runcase B mb-endcap mb --config config/acc-mb-endcap.conf --events 2 --mu 50
rm -f $W/config/acc-mb-endcap.conf

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\",\"$4\")" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{ for c in c1 c2 c4 c5; do cmpr "A $c contra B $c" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done; } > $E/compare.txt
python3 $L/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
{ for c in c1 c2 c4 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt && echo IGUAL; done; } > $E/manifest-diff.txt
{ cmp $E/A/cell_map.csv $E/B/cell_map.csv && echo "CELL_MAP_IDENTICO linhas=$(wc -l < $E/B/cell_map.csv)"; sha256sum $E/A/cell_map.csv $E/B/cell_map.csv; } > $E/cell-map-compare.txt
{
  for f in c1 c2 c4 c5; do echo "== A/$f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/A/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in c1 c2 c3 c4 c5 e1.65 e2.0 e2.3 e2.8 e3.0 mb-endcap; do echo "== B/$f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/B/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
{
  for f in e1.65 e2.0 e2.3 e2.8 e3.0 mb-endcap; do
    echo "== B/$f exit: $(grep exit= $E/B/$f.time)"
    echo "OK=$(grep -c 'OK!' $E/B/$f.log) overlap=$(grep -c 'Overlap is detected' $E/B/$f.log) g4exception=$(grep -c 'G4Exception' $E/B/$f.log)"
  done
} > $E/overlaps.txt
python3 $L/check_endcap.py $E/B/material_scan.csv $E/B/cell_map.csv $E/B/cell_map_endcap.csv $SINGLES --mb $E/B/mb-endcap.root > $E/endcap-checks.txt 2>&1
git -C $W status --short > $E/B/worktree-status.txt
date -Is > $E/acceptance.end
