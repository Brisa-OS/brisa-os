🇧🇷 Português · [🇺🇸 English](en/compatibility.md)

# Compatibilidade: o Brisa roda no meu tablet?

O Brisa foi feito e testado em **um** aparelho, o Ainol Novo 7 Rainbow (Allwinner A13). Mas quase tudo nele é
independente do hardware: a interface, a loja, os apps e os scripts de build. O que é deste tablet está em uma pasta
só (`buildroot-ext/board/ainol-novo7/`). Esta página reúne a nossa avaliação de **onde o Brisa tem mais chance de
rodar** e de quanto trabalho dá em cada caso.

> **Nada aqui foi testado fora do Ainol Novo 7 Rainbow.** São estimativas baseadas no suporte de cada processador
> no kernel Linux oficial (*mainline*), no U-Boot e no driver de GPU livre. Se você testar, abra uma *issue*
> contando o resultado: a lista vai crescer com isso.

## Como descobrir o processador do seu tablet

- No Android: apps como *CPU-Z* ou *AIDA64* mostram o SoC (ex.: "Allwinner A13", "sun5i", "RK3188").
- Abrindo o tablet: o nome está gravado no chip principal, e a placa costuma ter um código (o nosso: `SC3076N_V02`).
- Na [wiki do linux-sunxi](https://linux-sunxi.org/Category:Devices) há centenas de tablets Allwinner catalogados,
  com fotos da placa e o que já funciona.

## Níveis

| Nível | Significado |
|---|---|
| 🟢 **Quase pronto** | mesmo processador e mesma família de placa: trocar o DTS (tela, touch, botões) e testar |
| 🟡 **Fácil de adaptar** | processador com ótimo suporte no Linux oficial e GPU com driver livre; o trabalho é a placa |
| 🟠 **Possível, com trabalho** | suporte parcial no Linux oficial (GPU, energia ou Wi-Fi incompletos) |
| 🔴 **Difícil** | sem suporte no Linux oficial: só o kernel antigo do fabricante |

## Lista por processador

| Processador | Núcleos | GPU (driver livre) | Nível | Observações |
|---|---|---|---|---|
| **Allwinner A13** (sun5i) | 1× Cortex-A8 | Mali-400 MP1 (lima) | 🟢 | o nosso. Tablets "Q8" de 7" (800×480) têm DTS oficial (`sun5i-a13-q8-tablet`), que é a base do nosso |
| **Allwinner A10s / R8 / GR8** (sun5i) | 1× Cortex-A8 | Mali-400 MP1 (lima) | 🟢 | mesma família do A13; o A10s tem HDMI |
| **Allwinner A23** (sun8i) | 2× Cortex-A7 | Mali-400 MP2 (lima) | 🟡 | tablets "Q8" A23 têm DTS e U-Boot oficiais (`q8_a23_tablet_800x480`) |
| **Allwinner A33 / R16** (sun8i) | 4× Cortex-A7 | Mali-400 MP2 (lima) | 🟡 | idem (`q8_a33_tablet_800x480`, `..._1024x600`); talvez o melhor candidato depois do A13 |
| **Allwinner A10** (sun4i) | 1× Cortex-A8 | Mali-400 MP1 (lima) | 🟡 | muito bem suportado (ex.: Ainol Novo 7 Aurora) |
| **Allwinner A20** (sun7i) | 2× Cortex-A7 | Mali-400 MP2 (lima) | 🟡 | excelente suporte (placas Cubieboard, Banana Pi e tablets) |
| **Allwinner A64 / H3 / H5** | 4× Cortex-A53/A7 | Mali-400/450 (lima) | 🟡 | A64 em tablets e no PinePhone; o A64 é 64 bits (outro toolchain) |
| **Rockchip RK3288** | 4× Cortex-A17 | Mali-T760 (panfrost) | 🟡 | Chromebooks e tablets; bom suporte oficial |
| **Rockchip RK3066 / RK3188** | 2–4× Cortex-A9 | Mali-400 MP4 (lima) | 🟠 | suporte oficial parcial (energia, tela e Wi-Fi costumam dar trabalho) |
| **Amlogic S805 / S905** | 4× Cortex-A5/A53 | Mali-450 (lima) | 🟠 | mais comum em TV box do que em tablet; bom suporte da comunidade |
| **Intel Atom Bay Trail / Cherry Trail** (x86) | 2–4 | Intel HD (i915, Mesa) | 🟡 | tablets Windows de 8–10"; o kernel oficial suporta bem. Outra arquitetura: muda o *defconfig*, não o código |
| **Ingenic JZ4770** (MIPS) | 1 | Vivante GC860 | 🔴 | ex.: Ainol Novo 7 Paladin/Elf; suporte oficial só básico, sem GPU livre |
| **MediaTek MT65xx / MT81xx antigos** | 2–4 | PowerVR / Mali | 🔴 | quase nada no Linux oficial |
| **Spreadtrum / Unisoc, Actions, Telechips** | — | — | 🔴 | sem suporte oficial |

## Por que o Allwinner é o mais fácil

- **Não dá para "matar" o tablet:** todo Allwinner tem o modo **FEL** na ROM (USB). Mesmo com a memória interna
  apagada, dá para carregar U-Boot e Linux pelo cabo (`scripts/04-fel-boot-linux.sh`). Foi assim que o Brisa foi
  desenvolvido.
- **Boot pelo microSD antes da memória interna:** para testar, basta um cartão; o Android original fica intacto.
- **Comunidade linux-sunxi:** dez anos de documentação de placas, DRAM, telas e touch.
- **GPU Mali-400 com driver livre (lima)** no Mesa: a interface do Brisa usa aceleração por ela.

## Requisitos mínimos (estimativa)

| Item | Mínimo | Por quê |
|---|---|---|
| RAM | 256 MB (512 MB recomendados) | o sistema ocupa ~33 MB em RAM; o resto fica para os apps |
| CPU | ARM Cortex-A7/A8 de 1 GHz | é o que temos; tudo foi otimizado para ele (CPU em repouso ~3%) |
| Tela | 800×480 ou maior | a interface foi desenhada em 800×480; telas maiores funcionam, menores não foram pensadas |
| Toque | capacitivo (I2C) com driver no Linux oficial | Goodix, Silead (GSL1680, precisa do firmware do Android), FocalTech, Elan... |
| Armazenamento | microSD de 1 GB | a NAND interna só é usada no nosso caso (ver `docs/11-nand-interna.md`) |

## Próximo passo

Achou seu processador numa linha 🟢 ou 🟡? Veja o guia [Portar o Brisa para outro tablet](16-portar-para-outra-placa.md).
