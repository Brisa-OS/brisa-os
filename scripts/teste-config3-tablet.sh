#!/usr/bin/env bash
# teste-config3-tablet.sh — Configurações 3.0 (docs/36 F1/F2/F2b, 24/12/2026) NO TABLET, ao vivo de /tmp (Fluxo 1: nada em /usr
# nem na NAND). Compila no servidor (toolchain do Buildroot) configuracoes, config-teste, energia-teste, texto-teste e
# estacao-unidade; copia para /tmp/cf3 com os curtos e o catálogo en; roda sob a trava /tmp/tablet-teste.lock com prazo.
# O estacao.conf é guardado e devolvido pelos próprios testes (C10/E18); no fim confere de novo.
#   uso: scripts/teste-config3-tablet.sh [texto] [unidade] [config] [energia] [custo]   (sem nada: todos)
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-cf3/tab
L=$PROJ/logs/teste-config3-tablet; mkdir -p "$L"
ETAPAS=${*:-"texto unidade config energia custo"}
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PROJ/buildroot-ext/package/comum" "$PROJ/buildroot-ext/package/configuracoes" "$PROJ/buildroot-ext/package/carga" \
  "$PROJ/scripts/testes/config3/estacao-unidade.c" "$SRV:$R/"
ssh "$SRV" bash -s <<'EOS'
set -e
cd /srv/build/brisa-cf3/tab
O=/srv/build/br-out-weston; CC=$O/host/bin/arm-linux-gcc; PC=$O/host/bin/pkg-config
mkdir -p arm; F="-std=gnu99 -O2 -Wall -Wno-format-truncation -Wno-misleading-indentation -Icomum"
$CC $F -o arm/configuracoes configuracoes/src/configuracoes.c $($PC --cflags --libs cairo cairo-xlib x11 imlib2) -lm
for t in config-teste energia-teste; do $CC $F -o arm/$t configuracoes/src/$t.c $($PC --cflags --libs cairo x11 xtst xi) -lm; done
$CC -std=gnu99 -O2 -o arm/texto-teste configuracoes/src/texto-teste.c $($PC --cflags --libs cairo)
$CC $F -o arm/estacao-unidade estacao-unidade.c $($PC --cflags --libs cairo) -lm
cp carga/src/guarda-bateria arm/
mkdir -p arm/idi/pt arm/idi/en; cp comum/curtos/pt.txt arm/idi/pt/curtos.txt; cp comum/curtos/en.txt arm/idi/en/curtos.txt
cp configuracoes/idiomas/en.txt arm/idi/en/configuracoes.txt; cp comum/idiomas/en.txt arm/idi/en/comum.txt 2>/dev/null || true
cd arm && tar cf ../cf3.tar .
EOS
scp -q "$SRV:$R/cf3.tar" "$L/cf3.tar"
T="$PROJ/scripts/ssh-tablet.sh"
"$T" 'rm -rf /tmp/cf3; mkdir -p /tmp/cf3 && cd /tmp/cf3 && tar xf -' < "$L/cf3.tar"
"$T" "md5sum /mnt/sd/estacao.conf > /tmp/cf3/conf.md5; cp /mnt/sd/estacao.conf /tmp/cf3/estacao.conf.antes"
for e in $ETAPAS; do case $e in
  texto) "$T" 'cd /tmp && timeout 900 flock /tmp/tablet-teste.lock sh -c "ESTACAO_IDIOMAS=/tmp/cf3/idi timeout 800 /tmp/cf3/texto-teste /tmp/cf3/configuracoes >/dev/null 2>&1" 3>&- 9>&-; grep -E "FALHOU|RESUMO" /tmp/texto-teste.txt' | tee "$L/texto-resumo.txt" || true
         "$T" 'cat /tmp/texto-teste.txt' > "$L/texto-teste.txt" || true ;;
  unidade) "$T" 'cd /tmp && rm -f /tmp/u.conf; timeout 200 flock /tmp/tablet-teste.lock sh -c "EST_CONF=/tmp/u.conf ESTACAO_IDIOMAS=/tmp/cf3/idi timeout 120 /tmp/cf3/estacao-unidade" 3>&- 9>&- 2>&1 | tail -25' | tee "$L/unidade.txt" || true ;;
  config|energia)
    "$T" "pidof configuracoes >/dev/null && killall configuracoes; sleep 1
if dmesg | grep -qE 'lima.*(job timeout|page fault)'; then echo 'GPU lima com erro: não roda'; exit 3; fi
DISPLAY=:0 xdotool getdisplaygeometry || { echo 'X não responde'; exit 3; }
cd /tmp && timeout 1500 flock /tmp/tablet-teste.lock sh -c 'DISPLAY=:0 CONF_BIN=/tmp/cf3/configuracoes GB_BIN=/tmp/cf3/guarda-bateria timeout 1400 /tmp/cf3/$e-teste > /dev/null 2>&1' 3>&- 9>&-
grep -E 'FALHOU|RESUMO' /tmp/$e-teste.txt" | tee "$L/$e-resumo.txt" || true
    "$T" "cat /tmp/$e-teste.txt" > "$L/$e-teste.txt" || true ;;
  custo) cat > "$L/custo.sh" <<'EOC'
#!/bin/sh
# custo em repouso: 2.2 (imagem) × 3.0 (/tmp), por seção: RSS, tiques do app e forks do sistema em 30 s parado
mede() { DISPLAY=:0 $1 $2 >/dev/null 2>&1 & p=$!; sleep 8
  r=$(awk '/VmRSS/{print $2}' /proc/$p/status); t0=$(awk '{print $14+$15}' /proc/$p/stat); f0=$(awk '/^processes/{print $2}' /proc/stat)
  sleep 30; t1=$(awk '{print $14+$15}' /proc/$p/stat); f1=$(awk '/^processes/{print $2}' /proc/stat)
  kill -TERM $p; wait $p 2>/dev/null; echo "$3: RSS $r KB, $((t1-t0)) tiques do app, $((f1-f0)) forks do sistema em 30 s"; }
for s in tela sistema wifi; do mede /usr/bin/configuracoes $s "2.2 $s"; mede /tmp/cf3/configuracoes $s "3.0 $s"; done
EOC
    "$T" 'cat > /tmp/cf3/custo.sh; chmod +x /tmp/cf3/custo.sh' < "$L/custo.sh"
    "$T" 'pidof configuracoes >/dev/null && killall configuracoes; sleep 1; cd /tmp && timeout 600 flock /tmp/tablet-teste.lock /tmp/cf3/custo.sh 3>&- 9>&-' | tee "$L/custo.txt" || true ;;
esac; done
# a 3.0 de /tmp migra o conf real ao abrir (conf3=1, dock@sobmedida) e o energia-teste devolve as chaves fora de ordem:
# devolve o arquivo inteiro como estava antes do teste
"$T" 'if md5sum -c /tmp/cf3/conf.md5 >/dev/null; then echo "estacao.conf igual ao de antes"; else diff /tmp/cf3/estacao.conf.antes /mnt/sd/estacao.conf | grep "^[-+][a-z]" | sort | tr "\n" " "; echo; cat /tmp/cf3/estacao.conf.antes > /mnt/sd/estacao.conf && md5sum -c /tmp/cf3/conf.md5 >/dev/null && echo "estacao.conf devolvido como estava"; fi' | tee "$L/conf.txt"
