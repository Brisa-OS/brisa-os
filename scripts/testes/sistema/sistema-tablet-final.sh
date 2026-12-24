#!/usr/bin/env bash
# sistema-tablet-final.sh — rodada FINAL e enxuta da frente "sistema" (22/12/2026) no tablet, com a IMAGEM nova (depois do 18).
# Só o que o tablet mede (o resto passou no servidor: scripts/testes/sistema/sistema-pc.sh):
#   boot (marcas S05cartao/S06loja no boot-NNN.log, início do X), volume restaurado (25%), lançador (temperatura com o Brisa
#   Info de verdade, avisos, repouso no A13; retrato fica para o caderno), copiados (C7 com a correção).
# Uma trava só, prazo por dentro: flock /tmp/tablet-teste.lock timeout N sh -c '…'. Relatório em logs/teste-sistema-tablet/final.txt.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
OUT="$PROJ/logs/teste-sistema-tablet/final.txt"; mkdir -p "${OUT%/*}"
cat > /tmp/sist-final.sh <<'EOS'
#!/bin/sh
export DISPLAY=:0
echo "== build $(cat /etc/estacao-build), uptime $(cut -d' ' -f1 /proc/uptime) s"
L=$(readlink /tmp/logs/atual.log)
echo "== boot ($L): marcas do kmsg (segundos desde o boot)"
awk -F'[,;]' '/^[0-9]+,[0-9]+,[0-9]+,/ { t = $3 / 1e6; m = $0; sub(/^[^;]*;/, "", m)
  if (m ~ /^S0[56]|UBIFS: mounted|mmcblk0p3\): mounted|udevd\[[0-9]+\]: starting version/) printf "%7.2f %s\n", t, m }' "$L"
x=$(pidof X Xorg | cut -d' ' -f1); [ -n "$x" ] && { set -- $(cut -d')' -f2 /proc/$x/stat); echo "X iniciou aos $(( ${20} / 100 )) s"; }
echo "== volume: amixer $(amixer get 'Power Amplifier' | sed -n 's/.*\[\([0-9]*\)%\].*/\1/p' | head -1)% (arquivo $(cat /root/.estacao/volume 2>/dev/null))"
echo "== lojactl ativar: $(cat /var/lib/loja-ativado 2>/dev/null | wc -l) apps na marca"
echo "== lancador-teste (imagem)"
lp=$(pidof lancador | cut -d' ' -f1); pai=$(awk '/^PPid:/ {print $2}' /proc/$lp/status 2>/dev/null)
[ -n "$pai" ] && kill -STOP $pai; kill $lp 2>/dev/null; sleep 2
timeout 400 lancador-teste > /tmp/lancador-teste.out 2>&1; grep -E "PASSOU|FALHOU|PULOU|RESUMO" /tmp/lancador-teste.txt
amixer -q sset 'Power Amplifier' 25%
[ -n "$pai" ] && kill -CONT $pai; sleep 3
echo "== copiados-teste (imagem: brisa-texto com _BRISA_TEXTO_GERACAO)"
RETRATO=0 timeout 600 copiados-teste > /tmp/copiados-teste.out 2>&1; grep -E "PASSOU|FALHOU|PULOU|RESUMO" /tmp/copiados-teste.txt
amixer -q sset 'Power Amplifier' 25%
echo "== fim; lançador: $(pidof lancador)"
EOS
timeout 120 "$PROJ/scripts/ssh-tablet.sh" 'cat > /tmp/sist-final.sh' < /tmp/sist-final.sh
timeout 7200 "$PROJ/scripts/ssh-tablet.sh" "flock /tmp/tablet-teste.lock timeout 1200 sh /tmp/sist-final.sh 3>&- 9>&- < /dev/null > /tmp/sist-final.out 2>&1; cat /tmp/sist-final.out" > "$OUT" 2>&1
cat "$OUT"
timeout 30 "$PROJ/scripts/ssh-tablet.sh" 'echo "trava: $(fuser /tmp/tablet-teste.lock 2>/dev/null)"'
