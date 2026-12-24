#!/usr/bin/env bash
# sistema-pc.sh [quais] — testes automáticos da frente "sistema" de 22/12/2026 NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o
# matchbox (display sorteado), antes de levar ao tablet. quais = lista entre: alternador acentos lancador sistema (padrão: todos)
#   alternador  alternador-teste (A1–A5: prazo do XKillClient)
#   acentos     acentos-teste (E1–E5: est_lookup, acentos em UTF-8)
#   lancador    lancador-teste em paisagem e retrato (L1–L12: avisos, temperatura com Brisa Info de mentira, volume)
#   sistema     sistema-teste.sh com o BusyBox (SI1–SI16: S96audio, aviso, despertador, backup, lojactl com espelho de mentira)
# Relatórios em logs/teste-sistema-pc/<teste>[-orientação].txt.
set -euo pipefail
QUAIS=${1:-"alternador acentos lancador sistema"}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-sistema-22dez
PKG="$PROJ/buildroot-ext/package"; OV="$PROJ/buildroot-ext/board/ainol-novo7/rootfs_overlay"
ssh "$SRV" "mkdir -p $R/fontes"
rsync -a --delete "$PKG/comum" "$PKG/lancador" "$PKG/alternador" "$PKG/brisa-texto" "$PKG/brisa-avisos" "$PKG/relogio" \
  "$PKG/carga" "$PKG/backup-nas" "$SRV:$R/fontes/"
rsync -a "$OV/etc/init.d/S96audio" "$OV/usr/bin/volume" "$OV/usr/bin/lojactl" "$PKG/comum/idioma.sh" "$PROJ/scripts/testes/sistema/" "$SRV:$R/fontes/avulsos/"
ssh "$SRV" bash -s -- "$QUAIS" <<'EOS'
set -e
cd /srv/build/brisa-sistema-22dez
QUAIS="$*"   # (o ssh junta os argumentos: "a b" chega como $1 a, $2 b)
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -Ifontes/comum"
X="cairo cairo-xlib x11"; T="cairo x11 xtst xi"
rm -rf bin; mkdir -p bin saida
cc() { gcc $F -o bin/$1 $2 $(pkg-config --cflags --libs $3) -lm 2>&1 | grep -E "error" || true; }
cc lancador fontes/lancador/src/lancador.c "$X imlib2"
cc lancador-teste fontes/lancador/src/lancador-teste.c "$T"
cc alternador fontes/alternador/src/alternador.c "$X"
cc alternador-teste fontes/alternador/src/alternador-teste.c "$T"
cc acentos-teste fontes/brisa-texto/src/acentos-teste.c "$T"
cc avisos fontes/brisa-avisos/src/avisos.c "$X"
gcc $F -o bin/despertador fontes/relogio/src/despertador.c
for s in fontes/brisa-avisos/src/aviso fontes/carga/src/guarda-bateria fontes/carga/src/vigia-boot fontes/backup-nas/src/backup-nas-motor \
         fontes/avulsos/S96audio fontes/avulsos/volume fontes/avulsos/lojactl; do cp $s bin/; chmod +x bin/${s##*/}; done
# idioma.sh no lugar do /usr/lib/estacao/idioma.sh (português: sem catálogo)
cp fontes/avulsos/idioma.sh bin/idioma.sh
# BusyBox: os scripts rodam com os mesmos applets do tablet
rm -rf bb; mkdir bb; busybox --install -s bb 2>/dev/null || for a in $(busybox --list); do ln -sf /usr/bin/busybox bb/$a; done
# no PC não há /usr/bin/aviso nem /usr/bin/tempo: o teste usa os de bin/ pelo PATH
N=$((100 + RANDOM % 400)); P=$((20000 + RANDOM % 20000))
python3 fontes/avulsos/espelho-teste.py $P "$PWD/espelho" </dev/null >/dev/null 2>&1 & ESP=$!
roda() {   # nome geometria comando...
  local nome=$1 g=$2; shift 2
  Xvfb :$N -screen 0 ${g}x24 -nolisten tcp </dev/null >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$N matchbox-window-manager -use_titlebar no </dev/null >/dev/null 2>&1 & local wm=$!
  sleep 1
  DISPLAY=:$N TOQUE=xtest RETRATO=0 PATH=$PWD/bin:$PATH timeout 600 "$@" </dev/null > saida/$nome.out 2>&1 || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
for q in $QUAIS; do
  case $q in
    alternador) roda alternador 800x480 env ALTERNADOR_BIN=$PWD/bin/alternador bin/alternador-teste; cp /tmp/alternador-teste.txt saida/alternador.txt || true ;;
    acentos) roda acentos 800x480 bin/acentos-teste; cp /tmp/acentos-teste.txt saida/acentos.txt || true ;;
    lancador)
      printf 'servidor=http://127.0.0.1:%s\ntoken=token-de-teste-22dez\n' $P > info.conf; chmod 600 info.conf
      for o in "paisagem 800x480" "retrato 480x800"; do set -- $o
        HOME=$PWD/casa; mkdir -p $HOME; rm -rf /tmp/lancador-teste
        roda lancador-$1 $2 env HOME=$PWD/casa LANCADOR_BIN=$PWD/bin/lancador AVISOS_APP=$PWD/bin LANCADOR_TEMPO=1 INFO_CONF=$PWD/info.conf bin/lancador-teste
        cp /tmp/lancador-teste.txt saida/lancador-$1.txt || true; mkdir -p saida/lancador-$1; cp /tmp/lancador-teste/*.png saida/lancador-$1/ 2>/dev/null || true
      done ;;
    sistema)
      env -i HOME=$PWD/casa PATH=$PWD/bb:/usr/bin:/bin B=$PWD/bin IDIOMA_SH=$PWD/bin/idioma.sh ESPELHO=http://127.0.0.1:$P \
        timeout 300 busybox sh fontes/avulsos/sistema-teste.sh </dev/null > saida/sistema.out 2>&1 || true
      cp /tmp/sistema-teste.txt saida/sistema.txt || true ;;
  esac
done
kill $ESP 2>/dev/null || true
EOS
mkdir -p "$PROJ/logs/teste-sistema-pc"
rsync -a "$SRV:$R/saida/" "$PROJ/logs/teste-sistema-pc/"
for f in "$PROJ"/logs/teste-sistema-pc/*.txt; do echo "== ${f##*/}: $(grep RESUMO "$f" || echo 'sem resumo')"; grep FALHOU "$f" || true; done
