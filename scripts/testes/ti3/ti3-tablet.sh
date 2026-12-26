#!/usr/bin/env bash
# ti3-tablet.sh [config|casca|sobmedida|tudo] — Tela inicial v3 / Configurações 3.3 (docs/36 §24, 25/12/2026 noite) NO
# TABLET, ao vivo de /tmp (Fluxo 1: nada em /usr nem na NAND). Compila no servidor (ti3-pc.sh arm) e, sob a trava
# /tmp/tablet-teste.lock e com prazo:
#   config:    custo em repouso da Tela inicial (imagem × /tmp, 30 s); config-teste C17–C21 + C23–C26 em paisagem; C23–C26
#              com fonte 80 e 140 e em retrato (xrandr, sem gira-tela)
#   casca:     congela o laço da casca (SIGSTOP), casca-toque-teste com o lançador e a Clássica de /tmp (X15 ordem/zonas)
#   sobmedida: repouso imagem 0.4 × /tmp 0.5 (60 s) e sobmedida-teste (S44 ordem/zonas da barra)
# md5 do /mnt/sd/estacao.conf antes e depois (devolve se mudou); no fim, a interface que estava, paisagem e volume 25.
# O usb_padrao não é tocado. Logs em logs/teste-ti3-tablet/.
set -euo pipefail
QUAL=${1:-tudo}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-ti3
T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-ti3-tablet; mkdir -p "$L"
S=/tmp/ti3
ssh "$SRV" "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/ti3/ti3-pc.sh' arm" | tail -1
ssh "$SRV" "cd $R && O=/srv/build/br-out-weston; nice \$O/host/bin/arm-linux-gcc -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -Isrc/comum -o arm/sobmedida-prep src/brisa-sobmedida/src/sobmedida-prep.c \$(\$O/host/bin/pkg-config --cflags --libs cairo imlib2) -lm && tar -C arm -cf arm.tar configuracoes lancador brisa-classica brisa-sobmedida sobmedida-teste sobmedida-prep config-teste casca-toque-teste"
scp -q "$SRV:$R/arm.tar" "$L/arm.tar"
"$T" "rm -rf $S; mkdir -p $S; cd $S && tar xf -" < "$L/arm.tar"
cat > "$L/roda.sh" <<EOS
#!/bin/sh
export DISPLAY=:0
S=$S; QUAL=$QUAL
if dmesg | grep -qE "lima.*(job timeout|page fault)"; then echo "GPU lima com erro: não roda"; exit 3; fi
xdotool getdisplaygeometry >/dev/null || { echo "X não responde"; exit 3; }
REAL=/mnt/sd/estacao.conf; cp \$REAL \$S/estacao.conf.antes; M0=\$(md5sum < \$REAL); I0=\$(sed -n 's/^interface=//p' \$REAL)
echo "== build \$(cat /etc/estacao-build), interface \$I0, md5 do conf \$M0, usb_padrao=\$(sed -n 's/^usb_padrao=//p' \$REAL)"
teclado fechar >/dev/null 2>&1 || true
gira() { if [ \$1 = normal ]; then xrandr -o normal; xinput set-prop silead_ts "Coordinate Transformation Matrix" 1 0 0 0 1 0 0 0 1
         else xrandr -o right; xinput set-prop silead_ts "Coordinate Transformation Matrix" 0 1 0 -1 0 1 0 0 1; fi; sleep 3; }
tiques() { awk '{print \$14+\$15}' /proc/\$1/stat 2>/dev/null || echo -1; }
forks() { awk '/^processes/ {print \$2}' /proc/stat; }
if [ \$QUAL = config ] || [ \$QUAL = tudo ]; then
  pkill -x configuracoes 2>/dev/null || true; sleep 1
  cp \$REAL \$S/rep.conf
  for v in imagem novo; do B=/usr/bin/configuracoes; [ \$v = novo ] && B=\$S/configuracoes
    EST_CONF=\$S/rep.conf EST_SEM_AVISO_CASCA=1 \$B inicio < /dev/null > /dev/null 2>&1 & p=\$!; sleep 8
    t0=\$(tiques \$p); f0=\$(forks); xs0=\$(tiques \$(pidof Xorg | cut -d' ' -f1)); sleep 30; t1=\$(tiques \$p); f1=\$(forks); xs1=\$(tiques \$(pidof Xorg | cut -d' ' -f1))
    echo "repouso Tela inicial \$v: app \$((t1 - t0)) tiques, X \$((xs1 - xs0)) tiques, forks \$((f1 - f0)) em 30 s" | tee -a \$S/repouso.txt
    kill -TERM \$p; wait \$p 2>/dev/null || true; sleep 1; done
  CONF_TESTE_SO=C17,C23 CONF_BIN=\$S/configuracoes timeout 900 \$S/config-teste > \$S/config.out 2>&1 || true; cp /tmp/config-teste.txt \$S/config-paisagem.txt
  rm -rf \$S/png-config; cp -r /tmp/config-teste \$S/png-config 2>/dev/null || true; grep -E "FALHOU|RESUMO" \$S/config-paisagem.txt || true
  for f in 80 140; do CONF_TESTE_FONTE=\$f CONF_TESTE_SO_33=1 CONF_BIN=\$S/configuracoes timeout 500 \$S/config-teste > /dev/null 2>&1 || true
    cp /tmp/config-teste.txt \$S/config-f\$f.txt; rm -rf \$S/png-f\$f; cp -r /tmp/config-teste \$S/png-f\$f 2>/dev/null || true; grep -E "FALHOU|RESUMO" \$S/config-f\$f.txt | sed "s/^/f\$f: /"; done
  gira direita
  EST_ROTACAO=direita CONF_TESTE_SO_33=1 CONF_BIN=\$S/configuracoes timeout 500 \$S/config-teste > /dev/null 2>&1 || true
  cp /tmp/config-teste.txt \$S/config-retrato.txt; rm -rf \$S/png-retrato; cp -r /tmp/config-teste \$S/png-retrato 2>/dev/null || true
  grep -E "FALHOU|RESUMO" \$S/config-retrato.txt | sed "s/^/retrato: /"
  gira normal
fi
if [ \$QUAL = casca ] || [ \$QUAL = tudo ]; then
  cp=\$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=\$(awk '/^PPid:/ {print \$2}' /proc/\$cp/status 2>/dev/null)
  echo "== casca \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$cp, laço \$pai"
  [ -n "\$pai" ] && kill -STOP \$pai; [ -n "\$cp" ] && kill \$cp 2>/dev/null; sleep 2
  for c in lancador classica; do
    B=\$S/lancador; [ \$c = lancador ] || B=\$S/brisa-classica
    CASCA=\$c CASCA_BIN=\$B timeout 600 \$S/casca-toque-teste > \$S/\$c.out 2>&1 || true; cp /tmp/casca-toque-teste.txt \$S/\$c.txt
    rm -rf \$S/png-\$c; cp -r /tmp/casca-toque-teste \$S/png-\$c 2>/dev/null || true
    grep -E "FALHOU|RESUMO|X15" \$S/\$c.txt || true
  done
  [ -n "\$pai" ] && kill -CONT \$pai; sleep 5
  echo "== casca de volta: \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$(cat /tmp/brisa-casca.pid 2>/dev/null)"
fi
if [ \$QUAL = sobmedida ] || [ \$QUAL = tudo ]; then
  cp=\$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=\$(awk '/^PPid:/ {print \$2}' /proc/\$cp/status 2>/dev/null)
  [ -n "\$pai" ] && kill -STOP \$pai; [ -n "\$cp" ] && kill \$cp 2>/dev/null; sleep 2
  mkdir -p \$S/iso; grep -vE '^(dock|dock_pos|dock_alinha|dock_cel|barra_esq|barra_centro|barra_dir|barra_ordem|grade|grade_nomes|cortina|cortina_controles|cortina_ligada|menu_aba|menu_aba_ultima|interface)(@[a-z]+)?=' \$REAL > \$S/iso/estacao.conf || true
  echo interface=sobmedida >> \$S/iso/estacao.conf
  for v in 04 05; do rm -rf \$S/cache-\$v; mkdir -p \$S/cache-\$v; cp /mnt/sd/.sobmedida/fonte-*.bin /mnt/sd/.sobmedida/icones.bin \$S/cache-\$v/ 2>/dev/null || true; done
  mede() { EST_CONF=\$S/iso/estacao.conf EST_INTERFACE=sobmedida SOBMEDIDA_CONF=\$S/iso/sobmedida.conf EST_SEM_AVISO_CASCA=1 CORTINA_SEM_SYSFS=1 SOBMEDIDA_CACHE=\$2 SOBMEDIDA_PREP=\$S/sobmedida-prep \$1 < /dev/null > /dev/null 2>&1 &
    p=\$!; sleep 8; t0=\$(tiques \$p); f0=\$(forks); sleep 60; t1=\$(tiques \$p); f1=\$(forks); echo "\$3 \$((t1 - t0)) \$((f1 - f0))"; kill -TERM \$p; wait \$p 2>/dev/null || true; sleep 1; }
  mede /usr/bin/brisa-sobmedida \$S/cache-04 sm-0.4 | tee \$S/ref.txt
  mede \$S/brisa-sobmedida \$S/cache-05 sm-0.5 | tee -a \$S/ref.txt
  set -- \$(grep '^sm-0.4' \$S/ref.txt); RT=\$2; set -- \$(grep '^sm-0.5' \$S/ref.txt); NT=\$2
  echo "repouso Sob Medida 60 s: 0.4 \$RT tiques × 0.5 \$NT tiques" | tee -a \$S/repouso.txt
  PATH=\$S:\$PATH SOBMEDIDA_BIN=\$S/brisa-sobmedida SOBMEDIDA_PREP=\$S/sobmedida-prep SOBMEDIDA_CACHE=\$S/cache-05 REF_T60=\$RT NOVO_T60=\$NT REPOUSO=10 \
    timeout 900 \$S/sobmedida-teste > \$S/teste.out 2>&1 || echo "(sobmedida-teste saiu com \$?)"
  cp /tmp/sobmedida-teste.txt \$S/sobmedida.txt 2>/dev/null; rm -rf \$S/png-sm; cp -r /tmp/sobmedida-teste \$S/png-sm 2>/dev/null || true
  grep -E "FALHOU|RESUMO|S44" \$S/sobmedida.txt || true
  [ "\$(xrandr 2>/dev/null | grep -c ' right (')" = 0 ] || gira normal
  for p in \$(pidof brisa-sobmedida); do kill -TERM \$p; done; sleep 1
  [ -n "\$pai" ] && kill -CONT \$pai; sleep 5
  echo "== casca de volta: \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$(cat /tmp/brisa-casca.pid 2>/dev/null)"
fi
M1=\$(md5sum < \$REAL)
if [ "\$M0" != "\$M1" ]; then echo "!! o conf real MUDOU: devolvo o original"; diff \$S/estacao.conf.antes \$REAL; cp \$S/estacao.conf.antes \$REAL; else echo "== conf real intacto (md5 igual)"; fi
[ "\$(sed -n 's/^interface=//p' \$REAL)" = "\$I0" ] || { brisa-interface trocar \$I0 >/dev/null 2>&1 || true; }
VOLUME_SEM_AVISO=1 volume 25 >/dev/null 2>&1 || true
echo "== fim: interface \$(sed -n 's/^interface=//p' \$REAL), casca \$(cat /tmp/brisa-casca.nome 2>/dev/null), md5 \$(md5sum < \$REAL)"
EOS
"$T" "cat > $S/roda.sh" < "$L/roda.sh"
"$T" "timeout 4000 flock /tmp/tablet-teste.lock sh $S/roda.sh 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- < /dev/null > $S/roda.out 2>&1; cat $S/roda.out" | tee "$L/resumo-$QUAL.txt"
for c in lancador classica config-paisagem config-f80 config-f140 config-retrato sobmedida repouso; do "$T" "cat $S/$c.txt 2>/dev/null" > "$L/$c.txt" || true; done
rm -rf "$L/png"; mkdir -p "$L/png"; "$T" "cd $S && tar cf - png-* 2>/dev/null" | tar -C "$L/png" -xf - || true
