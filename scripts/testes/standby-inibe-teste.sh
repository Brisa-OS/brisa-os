#!/bin/sh
# standby-inibe-teste.sh (21/12/2026): teste automático da inibição do standby-tela (roda NO TABLET, por SSH,
# sob flock /tmp/tablet-teste.lock; ninguém tocando). Relatório PASSOU/FALHOU em /tmp/standby-inibe-teste.txt.
#   controle   sem inibição a tela apaga no tempo (bl_power 4) e a CPU cai (energia apagada)
#   arquivo    inibe-tela ligar <pid de um sleep>: não apaga; matando o sleep, o arquivo some e volta a apagar
#   tela_cheia janela com _NET_WM_STATE_FULLSCREEN na frente: não apaga e a CPU fica no máximo; tirando o estado, apaga
#   custo      forks em 30 s com a inibição ativa (esperado: ~1 conferência por ciclo)
# Usa o tempo do standby das Configurações (standby= no /mnt/sd/estacao.conf); acima de 90 s o teste não roda.
export DISPLAY=:0
R=/tmp/standby-inibe-teste.txt; : > $R; ok=0; tot=0
passo() { tot=$((tot + 1)); if [ "$2" = ok ]; then ok=$((ok + 1)); echo "  PASSOU $1 $3" >> $R; else echo "  FALHOU $1 $3" >> $R; fi; }
bl() { cat /sys/class/backlight/*/bl_power 2>/dev/null | head -1; }
mhz() { echo $(( $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq) / 1000 )); }
acende() { p=$(cat /tmp/standby-tela.pid 2>/dev/null); [ -n "$p" ] && kill -USR2 "$p"; sleep 2; }
forks() { sed -n 's/^processes //p' /proc/stat; }
S=$(sed -n 's/^standby=//p' /mnt/sd/estacao.conf 2>/dev/null); S=${S:-30}
case "$(xdotool getactivewindow getwindowname 2>/dev/null)" in ""|Lancador|Barra) ;; *) echo "ABORTADO: tablet em uso" >> $R; cat $R; exit 1 ;; esac
[ "$S" -gt 0 ] && [ "$S" -le 90 ] || { echo "ABORTADO: standby=$S (0 = nunca, ou longo demais)" >> $R; cat $R; exit 1; }
grep -q inibido /usr/bin/standby-tela || { echo "ABORTADO: standby-tela sem a inibição (imagem antiga)" >> $R; cat $R; exit 1; }
gpu() { dmesg | grep -cE "lima.*(page fault|job timeout|bus stop timeout)"; }
G0=$(gpu); acende; MAX=$(mhz); E=$((S + 8))   # MAX com a tela acesa (apagada = 432 MHz)
echo "standby-inibe-teste $(date '+%d/%m %H:%M') standby=${S}s cpu_max=${MAX} MHz" >> $R
# 1. controle
acende; sleep $E
[ "$(bl)" = 4 ] && passo controle ok "apagou em ${S}s; CPU $(mhz) MHz" || passo controle falha "bl_power=$(bl) (devia apagar)"
acende
# base de forks em repouso (sem inibição, tela acesa)
f0=$(forks); sleep 30; f1=$(forks); BASE=$((f1 - f0)); acende
# 2. arquivo de inibição
sleep 600 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- & SP=$!
inibe-tela ligar $SP
sleep $E
[ "$(bl)" = 0 ] && passo arquivo ok "acesa com /tmp/inibe-tela/$SP; CPU $(mhz) MHz" || passo arquivo falha "apagou com a inibição"
f0=$(forks); sleep 30; f1=$(forks)
[ $((f1 - f0)) -le $((BASE + BASE / 4 + 4)) ] && passo custo ok "$((f1 - f0)) forks em 30 s inibido (base sem inibição: $BASE)" || passo custo falha "$((f1 - f0)) forks em 30 s inibido (base $BASE)"
kill $SP; sleep $((E + 6))
[ ! -e /tmp/inibe-tela/$SP ] && [ "$(bl)" = 4 ] && passo arquivo_morto ok "dono morto: arquivo apagado e tela apagou" \
  || passo arquivo_morto falha "arquivo=$([ -e /tmp/inibe-tela/$SP ] && echo ficou || echo sumiu) bl_power=$(bl)"
acende
# 4. jogo de verdade em tela cheia (Heroes 3, se instalado): 2x o tempo do standby sem apagar
if command -v jogo-heroes3 > /dev/null && [ -n "$(jogo-heroes3 --procura)" ]; then
  jogo-heroes3 > /tmp/standby-heroes.out 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
  i=0; w=""; while [ $i -lt 60 ] && [ -z "$w" ]; do sleep 1; i=$((i + 1)); w=$(xdotool search --onlyvisible --class vcmiclient 2>/dev/null | head -1); done
  if [ -n "$w" ]; then
    sleep $((2 * S + 10))
    [ "$(bl)" = 0 ] && [ "$(mhz)" -gt 432 ] && passo heroes ok "acesa por $((2 * S + 10)) s com o Heroes em tela cheia, CPU $(mhz) MHz" \
      || passo heroes falha "bl_power=$(bl) CPU $(mhz) MHz"
    grep -q "Authorization required" /tmp/standby.log && passo x_auth falha "standby sem acesso ao X" || passo x_auth ok "standby consulta o X"
    # o VCMI responde ao WM_DELETE com um "sair?" e aí não sai nem com SIGTERM: fecha direto por SIGTERM (como o jogos-teste)
    pidof vcmiclient > /dev/null && { kill $(pidof vcmiclient); i=0; while pidof vcmiclient > /dev/null && [ $i -lt 15 ]; do sleep 1; i=$((i + 1)); done; }
    pidof vcmiclient > /dev/null && { kill -9 $(pidof vcmiclient); echo "  !! Heroes fechado com SIGKILL" >> $R; }
    sleep 3
  else passo heroes falha "janela do Heroes não apareceu em 60 s"; pidof vcmiclient > /dev/null && kill $(pidof vcmiclient); fi
  acende
fi
[ "$(gpu)" = "$G0" ] && passo gpu ok "lima sem erro novo" || passo gpu falha "lima: $G0 → $(gpu)"
pidof standby-tela > /dev/null && passo vivo ok "standby-tela rodando" || passo vivo falha "standby-tela morreu"
echo "RESULTADO standby-inibe: $ok/$tot" >> $R
cat $R
