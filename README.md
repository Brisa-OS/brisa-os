🇺🇸 English · [🇧🇷 Português](README.pt-BR.md)

<p align="center"><img src="docs/imagens/banner.en.png" alt="Brisa OS: a 2012 tablet turned into a modern PDA" width="100%"></p>

<p align="center">
  <a href="https://github.com/Brisa-OS/brisa-os/releases/latest"><img alt="stable release" src="https://img.shields.io/github/v/release/Brisa-OS/brisa-os?label=stable&color=2ea44f"></a>
  <a href="https://github.com/Brisa-OS/brisa-os/releases/tag/instavel"><img alt="unstable" src="https://img.shields.io/badge/unstable-every%20build-orange"></a>
  <img alt="system size" src="https://img.shields.io/badge/system-~35%20MB-1f6feb">
  <img alt="idle CPU" src="https://img.shields.io/badge/idle%20CPU-3%25-1f6feb">
  <img alt="store" src="https://img.shields.io/badge/store-100%2B%20apps-8250df">
  <img alt="kernel" src="https://img.shields.io/badge/Linux-6.12-555">
  <img alt="license" src="https://img.shields.io/badge/license-GPL-555">
</p>

# Brisa OS

**A lightweight, finger-first Linux system to bring forgotten tablets back to life.**

Brisa ("breeze" in Portuguese) turns an old Android tablet into a "modern PDA": files, music, video, YouTube,
calendar, clock, web browser, PDF reader, terminal, SSH, remote desktop and games, with the heavy lifting done by a
home server. It was born on a 2012 **Ainol Novo 7 Rainbow** (Allwinner A13, **single core at 1 GHz, 512 MB of
RAM**) that Android could no longer handle. Today it boots on its own from internal storage, idles at **3% CPU**
and updates itself over the network, **kernel included**, with no cable.

## By the numbers

| | |
|---|---|
| 🪶 **~35 MB** | the whole system (Xorg + interface + essential apps) |
| 💤 **3%** | CPU while idle (it used to be 8–10%) |
| 🛍️ **100+ apps** | in the store, kept out of the image: 42 games, 9 emulators, internet, office, diagnostics… |
| 🧩 **4 interfaces** | Full, Classic, Custom and Retro, picked on the login screen |
| 🎬 **720p** | H.264 video on the hardware decoder (VPU), 24 fps with sound |
| 🔁 **A/B** | network updates with automatic rollback; new kernels through `kexec`, no cable |
| 👆 **9.2 → 5.6 px** | average touch error after the edge correction (done in the driver) |
| 🌐 **pt + en** | interface in Portuguese and English |

## Gallery

| Home screen | Apps | Store |
|---|---|---|
| ![Home screen with wallpaper](docs/imagens/inicio.png) | ![App menu by category](docs/imagens/menu.png) | ![App store](docs/imagens/loja-3.png) |
| **Settings** | **Brisa Browser (browser on the server)** | **Games with the on-screen game pad** |
| ![Settings](docs/imagens/configuracoes.png) | ![Wikipedia through Brisa Browser](docs/imagens/tela-remota.png) | ![DOOM with the on-screen game pad](docs/imagens/jogos.png) |

<details>
<summary><b>More screens:</b> portrait, keyboards, emulators, backup</summary>

**Portrait** (rotate from the top pull-down panel; touch follows)

![Home, menu and store in portrait](docs/imagens/retrato.png)

**Brisa Keyboards:** three layouts, with a dead zone between keys and the key locked where you pressed

![Full, letters-only and numeric keyboards](docs/imagens/teclados.en.png)

| Emulators with on-screen buttons (multi-touch) | Backup to the NAS |
|---|---|
| ![µCity (Game Boy) with on-screen buttons](docs/imagens/emuladores.png) | ![Backup to the NAS](docs/imagens/backup.png) |

</details>

## Why Brisa

- 🪶 **Truly light:** every choice starts with the lightest option. The interface is C + cairo with no toolkit:
  each app is a few hundred KB.
- 👆 **Made for touch:** large targets, full-screen apps, three on-screen keyboards of our own, portrait and
  landscape, touch-edge correction and "lock at the press point" in the driver itself. Long press brings copy and paste
  to any app. Nothing needs a mouse.
- 🛡️ **Hard to break:** A/B updates over the network with automatic rollback if the new version fails to boot;
  watchdogs for Wi-Fi, the display and the boot area; battery guard; charging screen while powered off.
- 🛍️ **Its own app store:** apps are built with the system but kept out of the image: you install only what you
  use. Anyone can [create their own store](https://github.com/Brisa-OS/brisa-loja).
- 🏠 **Heavy work stays at home:** YouTube, a modern browser and remote desktop run on your own server; the tablet
  just shows them.
- 🎮 **Games that really run:** emulators (Atari, NES, SNES, Game Boy, GBA, Mega Drive, PC Engine), DOOM, Quake,
  DOS games with per-game controller profiles and our own on-screen game pad.
- 📖 **Open:** all the code, the diary of every problem we solved and ready-made images are here.

## What's new (Dec 21–24, 2026)

- 🧩 **4 interfaces:** Full (default), Classic, Custom (configurable blocks in C + XCB) and Retro (IceWM), with a
  login screen and an optional PIN.
- 🌐 **Brisa Browser:** a full Firefox on your home server; the tablet shows the page as a picture you scroll, with
  reader mode and video on the tablet's hardware decoder.
- 🔎 **Menu 3.0** with search, a notification bell and temperature on the status bar.
- 🔑 **Brisa Passwords:** a KeePass vault (`.kdbx` 4) with a 🔑 button in the password fields of every app.
- 🛍️ **New store apps:** Weather, Radio and podcasts, News, Currency converter, Books (EPUB/CBZ), QR code, Share,
  Contacts and Voice recorder; in the system: clipboard history, notifications, night light and PIN lock.
- 💾 **NAS Backup 3.0** (schedule and restore) and **About 3.0** with CPU, GPU and touch tests.

## Earlier (Dec 19–20, 2026)

- 🚀 **Kernel over the network:** each system ships its own kernel and the tablet switches to it with `kexec`, no
  cable and no FEL mode. If the new kernel fails, it falls back on its own.
- ⌨️ **Brisa Keyboards:** full, letters-only (with `?123`) and numeric.
- 🔄 **Portrait:** rotate from the top panel; touch, calibration and apps follow.
- 👆 **Touch Test 2.0** with edge correction and lock-at-press-point, per screen region.
- 🛍️ **Store 3.2:** a details page for every app and an icon for every program.
- 📊 **Brisa Monitor** (watches the home machines straight from the tablet) and **About 2.0**.
- ✂️ **Copy, Paste and Select 2.0:** one lightweight service for the whole system.
- 📺 **Brisa YT:** YouTube with the heavy lifting on the server, live streams included.

## Classic games on free engines (in testing)

Seven classics are coming to the store on open-source engines. The original game files are yours (CD, GOG or
Steam): Brisa ships only the engine and a step-by-step guide to which files to copy.

| Game | Free engine | Data |
|---|---|---|
| Theme Hospital | CorsixTH | from the original game |
| Diablo + Hellfire | DevilutionX | from the original game |
| Heroes of Might and Magic III | VCMI | from the original game ([GOG](https://www.gog.com/en/game/heroes_of_might_and_magic_3_complete_edition)) |
| Dune II | OpenDUNE | from the original game |
| StarCraft | Stratagus + Stargus | from the original game |
| Seven Kingdoms | 7kaa | free, bundled with the app |
| Freeciv | Freeciv | free, bundled with the app |

Per-game guides: `brisa-jogos` repository (coming soon).

## Will it run on my tablet?

Only tested on the Ainol Novo 7 Rainbow, but almost everything is hardware-independent. We put together a list of
the processors that are easiest to adapt (other Allwinner A13/A23/A33/A10/A20, Rockchip, Amlogic, Intel Atom...):

- **[Compatibility: will Brisa run on my tablet?](docs/en/compatibility.md)**
- **[Porting Brisa to another tablet](docs/en/porting.md)**

Tried it on another device? Tell us in an [*issue*](https://github.com/Brisa-OS/brisa-os/issues): that is how the
list grows.

## Hardware

Brisa OS was built and tested on **one specific device**. Other hardware needs adapting (the DTS, U-Boot, drivers
and touch calibration are this tablet's), but the interface, the store and the apps do not depend on it: see
[which tablets are most likely to work](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/compatibility.md) and
[how to port it](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/porting.md).

| Item | Part |
|---|---|
| Tablet | **Ainol Novo 7 Rainbow** (7"), generic **SC3076N_V02** mainboard (revision V02, 2012; used by several brands) |
| SoC | **Allwinner A13** (sun5i): single **ARM Cortex-A8** core at 1 GHz, **Mali-400 MP1** GPU (Mesa/lima) |
| PMIC | X-Powers **AXP209** |
| RAM | **512 MB** DDR3 (2× SK Hynix H5TQ2G83EFR, 16-bit bus) |
| Storage | 4 GB **Hynix H27UBG8T2BTR** NAND (MLC, used in SLC mode = ~2 GB) + microSD |
| Display | 7" RGB LCD, **800×480**, LED backlight |
| Touch | capacitive, LT70020A1 sensor with a **Silead GSL1680** controller (I2C) |
| Wi-Fi | **Realtek RTL8188EUS** (USB, 802.11n; swapped in by the author, `rtl8xxxu` driver). Original: MediaTek MT7601U |
| Battery | 3.7 V, 2300 mAh |
| Buttons | Power, Volume −/+, Home (LRADC) |
| Ports | micro-USB OTG (also used in FEL mode for flashing), microSD, DC charger, headphones |

Details, board photos and the reverse-engineering diary (in Portuguese): [`docs/01-hardware.md`](https://github.com/Brisa-OS/brisa-os/blob/main/docs/01-hardware.md).

## Download

The [Releases](https://github.com/Brisa-OS/brisa-os/releases) page always has two versions:

| Version | For |
|---|---|
| **Stable** (marked *Latest*) | daily use: the last version approved after days of use |
| **Unstable** (`instavel`) | trying the newest build; replaced on every build |

Each release has the kernel, the DTB, the system (`rootfs.cpio.uboot`), U-Boot and `SHA256SUMS`. Sources for every
third-party package are in the [`fontes`](https://github.com/Brisa-OS/brisa-os/releases/tag/fontes) release.

## Build

```bash
git clone https://github.com/Brisa-OS/brisa-os && cd brisa-os
scripts/03-build-linux.sh          # fetches Buildroot 2024.02.6 and builds the image + store packages
scripts/04-fel-boot-linux.sh 5     # boots it from RAM with the tablet in FEL mode (USB cable), writing nothing
```

You need an x86_64 Linux machine with ~15 GB free on a local disk. Writing to NAND (`scripts/13`, `14`, `15`)
**erases the original Android**: read `docs/11-nand-interna.md` first.

## Brisa programs

Each of our programs has its own repository (a synced copy of this one), for those who want to study or reuse just
that program. Names are in Portuguese: *Arquivos* = Files, *Configurações* = Settings, *Loja* = Store,
*Início* = Home, *Relógio* = Clock, *Teclado* = Keyboard.

| Program | Repository | | Program | Repository |
|---|---|---|---|---|
| Brisa Base (shared library) | [`brisa-base`](https://github.com/Brisa-OS/brisa-base) | | Brisa Relógio (clock, alarms) | [`brisa-relogio`](https://github.com/Brisa-OS/brisa-relogio) |
| Brisa Início (home screen) | [`brisa-inicio`](https://github.com/Brisa-OS/brisa-inicio) | | Brisa Controle (game pad) | [`brisa-controle`](https://github.com/Brisa-OS/brisa-controle) |
| Brisa Menu (app menu) | [`brisa-menu`](https://github.com/Brisa-OS/brisa-menu) | | Brisa Ponte (remote desktop) | [`brisa-ponte`](https://github.com/Brisa-OS/brisa-ponte) |
| Brisa Alternador (app switcher) | [`brisa-alternador`](https://github.com/Brisa-OS/brisa-alternador) | | Brisa Painel (terminal tools) | [`brisa-painel`](https://github.com/Brisa-OS/brisa-painel) |
| Brisa Configurações (settings) | [`brisa-configuracoes`](https://github.com/Brisa-OS/brisa-configuracoes) | | Brisa VPN | [`brisa-vpn`](https://github.com/Brisa-OS/brisa-vpn) |
| Brisa Loja (app store) | [`brisa-loja`](https://github.com/Brisa-OS/brisa-loja) | | Brisa Wi-Fi | [`brisa-wifi`](https://github.com/Brisa-OS/brisa-wifi) |
| Brisa Arquivos (files) | [`brisa-arquivos`](https://github.com/Brisa-OS/brisa-arquivos) | | Brisa Sobre (about) | [`brisa-sobre`](https://github.com/Brisa-OS/brisa-sobre) |
| Brisa Armazenamento (storage) | [`brisa-armazenamento`](https://github.com/Brisa-OS/brisa-armazenamento) | | Brisa Captura (screenshot) | [`brisa-captura`](https://github.com/Brisa-OS/brisa-captura) |
| Brisa Galeria (images) | [`brisa-galeria`](https://github.com/Brisa-OS/brisa-galeria) | | Brisa Copiar e Colar (clipboard) | [`brisa-copiar-colar`](https://github.com/Brisa-OS/brisa-copiar-colar) |
| Brisa Música (music) | [`brisa-musica`](https://github.com/Brisa-OS/brisa-musica) | | Brisa Botões (buttons) | [`brisa-botoes`](https://github.com/Brisa-OS/brisa-botoes) |
| Brisa Vídeos (videos) | [`brisa-videos`](https://github.com/Brisa-OS/brisa-videos) | | Brisa Energia (power) | [`brisa-energia`](https://github.com/Brisa-OS/brisa-energia) |
| Brisa Calculadora (calculator) | [`brisa-calculadora`](https://github.com/Brisa-OS/brisa-calculadora) | | Brisa Toque (touch calibration) | [`brisa-toque`](https://github.com/Brisa-OS/brisa-toque) |
| Brisa Calendário (calendar) | [`brisa-calendario`](https://github.com/Brisa-OS/brisa-calendario) | | Brisa Teclado (keyboard) | [`brisa-teclado`](https://github.com/Brisa-OS/brisa-teclado) |

## Under the hood

- **Base:** Buildroot 2024.02, kernel 6.12, Xorg + Matchbox, Mali-400 GPU through Mesa/lima.
- **Interface:** C + cairo + Xlib, no toolkit (each app is a few hundred KB).
- **System on the internal NAND** (UBI in SLC mode, with a patch for the Hynix NAND) and an A/B boot selector.

| Folder | Contents |
|---|---|
| `buildroot-ext/` | BR2_EXTERNAL: board (DTS, defconfig, overlay), A/B selector, our packages, store recipes |
| `scripts/` | build (`03`), FEL boot (`04`), NAND flashing (`12`–`15`), publishing (`16`, `17`), `loja.py` |
| `patches/` | U-Boot and kernel patches |
| `docs/` | the full project diary: hardware, decisions, tests and lessons learned (in Portuguese) |
| `CLAUDE.md` | project instructions and state (development is done with Claude Code) |

## Authors

Created together by **Alan Grossi** and **Claude** (Anthropic) in 2026: Alan defines the product, builds and tests
the hardware and approves every release; Claude, through Claude Code, writes the code, the build scripts and the
documentation. Commits carry both names.

## License

GPL-2.0 (like Buildroot and the kernel). Brisa's own programs (`buildroot-ext/package/*`) are GPL-3.0, and the
keyboard (svkbd patches) is MIT, like the original. Third-party packages keep their own licenses.
