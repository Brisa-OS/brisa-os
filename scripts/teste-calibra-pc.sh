#!/usr/bin/env bash
# teste-calibra-pc.sh — roda o calibra-teste NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o matchbox, em paisagem 800x480 e
# retrato 480x800 (ROT=direita), antes de levar ao tablet (23/12/2026, calibrador seguro).
# Toque pelo XTest; a matriz fica num arquivo (sem libinput no Xvfb). Relatórios em logs/teste-calibra-pc-<orientação>.txt
# e capturas em logs/teste-calibra-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-calibra
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/calibra-toque" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-calibra
F="-std=gnu99 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Icomum"
mkdir -p bin; gcc $F -o bin/calibra-toque calibra-toque/src/calibra-toque.c $(pkg-config --cflags --libs cairo cairo-xlib x11 xi) -lm
gcc $F -o bin/calibra-teste calibra-toque/src/calibra-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
roda() {   # orientação geometria display rot
  local o=$1 g=$2 n=$3 rot=$4
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf /tmp/calibrando
  DISPLAY=:$n TOQUE=xtest ROT=$rot CALIBRA_BIN=$PWD/bin/calibra-toque timeout 600 ./bin/calibra-teste > saida/run-$o.out 2>&1 || true
  mkdir -p saida/$o; cp /tmp/calibra-teste.txt saida/calibra-$o.txt; cp /tmp/calibra-teste/*.png saida/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
rm -rf saida; mkdir -p saida
roda paisagem 800x480 93 normal
roda retrato 480x800 94 direita
EOS
mkdir -p "$PROJ/logs"
for o in paisagem retrato; do
  scp -q "$SRV:$R/saida/calibra-$o.txt" "$PROJ/logs/teste-calibra-pc-$o.txt"
  mkdir -p "$PROJ/logs/teste-calibra-pc/$o"; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-calibra-pc/$o/" 2>/dev/null || true
  echo "== $o"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-calibra-pc-$o.txt" || true
done
