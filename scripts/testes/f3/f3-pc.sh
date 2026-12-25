#!/bin/bash
# f3-pc.sh — F3 do docs/36 (24/12/2026) no servidor SERVIDOR-CASA: cortina.h, dock/barra/grade configuráveis nas cascas,
# Configurações → Tela inicial. Sem X para as prévias (modos *_PNG), num namespace com /tmp próprio (nice 10).
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/f3/f3-pc.sh' [compila|previas|unidade|tudo]"
# Prévias em previas/cortina/depois/ e previas/tela-inicial/ (do projeto, no NAS).
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-f3; B=$R/bin; RI=/srv/build/brisa-interfaces
OV="$NASP/buildroot-ext/board/ainol-novo7/rootfs_overlay"
mkdir -p "$B"
cc_() { nice -n 10 gcc -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -I"$PK/comum" -o "$B/$1" "$2" $(pkg-config --cflags --libs ${3:-cairo cairo-xlib x11 imlib2 xtst xi}) -lm 2>&1 | grep -E "error|warning: (unused var|implicit)" | head -5; [ -x "$B/$1" ] || echo "FALHOU: $1"; }
compila() {
  rm -f "$B"/*
  cc_ lancador "$PK/lancador/src/lancador.c"
  cc_ brisa-classica "$PK/brisa-interfaces/src/brisa-classica.c"
  cc_ configuracoes "$PK/configuracoes/src/configuracoes.c"
  cc_ menu-iniciar "$PK/menu-iniciar/src/menu-iniciar.c"
  cc_ brisa-sobmedida "$PK/brisa-sobmedida/src/brisa-sobmedida.c" "xcb"
  cc_ sobmedida-prep "$PK/brisa-sobmedida/src/sobmedida-prep.c" "cairo imlib2"
  for t in lancador/src/casca-toque-teste lancador/src/f3-teste configuracoes/src/config-teste; do [ -f "$PK/$t.c" ] && cc_ "$(basename $t)" "$PK/$t.c" "cairo x11 xtst xi"; done
  [ -f "$NASP/scripts/testes/f3/f3-unidade.c" ] && cc_ f3-unidade "$NASP/scripts/testes/f3/f3-unidade.c" cairo
  ls "$B" | tr '\n' ' '; echo
}
ns() { sudo -n unshare -m -p -f --mount-proc bash -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home /tmp/cortina/sistema; \
  mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications; \
  cp $RI/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; export HOME=/tmp/home; $1"; }
previas_dentro() {
  D1="$NASP/previas/cortina/depois"; D2="$NASP/previas/tela-inicial"; mkdir -p "$D1" "$D2"
  cp "$OV/usr/share/estacao/cortina/"*.png /tmp/cortina/ 2>/dev/null; cp "$OV/usr/share/estacao/cortina/sistema/"*.png /tmp/cortina/sistema/ 2>/dev/null
  for p in luz-noturna bloqueio-tela carga; do cp "$PK/$p/extra/cortina/sistema/"*.png /tmp/cortina/sistema/ 2>/dev/null; done
  for p in relogio brisa-texto brisa-usb; do cp "$PK/$p/extra/cortina/"*.png /tmp/cortina/ 2>/dev/null; done
  for r in calculadora notas qr tempo; do cp "$NASP/buildroot-ext/loja/receitas/$r/raiz/usr/share/estacao/cortina/"*.png /tmp/cortina/ 2>/dev/null; done
  mkdir -p /tmp/apps; cp $RI/apps/*.desktop /tmp/apps/
  for r in calculadora notas qr tempo; do printf '[Desktop Entry]\nName=%s\nExec=%s\nType=Application\nX-Cortina=1\n' "$r" "$r" > /tmp/apps/loja-$r.desktop; done
  echo 'X-Cortina-Nome=Calc.' >> /tmp/apps/loja-calculadora.desktop; echo 'X-Cortina-Exec=unico notas notas --nova' >> /tmp/apps/loja-notas.desktop
  echo 'X-Cortina-Nome=Nova nota' >> /tmp/apps/loja-notas.desktop
  export SOBMEDIDA_ICONES=/usr/share/estacao/icones CORTINA_ICONES=/tmp/cortina CORTINA_APPS=/tmp/apps AVISOS_DIR=/tmp/av; mkdir -p /tmp/av; printf '1\tx\n2\ty\n3\tz\n' > /tmp/av/avisos.txt
  C=/tmp/f3.conf; export EST_CONF=$C
  roda() {   # roda <nome> <conf...>
    local n=$1; shift; : > $C; for k in "$@"; do echo "$k" >> $C; done
    for o in "800 480 paisagem" "480 800 retrato"; do set -- $o
      EST_INTERFACE=completa LANCADOR_PNG=$D2/$n-completa-$3.png LANCADOR_PAINEL=$D1/$n-completa-$3.png LANCADOR_W=$1 LANCADOR_H=$2 $B/lancador
      EST_INTERFACE=classica CLASSICA_PNG=$D2/$n-classica-$3.png CLASSICA_FUNDO=/nao-existe CLASSICA_W=$1 CLASSICA_H=$2 $B/brisa-classica
      EST_INTERFACE=classica CLASSICA_PNG=$D1/$n-classica-$3.png CLASSICA_PAINEL=1 CLASSICA_FUNDO=/nao-existe CLASSICA_W=$1 CLASSICA_H=$2 $B/brisa-classica
      for m in "" cortina; do
        EST_INTERFACE=sobmedida SOBMEDIDA_CACHE=/tmp/smc SOBMEDIDA_PREP=$B/sobmedida-prep SOBMEDIDA_APPS=/tmp/apps SOBMEDIDA_CONF=/tmp/sm.conf SOBMEDIDA_MODO=$m \
          SOBMEDIDA_W=$1 SOBMEDIDA_H=$2 SOBMEDIDA_PNG=/tmp/sm.raw $B/brisa-sobmedida && DD="$D2"; [ "$m" ] && DD="$D1"; $B/sobmedida-prep png /tmp/sm.raw $1 $2 "$DD/$n-sobmedida-$3.png" >/dev/null
      done
    done
  }
  roda padrao "tema=claro"
  roda escuro "tema=escuro"
  roda cheia "cortina=wifi,vpn,acordado,economia,escuro,teclado,gira,captura,apps,armaz,ajustes,avisos,app:calculadora,app:notas,app:qr,app:tempo" "cortina_controles=brilho"
  roda anos90 "estilo=anos90" "tema=claro"
  roda dock-cima "dock_pos=cima" "dock_alinha=esticado" "dock_cel=80"
  roda dock-esq "dock_pos=esquerda" "dock_cel=72"
  roda dock-dir "dock_pos=direita" "grade=6x9"
  roda grade-5x8 "grade=5x8"
  roda grade-10x16 "grade=10x16"
  roda barra-minima "barra_esq=menu" "barra_centro=relogio" "barra_dir=bateria"
  roda barra-cheia "barra_esq=menu,relogio,data,temperatura" "barra_centro=teclado" "barra_dir=volume,avisos,vpn,wifi,bateria"
  # Configurações → Tela inicial (rolagem 0, 700, 1400, 2100; paisagem e retrato)
  : > $C; echo "cortina@completa=wifi,vpn,escuro,app:calculadora" >> $C
  for o in "800 414 paisagem" "480 734 retrato"; do set -- $o
    for r in 0 700 1400 2100; do EST_INTERFACE=completa CONF_PNG="$D2/configuracoes-$3-$r.png" CONF_SEC=inicio CONF_ROL=$r CONF_W=$1 CONF_H=$2 $B/configuracoes; done
    EST_INTERFACE=retro CONF_PNG="$D2/configuracoes-$3-retro.png" CONF_SEC=inicio CONF_W=$1 CONF_H=$2 $B/configuracoes
  done
  ls "$D1" | wc -l; ls "$D2" | wc -l
}
case "${1:-tudo}" in
  compila) compila ;;
  previas) ns "B=$B NASP='$NASP' PK='$PK' OV='$OV' RI=$RI; $(declare -f previas_dentro); previas_dentro" ;;
  unidade) EST_CONF=/tmp/f3u.conf "$B/f3-unidade" ;;
  tudo) compila; "$0" previas ;;
esac
