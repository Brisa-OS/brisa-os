#!/usr/bin/env bash
# sistema-tablet-final3.sh — 3ª rodada (diagnóstico de L12 e C7 com lançador e brisa-texto de /tmp, 22/12 noite); base: 2ª rodada final da frente "sistema" (22/12/2026, noite), SÓ com os passos que falharam na 1ª:
#   L11/L12 (lancador-teste LANCADOR_TESTE_SO=repouso, com o lançador da imagem) e C7 (copiados-teste COPIADOS_ATE_C7=1,
#   com o brisa-texto da imagem religado com BRISA_TEXTO_DEBUG=1 para registrar cada cópia em /tmp/brisa-texto-debug.log).
# Os testes vão de /tmp (o lançador e o brisa-texto são os da imagem). Uma trava, prazo por dentro. Relatório:
# logs/teste-sistema-tablet/final2.txt.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SSH="$PROJ/scripts/ssh-tablet.sh"; OUT="$PROJ/logs/teste-sistema-tablet/final3.txt"; mkdir -p "${OUT%/*}"
O=${O:-$HOME/build/ainol-a13/br-out-weston}; ln -sfn "$PROJ/buildroot-ext/package" /tmp/sist-pkg; P=/tmp/sist-pkg
F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$P/comum"
D=/tmp/sist-final2; rm -rf $D; mkdir -p $D; cp /tmp/sist-final3/lancador /tmp/sist-final3/brisa-texto $D/
for t in lancador/src/lancador-teste brisa-texto/src/copiados-teste; do
  $O/host/bin/arm-linux-gcc $F -o $D/${t##*/} $P/$t.c $($O/host/bin/pkg-config --cflags --libs cairo x11 xtst xi) -lm || exit 1
done
cat > $D/roda.sh <<'EOS'
#!/bin/sh
export DISPLAY=:0; S=/tmp/sist2
# daemons religados aqui dentro NÃO podem herdar o fd da trava (22/12: o brisa-texto religado segurou a trava e travou a fila)
solto() { ( for f in 3 4 5 6 7 8 9; do eval "exec $f>&-"; done; exec setsid "$@" < /dev/null ) & }
echo "== build $(cat /etc/estacao-build), uptime $(cut -d' ' -f1 /proc/uptime) s, brisa-texto: $(pidof brisa-texto)"
# a atualização automática da loja roda 5 min depois do boot: o repouso só depois de 8 min
while read u _ < /proc/uptime; [ "${u%.*}" -lt 480 ]; do sleep 10; done   # (não deve esperar: o tablet já está ligado)
echo "== L11/L12 (lançador da imagem)"
lp=$(pidof lancador | cut -d' ' -f1); pai=$(awk '/^PPid:/ {print $2}' /proc/$lp/status 2>/dev/null)
[ -n "$pai" ] && kill -STOP $pai; kill $lp 2>/dev/null; sleep 2
LANCADOR_BIN=$S/lancador LANCADOR_TESTE_SO=repouso timeout 200 $S/lancador-teste > /tmp/lancador-teste.out 2>&1; grep -E "PASSOU|FALHOU|RESUMO" /tmp/lancador-teste.txt
amixer -q sset 'Power Amplifier' 25%
[ -n "$pai" ] && kill -CONT $pai; sleep 3
echo "== C7 (brisa-texto da imagem com diagnóstico)"
killall brisa-texto 2>/dev/null; sleep 1
solto env BRISA_TEXTO_DEBUG=1 sh -c 'exec /tmp/sist2/brisa-texto > /tmp/brisa-texto-debug.log 2>&1'; sleep 2; echo "brisa-texto: $(pidof brisa-texto)"
COPIADOS_ATE_C7=1 RETRATO=0 timeout 300 $S/copiados-teste > /tmp/copiados-teste.out 2>&1; grep -E "PASSOU|FALHOU|RESUMO" /tmp/copiados-teste.txt
echo "-- diagnóstico do brisa-texto (processos: $(pidof brisa-texto)):"; tail -25 /tmp/brisa-texto-debug.log
killall brisa-texto 2>/dev/null; sleep 1; solto sh -c 'exec brisa-texto > /tmp/brisa-texto.log 2>&1' 
sleep 1; echo "== fim; lançador $(pidof lancador), brisa-texto $(pidof brisa-texto), volume $(amixer get 'Power Amplifier' | sed -n 's/.*\[\([0-9]*\)%\].*/\1/p' | head -1)%"
EOS
tar -C $D -cf - . | timeout 60 "$SSH" 'rm -rf /tmp/sist2; mkdir /tmp/sist2; cd /tmp/sist2 && tar xf -'
timeout 3600 "$SSH" "flock /tmp/tablet-teste.lock timeout 700 sh /tmp/sist2/roda.sh 3>&- 9>&- < /dev/null > /tmp/sist2.out 2>&1; cat /tmp/sist2.out" > "$OUT" 2>&1
cat "$OUT"
timeout 30 "$SSH" 'echo "trava: $(fuser /tmp/tablet-teste.lock 2>/dev/null)"'
