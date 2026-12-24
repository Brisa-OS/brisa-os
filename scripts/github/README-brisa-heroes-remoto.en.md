🇺🇸 English · [🇧🇷 Português](README.md)

# Brisa Heroes Remote

**Heroes of Might and Magic III** through [VCMI](https://vcmi.eu) (free engine, 1.7.5) running **entirely on a home
server** (Docker). A lightweight client receives the screen as H.264 video + Opus sound and sends back the touches.
Made for the Brisa OS tablet (Allwinner A13, single core), where an AI turn took ~10 s: on the server, the AI has a
real processor.

Part of **[Brisa OS](https://github.com/@DONO@/brisa-os)**. It reuses the BTL1 protocol and the server of the
Brisa Browser ([`brisa-tela`](https://github.com/@DONO@/brisa-tela)) without changing them. Full design (in
Portuguese): [`docs/desenho.md`](docs/desenho.md).

## The game data is yours

VCMI is free software, but **the Heroes III files are not**. This repository, the Brisa store and the system image
**contain no game data at all**. You need the original game (*Shadow of Death* or *Complete*, from CD or
[GOG](https://www.gog.com/en/game/heroes_of_might_and_magic_3_complete_edition); the *HD Edition* does not work) and
copy its `Data`, `Maps` and `Mp3` folders to **your own** server with `servidor/carrega-dados.sh`.

## Parts

| Folder | Contents |
|---|---|
| `servidor/` | `Dockerfile` (builds VCMI 1.7.5; Debian + Xvfb + PulseAudio + GStreamer), `heroes-servidor.py`, compose file, Docker firewall, deploy and data-loading scripts |
| `cliente/` | `heroes-remoto` app (C: X11 + cairo + GLES2), automatic test and virtual finger (uinput) |
| `loja/`, `buildroot/` | Brisa store recipe and Buildroot package |

Touch: **tap** = click; **hold** = right button (info, as in the original); **drag** = scroll the map; **≡** in the
corner = menu. If Wi-Fi drops, the game keeps going on the server and the app reconnects on its own. The server is
reachable only from the tablet and your PC, and the container opens no outgoing connections.

@HARDWARE@

@AUTORES@

## License

Code in this repository: GPL-3.0 or later. VCMI: GPL-2.0 or later.
