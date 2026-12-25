#!/usr/bin/env bash
# teste-menu-tablet.sh — teste automático do Menu iniciar 3.0/3.1 NO TABLET (22/12/2026; 3.1 em 24/12), ao vivo de /tmp (Fluxo 1: nada gravado
# em /usr nem na NAND). A área do teste fica em /tmp/menu-teste-area (cópia dos .desktop, recentes e registro do que abriria).
#   - compila menu-iniciar + menu-teste com o toolchain do Buildroot e copia para /tmp/brisa-menu3 (md5 conferido);
#   - compara o tempo de abrir com o /usr/bin/menu-iniciar da imagem (MENU_ANTIGO) e abre a Calculadora de verdade (MENU_REAL=1);
#   - MENU_BIN_TABLET=/usr/bin/menu-iniciar MENU_ANTIGO_TABLET=<binário de antes em /tmp>: teste novo contra o menu da imagem;
#   - USA_IMAGEM=1: não copia nada, roda o /usr/bin/menu-teste da imagem contra o /usr/bin/menu-iniciar (depois do 18);
#   - roda sob a trava /tmp/tablet-teste.lock, com prazo, em segundo plano (sobrevive a queda do SSH), fds fechados;
#   - traz relatório e capturas para logs/teste-menu-tablet-AAAAMMDD-HHMM/.
main() {
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"; PKG="$PROJ/buildroot-ext/package"
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
D=/tmp/brisa-menu3
if [ "${USA_IMAGEM:-0}" = 1 ]; then
  CMD="DISPLAY=:0 MENU_REAL=1 timeout 1200 menu-teste"
else
  O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d); CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
  F=(-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function "-I$PKG/comum")
  $CC "${F[@]}" -o $T/menu-iniciar "$PKG/menu-iniciar/src/menu-iniciar.c" $($PC --cflags --libs cairo cairo-xlib x11) -lm
  $CC "${F[@]}" -o $T/menu-teste "$PKG/menu-iniciar/src/menu-teste.c" $($PC --cflags --libs cairo x11 xtst xi) -lm
  mkdir -p $T/idiomas/en; cp "$PKG/comum/idiomas/en.txt" $T/idiomas/en/comum.txt; cp "$PKG/menu-iniciar/idiomas/en.txt" $T/idiomas/en/menu-iniciar.txt
  ( cd $T && tar cf b.tar menu-iniciar menu-teste idiomas )
  m=$(md5sum < $T/b.tar | cut -d' ' -f1)
  for i in 1 2 3 4 5; do
    ss "mkdir -p $D && cat > $D/b.tar" < $T/b.tar
    [ "$(ss "md5sum < $D/b.tar" | cut -d' ' -f1)" = "$m" ] && break
    echo "cópia não confere (md5), de novo"
  done
  CMD="cd $D && tar xf b.tar && DISPLAY=:0 ESTACAO_IDIOMAS=$D/idiomas MENU_BIN=${MENU_BIN_TABLET:-$D/menu-iniciar} MENU_ANTIGO=${MENU_ANTIGO_TABLET-/usr/bin/menu-iniciar} MENU_REAL=1 timeout 1200 $D/menu-teste"
fi
ss "[ -f /tmp/brisa-menu3.pid ] && kill -0 \$(cat /tmp/brisa-menu3.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock timeout 3600 sh -c '$CMD' > /tmp/brisa-menu3.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/brisa-menu3.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/brisa-menu3.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.menu3-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.menu3-estado" && break
  timeout 60 "$SSH" 'tail -1 /tmp/menu-teste.txt' 2>/dev/null || true
done
L="$PROJ/logs/teste-menu-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/brisa-menu3-rel.tar brisa-menu3.out menu-teste.txt menu-teste 2>/dev/null; md5sum < /tmp/brisa-menu3-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/brisa-menu3-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L"; rm -f "$L/r.tar" "$L/.md5"
echo "== quem segura /tmp/tablet-teste.lock:"; ss 'for d in /proc/[0-9]*; do ls -l $d/fd 2>/dev/null | grep -q tablet-teste.lock && echo "${d#/proc/} $(cat $d/comm)"; done; echo fim' || true
# 24/12: no fim, o tablet volta à Completa e ao volume 25 (pedido do coordenador; o teste não troca a interface, mas garante)
ss 'grep -q "^interface=completa" /mnt/sd/estacao.conf || brisa-interface trocar completa >/dev/null 2>&1; volume 25 >/dev/null 2>&1; grep "^interface" /mnt/sd/estacao.conf; volume' || true
grep -E "TEMPO|FALHOU|PULADO|RESUMO" "$L/menu-teste.txt" || true
echo "relatórios: $L"
}
main "$@"; exit
