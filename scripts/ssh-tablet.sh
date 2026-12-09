#!/usr/bin/env bash
# SSH no tablet (IP em logs/ip-tablet.txt), não interativo. Uso: ssh-tablet.sh 'comando'
# O tablet roda da RAM e o dropbear gera chave de host nova a cada boot: sem verificação
# de host key (aparelho de bancada na rede local).
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
exec ssh -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
  -o ConnectTimeout=10 root@"$(cat "$PROJ/logs/ip-tablet.txt")" "$@"
