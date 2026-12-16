#!/usr/bin/env bash
# Aceite do PR 17.4 com as chaves ligadas (plan.md, seção 6), com o build do
# commit do PR. Saídas em $O.
#  - campo: π+ e π− de partícula única em η = 0, φ = 0, B = 2 T num volume de
#    raio 1460 mm (o raio do PSB) e meia altura 3400 mm, sem material;
#    p = 0,30 e 0,40 GeV (abaixo do limiar de 0,4377 GeV) e 0,60, 1,0 e
#    3,0 GeV (acima); controle sem campo; conferido por check_field_v1.py
#    (só hits do píon primário);
#  - material: e− de 10 GeV em η = 0 com 0,25, 0,5, 1 e 2 X0 de G4_Al e de
#    G4_Fe (raio interno 1200 mm, meia altura 3400 mm) e sem material;
#    conferido por check_material_v1.py (energia no PSB);
#  - configurações inválidas.
source <home>/miniforge3/bin/activate ambiente_fisica
S=<scratch>
R=$S/repo
O=$S/acc174/on
# Primeira amostra: sementes 1741 a 1760; checagens check_field_v1.py e
# check_material_v1.py (reconstruído do script da segunda amostra).
BIN=$R/build/pythia_geant
git -C $R rev-parse HEAD > $O/commit.txt
git -C $R status --short > $O/repo-status.txt
BASE=$R/validation/cycle-06/single_particle.conf
date -Is > $O/start.txt

conf() {  # nome pdg ke eventos semente [linhas extras...]
  local name=$1 pdg=$2 ke=$3 n=$4 seed=$5; shift 5
  sed -e "s#^output = .*#output = $O/$name.root#" -e "s#^events = .*#events = $n#" \
      -e "s#^seed_base = .*#seed_base = $seed#" -e "s#^print_every = .*#print_every = 100#" \
      -e "s#^check_overlaps = .*#check_overlaps = false#" \
      -e "s#^single_particle_pdg = .*#single_particle_pdg = $pdg#" \
      -e "s#^single_particle_kinetic_energy_gev = .*#single_particle_kinetic_energy_gev = $ke#" $BASE > $O/$name.conf
  for line in "$@"; do echo "$line" >> $O/$name.conf; done
}
run() { $BIN --config $O/$1.conf > $O/$1.log 2>&1; echo "$1 exit=$?" >> $O/exits.txt; }
FIELD=("solenoid_field_tesla = 2.0" "solenoid_radius_mm = 1460" "solenoid_half_length_mm = 3400")
MPI=0.1395704  # ROOT TDatabasePDG, PDG 211
ke() { python3 -c "import math; print(repr(math.sqrt($1**2+$MPI**2)-$MPI))"; }

seed=1741
for p in 0.30 0.40 0.60 1.0 3.0; do
  for q in plus minus; do
    pdg=211; [ $q = minus ] && pdg=-211
    conf field-$q-$p $pdg $(ke $p) 200 $seed "${FIELD[@]}"; seed=$((seed+1))
  done
done
conf nofield-plus-1.0 211 $(ke 1.0) 200 $seed; seed=$((seed+1))
conf mat-none 11 10.0 1000 $seed; seed=$((seed+1))
declare -A X0=([G4_Al]=88.9632 [G4_Fe]=17.5749)  # mm, log do Geant4 (commit do PR)
for m in G4_Al G4_Fe; do
  for f in 0.25 0.5 1 2; do
    t=$(python3 -c "print(repr($f*${X0[$m]}))")
    conf mat-$m-$f 11 10.0 1000 $seed "upstream_material = $m" "upstream_inner_radius_mm = 1200" \
      "upstream_thickness_mm = $t" "upstream_half_length_mm = 3400"; seed=$((seed+1))
  done
done
ls $O/*.conf | xargs -n1 basename | sed 's/\.conf$//' | xargs -P 4 -I{} bash -c "$(declare -f run); O=$O BIN=$BIN; run {}"

# Inválidos.
{
  inv() { echo "== $1"; conf inv 11 10.0 1 1 "${@:2}"; out=$($BIN --config $O/inv.conf $DRY 2>&1); echo "exit=$?"; echo "$out" | grep -E '^Erro'; ls $O/inv.root* 2>/dev/null; }
  DRY=--dry-run
  inv "solenoide além do PSB" "solenoid_field_tesla = 2" "solenoid_radius_mm = 1500" "solenoid_half_length_mm = 3400"
  inv "material além do PSB" "upstream_material = G4_Al" "upstream_inner_radius_mm = 1400" "upstream_thickness_mm = 100" "upstream_half_length_mm = 3400"
  inv "sobreposição parcial" "${FIELD[@]/1460/1200}" "upstream_material = G4_Al" "upstream_inner_radius_mm = 1100" "upstream_thickness_mm = 200" "upstream_half_length_mm = 3000"
  DRY=
  inv "material inexistente (execução)" "upstream_material = G4_Unobtainium" "upstream_inner_radius_mm = 1200" "upstream_thickness_mm = 10" "upstream_half_length_mm = 3400"
  rm -f $O/inv.conf
} > $O/invalid.txt 2>&1
python3 $S/acc174/check_field_v1.py $O > $O/field-check.txt 2>&1
python3 $S/acc174/check_material_v1.py $O > $O/material-check.txt 2>&1
date -Is > $O/end.txt
