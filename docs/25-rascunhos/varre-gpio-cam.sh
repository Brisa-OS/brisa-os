#!/bin/sh
# varre-gpio-cam.sh (16/12/2026, docs/25-camera.md) — busca ampla do pino que acorda a câmera.
# SÓ no boot de teste pela RAM (kernel #7 + DTB sonda 2). Roda solto no tablet (nohup) e grava em /tmp/varre-cam.log,
# porque um pino pode derrubar o Wi-Fi. Uso:
#   scp docs/25-rascunhos/varre-gpio-cam.sh root@tablet:/tmp/ && ssh root@tablet 'nohup sh /tmp/varre-gpio-cam.sh >/dev/null 2>&1 &'
# Base: MCLK 24 MHz em PE1, LDO4 ligado (DTB), AXP GPIO2=1, AXP GPIO3=1, PB10=0, PG3=0, PG4=1.
# Depois, cada pino LIVRE (função 0 = entrada ou 7 = desligado) dos bancos PB e PG vira saída 1 e saída 0; a cada
# estado, i2cdetect em todos os endereços dos barramentos 0, 1 e 2. Qualquer endereço novo (fora 0-0034 AXP,
# 1-0040 toque, 1-004c acelerômetro, 1-0051 RTC) = achou. Cada pino volta ao estado original antes do próximo.
# Pinos em uso pelo kernel (função 1–6) não são tocados. Depois a varredura repete com o LDO4 em 3,3 V e 1,8 V.
LOG=/tmp/varre-cam.log; : > $LOG
PIO=$((0x01C20800))
conhecidos=" 0-34 1-40 1-4c 1-51 "
varre() {   # $1 = rótulo
  achou=""
  for bus in 0 1 2; do
    for a in $(i2cdetect -y -r $bus 2>/dev/null | sed -n '2,$p' | cut -c5- | tr -s ' ' '\n' | grep -E '^[0-9a-f]{2}$|^UU$'); do
      [ "$a" = UU ] && continue
      case "$conhecidos" in *" $bus-$a "*) ;; *) achou="$achou $bus-$a" ;; esac
    done
  done
  if [ -n "$achou" ]; then echo "ACHOU [$1]:$achou" >> $LOG; else echo "nada [$1]" >> $LOG; fi
}
cfg_le() { b=$((PIO + $1 * 0x24)); c=$((b + ($2 / 8) * 4)); s=$((($2 % 8) * 4)); echo $(( ($(devmem $c 32) >> s) & 7 )); }
cfg_poe() { b=$((PIO + $1 * 0x24)); c=$((b + ($2 / 8) * 4)); s=$((($2 % 8) * 4)); v=$(devmem $c 32); devmem $c 32 $(( (v & ~(7 << s)) | ($3 << s) )); }
dat_poe() { b=$((PIO + $1 * 0x24)); d=$(devmem $((b + 0x10)) 32)
  if [ "$3" = 1 ]; then d=$((d | (1 << $2))); else d=$((d & ~(1 << $2))); fi; devmem $((b + 0x10)) 32 $d; }
saida() { cfg_poe $1 $2 1; dat_poe $1 $2 $3; }
base() {
  devmem 0x01C20134 32 0x80000000                     # MCLK
  i2cset -f -y 0 0x34 0x93 1                          # AXP GPIO2 = 1
  v=$(i2cget -f -y 0 0x34 0x95); i2cset -f -y 0 0x34 0x95 $(( (v & ~6) | 2 ))   # AXP GPIO3 = 1
  saida 1 10 0; saida 6 3 0; saida 6 4 0; sleep 0.2; saida 6 4 1
}
rodada() {   # $1 = rótulo da rodada
  echo "== rodada $1" >> $LOG
  base; sleep 0.5; varre "$1 base"
  for porta in 1 6; do
    [ $porta = 1 ] && n=24 || n=13; nome=B; [ $porta = 6 ] && nome=G
    i=0
    while [ $i -lt $n ]; do
      f=$(cfg_le $porta $i)
      case " 1-10 6-3 6-4 " in *" $porta-$i "*) i=$((i + 1)); continue ;; esac
      if [ "$f" = 0 ] || [ "$f" = 7 ]; then
        saida $porta $i 1; sleep 0.3; varre "$1 P$nome$i=1"
        saida $porta $i 0; sleep 0.3; varre "$1 P$nome$i=0"
        cfg_poe $porta $i $f
      fi
      i=$((i + 1))
    done
  done
  # AXP GPIO0/1 (saída 0/1) e GPIO2/3 invertidos
  for r in 0x90 0x92; do
    o=$(i2cget -f -y 0 0x34 $r)
    i2cset -f -y 0 0x34 $r 1; sleep 0.3; varre "$1 AXP$r=1"
    i2cset -f -y 0 0x34 $r 0; sleep 0.3; varre "$1 AXP$r=0"
    i2cset -f -y 0 0x34 $r $o
  done
  i2cset -f -y 0 0x34 0x93 0; sleep 0.3; varre "$1 AXP2=0"; i2cset -f -y 0 0x34 0x93 1
}
L4=$(ls -d /sys/class/regulator/regulator.* 2>/dev/null | while read d; do [ "$(cat $d/name)" = vcc-csi ] && echo $d; done)
echo "LDO4: $L4 $(cat $L4/microvolts 2>/dev/null) $(cat $L4/state 2>/dev/null)" >> $LOG
rodada "ldo4-2v8"
# LDO4 do AXP209: reg 0x28 bits 3:0 (1,25–3,3 V); 0x0B = 2,8 V, 0x0F = 3,3 V, 0x06 = 1,8 V (tabela do AXP209)
o28=$(i2cget -f -y 0 0x34 0x28)
i2cset -f -y 0 0x34 0x28 $(( (o28 & 0xF0) | 0x0F )); sleep 0.5; rodada "ldo4-3v3"
i2cset -f -y 0 0x34 0x28 $(( (o28 & 0xF0) | 0x06 )); sleep 0.5; rodada "ldo4-1v8"
i2cset -f -y 0 0x34 0x28 $o28
echo "== FIM" >> $LOG
