#!/bin/sh
# teste-c-lote2-tablet.sh — roda NO TABLET (de /tmp/c-lote2) os testes automáticos de C13 Copiados, C12 QR, C4 Compartilhar
# e C5 Livros (21/12/2026). Chamado pelo notebook assim:
#   scripts/ssh-tablet.sh 'timeout 3000 flock /tmp/tablet-teste.lock sh /tmp/c-lote2/roda.sh [apps] 3>&- 9>&-'
# Usa os binários e bibliotecas de /tmp/c-lote2 (LD_LIBRARY_PATH: libmupdf, libgumbo, libjbig2dec, libqrencode ainda não estão
# na imagem). Nada em /usr é sobrescrito. Copiados: troca o brisa-texto da imagem pelo de /tmp só durante o teste e religa o
# da imagem no fim (setsid, fds fechados). Relatórios: /tmp/<app>-teste.txt. GPU (lima "job timeout") conferida antes e depois.
B=/tmp/c-lote2
APPS="${1:-copiados qr compartilhar livros}"
export DISPLAY=:0 ESTACAO_IDIOMAS=$B/idiomas LD_LIBRARY_PATH=$B/lib PATH=$B:/usr/sbin:/usr/bin:/sbin:/bin
gpu() { dmesg | grep -c "job timeout"; }
echo "GPU antes: $(gpu) job timeout"
religa_texto() {   # $1 = binário do brisa-texto
    killall brisa-texto 2>/dev/null; sleep 1
    setsid "$1" > /tmp/brisa-texto.log 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- &
    sleep 1
}
for a in $APPS; do
    echo "== $a"
    case $a in
        copiados)
            cp $B/brisa-texto /tmp/brisa-texto 2>/dev/null   # o nome do processo precisa ser "brisa-texto"
            religa_texto /tmp/brisa-texto
            COPIADOS_BIN=$B/copiados timeout 1800 $B/copiados-teste > /dev/null 2>&1
            religa_texto /usr/bin/brisa-texto; rm -f /tmp/brisa-texto ;;
        qr) QR_BIN=$B/qr timeout 1800 $B/qr-teste > /dev/null 2>&1 ;;
        compartilhar) COMPARTILHAR_BIN=$B/compartilhar timeout 1800 $B/compartilhar-teste > /dev/null 2>&1 ;;
        livros) LIVROS_BIN=$B/livros timeout 1800 $B/livros-teste > /dev/null 2>&1 ;;
    esac
    grep -E "FALHOU|RESUMO" /tmp/$a-teste.txt 2>/dev/null || echo "(sem relatório)"
done
echo "GPU depois: $(gpu) job timeout"
