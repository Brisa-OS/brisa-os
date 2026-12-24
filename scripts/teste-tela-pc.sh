#!/usr/bin/env bash
# teste-tela-pc.sh [fases] — roda o tela-teste (Brisa Navegador / Tela Remota, docs/24) NO SERVIDOR SERVIDOR-CASA, num Xvfb
# com o matchbox (paisagem 800x480 e retrato 480x800), contra a instância de TESTE do servidor (scripts/tela-servidor-teste.sh,
# 127.0.0.1:8195; não mexe na produção). Compila o cliente para x86 lá. Fases: r1 (padrão), r4, r3… (as do tela-teste).
# Relatórios em logs/teste-tela-pc-<orientação>.txt e capturas em logs/teste-tela-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-tela-c
FASES="${*:-r1}"
rsync -a "$PROJ/projetos/brisa-tela/cliente/" "$SRV:$R/cliente/"
rsync -a "$PROJ/buildroot-ext/package/comum" "$SRV:$R/"
ssh "$SRV" bash -s -- "$R" "$FASES" "'${ORIENT:-paisagem retrato}'" <<'EOS'   # aspas: o ssh junta os argumentos numa linha só
set -e
cd "$1/cliente"; F=$2
make -s COMUM=../comum CFLAGS="-O2 -g" 2>&1 | grep -E "error" || true
[ -x tela ] && [ -x tela-teste ]
roda() {   # orientação geometria display
  local o=$1 g=$2 n=$3
  while [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ]; do n=$((n + 7)); done
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf /tmp/tela.log
  DISPLAY=:$n TOQUE=xtest TELA_BIN=$PWD/tela TELA_CONF=/srv/build/brisa-tela-teste/tela.conf TELA_CPU_MAX=${TELA_CPU_MAX:-60} \
    timeout ${TELA_PRAZO:-1500} ./tela-teste "$F" > /dev/null 2>&1 || true
  mkdir -p ../saida/$o; cp /tmp/tela-teste.txt ../saida/tela-$o.txt; rm -f ../saida/$o/*.png; cp /tmp/tela-teste/*.png ../saida/$o/ 2>/dev/null || true
  cp /tmp/tela.log ../saida/tela-$o.log 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
for o in $3; do case $o in paisagem) roda paisagem 800x480 241 ;; retrato) roda retrato 480x800 242 ;; esac; done
EOS
mkdir -p "$PROJ/logs/teste-tela-pc"
for o in ${ORIENT:-paisagem retrato}; do
  scp -q "$SRV:$R/saida/tela-$o.txt" "$PROJ/logs/teste-tela-pc-$o.txt" || continue
  mkdir -p "$PROJ/logs/teste-tela-pc/$o"; rm -f "$PROJ/logs/teste-tela-pc/$o/"*.png; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-tela-pc/$o/" 2>/dev/null || true
  echo "== $o"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-tela-pc-$o.txt" || true
done
