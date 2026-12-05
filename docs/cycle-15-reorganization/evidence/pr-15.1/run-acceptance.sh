#!/usr/bin/env bash
# Aceite do PR 15.1 (docs/cycle-15-reorganization/contract.md): A = tag cycle-14.1-pre-reorganization,
# B = head do PR, construidos e executados no mesmo worktree W.
source ~/miniforge3/bin/activate ambiente_fisica
set -u
D=<disco>
P=$D/PythiaGeantOneStage_V06
W=$D/minbias-cycle15-wt
E=$D/cycle15-acceptance/pr-15.1
A_REF=cycle-14.1-pre-reorganization
B_REF=312e83f7ccfbe9cd8ed04561ed1ec594019274d4
mkdir -p $E/A $E/B
git -C $P fetch -q origin cycle-15.1-compare-root-exclusions
[ -d $W ] || git -C $P worktree add --detach $W $A_REF
mkdir -p $W/outputs

build() {
  cmake -S $W -B $W/build -DCMAKE_BUILD_TYPE=Release > $E/$1/configure.log 2>&1 &&
  cmake --build $W/build --parallel 4 > $E/$1/build.log 2>&1
}
runcase() {
  local side=$1 name=$2 out=$3; shift 3
  (cd $W && /usr/bin/time -v ./build/pythia_geant "$@" --output $W/outputs/acc-$out.root \
     > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$out.root $E/$side/$name.root
  mv $W/outputs/acc-$out.root.manifest.txt $E/$side/$name.root.manifest.txt
}

# A
git -C $W checkout -q --detach $A_REF
git -C $W rev-parse HEAD > $E/A/commit.txt
build A || { echo BUILD_A_FAIL > $E/acceptance.end; exit 1; }
sha256sum $W/build/pythia_geant > $E/A/binary.sha256
( runcase A c1 c1 --config config/smoke.conf; runcase A c1-repeat c1 --config config/smoke.conf ) &
runcase A c2 c2 --config config/production.conf --events 20 --mu 50 &
wait

# B
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit.txt
git -C $W status --short > $E/B/worktree-status.txt
build B || { echo BUILD_B_FAIL > $E/acceptance.end; exit 1; }
sha256sum $W/build/pythia_geant > $E/B/binary.sha256
runcase B c1 c1 --config config/smoke.conf &
runcase B c2 c2 --config config/production.conf --events 20 --mu 50 &
wait

cd $W
(sha256sum -c docs/cycle-14-minimum-bias-physics-production/evidence/physics-contract-files.sha256) > $E/contract-hashes.txt 2>&1
ctest --test-dir build -N > $E/B/ctest-list.txt 2>&1
ctest --test-dir build --output-on-failure -j 3 > $E/B/ctest.log 2>&1; echo "ctest_exit=$?" >> $E/B/ctest.log

CMP=$W/scripts/compare_root.C
cmp() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  cmp "A c1 contra A c1-repeat, sem exclusao" $E/A/c1.root $E/A/c1-repeat.root
  cmp "A c1 contra B c1, sem exclusao" $E/A/c1.root $E/B/c1.root
  cmp "A c1 contra B c1, git_commit,git_describe" $E/A/c1.root $E/B/c1.root git_commit,git_describe
  cmp "A c2 contra B c2, sem exclusao" $E/A/c2.root $E/B/c2.root
  cmp "A c2 contra B c2, git_commit,git_describe" $E/A/c2.root $E/B/c2.root git_commit,git_describe
} > $E/compare.txt
{
  for f in c1 c1-repeat c2; do echo "== A $f"; root -l -b -q "scripts/audit_root.C(\"$E/A/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in c1 c2; do echo "== B $f"; root -l -b -q "scripts/audit_root.C(\"$E/B/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
{
  for f in c1 c2; do echo "== $f"; diff -u $E/A/$f.root.manifest.txt $E/B/$f.root.manifest.txt; done
  echo "== c1 A contra c1-repeat A"; diff -u $E/A/c1.root.manifest.txt $E/A/c1-repeat.root.manifest.txt
} > $E/manifest-diff.txt
(cd $E && sha256sum A/*.root A/*.manifest.txt A/binary.sha256 B/*.root B/*.manifest.txt B/binary.sha256) > $E/artifacts.sha256
date -Is > $E/acceptance.end
