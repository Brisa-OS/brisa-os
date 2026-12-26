#!/usr/bin/env bash
# cfg32-tablet.sh [casca|config|sobmedida|tudo] — Configurações 3.2 + pílula do dock (docs/36 §23, 25/12/2026) NO TABLET,
# ao vivo de /tmp (Fluxo 1: nada em /usr nem na NAND). Compila no servidor (cfg32-pc.sh arm) e, sob a trava
# /tmp/tablet-teste.lock e com prazo:
#   casca:     congela o laço da casca (SIGSTOP), roda o casca-toque-teste com o lançador e a Clássica de /tmp (X14 pílula)
#   config:    config-teste completo em paisagem; C17–C21 em retrato (xrandr, sem gira-tela) e com fonte 80 e 140
#   sobmedida: f3-sobmedida-tablet.sh com o binário 0.4 (S43)
# md5 do /mnt/sd/estacao.conf antes e depois (devolve se mudou); no fim, Completa, paisagem e volume 25. Logs em logs/teste-cfg32-tablet/.
set -euo pipefail
QUAL=${1:-tudo}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-cfg32
T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-cfg32-tablet; mkdir -p "$L"
S=/tmp/cfg32
ssh "$SRV" "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/cfg32/cfg32-pc.sh' arm" | tail -1
scp -q "$SRV:$R/arm.tar" "$L/arm.tar"
"$T" "rm -rf $S; mkdir -p $S; cd $S && tar xf -" < "$L/arm.tar"
cat > "$L/roda.sh" <<EOS
#!/bin/sh
export DISPLAY=:0
if dmesg | grep -qE "lima.*(job timeout|page fault)"; then echo "GPU lima com erro: não roda"; exit 3; fi
xdotool getdisplaygeometry >/dev/null || { echo "X não responde"; exit 3; }
REAL=/mnt/sd/estacao.conf; cp \$REAL $S/estacao.conf.antes; M0=\$(md5sum < \$REAL)
echo "== build \$(cat /etc/estacao-build), interface \$(sed -n 's/^interface=//p' \$REAL), md5 do conf \$M0"
teclado fechar >/dev/null 2>&1 || true
gira() { if [ \$1 = normal ]; then xrandr -o normal; xinput set-prop silead_ts "Coordinate Transformation Matrix" 1 0 0 0 1 0 0 0 1
         else xrandr -o right; xinput set-prop silead_ts "Coordinate Transformation Matrix" 0 1 0 -1 0 1 0 0 1; fi; sleep 3; }
if [ $QUAL = casca ] || [ $QUAL = tudo ]; then
  cp=\$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=\$(awk '/^PPid:/ {print \$2}' /proc/\$cp/status 2>/dev/null)
  echo "== casca \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$cp, laço \$pai"
  [ -n "\$pai" ] && kill -STOP \$pai; [ -n "\$cp" ] && kill \$cp 2>/dev/null; sleep 2
  for c in lancador classica; do
    B=$S/lancador; [ \$c = lancador ] || B=$S/brisa-classica
    CASCA=\$c CASCA_BIN=\$B timeout 500 $S/casca-toque-teste > $S/\$c.out 2>&1; cp /tmp/casca-toque-teste.txt $S/\$c.txt
    rm -rf $S/png-\$c; cp -r /tmp/casca-toque-teste $S/png-\$c 2>/dev/null || true
    grep -E "FALHOU|RESUMO" $S/\$c.txt
  done
  [ -n "\$pai" ] && kill -CONT \$pai; sleep 5
  echo "== casca de volta: \$(cat /tmp/brisa-casca.nome 2>/dev/null) pid \$(cat /tmp/brisa-casca.pid 2>/dev/null)"
fi
if [ $QUAL = config ] || [ $QUAL = tudo ]; then
  pkill -x configuracoes 2>/dev/null || true; sleep 1
  CONF_BIN=$S/configuracoes timeout 1200 $S/config-teste > $S/config.out 2>&1; cp /tmp/config-teste.txt $S/config-paisagem.txt
  rm -rf $S/png-config; cp -r /tmp/config-teste $S/png-config 2>/dev/null || true; grep -E "FALHOU|RESUMO" $S/config-paisagem.txt
  for f in 80 140; do CONF_TESTE_FONTE=\$f CONF_TESTE_SO_32=1 CONF_BIN=$S/configuracoes timeout 400 $S/config-teste > /dev/null 2>&1
    cp /tmp/config-teste.txt $S/config-f\$f.txt; grep -E "FALHOU|RESUMO" $S/config-f\$f.txt | sed "s/^/f\$f: /"; done
  gira direita
  EST_ROTACAO=direita CONF_TESTE_SO_32=1 CONF_BIN=$S/configuracoes timeout 400 $S/config-teste > /dev/null 2>&1
  cp /tmp/config-teste.txt $S/config-retrato.txt; rm -rf $S/png-retrato; cp -r /tmp/config-teste $S/png-retrato 2>/dev/null || true
  grep -E "FALHOU|RESUMO" $S/config-retrato.txt | sed "s/^/retrato: /"
  gira normal
fi
M1=\$(md5sum < \$REAL)
if [ "\$M0" != "\$M1" ]; then echo "!! o conf real MUDOU: devolvo o original"; diff $S/estacao.conf.antes \$REAL; cp $S/estacao.conf.antes \$REAL; else echo "== conf real intacto (md5 igual)"; fi
[ "\$(sed -n 's/^interface=//p' \$REAL)" = completa ] || { brisa-interface trocar completa >/dev/null 2>&1 || true; }
VOLUME_SEM_AVISO=1 volume 25 >/dev/null 2>&1 || true
echo "== fim"
EOS
if [ $QUAL != sobmedida ]; then
  "$T" "cat > $S/roda.sh" < "$L/roda.sh"
  "$T" "timeout 2700 flock /tmp/tablet-teste.lock sh $S/roda.sh 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- < /dev/null > $S/roda.out 2>&1; cat $S/roda.out" | tee "$L/resumo.txt"
  for c in lancador classica config-paisagem config-f80 config-f140 config-retrato; do "$T" "cat $S/$c.txt 2>/dev/null" > "$L/$c.txt" || true; done
  mkdir -p "$L/png"; "$T" "cd $S && tar cf - png-* 2>/dev/null" | tar -C "$L/png" -xf - || true
fi
if [ $QUAL = sobmedida ] || [ $QUAL = tudo ]; then bash "$PROJ/scripts/testes/f3/f3-sobmedida-tablet.sh"; fi
