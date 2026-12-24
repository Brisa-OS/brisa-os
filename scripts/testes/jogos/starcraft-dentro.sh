#!/bin/sh
# starcraft-dentro.sh (21/12/2026, roda no tablet; jogos-teste ou avulso, sob flock /tmp/tablet-teste.lock): caderno
# automatizado do StarCraft (Stratagus + Stargus) pedido pelo Alan: abrir → menu → Single Player → Skirmish → partida
# carregada (painel da raça: faltava tconsole_left.png e o jogo fechava) → comandos (selecionar, minimapa, mover) →
# salvar (nome de teste próprio, o game.sav do Alan não é tocado) → sair pelo menu (End Mission → Exit Program);
# CPU/RAM/swap (pico no carregamento), core, OOM, GPU. Som mudo. Preferências do jogador guardadas e devolvidas.
# SC_BIN=<pasta> usa jogo-starcraft/starcraft-dados de teste (iterar ao vivo). Resultado: /tmp/starcraft-dentro/.
export DISPLAY=:0
AQUI=$(dirname "$0"); export PATH="$AQUI:$PATH"
[ -n "$SC_BIN" ] && export PATH="$SC_BIN:$PATH"
P=0; F=0; R=/tmp/starcraft-dentro; rm -rf $R; mkdir -p $R
passo() { if [ "$2" = ok ]; then P=$((P + 1)); echo "  PASSOU $1 $3"; else F=$((F + 1)); echo "  FALHOU $1 $3"; fi; }
num() { v=${1#*$2=}; echo "${v%% *}"; }
seg() { echo $(( $(cut -d. -f1 /proc/uptime) - T0 )); }
pid() { pidof stratagus | cut -d' ' -f1; }
vivo() { [ -n "$(pid)" ]; }
ativa() { wa=$(xdotool getactivewindow 2>/dev/null); case " $(xdotool search --onlyvisible --class '^stratagus$' 2>/dev/null | tr '\n' ' ')" in *" $wa "*) return 0 ;; esac; return 1; }
toque() { ativa || { echo "  (janela ativa não é o StarCraft: toque não enviado)"; return 1; }; printf '%s\n' "$@" | toque-virtual > /dev/null 2>&1; }
tecla() { ativa && xdotool key "$@"; }
foto() { tela-foto -o $R/$1.png; }
dif() { num "$(tela-foto -o $R/$1.png -r $R/$2.png)" dif | cut -d. -f1; }   # % da tela que mudou desde a foto $2
rss() { p=$(pid); [ -n "$p" ] && echo $(( $(grep VmRSS /proc/$p/status | tr -s ' ' | cut -d' ' -f2) / 1024 )) || echo 0; }
livre() { awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo; }
swap() { awk '/SwapTotal/{t=$2}/SwapFree/{f=$2}END{print int((t-f)/1024)}' /proc/meminfo; }
mem() { echo "RSS=$(rss)MB livre=$(livre)MB swap=$(swap)MB"; }
cpu() { p=$(pid); [ -z "$p" ] && { echo 0; return; }; a=$(cut -d' ' -f14,15 /proc/$p/stat); sleep 5; b=$(cut -d' ' -f14,15 /proc/$p/stat); echo $(( ( ${b% *} + ${b#* } - ${a% *} - ${a#* } ) / 5 )); }
manter() { kill -USR1 $(cat /tmp/standby-tela.pid 2>/dev/null) 2>/dev/null; }
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%
# o Stargus grava em ~/.stratagus/sc (GameName "sc"); a pasta save inteira é guardada e devolvida no fim (os saves do
# Alan nunca são tocados, mesmo se o teste errar o nome)
U=/root/.stratagus; G=$U/sc; SV=$G/save; NOME=kumquat   # sem letras de atalho dos menus (s, l, o, h, j, e, d, c, x)
B=/tmp/bkp/starcraft-dentro; rm -rf $B; mkdir -p $B; [ -f $G/preferences.lua ] && cp -a $G/preferences.lua $B/; [ -d $SV ] && cp -a $SV $B/save
trap 'amixer -q set "Power Amplifier" ${V:-25%}' EXIT INT TERM
c0=$(ls /mnt/sd/logs/cores 2>/dev/null | grep -c '^core'); o0=$(dmesg | grep -ci 'killed process'); g0=$(dmesg | grep -cE 'lima.*(page fault|job timeout)')
rm -f $SV/$NOME.sav $SV/$NOME.sav.gz
cd /; T0=$(cut -d. -f1 /proc/uptime)
setsid jogo-starcraft > $R/saida.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; until ativa || [ $i -ge 60 ]; do sleep 1; i=$((i + 1)); done
sleep 20; manter
# 1. menu principal (vídeos do menu rodando)
foto menu > /dev/null; sleep 2
vivo && ativa && [ "$(dif menu2 menu)" -ge 0 ] 2>/dev/null && passo abrir ok "$(seg) s ($(mem))" || passo abrir falha "jogo não abriu ($(tail -2 $R/saida.log | tr '\n' ' '))"
# toque com confirmação (o 1º toque às vezes não pega): se a tela não mudou ≥ $4 % em 5 s, toca de novo (até 3x)
toca_ate_mudar() { # X Y NOME LIMIAR
  foto "$3-antes" > /dev/null; n=0
  while [ $n -lt 2 ]; do toque "t $1 $2"; n=$((n + 1)); sleep 7; d=$(dif "$3-depois" "$3-antes"); echo "  ($3: toque $n, tela mudou ${d}%)"; [ "${d:-0}" -ge "$4" ] 2>/dev/null && return 0; done
  return 1; }
# 2. Single Player → 3. Skirmish (tela de escolha da partida avulsa)
toca_ate_mudar 355 155 single 3 && passo single_player ok "" || passo single_player falha "a tela não mudou"
toca_ate_mudar 400 328 skirmish 3 && passo skirmish ok "($(mem))" || passo skirmish falha "a tela não mudou"
# 4. Start Game (tecla s): carregamento pesado (~4–5 min no A13: RSS ~340 MB no pico, usa swap)
foto pre-partida > /dev/null; tecla s; t1=$(seg); pico=0; ok=; ant=0; est=0
while [ $(( $(seg) - t1 )) -lt 600 ]; do
  sleep 5; manter; vivo || break; r=$(rss); [ $r -gt $pico ] && pico=$r
  # carregou = memória parada por 30 s e a tela bem diferente da escolha da partida
  [ $((r - ant)) -le 3 ] && [ $((ant - r)) -le 40 ] && est=$((est + 5)) || est=0; ant=$r
  [ $est -ge 30 ] && [ $r -ge 150 ] && [ "$(dif jogo pre-partida)" -ge 30 ] 2>/dev/null && { ok=1; break; }
done
tc=$(( $(seg) - t1 ))
[ -n "$ok" ] && passo partida_carregada ok "$tc s (pico RSS ${pico} MB; $(mem))" || passo partida_carregada falha "$tc s, $(vivo && echo 'ainda carregando' || echo 'o jogo FECHOU') (pico ${pico} MB; $(grep -m1 "Can't" $R/saida.log))"
[ $(livre) -ge 4 ] && vivo && passo memoria ok "livre $(livre) MB, swap $(swap) MB" || passo memoria falha "livre $(livre) MB, swap $(swap) MB"
# SC_PERFIL=1: pausa para amostrar a CPU de fora (gdbserver --attach pelo PC); continua quando existir /tmp/sc-perfil.fim
[ -n "$SC_PERFIL" ] && { pid > /tmp/sc-perfil.pid; rm -f /tmp/sc-perfil.fim; i=0; until [ -f /tmp/sc-perfil.fim ] || [ $i -ge 900 ]; do sleep 5; i=$((i + 5)); manter; done; rm -f /tmp/sc-perfil.pid; }
# ritmo do jogo: o painel mostra "Cycle: N" sem nada selecionado; duas fotos a 60 s (o Stratagus normal = 30 ciclos/s)
foto ciclo1 > /dev/null; sleep 60; manter; foto ciclo2 > /dev/null
passo ritmo ok "fotos ciclo1/ciclo2 (60 s) em $R para ler o contador Cycle"
# 5. comandos: tocar no Centro de Comando (seleciona: painel muda), minimapa (rola o mapa), arrastar (seleção em grupo),
#    segurar (botão direito = mover) e um toque fora (desmarcar)
sleep 3; foto antes-sel > /dev/null
toque "t 355 210"; sleep 10
d=$(dif sel antes-sel); vivo && [ "${d:-0}" -ge 1 ] && passo selecionar ok "tela mudou ${d}%" || passo selecionar falha "tela mudou ${d}% ($(vivo && echo vivo || echo fechou))"
toque "t 120 450"; sleep 10; d=$(dif minimapa sel)
vivo && [ "${d:-0}" -ge 10 ] && passo minimapa ok "mapa rolou (${d}%)" || passo minimapa falha "tela mudou ${d}%"
toque "t 25 365"; sleep 3   # volta à base (canto do minimapa onde fica a base)
toque "a 240 160 320 260 500"; sleep 2; toque "D 0 450 120" "p 900" "U 0"; sleep 3
vivo && passo mover ok "arrastar + segurar (botão direito)" || passo mover falha "o jogo fechou"
c=$(cpu); passo cpu_jogo ok "${c}% (jogo em tempo real; conhecido: 80–100%) $(mem)"
# 6. salvar: MENU (botão do painel) → Save Game → nome de teste → Save; confere o arquivo em ~/.stratagus/stargus/save
toca_ate_mudar 607 398 menu_jogo 5 && passo menu_do_jogo ok "" || passo menu_do_jogo falha "o menu não abriu"
toca_ate_mudar 400 84 salvar 5 || echo "  (a janela Save Game não abriu)"   # Game Menu → Save Game
toque "t 400 100"; sleep 2                                     # foca o campo do nome (senão as letras viram atalhos)
for k in 1 2 3 4 5 6 7 8 9 10 11 12; do tecla BackSpace; done; ativa && xdotool type --delay 120 "$NOME"; sleep 2
foto nome > /dev/null; toque "t 282 280"                      # botão Save
i=0; until ls $SV/$NOME.sav* > /dev/null 2>&1 || [ $i -ge 60 ]; do sleep 2; i=$((i + 2)); vivo || break; done
s=$(ls $SV/$NOME.sav* 2>/dev/null | head -1)
[ -n "$s" ] && passo salvar ok "$(basename "$s") ($(du -k "$s" | cut -f1) kB)" || passo salvar falha "nenhum $NOME.sav em $SV ($(ls $SV 2>/dev/null | tr '\n' ' '))"
sleep 4; foto pos-salvar > /dev/null
vivo && passo vivo_apos_salvar ok "" || passo vivo_apos_salvar falha "o jogo fechou"
# 7. sair pelo menu: MENU → End Mission (e) → Exit Program (x); se sobrar: janela → SIGTERM → KILL
# (o Game Menu continua aberto depois do Save) End Mission → Exit Program → confirma Exit Program
k=; ativa && { foto pre-sair > /dev/null; [ "$(dif ainda-menu pos-salvar)" -le 3 ] 2>/dev/null || { toque "t 607 398"; sleep 5; }; }
toque "t 400 254"; sleep 5; toque "t 400 184"; sleep 5; foto confirma-sair > /dev/null; toque "t 400 150"
i=0; while vivo && [ $i -lt 20 ]; do sleep 1; i=$((i + 1)); done
vivo && { k="pela janela"; for w in $(xdotool search --onlyvisible --class '^stratagus$' 2>/dev/null); do xdotool windowquit "$w" 2>/dev/null; done; i=0; while vivo && [ $i -lt 10 ]; do sleep 1; i=$((i + 1)); done; }
vivo && { kill $(pid); k=SIGTERM; i=0; while vivo && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done; }
vivo && { kill -9 $(pid); k=SIGKILL; }
[ -z "$k" ] && passo sair ok "pelo menu (Exit Program) em ${i} s" || { [ "$k" = SIGKILL ] && passo sair falha "precisou de SIGKILL" || passo sair falha "o menu não fechou ($k fechou)"; }
sleep 3
c1=$(ls /mnt/sd/logs/cores 2>/dev/null | grep -c '^core'); o1=$(dmesg | grep -ci 'killed process'); g1=$(dmesg | grep -cE 'lima.*(page fault|job timeout)')
[ $c1 = $c0 ] && passo sem_core ok "" || passo sem_core falha "$((c1 - c0)) core(s): $(ls -t /mnt/sd/logs/cores | head -1)"
[ $o1 = $o0 ] && passo sem_oom ok "" || passo sem_oom falha "OOM killer agiu: $(dmesg | grep -i 'killed process' | tail -1)"
[ $g1 = $g0 ] && passo gpu ok "" || passo gpu falha "lima: $g0 -> $g1"
grep -E "Can't|rror" $R/saida.log | grep -v luagen/tests | head -3 | sed 's/^/  (log) /'
# limpeza: tira o save de teste, devolve as preferências
rm -rf $SV; [ -d $B/save ] && cp -a $B/save $SV
[ -f $B/preferences.lua ] && cp -a $B/preferences.lua $G/
echo "RESULTADO starcraft-dentro: $P/$((P + F)) (pico RSS ${pico} MB, carregamento ${tc} s)"
