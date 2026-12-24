#!/bin/bash
cd "/media/intel-nas-dados/Embarcados/Tablets/Ainol Novo 7 Rainbow"
echo "STANDBY $(date +%H:%M)"
timeout 1200 scripts/ssh-tablet.sh 'timeout 1100 flock /tmp/tablet-teste.lock sh /tmp/ao-vivo-standby.sh'
echo "STANDBY fim $?"
echo "HEROES $(date +%H:%M)"
timeout 3000 scripts/jogos-teste.sh vcmi > logs/heroes-rev3b-$(date +%Y%m%d-%H%M).log 2>&1
r=$(grep "^relatório:" logs/heroes-rev3b-*.log | tail -1 | cut -d' ' -f2-)
echo "HEROES fim $r"; [ -n "$r" ] && grep -E "MEDIDA|FALHOU|RESULTADO|!!|PASSOU (mapa|musica)" "$r"
