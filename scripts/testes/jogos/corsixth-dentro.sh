#!/bin/sh
# corsixth-dentro.sh (20/12/2026, roda no tablet; chamado pelo jogos-teste, sob flock /tmp/tablet-teste.lock): testa o
# toque DENTRO do jogo no Theme Hospital (patches 0003/0004). Monta a cópia /tmp/corsix-lua (Lua do jogo instalado +
# gancho corsix-toque.lua da mesma pasta) e usa o toque-virtual do PATH. Relatório PASSOU/FALHOU em /tmp/corsix-toque.txt. Estado do jogo guardado e devolvido.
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
S=/usr/share/corsix-th; [ -f $S/CorsixTH.lua ] || S=/mnt/sd/loja/raiz/usr/share/corsix-th
rm -rf /tmp/corsix-lua; cp -aL $S /tmp/corsix-lua && cat "$AQUI/corsix-toque.lua" >> /tmp/corsix-lua/Lua/app.lua
C=/root/.config/CorsixTH; REL=/tmp/corsix-toque.txt; LOG=/tmp/corsix-toque.log; P=0; F=0
nota() { echo "$*" >> "$REL"; echo "$*"; }
passo() { if [ "$2" = ok ]; then P=$((P + 1)); nota "  PASSOU $1 $3"; else F=$((F + 1)); nota "  FALHOU $1 $3"; fi; }
est() { grep '^EST' "$LOG" | tail -1; }                 # último estado
val() { v=${1#*$2=}; echo "${v%% *}"; }
toque() {   # só toca com a janela do jogo ativa
  case "$(xdotool getactivewindow getwindowname 2>/dev/null)" in CorsixTH*) ;; *) echo "  (janela ativa não é o CorsixTH: toque não enviado)"; return 1 ;; esac
  printf '%s\n' "$@" | toque-virtual > /dev/null 2>>/tmp/corsix-toque-tv.log; sleep 1; }
vivo() { [ -n "$(pidof corsix-th)" ] && [ $(( $(date +%s) - $(date -r "$LOG" +%s) )) -le 2 ]; }   # processo e laço respondendo
cpu5() { p=$(pidof corsix-th | cut -d' ' -f1); set -- $(cat /proc/$p/stat); a=$((${14} + ${15})); sleep 5
         set -- $(cat /proc/$p/stat); echo $(( (${14} + ${15} - a) * 100 / 500 )); }
ge() { awk "BEGIN{exit !($1 >= $2)}"; }
: > "$REL"; : > /tmp/corsix-toque-tv.log; rm -f /tmp/corsix-cmd
nota "corsix-toque $(date '+%d/%m/%Y %H:%M')"
rm -rf /tmp/bkp/corsix-toque; mkdir -p /tmp/bkp/corsix-toque; cp -a $C /tmp/bkp/corsix-toque/
# 20/12: sem config (o jogos-teste limpa o estado do 1º início) o corsix-th direto cria uma com X:\ThemeHospital e o
# nível não carrega ("Palette Pref01V.pal not found"). Garante a pasta do jogo como o jogo-hospital faz.
D=$(jogo-hospital --procura)
[ -n "$D" ] || { passo nivel falha "arquivos do Theme Hospital não achados"; exit 1; }
mkdir -p $C; [ -f $C/config.txt ] || printf 'fullscreen = true\nwidth = 800\nheight = 480\nplay_intro = false\nmovies = false\ncheck_for_updates = false\n' > $C/config.txt
grep -q '^theme_hospital_install' $C/config.txt && sed -i "s|^theme_hospital_install = .*|theme_hospital_install = [[$D]]|" $C/config.txt || echo "theme_hospital_install = [[$D]]" >> $C/config.txt
cd "$C" 2>/dev/null || cd /tmp/corsix-lua   # como o jogo-hospital: com o diretório atual "/" o CorsixTH cai (lfs.dir(""))
BRISA_TOQUE=1 SDL_VIDEO_X11_WMCLASS=corsix-th timeout 400 corsix-th --interpreter=/tmp/corsix-lua/CorsixTH.lua > "$LOG" 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
i=0; while [ -z "$(est)" ] && [ $i -lt 90 ]; do sleep 1; i=$((i + 1)); done
sleep 5
[ -n "$(est)" ] && passo nivel ok "nível 1 em ${i} s" || { passo nivel falha "sem EST em 90 s"; }
z0=$(val "$(est)" zoom); nota "  zoom inicial $z0"
# 1) pinça fechando (afastar): o zoom não passa do mínimo (1) e o jogo segue respondendo
toque "F 250 200 550 200 380 200 420 200 700" "F 250 200 550 200 380 200 420 200 700"
z=$(val "$(est)" zoom); c=$(cpu5)
if ge "$z" 0.999 && vivo; then passo zoom_minimo ok "zoom $z, CPU ${c}%, respondendo"; else passo zoom_minimo falha "zoom $z, CPU ${c}%, $(vivo && echo respondendo || echo PARADO)"; fi
# 2) pinça abrindo (aproximar): a pinça de verdade ainda dá zoom
toque "F 380 200 420 200 200 200 600 200 700"
z2=$(val "$(est)" zoom)
if awk "BEGIN{exit !($z2 > $z + 0.01)}"; then passo pinca ok "zoom $z → $z2"; else passo pinca falha "zoom $z → $z2 (a pinça não aproximou)"; fi
# 3) um dedo arrastado 20 px ao soltar (deriva do GSL1680): não dá zoom e o botão solta
toque "D 0 400 220" "p 150" "M 0 407 226" "p 30" "M 0 414 233" "p 30" "M 0 420 236" "p 30" "U 0"
e=$(est); z3=$(val "$e" zoom)
if [ "$(val "$e" esq)" = 0 ] && awk "BEGIN{exit !($z3 == $z2)}"; then passo deriva ok "zoom igual ($z3), botão solto"; else passo deriva falha "zoom $z2 → $z3, esq=$(val "$e" esq)"; fi
# 4) dedo-fantasma: um dedo que não solta (D sem U), 4 s depois outro dedo arrasta e toca
toque "D 0 650 120" "p 4000" "D 1 300 220" "p 100" "M 1 330 230" "p 30" "M 1 360 240" "p 30" "M 1 400 250" "p 100" "U 1"
e=$(est); z4=$(val "$e" zoom)
toque "D 1 420 260" "p 90" "U 1"
e2=$(est); toque "U 0"
gf=$(grep -c "dedo-fantasma descartado" "$LOG")
if awk "BEGIN{exit !($z4 == $z3)}" && [ "$(val "$e2" esq)" = 0 ]; then passo fantasma ok "zoom igual ($z4), botão solto, descartes=$gf"
else passo fantasma falha "zoom $z3 → $z4, esq=$(val "$e2" esq), descartes=$gf"; fi
# 5) dois dedos tocados e soltos logo = cancela a colocação do objeto
echo planta > /tmp/corsix-cmd; sleep 2
o1=$(val "$(est)" obj)
toque "D 1 300 220" "p 20" "D 2 420 220" "p 120" "U 2" "p 20" "U 1"
sleep 1; o2=$(val "$(est)" obj)
if [ "$o1" = 1 ] && [ "$o2" = 0 ]; then passo cancelar ok "planta no cursor → cancelada com 2 dedos"; else passo cancelar falha "obj antes=$o1 depois=$o2"; fi
# 6) objeto no cursor + toque com deriva: o botão solta e o jogo responde (pôr ou não depende do chão)
echo planta > /tmp/corsix-cmd; sleep 2
n1=$(val "$(est)" objs)
toque "D 0 330 250" "p 120" "M 0 336 256" "p 30" "M 0 342 262" "p 60" "U 0"
e=$(est)
if [ "$(val "$e" esq)" = 0 ] && vivo; then passo por_objeto ok "botão solto; objetos $n1 → $(val "$e" objs), janela $(val "$e" obj)"
else passo por_objeto falha "esq=$(val "$e" esq) $(vivo && echo respondendo || echo PARADO)"; fi
toque "D 1 300 220" "p 20" "D 2 420 220" "p 120" "U 2" "p 20" "U 1"
# fim
vivo && passo vivo ok "" || passo vivo falha "o jogo parou de responder"
fecha_jogo corsix-th corsix-th
grep -iE "error|traceback|attempt to" "$LOG" | grep -v "Sound-0.dat\|if an error occurs" | head -3 | while read -r l; do nota "  log: $l"; done
rm -rf $C; [ -d /tmp/bkp/corsix-toque/CorsixTH ] && cp -a /tmp/bkp/corsix-toque/CorsixTH /root/.config/
t=$((P + F)); nota "RESULTADO corsix-toque: $P/$t ($((P * 100 / (t ? t : 1)))%)"
