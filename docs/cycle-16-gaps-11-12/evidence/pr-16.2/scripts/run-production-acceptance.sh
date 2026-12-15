#!/bin/bash
# Aceite do PR 16.2 na produção do Ciclo 14.
S=<scratch>
P=<producao>
O=$S/acc162/prod
source ~/miniforge3/bin/activate ambiente_fisica
cd $S/repo
echo "commit do verificador: $(git rev-parse HEAD)"
date -Is
case_run() {
  local name=$1; shift
  echo "== $name"
  /usr/bin/time -f "tempo=%e s memoria_max=%M kB" ./minbias inspect --blocks "$@" > $O/$name.log 2> $O/$name.err
  local code=$?
  grep -E "^BLOCKS_|INSPECT_RESULT" $O/$name.log
  grep -E "^\[FAIL\]" $O/$name.log $O/$name.err | sed 's/^[^:]*://' | head -5
  tail -1 $O/$name.err
  echo "exit=$code"
}
mapfile -t all < <(ls $P/block-*.root)
case_run producao-completa "${all[@]}"
case_run sem-block-15 $(printf '%s\n' "${all[@]}" | grep -v block-15.root)
case_run block-03-repetido "${all[@]}" $P/block-03.root
case_run bloco-de-outro-commit "${all[@]}" $O/other-commit-3000.root
grep -c "^BLOCK " $O/producao-completa.log | sed 's/^/blocos listados na completa: /'
date -Is
