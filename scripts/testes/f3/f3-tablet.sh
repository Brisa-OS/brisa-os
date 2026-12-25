#!/usr/bin/env bash
# f3-tablet.sh [casca|config|tudo] — F3 do docs/36 (24/12/2026) NO TABLET, ao vivo de /tmp (Fluxo 1: nada em /usr nem na NAND).
# Compila no servidor (toolchain do Buildroot) lancador, brisa-classica, configuracoes, casca-toque-teste e config-teste;
# no tablet, sob a trava /tmp/tablet-teste.lock e com prazo:
#   casca:  congela o laço da casca do brisa-sessao (SIGSTOP), encerra a casca da imagem, roda o casca-toque-teste com o
#           lançador e a Clássica de /tmp e devolve (SIGCONT);
#   config: config-teste com CONF_BIN=/tmp/f3/configuracoes (o teste usa o seu EST_CONF).
# O md5 do /mnt/sd/estacao.conf real é conferido antes e depois de tudo; se mudar, o original é devolvido (e o relatório diz).
# No fim: interface Completa e volume 25. Relatórios em logs/teste-f3-tablet/.
set -euo pipefail
QUAL=${1:-tudo}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-f3-arm
T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-f3-tablet; mkdir -p "$L"
S=/tmp/f3
rsync -a --delete "$PROJ/buildroot-ext/package/comum" "$PROJ/buildroot-ext/package/lancador" "$PROJ/buildroot-ext/package/brisa-interfaces" \
  "$PROJ/buildroot-ext/package/configuracoes" "$PROJ/buildroot-ext/package/brisa-sobmedida" "$PROJ/buildroot-ext/package/menu-iniciar" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-f3-arm
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
mkdir -p arm; F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -Icomum"
X="$($PC --cflags --libs cairo cairo-xlib x11 imlib2)"; TT="$($PC --cflags --libs cairo x11 xtst xi)"
nice $CC $F -o arm/lancador lancador/src/lancador.c $X -lm
nice $CC $F -o arm/brisa-classica brisa-interfaces/src/brisa-classica.c $X -lm
nice $CC $F -o arm/configuracoes configuracoes/src/configuracoes.c $X -lm
nice $CC $F -o arm/menu-iniciar menu-iniciar/src/menu-iniciar.c $X -lm
nice $CC $F -o arm/brisa-sobmedida brisa-sobmedida/src/brisa-sobmedida.c $($PC --cflags --libs xcb) -lm
nice $CC $F -o arm/sobmedida-prep brisa-sobmedida/src/sobmedida-prep.c $($PC --cflags --libs cairo imlib2) -lm
nice $CC $F -o arm/casca-toque-teste lancador/src/casca-toque-teste.c $TT -lm
nice $CC $F -o arm/config-teste configuracoes/src/config-teste.c $TT -lm
tar -C arm -cf arm.tar lancador brisa-classica configuracoes menu-iniciar brisa-sobmedida sobmedida-prep casca-toque-teste config-teste
EOS
scp -q "$SRV:$R/arm.tar" "$L/arm.tar"
"$T" "rm -rf $S; mkdir -p $S; cd $S && tar xf -" < "$L/arm.tar"
cat > "$L/roda.sh" <<EOS
#!/bin/sh
export DISPLAY=:0
if dmesg | grep -qE "lima.*(job timeout|page fault)"; then echo "GPU lima com erro: não roda"; exit 3; fi
xdotool getdisplaygeometry >/dev/null || { echo "X não responde"; exit 3; }
REAL=/mnt/sd/estacao.conf; cp \$REAL $S/estacao.conf.antes; M0=\$(md5sum < \$REAL)
echo "== build \$(cat /etc/estacao-build), interface \$(sed -n 's/^interface=//p' \$REAL), md5 do conf \$M0"
if [ $QUAL != config ]; then
  cp=\$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=\$(awk '/^PPid:/ {print \$2}' /proc/\$cp/status 2>/dev/null)
  echo "== casca \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$cp, laço \$pai"
  [ -n "\$pai" ] && kill -STOP \$pai; [ -n "\$cp" ] && kill \$cp 2>/dev/null; sleep 2
  for c in lancador classica; do
    B=$S/lancador; [ \$c = lancador ] || B=$S/brisa-classica
    CASCA=\$c CASCA_BIN=\$B timeout 400 $S/casca-toque-teste > $S/\$c.out 2>&1; cp /tmp/casca-toque-teste.txt $S/\$c.txt
    cp -r /tmp/casca-toque-teste $S/png-\$c 2>/dev/null || true
    grep -E "FALHOU|RESUMO" $S/\$c.txt
  done
  [ -n "\$pai" ] && kill -CONT \$pai; sleep 5
  echo "== casca de volta: \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$(cat /tmp/brisa-casca.pid 2>/dev/null)"
fi
if [ $QUAL != casca ]; then
  CONF_BIN=$S/configuracoes timeout 900 $S/config-teste > $S/config.out 2>&1; cp /tmp/config-teste.txt $S/config.txt
  grep -E "FALHOU|RESUMO" $S/config.txt
fi
M1=\$(md5sum < \$REAL)
if [ "\$M0" != "\$M1" ]; then echo "!! o conf real MUDOU: devolvo o original"; diff $S/estacao.conf.antes \$REAL; cp $S/estacao.conf.antes \$REAL; else echo "== conf real intacto (md5 igual)"; fi
[ "\$(sed -n 's/^interface=//p' \$REAL)" = completa ] || { brisa-interface trocar completa >/dev/null 2>&1 || true; }
VOLUME_SEM_AVISO=1 volume 25 >/dev/null 2>&1 || true
echo "== fim"
EOS
"$T" "cat > $S/roda.sh" < "$L/roda.sh"
"$T" "timeout 1500 flock /tmp/tablet-teste.lock sh $S/roda.sh 3>&- 9>&- < /dev/null > $S/roda.out 2>&1; cat $S/roda.out" | tee "$L/resumo.txt"
for c in lancador classica config; do "$T" "cat $S/$c.txt 2>/dev/null" > "$L/$c.txt" || true; done
