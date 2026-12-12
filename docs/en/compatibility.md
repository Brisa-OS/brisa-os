[🇧🇷 Português](../15-compatibilidade.md) · 🇺🇸 English

# Compatibility: will Brisa run on my tablet?

Brisa was built and tested on **one** device, the Ainol Novo 7 Rainbow (Allwinner A13). But almost everything in it
is hardware-independent: the interface, the app store, the apps and the build scripts. Everything specific to this
tablet lives in a single folder (`buildroot-ext/board/ainol-novo7/`). This page collects our assessment of **where
Brisa is most likely to run** and how much work each case takes.

> **Nothing here has been tested outside the Ainol Novo 7 Rainbow.** These are estimates based on each chip's
> support in the official (*mainline*) Linux kernel, in U-Boot and in the free GPU driver. If you try it, please
> open an *issue* with the result: that is how this list will grow.

## How to find out your tablet's processor

- On Android: apps such as *CPU-Z* or *AIDA64* show the SoC (e.g. "Allwinner A13", "sun5i", "RK3188").
- Opening the tablet: the name is printed on the main chip, and the board usually has a code (ours: `SC3076N_V02`).
- The [linux-sunxi wiki](https://linux-sunxi.org/Category:Devices) lists hundreds of Allwinner tablets, with board
  photos and what already works.

## Levels

| Level | Meaning |
|---|---|
| 🟢 **Nearly ready** | same processor and same board family: swap the DTS (screen, touch, buttons) and test |
| 🟡 **Easy to adapt** | processor with great mainline Linux support and a GPU with a free driver; the work is the board |
| 🟠 **Possible, with work** | partial mainline support (GPU, power or Wi-Fi incomplete) |
| 🔴 **Hard** | no mainline support: only the vendor's old kernel |

## By processor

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

## Why Allwinner is the easiest

- **You can't brick it:** every Allwinner chip has **FEL** mode in ROM (USB). Even with the internal memory wiped,
  U-Boot and Linux can be loaded over the cable (`scripts/04-fel-boot-linux.sh`). That is how Brisa was developed.
- **Boots from microSD before internal memory:** a card is enough to test; the original Android stays intact.
- **The linux-sunxi community:** ten years of documentation on boards, DRAM, displays and touch.
- **Mali-400 GPU with a free driver (lima)** in Mesa: Brisa's interface is accelerated by it.

## Minimum requirements (estimate)

| Item | Minimum | Why |
|---|---|---|
| RAM | 256 MB (512 MB recommended) | the system uses ~33 MB of RAM; the rest is for apps |
| CPU | 1 GHz ARM Cortex-A7/A8 | that is what we have; everything was tuned for it (~3% CPU at idle) |
| Screen | 800×480 or larger | the interface was designed at 800×480; larger screens work, smaller ones were not considered |
| Touch | capacitive (I2C) with a mainline driver | Goodix, Silead (GSL1680, needs the firmware from Android), FocalTech, Elan... |
| Storage | 1 GB microSD | internal NAND is only used in our case (see `docs/11-nand-interna.md`, in Portuguese) |

## Next step

Found your processor in a 🟢 or 🟡 row? See [Porting Brisa to another tablet](porting.md).
