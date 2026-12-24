#!/bin/sh
# freeciv-sair-dentro.sh (23/12/2026, roda no tablet sob flock /tmp/tablet-teste.lock): saídas do Freeciv (SI6).
# Casos (cada um abre o jogo do zero; o servidor local também tem de sair):
#   menu_inicial  Sair do menu inicial (toque)
#   alternador    o Freeciv aparece no alternador (foto) e o ✕ fecha (alternador --fecha: mesmo caminho do ✕)
#   sair_jogo     partida → Opções (Esc) → Sair (toque)
#   segurando     partida → F6 (Pesquisa) → dedo segurando no diálogo → SIGTERM
# Depois de cada fechamento: erros da lima no dmesg (subiu = para tudo). FC_BIN=<pasta> usa um freeciv-sdl2 de teste.
# FC_CASOS="menu_inicial alternador" roda só alguns. Som mudo durante o teste (volume devolvido no fim).
export DISPLAY=:0
AQUI=$(dirname "$0"); export PATH="$AQUI:$PATH"
[ -n "$FC_BIN" ] && export PATH="$FC_BIN:$PATH"
P=0; F=0; R=/tmp/freeciv-sair; rm -rf $R; mkdir -p $R
passo() { if [ "$2" = ok ]; then P=$((P + 1)); echo "  PASSOU $1 $3"; else F=$((F + 1)); echo "  FALHOU $1 $3"; fi; }
num() { v=${1#*$2=}; echo "${v%% *}"; }
seg() { echo $(( $(cut -d. -f1 /proc/uptime) - T0 )); }
gpu() { dmesg | grep -cE "lima.*(page fault|job timeout|bus stop timeout)"; }
jan() { xdotool search --onlyvisible --class '^freeciv$' 2>/dev/null | tail -1; }
ativa() { wa=$(xdotool getactivewindow 2>/dev/null); case " $(xdotool search --onlyvisible --class '^freeciv$' 2>/dev/null | tr '\n' ' ')" in *" $wa "*) return 0 ;; esac; return 1; }
toque() { ativa || { echo "  (janela ativa não é o Freeciv: toque não enviado)"; return 1; }; printf '%s\n' "$@" | toque-virtual > /dev/null 2>&1; }
foto() { tela-foto -o $R/$1.png; }
manter() { kill -USR1 $(cat /tmp/standby-tela.pid 2>/dev/null) 2>/dev/null; }
fp() { pidof freeciv-sdl2 | cut -d' ' -f1; }
case "$(xdotool getactivewindow getwindowname 2>/dev/null)" in ""|Lancador|Barra) ;; *) echo "  ABORTADO tablet em uso ($(xdotool getactivewindow getwindowname 2>/dev/null))"; exit 1 ;; esac
[ -n "$(pidof freeciv-sdl2)" ] && { echo "  ABORTADO já há um Freeciv aberto"; exit 1; }
[ -n "$(pidof alternador)" ] && { echo "  ABORTADO alternador aberto (uso humano)"; exit 1; }
V=$(amixer get 'Power Amplifier' | grep -o '[0-9]*%' | head -1); amixer -q set 'Power Amplifier' 0%
E0=/root/.freeciv; rm -rf /tmp/bkp/freeciv-sair; mkdir -p /tmp/bkp/freeciv-sair; [ -d $E0 ] && cp -a $E0 /tmp/bkp/freeciv-sair/
fim() { [ -n "$(fp)" ] && { kill $(fp); sleep 8; [ -n "$(fp)" ] && kill -9 $(fp); }
  amixer -q set 'Power Amplifier' ${V:-25%}
  rm -rf $E0; [ -d /tmp/bkp/freeciv-sair/.freeciv ] && cp -a /tmp/bkp/freeciv-sair/.freeciv $E0; }
trap fim EXIT
g0=$(gpu); cd /; T0=$(cut -d. -f1 /proc/uptime)
abre() { # abre CASO: jogo-freeciv (como o lançador), espera a janela e o menu
  setsid jogo-freeciv > $R/saida-$1.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
  i=0; until ativa || [ $i -ge 60 ]; do sleep 1; i=$((i + 1)); done
  sleep 8; i=0; f=$(foto menu-$1); while [ "$(num "$f" lum)" -ge 120 ] && [ $i -lt 26 ]; do sleep 2; i=$((i + 1)); manter; f=$(foto menu-$1); done
  sleep 2; manter; FP=$(fp); SP=
  [ "$(num "$f" lum)" -lt 120 ] && ativa && [ -n "$FP" ]; }
toca_ate_mudar() { # toca_ate_mudar X Y NOME (o 1º toque às vezes não pega: até 3x, confere que a tela mudou)
  foto "$3-antes" > /dev/null; n=0
  while [ $n -lt 3 ]; do toque "t $1 $2"; n=$((n + 1)); sleep 5; d=$(num "$(tela-foto -o $R/$3-depois.png -r $R/$3-antes.png)" dif); [ "${d%.*}" -ge 5 ] 2>/dev/null && break; done; }
partida() { # menu → Iniciar Novo Jogo → sala → Iniciar → mapa (servidor local no A13: 60–100 s)
  toca_ate_mudar 655 306 novo_jogo; t1=$(seg); ok=
  while [ $(( $(seg) - t1 )) -lt 180 ]; do sleep 3; manter; [ -n "$(fp)" ] || return 1; f=$(foto sala); [ "$(num "$f" lum)" -ge 160 ] && { ok=1; break; }; done
  [ -n "$ok" ] || return 1
  toca_ate_mudar 740 456 iniciar; t1=$(seg); ok=
  while [ $(( $(seg) - t1 )) -lt 120 ]; do sleep 5; manter; [ -n "$(fp)" ] || return 1; f=$(foto mapa); [ "$(num "$f" lum)" -lt 90 ] && [ "$(num "$f" dominante | cut -d. -f1)" -ge 40 ] && { ok=1; break; }; done
  [ -n "$ok" ] || return 1
  sleep 5; SP=$(pidof freeciv-server | cut -d' ' -f1); echo "  (partida em $(( $(seg) - t1 )) s; servidor ${SP:-ausente})"; }
espera_sair() { # espera_sair CASO COMO: até 15 s (o A13 desmonta o GL e espera o servidor); depois SIGKILL = falha
  i=0; while kill -0 $FP 2>/dev/null && [ $i -lt 30 ]; do sleep 0.5; i=$((i + 1)); done
  if kill -0 $FP 2>/dev/null; then
    for t in /proc/$FP/task/*; do echo "${t##*/} $(cat $t/comm) $(cat $t/wchan 2>/dev/null) $(cut -d' ' -f3 $t/stat)"; done > $R/fios-$1.txt
    kill -9 $FP; passo $1 falha "$2: não saiu em 15 s, SIGKILL (fios em $R/fios-$1.txt)"
  else
    passo $1 ok "$2: saiu em ~$((i / 2)) s"
  fi
  if [ -n "$SP" ]; then
    i=0; while kill -0 $SP 2>/dev/null && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done
    kill -0 $SP 2>/dev/null && { kill $SP; passo $1_servidor falha "freeciv-server ficou rodando"; } || passo $1_servidor ok "saiu"
  fi
  sleep 3; g1=$(gpu)
  [ "$g1" -eq "$g0" ] && passo $1_gpu ok "sem erro novo da lima" || { passo $1_gpu falha "lima: $g0 → $g1 (rodada interrompida)"; dmesg | tail -20 > $R/dmesg-$1.txt; PARA=1; }; }
for c in ${FC_CASOS:-menu_inicial alternador sair_jogo segurando}; do
  [ -n "$PARA" ] && break
  abre $c || { passo $c falha "sem o menu inicial"; [ -n "$(fp)" ] && kill $(fp); sleep 8; continue; }
  case $c in
    menu_inicial)
      # 23/12: na 1ª rodada o toque único não saiu (o 1º toque de um toque-virtual novo às vezes não pega, como no
      # "Iniciar Novo Jogo"): toca no "Sair" (centro da linha em pt_BR) até 3x, 4 s entre um e outro, e fotografa
      n=0; while [ $n -lt 3 ] && kill -0 $FP 2>/dev/null; do toque "t 656 444"; n=$((n + 1)); sleep 4; done
      kill -0 $FP 2>/dev/null && foto depois-sair > /dev/null; echo "  (Sair: $n toque(s))"
      espera_sair $c "Sair do menu inicial" ;;
    alternador)
      alternador > /dev/null 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
      i=0; aw=; while [ $i -lt 15 ] && [ -z "$aw" ]; do sleep 1; i=$((i + 1)); aw=$(xdotool search --onlyvisible --class '^alternador$' 2>/dev/null | head -1); done
      sleep 2; foto alternador > /dev/null
      [ -n "$aw" ] && passo alternador_abre ok "aberto por cima do jogo em ${i} s (foto $R/alternador.png: cartão do Freeciv com ✕)" || passo alternador_abre falha "sem janela do alternador"
      kill $(pidof alternador) 2>/dev/null; sleep 2   # fecha o alternador sem tocar em nada
      w=$(jan); r=$(alternador --fecha "$w" 2>/dev/null); echo "  (alternador --fecha: $r)"
      case "$r" in xkill*) passo alternador_x falha "precisou de XKillClient ($r)" ;; "") passo alternador_x falha "alternador --fecha sem resposta" ;; *) passo alternador_x ok "$r ms" ;; esac
      espera_sair $c "✕ do alternador" ;;
    sair_jogo)
      partida || { passo $c falha "sem a partida"; continue; }
      ativa && xdotool key Escape; sleep 3; foto opcoes > /dev/null
      toque "t 399 353"; espera_sair $c "Opções → Sair" ;;
    segurando)
      partida || { passo $c falha "sem a partida"; continue; }
      ativa && xdotool key F6; sleep 4; foto pesquisa > /dev/null
      ( printf '%s\n' "D 0 400 300" "p 9000" "U 0" | toque-virtual > /dev/null 2>&1 ) & TV=$!
      sleep 5; kill $FP; espera_sair $c "SIGTERM com o dedo segurando o diálogo Pesquisa"; wait $TV ;;
  esac
done
echo "fotos: $R"
echo "RESULTADO freeciv-sair-dentro: $P/$((P + F))"
