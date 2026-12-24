#!/usr/bin/env bash
# volume-alarme-tablet.sh — volume-alarme-teste.sh (SI1/SI4, 23/12) NO TABLET, rodada curta: binários de teste em /tmp/va
# (relogio, despertador, volume, S96audio + teclas/lançador/Configurações/brisa-classica só para conferir o V6; nada do
# sistema é trocado). Uma trava (/tmp/tablet-teste.lock), prazo por dentro, som baixo (5–10%), volta a 25% no fim.
# Sem o "daqui a 1 min" (VIVO=0): a tela do alarme apareceria por mais de 1 min sobre o app do Alan.
# Relatório: logs/teste-volume-alarme/tablet.txt.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SSH="$PROJ/scripts/ssh-tablet.sh"; OUT="$PROJ/logs/teste-volume-alarme/tablet.txt"; mkdir -p "${OUT%/*}"
O=${O:-$HOME/build/ainol-a13/br-out-weston}; ln -sfn "$PROJ/buildroot-ext/package" /tmp/va-pkg; P=/tmp/va-pkg
OV="$PROJ/buildroot-ext/board/ainol-novo7/rootfs_overlay"
CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I$P/comum"
D=/tmp/va-tablet; rm -rf $D; mkdir -p $D
$CC $F -o $D/relogio $P/relogio/src/relogio.c $($PC --cflags --libs cairo cairo-xlib x11) -lm || exit 1
$CC $F -o $D/despertador $P/relogio/src/despertador.c || exit 1
$CC $F -o $D/teclas $P/teclas/src/teclas.c || exit 1
for x in lancador/src/lancador configuracoes/src/configuracoes brisa-interfaces/src/brisa-classica; do
  $CC $F -o $D/${x##*/} $P/$x.c $($PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm || exit 1
done
cp "$OV/etc/init.d/S96audio" "$OV/usr/bin/volume" "$PROJ/scripts/testes/sistema/volume-alarme-teste.sh" $D/
tar -C $D -cf - . | timeout 60 "$SSH" 'rm -rf /tmp/va; mkdir /tmp/va; cd /tmp/va && tar xf - && chmod +x *'
timeout 300 "$SSH" "flock /tmp/tablet-teste.lock timeout 150 env DISPLAY=:0 B=/tmp/va VIVO=0 sh /tmp/va/volume-alarme-teste.sh 3>&- 9>&- < /dev/null > /tmp/va.out 2>&1; cat /tmp/va.out; echo '-- registro do último toque:'; tail -5 /tmp/volume-alarme-teste/toque.log; echo \"volume agora: \$(amixer get 'Power Amplifier' | sed -n 's/.*\[\([0-9]*\)%\].*/\1/p' | head -1)%, relogio: \$(pidof relogio), aplay: \$(pidof aplay)\"" > "$OUT" 2>&1
cat "$OUT"
