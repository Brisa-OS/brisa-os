#!/bin/bash
# texto-apps-tablet.sh — F6 (24/12): as prévias do texto-apps rodando NO TABLET (binários ARM em /tmp, nada no sistema).
#   scripts/testes/texto-apps/texto-apps-tablet.sh "loja arquivos calendario ..."
# 1) servidor: texto-apps.sh arm (toolchain do build); 2) binários + apps/*.sh + curtos → tablet /tmp/f6;
# 3) flock /tmp/tablet-teste.lock + timeout, fds 3–9 fechados; EST_CONF próprio e md5 do /mnt/sd/estacao.conf antes/depois;
# 4) traz os logs e roda o analisa.py aqui (relatório em logs/texto-apps-tablet-<data>.txt).
set -u
P="$(cd "$(dirname "$0")/../../.." && pwd)"; AQ="$P/scripts/testes/texto-apps"; SSH="$P/scripts/ssh-tablet.sh"
APPS=${1:-"loja arquivos calendario relogio sobre notas tarefas contatos avisos calculadora alternador bloqueio tocador senhas"}
L=/tmp/f6-tablet; rm -rf $L; mkdir -p $L/bin $L/apps $L/idiomas/pt $L/idiomas/en
SRV=admin@192.168.21.22; NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"
ssh -o BatchMode=yes $SRV "APPS_SO='$APPS' bash '$NASP/scripts/testes/texto-apps/texto-apps.sh' arm" 2>&1 | tail -3
for a in $APPS; do scp -q $SRV:/srv/build/brisa-texto-apps/bin-arm/$a $L/bin/ 2>/dev/null || echo "sem binário ARM: $a"; done
cp "$AQ"/apps/*.sh $L/apps/; cp "$AQ/tablet-roda.sh" $L/
cp "$P/buildroot-ext/package/comum/curtos/pt.txt" $L/idiomas/pt/curtos.txt; cp "$P/buildroot-ext/package/comum/curtos/en.txt" $L/idiomas/en/curtos.txt
IP=$("$P/scripts/ip-tablet.sh")
md5a=$("$SSH" 'md5sum /mnt/sd/estacao.conf' | cut -d' ' -f1)
tar -C $L -cf - . | "$SSH" 'rm -rf /tmp/f6; mkdir -p /tmp/f6; tar -C /tmp/f6 -xf - && chmod +x /tmp/f6/bin/*'   # o tablet não tem scp
"$SSH" "flock /tmp/tablet-teste.lock timeout 600 sh -c 'nice -n 5 sh /tmp/f6/tablet-roda.sh \"$APPS\"' 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-"
md5b=$("$SSH" 'md5sum /mnt/sd/estacao.conf' | cut -d' ' -f1)
[ "$md5a" = "$md5b" ] && echo "estacao.conf do tablet intacto ($md5a)" || echo "ATENÇÃO: estacao.conf do tablet MUDOU ($md5a → $md5b)"
rm -rf $L/out; mkdir -p $L/out; "$SSH" 'tar -C /tmp/f6/out -cf - .' | tar -C $L/out -xf - && python3 "$AQ/analisa.py" $L/out | tee "$P/logs/texto-apps-tablet-$(date +%Y%m%d-%H%M).txt"
