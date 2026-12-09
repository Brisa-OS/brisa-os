> **Hardware:** tablet Ainol Novo 7 Rainbow — Allwinner A13 (Cortex-A8, Mali-400), 512 MB de RAM, NAND de 4 GB, tela 800×480. Não serve para outros aparelhos.

**Versão instável** do Brisa OS: o build mais recente (**@BUILD@**, publicado em @DATA@). É substituída a cada build
publicado. Para uso diário, prefira a versão estável (*Latest*).

| Arquivo | Para quê |
|---|---|
| `zImage`, `sun5i-a13-ainol-novo7.dtb`, `rootfs.cpio.uboot` | kernel, device tree e sistema (roda da RAM) |
| `boot-fel.scr`, `u-boot-sunxi-with-spl.bin`, `sunxi-spl.bin` | boot pela USB (modo FEL) |
| `sdcard.img.gz` | imagem para microSD |
| `SHA256SUMS` | conferência |

Testar pela RAM, sem gravar nada: `scripts/04-fel-boot-linux.sh` (veja o README do repositório).
