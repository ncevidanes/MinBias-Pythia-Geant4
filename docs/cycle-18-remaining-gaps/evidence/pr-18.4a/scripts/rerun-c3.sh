#!/usr/bin/env bash
# Refaz o C3 de B com saída acc-c2.root (procedimento do Ciclo 15).
source <home>/miniforge3/bin/activate ambiente_fisica
W=<home>/minbias-work/acc-wt
E=<home>/minbias-work/acceptance/pr-18.4a
L=<home>/minbias-work/acc184a
mkdir -p $E/c3-attempt1
mv $E/B/c3.* $E/c3-keyed-vs-A-c2.json $E/c3-attempt1/
[ "$(git -C $W rev-parse HEAD)" = "$(cat $E/B/commit.txt)" ] || { echo WT_NAO_E_B > $E/c3-rerun.end; exit 1; }
(cd $W && /usr/bin/time -v ./build/pythia_geant --config config/production.conf --events 20 --mu 50 --threads 2 --output $W/outputs/acc-c2.root > $E/B/c3.log 2> $E/B/c3.time)
echo "exit=$?" >> $E/B/c3.time
mv $W/outputs/acc-c2.root $E/B/c3.root
mv $W/outputs/acc-c2.root.manifest.txt $E/B/c3.root.manifest.txt
python3 $L/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
root -l -b -q "$W/scripts/audit_root.C(\"$E/B/c3.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]' > $E/c3-rerun-audit.txt
echo "B c3: $(grep -c '\] corte de tempo no campo' $E/B/c3.log) linhas de corte" >> $E/c3-rerun-audit.txt
date -Is > $E/c3-rerun.end
