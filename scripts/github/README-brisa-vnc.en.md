🇺🇸 English · [🇧🇷 Português](README.md)

# Brisa VNC

Two small touch apps for **[Brisa OS](https://github.com/@DONO@/brisa-os)**, a lightweight, touch-first Linux
system for old tablets:

- **Brisa VNC** (`cliente/`): a VNC client made for fingers (libvncclient + cairo): *Fit* or *1:1* view, tap =
  click, hold = right click, drag, ▲ ▼ for the mouse wheel and the on-screen keyboard for the remote computer. The
  password is never saved.
- **Brisa VNC Server** (`compartilhar/`): shares the tablet screen with x11vnc and a **new 6-digit password every
  time**, shown on the screen; optional view-only mode; it keeps running until you press *Stop*.

Both are Brisa store apps (recipes in `loja/`).

## Contents

| Folder | What |
|---|---|
| `cliente/` | `vnc.c` + `Makefile` (client) |
| `compartilhar/` | `vnc-servidor.c` + `Makefile` (server) |
| `loja/` | Brisa store recipes and icons |

## Build

Inside `brisa-os` the packages are built by Buildroot (`scripts/03-build-linux.sh`). Outside it, on Linux with X11,
libvncclient and cairo, using the `estacao.h` header from [brisa-base](https://github.com/@DONO@/brisa-base):

```bash
make -C cliente ESTACAO=<path to brisa-base>
make -C compartilhar ESTACAO=<path to brisa-base>
```

The server needs `x11vnc` installed.

@HARDWARE@

@AUTORES@

## License

GPL-3.0 or later.
