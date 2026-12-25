#!/bin/sh
# regressao-tablet.sh — teste geral (24/12/2026): roda no TABLET, contra a imagem instalada (nada de /tmp), a lista de
# testes automáticos *-teste em sequência. Chamado pelo geral.sh do notebook dentro de:
#   flock /tmp/tablet-teste.lock timeout N sh regressao-tablet.sh <saida> teste1 teste2 ...
# Para cada teste: GPU (lima) sem erro, X respondendo, tela em paisagem, roda com prazo, guarda o relatório
# /tmp/<teste>.txt e a linha RESUMO; confere o md5 do /mnt/sd/estacao.conf (se mudou, anota quem mudou e devolve o original).
# Variáveis: PRAZO=<s> por teste (padrão 600). Saída: <saida>/resumo.tsv (teste, código, s, RESUMO) e <saida>/<teste>.txt
D=${1:-/tmp/geral}; shift
export DISPLAY=:0
mkdir -p "$D"; REAL=/mnt/sd/estacao.conf
[ -f "$D/estacao.conf.original" ] || cp "$REAL" "$D/estacao.conf.original"
M0=$(md5sum < "$D/estacao.conf.original")
inibe-tela ligar $$ >/dev/null 2>&1
paisagem() { xrandr -o normal 2>/dev/null; xinput set-prop silead_ts "Coordinate Transformation Matrix" 1 0 0 0 1 0 0 0 1 2>/dev/null; }
for t in "$@"; do
  if dmesg | grep -qE "lima.*(job timeout|page fault)"; then printf '%s\t%s\t%s\t%s\n' "$t" GPU 0 "GPU lima com erro: parou" >> "$D/resumo.tsv"; echo GPU > "$D/GPU"; exit 3; fi
  xdotool getdisplaygeometry >/dev/null 2>&1 || { printf '%s\t%s\t%s\t%s\n' "$t" X 0 "X não responde" >> "$D/resumo.tsv"; exit 4; }
  paisagem; teclado fechar >/dev/null 2>&1; rm -f /tmp/$t.txt
  echo "$t" > "$D/atual"
  read u0 _ < /proc/uptime
  case $t in
    usb-teste) PRAZO_T=300 ;; brisa-texto-teste) PRAZO_T=400 ;; *) PRAZO_T=${PRAZO:-600} ;;
  esac
  timeout -s TERM $PRAZO_T $t < /dev/null > "$D/$t.out" 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; rc=$?
  read u1 _ < /proc/uptime
  cp /tmp/$t.txt "$D/$t.txt" 2>/dev/null
  r=$(grep -h "RESUMO" /tmp/$t.txt "$D/$t.out" 2>/dev/null | tail -1)
  [ -n "$r" ] || r=$(grep -hcE "PASSOU" /tmp/$t.txt 2>/dev/null | sed 's/^/PASSOU=/')" FALHOU=$(grep -hcE "FALHOU" /tmp/$t.txt 2>/dev/null)"
  M1=$(md5sum < "$REAL")
  if [ "$M0" != "$M1" ]; then diff "$D/estacao.conf.original" "$REAL" > "$D/$t.conf-diff"; cp "$D/estacao.conf.original" "$REAL"; r="$r [conf MUDOU, devolvido]"; fi
  printf '%s\t%s\t%s\t%s\n' "$t" "$rc" "$(( ${u1%.*} - ${u0%.*} ))" "$r" >> "$D/resumo.tsv"
  sleep 2
done
paisagem
rm -f "$D/atual"; echo fim > "$D/FIM"
