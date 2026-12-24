#!/usr/bin/env bash
# teste-info-tablet.sh [tempo radio noticias conversor] (21/12/2026, C3/C9/C10/C11 do docs/28, docs/33) — teste automático
# dos apps do Brisa Info NO TABLET, ao vivo de /tmp (Fluxo 1: nada gravado em /usr nem na NAND; cache do teste em
# /tmp/<app>-teste/cache). Base: teste-notas-tarefas-tablet.sh. Usa o servidor de verdade (/mnt/sd/info.conf).
# Antes de começar confere o X (janela raiz) e a GPU (lima sem "job timeout"/"page fault" no dmesg). Som: o
# radio-teste põe o volume em 25% (pedido do Alan).
#   - compila app + teste com o toolchain do Buildroot e copia para /tmp/brisa-info no tablet (md5 conferido);
#   - catálogos en em /tmp/brisa-info/idiomas (ESTACAO_IDIOMAS) para o passo do idioma;
#   - roda sob a trava /tmp/tablet-teste.lock, com prazo, em segundo plano (sobrevive a queda do SSH);
#   - traz relatórios e capturas para logs/teste-<app>-tablet-AAAAMMDD-HHMM/.
# O toque é o virtual (uinput, como o brisa-texto-teste); o giro para retrato usa o gira-tela e volta à orientação salva.
main() {
set -e
APPS="${*:-tempo radio noticias conversor}"
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"; PKG="$PROJ/buildroot-ext/package"
O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d); CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
F=(-std=gnu99 -O2 -Wall -Wno-format-truncation "-I$PKG/comum")
for a in $APPS; do
  $CC "${F[@]}" -o $T/$a "$PKG/brisa-$a/src/$a.c" $($PC --cflags --libs cairo cairo-xlib x11) -lm
  $CC "${F[@]}" -Wno-unused-function -o $T/$a-teste "$PKG/brisa-$a/src/$a-teste.c" $($PC --cflags --libs cairo x11 xtst xi) -lm
done
mkdir -p $T/idiomas/en; cp "$PKG/comum/idiomas/en.txt" $T/idiomas/en/comum.txt
for a in $APPS; do cp "$PKG/brisa-$a/idiomas/en.txt" $T/idiomas/en/$a.txt; done
( cd $T && tar cf brisa-info.tar $(for a in $APPS; do echo $a $a-teste; done) idiomas )
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/brisa-info.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/brisa-info; mkdir -p /tmp/brisa-info; cat > /tmp/brisa-info/b.tar' < $T/brisa-info.tar
  [ "$(ss 'md5sum < /tmp/brisa-info/b.tar' | cut -d' ' -f1)" = "$m" ] && break
  echo "cópia não confere (md5), de novo"
done
rm -rf $T
CMD="cd /tmp/brisa-info && tar xf b.tar && rm -f b.tar; if dmesg | grep -qE \"lima.*(job timeout|page fault)\"; then echo GPU lima com erro no dmesg, teste não roda; exit 3; fi; DISPLAY=:0 xdotool getdisplaygeometry || { echo X não responde; exit 3; }; for a in $APPS; do DISPLAY=:0 ESTACAO_IDIOMAS=/tmp/brisa-info/idiomas TEMPO_BIN=/tmp/brisa-info/tempo RADIO_BIN=/tmp/brisa-info/radio NOTICIAS_BIN=/tmp/brisa-info/noticias CONVERSOR_BIN=/tmp/brisa-info/conversor timeout 1200 /tmp/brisa-info/\$a-teste; done"
ss "[ -f /tmp/brisa-info.pid ] && kill -0 \$(cat /tmp/brisa-info.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock sh -c '$CMD' > /tmp/brisa-info.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/brisa-info.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/brisa-info.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.info-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.info-estado" && break
  timeout 60 "$SSH" 'tail -1 /tmp/brisa-info.out' 2>/dev/null || true
done
L="$PROJ/logs/teste-info-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
LST="brisa-info.out"; for a in $APPS; do LST="$LST $a-teste.txt $a-teste"; done
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/brisa-info-rel.tar $LST 2>/dev/null; md5sum < /tmp/brisa-info-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/brisa-info-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar" "$L/.md5"
# ninguém nosso pode ter ficado com a trava (gira-tela religava o brisa-texto herdando o fd; 21/12)
echo "== quem segura /tmp/tablet-teste.lock:"; ss 'for d in /proc/[0-9]*; do ls -l $d/fd 2>/dev/null | grep -q tablet-teste.lock && echo "${d#/proc/} $(cat $d/comm)"; done; echo fim' || true
for a in $APPS; do echo "== $a"; grep -E "FALHOU|PULADO|RESUMO" "$L/$a-teste.txt" || true; done
echo "relatórios: $L"
}
main "$@"; exit
