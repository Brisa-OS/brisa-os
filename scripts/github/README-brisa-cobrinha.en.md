[🇧🇷 Português](README.md) · 🇺🇸 English

# Brisa Cobrinha (Snake)

**The snake game, made for fingers.** Eat, grow and don't bite yourself: speed goes up with length and your best
score is kept.

Written in C with cairo and Xlib for the **[Brisa OS](https://github.com/@DONO@/brisa-os)** tablet (one core at
1 GHz, 512 MB of RAM, 800×480 screen). It replaced nSnake in a terminal, which was unplayable on the tablet: here
each step only redraws the cells that change (head, neck, tail, food). It is in the Brisa store, under **Games**.

## How to play

- **Big direction pad** next to the field (≥ 76 px, with a touch area larger than the drawing): the snake turns
  **on touch**, without waiting for release, and queues up to 2 turns for quick curves.
- **Swiping** on the field also turns the snake.
- Nothing covers the game: the controls live in the window itself.
- **⚙ Settings:** pad side (right or left), button size and spacing.
- Keyboard (optional): arrows, `P`/space pause, `Enter` restart, `Esc` quit.
- Best score is saved in `~/.estacao/cobrinha.recorde`.

## Contents

- `src/cobrinha.c`: the whole game (one file);
- `idiomas/en.txt`: English translation catalog;
- `Config.in` and `cobrinha.mk`: Buildroot package (BR2_EXTERNAL of `brisa-os`).

## Build

Inside `brisa-os`, through `scripts/03-build-linux.sh`. Outside it, on Linux with X11 and cairo, with the headers
from [brisa-base](https://github.com/@DONO@/brisa-base) (`estacao.h`, `idioma.h`):

```bash
gcc -std=gnu99 -O2 -I<path to brisa-base> src/cobrinha.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm -o cobrinha
```

@HARDWARE@

@AUTORES@

## License

GPL-3.0 or later.
