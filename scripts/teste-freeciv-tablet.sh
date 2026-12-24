#!/usr/bin/env bash
# teste-freeciv-tablet.sh [BINARIO_freeciv-sdl2] (22/12/2026) — roda o scripts/testes/jogos/freeciv-dentro.sh NO TABLET, de
# /tmp/freeciv-teste (Fluxo 1: nada em /usr). Com um binário de teste (ex.: /tmp/brisa-fc/arvore/build/freeciv-sdl2),
# ele vai para /tmp/freeciv-teste/fc e o teste usa FC_BIN (o jogo instalado pela Loja fica intacto).
# Trava: flock /tmp/tablet-teste.lock timeout 1500 sh -c '…' (prazo DENTRO da trava, docs/30); em segundo plano
# (sobrevive à queda do SSH). FC_AMBIENTE="VAR=valor ..." passa variáveis ao jogo (ex.: FC_DEPURA=1, 23/12). Relatório e fotos em logs/teste-freeciv-tablet-AAAAMMDD-HHMM/.
main() {
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; S="$PROJ/scripts/testes/jogos"; SSH="$PROJ/scripts/ssh-tablet.sh"
O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d)
export PKG_CONFIG_SYSROOT_DIR=$O/staging PKG_CONFIG_LIBDIR=$O/staging/usr/lib/pkgconfig:$O/staging/usr/share/pkgconfig
CC=$O/host/bin/arm-linux-gcc
$CC -std=gnu99 -O2 -Wall -o $T/toque-virtual "$S/toque-virtual.c" $(pkg-config --cflags --libs x11 xi) -lm
$CC -std=gnu99 -O2 -Wall -o $T/tela-foto "$S/tela-foto.c" $(pkg-config --cflags --libs x11 cairo)
cp "$S/freeciv-dentro.sh" $T/
L=(toque-virtual tela-foto freeciv-dentro.sh)
if [ -n "${1:-}" ]; then mkdir -p $T/fc; cp "$1" $T/fc/freeciv-sdl2; [ -e /tmp/fc-wrapper-antigo ] || cp "$PROJ/buildroot-ext/loja/receitas/freeciv/raiz/usr/bin/jogo-freeciv" $T/fc/; L+=(fc); fi
( cd $T && tar cf b.tar "${L[@]}" )
ss() { local i; for i in 1 2 3 4 5 6; do timeout 90 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/b.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/freeciv-teste; mkdir -p /tmp/freeciv-teste; cat > /tmp/freeciv-teste/b.tar' < $T/b.tar
  [ "$(ss 'md5sum < /tmp/freeciv-teste/b.tar' | cut -d' ' -f1)" = "$m" ] && break
done
rm -rf $T
FCB="${FC_AMBIENTE:-}"; [ -n "${1:-}" ] && FCB="$FCB FC_BIN=/tmp/freeciv-teste/fc"
CMD="cd /tmp/freeciv-teste && tar xf b.tar && rm -f b.tar && $FCB sh /tmp/freeciv-teste/freeciv-dentro.sh"
ss "[ -f /tmp/freeciv-teste.pid ] && kill -0 \$(cat /tmp/freeciv-teste.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock timeout 1500 sh -c \"$CMD\" > /tmp/freeciv-teste.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/freeciv-teste.pid; echo iniciado"
while sleep 30; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/freeciv-teste.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.freeciv-teste-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.freeciv-teste-estado" && break
done
D="$PROJ/logs/teste-freeciv-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$D"
ss 'cd /tmp && tar cf - freeciv-teste.out freeciv-dentro 2>/dev/null' > "$D/r.tar" && tar xf "$D/r.tar" -C "$D" && rm -f "$D/r.tar"
grep -a -E "PASSOU|FALHOU|RESULTADO" "$D/freeciv-teste.out" || tail -20 "$D/freeciv-teste.out"
echo "relatório: $D"
}
main "$@"; exit
