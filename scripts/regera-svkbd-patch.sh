#!/bin/sh
# regera-svkbd-patch.sh NNNN GERADOR.py SAIDA.patch
# Regera um patch do svkbd sobre o código original + os patches anteriores a NNNN (não depende do
# estado da pasta de build do Buildroot). Ex.: scripts/regera-svkbd-patch.sh 0009 scripts/gera-svkbd-0009.py \
#   buildroot-ext/patches/svkbd/0009-estacao-tecla-presa-sem-repeticao.patch
set -e
N="$1"; G="$2"; OUT="$3"
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
TAR=$(ls ~/build/ainol-a13/buildroot/dl/svkbd/svkbd-0.4.2.tar.gz)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
tar -xzf "$TAR" -C "$T"; mv "$T"/svkbd-0.4.2 "$T/a"
for p in "$PROJ"/buildroot-ext/patches/svkbd/*.patch; do
  b=$(basename "$p"); [ "${b%%-*}" \< "$N" ] || continue
  patch -s -d "$T/a" -p1 < "$p"
done
cp -a "$T/a" "$T/b"
python3 "$G" "$T/b"
(cd "$T" && { diff -u a/svkbd.c b/svkbd.c; diff -u a/layout.mobile-intl.h b/layout.mobile-intl.h; } > "$T/novo.patch") || true
cp "$T/novo.patch" "$OUT"; echo "patch: $OUT ($(wc -l < "$OUT") linhas)"
