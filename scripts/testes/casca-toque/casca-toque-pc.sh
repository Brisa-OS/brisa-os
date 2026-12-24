#!/usr/bin/env bash
# casca-toque-pc.sh [cascas] — casca-toque-teste (24/12/2026: "Abrir com dois toques" e toque × rolagem na tela inicial) NO
# SERVIDOR (SERVIDOR-CASA), num Xvfb com o matchbox, paisagem 800x480 e retrato 480x800. cascas = lancador classica retro
# (padrão: as três). Compila para x86 lá; toque pelo XTest. Relatórios em logs/teste-casca-toque-pc/<casca>-<orientação>.txt.
set -euo pipefail
QUAIS=${1:-"lancador classica retro"}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-casca-toque
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/lancador" "$PKG/brisa-interfaces" "$SRV:$R/"
DISP=$(( (RANDOM % 300) + 600 ))
ssh "$SRV" bash -s -- "$DISP" "$QUAIS" <<'EOS'
set -e
cd /srv/build/brisa-casca-toque
N=$1; shift; QUAIS="$*"
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -Icomum"
IM="imlib2"; pkg-config --exists imlib2 || { IM=""; F="$F -DSEM_IMLIB"; }
mkdir -p bin
gcc $F -o bin/lancador lancador/src/lancador.c $(pkg-config --cflags --libs cairo cairo-xlib x11 $IM) -lm
gcc $F -o bin/brisa-classica brisa-interfaces/src/brisa-classica.c $(pkg-config --cflags --libs cairo cairo-xlib x11 $IM) -lm
gcc $F -o bin/casca-toque-teste lancador/src/casca-toque-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
rm -rf saida; mkdir -p saida
for c in $QUAIS; do
  for o in "paisagem 800x480" "retrato 480x800"; do set -- $o
    n=$N; while [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ]; do n=$((n + 7)); done
    Xvfb :$n -screen 0 ${2}x24 -nolisten tcp </dev/null >/dev/null 2>&1 & xv=$!
    sleep 1
    DISPLAY=:$n matchbox-window-manager -use_titlebar no </dev/null >/dev/null 2>&1 & wm=$!
    sleep 1
    rm -f /tmp/estacao.conf
    B=$PWD/bin/lancador; [ $c = lancador ] || B=$PWD/bin/brisa-classica
    DISPLAY=:$n TOQUE=xtest CASCA=$c CASCA_BIN=$B timeout 400 bin/casca-toque-teste </dev/null > saida/$c-$1.out 2>&1 || true
    cp /tmp/casca-toque-teste.txt saida/$c-$1.txt || true; mkdir -p saida/$c-$1; cp /tmp/casca-toque-teste/*.png saida/$c-$1/ 2>/dev/null || true
    kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
  done
done
EOS
mkdir -p "$PROJ/logs/teste-casca-toque-pc"
rsync -a "$SRV:$R/saida/" "$PROJ/logs/teste-casca-toque-pc/"
for f in "$PROJ"/logs/teste-casca-toque-pc/*.txt; do echo "== ${f##*/}: $(grep RESUMO "$f" || echo 'sem resumo')"; grep FALHOU "$f" || true; done
