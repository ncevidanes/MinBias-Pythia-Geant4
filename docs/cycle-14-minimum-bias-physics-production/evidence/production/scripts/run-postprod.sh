#!/usr/bin/env bash
# Pos-producao Ciclo 14: auditoria ROOT, hashes, resumo fisico e comparacao com o piloto 14.2.
source ~/miniforge3/bin/activate ambiente_fisica
set -u
P=<repo>
L=$P/outputs/cycle14-production; O=$L/postprod
C=51240a8641426e8f4a48cac49da0a8accbb97224
cd $P
for k in $(seq -w 0 29); do
  root -l -b -q "scripts/audit_root.C(\"$L/block-$k.root\",\"$C\")" > $O/audit-block-$k.log 2>&1
done
grep -h AUDIT_RESULT $O/audit-block-*.log | sort | uniq -c > $O/audit-summary.txt
(cd $L && sha256sum block-*.root block-*.root.manifest.txt config/block-*.conf run-lane.sh production.start) > $O/artifacts.sha256
python3 $O/scripts/analyze_production.py $L > $O/physics-summary.json 2> $O/physics.err
python3 $O/scripts/compare_partition_stream.py $P/outputs/cycle14-2-pilot/monolithic.root $L/block-00.root > $O/pilot-vs-block00.json 2> $O/pilot-vs-block00.err
date -Is > $O/postprod.end
