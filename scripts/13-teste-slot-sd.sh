#!/usr/bin/env bash
# Teste elétrico do slot microSD pelo FEL (sem multímetro): PF0..PF5 = D1 D0 CLK CMD D3 D2.
# 1) entrada + pull-up: todos devem ler 1 (0 = curto p/ GND ou cartão sem VDD puxando a linha)
# 2) cada pino em saída 0: os outros devem continuar 1 (se cair = ponte de solda)
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
LOG="$PROJ/logs/13-teste-slot-sd-$(date +%Y%m%d-%H%M%S).log"; exec > >(tee "$LOG") 2>&1
F() { sunxi-fel "$@"; }
rd() { F readl "$1" | awk '{print $NF}'; }
APB0=0x01C20068; CFG0=0x01C208B4; DAT=0x01C208C4; PULL0=0x01C208D0
NOMES=(D1 D0 CLK CMD D3 D2); PINO_SD=(8 7 5 3 2 1)
timeout 3 sunxi-fel version || { echo "placa não está em FEL"; exit 1; }
F writel $APB0 $(( $(rd $APB0) | 0x20 ))          # clock do PIO
cfg_ori=$(rd $CFG0); pull_ori=$(rd $PULL0)
F writel $CFG0 $(( cfg_ori & ~0x00FFFFFF ))        # PF0-5 entrada
F writel $PULL0 $(( (pull_ori & ~0xFFF) | 0x555 )) # pull-up
sleep 0.1
d=$(( $(rd $DAT) & 0x3F ))
echo "== Leitura em repouso (pull-up): esperado 1 em todos"
for i in 0 1 2 3 4 5; do printf "   PF%d %-4s (pino %d do microSD) = %d\n" $i ${NOMES[$i]} ${PINO_SD[$i]} $(( (d>>i)&1 )); done
echo; echo "== Teste de ponte: um pino em 0 por vez"
pontes=0
for i in 0 1 2 3 4 5; do
  F writel $DAT $(( $(rd $DAT) & ~(1<<i) ))
  F writel $CFG0 $(( (cfg_ori & ~0x00FFFFFF) | (1 << (4*i)) ))   # só PFi saída
  sleep 0.05; v=$(( $(rd $DAT) & 0x3F ))
  caidos=""
  for j in 0 1 2 3 4 5; do [ $j -ne $i ] && [ $(( (d>>j)&1 )) -eq 1 ] && [ $(( (v>>j)&1 )) -eq 0 ] && caidos="$caidos PF$j(${NOMES[$j]})"; done
  printf "   PF%d %-4s em 0 -> %s\n" $i ${NOMES[$i]} "${caidos:-nenhum outro caiu (ok)}"; [ -n "$caidos" ] && pontes=$((pontes+1))
  F writel $CFG0 $(( cfg_ori & ~0x00FFFFFF ))
done
F writel $CFG0 $cfg_ori; F writel $PULL0 $pull_ori
echo; echo "== Resumo: repouso=0x$(printf %02x $d) (esperado 0x3f), pontes suspeitas=$pontes"
