#!/usr/bin/env bash
# sistema-tablet.sh [quais] — testes automáticos da frente "sistema" de 22/12/2026 NO TABLET, com binários de /tmp/sist
# (Fluxo 1: nada em /usr; um reboot volta ao sistema limpo). quais (padrão: todos):
#   alternador acentos sistema copiados lancador
# Tudo dentro da trava, com o prazo DENTRO dela (docs/30): flock /tmp/tablet-teste.lock timeout N sh -c '…'.
# copiados: troca o brisa-texto da imagem pelo de /tmp (C7) e devolve o da imagem no fim.
# lancador: pausa o laço do .xinitrc (SIGSTOP), roda o lançador de /tmp com o teste e devolve (SIGCONT: o laço sobe o da imagem).
# Relatórios em logs/teste-sistema-tablet/.
set -uo pipefail
QUAIS=${1:-"alternador acentos sistema copiados lancador"}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SSH="$PROJ/scripts/ssh-tablet.sh"
# a pasta do projeto tem espaços: atalho sem espaço para os comandos de compilação
ln -sfn "$PROJ/buildroot-ext" /tmp/sist-ext
OV=/tmp/sist-ext/board/ainol-novo7/rootfs_overlay; PKG=/tmp/sist-ext/package
O=${O:-$HOME/build/ainol-a13/br-out-weston}; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -I$PKG/comum"
X="cairo cairo-xlib x11"; T="cairo x11 xtst xi"
L=/tmp/sist-tablet; rm -rf "$L"; mkdir -p "$L"
cc() { $CC $F -o "$L/$1" "$2" $($PC --cflags --libs $3) -lm 2>&1 | grep error; }
cc lancador $PKG/lancador/src/lancador.c "$X imlib2"; cc lancador-teste $PKG/lancador/src/lancador-teste.c "$T"
cc alternador $PKG/alternador/src/alternador.c "$X"; cc alternador-teste $PKG/alternador/src/alternador-teste.c "$T"
cc acentos-teste $PKG/brisa-texto/src/acentos-teste.c "$T"
cc brisa-texto $PKG/brisa-texto/src/brisa-texto.c "$X xtst xfixes xext xi"; cc copiados $PKG/brisa-texto/src/copiados.c "$X"
cc copiados-teste $PKG/brisa-texto/src/copiados-teste.c "$T"
cc avisos $PKG/brisa-avisos/src/avisos.c "$X"
$CC -std=gnu99 -O2 -o $L/despertador $PKG/relogio/src/despertador.c
for s in $PKG/brisa-avisos/src/aviso $PKG/carga/src/guarda-bateria $PKG/carga/src/vigia-boot $PKG/backup-nas/src/backup-nas-motor \
         $OV/etc/init.d/S96audio $OV/usr/bin/lojactl "$PROJ/scripts/testes/sistema/sistema-teste.sh"; do cp "$s" $L/; done
chmod +x $L/*
cat > $L/roda.sh <<'EOS'
#!/bin/sh
# roda.sh <teste> — chamado dentro da trava (com prazo) no tablet
S=/tmp/sist; export DISPLAY=:0
case "$1" in
  alternador) ALTERNADOR_BIN=$S/alternador $S/alternador-teste ;;
  acentos) $S/acentos-teste ;;
  sistema) B=$S sh $S/sistema-teste.sh > /tmp/sistema-teste.out 2>&1; amixer -q sset 'Power Amplifier' 25% ;;
  copiados)
    killall brisa-texto 2>/dev/null; sleep 1
    ( for f in 3 4 5 6 7 8 9; do eval "exec $f>&-"; done; exec setsid $S/brisa-texto > /tmp/brisa-texto-teste.log 2>&1 < /dev/null ) &
    sleep 2
    RETRATO=0 COPIADOS_BIN=$S/copiados $S/copiados-teste > /tmp/copiados-teste.out 2>&1
    killall brisa-texto 2>/dev/null; sleep 1
    ( for f in 3 4 5 6 7 8 9; do eval "exec $f>&-"; done; exec setsid brisa-texto > /tmp/brisa-texto.log 2>&1 < /dev/null ) & ;;
  lancador)
    lp=$(pidof lancador | cut -d' ' -f1); pai=$(awk '/^PPid:/ {print $2}' /proc/$lp/status 2>/dev/null)
    [ -n "$pai" ] && kill -STOP $pai; kill $lp 2>/dev/null; sleep 2
    PATH=$S:$PATH LANCADOR_BIN=$S/lancador AVISOS_APP=$S $S/lancador-teste > /tmp/lancador-teste.out 2>&1
    amixer -q sset 'Power Amplifier' 25%
    [ -n "$pai" ] && kill -CONT $pai ;;
esac
EOS
chmod +x $L/roda.sh
tar -C $L -cf /tmp/sist-tablet.tar .
timeout 120 "$SSH" 'rm -rf /tmp/sist; mkdir -p /tmp/sist; cd /tmp/sist && tar xf -' < /tmp/sist-tablet.tar || { echo "falha ao copiar"; exit 1; }
mkdir -p "$PROJ/logs/teste-sistema-tablet"
for q in $QUAIS; do
  case $q in lancador) N=420 ;; copiados) N=1500 ;; *) N=300 ;; esac
  echo "== $q (até $N s, esperando a trava)"
  timeout $((N + 3600)) "$SSH" "flock /tmp/tablet-teste.lock timeout $N sh /tmp/sist/roda.sh $q 3>&- 9>&- < /dev/null > /tmp/sist-$q.out 2>&1; cat /tmp/$q-teste.txt" \
    > "$PROJ/logs/teste-sistema-tablet/$q.txt" 2>&1
  grep -E "RESUMO|FALHOU" "$PROJ/logs/teste-sistema-tablet/$q.txt"
done
timeout 30 "$SSH" 'fuser /tmp/tablet-teste.lock 2>/dev/null; echo " (fuser da trava)"; pidof lancador brisa-texto'
