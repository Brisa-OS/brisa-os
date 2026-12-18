#!/bin/sh
# sonda-cam.sh (16/12/2026, docs/25-camera.md §6) — SÓ no boot de teste pela RAM com o DTB "sonda 2".
# Uso: scripts/ssh-tablet.sh 'sh -s' < docs/25-rascunhos/sonda-cam.sh
# ESCREVE em registradores (devmem no PIO e no relógio do CSI, i2cset -f nos GPIOs do AXP): por isso nunca no
# sistema normal. Ele roda as combinações de standby/reset/alimentação com o MCLK ligado à mão e, a cada uma,
# faz o i2cdetect dos barramentos 2 e 1. Um endereço que aparecer (fora 1-0040 GSL, 1-004c acelerômetro e
# 1-0051 RTC) é o sensor; a linha "COMBINAÇÃO" diz quais pinos o acordaram.
PIO=$((0x01C20800))
pino() {   # pino PORTA(1=B, 6=G) NÚMERO VALOR → saída
  b=$((PIO + $1 * 0x24)); c=$((b + ($2 / 8) * 4)); s=$((($2 % 8) * 4))
  v=$(devmem $c 32); devmem $c 32 $(( (v & ~(7 << s)) | (1 << s) ))
  d=$(devmem $((b + 0x10)) 32)
  if [ "$3" = 1 ]; then d=$((d | (1 << $2))); else d=$((d & ~(1 << $2))); fi
  devmem $((b + 0x10)) 32 $d
}
axp2() { i2cset -f -y 0 0x34 0x93 "$1"; }                       # GPIO2: 0 = saída 0, 1 = saída 1
axp3() { v=$(i2cget -f -y 0 0x34 0x95); i2cset -f -y 0 0x34 0x95 $(( (v & ~6) | ($1 ? 2 : 0) )); }
mclk() { devmem 0x01C20134 32 0x80000000; }                    # gate ligado, pai hosc, M=1 → 24 MHz em PE1
varre() {
  for bus in 2 1; do
    r=$(i2cdetect -y -r $bus 2>/dev/null | sed -n '2,$p' | tr -s ' ' '\n' | grep -E '^[0-9a-f]{2}$|^UU$' | tr '\n' ' ')
    echo "   i2c-$bus: ${r:-nada}"
  done
}
# combinação: stby_PB10 stby_PB4 stby_PG3 PG4 AXP2 AXP3
combo() {
  echo "COMBINAÇÃO: PB10=$1 PB4=$2 PG3=$3 PG4=$4 AXP2=$5 AXP3=$6"
  mclk; pino 1 10 $1; pino 1 4 $2; pino 6 3 $3; axp2 $5
  # reset: pulso 0 → 1 nos que ficam soltos (1), depois de alimentação, MCLK e standby
  [ "$4" = 1 ] && pino 6 4 0; [ "$6" = 1 ] && axp3 0; sleep 1
  pino 6 4 $4; axp3 $6; sleep 1; varre
}
echo "antes: CSI_CLK=$(devmem 0x01C20134 32) PE_CFG0=$(devmem 0x01C20890 32) PE_CFG1=$(devmem 0x01C20894 32) PG_CFG0=$(devmem 0x01C208D8 32)"
echo "LDO4: $(cat /sys/class/regulator/*/name 2>/dev/null | tr '\n' ' ')"
mclk
combo 0 0 0 1 1 1     # GC/OV (standby ativo em 1, reset ativo em 0), alimentação ligada
combo 0 0 0 1 0 1     # idem, AXP2 = 0 (no t730/f761k o AXP2 é o standby da câmera b)
combo 1 1 1 1 1 1     # sensores com standby ativo em 0 (SIV/HI/GT)
combo 1 1 1 1 0 1
combo 0 0 0 0 1 1     # PG4 como standby (gld/prestigio) e não reset
combo 0 0 1 1 1 1     # só PG3 em 1
echo "depois: CSI_CLK=$(devmem 0x01C20134 32)"
