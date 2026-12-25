#!/bin/bash
# texto-apps.sh — F6 (docs/36 §8.5 item 5–6, 24/12/2026): texto responsivo nos apps nativos.
# Roda NO SERVIDOR (SERVIDOR-CASA), lendo o projeto do NAS montado, sem X (modo *_PNG de cada app):
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/texto-apps/texto-apps.sh' [etapa]"
# Etapas: compila | previas | analisa | compara | tudo (padrão).  APPS_SO="notas loja" restringe.
#  - "antes" = as fontes guardadas em $R/antes (cópia de antes da F6, 24/12 17:45); "novo" = as fontes do NAS.
#  - previas: cada app × tela em 5 combinações: padrão (fonte 100; paisagem 800×418 e retrato 480×738, para o
#    antes × novo) e fonte 80/140 × paisagem/retrato com EST_TEXTO_LOG (caixa de cada texto desenhado).
#  - analisa (analisa.py): por app e combinação, PASSOU / PASSOU* (reticências ou abreviação, aceitas) / FALHOU
#    (texto fora da janela, duas caixas sobrepostas > 2 px, ou texto encolhido abaixo do piso 0,85× pelo est_texto
#    antigo); custo = tempo médio da prévia antes × novo.
#  - compara: fonte 100 antes × novo, pixel a pixel (critério: idêntico ou diferença mínima justificada).
# Nada aqui mexe nos contêineres (Tela/YT/Heroes/Info): namespace com /tmp próprio, nice 10.
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"; AQ="$NASP/scripts/testes/texto-apps"
R=/srv/build/brisa-texto-apps; O=${SAIDA:-$R/out}; RI=/srv/build/brisa-interfaces
mkdir -p "$O"
etapa=${1:-tudo}
# app | pacote | fonte(s) | libs pkg-config extras
TAB="notas|brisa-notas|notas.c|
tarefas|brisa-tarefas|tarefas.c|
contatos|brisa-contatos|contatos.c|
avisos|brisa-avisos|avisos.c|
gravador|brisa-gravador|gravador.c|alsa vorbisenc vorbisfile vorbis ogg
tempo|brisa-tempo|tempo.c|
monitor|brisa-monitor|monitor.c|
teclado|brisa-teclado|brisa-teclado.c|
calendario|calendario|calendario.c|
relogio|relogio|relogio.c|
sobre|sobre|sobre.c|
arquivos|arquivos|arquivos.c|
backup|backup-nas|backup-nas.c|
loja|loja|loja.c|
calculadora|calculadora|calculadora.c|
conversor|brisa-conversor|conversor.c|
radio|brisa-radio|radio.c|
noticias|brisa-noticias|noticias.c|
qr|brisa-qr|qr.c|libqrencode libcrypto
compartilhar|brisa-compartilhar|compartilhar.c|libqrencode libcrypto
livros|brisa-livros|livros.c|MUPDF
senhas|brisa-senhas|senhas.c kdbx.c|libcrypto expat zlib
copiados|brisa-texto|copiados.c|
alternador|alternador|alternador.c|
bloqueio|bloqueio-tela|bloqueio-tela.c|
aviso-janela|carga|aviso.c|
vpn|vpn-fortinet|vpn-fortinet.c|
armazenamento|armazenamento|armazenamento.c|
painel|painel|painel.c|
pergunta|painel|pergunta.c|
tocador|tocador|tocador.c|
galeria|galeria|galeria.c|imlib2
calibrador|calibra-toque|calibra-toque.c|
videos|videos|videos.c|
usb-aviso|brisa-usb|usb-aviso.c|
ponte|ponte|ponte.c|
camera|camera|camera.c|egl glesv2 libjpeg
yt|proj:brisa-yt/cliente|yt.c|
vnc|proj:brisa-vnc/cliente|vnc.c|libvncclient
vnc-servidor|proj:brisa-vnc/compartilhar|vnc-servidor.c|
heroes-remoto|proj:brisa-heroes-remoto/cliente|heroes-remoto.c|egl glesv2 libavcodec libavutil alsa gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0
tela|proj:brisa-tela/cliente|tela.c rede.c pagina.c despacho.c decod-lavc.c decod-vpu.c desenho-gl.c audio.c|egl glesv2 libavcodec libavutil alsa gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0"
# F6b (24/12): pacote "proj:<caminho>" = cliente em projetos/<caminho> (copiado para $R/<árvore>/proj-<app>/src)
# pasta local do pacote e cópia das fontes do NAS: pk_dir <pkg> <app>  /  pk_sinc <pkg> <app>
pk_dir() { case $1 in proj:*) echo "proj-$2";; *) echo "$1";; esac; }
pk_sinc() { case $1 in proj:*) mkdir -p "$R/novo/proj-$2/src"; rsync -a --delete "$NASP/projetos/${1#proj:}/" "$R/novo/proj-$2/src/";;
                       *) rsync -a --delete "$PK/$1/" "$R/novo/$1/";; esac; }
so() { [ -z "${APPS_SO:-}" ] && return 0; case " $APPS_SO " in *" $1 "*) return 0;; esac; return 1; }

compila() {
  for t in antes novo; do mkdir -p "$R/bin-$t" "$R/$t"; done
  rsync -a --delete "$PK/comum/" "$R/novo/comum/"
  echo "$TAB" | while IFS='|' read -r app pkg fontes libs; do
    [ -n "$app" ] || continue; so "$app" || continue
    pk_sinc "$pkg" "$app"; pd=$(pk_dir "$pkg" "$app")
    for t in antes novo; do
      [ -d "$R/$t/$pd/src" ] || continue
      src=""; for f in $fontes; do [ -f "$R/$t/$pd/src/$f" ] && src="$src $R/$t/$pd/src/$f"; done
      [ -n "$src" ] || continue
      CC_EXTRA=""; [ -f "$AQ/apps/$app.sh" ] && CC_EXTRA=$(T_ARV=$t; . "$AQ/apps/$app.sh"; echo "${CC_EXTRA:-}")
      ex=""; [ "$libs" = MUPDF ] && ex="-lmupdf -lmupdf-third -lz -ljpeg -ljbig2dec -lopenjp2 -lgumbo -lmujs -lharfbuzz -lfreetype" || ex=$(pkg-config --cflags --libs $libs 2>/dev/null)
      rm -f "$R/bin-$t/$app"
      nice -n 10 gcc -std=gnu99 -O2 -w -I"$R/$t/comum" -I"$R/$t/$pd/src" -o "$R/bin-$t/$app" $src \
        $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2 xtst xi xrandr) $ex $CC_EXTRA -lm -lpthread 2>&1 | grep -E "error" | head -3
      [ -x "$R/bin-$t/$app" ] || echo "NÃO COMPILOU: $t/$app"
    done
  done
  echo "compilados: antes $(ls $R/bin-antes | wc -l), novo $(ls $R/bin-novo | wc -l)"
}
# binários ARM (toolchain e staging do build do servidor) para rodar as prévias no tablet: texto-apps-tablet.sh
arm() {
  local BO=/srv/build/br-out-weston CC=/srv/build/br-out-weston/host/bin/arm-linux-gcc; mkdir -p "$R/bin-arm"
  export PKG_CONFIG_SYSROOT_DIR=$BO/staging PKG_CONFIG_LIBDIR=$BO/staging/usr/lib/pkgconfig:$BO/staging/usr/share/pkgconfig
  rsync -a --delete "$PK/comum/" "$R/novo/comum/"
  echo "$TAB" | while IFS='|' read -r app pkg fontes libs; do
    [ -n "$app" ] || continue; so "$app" || continue
    pk_sinc "$pkg" "$app"; pd=$(pk_dir "$pkg" "$app")
    src=""; for f in $fontes; do [ -f "$R/novo/$pd/src/$f" ] && src="$src $R/novo/$pd/src/$f"; done; [ -n "$src" ] || continue
    ex=""; [ "$libs" = MUPDF ] && ex="-lmupdf" || ex=$(pkg-config --cflags --libs $libs 2>/dev/null)
    CC_EXTRA=""; [ -f "$AQ/apps/$app.sh" ] && CC_EXTRA=$(T_ARV=novo ARM=1; . "$AQ/apps/$app.sh"; echo "${CC_EXTRA:-}")
    rm -f "$R/bin-arm/$app"
    nice -n 10 $CC --sysroot=$BO/staging -std=gnu99 -O2 -w -I"$R/novo/comum" -I"$R/novo/$pd/src" -o "$R/bin-arm/$app" $src \
      $(pkg-config --cflags --libs cairo cairo-xlib x11 xtst xi) $ex $CC_EXTRA -lm -lpthread 2>&1 | grep -E "error" | head -3
    [ -x "$R/bin-arm/$app" ] || echo "NÃO COMPILOU (arm): $app"
  done
  echo "arm: $(ls $R/bin-arm | wc -l) binários em $R/bin-arm"
}
ns() { sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
  mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications; \
  mkdir -p /usr/share/estacao/idiomas; mount -t tmpfs none /usr/share/estacao/idiomas; \
  mkdir -p /usr/share/estacao/idiomas/pt /usr/share/estacao/idiomas/en; \
  cp '$PK/comum/curtos/pt.txt' /usr/share/estacao/idiomas/pt/curtos.txt; cp '$PK/comum/curtos/en.txt' /usr/share/estacao/idiomas/en/curtos.txt; \
  export HOME=/tmp/home SAIDA='$O' APPS_SO='${APPS_SO:-}' COM_ANTES='${COM_ANTES:-}'; $1"; }   # sudo limpa o ambiente: repassa

# uma prévia: previa <bin-dir> <app> <tela> <W> <H> <png>   (o log vai em EST_TEXTO_LOG, herdado)
previa() {
  local B=$1 a=$2 tl=$3 W=$4 H=$5 p=$6 X=/tmp/fx
  [ -x "$B/$a" ] || return 0
  ( cd /tmp
  if [ -f "$AQ/apps/$a.sh" ]; then . "$AQ/apps/$a.sh"; previa_app; exit; fi   # apps/<app>.sh: TELAS, previa_app, fixture_app, CC_EXTRA
  case $a in
    notas) NOTAS_DIR=$X/notas NOTAS_TELA=$tl NOTAS_PNG=$p NOTAS_W=$W NOTAS_H=$H "$B/notas" ;;
    tarefas) TAREFAS_DIR=$X/tarefas TAREFAS_TELA=$tl TAREFAS_PNG=$p TAREFAS_W=$W TAREFAS_H=$H "$B/tarefas" ;;
    contatos) CONTATOS_DIR=$X/contatos CONTATOS_TELA=$tl CONTATOS_PNG=$p CONTATOS_W=$W CONTATOS_H=$H "$B/contatos" ;;
    avisos) AVISOS_DIR=$X/avisos AVISOS_PNG=$p AVISOS_W=$W AVISOS_H=$H "$B/avisos" ;;
    gravador) GRAVADOR_DIR=$X/gravacoes GRAVADOR_PNG=$p GRAVADOR_W=$W GRAVADOR_H=$H "$B/gravador" ;;
    tempo) TEMPO_PNG=$p TEMPO_W=$W TEMPO_H=$H "$B/tempo" ;;
    monitor) MONITOR_TELA=$tl MONITOR_PNG=$p MONITOR_W=$W MONITOR_H=$H "$B/monitor" ;;
    teclado) TECLADO_CAMADA=$tl TECLADO_PNG=$p TECLADO_W=$W TECLADO_H=$((H + 62)) "$B/teclado" ;;
    calendario) if [ "$tl" = form ]; then export CAL_FORM=1; fi; HOME=$X CAL_DATA=2026-12-23 CAL_PNG=$p CAL_W=$W CAL_H=$H "$B/calendario" ;;
    relogio) case $tl in form) export REL_FORM=1;; toque) export REL_TOQUE=alarme;; *) export REL_ABA=$tl;; esac
             HOME=$X REL_PNG=$p REL_W=$W REL_H=$H "$B/relogio" ;;
    sobre) SOBRE_ABA=$tl SOBRE_PNG=$p SOBRE_W=$W SOBRE_H=$H "$B/sobre" ;;
    arquivos) ARQ_DIR=$X/arq ARQ_PNG=$p ARQ_W=$W ARQ_H=$H "$B/arquivos" ;;
    backup) BACKUP_TELA=$tl BACKUP_TMP=/tmp/bk BACKUP_PNG=$p BACKUP_W=$W BACKUP_H=$H "$B/backup" ;;
    loja) if [ "$tl" = det ]; then export LOJA_DET=doom; else export LOJA_ABA=$tl; fi
          LOJA_BASE=$R/loja-previa LOJA_PNG=$p LOJA_W=$W LOJA_H=$H "$B/loja" ;;
    *) U=$(echo "$a" | tr 'a-z-' 'A-Z_'); env "${U}_TELA=$tl" "${U}_PNG=$p" "${U}_W=$W" "${U}_H=$H" "${U}_DIR=$X/$a" "$B/$a" ;;
  esac ) >> "$O/previas.log" 2>&1
}
telas() {   # telas de cada app na prévia
  if [ -f "$AQ/apps/$1.sh" ]; then (. "$AQ/apps/$1.sh"; echo "${TELAS:-0}"); return; fi
  case $1 in
    notas|tarefas) echo "0 1" ;; contatos) echo "0 1 2" ;;
    monitor) echo "lista detalhe edita mais painel" ;; teclado) echo "0 1" ;;
    calendario) echo "mes form" ;; relogio) echo "0 1 2 3 form" ;; sobre) echo "0 1 2" ;;
    backup) echo "0 1 2" ;; loja) echo "0 1 det" ;;
    *) echo "0" ;;
  esac
}
fixtures() {
  X=/tmp/fx; rm -rf $X; mkdir -p $X/notas $X/tarefas $X/contatos $X/avisos $X/gravacoes $X/arq/Documentos $X/arq/Fotos /tmp/bk
  printf 'Lista de compras para o Natal da família\nArroz, feijão, farofa, peru, panetone e uva-passa (sem uva-passa no arroz).\n' > "$X/notas/Lista de compras para o Natal da família.txt"
  printf 'Ideias\nTablet: dock configurável.\n' > "$X/notas/Ideias.txt"
  mkdir -p "$X/tarefas"; printf '[ ] Comprar presentes de Natal para toda a família\n[x] Ligar para a operadora de telefonia\n[ ] Revisar o orçamento\n' > "$X/tarefas/Casa e família.txt"
  printf 'BEGIN:VCARD\nVERSION:3.0\nFN:Maria Aparecida dos Santos Oliveira\nTEL;TYPE=CELL:+55 11 98765-4321\nEMAIL:maria.aparecida.santos@exemplo.com.br\nNOTE:Prima da Joana; aniversário em março\nEND:VCARD\n' > "$X/contatos/maria.vcf"
  printf 'BEGIN:VCARD\nVERSION:3.0\nFN:João\nTEL:1234\nEND:VCARD\n' > "$X/contatos/joao.vcf"
  printf '%s\tAtualização do sistema disponível: build 20261224 com melhorias na tela inicial e no menu\n' "$(date +%s)" > "$X/avisos/1.aviso" 2>/dev/null
  echo "texto" > "$X/arq/um nome de arquivo bem comprido para testar a quebra.txt"; echo x > "$X/arq/Fotos/praia.jpg"
  mkdir -p "$X/.config"
  for f in "$AQ"/apps/*.sh; do [ -f "$f" ] && (. "$f"; if type fixture_app >/dev/null 2>&1; then fixture_app; fi); done
  rm -rf "$R/loja-previa"; mkdir -p "$R/loja-previa/cache/icones" "$R/loja-previa/instalados"
  cp "$NASP/loja/loja.lista" "$NASP/loja/loja-en.lista" "$R/loja-previa/cache/" 2>/dev/null; cp "$NASP/loja/icones/"*.png "$R/loja-previa/cache/icones/" 2>/dev/null
  for a in navegador pdf musica imagens calculadora; do awk -F'\t' -v id=$a '$1==id {print $2}' "$NASP/loja/loja.lista" > "$R/loja-previa/instalados/$a.versao"; done
}
previas_dentro() {
  fixtures; : > "$O/previas.log"; : > "$O/tempos.txt"
  for t in antes novo; do rm -rf "$O/$t"; done
  CB="padrao-paisagem:100:800:418 padrao-retrato:100:480:738 f80-paisagem:80:800:418 f140-paisagem:140:800:418 f80-retrato:80:480:738 f140-retrato:140:480:738"
  echo "$TAB" | while IFS='|' read -r app pkg fontes libs; do
    [ -n "$app" ] || continue; so "$app" || continue
    for t in antes novo; do
      [ -x "$R/bin-$t/$app" ] || continue
      for cb in $CB; do
        IFS=: read -r nome fonte W H <<< "$cb"
        case $nome in padrao*) ;; *) [ $t = antes ] && [ -z "${COM_ANTES:-}" ] && continue ;; esac
        d="$O/$t/$nome"; mkdir -p "$d"
        printf 'interface=completa\ntema=claro\nfonte=%s\nconf3=1\n' "$fonte" > /tmp/estacao.conf
        export EST_CONF=/tmp/estacao.conf EST_INTERFACE=completa
        [ "$W" -lt 600 ] && export EST_ROTACAO=direita || export EST_ROTACAO=normal
        for tl in $(telas "$app"); do
          lg="$d/$app-$tl.log"; rm -f "$lg"
          case $nome in padrao*) lgv= ;; *) lgv=$lg ;; esac   # fonte 100: sem log (caminho real de desenho, para o antes × novo)
          t0=$(date +%s%N); EST_TEXTO_LOG=$lgv previa "$R/bin-$t" "$app" "$tl" "$W" "$H" "$d/$app-$tl.png"; t1=$(date +%s%N)
          echo "$t $nome $app $tl $(( (t1 - t0) / 1000000 ))" >> "$O/tempos.txt"
        done
      done
    done
  done
}
case $etapa in
  compila) compila ;;
  arm) arm ;;
  previas) ns "bash '$0' previas-dentro"; sudo -n chown -R "$(id -u):$(id -g)" "$O" ;;
  previas-dentro) previas_dentro ;;
  analisa) python3 "$AQ/analisa.py" "$O" | tee "$O/relatorio.txt" ;;
  compara) python3 "$AQ/analisa.py" --compara "$O" | tee "$O/compara.txt" ;;
  tudo) compila; ns "bash '$0' previas-dentro"; sudo -n chown -R "$(id -u):$(id -g)" "$O"; python3 "$AQ/analisa.py" "$O" | tee "$O/relatorio.txt"; python3 "$AQ/analisa.py" --compara "$O" | tee "$O/compara.txt" ;;
esac
