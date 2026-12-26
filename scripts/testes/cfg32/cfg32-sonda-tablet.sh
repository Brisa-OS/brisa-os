#!/usr/bin/env bash
# cfg32-sonda-tablet.sh <seção[#âncora]> <ação> [rep] — caça ao travamento de 25/12 18:43 (X a 77%) NO TABLET, um passo
# curto por vez (≤ 120 s), com guarda: amostrador a cada 2 s (nice -20) da CPU do X e das Configurações + "lima" no dmesg;
# X > 60% por 10 s → SIGTERM nas Configurações e "ABORTOU" com o passo. Configurações de /tmp/cfgsonda (Fluxo 1),
# EST_CONF próprio (cópia do real), md5 do real antes/depois.
#   ações: parado (20 s) | rola (N arrastos de rolagem, ida e volta) | toque:<zona> (toque numa zona do estado)
#   prep:  cfg32-sonda-tablet.sh enviar    (manda logs/teste-cfg32-tablet/arm.tar e a sonda)
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"; T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/cfg32-sonda; mkdir -p "$L"
S=/tmp/cfgsonda
if [ "${1:-}" = enviar ]; then
  ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/cfg32/cfg32-pc.sh' arm" | tail -1
  scp -q admin@192.168.21.22:/srv/build/brisa-cfg32/arm.tar "$L/arm.tar"
  timeout 60 "$T" "rm -rf $S; mkdir -p $S; cd $S && tar xf -" < "$L/arm.tar"
  cat > "$L/sonda.sh" <<'EOS'
#!/bin/sh
# sonda.sh <seção> <ação> <rep> — roda no tablet sob a trava
S=/tmp/cfgsonda; SEC=$1; ACAO=$2; REP=${3:-1}; export DISPLAY=:0
R=$S/rel.txt; : > $R; : > $S/amostras.txt
if dmesg | grep -qiE "lima.*(timeout|fault|error)"; then echo "GPU lima com erro antes: não roda" >> $R; exit 3; fi
xdotool getdisplaygeometry >/dev/null || { echo "X não responde" >> $R; exit 3; }
REAL=/mnt/sd/estacao.conf; M0=$(md5sum < $REAL); cp $REAL $S/estacao.conf
XP=$(pidof X | cut -d' ' -f1)
tq() { read -r a < /proc/$1/stat 2>/dev/null || { echo 0; return; }; set -- ${a#*) }; echo $(( ${12} + ${13} )); }
echo passo0-abrir > $S/passo
# guarda: a cada 2 s; X > 60% (120 tiques/2 s com HZ=100... mede pelo uptime) por 5 amostras = aborta
( alto=0; x0=$(tq $XP); read u0 _ < /proc/uptime
  while [ ! -e $S/fim ]; do sleep 2
    x1=$(tq $XP); read u1 _ < /proc/uptime; ap=$(pidof configuracoes | cut -d' ' -f1); a1=0; [ -n "$ap" ] && a1=$(tq $ap)
    dt=$(echo "$u0 $u1" | awk '{printf "%d", ($2-$1)*100}'); [ "$dt" -gt 0 ] || dt=200
    px=$(( (x1 - x0) * 100 / dt )); li=$(dmesg | grep -ciE "lima.*(timeout|fault|error|reset)")
    de=$(sed -n 's/^desenhos=//p' $S/estado 2>/dev/null); [ -z "$de" ] && de=$(sed -n 's/^desenhos=//p;s/^sec_id=/ /p' /tmp/config-teste/estado 2>/dev/null | tr -d '\n')
    xr=1; timeout 3 xdotool getdisplaygeometry >/dev/null 2>&1 || xr=0
    echo "$(date +%T) Xresp=$xr X=${px}% app_tq=$a1 desenhos=${de:-} lima=$li passo=$(cat $S/passo)" >> $S/amostras.txt
    if [ $px -gt 60 ]; then alto=$((alto + 1)); else alto=0; fi
    if [ $alto -ge 5 ] || [ $li -gt 0 ]; then echo "ABORTOU: X ${px}% por $((alto*2)) s / lima=$li no passo $(cat $S/passo)" >> $R
      pkill -TERM -x config-teste; pkill -TERM -x configuracoes; touch $S/abortou; break; fi
    x0=$x1; u0=$u1
  done ) &
G=$!; renice -n -20 -p $G >/dev/null 2>&1
pkill -x configuracoes 2>/dev/null; sleep 1
if [ "${ACAO%%:*}" = casca ]; then   # casca-toque-teste (lancador|classica) de /tmp, cortado em REP s; a casca da imagem volta no fim
  c=${ACAO#casca:}; B=$S/lancador; [ $c = lancador ] || B=$S/brisa-classica
  cp=$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=$(awk '/^PPid:/ {print $2}' /proc/$cp/status 2>/dev/null)
  [ -n "$pai" ] && kill -STOP $pai; [ -n "$cp" ] && kill $cp 2>/dev/null; sleep 2
  echo passo-casca-$c > $S/passo; CASCA=$c CASCA_BIN=$B timeout $REP $S/casca-toque-teste > $S/cs.out 2>&1
  grep -E "PASSOU|FALHOU" /tmp/casca-toque-teste.txt | cut -c1-60 >> $R; pkill -TERM -f "^$B" 2>/dev/null
  [ -n "$pai" ] && kill -CONT $pai; sleep 5; echo "casca de volta: $(cat /tmp/brisa-casca.nome 2>/dev/null) $(cat /tmp/brisa-casca.pid)" >> $R
  touch $S/fim; wait $G 2>/dev/null; rm -f $S/fim $S/abortou
  M1=$(md5sum < $REAL); [ "$M0" = "$M1" ] && echo "conf real intacto" >> $R || echo "!! conf real MUDOU" >> $R; exit 0
fi
if [ "$ACAO" = configteste ]; then   # o config-teste de verdade (uinput), cortado em REP segundos
  echo passo-configteste-$SEC > $S/passo; [ "$SEC" = x ] || export CONF_TESTE_SO="$SEC"; CONF_BIN=$S/configuracoes timeout $REP $S/config-teste > $S/ct.out 2>&1
  cp /tmp/config-teste.txt $S/ct.txt 2>/dev/null; grep -E "PASSOU|FALHOU" $S/ct.txt | cut -c1-60 >> $R
  touch $S/fim; wait $G 2>/dev/null; rm -f $S/fim $S/abortou; pkill -TERM -x configuracoes
  M1=$(md5sum < $REAL); [ "$M0" = "$M1" ] && echo "conf real intacto" >> $R || echo "!! conf real MUDOU" >> $R; exit 0
fi
EST_CONF=$S/estacao.conf CONF_ESTADO=$S/estado $S/configuracoes $SEC > $S/app.out 2>&1 &
A=$!; sleep 6
ox=$(sed -n 's/^origem=//p' $S/estado | cut -d' ' -f1); oy=$(sed -n 's/^origem=//p' $S/estado | cut -d' ' -f2)
W=$(sed -n 's/^W=//p' $S/estado); H=$(sed -n 's/^H=//p' $S/estado)
echo "abriu: sec=$(sed -n 's/^sec_id=//p' $S/estado) rol_max=$(sed -n 's/^rol_max=//p' $S/estado) desenhos=$(sed -n 's/^desenhos=//p' $S/estado) W=$W H=$H" >> $R
arrasta() { # y1 → y2 na coluna da direita, 12 passos
  x=$((ox + W - 40)); xdotool mousemove $x $1 mousedown 1; y=$1; st=$(( ($2 - $1) / 12 ))
  for i in 1 2 3 4 5 6 7 8 9 10 11 12; do y=$((y + st)); xdotool mousemove $x $y; done; xdotool mouseup 1; }
k=0
while [ $k -lt $REP ] && [ ! -e $S/abortou ]; do k=$((k + 1))
  case $ACAO in
    parado) echo "passo$k-parado" > $S/passo; sleep 20 ;;
    rola)   echo "passo$k-rola-desce" > $S/passo; arrasta $((oy + H - 70)) $((oy + 70)); sleep 1.5
            echo "passo$k-rola-sobe" > $S/passo; arrasta $((oy + 70)) $((oy + H - 70)); sleep 1.5 ;;
    cmd:*)  echo "passo$k-${ACAO#cmd:}" > $S/passo; sh -c "${ACAO#cmd:}" </dev/null >/dev/null 2>&1; sleep 1.5 ;;
    toque:*) z=${ACAO#toque:}; l=$(grep "^z $z " $S/estado | head -1); set -- $l
            cx=$(echo $3 | cut -d. -f1); cy=$(echo $4 | cut -d. -f1); echo "passo$k-toque-$z" > $S/passo
            [ -n "$cx" ] && xdotool mousemove $((ox + cx)) $((oy + cy)) click 1; sleep 3 ;;
  esac
done
echo "passo-fim" > $S/passo; sleep 4
echo "fim: desenhos=$(sed -n 's/^desenhos=//p' $S/estado)" >> $R
kill -TERM $A 2>/dev/null; for i in 1 2 3 4 5; do kill -0 $A 2>/dev/null || break; sleep 1; done
touch $S/fim; wait $G 2>/dev/null; rm -f $S/fim $S/abortou
M1=$(md5sum < $REAL); [ "$M0" = "$M1" ] && echo "conf real intacto" >> $R || echo "!! conf real MUDOU" >> $R
EOS
  timeout 30 "$T" "cat > $S/sonda.sh" < "$L/sonda.sh"; echo enviado; exit 0
fi
SEC=$1; ACAO=$2; REP=${3:-1}; N=$(echo "$SEC-$ACAO-$REP" | tr '#:' '__')
P=${SONDA_PRAZO:-120}   # o config-teste completo (prova final) passa SONDA_PRAZO=1500
timeout $((P + 30)) "$T" "timeout $((P + 20)) flock /tmp/tablet-teste.lock timeout $P sh $S/sonda.sh '$SEC' '$ACAO' $REP 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- </dev/null >/dev/null 2>&1; cat $S/rel.txt; echo ---; cat $S/amostras.txt" | tee "$L/$N.txt"
