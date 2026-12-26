#!/bin/bash
# ti3-pc.sh [compila|previas|vivo|arm|tudo] — Configurações 3.3 — Tela inicial v3 (docs/36 §24, 25/12/2026 noite) no servidor SERVIDOR-CASA.
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/cfg32/ti3-pc.sh' compila"
# compila: gcc x86 (avisos = erro de revisão) de configuracoes, lancador, brisa-classica, brisa-sobmedida e testes
# previas: antes (cópia /srv/build/brisa-ti3/antes, tirada antes da 3.3) × depois, Tela inicial (barra, dock, menu, lista
#          aberta, meio do arrasto), paisagem/retrato, fonte 80/100/140 → previas/tela-inicial-v3 (NAS)
# arm:     binários ARM (toolchain do Buildroot) em /srv/build/brisa-cfg32/arm.tar, para o cfg32-tablet.sh
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-ti3; mkdir -p $R/bin $R/src
PKGS="comum configuracoes lancador brisa-interfaces brisa-sobmedida"
sincroniza() { for p in $PKGS; do mkdir -p $R/src/$p; rsync -a --delete "$PK/$p/" $R/src/$p/; done; }
F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-misleading-indentation"
compila() {
  sincroniza; cd $R
  local X="$(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2)" TT="$(pkg-config --cflags --libs cairo x11 xtst xi)"
  gcc $F -Isrc/comum -o bin/configuracoes src/configuracoes/src/configuracoes.c $X -lm
  gcc $F -Isrc/comum -o bin/lancador src/lancador/src/lancador.c $X -lm
  gcc $F -Isrc/comum -o bin/brisa-classica src/brisa-interfaces/src/brisa-classica.c $X -lm
  gcc $F -Wno-unused-function -Isrc/comum -o bin/brisa-sobmedida src/brisa-sobmedida/src/brisa-sobmedida.c $(pkg-config --cflags --libs xcb cairo) -lm
  gcc $F -Wno-unused-function -Isrc/comum -o bin/config-teste src/configuracoes/src/config-teste.c $TT -lm
  gcc $F -Wno-unused-function -Isrc/comum -o bin/casca-toque-teste src/lancador/src/casca-toque-teste.c $TT -lm
  if [ -d $R/antes ]; then gcc $F -w -I$R/antes/comum -o bin/configuracoes-antes $R/antes/configuracoes/src/configuracoes.c $X -lm; fi
  gcc $F -Wno-unused-function -Isrc/comum -o bin/sobmedida-teste src/brisa-sobmedida/src/sobmedida-teste.c $TT -lm
  ls -la bin | tail -n +2 | awk '{print $NF}' | tr '\n' ' '; echo
}
ns() { sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
  mount --bind /srv/build/brisa-interfaces/icones /usr/share/estacao/icones; mount --bind /srv/build/brisa-interfaces/apps /usr/share/applications; \
  cp /srv/build/brisa-interfaces/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; export HOME=/tmp/home; $1"; }
previas_dentro() {
  local IT="$NASP/previas/tela-inicial-v3"; mkdir -p "$IT"; cd /tmp
  for o in paisagem:800:418 retrato:480:738; do local nm=${o%%:*} W=$(echo $o | cut -d: -f2) H=${o##*:}
    for f in 80 100 140; do for t in claro escuro; do
      [ $t = escuro ] && [ $f != 100 ] && continue
      printf "interface=completa\ntema=$t\nfonte=$f\n" > /tmp/estacao.conf; [ $nm = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
      export EST_INTERFACE=completa
      for v in antes depois; do B=$R/bin/configuracoes; [ $v = antes ] && B=$R/bin/configuracoes-antes; [ -x $B ] || continue
        CONF_PNG="$IT/$v-$nm-f$f-$t-barra.png" CONF_SEC="inicio#barra" CONF_W=$W CONF_H=$H $B 2>/dev/null
        CONF_PNG="$IT/$v-$nm-f$f-$t-dock.png" CONF_SEC="inicio#dock" CONF_W=$W CONF_H=$H $B 2>/dev/null
        CONF_PNG="$IT/$v-$nm-f$f-$t-menu.png" CONF_SEC="inicio#menu" CONF_W=$W CONF_H=$H $B 2>/dev/null
      done
      B=$R/bin/configuracoes
      CONF_PNG="$IT/depois-$nm-f$f-$t-lista-menu.png" CONF_LISTA=menu CONF_SEC="inicio#menu" CONF_W=$W CONF_H=$H $B 2>/dev/null
      CONF_PNG="$IT/depois-$nm-f$f-$t-arrasto-barra.png" CONF_ARRASTO="2001 260 30" CONF_SEC="inicio#barra" CONF_W=$W CONF_H=$H $B 2>/dev/null
      CONF_PNG="$IT/depois-$nm-f$f-$t-arrasto-dock.png" CONF_ARRASTO="2450 150 0" CONF_SEC="inicio#dock" CONF_W=$W CONF_H=$H $B 2>/dev/null
    done; done
    printf "interface=completa\nbarra_esq@completa=menu,data\nbarra_centro@completa=relogio\nbarra_dir@completa=wifi,bateria\nbarra_ordem@completa=menu,data,temperatura,|,relogio,|,avisos,wifi,bateria\n" > /tmp/estacao.conf
    [ $nm = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
    EST_INTERFACE=completa CONF_PNG="$IT/depois-$nm-tres-zonas.png" CONF_SEC="inicio#barra" CONF_W=$W CONF_H=$H $R/bin/configuracoes 2>/dev/null
    for itf in classica sobmedida; do printf "interface=$itf\n" > /tmp/estacao.conf; [ $nm = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
      for v in antes depois; do B=$R/bin/configuracoes; [ $v = antes ] && B=$R/bin/configuracoes-antes
        EST_INTERFACE=$itf CONF_PNG="$IT/$v-$nm-$itf-barra.png" CONF_SEC="inicio#barra" CONF_W=$W CONF_H=$H $B 2>/dev/null
        EST_INTERFACE=$itf CONF_PNG="$IT/$v-$nm-$itf-menu.png" CONF_SEC="inicio#menu" CONF_W=$W CONF_H=$H $B 2>/dev/null; done
      EST_INTERFACE=$itf CONF_PNG="$IT/depois-$nm-$itf-lista-menu.png" CONF_LISTA=menu CONF_SEC="inicio#menu" CONF_W=$W CONF_H=$H $R/bin/configuracoes 2>/dev/null
    done
  done
  ls "$IT" | wc -l
}
arm() {
  sincroniza; cd $R; local O=/srv/build/br-out-weston CC=/srv/build/br-out-weston/host/bin/arm-linux-gcc PC=/srv/build/br-out-weston/host/bin/pkg-config
  mkdir -p arm; local FA="$F -Wno-unused-function -Isrc/comum" X="$($PC --cflags --libs cairo cairo-xlib x11 imlib2)" TT="$($PC --cflags --libs cairo x11 xtst xi)"
  nice $CC $FA -o arm/configuracoes src/configuracoes/src/configuracoes.c $X -lm || return 1
  nice $CC $FA -o arm/lancador src/lancador/src/lancador.c $X -lm || return 1
  nice $CC $FA -o arm/brisa-classica src/brisa-interfaces/src/brisa-classica.c $X -lm || return 1
  nice $CC $FA -o arm/brisa-sobmedida src/brisa-sobmedida/src/brisa-sobmedida.c $($PC --cflags --libs xcb) -lm || return 1
  nice $CC $FA -o arm/sobmedida-teste src/brisa-sobmedida/src/sobmedida-teste.c $TT -lm || return 1
  nice $CC $FA -o arm/config-teste src/configuracoes/src/config-teste.c $TT -lm || return 1
  nice $CC $FA -o arm/casca-toque-teste src/lancador/src/casca-toque-teste.c $TT -lm || return 1
  tar -C arm -cf arm.tar configuracoes lancador brisa-classica brisa-sobmedida sobmedida-teste config-teste casca-toque-teste && echo "arm.tar ok"
}
# vivo: config-teste (completo em paisagem e retrato; só C17–C21 com fonte 80 e 140) e casca-toque-teste (lançador e
# Clássica) num Xvfb + matchbox, toque pelo XTest; relatórios em logs/ti3-pc/ (NAS)
vivo_dentro() {
  local B=$R/bin L="$NASP/logs/ti3-pc"; mkdir -p "$L"; rm -f "$L"/*.txt
  local I=$R/idiomas; mkdir -p $I/pt $I/en; cp "$PK/comum/curtos/pt.txt" $I/pt/curtos.txt; cp "$PK/comum/curtos/en.txt" $I/en/curtos.txt
  for o in paisagem:800x480:311 retrato:480x800:312; do
    local nome=${o%%:*} g=$(echo $o | cut -d: -f2) n=${o##*:}
    Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!; sleep 1
    DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!; sleep 1
    for f in ${CF_FONTES:-100 80 140}; do
      printf "interface=completa\nfonte=$f\n" > /tmp/estacao.conf; [ $nome = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
      local so=""; [ $f != 100 ] && so="CONF_TESTE_SO_32=1"; [ -n "${SO33:-}" ] && { so="CONF_TESTE_SO_33=1"; [ $f = 100 ] && so="CONF_TESTE_SO=C17,C23"; }
      ( cd /tmp; env $so DISPLAY=:$n TOQUE=xtest ESTACAO_IDIOMAS=$I CONF_BIN=$B/configuracoes timeout 1500 $B/config-teste > /tmp/ct.out 2>&1 )
      cp /tmp/config-teste.txt "$L/config-$nome-f$f.txt" 2>/dev/null; cp /tmp/ct.out "$L/config-$nome-f$f.out" 2>/dev/null; mkdir -p "$L/config-$nome-f$f"; cp /tmp/config-teste/*.png "$L/config-$nome-f$f/" 2>/dev/null
    done
    printf "interface=completa\n" > /tmp/estacao.conf; [ $nome = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
    [ -n "${SOCFG:-}" ] || for c in lancador classica; do bb=$B/lancador; [ $c = classica ] && bb=$B/brisa-classica
      ( cd /tmp; DISPLAY=:$n TOQUE=xtest CASCA=$c CASCA_BIN=$bb timeout 600 $B/casca-toque-teste > /tmp/cs.out 2>&1 )
      cp /tmp/casca-toque-teste.txt "$L/casca-$c-$nome.txt" 2>/dev/null; mkdir -p "$L/casca-$c-$nome"; cp /tmp/casca-toque-teste/*.png "$L/casca-$c-$nome/" 2>/dev/null
    done
    kill $wm $xv 2>/dev/null; wait $wm $xv 2>/dev/null
  done
  grep -H -E "FALHOU|RESUMO" "$L"/*.txt
}
case ${1:-compila} in
  vivo) ns "bash '$0' vivo-dentro" ;; vivo-dentro) vivo_dentro ;;
  vivo33) ns "SO33=1 bash '$0' vivo-dentro" ;;
  vivo33c) ns "SO33=1 SOCFG=1 bash '$0' vivo-dentro" ;;   # só as Configurações (sem as cascas)   # só C18 + C23–C26 (as 3 fontes, 2 orientações) e as cascas
  compila) compila ;;
  previas) mkdir -p $R/temas; cp "$PK/brisa-temas/src/"*.tema $R/temas/ 2>/dev/null || find "$PK/brisa-temas" -name "*.tema" -exec cp {} $R/temas/ \;
           ns "FAKETIME_DONT_FAKE_MONOTONIC=1 faketime '2026-12-25 10:00:00' bash '$0' previas-dentro" ;;
  previas-dentro) previas_dentro ;;
  arm) arm ;;
  tudo) compila && "$0" previas && arm ;;
esac
