#!/usr/bin/env bash
# 13-instala-sistema-nand.sh — instala o sistema na NAND pelo cabo (tablet rodando pelo FEL, sistema na RAM).
# Layout A/B (29/11): volumes UBI "sistema" (seletor de boot, 16 MiB, só BusyBox), "sistema-a" e "sistema-b"
# (300 MiB cada, as versões) e "dados" (o resto). Se a NAND ainda estiver no layout antigo ("sistema" = raiz
# de 512 MiB + "dados"), reestrutura UMA vez: os dados vão para a RAM do tablet e para o notebook
# (backups/tablet/dados-antes-ab-*.tar), os volumes são recriados e os dados voltam.
# Depois: instala o seletor, grava a imagem em sistema-a e deixa "a" ativo. As atualizações seguintes vêm
# pela rede (atualiza-sistema, no tablet).
#   L=build/linux-leve (padrão)
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
L="${L:-$PROJ/build/linux-${VERTENTE:-leve}}"
IP=$(cat "$PROJ/logs/ip-tablet.txt"); SSHO=(-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR)
CPIO="$L/rootfs.cpio.uboot"; INIT="$PROJ/buildroot-ext/board/ainol-novo7/seletor/init"
for f in "$CPIO" "$INIT"; do [ -f "$f" ] || { echo "falta $f"; exit 1; }; done
LOG="$PROJ/logs/13-instala-sistema-$(date +%Y%m%d-%H%M%S).log"; exec > >(tee "$LOG") 2>&1
# "cd /" antes de tudo: a sessão SSH começa em /root (= dados): o fuser -km /mnt/sd derrubava a própria
# sessão e nada saía do lugar (29/11)
t() { ssh "${SSHO[@]}" root@$IP "cd / && $*"; }
echo "== tablet $IP; imagem $CPIO ($(du -h "$CPIO" | cut -f1))"
t 'grep -q " / ubifs" /proc/mounts && { echo "ERRO: a raiz está na NAND; dê boot pelo FEL (sistema na RAM)"; exit 1; }; [ -e /dev/ubi0 ] || { echo "ERRO: UBI não anexado"; exit 1; }; echo ok'

# SO_SELETOR=1: só reinstala o seletor de boot (volume "sistema"); sistema-a/b e dados não são tocados
if [ -n "${SO_SELETOR:-}" ]; then
  scp -q "${SSHO[@]}" "$INIT" root@$IP:/tmp/seletor-init
  t 'set -e; S=/mnt/seletor-novo; umount $S 2>/dev/null || true; mkdir -p $S; mount -t ubifs ubi0:sistema $S
     cp /tmp/seletor-init $S/sbin/init; chmod 755 $S/sbin/init; rm -f $S/pendente
     grep -q brisa.kx $S/sbin/init && touch $S/kexec-ok; sync
     echo "seletor atualizado: ativo=$(cat $S/ativo)"; umount $S'
  exit 0
fi
echo "== 1. para a interface e libera /mnt/sd"
t '/etc/init.d/S99estacao stop >/dev/null 2>&1; killall xinit X Xorg lancador 2>/dev/null; sleep 2
   umount /root 2>/dev/null; fuser -km /mnt/sd 2>/dev/null; sleep 1; echo ok'

ANTIGO=$(t 'ubinfo -d 0 -N sistema-a >/dev/null 2>&1 && echo nao || echo sim')
if [ "$ANTIGO" = sim ]; then
  echo "== 2. layout antigo: salvando os dados (tablet: /tmp; notebook: backups/tablet/)"
  mkdir -p "$PROJ/backups/tablet"; B="$PROJ/backups/tablet/dados-antes-ab-$(date +%Y%m%d-%H%M).tar"
  t 'mountpoint -q /mnt/sd || mount -t ubifs ubi0:dados /mnt/sd; tar -cf /tmp/dados.tar -C /mnt/sd . && ls -la /tmp/dados.tar | awk "{print \$5}"'
  t 'cat /tmp/dados.tar' > "$B"; echo "   cópia no notebook: $B ($(du -h "$B" | cut -f1))"
  [ "$(t 'wc -c < /tmp/dados.tar')" = "$(stat -c %s "$B")" ] || { echo "ERRO: a cópia dos dados não confere"; exit 1; }
  echo "== 3. recriando os volumes: sistema (seletor) 16 MiB, sistema-a/b 300 MiB, dados (resto)"
  t 'set -e; umount /mnt/sd 2>/dev/null || true; umount /mnt/sistema 2>/dev/null || true
     ubirmvol /dev/ubi0 -N dados; ubirmvol /dev/ubi0 -N sistema
     ubimkvol /dev/ubi0 -N sistema -s 16MiB; ubimkvol /dev/ubi0 -N sistema-a -s 300MiB
     ubimkvol /dev/ubi0 -N sistema-b -s 300MiB; ubimkvol /dev/ubi0 -N dados -m
     ubinfo -a | grep -E "^Name|^Size" | paste - - '
  RESTAURA=1
else
  echo "== 2/3. layout A/B já existe"; RESTAURA=0
fi

echo "== 4. seletor de boot (volume sistema)"
scp -q "${SSHO[@]}" "$INIT" root@$IP:/tmp/seletor-init
t 'set -e; S=/mnt/seletor-novo; umount $S 2>/dev/null || true; V=$(ubinfo -d 0 -N sistema | sed -n "s/^Volume ID: *\([0-9]*\).*/\1/p")
   ubiupdatevol /dev/ubi0_$V -t; mkdir -p $S; mount -t ubifs ubi0:sistema $S
   mkdir -p $S/bin $S/sbin $S/lib $S/proc $S/dev $S/novo $S/mnt
   cp -a /bin/busybox $S/bin/; cp -aL /lib/libc.so.6 /lib/libresolv.so.2 /lib/ld-linux-armhf.so.3 $S/lib/
   for a in sh mount umount mkdir cat echo sleep grep chroot pivot_root sync rm; do ln -sf busybox $S/bin/$a; done
   cp /tmp/seletor-init $S/sbin/init; chmod 755 $S/sbin/init
   grep -q brisa.kx $S/sbin/init && touch $S/kexec-ok
   echo a > $S/ativo; rm -f $S/pendente; sync; du -sh $S | cut -f1; umount $S'

echo "== 5. sistema em sistema-a"
t 'set -e; D=/mnt/novo-sistema; umount $D 2>/dev/null || true; V=$(ubinfo -d 0 -N sistema-a | sed -n "s/^Volume ID: *\([0-9]*\).*/\1/p")
   ubiupdatevol /dev/ubi0_$V -t; mkdir -p $D; mount -t ubifs ubi0:sistema-a $D; echo montado'
tail -c +65 "$CPIO" | t 'cd /mnt/novo-sistema && gzip -dc | cpio -idmu 2>/dev/null; echo "extraído: $(du -sh /mnt/novo-sistema | cut -f1)"'
# kernel pela rede (19/12, docs/20): o sistema leva o próprio kernel em /boot; igual ao K0 = o seletor nem usa
scp -q "${SSHO[@]}" "$L/zImage" root@$IP:/tmp/sistema-zImage && scp -q "${SSHO[@]}" "$L/sun5i-a13-ainol-novo7.dtb" root@$IP:/tmp/sistema.dtb
t 'set -e; cd /mnt/novo-sistema; mkdir -p boot; mv /tmp/sistema-zImage boot/zImage; mv /tmp/sistema.dtb boot/sun5i-a13-ainol-novo7.dtb; echo "kernel em /boot: $(ls -la boot/zImage | tr -s " " | cut -d" " -f5) bytes"'
t 'set -e; cd /mnt/novo-sistema; mkdir -p proc sys dev tmp run mnt/sd mnt/cartao mnt/seletor root
   echo "$(cat etc/estacao-versao) ($(cat etc/estacao-build 2>/dev/null)) — instalada pelo cabo em $(date "+%d/%m/%Y %H:%M")" > etc/estacao-instalacao
   [ -e sbin/init ] || [ -L sbin/init ]; sync; cd /; umount /mnt/novo-sistema; echo ok'

if [ "$RESTAURA" = 1 ]; then
  echo "== 6. devolvendo os dados"
  t 'set -e; mkdir -p /mnt/sd; mount -t ubifs ubi0:dados /mnt/sd; tar -xf /tmp/dados.tar -C /mnt/sd; sync; df -h /mnt/sd | tail -1; ls /mnt/sd | tr "\n" " "; echo'
fi
echo "== OK. Próximo: gravar/manter o boot (14) e reset; o boot usa ubi0:sistema = seletor → sistema-a."
