#!/bin/bash
# dirclean.sh <pacote>... — dirclean SEGURO (15/12, diretriz do Alan): antes de apagar o build do pacote, apaga do
# target o que ele instalou (lista em .files-list.txt). Sem isso, a reinstalação deixa arquivos idênticos que o
# Buildroot não atribui ao pacote: a loja não os leva e eles VAZAM para a imagem (08/12 e 15/12: X-Moto, Flare).
# NUNCA rodar "make <pkg>-dirclean" à mão para pacote que não é do sistema base; use este script.
set -u
WORK=${WORK:-$HOME/build/ainol-a13}   # 21/12: no servidor de build, WORK=/srv/build
OUT=${OUT:-$WORK/br-out-weston}
for p in "$@"; do
  d=$(ls -d "$OUT/build/$p"-[0-9a-f]* "$OUT/build/$p-custom" "$OUT/build/$p" 2>/dev/null | head -1)
  if [ -n "$d" ] && [ -f "$d/.files-list.txt" ]; then
    n=0; while IFS= read -r f; do rm -f "$OUT/target/$f" && n=$((n+1)); done < <(sed 's/^[^,]*,//' "$d/.files-list.txt")
    echo "$p: $n arquivo(s) tirados do target"
  else
    echo "$p: sem .files-list.txt (nada a tirar do target)"
  fi
  ( cd "$WORK/buildroot" && make -s O="$OUT" "$p-dirclean" )
done
