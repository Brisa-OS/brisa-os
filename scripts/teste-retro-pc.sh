#!/bin/bash
# teste-retro-pc.sh — roda o retro-teste (RT1–RT7, docs/34 §13) no servidor SERVIDOR-CASA, numa sessão Retrô de verdade
# (Xvfb + brisa-sessao + IceWM 4.2 compilado para o PC) com os binários atuais do NAS. 24/12/2026.
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/teste-retro-pc.sh'"
# Namespace com /tmp próprio; /usr/share/{icewm,applications,estacao/icones} trocados por bind (nada do sistema muda).
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-retro/pc; RI=/srv/build/brisa-interfaces
if [ "${1:-}" != dentro ]; then
  rm -rf $R; mkdir -p $R/bin $R/share $R/fonte $R/out
  cp -a $RI/pc/share/icewm $R/share/icewm; rm -rf $R/share/icewm/taskbar $R/share/icewm/themes/[!b]*   # como no tablet: só o tema brisa-retro
  cp "$PK"/icewm/cfg/* $R/share/icewm/; cp "$PK"/icewm/tema/brisa-retro/*.png "$PK"/icewm/tema/brisa-retro/default.theme $R/share/icewm/themes/brisa-retro/
  cp "$PK"/icewm/tema/brisa-retro/taskbar/*.png $R/share/icewm/themes/brisa-retro/taskbar/; cp "$PK"/icewm/icones/*.png $R/share/icewm/icons/
  cp $RI/bin/* $R/bin/; cp $RI/pc/bin/icewm $R/bin/
  for s in brisa-sessao brisa-interface brisa-retro-wm retro-teste; do cp "$PK/brisa-interfaces/scripts/$s" $R/bin/; chmod +x $R/bin/$s; done
  rsync -a --delete "$PK/comum/" $R/fonte/comum/
  for a in brisa-interfaces/brisa-classica brisa-interfaces/menu-classico relogio/relogio configuracoes/configuracoes calculadora/calculadora; do
    p=${a%%/*}; b=${a##*/}; rsync -a --delete "$PK/$p/" $R/fonte/$p/
    nice -n 10 gcc -std=gnu99 -O2 -w -I$R/fonte/comum -o $R/bin/$b $R/fonte/$p/src/$b.c $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2 xtst xi) -lm -lpthread 2>&1 | grep error | head -3
  done
  exec sudo -n unshare -m -p -f --mount-proc bash "$0" dentro
fi
mount --make-rprivate /; mount -t tmpfs none /tmp; mkdir -p /tmp/home
mount --bind $R/share/icewm /usr/share/icewm; mount --bind $R/share/icewm $RI/pc/share/icewm;   # o LIBDIR do IceWM do PC também mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications
cp $RI/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null
export PATH=$R/bin:$PATH HOME=/tmp/home LANG=C.UTF-8
Xvfb :9 -screen 0 800x480x24 -nolisten tcp > /tmp/xvfb.log 2>&1 & sleep 1; export DISPLAY=:9
echo interface=retro > /tmp/estacao.conf
brisa-sessao > /tmp/sessao.log 2>&1 & sleep 6
timeout 200 retro-teste > /dev/null 2>&1
cp /tmp/retro-teste.txt $R/out/; cp -r /tmp/retro-teste $R/out/ 2>/dev/null; cp /tmp/wm.log $R/out/ 2>/dev/null
cat /tmp/retro-teste.txt
