#!/bin/bash
# 21/12: depois do 18 — teste da inibição do standby e bateria do Heroes (REV 3) no tablet, sob a trava do tablet
cd "/media/intel-nas-dados/Embarcados/Tablets/Ainol Novo 7 Rainbow"
until timeout 30 scripts/ssh-tablet.sh 'pidof Xorg >/dev/null' 2>/dev/null; do sleep 30; done
timeout 60 scripts/ssh-tablet.sh 'mkdir -p /tmp/jogos-teste-bin; cat > /tmp/standby-inibe-teste.sh; chmod +x /tmp/standby-inibe-teste.sh' < scripts/testes/standby-inibe-teste.sh
echo "STANDBY $(date +%H:%M)"
timeout 900 scripts/ssh-tablet.sh 'timeout 850 flock /tmp/tablet-teste.lock sh /tmp/standby-inibe-teste.sh'
echo "STANDBY fim $?"
echo "HEROES $(date +%H:%M)"
timeout 3000 scripts/jogos-teste.sh vcmi > logs/heroes-rev3-$(date +%Y%m%d-%H%M).log 2>&1
r=$(grep "^relatório:" logs/heroes-rev3-*.log | tail -1 | cut -d' ' -f2-)
echo "HEROES fim $r"; [ -n "$r" ] && grep -E "MEDIDA|FALHOU|RESULTADO|!!|PASSOU (mapa|musica)" "$r"
