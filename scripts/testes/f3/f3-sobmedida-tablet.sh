#!/usr/bin/env bash
# f3-sobmedida-tablet.sh — F3 do docs/36 §19 na Brisa Sob Medida 0.3, NO TABLET, ao vivo de /tmp (24/12/2026; Fluxo 1:
# nada em /usr nem na NAND). Faltava: a F3 só tinha prévias e a f3-unidade para a Sob Medida.
#   1. compila no servidor (toolchain do Buildroot) brisa-sobmedida, sobmedida-prep e sobmedida-teste 0.3;
#   2. no tablet, sob a trava /tmp/tablet-teste.lock e com prazo: congela o laço da casca do brisa-sessao (SIGSTOP; docs/30
#      "testar uma casca sem derrubar a sessão"), encerra a casca da imagem (SIGTERM);
#   3. custo de referência: a Sob Medida 0.2 da IMAGEM e a 0.3 de /tmp, cada uma sozinha, com o mesmo conf isolado e caches
#      copiados (paisagem e retrato, 60 s cada): tiques da casca, forks do sistema, PSS;
#   4. sobmedida-teste 0.3 (S1–S42) com SOBMEDIDA_BIN=/tmp/…/brisa-sobmedida e REF_* da 0.2;
#   5. devolve: SIGCONT no laço (a casca da imagem volta), md5 do /mnt/sd/estacao.conf igual ao do começo (senão devolve o
#      original e avisa), interface Completa e volume 25.
# Relatórios em logs/teste-f3-sobmedida/ (resumo.txt, sobmedida.txt, capturas em png/).
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-f3-sm-arm
T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-f3-sobmedida; mkdir -p "$L"
S=/tmp/f3sm
rsync -a --delete "$PROJ/buildroot-ext/package/comum" "$PROJ/buildroot-ext/package/brisa-sobmedida" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-f3-sm-arm
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
mkdir -p arm; F="-std=gnu99 -O2 -fno-math-errno -Wall -Wno-format-truncation -Wno-unused-function -Icomum"
nice $CC $F -o arm/brisa-sobmedida brisa-sobmedida/src/brisa-sobmedida.c $($PC --cflags --libs xcb) -lm
nice $CC $F -o arm/sobmedida-prep brisa-sobmedida/src/sobmedida-prep.c $($PC --cflags --libs cairo imlib2) -lm
nice $CC $F -o arm/sobmedida-teste brisa-sobmedida/src/sobmedida-teste.c $($PC --cflags --libs cairo x11 xtst xi) -lm
tar -C arm -cf arm.tar brisa-sobmedida sobmedida-prep sobmedida-teste
EOS
scp -q "$SRV:$R/arm.tar" "$L/arm.tar"
"$T" "rm -rf $S; mkdir -p $S; cd $S && tar xf -" < "$L/arm.tar"
cat > "$L/roda.sh" <<EOS
#!/bin/sh
export DISPLAY=:0
S=$S
if dmesg | grep -qE "lima.*(job timeout|page fault)"; then echo "GPU lima com erro: não roda"; exit 3; fi
xdotool getdisplaygeometry >/dev/null || { echo "X não responde"; exit 3; }
REAL=/mnt/sd/estacao.conf; cp \$REAL \$S/estacao.conf.antes; M0=\$(md5sum < \$REAL)
echo "== build \$(cat /etc/estacao-build), interface \$(sed -n 's/^interface=//p' \$REAL), rotação \$(gira-tela atual), md5 do conf \$M0"
cp=\$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=\$(awk '/^PPid:/ {print \$2}' /proc/\$cp/status 2>/dev/null)
echo "== casca \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$cp, laço \$pai"
[ -n "\$pai" ] && kill -STOP \$pai; [ -n "\$cp" ] && kill \$cp 2>/dev/null; sleep 2
teclado fechar >/dev/null 2>&1 || true; sleep 1   # (3ª rodada, 24/12: um teclado aberto de antes cobriu a dock e o editor: S5/S7/S9/S11)
# conf isolado (sem as chaves da tela inicial, interface=sobmedida) e caches copiados: as duas versões nas mesmas condições
mkdir -p \$S/iso; grep -vE '^(dock|dock_pos|dock_alinha|dock_cel|barra_esq|barra_centro|barra_dir|grade|grade_nomes|cortina|cortina_controles|cortina_ligada|menu_aba|menu_aba_ultima|interface)(@[a-z]+)?=' \$REAL > \$S/iso/estacao.conf || true
echo interface=sobmedida >> \$S/iso/estacao.conf
for v in 02 03; do rm -rf \$S/cache-\$v; mkdir -p \$S/cache-\$v; cp /mnt/sd/.sobmedida/fonte-*.bin /mnt/sd/.sobmedida/icones.bin \$S/cache-\$v/ 2>/dev/null || true; done
export EST_CONF=\$S/iso/estacao.conf EST_INTERFACE=sobmedida SOBMEDIDA_CONF=\$S/iso/sobmedida.conf EST_SEM_AVISO_CASCA=1 CORTINA_ACAO_LOG=\$S/iso/cortina.log CORTINA_SEM_SYSFS=1
tiques() { awk '{print \$14+\$15}' /proc/\$1/stat 2>/dev/null || echo -1; }
forks() { awk '/^processes/ {print \$2}' /proc/stat; }
pss() { awk '/^Pss:/ {print \$2}' /proc/\$1/smaps_rollup 2>/dev/null || echo -1; }
gira() { if [ \$1 = normal ]; then xrandr -o normal; xinput set-prop silead_ts "Coordinate Transformation Matrix" 1 0 0 0 1 0 0 0 1
         else xrandr -o right; xinput set-prop silead_ts "Coordinate Transformation Matrix" 0 1 0 -1 0 1 0 0 1; fi; }
mede() {   # mede <bin> <cache> <segundos> <rótulo>
  SOBMEDIDA_CACHE=\$2 SOBMEDIDA_PREP=\$S/sobmedida-prep \$1 < /dev/null > \$S/mede-\$4.log 2>&1 &
  p=\$!; sleep 8
  t0=\$(tiques \$p); f0=\$(forks); sleep \$3; t1=\$(tiques \$p); f1=\$(forks); m=\$(pss \$p)
  fi=\$(grep -l "^PPid:[[:space:]]*\$p\$" /proc/[0-9]*/status 2>/dev/null | wc -l)
  echo "\$4 \$((t1 - t0)) \$((f1 - f0)) \$m \$fi"
  kill -TERM \$p; wait \$p 2>/dev/null || true; sleep 1
}
echo "== custo em repouso (rótulo tiques forks PSS_KB filhos)"
mede /usr/bin/brisa-sobmedida \$S/cache-02 60 paisagem-0.2 | tee \$S/ref.txt
mede \$S/brisa-sobmedida \$S/cache-03 60 paisagem-0.3 | tee -a \$S/ref.txt
gira direita; sleep 3
mede /usr/bin/brisa-sobmedida \$S/cache-02 60 retrato-0.2 | tee -a \$S/ref.txt
mede \$S/brisa-sobmedida \$S/cache-03 60 retrato-0.3 | tee -a \$S/ref.txt
gira normal; sleep 3
set -- \$(grep '^paisagem-0.2' \$S/ref.txt); RT=\$2; RP=\$4
set -- \$(grep '^paisagem-0.3' \$S/ref.txt); NT=\$2; NP=\$4
set -- \$(grep '^retrato-0.2' \$S/ref.txt); RTR=\$2
set -- \$(grep '^retrato-0.3' \$S/ref.txt); NTR=\$2
echo "== 60 s sozinhas: paisagem 0.2 \$RT tiques \$RP KB × 0.3 \$NT tiques \$NP KB; retrato 0.2 \$RTR × 0.3 \$NTR tiques"
unset EST_CONF   # o sobmedida-teste faz o isolamento dele (/tmp/sobmedida-teste-iso) a partir do conf real
PATH=\$S:\$PATH SOBMEDIDA_BIN=\$S/brisa-sobmedida SOBMEDIDA_PREP=\$S/sobmedida-prep SOBMEDIDA_CACHE=\$S/cache-03 \
  REF_T60=\$RT NOVO_T60=\$NT REF_T60R=\$RTR NOVO_T60R=\$NTR REF_PSS=\$RP NOVO_PSS=\$NP REPOUSO=10 timeout 900 \$S/sobmedida-teste > \$S/teste.out 2>&1 || echo "(sobmedida-teste saiu com \$?)"
cp /tmp/sobmedida-teste.txt \$S/sobmedida.txt 2>/dev/null; rm -rf \$S/png; cp -r /tmp/sobmedida-teste \$S/png 2>/dev/null || true
grep -E "FALHOU|RESUMO" \$S/sobmedida.txt || true
[ "\$(xrandr 2>/dev/null | grep -c ' right (')" = 0 ] || gira normal
for p in \$(pidof brisa-sobmedida); do kill -TERM \$p; done; sleep 1
[ -n "\$pai" ] && kill -CONT \$pai; sleep 5
echo "== casca de volta: \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$(cat /tmp/brisa-casca.pid 2>/dev/null)"
M1=\$(md5sum < \$REAL)
if [ "\$M0" != "\$M1" ]; then echo "!! o conf real MUDOU: devolvo o original"; diff \$S/estacao.conf.antes \$REAL; cp \$S/estacao.conf.antes \$REAL; else echo "== conf real intacto (md5 igual)"; fi
[ "\$(sed -n 's/^interface=//p' \$REAL)" = completa ] || { brisa-interface trocar completa >/dev/null 2>&1 || true; }
VOLUME_SEM_AVISO=1 volume 25 >/dev/null 2>&1 || true
echo "== fim"
EOS
"$T" "cat > $S/roda.sh" < "$L/roda.sh"
"$T" "timeout 1500 flock /tmp/tablet-teste.lock sh $S/roda.sh 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- < /dev/null > $S/roda.out 2>&1; cat $S/roda.out" | tee "$L/resumo.txt"
"$T" "cat $S/sobmedida.txt 2>/dev/null" > "$L/sobmedida.txt" || true
"$T" "cat $S/teste.out 2>/dev/null" > "$L/teste.out" || true
rm -rf "$L/png"; mkdir -p "$L/png"; "$T" "cd $S/png 2>/dev/null && tar cf - ." | tar -C "$L/png" -xf - 2>/dev/null || true
