#!/bin/sh
# a6-compila-arm.sh — compila no servidor, com a toolchain do Buildroot, os binários de teste do Brisa Backup 3.0 e do
# Sobre 3.0 (A6, 23/12/2026) e traz para logs/a6-arm/, para rodar de /tmp no tablet (Fluxo 1: iterar ao vivo).
set -e
PROJ="$(cd "$(dirname "$0")/.." && pwd)"; PKG="$PROJ/buildroot-ext/package"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-a6; O=/srv/build/br-out-weston
rsync -a --delete "$PKG/comum" "$PKG/sobre" "$PKG/backup-nas" "$SRV:$R/"
ssh "$SRV" "set -e; cd $R; mkdir -p arm; export PATH=$O/host/bin:\$PATH PKG_CONFIG_SYSROOT_DIR=$O/staging PKG_CONFIG_LIBDIR=$O/staging/usr/lib/pkgconfig:$O/staging/usr/share/pkgconfig
CC=arm-linux-gcc; F='-std=gnu99 -O2 -Wall -Wno-format-truncation -Icomum'; PC=\$O/host/bin/pkg-config; PC=pkg-config
\$CC \$F -o arm/backup-nas backup-nas/src/backup-nas.c \$(\$PC --cflags --libs cairo cairo-xlib x11) -lm
\$CC \$F -Wno-unused-function -o arm/backup-nas-teste backup-nas/src/backup-nas-teste.c \$(\$PC --cflags --libs cairo x11 xtst xi) -lm
cp backup-nas/src/backup-nas-motor arm/
\$CC \$F -o arm/sobre sobre/src/sobre.c \$(\$PC --cflags --libs cairo cairo-xlib x11) -lm
\$CC \$F -o arm/sobre-gpu sobre/src/sobre-gpu.c \$(\$PC --cflags --libs egl glesv2 x11) -lm
\$CC \$F -Wno-unused-function -o arm/sobre-teste sobre/src/sobre-teste.c \$(\$PC --cflags --libs cairo x11 xtst xi) -lm
file arm/sobre-gpu | cut -c1-80"
mkdir -p "$PROJ/logs/a6-arm"; scp -q "$SRV:$R/arm/*" "$PROJ/logs/a6-arm/"; ls -la "$PROJ/logs/a6-arm"
