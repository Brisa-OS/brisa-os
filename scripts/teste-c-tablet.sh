#!/usr/bin/env bash
# teste-c-tablet.sh [avisos luz bloqueio contatos gravador | tudo] (21/12/2026, C6/C7/C8/C14/C15 do docs/28) — testes
# automáticos NO TABLET, ao vivo de /tmp/c-noite (Fluxo 1: nada em /usr nem na NAND; dados dos testes em /tmp/<app>-teste).
#   - compila apps + testes com o toolchain do Buildroot e copia para /tmp/c-noite (md5 conferido);
#   - roda sob a trava /tmp/tablet-teste.lock, com prazo, em segundo plano (sobrevive a queda do SSH), fds fechados;
#   - luz: LUZ_REAL=1 (passo L10 escreve na matriz de cor do display e devolve); gravador: GRAVADOR_REAL=1 (microfone
#     de verdade e toque pela placa com o volume em 25%); no fim o volume fica em 25% e nenhuma tela de PIN fica aberta;
#   - traz relatórios e capturas para logs/teste-c-tablet-AAAAMMDD-HHMM/.
main() {
set -e
QUAL=${1:-tudo}; APPS="avisos luz bloqueio contatos gravador"; [ "$QUAL" = tudo ] || APPS="$*"
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"; PKG="$PROJ/buildroot-ext/package"
O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d); CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
F=(-std=gnu99 -O2 -Wall -Wno-format-truncation "-I$PKG/comum")
X="cairo cairo-xlib x11"; XT="cairo x11 xtst xi"
$CC "${F[@]}" -o $T/avisos "$PKG/brisa-avisos/src/avisos.c" $($PC --cflags --libs $X) -lm
$CC "${F[@]}" -Wno-unused-function -o $T/avisos-teste "$PKG/brisa-avisos/src/avisos-teste.c" $($PC --cflags --libs $XT) -lm
cp "$PKG/brisa-avisos/src/aviso" $T/aviso
$CC "${F[@]}" -o $T/luz-noturna "$PKG/luz-noturna/src/luz-noturna.c" -lm
cp "$PKG/luz-noturna/src/luz-noturna-teste" $T/luz-noturna-teste
$CC "${F[@]}" -o $T/bloqueio-tela "$PKG/bloqueio-tela/src/bloqueio-tela.c" $($PC --cflags --libs $X) -lm
$CC "${F[@]}" -Wno-unused-function -o $T/bloqueio-teste "$PKG/bloqueio-tela/src/bloqueio-teste.c" $($PC --cflags --libs $XT) -lm
$CC "${F[@]}" -o $T/contatos "$PKG/brisa-contatos/src/contatos.c" $($PC --cflags --libs $X) -lm
$CC "${F[@]}" -Wno-unused-function -o $T/contatos-teste "$PKG/brisa-contatos/src/contatos-teste.c" $($PC --cflags --libs $XT) -lm
$CC "${F[@]}" -o $T/gravador "$PKG/brisa-gravador/src/gravador.c" $($PC --cflags --libs $X alsa vorbisenc vorbisfile vorbis ogg) -lm
$CC "${F[@]}" -Wno-unused-function -o $T/gravador-teste "$PKG/brisa-gravador/src/gravador-teste.c" $($PC --cflags --libs $XT) -lm
chmod +x $T/aviso $T/luz-noturna-teste
mkdir -p $T/idiomas/en; cp "$PKG/comum/idiomas/en.txt" $T/idiomas/en/comum.txt
cp "$PKG/brisa-avisos/idiomas/en.txt" $T/idiomas/en/avisos.txt; cp "$PKG/bloqueio-tela/idiomas/en.txt" $T/idiomas/en/bloqueio.txt
cp "$PKG/brisa-contatos/idiomas/en.txt" $T/idiomas/en/contatos.txt; cp "$PKG/brisa-gravador/idiomas/en.txt" $T/idiomas/en/gravador.txt
( cd $T && tar cf c-noite.tar avisos avisos-teste aviso luz-noturna luz-noturna-teste bloqueio-tela bloqueio-teste contatos contatos-teste gravador gravador-teste idiomas )
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/c-noite.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/c-noite; mkdir -p /tmp/c-noite; cat > /tmp/c-noite/b.tar' < $T/c-noite.tar
  [ "$(ss 'md5sum < /tmp/c-noite/b.tar' | cut -d' ' -f1)" = "$m" ] && break
  echo "cópia não confere (md5), de novo"
done
rm -rf $T
D=/tmp/c-noite
ENV="DISPLAY=:0 PATH=$D:\$PATH ESTACAO_IDIOMAS=$D/idiomas AVISOS_BIN=$D/avisos AVISO_BIN=$D/aviso LUZ_BIN=$D/luz-noturna LUZ_REAL=1 BLOQUEIO_BIN=$D/bloqueio-tela CONTATOS_BIN=$D/contatos GRAVADOR_BIN=$D/gravador GRAVADOR_REAL=1"
RUN=""
for a in $APPS; do
  case $a in luz) t=luz-noturna-teste ;; *) t=$a-teste ;; esac
  RUN="$RUN echo == $a; $ENV timeout 900 $D/$t; killall bloqueio-tela 2>/dev/null;"
done
CMD="cd $D && tar xf b.tar && rm -f b.tar; amixer -q sset 'Power Amplifier' 25%; $RUN amixer -q sset 'Power Amplifier' 25%; $D/luz-noturna desliga 2>/dev/null; true"
ss "[ -f /tmp/c-noite.pid ] && kill -0 \$(cat /tmp/c-noite.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup timeout 3600 flock /tmp/tablet-teste.lock sh -c \"$CMD\" > /tmp/c-noite.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/c-noite.pid; echo iniciado"
while sleep 30; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/c-noite.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.c-noite-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.c-noite-estado" && break
  timeout 60 "$SSH" 'tail -1 /tmp/c-noite.out' 2>/dev/null || true
done
L="$PROJ/logs/teste-c-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
LST="c-noite.out"; for a in $APPS; do case $a in luz) LST="$LST luz-teste.txt" ;; *) LST="$LST $a-teste.txt $a-teste" ;; esac; done
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/c-noite-rel.tar $LST 2>/dev/null; md5sum < /tmp/c-noite-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/c-noite-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar" "$L/.md5"
echo "== quem segura /tmp/tablet-teste.lock:"; ss 'for d in /proc/[0-9]*; do ls -l $d/fd 2>/dev/null | grep -q tablet-teste.lock && echo "${d#/proc/} $(cat $d/comm)"; done; pidof bloqueio-tela && echo "ATENÇÃO: tela de PIN aberta"; echo fim' || true
for a in $APPS; do case $a in luz) f=luz-teste.txt ;; *) f=$a-teste.txt ;; esac; echo "== $a"; grep -a -E "FALHOU|PULADO|RESUMO" "$L/$f" || true; done
echo "relatórios: $L"
}
main "$@"; exit
