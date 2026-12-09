# Raiz na NAND (fase 3b, 28/11): o FEL carrega só kernel + DTB; o sistema vem do volume UBI "sistema"
# (instalado por scripts/13-instala-sistema-nand.sh). Sem initramfs: ~33 MB a mais de RAM livre.
setenv bootargs console=ttyS1,115200 console=ttyGS0,115200 console=tty1 loglevel=7 fw_devlink=permissive cma=48M ubi.mtd=ubi root=ubi0:sistema rootfstype=ubifs rw rootwait
bootz 0x42000000 - 0x43000000
