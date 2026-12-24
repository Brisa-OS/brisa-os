#!/usr/bin/env bash
# teste-sobre-pc.sh — roda o sobre-teste (Sobre 3.0, aba Testes, A6, 23/12/2026) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o
# matchbox, em paisagem (800x480) e retrato (480x800), antes de levar ao tablet. Base: teste-backup-pc.sh.
# Compila para x86 lá; toque pelo XTest. Display sorteado (não colide com outras frentes). A GPU vira o llvmpipe do Mesa
# (EGL no Xvfb); o lima e o dmesg ficam para a rodada no tablet.
# Relatórios em logs/teste-sobre-pc-<orientação>.txt e capturas em logs/teste-sobre-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-a6
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/sobre" "$SRV:$R/"
DISP=$(( (RANDOM % 300) + 300 ))
ssh "$SRV" bash -s -- "$DISP" <<'EOS'
set -e
cd /srv/build/brisa-a6
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
gcc $F -o sobre-x86 sobre/src/sobre.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm
gcc $F -o sobre-gpu-x86 sobre/src/sobre-gpu.c $(pkg-config --cflags --libs egl glesv2 x11) -lm
gcc $F -Wno-unused-function -o sobre-teste-x86 sobre/src/sobre-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
roda() {   # orientação geometria display
  local o=$1 g=$2 n=$3
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar yes >/dev/null 2>&1 & local wm=$!
  sleep 1
  DISPLAY=:$n TOQUE=xtest RETRATO=0 SOBRE_BIN=$PWD/sobre-x86 SOBRE_GPU_BIN=$PWD/sobre-gpu-x86 \
    timeout 900 ./sobre-teste-x86 > /dev/null 2>&1 || true
  mkdir -p saida/$o; cp /tmp/sobre-teste.txt saida/sobre-$o.txt; cp /tmp/sobre-teste/*.png saida/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
rm -rf saida; mkdir -p saida
roda paisagem 800x480 $1
roda retrato 480x800 $(( $1 + 1 ))
EOS
mkdir -p "$PROJ/logs"
for o in paisagem retrato; do
  scp -q "$SRV:$R/saida/sobre-$o.txt" "$PROJ/logs/teste-sobre-pc-$o.txt"
  mkdir -p "$PROJ/logs/teste-sobre-pc/$o"; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-sobre-pc/$o/" 2>/dev/null || true
  echo "== sobre ($o)"; grep -E "FALHOU|RESUMO|PULADO" "$PROJ/logs/teste-sobre-pc-$o.txt" || true
done
