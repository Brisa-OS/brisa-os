#!/bin/bash
# f5-pc.sh — testes no servidor (SERVIDOR-CASA) da F5 do docs/36 (24/12/2026): o estilo "Anos 90" como dado (pacote
# "Temas") e a busca nas Configurações. Derivado do teste-config3-pc.sh (mesmas prévias, namespace com /tmp próprio).
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/f5/f5-pc.sh' [etapa]"
# "antes" = cópia das fontes de 24/12 tirada ANTES da F5 (/srv/build/brisa-f5/antes-pkg); "novo" = as fontes do NAS.
# Etapas:
#   compila   apps nas duas árvores (gcc do servidor; modo *_PNG, sem X) + tema-dump
#   dump      tema-dump antes × novo (T, relevo, métricas, raio, degradê; 3 fontes × 2 temas × 4 interfaces): IGUAIS
#   previas   antes × novo: padrão (auto) nas 4 interfaces; anos90 COM o pacote (EST_TEMAS_DIR) na Clássica e na Completa;
#             anos90 SEM o pacote (tem de sair igual ao Brisa de antes)
#   compara   relatório (Configurações à parte: o 🔍 do cabeçalho muda essas de propósito)
#   unidade   estacao-unidade com e sem o pacote
#   tudo      compila + dump + previas + compara + unidade
set -u
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-f5; O=$R/out; RI=/srv/build/brisa-interfaces; AP=$R/antes-pkg; TD=$R/temas
mkdir -p "$O"
etapa=${1:-tudo}
APPS="configuracoes/configuracoes loja/loja arquivos/arquivos calendario/calendario relogio/relogio sobre/sobre
 brisa-interfaces/menu-classico brisa-interfaces/brisa-classica brisa-avisos/avisos lancador/lancador menu-iniciar/menu-iniciar
 brisa-notas/notas brisa-tarefas/tarefas brisa-contatos/contatos backup-nas/backup-nas"
cc_() {   # cc_ árvore saída fonte [extra]
  local t=$1 o=$2 f=$3
  nice -n 10 gcc -std=gnu99 -O2 -w ${4:-} -I"$R/$t/comum" -o "$R/bin-$t/$o" "$f" $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2 xtst xi) -lm -lpthread 2>&1 | grep -E "error" | head -3
  [ -x "$R/bin-$t/$o" ] || echo "FALHOU: $t/$o"
}
compila() {
  mkdir -p "$R/antes" "$R/novo" "$R/bin-antes" "$R/bin-novo"; rm -f "$R"/bin-antes/* "$R"/bin-novo/*
  for a in $APPS comum/x brisa-temas/x; do p=${a%%/*}; [ -d "$AP/$p" ] && rsync -a --delete "$AP/$p/" "$R/antes/$p/"; rsync -a --delete "$PK/$p/" "$R/novo/$p/"; done
  rm -rf "$TD"; mkdir -p "$TD"; cp "$PK/brisa-temas/temas/"*.tema "$TD/"
  for t in antes novo; do for a in $APPS; do p=${a%%/*}; b=${a##*/}; cc_ $t $b "$R/$t/$p/src/$b.c"; done; done
  cc_ antes tema-dump "$NASP/scripts/testes/f5/tema-dump.c"; cc_ novo tema-dump "$NASP/scripts/testes/f5/tema-dump.c" -DNOVO
  echo "compilados: antes $(ls $R/bin-antes | wc -l), novo $(ls $R/bin-novo | wc -l)"
}
dump() {
  ( cd /tmp; EST_CONF=/tmp/f5-dump.conf "$R/bin-antes/tema-dump" > "$O/dump-antes.txt"
    EST_CONF=/tmp/f5-dump.conf EST_TEMAS_DIR=$TD "$R/bin-novo/tema-dump" > "$O/dump-novo.txt"
    EST_CONF=/tmp/f5-dump.conf EST_TEMAS_DIR=/nao-existe "$R/bin-novo/tema-dump" > "$O/dump-sem.txt"; rm -f /tmp/f5-dump.conf )
  if cmp -s "$O/dump-antes.txt" "$O/dump-novo.txt"; then echo "DUMP PASSOU: anos90.tema = C98 do código ($(grep -c estilo= "$O/dump-novo.txt") combinações)"
  else echo "DUMP FALHOU:"; diff "$O/dump-antes.txt" "$O/dump-novo.txt" | head -20; fi
  n=$(grep -c 'estilo=1' "$O/dump-sem.txt"); echo "sem o pacote: $n combinações com relevo C98 (esperado 0); estilos: $(grep -o 'nome=[a-z0-9]*' "$O/dump-sem.txt" | sort | uniq -c | tr '\n' ' ')"
}
ns() { sudo -n unshare -m -p -f --mount-proc sh -c "mount --make-rprivate / ; mount -t tmpfs none /tmp; mkdir -p /tmp/home; \
  mount --bind $RI/icones /usr/share/estacao/icones; mount --bind $RI/apps /usr/share/applications; \
  cp $RI/tela-inicial /usr/share/estacao/tela-inicial 2>/dev/null; export HOME=/tmp/home; $1"; }
previa_rodada() {   # <bin-dir> <saída> <interface> <tema> <W> <H>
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
      CLASSICA_PNG=$d/classica-cortina.png CLASSICA_PAINEL=1 CLASSICA_FUNDO=/nao-existe CLASSICA_W=$W CLASSICA_H=$H "$B/brisa-classica"
    elif [ $itf = retro ]; then
      CLASSICA_PNG=$d/retro-casca.png CLASSICA_FUNDO=/nao-existe CLASSICA_W=$W CLASSICA_H=$H "$B/brisa-classica" --retro
    fi
    AVISOS_PNG=$d/avisos.png AVISOS_W=$W AVISOS_H=$((H - 62)) "$B/avisos"
    NOTAS_PNG=$d/notas.png "$B/notas"; TAREFAS_PNG=$d/tarefas.png "$B/tarefas"; CONTATOS_PNG=$d/contatos.png "$B/contatos"
    BACKUP_PNG=$d/backup.png "$B/backup-nas"
    LANCADOR_PNG=$d/lancador.png "$B/lancador"; MENU_PNG=$d/menu-iniciar.png "$B/menu-iniciar"
  ) > "$d.log" 2>&1
}
previas_dentro() {
  mkdir -p /tmp/proc-fixo; cp /proc/meminfo /proc/uptime /proc/stat /proc/loadavg /tmp/proc-fixo/
  for f in meminfo uptime stat loadavg; do mount --bind /tmp/proc-fixo/$f /proc/$f; done
  F=/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq; [ -f $F ] && { cat $F > /tmp/proc-fixo/freq; mount --bind /tmp/proc-fixo/freq $F; }
  rm -rf "$R/loja-previa"; mkdir -p "$R/loja-previa/cache/icones" "$R/loja-previa/instalados" "$R/arq-previa/Documentos" "$R/arq-previa/Fotos"
  cp "$NASP/loja/loja.lista" "$NASP/loja/loja-en.lista" "$R/loja-previa/cache/" 2>/dev/null; cp "$NASP/loja/icones/"*.png "$R/loja-previa/cache/icones/" 2>/dev/null
  for a in navegador pdf musica imagens calculadora; do awk -F'\t' -v id=$a '$1==id {print $2}' "$NASP/loja/loja.lista" > "$R/loja-previa/instalados/$a.versao"; done
  echo "texto" > "$R/arq-previa/leia-me.txt"; echo x > "$R/arq-previa/Fotos/praia.jpg"
  rm -rf "$O/antes" "$O/novo"
  for t in antes novo; do
    for itf in completa sobmedida retro classica; do for tema in claro escuro; do for o in paisagem:800:480 retrato:480:800; do
      IFS=: read on w h <<< "$o"
      ( [ $t = novo ] && export EST_TEMAS_DIR=/nao-existe; previa_rodada "$R/bin-$t" "$O/$t/padrao-$itf-$tema-$on" $itf $tema $w $h )
    done; done; done
    for itf in classica completa; do for tema in claro escuro; do for o in paisagem:800:480 retrato:480:800; do
      IFS=: read on w h <<< "$o"
      ( export EST_ESTILO_CONF=anos90; [ $t = novo ] && export EST_TEMAS_DIR=$TD; previa_rodada "$R/bin-$t" "$O/$t/anos90-$itf-$tema-$on" $itf $tema $w $h )
    done; done; done
  done
  # sem o pacote: estilo=anos90 no conf → tem de sair igual ao Brisa (auto) de antes
  for itf in classica completa; do for tema in claro escuro; do
    ( export EST_ESTILO_CONF=anos90 EST_TEMAS_DIR=/nao-existe; previa_rodada "$R/bin-novo" "$O/novo/semtema-$itf-$tema-paisagem" $itf $tema 800 480 )
  done; done
  # busca e Aparência (só "novo", para olhar)
  mkdir -p "$O/novo/f5"; echo "interface=completa" > /tmp/estacao.conf
  ( cd /tmp; export EST_INTERFACE=completa
    for q in "" brilho senha letra "brilio" volume xyzqw; do CONF_PNG=$O/novo/f5/busca-${q:-vazia}.png CONF_BUSCA="$q" CONF_W=800 CONF_H=418 "$R/bin-novo/configuracoes"; done
    CONF_PNG=$O/novo/f5/busca-brilho-retrato.png CONF_BUSCA=brilho CONF_W=480 CONF_H=738 "$R/bin-novo/configuracoes"
    EST_TEMAS_DIR=/nao-existe CONF_PNG=$O/novo/f5/aparencia-sem-temas.png CONF_SEC=aparencia#estilo CONF_W=800 CONF_H=418 "$R/bin-novo/configuracoes"
    EST_TEMAS_DIR=$TD CONF_PNG=$O/novo/f5/aparencia-com-temas.png CONF_SEC=aparencia#estilo CONF_W=800 CONF_H=418 "$R/bin-novo/configuracoes"
    printf 'interface=completa\nidioma=en\n' > /tmp/estacao.conf
    CONF_PNG=$O/novo/f5/busca-en-brightness.png CONF_BUSCA=brightness CONF_W=800 CONF_H=418 "$R/bin-novo/configuracoes" ) > "$O/novo/f5.log" 2>&1
}
compara() {
  python3 - "$O" <<'PY' | tee "$O/compara.txt"
import sys, os
from PIL import Image, ImageChops
O = sys.argv[1]
def dif(a, b):
    if not os.path.exists(a): return "falta antes"
    if not os.path.exists(b): return "falta novo"
    A, B = Image.open(a).convert("RGB"), Image.open(b).convert("RGB")
    if A.size != B.size: return f"tamanho {A.size}×{B.size}"
    bb = ImageChops.difference(A, B).getbbox()
    return None if bb is None else f"dif em {bb}"
def grupo(prefixo, ref=None, refpre=None):
    tot = ok = 0; ruins = []; ct = cm = 0
    for d in sorted(os.listdir(f"{O}/novo")):
        if not d.startswith(prefixo) or not os.path.isdir(f"{O}/novo/{d}"): continue
        da = d if not refpre else d.replace(prefixo, refpre, 1)
        for f in sorted(os.listdir(f"{O}/novo/{d}")):
            r = dif(f"{O}/antes/{da}/{f}", f"{O}/novo/{d}/{f}")
            if f.startswith("configuracoes"): ct += 1; cm += r is not None; continue
            tot += 1
            if r is None: ok += 1
            else: ruins.append(f"{d}/{f}: {r}")
    return tot, ok, ruins, ct, cm
for nome, pre, refpre in (("padrão (auto), 4 interfaces, sem o pacote", "padrao-", None),
                          ("Anos 90 COM o pacote (Clássica e Completa) = C98 do código de antes", "anos90-", None),
                          ("Anos 90 SEM o pacote = Brisa de antes (migração)", "semtema-", "padrao-")):
    t, k, ruins, ct, cm = grupo(pre, refpre=refpre)
    print(f"{nome}: {k}/{t} idênticas (sem as Configurações; nelas {cm}/{ct} mudaram: 🔍 no cabeçalho)")
    for r in ruins[:30]: print("  DIFERENTE:", r)
PY
}
unidade() {
  gcc -std=gnu99 -O2 -Wall -Wno-unused-function -Wno-format-truncation -I"$R/novo/comum" -o "$R/estacao-unidade" "$NASP/scripts/testes/config3/estacao-unidade.c" \
    $(pkg-config --cflags --libs cairo) -lm 2>&1 | head -20
  mkdir -p "$R/idiomas-teste/pt" "$R/idiomas-teste/en"; cp "$PK/comum/curtos/pt.txt" "$R/idiomas-teste/pt/curtos.txt"; cp "$PK/comum/curtos/en.txt" "$R/idiomas-teste/en/curtos.txt"
  ns "cd /tmp; echo '== sem o pacote'; ESTACAO_IDIOMAS=$R/idiomas-teste EST_TEMAS_DIR=/nao-existe $R/estacao-unidade | grep -E 'U6|FALHOU'; \
      echo '== com o pacote'; ESTACAO_IDIOMAS=$R/idiomas-teste EST_TEMAS_DIR=$TD $R/estacao-unidade | grep -E 'U6|FALHOU|RESUMO|passos'" | tee "$O/unidade.txt"
}

# vivo: config-teste só com os passos da F5 (C14–C16 + C10/C13) num Xvfb + matchbox, paisagem e retrato; relatórios em
# logs/f5-pc/<orientação>/ (no NAS)
vivo() {
  local B=$R/vivo; mkdir -p "$B/idiomas/pt" "$B/idiomas/en" $B/src
  cp "$PK/comum/curtos/pt.txt" "$B/idiomas/pt/curtos.txt"; cp "$PK/comum/curtos/en.txt" "$B/idiomas/en/curtos.txt"
  cp "$PK/configuracoes/idiomas/en.txt" "$B/idiomas/en/configuracoes.txt"; cp "$PK/comum/idiomas/en.txt" "$B/idiomas/en/comum.txt"
  for p in comum configuracoes; do rsync -a --delete "$PK/$p/" "$B/src/$p/"; done
  local F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Wno-misleading-indentation -I$B/src/comum"
  gcc $F -o $B/configuracoes $B/src/configuracoes/src/configuracoes.c $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2) -lm || return 1
  gcc $F -o $B/config-teste $B/src/configuracoes/src/config-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm || return 1
  rm -rf "$TD"; mkdir -p "$TD"; cp "$PK/brisa-temas/temas/"*.tema "$TD/"
  ns "bash '$0' vivo-dentro"
}
vivo_dentro() {
  local B=$R/vivo L="$NASP/logs/f5-pc"; mkdir -p "$L"
  for o in paisagem:800x480:311 retrato:480x800:312; do
    local nome=${o%%:*} g=$(echo $o | cut -d: -f2) n=${o##*:}
    Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!; sleep 1
    DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!; sleep 1
    rm -f /tmp/estacao.conf; [ $nome = retrato ] && echo "tela_rotacao=direita" > /tmp/estacao.conf
    md0=$(md5sum /tmp/estacao.conf 2>/dev/null | cut -c1-32)
    DISPLAY=:$n TOQUE=xtest ESTACAO_IDIOMAS=$B/idiomas CONF_BIN=$B/configuracoes CONF_TESTE_SO_F5=1 CONF_TEMAS_TESTE=$TD \
      timeout 600 $B/config-teste > /tmp/config-run.out 2>&1
    md1=$(md5sum /tmp/estacao.conf 2>/dev/null | cut -c1-32)
    mkdir -p "$L/$nome/png"; cp /tmp/config-teste.txt "$L/$nome/" 2>/dev/null; cp /tmp/config-run.out "$L/$nome/" 2>/dev/null; cp /tmp/config-teste/*.png "$L/$nome/png/" 2>/dev/null
    echo "conf real ($nome): ${md0:-ausente} → ${md1:-ausente}" >> "$L/$nome/config-teste.txt"
    kill $wm $xv 2>/dev/null; wait $wm $xv 2>/dev/null
  done
  grep -h -E "C1[0-6]|RESUMO|conf real" "$L"/*/config-teste.txt
}
case $etapa in
  compila) compila ;; dump) dump ;;
  previas) ns "FAKETIME_DONT_FAKE_MONOTONIC=1 faketime -f '2026-12-24 10:00:00' bash '$0' previas-dentro" ;; previas-dentro) previas_dentro ;;
  compara) compara ;; unidade) unidade ;; vivo) vivo ;; vivo-dentro) vivo_dentro ;;
  tudo) compila; dump; ns "FAKETIME_DONT_FAKE_MONOTONIC=1 faketime -f '2026-12-24 10:00:00' bash '$0' previas-dentro"; compara; unidade ;;
esac
