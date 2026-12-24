#!/usr/bin/env bash
# teste-chave-pc.sh [paisagem|retrato|tudo] — 🔑 do Senhas nos campos de senha (22/12/2026, apps alfa → beta): roda o
# chave-teste (VPN, Backup, Ponte, Arquivos/NAS, Wi-Fi das Configurações, VNC) e o qr-teste (QR de Wi-Fi com a senha
# original do cofre) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o matchbox, display sorteado (docs/30, 21/12).
# Compila para x86 lá; toque pelo XTest. Relatórios em logs/teste-chave-pc-<orientação>.txt e logs/teste-qr-pc-<o>.txt.
main() {
set -euo pipefail
QUAL=${1:-tudo}
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-chave
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/vpn-fortinet" "$PKG/backup-nas" "$PKG/ponte" "$PKG/arquivos" "$PKG/configuracoes" \
  "$PKG/brisa-senhas" "$PKG/brisa-qr" "$SRV:$R/"
rsync -a --delete "$PROJ/projetos/brisa-vnc/cliente/" "$SRV:$R/vnc/"
ssh "$SRV" bash -s -- "$QUAL" <<'EOS'
set -e
cd /srv/build/brisa-chave
QUAL=$1
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
X="cairo cairo-xlib x11"; XT="cairo x11 xtst xi"
mkdir -p bin
for a in vpn-fortinet backup-nas ponte arquivos; do gcc $F -o bin/$a $a/src/$a.c $(pkg-config --cflags --libs $X) -lm; done
gcc $F -o bin/configuracoes configuracoes/src/configuracoes.c $(pkg-config --cflags --libs $X imlib2) -lm
gcc $F -o bin/vnc vnc/vnc.c $(pkg-config --cflags --libs $X libvncclient) -lm
gcc $F -o bin/qr brisa-qr/src/qr.c $(pkg-config --cflags --libs $X libqrencode libcrypto) -lm
gcc $F -Wno-unused-function -o chave-teste brisa-senhas/src/chave-teste.c $(pkg-config --cflags --libs $XT) -lm
gcc $F -Wno-unused-function -o qr-teste brisa-qr/src/qr-teste.c $(pkg-config --cflags --libs $XT libqrencode libcrypto) -lm
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt && cp brisa-qr/idiomas/en.txt idiomas/en/qr.txt
livre() { local n; for n in $(shuf -i 120-199); do [ -e /tmp/.X11-unix/X$n ] || [ -e /tmp/.X$n-lock ] || { echo $n; return; }; done; }
roda() {   # orientação geometria
  local o=$1 g=$2 n; n=$(livre)
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf
  DISPLAY=:$n TOQUE=xtest RETRATO=0 ESTACAO_IDIOMAS=$PWD/idiomas CHAVE_DIR=$PWD/bin timeout 600 ./chave-teste > saida/chave-$o.out 2>&1 || true
  cp /tmp/chave-teste.txt saida/chave-$o.txt || true; mkdir -p saida/chave/$o; cp /tmp/chave-teste/*.png saida/chave/$o/ 2>/dev/null || true
  DISPLAY=:$n TOQUE=xtest RETRATO=0 ESTACAO_IDIOMAS=$PWD/idiomas QR_BIN=$PWD/bin/qr timeout 600 ./qr-teste > saida/qr-$o.out 2>&1 || true
  cp /tmp/qr-teste.txt saida/qr-$o.txt || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
rm -rf saida; mkdir -p saida
case $QUAL in paisagem|tudo) roda paisagem 800x480 ;; esac
case $QUAL in retrato|tudo) roda retrato 480x800 ;; esac
EOS
mkdir -p "$PROJ/logs"
for o in paisagem retrato; do
  [ "$QUAL" = tudo ] || [ "$QUAL" = $o ] || continue
  for t in chave qr; do
    scp -q "$SRV:$R/saida/$t-$o.txt" "$PROJ/logs/teste-$t-pc-$o.txt" || { echo "== $t ($o): sem relatório"; ssh "$SRV" "tail -20 $R/saida/$t-$o.out"; continue; }
    echo "== $t ($o)"; grep -a -E "FALHOU|PULADO|RESUMO" "$PROJ/logs/teste-$t-pc-$o.txt" || true
  done
  mkdir -p "$PROJ/logs/teste-chave-pc/$o"; scp -q "$SRV:$R/saida/chave/$o/*.png" "$PROJ/logs/teste-chave-pc/$o/" 2>/dev/null || true
done
}
main "$@"; exit
