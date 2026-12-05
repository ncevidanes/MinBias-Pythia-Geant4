#!/usr/bin/env bash
# C3 refeito com a mesma saida de C2 (acc-c2.root), para que output_file coincida.
# A primeira execucao usou acc-c3.root por erro do roteiro; esta em B/c3-superseded/.
source ~/miniforge3/bin/activate ambiente_fisica
set -u
D=<disco>; E=$D/cycle15-acceptance/pr-15.2; W=$D/minbias-cycle15-wt
run() { local name=$1; shift
  (cd $W && /usr/bin/time -v "$@" --output $W/outputs/acc-c2.root > $E/B/$name.log 2> $E/B/$name.time); echo "exit=$?" >> $E/B/$name.time
  mv $W/outputs/acc-c2.root $E/B/$name.root; mv $W/outputs/acc-c2.root.manifest.txt $E/B/$name.root.manifest.txt; }
run c3 ./build/pythia_geant --config config/production.conf --events 20 --mu 50 --threads 2
run c3-minbias ./minbias run --config config/production.conf --events 20 --mu 50 --threads 2
cd $W
{ for f in c3 c3-minbias; do echo "== B $f"; root -l -b -q "scripts/audit_root.C(\"$E/B/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done; } > $E/audit-c3.txt
{ echo "== A c2 contra B c3, compare_root.C, git_commit,git_describe,threads,normalized_config"; root -l -b -q "scripts/compare_root.C(\"$E/A/c2.root\",\"$E/B/c3.root\",\"git_commit,git_describe,threads,normalized_config\")" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'
  echo "== B c3 direto contra B c3 via minbias, compare_root.C, sem exclusao"; root -l -b -q "scripts/compare_root.C(\"$E/B/c3.root\",\"$E/B/c3-minbias.root\")" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; } > $E/compare-c3.txt
python3 $E/scripts/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
python3 $E/scripts/compare_keyed.py $E/B/c3.root $E/B/c3-minbias.root "" > $E/c3-keyed-direct-vs-minbias.json
{ echo "== A c2 contra B c3"; diff -u $E/A/c2.root.manifest.txt $E/B/c3.root.manifest.txt; echo "== B c3 direto contra via minbias"; diff -u $E/B/c3.root.manifest.txt $E/B/c3-minbias.root.manifest.txt; } > $E/manifest-diff-c3.txt
date -Is > $E/rerun-c3.end
