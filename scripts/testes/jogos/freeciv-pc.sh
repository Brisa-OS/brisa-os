#!/bin/bash
# freeciv-pc.sh PREFIXO [DISPLAY] (23/12/2026, roda no SERVIDOR-CASA): teste automático do cliente Freeciv x86 (patches da
# Brisa) num Xvfb 800x480 com o matchbox e --fullscreen, como no tablet. PREFIXO = instalação do meson (bin/, lib/).
# Passos: menu → Iniciar Novo Jogo → aviso "Carregando" (0006) → sala → Iniciar → mapa → 3 fins de turno (salvamentos)
# → CPU parado no menu e no mapa (10 s cada) → fecha com SIGTERM. Saída: PASSOU/FALHOU por passo e RESULTADO n/m.
# Precisa: Xvfb, matchbox-window-manager, xdotool, imagemagick. Não usa display ocupado (confere o /tmp/.X<n>-lock).
P=$1; D=${2:-:171}
[ -x "$P/bin/freeciv-sdl2" ] || { echo "uso: $0 PREFIXO [DISPLAY]"; exit 2; }
[ -e /tmp/.X${D#:}-lock ] && { echo "display $D em uso"; exit 2; }
R=$(mktemp -d /tmp/freeciv-pc.XXXX); OK=0; F=0
passo() { if [ "$2" = ok ]; then OK=$((OK + 1)); echo "  PASSOU $1 $3"; else F=$((F + 1)); echo "  FALHOU $1 $3"; fi; }
foto() { import -display $D -window root $R/$1.png 2>/dev/null; }
lum() { convert $R/$1.png -colorspace gray -format "%[fx:int(mean*255)]" info:; }
px() { convert $R/$1.png -format "%[pixel:p{$2}]" info: | tr -dc '0-9,'; }
perto() { local r g b; IFS=, read r g b <<< "$1"; [ $((r - 24)) -le 30 ] && [ $((24 - r)) -le 30 ] && [ $((g - 36)) -le 30 ] && [ $((36 - g)) -le 30 ] && [ $((b - 52)) -le 30 ] && [ $((52 - b)) -le 30 ]; }
caixa() { local n=0 v; for v in 400,221 300,221 500,221; do perto "$(px $1 $v)" && n=$((n + 1)); done; echo $n; }
cpu() { local a b; a=$(cut -d' ' -f14,15 /proc/$FP/stat); sleep 10; b=$(cut -d' ' -f14,15 /proc/$FP/stat); echo $(( (${b% *} + ${b#* } - ${a% *} - ${a#* }) / 10 )); }
vivo() { kill -0 $FP 2>/dev/null; }
Xvfb $D -screen 0 800x480x24 -nolisten tcp > $R/xvfb.log 2>&1 & XP=$!
sleep 1
export LD_LIBRARY_PATH=$(dirname "$(find $P -name libfreeciv.so | head -1)") DISPLAY=$D HOME=$R/home SDL_AUDIODRIVER=dummy \
  LANGUAGE=pt_BR PATH=$P/bin:$PATH SDL_VIDEO_X11_WMCLASS=freeciv
mkdir -p $HOME
matchbox-window-manager -use_titlebar no > $R/wm.log 2>&1 & WP=$!
freeciv-sdl2 -- --fullscreen > $R/saida.log 2>&1 & FP=$!
sleep 15; foto menu; l=$(lum menu)
[ "$l" -lt 120 ] && [ "$l" -gt 20 ] && passo menu ok "(lum $l)" || passo menu falha "(lum $l)"
cm=$(cpu); passo cpu_menu ok "${cm}% parado no menu (x86)"
c0=$(caixa menu)
xdotool mousemove 655 306; sleep 0.3; xdotool click 1; sleep 1; foto carregando; c1=$(caixa carregando)
[ "$c1" -ge 2 ] && [ "$c0" -lt 2 ] && passo carregando ok "(pontos $c0 → $c1)" || passo carregando falha "(pontos $c0 → $c1)"
ok=; for i in $(seq 1 40); do sleep 2; foto sala; [ "$(lum sala)" -ge 160 ] && { ok=1; break; }; done
[ -n "$ok" ] && passo sala ok "em $((i * 2)) s" || passo sala falha "sem a sala em 80 s"
xdotool mousemove 755 456; sleep 0.3; xdotool click 1
ok=; for i in $(seq 1 30); do sleep 2; foto mapa; [ "$(lum mapa)" -lt 90 ] && { ok=1; break; }; done
[ -n "$ok" ] && passo mapa ok "em $((i * 2)) s" || passo mapa falha "sem o mapa em 60 s"
S=$HOME/.freeciv/saves
for k in 1 2 3; do
  n0=$(ls $S 2>/dev/null | wc -l); xdotool key shift+Return
  for i in $(seq 1 30); do sleep 2; [ "$(ls $S 2>/dev/null | wc -l)" -gt "$n0" ] && break; done
  [ "$(ls $S 2>/dev/null | wc -l)" -gt "$n0" ] && passo turno_$k ok "" || passo turno_$k falha "sem salvamento novo em 60 s"
done
sleep 8; cj=$(cpu); passo cpu_jogo ok "${cj}% parado no mapa (x86)"
foto final; sleep 1   # 23/12: sem o clique em 400,300 (às vezes caía no diálogo Pesquisa e prendia o SIGTERM: conhecido)
vivo && passo vivo ok "" || passo vivo falha "o cliente fechou"
# 23/12: SIGTERM com o botão segurado num diálogo (F6 = Pesquisa) não fecha o cliente, nem no Freeciv sem patches da
# Brisa (conhecido, docs/08). FC_PC_SEGURANDO=1 reproduz; o padrão fecha sem nada segurado.
[ -n "$FC_PC_SEGURANDO" ] && { xdotool key F6; sleep 2; foto dialogo; xdotool mousemove 400 300; sleep 0.3; xdotool mousedown 1; sleep 1; }
kill $FP; i=0; while vivo && [ $i -lt 10 ]; do sleep 1; i=$((i + 1)); done; xdotool mouseup 1 2>/dev/null
vivo && { sudo -n timeout 20 gdb -q -p $FP -batch -ex "thread apply all bt 15" > $R/bt-fecha.txt 2>&1; kill -9 $FP; passo fecha falha "precisou de SIGKILL (pilha em $R/bt-fecha.txt)"; } || passo fecha ok "SIGTERM em ${i} s"
sleep 2; pkill -u $(id -u) -x freeciv-server; kill $WP $XP 2>/dev/null
echo "fotos e saída: $R"
echo "RESULTADO freeciv-pc: $OK/$((OK + F)) (cpu menu ${cm}%, jogo ${cj}%)"
