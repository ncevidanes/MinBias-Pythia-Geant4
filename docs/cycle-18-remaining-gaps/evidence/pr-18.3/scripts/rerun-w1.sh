#!/usr/bin/env bash
# Refaz o W1 do PR 18.3. Na execução de 2026-12-17 09:39, o W1 usou a mesma
# saída do C2 (acc-c2.root) enquanto o C2 de B rodava na outra fila; o
# simulador recusou ("Staging output already exists") e o mv do roteiro levou
# o manifesto do C2 para B/w1.root.manifest.txt. Aqui: tentativa preservada
# como w1-attempt1.*, manifesto devolvido a B/c2.root.manifest.txt e W1 refeito
# com saída própria, no mesmo commit B.
source <home>/miniforge3/bin/activate ambiente_fisica
S=<scratch>
D=<disco>/Doutorado/Pythia
W=$D/minbias-cycle15-wt
E=$D/cycle18-acceptance/pr-18.3
B_REF=$(cat $E/B/commit.txt)
PREV=$(git -C $W rev-parse HEAD)
date -Is > $E/rerun-w1.start
mv $E/B/w1.log $E/B/w1-attempt1.log
mv $E/B/w1.time $E/B/w1-attempt1.time
mv $E/B/w1.root.manifest.txt $E/B/c2.root.manifest.txt
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit-rerun-w1.txt
(cd $W && ./minbias build --jobs 4 > $E/B/build-rerun-w1.log 2>&1) || { echo BUILD_FAIL > $E/rerun-w1.end; exit 1; }
sed -e "s#^output = .*#&\ntime_window_min_ns = -1e12\ntime_window_max_ns = 1e12#" $W/config/production.conf > $W/config/acc-w1.conf
(cd $W && /usr/bin/time -v ./build/pythia_geant --config config/acc-w1.conf --events 20 --output $W/outputs/acc-w1.root > $E/B/w1.log 2> $E/B/w1.time)
echo "exit=$?" >> $E/B/w1.time
mv $W/outputs/acc-w1.root $E/B/w1.root
mv $W/outputs/acc-w1.root.manifest.txt $E/B/w1.root.manifest.txt
rm -f $W/config/acc-w1.conf
CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  for c in c1 c2 c4 c5; do cmpr "A $c contra B $c, git_commit,git_describe" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
  cmpr "B w1 (janela larga) contra B c2, config_file,normalized_config" $E/B/c2.root $E/B/w1.root config_file,normalized_config
  cmpr "B w1 contra B c2, sem exclusão (controle: deve diferir só na metadata)" $E/B/c2.root $E/B/w1.root
} > $E/compare.txt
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
git -C $W status --short > $E/B/worktree-status-rerun-w1.txt
git -C $W checkout -q --detach $PREV
date -Is > $E/rerun-w1.end
