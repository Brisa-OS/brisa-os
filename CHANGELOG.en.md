[🇧🇷 Português](CHANGELOG.md) · 🇺🇸 English

# Changelog

Inspired by [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). All dates are in 2026. **Stable** versions are
in [Releases](https://github.com/Brisa-OS/brisa-os/releases) (*Latest*); the **unstable** one (`instavel`) is replaced
on every build. Step-by-step details (in Portuguese): [`docs/03-diagnostico-e-achados.md`](docs/03-diagnostico-e-achados.md).

## [Unstable] — towards 0.8

- **4 interfaces** with a login screen and optional PIN: Full (default), Classic (optional Win98 theme), Custom
  (customizable blocks in C + XCB) and Retro (IceWM).
- **Navegador Brisa 0.8:** a full Firefox on your home server, shown as a scrollable page; reader mode, local text
  field, video handed off to the tablet's hardware decoder.
- **Kernel over the network** (`kexec`, no cable, no FEL), with automatic rollback.
- **Menu 3.0** with search; notification bell and temperature on the bar; **Brisa Keyboards** (full, letters only,
  numeric); **portrait** from the quick panel; **night light**; **PIN lock** (off by default).
- **Brisa Senhas** (KeePass `.kdbx` 4 vault) with a 🔑 button in the apps' password fields.
- New store apps: Weather, Radio & podcasts, News, Converter, Books (EPUB/CBZ), QR code, Share, Contacts, Recorder,
  Notes, Tasks, Brisa Monitor, Brisa YT, Brisa Empires and classic games on free engines.
- **NAS Backup 3.0** (schedule, progress, restore) and **About 3.0** (CPU, GPU and touch tests).
- **Hardware video (VPU)** fixed: H.264 from 180p to 720p at 24 fps with sound.

## [0.7 beta] — Dec 8 — new, light and robust interface

- Wi-Fi watchdog (restarts only the module), X and home screen supervised, crash cores saved.
- **Idle CPU from 8–10% down to 3%** (processes spawned in 30 s: from 162 to 28).
- Store 3.0, home screen 3.0, menu 2.0, Settings 2.0; Calendar and Clock (alarms) apps.

## [0.6 beta] — Dec 7 — power and reliable boot

- Charging screen with the tablet off, battery guard (warning at 5%, shutdown at 3%), watchdog.
- NAND boot area written in **full blocks** (the cause of the "dead tablet") and `vigia-boot`.

## [0.5 beta] — Nov 29 — updates itself over the network

- **A/B updates** on the NAND with boot selector and automatic rollback; several Wi-Fi networks; long-press copy and
  paste; SMB NAS in Files; USB drives.

## [0.4 beta] — Nov 28 — runs from internal memory

- SPL, U-Boot and kernel on the NAND; system and data on UBI in **SLC mode** (Hynix BTR page-pair patch); zram.

## [0.3 beta] — Nov 28 — solid base

- GPU in Xorg (glamor on lima), start menu, app switcher, dark mode, global font size, app store with shared
  libraries, rewritten svkbd keyboard, system-wide copy and paste, single-instance apps.

## [0.2 beta] — Nov 25 — Linux **6.12.119 LTS**

## [0.1 beta] — Nov 25 — first stable version: dynamic CPU up to **1008 MHz**, 6 h 38 min overnight test without a hang.

## Alphas 0.1–0.6 — Nov 23–27: mainline Linux over FEL, stability fixes, Wi-Fi UI, persistent microSD, app store.
