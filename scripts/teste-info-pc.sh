#!/usr/bin/env bash
# teste-info-pc.sh [tempo|radio|noticias|conversor ...] — roda o <app>-teste dos apps do Brisa Info (C3/C9/C10/C11 do
# docs/28, docs/33) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o matchbox (paisagem 800x480 e retrato 480x800), antes do
# tablet (21/12/2026; base: teste-notas-tarefas-pc.sh). Compila para x86 lá. O servidor Brisa Info roda na mesma máquina:
# o teste usa /srv/build/brisa-info-c/info.conf (servidor=http://127.0.0.1:8099 + token; criado à parte, 600, fora do
# projeto). Som: snd-dummy (placa ALSA de mentira, em tempo real) + mpg123 no servidor.
# Relatórios em logs/teste-<app>-pc-<orientação>.txt e capturas em logs/teste-<app>-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=${R:-/srv/build/brisa-info-c}   # R= e DISP= outros: duas rodadas ao mesmo tempo
DISP=${DISP:-213}
PKG="$PROJ/buildroot-ext/package"
APPS="${*:-tempo radio noticias conversor}"
declare -A PACOTE=([tempo]=brisa-tempo [radio]=brisa-radio [noticias]=brisa-noticias [conversor]=brisa-conversor)
LISTA=""; ORIG=("$PKG/comum"); for a in $APPS; do LISTA="$LISTA $a:${PACOTE[$a]}"; ORIG+=("$PKG/${PACOTE[$a]}"); done
rsync -a "${ORIG[@]}" "$SRV:$R/"
ssh "$SRV" bash -s -- "$R" "$DISP" $LISTA <<'EOS'
set -e
cd "$1"; D=$2; shift 2
[ -f info.conf ] || cp /srv/build/brisa-info-c/info.conf .
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt
for ap in "$@"; do a=${ap%%:*}; p=${ap#*:}
  gcc $F -o $a $p/src/$a.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm
  gcc $F -o $a-teste $p/src/$a-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
  cp $p/idiomas/en.txt idiomas/en/$a.txt
done
# som: placa ALSA de mentira (snd-dummy, /etc/modules-load.d) toca em tempo real como no tablet; sem ela, só consome
TOC=""; [ -e /dev/snd/pcmC0D0p ] && command -v mpg123 >/dev/null || TOC="cat > /dev/null"
roda() {   # app orientação geometria display
  local a=$1 o=$2 g=$3 n=$4
  while [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ]; do n=$((n + 7)); done   # display livre (22/12: duas rodadas no :171)
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf
  DISPLAY=:$n TOQUE=xtest RETRATO=0 ESTACAO_IDIOMAS=$PWD/idiomas INFO_CONF=$PWD/info.conf INFO_TOCADOR="$TOC" PATH="$PWD:$PATH" \
    timeout 900 ./$a-teste > /dev/null 2>&1 || true
  mkdir -p saida/$a/$o; cp /tmp/$a-teste.txt saida/$a-$o.txt; cp /tmp/$a-teste/*.png saida/$a/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
mkdir -p saida
for ap in "$@"; do a=${ap%%:*}; rm -rf saida/$a saida/$a-*.txt; roda $a paisagem 800x480 $D; roda $a retrato 480x800 $((D + 1)); done
EOS
mkdir -p "$PROJ/logs"
for a in $APPS; do
  for o in paisagem retrato; do
    scp -q "$SRV:$R/saida/$a-$o.txt" "$PROJ/logs/teste-$a-pc-$o.txt" || continue
    mkdir -p "$PROJ/logs/teste-$a-pc/$o"; scp -q "$SRV:$R/saida/$a/$o/*.png" "$PROJ/logs/teste-$a-pc/$o/" 2>/dev/null || true
    echo "== $a ($o)"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-$a-pc-$o.txt" || true
  done
done
