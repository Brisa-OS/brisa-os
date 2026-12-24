<p align="center"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/banner.en.png" alt="Brisa OS: a 2012 tablet turned into a modern PDA" width="100%"></p>

<p align="center">
<b>A lightweight, finger-first Linux system to bring forgotten tablets back to life.</b><br>
<sub>🇧🇷 Um sistema Linux leve, feito para o dedo, para dar vida nova a tablets parados na gaveta. <a href="#português">Leia em português ↓</a></sub>
</p>

<p align="center">
  <a href="https://github.com/Brisa-OS/brisa-os/releases/latest"><img alt="stable" src="https://img.shields.io/github/v/release/Brisa-OS/brisa-os?label=stable&color=2ea44f"></a>
  <img alt="~35 MB" src="https://img.shields.io/badge/system-~35%20MB-1f6feb">
  <img alt="3% idle CPU" src="https://img.shields.io/badge/idle%20CPU-3%25-1f6feb">
  <img alt="100+ apps" src="https://img.shields.io/badge/store-100%2B%20apps-8250df">
  <img alt="Linux 6.12" src="https://img.shields.io/badge/Linux-6.12-555">
  <img alt="GPL" src="https://img.shields.io/badge/license-GPL-555">
</p>

**Brisa** ("breeze" in Portuguese) runs on a 2012 **Ainol Novo 7 Rainbow** tablet: Allwinner A13, **one core at
1 GHz, 512 MB of RAM**, 800×480 screen. Android gave up on it; Brisa turns it into a "modern PDA" for everyday tasks,
with the heavy lifting (modern web, YouTube, big games) done by a server at home.

| 🪶 ~35 MB | 💤 3% CPU | 🛍️ 100+ apps | 🧩 4 interfaces | 🔁 A/B + kernel OTA | 🎬 720p H.264 | 🌐 en · pt |
|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
| whole system | idle | store, out of the image | Full · Classic · Custom · Retro | no cable | hardware VPU | interface |

| | | |
|---|---|---|
| ![Home screen](https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/inicio.png) | ![App store](https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/loja-3.png) | ![Games with the on-screen game pad](https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/jogos.png) |

**What's new (Dec 21–24, 2026):** 4 interfaces with a login screen · **Navegador Brisa**, a full Firefox on your home
server shown as a scrollable page · Menu 3.0 with search · KeePass password vault · Weather, Radio & podcasts, News,
Books, QR code, Share and more in the store — [see more](https://github.com/Brisa-OS/brisa-os#whats-new-dec-2124-2026)

## Start here

| | |
|---|---|
| **[brisa-os](https://github.com/Brisa-OS/brisa-os)** | the full system, its build scripts and the **stable** and **unstable** downloads |
| **[brisa-loja](https://github.com/Brisa-OS/brisa-loja)** | the app store and the **"create your own store"** guide |
| **[Will Brisa run on my tablet?](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/compatibility.md)** | which processors are easiest to adapt |
| **[Porting](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/porting.md)** | bringing Brisa to another tablet |

## Why it is different

- 🪶 **Truly light:** C + cairo + Xlib with no toolkit; each app is a few hundred KB and the system idles at 3% CPU.
- 👆 **Made for fingers:** big targets, full-screen apps, three on-screen keyboards of our own, portrait and
  landscape, long press for copy and paste everywhere. Nothing needs a mouse.
- 🛡️ **Hard to break:** A/B updates over Wi-Fi with automatic rollback, new kernels through `kexec`, watchdogs for
  Wi-Fi, display and boot area, battery guard.
- 🏠 **Heavy work stays at home:** browser, YouTube, Heroes III and news run in Docker containers on your own server;
  the tablet just shows them.
- 📖 **Open:** all the code, the diary of every problem we solved and ready-to-flash images.

## Programs

Each program has its own repository (a synced copy of `brisa-os`). Names are in Portuguese.

| Interface | Apps | System |
|---|---|---|
| [brisa-base](https://github.com/Brisa-OS/brisa-base) — shared library | [brisa-arquivos](https://github.com/Brisa-OS/brisa-arquivos) — files | [brisa-wifi](https://github.com/Brisa-OS/brisa-wifi) — Wi-Fi |
| [brisa-inicio](https://github.com/Brisa-OS/brisa-inicio) — home screen | [brisa-galeria](https://github.com/Brisa-OS/brisa-galeria) — images | [brisa-energia](https://github.com/Brisa-OS/brisa-energia) — power |
| [brisa-menu](https://github.com/Brisa-OS/brisa-menu) — start menu | [brisa-musica](https://github.com/Brisa-OS/brisa-musica) — music | [brisa-toque](https://github.com/Brisa-OS/brisa-toque) — touch |
| [brisa-alternador](https://github.com/Brisa-OS/brisa-alternador) — app switcher | [brisa-videos](https://github.com/Brisa-OS/brisa-videos) — videos | [brisa-botoes](https://github.com/Brisa-OS/brisa-botoes) — buttons |
| [brisa-configuracoes](https://github.com/Brisa-OS/brisa-configuracoes) — settings | [brisa-calculadora](https://github.com/Brisa-OS/brisa-calculadora) — calculator | [brisa-captura](https://github.com/Brisa-OS/brisa-captura) — screenshot |
| [brisa-teclado](https://github.com/Brisa-OS/brisa-teclado) — keyboard | [brisa-calendario](https://github.com/Brisa-OS/brisa-calendario) — calendar | [brisa-copiar-colar](https://github.com/Brisa-OS/brisa-copiar-colar) — clipboard |
| [brisa-painel](https://github.com/Brisa-OS/brisa-painel) — touch terminal tools | [brisa-relogio](https://github.com/Brisa-OS/brisa-relogio) — clock | [brisa-armazenamento](https://github.com/Brisa-OS/brisa-armazenamento) — storage |
| [brisa-loja](https://github.com/Brisa-OS/brisa-loja) — app store | [brisa-controle](https://github.com/Brisa-OS/brisa-controle) — game pad | [brisa-sobre](https://github.com/Brisa-OS/brisa-sobre) — about |
| | [brisa-ponte](https://github.com/Brisa-OS/brisa-ponte) — SSH / RDP | |
| | [brisa-vpn](https://github.com/Brisa-OS/brisa-vpn) — VPN | |
| | [brisa-masmorra](https://github.com/Brisa-OS/brisa-masmorra) — dungeon RPG | |

**Coming soon** (still being reviewed): Navegador Brisa (browser on the server), Brisa YT, Brisa Info, Brisa VNC,
Brisa Heroes Remote, Brisa Games (classic games on free engines) and Brisa Empires (real-time strategy for touch).

## Authors

Created together by **Alan Grossi** and **Claude** (Anthropic), 2026. Ideas, bug reports and "it runs on my tablet
too!" are welcome in the [issues](https://github.com/Brisa-OS/brisa-os/issues).

---

## Português

<details>
<summary><b>🇧🇷 Leia em português</b></summary>

**O Brisa** roda num tablet **Ainol Novo 7 Rainbow** de 2012: Allwinner A13, **1 núcleo a 1 GHz, 512 MB de RAM**,
tela 800×480. O Android desistiu dele; o Brisa o transforma num "PDA moderno" para o dia a dia, com o pesado
(navegador moderno, YouTube, jogos grandes) num servidor de casa.

- 🪶 **~35 MB** o sistema inteiro · 💤 **3%** de CPU em repouso · 🛍️ **100+ apps** na loja, fora da imagem
- 🧩 **4 interfaces** (Completa, Clássica, Sob Medida e Retrô) · 🔁 atualização **A/B pela rede**, kernel incluído
- 🎬 vídeo **720p** pelo decodificador de hardware · 🌐 interface em **português e inglês**

**Novidades (21–24/12/2026):** 4 interfaces com tela de entrada · **Navegador Brisa** (Firefox completo no servidor
de casa, mostrado como página que rola) · Menu 3.0 com busca · cofre de senhas KeePass · Tempo, Rádio e podcasts,
Notícias, Livros, Código QR, Compartilhar e mais na loja.

**Comece aqui:** [brisa-os](https://github.com/Brisa-OS/brisa-os/blob/main/README.pt-BR.md) (o sistema e as versões
**estável** e **instável**) · [brisa-loja](https://github.com/Brisa-OS/brisa-loja/blob/main/README.pt-BR.md) (a loja
e o guia **"crie a sua própria loja"**) · [o Brisa roda no meu tablet?](https://github.com/Brisa-OS/brisa-os/blob/main/docs/15-compatibilidade.md)
· [portar para outra placa](https://github.com/Brisa-OS/brisa-os/blob/main/docs/16-portar-para-outra-placa.md)

Cada programa tem repositório próprio (tabela acima), com o README em inglês e em português (`README.pt-BR.md`).

Criado em parceria por **Alan Grossi** e **Claude** (Anthropic), em 2026.

</details>
