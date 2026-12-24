🇧🇷 Português · [🇺🇸 English](GUIDE.en.md)

# Guia do Brisa OS

Tudo o que é preciso para entender o hardware, saber se o Brisa roda no seu tablet, portá-lo e escrever apps. O README tem a instalação e o build.

1. [Hardware](#hardware)
2. [Compatibilidade](#compatibilidade)
3. [Portar para outro tablet](#portar-para-outro-tablet)
4. [NAND interna](#nand-interna)
5. [Criar um app](#criar-um-app)
6. [Idiomas](#idiomas)

## Hardware

O Brisa OS foi feito e testado neste aparelho. Em outro hardware mudam o DTS, o U-Boot, os drivers e a calibração do touch; a interface, a loja e os apps não dependem dele.

| Item | Peça |
|---|---|
| Tablet | **Ainol Novo 7 Rainbow** (7"), placa-mãe genérica **SC3076N_V02** (revisão V02, 2012; usada por várias marcas) |
| SoC | **Allwinner A13** (sun5i): 1 núcleo **ARM Cortex-A8** a 1 GHz, GPU **Mali-400 MP1** (Mesa/lima) |
| PMIC | X-Powers **AXP209** |
| RAM | **512 MB** DDR3 (2× SK Hynix H5TQ2G83EFR, barramento de 16 bits) |
| Armazenamento | NAND **Hynix H27UBG8T2BTR** de 4 GB (MLC, usada em modo SLC = ~2 GB) + microSD |
| Tela | LCD RGB de 7", **800×480**, backlight de LEDs |
| Touch | capacitivo, sensor LT70020A1 com controlador **Silead GSL1680** (I2C) |
| Wi-Fi | **Realtek RTL8188EUS** (USB, 802.11n; trocado pelo autor, driver `rtl8xxxu`). Original: MediaTek MT7601U |
| Bateria | 3,7 V, 2300 mAh |
| Botões | Liga, Volume −/+, Home (LRADC) |
| Conectores | micro-USB OTG (também usado no modo FEL para gravação), microSD, carregador DC, fone |

## Compatibilidade
O Brisa foi feito e testado em **um** aparelho, o Ainol Novo 7 Rainbow (Allwinner A13). Mas quase tudo nele é
independente do hardware: a interface, a loja, os apps e os scripts de build. O que é deste tablet está em uma pasta
só (`buildroot-ext/board/ainol-novo7/`). Esta página reúne a nossa avaliação de **onde o Brisa tem mais chance de
rodar** e de quanto trabalho dá em cada caso.

> **Nada aqui foi testado fora do Ainol Novo 7 Rainbow.** São estimativas baseadas no suporte de cada processador
> no kernel Linux oficial (*mainline*), no U-Boot e no driver de GPU livre. Se você testar, abra uma *issue*
> contando o resultado: a lista vai crescer com isso.

### Como descobrir o processador do seu tablet

- No Android: apps como *CPU-Z* ou *AIDA64* mostram o SoC (ex.: "Allwinner A13", "sun5i", "RK3188").
- Abrindo o tablet: o nome está gravado no chip principal, e a placa costuma ter um código (o nosso: `SC3076N_V02`).
- Na [wiki do linux-sunxi](https://linux-sunxi.org/Category:Devices) há centenas de tablets Allwinner catalogados,
  com fotos da placa e o que já funciona.

### Níveis

| Nível | Significado |
|---|---|
| 🟢 **Quase pronto** | mesmo processador e mesma família de placa: trocar o DTS (tela, touch, botões) e testar |
| 🟡 **Fácil de adaptar** | processador com ótimo suporte no Linux oficial e GPU com driver livre; o trabalho é a placa |
| 🟠 **Possível, com trabalho** | suporte parcial no Linux oficial (GPU, energia ou Wi-Fi incompletos) |
| 🔴 **Difícil** | sem suporte no Linux oficial: só o kernel antigo do fabricante |

### Lista por processador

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

### Por que o Allwinner é o mais fácil

- **Não dá para "matar" o tablet:** todo Allwinner tem o modo **FEL** na ROM (USB). Mesmo com a memória interna
  apagada, dá para carregar U-Boot e Linux pelo cabo (`scripts/04-fel-boot-linux.sh`). Foi assim que o Brisa foi
  desenvolvido.
- **Boot pelo microSD antes da memória interna:** para testar, basta um cartão; o Android original fica intacto.
- **Comunidade linux-sunxi:** dez anos de documentação de placas, DRAM, telas e touch.
- **GPU Mali-400 com driver livre (lima)** no Mesa: a interface do Brisa usa aceleração por ela.

### Requisitos mínimos (estimativa)

| Item | Mínimo | Por quê |
|---|---|---|
| RAM | 256 MB (512 MB recomendados) | o sistema ocupa ~33 MB em RAM; o resto fica para os apps |
| CPU | ARM Cortex-A7/A8 de 1 GHz | é o que temos; tudo foi otimizado para ele (CPU em repouso ~3%) |
| Tela | 800×480 ou maior | a interface foi desenhada em 800×480; telas maiores funcionam, menores não foram pensadas |
| Toque | capacitivo (I2C) com driver no Linux oficial | Goodix, Silead (GSL1680, precisa do firmware do Android), FocalTech, Elan... |
| Armazenamento | microSD de 1 GB | a NAND interna só é usada no nosso caso (ver [NAND interna](#nand-interna)) |

### Próximo passo

Achou seu processador numa linha 🟢 ou 🟡? Veja o guia [Portar o Brisa para outro tablet](#portar-para-outro-tablet).

## Portar para outro tablet
Este guia é para quem tem um tablet parado na gaveta e quer tentar o Brisa nele. Antes, veja em
[Compatibilidade](#compatibilidade) se o processador dele é 🟢 ou 🟡.

### O que muda e o que fica

| Fica igual (independe do hardware) | Muda (é da placa) |
|---|---|
| interface: tela inicial, menu, painel, Configurações, teclado | **DTS** (*device tree*): tela, touch, botões, PMIC, Wi-Fi, bateria |
| loja de aplicativos e todos os apps | **U-Boot**: *defconfig* da placa (DRAM, tela no boot) |
| scripts de build (`03`) e de publicação | **kernel**: o *defconfig* da família (`sunxi`, `multi_v7`, `x86_64`...) e drivers |
| atualização A/B pela rede, vigias, energia | firmware do touch (alguns controladores) e do Wi-Fi |
| | calibração do touch e teclas (`LRADC` no nosso caso) |

Tudo o que é deste tablet fica em `buildroot-ext/board/ainol-novo7/` e em `buildroot-ext/configs/ainol_novo7_defconfig`.

### Caminho recomendado (Allwinner, boot pelo microSD)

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

### Checklist do primeiro boot

- [ ] U-Boot sobe (mensagem no console ou o logo na tela)
- [ ] kernel sobe e o console USB aparece
- [ ] a tela acende com a resolução certa (`/sys/class/graphics/fb0/virtual_size`)
- [ ] o touch responde (`evtest`); depois, calibrar em Configurações → Toque
- [ ] Wi-Fi: o módulo aparece em `ip link`
- [ ] bateria e carga: `/sys/class/power_supply/`
- [ ] botões: `evtest` (volume e Home)

### Outras arquiteturas

O Buildroot compila para ARM 32/64 bits, x86 e MIPS. Para um tablet x86 (Intel Atom), por exemplo:

- comece de `configs/pc_x86_64_efi_defconfig` do Buildroot e junte o nosso `buildroot-ext` (`BR2_EXTERNAL`);
- copie do nosso *defconfig* as linhas de pacotes (`BR2_PACKAGE_*`), o overlay e os scripts `post-*`;
- troque o driver de GPU do Mesa (lima → iris/crocus) e o do Xorg;
- os apps do Brisa (C + cairo + Xlib) não precisam de mudança.

### Dicas do que aprendemos

- **Meça antes de mudar:** o [CHANGELOG](CHANGELOG.md) resume cada problema que tivemos, com causa e
  solução: DRAM, NAND, Wi-Fi que trava o USB, touch que deriva na borda, BusyBox...
- **A NAND é a parte mais difícil.** Deixe para o fim (ou nunca): o microSD é suficiente.
- Abra uma *issue* no [brisa-os](https://github.com/Brisa-OS/brisa-os/issues) contando seu tablet: ajudamos no que der.

## NAND interna

O sistema roda da memória interna (NAND Hynix H27UBG8T2BTR, 4 GB MLC), sem microSD:

- **Modo SLC:** a NAND MLC é usada só na página "rápida" de cada par (~2 GB úteis, muito mais confiável). O kernel precisa do
  esquema de pares da família Hynix BTR (patch em `patches/linux/`).
- **Boot:** SPL, U-Boot e kernel ficam fora do UBI (o U-Boot 2024.10 não entende o modo SLC). Cada parte é gravada em
  **blocos cheios**, preenchidos até o fim: a última página de um bloco MLC incompleto apodrece em dias.
- **UBI:** volumes `sistema` (seletor de boot), `sistema-a` e `sistema-b` (atualização A/B com volta automática) e `dados`.
- **Gravação:** só pelo modo FEL (cabo USB), com os scripts `13` (sistema), `14` (boot, lê de volta e compara) e `15` (tudo).
- **Atualização:** pela rede, no slot que não está em uso; kernel novo entra por `kexec`, sem cabo.

## Criar um app

Os apps nativos são C + cairo + Xlib, com a biblioteca comum [brisa-base](https://github.com/Brisa-OS/brisa-base) (`estacao.h`):

- **Toque primeiro:** alvos de pelo menos 44 px (a zona de toque é maior que o desenho), tela cheia, nada que dependa de
  mouse ou teclado físico; o campo em edição fica sempre acima do teclado na tela.
- **Instância única:** tocar de novo no ícone traz a janela para a frente (`est_unico`); visualizadores trocam o arquivo.
- **Leve:** sem processos em laço; em repouso o app não acorda a CPU. Medir CPU e forks antes de publicar.
- **GPU (lima):** app GL desmonta tudo antes de sair (`glFinish`, texturas, renderer e janela); sair sem isso trava o próximo app GL.
- **Senhas:** nunca gravadas em disco; use o cofre do [brisa-senhas](https://github.com/Brisa-OS/brisa-senhas).
- **Teste automático:** cada app traz um teste que roda no tablet sem ninguém tocando (toque virtual pelo `uinput`,
  `xdotool`, `captura`) e escreve PASSOU/FALHOU por passo.
- **Loja:** o app vira uma receita em `buildroot-ext/loja/receitas/<id>.receita` (campos `PACOTE`, `REV`, `JANELA`, `UNICO`...);
  veja o guia "crie a sua loja" no [brisa-loja](https://github.com/Brisa-OS/brisa-loja).

## Idiomas

Português é a língua principal; o inglês é opção (Configurações → Tela → Idioma), trocada ao vivo, sem reiniciar.

- **C:** `idioma.h` (no brisa-base). O texto em português é a chave: `_("Memória")`. Em português não há catálogo (custo zero).
- **Shell:** `idioma.sh`, com `t_var VAR "Texto"` (só builtins, sem processo).
- **Catálogo:** um por programa, em `package/<app>/idiomas/en.txt` (linhas `português = inglês`); cada repositório leva a sua tradução.
- **Loja:** `NOME_en` e `DESCRICAO_en` na receita.
- Traduções novas são bem-vindas: veja o [CONTRIBUTING](CONTRIBUTING.md).
