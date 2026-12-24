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

Telas reais do tablet (800×480), com dados de demonstração.

**4 interfaces, escolhidas na tela de entrada**

| Completa (padrão) | Clássica | Sob Medida | Retrô |
|:---:|:---:|:---:|:---:|
| <img src="docs/imagens/interface-completa.png" alt="Interface Completa"> | <img src="docs/imagens/interface-classica.png" alt="Interface Clássica com o tema Win98"> | <img src="docs/imagens/interface-sobmedida.png" alt="Interface Sob Medida"> | <img src="docs/imagens/interface-retro.png" alt="Interface Retrô (IceWM)"> |
| <img src="docs/imagens/interface-completa-retrato.png" alt="Completa em retrato" width="160"> | <img src="docs/imagens/interface-classica-retrato.png" alt="Clássica em retrato" width="160"> | <img src="docs/imagens/interface-sobmedida-retrato.png" alt="Sob Medida em retrato" width="160"> | <img src="docs/imagens/interface-retro-retrato.png" alt="Retrô em retrato" width="160"> |

**Apps**

| Loja | Menu iniciar | Configurações |
|:---:|:---:|:---:|
| <img src="docs/imagens/app-loja.png" alt="Loja de apps"> | <img src="docs/imagens/app-menu.png" alt="Menu iniciar com busca"> | <img src="docs/imagens/app-configuracoes.png" alt="Configurações"> |
| **Arquivos** | **Navegador Brisa** | **Livros** |
| <img src="docs/imagens/app-arquivos.png" alt="Arquivos"> | <img src="docs/imagens/app-navegador.png" alt="Navegador Brisa"> | <img src="docs/imagens/app-livros.png" alt="Livros"> |
| **Relógio** | **Calendário** | **Brisa Monitor** |
| <img src="docs/imagens/app-relogio.png" alt="Relógio"> | <img src="docs/imagens/app-calendario.png" alt="Calendário"> | <img src="docs/imagens/app-monitor.png" alt="Brisa Monitor"> |
| **Tempo** | **Notícias** | **Vídeos (VPU)** |
| <img src="docs/imagens/app-tempo.png" alt="Tempo"> | <img src="docs/imagens/app-noticias.png" alt="Notícias"> | <img src="docs/imagens/app-videos.png" alt="Vídeos"> |
| **Alternador** | **Cortina** | **Teclado na tela** |
| <img src="docs/imagens/app-alternador.png" alt="Alternador de apps"> | <img src="docs/imagens/app-cortina.png" alt="Cortina de atalhos"> | <img src="docs/imagens/app-teclado.png" alt="Teclado na tela"> |

**Jogos feitos por nós**

| Brisa Impérios | Brisa Masmorra | Brisa Cobrinha |
|:---:|:---:|:---:|
| <img src="docs/imagens/jogo-imperios.png" alt="Brisa Impérios"> | <img src="docs/imagens/jogo-masmorra.png" alt="Brisa Masmorra"> | <img src="docs/imagens/jogo-cobrinha.png" alt="Brisa Cobrinha"> |

<details>
<summary><b>Mais telas:</b> teclados, emuladores, backup</summary>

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

Guias de cada jogo: [brisa-jogos](https://github.com/Brisa-OS/brisa-jogos).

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

## Instalação passo a passo

> ⚠️ Gravar na memória interna **apaga o Android original**. Comece testando pela RAM (passo 3): não grava nada.

1. **Baixe** a versão em [Releases](https://github.com/Brisa-OS/brisa-os/releases): **Estável** (*Latest*, para o
   dia a dia) ou **Instável** (`instavel`, trocada a cada build). Confira com `sha256sum -c SHA256SUMS`.
2. **Prepare o PC** (Linux): instale o `sunxi-tools` (`sunxi-fel`) e clone este repositório.
3. **Teste pela RAM:** com o tablet desligado, segure **Volume +** e ligue com o cabo USB no PC (modo FEL). Rode
   `scripts/04-fel-boot-linux.sh 5`: o Brisa sobe da RAM, sem gravar nada. Desligou, voltou o Android.
4. **Grave na memória interna** quando gostar: `scripts/15-atualiza-tablet.sh` (FEL → RAM → sistema na NAND → boot na
   NAND → reinício). Leia antes o [`docs/11-nand-interna.md`](docs/11-nand-interna.md).
5. **Pronto:** dali em diante o tablet liga sozinho e se atualiza pela Wi-Fi em **Configurações → Atualizações**
   (A/B, com volta automática; kernel incluído). Os apps vêm da **Loja**.

Cada versão traz o kernel, o DTB, o sistema (`rootfs.cpio.uboot`), o U-Boot e o `SHA256SUMS`. As fontes de todos os
pacotes de terceiros estão na release [`fontes`](https://github.com/Brisa-OS/brisa-os/releases/tag/fontes).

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
| Brisa Backup | [`brisa-backup`](https://github.com/Brisa-OS/brisa-backup) | | Brisa VNC | [`brisa-vnc`](https://github.com/Brisa-OS/brisa-vnc) |
| Brisa Masmorra | [`brisa-masmorra`](https://github.com/Brisa-OS/brisa-masmorra) | | Brisa Cobrinha | [`brisa-cobrinha`](https://github.com/Brisa-OS/brisa-cobrinha) |
| Brisa Impérios | [`brisa-imperios`](https://github.com/Brisa-OS/brisa-imperios) | | Brisa Jogos (motores livres) | [`brisa-jogos`](https://github.com/Brisa-OS/brisa-jogos) |
| Brisa Interfaces | [`brisa-interfaces`](https://github.com/Brisa-OS/brisa-interfaces) | | Brisa USB | [`brisa-usb`](https://github.com/Brisa-OS/brisa-usb) |
| Brisa Monitor | [`brisa-monitor`](https://github.com/Brisa-OS/brisa-monitor) | | Brisa Livros | [`brisa-livros`](https://github.com/Brisa-OS/brisa-livros) |
| Brisa Notas | [`brisa-notas`](https://github.com/Brisa-OS/brisa-notas) | | Brisa Tarefas | [`brisa-tarefas`](https://github.com/Brisa-OS/brisa-tarefas) |
| Brisa Senhas (KeePass) | [`brisa-senhas`](https://github.com/Brisa-OS/brisa-senhas) | | Brisa Contatos | [`brisa-contatos`](https://github.com/Brisa-OS/brisa-contatos) |
| Brisa Gravador | [`brisa-gravador`](https://github.com/Brisa-OS/brisa-gravador) | | Brisa QR | [`brisa-qr`](https://github.com/Brisa-OS/brisa-qr) |
| Brisa Compartilhar | [`brisa-compartilhar`](https://github.com/Brisa-OS/brisa-compartilhar) | | Brisa Avisos | [`brisa-avisos`](https://github.com/Brisa-OS/brisa-avisos) |
| Brisa Bloqueio (PIN) | [`brisa-bloqueio`](https://github.com/Brisa-OS/brisa-bloqueio) | | Brisa Luz Noturna | [`brisa-luz-noturna`](https://github.com/Brisa-OS/brisa-luz-noturna) |
| Brisa Texto (campos e Copiados) | [`brisa-texto`](https://github.com/Brisa-OS/brisa-texto) | | Brisa Câmera | [`brisa-camera`](https://github.com/Brisa-OS/brisa-camera) |
| Brisa Entrada (protótipo) | [`brisa-entrada`](https://github.com/Brisa-OS/brisa-entrada) | | | |

**No servidor de casa:** [Navegador Brisa](https://github.com/Brisa-OS/brisa-tela) · [Brisa YT](https://github.com/Brisa-OS/brisa-yt) · [Brisa Info](https://github.com/Brisa-OS/brisa-info) · [Brisa Heroes Remoto](https://github.com/Brisa-OS/brisa-heroes-remoto)

## Arquitetura

```mermaid
flowchart LR
  subgraph T["Tablet: Allwinner A13, 512 MB"]
    direction TB
    UI["Interfaces: Completa, Clássica, Sob Medida, Retrô"] --> APPS["Apps nativos: C + cairo + Xlib (estacao.h)"]
    APPS --> X["Xorg + Matchbox; GPU Mali-400 (Mesa/lima); VPU (cedrus)"]
    X --> K["Linux 6.12; NAND UBI em modo SLC; A/B + kexec"]
  end
  B["Build: Buildroot 2024.02"] -->|"imagem + pacotes"| L["Loja: NAS de casa ou GitHub Releases"]
  L -->|"catálogo + pacotes"| APPS
  subgraph S["Servidor de casa: Docker"]
    direction TB
    NB["Navegador Brisa: Firefox"]
    YT["Brisa YT: yt-dlp + ffmpeg"]
    IN["Brisa Info: tempo, notícias, rádio"]
    HR["Heroes Remoto: VCMI"]
  end
  S -->|"vídeo H.264 + Opus, HTTP com token"| T
```

- **Base:** Buildroot 2024.02, kernel 6.12, Xorg + Matchbox, GPU Mali-400 pelo Mesa/lima, vídeo pelo VPU (cedrus).
- **Interface:** C + cairo + Xlib, sem toolkit (cada app tem poucas centenas de KB); biblioteca comum
  [brisa-base](https://github.com/Brisa-OS/brisa-base).
- **Sistema na NAND interna** (UBI em modo SLC, com patch para a NAND Hynix) e seletor de boot A/B.

| Pasta | O que é |
|---|---|
| `buildroot-ext/` | BR2_EXTERNAL: placa (DTS, defconfig, overlay), seletor A/B, pacotes próprios, receitas da loja |
| `scripts/` | build (`03`), boot pelo FEL (`04`), gravação na NAND (`12`–`15`), publicação (`16`, `17`), `loja.py` |
| `patches/` | patches do U-Boot e do kernel |
| `docs/` | o diário completo do projeto: hardware, decisões, testes e lições aprendidas (em português) |
| `CLAUDE.md` | instruções e estado do projeto (o desenvolvimento é feito com o Claude Code) |

Para entender o projeto, comece por [`docs/09-estado-do-projeto.md`](docs/09-estado-do-projeto.md) e
[`docs/01-hardware.md`](docs/01-hardware.md). O histórico de versões está no [`CHANGELOG.md`](CHANGELOG.md).

## Roteiro

- [x] Boot pela memória interna, atualização A/B pela rede, kernel pela rede (`kexec`)
- [x] Loja própria com mais de 100 apps, 4 interfaces, retrato e paisagem, português e inglês
- [x] Vídeo H.264 pelo VPU; navegador, YouTube e jogos pesados no servidor de casa
- [ ] **1.0:** alguns dias de uso acompanhando a área de boot e a curva da bateria; testes pendentes do caderno
- [ ] Modos de conexão USB (só carregar, rede pelo cabo, passar arquivos)
- [ ] Bluetooth (fones, teclado, controle) por adaptador USB
- [ ] Controle virtual configurável (joystick analógico, 2/4/6 botões, perfis por jogo)
- [ ] Outros tablets (veja [compatibilidade](docs/15-compatibilidade.md)) e unificar as vertentes leve e mobile

Ideias e cronograma completos: [`docs/28-cronograma.md`](docs/28-cronograma.md).

## Como contribuir

Relatos de defeito, testes em outros aparelhos, traduções e código são bem-vindos: veja o
[CONTRIBUTING.md](CONTRIBUTING.md), o [código de conduta](CODE_OF_CONDUCT.md) e a [política de segurança](SECURITY.md)
(falhas de segurança: relato privado, nunca *issue* pública).

## Licenças e créditos

- **Sistema** (`buildroot-ext`, `scripts`, `patches`): GPL-2.0, como o Buildroot e o kernel.
- **Programas do Brisa** (`buildroot-ext/package/*` nossos): GPL-3.0 ou posterior; o teclado (patches do svkbd) é
  MIT, como o original.
- **Pacotes de terceiros** mantêm as licenças deles (lista e fontes na release
  [`fontes`](https://github.com/Brisa-OS/brisa-os/releases/tag/fontes)): Linux, U-Boot, Buildroot, Xorg, Matchbox,
  Mesa, cairo, svkbd (suckless), IceWM, RetroArch, ScummVM, DOSBox e muitos outros. Obrigado a todos eles.
- **Arte:** o papel de parede das capturas é a imagem *Recife Cósmico* do Hubble (NASA, ESA e STScI, CC BY 4.0); a
  arte do Brisa Impérios vem do 0 A.D. (Wildfire Games, CC BY-SA 3.0; ver o
  [brisa-imperios](https://github.com/Brisa-OS/brisa-imperios)).
- **Jogos clássicos:** o Brisa traz só os motores; os dados originais são do jogador e nunca vêm junto.

