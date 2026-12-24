#!/bin/sh
# starcraft-diag-mem.sh (21/12/2026, tablet, sob flock /tmp/tablet-teste.lock): carrega uma partida avulsa e mede para
# onde vai a memória do Stratagus (smaps por tipo de mapeamento), faltas de página maiores/s (swap = "trava"),
# CPU user/sys. Saída em /tmp/sc-diag/. Som mudo (devolve). Fecha o jogo no fim.
export DISPLAY=:0
AQUI=$(dirname "$0"); export PATH="$AQUI:$PATH"; [ -n "$SC_BIN" ] && export PATH="$SC_BIN:$PATH"
R=/tmp/sc-diag; rm -rf $R; mkdir -p $R; exec > $R/log.txt 2>&1
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%
trap 'amixer -q set "Power Amplifier" ${V:-25%}' EXIT INT TERM
pid() { pidof stratagus | cut -d' ' -f1; }
ativa() { wa=$(xdotool getactivewindow 2>/dev/null); case " $(xdotool search --onlyvisible --class '^stratagus$' 2>/dev/null | tr '\n' ' ')" in *" $wa "*) return 0 ;; esac; return 1; }
manter() { kill -USR1 $(cat /tmp/standby-tela.pid 2>/dev/null) 2>/dev/null; }
amostra() { p=$(pid); [ -z "$p" ] && { echo "$1 (sem processo)"; return; }
  set -- "$1" $(cut -d' ' -f12,14,15 /proc/$p/stat); m=$2; u=$3; s=$4; sleep 10
  set -- "$1" $(cut -d' ' -f12,14,15 /proc/$p/stat) $m $u $s
  echo "$1 majflt/s=$(( ($2 - $5) / 10 )) user=$(( ($3 - $6) / 10 ))% sys=$(( ($4 - $7) / 10 ))% RSS=$(( $(grep VmRSS /proc/$p/status | tr -s ' ' | cut -d' ' -f2) / 1024 ))MB swap_proc=$(( $(grep VmSwap /proc/$p/status | tr -s ' ' | cut -d' ' -f2) / 1024 ))MB livre=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo)MB pswpin=$(awk '/pswpin/{print $2}' /proc/vmstat)"; }
cd /; setsid jogo-starcraft > $R/saida.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; until ativa || [ $i -ge 60 ]; do sleep 1; i=$((i + 1)); done; sleep 20; manter
amostra menu
printf 't 355 155\n' | toque-virtual > /dev/null 2>&1; sleep 8; printf 't 400 328\n' | toque-virtual > /dev/null 2>&1; sleep 8
ativa && xdotool key s; echo "start $(cut -d. -f1 /proc/uptime)"
k=0; while [ $k -lt 30 ]; do manter; amostra "carga$k"; k=$((k + 1)); [ -z "$(pid)" ] && break; done
p=$(pid); echo "== smaps (kB) por mapeamento, top 15 por Rss / Swap"
[ -n "$p" ] && awk '/^[0-9a-f]+-[0-9a-f]+ /{n=$6; if(n=="")n="[anon]"} /^Rss:/{r[n]+=$2} /^Swap:/{s[n]+=$2} END{for(k in r) printf "%8d %8d %s\n", r[k], s[k], k}' /proc/$p/smaps | sort -rn | head -15
for k in 1 2 3 4 5 6; do manter; amostra "jogo$k"; done
tela-foto -o $R/jogo.png
# fecha
for w in $(xdotool search --onlyvisible --class '^stratagus$' 2>/dev/null); do xdotool windowquit "$w"; done
i=0; while [ -n "$(pid)" ] && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done
[ -n "$(pid)" ] && { kill $(pid); sleep 10; }; [ -n "$(pid)" ] && kill -9 $(pid)
echo "FIM"
