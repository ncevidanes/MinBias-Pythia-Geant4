#!/usr/bin/env bash
# Aceite do PR 17.4, chaves desligadas (docs/cycle-17-open-gaps/plan.md, seção 6).
# A = fe689ab, B = commit do PR, no worktree W.
# Chaves desligadas: C1, C2, C3 (--threads 2, por chave), C4 e C5, A contra B.
# As chaves ligadas têm script próprio.
source <home>/miniforge3/bin/activate ambiente_fisica
S=<scratch>
D=<disco>/Doutorado/Pythia
W=$D/minbias-cycle15-wt
E=$D/cycle17-acceptance/pr-17.4
SC=$D/cycle15-acceptance/pr-15.7/scripts
A_REF=fe689ab
B_REF=$(git -C $S/repo rev-parse cycle-17.4-field-material)
mkdir -p $E/A $E/B $E/invalid $W/outputs
cp $D/cycle15-acceptance/pr-15.7/c5.conf $W/outputs/acc-c5.conf
date -Is > $E/acceptance.start

runcase() {
  local side=$1 name=$2 out=$3; shift 3
  (cd $W && /usr/bin/time -v ./build/pythia_geant "$@" --output $W/outputs/acc-$out.root > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$out.root $E/$side/$name.root
  mv $W/outputs/acc-$out.root.manifest.txt $E/$side/$name.root.manifest.txt
}
PROD="--config config/production.conf --events 20 --mu 50"

# A
git -C $W fetch -q origin
git -C $W checkout -q --detach $A_REF
git -C $W rev-parse HEAD > $E/A/commit.txt
# Build limpo: a primeira execução caiu no meio do build quando o disco
# USB desconectou.
cmake --build $W/build --target clean > /dev/null 2>&1
(cd $W && ./minbias build --jobs 4 > $E/A/build.log 2>&1) || { echo BUILD_A_FAIL > $E/acceptance.end; exit 1; }
( runcase A c1 c1 --config config/smoke.conf
  runcase A c4 c4 --config validation/cycle-06/single_particle.conf
  runcase A c5 c5 --config outputs/acc-c5.conf ) &
runcase A c2 c2 $PROD &
wait

# B
git -C $W fetch -q $S/repo cycle-17.4-field-material
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit.txt
(cd $W && ./minbias build --jobs 4 > $E/B/build.log 2>&1) || { echo BUILD_B_FAIL > $E/acceptance.end; exit 1; }

( runcase B c1 c1 --config config/smoke.conf
  runcase B c4 c4 --config validation/cycle-06/single_particle.conf
  runcase B c5 c5 --config outputs/acc-c5.conf ) &
( runcase B c2 c2 $PROD
  runcase B c3 c2 $PROD --threads 2 ) &
wait

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  for c in c1 c2 c4 c5; do cmpr "A $c contra B $c, git_commit,git_describe" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
} > $E/compare.txt
python3 $SC/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
{
  for c in c1 c2 c4 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt && echo IGUAL; done
} > $E/manifest-diff.txt
{
  for f in A/c1 A/c2 A/c4 A/c5; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in B/c1 B/c2 B/c3 B/c4 B/c5; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
rm -f $W/outputs/acc-c5.conf
git -C $W status --short > $E/B/worktree-status.txt
date -Is > $E/acceptance.end
