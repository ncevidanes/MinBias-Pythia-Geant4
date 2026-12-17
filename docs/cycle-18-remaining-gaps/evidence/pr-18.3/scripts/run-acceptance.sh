#!/usr/bin/env bash
# Aceite do PR 18.3 (docs/cycle-18-remaining-gaps/evidence/pr-18.3/criteria.txt).
# A = bbca563, B = commit do PR, no worktree W.
# Chave desligada: C1, C2, C3 (--threads 2, por chave), C4 e C5, A contra B.
# Chave ligada: W1 (janela larga) e W2 (janela estreita) contra o C2 de B;
# W3, configurações recusadas em dry run.
source <home>/miniforge3/bin/activate ambiente_fisica
S=<scratch>
D=<disco>/Doutorado/Pythia
W=$D/minbias-cycle15-wt
E=$D/cycle18-acceptance/pr-18.3
SC=$D/cycle15-acceptance/pr-15.7/scripts
A_REF=bbca563
B_REF=$(git -C $S/repo rev-parse cycle-18.3-time-window)
PREV=$(git -C $W rev-parse HEAD)
mkdir -p $E/A $E/B $E/invalid $W/outputs
cp $D/cycle15-acceptance/pr-15.7/c5.conf $W/outputs/acc-c5.conf
date -Is > $E/acceptance.start

runcase() {
  local side=$1 name=$2 out=$3; shift 3
  (cd $W && /usr/bin/time -v ./build/pythia_geant "$@" --output $W/outputs/acc-$out.root > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$out.root $E/$side/$name.root
  mv $W/outputs/acc-$out.root.manifest.txt $E/$side/$name.root.manifest.txt
}
PROD="--config config/production.conf --events 20 --mu 50"

# A
git -C $W fetch -q origin
git -C $W checkout -q --detach $A_REF
git -C $W rev-parse HEAD > $E/A/commit.txt
(cd $W && ./minbias build --jobs 4 > $E/A/build.log 2>&1) || { echo BUILD_A_FAIL > $E/acceptance.end; exit 1; }
( runcase A c1 c1 --config config/smoke.conf
  runcase A c4 c4 --config validation/cycle-06/single_particle.conf
  runcase A c5 c5 --config outputs/acc-c5.conf ) &
runcase A c2 c2 $PROD &
wait

# B
git -C $W fetch -q $S/repo cycle-18.3-time-window
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit.txt
(cd $W && ./minbias build --jobs 4 > $E/B/build.log 2>&1) || { echo BUILD_B_FAIL > $E/acceptance.end; exit 1; }

# Configurações com a chave ligada, fora do repositório versionado.
win() {  # nome linhas
  sed -e "s#^output = .*#&\n$2#" $W/config/production.conf > $W/config/acc-$1.conf
}
win w1 'time_window_min_ns = -1e12\ntime_window_max_ns = 1e12'
win w2 'time_window_min_ns = 0\ntime_window_max_ns = 25'
win only-min 'time_window_min_ns = 0'
win only-max 'time_window_max_ns = 25'
win inverted 'time_window_min_ns = 30\ntime_window_max_ns = 25'
win nan-min 'time_window_min_ns = nan\ntime_window_max_ns = 25'
win inf-max 'time_window_min_ns = 0\ntime_window_max_ns = inf'
win text-min 'time_window_min_ns = zero\ntime_window_max_ns = 25'

( runcase B c1 c1 --config config/smoke.conf
  runcase B c4 c4 --config validation/cycle-06/single_particle.conf
  runcase B c5 c5 --config outputs/acc-c5.conf
  runcase B w1 c2 --config config/acc-w1.conf --events 20 ) &
( runcase B c2 c2 $PROD
  runcase B c3 c2 $PROD --threads 2
  runcase B w2 c2 --config config/acc-w2.conf --events 20 ) &
wait

{
  for c in only-min only-max inverted nan-min inf-max text-min; do
    echo "== $c"; out=$(cd $W && ./build/pythia_geant --config config/acc-$c.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^Erro'
  done
  echo "== w2 válido, dry run (controle)"; out=$(cd $W && ./build/pythia_geant --config config/acc-w2.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^(Erro|time_window)'
} > $E/invalid/dry-run.txt 2>&1
cp $W/config/acc-*.conf $E/invalid/

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  for c in c1 c2 c4 c5; do cmpr "A $c contra B $c, git_commit,git_describe" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
  cmpr "B w1 (janela larga) contra B c2, config_file,normalized_config" $E/B/c2.root $E/B/w1.root config_file,normalized_config
  cmpr "B w1 contra B c2, sem exclusão (controle: deve diferir só na metadata)" $E/B/c2.root $E/B/w1.root
} > $E/compare.txt
python3 $SC/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
{
  for c in c1 c2 c4 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt && echo IGUAL; done
  echo "== B c2 contra B w1"; diff -u $E/B/c2.root.manifest.txt $E/B/w1.root.manifest.txt
  echo "== B c2 contra B w2"; diff -u $E/B/c2.root.manifest.txt $E/B/w2.root.manifest.txt
} > $E/manifest-diff.txt
python3 $S/acc183/check_window.py $E/B/c2.root $E/B/w1.root $E/B/w1.log $E/B/w2.root $E/B/w2.log > $E/window-check.txt 2>&1
{
  for f in A/c1 A/c2 A/c4 A/c5; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in B/c1 B/c2 B/c3 B/c4 B/c5 B/w1 B/w2; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
rm -f $W/config/acc-*.conf $W/outputs/acc-c5.conf
git -C $W status --short > $E/B/worktree-status.txt
git -C $W checkout -q --detach $PREV
date -Is > $E/acceptance.end
