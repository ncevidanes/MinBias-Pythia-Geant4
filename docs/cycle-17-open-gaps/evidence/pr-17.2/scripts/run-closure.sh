#!/bin/bash
# Fechamento do PR 17.2: aplica config/calibration.csv aos 30 arquivos da
# campanha com minbias calibrate e confere com closure_check.py.
S=<scratch>
D=<disco>/BackUp_Nelson/Doutorado/Pythia/cycle17-acceptance/pr-17.2
source <home>/miniforge3/bin/activate ambiente_fisica
cd $S/repo
mkdir -p $D/closure
for f in $D/campaign/*.root; do
  b=$(basename $f .root)
  ./minbias calibrate $f --output $D/closure/$b.cal.root > $D/closure/$b.log 2>&1
done
grep -h CALIBRATE_RESULT $D/closure/*.log | sort | uniq -c
python3 docs/cycle-17-open-gaps/evidence/pr-17.2/scripts/closure_check.py \
  config/calibration.csv $D/closure $D/campaign config/calibration-points.csv
