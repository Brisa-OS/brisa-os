#!/usr/bin/env bash
# teste-c-pc.sh <app> [paisagem|retrato|tudo] — roda o <app>-teste das ferramentas C6/C7/C8/C14/C15 (docs/28) NO SERVIDOR
# (SERVIDOR-CASA), num Xvfb com o matchbox (paisagem 800x480 e retrato 480x800), antes de levar ao tablet (21/12/2026).
# Base: scripts/teste-notas-tarefas-pc.sh. Compila para x86 lá; toque pelo XTest (TOQUE=xtest).
# Apps: avisos (brisa-avisos), luz (luz-noturna), bloqueio (bloqueio-tela), contatos (brisa-contatos),
#       gravador (brisa-gravador).
# Relatórios em logs/teste-<app>-pc-<orientação>.txt e capturas em logs/teste-<app>-pc/<orientação>/.
set -euo pipefail
APP=${1:?uso: teste-c-pc.sh <app> [paisagem|retrato|tudo]}
QUAL=${2:-tudo}
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-c-noite
PKG="$PROJ/buildroot-ext/package"
case $APP in
  avisos) P=brisa-avisos; LIBS="" ;;
  luz) P=luz-noturna; LIBS="xrandr" ;;
  bloqueio) P=bloqueio-tela; LIBS="" ;;
  contatos) P=brisa-contatos; LIBS="" ;;
  gravador) P=brisa-gravador; LIBS="alsa,vorbisenc,vorbisfile,vorbis,ogg" ;;
  *) echo "app desconhecido: $APP"; exit 1 ;;
esac
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/$P" "$SRV:$R/"
ssh "$SRV" bash -s -- "$APP" "$P" "$QUAL" "$LIBS" <<'EOS'
set -e
cd /srv/build/brisa-c-noite
APP=$1; P=$2; QUAL=$3; LIBS=$(echo "$4" | tr , " ")
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-unused-function -Icomum"
for c in $P/src/*.c; do
  b=$(basename $c .c)
  case $b in *-teste) L="cairo x11 xtst xi" ;; *) L="cairo cairo-xlib x11 $LIBS" ;; esac
  gcc $F -o bin-$b $c $(pkg-config --cflags --libs $L) -lm -lpthread
done
for s in $P/src/*; do case $s in *.c|*.h) ;; *) [ -f $s ] && cp $s bin-$(basename $s) && chmod +x bin-$(basename $s) ;; esac; done
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt
[ -f $P/idiomas/en.txt ] && cp $P/idiomas/en.txt idiomas/en/$APP.txt
roda() {   # orientação geometria display
  local o=$1 g=$2 n=$3
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf
  B=$PWD
  DISPLAY=:$n TOQUE=xtest RETRATO=0 ESTACAO_IDIOMAS=$B/idiomas PATH=$B/pc-bin:$PATH \
    timeout 900 ./bin-$APP-teste > saida/$APP-$o.out 2>&1 || true
  mkdir -p saida/$APP/$o; cp /tmp/$APP-teste.txt saida/$APP-$o.txt || true; cp /tmp/$APP-teste/*.png saida/$APP/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
# nomes "de verdade" num PATH só do teste (o teste chama "avisos", "aviso"...)
mkdir -p pc-bin; for b in bin-*; do ln -sf ../$b pc-bin/${b#bin-}; done
mkdir -p saida; rm -rf saida/$APP saida/$APP-*.txt
case $QUAL in paisagem|tudo) roda paisagem 800x480 93 ;; esac
case $QUAL in retrato|tudo) roda retrato 480x800 94 ;; esac
EOS
mkdir -p "$PROJ/logs"
for o in paisagem retrato; do
  [ "$QUAL" = tudo ] || [ "$QUAL" = $o ] || continue
  scp -q "$SRV:$R/saida/$APP-$o.txt" "$PROJ/logs/teste-$APP-pc-$o.txt" || { echo "== $APP ($o): sem relatório"; ssh "$SRV" "tail -20 $R/saida/$APP-$o.out"; continue; }
  mkdir -p "$PROJ/logs/teste-$APP-pc/$o"; scp -q "$SRV:$R/saida/$APP/$o/*.png" "$PROJ/logs/teste-$APP-pc/$o/" 2>/dev/null || true
  echo "== $APP ($o)"; grep -a -E "FALHOU|RESUMO" "$PROJ/logs/teste-$APP-pc-$o.txt" || true
done
