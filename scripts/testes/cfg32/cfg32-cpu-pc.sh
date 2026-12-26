#!/bin/bash
# cfg32-cpu-pc.sh [paisagem|retrato] — caça ao travamento de 25/12 18:43 (X a 77% durante o config-teste da 3.2).
# No servidor (Xvfb + matchbox): compila (cfg32-pc.sh compila), roda o config-teste completo e amostra a cada 1 s
# os tiques do Xvfb e das Configurações, o total de desenha() (estado "desenhos=") e a seção/passo atuais.
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/cfg32/cfg32-cpu-pc.sh' paisagem"
# Saída: logs/cfg32-cpu/<orientação>.tsv (t, X, app, desenhos, sec, passos) e o relatório do config-teste.
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; R=/srv/build/brisa-cfg32; B=$R/bin
O=${1:-paisagem}
if [ "${2:-}" != dentro ]; then
  bash "$NASP/scripts/testes/cfg32/cfg32-pc.sh" compila >/dev/null || exit 1
  sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
    mount --bind /srv/build/brisa-interfaces/icones /usr/share/estacao/icones; mount --bind /srv/build/brisa-interfaces/apps /usr/share/applications; \
    export HOME=/tmp/home; bash '$0' $O dentro"
  exit
fi
L="$NASP/logs/cfg32-cpu"; mkdir -p "$L"
g=800x480; n=321; [ $O = retrato ] && { g=480x800; n=322; }
Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & xv=$!; sleep 1
DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & wm=$!; sleep 1
printf "interface=completa\nfonte=100\n" > /tmp/estacao.conf; [ $O = retrato ] && echo "tela_rotacao=direita" >> /tmp/estacao.conf
I=$R/idiomas
( cd /tmp; env DISPLAY=:$n TOQUE=xtest ESTACAO_IDIOMAS=$I CONF_BIN=$B/configuracoes timeout ${CT_PRAZO:-1500} $B/config-teste > /tmp/ct.out 2>&1 ) & ct=$!
tq() { local a; read -r a < /proc/$1/stat 2>/dev/null || { echo 0; return; }; set -- ${a#*) }; echo $(( ${12} + ${13} )); }
x0=$(tq $xv); a0=0; ap=""; t=0
echo -e "t\tX\tapp\tdesenhos\tsec\tpassos" > "$L/$O.tsv"
while kill -0 $ct 2>/dev/null; do
  sleep 1; t=$((t + 1))
  p=$(pgrep -nx configuracoes); [ "$p" != "$ap" ] && { ap=$p; a0=$(tq ${p:-1}); }
  x1=$(tq $xv); a1=$( [ -n "$p" ] && tq $p || echo 0 )
  de=$(sed -n 's/^desenhos=//p' /tmp/config-teste/estado 2>/dev/null); se=$(sed -n 's/^sec_id=//p' /tmp/config-teste/estado 2>/dev/null)
  ps=$(grep -cE "PASSOU|FALHOU" /tmp/config-teste.txt 2>/dev/null)
  echo -e "$t\t$((x1 - x0))\t$((a1 - a0))\t${de:-}\t${se:-}\t${ps:-0}" >> "$L/$O.tsv"; x0=$x1; a0=$a1
done
cp /tmp/config-teste.txt "$L/config-$O.txt"
kill $wm $xv 2>/dev/null; wait 2>/dev/null
awk -F'\t' 'NR>1 {x+=$2; if ($2>m) {m=$2; mt=$1" "$5" passo "$6}} END {print "X total", x, "tiques; pior segundo", m, "em t=" mt}' "$L/$O.tsv"
grep -E "FALHOU|RESUMO" "$L/config-$O.txt"
