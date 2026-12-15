#!/bin/bash
# 18-atualiza-tablet-rede.sh — depois de cada build publicado (scripts/16), atualiza o tablet pela rede (Alan, 15/12):
#   1. sistema: atualiza-sistema instalar (A/B na NAND; exige bateria > 60% e o mesmo kernel)
#   2. reinicia e espera o SSH voltar; confere que entrou no build novo (o seletor volta sozinho se o boot falhar)
#   3. apps: lojactl atualizar + atualizar-todos
#   4. resumo: build, apps atualizados, CPU em repouso
# Autorização permanente do Alan (15/12) para atualizar e reiniciar o tablet assim depois de cada build.
# Uso: scripts/18-atualiza-tablet-rede.sh   (log em logs/atualiza-rede-AAAAMMDD-HHMM.log)
set -o pipefail
cd "$(dirname "$0")/.."
LOG=logs/atualiza-rede-$(date +%Y%m%d-%H%M).log
exec > >(tee -a "$LOG") 2>&1
T() { timeout "${2:-60}" scripts/ssh-tablet.sh "$1"; }
espera_ssh() {   # espera o tablet responder (até $1 s)
  local fim=$((SECONDS + $1))
  while [ $SECONDS -lt $fim ]; do T 'true' 15 >/dev/null 2>&1 && return 0; sleep 10; done
  return 1
}
NOVO=$(sed -n 's/^build=//p' loja/sistema/manifesto.txt)
echo "== build publicado: $NOVO"
espera_ssh 60 || { echo "ERRO: tablet fora do SSH (dormindo? Wi-Fi?)"; exit 1; }
ATUAL=$(T 'cat /etc/estacao-build')
echo "== no tablet: $ATUAL"

if [ "$ATUAL" != "$NOVO" ]; then
  echo "== 1. atualizando o sistema"
  T 'atualiza-sistema instalar' 900 || { echo "ERRO na atualização do sistema (ver /tmp/atualiza-sistema.log no tablet)"; exit 1; }
  echo "== 2. reiniciando"
  T 'sync; (sleep 2; reboot) >/dev/null 2>&1 &' 20
  sleep 40
  espera_ssh 300 || { echo "ERRO: o tablet não voltou em 5 min (ver console /dev/ttyACM0)"; exit 1; }
  sleep 15   # deixa a sessão gráfica e a Wi-Fi assentarem
  ATUAL=$(T 'cat /etc/estacao-build')
  [ "$ATUAL" = "$NOVO" ] || { echo "ERRO: voltou no build $ATUAL (esperado $NOVO): o seletor pode ter voltado para a versão anterior"; exit 1; }
  echo "== entrou no build $ATUAL"
else
  echo "== sistema já está no build novo"
fi

echo "== 3. atualizando os apps pela loja"
T 'lojactl atualizar >/dev/null && lojactl atualizar-todos' 900 | tail -30

echo "== 4. resumo"
T 'cat /etc/estacao-build; uptime; a=$(awk "/^processes/{print \$2}" /proc/stat); read c1 < /proc/stat; sleep 10; b=$(awk "/^processes/{print \$2}" /proc/stat); echo "forks em 10 s: $((b-a))"; top -b -n1 | sed -n 2p' 60
echo "== pronto ($LOG)"
