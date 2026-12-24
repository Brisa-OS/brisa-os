[🇧🇷 Português](GUIA.md) · 🇺🇸 English

# Brisa OS guide

Everything you need to understand the hardware, check whether Brisa runs on your tablet, port it and write apps. Installation and build are in the README.

1. [Hardware](#hardware)
2. [Compatibility](#compatibility)
3. [Porting to another tablet](#porting-to-another-tablet)
4. [Internal NAND](#internal-nand)
5. [Writing an app](#writing-an-app)
6. [Languages](#languages)

## Hardware

Brisa OS was built and tested on this device. On other hardware the DTS, U-Boot, drivers and touch calibration change; the interface, the store and the apps do not depend on it.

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

## Compatibility
Brisa was built and tested on **one** device, the Ainol Novo 7 Rainbow (Allwinner A13). But almost everything in it
is hardware-independent: the interface, the app store, the apps and the build scripts. Everything specific to this
tablet lives in a single folder (`buildroot-ext/board/ainol-novo7/`). This page collects our assessment of **where
Brisa is most likely to run** and how much work each case takes.

> **Nothing here has been tested outside the Ainol Novo 7 Rainbow.** These are estimates based on each chip's
> support in the official (*mainline*) Linux kernel, in U-Boot and in the free GPU driver. If you try it, please
> open an *issue* with the result: that is how this list will grow.

### How to find out your tablet's processor

- On Android: apps such as *CPU-Z* or *AIDA64* show the SoC (e.g. "Allwinner A13", "sun5i", "RK3188").
- Opening the tablet: the name is printed on the main chip, and the board usually has a code (ours: `SC3076N_V02`).
- The [linux-sunxi wiki](https://linux-sunxi.org/Category:Devices) lists hundreds of Allwinner tablets, with board
  photos and what already works.

### Levels

| Level | Meaning |
|---|---|
| 🟢 **Nearly ready** | same processor and same board family: swap the DTS (screen, touch, buttons) and test |
| 🟡 **Easy to adapt** | processor with great mainline Linux support and a GPU with a free driver; the work is the board |
| 🟠 **Possible, with work** | partial mainline support (GPU, power or Wi-Fi incomplete) |
| 🔴 **Hard** | no mainline support: only the vendor's old kernel |

### By processor

| Processor | Cores | GPU (free driver) | Level | Notes |
|---|---|---|---|---|
| **Allwinner A13** (sun5i) | 1× Cortex-A8 | Mali-400 MP1 (lima) | 🟢 | ours. 7" "Q8" tablets (800×480) have an official DTS (`sun5i-a13-q8-tablet`), which ours is based on |
| **Allwinner A10s / R8 / GR8** (sun5i) | 1× Cortex-A8 | Mali-400 MP1 (lima) | 🟢 | same family as the A13; the A10s has HDMI |
| **Allwinner A23** (sun8i) | 2× Cortex-A7 | Mali-400 MP2 (lima) | 🟡 | "Q8" A23 tablets have official DTS and U-Boot (`q8_a23_tablet_800x480`) |
| **Allwinner A33 / R16** (sun8i) | 4× Cortex-A7 | Mali-400 MP2 (lima) | 🟡 | same (`q8_a33_tablet_800x480`, `..._1024x600`); probably the best candidate after the A13 |
| **Allwinner A10** (sun4i) | 1× Cortex-A8 | Mali-400 MP1 (lima) | 🟡 | very well supported (e.g. Ainol Novo 7 Aurora) |
| **Allwinner A20** (sun7i) | 2× Cortex-A7 | Mali-400 MP2 (lima) | 🟡 | excellent support (Cubieboard, Banana Pi and tablets) |
| **Allwinner A64 / H3 / H5** | 4× Cortex-A53/A7 | Mali-400/450 (lima) | 🟡 | A64 in tablets and the PinePhone; the A64 is 64-bit (different toolchain) |
| **Rockchip RK3288** | 4× Cortex-A17 | Mali-T760 (panfrost) | 🟡 | Chromebooks and tablets; good mainline support |
| **Rockchip RK3066 / RK3188** | 2–4× Cortex-A9 | Mali-400 MP4 (lima) | 🟠 | partial mainline support (power, display and Wi-Fi usually take work) |
| **Amlogic S805 / S905** | 4× Cortex-A5/A53 | Mali-450 (lima) | 🟠 | more common in TV boxes than tablets; good community support |
| **Intel Atom Bay Trail / Cherry Trail** (x86) | 2–4 | Intel HD (i915, Mesa) | 🟡 | 8–10" Windows tablets; well supported by mainline. Another architecture: the *defconfig* changes, not the code |
| **Ingenic JZ4770** (MIPS) | 1 | Vivante GC860 | 🔴 | e.g. Ainol Novo 7 Paladin/Elf; only basic mainline support, no free GPU driver |
| **Older MediaTek MT65xx / MT81xx** | 2–4 | PowerVR / Mali | 🔴 | almost nothing in mainline Linux |
| **Spreadtrum / Unisoc, Actions, Telechips** | — | — | 🔴 | no mainline support |

### Why Allwinner is the easiest

- **You can't brick it:** every Allwinner chip has **FEL** mode in ROM (USB). Even with the internal memory wiped,
  U-Boot and Linux can be loaded over the cable (`scripts/04-fel-boot-linux.sh`). That is how Brisa was developed.
- **Boots from microSD before internal memory:** a card is enough to test; the original Android stays intact.
- **The linux-sunxi community:** ten years of documentation on boards, DRAM, displays and touch.
- **Mali-400 GPU with a free driver (lima)** in Mesa: Brisa's interface is accelerated by it.

### Minimum requirements (estimate)

| Item | Minimum | Why |
|---|---|---|
| RAM | 256 MB (512 MB recommended) | the system uses ~33 MB of RAM; the rest is for apps |
| CPU | 1 GHz ARM Cortex-A7/A8 | that is what we have; everything was tuned for it (~3% CPU at idle) |
| Screen | 800×480 or larger | the interface was designed at 800×480; larger screens work, smaller ones were not considered |
| Touch | capacitive (I2C) with a mainline driver | Goodix, Silead (GSL1680, needs the firmware from Android), FocalTech, Elan... |
| Storage | 1 GB microSD | internal NAND is only used in our case (see [Internal NAND](#internal-nand)) |

### Next step

Found your processor in a 🟢 or 🟡 row? See [Porting Brisa to another tablet](#porting-to-another-tablet).

## Porting to another tablet
This guide is for anyone with a tablet sitting in a drawer who wants to try Brisa on it. First, check in
[Compatibility](#compatibility) whether its processor is 🟢 or 🟡.

### What changes and what stays

| Stays the same (hardware-independent) | Changes (board-specific) |
|---|---|
| interface: home screen, menu, quick panel, Settings, keyboard | **DTS** (*device tree*): screen, touch, buttons, PMIC, Wi-Fi, battery |
| app store and all the apps | **U-Boot**: the board's *defconfig* (DRAM, boot display) |
| build (`03`) and publishing scripts | **kernel**: the family *defconfig* (`sunxi`, `multi_v7`, `x86_64`...) and drivers |
| A/B network updates, watchdogs, power management | touch firmware (some controllers) and Wi-Fi firmware |
| | touch calibration and keys (`LRADC` in our case) |

Everything specific to this tablet is in `buildroot-ext/board/ainol-novo7/` and `buildroot-ext/configs/ainol_novo7_defconfig`.

### Recommended path (Allwinner, booting from microSD)

Skip the internal memory (NAND/eMMC): **test everything from the microSD card**. The original Android stays there,
and removing the card brings everything back.

1. **Set up** (Linux x86_64, ~15 GB free on a local disk, not a network share):
   ```bash
   git clone https://github.com/Brisa-OS/brisa-os && cd brisa-os
   scripts/03-build-linux.sh    # fetches Buildroot 2024.02.6 by itself and builds the Ainol image (1–3 h the first time)
   ```
   Building the original image once confirms your environment works before you touch the board. The work folder
   is `~/build/ainol-a13` (change it with `WORK=`).
2. **Copy the board** and give it a new name:
   ```bash
   cp -r buildroot-ext/board/ainol-novo7 buildroot-ext/board/my-tablet
   cp buildroot-ext/configs/ainol_novo7_defconfig buildroot-ext/configs/my_tablet_defconfig
   ```
   In the new *defconfig*, replace `ainol-novo7` with `my-tablet` in the paths.
3. **DTS:** find a close DTS in the kernel (`arch/arm/boot/dts/allwinner/`), e.g. `sun8i-a33-q8-tablet.dts`, and
   adjust the screen, touch and buttons. Start with the official DTS **unchanged**: if the screen lights up and the
   console appears, the rest is fine-tuning.
4. **U-Boot:** in `BR2_TARGET_UBOOT_BOARD_DEFCONFIG`, use your board's (`ls configs/ | grep -i q8` in U-Boot). The
   critical setting is **DRAM**: if U-Boot does not come up, compare with Android's `script.bin`/`sys_config.fex`.
5. **Kernel:** the `linux.fragment` enables what we use (lima, sun4i-drm, touch, Wi-Fi); add your board's drivers.
6. **Card image:** `genimage.cfg` already produces an `sdcard.img`. Write it with `dd` or balenaEtcher and power the
   tablet on with the card inserted (Allwinner chips try microSD before internal memory).
7. **No display?** Use **FEL**: hold Volume + (or the "uboot" button, it varies) while powering on with the USB cable
   connected to your computer, and load everything into RAM with `scripts/04-fel-boot-linux.sh`. It is the fastest
   way to test a DTS and kernel.
8. **USB console:** Brisa brings up a serial console on the OTG port (`/dev/ttyACM0` on your computer): you see the
   boot and get a shell even without a display.

### First-boot checklist

- [ ] U-Boot comes up (console message or logo on screen)
- [ ] the kernel boots and the USB console appears
- [ ] the screen lights up at the right resolution (`/sys/class/graphics/fb0/virtual_size`)
- [ ] touch responds (`evtest`); then calibrate in Settings → Touch
- [ ] Wi-Fi: the interface shows up in `ip link`
- [ ] battery and charging: `/sys/class/power_supply/`
- [ ] buttons: `evtest` (volume and Home)

### Other architectures

Buildroot builds for 32/64-bit ARM, x86 and MIPS. For an x86 tablet (Intel Atom), for example:

- start from Buildroot's `configs/pc_x86_64_efi_defconfig` and add our `buildroot-ext` (`BR2_EXTERNAL`);
- copy the package lines (`BR2_PACKAGE_*`), the overlay and the `post-*` scripts from our *defconfig*;
- switch Mesa's GPU driver (lima → iris/crocus) and Xorg's;
- Brisa's apps (C + cairo + Xlib) need no changes.

### What we learned

- **Measure before you change things:** the [CHANGELOG](CHANGELOG.en.md) sums up
  every problem we hit, with cause and fix: DRAM, NAND, Wi-Fi hanging the USB bus, touch drifting at the edges,
  BusyBox quirks...
- **NAND is the hardest part.** Leave it for last (or never): microSD is enough.
- Open an *issue* on [brisa-os](https://github.com/Brisa-OS/brisa-os/issues) telling us about your tablet: we will
  help where we can.

## Internal NAND

The system runs from internal storage (Hynix H27UBG8T2BTR NAND, 4 GB MLC), with no microSD:

- **SLC mode:** the MLC NAND uses only the "fast" page of each pair (~2 GB usable, far more reliable). The kernel needs the
  Hynix BTR page-pairing scheme (patch in `patches/linux/`).
- **Boot:** SPL, U-Boot and kernel live outside UBI (U-Boot 2024.10 does not understand SLC mode). Each part is written in
  **full blocks**, padded to the end: the last page of an incomplete MLC block rots within days.
- **UBI:** volumes `sistema` (boot selector), `sistema-a` and `sistema-b` (A/B updates with automatic rollback) and `dados`.
- **Flashing:** only through FEL mode (USB cable), with scripts `13` (system), `14` (boot, read back and compared) and `15` (everything).
- **Updates:** over the network, into the slot not in use; a new kernel comes in through `kexec`, no cable.

## Writing an app

Native apps are C + cairo + Xlib, using the shared library [brisa-base](https://github.com/Brisa-OS/brisa-base) (`estacao.h`):

- **Touch first:** targets of at least 44 px (the touch zone is larger than the drawing), full screen, nothing that needs a
  mouse or physical keyboard; the field being edited always stays above the on-screen keyboard.
- **Single instance:** tapping the icon again brings the window to the front (`est_unico`); viewers swap the file.
- **Light:** no busy loops; when idle the app does not wake the CPU. Measure CPU and forks before publishing.
- **GPU (lima):** a GL app tears everything down before exiting (`glFinish`, textures, renderer and window); skipping it hangs the next GL app.
- **Passwords:** never written to disk; use the vault in [brisa-senhas](https://github.com/Brisa-OS/brisa-senhas).
- **Automated test:** every app ships a test that runs on the tablet with nobody touching it (virtual touch through `uinput`,
  `xdotool`, `captura`) and writes PASS/FAIL per step.
- **Store:** the app becomes a recipe in `buildroot-ext/loja/receitas/<id>.receita` (fields `PACOTE`, `REV`, `JANELA`, `UNICO`...);
  see the "create your own store" guide in [brisa-loja](https://github.com/Brisa-OS/brisa-loja).

## Languages

Portuguese is the main language; English is an option (Settings → Display → Language), switched live, no reboot.

- **C:** `idioma.h` (in brisa-base). The Portuguese text is the key: `_("Memória")`. Portuguese has no catalog (zero cost).
- **Shell:** `idioma.sh`, with `t_var VAR "Texto"` (builtins only, no process).
- **Catalog:** one per program, in `package/<app>/idiomas/en.txt` (lines `portuguese = english`); each repository carries its own translation.
- **Store:** `NOME_en` and `DESCRICAO_en` in the recipe.
- New translations are welcome: see [CONTRIBUTING](CONTRIBUTING.en.md).
