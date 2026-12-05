#!/usr/bin/env bash
# Aceite do PR 15.2 (docs/cycle-15-reorganization/contract.md). A = tag, B = head do PR, mesmo worktree W.
source ~/miniforge3/bin/activate ambiente_fisica
set -u
D=<disco>
P=$D/PythiaGeantOneStage_V06
W=$D/minbias-cycle15-wt
E=$D/cycle15-acceptance/pr-15.2
PROD=$P/outputs/cycle14-production/block-00.root
A_REF=cycle-14.1-pre-reorganization
B_REF=0c1314286681a3e12bccc45399a92caa8dd598a2
mkdir -p $E/A $E/B $W/outputs
git -C $P fetch -q origin cycle-15.2-minbias-cli

# C5: sigmas de feixe nao nulos e first_bcid = 100.
sed -e 's/^events = .*/events = 5/' -e 's/^first_bcid = .*/first_bcid = 100/' \
    -e 's/^beam_sigma_x_mm = .*/beam_sigma_x_mm = 0.015/' -e 's/^beam_sigma_y_mm = .*/beam_sigma_y_mm = 0.015/' \
    -e 's/^beam_sigma_z_mm = .*/beam_sigma_z_mm = 45.0/' -e 's/^beam_sigma_t_ns = .*/beam_sigma_t_ns = 0.18/' \
    -e "s|^pythia_config = .*|pythia_config = $W/config/pythia_minbias.cmnd|" \
    -e "s|^output = .*|output = $W/outputs/acc-c5-default.root|" \
    -e 's/^# Produção: .*/# Caso C5 do aceite do Ciclo 15./' $P/config/production.conf > $W/outputs/acc-c5.conf
cp $W/outputs/acc-c5.conf $E/c5.conf

runcase() {  # lado nome saida comando...
  local side=$1 name=$2 out=$3; shift 3
  (cd $W && /usr/bin/time -v "$@" --output $W/outputs/acc-$out.root > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$out.root $E/$side/$name.root
  mv $W/outputs/acc-$out.root.manifest.txt $E/$side/$name.root.manifest.txt
}
direct() { local side=$1 name=$2 out=$3; shift 3; runcase $side $name $out ./build/pythia_geant "$@"; }
viamb() { local name=$1 out=$2; shift 2; runcase B $name $out ./minbias run "$@"; }

# A
git -C $W checkout -q --detach $A_REF
git -C $W rev-parse HEAD > $E/A/commit.txt
(cd $W && cmake -S $W -B $W/build -DCMAKE_BUILD_TYPE=Release > $E/A/configure.log 2>&1 && cmake --build $W/build --parallel 4 > $E/A/build.log 2>&1) || { echo BUILD_A_FAIL > $E/acceptance.end; exit 1; }
sha256sum $W/build/pythia_geant > $E/A/binary.sha256
( direct A c1 c1 --config config/smoke.conf; direct A c4 c4 --config config/single_particle.conf; direct A c5 c5 --config outputs/acc-c5.conf ) &
direct A c2 c2 --config config/production.conf --events 20 --mu 50 &
wait
$W/build/single_particle_analyzer --input $E/A/c4.root --summary-csv $E/A/c4-summary.csv --sampling-csv $E/A/c4-sampling.csv > $E/A/c4-analyzer.log 2>&1

# B
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit.txt
git -C $W status --short > $E/B/worktree-status.txt
(cd $W && ./minbias run --dry-run > $E/B/run-before-build.log 2>&1; echo "exit=$?" >> $E/B/run-before-build.log)
(cd $W && ./minbias build --jobs 4 > $E/B/build.log 2>&1) || { echo BUILD_B_FAIL > $E/acceptance.end; exit 1; }
sha256sum $W/build/pythia_geant > $E/B/binary.sha256
( direct B c1 c1 --config config/smoke.conf; viamb c1-minbias c1 --config config/smoke.conf
  direct B c4 c4 --config config/single_particle.conf; viamb c4-minbias c4 --config config/single_particle.conf
  direct B c5 c5 --config outputs/acc-c5.conf; viamb c5-minbias c5 --config outputs/acc-c5.conf ) &
( direct B c2 c2 --config config/production.conf --events 20 --mu 50; viamb c2-minbias c2 --config config/production.conf --events 20 --mu 50 ) &
( direct B c3 c3 --config config/production.conf --events 20 --mu 50 --threads 2; viamb c3-minbias c3 --config config/production.conf --events 20 --mu 50 --threads 2 ) &
wait
$W/build/single_particle_analyzer --input $E/B/c4.root --summary-csv $E/B/c4-summary.csv --sampling-csv $E/B/c4-sampling.csv > $E/B/c4-analyzer.log 2>&1

cd $W
sha256sum -c docs/cycle-14-minimum-bias-physics-production/evidence/physics-contract-files.sha256 > $E/contract-hashes.txt 2>&1
ctest --test-dir build -N > $E/B/ctest-list.txt 2>&1
ctest --test-dir build --output-on-failure -j 3 > $E/B/ctest.log 2>&1; echo "ctest_exit=$?" >> $E/B/ctest.log
./minbias check > $E/B/minbias-check.log 2>&1; echo "exit=$?" >> $E/B/minbias-check.log
./minbias inspect $E/B/c2.root --against $E/A/c2.root > $E/B/minbias-inspect.log 2>&1; echo "exit=$?" >> $E/B/minbias-inspect.log

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  for c in c1 c2 c4 c5; do cmpr "A $c contra B $c, git_commit,git_describe" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
  cmpr "A c2 contra B c3 (threads 2), git_commit,git_describe,threads" $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads
  for c in c1 c2 c3 c4 c5; do cmpr "B $c direto contra B $c via minbias, sem exclusao" $E/B/$c.root $E/B/$c-minbias.root; done
} > $E/compare.txt
{
  for f in c1 c2 c4 c5; do echo "== A $f"; root -l -b -q "scripts/audit_root.C(\"$E/A/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in c1 c2 c3 c4 c5 c1-minbias c2-minbias c3-minbias c4-minbias c5-minbias; do echo "== B $f"; root -l -b -q "scripts/audit_root.C(\"$E/B/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
{
  for c in c1 c2 c4 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt; done
  for c in c1 c2 c3 c4 c5; do echo "== B $c direto contra via minbias"; diff -u $E/B/$c.root.manifest.txt $E/B/$c-minbias.root.manifest.txt; done
} > $E/manifest-diff.txt
{
  for f in summary sampling; do echo "== c4-$f.csv A contra B"; cmp $E/A/c4-$f.csv $E/B/c4-$f.csv && echo IDENTICOS; done
} > $E/csv-compare.txt
python3 $E/scripts/compare_prefix.py $E/B/c2-minbias.root $PROD > $E/prefix-vs-production.json 2>&1
(cd $E && sha256sum A/*.root A/*.manifest.txt A/*.csv B/*.root B/*.manifest.txt B/*.csv c5.conf) > $E/artifacts.sha256
date -Is > $E/acceptance.end
