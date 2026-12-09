# Ferramentas, firmwares locais e links

## Ferramentas
- `sunxi-fel` (sunxi-tools): `/usr/bin/sunxi-fel`, já instalado.
- PhoenixSuit V1.04 / V1.09 / V1.10 (Windows): `../2. Generic Firmware -  Por Processador/AllWinner A10 - A13 - A20/Software/`.

## Firmwares A13 já existentes no NAS (origem não verificada; conferir hash)
Pasta: `../2. Generic Firmware -  Por Processador/AllWinner A10 - A13 - A20/AllWinner A13/`
- `A13+Q88+software+0309-gsl1680..20121108-Q8-V0709.rar`
- `A13_Android_for_A13_allwinner_4.0.4_21102012_[TechKnowForum.net].7z`
- `A13_Q8_V6.6_20130625_OCOCCI_GSL1680_ARD10_rtl8188_2cam_siv121d_by_sassylinn.rar`
- `hero tab a13 q8 gsl 1680 ore v2.6 11-01-2013.img`
- `t730-mainboard-v6.1 ... .img`, `a13 ktf2227p.rar`, `f761k-mainboard-v3.0.0/`, `Allwinner A13 Generic/`
- Fora dessa pasta: `../730-Alphard-A13-touchgsl1680-7-inch-RTL8188.rar`, `../Genesis GT-7200 SKMtek/GT7200_..._A13_...img`

⚠️ Existe também `AllWinner A20/Ainol Rainbow Allwinner A20/`. **É A20, não serve para esta placa (A13).**

✅ O controlador do touch é o **GSL1680** (na placa-mãe), o mesmo das imagens Q8 "gsl1680" acima, que são candidatas. Cada imagem traz o firmware de um painel; testar até achar o que bate com o LT70020A1. Também é preciso Wi-Fi MT7601, que a maioria dessas imagens (RTL8188) não traz.

## Referências
- linux-sunxi wiki: A13, FEL, U-Boot (`q8_a13_tablet_defconfig`)
- Datasheet do A13 v1.4: linux-sunxi.org
