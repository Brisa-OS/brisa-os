#!/bin/bash
# 18-atualiza-tablet-rede.sh — depois de cada build publicado (scripts/16), atualiza o tablet pela rede (Alan, 15/12):
#   1. sistema: atualiza-sistema instalar (A/B na NAND; exige bateria > 20% real e o mesmo kernel)
#   2. reinicia e espera o SSH voltar; confere que entrou no build novo (o seletor volta sozinho se o boot falhar)
#   3. apps: lojactl atualizar + atualizar-todos
#   4. resumo: build, apps atualizados, CPU em repouso
# Autorização permanente do Alan (15/12) para atualizar e reiniciar o tablet assim depois de cada build.
# Uso: scripts/18-atualiza-tablet-rede.sh   (log em logs/atualiza-rede-AAAAMMDD-HHMM.log)
# Cabo USB (23/12, pedido do Alan): com o tablet no cabo (ssh-tablet.sh/ip-tablet.sh escolhem 192.168.7.2), a imagem e
# a loja saem DESTE notebook: python3 -m http.server só em 192.168.7.1 (interface do cabo), porta $PORTA_HTTP, com prazo,
# e o tablet recebe LOJA_ESPELHOS=http://192.168.7.1:PORTA só nos comandos desta atualização (a config gravada não muda).
# Exige o sistema do tablet com LOJA_ESPELHOS (build >= 23/12 tarde); sem isso (ou sem cabo) os downloads vão pelo
# caminho de sempre (NAS pela Wi-Fi). TABLET_VIA=wifi força o caminho antigo.
set -o pipefail
cd "$(dirname "$0")/.."
LOG=logs/atualiza-rede-$(date +%Y%m%d-%H%M).log
exec > >(tee -a "$LOG") 2>&1
T() { timeout "${2:-60}" scripts/ssh-tablet.sh "$1"; }
PORTA_HTTP=${PORTA_HTTP:-48088}; HTTP_PID=""; ESP=""
para_http() { [ -n "$HTTP_PID" ] && kill "$HTTP_PID" 2>/dev/null; HTTP_PID=""; }
trap para_http EXIT
# decide o caminho dos downloads (ESP = prefixo LOJA_ESPELHOS=... ou vazio); chamado antes do sistema e antes dos apps
espelho_cabo() {
  ESP=""
  [ "$(scripts/ip-tablet.sh)" = 192.168.7.2 ] || { para_http; echo "== caminho: Wi-Fi (SSH e downloads do NAS)"; return; }
  T 'grep -q LOJA_ESPELHOS /usr/bin/lojactl && grep -q LOJA_ESPELHOS /usr/bin/atualiza-sistema' 20 ||
    { para_http; echo "== caminho: cabo no SSH; downloads pelo Wi-Fi (o sistema do tablet ainda não entende LOJA_ESPELHOS)"; return; }
  if [ -z "$HTTP_PID" ] || ! kill -0 "$HTTP_PID" 2>/dev/null; then   # (o prazo do servidor pode ter vencido na espera da trava)
    timeout 5400 python3 -m http.server "$PORTA_HTTP" --bind 192.168.7.1 --directory loja >> "logs/18-http-$(date +%Y%m%d).log" 2>&1 &
    HTTP_PID=$!; sleep 1
    kill -0 "$HTTP_PID" 2>/dev/null || { HTTP_PID=""; echo "== o servidor HTTP do cabo não subiu (porta $PORTA_HTTP?): downloads pelo Wi-Fi"; return; }
  fi
  T "wget -q -T 5 -O /dev/null http://192.168.7.1:$PORTA_HTTP/sistema/manifesto.txt" 20 ||
    { para_http; echo "== o tablet não alcança o HTTP do notebook pelo cabo: downloads pelo Wi-Fi"; return; }
  ESP="LOJA_ESPELHOS=http://192.168.7.1:$PORTA_HTTP "
  echo "== caminho: CABO (SSH e downloads deste notebook, ${ESP% })"
}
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
  # 21/12: respeita a trava de testes do tablet (um reboot no meio apagava rodadas inteiras de outras frentes).
  # Espera a trava (timeout 75 min, flock do BusyBox sem -w); o reboot em segundo plano herda o fd e segura a trava até o tablet cair.
  echo "== 1. esperando a trava de testes do tablet e atualizando o sistema"
  # 21/12 23h: dois 18 na fila (frentes paralelas) -> o 2º reinstalava/reiniciava no meio do 1º. Já dentro da trava, se o build
  # do tablet mudou desde a conferência (outro 18 atualizou), não reinstala: sai com 5 e segue só para os apps.
  espelho_cabo; T0=$SECONDS
  # ATUALIZADOR_NOVO=1 (26/12): usa o atualiza-sistema deste projeto (copiado para /tmp do tablet) no lugar do da imagem,
  # quando a regra nova do próprio atualizador ainda não está no tablet (ex.: o mínimo de bateria 60% -> 20% real).
  ATU=atualiza-sistema
  if [ "${ATUALIZADOR_NOVO:-0}" = 1 ]; then
    scripts/ssh-tablet.sh 'cat > /tmp/atualiza-sistema.novo && chmod +x /tmp/atualiza-sistema.novo' \
      < buildroot-ext/board/ainol-novo7/rootfs_overlay/usr/bin/atualiza-sistema && ATU=/tmp/atualiza-sistema.novo
    echo "== atualizador: $ATU"
  fi
  T "timeout 4500 flock /tmp/tablet-teste.lock sh -c '[ \"\$(cat /etc/estacao-build)\" = \"$ATUAL\" ] || exit 5; ${ESP}$ATU instalar || exit 3; sync; (sleep 2; reboot) >/dev/null 2>&1 &'" 4600
  rc=$?
  if [ $rc = 5 ] || { [ $rc = 255 ] && sleep 60 && espera_ssh 300 && [ "$(T 'cat /etc/estacao-build')" != "$ATUAL" ]; }; then
    ATUAL=$(T 'cat /etc/estacao-build'); NOVO=$(sed -n 's/^build=//p' loja/sistema/manifesto.txt)
    echo "== outra atualização chegou antes (tablet agora no $ATUAL; publicado $NOVO): sigo só com os apps"
    rc=skip
  fi
  if [ "$rc" != skip ]; then
  [ $rc = 124 ] && { echo "ERRO: trava de testes ocupada demais (ver dono com /proc/*/fd); conferir se o sistema foi instalado"; exit 1; }   # BusyBox flock não tem -w
  [ $rc != 0 ] && { echo "ERRO na atualização do sistema (rc=$rc; ver /tmp/atualiza-sistema.log no tablet)"; exit 1; }
  echo "== sistema baixado e gravado em $((SECONDS-T0)) s"
  echo "== 2. reiniciando (trava segura até o reboot)"
  sleep 40
  espera_ssh 300 || { echo "ERRO: o tablet não voltou em 5 min (ver console /dev/ttyACM0)"; exit 1; }
  sleep 15   # deixa a sessão gráfica e a Wi-Fi assentarem
  ATUAL=$(T 'cat /etc/estacao-build')
  [ "$ATUAL" = "$NOVO" ] || { echo "ERRO: voltou no build $ATUAL (esperado $NOVO): o seletor pode ter voltado para a versão anterior"; exit 1; }
  echo "== entrou no build $ATUAL"
  fi
else
  echo "== sistema já está no build novo"
fi

echo "== 3. atualizando os apps pela loja"
espelho_cabo; T0=$SECONDS
T "${ESP}lojactl atualizar >/dev/null && ${ESP}lojactl atualizar-todos" 900 | tail -30
echo "== apps em $((SECONDS-T0)) s"
para_http

echo "== 4. resumo"
T 'cat /etc/estacao-build; uptime; a=$(awk "/^processes/{print \$2}" /proc/stat); read c1 < /proc/stat; sleep 10; b=$(awk "/^processes/{print \$2}" /proc/stat); echo "forks em 10 s: $((b-a))"; top -b -n1 | sed -n 2p' 60
echo "== pronto em $SECONDS s, pelo $( [ "$(scripts/ip-tablet.sh)" = 192.168.7.2 ] && echo cabo || echo Wi-Fi ) ($LOG)"
