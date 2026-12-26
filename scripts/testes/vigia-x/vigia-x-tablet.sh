#!/usr/bin/env bash
# vigia-x-tablet.sh [enviar] [fase…] — vigia-x (25/12/2026) ao vivo de /tmp/vx no tablet (Fluxo 1). "enviar" compila no
# servidor (toolchain do Buildroot) e manda o binário e o vigia-x-teste; cada fase roda sob a trava com prazo ≤ 120 s.
# Fases: repouso preso cancela standby atualizacao (ver o vigia-x-teste). Logs em logs/teste-vigia-x/.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"; T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-vigia-x; mkdir -p "$L"
SRC="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/buildroot-ext/package/carga/src"; O=/srv/build/br-out-weston
if [ "${1:-}" = enviar ]; then shift
  ssh admin@192.168.21.22 "cd '$SRC' && $O/host/bin/arm-linux-gcc -std=gnu99 -O2 -Wall -Wno-format-truncation -o /srv/build/brisa-cfg32/vigia-x vigia-x.c \$($O/host/bin/pkg-config --cflags --libs xcb)" || exit 1
  scp -q admin@192.168.21.22:/srv/build/brisa-cfg32/vigia-x "$L/vigia-x"
  timeout 30 "$T" "mkdir -p /tmp/vx; cat > /tmp/vx/vigia-x; chmod +x /tmp/vx/vigia-x" < "$L/vigia-x"
  timeout 30 "$T" "cat > /tmp/vx/vigia-x-teste; chmod +x /tmp/vx/vigia-x-teste" < "$PROJ/buildroot-ext/package/carga/src/vigia-x-teste"
  echo enviado
fi
for f in "$@"; do
  timeout 140 "$T" "VX_BIN=/tmp/vx/vigia-x timeout 135 flock /tmp/tablet-teste.lock timeout 125 /tmp/vx/vigia-x-teste $f 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- </dev/null >/dev/null 2>&1; cat /tmp/vigia-x-teste.txt; pidof X >/dev/null && kill -CONT \$(pidof X); rm -f /tmp/vigia-x-so-anota" | tee "$L/$f.txt"
done
