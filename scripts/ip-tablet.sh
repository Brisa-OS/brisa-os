#!/usr/bin/env bash
# ip-tablet.sh (23/12): imprime o IP por onde falar com o tablet. Preferência (Alan, 23/12): primeiro o CABO USB
# (gadget g_cdc: tablet 192.168.7.2, notebook 192.168.7.1 pelo perfil "brisa-cabo" do NetworkManager), depois o Wi-Fi
# (logs/ip-tablet.txt). Usado pelo ssh-tablet.sh e por quem copia com scp/rsync: IP=$(scripts/ip-tablet.sh)
#   TABLET_VIA=cabo|wifi  força um caminho (padrão: auto)
# Custo: sem a interface do cabo no notebook, nem tenta (0 s); com ela, um ping de 1 s (ICMP: não cria processo no
# tablet, ao contrário de abrir o dropbear). Sem resposta, marca /tmp/brisa-cabo-falhou e por 30 s vai direto ao Wi-Fi
# (o vigia e os testes chamam o ssh-tablet.sh a toda hora).
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
CABO=192.168.7.2
WIFI=$(cat "$PROJ/logs/ip-tablet.txt" 2>/dev/null || echo 192.168.23.69)
case "${TABLET_VIA:-auto}" in cabo) echo "$CABO"; exit 0 ;; wifi) echo "$WIFI"; exit 0 ;; esac
ip -4 -o addr show 2>/dev/null | grep -q ' 192\.168\.7\.1/' || { echo "$WIFI"; exit 0; }
M=/tmp/brisa-cabo-falhou
if [ -f "$M" ] && [ $(( $(date +%s) - $(stat -c %Y "$M") )) -lt 30 ]; then echo "$WIFI"; exit 0; fi
if ping -c1 -W1 -q "$CABO" >/dev/null 2>&1; then rm -f "$M"; echo "$CABO"; else touch "$M"; echo "$WIFI"; fi
