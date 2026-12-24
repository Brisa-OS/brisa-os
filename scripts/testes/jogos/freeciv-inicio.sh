#!/bin/sh
# freeciv-inicio.sh (23/12/2026, roda no tablet sob flock /tmp/tablet-teste.lock): só a abertura do Freeciv.
# Abre o jogo (FC_BIN=<pasta> usa um freeciv-sdl2 de teste), fotografa o menu aos 12 s e aos 25 s depois da janela
# ativa, mede a CPU (total e por fio) do cliente parado no menu (10 s) e fecha com SIGTERM. Saída: /tmp/freeciv-inicio/ (fotos, saida.log). FC_ARGS="-P none" passa opções ao jogo.
export DISPLAY=:0
AQUI=$(cd "$(dirname "$0")" && pwd); export PATH="$AQUI:$PATH"
R=/tmp/freeciv-inicio; rm -rf $R; mkdir -p $R
num() { v=${1#*$2=}; echo "${v%% *}"; }
ativa() { wa=$(xdotool getactivewindow 2>/dev/null); case " $(xdotool search --onlyvisible --class '^freeciv$' 2>/dev/null | tr '\n' ' ')" in *" $wa "*) return 0 ;; esac; return 1; }
vivo() { [ -n "$(pidof freeciv-sdl2)" ]; }
tiques() { p=$(pidof freeciv-sdl2 | cut -d' ' -f1); [ -z "$p" ] && { echo 0; return; }; a=$(cut -d' ' -f14,15 /proc/$p/stat); echo $(( ${a% *} + ${a#* } )); }
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%
trap 'amixer -q set "Power Amplifier" ${V:-25%}' EXIT INT TERM
RC=/root/.freeciv/freeciv-client-rc-3.2; [ -f $RC ] && cp -p $RC $R/rc.bkp
# FC_SEM_MUSICA=1: mede com a música do menu/jogo desligada nas opções (o rc do jogador volta no fim)
[ -n "$FC_SEM_MUSICA" ] && [ -f $RC ] && sed -i 's/^sound_enable_menu_music=TRUE/sound_enable_menu_music=FALSE/; s/^sound_enable_game_music=TRUE/sound_enable_game_music=FALSE/' $RC
MK=/root/.freeciv/.brisa-som-leve; [ -f $MK ] && MK0=1   # marca do jogo-freeciv novo: volta ao estado de antes
trap 'amixer -q set "Power Amplifier" ${V:-25%}; [ -f $R/rc.bkp ] && cp -p $R/rc.bkp $RC; [ -z "$MK0" ] && rm -f $MK' EXIT INT TERM
cd /
[ -n "$FC_BIN" ] && export PATH="$FC_BIN:$PATH"
setsid jogo-freeciv $FC_ARGS > $R/saida.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; until ativa || [ $i -ge 60 ]; do sleep 1; i=$((i + 1)); done
echo "janela ativa em ${i} s"
sleep 12; f=$(tela-foto -o $R/menu12.png); echo "menu 12 s: $f"
l=$(num "$f" lum); [ "$l" -lt 120 ] 2>/dev/null && echo "  PASSOU menu12" || echo "  FALHOU menu12 (lum=$l)"
sleep 13; f=$(tela-foto -o $R/menu25.png); echo "menu 25 s: $f"
p=$(pidof freeciv-sdl2 | cut -d' ' -f1)
cat /proc/asound/card0/pcm0p/sub0/hw_params > $R/hw_params 2>&1; echo "  áudio: $(tr '\n' ' ' < $R/hw_params)"
for t in /proc/$p/task/*; do echo "${t##*/} $(cut -d' ' -f14,15 $t/stat) $(cat $t/comm)"; done > $R/thr-a.txt
a=$(tiques); sleep 10; b=$(tiques); echo "  CPU no menu: $(( (b - a) / 10 ))% (10 s)"
for t in /proc/$p/task/*; do echo "${t##*/} $(cut -d' ' -f14,15 $t/stat) $(cat $t/comm)"; done > $R/thr-b.txt
while read id u s n; do while read id2 u2 s2 n2; do [ "$id" = "$id2" ] && echo "    fio $id ($n): $(( (u2 + s2 - u - s) / 10 ))%"; done < $R/thr-b.txt; done < $R/thr-a.txt
kill $(pidof freeciv-sdl2) 2>/dev/null; i=0; while vivo && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done
vivo && { kill -9 $(pidof freeciv-sdl2); echo "  FALHOU fecha (SIGKILL)"; } || echo "  PASSOU fecha (SIGTERM, ${i} s)"
pidof freeciv-server > /dev/null && kill $(pidof freeciv-server)
exit 0
