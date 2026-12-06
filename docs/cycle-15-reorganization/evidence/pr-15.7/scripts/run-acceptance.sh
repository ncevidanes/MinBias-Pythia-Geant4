#!/usr/bin/env bash
# Aceite do PR 15.7 (docs/cycle-15-reorganization/contract.md, com as emendas 1 e 2).
# A = tag, B = head do PR, mesmo worktree W. Roteiro do 15.4 (C1 a C7) acrescido de:
#   F1: production.conf --events 20 --mu 50 --first-bcid 20, direto e via minbias, contra os
#       BCIDs 20 a 39 de block-00.root;
#   F2: production.conf --events 10 --mu 50 --first-bcid 95, contra os BCIDs 95 a 104, que
#       atravessam block-00.root e block-01.root;
#   F3: C5 com --first-bcid 100, igual ao valor do .conf, contra o C5 sem a opcao, sem exclusao.
# E da evidencia do gate do Ciclo 14 em B: CTest do contrato, dry-run, ambiente e inventario.
source ~/miniforge3/bin/activate ambiente_fisica
set -u
D=<disco>/Doutorado/Pythia
P=$D/PythiaGeantOneStage_V06
W=$D/minbias-cycle15-wt
E=$D/cycle15-acceptance/pr-15.7
E4=$D/cycle15-acceptance/pr-15.4
PRODDIR=$P/outputs/cycle14-production
A_REF=cycle-14.1-pre-reorganization
B_REF=8fc62cf6579c760daf8e5c4aefd1b7eaba2cef67
CONTRACT=docs/cycle-14-minimum-bias-physics-production/evidence/physics-contract-files.sha256
CONTRACT_TESTS='^(seed_policy|root_schema|transport_seed_policy|event_state_transport_seed|pythia_reseed|root_schema_contract|integrated_minbias_preflight|integrated_minbias_executor|performance_reproducibility_preflight|performance_reproducibility_analyzer|partition_stability_analyzer|partition_root_adapter|performance_reproducibility_executor)$'
mkdir -p $E/A $E/B $E/gate $W/outputs
git -C $P fetch -q origin cycle-15.7-first-bcid
date -Is > $E/acceptance.start

cp $E/c5.conf $W/outputs/acc-c5.conf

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
sha256sum $W/build/pythia_geant $W/build/single_particle_analyzer > $E/A/binary.sha256
( direct A c1 c1 --config config/smoke.conf; direct A c4 c4 --config config/single_particle.conf; direct A c5 c5 --config outputs/acc-c5.conf
  direct A c6 c6 --config config/neutrinos_smoke.conf; direct A c7 c7 --config config/poisson_mu2.conf --events 5 ) &
direct A c2 c2 --config config/production.conf --events 20 --mu 50 &
wait
$W/build/single_particle_analyzer --input $E/A/c4.root --summary-csv $E/A/c4-summary.csv --sampling-csv $E/A/c4-sampling.csv > $E/A/c4-analyzer.log 2>&1

# B
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit.txt
git -C $W status --short > $E/B/worktree-status.txt
(cd $W && ./minbias build --jobs 4 > $E/B/build.log 2>&1) || { echo BUILD_B_FAIL > $E/acceptance.end; exit 1; }
sha256sum $W/build/pythia_geant $W/build/single_particle_analyzer > $E/B/binary.sha256
C4B=validation/cycle-06/single_particle.conf
PROD="config/production.conf --events 20 --mu 50"
( direct B c1 c1 --config config/smoke.conf; viamb c1-minbias c1 --config config/smoke.conf
  direct B c4 c4 --config $C4B; viamb c4-minbias c4 --config $C4B
  direct B c5 c5 --config outputs/acc-c5.conf; viamb c5-minbias c5 --config outputs/acc-c5.conf
  direct B f3 c5 --config outputs/acc-c5.conf --first-bcid 100
  direct B c6 c6 --config validation/cycle-08/neutrinos_smoke.conf; direct B c7 c7 --config validation/cycle-07/poisson_mu2.conf --events 5
  direct B f2 f2 --config config/production.conf --events 10 --mu 50 --first-bcid 95 ) &
# C2, C3 e F1 gravam no mesmo caminho (acc-c2.root, para que output_file coincida com o C2 de A),
# por isso rodam em serie.
( direct B c2 c2 --config $PROD; viamb c2-minbias c2 --config $PROD
  direct B c3 c2 --config $PROD --threads 2; viamb c3-minbias c2 --config $PROD --threads 2
  direct B f1 c2 --config $PROD --first-bcid 20; viamb f1-minbias c2 --config $PROD --first-bcid 20 ) &
wait
$W/build/single_particle_analyzer --input $E/B/c4.root --summary-csv $E/B/c4-summary.csv --sampling-csv $E/B/c4-sampling.csv > $E/B/c4-analyzer.log 2>&1

cd $W
# Gate do Ciclo 14 em B, no formato de docs/cycle-14-minimum-bias-physics-production/evidence/.
sha256sum -c $CONTRACT > $E/contract-hashes.txt 2>&1; echo "exit=$?" >> $E/contract-hashes.txt
awk '{print $2}' $CONTRACT | xargs sha256sum > $E/gate/physics-contract-files.sha256
ctest --test-dir build -R "$CONTRACT_TESTS" --output-on-failure > $E/gate/production-contract-ctest.txt 2>&1; echo "ctest_exit=$?" >> $E/gate/production-contract-ctest.txt
./build/pythia_geant --config config/production.conf --dry-run > $E/gate/production-dry-run.txt 2>&1; echo "exit=$?" >> $E/gate/production-dry-run.txt
{
  echo "baseline_git_commit=$(cat $E/B/commit.txt)"
  echo "feature_branch=cycle-15.7-first-bcid"
  echo "logical_cpus=$(nproc)"
  awk '/MemTotal/{print "mem_total_kb="$2} /MemAvailable/{print "mem_available_kb="$2}' /proc/meminfo
  echo "filesystem_available_kb=$(df -k --output=avail $W | tail -1 | tr -d ' ')"
  echo "cmake_version=$(cmake --version | sed -n 1p)"
  echo "root_version=$(root-config --version)"
  echo "pythia_version=$(pythia8-config --version 2>/dev/null || grep -m1 -o '8\.[0-9]*' $(pythia8-config --includedir)/Pythia8/Pythia.h)"
  echo "geant4_version=$(geant4-config --version)"
} > $E/gate/environment.txt
ctest --test-dir build -N > $E/B/ctest-list.txt 2>&1
ctest --test-dir build --output-on-failure -j 3 > $E/B/ctest.log 2>&1; echo "ctest_exit=$?" >> $E/B/ctest.log
./minbias check > $E/B/minbias-check.log 2>&1; echo "exit=$?" >> $E/B/minbias-check.log

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  for c in c1 c2 c5; do cmpr "A $c contra B $c, git_commit,git_describe" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
  for c in c4 c6 c7; do
    cmpr "A $c contra B $c, git_commit,git_describe (controle: config_file deve diferir)" $E/A/$c.root $E/B/$c.root git_commit,git_describe
    cmpr "A $c contra B $c, git_commit,git_describe,config_file,normalized_config (item 3, mudanca de pasta)" $E/A/$c.root $E/B/$c.root git_commit,git_describe,config_file,normalized_config
  done
  for c in c1 c2 c4 c5 f1; do cmpr "B $c direto contra B $c via minbias, sem exclusao" $E/B/$c.root $E/B/$c-minbias.root; done
  cmpr "B f3 (C5 com --first-bcid 100) contra B c5, sem exclusao" $E/B/c5.root $E/B/f3.root
  cmpr "B f1 contra B c2 (controle: deve diferir)" $E/B/c2.root $E/B/f1.root
} > $E/compare.txt
python3 $E/scripts/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
python3 $E/scripts/compare_keyed.py $E/B/c3.root $E/B/c3-minbias.root "" > $E/c3-keyed-direct-vs-minbias.json
python3 $E/scripts/compare_keyed.py $E/A/c2.root $E4/A/c2.root "" > $E/a-c2-vs-pr154-a-c2.json
for c in c4 c6 c7; do python3 $E/scripts/normalized_config_diff.py $E/A/$c.root $E/B/$c.root config > $E/$c-normalized-config-diff.json; done
{
  for f in c1 c2 c4 c5 c6 c7; do echo "== A $f"; root -l -b -q "scripts/audit_root.C(\"$E/A/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in c1 c2 c3 c4 c5 c6 c7 f1 f2 f3 c1-minbias c2-minbias c3-minbias c4-minbias c5-minbias f1-minbias; do echo "== B $f"; root -l -b -q "scripts/audit_root.C(\"$E/B/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
{
  for c in c1 c2 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt; done
  for c in c4 c6 c7; do echo "== A $c contra B $c, sem a linha config = (item 3)"; diff -u <(grep -v '^config = ' $E/A/$c.root.manifest.txt) <(grep -v '^config = ' $E/B/$c.root.manifest.txt); done
  echo "== A c2 contra B c3"; diff -u $E/A/c2.root.manifest.txt $E/B/c3.root.manifest.txt
  for c in c1 c2 c3 c4 c5 f1; do echo "== B $c direto contra via minbias"; diff -u $E/B/$c.root.manifest.txt $E/B/$c-minbias.root.manifest.txt; done
  echo "== B c5 contra B f3"; diff -u $E/B/c5.root.manifest.txt $E/B/f3.root.manifest.txt
  echo "== B c2 contra B f1 (esperado: so first_bcid)"; diff -u $E/B/c2.root.manifest.txt $E/B/f1.root.manifest.txt
} > $E/manifest-diff.txt
{
  echo "== c4-summary.csv A contra B, sem git_commit (emenda 2)"; python3 $E/scripts/compare_csv_without_column.py $E/A/c4-summary.csv $E/B/c4-summary.csv git_commit
  echo "== c4-sampling.csv A contra B, byte a byte"; cmp $E/A/c4-sampling.csv $E/B/c4-sampling.csv && echo "CSV_RESULT=PASS"
} > $E/csv-compare.txt
python3 $E/scripts/compare_prefix.py $E/B/c2-minbias.root $PRODDIR/block-00.root > $E/prefix-vs-production.json 2>&1
python3 $E/scripts/compare_range.py $E/B/f1.root $PRODDIR/block-00.root > $E/f1-vs-production.json 2>&1
python3 $E/scripts/compare_range.py $E/B/f1-minbias.root $PRODDIR/block-00.root > $E/f1-minbias-vs-production.json 2>&1
python3 $E/scripts/compare_range.py $E/B/f2.root $PRODDIR/block-00.root $PRODDIR/block-01.root > $E/f2-vs-production.json 2>&1
(cd $E && sha256sum A/*.root A/*.manifest.txt A/*.csv B/*.root B/*.manifest.txt B/*.csv c5.conf) > $E/artifacts.sha256
date -Is > $E/acceptance.end
