#!/bin/bash
# texto-apps-imagem.sh — teste geral (24/12/2026): as prévias do texto-apps NO TABLET com os binários DA IMAGEM e da Loja
# instalada (/usr/bin, ligações em /tmp/f6/bin; nada de binário de /tmp). Mesmo tablet-roda.sh, trava, fds 3–9 fechados,
# EST_CONF próprio, md5 do /mnt/sd/estacao.conf antes/depois. Catálogos e curtas: os da imagem (cópia em /tmp/f6/idiomas).
set -u
P="$(cd "$(dirname "$0")/../../.." && pwd)"; AQ="$P/scripts/testes/texto-apps"; SSH="$P/scripts/ssh-tablet.sh"
APPS=${1:-"notas tarefas contatos avisos gravador tempo monitor teclado calendario relogio sobre arquivos backup loja calculadora conversor radio noticias qr compartilhar livros senhas copiados alternador bloqueio aviso-janela vpn armazenamento painel tocador calibrador videos usb-aviso ponte yt vnc vnc-servidor heroes-remoto tela"}
L=/tmp/f6-img; rm -rf $L; mkdir -p $L/apps; cp "$AQ"/apps/*.sh $L/apps/; cp "$AQ/tablet-roda.sh" $L/
md5a=$("$SSH" 'md5sum /mnt/sd/estacao.conf' | cut -d' ' -f1)
tar -C $L -cf - . | "$SSH" 'rm -rf /tmp/f6; mkdir -p /tmp/f6/bin; tar -C /tmp/f6 -xf - && cp -r /usr/share/estacao/idiomas /tmp/f6/idiomas'
"$SSH" "cd /tmp/f6/bin; for a in $APPS; do r=\$a; case \$a in backup) r=backup-nas;; vpn) r=vpn-fortinet;; teclado) r=brisa-teclado;; bloqueio) r=bloqueio-tela;; calibrador) r=calibra-toque;; esac; c=\$(command -v \$r) && ln -sf \$c \$a || echo \"sem binário na imagem: \$a\"; done"
"$SSH" "flock /tmp/tablet-teste.lock timeout 900 sh -c 'nice -n 5 sh /tmp/f6/tablet-roda.sh \"$APPS\"' 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-"
md5b=$("$SSH" 'md5sum /mnt/sd/estacao.conf' | cut -d' ' -f1)
[ "$md5a" = "$md5b" ] && echo "estacao.conf do tablet intacto ($md5a)" || echo "ATENÇÃO: estacao.conf do tablet MUDOU ($md5a → $md5b)"
rm -rf $L/out; mkdir -p $L/out; "$SSH" 'tar -C /tmp/f6/out -cf - .' | tar -C $L/out -xf - && python3 "$AQ/analisa.py" $L/out | tee "$P/logs/geral-2016/texto-apps-imagem.txt"
