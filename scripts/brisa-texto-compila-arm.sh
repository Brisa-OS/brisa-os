#!/bin/sh
# brisa-texto-compila-arm.sh — compila no servidor (toolchain do Buildroot) o brisa-texto e o brisa-texto-teste e traz para
# logs/brisa-texto-arm/, para rodar de /tmp no tablet (Fluxo 1: iterar ao vivo). 25/12/2026.
set -e
PROJ="$(cd "$(dirname "$0")/.." && pwd)"; PKG="$PROJ/buildroot-ext/package"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-texto-vivo; O=/srv/build/br-out-weston
rsync -a --delete "$PKG/comum" "$PKG/brisa-texto" "$SRV:$R/"
ssh "$SRV" "set -e; cd $R; mkdir -p arm; export PATH=$O/host/bin:\$PATH PKG_CONFIG_SYSROOT_DIR=$O/staging PKG_CONFIG_LIBDIR=$O/staging/usr/lib/pkgconfig:$O/staging/usr/share/pkgconfig
CC=arm-linux-gcc; F='-std=gnu99 -O2 -Wall -Wno-format-truncation -Icomum'; S=brisa-texto/src
\$CC \$F -o arm/brisa-texto \$S/brisa-texto.c \$(pkg-config --cflags --libs cairo cairo-xlib x11 xfixes xtst xext xi) -lm
\$CC \$F -o arm/brisa-texto-teste \$S/brisa-texto-teste.c \$(pkg-config --cflags --libs cairo cairo-xlib x11 xtst xi) -lm"
mkdir -p "$PROJ/logs/brisa-texto-arm"; scp -q "$SRV:$R/arm/*" "$PROJ/logs/brisa-texto-arm/"; ls -la "$PROJ/logs/brisa-texto-arm"
