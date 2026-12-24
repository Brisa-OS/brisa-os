#!/bin/sh
# vcmi-ab-settings.sh (21/12): bisseção do crash da REV 3 pelas configurações. Para cada variante /tmp/vs-<nome>.json,
# troca o settings.json do VCMI, roda o vcmi-ab.sh e devolve a config do Alan no fim (sempre).
C=/root/.config/vcmi/settings.json
cp $C /tmp/vcmi-settings.alan; trap 'cp /tmp/vcmi-settings.alan $C' EXIT INT TERM
for n in "$@"; do cp /tmp/vs-$n.json $C; sh /tmp/vcmi-ab.sh "$n"; done
