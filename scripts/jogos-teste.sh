#!/usr/bin/env bash
# jogos-teste.sh (20/12/2026) — roda o teste automatizado dos jogos no tablet, de /tmp (nada gravado no sistema).
#   scripts/jogos-teste.sh [jogo ...]        (padrão: todos)
# Compila tela-foto e toque-virtual (scripts/testes/jogos), copia para /tmp/jogos-teste-bin no tablet, roda o
# jogos-teste em segundo plano (sobrevive a queda do SSH), espera e traz o relatório e as fotos para
# logs/jogos-teste-AAAAMMDD-HHMM/.
# Trava /tmp/tablet-teste.lock (flock): outras frentes que testam no tablet esperam a vez (e vice-versa).
# A rodada só começa com o tablet sem toque por 5 s (senão espera 2 min).
# (tudo dentro de main: o bash lê o arquivo inteiro antes de rodar, então editar o script durante uma rodada não quebra)
main() {
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; S="$PROJ/scripts/testes/jogos"; SSH="$PROJ/scripts/ssh-tablet.sh"
O=~/build/ainol-a13/br-out-weston; T=$(mktemp -d)
export PKG_CONFIG_SYSROOT_DIR=$O/staging PKG_CONFIG_LIBDIR=$O/staging/usr/lib/pkgconfig:$O/staging/usr/share/pkgconfig
CC=$O/host/bin/arm-linux-gcc
$CC -std=gnu99 -O2 -Wall -o $T/toque-virtual "$S/toque-virtual.c" $(pkg-config --cflags --libs x11 xi) -lm
$CC -std=gnu99 -O2 -Wall -o $T/tela-foto "$S/tela-foto.c" $(pkg-config --cflags --libs x11 cairo)
cp "$S/jogos-teste" "$S/corsixth-dentro.sh" "$S/corsix-toque.lua" "$S/vcmi-dentro.sh" "$S/devilutionx-dentro.sh" $T/
# SOBREPOE="arq1 arq2": versões de teste (lançadores, wrappers) copiadas para /tmp/jogos-teste-bin, que vem antes
# no PATH do jogos-teste (iteração ao vivo sem mexer no sistema)
for f in $SOBREPOE; do cp "$f" $T/; done
# Wi-Fi fraco (20/12): cada SSH com retentativas; cópias conferidas por md5
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
ss 'rm -rf /tmp/jogos-teste-bin; mkdir -p /tmp/jogos-teste-bin'
for f in toque-virtual tela-foto jogos-teste corsixth-dentro.sh corsix-toque.lua vcmi-dentro.sh devilutionx-dentro.sh $(for f in $SOBREPOE; do basename "$f"; done); do
  m=$(md5sum < $T/$f | cut -d' ' -f1)
  for i in 1 2 3 4 5; do
    ss "cat > /tmp/jogos-teste-bin/$f && chmod +x /tmp/jogos-teste-bin/$f" < $T/$f
    [ "$(ss "md5sum < /tmp/jogos-teste-bin/$f" | cut -d' ' -f1)" = "$m" ] && break
    echo "cópia de $f não confere (md5), de novo"
  done
done
rm -rf $T
ss "[ -f /tmp/jogos-teste.pid ] && kill -0 \$(cat /tmp/jogos-teste.pid) 2>/dev/null && { echo 'jogos-teste já está rodando'; exit 1; }; rm -rf /tmp/jogos-teste; setsid nohup flock /tmp/tablet-teste.lock /tmp/jogos-teste-bin/jogos-teste $* > /tmp/jogos-teste.out 2>&1 < /dev/null & echo \$! > /tmp/jogos-teste.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/jogos-teste.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.jogos-teste-estado" 2>/dev/null || continue   # SSH caiu: tenta de novo
  grep -q fim "$PROJ/logs/.jogos-teste-estado" && break
  timeout 60 "$SSH" 'tail -1 /tmp/jogos-teste.txt' 2>/dev/null || true
done
L="$PROJ/logs/jogos-teste-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
for i in 1 2 3 4 5 6; do   # relatório: tar + md5 (Wi-Fi fraco)
  ss 'cd /tmp && tar cf /tmp/jogos-teste.tar jogos-teste.txt jogos-teste.out jogos-teste && md5sum < /tmp/jogos-teste.tar' > "$L/.md5" || continue
  ss 'cat /tmp/jogos-teste.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
  echo "relatório veio corrompido (md5), de novo"
done
tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar" "$L/.md5"
rm -f "$L"/jogos-teste/*/f.png
echo "relatório: $L/jogos-teste.txt"; grep -A20 '^RESUMO' "$L/jogos-teste.txt"
}
main "$@"; exit
