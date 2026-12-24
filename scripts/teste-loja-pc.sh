#!/usr/bin/env bash
# teste-loja-pc.sh — roda o loja-teste (Loja 4.0, 21/12/2026) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o matchbox,
# paisagem 800x451 (a janela abaixo da barra do tablet) e retrato 480x771, antes de levar ao tablet.
# Loja de teste local: catálogo e ícones do projeto (loja/) como semente e o lojactl de mentira
# (package/loja/teste/lojactl-falso: download lento com o arquivo crescendo, para a barra de progresso).
# Também gera as prévias PNG (antes = Loja 3.2, depois = 4.0) em previas/loja4/.
# Relatórios em logs/teste-loja-pc-<orientação>.txt e capturas em logs/teste-loja-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-loja4
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R/semente"
rsync -a --delete "$PKG/comum" "$PKG/loja" "$SRV:$R/"
rsync -a "$PROJ/loja/loja.lista" "$PROJ/loja/loja-en.lista" "$PROJ/loja/icones" "$SRV:$R/semente/"
[ -f "$PROJ/logs/loja4/loja-3.2.c" ] && rsync -a "$PROJ/logs/loja4/loja-3.2.c" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-loja4
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
gcc $F -o loja-bin loja/src/loja.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm
gcc $F -Wno-unused-function -o loja-teste loja/src/loja-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt && cp loja/idiomas/en.txt idiomas/en/loja.txt
# prévias (sem X): uma loja de prévia com alguns apps "instalados" e 1 com atualização
rm -rf previa && mkdir -p previa/cache/icones previa/instalados saida/previas
cp semente/loja.lista semente/loja-en.lista previa/cache/; cp semente/icones/*.png previa/cache/icones/
for a in navegador pdf musica imagens calculadora; do awk -F'\t' -v id=$a '$1==id {print $2}' semente/loja.lista > previa/instalados/$a.versao; done
echo "0.9-1*" > previa/instalados/relogio.versao
P="env LOJA_BASE=$PWD/previa ESTACAO_IDIOMAS=$PWD/idiomas"
if [ -f loja-3.2.c ]; then
  gcc $F -DBASE="\"$PWD/previa\"" -DSD_MARCA="\"/\"" -o loja-antiga loja-3.2.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm
  LOJA_PNG=saida/previas/antes-paisagem.png LOJA_CAT=1 ./loja-antiga
  LOJA_PNG=saida/previas/antes-retrato.png LOJA_W=480 LOJA_H=771 LOJA_CAT=1 ./loja-antiga
  LOJA_PNG=saida/previas/antes-app.png LOJA_DET=doom ./loja-antiga
fi
$P LOJA_PNG=saida/previas/depois-paisagem.png LOJA_ABA=0 ./loja-bin
$P LOJA_PNG=saida/previas/depois-retrato.png LOJA_W=480 LOJA_H=771 LOJA_ABA=0 ./loja-bin
$P LOJA_PNG=saida/previas/depois-busca-dood.png LOJA_BUSCA=dood LOJA_FOCO=1 LOJA_H=221 ./loja-bin
$P LOJA_PNG=saida/previas/depois-busca-retrato.png LOJA_BUSCA=jogo LOJA_FOCO=1 LOJA_W=480 LOJA_H=541 ./loja-bin
$P LOJA_PNG=saida/previas/depois-jogos.png LOJA_ABA=8 ./loja-bin
$P LOJA_PNG=saida/previas/depois-atualizacoes.png LOJA_ABA=2 ./loja-bin
$P LOJA_PNG=saida/previas/depois-app.png LOJA_DET=doom ./loja-bin
$P LOJA_PNG=saida/previas/depois-baixando.png LOJA_DET=doom LOJA_PROG="doom 42" ./loja-bin
$P LOJA_PNG=saida/previas/depois-lista-baixando.png LOJA_ABA=0 LOJA_BUSCA=doom LOJA_PROG="doom 42" ./loja-bin
$P LOJA_PNG=saida/previas/depois-ingles.png LOJA_ABA=0 ESTACAO_IDIOMA=en ./loja-bin || true
roda() {   # orientação geometria display retrato(0/1)
  local o=$1 g=$2 n rt=$4
  # display livre (outras frentes usam Xvfb no mesmo servidor: em 21/12 duas rodadas caíram no mesmo :94)
  n=$((300 + RANDOM % 600)); while [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ]; do n=$((n + 1)); done
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  DISPLAY=:$n TOQUE=xtest RETRATO=$rt ESTACAO_IDIOMAS=$PWD/idiomas LOJA_BIN=$PWD/loja-core LOJACTL=$PWD/loja/teste/lojactl-falso \
    LOJA_SEMENTE=$PWD/semente TESTE_APP=tmux timeout 900 ./loja-teste > /dev/null 2>&1 || true
  mkdir -p saida/$o; cp /tmp/loja-teste.txt saida/loja-$o.txt; cp /tmp/loja-teste/*.png saida/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
printf '#!/bin/sh\nulimit -c unlimited\nexec %s/loja-bin "$@"\n' "$PWD" > loja-core; chmod +x loja-core
rm -f /tmp/core.loja-bin.*
rm -rf saida/paisagem saida/retrato
roda paisagem 800x451 93 0
roda retrato 480x771 94 1
for c in /tmp/core.loja-bin.*; do [ -f "$c" ] && { echo "== CORE $c"; gdb -q -batch -ex bt ./loja-bin "$c" 2>&1 | grep "^#" | head -20; }; done; true
EOS
mkdir -p "$PROJ/logs" "$PROJ/previas/loja4"
scp -q "$SRV:$R/saida/previas/*.png" "$PROJ/previas/loja4/" 2>/dev/null || true
for o in paisagem retrato; do
  scp -q "$SRV:$R/saida/loja-$o.txt" "$PROJ/logs/teste-loja-pc-$o.txt"
  rm -rf "$PROJ/logs/teste-loja-pc/$o"; mkdir -p "$PROJ/logs/teste-loja-pc/$o"; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-loja-pc/$o/" 2>/dev/null || true
  echo "== loja ($o)"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-loja-pc-$o.txt" || true
done
