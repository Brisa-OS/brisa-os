#!/bin/sh
# vcmi-dentro.sh (20/12/2026, roda no tablet; chamado pelo jogos-teste, sob flock /tmp/tablet-teste.lock): inicia um mapa
# pequeno do Heroes III (--testmap do VCMI: todos os jogadores pela IA de aventura, como os inimigos de um jogo normal)
# e confere que o mapa carrega, as IAs sobem e os turnos andam. Pega o aborto de 20/12 (IA Nullkiller2 ausente).
# Linhas PASSOU/FALHOU no stdout. Configuração e jogos salvos guardados e devolvidos.
export DISPLAY=:0
fecha_jogo() {   # fecha_jogo CLASSE PROCESSO: janela (WM_DELETE) → SIGTERM → SIGKILL, 8 s cada (matar no meio de um trabalho da GPU pode travar a lima, 20/12)
  for w in $(xdotool search --onlyvisible --class "^$1\$" 2>/dev/null); do xdotool windowquit "$w" 2>/dev/null; done
  i=0; while pidof "$2" >/dev/null && [ $i -lt 6 ]; do sleep 1; i=$((i + 1)); done
  w=$(xdotool search --onlyvisible --class "^$1\$" 2>/dev/null | tail -1)   # "sair?" do jogo: Enter
  pidof "$2" >/dev/null && [ -n "$w" ] && { xdotool key --window "$w" Return 2>/dev/null; i=0; while pidof "$2" >/dev/null && [ $i -lt 8 ]; do sleep 1; i=$((i + 1)); done; }
  pidof "$2" >/dev/null && { kill $(pidof "$2"); i=0; while pidof "$2" >/dev/null && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done; }
  pidof "$2" >/dev/null && { kill -9 $(pidof "$2"); echo "  !! fechado com SIGKILL (risco para a GPU no próximo app GL)"; sleep 5; }
  return 0
}
MAPA=${VCMI_MAPA:-MAPS/good to go}
P=0; F=0
passo() { if [ "$2" = ok ]; then P=$((P + 1)); echo "  PASSOU $1 $3"; else F=$((F + 1)); echo "  FALHOU $1 $3"; fi; }
D=$(jogo-heroes3 --procura); [ -n "$D" ] || { passo mapa falha "sem os arquivos do jogo"; exit 0; }
LOG="$D/.vcmi/cache/vcmi/VCMI_Client_log.txt"; C=/root/.config/vcmi; S="$D/.vcmi/vcmi/Saves"
rm -rf /tmp/bkp/vcmi-dentro; mkdir -p /tmp/bkp/vcmi-dentro; cp -a $C /tmp/bkp/vcmi-dentro/config
[ -d "$S" ] && cp -a "$S" /tmp/bkp/vcmi-dentro/Saves
C0=$(ls /mnt/sd/logs/cores 2>/dev/null | grep -c '^core')
L0=$(wc -c < "$LOG" 2>/dev/null || echo 0)
nov() { if [ "$(wc -c < "$LOG" 2>/dev/null || echo 0)" -lt "$L0" ]; then cat "$LOG"; else tail -c +$((L0 + 1)) "$LOG"; fi; }   # só o desta rodada (o VCMI pode recriar o arquivo)
cd /
t0=$(date +%s)
VCMI_LOG_TRACE=1 jogo-heroes3 --testmap "$MAPA" > /tmp/vcmi-dentro.out 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
# mapa carregado e turnos andando. 21/12: conta só "Applied on gameState(): 16PlayerStartsTurn" (cada turno de
# jogador gera 3 linhas com PlayerStartsTurn; antes 3 linhas = 1 turno, e o "3 turnos" era na verdade o carregamento).
# Mede: carregamento (até o 1º turno) e a média dos turnos seguintes (todos os jogadores são IA no --testmap).
turnos() { nov 2>/dev/null | grep -c 'Applied on gameState(): 16PlayerStartsTurn'; }
r=; t1=; while [ $(( $(date +%s) - t0 )) -lt ${VCMI_PRAZO:-300} ]; do
  sleep 2
  nov 2>/dev/null | grep -q "Disaster happened" && { r=aborto; break; }
  [ -z "$(pidof vcmiclient)" ] && { r=morreu; break; }
  n=$(turnos); [ -z "$t1" ] && [ "$n" -ge 1 ] && t1=$(date +%s)
  [ "$n" -ge 4 ] && { r=ok; break; }
done
tm=$(( $(date +%s) - t0 ))
case "$r" in
  ok) passo mapa ok "\"$MAPA\": carregou em $((t1 - t0)) s; 3 turnos de jogador em $(( $(date +%s) - t1 )) s" ;;
  aborto) passo mapa falha "abortou: $(nov | grep -A1 'Disaster happened' | tail -1 | cut -c1-160)" ;;
  *) passo mapa falha "${r:-só $(turnos) turno(s) em ${VCMI_PRAZO:-300} s}${t1:+, carregou em $((t1 - t0)) s} ($(nov | grep -m1 'ERROR' | cut -c1-160))" ;;
esac
echo "  MEDIDA turnos carga_s=${t1:+$((t1 - t0))} total_s=$tm turnos=$(turnos) log_linhas=$(nov | grep -c .)"
nov | grep -q "Cannot open dynamic library" && passo ia falha "$(nov | grep -m1 'Cannot open dynamic library' | cut -c40-200)" || passo ia ok "IAs carregadas"
# perfil da IA (21/12): tempos que o Nullkiller escreve no log (trace ligado só no teste, VCMI_LOG_TRACE=1)
nov | awk '/Behavior .*Time taken/ { n = $NF; sub(/[^0-9].*/, "", n); b[$0 ~ /Behavior/ ? "comport" : "x"] += n; nb++ }
  /AI state updated in/ { for (i = 1; i <= NF; i++) if ($i == "in") { e += $(i + 1); ne++ } }
  /Decision made in/ { d += $NF; nd++ }
  END { printf "  MEDIDA ia estado=%d ms em %d, decisoes=%d ms em %d, comportamentos=%d ms em %d\n", e, ne, d, nd, b["comport"], nb }'

# música (MP3 pela SDL2_mixer com dr_mp3): saída de som rodando e nenhum "Cannot open Music"
st=$(cat /proc/asound/card*/pcm*p/sub0/status 2>/dev/null | grep -m1 state | tr -s ' ' | cut -d' ' -f2)
mu=$(nov | grep -m1 -iE 'Cannot open Music|Unable to play music|Mix_LoadMUS' | cut -c1-160)
if [ "$st" = RUNNING ] && [ -z "$mu" ]; then passo musica ok "som RUNNING, sem erro de música"; else passo musica falha "som=${st:-?} ${mu}"; fi
p=$(pidof vcmiclient | cut -d' ' -f1)
if [ -n "$p" ]; then
  set -- $(cat /proc/$p/stat); a=$((${14} + ${15})); sleep 10; set -- $(cat /proc/$p/stat); b=$((${14} + ${15}))
  echo "  MEDIDA mapa ram=$(( $(grep VmRSS /proc/$p/status | tr -s ' ' | cut -d' ' -f2) / 1024 )) MB cpu=$(( (b - a) * 100 / 1000 ))%"
  passo vivo_mapa ok "pid $p"
else passo vivo_mapa falha "o vcmiclient não está mais rodando"; fi
fecha_jogo vcmiclient vcmiclient
C1=$(ls /mnt/sd/logs/cores 2>/dev/null | grep -c '^core')
[ "$C1" -eq "$C0" ] && passo core_mapa ok "" || passo core_mapa falha "$(ls -t /mnt/sd/logs/cores | head -1)"
rm -rf $C; cp -a /tmp/bkp/vcmi-dentro/config $C
rm -rf "$S"; [ -d /tmp/bkp/vcmi-dentro/Saves ] && cp -a /tmp/bkp/vcmi-dentro/Saves "$S"
echo "RESULTADO vcmi-dentro: $P/$((P + F))"
