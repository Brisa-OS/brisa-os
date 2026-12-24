#!/usr/bin/env bash
# amostra-cpu.sh (21/12/2026, roda no PC): "profiler do pobre" para um processo do tablet. Prende o processo N vezes
# com o gdbserver (/tmp/gdbserver no tablet; vem do toolchain: host/opt/ext-toolchain/.../debug-root/usr/bin/gdbserver),
# pega o backtrace pelo arm-linux-gdb do PC (símbolos do binário do build) e solta. Túnel SSH, sem porta nova na rede.
# Uso: amostra-cpu.sh PID BINARIO_COM_SIMBOLOS [N=20] [INTERVALO=2] > saida.txt
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"; O=~/build/ainol-a13/br-out-weston
PID=$1; BIN=$2; N=${3:-20}; INT=${4:-2}; IP=$(cat "$PROJ/logs/ip-tablet.txt"); PORTA=23456
SSHO=(-o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=10)
ssh "${SSHO[@]}" -f -N -L $PORTA:127.0.0.1:2345 root@"$IP"; TUNEL=$(pgrep -n -f "L $PORTA:127.0.0.1:2345")
trap 'kill $TUNEL 2>/dev/null' EXIT
for k in $(seq 1 "$N"); do
  ssh "${SSHO[@]}" root@"$IP" "setsid /tmp/gdbserver --once --attach 127.0.0.1:2345 $PID > /tmp/gdbserver.log 2>&1 < /dev/null &" ; sleep 1
  echo "=== amostra $k"
  timeout 60 $O/host/bin/arm-linux-gdb -q -batch -nx -ex "set sysroot $O/staging" -ex "set solib-search-path $O/staging/usr/lib:$O/staging/lib" \
    -ex "file $BIN" -ex "target remote 127.0.0.1:$PORTA" -ex "bt 25" -ex "detach" 2>&1 | grep -E '^#[0-9]+' | cut -c1-200
  sleep "$INT"
done
