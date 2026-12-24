#!/usr/bin/env bash
# teste-loja-tablet.sh — teste automático da Loja 4.0 NO TABLET (21/12/2026), ao vivo de /tmp (Fluxo 1: nada gravado em
# /usr nem na NAND). A loja do teste fica em /tmp/loja-teste-area (LOJA_BASE/LOJA_SISTEMA): catálogo e ícones copiados
# de /mnt/sd/loja/cache, o lojactl de verdade da imagem baixa do espelho de sempre (só leitura) e instala/remove ali.
#   - compila loja + loja-teste com o toolchain do Buildroot e copia para /tmp/brisa-loja4 (md5 conferido);
#   - USA_IMAGEM=1: não copia nada, roda o /usr/bin/loja-teste da imagem contra o /usr/bin/loja (depois do 18);
#   - roda sob a trava /tmp/tablet-teste.lock, com prazo, em segundo plano (sobrevive a queda do SSH), fds fechados;
#   - traz relatório e capturas para logs/teste-loja-tablet-AAAAMMDD-HHMM/.
#   - SO_DOIS=1 (23/12): só os passos D1–D7 de "abrir com dois toques" (rodada curta).
main() {
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"; PKG="$PROJ/buildroot-ext/package"
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
D=/tmp/brisa-loja4
if [ "${USA_IMAGEM:-0}" = 1 ]; then
  CMD="DISPLAY=:0 SO_DOIS=${SO_DOIS:-0} TESTE_APP=${TESTE_APP:-dillo} timeout 1200 loja-teste"
else
  O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d); CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
  F=(-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function "-I$PKG/comum")
  $CC "${F[@]}" -o $T/loja "$PKG/loja/src/loja.c" $($PC --cflags --libs cairo cairo-xlib x11) -lm
  $CC "${F[@]}" -o $T/loja-teste "$PKG/loja/src/loja-teste.c" $($PC --cflags --libs cairo x11 xtst xi) -lm
  mkdir -p $T/idiomas/en; cp "$PKG/comum/idiomas/en.txt" $T/idiomas/en/comum.txt; cp "$PKG/loja/idiomas/en.txt" $T/idiomas/en/loja.txt
  ( cd $T && tar cf b.tar loja loja-teste idiomas )
  m=$(md5sum < $T/b.tar | cut -d' ' -f1)
  for i in 1 2 3 4 5; do
    ss "mkdir -p $D && cat > $D/b.tar" < $T/b.tar
    [ "$(ss "md5sum < $D/b.tar" | cut -d' ' -f1)" = "$m" ] && break
    echo "cópia não confere (md5), de novo"
  done
  CMD="cd $D && tar xf b.tar && DISPLAY=:0 ESTACAO_IDIOMAS=$D/idiomas SO_DOIS=${SO_DOIS:-0} LOJA_BIN=$D/loja TESTE_APP=${TESTE_APP:-dillo} timeout 1200 $D/loja-teste"
fi
ss "[ -f /tmp/brisa-loja4.pid ] && kill -0 \$(cat /tmp/brisa-loja4.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock sh -c '$CMD' > /tmp/brisa-loja4.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/brisa-loja4.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/brisa-loja4.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.loja4-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.loja4-estado" && break
  timeout 60 "$SSH" 'tail -1 /tmp/loja-teste.txt' 2>/dev/null || true
done
L="$PROJ/logs/teste-loja-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/brisa-loja4-rel.tar brisa-loja4.out loja-teste.txt loja-teste 2>/dev/null; md5sum < /tmp/brisa-loja4-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/brisa-loja4-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L"; rm -f "$L/r.tar" "$L/.md5"
echo "== quem segura /tmp/tablet-teste.lock:"; ss 'for d in /proc/[0-9]*; do ls -l $d/fd 2>/dev/null | grep -q tablet-teste.lock && echo "${d#/proc/} $(cat $d/comm)"; done; echo fim' || true
grep -E "FALHOU|PULADO|RESUMO" "$L/loja-teste.txt" || true
echo "relatórios: $L"
}
main "$@"; exit
