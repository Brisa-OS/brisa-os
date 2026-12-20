#!/bin/sh
# alternador-fecha.sh (20/12/2026): teste automático do fechamento pelo ✕ do alternador (fecha_garantido):
# WM_DELETE → 1 s → SIGTERM no _NET_WM_PID → até 5 s → XKillClient. Abre o CorsixTH (GL; no ✕ ele pergunta
# "sair?" e não sai), toca no ✕ do 1º cartão e confere: o jogo saiu por SIGTERM (status 143), sem XKillClient,
# e o dmesg não ganhou "page fault"/"job timeout" da lima. Roda no tablet, sob flock /tmp/tablet-teste.lock.
# Relatório: /tmp/alternador-teste.txt
export DISPLAY=:0
R=/tmp/alternador-teste.txt; : > $R
T=/tmp/jogos-teste-bin/toque-virtual; [ -x $T ] || T=toque-virtual
ok=0; tot=0
passo() { tot=$((tot + 1)); if [ "$2" = ok ]; then ok=$((ok + 1)); echo "  PASSOU $1 $3" >> $R; else echo "  FALHOU $1 $3" >> $R; fi; }
gpu() { dmesg | grep -cE "lima.*(page fault|job timeout|bus stop timeout)"; }
ativa() { xdotool getactivewindow getwindowname 2>/dev/null; }
case "$(ativa)" in ""|Lancador|Barra) ;; *) echo "  ABORTADO tablet em uso ($(ativa))" >> $R; exit 1 ;; esac
g0=$(gpu)
pidof alternador > /dev/null && { kill $(pidof alternador); sleep 1; }
rm -f /tmp/alt-status
( cd /root/.config/CorsixTH 2>/dev/null || cd /tmp; SDL_VIDEO_X11_WMCLASS=corsix-th corsix-th > /tmp/alt-corsix.log 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; echo $? > /tmp/alt-status ) &
i=0; while [ $i -lt 60 ] && [ -z "$(xdotool search --onlyvisible --class '^corsix-th$' 2>/dev/null)" ]; do sleep 1; i=$((i + 1)); done
[ $i -lt 60 ] && passo abre ok "janela em ${i} s" || { passo abre falha "sem janela"; exit 1; }
sleep 15
alternador > /dev/null 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
# a janela do alternador é achada pela classe (o título é "Apps abertos"). Se já houver um aberto, chamar de novo
# FECHA o antigo (alterna): por isso mata qualquer alternador antes.
i=0; aw=""; while [ $i -lt 15 ] && [ -z "$aw" ]; do sleep 1; i=$((i + 1)); aw=$(xdotool search --onlyvisible --class '^alternador$' 2>/dev/null | head -1); done
# o alternador é override-redirect (por cima de tudo, com grab do toque): nunca vira a "janela ativa" do WM;
# aberto = janela visível da classe alternador
sleep 1
[ -n "$aw" ] && passo alternador ok "aberto em ${i} s (por cima do jogo)" || passo alternador falha "sem janela do alternador"
if [ -n "$aw" ]; then
  F=/tmp/jogos-teste-bin/tela-foto; mkdir -p /tmp/alternador-teste
  $F -o /tmp/alternador-teste/antes.png > /dev/null 2>&1
  $T t 236 90 > /dev/null 2>&1
  sleep 2; $F -o /tmp/alternador-teste/depois.png > /dev/null 2>&1
  i=0; while [ $i -lt 20 ] && [ ! -f /tmp/alt-status ]; do sleep 1; i=$((i + 1)); done
  st=$(cat /tmp/alt-status 2>/dev/null)
  case "$st" in
    143) passo fecha ok "saiu por SIGTERM em ~${i} s (pergunta 'sair?' ignorada, sem XKillClient)" ;;
    0)   passo fecha ok "saiu sozinho pelo WM_DELETE em ~${i} s" ;;
    "")  passo fecha falha "não saiu em 20 s" ;;
    *)   passo fecha falha "status $st (XKillClient/erro?)" ;;
  esac
  grep -q "BadWindow\|XIO" /tmp/alt-corsix.log && passo x_limpo falha "erro de X no log" || passo x_limpo ok ""
fi
sleep 5; g1=$(gpu)
[ "$g1" -eq "$g0" ] && passo gpu ok "sem erro novo da lima" || passo gpu falha "lima: $g0 → $g1"
for w in $(xdotool search --class '^alternador$' 2>/dev/null); do xdotool windowquit $w; done; sleep 2; pidof alternador > /dev/null && kill $(pidof alternador)
pidof corsix-th > /dev/null && kill $(pidof corsix-th)
echo "RESULTADO alternador: $ok/$tot" >> $R
cat $R
