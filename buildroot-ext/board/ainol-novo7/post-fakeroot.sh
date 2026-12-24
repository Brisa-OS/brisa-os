#!/bin/sh
# $1 = CÓPIA do target da qual sai cada imagem (o target de verdade fica intacto).
# 1) Tira da imagem os pacotes listados em $SAIDA/*-excluir.txt (feitos pelo 03-build-linux.sh):
#    loja-excluir (apps da loja), vertente-excluir (Weston na vertente leve), orfaos-excluir
#    (pacotes que saíram da config mas deixaram arquivos no target).
# 2) Enxuga a base (ALFA 0.7): fontes, hwdb do udev, fusos horários, kernel dentro do initramfs.
SAIDA="${BASE_DIR:-$O}"   # o fakeroot recebe O= e BUILD_DIR= (EXTRA_ENV do Buildroot)
L="${BUILD_DIR:-$SAIDA/build}/packages-file-list.txt"
if [ -f "$L" ]; then
  for E in "$SAIDA"/*-excluir.txt; do
    [ -s "$E" ] || continue
    awk -F, 'NR==FNR { x[$1] = 1; next } ($1 in x) { sub(/^[^,]*,/, ""); print }' "$E" "$L" |
      while IFS= read -r f; do rm -f "$1/$f"; done
    echo "post-fakeroot: removidos da imagem ($(basename "$E")): $(tr '\n' ' ' < "$E")"
  done
fi
# Arquivos do overlay que foram para a loja (receitas/*/raiz) ficavam no target: o Buildroot não
# apaga do target o que sai do overlay. Na imagem eles bloqueavam o app da loja e sobravam no menu
# depois de "Remover" (Busca, Google, PDF, Música... — 27/11). Tudo o que uma receita traz sai da imagem.
REC="$(dirname "$0")/../../loja/receitas"
if [ -d "$REC" ]; then
  n=0
  for raiz in "$REC"/*/raiz; do
    [ -d "$raiz" ] || continue
    for f in $(cd "$raiz" && find . \( -type f -o -type l \) | sed 's|^\./||'); do
      [ -e "$1/$f" ] || [ -L "$1/$f" ] || continue
      rm -f "$1/$f"; n=$((n+1))
    done
  done
  # scripts antigos que saíram de vez (feh/imagens antigo)
  for f in usr/bin/imagens-menu usr/bin/definir-fundo usr/share/applications/feh.desktop; do rm -f "$1/$f"; done
  echo "post-fakeroot: $n arquivo(s) das receitas da loja removidos da imagem"
fi
# DejaVu: só Sans, Sans Bold, Sans Mono e Sans Mono Bold (as outras 17 variantes = ~7 MB)
find "$1/usr/share/fonts/dejavu" -name '*.ttf' ! -name DejaVuSans.ttf ! -name DejaVuSans-Bold.ttf \
  ! -name DejaVuSansMono.ttf ! -name DejaVuSansMono-Bold.ttf -delete 2>/dev/null
# udev sem hwdb (~8 MB): touch/teclas são classificados pelo input_id, não pelo hwdb
rm -rf "$1/etc/udev/hwdb.bin" "$1/etc/udev/hwdb.d" "$1/lib/udev/hwdb.d" "$1/usr/lib/udev/hwdb.d"
# fusos: só os do Brasil + UTC, como ARQUIVOS REAIS (no Buildroot "America" é link para
# "posix/America"; a 1ª versão desta limpeza quebrava o link e o relógio caía em UTC — 27/11).
# O fuso escolhido nas Configurações (chave "fuso") vira o /etc/localtime no boot (S05cartao).
Z="$1/usr/share/zoneinfo"
if [ -d "$Z" ]; then
  T=$(mktemp -d)
  for z in America/Sao_Paulo America/Manaus America/Rio_Branco America/Noronha UTC; do
    [ -e "$Z/$z" ] && mkdir -p "$T/$(dirname $z)" && cp -L "$Z/$z" "$T/$z"
  done
  cp "$Z/zone.tab" "$Z/iso3166.tab" "$T/" 2>/dev/null
  rm -rf "$Z"; mv "$T" "$Z"; chmod 755 "$Z" "$Z/America" 2>/dev/null
  ln -sf ../usr/share/zoneinfo/America/Sao_Paulo "$1/etc/localtime"
fi
# o Vim (loja) troca o /bin/vi do BusyBox pelo link dele e sai da imagem levando o link: devolve o vi do BusyBox
# (quem instalar o Vim pela loja usa "vim"), 29/11
[ -e "$1/bin/vi" ] || [ -L "$1/bin/vi" ] || ln -s busybox "$1/bin/vi"
# i2c-tools (loja) instala antes do BusyBox, que não sobrescreve: os i2c* da imagem eram os do i2c-tools e a libi2c
# sai com a loja → binários quebrados no sistema. Devolve os applets do BusyBox (02/12; lista igual a BUSYBOX_RELINK do loja.py)
for a in i2cget i2cset i2cdump i2cdetect i2ctransfer; do
  [ -e "$1/usr/lib/libi2c.so.0" ] || { rm -f "$1/usr/sbin/$a"; ln -s ../../bin/busybox "$1/usr/sbin/$a"; }
done
# atalhos que saíram do projeto mas ficaram no target (o Buildroot não apaga): Google (29/11, está nos favoritos)
rm -f "$1/usr/share/applications/google.desktop"
# módulos Python sem Python na imagem (22/12, virada): o xcb-proto instala o xcbgen (gerador de código do libxcb, 440 KB)
# em usr/lib/python3.*; só serve na compilação
[ -e "$1/usr/bin/python3" ] || rm -rf "$1"/usr/lib/python3.*
# no initramfs (FEL) o kernel vem separado: o /boot é só para a imagem do SD (ext2)
case "$1" in */cpio/*) rm -rf "$1/boot"; echo "post-fakeroot: /boot fora do initramfs" ;; esac
exit 0
