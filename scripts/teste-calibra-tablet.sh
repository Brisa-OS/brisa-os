#!/usr/bin/env bash
# teste-calibra-tablet.sh — rodada do calibra-teste NO TABLET com binários de /tmp/calibra (Fluxo 1: nada em /usr).
# Compila no servidor (toolchain do Buildroot de /srv/build/br-out-weston), traz para o notebook, copia para o tablet e roda
# sob a trava (flock /tmp/tablet-teste.lock, com prazo). Duas passadas: paisagem e ROT=direita (alvos em retrato).
# SEGURANÇA: o calibrador calibra o dispositivo virtual do teste (brisa-teste-toque), nunca o silead_ts; CALIBRA_CONF e
# CALIBRA_LOG em /tmp. Antes e depois, a matriz do silead_ts e o md5 do /mnt/sd/calibracao-toque.conf são conferidos;
# se a matriz mudou, é restaurada com xinput. Uso: scripts/teste-calibra-tablet.sh [binarios-já-prontos]
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-calibra
L=$PROJ/logs/teste-calibra-tablet; mkdir -p "$L"
if [ "${1:-}" != binarios-já-prontos ]; then
  ssh "$SRV" "mkdir -p $R"
  rsync -a --delete "$PROJ/buildroot-ext/package/comum" "$PROJ/buildroot-ext/package/calibra-toque" "$SRV:$R/"
  ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-calibra
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
mkdir -p arm
F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Icomum"
$CC $F -o arm/calibra-toque calibra-toque/src/calibra-toque.c $($PC --cflags --libs cairo cairo-xlib x11 xi) -lm
$CC $F -o arm/calibra-teste calibra-toque/src/calibra-teste.c $($PC --cflags --libs cairo x11 xtst xi) -lm
EOS
  scp -q "$SRV:$R/arm/calibra-toque" "$SRV:$R/arm/calibra-teste" "$L/"
fi
T="$PROJ/scripts/ssh-tablet.sh"
"$T" 'mkdir -p /tmp/calibra'
"$T" "cat > /tmp/calibra/calibra-toque && chmod +x /tmp/calibra/calibra-toque" < "$L/calibra-toque"
"$T" "cat > /tmp/calibra/calibra-teste && chmod +x /tmp/calibra/calibra-teste" < "$L/calibra-teste"
"$T" 'cat > /tmp/calibra/roda.sh' <<'EOS'
#!/bin/sh
export DISPLAY=:0 PATH=/usr/sbin:/usr/bin:/sbin:/bin
B=/tmp/calibra
mat() { xinput list-props silead_ts | sed -n 's/.*libinput Calibration Matrix ([0-9]*):[[:space:]]*//p'; }
M0=$(mat); S0=$(md5sum /mnt/sd/calibracao-toque.conf 2>/dev/null | cut -d' ' -f1)
echo "antes: silead_ts [$M0] sd $S0"
for rot in normal direita; do
  rm -f /tmp/calibra-teste.txt
  ROT=$rot CALIBRA_BIN=$B/calibra-toque timeout 900 $B/calibra-teste > /dev/null 2>&1 3>&- 9>&-
  cp /tmp/calibra-teste.txt $B/relatorio-$rot.txt 2>/dev/null
  echo "== ROT=$rot"; grep -E "FALHOU|RESUMO" /tmp/calibra-teste.txt 2>/dev/null || echo "(sem relatório)"
done
M1=$(mat); S1=$(md5sum /mnt/sd/calibracao-toque.conf 2>/dev/null | cut -d' ' -f1)
if [ "$M1" != "$M0" ]; then
  echo "MATRIZ DO silead_ts MUDOU: [$M1] → restaurando"
  xinput set-prop silead_ts 'libinput Calibration Matrix' $(echo "$M0" | tr -d ',')
  echo "depois da restauração: [$(mat)]"
fi
echo "depois: silead_ts [$(mat)] sd $S1 ($( [ "$S0" = "$S1" ] && echo igual || echo MUDOU ))"
[ -e /tmp/calibrando ] && echo "ATENÇÃO: /tmp/calibrando ficou" || echo "/tmp/calibrando: não existe"
pidof calibra-toque > /dev/null && echo "ATENÇÃO: calibra-toque ainda rodando" || true
EOS
"$T" 'timeout 1500 flock /tmp/tablet-teste.lock sh /tmp/calibra/roda.sh 3>&- 9>&-' | tee "$L/resumo.txt"
for r in normal direita; do "$T" "cat /tmp/calibra/relatorio-$r.txt" > "$L/relatorio-$r.txt" 2>/dev/null || true; done
