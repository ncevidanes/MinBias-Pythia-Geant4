#!/usr/bin/env bash
# Aceite do PR 18.4 (docs/cycle-18-remaining-gaps/evidence/pr-18.4/criteria.txt).
# A = bbca563, B = commit do PR, no worktree W.
# Chaves desligadas: C1, C2, C3 (--threads 2, por chave), C4 e C5, A contra B.
# Chaves ligadas: L (com cruzamento) e L0 (sem cruzamento), em B;
# L4, configurações recusadas em dry run.
# Cada execução tem saída própria (lição do PR 18.3).
source <home>/miniforge3/bin/activate ambiente_fisica
S=<scratch>
D=<disco>/Doutorado/Pythia
W=$D/minbias-cycle15-wt
E=$D/cycle18-acceptance/pr-18.4
SC=$D/cycle15-acceptance/pr-15.7/scripts
A_REF=bbca563
B_REF=$(git -C $S/repo rev-parse cycle-18.4-luminous-region)
PREV=$(git -C $W rev-parse HEAD)
[ -z "$(git -C $W status --porcelain)" ] || { echo WORKTREE_SUJO > $E/acceptance.end; exit 1; }
mkdir -p $E/A $E/B $E/invalid $W/outputs
cp $D/cycle15-acceptance/pr-15.7/c5.conf $W/outputs/acc-c5.conf
date -Is > $E/acceptance.start

runcase() {
  local side=$1 name=$2; shift 2
  (cd $W && /usr/bin/time -v ./build/pythia_geant "$@" --output $W/outputs/acc-$name.root > $E/$side/$name.log 2> $E/$side/$name.time)
  echo "exit=$?" >> $E/$side/$name.time
  mv $W/outputs/acc-$name.root $E/$side/$name.root
  mv $W/outputs/acc-$name.root.manifest.txt $E/$side/$name.root.manifest.txt
}
PROD="--config config/production.conf --events 20 --mu 50"

# A
git -C $W checkout -q --detach $A_REF
git -C $W rev-parse HEAD > $E/A/commit.txt
(cd $W && ./minbias build --jobs 4 > $E/A/build.log 2>&1) || { echo BUILD_A_FAIL > $E/acceptance.end; exit 1; }
( runcase A c1 --config config/smoke.conf
  runcase A c4 --config validation/cycle-06/single_particle.conf
  runcase A c5 --config outputs/acc-c5.conf ) &
runcase A c2 $PROD &
wait

# B
git -C $W fetch -q $S/repo cycle-18.4-luminous-region
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit.txt
(cd $W && ./minbias build --jobs 4 > $E/B/build.log 2>&1) || { echo BUILD_B_FAIL > $E/acceptance.end; exit 1; }

# Configurações com as chaves ligadas, fora do repositório versionado.
BEAM='beam_mean_x_mm = -0.75\nbeam_mean_y_mm = -0.62\nbeam_mean_z_mm = 3\nbeam_mean_t_ns = 0.5\nbeam_zt_correlation = 0.5'
CROSS='beam_half_crossing_angle_urad = 160\nbeam_crossing_plane = y'
lum() {  # nome sigma_xy sigma_z sigma_t linhas
  sed -e "s/^generator_audit = .*/generator_audit = true/" \
      -e "s/^beam_sigma_x_mm = .*/beam_sigma_x_mm = $2/" \
      -e "s/^beam_sigma_y_mm = .*/beam_sigma_y_mm = $2/" \
      -e "s/^beam_sigma_z_mm = .*/beam_sigma_z_mm = $3/" \
      -e "s/^beam_sigma_t_ns = .*/beam_sigma_t_ns = $4/" \
      -e "s#^output = .*#&\n$5#" $W/config/production.conf > $W/config/acc-$1.conf
}
lum l 0.0065 33 0.15 "$BEAM\n$CROSS"
lum l0 0.0065 33 0.15 "$BEAM"
lum mean-nan 0.0065 33 0.15 'beam_mean_x_mm = nan'
lum mean-inf 0.0065 33 0.15 'beam_mean_t_ns = inf'
lum rho-big 0.0065 33 0.15 'beam_zt_correlation = 1.5'
lum rho-nosigma 0.0 0.0 0.0 'beam_zt_correlation = 0.5'
lum angle-only 0.0065 33 0.15 'beam_half_crossing_angle_urad = 160'
lum plane-only 0.0065 33 0.15 'beam_crossing_plane = y'
lum plane-z 0.0065 33 0.15 'beam_half_crossing_angle_urad = 160\nbeam_crossing_plane = z'
lum angle-big 0.0065 33 0.15 'beam_half_crossing_angle_urad = 2e6\nbeam_crossing_plane = y'
lum rho-text 0.0065 33 0.15 'beam_zt_correlation = meio'
sed -e "s#^output = .*#&\n$CROSS#" $W/validation/cycle-06/single_particle.conf > $W/validation/cycle-06/acc-sp-angle.conf

( runcase B c1 --config config/smoke.conf
  runcase B c4 --config validation/cycle-06/single_particle.conf
  runcase B c5 --config outputs/acc-c5.conf
  runcase B l0 --config config/acc-l0.conf --events 20 ) &
( runcase B c2 $PROD
  runcase B c3 $PROD --threads 2 ) &
runcase B l --config config/acc-l.conf --events 20 &
wait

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
  python3 -I $S/acc184/check_beam.py $E/B/l.root $E/B/l.log $E/B/l0.root $E/B/l0.log > $E/beam-check.txt 2>&1
{
  for f in A/c1 A/c2 A/c4 A/c5; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in B/c1 B/c2 B/c3 B/c4 B/c5 B/l B/l0; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
rm -f $W/config/acc-*.conf $W/validation/cycle-06/acc-sp-angle.conf $W/outputs/acc-c5.conf
git -C $W status --short > $E/B/worktree-status.txt
git -C $W checkout -q --detach $PREV
date -Is > $E/acceptance.end
