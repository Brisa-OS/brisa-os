#!/bin/bash
# testa-masmorra.sh [SAIDA] — testa o Brisa Masmorra no notebook, sem X e sem o Buildroot:
#  1. prévias PNG de várias cenas (gcc do PC + cabeçalhos do staging em pasta própria);
#  2. robô que joga N partidas por toques simulados, com -fsanitize=address,undefined (vazamentos pelo LSan);
#  3. compilação cruzada à parte (arm-linux-gcc + sysroot do staging), exigindo zero avisos.
# Variáveis: PARTIDAS (padrão 6; com ASan cada partida leva de 1 a 4 min), O (saída do Buildroot, padrão
# ~/build/ainol-a13/br-out-weston; só lê os cabeçalhos e o compilador), DOCS=1 (copia as prévias do README para
# buildroot-ext/package/masmorra/imagens/).
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
PKG="$PROJ/buildroot-ext/package/masmorra"
O="${O:-$HOME/build/ainol-a13/br-out-weston}"
SAIDA="${1:-/tmp/masmorra-teste}"
mkdir -p "$SAIDA/inc" "$SAIDA/previa"
for i in cairo fontconfig freetype2 pixman-1 X11; do ln -sfn "$O/staging/usr/include/$i" "$SAIDA/inc/$i"; done
FL=(-std=gnu99 -Wall -Wextra -I"$SAIDA/inc" -I"$PROJ/buildroot-ext/package/comum" -DTILES_ARQ="\"$PKG/src/tiles.png\"")
LIBS=(-l:libcairo.so.2 -l:libX11.so.6 -lm)

echo "== prévias PNG"
gcc "${FL[@]}" -O2 -o "$SAIDA/masmorra-pc" "$PKG/src/masmorra.c" "${LIBS[@]}"
CENAS="inicio andando combate mochila largar menu ajuda fim vitoria fome nivel ficha loja vender bau mercador arrasto diario aviso andar8"
for c in $CENAS; do
    MASMORRA_PNG="$SAIDA/previa/$c.png" MASMORRA_CENA=$c "$SAIDA/masmorra-pc"
done
ls "$SAIDA/previa"
if [ -n "${DOCS:-}" ]; then   # capturas usadas nos README.md / README.en.md do repositório
    mkdir -p "$PKG/docs"; for c in inicio combate nivel ficha loja vender mochila bau diario vitoria; do cp "$SAIDA/previa/$c.png" "$PKG/docs/$c.png"; done
fi

echo "== robô com ASan/UBSan"
gcc "${FL[@]}" -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -o "$SAIDA/teste-masmorra" "$PKG/teste/teste-masmorra.c" "${LIBS[@]}"
# o fontconfig do PC guarda ~1 KB de cache estático na 1ª fonte (não cresce): fora da conta de vazamentos
echo "leak:libfontconfig.so" > "$SAIDA/lsan.supp"
HOME="$SAIDA" ASAN_OPTIONS=detect_leaks=1 LSAN_OPTIONS="suppressions=$SAIDA/lsan.supp:print_suppressions=1" SALVO_V1="$PKG/teste/salvo-v1.bin" \
    "$SAIDA/teste-masmorra" "${PARTIDAS:-6}" 1

echo "== compilação cruzada (sem avisos)"
CC="$O/host/bin/arm-linux-gcc"; PC="$O/host/bin/pkg-config"
"$CC" -std=gnu99 -O2 -Wall -Wextra -Werror -I"$PROJ/buildroot-ext/package/comum" -o "$SAIDA/masmorra-arm" "$PKG/src/masmorra.c" \
    $("$PC" --cflags --libs cairo cairo-xlib x11) -lm
file "$SAIDA/masmorra-arm"; ls -l "$SAIDA/masmorra-arm"
