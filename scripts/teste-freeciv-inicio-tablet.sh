#!/usr/bin/env bash
# teste-freeciv-inicio-tablet.sh [BINARIO_freeciv-sdl2] (23/12/2026) — roda o scripts/testes/jogos/freeciv-inicio.sh no
# tablet (abertura + foto do menu + CPU no menu), de /tmp/freeciv-inicio-t (Fluxo 1). FC_AMBIENTE="VAR=v" passa
# variáveis ao jogo (ex.: FC_DEPURA=1). Trava: flock /tmp/tablet-teste.lock timeout 240. Resultado em logs/freeciv-inicio-*/.
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; S="$PROJ/scripts/testes/jogos"; SSH="$PROJ/scripts/ssh-tablet.sh"
O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d)
export PKG_CONFIG_SYSROOT_DIR=$O/staging PKG_CONFIG_LIBDIR=$O/staging/usr/lib/pkgconfig:$O/staging/usr/share/pkgconfig
$O/host/bin/arm-linux-gcc -std=gnu99 -O2 -Wall -o $T/tela-foto "$S/tela-foto.c" $(pkg-config --cflags --libs x11 cairo)
cp "$S/freeciv-inicio.sh" $T/; L=(tela-foto freeciv-inicio.sh)
if [ -n "${1:-}" ]; then mkdir -p $T/fc; cp "$1" $T/fc/freeciv-sdl2; cp "$PROJ/buildroot-ext/loja/receitas/freeciv/raiz/usr/bin/jogo-freeciv" $T/fc/; L+=(fc); fi
( cd $T && tar cf b.tar "${L[@]}" )
timeout 90 "$SSH" 'rm -rf /tmp/freeciv-inicio-t; mkdir -p /tmp/freeciv-inicio-t; cd /tmp/freeciv-inicio-t && tar xf -' < $T/b.tar
rm -rf $T
FCB="${FC_AMBIENTE:-}"; [ -n "${FC_ARGS:-}" ] && FCB="$FCB FC_ARGS=\"$FC_ARGS\""; [ -n "${1:-}" ] && FCB="$FCB FC_BIN=/tmp/freeciv-inicio-t/fc"
timeout 1800 "$SSH" "flock /tmp/tablet-teste.lock timeout 240 sh -c '$FCB sh /tmp/freeciv-inicio-t/freeciv-inicio.sh' 3>&- 9>&-" | tee /tmp/freeciv-inicio.out
D="$PROJ/logs/freeciv-inicio-$(date +%Y%m%d-%H%M%S)"; mkdir -p "$D"; cp /tmp/freeciv-inicio.out "$D/resultado.txt"
timeout 90 "$SSH" 'cd /tmp && tar cf - freeciv-inicio' | tar xf - -C "$D"
echo "relatório: $D"
