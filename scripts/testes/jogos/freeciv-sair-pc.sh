#!/bin/bash
# freeciv-sair-pc.sh PREFIXO [DISPLAY] (23/12/2026, roda no SERVIDOR-CASA): teste automático das saídas do cliente Freeciv
# (SI6: "Sair do menu travou"; SIGTERM com o dedo segurando um diálogo). Xvfb 800x480 + matchbox + --fullscreen, como
# no tablet. PREFIXO = instalação do meson (bin/, lib/). Casos (cada um abre o jogo do zero):
#   menu_inicial  Sair do menu inicial (sem partida)
#   sair_jogo     partida → Opções (Esc) → Sair
#   sigterm       partida → SIGTERM
#   segurando     partida → F6 (Pesquisa) → botão segurado no diálogo → SIGTERM (antes: 4/4 sem fechar)
#   janela_x      partida → WM_DELETE_WINDOW (o ✕ do alternador manda isso primeiro; depois SIGTERM)
# Cada caso: saiu (sem SIGKILL) em ≤ 12 s e o freeciv-server local também saiu. Saída: PASSOU/FALHOU e RESULTADO n/m.
# FC_CASOS="sigterm segurando" roda só alguns. Precisa: Xvfb, matchbox-window-manager, xdotool, imagemagick, gcc/libx11.
P=$1; D=${2:-:172}
[ -x "$P/bin/freeciv-sdl2" ] || { echo "uso: $0 PREFIXO [DISPLAY]"; exit 2; }
[ -e /tmp/.X${D#:}-lock ] && { echo "display $D em uso"; exit 2; }
R=$(mktemp -d /tmp/freeciv-sair.XXXX); OK=0; F=0
FJ=$R/fecha-janela; gcc -O2 -o $FJ "$(dirname "$0")/fecha-janela.c" -lX11 || exit 2   # o ✕ do alternador (_NET_CLOSE_WINDOW)
passo() { if [ "$2" = ok ]; then OK=$((OK + 1)); echo "  PASSOU $1 $3"; else F=$((F + 1)); echo "  FALHOU $1 $3"; fi; }
foto() { import -display $D -window root $R/$1.png 2>/dev/null; }
lum() { convert $R/$1.png -colorspace gray -format "%[fx:int(mean*255)]" info:; }
vivo() { kill -0 $FP 2>/dev/null; }
servidor() { pgrep -u $(id -u) -P $FP -x freeciv-server 2>/dev/null; }
Xvfb $D -screen 0 800x480x24 -nolisten tcp > $R/xvfb.log 2>&1 & XP=$!
sleep 1
export LD_LIBRARY_PATH=$(dirname "$(find $P -name libfreeciv.so | head -1)") DISPLAY=$D SDL_AUDIODRIVER=dummy \
  LANGUAGE=pt_BR PATH=$P/bin:$PATH SDL_VIDEO_X11_WMCLASS=freeciv
matchbox-window-manager -use_titlebar no > $R/wm.log 2>&1 & WP=$!
trap 'kill -9 $FP 2>/dev/null; kill $WP $XP 2>/dev/null' EXIT
abre() { # abre CASO: cliente novo com HOME próprio; espera o menu
  export HOME=$R/home-$1; mkdir -p $HOME
  freeciv-sdl2 -- --fullscreen > $R/saida-$1.log 2>&1 & FP=$!
  local i; for i in $(seq 1 20); do sleep 1; foto m; l=$(lum m); [ "$l" -lt 120 ] && [ "$l" -gt 20 ] && return 0; done; return 1; }
partida() { # menu → Iniciar Novo Jogo → sala → Iniciar → mapa; guarda o pid do servidor
  local i ok=; xdotool mousemove 655 306; sleep 0.3; xdotool click 1
  for i in $(seq 1 40); do sleep 2; foto sala; [ "$(lum sala)" -ge 160 ] && { ok=1; break; }; done
  [ -n "$ok" ] || return 1
  xdotool mousemove 755 456; sleep 0.3; xdotool click 1; ok=
  for i in $(seq 1 30); do sleep 2; foto mapa; [ "$(lum mapa)" -lt 90 ] && { ok=1; break; }; done
  [ -n "$ok" ] || return 1
  sleep 3; SP=$(servidor); [ -n "$SP" ]; }
espera_sair() { # espera_sair CASO COMO: até 12 s; depois SIGKILL (falha)
  local i=0 t; while vivo && [ $i -lt 24 ]; do sleep 0.5; i=$((i + 1)); done; xdotool mouseup 1 2>/dev/null
  t=$((i / 2))
  if vivo; then
    sudo -n timeout 20 gdb -q -p $FP -batch -ex "thread 1" -ex "bt 20" > $R/bt-$1.txt 2>&1
    kill -9 $FP; passo $1 falha "$2: não saiu em 12 s, SIGKILL (pilha em $R/bt-$1.txt)"
  else
    wait $FP 2>/dev/null; passo $1 ok "$2: saiu em ~${t} s"
  fi
  if [ -n "$SP" ]; then
    i=0; while kill -0 $SP 2>/dev/null && [ $i -lt 10 ]; do sleep 1; i=$((i + 1)); done
    kill -0 $SP 2>/dev/null && { kill $SP; passo $1_servidor falha "freeciv-server $SP ficou rodando"; } || passo $1_servidor ok ""
  fi
  SP=; }
CASOS=${FC_CASOS:-"menu_inicial sair_jogo sigterm segurando janela_x"}
for c in $CASOS; do
  SP=
  abre $c || { passo $c falha "sem o menu inicial"; kill -9 $FP; continue; }
  case $c in
    menu_inicial)
      sleep 2; xdotool mousemove 697 444; sleep 0.3; xdotool click 1; espera_sair $c "Sair do menu inicial" ;;
    sair_jogo)
      partida || { passo $c falha "sem a partida"; kill -9 $FP; continue; }
      xdotool key Escape; sleep 2; foto opcoes; xdotool mousemove 399 353; sleep 0.3; xdotool click 1
      espera_sair $c "Opções → Sair" ;;
    sigterm)
      partida || { passo $c falha "sem a partida"; kill -9 $FP; continue; }
      kill $FP; espera_sair $c "SIGTERM" ;;
    segurando)
      partida || { passo $c falha "sem a partida"; kill -9 $FP; continue; }
      xdotool key F6; sleep 2; foto dialogo; xdotool mousemove 400 300; sleep 0.3; xdotool mousedown 1; sleep 1
      kill $FP; espera_sair $c "SIGTERM com o botão segurado no diálogo" ;;
    janela_x)
      partida || { passo $c falha "sem a partida"; kill -9 $FP; continue; }
      w=$(xdotool search --onlyvisible --class '^freeciv$' | tail -1); $FJ "$w"; sleep 1
      vivo && kill $FP   # como o ✕ do alternador: WM_DELETE, 1 s, SIGTERM
      espera_sair $c "_NET_CLOSE_WINDOW → WM_DELETE (+ SIGTERM em 1 s, como o alternador)" ;;
  esac
done
pkill -u $(id -u) -x freeciv-server 2>/dev/null
echo "fotos e saída: $R"
echo "RESULTADO freeciv-sair-pc: $OK/$((OK + F))"
