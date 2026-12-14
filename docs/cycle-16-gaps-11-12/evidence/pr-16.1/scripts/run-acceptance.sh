#!/bin/bash
# Aceite reduzido do PR 16.1: A = master fdce54c, B = ba7c302, mesmo worktree.
# set -u removido: o activate do conda usa variáveis não definidas
S=<scratch>
R=$S/repo; W=$S/acc-wt; E=$S/acc161
source ~/miniforge3/bin/activate ambiente_fisica
rm -rf $W; git -C $R worktree prune
git -C $R worktree add -q --detach $W fdce54c417675070d6e1a1465ac4a89af100a356
side() {
  local name=$1 commit=$2
  mkdir -p $E/$name
  git -C $W checkout -q --detach $commit
  git -C $W rev-parse HEAD > $E/$name/commit.txt
  git -C $W status --short > $E/$name/worktree-status.txt
  rm -rf $W/build
  (cd $W && cmake -S . -B build > $E/$name/configure.txt 2>&1 && cmake --build build --target pythia_geant -j2 > $E/$name/build.txt 2>&1) || { echo "$name build FAIL"; return 1; }
  sha256sum $W/build/pythia_geant > $E/$name/binary.sha256
  mkdir -p $W/outputs
  for c in c1:config/smoke.conf c4:validation/cycle-06/single_particle.conf; do
    n=${c%%:*}; conf=${c#*:}
    (cd $W && ./build/pythia_geant --config $conf --output $W/outputs/acc.root > $E/$name/$n.txt 2>&1); echo "$name $n exit=$?"
    mv $W/outputs/acc.root $E/$name/$n.root
    mv $W/outputs/acc.root.manifest.txt $E/$name/$n.root.manifest.txt
  done
  root -l -b -q "$W/scripts/audit_root.C(\"$E/$name/c1.root\",\"$commit\")" 2>&1 | tail -1 | sed "s/^/$name c1 /"
  root -l -b -q "$W/scripts/audit_root.C(\"$E/$name/c4.root\",\"$commit\")" 2>&1 | tail -1 | sed "s/^/$name c4 /"
}
date -Is
side A fdce54c417675070d6e1a1465ac4a89af100a356
side B ba7c302f18c4e5ee9ea4b6b71f328b01e5c38d73
for n in c1 c4; do
  echo "== A $n contra B $n, git_commit,git_describe"
  root -l -b -q "$W/scripts/compare_root.C(\"$E/A/$n.root\",\"$E/B/$n.root\",\"git_commit,git_describe\")" 2>&1 | grep -E "DIFF|COMPARE_"
  echo "== A $n contra B $n, sem exclusão (controle: deve diferir em git_commit)"
  root -l -b -q "$W/scripts/compare_root.C(\"$E/A/$n.root\",\"$E/B/$n.root\")" 2>&1 | grep -E "DIFF|COMPARE_"
done
for s in A B; do root -l -b -q -e "TFile f(\"$E/$s/c1.root\"); auto t=f.Get<TTree>(\"metadata\"); t->Scan(\"git_commit:git_describe\",\"\",\"colsize=45\");" 2>&1 | grep "\*        0" | sed "s/^/$s /"; done
for n in c1 c4; do echo "== manifesto $n A contra B"; diff -u $E/A/$n.root.manifest.txt $E/B/$n.root.manifest.txt && echo "MANIFEST_$n=IDENTICO"; done
(cd $E && sha256sum A/*.root A/*.manifest.txt B/*.root B/*.manifest.txt) > $E/artifacts.sha256
git -C $R worktree remove --force $W
date -Is
