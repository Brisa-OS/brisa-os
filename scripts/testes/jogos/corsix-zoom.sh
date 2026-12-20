#!/bin/sh
# corsix-zoom.sh (20/12/2026, roda no tablet): mede ticks/s e CPU do CorsixTH em cada zoom (gancho corsix-mede.lua
# anexado à cópia /tmp/corsix-lua). Uso: corsix-zoom.sh "1 0.75 0.6 0.5" [seg] [povoa]. Estado do jogo guardado e devolvido.
Z=${1:-1 0.75 0.6 0.5}; S=${2:-20}; PV=${3:-60}
export DISPLAY=:0
C=/root/.config/CorsixTH
rm -rf /tmp/bkp/corsix-zoom; mkdir -p /tmp/bkp/corsix-zoom; cp -a $C /tmp/bkp/corsix-zoom/
cd $C
BRISA_MEDE_ZOOMS="$Z" BRISA_MEDE_SEG=$S BRISA_MEDE_POVOA=$PV SDL_VIDEO_X11_WMCLASS=corsix-th \
  nice -n 10 timeout $((PV + S * 8 + 90)) corsix-th --interpreter=/tmp/corsix-lua/CorsixTH.lua > /tmp/corsix-zoom.log 2>&1 &
sleep 3; p=$(pidof corsix-th)
# CPU a cada 5 s, com a última linha MEDE para casar
while kill -0 $p 2>/dev/null; do
  set -- $(cat /proc/$p/stat 2>/dev/null); c1=$((${14:-0} + ${15:-0})); sleep 5
  set -- $(cat /proc/$p/stat 2>/dev/null); c2=$((${14:-0} + ${15:-0}))
  echo "CPU $(( (c2 - c1) * 100 / 500 ))% rss=$(grep VmRSS /proc/$p/status 2>/dev/null | tr -s ' ' | cut -d' ' -f2) | $(grep MEDE /tmp/corsix-zoom.log | tail -1)"
done
grep -E "MEDE|rror" /tmp/corsix-zoom.log
rm -rf $C; cp -a /tmp/bkp/corsix-zoom/CorsixTH /root/.config/
