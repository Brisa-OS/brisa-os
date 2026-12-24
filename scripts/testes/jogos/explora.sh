#!/bin/sh
# explora.sh (21/12): mapear as telas de um jogo para escrever o <jogo>-dentro.sh. Roda no tablet, sob
# flock /tmp/tablet-teste.lock, com o tablet livre. Uso: explora.sh NOME CLASSE PROCESSO 'comando' < roteiro
# Roteiro, uma ação por linha: "foto NOME" | "toque <cmd>[;<cmd>...]" (vários comandos do toque-virtual na mesma execução) | "espera S" | "tecla K" | "estado" | "mede S" (RSS/memória a cada 2 s)
# Saída: /tmp/explora/NOME/*.png e log.txt. Fecha o jogo com calma (WM_DELETE → Return → SIGTERM → KILL). Som mudo.
export DISPLAY=:0 PATH="/tmp/jogos-teste-bin:$PATH"
N=$1; C=$2; P=$3; X=$4; D=/tmp/explora/$N; rm -rf $D; mkdir -p $D; L=$D/log.txt
case "$(xdotool getactivewindow getwindowname 2>/dev/null)" in ""|Lancador|Barra) ;; *) echo "ABORTADO tablet em uso"; exit 1 ;; esac
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%
trap 'amixer -q set "Power Amplifier" ${V:-25%}' EXIT INT TERM
g0=$(dmesg | grep -cE "lima.*(page fault|job timeout)"); c0=$(ls /mnt/sd/logs/cores | grep -c '^core')
t0=$(cut -d. -f1 /proc/uptime); seg() { echo $(( $(cut -d. -f1 /proc/uptime) - t0 )); }
ativa() { wa=$(xdotool getactivewindow 2>/dev/null); case " $(xdotool search --onlyvisible --class "^$C\$" 2>/dev/null | tr '\n' ' ')" in *" $wa "*) return 0 ;; esac; return 1; }
estado() { p=$(pidof $P | cut -d' ' -f1); if [ -n "$p" ]; then r=$(grep VmRSS /proc/$p/status | tr -s ' ' | cut -d' ' -f2); c1=$(cut -d' ' -f14,15 /proc/$p/stat); sleep 2; c2=$(cut -d' ' -f14,15 /proc/$p/stat); cpu=$(( ( ${c2% *} + ${c2#* } - ${c1% *} - ${c1#* } ) / 2 )); echo "$(seg)s estado: pid=$p RSS=$((r/1024))MB CPU=${cpu}% livre=$(free -m | awk '/Mem/{print $7}')MB ativa=$(ativa && echo sim || echo NAO)" >> $L; else echo "$(seg)s estado: $P NÃO está rodando" >> $L; fi; }
cd /; setsid sh -c "$X" > $D/saida.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; until ativa || [ $i -ge 90 ]; do sleep 1; i=$((i + 1)); done; echo "$(seg)s janela ativa=$(ativa && echo sim || echo NAO)" >> $L
while read -r a b; do
  kill -USR1 $(cat /tmp/standby-tela.pid) 2>/dev/null
  case "$a" in
    foto) echo "$(seg)s foto $b: $(tela-foto -o $D/$b.png)" >> $L ;;
    toque) ativa && { echo "$b" | tr ";" "\n" | toque-virtual > /dev/null 2>&1; echo "$(seg)s toque $b" >> $L; } || echo "$(seg)s toque $b NÃO enviado (janela)" >> $L ;;
    tecla) ativa && xdotool key $b; echo "$(seg)s tecla $b" >> $L ;;
    espera) j=0; while [ $j -lt $b ]; do sleep 5; j=$((j+5)); kill -USR1 $(cat /tmp/standby-tela.pid) 2>/dev/null; [ -z "$(pidof $P)" ] && { echo "$(seg)s $P SAIU durante a espera" >> $L; break; }; done ;;
    estado) estado ;;
    mede) j=0; mx=0; while [ $j -lt $b ]; do p=$(pidof $P | cut -d' ' -f1); [ -z "$p" ] && { echo "$(seg)s $P SAIU (mede)" >> $L; break; }
            r=$(grep VmRSS /proc/$p/status | tr -s ' ' | cut -d' ' -f2); [ "${r:-0}" -gt $mx ] && mx=$r
            echo "$(seg)s mede RSS=$((r/1024))MB livre=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo)MB swap_usado=$(awk '/SwapTotal/{t=$2}/SwapFree/{print int((t-$2)/1024)}' /proc/meminfo)MB st=$(cut -d' ' -f3 /proc/$p/stat)" >> $L
            sleep 2; j=$((j+2)); kill -USR1 $(cat /tmp/standby-tela.pid) 2>/dev/null; done; echo "$(seg)s mede pico RSS=$((mx/1024))MB" >> $L ;;
  esac
done
estado
for w in $(xdotool search --onlyvisible --class "^$C\$" 2>/dev/null); do xdotool windowquit "$w" 2>/dev/null; done
i=0; while pidof $P >/dev/null && [ $i -lt 6 ]; do sleep 1; i=$((i+1)); done
pidof $P >/dev/null && { xdotool key Return; sleep 4; }
pidof $P >/dev/null && { kill $(pidof $P); i=0; while pidof $P >/dev/null && [ $i -lt 15 ]; do sleep 1; i=$((i+1)); done; }
pidof $P >/dev/null && { kill -9 $(pidof $P); echo "!! SIGKILL" >> $L; }
pidof freeciv-server >/dev/null && kill $(pidof freeciv-server)
sleep 3
echo "fim: cores novos=$(( $(ls /mnt/sd/logs/cores | grep -c '^core') - c0 )) gpu $g0 -> $(dmesg | grep -cE "lima.*(page fault|job timeout)") oom=$(dmesg | grep -ci 'killed process')" >> $L
cat $L
