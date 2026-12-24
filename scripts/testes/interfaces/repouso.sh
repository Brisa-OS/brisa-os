#!/bin/sh
# repouso.sh (22/12/2026, docs/34-interfaces.md): custo da interface em repouso, no tablet, só leitura.
# Uso: repouso.sh SEGUNDOS "nome1 nome2 ..."  (nomes de /proc/PID/comm a detalhar)
# Saída: CPU ocupada (%), forks, interrupções, e por processo: tiques de CPU no intervalo, RSS e PSS (KiB).
S=${1:-60}; NOMES=${2:-"X matchbox-window lancador brisa-texto teclas monitor vigia-wifi standby-tela"}
pids() { for p in /proc/[0-9]*; do read c < $p/comm 2>/dev/null || continue
  for n in $NOMES; do [ "$c" = "$n" ] && echo "${p#/proc/}:$c"; done; done; }
tiq() { set -- $(sed 's/^.*) //' /proc/$1/stat 2>/dev/null); echo $(( ${12:-0} + ${13:-0} )); }
kw() { for p in /proc/[0-9]*; do read c < $p/comm 2>/dev/null; case "$c" in kworker*pp*|kworker*gp*|kworker*mt76*|sugov*|irq/*|ksoftirqd*) echo "${p#/proc/}|$c|$(tiq ${p#/proc/})";; esac; done; }
L=$(pids)
read _ u n s i w q sq _ < /proc/stat; T0=$((u+n+s+i+w+q+sq)); I0=$i
F0=$(awk '/^processes/{print $2}' /proc/stat); IR0=$(awk '/^intr/{print $2}' /proc/stat)
for e in $L; do eval "A_${e%%:*}=$(tiq ${e%%:*})"; done
K0=$(kw)
sleep "$S"
read _ u n s i w q sq _ < /proc/stat; T1=$((u+n+s+i+w+q+sq))
F1=$(awk '/^processes/{print $2}' /proc/stat); IR1=$(awk '/^intr/{print $2}' /proc/stat)
D=$((T1-T0)); OC=$((D-(i-I0)))
echo "intervalo=${S}s tiques=$D ocupado=$OC ($((OC*1000/D)) por mil) forks=$((F1-F0)) irq=$((IR1-IR0)) ($(( (IR1-IR0)/S ))/s)"
echo "freq_atual=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)"
for e in $L; do p=${e%%:*}; c=${e#*:}; eval "a=\$A_$p"; b=$(tiq $p)
  r=$(awk '/^VmRSS/{print $2}' /proc/$p/status 2>/dev/null); ps_=$(awk '/^Pss:/{print $2}' /proc/$p/smaps_rollup 2>/dev/null)
  an=$(awk '/^Pss_Anon/{print $2}' /proc/$p/smaps_rollup 2>/dev/null)
  echo "proc $c pid=$p tiques=$((b-a)) rss_kb=$r pss_kb=$ps_ pss_anon_kb=$an"; done
kw > /tmp/kw1.$$; echo "$K0" > /tmp/kw0.$$
awk -F'|' 'NR==FNR{a[$1]=$3; next} ($1 in a) && $3-a[$1]>0 {print "kern " $2 " tiques=" $3-a[$1]}' /tmp/kw0.$$ /tmp/kw1.$$; rm -f /tmp/kw0.$$ /tmp/kw1.$$
free -k | awk 'NR==2{print "mem_usada_kb="$3" disponivel_kb="$7}'
awk '/CmaFree|CmaTotal/' /proc/meminfo | tr -s ' ' | tr '\n' ' '; echo
