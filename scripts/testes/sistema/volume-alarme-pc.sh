#!/usr/bin/env bash
# volume-alarme-pc.sh — volume-alarme-teste.sh (SI1/SI4, 23/12) NO SERVIDOR (SERVIDOR-CASA): compila relogio, despertador,
# teclas, lançador, Configurações e brisa-classica do NAS, sobe um Xvfb + matchbox num display livre e roda o teste com o
# BusyBox no PATH (amixer/aplay de mentira). VIVO=1 (padrão aqui) inclui o alarme "daqui a 1 min".
# Relatório: logs/teste-volume-alarme/pc.txt.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-volume-alarme
PKG="$PROJ/buildroot-ext/package"; OV="$PROJ/buildroot-ext/board/ainol-novo7/rootfs_overlay"
ssh "$SRV" "mkdir -p $R/fontes/avulsos"
rsync -a --delete "$PKG/comum" "$PKG/relogio" "$PKG/teclas" "$PKG/lancador" "$PKG/configuracoes" "$PKG/brisa-interfaces" "$SRV:$R/fontes/"
rsync -a "$OV/etc/init.d/S96audio" "$OV/usr/bin/volume" "$PROJ/scripts/testes/sistema/volume-alarme-teste.sh" "$SRV:$R/fontes/avulsos/"
ssh "$SRV" VIVO="${VIVO:-1}" bash -s <<'EOS'
set -e
cd /srv/build/brisa-volume-alarme
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-unused-function -Ifontes/comum"
rm -rf bin; mkdir -p bin saida
cc() { gcc $F -o bin/$1 $2 $(pkg-config --cflags --libs $3) -lm 2>&1 | grep -E "error|warning" || true; }
cc relogio fontes/relogio/src/relogio.c "cairo cairo-xlib x11"
cc lancador fontes/lancador/src/lancador.c "cairo cairo-xlib x11 imlib2"
cc configuracoes fontes/configuracoes/src/configuracoes.c "cairo cairo-xlib x11 imlib2"
cc brisa-classica fontes/brisa-interfaces/src/brisa-classica.c "cairo cairo-xlib x11 imlib2"
gcc $F -o bin/despertador fontes/relogio/src/despertador.c
gcc $F -o bin/teclas fontes/teclas/src/teclas.c
cp fontes/avulsos/S96audio fontes/avulsos/volume bin/; chmod +x bin/volume bin/S96audio
rm -rf bb; mkdir bb; busybox --install -s bb 2>/dev/null || for a in $(busybox --list); do ln -sf /usr/bin/busybox bb/$a; done
for N in $(seq 150 199); do [ -e /tmp/.X$N-lock ] || break; done
Xvfb :$N -screen 0 800x480x24 -nolisten tcp </dev/null >/dev/null 2>&1 & XV=$!; sleep 1
DISPLAY=:$N matchbox-window-manager -use_titlebar no </dev/null >/dev/null 2>&1 & WM=$!; sleep 1
env -i HOME=$PWD/casa DISPLAY=:$N PATH=$PWD/bb:/usr/bin:/bin B=$PWD/bin VIVO=$VIVO \
  timeout 300 busybox sh fontes/avulsos/volume-alarme-teste.sh </dev/null > saida/pc.out 2>&1 || true
kill $WM $XV 2>/dev/null || true; wait $WM $XV 2>/dev/null || true
cp /tmp/volume-alarme-teste.txt saida/pc.txt || true
EOS
mkdir -p "$PROJ/logs/teste-volume-alarme"
rsync -a "$SRV:$R/saida/" "$PROJ/logs/teste-volume-alarme/"
cat "$PROJ/logs/teste-volume-alarme/pc.txt"
