#!/usr/bin/env bash
# teste-notas-tarefas-tablet.sh [notas|tarefas|senhas|tudo] (21/12/2026, C1/C2/C16 do docs/28) — teste automático do Brisa Notas
# e do Brisa Tarefas NO TABLET, ao vivo de /tmp (Fluxo 1: nada gravado em /usr nem na NAND; os dados do teste ficam em
# /tmp/<app>-teste/dados, nada em /root/Notas ou /root/Tarefas).
#   - compila app + teste com o toolchain do Buildroot e copia para /tmp/brisa-c1c2 no tablet (md5 conferido);
#   - catálogos en em /tmp/brisa-c1c2/idiomas (ESTACAO_IDIOMAS) para o passo do idioma;
#   - roda sob a trava /tmp/tablet-teste.lock, com prazo, em segundo plano (sobrevive a queda do SSH);
#   - traz relatórios e capturas para logs/teste-<app>-tablet-AAAAMMDD-HHMM/.
# O toque é o virtual (uinput, como o brisa-texto-teste); o giro para retrato usa o gira-tela e volta à orientação salva.
main() {
set -e
QUAL=${1:-tudo}; APPS="notas tarefas senhas"; [ "$QUAL" = tudo ] || APPS="$*"
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"; PKG="$PROJ/buildroot-ext/package"
O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d); CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
F=(-std=gnu99 -O2 -Wall -Wno-format-truncation "-I$PKG/comum")
for a in $APPS; do
  if [ $a = senhas ]; then   # C16 (21/12): + kdbx.c, OpenSSL 3.2 (Argon2), expat, zlib
    $CC "${F[@]}" -o $T/$a "$PKG/brisa-$a/src/$a.c" "$PKG/brisa-$a/src/kdbx.c" $($PC --cflags --libs cairo cairo-xlib x11 libcrypto expat zlib) -lm
  else $CC "${F[@]}" -o $T/$a "$PKG/brisa-$a/src/$a.c" $($PC --cflags --libs cairo cairo-xlib x11) -lm; fi
  $CC "${F[@]}" -o $T/$a-teste "$PKG/brisa-$a/src/$a-teste.c" $($PC --cflags --libs cairo x11 xtst xi) -lm
done
mkdir -p $T/idiomas/en; cp "$PKG/comum/idiomas/en.txt" $T/idiomas/en/comum.txt
for a in notas tarefas senhas; do cp "$PKG/brisa-$a/idiomas/en.txt" $T/idiomas/en/$a.txt; done
( cd $T && tar cf brisa-c1c2.tar $(for a in $APPS; do echo $a $a-teste; done) idiomas )
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/brisa-c1c2.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/brisa-c1c2; mkdir -p /tmp/brisa-c1c2; cat > /tmp/brisa-c1c2/b.tar' < $T/brisa-c1c2.tar
  [ "$(ss 'md5sum < /tmp/brisa-c1c2/b.tar' | cut -d' ' -f1)" = "$m" ] && break
  echo "cópia não confere (md5), de novo"
done
rm -rf $T
CMD="cd /tmp/brisa-c1c2 && tar xf b.tar && rm -f b.tar; for a in $APPS; do DISPLAY=:0 ESTACAO_IDIOMAS=/tmp/brisa-c1c2/idiomas NOTAS_BIN=/tmp/brisa-c1c2/notas TAREFAS_BIN=/tmp/brisa-c1c2/tarefas SENHAS_BIN=/tmp/brisa-c1c2/senhas timeout 900 /tmp/brisa-c1c2/\$a-teste; done"
ss "[ -f /tmp/brisa-c1c2.pid ] && kill -0 \$(cat /tmp/brisa-c1c2.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock sh -c '$CMD' > /tmp/brisa-c1c2.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/brisa-c1c2.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/brisa-c1c2.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.c1c2-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.c1c2-estado" && break
  timeout 60 "$SSH" 'tail -1 /tmp/brisa-c1c2.out' 2>/dev/null || true
done
L="$PROJ/logs/teste-notas-tarefas-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
LST="brisa-c1c2.out"; for a in $APPS; do LST="$LST $a-teste.txt $a-teste"; done
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/brisa-c1c2-rel.tar $LST 2>/dev/null; md5sum < /tmp/brisa-c1c2-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/brisa-c1c2-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar" "$L/.md5"
# ninguém nosso pode ter ficado com a trava (gira-tela religava o brisa-texto herdando o fd; 21/12)
echo "== quem segura /tmp/tablet-teste.lock:"; ss 'for d in /proc/[0-9]*; do ls -l $d/fd 2>/dev/null | grep -q tablet-teste.lock && echo "${d#/proc/} $(cat $d/comm)"; done; echo fim' || true
for a in $APPS; do echo "== $a"; grep -E "FALHOU|PULADO|RESUMO" "$L/$a-teste.txt" || true; done
echo "relatórios: $L"
}
main "$@"; exit
