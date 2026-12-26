#!/bin/bash
# fluido-pc.sh [arm|x86] — 26/12/2026 «Configurações lenta, toques fantasmas»: compila no SERVIDOR-CASA.
#   arm: configuracoes (atual), configuracoes-31 (cópia de antes da 3.2, /srv/build/brisa-cfg32/antes) e config-teste
#        com a toolchain do Buildroot → /srv/build/brisa-fluido/arm.tar (para o fluido-tablet.sh)
#   x86: o mesmo com o gcc do servidor (avisos = revisão)
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-fluido; mkdir -p $R/src $R/arm $R/bin
for p in comum configuracoes lancador standby-tela; do mkdir -p $R/src/$p; rsync -a --delete "$PK/$p/" $R/src/$p/; done
F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-misleading-indentation -Wno-unused-function"
cd $R
if [ "${1:-arm}" = x86 ]; then
  X="$(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2)" TT="$(pkg-config --cflags --libs cairo x11 xtst xi)"
  gcc $F -Isrc/comum -o bin/configuracoes src/configuracoes/src/configuracoes.c $X -lm || exit 1
  gcc $F -Isrc/comum -o bin/config-teste src/configuracoes/src/config-teste.c $TT -lm || exit 1
  [ -x bin/configuracoes-antes ] || gcc $F -w -Iantes/comum -o bin/configuracoes-antes antes/configuracoes/src/configuracoes.c $X -lm
  echo "x86 ok"; [ "${2:-}" = compara ] || exit 0
  # compara: PNG de todas as seções (paisagem/retrato, fonte 80/100/140, 3 rolagens) antes × depois, pixel a pixel
  D=/tmp/fluido-cmp; rm -rf $D; mkdir -p $D; dif=0; tot=0
  for o in 800:418 480:738; do Wd=${o%%:*}; Hd=${o##*:}; for f in 80 100 140; do
    printf "interface=completa\nfonte=$f\n" > $D/c.conf; [ $Wd = 480 ] && echo "tela_rotacao=direita" >> $D/c.conf
    for s in wifi energia tela aparencia inicio som toque seguranca apps sistema inicio#editar_cortina; do for r in 0 300 900; do
      for v in antes novo; do B=bin/configuracoes; [ $v = antes ] && B=bin/configuracoes-antes
        EST_CONF=$D/c.conf EST_INTERFACE=completa CONF_PNG=$D/$v.png CONF_SEC=$s CONF_ROL=$r CONF_W=$Wd CONF_H=$Hd $B 2>/dev/null; done
      tot=$((tot+1)); if ! cmp -s $D/antes.png $D/novo.png; then
        n=$(python3 -c "
from PIL import Image, ImageChops; a=Image.open('$D/antes.png').convert('RGB'); b=Image.open('$D/novo.png').convert('RGB'); bb=ImageChops.difference(a,b).getbbox(); print(bb)")
        [ "$n" = None ] || { dif=$((dif+1)); echo "DIFERE $Wd f$f $s rol $r: $n"; cp $D/antes.png "$D/a-$Wd-$f-${s//#/_}-$r.png"; cp $D/novo.png "$D/n-$Wd-$f-${s//#/_}-$r.png"; }; fi
    done
      for r in 150 600; do   # quadro da rolagem (imagem alta) × quadro completo na mesma rolagem
        EST_CONF=$D/c.conf EST_INTERFACE=completa CONF_PNG=$D/cheio.png CONF_SEC=$s CONF_ROL=$r CONF_W=$Wd CONF_H=$Hd bin/configuracoes 2>/dev/null
        EST_CONF=$D/c.conf EST_INTERFACE=completa CONF_PNG=$D/rola.png CONF_SEC=$s CONF_PNG_ROLAGEM=$r CONF_W=$Wd CONF_H=$Hd bin/configuracoes 2>/dev/null
        tot=$((tot+1)); n=$(python3 -c "
from PIL import Image, ImageChops; a=Image.open('$D/cheio.png').convert('L'); b=Image.open('$D/rola.png').convert('L'); d=ImageChops.difference(a,b); bb=d.getbbox(); print(bb if bb and d.getextrema()[1]>40 else None)")
        [ "$n" = None ] || { dif=$((dif+1)); echo "ROLAGEM DIFERE $Wd f$f $s rol $r: $n"; cp $D/cheio.png "$D/c-$Wd-$f-${s//#/_}-$r.png"; cp $D/rola.png "$D/r-$Wd-$f-${s//#/_}-$r.png"; }
      done
    done; done; done
  echo "comparação: $tot quadros, $dif diferentes"; exit 0
fi
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
X="$($PC --cflags --libs cairo cairo-xlib x11 imlib2)" TT="$($PC --cflags --libs cairo x11 xtst xi)"
nice $CC $F -Isrc/comum -o arm/configuracoes src/configuracoes/src/configuracoes.c $X -lm || exit 1
A=/srv/build/brisa-cfg32/antes
[ -x arm/configuracoes-31 ] || nice $CC $F -w -I$A/comum -o arm/configuracoes-31 $A/configuracoes/src/configuracoes.c $X -lm || exit 1
nice $CC $F -Isrc/comum -o arm/config-teste src/configuracoes/src/config-teste.c $TT -lm || exit 1
nice $CC $F -Wno-format-truncation -Wno-unused-function -Isrc/comum -o arm/casca-toque-teste src/lancador/src/casca-toque-teste.c $TT -lm || exit 1
nice $CC $F -o arm/standby-tela src/standby-tela/src/standby-tela.c $($PC --cflags --libs x11) || exit 1
tar -C arm -cf arm.tar configuracoes configuracoes-31 config-teste casca-toque-teste standby-tela && echo "arm.tar ok"
