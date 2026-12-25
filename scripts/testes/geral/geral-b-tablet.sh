#!/bin/sh
# geral-b-tablet.sh — teste geral (24/12/2026), parte B, NO TABLET, só com o que está instalado (imagem + Loja):
#   lancador  lancador-teste com a casca da imagem PARADA (SIGSTOP no laço do brisa-sessao) e devolvida
#   capturas  amostra real de cada tela: as 4 interfaces (tela inicial, menu, cortina) e os apps nativos (paisagem 100,
#             retrato 140 e paisagem 80 com EST_CONF próprio: o conf real não é tocado); PNG em <saida>/cap/
#   repouso   custo da Completa parada 60 s: forks, tiques (soma de todos os processos), RAM livre
# Chamado dentro de: flock /tmp/tablet-teste.lock timeout N sh geral-b-tablet.sh <saida> <partes...>
D=${1:-/tmp/geral-b}; shift; export DISPLAY=:0
mkdir -p "$D/cap"; REAL=/mnt/sd/estacao.conf; cp $REAL $D/conf.antes; M0=$(md5sum < $REAL)
inibe-tela ligar $$ >/dev/null 2>&1
gpu_ok() { ! dmesg | grep -qE "lima.*(job timeout|page fault)"; }
paisagem() { xrandr -o normal 2>/dev/null; xinput set-prop silead_ts "Coordinate Transformation Matrix" 1 0 0 0 1 0 0 0 1 2>/dev/null; }
retrato() { xrandr -o right 2>/dev/null; xinput set-prop silead_ts "Coordinate Transformation Matrix" 0 1 0 -1 0 1 0 0 1 2>/dev/null; }
cap() {   # cap <nome>: captura da tela inteira (o captura grava em /root/Imagens/Capturas; movo a mais nova)
  ant=$(ls -t /root/Imagens/Capturas/*.png 2>/dev/null | head -1); captura 0 >/dev/null 2>&1; sleep 1
  n=$(ls -t /root/Imagens/Capturas/*.png 2>/dev/null | head -1)
  [ -n "$n" ] && [ "$n" != "$ant" ] && mv "$n" "$D/cap/$1.png" && echo "cap $1" >> $D/cap.log || echo "SEM captura $1" >> $D/cap.log
}
fecha() { for p in $(pidof $1); do kill -TERM $p; done; k=0; while pidof $1 >/dev/null && [ $k -lt 25 ]; do sleep 0.2; k=$((k+1)); done; pidof $1 >/dev/null && kill -9 $(pidof $1); }
for parte in "$@"; do case $parte in
lancador)
  cp=$(cat /tmp/brisa-casca.pid 2>/dev/null); pai=$(awk '/^PPid:/ {print $2}' /proc/$cp/status 2>/dev/null)
  [ -n "$pai" ] && kill -STOP $pai; [ -n "$cp" ] && kill $cp 2>/dev/null; sleep 2
  LANCADOR_BIN=lancador timeout 400 lancador-teste > $D/lancador-teste.out 2>&1; cp /tmp/lancador-teste.txt $D/ 2>/dev/null
  for p in $(pidof lancador); do kill -TERM $p; done; sleep 1
  [ -n "$pai" ] && kill -CONT $pai; sleep 5
  echo "lancador-teste: $(grep RESUMO /tmp/lancador-teste.txt | tail -1) | casca de volta: $(cat /tmp/brisa-casca.nome) $(cat /tmp/brisa-casca.pid)" >> $D/resumo.txt ;;
capturas)
  for itf in completa classica sobmedida retro; do
    gpu_ok || { echo "GPU: parei as capturas" >> $D/resumo.txt; break; }
    brisa-interface trocar $itf >/dev/null 2>&1; sleep 8; paisagem; sleep 2
    cap itf-$itf-inicio
    xdotool mousemove 400 8 mousedown 1 mousemove 400 120 mousemove 400 260 mousemove 400 330 mouseup 1; sleep 2; cap itf-$itf-cortina
    xdotool mousemove 400 330 mousedown 1 mousemove 400 200 mousemove 400 60 mousemove 400 5 mouseup 1; sleep 1
    xdotool key Escape; sleep 1
    case $itf in completa) (menu-iniciar >/dev/null 2>&1 &); sleep 4; cap itf-$itf-menu; fecha menu-iniciar ;;
                 classica) (menu-classico >/dev/null 2>&1 &); sleep 4; cap itf-$itf-menu; fecha menu-classico ;;
    esac
    retrato; sleep 4; cap itf-$itf-inicio-retrato; paisagem; sleep 3
  done
  brisa-interface trocar completa >/dev/null 2>&1; sleep 8
  grep -vE '^(fonte|tela_rotacao)=' $REAL > $D/c80.conf; echo fonte=80 >> $D/c80.conf
  grep -vE '^(fonte|tela_rotacao)=' $REAL > $D/c140.conf; echo fonte=140 >> $D/c140.conf
  APPS="configuracoes notas tarefas contatos calendario relogio calculadora conversor arquivos senhas copiados livros tocador gravador tempo radio noticias monitor loja sobre armazenamento backup-nas qr compartilhar avisos alternador ponte vpn-fortinet vnc vnc-servidor yt"
  for pas in p100 r140 p80; do
    case $pas in p100) unset EST_CONF; paisagem;; r140) export EST_CONF=$D/c140.conf; retrato;; p80) export EST_CONF=$D/c80.conf; paisagem;; esac
    sleep 3
    for a in $APPS; do
      gpu_ok || { echo "GPU: parei em $a" >> $D/resumo.txt; break 2; }
      command -v $a >/dev/null || { echo "sem $a" >> $D/cap.log; continue; }
      ($a < /dev/null > $D/app-$a.log 2>&1 &); sleep 4; cap app-$a-$pas; fecha $a; sleep 1
    done
  done
  unset EST_CONF; paisagem; teclado fechar >/dev/null 2>&1
  echo "capturas: $(grep -c '^cap ' $D/cap.log) PNG, $(grep -c '^SEM' $D/cap.log) sem captura" >> $D/resumo.txt ;;
repouso)
  [ "$(sed -n 's/^interface=//p' $REAL)" = completa ] || brisa-interface trocar completa >/dev/null 2>&1
  paisagem; teclado fechar >/dev/null 2>&1; sleep 20
  t0=$(awk '/^cpu / {print $2+$3+$4+$7+$8}' /proc/stat); f0=$(awk '/^processes/ {print $2}' /proc/stat)
  l0=$(awk '{s=0} {s+=$14+$15} END {print s}' /proc/[0-9]*/stat 2>/dev/null)
  sleep 60
  t1=$(awk '/^cpu / {print $2+$3+$4+$7+$8}' /proc/stat); f1=$(awk '/^processes/ {print $2}' /proc/stat)
  ml=$(awk '/MemAvailable/ {print int($2/1024)}' /proc/meminfo); mf=$(awk '/MemFree/ {print int($2/1024)}' /proc/meminfo)
  top=$(for p in /proc/[0-9]*; do n=$(cat $p/comm 2>/dev/null); s=$(awk '{print $14+$15}' $p/stat 2>/dev/null); echo "$s $n"; done | sort -rn | head -5 | tr '\n' ';')
  echo "repouso Completa 60 s: forks=$((f1 - f0)) tiques_cpu=$((t1 - t0)) MemAvailable=${ml}M MemFree=${mf}M casca=$(cat /tmp/brisa-casca.nome) top(acum.)=$top" >> $D/resumo.txt ;;
esac; done
M1=$(md5sum < $REAL)
if [ "$M0" != "$M1" ]; then diff $D/conf.antes $REAL > $D/conf.diff; cp $D/conf.antes $REAL; echo "conf real MUDOU: devolvido (ver conf.diff)" >> $D/resumo.txt; else echo "conf real intacto" >> $D/resumo.txt; fi
[ "$(sed -n 's/^interface=//p' $REAL)" = completa ] || brisa-interface trocar completa >/dev/null 2>&1
paisagem; echo fim > $D/FIM
