[🇧🇷 Português](../16-portar-para-outra-placa.md) · 🇺🇸 English

# Porting Brisa to another tablet

This guide is for anyone with a tablet sitting in a drawer who wants to try Brisa on it. First, check in
[Compatibility](compatibility.md) whether its processor is 🟢 or 🟡.

## What changes and what stays

| Stays the same (hardware-independent) | Changes (board-specific) |
|---|---|
| interface: home screen, menu, quick panel, Settings, keyboard | **DTS** (*device tree*): screen, touch, buttons, PMIC, Wi-Fi, battery |
| app store and all the apps | **U-Boot**: the board's *defconfig* (DRAM, boot display) |
| build (`03`) and publishing scripts | **kernel**: the family *defconfig* (`sunxi`, `multi_v7`, `x86_64`...) and drivers |
| A/B network updates, watchdogs, power management | touch firmware (some controllers) and Wi-Fi firmware |
| | touch calibration and keys (`LRADC` in our case) |

Everything specific to this tablet is in `buildroot-ext/board/ainol-novo7/` and `buildroot-ext/configs/ainol_novo7_defconfig`.

## Recommended path (Allwinner, booting from microSD)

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

## First-boot checklist

- [ ] U-Boot comes up (console message or logo on screen)
- [ ] the kernel boots and the USB console appears
- [ ] the screen lights up at the right resolution (`/sys/class/graphics/fb0/virtual_size`)
- [ ] touch responds (`evtest`); then calibrate in Settings → Touch
- [ ] Wi-Fi: the interface shows up in `ip link`
- [ ] battery and charging: `/sys/class/power_supply/`
- [ ] buttons: `evtest` (volume and Home)

## Other architectures

Buildroot builds for 32/64-bit ARM, x86 and MIPS. For an x86 tablet (Intel Atom), for example:

- start from Buildroot's `configs/pc_x86_64_efi_defconfig` and add our `buildroot-ext` (`BR2_EXTERNAL`);
- copy the package lines (`BR2_PACKAGE_*`), the overlay and the `post-*` scripts from our *defconfig*;
- switch Mesa's GPU driver (lima → iris/crocus) and Xorg's;
- Brisa's apps (C + cairo + Xlib) need no changes.

## What we learned

- **Measure before you change things:** the project diary (`docs/03-diagnostico-e-achados.md`, in Portuguese) has
  every problem we hit, with cause and fix: DRAM, NAND, Wi-Fi hanging the USB bus, touch drifting at the edges,
  BusyBox quirks...
- **NAND is the hardest part.** Leave it for last (or never): microSD is enough.
- Open an *issue* on [brisa-os](https://github.com/Brisa-OS/brisa-os/issues) telling us about your tablet: we will
  help where we can.
