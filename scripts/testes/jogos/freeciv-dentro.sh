#!/bin/sh
# freeciv-dentro.sh (21/12/2026, roda no tablet; jogos-teste ou avulso, sob flock /tmp/tablet-teste.lock): partida
# de verdade do Freeciv com toques: menu → Iniciar Novo Jogo → (servidor local sobe, ~60–100 s) → Iniciar → mapa;
# "segurar e arrastar" começando fora do mapa (área preta: derrubava o cliente, patch 0004); fim de turno
# (Shift+Return) conferido pelos salvamentos automáticos do servidor (1 por turno); CPU/RAM, core, OOM, GPU.
# FC_BIN=<pasta> usa um freeciv-sdl2 de teste (iterar ao vivo). Estado do jogador guardado e devolvido. Som mudo.
export DISPLAY=:0
AQUI=$(dirname "$0"); export PATH="$AQUI:$PATH"
P=0; F=0; R=/tmp/freeciv-dentro; mkdir -p $R
passo() { if [ "$2" = ok ]; then P=$((P + 1)); echo "  PASSOU $1 $3"; else F=$((F + 1)); echo "  FALHOU $1 $3"; fi; }
num() { v=${1#*$2=}; echo "${v%% *}"; }
seg() { echo $(( $(cut -d. -f1 /proc/uptime) - T0 )); }
ativa() { wa=$(xdotool getactivewindow 2>/dev/null); case " $(xdotool search --onlyvisible --class '^freeciv$' 2>/dev/null | tr '\n' ' ')" in *" $wa "*) return 0 ;; esac; return 1; }
toque() { ativa || { echo "  (janela ativa não é o Freeciv: toque não enviado)"; return 1; }; printf '%s\n' "$@" | toque-virtual > /dev/null 2>&1; }
foto() { tela-foto -o $R/$1.png; }
vivo() { [ -n "$(pidof freeciv-sdl2)" ]; }
mem() { p=$(pidof freeciv-sdl2 | cut -d' ' -f1); [ -n "$p" ] && echo "RSS=$(( $(grep VmRSS /proc/$p/status | tr -s ' ' | cut -d' ' -f2) / 1024 ))MB livre=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo)MB"; }
cpu() { p=$(pidof freeciv-sdl2 | cut -d' ' -f1); [ -z "$p" ] && { echo 0; return; }; a=$(cut -d' ' -f14,15 /proc/$p/stat); sleep 5; b=$(cut -d' ' -f14,15 /proc/$p/stat); echo $(( ( ${b% *} + ${b#* } - ${a% *} - ${a#* } ) / 5 )); }
manter() { kill -USR1 $(cat /tmp/standby-tela.pid 2>/dev/null) 2>/dev/null; }
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%
E0=/root/.freeciv; rm -rf /tmp/bkp/freeciv-dentro; mkdir -p /tmp/bkp/freeciv-dentro; [ -d $E0 ] && cp -a $E0 /tmp/bkp/freeciv-dentro/
trap 'amixer -q set "Power Amplifier" ${V:-25%}' EXIT INT TERM
c0=$(ls /mnt/sd/logs/cores 2>/dev/null | grep -c '^core'); o0=$(dmesg | grep -ci 'killed process'); g0=$(dmesg | grep -cE 'lima.*(page fault|job timeout)')
# FC_SEM_ANIM=1: mede o custo da animação do cursor (opção do cliente, sem patch)
[ -n "$FC_SEM_ANIM" ] && [ -f $E0/freeciv-client-rc-3.2 ] && sed -i 's/^gui_sdl2_do_cursor_animation=TRUE/gui_sdl2_do_cursor_animation=FALSE/' $E0/freeciv-client-rc-3.2
S=$E0/saves; mkdir -p $S; ls $S > $R/saves-antes.txt 2>/dev/null
cd /; T0=$(cut -d. -f1 /proc/uptime)
[ -n "$FC_BIN" ] && export PATH="$FC_BIN:$PATH"
setsid jogo-freeciv > $R/saida.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; until ativa || [ $i -ge 60 ]; do sleep 1; i=$((i + 1)); done
# 23/12: espera o menu aparecer (até 60 s) em vez de 12 s fixos: com o tablet ocupado a 1ª pintura atrasou (22/12) e o
# toque em "Iniciar Novo Jogo" caía antes do menu existir (docs/30: esperar o estado, nunca sleep fixo)
sleep 8; i=0; f=$(foto menu); while [ "$(num "$f" lum)" -ge 120 ] && [ $i -lt 26 ]; do sleep 2; i=$((i + 1)); manter; f=$(foto menu); done
sleep 2; manter
[ "$(num "$f" lum)" -lt 120 ] && ativa && passo menu ok "$(seg) s ($(mem))" || passo menu falha "$f"
# Iniciar Novo Jogo; o servidor local sobe (tela parada no fundo do menu) até aparecer a sala (fundo claro)
# toque com confirmação: o 1º toque às vezes não pega (o mesmo do TH); se a tela não mudou em 5 s, toca de novo (até 3x)
toca_ate_mudar() { # toca_ate_mudar X Y NOME
  foto "$3-antes" > /dev/null; n=0
  while [ $n -lt 3 ]; do toque "t $1 $2"; n=$((n + 1)); sleep 5; d=$(num "$(tela-foto -o $R/$3-depois.png -r $R/$3-antes.png)" dif); [ "${d%.*}" -ge 5 ] 2>/dev/null && break; done
  echo "  ($3: $n toque(s), tela mudou ${d}%)"; }
# 22/12 (patch 0006): o aviso "Carregando a partida…" (caixa azul-escura 24,36,52 no meio) aparece enquanto o servidor sobe
perto() { r=${1%%,*}; b=${1##*,}; g=${1#*,}; g=${g%,*}; [ $((r - 24)) -le 30 ] && [ $((24 - r)) -le 30 ] && [ $((g - 36)) -le 30 ] && [ $((36 - g)) -le 30 ] && [ $((b - 52)) -le 30 ] && [ $((52 - b)) -le 30 ]; }
caixa() { n=0; for v in $(tela-foto -p 400,221 -p 300,221 -p 500,221 | tr ' ' '\n' | sed -n 's/^px=//p'); do perto "$v" && n=$((n + 1)); done; echo $n; }
c_antes=$(caixa)
toca_ate_mudar 655 306 novo_jogo; t1=$(seg); ok=
c_depois=$(caixa); tela-foto -o $R/carregando.png > /dev/null
[ "$c_depois" -ge 2 ] && [ "$c_antes" -lt 2 ] && passo carregando ok "aviso na tela (pontos $c_antes → $c_depois)" || passo carregando falha "sem o aviso de carregando (pontos $c_antes → $c_depois)"
# Alan segurou/arrastou na espera (tela parada): o cliente caía com tile NULL (sem mapa ainda). Segura e arrasta a cada volta.
segura_arrasta() { toque "D 0 $1 $2" "p 900" "M 0 $(($1 + 50)) $(($2 + 12))" "p 300" "U 0"; }
while [ $(( $(seg) - t1 )) -lt 180 ]; do segura_arrasta 400 420; sleep 3; manter; vivo || break; f=$(foto sala); [ "$(num "$f" lum)" -ge 160 ] && { ok=1; break; }; done
vivo && passo segurar_na_espera ok "cliente vivo" || passo segurar_na_espera falha "o cliente caiu segurando na espera do servidor"
[ -n "$ok" ] && passo sala ok "sala do jogo em $(( $(seg) - t1 )) s (servidor $(pidof freeciv-server >/dev/null && echo ok || echo ausente); $(mem))" || passo sala falha "sem a sala em $(( $(seg) - t1 )) s ($(vivo && echo vivo || echo o cliente fechou))"
# Iniciar a partida; o mapa (fundo preto) aparece
toca_ate_mudar 740 456 iniciar; t1=$(seg); ok=
# na passagem da sala para o mapa (mapa ainda não recebido): segurar e arrastar 3x
for k in 1 2 3; do segura_arrasta 300 300; sleep 1; done
vivo && passo segurar_na_passagem ok "cliente vivo" || passo segurar_na_passagem falha "o cliente caiu na passagem sala → mapa"
while [ $(( $(seg) - t1 )) -lt 120 ]; do sleep 5; manter; vivo || break; f=$(foto mapa); [ "$(num "$f" lum)" -lt 90 ] && [ "$(num "$f" dominante | cut -d. -f1)" -ge 40 ] && { ok=1; break; }; done
[ -n "$ok" ] && passo mapa ok "partida em $(( $(seg) - t1 )) s ($(mem))" || passo mapa falha "sem mapa em $(( $(seg) - t1 )) s ($(vivo && echo vivo || echo o cliente fechou))"
sleep 5
# segurar e arrastar começando fora do mapa (canto preto acima do minimapa): o original caía (tile NULL)
toque "D 0 60 200" "p 1500" "M 0 120 215" "p 400" "U 0"; sleep 4
vivo && passo segurar_fora_do_mapa ok "cliente vivo" || passo segurar_fora_do_mapa falha "o cliente caiu (SIGSEGV? ver cores)"
# arrastar no mapa (rolar) e tocar na unidade
toque "a 400 300 300 250 600"; sleep 2; toque "t 400 240"; sleep 2
vivo && passo toque_no_mapa ok "" || passo toque_no_mapa falha "o cliente caiu"
# fim de turno x3, conferido pelos salvamentos automáticos (1 por turno)
for k in 1 2 3; do
  ativa && xdotool key shift+Return; t1=$(seg)
  n0=$(ls $S | wc -l); while [ $(( $(seg) - t1 )) -lt 90 ] && [ "$(ls $S | wc -l)" -le "$n0" ]; do sleep 3; manter; vivo || break; grep -q closed /proc/asound/card0/pcm0p/sub0/hw_params 2>/dev/null || SOM=$((SOM + 1)); done
  [ "$(ls $S | wc -l)" -gt "$n0" ] && passo "turno_$k" ok "$(( $(seg) - t1 )) s ($(ls -t $S | head -1))" || passo "turno_$k" falha "sem salvamento novo em 90 s"
  sleep 2; ativa || { w=$(xdotool search --onlyvisible --class '^freeciv$' | tail -1); xdotool windowactivate "$w" 2>/dev/null; }
done
foto final > /dev/null
sleep 6; pp=$(pidof freeciv-sdl2 | cut -d' ' -f1); for t in /proc/$pp/task/*; do echo "${t##*/} $(cut -d' ' -f14,15 $t/stat) $(cat $t/comm)"; done > $R/thr-a.txt 2>/dev/null
c=$(cpu); m=$(mem)
for t in /proc/$pp/task/*; do echo "${t##*/} $(cut -d' ' -f14,15 $t/stat) $(cat $t/comm)"; done > $R/thr-b.txt 2>/dev/null
while read id u s n; do while read id2 u2 s2 n2; do [ "$id" = "$id2" ] && echo "  (fio $n: $(( (u2 + s2 - u - s) / 5 ))%)"; done < $R/thr-b.txt; done < $R/thr-a.txt   # 23/12: 6 s depois da foto (o som do fim de turno fecha em 5 s: patch 0007)
grep -q closed /proc/asound/card0/pcm0p/sub0/hw_params 2>/dev/null && sf=fechado || sf=aberto
echo "  (som: aberto em ${SOM:-0} amostras durante os turnos; agora $sf; $(grep -c 'Mix_OpenAudio' $R/saida.log) erro(s) Mix_OpenAudio)"
[ "$c" -le 60 ] && passo cpu_parado ok "${c}% ($m)" || passo cpu_parado falha "${c}% parado no mapa ($m)"
vivo && passo vivo_jogo ok "" || passo vivo_jogo falha "o jogo fechou"
# fecha: WM_DELETE → (pergunta) Return → SIGTERM → KILL; o servidor local sai junto
for w in $(xdotool search --onlyvisible --class '^freeciv$' 2>/dev/null); do xdotool windowquit "$w" 2>/dev/null; done
i=0; while vivo && [ $i -lt 6 ]; do sleep 1; i=$((i + 1)); done
vivo && { xdotool key Return; i=0; while vivo && [ $i -lt 6 ]; do sleep 1; i=$((i + 1)); done; }
k=; vivo && { kill $(pidof freeciv-sdl2); i=0; while vivo && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done; k=SIGTERM; }
vivo && { kill -9 $(pidof freeciv-sdl2); k=SIGKILL; }
sleep 3; pidof freeciv-server >/dev/null && { kill $(pidof freeciv-server); sv=" (servidor ficou: SIGTERM)"; }
[ "$k" != SIGKILL ] && passo fecha ok "${k:-pela janela}$sv" || passo fecha falha "precisou de SIGKILL$sv"
c1=$(ls /mnt/sd/logs/cores 2>/dev/null | grep -c '^core'); o1=$(dmesg | grep -ci 'killed process'); g1=$(dmesg | grep -cE 'lima.*(page fault|job timeout)')
[ $c1 = $c0 ] && passo sem_core ok "" || passo sem_core falha "$((c1 - c0)) core(s): $(ls -t /mnt/sd/logs/cores | head -1)"
[ $o1 = $o0 ] && passo sem_oom ok "" || passo sem_oom falha "OOM killer agiu"
[ $g1 = $g0 ] && passo gpu ok "" || passo gpu falha "lima: $g0 -> $g1"
rm -rf $E0; [ -d /tmp/bkp/freeciv-dentro/.freeciv ] && cp -a /tmp/bkp/freeciv-dentro/.freeciv $E0
echo "RESULTADO freeciv-dentro: $P/$((P + F))"
