🇧🇷 Português · [🇺🇸 English](README.en.md)

# Brisa OS

**Um sistema Linux leve, feito para o dedo, para dar vida nova a tablets parados na gaveta.**

O Brisa transforma um tablet Android antigo num "PDA moderno": arquivos, música, vídeo, calendário, relógio,
navegador, leitor de PDF, terminal, SSH, área remota e jogos leves, com o processamento pesado num servidor de casa.
Nasceu num **Ainol Novo 7 Rainbow** de 2012 (Allwinner A13, 1 núcleo, 512 MB de RAM), que o Android já não
aguentava, e hoje fica com 3% de CPU em repouso e se atualiza sozinho pela rede.

<!-- capturas: docs/imagens/ (tiradas no tablet com o comando "captura") -->
| Tela inicial | Aplicativos |
|---|---|
| ![Tela inicial](docs/imagens/inicio.png) | ![Aplicativos](docs/imagens/menu.png) |
| **Loja** | **Jogos com controle virtual** |
| ![Loja](docs/imagens/loja.png) | ![DOOM com o controle virtual](docs/imagens/jogos.png) |
| **Emuladores com botões na tela (multitoque)** | **Backup no NAS** |
| ![µCity (Game Boy) com os botões na tela](docs/imagens/emuladores.png) | ![Backup no NAS](docs/imagens/backup.png) |

## Por que o Brisa

- **Leve de verdade:** o sistema inteiro roda da RAM (~33 MB). Cada escolha começa pela opção mais leve.
- **Feito para toque:** alvos grandes, apps em tela cheia, teclado virtual próprio, toque longo para
  copiar e colar. Nada depende de mouse.
- **Não quebra:** atualização A/B pela rede, com volta automática se a versão nova não subir; vigias para o Wi-Fi, a
  tela e a área de boot; guarda da bateria.
- **Loja de aplicativos própria:** 60+ apps compilados junto com o sistema, mas fora da imagem: você instala
  só o que usa. E qualquer um pode [criar a sua loja](https://github.com/Brisa-OS/brisa-loja).
- **Jogos leves de verdade:** emuladores (Atari, NES, SNES, Game Boy, GBA, Mega Drive, PC Engine) e jogos como
  Quake, Wolfenstein 3D e Cave Story com botões desenhados pela GPU e multitoque; um controle virtual próprio, com
  joystick e sensibilidade, para os jogos que não têm controle de toque.
- **Seus dados seguros:** backup no NAS (SMB, SFTP ou WebDAV) escolhendo o que copiar, com os últimos 5 guardados.
- **Aberto:** todo o código, o diário de cada problema resolvido e as imagens prontas estão aqui.

## Funciona no meu tablet?

Testado só no Ainol Novo 7 Rainbow, mas quase tudo independe do hardware. Montamos uma lista com os processadores
mais fáceis de adaptar (outros Allwinner A13/A23/A33/A10/A20, Rockchip, Amlogic, Intel Atom...):

- **[Compatibilidade: o Brisa roda no meu tablet?](docs/15-compatibilidade.md)**
- **[Portar o Brisa para outro tablet](docs/16-portar-para-outra-placa.md)**

Testou em outro aparelho? Conte numa [*issue*](https://github.com/Brisa-OS/brisa-os/issues): a lista cresce com isso.

## Hardware

O Brisa OS foi feito e testado em **um aparelho específico**. Em outro hardware precisa de adaptação (DTS, U-Boot,
drivers e calibração do touch são deste tablet), mas a interface, a loja e os apps independem dele: veja
[quais tablets têm mais chance](https://github.com/Brisa-OS/brisa-os/blob/main/docs/15-compatibilidade.md) e
[como portar](https://github.com/Brisa-OS/brisa-os/blob/main/docs/16-portar-para-outra-placa.md).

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

Detalhes, fotos da placa e o diário da engenharia reversa: [`docs/01-hardware.md`](https://github.com/Brisa-OS/brisa-os/blob/main/docs/01-hardware.md).

## Baixar

Na página [Releases](https://github.com/Brisa-OS/brisa-os/releases) ficam sempre duas versões:

| Versão | Para quem |
|---|---|
| **Estável** (marcada como *Latest*) | uso diário: a última versão aprovada depois de dias de uso |
| **Instável** (`instavel`) | quem quer testar o mais novo; substituída a cada build |

Cada versão traz o kernel, o DTB, o sistema (`rootfs.cpio.uboot`), o U-Boot e o `SHA256SUMS`. As fontes de
todos os pacotes de terceiros estão na release [`fontes`](https://github.com/Brisa-OS/brisa-os/releases/tag/fontes).

## Compilar

```bash
git clone https://github.com/Brisa-OS/brisa-os && cd brisa-os
scripts/03-build-linux.sh          # baixa o Buildroot 2024.02.6 e gera imagem + pacotes da loja
scripts/04-fel-boot-linux.sh 5     # testa pela RAM, com o tablet em modo FEL (cabo USB), sem gravar nada
```

Precisa de um Linux x86_64 com ~15 GB livres num disco local. Gravar na NAND (`scripts/13`, `14`, `15`) **apaga o
Android original**: leia `docs/11-nand-interna.md` antes.

## Programas do Brisa

Cada programa nosso tem repositório próprio (cópia sincronizada daqui), para quem quer estudar ou reaproveitar só ele:

| Programa | Repositório | | Programa | Repositório |
|---|---|---|---|---|
| Brisa Base (biblioteca comum) | [`brisa-base`](https://github.com/Brisa-OS/brisa-base) | | Brisa Relógio | [`brisa-relogio`](https://github.com/Brisa-OS/brisa-relogio) |
| Brisa Início (tela inicial) | [`brisa-inicio`](https://github.com/Brisa-OS/brisa-inicio) | | Brisa Controle (jogos) | [`brisa-controle`](https://github.com/Brisa-OS/brisa-controle) |
| Brisa Menu | [`brisa-menu`](https://github.com/Brisa-OS/brisa-menu) | | Brisa Ponte (área remota) | [`brisa-ponte`](https://github.com/Brisa-OS/brisa-ponte) |
| Brisa Alternador | [`brisa-alternador`](https://github.com/Brisa-OS/brisa-alternador) | | Brisa Painel | [`brisa-painel`](https://github.com/Brisa-OS/brisa-painel) |
| Brisa Configurações | [`brisa-configuracoes`](https://github.com/Brisa-OS/brisa-configuracoes) | | Brisa VPN | [`brisa-vpn`](https://github.com/Brisa-OS/brisa-vpn) |
| Brisa Loja | [`brisa-loja`](https://github.com/Brisa-OS/brisa-loja) | | Brisa Wi-Fi | [`brisa-wifi`](https://github.com/Brisa-OS/brisa-wifi) |
| Brisa Arquivos | [`brisa-arquivos`](https://github.com/Brisa-OS/brisa-arquivos) | | Brisa Sobre | [`brisa-sobre`](https://github.com/Brisa-OS/brisa-sobre) |
| Brisa Armazenamento | [`brisa-armazenamento`](https://github.com/Brisa-OS/brisa-armazenamento) | | Brisa Captura | [`brisa-captura`](https://github.com/Brisa-OS/brisa-captura) |
| Brisa Galeria | [`brisa-galeria`](https://github.com/Brisa-OS/brisa-galeria) | | Brisa Copiar e Colar | [`brisa-copiar-colar`](https://github.com/Brisa-OS/brisa-copiar-colar) |
| Brisa Música | [`brisa-musica`](https://github.com/Brisa-OS/brisa-musica) | | Brisa Botões | [`brisa-botoes`](https://github.com/Brisa-OS/brisa-botoes) |
| Brisa Vídeos | [`brisa-videos`](https://github.com/Brisa-OS/brisa-videos) | | Brisa Energia | [`brisa-energia`](https://github.com/Brisa-OS/brisa-energia) |
| Brisa Calculadora | [`brisa-calculadora`](https://github.com/Brisa-OS/brisa-calculadora) | | Brisa Toque | [`brisa-toque`](https://github.com/Brisa-OS/brisa-toque) |
| Brisa Calendário | [`brisa-calendario`](https://github.com/Brisa-OS/brisa-calendario) | | Brisa Teclado | [`brisa-teclado`](https://github.com/Brisa-OS/brisa-teclado) |

## Por dentro

- **Base:** Buildroot 2024.02, kernel 6.12, Xorg + Matchbox, GPU Mali-400 pelo Mesa/lima.
- **Interface:** C + cairo + Xlib, sem toolkit (cada app tem poucas centenas de KB).
- **Sistema na NAND interna** (UBI em modo SLC, com patch para a NAND Hynix) e seletor de boot A/B.

| Pasta | O que é |
|---|---|
| `buildroot-ext/` | BR2_EXTERNAL: placa (DTS, defconfig, overlay), seletor A/B, pacotes próprios, receitas da loja |
| `scripts/` | build (`03`), boot pelo FEL (`04`), gravação na NAND (`12`–`15`), publicação (`16`, `17`), `loja.py` |
| `patches/` | patches do U-Boot e do kernel |
| `docs/` | o diário completo do projeto: hardware, decisões, testes e lições aprendidas (em português) |
| `CLAUDE.md` | instruções e estado do projeto (o desenvolvimento é feito com o Claude Code) |

Para entender o projeto, comece por `docs/09-estado-do-projeto.md` e `docs/01-hardware.md`.

## Autores

Criado em parceria por **Alan Grossi** e **Claude** (Anthropic), em 2026: o Alan define o produto, monta e testa o
hardware e aprova cada versão; o Claude, pelo Claude Code, escreve o código, os scripts de build e a documentação.
Os commits levam os dois nomes.

## Licença

GPL-2.0 (como o Buildroot e o kernel). Os programas do Brisa (`buildroot-ext/package/*` nossos) são GPL-3.0, e o
teclado (patches do svkbd) é MIT, como o original. Pacotes de terceiros mantêm as licenças deles.
