#!/usr/bin/env bash
# 16-publica-sistema.sh — publica a imagem do sistema de build/linux-leve no NAS para a atualização pela rede
# (atualiza-sistema, no tablet). Grava loja/sistema/sistema-<build>.cpio.gz e manifesto.txt (build, versão,
# kernel exigido, SHA256, tamanho); apaga as imagens antigas. O NAS serve em http://192.168.10.30:8088/sistema/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
L="${L:-$PROJ/build/linux-${VERTENTE:-leve}}"; T="${TARGET:-$HOME/build/ainol-a13/br-out-weston/target}"
D="$PROJ/loja/sistema"; mkdir -p "$D"
BUILD=$(cat "$T/etc/estacao-build"); VERSAO=$(cat "$T/etc/estacao-versao"); KERNEL=$(cat "$T/etc/estacao-kernel")
A="sistema-$BUILD.cpio.gz"
tail -c +65 "$L/rootfs.cpio.uboot" > "$D/$A.tmp"
gzip -t "$D/$A.tmp"; mv "$D/$A.tmp" "$D/$A"
# o build da imagem tem de ser o mesmo do target (senão o tablet recusaria na conferência)
gzip -dc "$D/$A" | cpio -i --to-stdout etc/estacao-build 2>/dev/null | grep -qx "$BUILD" || { echo "ERRO: a imagem não é do build $BUILD (rode o 03 de novo)"; rm -f "$D/$A"; exit 1; }
SHA=$(sha256sum "$D/$A" | cut -d' ' -f1); BYTES=$(stat -c %s "$D/$A")
printf 'build=%s\nversao=%s\narquivo=%s\nsha256=%s\nbytes=%s\nkernel=%s\npublicado=%s\n' \
  "$BUILD" "$VERSAO" "$A" "$SHA" "$BYTES" "$KERNEL" "$(date '+%d/%m/%Y %H:%M')" > "$D/manifesto.txt.tmp"
mv "$D/manifesto.txt.tmp" "$D/manifesto.txt"
for f in "$D"/sistema-*.cpio.gz; do [ "$(basename "$f")" = "$A" ] || rm -f "$f"; done
echo "publicado: $VERSAO ($BUILD), $((BYTES/1048576)) MB"; cat "$D/manifesto.txt"
# GitHub (09/12): a versão instável e os apps da loja acompanham cada publicação (GITHUB=0 desliga).
# Falha no GitHub não desfaz a publicação no NAS (o tablet atualiza pelo NAS).
if [ "${GITHUB:-1}" = 1 ] && command -v gh >/dev/null; then
  "$(dirname "$0")/17-publica-github.sh" instavel >/dev/null 2>&1 && echo "GitHub: versão instável atualizada" || echo "AVISO: GitHub (instável) falhou"
  "$(dirname "$0")/17-publica-github.sh" loja 2>&1 | tail -2 || echo "AVISO: GitHub (loja) falhou"
fi
