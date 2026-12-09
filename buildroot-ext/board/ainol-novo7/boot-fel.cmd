# Usado só no teste via FEL (kernel/dtb/initramfs já carregados na RAM pelo sunxi-fel)
setenv bootargs console=ttyS1,115200 console=ttyGS0,115200 console=tty1 loglevel=7 fw_devlink=permissive cma=48M
bootz 0x42000000 0x43300000 0x43000000
