#!/bin/bash
# cfg32-pc.sh [compila|previas|vivo|arm|tudo] — Configurações 3.2 (docs/36 §23, 25/12/2026) no servidor SERVIDOR-CASA.
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/cfg32/cfg32-pc.sh' compila"
# compila: gcc x86 (avisos = erro de revisão) de configuracoes, lancador, brisa-classica, brisa-sobmedida e testes
# previas: antes (cópia /srv/build/brisa-cfg32/antes, tirada antes da 3.2) × depois, Aparência e Tela inicial,
#          paisagem/retrato, fonte 80/100/140, claro/escuro → previas/aparencia-v2 e previas/tela-inicial-v2 (NAS)
# arm:     binários ARM (toolchain do Buildroot) em /srv/build/brisa-cfg32/arm.tar, para o cfg32-tablet.sh
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-cfg32; mkdir -p $R/bin $R/src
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
  ls -la bin | tail -n +2 | awk '{print $NF}' | tr '\n' ' '; echo
}
ns() { sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
  mount --bind /srv/build/brisa-interfaces/icones /usr/share/estacao/icones; mount --bind /srv/build/brisa-interfaces/apps /usr/share/applications; \
  cp /srv/build/brisa-interfaces/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; export HOME=/tmp/home; $1"; }
previas_dentro() {
  local IA="$NASP/previas/aparencia-v2" IT="$NASP/previas/tela-inicial-v2"; mkdir -p "$IA" "$IT"
  cd /tmp
  for o in paisagem:800:418 retrato:480:738; do local nm=${o%%:*} W=$(echo $o | cut -d: -f2) H=${o##*:}
    for f in 80 100 140; do for t in claro escuro; do
      [ $t = escuro ] && [ $f != 100 ] && continue
      printf "interface=completa\ntema=$t\nfonte=$f\n" > /tmp/estacao.conf; [ $nm = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
      export EST_INTERFACE=completa
      for v in antes depois; do B=$R/bin/configuracoes; [ $v = antes ] && B=$R/bin/configuracoes-antes; [ -x $B ] || continue
        for rol in 0 400 800 1200; do
          [ $f != 100 ] && [ $rol -gt 400 ] && continue
          CONF_PNG="$IA/$v-$nm-f$f-$t-r$rol.png" CONF_SEC=aparencia CONF_ROL=$rol CONF_W=$W CONF_H=$H $B 2>/dev/null
          CONF_PNG="$IT/$v-$nm-f$f-$t-r$rol.png" CONF_SEC=inicio CONF_ROL=$rol CONF_W=$W CONF_H=$H $B 2>/dev/null
        done
      done
    done; done
    # extras do depois: Clássica, Sob Medida, Retrô, Editar cortina, Personalizar, Anos 90 instalado, replicar
    for itf in classica sobmedida retro; do printf "interface=$itf\n" > /tmp/estacao.conf; [ $nm = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
      EST_INTERFACE=$itf CONF_PNG="$IT/depois-$nm-$itf.png" CONF_SEC=inicio CONF_W=$W CONF_H=$H $R/bin/configuracoes 2>/dev/null
      EST_INTERFACE=$itf CONF_PNG="$IA/depois-$nm-$itf.png" CONF_SEC=aparencia CONF_W=$W CONF_H=$H $R/bin/configuracoes 2>/dev/null; done
    printf "interface=completa\n" > /tmp/estacao.conf; [ $nm = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf; export EST_INTERFACE=completa
    CONF_PNG="$IT/depois-$nm-editar-cortina.png" CONF_SEC="inicio#editar_cortina" CONF_W=$W CONF_H=$H $R/bin/configuracoes 2>/dev/null
    CONF_PNG="$IT/depois-$nm-replicar.png" CONF_SEC=inicio CONF_REPLICAR=1 CONF_W=$W CONF_H=$H $R/bin/configuracoes 2>/dev/null
    EST_TEMAS_DIR=$R/src/../temas CONF_PNG="$IA/depois-$nm-com-anos90.png" CONF_SEC="aparencia#estilo" CONF_W=$W CONF_H=$H $R/bin/configuracoes 2>/dev/null
  done
  ls "$IA" | wc -l; ls "$IT" | wc -l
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
# Clássica) num Xvfb + matchbox, toque pelo XTest; relatórios em logs/cfg32-pc/ (NAS)
vivo_dentro() {
  local B=$R/bin L="$NASP/logs/cfg32-pc"; mkdir -p "$L"; rm -f "$L"/*.txt
  local I=$R/idiomas; mkdir -p $I/pt $I/en; cp "$PK/comum/curtos/pt.txt" $I/pt/curtos.txt; cp "$PK/comum/curtos/en.txt" $I/en/curtos.txt
  for o in paisagem:800x480:311 retrato:480x800:312; do
    local nome=${o%%:*} g=$(echo $o | cut -d: -f2) n=${o##*:}
    Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!; sleep 1
    DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!; sleep 1
    for f in ${CF_FONTES:-100 80 140}; do
      printf "interface=completa\nfonte=$f\n" > /tmp/estacao.conf; [ $nome = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
      local so=""; [ $f != 100 ] && so="CONF_TESTE_SO_32=1"
      ( cd /tmp; env $so DISPLAY=:$n TOQUE=xtest ESTACAO_IDIOMAS=$I CONF_BIN=$B/configuracoes timeout 1500 $B/config-teste > /tmp/ct.out 2>&1 )
      cp /tmp/config-teste.txt "$L/config-$nome-f$f.txt" 2>/dev/null; mkdir -p "$L/config-$nome-f$f"; cp /tmp/config-teste/*.png "$L/config-$nome-f$f/" 2>/dev/null
    done
    printf "interface=completa\n" > /tmp/estacao.conf; [ $nome = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
    for c in lancador classica; do bb=$B/lancador; [ $c = classica ] && bb=$B/brisa-classica
      ( cd /tmp; DISPLAY=:$n TOQUE=xtest CASCA=$c CASCA_BIN=$bb timeout 600 $B/casca-toque-teste > /tmp/cs.out 2>&1 )
      cp /tmp/casca-toque-teste.txt "$L/casca-$c-$nome.txt" 2>/dev/null; mkdir -p "$L/casca-$c-$nome"; cp /tmp/casca-toque-teste/*.png "$L/casca-$c-$nome/" 2>/dev/null
    done
    kill $wm $xv 2>/dev/null; wait $wm $xv 2>/dev/null
  done
  grep -H -E "FALHOU|RESUMO" "$L"/*.txt
}
case ${1:-compila} in
  vivo) ns "bash '$0' vivo-dentro" ;; vivo-dentro) vivo_dentro ;;
  compila) compila ;;
  previas) mkdir -p $R/temas; cp "$PK/brisa-temas/src/"*.tema $R/temas/ 2>/dev/null || find "$PK/brisa-temas" -name "*.tema" -exec cp {} $R/temas/ \;
           ns "FAKETIME_DONT_FAKE_MONOTONIC=1 faketime '2026-12-25 10:00:00' bash '$0' previas-dentro" ;;
  previas-dentro) previas_dentro ;;
  arm) arm ;;
  tudo) compila && "$0" previas && arm ;;
esac
