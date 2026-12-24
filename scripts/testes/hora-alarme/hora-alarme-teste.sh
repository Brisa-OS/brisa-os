#!/bin/sh
# hora-alarme-teste.sh (23/12, retorno do Alan) — teste automático de:
#   AL  alarme do Relógio 1.3: volume do alarme (100%) só enquanto toca, pelo "volume temp" (sem gravar o lembrado), e som em
#       laço contínuo (um aplay só, alimentado por cano; sem buraco entre as repetições)
#   CL  Brisa Clássica 1.2: hora/data da barra e do relógio grande → Relógio/Calendário; hora da barra e grande juntas no
#       minuto; opção "Mostrar a hora na barra" (classica_hora_barra)
#   TR  Retrô: brisa-classica --toque-relogio (lado do dedo no relógio do IceWM → data/hora)
# Roda no tablet (BusyBox, de /tmp/ha, DISPLAY=:0, só AL; amixer/aplay de verdade, som BAIXO: REL_VOLUME=10, volta a 25%)
# ou no servidor (Xvfb + matchbox; amixer de mentira e aplay de mentira em python, no ritmo real, que grava o PCM para medir o
# silêncio entre as repetições). Área isolada: $T (VOLUME_ARQ, RELOGIO_DIR, REL_LOG).
#   B=<pasta com relogio volume [brisa-classica]>   PARTES="al cl tr" (padrão: al; o servidor passa as três)
# Relatório: /tmp/hora-alarme-teste.txt (PASSOU/FALHOU por passo + RESUMO).
B=${B:-/tmp/ha}; PARTES=${PARTES:-al}
T=/tmp/hora-alarme-teste; R=/tmp/hora-alarme-teste.txt
rm -rf "$T"; mkdir -p "$T/bin" "$T/rel"
: > "$R"; ok=0; falha=0
passo() {   # id desc resultado(0=ok) detalhe
  if [ "$3" = 0 ]; then st=PASSOU; ok=$((ok + 1)); else st=FALHOU; falha=$((falha + 1)); fi
  printf '%-4s %-7s %s — %s\n' "$1" "$st" "$2" "$4" | tee -a "$R"
}
echo "hora-alarme-teste — $(date '+%d/%m/%Y %H:%M:%S') — $(cat /etc/estacao-build 2>/dev/null || uname -n) — partes: $PARTES" | tee -a "$R"
export PATH="$B:$T/bin:$PATH" VOLUME_ARQ=$T/volume VOLUME_SEM_AVISO=1
espera() { n=$(($1 * 4)); shift; while [ $n -gt 0 ]; do "$@" && return 0; sleep 0.25 2>/dev/null || sleep 1; n=$((n - 1)); done; return 1; }
REAL=1
if ! command -v amixer >/dev/null 2>&1; then   # servidor: amixer de mentira; aplay de mentira no ritmo real (grava o PCM)
  REAL=0
  cat > "$T/bin/amixer" <<'EOA'
#!/bin/sh
F=/tmp/hora-alarme-teste/amixer.v; v=$(cat $F 2>/dev/null || echo 40); q=0
for a; do case $a in -q) q=1 ;; *%+) v=$((v + ${a%\%+})) ;; *%-) v=$((v - ${a%\%-})) ;; *%) v=${a%\%} ;; esac; done
[ $v -gt 100 ] && v=100; [ $v -lt 0 ] && v=0
echo $v > $F; [ $q = 1 ] || echo "  Mono: 16 [$v%] [-47.00dB]"
EOA
  cat > "$T/bin/aplay" <<'EOA'
#!/usr/bin/env python3
# aplay de mentira: lê o stdin no ritmo do áudio (taxa × canais × 2 bytes/s) e grava em /tmp/hora-alarme-teste/pcm-<pid>.raw
import sys, os, time
a = sys.argv[1:]; taxa = int(a[a.index('-r') + 1]) if '-r' in a else 22050; can = int(a[a.index('-c') + 1]) if '-c' in a else 1
if '-' not in a: time.sleep(1); sys.exit(0)
bps = taxa * can * 2; out = open('/tmp/hora-alarme-teste/pcm-%d.raw' % os.getpid(), 'wb'); t0 = time.time(); n = 0
while True:
    b = sys.stdin.buffer.read(bps // 20)
    if not b: break
    out.write(b); out.flush(); n += len(b)
    dt = n / bps - (time.time() - t0)
    if dt > 0: time.sleep(dt)
EOA
  chmod +x "$T/bin/amixer" "$T/bin/aplay"
fi
mix() { amixer -c0 get 'Power Amplifier' 2>/dev/null | sed -n 's/.*\[\([0-9]*\)%\].*/\1/p' | head -1; }
arq() { cat "$VOLUME_ARQ" 2>/dev/null; }
perto() { case "$1$2" in ''|*[!0-9]*) return 1 ;; esac; d=$(($1 - $2)) && [ $d -ge -2 ] && [ $d -le 2 ]; }
janela() { xdotool search --class relogio-toque 2>/dev/null | head -1; }
aplays() { # pids de aplay filhos do nosso teste (ambiente com o REL_LOG de teste)
  for p in $(pidof aplay 2>/dev/null) $(pgrep -f "$T/bin/aplay" 2>/dev/null); do grep -q "REL_LOG=$T" /proc/$p/environ 2>/dev/null && echo $p; done | sort -u; }
toca_botao() {   # 1 = Soneca (metade esquerda), 2 = Parar (metade direita), na faixa de 104 px acima da base
  w=$(janela); [ -n "$w" ] || return 1
  eval "$(xdotool getwindowgeometry --shell "$w")"
  bw=$(( (WIDTH - 80) / 2 )); y=$(( HEIGHT - 104 + 38 ))
  if [ "$1" = 1 ]; then x=$(( 30 + bw / 2 )); else x=$(( 50 + bw + bw / 2 )); fi
  xdotool mousemove --window "$w" $x $y click 1
}

# ======================================================================== AL — alarme
case " $PARTES " in *" al "*)
export RELOGIO_DIR=$T/rel REL_LOG=$T/toque.log
# AL1 volume temp
volume 20 >/dev/null; s0=$(arq)
r=$(volume temp 60); rc=$?; m=$(mix); volume temp abc >/dev/null 2>&1; rc2=$?
[ $rc = 0 ] && perto "$m" 60 && [ "$(arq)" = "$s0" ] && [ $rc2 = 2 ]
passo AL1 "volume temp N: muda só o amplificador (não grava o lembrado); inválido → 2" $? "rc=$rc saída=$r amixer=$m arquivo=$(arq) (era $s0) inválido rc=$rc2"
volume temp "$s0" >/dev/null
# volume do alarme: no tablet BAIXO (Alan perto: REL_VOLUME, 10%); no servidor o padrão (100%)
if [ $REAL = 1 ]; then export REL_VOLUME=${REL_VOLUME:-10}; volume 5 >/dev/null; ALVO=$REL_VOLUME; else unset REL_VOLUME; volume 30 >/dev/null; ALVO=100; fi
V0=$(mix); S0=$(arq)
: > "$REL_LOG"
relogio --toque alarme "Teste laço" "$(date +%H:%M)" > "$T/toque1.out" 2>&1 & RP=$!
espera 6 sh -c '[ -n "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; w=$(janela)
sleep 2; vm=$(mix); a1=$(aplays | tr '\n' ' '); r1=$(grep -c ' rep ' "$REL_LOG")
sleep 4; a2=$(aplays | tr '\n' ' '); r2=$(grep -c ' rep ' "$REL_LOG"); nap=$(grep -c ' aplay pid=' "$REL_LOG")
perto "$vm" "$ALVO" && [ "$(arq)" = "$S0" ]
passo AL2 "tocando: volume do alarme ($ALVO%) sem gravar o lembrado" $? "antes=$V0 tocando=$vm arquivo=$(arq) (era $S0)"
per=$(sed -n 's/.*laco periodo_ms=\([0-9]*\).*/\1/p' "$REL_LOG" | head -1); pz=$(sed -n 's/.*pausa_ms=\([0-9]*\).*/\1/p' "$REL_LOG" | head -1)
und=$(grep -ci 'underrun' "$REL_LOG")
[ -n "$w" ] && [ -n "$a1" ] && [ "$a1" = "$a2" ] && [ "$nap" = 1 ] && [ "$r2" -gt "$r1" ] && [ "$und" = 0 ]
passo AL3 "laço contínuo: UM aplay o tempo todo (mesmo pid em 6 s), repetições escritas sem parar, sem underrun" $? "aplay $a1→ $a2(iniciados: $nap) repetições $r1→$r2 período ${per}ms pausa interna ${pz}ms underrun=$und"
if [ $REAL = 0 ]; then   # silêncio entre as repetições no PCM que o "aplay" recebeu
  f=$(ls -t $T/pcm-*.raw 2>/dev/null | head -1)
  med=$(python3 - "$f" <<'EOP'
import sys, struct
d = open(sys.argv[1], 'rb').read(); n = len(d) // 2; s = struct.unpack('<%dh' % n, d[:n * 2]); taxa = 22050.0
corr = 0; ini = None; runs = []
for i, v in enumerate(s):
    if abs(v) < 300: corr += 1
    else:
        if ini is not None and corr > taxa * 0.02: runs.append(corr)
        ini = ini if ini is not None else i; corr = 0
print("%.1f %d %.1f" % (max(runs) / taxa * 1000 if runs else -1, len(runs), n / taxa))
EOP
)
  set -- $med; mx=${1:-0}; nr=${2:-0}; dur=${3:-0}; mxi=${mx%.*}
  [ "${mxi:-999}" -le $(( ${pz:-0} + 5 )) ] && [ "${mxi:-999}" -lt 200 ] && [ "$nr" -ge 4 ]
  passo AL4 "silêncio entre repetições ≤ pausa interna do som (+5 ms): emenda sem buraco" $? "maior silêncio ${mx} ms em ${dur} s de som (${nr} pausas); pausa interna do arquivo ${pz} ms; emenda extra $(( mxi - ${pz:-0} )) ms (antes: ~430 ms do fim do arquivo + 250 ms de espera + partida do aplay)"
fi
toca_botao 2; espera 4 sh -c '[ -z "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; fechou=$?
sleep 1; a3=$(aplays | tr '\n' ' ')
[ $fechou = 0 ] && [ -z "$a3" ] && grep -q ' fim$' "$REL_LOG" && perto "$(mix)" "$V0" && [ "$(arq)" = "$S0" ]
passo AL5 "Parar: o som para (aplay morto) e o volume volta ao de antes; arquivo intacto" $? "fechou=$([ $fechou = 0 ] && echo sim || echo não) aplay restante=«$a3» amixer=$(mix) (antes $V0) arquivo=$(arq)"
wait $RP 2>/dev/null
if [ $REAL = 0 ]; then   # Soneca (só no servidor: no tablet o despertador de verdade leria a soneca)
  : > "$REL_LOG"; rm -f /tmp/relogio-soneca
  relogio --toque alarme "Teste soneca" "$(date +%H:%M)" > "$T/toque2.out" 2>&1 & RP=$!
  espera 6 sh -c '[ -n "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; sleep 2; vm=$(mix)
  toca_botao 1; espera 4 sh -c '[ -z "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; fechou=$?; sleep 1
  [ $fechou = 0 ] && perto "$vm" "$ALVO" && [ -z "$(aplays)" ] && perto "$(mix)" "$V0" && [ -s /tmp/relogio-soneca ]
  passo AL6 "Soneca: para o som, devolve o volume e marca a soneca" $? "tocando=$vm depois=$(mix) (antes $V0) soneca=«$(cut -f2 /tmp/relogio-soneca 2>/dev/null)»"
  rm -f /tmp/relogio-soneca; wait $RP 2>/dev/null
fi
# lembrete: toca 2 vezes e para sozinho (o laço finito também sai do cano), devolvendo o volume
: > "$REL_LOG"
relogio --toque lembrete "Teste lembrete" "$(date +%H:%M)" > "$T/toque3.out" 2>&1 & RP=$!
espera 6 sh -c '[ -n "$(xdotool search --class relogio-toque 2>/dev/null)" ]'
espera 8 grep -q 'aplay fim rc=0 reps=2' "$REL_LOG"; fim=$?; sleep 1
[ $fim = 0 ] && [ -z "$(aplays)" ]
passo AL7 "lembrete: toca 2 vezes no mesmo aplay e para sozinho" $? "$(grep -E 'rep |aplay fim' "$REL_LOG" | tr '\n' ' ')"
kill -TERM $RP 2>/dev/null; espera 4 sh -c "! kill -0 $RP 2>/dev/null"; wait $RP 2>/dev/null
perto "$(mix)" "$V0"; passo AL8 "depois do lembrete fechado: volume de volta" $? "amixer=$(mix) (antes $V0)"
for p in $(pidof relogio 2>/dev/null); do grep -q "REL_LOG=$T" /proc/$p/environ 2>/dev/null && kill -TERM $p; done
;; esac

# ======================================================================== CL — Brisa Clássica (servidor: casca de teste no Xvfb)
case " $PARTES " in *" cl "*)
E=$T/classica-estado; L=$T/hora.log; touch /tmp/classica-seco /tmp/interface-teste.on
CONF=/tmp/estacao.conf; [ -d /mnt/sd/lost+found ] && CONF=/mnt/sd/estacao.conf
cp "$CONF" "$T/conf.antes" 2>/dev/null; sed -i '/^classica_hora_barra=/d' "$CONF" 2>/dev/null
CLASSICA_ESTADO=$E CLASSICA_HORA_LOG=$L brisa-classica > "$T/classica.out" 2>&1 & CP=$!
espera 8 grep -q '^zona_hora=' "$E"; sleep 1
est() { sed -n "s/^$1=//p" "$E" | head -1; }
toca() { xdotool mousemove "$1" "$2" click 1; sleep 0.5; }
set -- $(est zona_hora); hx=$(( ($1 + $2) / 2 )); set -- $(est zona_data); dx=$(( ($1 + $2) / 2 )); by=$(( $(est barra) / 2 ))
toca $hx $by; t1=$(est toque_relogio); toca $dx $by; t2=$(est toque_relogio)
[ "$t1" = relogio ] && [ "$t2" = calendario ]
passo CL1 "barra: tocar na hora abre o Relógio e na data o Calendário" $? "hora (x=$hx) → $t1; data (x=$dx) → $t2"
set -- $(est relogio); if [ $# = 4 ]; then
  rx=$(( $1 + $3 / 2 )); toca $rx $(( $2 + 30 )); t3=$(est toque_relogio); toca $rx $(( $2 + $4 - 12 )); t4=$(est toque_relogio)
  [ "$t3" = relogio ] && [ "$t4" = calendario ]; passo CL2 "relógio grande: hora → Relógio, data → Calendário" $? "hora → $t3; data → $t4"
else passo CL2 "relógio grande: hora → Relógio, data → Calendário" 1 "sem relógio grande no estado (dock?)"; fi
# opção: esconder a hora da barra (SIGHUP como as Configurações)
echo "classica_hora_barra=0" >> "$CONF"; kill -HUP $CP; espera 4 sh -c "grep -q '^hora_barra=0' $E"
set -- $(est zona_data); dx2=$(( ($1 + $2) / 2 )); zh=$(est zona_hora); toca $dx2 $by; t5=$(est toque_relogio)
sed -i '/^classica_hora_barra=/d' "$CONF"; kill -HUP $CP; espera 4 sh -c "grep -q '^hora_barra=1' $E"; hb=$(est hora_barra)
[ "$zh" = "-1 -1" ] && [ "$t5" = calendario ] && [ "$hb" = 1 ]
passo CL3 "\"Mostrar a hora na barra\" desligado: some a hora, a data vai para o lugar e continua abrindo o Calendário; religado volta" $? "zona_hora=«$zh» data x=$dx2 → $t5; religado hora_barra=$hb"
# sincronia na virada do minuto (até 62 s)
: > "$L"; m0=$(date +%M); espera 63 sh -c "[ \$(date +%M) != $m0 ]"; sleep 2
hm=$(date +%H:%M); lb=$(grep "^barra $hm" "$L" | head -1 | cut -d' ' -f3); lr=$(grep "^relogio $hm" "$L" | head -1 | cut -d' ' -f3)
dif=$(awk -v a="$lb" -v b="$lr" 'BEGIN { d = a - b; if (d < 0) d = -d; printf "%d", d * 1000 }')
atr=$(awk -v a="$lb" -v b="$lr" 'BEGIN { m = (a > b ? a : b); s = int(m); printf "%d", (m - (s - s % 60)) * 1000 }')
[ -n "$lb" ] && [ -n "$lr" ] && [ "$dif" -le 150 ] && [ "$atr" -le 600 ]
passo CL4 "hora da barra e relógio grande viram juntos no minuto (≤ 150 ms entre os dois, ≤ 0,6 s depois do :00)" $? "$hm: barra $lb, grande $lr → diferença ${dif} ms, ${atr} ms depois do :00"
# repouso: acordadas em 30 s (cada desenho da barra/relógio fora do minuto seria um ciclo a mais) e CPU
t0=$(awk '{print $14+$15}' /proc/$CP/stat); sleep 20; t1=$(awk '{print $14+$15}' /proc/$CP/stat)
[ $((t1 - t0)) -le 3 ]; passo CL5 "repouso da Clássica: ≤ 3 tiques de CPU em 20 s" $? "$((t1 - t0)) tiques"
kill -TERM $CP 2>/dev/null; wait $CP 2>/dev/null
[ -f "$T/conf.antes" ] && cp "$T/conf.antes" "$CONF"; rm -f /tmp/classica-seco /tmp/interface-teste.on
;; esac

# ======================================================================== TR — Retrô: --toque-relogio (xclock no lugar do relógio do IceWM)
case " $PARTES " in *" tr "*)
xclock -digital -strftime '%d/%m %H:%M' -geometry 120x28+640+446 -xrm '*overrideRedirect: True' > /dev/null 2>&1 & XC=$!; sleep 1.5
xdotool mousemove 655 460; e=$(CLASSICA_TOQUE_SECO=1 brisa-classica --toque-relogio); xdotool mousemove 745 460; h=$(CLASSICA_TOQUE_SECO=1 brisa-classica --toque-relogio)
xdotool mousemove 300 200; f=$(CLASSICA_TOQUE_SECO=1 brisa-classica --toque-relogio)
[ "$e" = data ] && [ "$h" = hora ] && [ "$f" = hora ]
passo TR1 "Retrô: dedo na data do relógio → Calendário, na hora → Relógio (fora de um relógio: Relógio)" $? "esquerda=$e direita=$h fora=$f"
kill $XC 2>/dev/null
;; esac
[ $REAL = 1 ] && amixer -c0 -q set 'Power Amplifier' 25%
tot=$((ok + falha)); [ $tot -gt 0 ] || tot=1
echo "RESUMO: $ok passaram, $falha falharam ($((ok * 100 / tot))%)" | tee -a "$R"
