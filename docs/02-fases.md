# Plano de execução

Legenda: 🤖 = Claude do terminal executa sozinho · 🖐️ = etapa física do autor · ⚠️ = precisa de confirmação do autor

## Fase 0 — Identificação ✅ concluída (2026-11-23)
- PCB SC3076N_V02_12090800, PMIC AXP209, Wi-Fi MT7601UN e touch Silead GSL1680. Detalhes em `01-hardware.md`.

## Fase 1 — Contato via FEL
- 🖐️ Bateria carregada; ligar o USB OTG no PC. Sem SO na NAND, a placa deve cair sozinha em FEL. Se não cair, ligar segurando Vol+.
- 🤖 `lsusb` (esperado `1f3a:efe8`) e `sunxi-fel version` (esperado `0x1625`). Se precisar de udev/sudo, pedir ao autor ⚠️.
- 🤖 Backup: `sunxi-fel sid` e dump da SRAM → `backups/`.
- **Saída:** comunicação FEL estável.

## Fase 2 — Teste de DRAM (crítica)
- 🤖 Compilar U-Boot mainline com `q8_a13_tablet_defconfig` em `build/` (toolchain `arm-linux-gnueabihf`).
- 🤖 `sunxi-fel uboot u-boot-sunxi-with-spl.bin` e verificar `DRAM: 512 MiB`. Sem serial, usar `sunxi-fel` para ler/escrever e comparar um padrão na DRAM (modelo em `../iNET 97F Rev02`).
- **Saída:** DRAM OK. Se falhar, parar e registrar (foi o que encerrou a iNet-97F).

## Fase 3 — Trilha A: Linux leve no microSD (começar por aqui)
- 🤖 Buildroot: U-Boot (q8_a13), kernel mainline (`sunxi_defconfig` + `CONFIG_TOUCHSCREEN_SILEAD` + `CONFIG_MT7601U`), DT `sun5i-a13-q8-tablet` ajustado (GSL1680 no I2C, painel de 800×480), firmwares `mt7601u.bin` e `silead/gsl1680.fw`, rootfs mínimo com autologin e app inicial.
- 🤖 Firmware do touch: extrair do driver gslX680 de uma imagem A13 gsl1680 que funcione (ver `01-hardware.md`). Testar mais de um, se preciso.
- 🤖 Primeiro teste de kernel sem cartão: carregar kernel + DT + initramfs pela RAM via `sunxi-fel` (sem gravar nada).
- ⚠️🖐️ Gravar a imagem no microSD (confirmar `/dev/sdX` com `lsblk`), inserir e ligar.
- 🤖 Validar LCD, touch, Wi-Fi, USB host e áudio; tempo de boot; consumo de RAM.
- **Saída:** liga direto no Linux, sem interação.

## Fase 4 — Trilha B: Android na NAND
- 🤖 Pesquisar imagem pelo ID da placa **SC3076N_V02** (há uma publicada como "A13-SC3076N-V02-1209080 single camera 7-inch") e também pela do Novo 7 Rainbow / Cherry Mobile Fusion Air. Conferir hash e verificar no `script.bin`/`sys_config.fex` da imagem: driver de touch, Wi-Fi MT7601 e LCD de 800×480. Avaliar as genéricas do NAS só como plano B.
- 🤖 Definir o método de gravação no Linux: PhoenixSuit numa VM Windows com USB passthrough, ou PhoenixCard para gerar um microSD de "gravação automática". Documentar em `docs/`.
- ⚠️🖐️ Gravar a NAND. Depois: debloat e Headunit Revived.
- **Saída:** liga direto no Android sem microSD.

## Fase 5 — Trilha C: dual boot
- 🤖 Validar: com microSD → Linux; sem microSD → Android. Os dois sem interação.

## Fase 6 — Integração com a moto
- Android Auto (Headunit Revived ou OpenAuto), alimentação 12 V e montagem na carcaça.
