#!/bin/sh
# menu-texto-previas.sh — prévias PNG do menu de texto (25/12, docs/36 "Menu de texto"): antes (estacao.h de antes,
# guardado em previas/menu-texto/estacao-antes.h) e depois (o atual), nos temas claro/escuro, Anos 90 e Retrô, em
# paisagem e retrato, pt e en. Compila no servidor (cairo do host) e traz para previas/menu-texto/.
set -e
PROJ="$(cd "$(dirname "$0")/.." && pwd)"; PKG="$PROJ/buildroot-ext/package"; D="$PROJ/previas/menu-texto"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/menu-texto-previa
mkdir -p "$D"
ssh "$SRV" "rm -rf $R; mkdir -p $R/antes $R/depois $R/id/pt $R/id/en $R/temas $R/png"
scp -q "$PROJ/scripts/menu-texto-previa.c" "$SRV:$R/"
scp -q "$PKG/comum/estacao.h" "$PKG/comum/idioma.h" "$PKG/comum/texto-util.h" "$SRV:$R/depois/" 2>/dev/null || scp -q "$PKG/comum/estacao.h" "$PKG/comum/idioma.h" "$SRV:$R/depois/"
scp -q "$D/estacao-antes.h" "$SRV:$R/antes/estacao.h"; scp -q "$PKG/comum/idioma.h" "$SRV:$R/antes/"
scp -q "$PKG/comum/idiomas/en.txt" "$SRV:$R/id/en/comum.txt"; scp -q "$PKG/brisa-texto/idiomas/en.txt" "$SRV:$R/id/en/brisa-texto.txt"
scp -q "$PKG/comum/curtos/pt.txt" "$SRV:$R/id/pt/curtos.txt"; scp -q "$PKG/comum/curtos/en.txt" "$SRV:$R/id/en/curtos.txt"
scp -q "$PKG/brisa-temas/temas/anos90.tema" "$SRV:$R/temas/"
ssh "$SRV" "set -e; cd $R
for v in antes depois; do gcc -O1 -w -I\$v -o prev-\$v menu-texto-previa.c \$(pkg-config --cflags --libs cairo x11 xtst xi) -lm; done
for v in antes depois; do for tema in claro escuro anos90 retro; do for idi in pt en; do
  case \$tema in claro) c='tema=claro';; escuro) c='tema=escuro';; anos90) c='tema=claro
estilo=anos90';; retro) c='tema=claro
interface=retro';; esac
  printf '%s\nidioma=%s\n' \"\$c\" \$idi > conf-\$tema-\$idi
  EST_CONF=$R/conf-\$tema-\$idi EST_TEMAS_DIR=$R/temas ESTACAO_IDIOMAS=$R/id ESTACAO_IDIOMA=\$idi ./prev-\$v png/\$v-\$tema-\$idi-paisagem.png 800 480 0
  EST_CONF=$R/conf-\$tema-\$idi EST_TEMAS_DIR=$R/temas ESTACAO_IDIOMAS=$R/id ESTACAO_IDIOMA=\$idi EST_ROTACAO=direita ./prev-\$v png/\$v-\$tema-\$idi-retrato.png 480 800 0
done; done; done
EST_CONF=$R/conf-claro-pt ESTACAO_IDIOMAS=$R/id ./prev-depois png/depois-claro-pt-sem-colar.png 800 480 1
EST_CONF=$R/conf-claro-pt ESTACAO_IDIOMAS=$R/id ./prev-depois png/depois-claro-pt-depois-de-tudo.png 800 480 2
EST_CONF=$R/conf-escuro-pt ESTACAO_IDIOMAS=$R/id ./prev-depois png/depois-escuro-pt-terminal.png 800 480 3"
scp -q "$SRV:$R/png/*.png" "$D/"; ls "$D" | wc -l
