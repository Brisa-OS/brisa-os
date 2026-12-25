#!/usr/bin/env bash
# teste-menu-pc.sh — roda o menu-teste (Menu iniciar 3.0, 22/12/2026) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o matchbox,
# paisagem 800x414 (a janela do menu no tablet) e retrato 480x734, antes de levar ao tablet.
# Semente: os .desktop e ícones do tablet (logs/menu3/semente/raiz, tirados por SSH, só leitura).
# Também gera as prévias PNG (antes = menu 2.1, depois = 3.0) em previas/menu3/.
# 24/12 (menu 3.1, F4 "Menu clean"): o "antigo" do tempo de abrir passa a ser o 3.0 (logs/menu-clean/menu-iniciar-3.0.c) e as
# prévias do 3.1 (paisagem/retrato × claro/escuro, folhas ⋯/app/aba, Todos, busca) vão para previas/menu-clean/depois/.
# Relatórios em logs/teste-menu-pc-<orientação>.txt e capturas em logs/teste-menu-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-menu3
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/menu-iniciar" "$SRV:$R/"
rsync -a --delete "$PROJ/logs/menu3/semente/" "$SRV:$R/semente/"
rsync -a "$PROJ/logs/menu-clean/menu-iniciar-3.0.c" "$PROJ/loja/icones/doom.png" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-menu3
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
gcc $F -o menu-bin menu-iniciar/src/menu-iniciar.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm
gcc $F -Wno-unused-function -o menu-teste menu-iniciar/src/menu-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
cp menu-iniciar-3.0.c menu-iniciar/src/menu-antigo.c
gcc $F -Wno-comment -DRAIZ="\"$PWD/semente/raiz\"" -o menu-antigo menu-iniciar/src/menu-antigo.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm; rm -f menu-iniciar/src/menu-antigo.c
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt && cp menu-iniciar/idiomas/en.txt idiomas/en/menu-iniciar.txt
A=$PWD/semente/raiz/usr/share/applications; I=$PWD/semente/raiz/usr/share/estacao/icones
# prévias (sem X), com 3 favoritos e 5 recentes de exemplo, num estacao.conf só da prévia (EST_CONF)
mkdir -p saida/previas saida/depois; rm -f saida/depois/*.png
C=$PWD/saida/conf.tmp; printf 'interface=completa\nfavoritos=navegador,arquivos,loja-notas\n' > $C
now=$(date +%s); printf 'loja-yt\t9\t%s\nnetsurf\t20\t%s\nloja-notas\t4\t%s\narquivos\t7\t%s\nloja-tempo\t2\t%s\n' $now $((now-60)) $((now-120)) $((now-300)) $((now-900)) > saida/rec
# prévia: os apps do tablet + um DOOM (como se instalado pela Loja), para a busca "dood"
mkdir -p saida/apps saida/icones saida/inst; cp $A/*.desktop saida/apps/; cp $I/*.png saida/icones/; cp doom.png saida/icones/loja-doom.png
printf '[Desktop Entry]\nType=Application\nName=DOOM\nComment=O clássico de tiro em primeira pessoa (prboom)\nExec=doom\nX-Categoria=Jogos\n' > saida/apps/loja-doom.desktop
echo usr/share/applications/loja-doom.desktop > saida/inst/doom.lista
printf 'navegador\narquivos\nloja\nconfiguracoes\napps\n' > saida/tela-inicial
P="env EST_CONF=$C EST_INTERFACE=completa MENU_APPS=$PWD/saida/apps MENU_ICONES=$PWD/saida/icones MENU_RECENTES=$PWD/saida/rec MENU_LOJA_INST=$PWD/saida/inst MENU_TELA_INICIAL=$PWD/saida/tela-inicial ESTACAO_IDIOMAS=$PWD/idiomas"
O=saida/depois
for tema in claro escuro; do
  printf 'interface=completa\nfavoritos=navegador,arquivos,loja-notas\n' > $C; [ $tema = escuro ] && echo tema=escuro >> $C
  $P MENU_PNG=$O/inicio-paisagem-$tema.png ./menu-bin
  $P MENU_PNG=$O/inicio-retrato-$tema.png MENU_W=480 MENU_H=734 ./menu-bin
  $P MENU_PNG=$O/todos-paisagem-$tema.png MENU_CHIP=2 ./menu-bin
  $P MENU_PNG=$O/todos-retrato-$tema.png MENU_CHIP=2 MENU_W=480 MENU_H=734 ./menu-bin
  $P MENU_PNG=$O/folha-mais-paisagem-$tema.png MENU_FOLHA=mais ./menu-bin
  $P MENU_PNG=$O/folha-mais-retrato-$tema.png MENU_FOLHA=mais MENU_W=480 MENU_H=734 ./menu-bin
  $P MENU_PNG=$O/folha-app-loja-paisagem-$tema.png MENU_FOLHA=app:loja-doom ./menu-bin
  $P MENU_PNG=$O/folha-app-retrato-$tema.png MENU_FOLHA=app:arquivos MENU_W=480 MENU_H=734 ./menu-bin
  $P MENU_PNG=$O/folha-aba-paisagem-$tema.png MENU_FOLHA=aba ./menu-bin
  $P MENU_PNG=$O/folha-aba-retrato-$tema.png MENU_FOLHA=aba MENU_W=480 MENU_H=734 ./menu-bin
  $P MENU_PNG=$O/categoria-paisagem-$tema.png MENU_CHIP=4 ./menu-bin
  $P MENU_PNG=$O/busca-paisagem-$tema.png MENU_BUSCA=nav ./menu-bin
  $P MENU_PNG=$O/busca-foco-retrato-$tema.png MENU_FOCO=1 MENU_W=480 MENU_H=734 ./menu-bin
done
printf 'interface=completa\n' > $C; $P MENU_PNG=$O/inicio-vazio-paisagem-claro.png MENU_RECENTES=/nada ./menu-bin
printf 'interface=completa\nfavoritos=navegador,arquivos,loja-notas\n' > $C; $P MENU_PNG=$O/inicio-ingles-paisagem-claro.png ESTACAO_IDIOMA=en ./menu-bin
roda() {   # orientação geometria retrato(0/1)
  local o=$1 g=$2 n rt=$3
  n=$((300 + RANDOM % 600)); while [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ]; do n=$((n + 1)); done
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  DISPLAY=:$n TOQUE=xtest RETRATO=$rt ESTACAO_IDIOMAS=$PWD/idiomas MENU_BIN=$PWD/menu-core MENU_ANTIGO=$PWD/menu-antigo \
    MENU_SEMENTE=$A MENU_ICONES=$I timeout 900 ./menu-teste > /dev/null 2>&1 || true
  mkdir -p saida/$o; cp /tmp/menu-teste.txt saida/menu-$o.txt; cp /tmp/menu-teste/*.png saida/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
printf '#!/bin/sh\nulimit -c unlimited\nexec %s/menu-bin "$@"\n' "$PWD" > menu-core; chmod +x menu-core
rm -f /tmp/core.menu-bin.*
rm -rf saida/paisagem saida/retrato
roda paisagem 800x414 0
roda retrato 480x734 1
for c in /tmp/core.menu-bin.*; do [ -f "$c" ] && { echo "== CORE $c"; gdb -q -batch -ex bt ./menu-bin "$c" 2>&1 | grep "^#" | head -20; }; done; true
EOS
mkdir -p "$PROJ/logs" "$PROJ/previas/menu-clean/depois"
scp -q "$SRV:$R/saida/depois/*.png" "$PROJ/previas/menu-clean/depois/" 2>/dev/null || true
for o in paisagem retrato; do
  scp -q "$SRV:$R/saida/menu-$o.txt" "$PROJ/logs/teste-menu-pc-$o.txt"
  rm -rf "$PROJ/logs/teste-menu-pc/$o"; mkdir -p "$PROJ/logs/teste-menu-pc/$o"; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-menu-pc/$o/" 2>/dev/null || true
  echo "== menu ($o)"; grep -E "TEMPO|FALHOU|PULADO|RESUMO" "$PROJ/logs/teste-menu-pc-$o.txt" || true
done
