#!/usr/bin/env bash
# Sessão completa com UMA ligação da placa em FEL (nada é gravado na NAND/microSD):
#   1) Fase 1/2: identificação, backups e teste de DRAM (o SPL devolve a placa ao FEL)
#   2) Trilha A: sobe o Linux pela RAM com o teste automático do touch (13 firmwares)
# Uso: scripts/00-sessao-fel.sh [minutos_de_espera]
set -uo pipefail
D="$(cd "$(dirname "$0")" && pwd)"
ESPERA="${1:-180}"
"$D/02-fel-contato-e-dram.sh" --espera "$ESPERA" --sem-uboot || { echo "Fase 1/2 falhou (código $?). Linux não será carregado."; exit 1; }
"$D/04-fel-boot-linux.sh" 1
