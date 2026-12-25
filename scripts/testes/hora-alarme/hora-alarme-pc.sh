#!/usr/bin/env bash
# hora-alarme-pc.sh — testes da frente "hora/alarme/busca" (23/12) NO SERVIDOR (SERVIDOR-CASA), sem tocar no tablet:
#   compila relogio, brisa-classica, configuracoes, brisa-sobmedida (+ prep e teste) do NAS para x86; num namespace com /tmp
#   próprio e os atalhos/ícones de teste da frente interfaces, sobe Xvfb + matchbox e roda:
#   1) hora-alarme-teste.sh (AL, CL, TR) com o BusyBox no PATH;  2) sobmedida-teste (S1–S25);  3) prévias PNG.
# Relatórios em logs/teste-hora-alarme/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-hora-alarme
PKG="$PROJ/buildroot-ext/package"; OV="$PROJ/buildroot-ext/board/ainol-novo7/rootfs_overlay"
ssh "$SRV" "mkdir -p $R/fontes/avulsos $R/saida"
rsync -a --delete "$PKG/comum" "$PKG/relogio" "$PKG/brisa-interfaces" "$PKG/brisa-sobmedida" "$PKG/configuracoes" "$SRV:$R/fontes/"
rsync -a "$OV/usr/bin/volume" "$PROJ/scripts/testes/hora-alarme/hora-alarme-teste.sh" "$SRV:$R/fontes/avulsos/"
ssh "$SRV" TELA="${TELA:-800x480x24}" bash -s <<'EOS'
set -e
cd /srv/build/brisa-hora-alarme
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -Ifontes/comum"
rm -rf bin; mkdir -p bin saida
cc() { gcc $F -o bin/$1 $2 $(pkg-config --cflags --libs $3) -lm 2>&1 | grep -E "error|warning" | grep -v "unused-result" || true; [ -x bin/$1 ] || echo "FALHOU $1"; }
cc relogio fontes/relogio/src/relogio.c "cairo cairo-xlib x11"
cc brisa-classica fontes/brisa-interfaces/src/brisa-classica.c "cairo cairo-xlib x11 imlib2"
cc configuracoes fontes/configuracoes/src/configuracoes.c "cairo cairo-xlib x11 imlib2"
cc brisa-sobmedida fontes/brisa-sobmedida/src/brisa-sobmedida.c "xcb"
cc sobmedida-prep fontes/brisa-sobmedida/src/sobmedida-prep.c "cairo imlib2"
cc sobmedida-teste fontes/brisa-sobmedida/src/sobmedida-teste.c "cairo x11 xtst xi"
gcc $F -o bin/despertador fontes/relogio/src/despertador.c
cp fontes/relogio/src/alarme.wav bin/; cp fontes/avulsos/volume bin/; chmod +x bin/volume
rm -rf bb; mkdir bb; for a in $(busybox --list); do case $a in xargs|timeout) ;; *) ln -sf /usr/bin/busybox bb/$a ;; esac; done
cat > saida/dentro.sh <<'EOD'
R=/srv/build/brisa-hora-alarme; cd $R
mkdir -p /tmp/home; export HOME=/tmp/home
Xvfb :9 -screen 0 $TELA -nolisten tcp > /tmp/xvfb.log 2>&1 & sleep 1; export DISPLAY=:9
matchbox-window-manager -use_titlebar no -use_cursor no > /tmp/mb.log 2>&1 & sleep 1
env -i HOME=/tmp/home REL_SOM=$R/bin/alarme.wav DISPLAY=:9 PATH=$R/bb:/usr/bin:/bin B=$R/bin PARTES="al cl tr" timeout 400 busybox sh fontes/avulsos/hora-alarme-teste.sh </dev/null > saida/hora-alarme.out 2>&1
cp /tmp/hora-alarme-teste.txt saida/hora-alarme.txt
export PATH=$R/bin:$PATH SOBMEDIDA_BIN=$R/bin/brisa-sobmedida REPOUSO=6 RETRATO=0
timeout 400 $R/bin/sobmedida-teste > saida/sobmedida.out 2>&1
cp /tmp/sobmedida-teste.txt saida/; rm -rf saida/sobmedida-teste; cp -r /tmp/sobmedida-teste saida/ 2>/dev/null
# prévias: Configurações → Tela com a Clássica em uso
printf 'interface=classica\n' > /tmp/estacao.conf
for s in tela energia som wifi toque sistema apps; do CONF_PNG=saida/conf-sec$s.png CONF_SEC=$s $R/bin/configuracoes 2>/dev/null; done
EOD
RI=/srv/build/brisa-interfaces
sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /usr/share/estacao/icones; \
  mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications; cp $RI/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; \
  TELA=$TELA sh /srv/build/brisa-hora-alarme/saida/dentro.sh"
EOS
mkdir -p "$PROJ/logs/teste-hora-alarme"
rsync -a "$SRV:$R/saida/" "$PROJ/logs/teste-hora-alarme/"
cat "$PROJ/logs/teste-hora-alarme/hora-alarme.txt"; tail -8 "$PROJ/logs/teste-hora-alarme/sobmedida-teste.txt"
