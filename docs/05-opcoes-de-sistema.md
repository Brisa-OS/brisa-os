# Opções de sistema e estratégia de dual boot

Restrições da placa: A13 Cortex-A8 single-core, **512 MB de RAM**, NAND **MLC** de 4 GB e LCD de 800×480.

## Comparativo

| Opção | Peso | Prós | Contras |
|---|---|---|---|
| **L1. Buildroot + kernel mainline** (no microSD) | Muito leve (rootfs de ~20–60 MB, boot em segundos) | Build 100% reproduzível e sem interação; dá para iniciar direto um app (kiosk); só sobe o que é necessário | Tudo é montado à mão (Wi-Fi, touch, áudio); sem gerenciador de pacotes |
| **L2. Alpine Linux armhf** (no microSD) | Leve (~100 MB) | Tem gerenciador de pacotes (apk); boa base para OpenAuto e testes | É preciso integrar o kernel mainline e o DT manualmente |
| **L3. Debian armhf mínimo (debootstrap)** | Médio (~300 MB+) | Mais pacotes e documentação | Pesado para 512 MB com interface gráfica |
| **A1. Android 4.1/4.2 do Novo 7 Rainbow** (na NAND) | Médio | Tudo funciona (touch, Wi-Fi, GPU); roda o Headunit Revived (Android Auto) | Kernel 3.0 BSP antigo; gravação via ferramentas da Allwinner (Windows); depende de achar a imagem certa |
| **A2. Android 4.x genérico A13 (Q8)** | Médio | Já existe no NAS | O touch de 30 pinos provavelmente não funciona (as imagens Q8 usam GSL1680); risco de tela errada |

Não recomendado: Armbian (A13 descontinuado há anos) e Linux na NAND (o suporte mainline a NAND MLC sunxi não é confiável).

## Dual boot — estratégia recomendada (trilha C)

A BROM do A13 tenta **primeiro o microSD** e depois a NAND. Isso dá um dual boot sem bootloader de menu e sem risco:
- **Com microSD inserido:** inicia Linux (L1 ou L2) com U-Boot mainline no próprio cartão.
- **Sem microSD:** inicia o Android (A1) da NAND.
- Não tem interação humana: a escolha é física, pela presença do cartão. Os dois sistemas sobem direto para a tela final.
- O U-Boot mainline não lê o layout NAND do Android BSP da Allwinner, então um menu único dentro do U-Boot **não é viável**. Não perder tempo com isso.

## Pontos a confirmar na execução

- **Controlador do touch:** ✅ Silead GSL1680. Linux: driver `silead` mainline. Android: driver gslX680 das imagens Q8. **Nos dois casos é preciso o firmware específico do painel**; essa é a principal incógnita do projeto.
- **Painel:** o DT `sun5i-a13-q8-tablet.dts` usa painel RGB de 800×480. Confirmar timing e backlight.
- **Wi-Fi:** ✅ MediaTek MT7601UN (USB). Linux: `mt7601u` mainline + firmware `mt7601u.bin`. Android: a imagem precisa ter o driver MT7601.
- **PMIC:** ✅ AXP209 confirmado (igual ao DT do Q8).
