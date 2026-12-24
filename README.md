🇧🇷 Português · [🇺🇸 English](README.en.md)

<p align="center"><img src="docs/imagens/banner.png" alt="Brisa OS: um tablet de 2012 virou um PDA moderno" width="100%"></p>

<p align="center">
  <a href="https://github.com/Brisa-OS/brisa-os/releases/latest"><img alt="versão estável" src="https://img.shields.io/github/v/release/Brisa-OS/brisa-os?label=est%C3%A1vel&color=2ea44f"></a>
  <a href="https://github.com/Brisa-OS/brisa-os/releases/tag/instavel"><img alt="instável" src="https://img.shields.io/badge/inst%C3%A1vel-a%20cada%20build-orange"></a>
  <img alt="sistema" src="https://img.shields.io/badge/sistema-~35%20MB-1f6feb">
  <img alt="CPU em repouso" src="https://img.shields.io/badge/CPU%20em%20repouso-3%25-1f6feb">
  <img alt="loja" src="https://img.shields.io/badge/loja-100%2B%20apps-8250df">
  <img alt="kernel" src="https://img.shields.io/badge/Linux-6.12-555">
  <img alt="licença" src="https://img.shields.io/badge/licen%C3%A7a-GPL-555">
</p>

# Brisa OS

**Um sistema Linux leve, feito para o dedo, para dar vida nova a tablets parados na gaveta.**

O Brisa transforma um tablet Android antigo num "PDA moderno": arquivos, música, vídeo, YouTube, calendário,
relógio, navegador, leitor de PDF, terminal, SSH, área remota e jogos, com o processamento pesado num servidor de
casa. Nasceu num **Ainol Novo 7 Rainbow** de 2012 (Allwinner A13, **1 núcleo a 1 GHz, 512 MB de RAM**), que o
Android já não aguentava. Hoje ele liga sozinho pela memória interna, fica com **3% de CPU em repouso** e se
atualiza pela rede, **inclusive o kernel**, sem cabo.

## Em números

| | |
|---|---|
| 🪶 **~35 MB** | o sistema inteiro (Xorg + interface + apps essenciais) |
| 💤 **3%** | de CPU com o tablet parado (eram 8–10%) |
| 🛍️ **100+ apps** | na loja, fora da imagem: 42 jogos, 9 emuladores, internet, escritório, diagnóstico… |
| 🧩 **4 interfaces** | Completa, Clássica, Sob Medida e Retrô, escolhidas na tela de entrada |
| 🎬 **720p** | vídeo H.264 pelo decodificador de hardware (VPU), 24 quadros/s com som |
| 🔁 **A/B** | atualização pela rede com volta automática; kernel novo por `kexec`, sem cabo |
| 👆 **9,2 → 5,6 px** | erro médio do toque depois da correção das bordas (feita no driver) |
| 🌐 **pt + en** | interface em português e inglês |

## Galeria

| Tela inicial | Aplicativos | Loja |
|---|---|---|
| ![Tela inicial com papel de parede](docs/imagens/inicio.png) | ![Menu de aplicativos por categoria](docs/imagens/menu.png) | ![Loja de aplicativos](docs/imagens/loja-3.png) |
| **Configurações** | **Navegador Brisa (navegador no servidor)** | **Jogos com controle virtual** |
| ![Configurações](docs/imagens/configuracoes.png) | ![Wikipedia pelo Navegador Brisa](docs/imagens/tela-remota.png) | ![DOOM com o controle virtual](docs/imagens/jogos.png) |

<details>
<summary><b>Mais telas:</b> retrato, teclados, emuladores, backup</summary>

**Em retrato** (gira pela cortina de cima; o toque acompanha)

![Tela inicial, menu e loja em retrato](docs/imagens/retrato.png)

**Brisa Teclados:** três modelos, com zona morta entre as teclas e a tecla presa no ponto do aperto

![Teclados completo, só letras e numérico](docs/imagens/teclados.png)

| Emuladores com botões na tela (multitoque) | Backup no NAS |
|---|---|
| ![µCity (Game Boy) com os botões na tela](docs/imagens/emuladores.png) | ![Backup no NAS](docs/imagens/backup.png) |

</details>

## Por que o Brisa

- 🪶 **Leve de verdade:** cada escolha começa pela opção mais leve. Interface em C + cairo, sem toolkit: cada
  app tem poucas centenas de KB.
- 👆 **Feito para toque:** alvos grandes, apps em tela cheia, três teclados próprios, retrato e paisagem, correção
  das bordas do touch e "trava no ponto do aperto" no próprio driver. Segurar o dedo abre copiar e colar em
  qualquer app. Nada depende de mouse.
- 🛡️ **Não quebra:** atualização A/B pela rede, com volta automática se a versão nova não subir; vigias para o
  Wi-Fi, a tela e a área de boot; guarda da bateria; tela de carga com o tablet desligado.
- 🛍️ **Loja própria:** os apps são compilados junto com o sistema, mas ficam fora da imagem: você instala só o que
  usa. Qualquer um pode [criar a sua loja](https://github.com/Brisa-OS/brisa-loja).
- 🏠 **O pesado fica em casa:** YouTube, navegador moderno e área remota rodam num servidor seu; o tablet só mostra.
- 🎮 **Jogos que rodam mesmo:** emuladores (Atari, NES, SNES, Game Boy, GBA, Mega Drive, PC Engine), DOOM, Quake,
  jogos de DOS com perfil de controle por jogo e um controle virtual próprio.
- 📖 **Aberto:** todo o código, o diário de cada problema resolvido e as imagens prontas estão aqui.

## Novidades (21–24/12/2026)

- 🧩 **4 interfaces:** Completa (padrão), Clássica, Sob Medida (blocos personalizáveis em C + XCB) e Retrô (IceWM),
  com tela de entrada e PIN opcional.
- 🌐 **Navegador Brisa:** um Firefox completo no servidor de casa; o tablet mostra a página como imagem que rola,
  com modo leitura e vídeo pelo decodificador do tablet.
- 🔎 **Menu 3.0** com busca, sino de avisos e temperatura na barra.
- 🔑 **Brisa Senhas:** cofre KeePass (`.kdbx` 4) com o botão 🔑 nos campos de senha dos apps.
- 🛍️ **Apps novos na loja:** Tempo, Rádio e podcasts, Notícias, Conversor, Livros (EPUB/CBZ), Código QR,
  Compartilhar, Contatos e Gravador; no sistema: Copiados, Avisos, Luz noturna e Bloqueio com PIN.
- 💾 **Backup no NAS 3.0** (agenda e restaurar) e **Sobre 3.0** com testes de CPU, GPU e toque.

## Novidades anteriores (19–20/12/2026)

- 🚀 **Kernel pela rede:** o sistema traz o próprio kernel e o tablet troca de kernel por `kexec`, sem cabo e sem
  modo FEL. Se o kernel novo não subir, volta sozinho para o anterior.
- ⌨️ **Brisa Teclados:** completo, só letras (com `?123`) e numérico.
- 🔄 **Retrato:** a tela gira pela cortina de cima, e toque, calibração e apps acompanham.
- 👆 **Teste de toque 2.0** com correção das bordas e trava no ponto do aperto, por região da tela.
- 🛍️ **Loja 3.2:** página de detalhes de cada app e ícone em todos os programas.
- 📊 **Brisa Monitor** (vigia as máquinas da casa direto do tablet) e **Sobre 2.0**.
- ✂️ **Copiar, Colar e Selecionar 2.0:** um único serviço leve para o sistema todo.
- 📺 **Brisa YT:** YouTube com o trabalho pesado no servidor, inclusive transmissões ao vivo.

## Jogos clássicos com motores livres (em teste)

Sete clássicos chegam à loja rodando em motores de código aberto. Os arquivos originais do jogo são seus (CD, GOG
ou Steam): o Brisa traz só o motor e um passo a passo de onde copiar cada arquivo.

| Jogo | Motor livre | Dados |
|---|---|---|
| Theme Hospital | CorsixTH | do jogo original |
| Diablo + Hellfire | DevilutionX | do jogo original |
| Heroes of Might and Magic III | VCMI | do jogo original ([GOG](https://www.gog.com/en/game/heroes_of_might_and_magic_3_complete_edition)) |
| Dune II | OpenDUNE | do jogo original |
| StarCraft | Stratagus + Stargus | do jogo original |
| Seven Kingdoms | 7kaa | livres, já vêm no app |
| Freeciv | Freeciv | livres, já vêm no app |

Guias de cada jogo: repositório `brisa-jogos` (em breve).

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
