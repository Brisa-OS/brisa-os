#!/bin/sh
# vcmi-fecha.sh (21/12): o Heroes fecha pelo ✕ do alternador? Simula o fecha_garantido do alternador (WM_DELETE → 1 s →
# SIGTERM → até 5 s; depois disso o alternador faria XKillClient) no menu do jogo, e abre outro app GL (Brisa Impérios)
# logo depois para ver a GPU. Uso: vcmi-fecha.sh <rotulo> [pasta com um vcmiclient de teste]. Som mudo.
export DISPLAY=:0
R=/tmp/vcmi-fecha.txt
case "$(xdotool getactivewindow getwindowname 2>/dev/null)" in ""|Lancador|Barra) ;; *) echo "$1 ABORTADO tablet em uso" | tee -a $R; exit 1 ;; esac
[ -n "$2" ] && export PATH="$2:$PATH"
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%
trap 'amixer -q set "Power Amplifier" ${V:-25%}' EXIT INT TERM
g0=$(dmesg | grep -cE "lima.*(page fault|job timeout|mmu)")
vivo() { [ -n "$(pidof vcmiclient)" ]; }
D=$(jogo-heroes3 --procura); L=$D/.vcmi/cache/vcmi/VCMI_Client_log.txt
cd /; jogo-heroes3 > /tmp/vcmi-fecha.out 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; while [ $i -lt 90 ] && ! xdotool search --class vcmiclient >/dev/null 2>&1; do sleep 1; i=$((i+1)); done
a=0; i=0; while [ $i -lt 30 ]; do sleep 4; kill -USR1 $(cat /tmp/standby-tela.pid) 2>/dev/null; b=$(wc -c < $L 2>/dev/null); [ "$b" = "$a" ] && break; a=$b; i=$((i+1)); done
echo "$1 binário: $(readlink -f $(command -v vcmiclient)) menu pronto" | tee -a $R
p=$(pidof vcmiclient); w=$(xdotool search --class vcmiclient | tail -1)
t0=$(cut -d. -f1 /proc/uptime)
xdotool windowquit $w 2>/dev/null; sleep 1
vivo && kill -TERM $p
i=0; while vivo && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done   # 5 s do alternador (+5 de folga para medir)
t=$(( $(cut -d. -f1 /proc/uptime) - t0 ))
if vivo; then
  echo "$1 FALHOU: vivo depois de $t s (o alternador faria XKillClient aos ~6 s)" | tee -a $R
  w=$(xdotool search --class vcmiclient | tail -1); xdotool windowactivate --sync $w 2>/dev/null; xdotool key Return; sleep 5
  vivo && { kill -9 $(pidof vcmiclient); echo "!! SIGKILL" | tee -a $R; }
else
  echo "$1 PASSOU: saiu sozinho em $t s" | tee -a $R
fi
grep -E "Segmentation|Aborted|terminate" /tmp/vcmi-fecha.out | head -2 | tee -a $R
sleep 2
# outro app GL logo depois
(cd / && setsid brisa-imperios > /tmp/vcmi-fecha-gl.out 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &)
sleep 15; q=$(pidof brisa-imperios-jogo)
echo "$1 GL seguinte: $(xdotool getactivewindow getwindowname 2>/dev/null) pid=${q:-?}" | tee -a $R
for x in $q; do kill -TERM $x; done; i=0; while [ -n "$(pidof brisa-imperios-jogo)" ] && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
[ -n "$(pidof brisa-imperios-jogo)" ] && echo "!! Impérios não saiu com SIGTERM" | tee -a $R
sleep 2; g1=$(dmesg | grep -cE "lima.*(page fault|job timeout|mmu)")
echo "$1 gpu $g0 -> $g1 $([ $g1 = $g0 ] && echo PASSOU || echo FALHOU)" | tee -a $R
