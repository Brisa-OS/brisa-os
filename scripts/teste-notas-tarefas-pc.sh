#!/usr/bin/env bash
# teste-notas-tarefas-pc.sh [notas|tarefas|senhas|tudo] (senhas: C16, 21/12) — roda o notas-teste / tarefas-teste NO SERVIDOR (SERVIDOR-CASA), num
# Xvfb com o matchbox (paisagem 800x480 e retrato 480x800), antes de levar ao tablet (21/12/2026, C1/C2 do docs/28).
# Compila para x86 lá (gcc + libcairo2-dev/libx11-dev/libxtst-dev/libxi-dev, xvfb, matchbox-window-manager, já
# instalados). Toque pelo XTest (TOQUE=xtest). Relatórios em logs/teste-<app>-pc-<orientação>.txt e capturas em
# logs/teste-<app>-pc/<orientação>/.
set -euo pipefail
QUAL=${1:-tudo}
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-c1c2
PKG="$PROJ/buildroot-ext/package"
rsync -a --delete "$PKG/comum" "$PKG/brisa-notas" "$PKG/brisa-tarefas" "$PKG/brisa-senhas" "$SRV:$R/"
APPS="notas tarefas"; [ "$QUAL" = tudo ] || APPS="$QUAL"
ssh "$SRV" bash -s -- "$APPS" <<'EOS'
set -e
cd /srv/build/brisa-c1c2
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
for a in "$@"; do
  if [ $a = senhas ]; then   # C16 (21/12): kdbx + libargon2 no PC (OpenSSL 3.0 do Ubuntu não tem Argon2)
    gcc $F -DKDBX_LIBARGON2 -o $a brisa-$a/src/$a.c brisa-$a/src/kdbx.c $(pkg-config --cflags --libs cairo cairo-xlib x11 libcrypto expat zlib) -largon2 -lm
  else gcc $F -o $a brisa-$a/src/$a.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm; fi
  gcc $F -o $a-teste brisa-$a/src/$a-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
done
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt
for a in notas tarefas senhas; do cp brisa-$a/idiomas/en.txt idiomas/en/$a.txt; done
roda() {   # app orientação geometria display
  local a=$1 o=$2 g=$3 n=$4
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf
  DISPLAY=:$n TOQUE=xtest RETRATO=0 ESTACAO_IDIOMAS=$PWD/idiomas NOTAS_BIN=$PWD/notas TAREFAS_BIN=$PWD/tarefas SENHAS_BIN=$PWD/senhas \
    timeout 600 ./$a-teste > /dev/null 2>&1 || true
  mkdir -p saida/$a/$o; cp /tmp/$a-teste.txt saida/$a-$o.txt; cp /tmp/$a-teste/*.png saida/$a/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
rm -rf saida; mkdir -p saida
for a in "$@"; do roda $a paisagem 800x480 91; roda $a retrato 480x800 92; done
EOS
mkdir -p "$PROJ/logs"
for a in $APPS; do
  for o in paisagem retrato; do
    scp -q "$SRV:$R/saida/$a-$o.txt" "$PROJ/logs/teste-$a-pc-$o.txt"
    rm -rf "$PROJ/logs/teste-$a-pc/$o"; mkdir -p "$PROJ/logs/teste-$a-pc/$o"; scp -q "$SRV:$R/saida/$a/$o/*.png" "$PROJ/logs/teste-$a-pc/$o/" 2>/dev/null || true
    echo "== $a ($o)"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-$a-pc-$o.txt" || true
  done
done
