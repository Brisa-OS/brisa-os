#!/usr/bin/env bash
# f5-tablet.sh [so-f5] — F5 do docs/36 (24/12/2026) NO TABLET, ao vivo de /tmp (Fluxo 1: nada em /usr nem na NAND).
# Compila no servidor (toolchain do Buildroot) configuracoes, config-teste e o tema-dump (antes = estacao.h de antes da F5,
# novo = o atual) e leva para /tmp/f5 junto com o anos90.tema (/tmp/f5/temas = "pacote instalado" só para o teste).
# No tablet, sob a trava /tmp/tablet-teste.lock, com prazo e os fds 3–9 fechados:
#   1. tema-dump antes × novo (EST_TEMAS_DIR=/tmp/f5/temas): T, relevo, métricas, raio e degradê IGUAIS byte a byte;
#   2. prévias antes × novo com estilo=anos90 (calendário, notas, tarefas, contatos; md5 dos PNG) e sem o pacote = Brisa;
#   3. config-teste com CONF_BIN=/tmp/f5/configuracoes e CONF_TEMAS_TESTE=/tmp/f5/temas (C0–C16; so-f5: só C14–C16);
#   4. md5 do /mnt/sd/estacao.conf antes e depois (mudou → devolve o original); no fim, Completa e volume 25.
# Relatórios em logs/teste-f5-tablet/.
set -euo pipefail
QUAL=${1:-tudo}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-f5-arm
T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-f5-tablet; mkdir -p "$L"
S=/tmp/f5
ssh "$SRV" "mkdir -p $R/antes $R/novo"
rsync -a --delete "$PROJ/buildroot-ext/package/comum" "$PROJ/buildroot-ext/package/configuracoes" "$PROJ/buildroot-ext/package/brisa-notas" \
  "$PROJ/buildroot-ext/package/brisa-tarefas" "$PROJ/buildroot-ext/package/brisa-contatos" "$PROJ/buildroot-ext/package/calendario" \
  "$PROJ/buildroot-ext/package/brisa-temas" "$SRV:$R/novo/"
rsync -a "$PROJ/scripts/testes/f5/tema-dump.c" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-f5-arm
for p in comum brisa-notas brisa-tarefas brisa-contatos calendario; do rsync -a --delete /srv/build/brisa-f5/antes-pkg/$p/ antes/$p/; done
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
mkdir -p arm/antes arm/novo arm/temas; F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation"
X="$($PC --cflags --libs cairo cairo-xlib x11 imlib2)"; TT="$($PC --cflags --libs cairo x11 xtst xi)"
nice $CC $F -Inovo/comum -o arm/configuracoes novo/configuracoes/src/configuracoes.c $X -lm
nice $CC $F -Inovo/comum -o arm/config-teste novo/configuracoes/src/config-teste.c $TT -lm
for t in antes novo; do
  D=""; [ $t = novo ] && D=-DNOVO
  nice $CC $F -w $D -I$t/comum -o arm/$t/tema-dump tema-dump.c $($PC --cflags --libs cairo) -lm
  for a in brisa-notas/notas brisa-tarefas/tarefas brisa-contatos/contatos calendario/calendario; do
    nice $CC $F -w -I$t/comum -o arm/$t/${a##*/} $t/${a%%/*}/src/${a##*/}.c $X -lm -lpthread
  done
done
cp novo/brisa-temas/temas/*.tema arm/temas/
tar -C arm -cf arm.tar .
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
# 1. tema-dump (EST_CONF próprio ANTES de qualquer leitura)
cd $S
EST_CONF=$S/dump.conf ./antes/tema-dump > dump-antes.txt; EST_CONF=$S/dump.conf EST_TEMAS_DIR=$S/temas ./novo/tema-dump > dump-novo.txt
EST_CONF=$S/dump.conf EST_TEMAS_DIR=$S/vazio ./novo/tema-dump > dump-sem.txt
if cmp -s dump-antes.txt dump-novo.txt; then echo "T1 PASSOU: anos90.tema = C98 do código (\$(grep -c estilo= dump-novo.txt) combinações)"; else echo "T1 FALHOU: dump diferente"; diff dump-antes.txt dump-novo.txt | head; fi
n=\$(grep -c 'estilo=1' dump-sem.txt); [ "\$n" = 0 ] && echo "T2 PASSOU: sem o pacote, nenhum relevo C98 (\$(grep -c nome=brisa dump-sem.txt) brisa, \$(grep -c nome=retro dump-sem.txt) retro)" || echo "T2 FALHOU: \$n com relevo"
# 2. prévias antes × novo (anos90 com o pacote; anos90 sem o pacote = Brisa de antes)
iguais=0; tot=0; sem=0; ruins=""
for tema in claro escuro; do for itf in classica completa; do
  printf 'interface=%s\ntema=%s\n' \$itf \$tema > $S/prev.conf
  for v in antes novo semtema brisa; do
    mkdir -p $S/prev/\$v-\$itf-\$tema; B=$S/novo; [ \$v = antes ] && B=$S/antes; [ \$v = brisa ] && B=$S/antes
    ES=anos90; [ \$v = brisa ] && ES=brisa; TD=$S/temas; [ \$v = semtema ] && TD=$S/vazio
    P=$S/prev/\$v-\$itf-\$tema
    ( export EST_CONF=$S/prev.conf EST_INTERFACE=\$itf EST_ESTILO_CONF=\$ES EST_TEMAS_DIR=\$TD
      CAL_PNG=\$P/calendario.png CAL_DATA=2026-12-23 timeout 30 \$B/calendario; NOTAS_PNG=\$P/notas.png timeout 30 \$B/notas
      TAREFAS_PNG=\$P/tarefas.png timeout 30 \$B/tarefas; CONTATOS_PNG=\$P/contatos.png timeout 30 \$B/contatos ) >/dev/null 2>&1
  done
  for f in calendario notas tarefas contatos; do
    tot=\$((tot+1)); a=\$(md5sum < $S/prev/antes-\$itf-\$tema/\$f.png); b=\$(md5sum < $S/prev/novo-\$itf-\$tema/\$f.png)
    [ "\$a" = "\$b" ] && iguais=\$((iguais+1)) || ruins="\$ruins \$itf-\$tema/\$f"
    c=\$(md5sum < $S/prev/semtema-\$itf-\$tema/\$f.png); d=\$(md5sum < $S/prev/brisa-\$itf-\$tema/\$f.png); [ "\$c" = "\$d" ] && sem=\$((sem+1))
  done
done; done
[ \$iguais = \$tot ] && echo "T3 PASSOU: prévias Anos 90 com o pacote = C98 de antes: \$iguais/\$tot idênticas" || echo "T3 FALHOU: \$iguais/\$tot idênticas;\$ruins"
[ \$sem = \$tot ] && echo "T4 PASSOU: anos90 sem o pacote = Brisa de antes: \$sem/\$tot idênticas" || echo "T4 FALHOU: \$sem/\$tot idênticas"
rm -f $S/dump.conf $S/prev.conf
# 3. config-teste (o teste usa o seu EST_CONF)
X=""; [ $QUAL = so-f5 ] && X="CONF_TESTE_SO_F5=1"
env \$X CONF_BIN=$S/configuracoes CONF_TEMAS_TESTE=$S/temas timeout 1200 $S/config-teste > $S/config.out 2>&1; cp /tmp/config-teste.txt $S/config.txt
grep -E "FALHOU|RESUMO|C1[456] " $S/config.txt | cut -c1-400
cp -r /tmp/config-teste $S/png-config 2>/dev/null || true
M1=\$(md5sum < \$REAL)
if [ "\$M0" != "\$M1" ]; then echo "!! o conf real MUDOU: devolvo o original"; diff $S/estacao.conf.antes \$REAL; cp $S/estacao.conf.antes \$REAL; else echo "== conf real intacto (md5 igual)"; fi
[ "\$(sed -n 's/^interface=//p' \$REAL)" = completa ] || { brisa-interface trocar completa >/dev/null 2>&1 || true; }
VOLUME_SEM_AVISO=1 volume 25 >/dev/null 2>&1 || true
echo "== fim: interface \$(sed -n 's/^interface=//p' \$REAL)"
EOS
"$T" "cat > $S/roda.sh" < "$L/roda.sh"
"$T" "timeout 3600 flock /tmp/tablet-teste.lock sh $S/roda.sh 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- < /dev/null > $S/roda.out 2>&1; cat $S/roda.out" | tee "$L/resumo-$(date +%Y%m%d-%H%M).txt"
"$T" "cat $S/config.txt 2>/dev/null" > "$L/config-$(date +%Y%m%d-%H%M).txt" || true
