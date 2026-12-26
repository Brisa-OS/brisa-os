#!/usr/bin/env bash
# casca-toque-tablet.sh [cascas] — casca-toque-teste NO TABLET (24/12/2026), ao vivo de /tmp (Fluxo 1: nada em /usr nem na NAND).
# Compila lancador, brisa-classica e casca-toque-teste com o toolchain do Buildroot no servidor; no tablet, sob a trava
# /tmp/tablet-teste.lock e com prazo: congela o laço da casca do brisa-sessao (SIGSTOP), encerra a casca da imagem, roda o
# teste com cada casca de /tmp e devolve (SIGCONT: o laço sobe a casca da imagem de novo em ~2 s).
#   USA_IMAGEM=1: usa /usr/bin/lancador, /usr/bin/brisa-classica e /usr/bin/casca-toque-teste (depois do 18).
# cascas = lancador classica (padrão). Relatórios em logs/teste-casca-toque-tablet/.
set -euo pipefail
QUAIS=${1:-"lancador classica"}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-casca-toque-arm
T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-casca-toque-tablet; mkdir -p "$L"
S=/tmp/casca-toque
if [ "${USA_IMAGEM:-0}" != 1 ]; then
  rsync -a --delete "$PROJ/buildroot-ext/package/comum" "$PROJ/buildroot-ext/package/lancador" "$PROJ/buildroot-ext/package/brisa-interfaces" "$SRV:$R/"
  ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-casca-toque-arm
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
mkdir -p arm; F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -Icomum"
$CC $F -o arm/lancador lancador/src/lancador.c $($PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm
$CC $F -o arm/brisa-classica brisa-interfaces/src/brisa-classica.c $($PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm
$CC $F -o arm/casca-toque-teste lancador/src/casca-toque-teste.c $($PC --cflags --libs cairo x11 xtst xi) -lm
tar -C arm -cf arm.tar lancador brisa-classica casca-toque-teste
EOS
  scp -q "$SRV:$R/arm.tar" "$L/arm.tar"
  "$T" "rm -rf $S; mkdir -p $S; cd $S && tar xf -" < "$L/arm.tar"
  LB=$S/lancador; CB=$S/brisa-classica; TB=$S/casca-toque-teste
else LB=/usr/bin/lancador; CB=/usr/bin/brisa-classica; TB=/usr/bin/casca-toque-teste; "$T" "mkdir -p $S"; fi
cat > "$L/roda.sh" <<EOS
#!/bin/sh
export DISPLAY=:0
if dmesg | grep -qE "lima.*(job timeout|page fault)"; then echo "GPU lima com erro: não roda"; exit 3; fi
xdotool getdisplaygeometry >/dev/null || { echo "X não responde"; exit 3; }
cp=\$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=\$(awk '/^PPid:/ {print \$2}' /proc/\$cp/status 2>/dev/null)
echo "== build \$(cat /etc/estacao-build), casca \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$cp, laço \$pai"
[ -n "\$pai" ] && kill -STOP \$pai; [ -n "\$cp" ] && kill \$cp 2>/dev/null; sleep 2
for c in $QUAIS; do
  B=$LB; [ \$c = lancador ] || B=$CB
  CONF_BIN=${CONF_BIN:-} CASCA=\$c CASCA_BIN=\$B timeout 300 $TB > $S/\$c.out 2>&1; cp /tmp/casca-toque-teste.txt $S/\$c.txt
  grep -E "FALHOU|RESUMO" $S/\$c.txt
done
[ -n "\$pai" ] && kill -CONT \$pai; sleep 4
echo "== fim; casca \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$(cat /tmp/brisa-casca.pid 2>/dev/null)"
EOS
"$T" "cat > $S/roda.sh" < "$L/roda.sh"
"$T" "timeout 900 flock /tmp/tablet-teste.lock sh $S/roda.sh 3>&- 9>&- < /dev/null > $S/roda.out 2>&1; cat $S/roda.out" | tee "$L/resumo.txt"
for c in $QUAIS; do "$T" "cat $S/$c.txt" > "$L/$c.txt" || true; done
