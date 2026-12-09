# Hardware — identificação (fotos de 2026-11-23)

**Placa:** **SC3076N_V02_12090800**, placa A13 genérica (revisão V02, 09/2012), usada por várias marcas.
- Etiqueta: `SC3076N-V02-12121900-AB` / `YLS20130517048850` (produção em 17/05/2013), com DL, FCT e QC marcados.
- Serigrafia adicional: `QL20 13.20`.
- Marca/modelo do tablet: provável **Ainol Novo 7 Rainbow** (pelo touch LT70020A1), mas não confirmado. Há relatos da mesma placa no Cherry Mobile Fusion Air. **Para buscar firmware, usar o ID da placa, não a marca.**

| Item | Marcação vista | Conclusão |
|---|---|---|
| SoC | Allwinner A13, D1083CA | Cortex-A8, sun5i, sem HDMI. FEL ID esperado `0x1625` |
| PMIC | **X-Powers AXP209** | Confirmado. É o mesmo do DT `sun5i-a13-q8-tablet` |
| RAM | 2× SK Hynix H5TQ2G83EFR | DDR3 de 2 Gb (x8) cada = **512 MB**, barramento de 16 bits |
| NAND | Hynix H27UBG8T2BTR (FLASH1, TSOP-48) | 32 Gb = **4 GB**, MLC |
| FLASH2 | Footprint BGA vazio | Não populado |
| Wi-Fi | **Trocado em 08/12 por RTL8188EUS** (`0bda:0179`, driver `rtl8xxxu`, firmware `rtl8188eufw.bin`, MAC do antigo via `/mnt/sd/wifi-mac`). Original: módulo **IMLK033A V1.0** com **MediaTek MT7601UN** (cristal de 40 MHz) | Wi-Fi USB 802.11n de 1 antena. Linux: driver mainline `mt7601u` + `mt7601u.bin` (linux-firmware) |
| Touch (sensor) | Flex LT70020A1, conector de 30 pinos | Sensor capacitivo **passivo** (sem controlador no flex). Peça vendida como touch do Novo 7 Rainbow (186×115 mm) |
| Touch (controlador) | **Silead GSL1680** (02E0H7P350N), na placa-mãe ao lado do conector de 30 pinos | I2C. Linux: driver mainline `silead` (`silead,gsl1680`) + `silead/gsl1680.fw` **específico do painel** |
| Footprint QFN vazio | Acima do GSL1680 | Controlador alternativo de outra variante da placa (não populado) |
| CAT_TP | Conector vazio | Alternativa para touch de 6 pinos (não usado) |
| LCD | ZWBOE7D50PIN-100-28-15LED, conector "LCD" | 7", RGB de 50 pinos, provável 800×480, backlight de 15 LEDs |
| Bateria | JZ 3065?0P, 3,7 V, 2300 mAh, 8,51 Wh | Ligada nos pads "BAT" |
| Conectores (verso) | micro-USB (OTG), slot TF (microSD), DC, MIC, RESET | — |
| Outros | CAMERA (câmera única), MOTOR, SPK, P2 de fone | — |

## Pendências
- Pads de UART (TX/RX/GND) no PCB.

## Firmware do touch (ponto crítico)
O GSL1680 recebe na inicialização um firmware/calibração **específico do painel**. Com o firmware errado, o touch fica invertido, desalinhado ou morto (é o problema relatado nos fóruns com esta placa).
- **Android:** as imagens A13 "gsl1680" do NAS são candidatas, mas cada uma traz o firmware de um painel. É preciso testar.
- **Linux:** extrair o firmware do driver gslX680 (array no `.ko` ou no fonte) de uma imagem Android que funcione e converter para `silead/gsl1680.fw` (ferramentas da comunidade: `gsl-firmware` / `fw_extractor`).

## Observações
- U-Boot mainline: `q8_a13_tablet_defconfig` é o candidato inicial (A13 + AXP209 + LCD RGB).
- Console serial: no A13 o padrão é a UART1 (PG3/PG4). A UART0 é multiplexada nos pinos do microSD (PF2/PF4) e pode ser usada com um microSD breakout.
- Android: a imagem precisa ter driver **MT7601** (Wi-Fi) e **GSL1680 com o firmware deste painel**. As imagens Q8 genéricas costumam vir com RTL8188 (sem Wi-Fi nesta placa), mas o touch GSL1680 é compatível.
