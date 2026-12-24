#!/bin/bash
# pve-rota-por-origem.sh — roteamento por origem num Proxmox com Wi-Fi de contingência (21/12, PVE2).
#
# Problema: a Wi-Fi do host (wlp1s0) está na mesma rede dos clientes Wi-Fi (192.168.23.x); o pedido entra pelo cabo (vmbr0)
# e a resposta sai pela Wi-Fi -> roteamento assimétrico, o FortiGate descarta (tablet sem acesso à 8006).
# Correção: o que sai com o IP do cabo volta pelo cabo (tabela 100). A Wi-Fi fica intacta para a contingência.
#
# Uso (no Shell do PVE, como root):   bash pve-rota-por-origem.sh            # aplica e grava
#                                     bash pve-rota-por-origem.sh --verifica # só mostra o estado
# Idempotente: rodar de novo não duplica nada. Backup do /etc/network/interfaces antes de mexer.
set -euo pipefail
PONTE=${PONTE:-vmbr0}; TAB=${TAB:-100}; PRIO=${PRIO:-100}
ARQ=/etc/network/interfaces

IP=$(ip -4 -o addr show dev "$PONTE" | awk '{print $4}' | cut -d/ -f1 | head -1)
GW=$(ip -4 route show default dev "$PONTE" | awk '{print $3}' | head -1)
[ -z "$GW" ] && GW=$(awk -v p="$PONTE" '$1=="iface"{dentro=($2==p)} dentro && $1=="gateway"{print $2; exit}' "$ARQ")
[ -n "$IP" ] || { echo "ERRO: $PONTE sem IPv4"; exit 1; }
[ -n "$GW" ] || { echo "ERRO: não achei o gateway de $PONTE (passe GW=... na frente do comando)"; exit 1; }
echo "== $PONTE: IP $IP, gateway $GW, tabela $TAB"

estado() {
  echo "-- regras:";            ip rule show | grep -E "lookup $TAB\b" || echo "   (nenhuma)"
  echo "-- tabela $TAB:";       ip route show table "$TAB" || true
  echo "-- caminho de resposta para a Wi-Fi 192.168.23.69:"; ip route get 192.168.23.69 from "$IP" | head -1
  echo "-- no $ARQ:";          grep -n "table $TAB" "$ARQ" || echo "   (não gravado)"
}
[ "${1:-}" = "--verifica" ] && { estado; exit 0; }

# 1. aplica agora (se ainda não estiver)
ip route show table "$TAB" | grep -q "^default via $GW dev $PONTE" || ip route replace default via "$GW" dev "$PONTE" table "$TAB"
ip rule show | grep -q "from $IP lookup $TAB" || ip rule add from "$IP" table "$TAB" priority "$PRIO"

# 2. grava no /etc/network/interfaces (dentro do bloco "iface $PONTE"), se ainda não estiver
if grep -q "ip rule add from $IP table $TAB" "$ARQ"; then
  echo "== já gravado no $ARQ"
else
  cp -a "$ARQ" "$ARQ.antes-rota-origem.$(date +%Y%m%d-%H%M%S)"
  awk -v p="$PONTE" -v ip="$IP" -v gw="$GW" -v t="$TAB" -v pr="$PRIO" '
    { print }
    $1=="iface" && $2==p && !feito {
      print "\t# resposta pelo cabo para o que chega no " ip " (Wi-Fi de contingência na mesma rede dos clientes)"
      print "\tpost-up ip route replace default via " gw " dev " p " table " t
      print "\tpost-up ip rule add from " ip " table " t " priority " pr " || true"
      print "\tpre-down ip rule del from " ip " table " t " priority " pr " || true"
      feito=1
    }' "$ARQ" > "$ARQ.novo"
  grep -q "table $TAB" "$ARQ.novo" || { rm -f "$ARQ.novo"; echo "ERRO: bloco 'iface $PONTE' não encontrado; nada alterado"; exit 1; }
  # confere a sintaxe antes de trocar (ifupdown2 do Proxmox)
  if command -v ifquery >/dev/null && ! ifquery -i "$ARQ.novo" "$PONTE" >/dev/null 2>&1; then
    rm -f "$ARQ.novo"; echo "ERRO: ifquery recusou o arquivo novo; nada alterado"; exit 1
  fi
  mv "$ARQ.novo" "$ARQ"
  echo "== gravado no $ARQ (backup ao lado: $ARQ.antes-rota-origem.*)"
fi
estado
echo "== pronto. A resposta para a Wi-Fi deve sair por 'dev $PONTE'. Sem reiniciar a rede: já vale agora e no próximo boot."
