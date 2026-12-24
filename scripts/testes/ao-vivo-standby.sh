#!/bin/sh
# roda o standby-tela de teste (/tmp) no lugar do da imagem, com o ambiente do init (HOME=/, sem XAUTHORITY), faz o teste e volta
S=$(sed -n 's/^standby=//p' /mnt/sd/estacao.conf 2>/dev/null); S=${S:-30}
killall standby-tela; sleep 1; mkdir -p /tmp/st
env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin HOME=/ setsid /tmp/st/standby-tela $S > /tmp/standby.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
sleep 3
sh /tmp/standby-inibe-teste.sh
killall standby-tela; sleep 1
setsid /etc/init.d/S98standby start < /dev/null > /dev/null 2>&1 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; sleep 2; pidof standby-tela > /dev/null && echo "standby da imagem de volta"
