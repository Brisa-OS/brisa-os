#!/bin/bash
# teste-tema-pc.sh — testes no PC (SERVIDOR-CASA, Xvfb isolado) da frente "Clássica 1.1 + tema por interface + planos de
# fundo + risco do PIN" (23/12/2026, docs/34 §10). Roda NO SERVIDOR, lendo o projeto do NAS montado:
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/teste-tema-pc.sh' [etapa]"
# Etapas: compila | previas | pin | fundos | interfaces | tudo (padrão). Saída em /srv/build/brisa-tema/out
# (prévias em out/previas/<tema>/, relatórios *.txt). Nada aqui mexe nos contêineres (Tela/YT/Heroes): só Xvfb num
# namespace com /tmp próprio (ns.sh da frente interfaces), nice 10.
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-tema; S=$R/src; B=$R/bin; O=$R/out; RI=/srv/build/brisa-interfaces
mkdir -p "$S" "$B" "$O"
etapa=${1:-tudo}
cc_() {   # cc_ saída fonte libs...
  local o=$1 f=$2; shift 2
  nice -n 10 gcc -std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-unused-function -I"$S/comum" -o "$B/$o" "$f" $(pkg-config --cflags --libs "$@") -lm 2>&1 \
    | grep -E "error|warning" | grep -v "Wunused-result" | head -5
  [ -x "$B/$o" ] || echo "FALHOU: $o"
}
# namespace com /tmp próprio + atalhos/ícones/tela inicial de teste (os da frente interfaces) e o IceWM do PC
ns() { sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
  mount --bind $RI/pc/share/icewm /usr/share/icewm; mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications; \
  cp $RI/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; export HOME=/tmp/home PATH=$B:$RI/pc/bin:\$PATH; $1"; }
compila() {
  for p in comum brisa-interfaces bloqueio-tela configuracoes lancador loja arquivos calendario relogio sobre calculadora; do
    rsync -a --delete "$PK/$p/" "$S/$p/"; done
  rm -f "$B"/*
  cc_ brisa-classica "$S/brisa-interfaces/src/brisa-classica.c" cairo cairo-xlib x11 imlib2
  cc_ menu-classico "$S/brisa-interfaces/src/menu-classico.c" cairo cairo-xlib x11
  cc_ bloqueio-tela "$S/bloqueio-tela/src/bloqueio-tela.c" cairo cairo-xlib x11
  cc_ bloqueio-teste "$S/bloqueio-tela/src/bloqueio-teste.c" cairo x11 xtst xi
  cc_ configuracoes "$S/configuracoes/src/configuracoes.c" cairo cairo-xlib x11 imlib2
  cc_ lancador "$S/lancador/src/lancador.c" cairo cairo-xlib x11 imlib2
  cc_ loja "$S/loja/src/loja.c" cairo cairo-xlib x11
  cc_ arquivos "$S/arquivos/src/arquivos.c" cairo cairo-xlib x11
  cc_ calendario "$S/calendario/src/calendario.c" cairo cairo-xlib x11
  cc_ relogio "$S/relogio/src/relogio.c" cairo cairo-xlib x11
  cc_ sobre "$S/sobre/src/sobre.c" cairo cairo-xlib x11
  cc_ calculadora "$S/calculadora/src/calculadora.c" cairo cairo-xlib x11
  for s in brisa-sessao brisa-interface brisa-retro-wm interface-teste; do cp "$S/brisa-interfaces/scripts/$s" "$B/"; chmod +x "$B/$s"; done
  # binário antigo do bloqueio (para provar que o teste do risco pega o defeito): do espelho do build anterior
  if [ -f /srv/build/proj/buildroot-ext/package/bloqueio-tela/src/bloqueio-tela.c ] && ! grep -q geo_pin /srv/build/proj/buildroot-ext/package/bloqueio-tela/src/bloqueio-tela.c; then
    mkdir -p "$R/antigo"; cp /srv/build/proj/buildroot-ext/package/bloqueio-tela/src/bloqueio-tela.c /srv/build/proj/buildroot-ext/package/bloqueio-tela/src/sha256.h "$R/antigo/"
  fi
  if [ -f "$R/antigo/bloqueio-tela.c" ]; then   # antigo + só a publicação do pin_geo (para o teste medir a mesma faixa)
    python3 - "$R/antigo/bloqueio-tela.c" "$R/antigo/bt-antigo.c" <<'PY'
import sys; s=open(sys.argv[1]).read()
s=s.replace('static void desenha(void) {','static double geo_pin[7];\nstatic void desenha(void) {',1)
s=s.replace('''    est_cor(cr, ctxt, 1); est_texto(cr, titulo(), cx, y, 19, 1, 1, W > H ? W * 0.44 : W - 40);''','''    est_cor(cr, ctxt, 1); double tadv = est_texto(cr, titulo(), cx, y, 19, 1, 1, W > H ? W * 0.44 : W - 40); cairo_move_to(cr, cx + tadv / 2, y);''',1)
s=s.replace('''by = y + 36;''','''by = y + 36;
    geo_pin[0] = cx - tadv / 2; geo_pin[1] = cx + tadv / 2; geo_pin[2] = y; geo_pin[3] = bx; geo_pin[4] = by; geo_pin[5] = r; geo_pin[6] = (passo != P_FEITO && !sem_pin_trava) ? nb : 0;''',1)
s=s.replace('''        fprintf(tu_est_f, "entrada=%d''','''        fprintf(tu_est_f, "pin_geo=%.0f %.0f %.0f %.0f %.0f %.0f %.0f\\n", geo_pin[0], geo_pin[1], geo_pin[2], geo_pin[3], geo_pin[4], geo_pin[5], geo_pin[6]);
        fprintf(tu_est_f, "entrada=%d''',1)
open(sys.argv[2],'w').write(s)
PY
    # o cairo_move_to acima recria o ponto corrente que o show_text deixava (o est_texto novo limpa o caminho)
    cc_ bloqueio-tela-antigo "$R/antigo/bt-antigo.c" cairo cairo-xlib x11
  fi
  ls "$B" | tr '\n' ' '; echo
}
# ---- prévias: 6 apps × 3 temas (Completa = atual, Clássica, Retrô), sem X (modo *_PNG) ----
previas() {
  local ok=0 n=0
  for t in completa classica retro; do
    d=$O/previas/$t; mkdir -p "$d"; export EST_INTERFACE=$t HOME=/tmp
    ( cd /tmp
      CONF_PNG=$d/configuracoes.png CONF_SEC=tela "$B/configuracoes"
      LOJA_PNG=$d/loja.png "$B/loja"
      ARQ_PNG=$d/arquivos.png "$B/arquivos"
      CAL_PNG=$d/calendario.png "$B/calendario"
      REL_PNG=$d/relogio.png "$B/relogio"
      SOBRE_PNG=$d/sobre.png "$B/sobre"
      MENU_CLASSICO_PNG=$d/menu-classico.png "$B/menu-classico" ) > "$O/previas-$t.log" 2>&1
    for a in configuracoes loja arquivos calendario relogio sobre menu-classico; do n=$((n + 1)); [ -s "$d/$a.png" ] && ok=$((ok + 1)); done
  done
  # Clássica 1.1 e Retrô: casca com fundo padrão, sem fundo, retrato
  F=$NASP/privado/fundos/imagens/01-recife-cosmico.jpg
  mkdir -p "$O/previas/classica11"
  ( cd /tmp; export EST_INTERFACE=classica
    CLASSICA_PNG=$O/previas/classica11/classica-fundo.png CLASSICA_FUNDO=$F "$B/brisa-classica"
    CLASSICA_PNG=$O/previas/classica11/classica-sem-fundo.png CLASSICA_FUNDO=/nao-existe "$B/brisa-classica"
    CLASSICA_PNG=$O/previas/classica11/classica-retrato.png CLASSICA_W=480 CLASSICA_H=800 CLASSICA_FUNDO=$F "$B/brisa-classica"
    CLASSICA_PNG=$O/previas/classica11/classica-cortina.png CLASSICA_PAINEL=1 CLASSICA_FUNDO=$F "$B/brisa-classica"
    EST_INTERFACE=retro CLASSICA_PNG=$O/previas/classica11/retro-fundo.png CLASSICA_FUNDO=$NASP/privado/fundos/imagens/07-montanhas.jpg "$B/brisa-classica" --retro
    EST_INTERFACE=completa CONF_PNG=$O/previas/classica11/seletor-fundos.png CONF_SELETOR=0 CONF_FUNDOS=$NASP/privado/fundos/imagens "$B/configuracoes"
    EST_INTERFACE=classica CONF_PNG=$O/previas/classica11/seletor-fundos-p2.png CONF_SELETOR=1 CONF_FUNDOS=$NASP/privado/fundos/imagens "$B/configuracoes"
    EST_INTERFACE=classica CONF_PNG=$O/previas/classica11/seletor-fundos-retrato.png CONF_W=480 CONF_H=734 CONF_SELETOR=0 CONF_FUNDOS=$NASP/privado/fundos/imagens "$B/configuracoes"
  ) > "$O/previas-casca.log" 2>&1
  for a in classica-fundo classica-sem-fundo classica-retrato classica-cortina retro-fundo seletor-fundos seletor-fundos-p2 seletor-fundos-retrato; do
    n=$((n + 1)); [ -s "$O/previas/classica11/$a.png" ] && ok=$((ok + 1)); done
  # a Completa tem de sair IGUAL à de antes (o tema novo não pode mexer nela): compara com o binário do espelho antigo
  echo "prévias: $ok/$n geradas" | tee "$O/previas.txt"
}
# ---- PIN: risco entre o texto e a 1ª bolinha (antes x depois) ----
pin() {
  local cmd='Xvfb :7 -screen 0 800x480x24 -nolisten tcp > /tmp/xvfb.log 2>&1 & sleep 1; export DISPLAY=:7
    matchbox-window-manager -use_titlebar yes -use_cursor no > /tmp/mb.log 2>&1 & sleep 1
    for b in bloqueio-tela-antigo bloqueio-tela; do [ -x '"$B"'/$b ] || continue
      TOQUE=xtest BLOQUEIO_BIN=$b RETRATO=0 timeout 300 bloqueio-teste > /tmp/bt.out 2>&1; echo "== $b rc=$?"
      grep -E "^B2r|^B7r|PASSOU|FALHOU" /tmp/bloqueio-teste.txt | grep -E "B2r|B7r|^Resumo|passos" ; tail -2 /tmp/bloqueio-teste.txt
      mkdir -p '"$O"'/pin-$b; cp /tmp/bloqueio-teste.txt /tmp/bloqueio-teste/*.png '"$O"'/pin-$b/ 2>/dev/null
    done'
  ns "$cmd" 2>&1 | tee "$O/pin.txt"
}
# ---- fundos: troca pelo seletor, cache, retrato ----
fundos() {
  rsync -a --delete "$NASP/privado/fundos/imagens/" "$R/fundos/"   # caminho sem espaços para o sh do namespace
  local cmd='mkdir -p /tmp/home; export HOME=/tmp/home
    F='"$R"'/fundos; n=0; ok=0
    passo() { n=$((n+1)); if [ "$2" = 1 ]; then ok=$((ok+1)); echo "$1 PASSOU $3"; else echo "$1 FALHOU $3"; fi; }
    k=$(ls $F/[0-9]*.jpg | grep -vc -- -retrato); passo F1 $([ $k -ge 10 ] && echo 1 || echo 0) "imagens de paisagem no pacote: $k (≥ 10)"
    t=$(du -cb $F/[0-9]*.jpg | tail -1 | cut -f1); passo F2 $([ $t -le 1100000 ] && echo 1 || echo 0) "tamanho do pacote: $((t/1024)) KB (≤ ~1 MB)"
    ruins=0; for f in $F/[0-9]*.jpg; do s=$(python3 -c "from PIL import Image; print(\"%dx%d\" % Image.open(\"$f\").size)"); case $f in *-retrato.jpg) [ $s = 480x800 ] || ruins=$((ruins+1));; *) [ $s = 800x480 ] || ruins=$((ruins+1));; esac; done
    passo F3 $([ $ruins = 0 ] && echo 1 || echo 0) "dimensões 800×480 e 480×800 (ruins: $ruins)"
    sem=0; for f in $F/[0-9]*.jpg; do case $f in *-retrato.jpg) ;; *) [ -f "${f%.jpg}-retrato.jpg" ] || sem=$((sem+1));; esac; done
    passo F4 $([ $sem = 0 ] && echo 1 || echo 0) "toda imagem tem a versão retrato (sem: $sem)"
    c=$(grep -c . $F/creditos.txt); h=$(grep -c NASA $F/creditos.txt); passo F5 $([ $c -ge 10 ] && [ $h -ge 1 ] && head -1 $F/creditos.txt | grep -q NASA && echo 1 || echo 0) "créditos: $c linhas, $h do Hubble, padrão = $(head -1 $F/creditos.txt | cut -f2)"
    # cache: 1ª vez recorta (lento), 2ª lê o cache; trocar a imagem refaz; retrato usa a versão própria
    cp $F/05-lago-nuvens.jpg /tmp/fundoA.jpg; cp $F/05-lago-nuvens-retrato.jpg /tmp/fundoA-retrato.jpg
    t0=$(date +%s%N); EST_INTERFACE=classica CLASSICA_PNG=/tmp/c1.png CLASSICA_FUNDO=/tmp/fundoA.jpg brisa-classica; t1=$(date +%s%N)
    EST_INTERFACE=classica CLASSICA_PNG=/tmp/c2.png CLASSICA_FUNDO=/tmp/fundoA.jpg brisa-classica; t2=$(date +%s%N)
    passo F6 $([ -f /tmp/.fundo-800x480 ] && cmp -s /tmp/c1.png /tmp/c2.png && echo 1 || echo 0) "cache /tmp/.fundo-800x480 criado; 2ª abertura igual à 1ª ($(( (t1-t0)/1000000 )) ms → $(( (t2-t1)/1000000 )) ms)"
    sleep 1; cp $F/06-por-do-sol.jpg /tmp/fundoA.jpg; EST_INTERFACE=classica CLASSICA_PNG=/tmp/c3.png CLASSICA_FUNDO=/tmp/fundoA.jpg brisa-classica
    passo F7 $(cmp -s /tmp/c1.png /tmp/c3.png && echo 0 || echo 1) "trocar a imagem (mtime/tamanho) refaz o cache"
    EST_INTERFACE=classica CLASSICA_PNG=/tmp/r1.png CLASSICA_W=480 CLASSICA_H=800 CLASSICA_FUNDO=/tmp/fundoA.jpg brisa-classica
    rm -f /tmp/fundoA-retrato.jpg; cp $F/06-por-do-sol-retrato.jpg /tmp/fundoA-retrato.jpg
    EST_INTERFACE=classica CLASSICA_PNG=/tmp/r2.png CLASSICA_W=480 CLASSICA_H=800 CLASSICA_FUNDO=/tmp/fundoA.jpg brisa-classica
    passo F8 $([ -f /tmp/.fundo-480x800 ] && ! cmp -s /tmp/r1.png /tmp/r2.png && echo 1 || echo 0) "retrato usa <nome>-retrato.jpg quando existe (cache 480×800 à parte)"
    # seletor: lista o pacote (sem -retrato e sem padrao), 8 por página, 2 páginas
    EST_INTERFACE=classica CONF_PNG=/tmp/s.png CONF_SELETOR=0 CONF_FUNDOS=$F CONF_ESTADO_FUNDO=/tmp/sel.txt configuracoes
    nf=$(sed -n s/^nfundos=//p /tmp/sel.txt); pg=$(sed -n s/^paginas=//p /tmp/sel.txt); rr=$(grep -c retrato /tmp/sel.txt)
    passo F9 $([ "$nf" -ge 12 ] && [ "$pg" = 2 ] && [ $rr = 0 ] && echo 1 || echo 0) "seletor: $nf imagens, $pg páginas, sem as versões retrato na lista"
    echo "fundos: $ok/$n"'
  ns "$cmd" 2>&1 | tee "$O/fundos.txt"
}
# ---- interface-teste (as 4 trocas + tela de entrada) com o IceWM do PC da frente interfaces ----
interfaces() {
  local cmd='for p in svkbd-mobile-intl teclado alternador calculadora; do [ -x '"$RI"'/bin/$p ] && ln -sf '"$RI"'/bin/$p '"$B"'/$p 2>/dev/null; done
    Xvfb :7 -screen 0 800x480x24 -nolisten tcp > /tmp/xvfb.log 2>&1 & sleep 1; export DISPLAY=:7
    echo interface=completa > /tmp/estacao.conf
    brisa-sessao > /tmp/sessao.log 2>&1 & sleep 4
    RETRATO=${RETRATO:-1} REPOUSO=5 timeout 900 interface-teste > /dev/null 2>&1; echo rc=$?
    cat /tmp/interface-teste.txt; mkdir -p '"$O"'/it; cp /tmp/interface-teste/*.png '"$O"'/it/ 2>/dev/null'
  ns "$cmd" 2>&1 | tee "$O/interfaces.txt"
}
case $etapa in
  compila) compila ;; previas) ns "bash '$0' previas-dentro" ;; previas-dentro) previas ;; pin) pin ;; fundos) fundos ;; interfaces) interfaces ;;
  tudo) compila; ns "bash '$0' previas-dentro"; pin; fundos; interfaces ;;
esac
