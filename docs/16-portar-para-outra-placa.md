🇧🇷 Português · [🇺🇸 English](en/porting.md)

# Portar o Brisa para outro tablet

Este guia é para quem tem um tablet parado na gaveta e quer tentar o Brisa nele. Antes, veja em
[Compatibilidade](15-compatibilidade.md) se o processador dele é 🟢 ou 🟡.

## O que muda e o que fica

| Fica igual (independe do hardware) | Muda (é da placa) |
|---|---|
| interface: tela inicial, menu, painel, Configurações, teclado | **DTS** (*device tree*): tela, touch, botões, PMIC, Wi-Fi, bateria |
| loja de aplicativos e todos os apps | **U-Boot**: *defconfig* da placa (DRAM, tela no boot) |
| scripts de build (`03`) e de publicação | **kernel**: o *defconfig* da família (`sunxi`, `multi_v7`, `x86_64`...) e drivers |
| atualização A/B pela rede, vigias, energia | firmware do touch (alguns controladores) e do Wi-Fi |
| | calibração do touch e teclas (`LRADC` no nosso caso) |

Tudo o que é deste tablet fica em `buildroot-ext/board/ainol-novo7/` e em `buildroot-ext/configs/ainol_novo7_defconfig`.

## Caminho recomendado (Allwinner, boot pelo microSD)

Pule a memória interna (NAND/eMMC): **teste tudo pelo microSD**. O Android original continua lá, e tirar o cartão
volta tudo ao normal.

1. **Prepare o ambiente** (Linux x86_64, ~15 GB livres num disco local, não de rede):
   ```bash
   git clone https://github.com/Brisa-OS/brisa-os && cd brisa-os
   scripts/03-build-linux.sh    # baixa o Buildroot 2024.02.6 sozinho e compila a imagem do Ainol (1–3 h na 1ª vez)
   ```
   Compilar uma vez a imagem original confirma que o ambiente está certo antes de mexer na placa. A pasta de
   trabalho é `~/build/ainol-a13` (mude com `WORK=`).
2. **Copie a placa** e dê um nome novo:
   ```bash
   cp -r buildroot-ext/board/ainol-novo7 buildroot-ext/board/meu-tablet
   cp buildroot-ext/configs/ainol_novo7_defconfig buildroot-ext/configs/meu_tablet_defconfig
   ```
   No *defconfig* novo, troque `ainol-novo7` por `meu-tablet` nos caminhos.
3. **DTS:** procure no kernel um DTS próximo (`arch/arm/boot/dts/allwinner/`), por exemplo
   `sun8i-a33-q8-tablet.dts`, e ajuste a tela, o touch e os botões. Comece pelo DTS oficial **sem mudanças**: se a
   tela acender e o console aparecer, o resto é ajuste fino.
4. **U-Boot:** em `BR2_TARGET_UBOOT_BOARD_DEFCONFIG`, use o da sua placa (`ls configs/ | grep -i q8` no U-Boot). O
   parâmetro crítico é a **DRAM**: se o U-Boot não subir, compare com o `script.bin`/`sys_config.fex` do Android.
5. **Kernel:** o fragmento `linux.fragment` liga o que usamos (lima, sun4i-drm, touch, Wi-Fi); acrescente os drivers
   da sua placa.
6. **Imagem para o cartão:** o `genimage.cfg` já gera um `sdcard.img`. Grave com `dd` ou com o balenaEtcher e ligue
   o tablet com o cartão (os Allwinner tentam o microSD antes da memória interna).
7. **Sem tela?** Use o **FEL**: segure Volume + (ou o botão "uboot", varia) ao ligar com o cabo USB no computador, e
   carregue tudo pela RAM com `scripts/04-fel-boot-linux.sh`. É o jeito mais rápido de testar DTS e kernel.
8. **Console USB:** o Brisa sobe um console serial pela porta OTG (`/dev/ttyACM0` no computador): você vê o boot
   e tem um shell mesmo sem tela.

## Checklist do primeiro boot

- [ ] U-Boot sobe (mensagem no console ou o logo na tela)
- [ ] kernel sobe e o console USB aparece
- [ ] a tela acende com a resolução certa (`/sys/class/graphics/fb0/virtual_size`)
- [ ] o touch responde (`evtest`); depois, calibrar em Configurações → Toque
- [ ] Wi-Fi: o módulo aparece em `ip link`
- [ ] bateria e carga: `/sys/class/power_supply/`
- [ ] botões: `evtest` (volume e Home)

## Outras arquiteturas

O Buildroot compila para ARM 32/64 bits, x86 e MIPS. Para um tablet x86 (Intel Atom), por exemplo:

- comece de `configs/pc_x86_64_efi_defconfig` do Buildroot e junte o nosso `buildroot-ext` (`BR2_EXTERNAL`);
- copie do nosso *defconfig* as linhas de pacotes (`BR2_PACKAGE_*`), o overlay e os scripts `post-*`;
- troque o driver de GPU do Mesa (lima → iris/crocus) e o do Xorg;
- os apps do Brisa (C + cairo + Xlib) não precisam de mudança.

## Dicas do que aprendemos

- **Meça antes de mudar:** o diário (`docs/03-diagnostico-e-achados.md`) tem cada problema que tivemos, com causa e
  solução: DRAM, NAND, Wi-Fi que trava o USB, touch que deriva na borda, BusyBox...
- **A NAND é a parte mais difícil.** Deixe para o fim (ou nunca): o microSD é suficiente.
- Abra uma *issue* no [brisa-os](https://github.com/Brisa-OS/brisa-os/issues) contando seu tablet: ajudamos no que der.
