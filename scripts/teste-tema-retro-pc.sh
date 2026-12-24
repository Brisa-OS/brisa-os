#!/bin/bash
# teste-tema-retro-pc.sh — testes no PC (SERVIDOR-CASA) do tema Retrô (24/12/2026, docs/34 §13), derivado do
# teste-tema98-pc.sh (C98). "antes" = as fontes atuais com o estacao.h de antes do tema Retrô (orig/comum/estacao.h);
# "novo" = as fontes do NAS. Completa, Sob Medida e Clássica têm de sair IGUAIS pixel a pixel; a Retrô tem de MUDAR.
# Roda NO SERVIDOR, lendo o projeto do NAS montado:
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/teste-tema98-pc.sh' [etapa]"
# Etapas: compila | previas | compara | custo | tudo (padrão). Saída em /srv/build/brisa-tema-retro/out.
#  - "antes" = as MESMAS fontes dos apps com os arquivos de antes do C98 (estacao.h, configuracoes.c, loja.c,
#    menu-classico.c..., guardados em orig/ com o caminho relativo);
#    "novo" = as fontes do NAS. Assim a comparação mede só o efeito do tema.
#  - compara: Completa, Sob Medida e Retrô (claro e escuro, paisagem e retrato) têm de sair IGUAIS pixel a pixel.
#  - prévias da Clássica nova em out/previas/classica{,-escuro,-retrato}/.
# Nada aqui mexe nos contêineres (Tela/YT/Heroes): namespace com /tmp próprio, nice 10, sem X (modo *_PNG).
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-tema-retro; O=$R/out; RI=/srv/build/brisa-interfaces
mkdir -p "$O"
etapa=${1:-tudo}
APPS="configuracoes/configuracoes loja/loja arquivos/arquivos calendario/calendario relogio/relogio sobre/sobre
 brisa-interfaces/menu-classico brisa-interfaces/brisa-classica brisa-avisos/avisos lancador/lancador menu-iniciar/menu-iniciar
 brisa-notas/notas brisa-tarefas/tarefas brisa-contatos/contatos backup-nas/backup-nas"
cc_() {   # cc_ árvore saída fonte
  local t=$1 o=$2 f=$3
  nice -n 10 gcc -std=gnu99 -O2 -w -I"$R/$t/comum" -o "$R/bin-$t/$o" "$f" $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2 xtst xi) -lm -lpthread 2>&1 | grep -E "error" | head -3
  [ -x "$R/bin-$t/$o" ] || echo "FALHOU: $t/$o"
}
compila() {
  for t in antes novo; do
    mkdir -p "$R/$t" "$R/bin-$t"; rm -f "$R/bin-$t"/*
    for a in $APPS; do p=${a%%/*}; rsync -a --delete "$PK/$p/" "$R/$t/$p/"; done
    rsync -a --delete "$PK/comum/" "$R/$t/comum/"
  done
  # orig/ = os arquivos de antes do tema Retrô (só o estacao.h), nos mesmos caminhos relativos
  (cd "$R/orig" && find . -type f | while read -r f; do cp "$f" "$R/antes/$f"; done)
  for t in antes novo; do for a in $APPS; do p=${a%%/*}; b=${a##*/}; cc_ $t $b "$R/$t/$p/src/$b.c"; done; done
  echo "compilados: antes $(ls $R/bin-antes | wc -l), novo $(ls $R/bin-novo | wc -l)"
}
ns() { sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
  mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications; \
  cp $RI/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; export HOME=/tmp/home; $1"; }
# uma rodada de prévias: previa_rodada <bin-dir> <saída> <interface> <tema> <W> <H>
previa_rodada() {
  local B=$1 d=$2 itf=$3 tema=$4 W=$5 H=$6
  mkdir -p "$d"; echo "tema=$tema" > /tmp/estacao.conf; echo "interface=$itf" >> /tmp/estacao.conf
  export EST_INTERFACE=$itf
  local LB=$R/loja-previa
  ( cd /tmp
    for s in 0 1 2 3 7 8; do CONF_PNG=$d/configuracoes-$s.png CONF_SEC=$s CONF_W=$W CONF_H=$((H - 62)) "$B/configuracoes"; done
    LOJA_BASE=$LB LOJA_PNG=$d/loja.png LOJA_ABA=0 LOJA_W=$W LOJA_H=$((H - 62)) "$B/loja"
    LOJA_BASE=$LB LOJA_PNG=$d/loja-app.png LOJA_DET=doom LOJA_W=$W LOJA_H=$((H - 62)) "$B/loja"
    ARQ_PNG=$d/arquivos.png ARQ_DIR=$R/arq-previa ARQ_W=$W ARQ_H=$((H - 62)) "$B/arquivos"
    CAL_PNG=$d/calendario.png CAL_DATA=2026-12-23 "$B/calendario"
    REL_PNG=$d/relogio.png "$B/relogio"; REL_PNG=$d/relogio-alarmes.png REL_ABA=1 "$B/relogio"
    SOBRE_PNG=$d/sobre.png "$B/sobre"
    MENU_CLASSICO_PNG=$d/menu-classico.png MENU_CLASSICO_W=$W MENU_CLASSICO_H=$H "$B/menu-classico"
    # a casca (barra, dock, cortina) só existe na Clássica; na Retrô ela roda com --retro (ícones sobre o fundo)
    if [ $itf = classica ]; then
      CLASSICA_PNG=$d/classica.png CLASSICA_FUNDO=/nao-existe CLASSICA_W=$W CLASSICA_H=$H "$B/brisa-classica"
      CLASSICA_PNG=$d/classica-fundo.png CLASSICA_FUNDO=$R/fundo.jpg CLASSICA_W=$W CLASSICA_H=$H "$B/brisa-classica"
      CLASSICA_PNG=$d/classica-cortina.png CLASSICA_PAINEL=1 CLASSICA_FUNDO=/nao-existe CLASSICA_W=$W CLASSICA_H=$H "$B/brisa-classica"
    elif [ $itf = retro ]; then
      CLASSICA_PNG=$d/retro-casca.png CLASSICA_FUNDO=$R/fundo.jpg CLASSICA_W=$W CLASSICA_H=$H "$B/brisa-classica" --retro
    fi
    AVISOS_PNG=$d/avisos.png AVISOS_W=$W AVISOS_H=$((H - 62)) "$B/avisos"
    NOTAS_PNG=$d/notas.png "$B/notas"; TAREFAS_PNG=$d/tarefas.png "$B/tarefas"; CONTATOS_PNG=$d/contatos.png "$B/contatos"
    BACKUP_PNG=$d/backup.png "$B/backup-nas"
    LANCADOR_PNG=$d/lancador.png "$B/lancador"; MENU_PNG=$d/menu-iniciar.png "$B/menu-iniciar"
  ) > "$d.log" 2>&1
}
previas_dentro() {
  # loja de prévia (catálogo do projeto) e uma pasta de arquivos
  rm -rf "$R/loja-previa"; mkdir -p "$R/loja-previa/cache/icones" "$R/loja-previa/instalados" "$R/arq-previa/Documentos" "$R/arq-previa/Fotos"
  cp "$NASP/loja/loja.lista" "$NASP/loja/loja-en.lista" "$R/loja-previa/cache/" 2>/dev/null; cp "$NASP/loja/icones/"*.png "$R/loja-previa/cache/icones/" 2>/dev/null
  for a in navegador pdf musica imagens calculadora; do awk -F'\t' -v id=$a '$1==id {print $2}' "$NASP/loja/loja.lista" > "$R/loja-previa/instalados/$a.versao"; done
  echo "texto" > "$R/arq-previa/leia-me.txt"; echo x > "$R/arq-previa/Fotos/praia.jpg"
  cp "$NASP/privado/fundos/imagens/01-recife-cosmico.jpg" "$R/fundo.jpg"; cp "$NASP/privado/fundos/imagens/01-recife-cosmico-retrato.jpg" "$R/fundo-retrato.jpg" 2>/dev/null
  rm -rf "$O/antes" "$O/novo"
  for t in antes novo; do for itf in completa sobmedida retro classica; do for tema in claro escuro; do
    previa_rodada "$R/bin-$t" "$O/$t/$itf-$tema-paisagem" $itf $tema 800 480
    previa_rodada "$R/bin-$t" "$O/$t/$itf-$tema-retrato" $itf $tema 480 800
  done; done; done
  rm -rf "$O/previas"; mkdir -p "$O/previas"
  cp -r "$O/novo/retro-claro-paisagem" "$O/previas/retro"; cp -r "$O/novo/retro-claro-retrato" "$O/previas/retro-retrato"
  cp -r "$O/novo/retro-escuro-paisagem" "$O/previas/retro-escuro"; cp -r "$O/antes/retro-claro-paisagem" "$O/previas/retro-antes"
}
compara() {
  python3 - "$O" <<'PY' | tee "$O/compara.txt"
import sys, os
from PIL import Image, ImageChops
O = sys.argv[1]; tot = ok = 0; ruins = []
for d in sorted(os.listdir(f"{O}/antes")):
    if not os.path.isdir(f"{O}/antes/{d}") or d.startswith("retro"): continue
    for f in sorted(os.listdir(f"{O}/antes/{d}")):
        a, b = f"{O}/antes/{d}/{f}", f"{O}/novo/{d}/{f}"
        tot += 1
        if not os.path.exists(b): ruins.append(f"{d}/{f}: falta no novo"); continue
        A, B = Image.open(a).convert("RGBA"), Image.open(b).convert("RGBA")
        if A.size != B.size: ruins.append(f"{d}/{f}: tamanho {A.size} × {B.size}"); continue
        bb = ImageChops.difference(A, B).getbbox()
        if bb is None: ok += 1; continue
        n = sum(1 for p in ImageChops.difference(A, B).convert("L").getdata() if p)
        ruins.append(f"{d}/{f}: {n} pixels diferentes em {bb}")
print(f"comparação antes × novo (Completa, Sob Medida, Clássica; claro/escuro; paisagem/retrato): {ok}/{tot} idênticas")
for r in ruins: print("  DIFERENTE:", r)
# a Retrô tem de MUDAR (prova de que o tema novo entrou)
m = n = 0
for d in sorted(os.listdir(f"{O}/antes")):
    if not d.startswith("retro") or not os.path.isdir(f"{O}/antes/{d}"): continue
    for f in sorted(os.listdir(f"{O}/antes/{d}")):
        b = f"{O}/novo/{d}/{f}"
        if not os.path.exists(b): continue
        n += 1; A, B = Image.open(f"{O}/antes/{d}/{f}").convert("RGB"), Image.open(b).convert("RGB")
        if A.size != B.size or ImageChops.difference(A, B).getbbox(): m += 1
print(f"Retrô: {m}/{n} prévias mudaram (esperado: todas as que usam o tema; retro-casca só desenha ícones)")
PY
}
custo() {
  cat > "$R/custo.c" <<'C'
#include "estacao.h"
#include <time.h>
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(void) {
    const char *itf[] = {"completa", "classica", "retro", "sobmedida"};
    for (int k = 0; k < 4; k++) { setenv("EST_INTERFACE", itf[k], 1);
        double t0 = agora(); for (int i = 0; i < 20000; i++) tema_carrega(); double t1 = agora();
        printf("tema_carrega %-9s %.2f µs\n", itf[k], (t1 - t0) / 20000 * 1e6); }
    /* troca ao vivo: redesenho de um painel típico (cartão + 6 linhas + 6 botões + lateral) em cada estilo */
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 800, 418); cairo_t *c = cairo_create(s);
    for (int k = 0; k < 3; k++) { setenv("EST_INTERFACE", itf[k], 1); tema_carrega();
        double t0 = agora();
        for (int r = 0; r < 200; r++) {
            est_fundo(c, 800, 418); est_lateral(c, 0, 0, EST_M.lateral, 418, 1);
            for (int i = 0; i < 10; i++) est_item_lateral(c, 8, 8 + i * 40, EST_M.lateral - 16, 34, i == 2, "sol", "#e0a32e", "Seção", -1, 0);
            est_cartao(c, 220, 60, 560, 6 * EST_M.linha, 0);
            for (int i = 0; i < 6; i++) { est_pilula(c, 620, 66 + i * EST_M.linha, 140, EST_M.botao_h, "Botão", T.destaque, i & 1, 13.5);
                est_cor(c, T.texto, 1); est_texto(c, "Rótulo da linha", 240, 86 + i * EST_M.linha, EST_M.rotulo, 1, 0, 0); }
        }
        double t1 = agora(); printf("redesenho %-9s %.2f ms por quadro\n", itf[k], (t1 - t0) / 200 * 1e3); }
    cairo_destroy(c); cairo_surface_destroy(s); return 0;
}
C
  gcc -O2 -w -I"$R/novo/comum" -o "$R/custo" "$R/custo.c" $(pkg-config --cflags --libs cairo) -lm && (cd /tmp && HOME=/tmp "$R/custo") | tee "$O/custo.txt"
}
case $etapa in
  compila) compila ;; previas) ns "bash '$0' previas-dentro" ;; previas-dentro) previas_dentro ;; compara) compara ;; custo) custo ;;
  tudo) compila; ns "bash '$0' previas-dentro"; compara; custo ;;
esac
