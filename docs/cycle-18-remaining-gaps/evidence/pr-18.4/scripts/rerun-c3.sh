#!/usr/bin/env bash
# PR 18.4, terceira execução do C3: saída acc-c2.root, como no procedimento do
# Ciclo 15 e no PR 18.3, para o K3 comparar metadata e normalized_config.
source <home>/miniforge3/bin/activate ambiente_fisica
D=<disco>/Doutorado/Pythia
W=$D/minbias-cycle15-wt
E=$D/cycle18-acceptance/pr-18.4
SC=$D/cycle15-acceptance/pr-15.7/scripts
[ "$(git -C $W rev-parse HEAD)" = "$(cat $E/B/commit.txt)" ] || { echo HEAD_DIFERENTE; exit 1; }
[ ! -e $W/outputs/acc-c2.root ] && [ ! -e $W/outputs/.acc-c2.root.partial.root ] || { echo SAIDA_EXISTE; exit 1; }
date -Is > $E/rerun-c3.start
(cd $W && /usr/bin/time -v ./build/pythia_geant --config config/production.conf --events 20 --mu 50 --threads 2 --output $W/outputs/acc-c2.root > $E/B/c3.log 2> $E/B/c3.time)
echo "exit=$?" >> $E/B/c3.time
mv $W/outputs/acc-c2.root $E/B/c3.root
mv $W/outputs/acc-c2.root.manifest.txt $E/B/c3.root.manifest.txt
python3 $SC/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
echo "== B/c3 (terceira execução)" >> $E/audit.txt
root -l -b -q "$W/scripts/audit_root.C(\"$E/B/c3.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]' >> $E/audit.txt
echo "== B c3 (terceira execução): $(grep -c 'região luminosa' $E/B/c3.log) linhas 'região luminosa'" >> $E/k5-log-lines.txt
git -C $W checkout -q --detach 14248f8
date -Is > $E/rerun-c3.end
