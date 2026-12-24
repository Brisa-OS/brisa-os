#!/usr/bin/env bash
# teste-backup-pc.sh — roda o backup-nas-teste (Brisa Backup 3.0, 23/12/2026) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o
# matchbox, em paisagem (800x480) e retrato (480x800), antes de levar ao tablet. Base: teste-monitor-pc.sh.
# Compila para x86 lá; toque pelo XTest. Display sorteado (não colide com outras frentes). O motor (shell) roda com o
# tar/gzip/find do servidor (GNU); o BusyBox do tablet fica para a rodada no tablet.
# Relatórios em logs/teste-backup-pc-<orientação>.txt e capturas em logs/teste-backup-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-a6
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/backup-nas" "$SRV:$R/"
DISP=$(( (RANDOM % 300) + 300 ))
ssh "$SRV" bash -s -- "$DISP" <<'EOS'
set -e
cd /srv/build/brisa-a6
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
gcc $F -o backup-nas-x86 backup-nas/src/backup-nas.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm
gcc $F -Wno-unused-function -o backup-nas-teste-x86 backup-nas/src/backup-nas-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
cp backup-nas/src/backup-nas-motor ./backup-nas-motor-pc; chmod +x backup-nas-motor-pc
roda() {   # orientação geometria display
  local o=$1 g=$2 n=$3
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar yes >/dev/null 2>&1 & local wm=$!
  sleep 1
  DISPLAY=:$n TOQUE=xtest RETRATO=0 BACKUP_TESTE_MB=${MB:-150} BACKUP_BIN=$PWD/backup-nas-x86 BACKUP_MOTOR=$PWD/backup-nas-motor-pc \
    timeout 900 ./backup-nas-teste-x86 > /dev/null 2>&1 || true
  mkdir -p saida/$o; cp /tmp/backup-nas-teste.txt saida/backup-$o.txt; cp /tmp/backup-nas-teste/*.png saida/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
rm -rf saida; mkdir -p saida
roda paisagem 800x480 $1
roda retrato 480x800 $(( $1 + 1 ))
EOS
mkdir -p "$PROJ/logs"
for o in paisagem retrato; do
  scp -q "$SRV:$R/saida/backup-$o.txt" "$PROJ/logs/teste-backup-pc-$o.txt"
  mkdir -p "$PROJ/logs/teste-backup-pc/$o"; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-backup-pc/$o/" 2>/dev/null || true
  echo "== backup ($o)"; grep -E "FALHOU|RESUMO|PULADO" "$PROJ/logs/teste-backup-pc-$o.txt" || true
done
