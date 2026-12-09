#!/usr/bin/env bash
# Grava build/linux/sdcard.img num microSD e confere. APAGA O CARTÃO.
# Uso (como root): sudo scripts/08-gravar-microsd.sh /dev/sdX [--wifi arquivo.conf]
#   --wifi: copia o arquivo para /etc/wpa_supplicant.conf do cartão (modo 600) e não guarda cópia
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
IMG="$PROJ/build/linux/sdcard.img"
DEV="${1:-}"; WIFI=""
[ "${2:-}" = "--wifi" ] && WIFI="${3:-}"
[ -z "$WIFI" ] || [ -f "$WIFI" ] || { echo "arquivo de Wi-Fi não encontrado: $WIFI"; exit 1; }
[ "$(id -u)" = 0 ] || { echo "rode com sudo"; exit 1; }
[[ "$DEV" =~ ^/dev/sd[a-z]$|^/dev/mmcblk[0-9]$ ]] || { echo "dispositivo inválido: '$DEV' (ex.: /dev/sdb)"; exit 1; }
[ -b "$DEV" ] || { echo "$DEV não existe"; exit 1; }
[ -f "$IMG" ] || { echo "falta $IMG (rode scripts/03-build-linux.sh)"; exit 1; }
n=$(basename "$DEV")
rm=$(cat /sys/block/$n/removable); tran=$(lsblk -dno TRAN "$DEV"); sz=$(lsblk -bdno SIZE "$DEV")
[ "$rm" = 1 ] || [ "$tran" = usb ] || [ "$tran" = mmc ] || { echo "RECUSADO: $DEV não é removível/USB/MMC"; exit 1; }
[ "$sz" -lt $((64*1024**3)) ] || { echo "RECUSADO: $DEV tem mais de 64 GB"; exit 1; }
findmnt -rno SOURCE | grep -q "^$DEV" && grep -qE " (/|/boot|/home) " <(findmnt -rno SOURCE,TARGET | grep "^$DEV") && { echo "RECUSADO: partição do sistema"; exit 1; }
lsblk -o NAME,SIZE,TRAN,MODEL "$DEV"
echo ">> Gravando $(basename "$IMG") ($(du -h "$IMG" | cut -f1)) em $DEV"
for p in $(lsblk -lnpo NAME "$DEV" | tail -n +2); do umount "$p" 2>/dev/null || true; done
wipefs -a -q "$DEV" || true
dd if="$IMG" of="$DEV" bs=4M conv=fsync status=progress
sync
echo ">> Conferindo"
echo 3 > /proc/sys/vm/drop_caches
if cmp -n "$(stat -c %s "$IMG")" "$IMG" "$DEV"; then echo ">> OK: gravação idêntica à imagem"; else echo ">> ERRO: conteúdo difere"; exit 2; fi
partprobe "$DEV" 2>/dev/null || true
if [ -n "$WIFI" ]; then
  sleep 2; P1=$(lsblk -lnpo NAME "$DEV" | sed -n 2p)
  M=$(mktemp -d); mount "$P1" "$M" && install -m 600 -o 0 -g 0 "$WIFI" "$M/etc/wpa_supplicant.conf" && sync && umount "$M" \
    && echo ">> Wi-Fi configurado no cartão (/etc/wpa_supplicant.conf)" || echo ">> ERRO ao gravar config de Wi-Fi"
  rmdir "$M"
fi
lsblk -o NAME,SIZE,FSTYPE "$DEV"
echo ">> Pronto. Remova o cartão, coloque no tablet e ligue."
