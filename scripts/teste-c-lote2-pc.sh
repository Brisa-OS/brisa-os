#!/usr/bin/env bash
# teste-c-lote2-pc.sh [copiados|qr|compartilhar|livros|tudo] — roda os testes automáticos das ferramentas C13/C12/C4/C5
# (docs/28 §C, 21/12/2026) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o matchbox (paisagem 800x480 e retrato 480x800),
# antes de levar ao tablet. Base: scripts/teste-notas-tarefas-pc.sh. Compila para x86 lá (libcairo2-dev, libx11-dev,
# libxtst-dev, libxi-dev, libxfixes-dev, libqrencode-dev, libssl-dev, libmupdf-dev). Toque pelo XTest (TOQUE=xtest).
# Relatórios em logs/teste-<app>-pc-<orientação>.txt e capturas em logs/teste-<app>-pc/<orientação>/.
set -euo pipefail
QUAL=${1:-tudo}
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-c-lote2
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/brisa-texto" "$SRV:$R/"
for d in brisa-qr brisa-compartilhar brisa-livros; do if [ -d "$PKG/$d" ]; then rsync -a --delete "$PKG/$d" "$SRV:$R/"; fi; done
APPS="copiados qr compartilhar livros"; [ "$QUAL" = tudo ] || APPS="$QUAL"
ssh "$SRV" bash -s -- "$APPS" <<'EOS'
set -e
cd /srv/build/brisa-c-lote2
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
MU="-L/usr/lib -lmupdf -lmupdf-third -lharfbuzz -lfreetype -ljpeg -lopenjp2 -lz -ljbig2dec -lgumbo -lmujs -lm"
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt
compila() {
  case $1 in
    copiados)
      gcc $F -o brisa-texto-bin brisa-texto/src/brisa-texto.c $(pkg-config --cflags --libs cairo cairo-xlib x11 xfixes xtst xext xi) -lm
      gcc $F -o copiados brisa-texto/src/copiados.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm
      gcc $F -o copiados-teste brisa-texto/src/copiados-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
      cp brisa-texto/idiomas/en.txt idiomas/en/copiados.txt ;;
    qr)
      gcc $F -o qr brisa-qr/src/qr.c $(pkg-config --cflags --libs cairo cairo-xlib x11 libqrencode libcrypto) -lm
      gcc $F -o qr-teste brisa-qr/src/qr-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi libqrencode libcrypto) -lm
      cp brisa-qr/idiomas/en.txt idiomas/en/qr.txt ;;
    compartilhar)
      gcc $F -o compartilhar brisa-compartilhar/src/compartilhar.c $(pkg-config --cflags --libs cairo cairo-xlib x11 libqrencode) -lm
      gcc $F -o compartilhar-teste brisa-compartilhar/src/compartilhar-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
      cp brisa-compartilhar/idiomas/en.txt idiomas/en/compartilhar.txt ;;
    livros)
      gcc $F -o livros brisa-livros/src/livros.c $(pkg-config --cflags --libs cairo cairo-xlib x11) $MU
      gcc $F -o livros-teste brisa-livros/src/livros-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
      cp brisa-livros/idiomas/en.txt idiomas/en/livros.txt ;;
  esac
}
roda() {   # app orientação geometria display (display livre a partir do pedido: outras frentes usam :91–:99)
  local a=$1 o=$2 g=$3 n=$4
  while [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ]; do n=$((n + 1)); done
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  local bt=""
  if [ $a = copiados ]; then DISPLAY=:$n ./brisa-texto-bin >/tmp/brisa-texto-pc.log 2>&1 & bt=$!; sleep 0.5; fi
  sleep 1
  rm -f /tmp/estacao.conf
  DISPLAY=:$n TOQUE=xtest RETRATO=0 ESTACAO_IDIOMAS=$PWD/idiomas COPIADOS_BIN=$PWD/copiados QR_BIN=$PWD/qr \
    COMPARTILHAR_BIN=$PWD/compartilhar LIVROS_BIN=$PWD/livros timeout 900 ./$a-teste > /dev/null 2>&1 || true
  mkdir -p saida/$a/$o; cp /tmp/$a-teste.txt saida/$a-$o.txt; cp /tmp/$a-teste/*.png saida/$a/$o/ 2>/dev/null || true
  kill $bt $wm $xv 2>/dev/null || true; wait $bt $wm $xv 2>/dev/null || true
}
mkdir -p saida
for a in "$@"; do compila $a; rm -rf saida/$a saida/$a-*.txt; roda $a paisagem 800x480 171; roda $a retrato 480x800 181; done
EOS
mkdir -p "$PROJ/logs"
for a in $APPS; do
  for o in paisagem retrato; do
    scp -q "$SRV:$R/saida/$a-$o.txt" "$PROJ/logs/teste-$a-pc-$o.txt"
    rm -rf "$PROJ/logs/teste-$a-pc/$o"; mkdir -p "$PROJ/logs/teste-$a-pc/$o"; scp -q "$SRV:$R/saida/$a/$o/*.png" "$PROJ/logs/teste-$a-pc/$o/" 2>/dev/null || true
    echo "== $a ($o)"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-$a-pc-$o.txt" || true
  done
done
