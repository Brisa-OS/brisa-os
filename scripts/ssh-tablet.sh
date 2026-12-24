#!/usr/bin/env bash
# SSH no tablet, não interativo. Uso: ssh-tablet.sh 'comando'
# Caminho (23/12, pedido do Alan): primeiro o cabo USB (192.168.7.2), se responder; senão o Wi-Fi (logs/ip-tablet.txt).
# A escolha é do scripts/ip-tablet.sh (TABLET_VIA=cabo|wifi força). A decisão é tomada ANTES de conectar: não há
# "tentar de novo pelo Wi-Fi" depois que a sessão começou (o comando poderia rodar duas vezes; o 18 conta com o
# rc=255 quando o reboot derruba a conexão).
# O tablet roda da RAM e o dropbear gera chave de host nova a cada boot: sem verificação
# de host key (aparelho de bancada na rede local).
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
IP=$("$PROJ/scripts/ip-tablet.sh")
CT=10   # (23/12: o dropbear até o build 1407 gasta 5 s em DNS reverso antes do banner; 4 s no cabo estourava)
exec ssh -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
  -o ConnectTimeout=$CT root@"$IP" "$@"
