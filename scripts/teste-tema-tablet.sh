#!/usr/bin/env bash
# teste-tema-tablet.sh (23/12/2026, docs/34 §10) — rodada CURTA no tablet da frente "Clássica 1.1 + tema por interface +
# planos de fundo + risco do PIN", ao vivo de /tmp/tema (Fluxo 1: nada em /usr nem na NAND; NÃO troca a interface do
# Alan nem reinicia nada). Roda NO NOTEBOOK:
#   - compila no servidor (toolchain do Buildroot em /srv/build/br-out-weston) bloqueio-tela, bloqueio-teste,
#     brisa-classica, configuracoes e um medidor do tema_carrega/fc_fundo; leva as imagens do pacote de fundos;
#   - no tablet, sob a trava /tmp/tablet-teste.lock, com prazo e fds fechados: bloqueio-teste com o binário novo
#     (B2r/B7r = sem risco no PIN; RETRATO=0 para não girar a tela do Alan), prévias PNG (sem X) da Clássica 1.1 e da
#     Retrô com fundo, do seletor e das Configurações nos 3 temas, custo do tema e do cache de fundo no ARM;
#   - traz relatórios e prévias para logs/teste-tema-tablet-AAAAMMDD-HHMM/ e apaga /tmp/tema do tablet.
main() {
set -e
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"
SRV=admin@192.168.21.22; NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"
T=$(mktemp -d)
ssh -o BatchMode=yes $SRV "set -e; O=/srv/build/br-out-weston; CC=\$O/host/bin/arm-linux-gcc; PC=\$O/host/bin/pkg-config
  K=/srv/build/brisa-tema/arm; rm -rf \$K; mkdir -p \$K/fundos \$K/idiomas/en; S=\$K/src; mkdir -p \$S
  for p in comum brisa-interfaces bloqueio-tela configuracoes; do rsync -a '$NASP/buildroot-ext/package/'\$p/ \$S/\$p/; done
  F='-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-misleading-indentation'
  \$CC \$F -I\$S/comum -o \$K/bloqueio-tela \$S/bloqueio-tela/src/bloqueio-tela.c \$(\$PC --cflags --libs cairo cairo-xlib x11) -lm
  \$CC \$F -Wno-unused-function -I\$S/comum -o \$K/bloqueio-teste \$S/bloqueio-tela/src/bloqueio-teste.c \$(\$PC --cflags --libs cairo x11 xtst xi) -lm
  \$CC \$F -I\$S/comum -o \$K/brisa-classica \$S/brisa-interfaces/src/brisa-classica.c \$(\$PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm
  \$CC \$F -I\$S/comum -o \$K/configuracoes \$S/configuracoes/src/configuracoes.c \$(\$PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm
  printf '%s\n' '#include <Imlib2.h>' '#include \"estacao.h\"' '#include \"fundo-cache.h\"' '#include <time.h>' \
    'static double ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec*1e3+t.tv_nsec/1e6; }' \
    'int main(int c, char **v){ double a=ms(); for(int i=0;i<2000;i++) tema_carrega(); double b=ms();' \
    ' printf(\"tema_carrega %.1f us (interface do conf, estilo %d)\\n\", (b-a)*1000/2000, EST_ESTILO);' \
    ' if (c>1){ unlink(\"/tmp/.fundo-800x480\"); a=ms(); cairo_surface_t *s=fc_fundo(v[1],800,480); b=ms(); cairo_surface_destroy(s);' \
    '  a=b-a; double t0=ms(); s=fc_fundo(v[1],800,480); double t1=ms(); printf(\"fc_fundo 1a vez %.0f ms (recorte + cache), 2a %.0f ms (cache)\\n\", a, t1-t0); unlink(\"/tmp/.fundo-800x480\"); }' \
    ' return 0; }' > \$K/mede.c
  \$CC \$F -Wno-unused-function -I\$S/comum -o \$K/mede-tema \$K/mede.c \$(\$PC --cflags --libs cairo imlib2) -lm
  cp '$NASP/privado/fundos/imagens/'01-*.jpg '$NASP/privado/fundos/imagens/'07-*.jpg '$NASP/privado/fundos/imagens/'creditos.txt \$K/fundos/
  for i in 02 03 04 05 06; do cp '$NASP/privado/fundos/imagens/'\$i-*.jpg \$K/fundos/; done
  cp \$S/comum/idiomas/en.txt \$K/idiomas/en/comum.txt; cp \$S/bloqueio-tela/idiomas/en.txt \$K/idiomas/en/bloqueio.txt
  cp \$S/brisa-interfaces/idiomas/classica-en.txt \$K/idiomas/en/classica.txt; cp \$S/configuracoes/idiomas/en.txt \$K/idiomas/en/configuracoes.txt
  cd \$K && tar cf tema.tar bloqueio-tela bloqueio-teste brisa-classica configuracoes mede-tema fundos idiomas"
scp -q $SRV:/srv/build/brisa-tema/arm/tema.tar $T/tema.tar
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/tema.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/tema; mkdir -p /tmp/tema; cat > /tmp/tema/b.tar' < $T/tema.tar
  [ "$(ss 'md5sum < /tmp/tema/b.tar' | cut -d' ' -f1)" = "$m" ] && break
  echo "cópia não confere (md5), de novo"
done
rm -rf $T
D=/tmp/tema
# o que roda no tablet vai num arquivo (aspas e parênteses dentro de ssh → sh -c "..." quebravam: "unexpected (")
cat > /tmp/tema-run.sh <<'RUN'
D=/tmp/tema; P=$D/previas
cd $D && tar xf b.tar && rm -f b.tar
export DISPLAY=:0 PATH=$D:$PATH ESTACAO_IDIOMAS=$D/idiomas
echo "== bloqueio"
RETRATO=0 BLOQUEIO_BIN=$D/bloqueio-tela timeout 400 $D/bloqueio-teste; killall bloqueio-tela 2>/dev/null
echo "== previas"; mkdir -p $P
for t in completa classica retro; do EST_INTERFACE=$t CONF_PNG=$P/configuracoes-$t.png CONF_SEC=tela ./configuracoes; done
EST_INTERFACE=classica CLASSICA_PNG=$P/classica-fundo.png CLASSICA_FUNDO=$D/fundos/01-recife-cosmico.jpg ./brisa-classica
EST_INTERFACE=classica CLASSICA_PNG=$P/classica-retrato.png CLASSICA_W=480 CLASSICA_H=800 CLASSICA_FUNDO=$D/fundos/01-recife-cosmico.jpg ./brisa-classica
EST_INTERFACE=classica CLASSICA_PNG=$P/classica-sem-fundo.png CLASSICA_FUNDO=/nao-existe ./brisa-classica
EST_INTERFACE=retro CLASSICA_PNG=$P/retro-fundo.png CLASSICA_FUNDO=$D/fundos/07-montanhas.jpg ./brisa-classica --retro
EST_INTERFACE=classica CONF_PNG=$P/seletor.png CONF_SELETOR=0 CONF_FUNDOS=$D/fundos CONF_ESTADO_FUNDO=$P/seletor.txt ./configuracoes
echo "== custo"; ./mede-tema $D/fundos/01-recife-cosmico.jpg
read t0 _ < /proc/uptime; EST_INTERFACE=classica CLASSICA_PNG=$D/x.png CLASSICA_FUNDO=$D/fundos/01-recife-cosmico.jpg ./brisa-classica; read t1 _ < /proc/uptime
echo "brisa-classica 1.1, prévia inteira com fundo em cache: $t0 -> $t1 s (uptime)"
ls -la $P
RUN
ss 'cat > /tmp/tema/run.sh' < /tmp/tema-run.sh; rm -f /tmp/tema-run.sh
CMD="sh $D/run.sh; true"
ss "[ -f /tmp/tema.pid ] && kill -0 \$(cat /tmp/tema.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup timeout 900 flock /tmp/tablet-teste.lock sh -c \"$CMD\" > /tmp/tema.out 2>&1 < /dev/null 3>&- 9>&- & echo \$! > /tmp/tema.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/tema.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.tema-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.tema-estado" && break
  timeout 60 "$SSH" 'tail -1 /tmp/tema.out' 2>/dev/null || true
done
L="$PROJ/logs/teste-tema-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/tema-rel.tar tema.out bloqueio-teste.txt bloqueio-teste tema/previas 2>/dev/null; md5sum < /tmp/tema-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/tema-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar" "$L/.md5"
ss 'rm -rf /tmp/tema /tmp/tema-rel.tar /tmp/bloqueio-teste; pidof bloqueio-tela && echo "ATENÇÃO: tela de PIN aberta"; echo limpo' || true
grep -a -E "FALHOU|PULADO|RESUMO|B2r|B7r" "$L/bloqueio-teste.txt" || true; sed -n '/== custo/,$p' "$L/tema.out" | head -8
echo "relatórios: $L"
}
main "$@"; exit
