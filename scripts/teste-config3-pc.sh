#!/bin/bash
# teste-config3-pc.sh — testes no PC (SERVIDOR-CASA) das fases F1/F2/F2b do docs/36 (24/12/2026): estacao.h 3.0
# (EST_FACE, estilo=, métricas, texto responsivo, @itf) e Configurações 3.0. Derivado do teste-tema-retro-pc.sh.
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/teste-config3-pc.sh' [etapa]"
# "antes" = cópia das fontes de 24/12 antes da F1 (/srv/build/brisa-cf3/antes-pkg, tirada antes de mexer);
# "novo"  = as fontes do NAS.
# Etapas:
#   compila       compila os apps nas duas árvores (gcc do servidor; sem X: modo *_PNG)
#   previas       prévias antes × novo (Completa, Sob Medida, Retrô, Clássica; claro/escuro; paisagem/retrato)
#   compara       Completa, Sob Medida e Retrô IGUAIS pixel a pixel (sem as Configurações, que mudam de propósito
#                 na F2: CF_COM_CONF=1 inclui); a Clássica tem de MUDAR (volta ao visual Brisa)
#   custo         tema_carrega (com e sem @itf) e um quadro típico
#   unidade       teste de unidade do estacao.h (conf_le_itf, estilo, métricas, est_rotulo, est_faixa_baixo)
#   tudo          compila + previas + compara + custo + unidade
# Nada aqui mexe nos contêineres (Tela/YT/Heroes): namespace com /tmp próprio, nice 10, sem X.
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-cf3; O=$R/out; RI=/srv/build/brisa-interfaces; AP=$R/antes-pkg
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
  mkdir -p "$R/antes" "$R/novo" "$R/bin-antes" "$R/bin-novo"; rm -f "$R"/bin-antes/* "$R"/bin-novo/*
  for a in $APPS comum/x; do p=${a%%/*}; rsync -a --delete "$AP/$p/" "$R/antes/$p/"; rsync -a --delete "$PK/$p/" "$R/novo/$p/"; done
  for t in antes novo; do for a in $APPS; do p=${a%%/*}; b=${a##*/}; cc_ $t $b "$R/$t/$p/src/$b.c"; done; done
  # testes novos (só no "novo")
  for x in config-teste:configuracoes/src/config-teste.c energia-teste:configuracoes/src/energia-teste.c; do
    [ -f "$R/novo/${x#*:}" ] && cc_ novo ${x%%:*} "$R/novo/${x#*:}"
  done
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
  # /proc e cpufreq congelados (RAM livre, ligado há, CPU%): sem isso a barra, o Sobre e Configurações → Sistema mudam
  # entre uma rodada e outra (ruído do servidor, não do código)
  mkdir -p /tmp/proc-fixo; cp /proc/meminfo /proc/uptime /proc/stat /proc/loadavg /tmp/proc-fixo/
  for f in meminfo uptime stat loadavg; do mount --bind /tmp/proc-fixo/$f /proc/$f; done
  F=/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq; [ -f $F ] && { cat $F > /tmp/proc-fixo/freq; mount --bind /tmp/proc-fixo/freq $F; }
  rm -rf "$R/loja-previa"; mkdir -p "$R/loja-previa/cache/icones" "$R/loja-previa/instalados" "$R/arq-previa/Documentos" "$R/arq-previa/Fotos"
  cp "$NASP/loja/loja.lista" "$NASP/loja/loja-en.lista" "$R/loja-previa/cache/" 2>/dev/null; cp "$NASP/loja/icones/"*.png "$R/loja-previa/cache/icones/" 2>/dev/null
  for a in navegador pdf musica imagens calculadora; do awk -F'\t' -v id=$a '$1==id {print $2}' "$NASP/loja/loja.lista" > "$R/loja-previa/instalados/$a.versao"; done
  echo "texto" > "$R/arq-previa/leia-me.txt"; echo x > "$R/arq-previa/Fotos/praia.jpg"
  cp "$NASP/privado/fundos/imagens/01-recife-cosmico.jpg" "$R/fundo.jpg" 2>/dev/null
  rm -rf "$O/antes" "$O/novo"
  for t in antes novo; do for itf in completa sobmedida retro classica; do for tema in claro escuro; do
    previa_rodada "$R/bin-$t" "$O/$t/$itf-$tema-paisagem" $itf $tema 800 480
    previa_rodada "$R/bin-$t" "$O/$t/$itf-$tema-retrato" $itf $tema 480 800
  done; done; done
  # Clássica com o estilo anos90 escolhido (o C98 continua funcionando): tem de sair IGUAL à Clássica de antes
  for tema in claro escuro; do
    ( export EST_ESTILO_CONF=anos90; previa_rodada "$R/bin-novo" "$O/novo/anos90-$tema-paisagem" classica $tema 800 480 )
  done
}
compara() {
  CF_COM_CONF=${CF_COM_CONF:-0} python3 - "$O" <<'PY' | tee "$O/compara.txt"
import sys, os
from PIL import Image, ImageChops
O = sys.argv[1]; com_conf = os.environ.get("CF_COM_CONF") == "1"
def dif(a, b):
    if not os.path.exists(b): return "falta"
    A, B = Image.open(a).convert("RGB"), Image.open(b).convert("RGB")
    if A.size != B.size: return f"tamanho {A.size}×{B.size}"
    bb = ImageChops.difference(A, B).getbbox()
    if bb is None: return None
    n = sum(1 for p in ImageChops.difference(A, B).convert("L").getdata() if p)
    return f"{n} px em {bb}"
tot = ok = 0; ruins = []
for d in sorted(os.listdir(f"{O}/antes")):
    if not os.path.isdir(f"{O}/antes/{d}") or d.startswith("classica"): continue
    for f in sorted(os.listdir(f"{O}/antes/{d}")):
        if f.startswith("configuracoes") and not com_conf: continue
        tot += 1; r = dif(f"{O}/antes/{d}/{f}", f"{O}/novo/{d}/{f}")
        if r is None: ok += 1
        else: ruins.append(f"{d}/{f}: {r}")
print(f"F1 pixel a pixel (Completa, Sob Medida, Retrô; claro/escuro; paisagem/retrato{'; com Configurações' if com_conf else ''}): {ok}/{tot} idênticas")
for r in ruins: print("  DIFERENTE:", r)
m = n = 0
for d in sorted(os.listdir(f"{O}/antes")):
    if not d.startswith("classica") or not os.path.isdir(f"{O}/antes/{d}"): continue
    for f in sorted(os.listdir(f"{O}/antes/{d}")):
        n += 1; m += dif(f"{O}/antes/{d}/{f}", f"{O}/novo/{d}/{f}") is not None
print(f"Clássica (estilo auto = Brisa): {m}/{n} prévias mudaram")
t = k = 0; ruins = []
for tema in ("claro", "escuro"):
    d = f"anos90-{tema}-paisagem"
    if not os.path.isdir(f"{O}/novo/{d}"): continue
    for f in sorted(os.listdir(f"{O}/novo/{d}")):
        if f.startswith("configuracoes") and not com_conf: continue
        a = f"{O}/antes/classica-{tema}-paisagem/{f}"
        if not os.path.exists(a): continue
        t += 1; r = dif(a, f"{O}/novo/{d}/{f}")
        if r is None: k += 1
        else: ruins.append(f"{d}/{f}: {r}")
print(f"estilo anos90 na Clássica = a Clássica C98 de antes: {k}/{t} idênticas")
for r in ruins: print("  DIFERENTE:", r)
PY
}
custo() {
  cat > "$R/custo.c" <<'C'
#include "estacao.h"
#include <time.h>
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int argc, char **argv) {
    const char *itf[] = {"completa", "classica", "retro", "sobmedida"};
    for (int k = 0; k < 4; k++) { setenv("EST_INTERFACE", itf[k], 1);
        double t0 = agora(); for (int i = 0; i < 20000; i++) tema_carrega(); double t1 = agora();
        printf("%s tema_carrega %-9s %.2f µs\n", argc > 1 ? argv[1] : "", itf[k], (t1 - t0) / 20000 * 1e6); }
    double t0 = agora(); for (int i = 0; i < 20000; i++) conf_le_itf("dock", "x"); double t1 = agora();
    printf("%s conf_le_itf (cache) %.2f µs\n", argc > 1 ? argv[1] : "", (t1 - t0) / 20000 * 1e6);
    return 0;
}
C
  for t in antes novo; do
    if [ $t = antes ]; then sed 's/^.*conf_le_itf.*$//' "$R/custo.c" > "$R/custo-antes.c"; f=$R/custo-antes.c; else f=$R/custo.c; fi
    gcc -O2 -w -I"$R/$t/comum" -o "$R/custo-$t" "$f" $(pkg-config --cflags --libs cairo) -lm || continue
  done
  ( cd /tmp && printf 'tema=escuro\ninterface=completa\nfonte=100\nidioma=pt\nfavoritos=a,b,c\nstandby=30\n' > /tmp/estacao.conf
    HOME=/tmp "$R/custo-antes" antes; HOME=/tmp "$R/custo-novo" novo
    printf 'tema@classica=claro\nfonte@sobmedida=120\nestilo@classica=anos90\n' >> /tmp/estacao.conf
    HOME=/tmp "$R/custo-novo" "novo+@itf" ) | tee "$O/custo.txt"
}
unidade() {
  gcc -std=gnu99 -O2 -Wall -Wno-unused-function -Wno-format-truncation -I"$R/novo/comum" -o "$R/estacao-unidade" "$NASP/scripts/testes/config3/estacao-unidade.c" \
    $(pkg-config --cflags --libs cairo) -lm 2>&1 | head -20
  ( cd /tmp && HOME=/tmp ESTACAO_IDIOMAS=$R/idiomas-teste "$R/estacao-unidade" ) | tee "$O/unidade.txt"
}
# vivo: config-teste e energia-teste num Xvfb + matchbox (paisagem e retrato), toque pelo XTest; relatórios em
# logs/teste-config3-pc/<orientação>/ (no NAS)
vivo() {
  local B=$R/vivo; mkdir -p "$B/idiomas/pt" "$B/idiomas/en"
  cp "$PK/comum/curtos/pt.txt" "$B/idiomas/pt/curtos.txt"; cp "$PK/comum/curtos/en.txt" "$B/idiomas/en/curtos.txt"
  cp "$PK/configuracoes/idiomas/en.txt" "$B/idiomas/en/configuracoes.txt"; cp "$PK/comum/idiomas/en.txt" "$B/idiomas/en/comum.txt"
  mkdir -p $B/src; for p in comum configuracoes carga; do rsync -a --delete "$PK/$p/" "$B/src/$p/"; done   # o caminho do NAS tem espaços
  local F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-misleading-indentation -I$B/src/comum"
  gcc $F -o $B/configuracoes $B/src/configuracoes/src/configuracoes.c $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2) -lm || return 1
  for t in config-teste energia-teste; do gcc $F -o $B/$t $B/src/configuracoes/src/$t.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm || return 1; done
  gcc -std=gnu99 -O2 -o $B/texto-teste $B/src/configuracoes/src/texto-teste.c $(pkg-config --cflags --libs cairo) || return 1
  ns "bash '$0' vivo-dentro"
}
vivo_dentro() {
  local B=$R/vivo L="$NASP/logs/teste-config3-pc"; mkdir -p "$L"
  ( cd /tmp; ESTACAO_IDIOMAS=$B/idiomas $B/texto-teste $B/configuracoes >/dev/null 2>&1; cp /tmp/texto-teste.txt "$L/texto-teste.txt"
    mkdir -p "$L/texto"; cp /tmp/texto-teste/*-marcado.png "$L/texto/" 2>/dev/null )
  for o in paisagem:800x480:301 retrato:480x800:302; do
    local nome=${o%%:*} g=$(echo $o | cut -d: -f2) n=${o##*:}
    Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!; sleep 1
    DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!; sleep 1
    rm -f /tmp/estacao.conf; [ $nome = retrato ] && echo "tela_rotacao=direita" > /tmp/estacao.conf
    for t in ${CF_TESTES:-config energia}; do
      DISPLAY=:$n TOQUE=xtest ESTACAO_IDIOMAS=$B/idiomas CONF_BIN=$B/configuracoes GB_BIN=$B/src/carga/src/guarda-bateria GB_IDIOMA_SH=$B/src/comum/idioma.sh \
        timeout 900 $B/$t-teste > /tmp/$t-run.out 2>&1
      mkdir -p "$L/$nome"; cp /tmp/$t-teste.txt "$L/$nome/$t-teste.txt" 2>/dev/null; cp /tmp/$t-run.out "$L/$nome/" 2>/dev/null
      mkdir -p "$L/$nome/$t"; cp /tmp/$t-teste/*.png "$L/$nome/$t/" 2>/dev/null
    done
    kill $wm $xv 2>/dev/null; wait $wm $xv 2>/dev/null
  done
  grep -h -E "FALHOU|RESUMO" "$L"/*/*-teste.txt "$L/texto-teste.txt"
}
case $etapa in
  vivo) vivo ;; vivo-dentro) vivo_dentro ;;
  compila) compila ;; previas) ns "FAKETIME_DONT_FAKE_MONOTONIC=1 faketime '2026-12-24 10:00:00' bash '$0' previas-dentro" ;; previas-dentro) previas_dentro ;; compara) compara ;;
  custo) ns "bash '$0' custo-dentro" ;; custo-dentro) custo ;;
  unidade) mkdir -p "$R/idiomas-teste/pt" "$R/idiomas-teste/en"; cp "$PK/comum/curtos/pt.txt" "$R/idiomas-teste/pt/curtos.txt"; cp "$PK/comum/curtos/en.txt" "$R/idiomas-teste/en/curtos.txt"
           ns "bash '$0' unidade-dentro" ;;
  unidade-dentro) unidade ;;
  tudo) compila; ns "FAKETIME_DONT_FAKE_MONOTONIC=1 faketime '2026-12-24 10:00:00' bash '$0' previas-dentro"; compara; ns "bash '$0' custo-dentro"
        mkdir -p "$R/idiomas-teste/pt" "$R/idiomas-teste/en"; cp "$PK/comum/curtos/pt.txt" "$R/idiomas-teste/pt/curtos.txt"; cp "$PK/comum/curtos/en.txt" "$R/idiomas-teste/en/curtos.txt"
        ns "bash '$0' unidade-dentro" ;;
esac
