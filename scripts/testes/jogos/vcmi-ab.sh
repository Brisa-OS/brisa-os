#!/bin/sh
# vcmi-ab.sh (21/12): A/B do travamento no 1º turno da IA (--testmap, só IAs). Uso: vcmi-ab.sh <rotulo> [nkai-original.json]
# Com o 2º argumento, põe o nkai-settings.json original no diretório de dados do usuário (sobrepõe o do pacote) e tira no fim.
export DISPLAY=:0
case "$(xdotool getactivewindow getwindowname 2>/dev/null)" in ""|Lancador|Barra) ;; *) echo "$1 ABORTADO tablet em uso"; exit 1 ;; esac
g0=$(dmesg | grep -cE "lima.*(page fault|job timeout)")
D=$(jogo-heroes3 --procura); U=$D/.vcmi/vcmi/config/ai/nkai
[ -n "$2" ] && { mkdir -p $U; cp "$2" $U/nkai-settings.json; }
L=$D/.vcmi/cache/vcmi/VCMI_Client_log.txt; rm -f $L
c0=$(ls /mnt/sd/logs/cores | grep -c '^core')
cd /; VCMI_LOG_TRACE=1 jogo-heroes3 --testmap "MAPS/good to go" > /tmp/vcmi-ab.out 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
t0=$(cut -d. -f1 /proc/uptime); r=prazo
while [ $(( $(cut -d. -f1 /proc/uptime) - t0 )) -lt 200 ]; do
  sleep 3; kill -USR1 $(cat /tmp/standby-tela.pid) 2>/dev/null
  [ -z "$(pidof vcmiclient)" ] && { r=morreu; break; }
  [ "$(grep -c 'Applied on gameState(): 16PlayerStartsTurn' $L 2>/dev/null)" -ge 5 ] && { r=ok; break; }
done
n=$(grep -c 'Applied on gameState(): 16PlayerStartsTurn' $L 2>/dev/null)
echo "$1 resultado=$r turnos=$n em $(( $(cut -d. -f1 /proc/uptime) - t0 )) s cores_novos=$(( $(ls /mnt/sd/logs/cores | grep -c '^core') - c0 ))"
grep -E "Segmentation|Aborted|terminate" /tmp/vcmi-ab.out | head -2
pidof vcmiclient > /dev/null && { kill $(pidof vcmiclient); i=0; while pidof vcmiclient > /dev/null && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done; }
pidof vcmiclient > /dev/null && { kill -9 $(pidof vcmiclient); echo "!! SIGKILL"; }
[ -n "$2" ] && rm -f $U/nkai-settings.json
sleep 3; echo "gpu $g0 -> $(dmesg | grep -cE "lima.*(page fault|job timeout)")"
