#!/bin/bash
# vnc-servidor.sh [URL] — mostra no notebook a tela do navegador do servidor da Tela Remota (SERVIDOR-CASA), para
# digitar com o teclado de verdade (ex.: login do Google/YouTube que o Brisa YT usa). 18/12/2026.
# Sem porta nova nem senha nova: o VNC passa por um túnel SSH até a rede interna dos contêineres.
#   scripts/vnc-servidor.sh                     → abre na página de login do YouTube
#   scripts/vnc-servidor.sh https://exemplo.com → abre nessa página
# Fechar a janela do VNC encerra tudo.
set -u
SRV=${SRV:-admin@192.168.21.22}; PORTA=${PORTA:-5901}
URL=${1:-https://accounts.google.com/ServiceLogin?service=youtube&continue=https%3A%2F%2Fwww.youtube.com%2F}
# navega o Firefox do servidor (comando "n" do injetor; o token fica no servidor)
ssh -o BatchMode=yes "$SRV" "T=\$(sudo -n sed -n 's/^TELA_TOKEN=//p' /etc/brisa-tela/tela.env); printf 'n %s\n' '$URL' | curl -s -H \"X-Tela-Token: \$T\" --data-binary @- localhost:8095/tela/e >/dev/null"
# x11vnc na rede interna dos contêineres (sem porta publicada; só o host chega), uma conexão só (-once) e
# desiste em 2 min se ninguém conectar; o notebook chega por um túnel SSH.
IP=$(ssh -o BatchMode=yes "$SRV" "sudo -n docker inspect -f '{{range .NetworkSettings.Networks}}{{.IPAddress}}{{end}}' brisa-tela")
ssh -o BatchMode=yes "$SRV" "sudo -n docker exec -d brisa-tela x11vnc -display :99 -nopw -quiet -noxdamage -once -timeout 120 -listen $IP -rfbport 5900"
sleep 1.5
ssh -o BatchMode=yes -N -L 127.0.0.1:$PORTA:$IP:5900 "$SRV" &
TUNEL=$!
trap 'kill $TUNEL 2>/dev/null' EXIT
sleep 1.5
echo "VNC em localhost:$PORTA (feche a janela para encerrar)"
if [ "${SO_TUNEL:-0}" = 1 ]; then wait $TUNEL; else vncviewer -Scaling=auto localhost:$PORTA 2>/dev/null || vncviewer localhost:$PORTA; fi
