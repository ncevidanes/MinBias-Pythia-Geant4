#!/usr/bin/env bash
# Gate da revisão 3 do contrato (PR 18.6): master em worktree limpo, build novo.
source <home>/miniforge3/bin/activate ambiente_fisica
H=<home>/minbias-work
R=$H/repo
W=$H/gate-r3
E=$H/acceptance/pr-18.6
REF=$(git -C $R rev-parse master)
REV2=docs/cycle-14-minimum-bias-physics-production/evidence/revision-2
mkdir -p $E
[ -d $W ] || git -C $R worktree add -q --detach $W $REF
[ -z "$(git -C $W status --porcelain)" ] || { echo WORKTREE_SUJO; exit 1; }
[ ! -e $W/build ] || { echo BUILD_JA_EXISTE; exit 1; }
cd $W
date -Is > $E/gate.start
(sha256sum -c $REV2/physics-contract-files.sha256 2>&1) > $E/revision-2-check.txt
awk '{print $2}' $REV2/physics-contract-files.sha256 | xargs sha256sum > $E/physics-contract-files.sha256
./minbias build --jobs 6 > $E/build.txt 2>&1 || { echo BUILD_FAIL; exit 1; }
(cd build && ctest -R '^(seed_policy|root_schema|transport_seed_policy|event_state_transport_seed|pythia_reseed|root_schema_contract|integrated_minbias_preflight|integrated_minbias_executor|performance_reproducibility_preflight|performance_reproducibility_analyzer|partition_stability_analyzer|partition_root_adapter|performance_reproducibility_executor)$' --output-on-failure) > $E/production-contract-ctest.txt 2>&1
echo "ctest_exit=$?" >> $E/production-contract-ctest.txt
./build/pythia_geant --config $W/config/production.conf --dry-run > $E/production-dry-run.txt 2>&1
echo "exit=$?" >> $E/production-dry-run.txt
{
echo "baseline_git_commit=$(git rev-parse HEAD)"
echo "feature_branch=master"
echo "logical_cpus=$(nproc)"
grep -E '^MemTotal|^MemAvailable' /proc/meminfo | awk '{n=($1=="MemTotal:")?"mem_total_kb":"mem_available_kb"; print n"="$2}'
echo "filesystem_available_kb=$(df -k --output=avail $W | tail -1 | tr -d ' ')"
echo "cmake_version=$(cmake --version | head -1)"
echo "root_version=$(root-config --version)"
echo "pythia_version=$(grep -h 'PYTHIA_VERSION ' $CONDA_PREFIX/include/Pythia8/Pythia.h | awk '{print $3}')"
echo "geant4_version=$(geant4-config --version)"
} > $E/environment.txt
date -Is > $E/gate.end
