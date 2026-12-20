#!/bin/sh
# devilutionx-dentro.sh (20/12/2026, roda no tablet; chamado pelo jogos-teste, sob flock /tmp/tablet-teste.lock): entra no
# jogo com o 1º herói (Um jogador → herói → Normal) e toca nos botões do painel do Diablo (Personagem, Missões,
# Inventário, Feitiços), que o controle virtual cobria antes do patch 0001: cada um tem de abrir a janela dele (tela
# muda no lado certo) e fechar no 2º toque. Só toca com a janela do jogo ativa. Jogos salvos guardados e devolvidos.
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
AQUI=$(dirname "$0"); export PATH="$AQUI:$PATH"
P=0; F=0; R=/tmp/devilutionx-dentro; mkdir -p $R
passo() { if [ "$2" = ok ]; then P=$((P + 1)); echo "  PASSOU $1 $3"; else F=$((F + 1)); echo "  FALHOU $1 $3"; fi; }
num() { v=${1#*$2=}; echo "${v%% *}"; }
S=/root/.local/share/diasurgical
rm -rf /tmp/bkp/devilutionx-dentro; mkdir -p /tmp/bkp/devilutionx-dentro; cp -a $S /tmp/bkp/devilutionx-dentro/
ativa() { wa=$(xdotool getactivewindow 2>/dev/null); case " $(xdotool search --onlyvisible --class '^devilutionx$' 2>/dev/null | tr '\n' ' ')" in *" $wa "*) return 0 ;; esac; return 1; }
toque() { ativa || { echo "  (janela ativa não é o Diablo: toque não enviado)"; return 1; }; printf '%s\n' "$@" | toque-virtual > /dev/null 2>&1; }
cd /
setsid jogo-diablo > $R/saida.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; until ativa || [ $i -ge 60 ]; do sleep 1; i=$((i + 1)); done
sleep 8
# logo → menu → Um jogador → 1º herói (OK) → Normal (OK); espera a cidade
toque "t 400 240"; sleep 4; toque "t 400 213"; sleep 3; toque "t 378 445"; sleep 3; toque "t 448 442"; sleep 16
# ainda na tela de dificuldade (o OK às vezes não pega logo; no Hellfire a tela é a mesma): toca OK de novo, até 2x
k=0; while [ $k -lt 2 ] && [ "$(num "$(tela-foto -o $R/cidade.png)" dominante | cut -d. -f1)" -ge 60 ]; do toque "s 448 442 200"; sleep 16; k=$((k + 1)); done
if [ -n "$(pidof devilutionx)" ] && [ "$(num "$(tela-foto -o $R/cidade.png)" dominante | cut -d. -f1)" -lt 60 ]; then passo cidade ok "jogo aberto"; else passo cidade falha "não chegou ao jogo"; fi
# botões do painel (800x480: painel 640x128 em x 80–720, y 352–480)
for b in "personagem 124 370" "missoes 124 394" "inventario 676 370" "feiticos 676 394"; do
  set -- $b
  tela-foto -o $R/antes-$1.png > /dev/null
  toque "t $2 $3"; sleep 2
  d=$(num "$(tela-foto -o $R/$1.png -r $R/antes-$1.png)" dif)
  toque "t $2 $3"; sleep 2   # fecha
  d2=$(num "$(tela-foto -o $R/fecha-$1.png -r $R/antes-$1.png)" dif)
  if [ "${d%.*}" -ge 10 ] 2>/dev/null; then passo "painel_$1" ok "abriu (tela ${d}%, depois de fechar ${d2}%)"; else passo "painel_$1" falha "tela mudou só ${d}%"; fi
done
[ -n "$(pidof devilutionx)" ] && passo vivo_jogo ok "" || passo vivo_jogo falha "o jogo fechou"
fecha_jogo devilutionx devilutionx
rm -rf $S; cp -a /tmp/bkp/devilutionx-dentro/diasurgical $S
echo "RESULTADO devilutionx-dentro: $P/$((P + F))"
