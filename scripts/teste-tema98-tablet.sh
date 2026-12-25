#!/usr/bin/env bash
# teste-tema98-tablet.sh (23/12/2026, docs/34 §12) — rodada CURTA no tablet do tema clássico anos 90 (C98), ao vivo de
# /tmp/c98 (Fluxo 1: nada em /usr nem na NAND; NÃO troca a interface do Alan, não abre janela, não reinicia nada).
# Roda NO NOTEBOOK:
#   - compila no servidor (toolchain do Buildroot) configuracoes, loja, menu-classico, arquivos e relogio (novos) e o
#     configuracoes "antes" (orig/ do teste-tema98-pc.sh) + um medidor do tema_carrega e do redesenho;
#   - no tablet, pela trava /tmp/tablet-teste.lock, com prazo e fds fechados: prévias PNG (sem X, EST_INTERFACE no
#     ambiente, conf de teste em /tmp/c98) da Clássica clara/escura e da Completa; Completa antes × novo no ARM; custo;
#   - traz tudo para logs/teste-tema98-tablet-AAAAMMDD-HHMM/ e apaga /tmp/c98 do tablet.
main() {
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"
SRV=admin@192.168.21.22; NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"
T=$(mktemp -d)
ssh -o BatchMode=yes $SRV "set -e; O=/srv/build/br-out-weston; CC=\$O/host/bin/arm-linux-gcc; PC=\$O/host/bin/pkg-config
  K=/srv/build/brisa-tema98/arm; rm -rf \$K; mkdir -p \$K/lojab/cache/icones \$K/lojab/instalados \$K/arq/Documentos; S=/srv/build/brisa-tema98/novo; A=/srv/build/brisa-tema98/antes
  F='-std=gnu99 -O2 -w'
  for a in configuracoes/configuracoes loja/loja brisa-interfaces/menu-classico arquivos/arquivos relogio/relogio brisa-interfaces/brisa-classica brisa-notas/notas brisa-contatos/contatos brisa-tarefas/tarefas; do p=\${a%%/*}; b=\${a##*/}
    \$CC \$F -I\$S/comum -o \$K/\$b \$S/\$p/src/\$b.c \$(\$PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm; done
  \$CC \$F -I\$A/comum -o \$K/configuracoes-antes \$A/configuracoes/src/configuracoes.c \$(\$PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm
  sed -e 's/20000/2000/' -e 's/r < 200/r < 20/' -e 's#/ 200 \\* 1e3#/ 20 * 1e3#' /srv/build/brisa-tema98/custo.c > \$K/mede.c
  \$CC \$F -I\$S/comum -o \$K/mede-tema \$K/mede.c \$(\$PC --cflags --libs cairo) -lm
  cp '$NASP/loja/loja.lista' \$K/lojab/cache/; for i in navegador radio livros brisa-heroes-remoto brisa-monitor contatos tarefas 2048 area-remota armazenamento; do cp '$NASP/loja/icones/'\$i.png \$K/lojab/cache/icones/ 2>/dev/null || true; done
  echo texto > \$K/arq/leia-me.txt
  cd \$K && tar cf c98.tar configuracoes configuracoes-antes loja menu-classico arquivos relogio brisa-classica notas contatos tarefas mede-tema lojab arq"
scp -q $SRV:/srv/build/brisa-tema98/arm/c98.tar $T/c98.tar
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/c98.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/c98; mkdir -p /tmp/c98; cat > /tmp/c98/b.tar' < $T/c98.tar
  [ "$(ss 'md5sum < /tmp/c98/b.tar' | cut -d' ' -f1)" = "$m" ] && break
  echo "cópia não confere (md5), de novo"
done
rm -rf $T
cat > /tmp/c98-run.sh <<'RUN'
D=/tmp/c98; P=$D/previas
cd $D && tar xf b.tar && rm -f b.tar; mkdir -p $P
# HOME próprio: o est_conf_arq() do tablet aponta para /mnt/sd/estacao.conf (o do Alan, só lido). A interface vem do
# EST_INTERFACE; o modo escuro de teste não dá para forçar sem mexer no conf do Alan → só o tema que estiver nele.
export HOME=$D
echo "== prévias"
for t in classica completa; do export EST_INTERFACE=$t
  for s in 0 3 8; do CONF_PNG=$P/$t-configuracoes-$s.png CONF_SEC=$s ./configuracoes; done
  CONF_PNG=$P/$t-configuracoes-retrato.png CONF_SEC=tela CONF_W=480 CONF_H=734 ./configuracoes
  LOJA_BASE=$D/lojab LOJA_PNG=$P/$t-loja.png LOJA_ABA=0 ./loja
  MENU_CLASSICO_PNG=$P/$t-menu-classico.png ./menu-classico
  ARQ_PNG=$P/$t-arquivos.png ARQ_DIR=$D/arq ./arquivos
  REL_PNG=$P/$t-relogio.png REL_ABA=1 ./relogio
done
export EST_INTERFACE=classica
CLASSICA_PNG=$P/classica-casca.png CLASSICA_FUNDO=/nao-existe ./brisa-classica
CLASSICA_PNG=$P/classica-cortina.png CLASSICA_PAINEL=1 CLASSICA_FUNDO=/nao-existe ./brisa-classica
CLASSICA_PNG=$P/classica-casca-retrato.png CLASSICA_W=480 CLASSICA_H=800 CLASSICA_FUNDO=/nao-existe ./brisa-classica
NOTAS_PNG=$P/classica-notas.png ./notas; CONTATOS_PNG=$P/classica-contatos.png ./contatos; TAREFAS_PNG=$P/classica-tarefas.png ./tarefas
EST_INTERFACE=completa CONF_PNG=$P/antes-completa-configuracoes-0.png CONF_SEC=tela ./configuracoes-antes
EST_INTERFACE=completa CONF_PNG=$P/antes-completa-configuracoes-retrato.png CONF_SEC=tela CONF_W=480 CONF_H=734 ./configuracoes-antes
echo "== completa antes x novo (cmp dos PNG)"
for f in configuracoes-0 configuracoes-retrato; do cmp -s $P/antes-completa-$f.png $P/completa-$f.png && echo "$f IGUAL" || echo "$f DIFERENTE"; done
echo "== custo"; ./mede-tema
for t in completa classica; do read t0 _ < /proc/uptime; EST_INTERFACE=$t CONF_PNG=$D/x.png CONF_SEC=tela ./configuracoes; read t1 _ < /proc/uptime; echo "prévia Configurações $t: $t0 -> $t1 s (uptime)"; done
ls $P | wc -l
RUN
ss 'cat > /tmp/c98/run.sh' < /tmp/c98-run.sh; rm -f /tmp/c98-run.sh
ss "[ -f /tmp/c98.pid ] && kill -0 \$(cat /tmp/c98.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup timeout 300 flock /tmp/tablet-teste.lock sh /tmp/c98/run.sh > /tmp/c98.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/c98.pid; echo iniciado"
for i in $(seq 1 20); do sleep 15
  st=$(timeout 60 "$SSH" 'kill -0 $(cat /tmp/c98.pid) 2>/dev/null && echo roda || echo fim' 2>/dev/null || true)
  [ "$st" = fim ] && break
done
L="$PROJ/logs/teste-tema98-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
ss "cd /tmp && tar cf - c98.out c98/previas" > "$L/r.tar" && tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar"
ss 'rm -rf /tmp/c98 /tmp/c98.pid /tmp/c98.out' || true
cat "$L/c98.out"; echo "relatório: $L"
}
main "$@"
