#!/usr/bin/env bash
# teste-alfa-beta-tablet.sh [chave qr gravador tempo radio noticias livros] (22/12/2026) — rodada "apps da loja alfa → beta"
# NO TABLET, de /tmp/ab22 (Fluxo 1: nada em /usr). Compila com o toolchain do Buildroot os apps mudados e os testes, copia
# (tar + md5), e roda tudo em segundo plano (sobrevive à queda do SSH) com a trava DENTRO do prazo (docs/30):
#   flock /tmp/tablet-teste.lock timeout 3000 sh /tmp/ab22/roda.sh …
# Relatórios /tmp/<teste>-teste.txt → logs/teste-alfa-beta-tablet-AAAAMMDD-HHMM/. Som a 25% no fim.
# GRAVADOR_REAL=1 (padrão aqui): o G15 toca um tom no alto-falante e grava pelo microfone de verdade.
main() {
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; P="$PROJ/buildroot-ext/package"; SSH="$PROJ/scripts/ssh-tablet.sh"
O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d)
S0=$(mktemp -d); ln -s "$P" $S0/pkg; ln -s "$PROJ/projetos" $S0/proj; P=$S0/pkg   # caminhos sem espaço para o compilador
export PKG_CONFIG_SYSROOT_DIR=$O/staging PKG_CONFIG_LIBDIR=$O/staging/usr/lib/pkgconfig:$O/staging/usr/share/pkgconfig
CC="$O/host/bin/arm-linux-gcc -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$P/comum"
X="cairo cairo-xlib x11"; XT="cairo x11 xtst xi"
TESTES="${*:-chave qr gravador tempo radio noticias livros}"
pc() { pkg-config --cflags --libs "$@"; }
for t in $TESTES; do case $t in
  chave)
    for a in vpn-fortinet backup-nas ponte arquivos; do $CC -o $T/$a $P/$a/src/$a.c $(pc $X) -lm; done
    $CC -o $T/configuracoes $P/configuracoes/src/configuracoes.c $(pc $X imlib2) -lm
    $CC -o $T/vnc $S0/proj/brisa-vnc/cliente/vnc.c $(pc $X libvncclient) -lm
    $CC -o $T/chave-teste $P/brisa-senhas/src/chave-teste.c $(pc $XT) -lm ;;
  qr) $CC -o $T/qr $P/brisa-qr/src/qr.c $(pc $X libqrencode libcrypto) -lm; $CC -o $T/qr-teste $P/brisa-qr/src/qr-teste.c $(pc $XT libqrencode libcrypto) -lm ;;
  gravador) $CC -o $T/gravador $P/brisa-gravador/src/gravador.c $(pc $X alsa vorbisenc vorbisfile vorbis ogg) -lm; $CC -o $T/gravador-teste $P/brisa-gravador/src/gravador-teste.c $(pc $XT) -lm ;;
  tempo|radio|noticias) $CC -o $T/$t $P/brisa-$t/src/$t.c $(pc $X) -lm; $CC -o $T/$t-teste $P/brisa-$t/src/$t-teste.c $(pc $XT) -lm ;;
  freeciv)   # jogo de verdade (freeciv-dentro.sh) com o freeciv-sdl2 de teste (FC_BIN), patches 0005/0006
    J="$PROJ/scripts/testes/jogos"
    $CC -o $T/toque-virtual "$J/toque-virtual.c" $(pc x11 xi) -lm; $CC -o $T/tela-foto "$J/tela-foto.c" $(pc x11 cairo)
    cp "$J/freeciv-dentro.sh" $T/; mkdir -p $T/fc; cp "${FC_TESTE:-/tmp/brisa-fc/arvore/build/freeciv-sdl2}" $T/fc/freeciv-sdl2 ;;
  livros) $CC -o $T/livros $P/brisa-livros/src/livros.c $(pc $X) -lmupdf -lm; $CC -o $T/livros-teste $P/brisa-livros/src/livros-teste.c $(pc $XT) -lm ;;
esac; done
# catálogos de idioma (en) para os passos de idioma
mkdir -p $T/idiomas/en; cp $P/comum/idiomas/en.txt $T/idiomas/en/comum.txt
for a in qr:brisa-qr gravador:brisa-gravador tempo:brisa-tempo radio:brisa-radio noticias:brisa-noticias livros:brisa-livros; do
  [ -f $P/${a#*:}/idiomas/en.txt ] && cp $P/${a#*:}/idiomas/en.txt $T/idiomas/en/${a%%:*}.txt; done
cat > $T/roda.sh <<'EOS'
#!/bin/sh
# roda no tablet, já com a trava; prazo de cada teste com timeout
B=/tmp/ab22; cd /
export DISPLAY=:0 ESTACAO_IDIOMAS=$B/idiomas
gpu() { dmesg | grep -c "job timeout"; }
echo "GPU antes: $(gpu) job timeout"
amixer -q sset 'Power Amplifier' 25% 2>/dev/null
for t in "$@"; do
  echo "== $t $(date +%H:%M:%S)"
  case $t in
    chave) CHAVE_DIR=$B timeout 1500 $B/chave-teste > /dev/null 2>&1 ;;
    qr) QR_BIN=$B/qr timeout 900 $B/qr-teste > /dev/null 2>&1 ;;
    gravador) GRAVADOR_REAL=1 GRAVADOR_BIN=$B/gravador timeout 900 $B/gravador-teste > /dev/null 2>&1 ;;
    tempo) TEMPO_BIN=$B/tempo PATH=$B:$PATH timeout 900 $B/tempo-teste > /dev/null 2>&1 ;;
    radio) RADIO_BIN=$B/radio PATH=$B:$PATH timeout 1200 $B/radio-teste > /dev/null 2>&1 ;;
    noticias) NOTICIAS_BIN=$B/noticias PATH=$B:$PATH timeout 900 $B/noticias-teste > /dev/null 2>&1 ;;
    livros) LIVROS_BIN=$B/livros timeout 1500 $B/livros-teste > /dev/null 2>&1 ;;
    freeciv) FC_BIN=$B/fc timeout 1500 sh $B/freeciv-dentro.sh > /tmp/freeciv-teste.txt 2>&1 ;;
  esac
  grep -aE "FALHOU|RESUMO|RESULTADO" /tmp/$t-teste.txt 2>/dev/null || echo "(sem relatório)"
done
amixer -q sset 'Power Amplifier' 25% 2>/dev/null
echo "GPU depois: $(gpu) job timeout"
EOS
( cd $T && tar cf ../ab22.tar . ) ; mv $T/../ab22.tar $T/b.tar
ss() { local i; for i in 1 2 3 4 5 6; do timeout 120 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/b.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/ab22; mkdir -p /tmp/ab22; cat > /tmp/ab22/b.tar' < $T/b.tar
  [ "$(ss 'md5sum < /tmp/ab22/b.tar' | cut -d' ' -f1)" = "$m" ] && break
done
rm -rf $T $S0
ss "cd /tmp/ab22 && tar xf b.tar && rm -f b.tar && chmod +x roda.sh; [ -f /tmp/ab22.pid ] && kill -0 \$(cat /tmp/ab22.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock timeout 5000 sh /tmp/ab22/roda.sh $TESTES > /tmp/ab22.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/ab22.pid; echo iniciado"
while sleep 30; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/ab22.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.ab22-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.ab22-estado" && break
done
D="$PROJ/logs/teste-alfa-beta-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$D"
L=""; for t in $TESTES; do L="$L $t-teste.txt $t-teste"; done; L="$L freeciv-dentro"
ss "cd /tmp && tar cf - ab22.out $L 2>/dev/null" > "$D/r.tar" || true; tar xf "$D/r.tar" -C "$D" 2>/dev/null; rm -f "$D/r.tar"
cat "$D/ab22.out"; echo "relatório: $D"
}
main "$@"; exit
