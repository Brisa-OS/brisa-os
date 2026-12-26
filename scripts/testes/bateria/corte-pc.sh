#!/bin/sh
# corte-pc.sh (26/12): a guarda da bateria desliga com o % REAL (o da barra) ≤ 3%, não com o % do AXP.
# Simula o power_supply numa pasta e troca desligar/aviso/aviso-janela por falsos. Uso: scripts/testes/bateria/corte-pc.sh
R=$(cd "$(dirname "$0")/../../.." && pwd); S=$R/buildroot-ext/package/carga/src
T=${TMPDIR:-/tmp}/corte-bateria.$$; mkdir -p $T/ps/axp20x-battery $T/ps/axp20x-ac $T/ps/axp20x-usb $T/bin
for c in desligar aviso aviso-janela; do printf '#!/bin/sh\necho "%s $*" >> %s/chamadas\n' $c $T > $T/bin/$c; chmod +x $T/bin/$c; done
printf 'idioma_le() { :; }\nt_var() { eval "$1=\\"\\$2\\""; }\n' > $T/idioma.sh
ok=0; tot=0
roda() {  # $1 = % do AXP, $2 = tensão µV, $3 = esperado (1 desliga / 0 não), $4 = nome
  echo 0 > $T/ps/axp20x-ac/online; echo 0 > $T/ps/axp20x-usb/online
  echo "$1" > $T/ps/axp20x-battery/capacity; echo "$2" > $T/ps/axp20x-battery/voltage_now; : > $T/chamadas
  PATH=$T/bin:$PATH GB_PS=$T/ps GB_INTERVALO=1 GB_CONF=/nao GB_CSV=$T/b.csv GB_LOG=$T/log GB_IDIOMA_SH=$T/idioma.sh GB_ESPERA=0 \
    timeout 15 sh "$S/guarda-bateria" >/dev/null 2>&1 & p=$!
  i=0; while [ $i -lt 14 ] && ! grep -q "^desligar" $T/chamadas; do sleep 0.5; i=$((i+1)); done
  # 4 leituras dão tempo de sobra para as 2 seguidas
  grep -q "^desligar" $T/chamadas && d=1 || d=0; kill $p 2>/dev/null; wait $p 2>/dev/null
  tot=$((tot+1)); [ $d = $3 ] && { ok=$((ok+1)); r=PASSOU; } || r=FALHOU
  echo "$r $4 (AXP $1%, $2 µV): desligou=$d esperado=$3"
}
roda 5 3600000 1 "B1 barra 2% (AXP 5%) desliga — o caso do Alan"
roda 6 3600000 1 "B2 barra 2–3% (AXP 6%) desliga"
roda 10 3600000 0 "B3 barra 5% (AXP 10%) não desliga"
roda 20 3700000 0 "B4 barra 10% não desliga"
roda 40 3440000 1 "B5 tensão < 3,45 V desliga mesmo com % alto"
echo "RESUMO: $ok de $tot passaram"; rm -rf $T; [ $ok = $tot ]
