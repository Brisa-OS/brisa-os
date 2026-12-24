#!/bin/sh
# vcmi-ab-estado.sh (21/12): o crash do 1º turno da IA vem do estado salvo do usuário? Roda o vcmi-ab.sh com o
# persistentStorage.json (battleModeSettings do modo "só batalha") fora do lugar; devolve o arquivo no fim (sempre).
C=/root/.config/vcmi
for d in $C $C/vcmi; do [ -f $d/persistentStorage.json ] && mv $d/persistentStorage.json $d/persistentStorage.json.ab; done
trap 'for d in $C $C/vcmi; do [ -f $d/persistentStorage.json.ab ] && mv -f $d/persistentStorage.json.ab $d/persistentStorage.json; done' EXIT INT TERM
sh /tmp/vcmi-ab.sh "${1:-sem-persistent}"
