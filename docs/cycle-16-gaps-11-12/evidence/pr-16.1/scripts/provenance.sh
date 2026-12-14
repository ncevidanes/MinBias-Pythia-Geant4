#!/bin/bash
# Cenários de proveniência do PR 16.1, num worktree limpo de ba7c302.
S=<scratch>; R=$S/repo; W=$S/prov-wt
source ~/miniforge3/bin/activate ambiente_fisica
rm -rf $W; git -C $R worktree prune
git -C $R worktree add -q --detach $W ba7c302f18c4e5ee9ea4b6b71f328b01e5c38d73
cd $W
step() { echo "== $1"; cmake --build build --target pythia_geant -j2 2>&1 | grep -E "Building|Linking|Atualizando"; grep -E "kGit" build/generated/BuildInfo.hh; }
echo "== configure"; cmake -S . -B build > /dev/null && grep -E "kGit" build/generated/BuildInfo.hh
cmake --build build --target pythia_geant -j2 > /dev/null 2>&1; echo "build inicial exit=$?"
step "1. rebuild sem mudança (nada recompila)"
git -c user.name=t -c user.email=t@t commit -q --allow-empty -m "commit de teste"; echo "HEAD=$(git rev-parse HEAD)"
step "2. commit novo, sem reconfigurar"
echo >> README.md
step "3. árvore suja"
git checkout -q README.md
step "4. árvore limpa de novo"
./build/pythia_geant --config config/smoke.conf --output $S/acc161/prov-smoke.root > /dev/null 2>&1; echo "smoke exit=$?"
root -l -b -q -e "TFile f(\"$S/acc161/prov-smoke.root\"); f.Get<TTree>(\"metadata\")->Scan(\"git_commit:git_describe\",\"\",\"colsize=45\");" 2>&1 | grep "\*        0"
cd $S; git -C $R worktree remove --force $W
