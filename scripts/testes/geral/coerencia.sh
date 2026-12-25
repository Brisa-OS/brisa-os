#!/bin/bash
# coerencia.sh — teste geral de coerência visual (24/12/2026, pedido do Alan: "veja a coerência visual dos elementos em
# todas as telas"). Roda NO SERVIDOR (SERVIDOR-CASA), sem X, sobre as prévias *_PNG de cada app (as mesmas do texto-apps):
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/geral/coerencia.sh' [compila|previas|analisa|tudo]"
#  - compila: todos os apps do texto-apps (TAB) + lançador, Clássica, Configurações e Menu, com uma CÓPIA do comum/ em que
#    zona() anota cada alvo de toque (EST_ZONA_LOG); o estacao.h do projeto não muda. E o coerencia-shim.so (LD_PRELOAD).
#  - previas: cada app × tela em 11 combinações (paisagem/retrato × fonte 100/80/140, tema escuro = o do tablet; família
#    condensada (Fontes extras do build); inglês; tema claro; Clássica e Retrô) com EST_TEXTO_LOG + COER_LOG + EST_ZONA_LOG.
#  - analisa: coerencia-analisa.py → relatório e folhas de contato (previas/coerencia-2016/ no NAS).
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"; G="$NASP/scripts/testes/geral"
C=/srv/build/brisa-coerencia; O=$C/out; B=$C/bin; BO=/srv/build/br-out-weston; RI=/srv/build/brisa-interfaces
mkdir -p "$C" "$O" "$B"
# reaproveita TAB, previa, telas, fixtures, pk_sinc do texto-apps (etapa "nada" = só as funções)
SAIDA=$O; R=/srv/build/brisa-texto-apps; . "$NASP/scripts/testes/texto-apps/texto-apps.sh" nada
SAIDA=$O; O=$C/out
etapa=${1:-tudo}

comum_coer() {   # cópia do comum/ com zona() anotada
  rsync -a --delete "$PK/comum/" "$C/comum/"
  python3 - "$C/comum/estacao.h" <<'EOP'
import sys,re
p=sys.argv[1]; s=open(p,encoding='utf-8').read()
a='static __attribute__((unused)) void zona(double x, double y, double w, double h, int id) {'
assert a in s, 'zona() não achada'
log=('static FILE *est_zlog_f; static int est_zlog_ok=-1;\n'
     'static void est_zlog(double x,double y,double w,double h,int id){ if(est_zlog_ok<0){const char*e=getenv("EST_ZONA_LOG");'
     'est_zlog_ok=e&&*e&&(est_zlog_f=fopen(e,"a"))!=NULL;} if(est_zlog_ok){fprintf(est_zlog_f,"Z %.0f %.0f %.0f %.0f %d\\n",x,y,w,h,id);fflush(est_zlog_f);} }\n')
s=s.replace(a, log+a+' est_zlog(x,y,w,h,id);',1)
open(p,'w',encoding='utf-8').write(s)
EOP
}
compila() {
  comum_coer
  gcc -shared -fPIC -O2 -o "$C/coerencia-shim.so" "$G/coerencia-shim.c" $(pkg-config --cflags cairo) -ldl || echo "SHIM NÃO COMPILOU"
  rm -f "$B"/*
  echo "$TAB" | while IFS='|' read -r app pkg fontes libs; do
    [ -n "$app" ] || continue
    pk_sinc "$pkg" "$app"; pd=$(pk_dir "$pkg" "$app")
    src=""; for f in $fontes; do [ -f "$R/novo/$pd/src/$f" ] && src="$src $R/novo/$pd/src/$f"; done; [ -n "$src" ] || continue
    CC_EXTRA=""; [ -f "$AQ/apps/$app.sh" ] && CC_EXTRA=$(T_ARV=novo; . "$AQ/apps/$app.sh"; echo "${CC_EXTRA:-}")
    ex=""; [ "$libs" = MUPDF ] && ex="-lmupdf -lmupdf-third -lz -ljpeg -ljbig2dec -lopenjp2 -lgumbo -lmujs -lharfbuzz -lfreetype" || ex=$(pkg-config --cflags --libs $libs 2>/dev/null)
    nice -n 10 gcc -std=gnu99 -O2 -w -I"$C/comum" -I"$R/novo/$pd/src" -o "$B/$app" $src \
      $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2 xtst xi xrandr) $ex $CC_EXTRA -lm -lpthread 2>&1 | grep -E "error" | head -3
    [ -x "$B/$app" ] || echo "NÃO COMPILOU: $app"
  done
  for p in "lancador lancador/src/lancador.c" "brisa-classica brisa-interfaces/src/brisa-classica.c" \
           "configuracoes configuracoes/src/configuracoes.c" "menu-iniciar menu-iniciar/src/menu-iniciar.c"; do
    set -- $p; nice -n 10 gcc -std=gnu99 -O2 -w -I"$C/comum" -o "$B/$1" "$PK/$2" $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2 xtst xi) -lm || echo "NÃO COMPILOU: $1"
  done
  gcc -std=gnu99 -O2 -w -I"$C/comum" -o "$B/paleta-dump" "$G/paleta-dump.c" $(pkg-config --cflags --libs cairo) -lm
  echo "compilados: $(ls $B | wc -l)"
}
ns2() { sudo -n unshare -m -p -f --mount-proc bash -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
  mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications; \
  mkdir -p /usr/share/estacao/idiomas; mount -t tmpfs none /usr/share/estacao/idiomas; cp -r $BO/target/usr/share/estacao/idiomas/. /usr/share/estacao/idiomas/; \
  for f in '$PK'/*/idiomas/en.txt; do :; done; \
  mkdir -p /usr/share/estacao/temas; mount -t tmpfs none /usr/share/estacao/temas; cp '$PK/brisa-temas/'*/anos90.tema /usr/share/estacao/temas/ 2>/dev/null; \
  cp $RI/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; \
  export HOME=/tmp/home; $1"; }
previas_dentro() {
  fixtures; : > "$O/previas.log"
  # catálogos dos apps da Loja (não estão no target): package/<pkg>/idiomas/en.txt → idiomas/en/<app>.txt
  echo "$TAB" | while IFS='|' read -r app pkg fontes libs; do
    case $pkg in proj:*) continue;; esac
    for l in en; do f="$PK/$pkg/idiomas/$l.txt"; [ -f "$f" ] || continue
      dest=$(grep -o "idiomas/[^/]*/[a-z0-9-]*\.txt" "$PK/$pkg/$pkg.mk" 2>/dev/null | head -1 | sed 's#.*/##'); [ -n "$dest" ] || dest=$app.txt
      cp "$f" /usr/share/estacao/idiomas/$l/$dest; done
  done
  # Fontes extras (pacote brisa-fontes do build): fontconfig com a pasta a mais
  mkdir -p /tmp/fc; cat > /tmp/fc/fonts.conf <<EOF
<?xml version="1.0"?><!DOCTYPE fontconfig SYSTEM "fonts.dtd"><fontconfig><include ignore_missing="yes">/etc/fonts/fonts.conf</include><dir>$BO/build/brisa-fontes-1.0</dir><cachedir>/tmp/fc/cache</cachedir></fontconfig>
EOF
  export FONTCONFIG_FILE=/tmp/fc/fonts.conf EST_FONTES_DIR=/tmp/fx-fontes; mkdir -p /tmp/fx-fontes/brisa-extras
  cp $BO/build/brisa-fontes-1.0/ttf/* $BO/build/brisa-fontes-1.0/*/*.otf /tmp/fx-fontes/brisa-extras/ 2>/dev/null
  CB="p100:100:800:418:completa:escuro:pt: r100:100:480:738:completa:escuro:pt: p80:80:800:418:completa:escuro:pt: r80:80:480:738:completa:escuro:pt:
      p140:140:800:418:completa:escuro:pt: r140:140:480:738:completa:escuro:pt: pcond:100:800:418:completa:escuro:pt:condensada
      ren:100:480:738:completa:escuro:en: pen:100:800:418:completa:escuro:en: pclaro:100:800:418:completa:claro:pt: pclassica:100:800:418:classica:claro:pt: pretro:100:800:418:retro:claro:pt:"
  for cb in $CB; do
    IFS=: read -r nome fonte W H itf tema idi fam <<< "$cb"
    d="$O/$nome"; [ -n "${SO_PALETA:-}" ] || rm -rf "$d"; mkdir -p "$d"
    printf 'interface=%s\ntema=%s\nfonte=%s\nconf3=1\nidioma=%s\n' "$itf" "$tema" "$fonte" "$idi" > /tmp/estacao.conf
    [ -n "$fam" ] && echo "fonte_familia=$fam" >> /tmp/estacao.conf
    export EST_CONF=/tmp/estacao.conf EST_INTERFACE=$itf ESTACAO_IDIOMA=$idi
    [ "$W" -lt 600 ] && export EST_ROTACAO=direita || export EST_ROTACAO=normal
    $B/paleta-dump > "$d/paleta.txt"
    [ -n "${SO_PALETA:-}" ] && continue
    roda1() {   # roda1 <nome-da-tela> <comando...>   (logs ao lado do PNG)
      local n=$1; shift; rm -f "$d/$n".{txt,coer,zon}
      EST_TEXTO_LOG="$d/$n.txt" COER_LOG="$d/$n.coer" EST_ZONA_LOG="$d/$n.zon" LD_PRELOAD=$C/coerencia-shim.so timeout 20 "$@" >> "$O/previas.log" 2>&1
    }
    echo "$TAB" | while IFS='|' read -r app pkg fontes libs; do
      [ -n "$app" ] && [ -x "$B/$app" ] || continue
      for tl in $(telas "$app"); do
        rm -f "$d/$app-$tl".{log,coer,zon}
        EST_TEXTO_LOG="$d/$app-$tl.log" COER_LOG="$d/$app-$tl.coer" EST_ZONA_LOG="$d/$app-$tl.zon" LD_PRELOAD=$C/coerencia-shim.so \
          timeout 20 bash -c "$(declare -f previa); AQ='$AQ' R='$R' O='$O'; previa '$B' '$app' '$tl' '$W' '$H' '$d/$app-$tl.png'"
      done
    done
    # cascas (tela inicial e cortina/painel), Configurações (10 seções, topo) e Menu (chips 0 e 2, folha ⋯)
    WH=$((H + 62)); [ "$W" -lt 600 ] && WH=800
    for s in wifi energia tela aparencia inicio som toque seguranca apps sistema; do
      roda1 configuracoes-$s env CONF_PNG="$d/configuracoes-$s.png" CONF_SEC=$s CONF_W=$W CONF_H=$((H - 4)) $B/configuracoes
    done
    mkdir -p /tmp/menu-rec; export MENU_RECENTES=/tmp/menu-rec/r MENU_LOJA_INST=/tmp/menu-rec
    roda1 menu-inicio env MENU_PNG="$d/menu-inicio.png" MENU_W=$W MENU_H=$((H - 4)) $B/menu-iniciar
    roda1 menu-todos env MENU_PNG="$d/menu-todos.png" MENU_CHIP=2 MENU_W=$W MENU_H=$((H - 4)) $B/menu-iniciar
    roda1 menu-folha env MENU_PNG="$d/menu-folha.png" MENU_FOLHA=mais MENU_W=$W MENU_H=$((H - 4)) $B/menu-iniciar
    if [ "$itf" != retro ]; then
      roda1 casca-completa env EST_INTERFACE=completa LANCADOR_PNG="$d/casca-completa.png" LANCADOR_W=$W LANCADOR_H=$WH $B/lancador
      roda1 cortina-completa env EST_INTERFACE=completa LANCADOR_PNG=/tmp/x.png LANCADOR_PAINEL="$d/cortina-completa.png" LANCADOR_W=$W LANCADOR_H=$WH $B/lancador
      roda1 casca-classica env EST_INTERFACE=classica CLASSICA_PNG="$d/casca-classica.png" CLASSICA_FUNDO=/nao-existe CLASSICA_W=$W CLASSICA_H=$WH $B/brisa-classica
      roda1 cortina-classica env EST_INTERFACE=classica CLASSICA_PNG="$d/cortina-classica.png" CLASSICA_PAINEL=1 CLASSICA_FUNDO=/nao-existe CLASSICA_W=$W CLASSICA_H=$WH $B/brisa-classica
    fi
    echo "$nome: $(ls $d/*.png 2>/dev/null | wc -l) prévias"
  done
}
case $etapa in
  compila) compila ;;
  previas) ns2 "SO_PALETA=${SO_PALETA:-} C=$C O=$O B=$B BO=$BO PK='$PK' NASP='$NASP' AQ='$AQ' R=$R RI=$RI TAB='$TAB'; $(declare -f fixtures previa telas previas_dentro pk_dir pk_sinc so); previas_dentro"
           sudo -n chown -R "$(id -u):$(id -g)" "$O" ;;
  analisa) python3 "$G/coerencia-analisa.py" "$O" "$NASP/previas/coerencia-2016" | tee "$O/relatorio.txt" ;;
  tudo) compila; "$0" previas; "$0" analisa ;;
esac
