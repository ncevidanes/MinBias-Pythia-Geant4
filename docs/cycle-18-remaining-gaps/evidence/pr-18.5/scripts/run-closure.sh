#!/bin/bash
# Fechamento do PR 18.5: aplica config/calibration-material.csv aos 30
# arquivos da campanha com minbias calibrate e confere com o closure_check.py
# do PR 17.2.
R=<home>/minbias-work/repo
D=<home>/minbias-work/acceptance/pr-18.5
source <home>/miniforge3/bin/activate ambiente_fisica
cd $R
mkdir -p $D/closure
for f in $D/campaign/*.root; do
  b=$(basename $f .root)
  ./minbias calibrate $f --output $D/closure/$b.cal.root --table config/calibration-material.csv > $D/closure/$b.log 2>&1
done
grep -h CALIBRATE_RESULT $D/closure/*.log | sort | uniq -c
python3 docs/cycle-17-open-gaps/evidence/pr-17.2/scripts/closure_check.py \
  config/calibration-material.csv $D/closure $D/campaign config/calibration-material-points.csv
