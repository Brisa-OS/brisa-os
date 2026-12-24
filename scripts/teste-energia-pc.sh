#!/usr/bin/env bash
# teste-energia-pc.sh — roda o energia-teste (Configurações → Energia e bateria, 23/12/2026) NO SERVIDOR (SERVIDOR-CASA),
# num Xvfb com o matchbox, em paisagem 800x480 e retrato 480x800, antes de levar ao tablet. Bateria de mentira (pasta do
# teste), toque pelo XTest. Relatórios em logs/teste-energia-pc-<orientação>.txt e capturas em logs/teste-energia-pc/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-energia
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/configuracoes" "$PKG/carga" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-energia
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-misleading-indentation -Icomum"
IM="imlib2"; pkg-config --exists imlib2 || { IM=""; F="$F -DSEM_IMLIB"; }
mkdir -p bin idiomas/en; cp configuracoes/idiomas/en.txt idiomas/en/configuracoes.txt; cp comum/idiomas/en.txt idiomas/en/comum.txt
gcc $F -o bin/configuracoes configuracoes/src/configuracoes.c $(pkg-config --cflags --libs cairo cairo-xlib x11 $IM) -lm
gcc $F -o bin/energia-teste configuracoes/src/energia-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
roda() {   # orientação geometria display
  local o=$1 g=$2 n=$3
  while [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ]; do n=$((n + 7)); done
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf /tmp/nao-hibernar
  DISPLAY=:$n TOQUE=xtest ESTACAO_IDIOMAS=$PWD/idiomas CONF_BIN=$PWD/bin/configuracoes GB_BIN=$PWD/carga/src/guarda-bateria GB_IDIOMA_SH=$PWD/comum/idioma.sh \
    timeout 600 ./bin/energia-teste > saida/run-$o.out 2>&1 || true
  mkdir -p saida/$o; cp /tmp/energia-teste.txt saida/energia-$o.txt; cp /tmp/energia-teste/*.png saida/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
rm -rf saida; mkdir -p saida
roda paisagem 800x480 241
roda retrato 480x800 242
EOS
mkdir -p "$PROJ/logs"
for o in paisagem retrato; do
  scp -q "$SRV:$R/saida/energia-$o.txt" "$PROJ/logs/teste-energia-pc-$o.txt"
  mkdir -p "$PROJ/logs/teste-energia-pc/$o"; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-energia-pc/$o/" 2>/dev/null || true
  echo "== $o"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-energia-pc-$o.txt" || true
done
