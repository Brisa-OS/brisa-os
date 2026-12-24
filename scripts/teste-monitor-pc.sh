#!/usr/bin/env bash
# teste-monitor-pc.sh — roda o monitor-teste (Brisa Monitor 2.0, 22/12/2026) NO SERVIDOR (SERVIDOR-CASA), num Xvfb com o
# matchbox, em paisagem (800x480) e retrato (480x800), antes de levar ao tablet. Base: teste-notas-tarefas-pc.sh.
# Compila para x86 lá. Toque pelo XTest (TOQUE=xtest). Parte de rede (monitor-teste-rede) pulada no PC (MONITOR_REDE=0:
# ping exige raiz e o NAS não está na rede do servidor); ela roda no tablet. Display sorteado (não colide com outras frentes).
# Também testa o relé de WOL (projetos/brisa-wol-rele/servidor/brisa-wol-rele.py) só em 127.0.0.1.
# Relatórios em logs/teste-monitor-pc-<orientação>.txt e capturas em logs/teste-monitor-pc/<orientação>/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
R=/srv/build/brisa-monitor2
PKG="$PROJ/buildroot-ext/package"
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PKG/comum" "$PKG/brisa-monitor" "$SRV:$R/"
rsync -a "$PROJ/projetos/brisa-wol-rele/servidor/brisa-wol-rele.py" "$SRV:$R/"
DISP=$(( (RANDOM % 300) + 300 ))
ssh "$SRV" bash -s -- "$DISP" <<'EOS'
set -e
cd /srv/build/brisa-monitor2
F="-std=gnu99 -O2 -g -Wall -Wno-format-truncation -Icomum"
gcc $F -o monitor brisa-monitor/src/monitor.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm -lpthread
gcc $F -Wno-unused-function -o monitor-teste brisa-monitor/src/monitor-teste.c $(pkg-config --cflags --libs cairo x11 xtst xi) -lm
rm -rf idiomas && mkdir -p idiomas/en && cp comum/idiomas/en.txt idiomas/en/comum.txt && cp brisa-monitor/idiomas/en.txt idiomas/en/monitor.txt
# relé de WOL: recebe um pacote mágico em 127.0.0.1:41009 e repete para 127.0.0.1:41010 (no lugar do broadcast)
python3 -c "import socket; s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.bind(('127.0.0.1',41010)); s.settimeout(6); print('RELE', 'ok' if len(s.recv(200))==102 else 'falhou')" > rele.txt 2>&1 &
ouv=$!
python3 brisa-wol-rele.py --escuta 127.0.0.1 --porta 41009 --broadcast 127.0.0.1 --portas-wol 41010 --origem 127.0.0.1 > rele-log.txt 2>&1 &
rl=$!
sleep 1
python3 -c "import socket; s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.sendto(b'\xff'*6+bytes.fromhex('aabbccddee01')*16, ('127.0.0.1',41009)); s.sendto(b'lixo', ('127.0.0.1',41009))"
wait $ouv || true; kill $rl 2>/dev/null || true; wait $rl 2>/dev/null || true
cat rele.txt; cat rele-log.txt
roda() {   # orientação geometria display
  local o=$1 g=$2 n=$3
  Xvfb :$n -screen 0 ${g}x24 -nolisten tcp >/dev/null 2>&1 & local xv=$!
  sleep 1
  DISPLAY=:$n matchbox-window-manager -use_titlebar no >/dev/null 2>&1 & local wm=$!
  sleep 1
  rm -f /tmp/estacao.conf
  DISPLAY=:$n TOQUE=xtest RETRATO=0 MONITOR_REDE=0 ESTACAO_IDIOMAS=$PWD/idiomas MONITOR_BIN=$PWD/monitor \
    timeout 900 ./monitor-teste > /dev/null 2>&1 || true
  mkdir -p saida/$o; cp /tmp/monitor-teste.txt saida/monitor-$o.txt; cp /tmp/monitor-teste/*.png saida/$o/ 2>/dev/null || true
  kill $wm $xv 2>/dev/null || true; wait $wm $xv 2>/dev/null || true
}
rm -rf saida; mkdir -p saida
roda paisagem 800x480 $1
roda retrato 480x800 $(( $1 + 1 ))
EOS
mkdir -p "$PROJ/logs"
for o in paisagem retrato; do
  scp -q "$SRV:$R/saida/monitor-$o.txt" "$PROJ/logs/teste-monitor-pc-$o.txt"
  mkdir -p "$PROJ/logs/teste-monitor-pc/$o"; scp -q "$SRV:$R/saida/$o/*.png" "$PROJ/logs/teste-monitor-pc/$o/" 2>/dev/null || true
  echo "== monitor ($o)"; grep -E "FALHOU|RESUMO" "$PROJ/logs/teste-monitor-pc-$o.txt" || true
done
