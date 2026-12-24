#!/bin/bash
# fila-tablet.sh (22/12, proposta 2 do Alan): mostra a fila da trava de testes do tablet (/tmp/tablet-teste.lock):
# quem está com a trava (dono), quem espera e há quanto tempo cada um está ali. Só lê (/proc), não mexe em nada.
# Uso: scripts/fila-tablet.sh [trava]      (padrão /tmp/tablet-teste.lock)
# Cuidados do BusyBox (docs/30): sem stat (inode pelo "ls -i"), flock sem -w; o pid do /proc/locks é quem pegou a trava:
# se ele já morreu, o dono é o processo que herdou o fd e não está na fila (linhas "->" do /proc/locks).
# "há quanto tempo" = idade do processo (início no /proc/<pid>/stat, campo 22, em 1/100 s); para quem espera, o flock
# nasce na hora de entrar na fila, então a idade é o tempo de espera; para o dono, o tempo com a trava é a idade do
# filho que o flock lançou ao pegá-la.
cd "$(dirname "$0")/.." || exit 1
timeout 40 scripts/ssh-tablet.sh "L='${1:-/tmp/tablet-teste.lock}'"'
[ -e "$L" ] || { echo "trava $L não existe (ninguém usou desde o boot)"; exit 0; }
ino=$(ls -i "$L" | awk "{print \$1}")
read up _ < /proc/uptime; up=${up%.*}
idade() {   # idade do processo $1 em "Xmin Ys"
  s=$(cat /proc/$1/stat 2>/dev/null) || { echo "?"; return; }
  set -- ${s##*) }; shift 19; i=$(( up - $1 / 100 ))
  echo "$((i / 60))min $((i % 60))s"
}
cmd() { tr "\0" " " < /proc/$1/cmdline 2>/dev/null | cut -c1-110; }
pai() { s=$(cat /proc/$1/stat 2>/dev/null) && { set -- ${s##*) }; echo $2; }; }
esperam=$(grep "FLOCK.*:$ino " /proc/locks | grep -- "->" | awk "{print \$6}")
dono=$(grep "FLOCK.*:$ino " /proc/locks | grep -v -- "->" | awk "{print \$5}" | head -1)
if [ -n "$dono" ] && [ ! -d /proc/$dono ]; then
  for d in /proc/[0-9]*; do p=${d#/proc/}; case " $(echo $esperam) " in *" $p "*) continue;; esac
    for f in $d/fd/*; do [ "$(readlink $f 2>/dev/null)" = "$L" ] && { dono=$p; break 2; }; done; done
fi
if [ -z "$dono" ]; then echo "LIVRE: ninguém com a trava"
else
  echo "DONO  pid $dono, vivo há $(idade $dono) (inclui a espera na fila): $(cmd $dono)"
  pp=$(pai $dono); [ -n "$pp" ] && [ "$pp" != 1 ] && echo "      pai $pp: $(cmd $pp)"
  # filhos com o fd herdado (quem está de fato trabalhando)
  for d in /proc/[0-9]*; do p=${d#/proc/}; [ "$p" = "$dono" ] && continue; [ "$(pai $p)" = "$dono" ] && echo "      filho $p, com a trava há ~$(idade $p): $(cmd $p)"; done
fi
n=0; for p in $esperam; do n=$((n + 1)); echo "FILA $n pid $p esperando há $(idade $p): $(cmd $p)"; done
[ $n = 0 ] && echo "fila vazia"
echo "(tablet: uptime $((up / 60)) min, carga $(cut -d" " -f1-3 /proc/loadavg))"'
