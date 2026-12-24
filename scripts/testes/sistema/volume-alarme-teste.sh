#!/bin/sh
# volume-alarme-teste.sh (23/12, docs/13 SI1/SI4) — teste automático do volume lembrado (ponto único "volume") e do
# alarme que toca em laço (Relógio 1.2 + despertador). Roda no tablet (BusyBox, de /tmp/va, DISPLAY=:0) ou no servidor
# (Xvfb + matchbox, BusyBox no PATH, amixer e aplay de mentira). Tudo numa área isolada ($T): o arquivo de volume é o
# $T/volume (VOLUME_ARQ), os alarmes ficam em $T/rel (RELOGIO_DIR), o despertador de teste tem outra trava. Do sistema de
# verdade só o volume do amplificador é mexido, BAIXO (5–10%, Alan perto), e volta a 25% no fim (tablet).
#   B=<pasta com relogio despertador volume S96audio [teclas lancador configuracoes brisa-classica]>
#   VIVO=1: também o alarme "daqui a 1 min" esperando o minuto virar (até 75 s; no tablet fica de fora por padrão)
# Relatório: /tmp/volume-alarme-teste.txt (PASSOU/FALHOU por passo + RESUMO).
B=${B:-/tmp/va}
T=/tmp/volume-alarme-teste; R=/tmp/volume-alarme-teste.txt
rm -rf "$T"; mkdir -p "$T/bin" "$T/rel"
: > "$R"; ok=0; falha=0
passo() {   # id desc resultado(0=ok) detalhe
  if [ "$3" = 0 ]; then st=PASSOU; ok=$((ok + 1)); else st=FALHOU; falha=$((falha + 1)); fi
  printf '%-4s %-7s %s — %s\n' "$1" "$st" "$2" "$4" | tee -a "$R"
}
echo "volume-alarme-teste — $(date '+%d/%m/%Y %H:%M:%S') — $(cat /etc/estacao-build 2>/dev/null || uname -n)" | tee -a "$R"
export PATH="$B:$T/bin:$PATH" VOLUME_ARQ=$T/volume VOLUME_SEM_AVISO=1   # SEM_AVISO: nada de SIGUSR1 ao lançador de verdade
REAL=1
if ! command -v amixer >/dev/null 2>&1; then   # servidor: amixer e aplay de mentira
  REAL=0
  cat > "$T/bin/amixer" <<'EOF'
#!/bin/sh
F=/tmp/volume-alarme-teste/amixer.v; v=$(cat $F 2>/dev/null || echo 40); q=0
for a; do case $a in -q) q=1 ;; *%+) v=$((v + ${a%\%+})) ;; *%-) v=$((v - ${a%\%-})) ;; *%) v=${a%\%} ;; esac; done
[ $v -gt 100 ] && v=100; [ $v -lt 0 ] && v=0
echo $v > $F; [ $q = 1 ] || echo "  Mono: 16 [$v%] [-47.00dB]"
EOF
  printf '#!/bin/sh\nsleep 1\nexit 0\n' > "$T/bin/aplay"
  chmod +x "$T/bin/amixer" "$T/bin/aplay"
fi
mix() { amixer -c0 get 'Power Amplifier' 2>/dev/null | sed -n 's/.*\[\([0-9]*\)%\].*/\1/p' | head -1; }
arq() { cat "$VOLUME_ARQ" 2>/dev/null; }
perto() { case "$1$2" in ''|*[!0-9]*) return 1 ;; esac; d=$(($1 - $2)) && [ $d -ge -2 ] && [ $d -le 2 ]; }   # % do amixer arredonda (0..63)
espera() {   # segundos comando... : repete a cada 0,5 s até dar certo
  n=$(($1 * 2)); shift
  while [ $n -gt 0 ]; do "$@" && return 0; sleep 0.5 2>/dev/null || sleep 1; n=$((n - 1)); done; return 1
}

# ---------------- volume: ponto único ----------------
r=$(volume 8); passo V1 "volume N: põe no amixer e grava" "$(perto "$(mix)" 8 && [ "$(arq)" = "$(mix)" ] && [ "$r" = "$(mix)" ]; echo $?)" "saída=$r amixer=$(mix) arquivo=$(arq)"
a=$(volume +5); b=$(volume -5)   # (no codec o passo de 5% arredonda: 8→17 no tablet)
[ "${a:-0}" -ge 11 ] && [ "${a:-0}" -le 19 ] && perto "$b" 8 && [ "$(arq)" = "$b" ]; passo V2 "botões (+5/−5): sobe, desce e grava cada mudança" $? "+5→$a −5→$b arquivo=$(arq)"
amixer -c0 -q set 'Power Amplifier' 10% >/dev/null; sh "$B/S96audio" stop
[ "$(arq)" = "$b" ]; passo V3 "desligar (stop) com o volume do alarme no ar: arquivo NÃO muda" $? "amixer=$(mix) arquivo=$(arq) (era $b)"
sh "$B/S96audio" start >/dev/null 2>&1
perto "$(mix)" "$b"; passo V4 "reinício simulado (stop/start): volta ao volume escolhido" $? "arquivo=$(arq) → amixer $(mix)"
volume abc >/dev/null 2>&1; rc=$?; s=$(volume salvo)
[ $rc = 2 ] && [ "$s" = "$b" ]; passo V5 "argumento inválido recusado (2); 'volume salvo' lê o arquivo" $? "rc=$rc salvo=$s"
# quem chama o "volume" (binários do mesmo build): teclas, lançador, Configurações, Clássica/Retrô
q=""; for x in teclas lancador configuracoes brisa-classica; do
  [ -f "$B/$x" ] || { q="$q $x:ausente"; continue; }
  grep -q "volume" "$B/$x" && grep -aq "VOLUME_SEM_AVISO=1 volume\|volume +5" "$B/$x" || q="$q $x:sem-volume"
  grep -aq "killall -USR1 lancador" "$B/$x" && q="$q $x:killall-antigo"
done
case "$q" in *sem-volume*|*killall*) r=1 ;; *) r=0 ;; esac
passo V6 "teclas, lançador, Configurações e Clássica usam o comando volume" $r "${q:- todos}"

# ---------------- alarme ----------------
volume 5 >/dev/null; V0=$(mix)   # volume "do usuário" antes do alarme (baixo)
export RELOGIO_DIR=$T/rel REL_LOG=$T/toque.log REL_VOLUME=10 DESP_AVISO=$T/bin/aviso-desp
printf '#!/bin/sh\necho "$*" >> %s/desp.log\n' "$T" > "$T/bin/aviso-desp"; chmod +x "$T/bin/aviso-desp"
janela() { xdotool search --class relogio-toque 2>/dev/null | head -1; }
n_aplay() { grep -c ' aplay ' "$REL_LOG" 2>/dev/null || echo 0; }
toca_parar() {   # toca no "Parar" da tela do alarme (zona 2: metade direita, 104 px acima da base)
  w=$(janela); [ -n "$w" ] || return 1
  eval "$(xdotool getwindowgeometry --shell "$w")"
  bw=$(( (WIDTH - 80) / 2 )); x=$(( 50 + bw + bw / 2 )); y=$(( HEIGHT - 104 + 38 ))
  xdotool mousemove --window "$w" $x $y click 1
}
desp() {   # despertador de teste em segundo plano (laço inteiro, outra trava, tudo em $T/rel)
  DESP_TRAVA=$T/desp.lock DESP_LACO=1 REL_LIMITE=${1:-30} timeout ${2:-60} despertador > "$T/desp.out" 2>&1 &
  DP=$!
}
agora=$(date +%s); h1=$(date -d "@$((agora - 120))" +%H:%M 2>/dev/null)
printf '1\t%s\t0\t1\tTeste A\n' "$h1" > "$T/rel/alarmes.txt"
touch -d "@$((agora - 3 * 3600))" "$T/rel/alarmes.txt" 2>/dev/null || touch -d "$(date -d "@$((agora - 3 * 3600))" '+%Y-%m-%d %H:%M:%S')" "$T/rel/alarmes.txt"
desp 30 40
espera 8 sh -c '[ -n "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; w=$(janela)
at=$(cut -f4 "$T/rel/alarmes.txt"); l=$(cat "$T/desp.log" 2>/dev/null)
[ -n "$w" ] && [ "$at" = 0 ] && case "$l" in *"Alarme $h1 · Teste A"*) true ;; *) false ;; esac
passo A1 "alarme perdido há 2 min (tablet ligando) TOCA (tela + aviso, uma vez: desliga)" $? "janela=${w:-nenhuma} ativo=$at aviso «$l»"
sleep 4; n1=$(n_aplay); vm=$(mix); sleep 3; n2=$(n_aplay)
[ "$n2" -gt "$n1" ] && [ "$n1" -ge 2 ] && perto "$vm" 10 && ! grep -q 'rc=[1-9]' "$REL_LOG"
passo A2 "som em laço: aplay repetindo, todos rc=0, no volume do alarme (10%)" $? "aplay $n1→$n2 em 3 s, amixer=$vm, falhas=$(grep -c 'rc=[1-9]' "$REL_LOG")"
toca_parar; espera 4 sh -c '[ -z "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; sem=$?
n3=$(n_aplay); sleep 2; n4=$(n_aplay)
[ $sem = 0 ] && grep -q ' fim$' "$REL_LOG" && [ "$n4" = "$n3" ] && perto "$(mix)" "$V0" && [ "$(arq)" = "$V0" ]
passo A3 "Parar: fecha, o som para e o volume volta ao de antes; arquivo intacto" $? "janela fechou=$([ $sem = 0 ] && echo sim || echo não) aplay $n3→$n4 amixer=$(mix) (antes $V0) arquivo=$(arq)"
kill $DP 2>/dev/null; wait $DP 2>/dev/null

# sem toque: para sozinho no prazo (REL_LIMITE curto) e devolve o volume; a tela fica ("não atendido") até fechar
: > "$REL_LOG"
REL_LIMITE=6 relogio --toque alarme "Teste B" "$(date +%H:%M)" > "$T/toqueB.out" 2>&1 & RP=$!
espera 6 sh -c '[ -n "$(xdotool search --class relogio-toque 2>/dev/null)" ]'
sleep 3; vm=$(mix); espera 8 grep -q ' fim$' "$REL_LOG"; fim=$?; n3=$(n_aplay); sleep 2; n4=$(n_aplay)
[ $fim = 0 ] && perto "$vm" 10 && [ "$n4" = "$n3" ] && perto "$(mix)" "$V0" && kill -0 $RP 2>/dev/null
passo A4 "sem toque: para sozinho no prazo (10 min; teste 6 s) e devolve o volume" $? "fim=$([ $fim = 0 ] && echo sim || echo não) amixer no toque=$vm depois=$(mix) aplay $n3→$n4"
kill -TERM $RP 2>/dev/null; espera 4 sh -c "! kill -0 $RP 2>/dev/null"; wait $RP 2>/dev/null

# SIGTERM (desligar/reiniciar) no meio, com o usuário mudando o volume durante o alarme: vale a escolha dele
: > "$REL_LOG"
relogio --toque alarme "Teste C" "$(date +%H:%M)" > "$T/toqueC.out" 2>&1 & RP=$!
espera 6 sh -c '[ -n "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; sleep 2
volume 7 >/dev/null; sleep 1; kill -TERM $RP; espera 4 sh -c "! kill -0 $RP 2>/dev/null"; morto=$?; wait $RP 2>/dev/null
n3=$(n_aplay); sleep 2; n4=$(n_aplay)
[ $morto = 0 ] && grep -q ' fim$' "$REL_LOG" && [ "$n4" = "$n3" ] && perto "$(mix)" 7 && [ "$(arq)" = "$(volume salvo)" ] && perto "$(arq)" 7
passo A5 "SIGTERM no meio: sai, o som para (sem laço órfão); volume = o que o usuário escolheu" $? "saiu=$([ $morto = 0 ] && echo sim || echo não) aplay $n3→$n4 amixer=$(mix) arquivo=$(arq)"

if [ "${VIVO:-0}" = 1 ]; then   # alarme "daqui a 1 min" de verdade: o laço do despertador dispara na virada do minuto
  volume 5 >/dev/null; : > "$REL_LOG"; agora=$(date +%s); h2=$(date -d "@$((agora + 60))" +%H:%M)
  printf '2\t%s\t127\t1\tTeste D\n' "$h2" > "$T/rel/alarmes.txt"
  desp 30 100
  espera 75 sh -c '[ -n "$(xdotool search --class relogio-toque 2>/dev/null)" ]'; w=$(janela); sleep 4; n1=$(n_aplay)
  [ -n "$w" ] && [ "$n1" -ge 2 ] && [ "$(cut -f4 "$T/rel/alarmes.txt")" = 1 ]
  passo A6 "alarme para daqui a 1 min toca na hora, em laço (diário: continua ligado)" $? "hora=$h2 janela=${w:-nenhuma} aplay=$n1"
  toca_parar; espera 4 sh -c '[ -z "$(xdotool search --class relogio-toque 2>/dev/null)" ]'
  kill $DP 2>/dev/null; wait $DP 2>/dev/null
fi

for p in $(pidof relogio 2>/dev/null); do   # sobra de teste (só os nossos: ambiente com REL_LOG de teste)
  grep -q "REL_LOG=$T" /proc/$p/environ 2>/dev/null && kill -TERM $p
done
[ $REAL = 1 ] && amixer -c0 -q set 'Power Amplifier' 25%
echo "RESUMO: $ok passaram, $falha falharam ($((ok * 100 / (ok + falha)))%)" | tee -a "$R"
