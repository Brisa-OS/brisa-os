#!/usr/bin/env bash
# hora-alarme-tablet.sh — rodada curta da parte AL (alarme: volume passageiro + laço contínuo) NO TABLET (23/12).
# Compila o relogio para ARM no servidor (toolchain do build), leva relogio + volume + o teste para /tmp/ha (nada do sistema
# é trocado), roda com a trava /tmp/tablet-teste.lock e prazo; som BAIXO (REL_VOLUME=10), volta a 25% no fim.
# Relatório: logs/teste-hora-alarme/tablet.txt.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-hora-alarme; SSH="$PROJ/scripts/ssh-tablet.sh"
OUT="$PROJ/logs/teste-hora-alarme/tablet.txt"; mkdir -p "${OUT%/*}"
PKG="$PROJ/buildroot-ext/package"; OV="$PROJ/buildroot-ext/board/ainol-novo7/rootfs_overlay"
ssh "$SRV" "mkdir -p $R/fontes $R/arm"
rsync -a --delete "$PKG/comum" "$PKG/relogio" "$SRV:$R/fontes/"
ssh "$SRV" "cd $R && O=/srv/build/br-out-weston && \$O/host/bin/arm-linux-gcc -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -Ifontes/comum \
  -o arm/relogio fontes/relogio/src/relogio.c \$(\$O/host/bin/pkg-config --cflags --libs cairo cairo-xlib x11) -lm" || exit 1
D=$(mktemp -d); scp -q "$SRV:$R/arm/relogio" "$D/"
cp "$OV/usr/bin/volume" "$PROJ/scripts/testes/hora-alarme/hora-alarme-teste.sh" "$D/"
tar -C "$D" -cf - . | timeout 60 "$SSH" 'rm -rf /tmp/ha; mkdir /tmp/ha; cd /tmp/ha && tar xf - && chmod +x *'
rm -rf "$D"
timeout 240 "$SSH" "timeout 200 flock /tmp/tablet-teste.lock timeout 150 env DISPLAY=:0 B=/tmp/ha PARTES=al REL_VOLUME=10 sh /tmp/ha/hora-alarme-teste.sh 3>&- 9>&- < /dev/null > /tmp/ha.out 2>&1; \
  cat /tmp/hora-alarme-teste.txt; echo '-- registro do último toque:'; tail -8 /tmp/hora-alarme-teste/toque.log; \
  amixer -c0 -q set 'Power Amplifier' 25%; echo \"volume agora: \$(amixer get 'Power Amplifier' | sed -n 's/.*\[\([0-9]*\)%\].*/\1/p' | head -1)% (arquivo \$(cat /root/.estacao/volume)), relogio de teste: \$(pidof relogio), aplay: \$(pidof aplay)\"" > "$OUT" 2>&1
cat "$OUT"
