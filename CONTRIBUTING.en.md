[🇧🇷 Português](CONTRIBUTING.md) · 🇺🇸 English

# Contributing

Thanks for your interest in Brisa! It is a small, unhurried project: every bit helps, from a bug report to a new
tablet booting.

## Ways to help

- **Report a bug:** open an [issue](https://github.com/Brisa-OS/brisa-os/issues/new/choose) with the "Bug" template.
  Include the version (Settings → About, or `/etc/estacao-versao`), the interface in use, what you did, what you
  expected and what happened. A screenshot (hold the Home button) helps a lot.
- **"It runs on my tablet":** use the "Other device" template. CPU, board, screen, touch and Wi-Fi already help the
  next person ([compatibility](GUIDE.en.md#compatibility), [porting](GUIDE.en.md#porting-to-another-tablet)).
- **App idea or improvement:** "Idea" template. Tell us how it helps day to day; Brisa prefers a few things that work well.
- **Translation:** catalogs live in `buildroot-ext/package/<app>/idiomas/<language>.txt` (see
  [languages in the guide](GUIDE.en.md#languages) and `scripts/idioma.py`).
- **Code:** pull requests are welcome. For something big, open an issue first.

## Project rules (summary of the [guide](GUIDE.en.md#writing-an-app))

1. **Lightness first:** between two solutions, the lighter one. Apps in C + cairo + Xlib with `estacao.h`
   ([brisa-base](https://github.com/Brisa-OS/brisa-base)), no toolkit.
2. **Made for touch:** targets ≥ 44 px (touch area larger than the drawing), full screen, nothing that needs a mouse
   or keyboard; fields always visible above the on-screen keyboard.
3. **No app opens twice**, **passwords are never saved** unless the user asks, **idle CPU stays idle**.
4. **Automated test included:** every change comes with a test that runs on the tablet itself (virtual touch via
   `uinput`, `xdotool`, `captura`) and reports PASS/FAIL per step.
5. **Clean image:** store apps never end up in the system image (the build blocks growth > 2 MB).
6. **Portuguese first**, English as an option, in texts, docs and messages.

## Setup

```bash
git clone https://github.com/Brisa-OS/brisa-os && cd brisa-os
scripts/03-build-linux.sh          # Buildroot 2024.02 + kernel 6.12: image and store packages
scripts/04-fel-boot-linux.sh 5     # boot from RAM without flashing anything (tablet in FEL mode)
```

To iterate on one app, build it with the Buildroot toolchain and run the binary from `/tmp` on the tablet over SSH;
a reboot brings the clean system back. **Never flash the NAND to test a small change.**

## Pull requests

- One topic per PR, describing what changes and how you tested it (on the tablet or on a PC).
- No secrets: passwords, keys, your network addresses and personal data stay out of the repository.
- By contributing you agree to license your code under the folder's license (GPL-2.0 for the system, GPL-3.0 for the
  apps, MIT for the keyboard) and to follow the [code of conduct](CODE_OF_CONDUCT.en.md).
