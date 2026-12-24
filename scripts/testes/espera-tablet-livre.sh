#!/bin/sh
# espera-tablet-livre.sh (21/12): espera o Lançador/Barra (ou nada) na frente por 60 s seguidos (o Alan não está usando).
# Uso: espera-tablet-livre.sh [prazo_s]  → 0 livre, 1 prazo esgotado.
cd "$(dirname "$0")/../.."
P=${1:-3600}; t=0; ok=0
while [ $t -lt $P ]; do
  w=$(timeout 20 scripts/ssh-tablet.sh 'DISPLAY=:0 xdotool getactivewindow getwindowname 2>/dev/null; echo .' 2>/dev/null | head -1)
  case "$w" in .|Lancador|Barra) ok=$((ok + 30)) ;; *) ok=0; echo "$(date +%H:%M) em uso: $w" ;; esac
  [ $ok -ge 60 ] && { echo "$(date +%H:%M) livre"; exit 0; }
  sleep 30; t=$((t + 30))
done
exit 1
