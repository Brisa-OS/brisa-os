#!/usr/bin/env bash
# teste-energia-tablet.sh — energia-teste (Configurações 2.2 → Energia e bateria, 23/12/2026) NO TABLET, ao vivo de /tmp
# (Fluxo 1: nada em /usr nem na NAND). Compila configuracoes + energia-teste com o toolchain do Buildroot no servidor, copia
# para /tmp/energia no tablet junto com o guarda-bateria novo e roda sob a trava /tmp/tablet-teste.lock, com prazo.
# A bateria do teste é de mentira (pasta do teste); o estacao.conf volta como estava (passo E18).
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-energia
L=$PROJ/logs/teste-energia-tablet; mkdir -p "$L"
rsync -a --delete "$PROJ/buildroot-ext/package/comum" "$PROJ/buildroot-ext/package/configuracoes" "$PROJ/buildroot-ext/package/carga" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-energia
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
mkdir -p arm; F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-misleading-indentation -Icomum"
$CC $F -o arm/configuracoes configuracoes/src/configuracoes.c $($PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm
$CC $F -o arm/energia-teste configuracoes/src/energia-teste.c $($PC --cflags --libs cairo x11 xtst xi) -lm
cp carga/src/guarda-bateria arm/
EOS
scp -q "$SRV:$R/arm/configuracoes" "$SRV:$R/arm/energia-teste" "$SRV:$R/arm/guarda-bateria" "$L/"
T="$PROJ/scripts/ssh-tablet.sh"
"$T" 'mkdir -p /tmp/energia'
for b in configuracoes energia-teste guarda-bateria; do "$T" "cat > /tmp/energia/$b && chmod +x /tmp/energia/$b" < "$L/$b"; done
"$T" 'pidof configuracoes >/dev/null && killall configuracoes; sleep 1
if dmesg | grep -qE "lima.*(job timeout|page fault)"; then echo "GPU lima com erro: não roda"; exit 3; fi
DISPLAY=:0 xdotool getdisplaygeometry || { echo "X não responde"; exit 3; }
timeout 900 flock /tmp/tablet-teste.lock sh -c "DISPLAY=:0 CONF_BIN=/tmp/energia/configuracoes GB_BIN=/tmp/energia/guarda-bateria timeout 600 /tmp/energia/energia-teste > /dev/null 2>&1" 3>&- 9>&-
grep -E "FALHOU|RESUMO" /tmp/energia-teste.txt' | tee "$L/resumo.txt"
"$T" 'cat /tmp/energia-teste.txt' > "$L/relatorio.txt" || true
