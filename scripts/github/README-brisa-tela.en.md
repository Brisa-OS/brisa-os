🇺🇸 English · [🇧🇷 Português](README.md)

# Navegador Brisa (Brisa Browser)

A **full web browser running on a home server**, shown on a tablet that is far too weak for the modern web. The
server runs Firefox; the tablet (Allwinner A13, single core, 512 MB of RAM) only shows the result and sends back
touches and keys. Formerly known as *Brisa Tela Remota* (Remote Screen).

Part of **[Brisa OS](https://github.com/@DONO@/brisa-os)**, a lightweight, touch-first Linux system for old tablets.
The design works for any weak device: another tablet, a Raspberry Pi, an old laptop.

## How it works

| Mode | What the tablet receives |
|---|---|
| **Page mode** (default) | the page rendered as an image that you scroll locally, smooth even on a 1 GHz core |
| **Reader mode** | just the text of the article, drawn by the tablet |
| **Local text field** | typing happens on the tablet's own keyboard, then the text is sent in one go |
| **Hand-off** | videos and documents open in the tablet's own apps (Videos with the hardware decoder, PDF reader) |
| **Live mode** | when needed, the screen as live H.264 video + Opus sound (protocol BTL1) |

## Parts

| Folder | Contents |
|---|---|
| `servidor/` | Docker container (Xvfb + Firefox ESR + PulseAudio + GStreamer/x264/Opus + `tela-servidor.py`), installer for an Ubuntu 24.04 VM, Docker firewall rules |
| `cliente/` | native client in C: network (BTL1), decoding (A13 VPU or libavcodec), GLES2 drawing, ALSA sound, Brisa touch interface; automatic test `tela-teste` |
| `docs/` | step-by-step install, network and ports, the BTL1 protocol, multi-architecture client (in Portuguese) |

## Principles

- **The server does the heavy work; the client only decodes and draws.** No HTML, JavaScript or TLS on the tablet.
- **Isolation:** the remote browser is a proxy to the Internet, never to your LAN.
- **Backward compatible protocol:** new features arrive as optional fields.
- **Secrets stay out of the repository:** the access token lives only on the server and on the tablet's SD card.

@HARDWARE@

@AUTORES@

## License

GPL-3.0 or later.
