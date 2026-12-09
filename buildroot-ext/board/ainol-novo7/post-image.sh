#!/bin/sh
set -e
BOARD="$(dirname "$0")"
# boot.scr para teste via FEL
"$HOST_DIR/bin/mkimage" -A arm -O linux -T script -C none -d "$BOARD/boot-fel.cmd" "$BINARIES_DIR/boot-fel.scr"
exec support/scripts/genimage.sh -c "$BOARD/genimage.cfg"
