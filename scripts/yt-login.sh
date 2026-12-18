#!/bin/bash
# yt-login.sh [URL] — entra (ou sai) da conta Google do Brisa YT pelo teclado e mouse do NOTEBOOK (18/12/2026).
# Sobe o contêiner de login do Brisa YT (Firefox numa tela virtual, perfil brisa-yt-perfil), abre um túnel SSH até o
# VNC dele (sem porta nova no servidor nem no FortiGate) e o vncviewer. Fechou o visualizador: o Firefox fecha,
# grava os cookies e o contêiner para; o brisa-yt passa a usar a conta em até 1 minuto.
#   URL padrão: login do Google para o YouTube. Para sair da conta: scripts/yt-login.sh https://accounts.google.com/Logout
set -euo pipefail
SRV=${SRV:-admin@192.168.21.22}; PORTA=${PORTA:-5911}; IP=172.31.0.20
URL=${1:-}
ssh -o BatchMode=yes "$SRV" "cd /opt/brisa-yt && sudo -n docker rm -f brisa-yt-login >/dev/null 2>&1; URL='$URL' sudo -n -E docker compose --profile login up -d yt-login 2>&1 | tail -1"
echo "esperando o VNC do contêiner de login..."
for _ in $(seq 30); do
  ssh -o BatchMode=yes "$SRV" "timeout 1 bash -c '</dev/tcp/$IP/5900' 2>/dev/null" && break; sleep 1
done
ssh -o BatchMode=yes -f -N -o ExitOnForwardFailure=yes -L "127.0.0.1:$PORTA:$IP:5900" "$SRV"
TUNEL=$(pgrep -n -f "L 127.0.0.1:$PORTA:$IP:5900" || true)
vncviewer "127.0.0.1::$PORTA" || true
[ -n "$TUNEL" ] && kill "$TUNEL" 2>/dev/null || true
sleep 3; ssh -o BatchMode=yes "$SRV" "sudo -n docker stop -t 15 brisa-yt-login >/dev/null 2>&1; sudo -n docker rm brisa-yt-login >/dev/null 2>&1" || true
echo "pronto: em até 1 minuto o Brisa YT usa a conta (Configurações do app mostram Conta)."
