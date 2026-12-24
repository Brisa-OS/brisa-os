#!/bin/sh
# vcmi-humano.sh (21/12): oráculo novo do Heroes III. O --testmap do VCMI 1.7.5 põe o cliente como espectador e cai no
# 1º turno da IA (bug dele, docs/03 21/12); aqui o jogo começa pelo menu, com 1 humano + IAs, como o Alan joga:
# N (novo) → S (um jogador) → B (começar), com o lastMap apontando o mapa; depois E (fim de turno) e conta os turnos da IA.
# Guarda o autosave do 1º turno em Saves/brisa-teste/ (para o --testsave). Uso: vcmi-humano.sh <rotulo> [mapa]
export DISPLAY=:0
R=/tmp/vcmi-humano.txt; : > $R
case "$(xdotool getactivewindow getwindowname 2>/dev/null)" in ""|Lancador|Barra) ;; *) echo "$1 ABORTADO tablet em uso" | tee -a $R; exit 1 ;; esac
M=${2:-MAPS/good to go}
g0=$(dmesg | grep -cE "lima.*(page fault|job timeout)")
C=/root/.config/vcmi; D=$(jogo-heroes3 --procura); S=$D/.vcmi/vcmi/Saves
cp $C/settings.json /tmp/vcmi-settings.humano; trap 'cp /tmp/vcmi-settings.humano $C/settings.json' EXIT INT TERM
if grep -q '"lastMap"' $C/settings.json; then sed -i "s|\"lastMap\" : \"[^\"]*\"|\"lastMap\" : \"$M\"|" $C/settings.json
else sed -i "s|\"general\" : {|\"general\" : { \"lastMap\" : \"$M\",|" $C/settings.json; fi
L=$D/.vcmi/cache/vcmi/VCMI_Client_log.txt; rm -f $L
turnos() { grep -c 'Applied on gameState(): 16PlayerStartsTurn' $L 2>/dev/null; }
tecla() { w=$(xdotool search --class vcmiclient | tail -1); xdotool windowactivate --sync $w 2>/dev/null; xdotool key --window $w "$1"; xdotool key "$1"; echo "tecla $1 ($(cut -d. -f1 /proc/uptime))" >> $R; }
vivo() { [ -n "$(pidof vcmiclient)" ]; }
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%   # som mudo no teste (pedido 21/12)
trap 'cp /tmp/vcmi-settings.humano $C/settings.json; amixer -q set "Power Amplifier" ${V:-25%}' EXIT INT TERM
cd /; VCMI_LOG_TRACE=1 jogo-heroes3 > /tmp/vcmi-humano.out 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
t0=$(cut -d. -f1 /proc/uptime); seg() { echo $(( $(cut -d. -f1 /proc/uptime) - t0 )); }
mant() { kill -USR1 $(cat /tmp/standby-tela.pid) 2>/dev/null; }
# menu pronto: janela + carga dos mods terminada (o log para de crescer)
i=0; while [ $i -lt 90 ] && ! xdotool search --class vcmiclient >/dev/null 2>&1; do sleep 1; i=$((i+1)); done
a=0; while [ $(seg) -lt 120 ]; do sleep 4; mant; b=$(wc -c < $L 2>/dev/null); [ "$b" = "$a" ] && break; a=$b; done
echo "menu $(seg) s" >> $R
tecla n; sleep 3; tecla s
# o lobby lê ~160 mapas antes de aceitar o B (1ª rodada: B perdido); espera a cor do humano no log
i=0; while [ $i -lt 60 ] && ! grep -q "Player color 0 will be controlled" $L; do sleep 1; i=$((i+1)); done
sleep 4; tecla b; sleep 10; [ "$(turnos)" -ge 1 ] || grep -q "Starting game\|startGame\|StartInfo" $L || tecla b
r=prazo; t1=
while [ $(seg) -lt ${VCMI_PRAZO:-420} ]; do
  sleep 3; mant; vivo || { r=morreu; break; }
  n=$(turnos)
  [ -z "$t1" ] && [ "$n" -ge 1 ] && { t1=$(seg); sleep 8; k=0; }
  # fim do turno do humano: o mapa abre com a janela de apresentação (OK = Return); E pede confirmação (Return)
  [ -n "$t1" ] && [ "$n" -eq 1 ] && [ ${k:-9} -lt 5 ] && { tecla Return; sleep 2; tecla e; sleep 2; tecla Return; k=$((k+1)); sleep 10; }
  [ -n "$t1" ] && [ "$n" -ge 5 ] && { r=ok; break; }
done
n=$(turnos)
echo "$1 resultado=$r turnos=$n carga_jogo=${t1:-?} s total=$(seg) s" | tee -a $R
grep -E "Segmentation|Aborted|terminate" /tmp/vcmi-humano.out | head -2 | tee -a $R
A=$(ls -t $S/Autosave/*/*.vsgm1 2>/dev/null | head -1)
[ -n "$A" ] && { mkdir -p $S/brisa-teste; cp "$A" $S/brisa-teste/humano-turno1.vsgm1; echo "save: $A -> $S/brisa-teste/humano-turno1.vsgm1" | tee -a $R; }
# fecha: o VCMI responde ao WM_DELETE/SIGTERM com a janela "sair?" (não ignora): WM_DELETE → Return (OK) → espera;
# depois SIGTERM (+ Return) e só no fim KILL
w=$(xdotool search --class vcmiclient | tail -1); f0=$(seg)
[ -n "$w" ] && { xdotool windowquit $w 2>/dev/null; sleep 2; tecla Return; }
i=0; while vivo && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
vivo && echo "fecha: WM_DELETE+OK não fechou em 12 s" | tee -a $R
vivo && { kill $(pidof vcmiclient); sleep 2; tecla Return; i=0; while vivo && [ $i -lt 15 ]; do sleep 1; i=$((i+1)); done; }
vivo || echo "fecha: saiu sozinho (sem KILL)" | tee -a $R
vivo && { kill -9 $(pidof vcmiclient); echo "!! SIGKILL" | tee -a $R; }
echo "fecha em $(( $(seg) - f0 )) s" | tee -a $R
sleep 3; echo "gpu $g0 -> $(dmesg | grep -cE "lima.*(page fault|job timeout)")" | tee -a $R
