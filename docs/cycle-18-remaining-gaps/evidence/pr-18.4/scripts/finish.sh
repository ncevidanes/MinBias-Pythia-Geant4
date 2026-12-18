#!/usr/bin/env bash
# Retomada do aceite do PR 18.4 depois do desligamento de 2026-12-17 21:07:
# refaz só o C3 (interrompido) e o pós-processamento de run-acceptance.sh.
source <home>/miniforge3/bin/activate ambiente_fisica
H=<home>/minbias-work
D=<disco>/Doutorado/Pythia
W=$D/minbias-cycle15-wt
E=$D/cycle18-acceptance/pr-18.4
SC=$D/cycle15-acceptance/pr-15.7/scripts
[ "$(git -C $W rev-parse HEAD)" = "$(cat $E/B/commit.txt)" ] || { echo HEAD_DIFERENTE > $E/acceptance.end; exit 1; }
date -Is > $E/finish.start
runcase() {
  local side=$1 name=$2; shift 2
  (cd $W && /usr/bin/time -v ./build/pythia_geant "$@" --output $W/outputs/acc-$name.root > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$name.root $E/$side/$name.root
  mv $W/outputs/acc-$name.root.manifest.txt $E/$side/$name.root.manifest.txt
}
runcase B c3 --config config/production.conf --events 20 --mu 50 --threads 2

{
  for c in mean-nan mean-inf rho-big rho-nosigma angle-only plane-only plane-z angle-big rho-text; do
    echo "== $c"; out=$(cd $W && ./build/pythia_geant --config config/acc-$c.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^Erro'
  done
  echo "== sp-angle"; out=$(cd $W && ./build/pythia_geant --config validation/cycle-06/acc-sp-angle.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^Erro'
  echo "== l válido, dry run (controle)"; out=$(cd $W && ./build/pythia_geant --config config/acc-l.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^(Erro|beam_)'
} > $E/invalid/dry-run.txt 2>&1
cp $W/config/acc-*.conf $W/validation/cycle-06/acc-sp-angle.conf $E/invalid/

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  for c in c1 c2 c4 c5; do cmpr "A $c contra B $c, git_commit,git_describe" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
} > $E/compare.txt
python3 $SC/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
{
  for c in c1 c2 c4 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt && echo IGUAL; done
  echo "== B c2 contra B l"; diff -u $E/B/c2.root.manifest.txt $E/B/l.root.manifest.txt
  echo "== B l0 contra B l"; diff -u $E/B/l0.root.manifest.txt $E/B/l.root.manifest.txt
} > $E/manifest-diff.txt
{
  for c in c1 c2 c3 c4 c5; do echo "== B $c: $(grep -c 'região luminosa' $E/B/$c.log) linhas 'região luminosa'"; done
} > $E/k5-log-lines.txt
systemd-run --user --scope -q -p MemoryMax=3G -p MemorySwapMax=0 \
  python3 -I $H/acc184/check_beam.py $E/B/l.root $E/B/l.log $E/B/l0.root $E/B/l0.log > $E/beam-check.txt 2>&1
{
  for f in A/c1 A/c2 A/c4 A/c5; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in B/c1 B/c2 B/c3 B/c4 B/c5 B/l B/l0; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
rm -f $W/config/acc-*.conf $W/validation/cycle-06/acc-sp-angle.conf $W/outputs/acc-c5.conf
git -C $W status --short > $E/B/worktree-status.txt
git -C $W checkout -q --detach 14248f8
date -Is > $E/acceptance.end
