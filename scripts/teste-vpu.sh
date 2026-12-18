#!/usr/bin/env bash
# Teste do VPU (cedrus) no tablet, só com o que a loja instala (app "Vídeos" = videos-hw: GStreamer + v4l2codecs).
# Não troca binário nenhum: roda gst-launch-1.0 do sistema, grava quadros crus em /tmp do tablet, traz para o
# notebook e analisa (scripts/analisa-nv12-32l32.py). Uso:
#   scripts/teste-vpu.sh [VIDEO_NO_TABLET] [LARGURA ALTURA]
# Padrão: /root/Videos/big-buck-bunny-360p-10s.mp4 (640x360, o clipe das medições de 27/11).
# Saída: logs/teste-vpu-AAAAMMDD-HHMM.log e o 1º quadro em PPM ao lado.
set -u
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SSH="$PROJ/scripts/ssh-tablet.sh"
VID="${1:-/root/Videos/big-buck-bunny-360p-10s.mp4}"; W="${2:-640}"; H="${3:-360}"
CARIMBO=$(date +%Y%m%d-%H%M); LOG="$PROJ/logs/teste-vpu-$CARIMBO.log"
TMP="${TMPDIR:-/tmp}/teste-vpu.$$"; mkdir -p "$TMP"
{
echo "== teste do VPU $CARIMBO: $VID ${W}x${H}"
"$SSH" 'cat /etc/estacao-build; uname -v; which gst-launch-1.0 || echo "FALTA gst-launch-1.0: instale o app Vídeos (videos-hw) pela loja"' || exit 1
echo "== 1) só decodificar no VPU (fakesink, sem sincronizar com o relógio): tempo e CPU"
"$SSH" "cd /tmp; a=\$(cut -d' ' -f1 /proc/uptime); set -- \$(head -1 /proc/stat); u0=\$((\$2+\$3+\$4)); \
  timeout 60 gst-launch-1.0 -q filesrc location='$VID' ! parsebin ! v4l2slh264dec ! fakesink sync=false; r=\$?; \
  b=\$(cut -d' ' -f1 /proc/uptime); set -- \$(head -1 /proc/stat); u1=\$((\$2+\$3+\$4)); \
  echo \"saida=\$r  tempo=\$a->\$b s  cpu(jiffies)=\$((u1-u0))\""
echo "== 2) 6 quadros crus NV12_32L32 -> /tmp/vpu.raw"
"$SSH" "rm -f /tmp/vpu.raw; timeout 60 gst-launch-1.0 -q filesrc location='$VID' ! parsebin ! v4l2slh264dec ! \
  video/x-raw,format=NV12_32L32 ! identity eos-after=6 ! filesink location=/tmp/vpu.raw; echo saida=\$?; ls -l /tmp/vpu.raw"
echo "== 3) MPEG-2 não tem deblocking: se houver um .mpg em /root/Videos, decodifica também (comparação)"
"$SSH" "f=\$(ls /root/Videos/*.mpg /root/Videos/*.m2v 2>/dev/null | head -1); [ -n \"\$f\" ] && { rm -f /tmp/vpu-m2.raw; \
  timeout 60 gst-launch-1.0 -q filesrc location=\"\$f\" ! parsebin ! v4l2slmpeg2dec ! video/x-raw,format=NV12_32L32 ! \
  identity eos-after=3 ! filesink location=/tmp/vpu-m2.raw; echo \"mpeg2: \$f\"; } || echo 'sem .mpg (pulado)'"
echo "== dmesg (cedrus)"
"$SSH" 'dmesg | grep -i -E "cedrus|video-codec" | tail -5'
scp -q -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
  root@"$(cat "$PROJ/logs/ip-tablet.txt")":/tmp/vpu.raw "$TMP/vpu.raw" && \
  python3 -I "$PROJ/scripts/analisa-nv12-32l32.py" "$TMP/vpu.raw" "$W" "$H" "$PROJ/logs/teste-vpu-$CARIMBO.ppm"
"$SSH" 'rm -f /tmp/vpu.raw /tmp/vpu-m2.raw'
} 2>&1 | tee "$LOG"
rm -rf "$TMP"
echo "log: $LOG"
