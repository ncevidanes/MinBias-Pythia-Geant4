#!/usr/bin/env bash
# Aceite do PR 17.3 (docs/cycle-17-open-gaps/plan.md, seção 6).
# A = fe689ab, B = commit do PR, no worktree W.
# Chave desligada: C1, C2, C3 (--threads 2, por chave), C4 e C5, A contra B.
# Chave ligada: P1 (perfil constante 50) contra o C2 de B; P2 (perfil com
# μ = 0, 50, 10 e 2,5) conferido por check_profile.py; perfis inválidos.
source <home>/miniforge3/bin/activate ambiente_fisica
S=<scratch>
D=<disco>/Doutorado/Pythia
W=$D/minbias-cycle15-wt
E=$D/cycle17-acceptance/pr-17.3
SC=$D/cycle15-acceptance/pr-15.7/scripts
A_REF=fe689ab
B_REF=$(git -C $S/repo rev-parse cycle-17.3-mu-profile)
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
git -C $W fetch -q $S/repo cycle-17.3-mu-profile
git -C $W checkout -q --detach $B_REF
git -C $W rev-parse HEAD > $E/B/commit.txt
(cd $W && ./minbias build --jobs 4 > $E/B/build.log 2>&1) || { echo BUILD_B_FAIL > $E/acceptance.end; exit 1; }

# Perfis e configurações com a chave ligada, fora do repositório versionado.
python3 - $W/outputs <<'PY'
import sys
out = sys.argv[1]
def write(name, rows):
    with open(f"{out}/{name}", "w") as f:
        f.write("# perfil de aceite do PR 17.3\n")
        for b, mu in rows:
            f.write(f"{b} {mu!r}\n")
pattern = [0.0, 50.0, 10.0, 2.5]
write("profile50.txt", [(b, 50.0) for b in range(3000)])
write("profile-mixed.txt", [(b, pattern[b % 4] if b < 20 else 50.0) for b in range(3000)])
write("profile-repeated.txt", [(b, 50.0) for b in range(3000)] + [(7, 50.0)])
write("profile-missing.txt", [(b, 50.0) for b in range(3000) if b != 1234])
write("profile-negative.txt", [(b, -1.0 if b == 5 else 50.0) for b in range(3000)])
PY
prod_with() {  # nome perfil [substituição sed]
  local extra="${3:-s/^\$//}"
  sed -e "s#^output = .*#&\nmu_profile = ../outputs/$2#" -e "$extra" $W/config/production.conf > $W/config/acc-$1.conf
}
prod_with p1 profile50.txt
prod_with p2 profile-mixed.txt
prod_with repeated profile-repeated.txt
prod_with missing profile-missing.txt
prod_with negative profile-negative.txt
prod_with fixed profile50.txt 's/^interaction_mode = poisson/interaction_mode = fixed/'

( runcase B c1 c1 --config config/smoke.conf
  runcase B c4 c4 --config validation/cycle-06/single_particle.conf
  runcase B c5 c5 --config outputs/acc-c5.conf
  runcase B p2 p2 --config config/acc-p2.conf --events 20 ) &
( runcase B c2 c2 $PROD
  runcase B c3 c2 $PROD --threads 2
  runcase B p1 c2 --config config/acc-p1.conf --events 20 ) &
wait

# Perfis inválidos: dry run, cada um com a mensagem própria.
{
  for c in repeated missing negative fixed; do
    echo "== $c"; out=$(cd $W && ./build/pythia_geant --config config/acc-$c.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^Erro' 
  done
  echo "== p1 válido, dry run (controle)"; out=$(cd $W && ./build/pythia_geant --config config/acc-p1.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^(Erro|mu_profile|mean_interactions)'
  echo "== p1 com --first-bcid 2990 --events 20 (passa do perfil)"
  out=$(cd $W && ./build/pythia_geant --config config/acc-p1.conf --first-bcid 2990 --events 20 --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^Erro' 
  # Na execução registrada esta linha usava ../outputs, que a partir de
  # validation/cycle-06 não existe; o caso foi refeito à parte com ../../outputs.
  echo "== single_particle com mu_profile"
  sed -e "s#^output = .*#&\nmu_profile = ../../outputs/profile50.txt#" $W/validation/cycle-06/single_particle.conf > $W/validation/cycle-06/acc-single.conf
  out=$(cd $W && ./build/pythia_geant --config validation/cycle-06/acc-single.conf --dry-run 2>&1); echo "exit=$?"; echo "$out" | grep -E '^Erro' 
} > $E/invalid/dry-run.txt 2>&1
rm -f $W/validation/cycle-06/acc-single.conf

CMP=$W/scripts/compare_root.C
cmpr() { echo "== $1"; root -l -b -q "$CMP(\"$2\",\"$3\"${4:+,\"$4\"})" 2>&1 | grep -E '^(COMPARE_|\[DIFF\])'; }
{
  for c in c1 c2 c4 c5; do cmpr "A $c contra B $c, git_commit,git_describe" $E/A/$c.root $E/B/$c.root git_commit,git_describe; done
  cmpr "B p1 (perfil 50) contra B c2, config_file,normalized_config" $E/B/c2.root $E/B/p1.root config_file,normalized_config
  cmpr "B p1 contra B c2, sem exclusão (controle: deve diferir só na metadata)" $E/B/c2.root $E/B/p1.root
} > $E/compare.txt
python3 $SC/compare_keyed.py $E/A/c2.root $E/B/c3.root git_commit,git_describe,threads,normalized_config > $E/c3-keyed-vs-A-c2.json
{
  for c in c1 c2 c4 c5; do echo "== A $c contra B $c"; diff -u $E/A/$c.root.manifest.txt $E/B/$c.root.manifest.txt && echo IGUAL; done
  echo "== B c2 contra B p1"; diff -u $E/B/c2.root.manifest.txt $E/B/p1.root.manifest.txt
  echo "== sha256sum dos perfis"; (cd $W/outputs && sha256sum profile50.txt profile-mixed.txt)
} > $E/manifest-diff.txt
python3 $S/acc173/check_profile.py $E/B/p2.root $E/B/c2.root $W/outputs/profile-mixed.txt > $E/p2-check.txt 2>&1
{
  for f in A/c1 A/c2 A/c4 A/c5; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/A/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
  for f in B/c1 B/c2 B/c3 B/c4 B/c5 B/p1 B/p2; do echo "== $f"; root -l -b -q "$W/scripts/audit_root.C(\"$E/$f.root\",\"$(cat $E/B/commit.txt)\")" 2>&1 | grep -E 'AUDIT_RESULT|\[FAIL\]'; done
} > $E/audit.txt
cp $W/outputs/profile50.txt $W/outputs/profile-mixed.txt $E/
rm -f $W/config/acc-*.conf
# Feito à parte depois da execução registrada: cópia dos perfis inválidos
# para $E/invalid, remoção de $W/outputs/profile*.txt e volta do worktree
# ao commit anterior (git checkout --detach 14248f8).
git -C $W status --short > $E/B/worktree-status.txt
date -Is > $E/acceptance.end
