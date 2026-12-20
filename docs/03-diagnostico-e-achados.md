# Diário de diagnóstico e achados

Formato: data, quem executou, o que foi feito, resultado e conclusão. Entradas novas no fim.

---

## 2026-11-23 — Identificação por fotos (Claude do chat)
- **Feito:** análise de 4 fotos da placa e pesquisa das marcações.
- **Resultado:** A13 + 512 MB DDR3 + 4 GB NAND. Touch LT70020A1 = peça do Ainol Novo 7 Rainbow. LCD de 7" com 50 pinos.
- **Conclusão:** placa provável do Novo 7 Rainbow ou clone.

## 2026-11-23 — Ambiente (Claude do chat via Desktop Commander)
- `sunxi-fel` presente em `/usr/bin/sunxi-fel`.
- `lsusb`: nenhum dispositivo Allwinner conectado no momento.
- Nenhum `/dev/ttyUSB*` / `/dev/ttyACM*` presente.

## 2026-11-23 20:45 — Fotos adicionais (Claude do chat)
- **Feito:** análise de 3 fotos novas (PMIC, módulo Wi-Fi e verso do PCB) e pesquisa do ID da placa.
- **Resultado:**
  - PCB: `SC3076N_V02_12090800`; etiqueta `SC3076N-V02-12121900-AB`, `YLS20130517048850`.
  - PMIC: X-Powers AXP209.
  - Wi-Fi: módulo IMLK033A V1.0 com MediaTek MT7601UN (USB).
- **Pesquisa:** o ID SC3076N_V02_12090800 aparece em fóruns como placa A13 genérica de câmera única. Usuários relatam touch não funcionando com firmwares de outras placas, e um relata ter usado o firmware do Cherry Mobile Fusion Air. Existe firmware publicado como "A13-SC3076N-V02-1209080" (blog de serviço, origem não verificada).
- **Conclusão:** buscar firmware pelo ID da placa. A trilha Linux ficou mais favorável (AXP209 igual ao DT Q8 e driver mainline `mt7601u`). O touch continua sendo a principal incógnita.

## 2026-11-23 20:50 — Controlador do touch (Claude do chat)
- **Feito:** foto do CI ao lado do conector de 30 pinos.
- **Resultado:** Silead **GSL1680** (02E0H7P350N) na placa-mãe. O flex LT70020A1 é o sensor passivo. Há um footprint QFN vazio acima (controlador alternativo não populado).
- **Conclusão:** Fase 0 concluída. O touch é compatível com as imagens Q8 gsl1680 e com o driver mainline `silead`, mas depende do firmware específico do painel, que é a principal incógnita. Próximo passo: Fase 1 (FEL).

## 2026-11-23 21:00 — Início da execução (Claude do terminal)
- **Ambiente:** dependências instaladas pelo Alan (`gcc-arm-linux-gnueabihf`, bison, flex, swig, dtc). `sunxi-fel` funciona sem sudo (regra udev `MODE=0666` em `/lib/udev/rules.d/60-sunxi-tools.rules`).
- **Build:** feito em disco local (`~/build/ainol-a13`), porque o NAS é CIFS (lento e com symlinks problemáticos). Os binários vão para `build/` e os logs para `logs/`.
- **U-Boot v2024.10 `q8_a13_tablet_defconfig`:** ✅ compilado (`scripts/01-build-uboot.sh`). `TOOLS_MKEFICAPSULE` foi desligado (exige libgnutls-dev e não é usado). Config de DRAM: clock de 384 MHz, ZQ 123, EMR1 4. LCD já configurado para 800×480 RGB, backlight no PB2 (PWM) e AXP GPIO1, alimentação no AXP GPIO0. Por isso, ao carregar o U-Boot via FEL, o console deve aparecer no LCD mesmo sem serial.
- **Fase 1/2:** `scripts/02-fel-contato-e-dram.sh` fica em espera até a placa aparecer em FEL. Ele roda version, SID e dump da SRAM (→ `backups/`), depois o SPL e o teste de DRAM (12 blocos aleatórios de 256 KiB espalhados pelos 512 MiB, com detecção de aliasing, mais um padrão fixo) e por fim carrega o U-Boot completo no LCD.
- **Trilha A:** árvore `buildroot-ext/` (BR2_EXTERNAL) com o DTS `sun5i-a13-ainol-novo7.dts` (base Q8, GSL1680 habilitado em I2C1 0x40, `firmware-name = silead/gsl1680-ainol-novo7.fw`), kernel 6.1.100 `sunxi_defconfig` + fragmento (silead e mt7601u como módulo), U-Boot com `BOOTDELAY=0`, rootfs mínimo com shell automático no tty1, imagem `sdcard.img` e initramfs para teste via FEL (`scripts/03-build-linux.sh`, `scripts/04-fel-boot-linux.sh`).
- **Firmwares do NAS:** todos são LiveSuit `IMAGEWTY` **criptografados (RC6)**; os .rar/.7z/.zip só contêm o .img. Sem um desempacotador (ex.: `awutils`/`awimage`), não dá para extrair o `gslX680.ko` nem o `sys_config.fex`. O clone/compilação do `awutils` foi bloqueado pelo controle de permissões do Claude Code e aguarda decisão do Alan.

## 2026-11-23 21:20 — Tentativa de FEL (Claude do terminal + Alan)
- **Feito:** placa ligada ao PC pelo micro-USB OTG, com 2 cabos diferentes.
- **Resultado:** nenhum evento USB no `journalctl -k` (nem erro de enumeração). Em seguida o tablet **parou de ligar**.
- **Hipótese principal:** bateria em descarga profunda (o AXP209 desliga no pico de consumo do boot). Hipóteses secundárias: botão Power/AXP, ou um bootloader residual na NAND que impede o FEL.
- **Ação:** carregando pelo conector DC durante a noite.
- **Próximos passos (24/11):**
  1. Verificar sinais de vida (backlight, LED). Medir a bateria nos pads BAT (esperado ≥3,7 V) e o VBUS.
  2. Se ligar e não aparecer no USB: microSD com `/usr/share/sunxi-tools/fel-sdboot.sunxi` gravado no offset de 8 KiB (`dd ... bs=1024 seek=8`; ⚠️ sudo + confirmação do dispositivo). A BROM tenta o SD antes da NAND, então isso força o FEL.
  3. Rodar de novo `scripts/02-fel-contato-e-dram.sh`.

## 2026-11-23 21:40 — Extração dos firmwares Android e build da Trilha A (Claude do terminal)
- **awutils** (github.com/Ithamar/awutils, commit 3f1cbb2) foi aprovado pelo Alan. O código foi revisado: sem rede nem `system()`. Compilado só o `awimage`, em `~/build/ainol-a13/tools/awutils`.
- **`scripts/05-extrair-firmwares.sh`** processa as imagens A13 do NAS → `firmwares/extraidos/<slug>/` (sys_config.fex, seções ctp/lcd/dram, build.prop, módulos .ko, firmwares GSL) e gera o `RESUMO.tsv`. Ferramentas próprias: `scripts/gsl_extract.py` (tabelas `fw_data` do gslX680.ko → formato `silead` mainline, pares u32 LE) e `scripts/simg2img.py` (Android sparse → raw, tolerante a imagem truncada).
- **Resultado:**

| Imagem | Android | Driver GSL | Firmwares | MT7601 |
|---|---|---|---|---|
| hero-q8-v2.6 | 4.0.4 | A13_gslX680.ko | GSL1680E_FW, GSLX680_FW | não |
| q8-v2.6-generic | 4.0.4 | A13_gslX680.ko | idênticos aos da hero | não |
| t730-v6.1 | 4.0.4 | gslX680.ko | 8 (OPD, CZY, YQ, SX, COB_RL, COB_YQ, 8_CY, 8_CZY) | não |
| f761k-v3.0 | 4.0.4 | gsl168x.ko | GSLX680_FW | não |
| a13-404-techknow | 4.0.4 | A13_gslX680.ko + gsl1680.ko | GSLX680_FW, GSL1680_FW (+ GSL1680_CFG, que é config e não firmware) | não |
| genesis-gt7200 | 4.0.3 | — | — (touch Goodix) | não |
| q88-0309, q8-v6.6-ococci, a13-ktf2227p, alphard-730 | — | — | **não extraídos**: .rar exige `unrar` (o 7-Zip do Ubuntu vem sem codec RAR); o q88 dá "Headers Error" (pode estar corrompido) | — |

- **13 firmwares GSL únicos** (por sha256). **Nenhuma imagem do NAS traz driver MT7601**, então o Android dessas imagens ficaria sem Wi-Fi nesta placa.
- **Confirmação de pinagem** (`sys_config` da hero): touch em I2C1, INT em PG11, wake/power em PB03; LCD 800×480 RGB, PWM em PB2, power/backlight em AXP GPIO0/1. Bate 100% com o DT `sun5i-a13-q8-tablet` mainline.
- **DRAM no Android:** 432 MHz, ZQ 0x7b, EMR1 0x0, EMR2 0x10, CAS 9, tpr0/1/2 = 0x42d899b7/0xa090/0x22a00. O U-Boot mainline usa 384 MHz e EMR1 4. Se o teste de DRAM falhar, testar esses valores.
- **Buildroot 2024.02.6** ✅ compilado: kernel 6.1.100, rootfs de 16 MB, `sdcard.img` de 129 MB, initramfs de 9,9 MB (`build/linux/`). DTB conferido (GSL1680 habilitado). Os 13 firmwares estão em `/lib/firmware/silead/cand/`, com o padrão `04-hero…GSL1680E_FW`.
- **Teste automático do touch:** com `touchteste` no cmdline (o boot via FEL já passa), o `/usr/bin/touch-teste` recarrega o `silead` com cada firmware e mostra no LCD por 15 s o nº de eventos e o min/max de X/Y. Basta o Alan arrastar o dedo nos cantos e fotografar a tela final.
- **`scripts/00-sessao-fel.sh`:** com uma única ligação em FEL, faz a Fase 1/2 (DRAM) e em seguida o boot do Linux com o teste do touch. Ficou em espera por 12 h a partir das 21:40.

## 2026-11-23 21:50 — Imagens .rar (Claude do terminal, após o Alan instalar o `unrar`)
- **alphard-730** (Android **4.2.1**, `ctp_name = gsl1680_cob_yq`): `gslX680.ko` com 10 firmwares, entre eles os novos T733_QL, T733_ZD e uma variante diferente de COB_YQ e CZY.
- **q8-v6.6-ococci** (4.0.4): **a única com `ctp_name = "gsl1680"` em 0x40**, igual ao DT. O `system` está truncado (256 de 512 MB) e foi lido com `debugfs -c`. O `gsl1680.ko` guarda os firmwares em `.rodata` sem símbolo; o `gsl_extract.py` ganhou um modo de varredura (pares com offset<0x100 começando no reg 0xf0, separados quando a página inicial se repete) → 2 tabelas (5709 e 4092 pares).
- **q88-0309**: rar com cabeçalho corrompido. **a13-ktf2227p**: rar protegido por senha. Os dois foram descartados.
- **Total: 19 firmwares GSL únicos** → `scripts/06-candidatos-touch.sh` monta o overlay (ococci primeiro, que também é o padrão). Rootfs recompilado (initramfs de 10 MB). Nenhuma imagem tem MT7601.

## 2026-11-23 22:00 — Firmwares reunidos no projeto (Claude do terminal, pedido do Alan)
- Nova pasta `firmwares/` (índice em `firmwares/LEIA-ME.md`): `android/` (10 imagens de origem, 3,6 GB, SHA256 idênticos aos originais do NAS), `extraidos/` (antigo `build/firmwares/`), `touch-gsl1680/` (19 únicos + `ORIGEM.tsv`) e `wifi-mt7601u/`.
- Os scripts 05 e 06 passaram a usar `firmwares/`; o novo script 07 copia as imagens de origem.

## 2026-11-23 22:10 — Boot por microSD (Claude do terminal)
- O cabo deve ser micro-USB **normal**, de dados. Um adaptador OTG põe o tablet em modo host e impede o FEL.
- Alternativa sem USB: subir o Linux direto do microSD (a BROM tenta o SD antes da NAND). `extlinux.conf` agora passa `touchteste`, então o teste dos 19 firmwares também roda no boot pelo cartão.
- `touch-teste` passou a usar `firmware_class.path=/tmp/fw` (o rootfs do cartão é somente leitura).
- `scripts/08-gravar-microsd.sh` grava o `sdcard.img` com travas (só removível/USB, <64 GB) e confere com `cmp`. Cartão alvo: `/dev/sdb` (1,9 GB, leitor USB "SD/MMC/MS PRO", antes com layout Android de 12 partições). O Alan autorizou apagar, sem backup.

## 2026-11-23 22:12 — ✅ Fase 1 e Fase 2 concluídas (Claude do terminal + Alan)
- **22:07 — 1ª ligação em FEL:** `1f3a:efe8` OK, `soc=00001625(A13)`, SID `16254288:504e5431:33303030:0c01aace` e SRAM salvos em `backups/`. O SPL padrão (CPU 1008 MHz, DCDC2 1,4 V) **travou** e a placa parou de responder.
- **Diagnóstico:** pelo código (`board/sunxi/board.c`), o travamento só podia vir da DRAM (`hang()`) ou de queda de alimentação ao subir tensão e clock. A bateria estava fraca (a placa já tinha desligado sozinha antes).
- **`scripts/09-build-spl-variantes.sh`:** 4 variantes, todas com CPU a 384 MHz e DCDC2 de 1250 mV: v0 (DRAM 384/EMR1 4), v1 (312/4), v2 (432/0), v3 (360/0). `02-fel-contato-e-dram.sh` ganhou a opção `--variante vN`.
- **22:10 — v0:** SPL retornou, **DRAM OK, 512 MiB** (12 blocos aleatórios + padrão fixo, sem aliasing). Registrador DRAMC `tpr0 = 0x42d899b7`, igual ao do Android. **Conclusão: a causa era alimentação, não DRAM.** Até a bateria estar boa, usar CPU baixo.
- **22:11 — Linux via FEL** com o U-Boot v0 + `cpufreq.off=1` (o kernel não sobe o clock): carregado em 28 s (~565 kB/s) e U-Boot iniciado. Aguardando o que o Alan vê no LCD (boot + teste do touch).
- **Pendente:** levar CPU baixo + `cpufreq.off=1` também para o Buildroot (o U-Boot do `sdcard.img` ainda usa 1008 MHz).

## 2026-11-23 22:25 — Console USB e diagnóstico pelo U-Boot (Claude do terminal + Alan)
- **Linux via FEL (22:11):** o LCD ficou apagado. Causa encontrada: `CONFIG_PINCTRL_AXP209` não estava ligado no `sunxi_defconfig`, então sem `axp_gpio` o panel/backlight ficam em probe adiado.
- **U-Boot `dbg`** (v0 + MUSB em gadget + CDC-ACM + `BOOTDELAY=-1`). O primeiro teste deu `g_dnl_register failed`: no sunxi, o caminho legado do gadget chama um `board_usb_init()` vazio. Corrigido com `patches/u-boot/0001-sunxi-board_usb_init-probe-musb-gadget.patch`. **O console USB funciona** (`/dev/ttyACM0`, `scripts/uconsole.py`, `scripts/10-fel-uboot-dbg.sh`). **O LCD acende no U-Boot**, com console de texto (Alan: "ligou a tela").
- **Leituras (AXP209 @ I2C0 0x34):** bateria **4,11 V** presente (sem carga), VBUS 4,84 V / 424 mA, ACIN 0 V (DC desconectado), DCDC2 = DCDC3 = 1,25 V, GPIO0 e GPIO1 em saída alta. **A bateria não estava fraca.** O travamento do SPL padrão (1008 MHz/1,4 V) segue sem explicação; manter 384 MHz até testar de novo.
- **I2C1:** 0x4C (acelerômetro, provável MMA7660) e 0x51 (RTC PCF8563). O GSL1680 não aparece no `i2c probe`, mas com **PB3 em saída alta** o reg `0xFC` de 0x40 retorna `00 00 82 a0` = **ID 0xA0820000 do GSL1680** ✅.
- **Correções no Linux:** `PINCTRL_AXP209`, `FB_SIMPLE`, `USB_G_SERIAL` + `U_SERIAL_CONSOLE` (shell em `ttyGS0`, console USB do Linux). U-Boot do Buildroot com 384 MHz/1250 mV. O `04-fel-boot-linux.sh` agora coleta diagnóstico pelo console USB (`scripts/linux-diag.txt`).

## 2026-11-23 22:40 — Linux desliga a placa: culpa do driver de reguladores do AXP209
- **Linux com os fixes (22:27):** o simplefb mostra o boot e logo depois **tela apaga e placa fica sem energia**. O console USB nunca aparece. Dump do `__log_buf` (phys 0x40DEE9F0) após voltar ao FEL veio **100% 0xFF**: a DRAM perdeu o conteúdo, ou seja, faltou energia (não foi travamento). Script `scripts/11-dump-log-kernel.sh`.
- **Bisseção por `initcall_blacklist`** (`04-fel-boot-linux.sh` agora aceita `EXTRA_ARGS`):
  - `axp20x_i2c_driver_init` bloqueado → **placa sobrevive**, tela acesa (getty do ttyGS0 falha porque o PHY USB depende do AXP).
  - Só `axp20x_regulator_driver_init` bloqueado → **sobrevive** também. **Culpado: driver de reguladores.**
- **DT mainline × Android (sys_config):** o Android usa DCDC2 1,40–1,45 V, DCDC3 1,2–1,3 V, LDO2 3,0 V, LDO3 3,3 V, LDO4 2,8–3,3 V. No mainline, `x-powers,dcdc-freq = 1500` (reg 0x37), LDO1 1,3 V, LDO3 3,3 V = `usb1_vbus-supply` (Wi-Fi MT7601 na USB1).
- **`scripts/12-axp-bisect.sh`:** repete cada escrita, uma a uma, pelo console do U-Boot dbg (LDO3 tensão → LDO3 on → reg 0x37 → LDO4 → DCDC3 1,3 V → DCDC2 1,4 V) e para no passo em que o console some.

## 2026-11-23 23:00 — ✅ Linux estável, shell pelo USB, touch funcionando (Claude do terminal + Alan)
- **Causa do desligamento: LDO3 do AXP209.** Pelo console do U-Boot dbg (`scripts/12-axp-bisect.sh`): escrever a tensão do LDO3 é inofensivo, mas **ligar o LDO3 (reg 0x12 bit 6) desliga a placa na hora**. O reg 0x37 já era 0x0a por padrão. No DT de referência, o LDO3 é `usb1_vbus-supply` ("vcc-wifi"). Correção no nosso DTS: `&usbphy { usb1_vbus-supply = <&reg_vcc3v3>; }`, então o LDO3 nunca é ligado.
- **Outras correções:** `rdinit=/sbin/init` removido do boot via FEL (pulava o `/init` do Buildroot, que monta o devtmpfs: sem `/dev/ttyGS0` nem `/dev/input/*`); `firmware-name` sem o prefixo `silead/` (o driver já o acrescenta); `uconsole.py` com escrita tolerante a EAGAIN.
- **Linux rodando:** shell pelo USB (`/dev/ttyACM0` ↔ `ttyGS0`), 463 MB livres, bateria 4,15 V, VBUS 5,13 V. Vídeo via simplefb (o sun4i-drm fica em probe adiado: `display-backend: supplier 1c01000.dram-controller not ready`, pendente).
- **Wi-Fi:** `mt7601u` carregado, mas nada na USB1 sem o LDO3. **Hipótese:** o módulo MT7601 (ou a linha do LDO3) está em curto. Próximo passo: medir a resistência LDO3→GND com a placa desligada, ou trocar o módulo Wi-Fi por um de sucata (RTL8188/8192, MT7601, RT5370).
- **Touch:** varredura automática (IRQs por firmware, Alan arrastando o dedo): 01–05 não rodam (status 0x00); 06–19 rodam (0x5A); só **16, 18 e 19** geraram interrupções. Teste guiado (`touch-guiado`, 5 s por canto, com horário):
  - **16 (hero-q8-v2.6 GSL1680E_FW): ✅** 1 dedo, sem fantasmas nem ruído solto. Bruto: sup.esq (438,780), sup.dir (453,13), inf.dir (5,10), inf.esq (13,778), centro (236,387).
  - 18 (t730 COB_YQ): eixo X invertido em relação ao 16, centro errado (434,357), menos eventos. ❌
  - O GSL reporta em **retrato 480×800**. DT: `touchscreen-size-x=480`, `size-y=800`, `inverted-x`, `inverted-y`, `swapped-x-y` → paisagem 800×480.
- **Firmware definitivo:** `firmwares/touch-gsl1680/gsl1680-ainol-novo7.fw` (= candidato 16, sha256 b8d4e9ee…). O `touchteste` saiu do cmdline. Pendente: verificar a orientação final num boot novo.

## 2026-11-23 23:20 — ✅ Touch validado e ✅ Wi-Fi funcionando (Claude do terminal + Alan)
- **Validação do touch (DT com swap e inversões, firmware 16):** sup.esq (19,37), sup.dir (779,45), inf.dir (784,446), inf.esq (14,446), centro (416,245). Paisagem 800×480 correta ✅.
- **O Wi-Fi não está com defeito.** O `axp20x-regulator.c` descreve exatamente o sintoma: *"On some boards, the LDO3 can be overloaded when turning on, causing the entire PMIC to shutdown without warning"*. A solução é `regulator-soft-start` (liga em 0,7 V e depois sobe).
- **Teste ao vivo no Linux** (i2cset): 0x29=0x00 (0,7 V), 0x25=0x08 (rampa do LDO3), liga bit 6 de 0x12, 0x29=0x68 (3,3 V). A placa sobreviveu e o **MT7601 enumerou** (`148f:7601`, ASIC 76010001, FW 0.1.00 build 7640, EEPROM ver 0b), `wlan0` subiu e o scan achou ~10 redes (−79 a −87 dBm; o sinal fraco pode ser da antena).
- **DTS:** removido o override de `usb1_vbus-supply`; `&reg_ldo3 { regulator-soft-start; regulator-ramp-delay = <1600>; }`. Pendente: validar num boot novo e testar conexão (precisa de SSID/senha do Alan).

## 2026-11-23 23:35 — ✅ Wi-Fi conectado à internet (Claude do terminal)
- **Boot limpo com o DTS novo (LDO3 com soft-start):** o MT7601 enumera sozinho em ~4 s e a placa não desliga ✅.
- **Rede:** o PC só tinha salva a "MinhaRede 5G" (5 GHz; **o MT7601 é só 2,4 GHz**). Usamos a "MinhaRede" (2,4 GHz, canal de 2452 MHz, WPA2-PSK/CCMP) com a mesma senha. A senha foi lida do NetworkManager do PC e só a **PSK derivada** (PBKDF2) foi enviada ao tablet, em `/tmp/wpa.conf` (RAM, 600). Senha e PSK não ficam no projeto.
- **Detalhe:** o `wpa_supplicant` do Buildroot foi compilado sem ctrl_iface, então a linha `ctrl_interface=` faz ele recusar o arquivo.
- **Resultado:** associado (−65 dBm), DHCP OK (IP na rede 192.168.23.0/24), **ping 8.8.8.8: 3/3, ~14 ms** ✅.
- **Pendente:** persistir a config de Wi-Fi na imagem do microSD (decidir com o Alan onde guardar a PSK) e subir o Wi-Fi automaticamente no boot.

## 2026-11-24 00:25 — Slot microSD: detecção OK, comunicação falha (Claude do terminal + Alan)
- **Slot original:** não travava o cartão. O Alan **substituiu o conector** por um de sucata.
- **Cartão 1** (1,9 GB, layout Android): passou a se apresentar com 25600 blocos (12,5 MiB) em qualquer leitor, com defeito. Descartado.
- **Cartão 2** (1,83 GiB): OK no PC. Gravado com `08-gravar-microsd.sh --wifi` (ext4 `rootfs` de 128 MB + `/etc/wpa_supplicant.conf` 600). A PSK temporária foi apagada do scratchpad.
- **No tablet (Linux via FEL):** o CD (PG0, gpio-192) funciona (hi sem cartão, lo com cartão), mas `mmc0: error -110 whilst initialising SD card` com os dois cartões (o 1 também com "card never left busy state"). **Boot pelo cartão 2:** a BROM não lê e cai em FEL.
- **`scripts/13-teste-slot-sd.sh`** (pelo FEL, mexendo direto no PIO): PF0..PF5 (D1 D0 CLK CMD D3 D2) em repouso = 1 (0x3f), **nenhum curto para GND e nenhuma ponte** entre pinos vizinhos. Sem o pull-up interno continuam em 1, ou seja, há **pull-ups externos** na placa, e o teste não diz se o cartão está alimentado.
- **Hipóteses:** pino aberto (solda fria) em CMD/CLK/D0, **falta de VDD no pino 4** ou pinagem do conector de sucata diferente do footprint. Próximo passo: multímetro (VDD pino 4 ↔ GND pino 6 ≈ 3,0–3,3 V; continuidade de cada pino até o pull-up/trilha).

## 2026-11-24 — DRM ativo e limite de CPU (Claude do terminal)
- **DRM:** `fw_devlink=permissive` resolve a dependência do `dram-controller`; o `sun4i-drm` liga backend + TCON, painel conectado em 800×480, lima (Mali-400) ativo. Imagem conferida pelo Alan ✅. Permanente nos bootargs.
- **Ciclo sem intervenção:** `reboot` → BROM (SD ilegível) → FEL → `04-fel-boot-linux.sh`.
- **CPU:** um degrau brusco do DCDC2 de 1,25 para 1,4 V não derruba a placa (testado ao vivo). Teste de estabilidade (md5 de 4 MB por 20 s por frequência, log em streaming): 432, 576 e 624 MHz com 0 erros; **720 MHz@1,35 V e 864 MHz@1,3 V = travamento duro** (repetido 2×). **Limite: 624 MHz** (tabela própria no DTS, `cpufreq.off` removido, governador schedutil). Pendente: testar 720–768 MHz com 1,45–1,5 V.

## 2026-11-24 10:15 — Estação (Etapa 1) no ar e travamentos
- **Sessão:** Xorg (modesetting em card1, libinput) + Matchbox WM (`-use_dialog_mode free`) + matchbox-panel (relógio, botões "Teclado" e "Clique direito") + **lançador próprio** (`buildroot-ext/package/lancador`, Xlib+Xft, fundo #dde8f3, botões a partir dos .desktop). RAM em repouso: **~27–30 MB**.
- **Problemas resolvidos:** o S40xorg do Buildroot subia um X sem WM (tela preta) → removido; getty duplicado no ttyGS0 → removido; matchbox-desktop dá segfault (bug de memset corrigido em `patches/matchbox-desktop`, mas continua dando segfault) → trocado pelo lançador próprio; matchbox-keyboard (fixo, sem ocultar, por cima de tudo) → trocado por **xvkbd** liga/desliga (`/usr/bin/teclado`, forçado como diálogo flutuante).
- **Touch:** calibrado com o `calibra-toque` próprio (`buildroot-ext/package/calibra-toque`): matriz `1.011077 0.004927 -0.008606 0.018490 1.094681 -0.050325` (erro em Y de até 28 px), em `/etc/X11/xorg.conf.d/99-calibracao-toque.conf`.
- **Testado pelo Alan:** Terminal, Navegador, Calibrar toque e htop abrem; o painel está ok.
- **Travamentos:** 2 travamentos totais com a interface rodando a 624 MHz (o console USB também para; o tablet não tem botão RESET, então não dá para ler o log da RAM). **Mudança:** CPU limitada a **576 MHz@1,30 V** (+50 mV) e DCDC3 de 1,25 para **1,30 V**.

## 2026-11-24 — 🏷️ ALFA 0.1: estação estável (Claude do terminal + Alan)
- **Causa dos travamentos: troca dinâmica de frequência do CPU** (cpufreq alternando 432↔576 MHz com mudança de tensão). Testes: travou com DRM e **sem** DRM (X fbdev sobre simplefb, que exigiu `Load "fbdevhw"` e `"shadow"` por causa do bind-now). **Com um único OPP fixo (576 MHz@1,30 V), não travou mais** (uso de vários minutos com todos os apps).
- Obs.: sem `fw_devlink=permissive` o sun4i-drm sobe sozinho por volta de 20 s (timeout do deferred probe). O DRM foi mantido.
- **Boot via FEL:** o U-Boot normal às vezes reseta ~8 s depois de iniciar (FEL fica pendurado). O `04-fel-boot-linux.sh` agora usa por padrão o **U-Boot dbg** e manda `source 0x43100000` pelo console ACM. Sem falhas desde então.
- **Standby** (`package/standby-tela`, S98standby): 30 s sem toque apaga o backlight (`bl_power=4`) e faz EVIOCGRAB no touch; o botão Power (axp20x-pek, KEY_POWER) acende/apaga. ✅ Testado.
- **Testado OK pelo Alan:** Calibrar toque, Navegador, Terminal, htop, fechar janelas, standby.
- **Não funciona:** botões "Teclado" (xvkbd) e "Clique direito" do painel. **Falta:** configurar o Wi-Fi pela interface.
- **Release salvo:** `releases/alfa-0.1/` (imagens + SHA256SUMS + .config do Buildroot/kernel/U-Boot + tarball do buildroot-ext/patches).

## 2026-11-24 11:30 — Travamentos voltaram depois da ALFA 0.1: suspeita no Wi-Fi ativo
- Depois da ALFA 0.1, 3 travamentos: (1) ao parar o gravador do console e abrir o xvkbd pelo console; (2) ~3 min após conectar o Wi-Fi (576 MHz, sem uso do console); (3) com o Wi-Fi conectado a 432 MHz fixo.
- **Diferença em relação à sessão estável da ALFA:** o Wi-Fi estava **desconectado** (só o wpa_supplicant padrão, sem rede). Hipótese: rádio MT7601 transmitindo (picos de corrente no LDO3) ou bug no mt7601u/EHCI.
- Plano: (a) uso sem Wi-Fi por ~10 min; (b) se ficar estável, Wi-Fi com `iw dev wlan0 set txpower fixed 1000` (10 dBm) e `iw dev wlan0 set power_save off`.
- SSH: o dropbear gera chave de host nova a cada boot (rootfs em RAM) → `scripts/ssh-tablet.sh` sem verificação de host key; espaços no caminho quebravam o `UserKnownHostsFile`.
- Botão do painel (`mb-applet-launcher`) nunca executa o comando → trocado por `package/botoes-tela` (botões flutuantes "Teclado" e "Clique dir", sempre por cima).

## 2026-11-24 12:40 — DRAM: parâmetros do Android falham; memtester a 312 MHz OK
- **Interface sem DRM** (be0/tcon0 desativados, X fbdev + `Load fbdevhw/shadow`), CPU fixo em 432 MHz, sem Wi-Fi, DRAM 384 MHz: **travou** de novo poucos minutos depois de a interface subir. DRM, Wi-Fi e cpufreq descartados como causa única.
- **DRAM com os parâmetros do Android** (432 MHz, EMR1=0) no init mainline: a placa cai logo ao gravar o U-Boot na RAM. Não serve.
- **DRAM a 312 MHz** (EMR1=4), U-Boot `build/uboot-variantes/dbg-312`: **memtester 300 MB por ~45 min** (Stuck Address, Random Value, Compare XOR/SUB/MUL/DIV/OR/AND, Sequential Increment, Solid Bits, Block Sequential, Checkerboard, Bit Spread ok; interrompido no Bit Flip), **sem falha e sem travar**.
- **Teste em andamento (12:38):** interface completa com a DRAM a 312 MHz, mantendo o resto igual ao último travamento.
- Modo de teste: `memtest` no cmdline (`EXTRA_ARGS`) roda o memtester e não sobe a interface (S97memtest/S99estacao).

## 2026-11-24 13:05 — 🎯 CAUSA DOS TRAVAMENTOS: associação do Wi-Fi
- Com os detectores de lockup e o kernel verboso no console USB (gravador passivo, `logs/console-travamento.log`), as **últimas mensagens antes do travamento** foram `wlan0: associated` e `Limiting TX power to 30 (30 - 0) dBm`, e depois silêncio total.
- O **`/etc/wpa_supplicant.conf` padrão do Buildroot** conecta em **qualquer rede aberta**: os testes "sem Wi-Fi" **não estavam sem Wi-Fi**. Os travamentos "minutos depois de a interface subir" = tempo até se associar a uma rede aberta da vizinhança. ALFA 0.1 e memtester não travaram porque não houve associação.
- Hipótese elétrica: TX do MT7601 → picos de corrente no LDO3 (o mesmo regulador que já desligava a placa sem soft-start).
- **Correção:** o conf padrão foi removido no post-build. **Próximo:** Wi-Fi com `iw dev wlan0 set txpower fixed 1000` (10 dBm) antes de associar; se ainda travar, trocar o módulo ou alimentá-lo pelo 3,3 V principal.
- Revisão: a DRAM a 384 MHz e o DRM provavelmente não tinham culpa (ficou DRAM 312 + sem DRM só como configuração de teste).

## 2026-11-24 14:40 — 🎯 Segundo culpado: laço de eco no console USB + ModemManager do PC
- O Alan viu **CPU a 100% no htop** por causa de um `sh`. O log do console mostrava `/bin/sh: /: Permission denied` e `~ #` em rajada.
- **Causa:** o `scripts/grava-console.py` (versão de ~10:20) abria `/dev/ttyACM0` **sem modo raw**. O tty do PC ecoava de volta o que o tablet mandava (prompt `~ # `), o shell do ttyGS0 tentava executar aquilo e respondia com mais texto → **laço infinito**, CPU 100% e USB inundado → "travamento". Corrigido (raw, sem eco).
- **ModemManager ativo no PC:** ele "sonda" todo ttyACM novo mandando comandos AT, que caem no shell do tablet. Regra udev proposta ao Alan: `ID_MM_DEVICE_IGNORE` para 0525:a4a7 e 1f3a:*.
- **Revisão:** vários "travamentos" desde as 10:20 podem ter sido esse laço (o gravador estava ligado). Os da manhã (cpufreq dinâmico) e os do Wi-Fi automático continuam sendo causas reais.
- **Configuração atual (teste):** CPU 576 MHz@1,40 V, DCDC3 1,35 V, DRAM 312 MHz, MBUS 200 MHz, X em 16 bpp.
- 24/11 15h: digitação com o xvkbd no Terminal validada pelo Alan ✅.

## 2026-11-24 16:10 — 🏷️ ALFA 0.3: internet funcionando
- NetSurf estava sem HTTP: o Buildroot só compila o fetcher se `BR2_PACKAGE_LIBCURL=y`. Adicionado (com OpenSSL). Relógio em 1970 impedia o HTTPS → `hora-internet` (chronyd -q após o IP) + RTC PCF8563 (`CONFIG_RTC_DRV_PCF8563`) + `hwclock -s` no boot.
- Wi-Fi com TX 10 dBm + power-save off: **33+ min conectado sem travar** (monitor SSH), navegação Google/Wikipédia OK.
- **Configurador `config-wifi`** (GTK2, `package/config-wifi`) testado pelo Alan: procurar, escolher, senha, conectar ✅.
- Observação: desconectar o cabo USB com o tablet ligado travou uma vez (a investigar; pode ser o gadget musb).
- Release: `releases/alfa-0.3/`.
- 24/11 16h40: apps (svkbd, MuPDF, feh, mc, MPD+mpc, ssh). Áudio: mixer liberado (S96audio); alto-falante desconectado internamente pelo Alan → validar no fim.

## 24/11 noite — memtest + DRM, microSD consertado
- Testes memtester 300M + DRM (264/312/384 MHz) "travavam" em 3–8 min: **teste inválido** — rootfs em RAM cresceu (~120 MB), sobrava quase nada → afogamento por falta de memória. S97memtest agora usa 60% de MemAvailable.
- microSD: **pino de GND mal soldado** no slot novo (achado pelo Alan). Cartão 2 GB preparado por `scripts/15-preparar-sd-dados.sh`: p1 boot 64M, p2 swap 512M, p3 dados (ext4). `S05cartao` monta swap, /root persistente e grava log do kernel (/dev/kmsg, sync por linha) em /mnt/sd/logs. Área do SPL antigo zerada (wipefs não apaga).
- **312 MHz + DRM + memtest dimensionado: 29 min, 0 falhas** → DRM não é o culpado; travamentos de UI provavelmente eram falta de memória (feh 4K etc.). Próximo: 384 e 408 MHz.
- Kernel 6.12.119 compilado em `build/linux-k612` (DTS em allwinner/), ainda não testado.
- DRAM padrão agora 384 MHz (384: 10 min OK; 408: 9 min OK mas 1 falha no envio FEL).
- Interface: lançador 2.0 (cairo, ícones, barra DOCK 20 px), botoes-tela com ícones, barra de música por ícones; matchbox-panel removido.
- Travamentos na interface às 21:19 e ~21:35, ambos logo após alterações AO VIVO (leitura de /dev/fb0; envio de binários por SSH). estado.log: ~295 MB livres, carga baixa → não é memória. Wi-Fi em 10 dBm. Decisão: não alterar ao vivo; só por imagem + boot.
- **24/11 23h — causa do "CPU >624 MHz trava":** o U-Boot fixa AXI/AHB para a frequência do boot (384 MHz → AXI=CPU, AHB=CPU/2) e o cpufreq do Linux não mexe nos divisores; acima de ~624 MHz AXI/AHB estouram. Foto do travamento: para logo após "changing to: 864000 KHz". Correção: `patches/u-boot/0002` (AXI/3, AHB/2 calculados para 1008 MHz), U-Boot `dbg-384-mbus200-axi3`. Resultado: 1008 MHz@1,40 V, ~9 min de stress-ng+x11perf sem travar. Depois: cpufreq dinâmico schedutil 1008/912/864/624/432/240 MHz.
- Lição: os testes de "controle" de 22:46/22:54 eram inválidos (script não mandava `source` para U-Boot fora de uboot-variantes/dbg; corrigido para `*dbg*`).
- **25–27/11 — espaço, Weston, rede e loja:** disco do notebook estourou; builds antigos arquivados no NAS (`backups/build-cache/`: br-out-kernel-6.1-beta01, br-out-k612-beta02, uboot-variantes-v0-v3), só um build ativo (`br-out-weston`, superset da BETA 0.2 + Weston/lima). Scripts 03/04/11 apontam para ele.
- **DHCP:** o tablet sumia da tabela do FortiGate porque o `udhcpc -q` saía depois do 1º lease e nunca renovava (ficava com o IP "por conta"). Correção: sem `-q` e com `-x hostname:ainol-novo7` (S40wifi e config-wifi). Reserva: 192.168.23.69 / MAC 02:00:00:00:00:01.
- **Rede:** Wi-Fi 192.168.23.0/24 não chegava ao NAS 192.168.10.30; FortiGate liberado só para TCP 8088 (tablet e notebook-Wi-Fi). Porta 80 (painel OMV) continua fechada para a Wi-Fi.
- **Loja de aplicativos** (ver `docs/07-loja-de-aplicativos.md`): nginx do OMV na 8088 servindo `loja/`; apps compilados no mesmo build e tirados da imagem (post-fakeroot); instalados no microSD com links simbólicos. 1º lote: editor, calculadora, área remota, LTris, LBreakout2, vídeos (mpv).
- `03-build-linux.sh` agora faz `<pkg>-dirclean` de todos os pacotes locais em todo build (armadilha: o Buildroot não recompila pacote local alterado).
- **27/11 — 1º boot Weston:** não subiu. Causas: (1) `seatd-launch` conflita com o seatd que o Buildroot já sobe como serviço → S99estacao passa a chamar `LIBSEAT_BACKEND=seatd weston`; (2) `WESTON_XWAYLAND` descartado pelo olddefconfig por falta de `LIBEPOXY` → sem `xwayland.so`, weston sai rc=1 em silêncio. Testado ao vivo (sem alterar arquivos): sem xwayland o Weston roda; **GPU Mali400 via lima ativa (GL ES 2.0)**, calibração do toque aplicada. Painel = `Unknown-1` no DRM.
- **Loja testada no tablet em área isolada (/tmp):** atualizar, instalar 2 apps com SDL compartilhada, remover, ativar (boot) — tudo OK. Achado: tar do BusyBox sem `-z` → `gzip -dc | tar -xf -`.
- **27/11 18h — imagem com GPU no X não subiu:** `Initramfs unpacking failed: write error` → rootfs descompactado parcialmente (sem /var/log → "Cannot open log file /var/log/Xorg.0.log"; sem Wi-Fi). Causa: RAM. Rootfs descompactado passou de 144 MB (Weston, ok) para 151 MB (Mesa GLX + demos); com 96 MB de CMA e o initrd compactado (68 MB) também na RAM, faltou memória na descompactação. Correção imediata: `cma=48M` (Weston usava ~35 MB de CMA; o lima tem MMU própria). Lição: o rootfs inteiro em RAM já come ~150 MB dos 463 MB → mover o rootfs para o SD (squashfs/ext4) é a grande economia de RAM.
- **27/11 18h20 — ALFA 0.6 (vertente leve) no tablet:** com `cma=48M` o boot ficou completo (292 MB livres). Achados: (1) X não subia: `modesetting_drv.so: undefined symbol: gbm_bo_get_plane_count` — o modesetting deste xserver (autotools/Buildroot) não é ligado à libgbm; solução: `Load "glamoregl"` na seção Module (carrega antes e traz a libgbm). (2) Com isso: **"glamor X acceleration enabled on Mali400"**. (3) Em 16 bits o GLX trava (glxinfo pendura; software dá BadValue); **em 24 bits: OpenGL 2.1 direto na Mali400, glxgears ~59 FPS (vsync 61,6 Hz)** → padrão passa a 24 bits (`prof=16` volta). (4) Wi-Fi: o mac80211 volta o TX para 20 dBm ao associar ("Limiting TX power to 30 dBm") — os 10 dBm eram aplicados só antes; agora reaplica depois da conexão e confere a cada 60 s. 1ª associação do boot deu timeout (28 s), a 2ª (39 s) conectou.
- **27/11 noite — 2º lote de correções (teste da ALFA 0.7):** (1) `system()` com SIGCHLD ignorado devolve -1 sempre → "não consegui copiar a imagem", "instale o Imagens" e ⌨ nunca verde; novo `est_sistema()` no estacao.h. (2) Relógio em UTC: a limpeza de fusos apagou o link `America → posix/America` do Buildroot; agora copia os arquivos reais (Brasil + UTC) e o fuso é escolhível nas Configurações (S05cartao aplica no boot). (3) Riscos azuis do teclado: o svkbd desenha o fundo do rótulo com altura 2×`fontsize` (fixo em 22) → invadia os vãos; patch 0003 (fontsize 16) + teclado 230 px. (4) Arquivos do overlay que foram para a loja continuavam no target/imagem (o Buildroot não apaga) → sobravam no menu após "Remover"; o post-fakeroot remove da imagem tudo o que as receitas trazem. (5) Loja com fila de ações; `lojactl remover` em uma passada (`grep -vxF -f`). (6) Retorno visual ao tocar (`est_realca`) em todos os apps; rolagem da coluna de categorias (menu e loja). (7) Tocador de música (mpg123 -R) e "Música (modo texto)" na loja; Calculadora foi para a loja.
- **27/11 noite — vídeo:** mpv decodificava por software (CPU) e travava; além disso o mpv do Buildroot vem sem OSC (sem Lua) e `--osc` fazia ele fechar ("Error parsing option osc"). **O VPU do A13 já está ativo**: `cedrus 1c0e000.video-codec: Device registered as /dev/video0`; variante sun5i-a13 = MPEG-2 + H.264 + VP8. Novo app "Vídeos" (pacote `videos`): GStreamer 1.22 playbin com decodificadores v4l2codecs (v4l2slh264dec/vp8/mpeg2, rank elevado) + glimagesink (GLES2/lima) na nossa janela (GstVideoOverlay); fallback gst-libav. Mostra "hardware (VPU)"/"software (CPU)". mpv vira "alternativo".
- **27/11 23h — vídeo, medições no tablet (Big Buck Bunny 360p H.264, 10 s):** decodificar só no VPU (v4l2slh264dec→fakesink) = **1,8 s** (0,5 s de CPU); no software (avdec_h264) = 13 s. O VPU do A13 entrega **NV12_32L32 (ladrilhado 32x32)**: o glimagesink recusa ("Unsupported bitdepth/chroma format") e o `videoconvert` desladrilha devagar demais (24 s só para desladrilhar; 30 s com xvimagesink). Solução: player `videos` 2.0 com appsink → desladrilha com memcpy de 32 bytes → texturas Y/UV → shader GLES2 (lima) converte YUV→RGB e escala. Exige o plugin `app` do gst1-plugins-base. Lição: no A13 o gargalo de vídeo é o formato ladrilhado do VPU, não a decodificação.
- **28/11 — vídeo (despriorizado pelo Alan):** `appsink`/`decodebin` + v4l2slh264dec → "Internal data stream error" ("Subclass failed to decide allocation"). Funciona com `filesrc ! parsebin` + decodificador explícito + `fakesink signal-handoffs`. Ficam **riscos verdes**: nos quadros crus do VPU há linhas de 32 B zeradas em posições fixas de cada bloco 32x32 (Y: linhas 12–15 e 28–31; UV: 4–7, 12–15, 20–23, 28–31), igual em todos os quadros. `DMA_BUF_IOCTL_SYNC` **não resolveu** (e subiu a CPU de sistema para ~41%); o tablet travou depois do teste ao vivo do binário em /tmp. Hipótese a investigar: o layout real não é NV12_32L32 simples (ou bug do cedrus/6.12 no A13). Código em `package/videos/src/videos.c` (não empacotado; a loja segue com videos-hw 1.0-3 com o bug do appsink). Padrão para vídeo continua sendo o mpv.
- **28/11 — armadilha do build:** o 03 copia o `buildroot-ext` com `rsync -a` (preserva a data). Mudança no `linux.fragment` feita durante outro build ficou com data anterior ao `.config` do kernel e **não entrou** (PPP faltando, zImage igual). Correção: `touch` no fragmento antes do build; conferir `CONFIG_*` no `.config` do kernel depois. `linux-reconfigure` manual usa a cópia local antiga (`~/build/ainol-a13/buildroot-ext-k612`).
- **28/11 — backup no NAS:** site `loja-a13` (8088) ganhou `location /backup/` (WebDAV PUT/DELETE, `auth_basic`, usuário `tablet`, senha só com o Alan e no SD do tablet). Pasta: `backups/tablet/` do projeto (ACL www-data + usuario). Testado: sem senha 401, PUT 201, DELETE 204; loja continua só leitura (PUT 403). Cópia do site antigo em `/root/loja-a13.antes-backup.*` no NAS. **`backups/tablet/` NÃO vai para o GitHub** (PSK do Wi-Fi e arquivos pessoais).
- **28/11 — X não subiu na imagem com bibliotecas compartilhadas:** a 1ª correção do `fecho` (usar dependências da config base para todo pacote da base) tirou o `libwayland` (o Mesa do build real tem Wayland pelo weston.fragment; na config base não) → glamor não carregou → "no screens found". Correção: só o `busybox` (dependências de ordem) usa a config base (`SO_ORDEM` no loja.py). Lição: conferir no cpio as bibliotecas do X (libwayland-server, libglamoregl) quando mexer nas exclusões.
- **28/11 — VPN "inusável" e teclado ruim (teste do Alan):**
  - Causa principal: o `teclado` usava `date +%s%N`; o BusyBox não tem `%N` → ficha com resolução de 1 s → um "mostrar" no mesmo segundo de um "esconder" não cancelava o fechamento: o teclado fechava no meio da digitação e o xterm redimensionava a cada pergunta. Corrigido (ficha = /proc/uptime + PID).
  - Perguntas campo a campo num xterm são ruins no toque: a VPN virou app nativo `vpn-fortinet` (campos Servidor/Usuário/Senha mascarada, Conectar/Desconectar, estado ao vivo, "confiar no certificado" em botões; modo compacto com o teclado aberto). O script `vpn` ganhou `salvar|ligar|confiar|estado`.
  - svkbd: o Shift funcionava, mas o desenho não mudava (rótulo = nome da tecla, sempre minúsculo; 2º rótulo escondido pelo patch 0002). Patch 0004: com Shift preso as letras ficam maiúsculas e as teclas mostram o símbolo do Shift; layout novo (números, ç, @ : / direto — Shift automático para símbolos do nível 2) e tela "?123" com todos os símbolos e acentos direto. Gerador: `scripts/gera-svkbd-0004.py`.
  - O tablet "sumiu" da rede porque estava no roteador do celular (10.166.97.x); o console USB (/dev/ttyACM0) serviu para diagnosticar.
- **28/11 — VPN não conectava:** causa era da infraestrutura (um dos ADs do Alan, usado na autenticação do FortiGate), não do tablet nem do 2FA. O comportamento no log ("Connected to gateway" sem "Authenticated" nem erro, até o timeout) é o mesmo de autenticação pendurada no servidor — vale lembrar no diagnóstico. Suporte a código 2FA e espera de 90 s ficaram no app.
- **28/11 — captura de tela não disparava:** Home + Volume − é impossível no A13: o LRADC é uma escada de resistores num único ADC (600/800/1150 mV); dois botões juntos dão outra tensão, não dois eventos. O `captura` em si funciona (testado por SSH: PNG correto, 40 KB). Novo gatilho: **segurar o Home ~1 s** (teclas) + botão **"Capturar tela"** no painel rápido (no lugar de "Teclado", que já tem ⌨ na barra).
- **28/11 — teclado cobria o campo em todos os apps:** medido com xdotool: a janela do app ficava 792x414 com o teclado aberto (0,250 800x230). Causa: o svkbd cria a janela com override-redirect (`!wmborder`) mesmo no modo dock → o Matchbox nunca a gerencia nem reserva espaço. Patch svkbd 0005: dock = janela gerenciada (o Matchbox trata como dock SOUTH e encolhe os apps).
- **28/11 — faixa de baixo do touch (teclado) "pouco sensível" (medido com evtest, 48 toques):** no meio da tela o dedo deriva 0–6 px entre apertar e soltar; na faixa de baixo, muitos toques derivam 10–36 px, com menos leituras (2–5). Tecla ≈ 72 px: o svkbd (a) trocava de tecla ao "deslizar" e (b) só digitava se o dedo soltasse na mesma tecla → toques perdidos. Patch svkbd 0009: tecla presa do aperto até soltar, digita a tecla apertada, e sem repetição de teclas (pedido do Alan). Também: dois alternadores abertos ao mesmo tempo roubavam o toque do calibrador (pendência: instância única) e há processos zumbis de apps abertos pelo lançador (pendência).
- **28/11 — documentação:** criado `docs/10-guia-de-apps.md` (premissas, regras de comportamento, base técnica, receita da loja, processo e checklist para apps novos); CLAUDE.md, docs/07, 08 e 09 atualizados com a ALFA 0.8.
- **28/11 — tecla "i" repetindo sem parar:** o svkbd invertia o estado da tecla a cada aperto; 2 apertos seguidos do touch a deixavam "solta" e o aperto adiado ia ao X sem o soltar → autorrepetição do servidor X. Patch svkbd 0010 (tecla normal sempre apertada; aperto adiado sempre recebe o soltar) + `xset r off` no .xinitrc. Teste do Alan: fileira de baixo melhorou; terminal encaixando no teclado e barra de rolagem aprovados.
- **28/11 — 🏷️ BETA 0.3** congelada em `releases/beta-0.3/` (= ALFA 0.8 + patch 0010): imagens, U-Boot FEL/SD, `config/` (buildroot.config, linux.config, buildroot-ext.tar.gz), catálogo da loja congelado, LEIA-ME e SHA256SUMS conferidos. Zumbis no tablet: 0.
- **28/11 — limpeza do notebook:** removidos `buildroot-ext` antigo, `fw/` vazio, árvore `u-boot` original (as mudanças da `uboot-dbg` = patches 0001/0002 do NAS) e o scratchpad; `awutils` copiado para `ferramentas/` no NAS. Ficam só arquivos de trabalho (14 GB). **Início da frente NAND** — ver `docs/11-nand-interna.md`.
- **28/11 — 🏷️ BETA 0.4 congelada** em `releases/beta-0.4/` (37 arquivos, SHA256 conferido): o tablet liga sozinho pela NAND, sem cabo e sem SD (teste do Alan: "Funcionou lindamente"). LEIA-ME com instalação do zero.
- **29/11 — Wi-Fi com várias redes salvas:**
  - script `wifi-redes` (salvar/preferir/esquecer/lista/aplicar; senha pelo stdin; prioridade = a mais recente;
    só a PSK) + Configurações → Wi-Fi:
    - "✓ salva" na lista, e o toque conecta sem senha;
    - "Redes salvas (N)" com Esquecer;
    - "Esquecer esta" apaga só a atual.
  - Instalado com `scripts/15-atualiza-tablet.sh` (FEL → RAM → 13 → 14 → reset).
- **29/11 — envios pelo FEL falhando (usb_bulk_send / reset no meio):**
  - Causa 1 (minha): uma tarefa em segundo plano repetia o FEL enquanto eu disparava outros envios → dois
    sunxi-fel no mesmo USB. Regra: **um processo de FEL por vez**; encerrar as tarefas antigas antes.
  - Causa 2: link USB físico — `journalctl -k` mostrou "device descriptor read/64, error -71" (EPROTO) já na
    enumeração, antes de qualquer comando. Não era a DRAM nem a bateria (100%), e o procedimento de gravação
    não tinha mudado.
  - Trocar de porta ajudou; com o cabo único do Alan bem encaixado e sem mexer, a gravação passou.
  - Diagnóstico rápido: `journalctl -k | grep "error -71"`.

## 29/11 — Atualização do sistema pela rede (A/B) ✅

- **Layout UBI novo:** o `13` reestruturou a NAND, com os dados salvos no tablet e no NAS e depois devolvidos:
  - `sistema` = seletor de boot (16 MiB, BusyBox);
  - `sistema-a` e `sistema-b` (300 MiB cada);
  - `dados` (1,2 GiB).
- **Por que um seletor:** o UBI não renomeia volume montado. O U-Boot continua fixo em `root=ubi0:sistema`.
- **Seletor:**
  - lê `/ativo` (a/b) e conta tentativas em `/pendente`; com mais de 3 boots sem confirmar, volta para a outra versão;
  - `S99zconfirma` apaga o `/pendente` quando o boot completa.
- **1º boot: kernel panic** "Attempted to kill init! exitcode=0x00007f00" (127): `chroot` não encontrado depois do
  `pivot_root`.
  - Corrigido com `mnt/seletor/bin/busybox chroot`; uma falha agora abre um shell de emergência.
  - Recuperação pela chave de FEL no SD, teste por `RAIZ=nand` pelo FEL e `14 APAGA_CHAVE_SD=1`.
- **Bugs nos scripts:**
  - `13`: a sessão SSH começava em `/root` (= dados), e o `fuser -km /mnt/sd` derrubava a própria sessão → `cd /`;
  - `15`: acusava falha no boot pela RAM quando faltava a confirmação do console do U-Boot → agora confere pelo SSH.
- **USB:** no envio pelo FEL, o USB caiu duas vezes (a 52% do envio e logo na enumeração). Era o link físico:
  reconectou ao religar o tablet.
- **Atualização pela rede:**
  - publica com `16-publica-sistema.sh`: cpio.gz + manifesto com build, SHA256 e kernel exigido;
  - o tablet baixa, confere, grava no volume livre e ativa;
  - exige bateria > 60% (pedido do Alan).
- **Teste do Alan:** atualizar (sistema-a → sistema-b, build 20261128-2042) e reverter: **"Funcionou lindamente"**.

## 29/11 (tarde) — BETA 0.5 em teste: Armazenamento, toque longo, NAS, pendrives

- **Kernel #2, pelo cabo:** módulos `usb-storage`, `exfat`, `ntfs3`, `cifs`, mais `NLS_UTF8`. Como módulos, o
  zImage fica em 6,27 MB, e o U-Boot lê no máximo 7 MB.
- **Bugs no `15` durante a atualização:**
  - com o `set -e`, o código 1 do `04` (normal) abortava o script → `|| true`;
  - o tablet já em FEL não era tratado → agora ele detecta;
  - o SPL só era apagado no reboot da etapa 4 se viesse do `entra-fel` → apagado sempre;
  - `DESDE=3` retoma pela etapa de instalação.
- O U-Boot de gravação travou o console depois de gravar e conferir; resolvido religando o tablet.
- **Atualização pela rede:** um tablet atualizado pelo cabo via a versão antiga do NAS como "disponível". Agora só
  oferece um build mais novo (o build é a data, comparada pela ordenação).
- **App Armazenamento:** aprovado. Abas Memória interna (UBI, MTD, saúde), Cartão, Pendrives, NAS (com o espaço da
  pasta SMB), Apps e RAM/swap.
- **Toque longo:**
  - campos dos nossos apps: `est_mt_*` + `area-transf --copia`;
  - menu universal no `toque-longo` 2.0, como janela override-redirect que pega o ponteiro depois que o dedo sobe.
- **Senha do NAS não entrava pelo teclado:** foco do X em PointerRoot, então a tecla ia para a janela sob o dedo (o
  próprio svkbd). Correção: `est_foca` nos campos e `teclado` devolvendo o foco à janela ativa (`xdotool`).
  Aprovado.
- **NAS:** sem a regra no FortiGate, o erro era -115 (EINPROGRESS) no socket. Com a regra criada pelo Alan,
  conectou. A mensagem de erro dizia "compartilhamento não existe" porque "*2*" casava com o IP → agora é pelo texto.
- Olho 👁 nas senhas (VPN, Wi-Fi, NAS): aprovado.
- Pendrive: não testado (falta cabo OTG).

## 29/11 (noite) — lotes 1 e 2 + revisão dos apps no tablet
- **Build:** lote 1, lote 2 (RetroArch 1.19.1 + 6 núcleos, ScummVM 2.8.1 + 4 jogos, DOSBox, Freedoom), Ponte,
  cortina e correções da revisão. **Kernel #3** com `fuse` (módulo).
- **Restos de pacotes desligados:** o Buildroot não apaga do `target/` os arquivos de um pacote desligado. O Python
  (desligado) continuou na imagem: 713 arquivos, 38,5 MB. Removido com a lista `build/packages-file-list.txt`
  (python3, ranger) → 34 MB. **Regra:** ao tirar um pacote, limpar o `target/` pela lista de arquivos (ou `<pkg>-dirclean`
  e remover os arquivos).
- **Atualização pelo cabo:** USB `error -71` e `usb_bulk_send ERROR` várias vezes (na enumeração e no meio do 14).
  Resolvido religando o tablet e reencaixando o cabo; o 14 rodou sozinho, depois do 13, sem refazer o resto. Conferência OK.
- **Resultado:** `sistema-a` = build 20261129-1925, kernel #3, `/dev/fuse` presente; publicado no NAS para a
  atualização pela rede.
- **Cortina instável (teste do Alan):** o lançador não caiu (o X não registrou erro). Era peso: cada redesenho
  criava 4 processos (`iw` ×2, `amixer`, `pidof`), ~0,5 s no A8; redesenhava a cada movimento do dedo, a cada passo
  da animação, a cada evento do X (o "a cada 5 s" estava fora do ramo do tempo esgotado). O brilho gravava na NAND
  a cada movimento. **Correção (build 20261129-2000):**
  - estados em cache (lidos ao abrir e a cada 5 s, só no tempo esgotado);
  - buffer duplo; sem animação;
  - `amixer` em segundo plano (~6×/s) e o valor final ao soltar;
  - brilho direto no sysfs, gravado em `/mnt/sd/brilho` só ao soltar;
  - botão 3 (toque longo) ignorado dentro da cortina.
  **Regra para apps:** nada de `popen`/`system` dentro da função de desenho.
- **Cortina abriu uma vez e depois não abria mais:** o lançador recebe o apertar e o soltar sobre a barra (DOCK) e
  sobre a tela inicial (DESKTOP), mas **não o movimento**: o Matchbox segura o ponteiro nessas janelas. Prova com
  `xdotool`: o mesmo arraste rola o Arquivos, mas o lançador nem lê os estados. → o gesto vale pela diferença entre o
  apertar e o soltar (abre ao soltar). Dentro da cortina (override-redirect com grab próprio) o movimento chega.
- **Cortina: a 2ª abertura fechava sozinha** (achado com o registro de gestos, que só grava se existir
  `/tmp/lancador.debug` → `/tmp/lancador-gestos.log`). O `p_y0` do gesto de fechar anterior ficava guardado; o dedo
  que acabou de abrir ainda se movia e o código via "subiu 190 px" → fechava 2 ms depois de abrir. → o gesto de fechar
  só vale se começar com um toque dentro da cortina (`p_dentro`), e o estado é zerado ao abrir. Também:
  - a cortina é levantada de novo depois do reempilhamento do Matchbox (com um app aberto ela ficava por baixo);
  - sobre o brilho e o volume, o 1º movimento decide (lateral = valor; vertical para cima = fechar);
  - `cairo_new_path` no início dos ícones (o texto deixava um risco até o sol).
  - **Teste automático com `xdotool` + captura** (build 20261129-2051): 5 aberturas e 5 fechamentos (arrastando,
    arrastando a partir do volume, tocando fora), com e sem app aberto: todos ok.
  - Correção do achado anterior: o movimento sobre a barra **chega** (a abertura acontece antes de soltar); o
    "não abre" era esse fechamento imediato. A abertura ao soltar fica como reserva.

## 29/11 (noite) — caderno de testes, 1ª rodada (Alan)
- **Aprovados (27):**
  - cortina: A1 a A11;
  - VPN gráfica: B1, B2, B4 (conecta, fecha sozinha, cadeado na barra, desliga), B6 (NAS cai com a VPN, esperado);
  - DuckDuckGo com teclado (C2), atalho Google removido (C3), Links com teclado (C4), menu universal (C5);
  - Ponte: novo servidor (D1), RDP sem teclado cobrindo (D6), olho e toque longo (D8);
  - Arquivos/Lugares: E1, E2;
  - htop: H1.
- **Falhas:**
  - **C1 ícones do NetSurf:** voltar/avançar ok; recarregar/parar e o menu sem desenho. O NetSurf GTK2 usa os nomes
    de stock `GTK_STOCK_*` ("gtk-refresh", "gtk-stop", "gtk-justify-fill") em `gtk_tool_button_set_icon_name`
    → `gera-icones-gtk.py` gera também esses apelidos.
  - **B5 VPN texto:** "não consigo digitar a senha". A senha era lida com `stty -echo` (nada aparece) → `ler_senha`
    mostra `*` por caractere e aceita ⌫ (testado num pty com o BusyBox: "ab⌫c1" = "ac1").
- **Conferido por print no tablet (build 20261129-2202):** barra do NetSurf com ← ▾ → ⟳ e ≡ (as setas tinham saído
  invertidas na 1ª versão do gerador: a ponta ficava do lado oposto). VPN e VPN texto atualizadas (1.0-6 e 1.22.1-3).
- **Apps "do sistema" que não estavam na loja (pedido do Alan):**
  - **Atalho Google:** sobra no `target/` de builds antigos (o Buildroot não apaga) → removido, mais uma proteção no `post-fakeroot`.
  - **Área remota e Cliente SSH:** tinham saído do catálogo (Ponte), mas continuavam instalados e a loja não os mostrava.
    O Alan quer os dois **de volta na loja como alternativas** → receitas restauradas. A Área remota agora fecha o
    teclado antes do `rdesktop` (REV 2).
  - **Mecanismo de apps aposentados:** o 03 gera `loja/retirados.lista` a partir de `receitas-fora/`; o `lojactl
    atualizar` remove dos tablets os apps dessa lista que não estão no catálogo. Testado em área isolada (servidor
    local): remove o aposentado e mantém o resto. Hoje a lista só tem python e ranger (nunca instalados).
  - **Não era bug:** os apps "sumidos" tinham sido removidos pelo Alan durante os testes.

### 02/12/2026 — Caderno de testes, 3ª rodada (build 20261129-2239, atualizado pelo próprio tablet)
- ✅ C1: ícones do NetSurf (nomes gtk-* em PNG) aparecem.
- ✅ B5: VPN modo texto mostra `*` por letra e conecta.
- ✅ B3: atalho VPN aceso (azul) na cortina com a VPN ligada.
- ✅ Atalho do Google sumiu após a atualização (guarda no post-fakeroot).
- Pendentes no caderno: Ponte (D2–D5, D7), jogos (F1–F8), emuladores (G1–G10), terminal (H2–H7), pendrive (cabo OTG).

### 02/12/2026 — Jogos da loja: 6 não abriam (Tyrian ✅)
Relato do Alan: ScummVM, Drascula, Stella, DOOM e Freedoom não abrem; DOSBox abre, mas o teclado cobre o prompt.
Tyrian ok (engasgou um pouco com o tablet em economia de energia).
- **DOOM/Freedoom:** o `prboom` fica em `/usr/games`, que não está no PATH da sessão (`/sbin:/usr/sbin:/bin:/usr/bin`).
  Correção: receitas com `/usr/games/prboom` (REV 2) e o `unico` acrescenta `/usr/games` ao PATH (vai na próxima imagem).
- **ScummVM/Drascula:** "Could not initialize SDL: No available video device!". O SDL2 foi configurado em 29/11
  antes de a receita ligar `BR2_PACKAGE_SDL2_X11` e ficou só com o driver `dummy` (o Buildroot não reconfigura
  quando a opção muda). Correção: `sdl2-dirclean` (lição já registrada: mudou opção → dirclean).
- **Stella:** `libsqlite3.so.0: not found`. O configure do Stella achou uma sobra do SQLite no staging
  (da época do Python) e ligou com ela; o SQLite não está na config, então saiu da imagem como órfão. Correção: sobras do
  SQLite removidas do staging/target; o Stella volta a usar o SQLite embutido.
- **DOSBox:** a saída `surface` não escala; o modo texto (720x400, ×2 com normal2x) passava da área de 250 px acima do
  teclado. Correção: DOSBox com OpenGL (GLX do Mesa), `output=opengl`, `windowresolution=800x250`, `scaler=none`;
  SDL 1.2 reconfigurado (`sdl-dirclean`) para ter GLX.

### 02/12/2026 — Jogos, 2ª rodada
Alan: DOOM, Freedoom 1 e 2 ✅. DOOM: a tela apagou no meio do jogo. ScummVM abre com a lista vazia. Stella abre e fecha.
Drascula não abre. DOSBox: fonte menor, mas o teclado ainda cobre o texto.
- **Tela apagando nos jogos:** o `controle` faz EVIOCGRAB no touch, e o `standby-tela` deixa de ver os toques.
  Correção: o `standby-tela` grava o pid em `/tmp/standby-tela.pid` e reinicia a contagem com SIGUSR1; o `controle` manda
  o sinal a cada toque (no máx. 1 a cada 5 s). Jogo parado → a tela apaga normalmente. Vídeo em tela cheia sem toque
  ainda apaga (pendente: o tocador avisar).
- **Stella:** "Couldn't find matching render driver": o SDL2 só tinha o renderizador por software. **Drascula:** "SDL_SetVideoMode
  says we can't switch to that mode". Correção: `BR2_PACKAGE_SDL2_OPENGLES=y` (renderizador GLES2 pelo lima) nas receitas
  SDL2 + `sdl2-dirclean`.
- **ScummVM vazio:** novo `scummvm-estacao` registra (`scummvm --add`) as pastas de `/usr/share/scummvm-jogos/*` e `Dados/jogos/*`.
- **DOSBox:** medido com xdotool: a janela de tamanho fixo virava diálogo do Matchbox (792x184 com moldura, em 4,62), e o
  DOSBox ainda mantinha a proporção (largura ~450). Correção: patch `package/dosbox/0001` (janela SDL_RESIZABLE que
  acompanha o tamanho dado pelo gerenciador e estica a imagem; trata SDL_VIDEORESIZE).

### 02/12/2026 (noite) — Jogos, 3ª rodada (tablet no build 20261202-1746 + apps do build 1759 pela loja)
Obs.: o notebook desligou por falta de energia entre 18:14 e 19:31; nada se perdeu em disco (último build terminou
às 18:02, loja regerada às 18:03, tablet atualizou os apps às 18:14).
- ✅ **DOOM:** perfeito, a tela não apaga mais (correção do `standby-tela`/SIGUSR1).
- ✅ **DOSBox:** perfeito (patch `dosbox/0001`, janela redimensionável acima do teclado).
- ✅ **ScummVM:** abre e funciona; lista só o Drascula (o único jogo ScummVM instalado no tablet).
- ✅ **Stella:** abre (o Alan não relatou falha).
- ❌ **Drascula:** abre, mas **o toque não interage** e o controle virtual não aparece.
  - **Controle:** os jogos ScummVM (drascula, lure, fotaq, bass) não passam pelo `jogar`, por isso o controle não abre.
    **Decisão (o Alan delegou):** aventura de apontar e clicar **não usa o controle virtual**: o controle prende o touch
    (EVIOCGRAB) e o jogo precisa do toque como mouse. Continua sem `jogar`.
  - **Causa do toque:** o motor do Drascula (`engines/drascula/drascula.cpp`, `updateEvents`) lê o botão por quadro:
    LBUTTONDOWN → `_leftMouseButton=1`, LBUTTONUP → `0`. No toque o SDL2 entrega o apertar e o soltar no mesmo
    `pollEvent`, então o 1 vira 0 antes de o jogo olhar: **o clique se perde**. No menu do ScummVM funciona porque
    a GUI reage a eventos. O backend SDL genérico do ScummVM ignora `SDL_FINGER*` e usa o mouse que o SDL2 simula
    (touch = libinput XI2 direct touch, `silead_ts`).
  - **Botão direito (menu de verbos):** o `toque-longo` já manda o botão 3 para `scummvm` (lista NATIVOS); o Drascula
    trata RBUTTONUP com trava (`_rightMouseButton=1` até ser consumido), então segurar deve funcionar.
  - **Correção planejada (geral, para todos os jogos ScummVM):** patch no backend SDL do ScummVM
    (`backends/events/sdl/sdl-events.cpp`): se o LBUTTONUP chegar menos de ~80 ms depois do LBUTTONDOWN, ele fica
    retido e sai num `pollEvent` seguinte (o jogo vê o botão apertado por pelo menos 1 quadro). Depois: `scummvm-dirclean`,
    build, loja, teste do Drascula (tocar = andar/usar; segurar = verbos).
  - **Feito (20:00):** `package/scummvm/0001-toque-segura-clique.patch` (150 ms; se vier outro apertar com o soltar
    retido, solta o anterior e reprocessa o apertar com `SDL_PushEvent`). REV: scummvm 4, drascula 4, lure/fotaq/bass 3.
    `scummvm-dirclean` + build em `logs/build-0212-toque-scummvm.log`.
  - **Build 20261202-2006 OK (rc=0):** patch aplicado; loja regerada às 20:09 (bib-scummvm, scummvm 2.8.1-4,
    drascula 2.8.1-4, lure/fotaq/bass 2.8.1-3). Imagem do sistema não publicada (sem mudança no sistema).
    Aguardando o teste do Alan (atualizar pela Loja → Drascula).
- ✅ **Teste do Alan (02/12, noite), após atualizar pela Loja:** Drascula perfeito; Flight of the Amazon Queen,
  Lure of the Temptress e Beneath a Steel Sky ok. O patch `scummvm/0001` resolveu o toque em todas as aventuras.
  **Lição:** jogos/engines que leem o botão por quadro perdem o toque rápido (apertar e soltar no mesmo poll) →
  segurar o "soltar" alguns quadros no backend.
- ✅ **F8 (desempenho/som dos jogos):** ok, sem som picotado (Alan, 02/12).

### 02/12/2026 (noite) — ROMs para testar os emuladores (autorização do Alan: ler `Jogos` do NAS e copiar por SSH)
- Fontes (só leitura) em `//192.168.10.30/Dados/Jogos`: GBA em `4. Consoles/Game Boy Advance/GBA/*/*.zip`; NES, SNES,
  Mega Drive, Master System e Atari no pacote `4. Consoles/PlayStation 2/EMULADORES/SUPER NINTENDO/arcanjo.eb/`
  (pastas NINTENDO, SUPER NINTENDO, MEGA DRIVER, MASTER SYSTEM 01–06, ATARI); PC Engine dentro de
  `.../PC ENGINE  TURBOGRAFX-16/PS2PCE (v0.7 HDD Version).7z` (pasta Jogos, 279 .pce); Game Boy/Color em
  `6. Emuladores/GBA/Emulador GBA/Rom/` e `6. Emuladores/Roms GBC/`; DOS em `3. MS-Dos/DOScollection/` (2802 zips).
- Destino no tablet: `/root/ROMs/<sistema>` (NES, SNES, GameBoy, GBA, MegaDrive, PCEngine); Stella usa `Dados/roms/atari2600`.
  **Conferir antes** se `/root` é persistente (se for o volume do sistema, some na atualização A/B).
- `/root` é o volume `dados` (persistente). **Copiado por SSH (02/12, ~21h), ~85 MB, ROMs descompactadas:**
  - NES: Super Mario Bros., SMB 3, Zelda, Mega Man 2, Contra;
  - SNES: Super Mario All-Stars + World, Donkey Kong Country, Zelda ALttP, Super Mario Kart, SF II Turbo;
  - Game Boy/Color: Pokémon Crystal (inglês), Pokémon TCG, Yu-Gi-Oh! DM4 (o "Pocket Monsters Silver" do NAS era só patch .ips);
  - GBA: SMA4 (SMB 3), Zelda Minish Cap, Pokémon Fire Red, Metroid Fusion, Mario Kart Super Circuit;
  - Mega Drive: Sonic 1 e 2, Streets of Rage 2, Aladdin, MK 2; Master System (mesmo app/pasta): Alex Kidd, Sonic, Wonder Boy III;
  - PC Engine: Bomberman '93, Bonk's Adventure, Blazing Lazers, Soldier Blade, Splatterhouse;
  - Atari 2600 (`/mnt/sd/roms/atari2600`): River Raid, Enduro, Pac-Man, Frogger, Pitfall II;
  - DOS (`/root/DOS` = C:): `KEEN1` (keen1.exe), `PRINCE` (prince.exe), `LEMMINGS` (lemmings.bat / vgalemmi.exe).
- ❌ **Teste do Alan (02/12, ~21h):** RetroArch não abre em nenhum núcleo (GBA, GB, Mega Drive, NES, PC Engine, SNES);
  Stella abre, mas não achou a pasta do Atari; **DOSBox parou de abrir** (abria antes). Diagnóstico em andamento.
- **Causa (02/12, 21h):** bibliotecas faltando. `retroarch` pede `libass.so.9` (não existe na loja); `dosbox` pede
  `libSDL_net-1.2.so.0` (a `bib-sdl_net` existe, mas o DOSBox não a declara: só `bib-sdl`). O configure dos dois
  **detecta sozinho** bibliotecas presentes no staging que o `.mk` não declara → a loja calcula as dependências pelos
  pacotes declarados e não as inclui. O DOSBox funcionava porque a `bib-sdl_net` estava instalada por outro app (DOOM?);
  quando ela saiu, o DOSBox quebrou. O RetroArch provavelmente nunca abriu no tablet.
  Stella: o Alan procurou o Atari em Início/ROMs (a pasta era Dados/roms/atari2600).
- **Plano (pedido do Alan: "não pode mais sumir"; depois ALFA → BETA 0.6):**
  1. RetroArch `--disable-ssa` (legendas de vídeo, inútil aqui); DOSBox sem SDL_net (`ac_cv_header_SDL_net_h=no`, rede IPX);
  2. Stella com `-romdir /root/ROMs/Atari` (mesmo padrão dos outros) e ROMs movidas;
  3. **checagem obrigatória no `loja.py`:** todo ELF de todo app da loja tem cada NEEDED resolvido pelo sistema, pelo
     próprio pacote ou por uma `bib-*` declarada; senão o build falha (antes de publicar).
- **Correções (02/12, ~21h30) e build da ALFA 0.9 (candidata à BETA 0.6):**
  - `scripts/loja.py`: nova função `verificar` (também `loja.py verificar OUT RECEITAS`), chamada pelo `empacotar`:
    confere o NEEDED de todo ELF dos apps **e das bibs de que dependem**, e da imagem; erro → nada é publicado e o
    03 para (set -e). No build atual achou 13 problemas: retroarch/libass (6 apps), dosbox/SDL_net, **mutt/libsqlite3**
    (configurado em 29/11 com o SQLite ligado) e **i2c* da imagem sem libi2c** (BusyBox não sobrescreve os do i2c-tools).
  - `retroarch.mk` `--disable-ssa`; `dosbox.mk` `ac_cv_header_SDL_net_h=no`; `mutt-dirclean`; `post-fakeroot.sh` devolve os
    applets i2c do BusyBox (lista `BUSYBOX_RELINK` no loja.py); Stella com `-romdir /root/ROMs/Atari`.
  - REV: stella 4, dosbox 4, nes/snes/gameboy/gba/megadrive/pcengine 2, mutt 2. `/etc/estacao-versao` = ALFA 0.9.
- **ALFA 0.9 build 20261202-2117 OK:** "dependências conferidas" sem erros; retroarch/dosbox/mutt sem libass/SDL_net/sqlite;
  `i2cdetect` → busybox na imagem. **Publicada no NAS às 21:20** (`loja/sistema/sistema-20261202-2117.cpio.gz`, mesmo
  kernel #3). Loja: dosbox 0.74-3-4, stella 6.7.1-4, nes/snes/gba/gameboy/megadrive/pcengine 1.19.1-2, mutt 2.2.13-2.
  Aguardando o Alan: atualizar sistema + apps pela rede e testar.
- **Teste da ALFA 0.9 (Alan, 02/12 ~21h40):** ✅ DOSBox abre; ✅ Stella abre em ROMs/Atari e o Enduro roda.
  ❌ RetroArch continua sem abrir (GBA, GB/GBC, Mega Drive, NES, PC Engine, SNES). ❌ DOS: difícil achar o executável;
  `keen1.exe` mostrou caracteres estranhos e não abriu. Pedido: facilitar a execução dos jogos de DOS.
- **Causa do RetroArch (2 problemas):** (1) os apps rodam `retroarch -L núcleo` sem jogo → "Libretro core requires content,
  but nothing was provided" e sai (rc=1) → precisa de `--menu`; (2) com `--menu`: "[X11]: Failed to open input method" e
  `free(): double free` (abort, rc=134). O `XOpenIM` falha na imagem enxuta (sem LANG; `/usr/share/X11/locale` só com C) e o
  caminho de erro do RetroArch libera duas vezes. Correção: patch `retroarch/0001` (segue sem XIM/XIC e usa `XLookupString`)
  + `--menu` nos 6 apps.
- **DOS (diagnóstico com `captura` pelo SSH):** Prince of Persia ✅ roda. **Keen 1** (`keen1.exe`, LZEXE) imprime lixo e
  volta ao prompt também com `core=normal` e `loadfix` → arquivo da coleção corrompido; trocado pelo **Keen 4** ✅ (roda).
- **Lançador de jogos de DOS (pedido do Alan: "facilitar a execução"):** o app DOSBox abre `dos-jogos` = painel de toque
  com um botão por pasta de Início/DOS + "Prompt do DOS". `dos-roda PASTA` abre o jogo direto (conf `dosbox-jogo.conf`,
  800x450, sai do DOSBox ao fechar o jogo). `jogo.ini` na pasta: NOME, DESCRICAO, EXE, MODO (controle | mouse | teclado);
  sem ele, `dos-acha-exe` adivinha. MODO=controle → `jogar` com `CONTROLE_PERFIL=<pasta>/controle.conf`.
  Mudanças: `painel` (comando com "!" roda sem terminal), `controle` (perfil pode ser caminho), `jogar` (CONTROLE_PERFIL).
  No tablet: jogo.ini/controle.conf de KEEN4 (✕ Ctrl, ○ Alt, □ espaço), PRINCE (✕ Shift, ○ cima), LEMMINGS (mouse, `lemvga.com /v`).
  É a base dos "jogos de DOS como apps" (`docs/08`): a receita de um jogo = pasta + jogo.ini + controle.conf.
- **Build ALFA 0.9 (2ª):** retroarch 0001 + `--menu` (REV 3 nos 6 apps), dosbox REV 5 (lançador), painel/controle/jogar.
- **2ª rodada OK:** build 20261202-2153, patch retroarch/0001 aplicado, dependências conferidas, **publicado** (22h). Loja: emuladores 1.19.1-3, dosbox 0.74-3-5 (com dos-jogos/dos-roda). Aguardando teste do Alan.

### 03/12/2026 — build 20261202-2153 instalado pela rede: tablet não ligou

- Alan: "ele atualizou mas não ligou mais". Sem ping/SSH (192.168.23.69) e sem /dev/ttyACM0 no notebook.
- Imagem publicada conferida no notebook (`loja/sistema/sistema-20261202-2153.cpio.gz`, SHA ok): `sbin/init`→busybox,
  inittab, libc, applets i2c no BusyBox (relink do post-fakeroot correto); `/etc/init.d` igual ao da BETA 0.5.
  Única lib faltando na imagem toda: GTK2 do `config-wifi` (antigo, já era assim na BETA 0.5 → não é a causa).
- Kernel sem `panic=` na cmdline → um pânico fica parado na tela (não reinicia sozinho). Volta automática do seletor
  só age a cada boot: 3 boots sem confirmar → o 4º volta para a versão anterior.
- Próximo: Alan liga o cabo USB e força desligar/ligar; coletor grava o console em `logs/boot-falho-2153-*.log`.
- Lição pendente: pôr `panic=10` na cmdline (pânico reinicia e a volta automática anda sozinha) e watchdog.
- **07:36 — voltou:** depois de forçar desligar/ligar, subiu na versão NOVA (`20261202-2153`, sistema-a), `pendente`
  apagado (boot confirmado). Conclusão: a imagem está boa; o travamento foi no reinício logo após a gravação
  (o reboot do A13 não completou e ficou parado, sem RESET). Intermitente (em 29/11 o reboot pós-atualização funcionou).
  Melhorias para a próxima imagem: `panic=10` na cmdline + watchdog do sunxi ativo (travou → reinicia sozinho),
  e avisar no app "se não ligar em 1 min, segure o Power 10 s e ligue de novo".

### 03/12/2026 (manhã) — emuladores RetroArch não abriam pelo ícone: Exec cortado em 256 bytes

- Alan: "emulador NES não funciona, nem abriu". Pelo SSH o mesmo comando abria normal (menu RGUI + controle
  virtual, captura conferida). Obs.: o `timeout` do BusyBox devolve 0 ao matar → parecia "saiu sozinho" (engano meu).
- **Causa** (`/tmp/lancador.log`: `sh: syntax error: unterminated quoted string`): lançador e menu iniciar guardam o
  Exec em `cmd[256]` (Arquivos/"Abrir com" em 200). Com `--menu` + pastas extras (rodada 2) o Exec dos 6 emuladores
  passou a 264–287 bytes → cortado no meio da aspa.
- **Correção:**
  - script `retroarch-sistema PASTA NUCLEO CFG` no pacote retroarch (bib); Exec = `jogar retroarch retroarch-sistema NES fceumm nes` (REV 4);
  - `loja.py`: `checa_exec` barra o build com Exec > 190 bytes ou com erro de sintaxe (`sh -n`) — vale p/ imagens antigas;
  - lancador/menu-iniciar/arquivos: comando 1024 e linha 2048 (próxima imagem).
- Pendências de robustez: watchdog (BusyBox `watchdog` + `/dev/watchdog`, sunxi) e `panic=10` (exige regravar o boot da NAND).

### 03/12/2026 08h — emuladores abriam no menu sem núcleo; "painel" faltando (DOSBox também)

- Alan: "abriu, mas não com o core carregado, todos os atalhos abriram no mesmo menu". Sem os `.info` dos núcleos o
  RGUI não associa ROM→núcleo, e o `-L` sem jogo não fica carregado. Pelo SSH, `retroarch -L fceumm ROM` abre direto
  no jogo (Super Mario Bros. 3, captura conferida).
- **Mudança:** `retroarch-sistema PASTA NUCLEO CFG` virou **lista de jogos em toque** (painel `/tmp/roms-<cfg>.painel`,
  janela `painel-roms-<cfg>` = JANELA da receita); tocar → `retroarch-sistema ... ROM` → `jogar retroarch retroarch -L ... ROM`.
  Botão "Menu do RetroArch" (`--menu`) para configurações. Rótulo sem "(USA)"/"[!]"; aspas nos nomes tratadas (Bomberman '93).
  REV 5 nos 6 emuladores.
- **Achado no teste (/tmp/teste-ra):** `painel: not found` — o `painel` mora na `bib-painel` (loja) e só vem com apps que o
  declaram. O `dos-jogos` do DOSBox (rodada 2) tinha o mesmo defeito (lista de jogos de DOS não abriria).
  Correção: `painel` no PACOTE do dosbox (REV 6), dos 6 emuladores e do `vpn` (o script `vpn` chama `pergunta`; REV 7).
- **`loja.py verificar` ampliado:** comando em posição de comando no Exec ou em script de shell **nosso** (pacotes de
  `buildroot-ext/package` + `raiz` da receita) que só existe num pacote da loja tem de estar no PACOTE. Provado: tirar o
  `painel` do dosbox barra o build. (Scripts de terceiros/perl/python ficam fora: falso positivo.)
- **03/12 (Alan): "O DosBox funcionou"** com a Loja do build 08h12 (dosbox 0.74-3-6 + bib-painel): lista Jogos de DOS ok.
  Aguardando os emuladores (lista de ROMs) e o detalhe de cada jogo (G11–G13).
- **03/12 (Alan): "Todos os emuladores abriram dessa vez. O som não está perfeito mas vamos deixar assim."** G1–G7 ✅
  (NES, SNES, GB/GBC, GBA, Mega Drive, PC Engine pela lista de jogos). Som com falhas: aceito; melhoria futura em docs/08.
- **09:18 — publicado o sistema `20261203-0819`** (ALFA 0.9, candidata à BETA 0.6): lançador/menu/Arquivos com comando 1024.
  Decisão do Alan: esta imagem vira a BETA 0.6 após teste rápido (boot, lançador, 1 emulador, DOSBox).

### 06/12/2026 — após atualizar para `20261203-0819`: "o tablet não está mais querendo ligar"
- Sem ping e sem USB no notebook. Coletor de console + mudanças no USB em `logs/boot-falho-0819-*.log`.
- Hipóteses: (1) mesmo travamento no reboot pós-gravação de 03/12 (resolvido com Power 10 s); (2) bateria esgotada
  (dias travado com tela ligada); (3) imagem nova não sobe → seletor volta para a 2153 após 3 boots sem confirmar.
- Alan: o problema parece ser **a bateria não carregar** (sem relação com a versão). Conferido: DTS herda a config padrão do
  AXP209 (Q8), nenhum script nosso mexe no carregador; em 03/12 08h a barra mostrava 70% carregando. Pedido do Alan:
  indicador de carregamento com a bateria zerada → `docs/08` (modo carga + desligamento com bateria crítica).
- Alan (06/12): o tablet não tem LED. Vai abrir e carregar a bateria direto com a fonte de bancada (não carrega pelo tablet).
  Anotar: tensão da bateria em vazio antes, corrente aceita, e se depois o tablet passa a carregar sozinho (separa bateria
  esgotada/proteção desarmada de defeito no circuito de carga: AXP209, conector, cabo).

### 06/12/2026 (noite) — energia vira prioridade (Alan): pacote `carga`
- **`modo-carga`** (C + cairo no `/dev/fb0`, `S03carga`, antes do X): AXP209 REG00 bit0 = ligado por ACIN/VBUS e
  REG04 (data buffer) ≠ 0xA5 → tela "Carregando · N%" (raio, animação, tensão/corrente), CPU em powersave, console
  oculto (KD_GRAPHICS, printk 1). Tela apaga em 20 s; Power curto acende; Power segurado 1,5 s → boot normal; carregador
  fora 3 s → desliga (REG32 bit7 + reboot(POWER_OFF)) e desconta a tentativa do seletor A/B (`/mnt/seletor/pendente`).
  Marca REG04=0xA5 gravada no boot normal; apagada pelo **`desligar`** (Configurações agora usa `desligar`, não `poweroff`).
  Reinício mantém a marca → não entra no modo carga. Diagnóstico: `modo-carga --estado`; `semcarga` no cmdline desliga.
- **`guarda-bateria`** (`S97bateria`): fora da tomada, ≤5% ou <3,55 V → `aviso`; ≤3% ou <3,45 V em 2 leituras → `desligar`.
- **`aviso`**: app nativo de mensagem (título, texto, OK, fecha sozinho), instância única.
- **`S04watchdog`**: BusyBox `watchdog -T 15 -t 5` (máx. do sun5i = 16 s), oom_score_adj −1000; `semwatchdog` desliga.
- A testar quando o tablet voltar: (1) `modo-carga --estado`; (2) Desligar pelas Configurações → plugar o carregador →
  tela de carga? (confirma que o AXP209 liga a placa ao plugar); (3) Power segurado → boot; (4) tirar o carregador →
  desliga; (5) guarda com `GB_INTERVALO` curto; (6) watchdog: `echo c > /proc/sysrq-trigger` reinicia em ~15 s.
- Obs.: no 1º reinício depois de instalar esta imagem a marca ainda não existe; se o último boot a frio foi pelo
  carregador, pode aparecer a tela de carga: segurar o Power.
- **Build `20261206-2142` ok** (pacote carga na imagem; verificador ok). **Não publicado**: muda o boot (S03 segura o boot,
  watchdog). Publicar só com o tablet de volta e o Alan presente para o teste E1–E6 (no NAS segue o sistema `20261203-0819`).
- **Bateria (Alan, 06/12):** **2400 mAh**; medida em vazio com o tablet "morto": **3,5 V**. Li-ion a 3,5 V em repouso ≈ 5–10%
  → NÃO estava em descarga profunda; o AXP209 deveria ligar/carregar com isso (desliga em V_off ≈ 2,9 V). Suspeitas para o
  "não liga e não carrega": AXP209 travado num estado de erro (desconectar a bateria zera o AXP), carregador/cabo/conector.
  Teste útil: reconectar a bateria e tentar o carregador do tablet antes de concluir defeito.
- Guarda-bateria agora grava a curva em `/root/.estacao/bateria.csv` a cada 5 min (data;status;%AXP;µV;µA;tomada).
- O Alan autorizou publicar o sistema com o pacote carga; teste no dia seguinte (07/12).
- **07/12 12:19 — publicado o sistema `20261207-1215`** (pacote carga + curva da bateria). Substitui o 0819 no NAS. Teste E1–E6 com o Alan.

### 07/12/2026 — placa não liga mais (nem FEL)
- Alan: "o tablet morreu", não liga, não entra em FEL; bateria testada e boa. Vai procurar outra placa compatível.
- Observação: a ROM de boot (BROM) do A13 tenta o SD antes da NAND e cai no FEL sem depender de nada gravado na NAND →
  se nem a "chave de FEL" no SD funciona, o problema é de hardware (alimentação, clock, SoC), não do sistema.
- Roteiro de diagnóstico sugerido: consumo na fonte de bancada ao apertar Power; tensões do AXP209 (LDO1/IPSOUT/DCDC2/
  DCDC3/LDO2); curto/aquecimento; cristal de 24 MHz; UART1 (ttyS1) se houver pads; PWRON direto no GND.
- O que não se perde: tudo do projeto está no NAS (releases/beta-0.5, build atual, loja, scripts 13/14/15 para instalar
  numa placa nova). Placa substituta: A13 "Q8" com LCD RGB 800x480, touch GSL1680 e AXP209 (DTS próprio pode precisar de ajuste).
- **18:10 — chave de FEL gravada no SD** pelo Alan (`/dev/sdb`, setor 16, sha256 conferido 19db8994…). Tablet não entrou em FEL,
  MAS o notebook registrou às 18:11, na mesma porta usb 1-2 do tablet, ~2 s de tentativas de conexão full-speed com
  `error -71` (descriptor read / not accepting address) e depois nada. Alguém puxou o D+ → a placa chegou a ligar (BROM?).
  Hipóteses: (a) conector micro-USB do tablet danificado (explicaria também o "não carrega"); (b) cabo/porta; (c) placa liga e
  cai em ~2 s (alimentação: AXP desliga por sobrecorrente, p. ex. linha do Wi-Fi/LDO3). Próximo: outro cabo/porta/hub USB 2.0,
  lupa no conector micro-USB, consumo na fonte de bancada durante o Power.
- **18:28 — cabo trocado:** mesmo sintoma. Uma rajada de ~1 s (usb 1-2, full-speed, `device descriptor read/64, error -71`,
  2 tentativas) e o dispositivo some. Cabo descartado. A placa puxa o D+ por ~1 s e para: ou conector micro-USB com mau
  contato nas linhas de dados, ou a placa liga e cai (alimentação). Próximo teste decisivo: corrente na fonte de bancada.
  Depois mais rajadas iguais às 18:28:26 e 18:28:36–38 (todas full-speed, -71, sem enumerar): a placa reage a cada tentativa.
- **19:08 — RESOLVIDO: o Alan trocou o conector de carga (micro-USB)** → entrou em FEL pela chave do SD (`1f3a:efe8`;
  `sunxi-fel version`: A13 soc=1625, SID 16254288:504e5431:33303030:0c01aace). **Causa da "morte": conector de carga com
  defeito** (não carregava → bateria descarregou; dados USB falhando = `error -71` em rajadas). Placa, NAND e sistema ok.
  Próximo: tirar o SD (chave de FEL), ligar pela NAND, conferir que carrega, atualizar para `20261207-1215` e testar E1–E6.
- **19:21 — boot pela RAM (FEL, `semcarga`)** com a imagem 1215: X e matchbox ok; SSH ok. **Carregando pelo conector novo:**
  85%, 4,13 V, 569 mA, VBUS 4,61 V. Tela apagada era o standby (30 s sem toque). `modo-carga --estado`: REG00=0x3c, REG04=0xa5.
- **19:26 — `scripts/13` (autorizado pelo Alan):** sistema-a = `20261207-1215` (com modo-carga), sistema-b = `20261203-0819`
  (instalado pela rede em 03/12 09:30, reserva), ativo=a, dados intactos. Kernel/boot inalterados (sem `14`).
  Próximo: tirar o SD (chave de FEL), ligar pela NAND, testes E1–E6 e teste rápido → BETA 0.6.
- **19:30 — boot pela NAND sem SD: nada** (nem FEL, nem Gadget Serial no USB; tela apagada). Placa liga (FEL com chave ok,
  sistema 1215 rodou pela RAM). → trava ANTES do Linux (SPL/U-Boot/kernel da NAND, não tocados pelo 13). Pode ser a mesma
  causa do reboot travado de 03/12 e do "não liga" após instalar a 0819 (03/12 09:30) — o conector era um 2º defeito?
  Teste: `RAIZ=nand scripts/04` (SPL/U-Boot/kernel pelo FEL, raiz na NAND), sem gravar. Se subir → regravar boot (14) com o Alan.
- **19:32 — `RAIZ=nand scripts/04`: SUBIU** (seletor → sistema-a, 1215, interface no ar). Sistema na NAND bom → o defeito
  está no boot da NAND (SPL/U-Boot/kernel/DTB, área 0–32 MiB, fora do UBI, gravada em 28–29/11; kernel na NAND = #3, o mesmo
  do build). Hipótese: dados degradados na área de boot (falhas cada vez mais frequentes desde 03/12).
- `scripts/14` ganhou `CONFERE=1`: só lê e compara SPL (bruto, 2 cópias), U-Boot, kernel e DTB com os arquivos — sem gravar.
- **19:34 — CONFERE=1 (só leitura) — CAUSA ACHADA: U-Boot da NAND corrompido.**
  - U-Boot (0x800000, 0x89738 bytes): `NAND read from offset 800000 failed -74` = **erro de ECC incorrigível**; o 1º byte
    diferente está em +0x7c000 (dentro da imagem) → o SPL não consegue carregar o U-Boot → tablet "morto" sem nada no USB.
  - Kernel e DTB: íntegros (as diferenças estão no preenchimento após o fim dos arquivos: 0x5faf95 > 0x5fade8; 0x4d0a > 0x4b90).
  - SPL (leitura bruta, 2 cópias): diferenças de 1 bit (0x42↔0xc2 em +0xe4; 0xa8↔0xac em +0xd00) → bitflips (o ECC da ROM
    provavelmente ainda corrige; o cmp para no 1º).
  - Interpretação: perda de dados na área de boot (0–32 MiB, gravada em modo MLC, sem UBI/SLC) em ~9 dias. Explica o reboot
    travado de 03/12 (erro ainda corrigível às vezes) e a piora até falhar sempre. O conector de carga foi um 2º defeito.
  - Regravar (14) resolve agora, mas vai degradar de novo → precisa de solução durável (cópia redundante do U-Boot e do kernel,
    `CONFIG_SYS_NAND_U_BOOT_OFFS_REDUND`; boot em modo SLC; ou "refresh" periódico da área de boot).
- **19:40 — `scripts/14` (autorizado pelo Alan): área de boot regravada** (erase 0–32 MiB; SPL 2 cópias, U-Boot, kernel #3,
  DTB) e conferida: U-Boot 565248, kernel 6275072, DTB 24576 bytes iguais. Próximo: tirar o SD, ligar pela NAND.
  Pendente prioritário: proteção da área de boot (cópia redundante + verificação/refresco periódico) antes da versão estável.
- **19:42 — boot pela NAND OK** (sem SD): 1215 no sistema-a, watchdog e guarda-bateria rodando, carregando 88%.
  `modo-carga --estado`: REG00=0x3c (boot pelo Power), REG04=0xa5 → boot normal. **E4 ✅.**
- **E1 ✅ (Alan, 07/12): tela de carregamento funcionou** (Desligar → reconectar o carregador → liga sozinho e mostra a bateria). Confirma que o AXP209 liga a placa ao plugar.
- **E2 ✅ (Alan, 07/12):** Power segurado na tela de carga → sistema sobe.
- **E3 ✅ (Alan, 07/12):** tirar o carregador na tela de carga → desliga.
- **E5 ✅ (07/12):** cópia da guarda em /tmp com bateria falsa: 5% → aviso (Alan viu e fechou); 3% em 2 leituras → aviso
  "Bateria esgotada" (Alan viu) + desligar (simulado no log).
- **E6 ✅ (07/12):** `echo c > /proc/sysrq-trigger` às 19:49:40 → watchdog reiniciou; kernel de pé às ~19:50:02 (~22 s),
  boot pela NAND regravada, sistema-a. **Energia E1–E6 todos aprovados.**

### 07/12/2026 (noite) — área de boot da NAND: medição e proteção
- Leitura pelo Linux (só leitura) do U-Boot recém-regravado pelo `14`: conteúdo idêntico, mas **84 bits corrigidos, 30 numa
  página** (0x88000, a última do U-Boot); 2ª leitura: pior página 27. ECC do controlador = **40 bits / 1 KiB** (limite 30
  no sysfs). Kernel: pior página 4–5 (saudável). O Linux lê o que o U-Boot grava (ambos sem randomizador neste chip).
- Hipótese principal: **erros dependentes de padrão** — MLC Hynix gravada **sem randomizador**; as regiões com longas
  sequências iguais (fim do U-Boot com o DTB embutido e o preenchimento) ficam fracas. Bate com a falha em +0x7c000 e com a
  página 0x88000. (O UBI não sofre: modo SLC.)
- **Etapa 1 feita: `vigia-boot`** (pacote carga, `S99vigia`, 20 s após o boot): nanddump de uboot (1 MiB) e kernel (6 MiB),
  pior página e falhas → `/root/.estacao/vigia-boot.log`; aviso "Manutenção do boot" se pior ≥ 34/40 ou falha. 2 s.
  (Limite 24 descartado: a página fraca já sai com 27–30.)
- Etapa 2 (com o Alan): U-Boot reserva (`CONFIG_SYS_NAND_U_BOOT_OFFS_REDUND`, o SPL já tenta a 2ª cópia) e DTB reserva
  (`nand read ... || nand read ...` no bootcmd). Etapa 3: randomizador/refresco — testar antes num bloco livre.
- **Experimento (blocos livres 1 e 3 da partição `spl`, mtd0; a uboot/kernel são somente leitura no Linux):**
  - controle (U-Boot gravado pelo Linux, sem embaralhar): pior página **25** em +0x88000;
  - embaralhado por software (XOR pseudoaleatório): pior página **25**, também em +0x88000 → **NÃO é padrão de dados**;
  - a página fraca é sempre a **última página gravada** (página 68) de um bloco gravado só em parte. Kernel ocupa 254/256
    páginas do último bloco e é saudável (4–5). Hipótese nova: efeito de "bloco aberto" do MLC (a última wordline gravada
    fica sem o acoplamento das seguintes) → correção: **preencher o bloco inteiro** (dados aleatórios após a imagem).
  - O teste "bloco cheio" × "+8 páginas" foi interrompido: a Wi-Fi caiu durante o scp (20:00); USB do tablet estável desde
    19:50 (sem reinício), console ttyGS0 sem resposta.
- Build `20261207-2003` (com vigia-boot) ok, não publicado.
- **20:12 — teste decisivo (blocos livres da `spl`):** U-Boot + bloco completado com aleatórios → pior página **3** na
  região do U-Boot (6 no bloco); U-Boot + só 8 páginas → região do U-Boot 4, mas a nova última página **19**.
  **CAUSA RAIZ CONFIRMADA: a última página gravada de um bloco MLC incompleto sai fraca** (efeito de bloco aberto).
- **`scripts/14` corrigido: grava em BLOCOS CHEIOS** (U-Boot 1 bloco, kernel 3, DTB 1, preenchimento aleatório; resto dos
  blocos do SPL com ECC normal, sem estragar a marca de bloco ruim). `CONFERE=1` compara só o tamanho real dos arquivos.
- **20:14 — `entra-fel` + `14` (blocos cheios):** gravado e conferido (U-Boot 2 MiB, kernel 6 MiB, DTB 2 MiB iguais).
  O U-Boot dbg não reinicia por comando ("System reset not supported"): Power 10 s. Boot pela NAND ok.
- **20:21 — medição:** U-Boot pior **4** (era 27–31), kernel 3, DTB 4, preenchimento do SPL 5; 0 falhas.
- `vigia-boot`: limite do aviso baixado para **20/40**.
- **20:33 — publicado o sistema `20261207-2029`** (candidata à BETA 0.6: carga + vigia-boot limite 20). Teste: atualização pela rede + teste rápido.
- **20:47 — atualização pela rede para `20261207-2029` ✅:** gravada em sistema-b, reinício limpo (11 s até o kernel
  no USB), seletor → sistema-b, "boot confirmado" aos 33 s (pendente apagado). vigia-boot às 20:49: uboot pior 4/40,
  kernel 3/40, 0 falhas. Watchdog, guarda-bateria e lançador rodando. sistema-a = 1215 (reserva).
  Falta para a BETA 0.6: teste rápido do Alan.

### 07/12/2026 (noite) — 🏷️ BETA 0.6 congelada
- Alan: "teste rápido ok, pode congelar a BETA 0.6". `releases/beta-0.6/` (build `20261207-2029`, kernel #3), no formato
  da 0.5: linux/, seletor/, uboot/ (iguais), config/, scripts/ (14 com blocos cheios e CONFERE), loja/, BUILD, LEIA-ME.md,
  SHA256SUMS (44 arquivos, conferido). O `/etc/estacao-versao` da imagem ainda diz "candidata à BETA 0.6" (congelada sem
  recompilar). Próximo rumo à 1.0: alguns dias de uso acompanhando o vigia-boot.log e a curva da bateria; testes de apps
  pendentes (Ponte D2–D5/D7, G2, G11–G13, H2–H7).

## 2026-12-07 23:30 — Achado sem querer (fotos 21:34/21:37): Wi-Fi mt7601u travou no fim do teste de estresse (BETA 0.6)
- Fotos em `fotos/WhatsApp Image 2026-12-07 at 21.3*.jpeg`: a tela mostra o **console** (tty1), não o X, durante o boot 095
  (`boot-095.log`, 21:09). A partir de 1422 s de uptime aparecem rajadas de `mt7601u 2-1:1.0: Vendor request req:07
  off:101c failed:-110` e `Error: send MCU cmd failed:-110` / `mt7601u_rxdc_cal intro failed`. Depois, **tarefas
  penduradas**: `wpa_supplicant` (> 150 s), `iw` (> 150 s) e `kworker/u4:3` (`hung_task`). O CIFS também não conectou
  (NAS sem resposta: o Wi-Fi já tinha caído).
- **Cruzamento com o `estresse.log`:** o estresse começou às 21:19:48 (≈ 630 s de uptime) e **terminou às 21:33:02**.
  Os 1422 s de uptime caem em ≈ 21:33:00, ou seja, o Wi-Fi parou de responder **no momento em que o teste acabou**
  (botão Início → `killall stress-ng x11perf`). Bateria nessa hora: 3,91 V, −574 mA (`bateria.csv`), longe do limite.
- O watchdog não reiniciou o tablet (o kernel continuava vivo; só o dispositivo USB parou). Sem Wi-Fi não há SSH,
  NAS nem atualização. O Alan reiniciou (boot 096, 21:41) e tudo voltou.
- **Não se repetiu** em mais duas rodadas no boot 096 (21:43–22:04, 1299 s; e 22:53 em diante). A área de boot
  segue saudável (vigia: 3–4/40).
- **Achados paralelos na mesma sessão:**
  1. a 3ª rodada de estresse ficou **presa em 432 MHz** do início ao fim (schedutil, máx. 1008; a 2ª rodada ficou em 1008);
  2. a `bateria.csv` tem um **buraco de 25 min** (22:57 → 23:22) durante essa rodada;
  3. 102 erros `lima ... gp task error / pp0 error` no dmesg (x11perf);
  4. um `grep -r` por SSH durante o estresse passou de 120 s.
- **Hipóteses para o Wi-Fi:** (a) queda de tensão no LDO3 (alimenta o MT7601 na USB1; já derrubou a placa em 23/11
  sem soft-start) num degrau de carga; (b) o módulo ou a antena mexidos na troca do conector de carga; (c) bug do
  mt7601u/EHCI sob carga. **Próximo passo:** reproduzir com o log do kernel indo para o SD e um ping contínuo do
  notebook; mitigação candidata: um vigia que detecte o `-110` e reinicie a porta USB (`authorized` 0/1 do `2-1`)
  ou avise na tela.

## 2026-12-07 23:55 — Chave de FEL apagada do SD; Wi-Fi isolado (vigia-wifi) e interface que volta sozinha
- **SD:** a chave de FEL (`fel-sdboot.sunxi`, setores 16–31, SHA256 conferido) ainda estava no cartão do tablet.
  Apagada pelo próprio tablet (`dd if=/dev/zero of=/dev/mmcblk0 bs=512 seek=16 count=16`, autorizado pelo Alan);
  conferido: setores zerados, MBR (`55 aa`) intacto, partição 1 começa no setor 2048.
- **Pedido do Alan:** a próxima falha do Wi-Fi não pode derrubar a interface; o Wi-Fi isolado em segundo plano; reiniciar
  só o módulo, sem comprometer o resto.
- **Achado no código:** a barra do lançador (`wifi_sinal`, a cada atualização), as Configurações e o Sobre chamavam
  `iw dev wlan0 link` com `popen`. Com o módulo travado, o `iw` fica preso no kernel (estado D) e quem lê o pipe fica
  preso junto: era assim que o Wi-Fi levava a interface.
- **Mudanças (build novo):**
  - `vigia-wifi` (`/usr/sbin`, iniciado pelo S40wifi, `nice 5`): sonda o Wi-Fi a cada 10 s **em segundo plano** e
    publica `/tmp/wifi-estado` (estado/ssid/sinal/vel/ip). "Travado" = sonda sem resposta em 30 s, 3+ erros do
    mt7601u no dmesg em 10 s, ou wlan0 sumido por 60 s. **Reinício só do módulo:** mata wpa_supplicant/udhcpc,
    `unbind` do `ehci-platform 1c14000.usb` (o PHY desliga o LDO3 "vcc-wifi", que alimenta o MT7601; `usb1_vbus-supply`
    no DTS de referência), 3 s, `bind` (religa com o soft-start), `wifi-sobe`. Nunca reinicia o tablet; 3 falhas
    seguidas → aviso na tela e nova tentativa a cada 10 min. Também reaplica os 10 dBm de TX (antes era um laço no S40wifi
    com `iw`, que também pendurava). Log: `/mnt/sd/logs/wifi.log`. Teste: `vigia-wifi --reinicia`.
  - `wifi-sobe`: associação num lugar só (S40wifi, `wifi-redes aplicar`, vigia). O `wifi-redes aplicar` roda o
    wifi-sobe em segundo plano e, com o módulo reiniciando, só grava a lista.
  - `estacao.h`: `est_wifi()` / `est_wifi_livre()` (leem o `/tmp/wifi-estado`) e `est_le_cmd()` (lê a saída de um
    comando com prazo; estourou, mata o grupo e segue sem esperar). Lançador, Configurações e Sobre não chamam mais
    `iw`/`getifaddrs`; a varredura das Configurações usa `est_le_cmd` (25 s) e não roda com o módulo reiniciando.
  - `S99estacao`: **a interface volta sozinha** se o X ou o Matchbox caírem (log da queda em
    `/mnt/sd/logs/xorg-caiu-*.log`; 5 quedas seguidas em menos de 1 min = desiste).
  - `S04watchdog`: watchdog em tempo real (`chrt -f 50`) e `hung_task_panic=0` explícito. O watchdog continua só para
    travamento total; tarefa presa no Wi-Fi é com o vigia.
- **A testar no tablet:** `vigia-wifi --reinicia` (reinício forçado com o Wi-Fi bom: a conexão SSH cai e volta) e,
  se possível, reproduzir a falha real (estresse ligado e encerrado algumas vezes).
- **00:01 (08/12):** build `20261207-2357` publicado pela rede (kernel #3, loja verificada). Aguardando o Alan atualizar.

## 2026-12-08 05:40 — Tela preta sem ícones (imagem 2029, sem atualizar): o lançador sumiu no boot
- Alan: liga, carrega o sistema, mas fica numa tela sem ícones (boots 097 às 00:13 e 098 às 00:17). Ele **não** tinha
  atualizado (imagem `20261207-2029`).
- Por SSH: X, xinit e Matchbox vivos; area-transf/toque-longo/teclas vivos; **`lancador` ausente**, `/tmp/lancador.log`
  vazio, nada no dmesg (sem segfault/OOM). Rodado na mão funciona; aguentou 2 `SIGHUP` (o sinal da loja). Deixei-o
  rodando (`setsid lancador`) para devolver a tela.
- **Diferença dos boots 097/098 para o 096 (que funcionou): o cartão SD estava no tablet** (posto para apagar a chave
  de FEL). Com ele: swap no `mmcblk0p2`, `mmcblk0p3` em `/mnt/cartao`, e o boot ficou ~40 s mais lento (udev em
  68,8 s; antes ~25 s). Relação causal com o lançador **não confirmada**.
- Também: a loja atualizou 6 apps sozinha às 00:26–00:29 (bass, drascula, fotaq, lure, scummvm, sobre), porque o build
  das 23:57 republicou os pacotes da loja (o `sobre` novo lê `/tmp/wifi-estado`; na imagem 2029 mostra
  "desconectado" no Wi-Fi até atualizar). Lembrete: o `scripts/03` publica a loja na hora.
- **Correção (build novo):** `.xinitrc` vigia o lançador: se sair, reabre em 2 s e anota o código de saída em
  `/mnt/sd/logs/lancador-saidas.log` (5 saídas em menos de 30 s = desiste). A troca de fuso nas Configurações agora só
  encerra o lançador (o vigia reabre; antes abria outro).
- Próximo: confirmar se o SD tem relação (boot com e sem o cartão).
- **06:00 (08/12):** build `20261208-0549` publicado (Wi-Fi isolado + interface e lançador vigiados; substitui o 2357).
- **06:00 (08/12), build 0549 no tablet:** tela preta de novo. `lancador-saidas.log`: **`rc=139` (SIGSEGV) 9 s depois de abrir**;
  o vigia o reabriu. Não reproduz com o lançador aberto na mão, com `SIGHUP` em vários momentos, numa sessão nova do X
  (matei o X: o S99estacao novo o reabriu sozinho, ok) nem com o relógio pulando ±2 s. Só no boot.
- **Build `20261208-0611` (publicado 06:14):** `salva-core` (`core_pattern` com pipe, vale com `ulimit -c 0`) guarda o core
  de qualquer programa que cair em `/mnt/sd/logs/cores/` → analisar com `arm-linux-gdb` + `build/lancador-2.2/lancador`.
- **06:19 (08/12) — CAUSA ACHADA (core dump do salva-core):** `lancador` SIGSEGV em `strtoul` ← `est_cor` (cor do tema
  **nula**). O tema (`tema_carrega`) só era carregado no 1º `desenha()`, disparado pelo `Expose` da janela inicial. No boot
  (sistema carregado, Matchbox subindo) o `Expose` demorava > 5 s; o laço principal estoura o `select` de 5 s e chama
  `desenha_barra()` antes → `est_cor(cr, T.barra)` com `T` zerado → SIGSEGV. Aberto na mão o `Expose` chega na hora: não
  reproduzia. Não tem relação com o SD nem com o Wi-Fi (coincidência de boot mais lento).
- **Correção:** `tema_carrega()` logo depois do `XOpenDisplay` no lançador; `est_cor` (estacao.h, todos os apps) trata cor
  nula como cinza em vez de cair. Build novo em seguida.
- **06:30 (08/12):** build `20261208-0627` publicado com a correção do tema (lançador compilado às 06:25 com `tema_carrega()` na abertura; `est_cor` à prova de nulo).
- **06:33 (08/12):** a instância reaberta pelo vigia logo após o crash (06:19) ficou viva mas sem desenhar nada (captura toda preta, nem a barra) por 14 min; encerrada, o vigia abriu outra e a tela voltou. Hipótese: reaberta enquanto o Matchbox ainda subia, a janela não recebeu Expose. Com o tema na abertura o crash some; acompanhar se o vigia precisa conferir se a janela foi desenhada.
- **07:15 (08/12) — tablet travado, CPU 100%, toque sem resposta (bug meu no vigia-wifi):** 6725 sondas em 57 min (~2/s em
  vez de 1 a cada 10 s). Causa: no BusyBox o `sleep` é *nofork* (roda dentro do shell) e é interrompido pelo `SIGCHLD`
  quando um filho termina; a sonda é um filho → `while sleep 10` voltava assim que a sonda acabava. Encerrado o vigia ao
  vivo (CPU 83% ociosa; o Wi-Fi seguiu, pois wpa/udhcpc independem dele). **Correção:** `dorme N` por prazo
  (`date +%s` + `sleep 1`) no laço e nas esperas do reinício (os 3 s de LDO3 desligado também podiam sair curtos).
  Testado no tablet a partir do `/tmp`: 5 sondas em 40 s, CPU ociosa. Lição: em script BusyBox com filhos em segundo
  plano, nunca confiar no `sleep N` para medir tempo.
- **07:28 (08/12):** build `20261208-0725` publicado (tema na abertura + vigia-wifi com `dorme`). 07:51: toque "travado" era o alternador de apps em branco (preso no pico de CPU); fechou e a tela respondeu.

## 2026-12-08 08:10 — Build 0725 aprovado nos testes técnicos: lançador sem queda, CPU em repouso, reinício só do Wi-Fi OK
- Boot do `20261208-0725`: lançador abriu de primeira (sem saída no `lancador-saidas.log`, sem core novo); CPU ~81–90% ociosa;
  vigia-wifi a 1 sonda/10 s (3 em 30 s). Tela inicial conferida por captura.
- **`vigia-wifi --reinicia` (teste forçado):** 08:07:41 pedido → unbind do `ehci-platform 1c14000.usb` (USB bus 2 desligado),
  3 s, bind → MT7601 enumerou de novo, firmware carregado, `wifi-sobe` → **conectado de novo** (192.168.23.69); SSH de volta
  em ~41 s. **X e lançador com os mesmos PIDs** (interface intocada), **sem reiniciar o tablet** (uptime seguiu). Estado
  publicado: "reiniciando" durante e "conectado" depois. A placa não caiu ao religar a alimentação do Wi-Fi.
- Pendente: falha real do módulo (`-110`) só quando acontecer de novo; o vigia deve agir em ≤ 30 s.

### 08/12 — Loja 3.0: "Atualizar tudo" e visual novo

- Pedido do Alan: um botão para atualizar de uma vez todos os apps pendentes e uma repaginada no visual da loja.
- **`lojactl atualizar-todos`** (novo): confere o catálogo e instala todos os pendentes, um por vez. Mostra o progresso
  em linhas `[i/n] Nome`. Se um app falha, os outros seguem. O resumo fica na última linha (`OK: N app(s) atualizado(s)`
  ou `ERRO: x de n...; falhou: ...`). Usa a mesma trava das outras operações (o `auto` do S06loja pula enquanto roda).
  Testado no notebook numa área isolada (`LOJA_BASE`) com a loja real: 2 pendentes atualizados e 0 sobrando.
  - Observação: o `sha256sum` do GNU não tem `-s` (o do BusyBox tem). Para testar no notebook, usei um "shim" no PATH.
- **App `loja` 3.0** (`package/loja/src/loja.c`):
  - **cabeçalho:** marca, título, status ao vivo (a última linha do lojactl, ex.: "Atualizando 2 de 3: Drascula"),
    botão **Atualizar tudo (N)** e ↻ do catálogo (gira enquanto baixa);
  - **barra de progresso** de 3 px no cabeçalho: determinada no "tudo", indeterminada nas outras ações;
  - **categoria nova "Atualizações"**, com contador verde. Quando há pendentes, a loja abre nela, com uma faixa
    em degradê "N atualizações disponíveis" e o botão grande "Atualizar tudo";
  - **coluna de categorias** com ícones vetoriais (estrela, grade, setas, ✓); as categorias do catálogo levam um
    quadrado colorido com a inicial (cor estável por nome) e contadores em pílula;
  - **cartões:**
    - ícone com cantos arredondados (sem ícone: inicial sobre a cor da categoria);
    - marca lateral verde nos pendentes;
    - etiquetas NOVO / `versão antiga → nova` / instalado / categoria;
    - botões em pílula: Instalar (azul), Atualizar (verde), Remover (contorno vermelho, ação secundária),
      "Atualizando..." com listras animadas, "Na fila" com contorno;
  - estado vazio com ícone grande ("Tudo em dia" etc.);
  - `tema_carrega()` logo após o `XOpenDisplay`.
- **Pré-visualização sem o tablet:** `LOJA_PNG=saida.png [LOJA_CAT=n] [LOJA_SIMULA="i/t Nome"]` desenha num PNG
  (compilado no notebook com `-DBASE=... -DSD_MARCA=...` e os headers do staging). Conferidos os temas claro e escuro
  e o "tudo" em andamento.

### 08/12 (tarde) — CPU em repouso (~8–10%) e repaginada geral (lançador, menu, Configurações)

- A **Loja 3.0 foi aprovada** pelo Alan ("ficou perfeita, vamos manter como está").
- **Medição da CPU em repouso** (build 0829, SSH, 30 s): ~250 ticks ocupados de ~2960, ou seja, 8,4%
  (usr 26, nice 29, sys 185, softirq 8).
  - **Processos curtos:** 162 nasceram em 30 s (~5,4/s), quase todos do `vigia-wifi`:
    - `$(date +%s)` a cada segundo na espera `dorme`;
    - `sed` por campo (`campo`), 6 por ciclo de 10 s;
    - `dmesg | grep`, sonda com `sed`/`head` e `$(CONF)`.
    O tempo dos processos que morrem não aparece no `top`, só como "sys".
  - **`sugov:0`:** 23 ticks. O schedutil vinha com `rate_limit_us` = 366 µs e trocava de frequência ~4×/s
    (240↔1008 MHz). Cada troca ajusta a tensão do AXP209 pelo I2C (~17 IRQs/s do `mv64xxx_i2c`).
  - **Wi-Fi:** `kworker mt7601u` ~19 ticks + tasklets + ~200 IRQs/s do `ehci_hcd:usb2`. Isso é do driver com o
    power_save desligado (escolha de estabilidade): **não mexido**.
  - **GPU:** `kworker ... pp` (lima) 21 ticks, X 13, lançador 6. A barra era redesenhada a cada 5 s, com um
    `sh -c pidof svkbd...` a cada vez.
- **Correções:**
  - **`vigia-wifi`:**
    - relógio por `/proc/uptime` com `read` (builtin, sem processo);
    - resultado da sonda lido com `while read` (sem `sed`);
    - a sonda grava a saída do `iw` em arquivo e lê com builtins; txpower só a cada 60 s;
    - `dmesg|grep` a cada 30 s;
    - `/tmp/wifi-estado` só regravado quando muda;
    - `CONF` por `test` em vez de `$( )`.
    - Testado no tablet com as funções isoladas em `/tmp`: mesmos campos (ssid com espaço, sinal, vel, ip, tx).
    - Estimativa: de ~120 para ~17 processos a cada 30 s.
  - **`S02cpufreq`** (novo): `rate_limit_us` = 50000. A primeira subida continua imediata; só a oscilação rápida é cortada.
  - **Lançador:**
    - o teclado é procurado em `/proc/*/comm`, sem processo;
    - a barra só é redesenhada quando a assinatura muda (hora, bateria, tomada, Wi-Fi, VPN, volume, RAM,
      CPU, teclado, tema), em ciclos de 10 s (5 s com a cortina aberta);
    - o "Vol" some na hora certa.
  - **Configurações:** `atualiza-sistema estado` (2 processos) não roda mais a cada 2 s com a seção aberta (cache).
- **Repaginada (estilo da Loja 3.0):**
  - **`estacao.h`:**
    - `est_glifo` (26 glifos vetoriais: estrela, grade, globo, documento, play, controle, joystick, chave, código,
      pulso, escudo, engrenagem, sol, som, wifi, teclado, mão, relógio, chip, setas, check, sacola, imagem,
      energia, lua);
    - `est_item_lateral` (item da coluna com quadrado colorido, rótulo e contador em pílula);
    - `est_pilula` (botão cheio ou contorno);
    - `est_cor_de`.
    - Atenção: `est_icone` já existia (carrega PNG), daí o nome `est_glifo`.
  - **Lançador 3.0:**
    - tela inicial com relógio grande (72 px) e data por extenso com sombra;
    - pílula verde "N atualizações na Loja", que abre `loja --categoria Atualizações` (conta os
      `instalados/*.versao` com "*", a cada minuto e no SIGHUP);
    - dock de vidro centrado embaixo com os essenciais (células de 112 px).
  - **Menu iniciar 2.0:**
    - cabeçalho com marca, "N apps · segure um app para favoritar" e botão **Loja**;
    - coluna com ícone por categoria e contadores;
    - cartões com sombra e estrela discreta.
  - **Configurações 2.0:**
    - coluna com ícones;
    - cabeçalho da seção (ícone colorido, título e descrição);
    - linhas agrupadas em cartões, com títulos de grupo;
    - chave liga/desliga com sombra;
    - −/+ em pílula;
    - botões em pílula (Remover/Esquecer em contorno);
    - Wi-Fi com cartão de estado e barrinhas de sinal;
    - Data e hora com relógio grande;
    - Sistema em grupos Sobre/Preferências/Energia;
    - **rolagem vertical** (arrastar; indicador à direita);
    - aviso em pílula no rodapé.
  - **Pré-visualização no notebook** (como na loja), com `-DRAIZ=<cópia do tablet>` e `-DSEM_IMLIB`:
    - `LANCADOR_PNG=...` (+`LANCADOR_APERTA`);
    - `MENU_PNG=... [MENU_CAT]`;
    - `CONF_PNG=... [CONF_SEC] [CONF_ROL] [CONF_AVISO]`.
    A cópia de `/usr/share/applications`, dos ícones e do fundo é baixada por `tar -ch` pelo SSH.

### 08/12 — App Calendário (loja) + relógio do lançador abre o calendário

- Pedido do Alan: calendário instalado pela loja; tocar no relógio da tela inicial abre o app.
- **`package/calendario`** (C + cairo, `estacao.h`, visual da Loja 3.0) + receita `loja/receitas/calendario.receita`
  (Escritório, ícone `calendario/icone.png` gerado com pycairo):
  - **mês em grade** (domingo a sábado); hoje em círculo azul, dia escolhido com contorno;
  - **troca de mês:** ‹ ›, "Hoje", arrastar para os lados, setas/PageUp/PageDown;
  - **feriados nacionais offline:** fixos, incluindo Consciência Negra (20/11); móveis pela Páscoa (Carnaval seg/ter,
    Quarta de Cinzas, Sexta-feira Santa, Páscoa, Corpus Christi). Conferido: Carnaval 2027 = 8 e 9/02;
  - **painel do dia:** feriado em pílula e compromissos (hora ou "dia todo"); tocar num compromisso mostra
    **Remover**; "+ Novo compromisso" abre o formulário no alto da tela (hora −/+ de 15 em 15 min, "Dia todo",
    texto com teclado virtual, Colar, Enter salva);
  - **arquivo:** `/mnt/sd/calendario.txt` (sem a área de dados: `~/.estacao/calendario.txt`), formato
    `AAAA-MM-DD<TAB>HH:MM|--:--<TAB>texto`, gravado com fsync + rename;
  - instância única (`est_ja_aberto`); `tema_carrega()` logo após o `XOpenDisplay`; a virada do dia é conferida a cada 30 s;
  - pré-visualização: `CAL_PNG=... [CAL_DATA] [CAL_FORM] [CAL_EV]` (`HOME=` aponta o arquivo de teste).
- **Lançador:** o toque no relógio grande (tela inicial) ou na hora/data da barra abre o `calendario`, só se
  `/usr/bin/calendario` existir (app instalado). Sem o app, nada acontece, como antes.
- Publicado no build **20261208-1033** (sistema + Calendário 1.0 na loja).

### 08/12 — App Relógio (loja): alarmes, cronômetro, temporizador + integração com Calendário e tela inicial

- Pedido do Alan: app de alarme "completinho", com cronômetro, na loja, ligado ao relógio da tela e integrado ao Calendário.
- **`package/relogio`** (C + cairo, `estacao.h`, visual da Loja 3.0), receita `relogio.receita` (Utilitários, ícone pycairo),
  instala `relogio`, `despertador` e `/usr/share/estacao/alarme.wav` (bipes gerados em Python):
  - **Alarmes:** hora (−/+ 1 h, −/+ 5 min, ±1 min), dias da semana (atalhos Seg a Sex / Todos / Uma vez), nome,
    chave liga/desliga, "toca em 9 h 05 min"; "uma vez" desliga sozinho depois de tocar. Arquivo `/mnt/sd/alarmes.txt`
    (`id<TAB>HH:MM<TAB>máscara-dias<TAB>ativo<TAB>rótulo`), fsync + rename;
  - **Cronômetro** com voltas (até 60; estado em `/tmp/relogio-cron`, continua contando com o app fechado);
  - **Temporizador** com anel de progresso, atalhos 1–30 min, +1 min, pausar (estado em `/tmp/relogio-timer`);
  - **Ajustes:** soneca (5–30 min), volume mínimo do alarme (sobe o `Power Amplifier` e devolve depois), testar som,
    lembrete dos compromissos do Calendário (desligado/5/10/15/30/60 min antes).
- **`despertador`** (serviço, sem forks em repouso): dorme até o próximo evento (máx. 60 s, segue acertos do relógio;
  SIGHUP = recalcular), flock em `/tmp/despertador.lock`, sai sozinho se o app for removido. Dispara
  `relogio --toque alarme|timer|lembrete RÓTULO HORA`. Publica o próximo alarme em `/tmp/proximo-alarme`.
  Quem inicia: o lançador (na abertura e a cada SIGHUP da loja) e o próprio app. Testado isolado no notebook:
  temporizador, soneca, alarme "uma vez" (e desligamento) e lembrete do Calendário no segundo certo.
- **Tela do alarme tocando:** tela cheia, sino animado, Soneca/Parar grandes (lembrete: Abrir Calendário/OK); acende a
  tela apagada; som em laço até 5 min (timer 1 min, lembrete 2 toques/2 min); não atendido → para som e animação.
- **`standby-tela`:** novo **SIGUSR2 = acender a tela** (e soltar o touch). Anuncia em `/tmp/standby-tela.acende`; o Relógio
  só manda SIGUSR2 se o arquivo existir (o standby-tela antigo morreria com o sinal).
- **Integração:**
  - tela inicial: toque na **hora** → Relógio, na **data** → Calendário (com um só instalado, ele vale para os dois);
    pílula laranja "🔔 amanhã 07:00 · Trabalho" com o próximo alarme (toque → aba Alarmes); barra: hora/data → Calendário
    (ou Relógio, se só ele estiver instalado);
  - Calendário (REV 2): painel do dia lista os alarmes daquele dia (toque → Relógio) e mostra um sino nos compromissos
    que o Relógio vai avisar;
  - Relógio: aba Alarmes mostra o próximo compromisso com hora e atalho para o Calendário.
- Pré-visualização: `REL_PNG=... [REL_ABA=0..3] [REL_FORM=1] [REL_TOQUE=alarme|timer|lembrete]`.
- Publicado no build **20261208-1053** (sistema com standby-tela/lançador novos + Relógio 1.0-1 e Calendário 1.0-2 na loja).

### 08/12 — 🏷️ BETA 0.7 congelada (build 20261208-1053)

- Alan: "A princípio tudo perfeito, vamos fechar uma versão estável."
- SSH antes de congelar (25 min ligado): CPU em repouso **3%**, **28 forks/30 s**, 62 MB usados; `despertador`, `standby-tela`
  (com `/tmp/standby-tela.acende`) e lançador rodando; sem core neste build. `vigia-wifi` reiniciou o módulo às 10:38 (ok).
- Core `loja.sig6` de 10:17: `_XAllocID` → assert do Xlib ao perder a conexão com o X — o tablet reiniciava para
  atualizar (boot 10:18). Inofensivo.
- `releases/beta-0.7/` (mesma estrutura da 0.6; kernel/DTB/U-Boot/seletor iguais), `SHA256SUMS` conferido.

### 08/12 — Pós-BETA 0.7: nome Brisa, jogos (lote 1), Controle 3.0, Arquivos 2.0 (em build)

- **Nome:** sistema **Brisa**; programas "Brisa + função", repositório `brisa-<função>` (Alan). Tabela em `docs/14`.
  `/etc/estacao-versao` passa a "Brisa 0.8 beta (vertente leve)"; nomes internos (`estacao.h`, `estacao.conf`) ficam.
- **Jogos, lote 1** (dados baixados e conferidos; licenças shareware/freeware permitem distribuir de graça):
  - **Quake** (núcleo `libretro-tyrquake` + `quake-shareware`: PAK0.PAK md5 5906e599…, shareware 1.06);
  - **Wolfenstein 3D** (`libretro-ecwolf`, pk3 embutido + `wolf3d-shareware` 1.4);
  - **Heretic** (`chocolate-doom` do Buildroot + `heretic-shareware`: htic_v12.zip md5 420b23b3…, WAD em DEICE/LHA
    extraído com o `7z` do notebook — não há host-p7zip; HERETIC1.WAD md5 ae779722…);
  - **Cave Story** (bônus: `libretro-nxengine` + `cavestory-data`, freeware);
  - **Flare** (RPG de ação livre; `flare-engine`/`flare-game` do Buildroot; `jogo-flare` grava settings com
    tela cheia 800x480 e `touch_controls=1`);
  - **Hexen ficou de fora:** a demo diz "NOT a shareware product" e não autoriza redistribuir.
  - Fontes: `buildbot.libretro.com/assets/cores/` (Quake, Wolf3D, Cave Story) e espelho GWDG do idsoftware (Heretic).
- **Brisa Controle 3.0** (`controle`): joystick (8 direções, zona morta 30%, dono = dedo que começa na base, redesenho
  só da região), 2/4/6 botões (L/R), tamanho 80–130%, teclas por jogo; perfis do usuário em `/mnt/sd/controles/`
  (`padrao.conf` + `<jogo>.conf`, só o que difere); tela `controle --config` (app "Controle virtual" e Configurações →
  Jogos → Configurar). Prévia: `CTRL_PNG=... [CTRL_JOY] [CTRL_B] [CTRL_PICK] [CTRL_ROL]`.
- **Brisa Arquivos 2.0:** lugares na coluna lateral (glifos novos casa/pasta/pendrive/nuvem), cabeçalho com
  voltar/pasta/caminho e "+ Nova pasta"/"Colar aqui", lista em cartões, ícones por tipo (imagem, som, vídeo, PDF,
  compactado, ROM), avisos em pílula, janelas em pílulas. Lógica e zonas iguais. Prévia: `ARQ_PNG=... [ARQ_DIR]`.
- Publicado no build **20261208-1226** ("Brisa 0.8 beta"): sistema com Arquivos 2.0, Configurações (Jogos → Configurar controle), lançador; loja com Quake, Wolfenstein 3D, Heretic, Cave Story, Flare e Controle virtual 3.0. O 1º build (1202) parou no `verificar`: as receitas do RetroArch não declaravam o `painel` (corrigido).

### 08/12 (tarde) — Lote 2 de jogos e o vazamento de dados para a imagem

- **Lote 2** (pacotes novos): XMoto 0.6.3 (CMake fora da árvore; o `xmoto.bin` é gerado por `package/xmoto/xmoto-pack.py`,
  mesmo formato XBI3 do `xmoto --pack`, que não roda no cross-compile), Extreme Tux Racer 0.8.4 (pacote `sfml` 2.6.2 nosso),
  Brogue CE 1.16, OpenTTD 15.3 (+ OpenGFX 8.0/OpenSFX 1.0.3; ferramentas `strgen`/`settingsgen` compiladas no notebook com
  `OPTION_TOOLS_ONLY` → `HOST_BINARY_DIR`; usar `HOSTCXX_NOCCACHE`, o CMake não aceita "ccache g++").
- **Achado (build 1426, imagem de 64 MB em vez de 33):** o `03` dava `dirclean` em **todos** os pacotes do `buildroot-ext`,
  inclusive os baixados. Reinstalar por cima deixa arquivos idênticos (mesmo inode e data, via `cp -a` ou o "Up-to-date" do
  CMake), que o Buildroot não atribui ao pacote (`.files-list.txt` compara antes/depois). Resultado: a loja não leva esses
  arquivos e o `post-fakeroot` não os tira da imagem. Afetou Cave Story (o pacote da loja da 1226 estava **sem os dados**;
  funcionava porque eles vinham na imagem), XMoto, OpenTTD, Brogue e parte do Tux Racer.
- **Correção no `03`:** recompila sempre só os pacotes `SITE_METHOD = local`; os baixados só quando algo na pasta do pacote
  mudou desde a instalação; antes do `dirclean` apaga do target os arquivos do `.files-list.txt`. Limpeza única do target e
  REV+1 das 5 receitas para os tablets reinstalarem.
- **Teste do Alan (build 1452):**
  - **Brogue:** tela minúscula, ilegível. A grade é fixa (100×34 células) e em 800 px cada célula fica com ~8 px:
    não serve para esta tela. Receita movida para `receitas-fora` (o lojactl remove dos tablets).
  - **XMoto:** "abriu e fechou, sem ícone". O atalho sem ícone era o `xmoto.desktop` do próprio jogo, vazado do build 1426
    para a imagem (removido; hook `*_SEM_ATALHO` no xmoto e no openttd). O crash (core 15:56, SIGSEGV fora de qualquer lib)
    não se repetiu: pelo SSH, direto e via `jogar`, o jogo abriu e rodou (GL "Mali400 (Mesa)", sem VBO/FBO/shaders); só
    cai ao ser encerrado (SIGSEGV no `UserUnload`, benigno). A acompanhar.
  - **Extreme Tux Racer 0.8.4:** tela piscando e corrompida, **travou o tablet** (Alan desligou). Sem rastro nos logs
    (o boot-*.log só cobre a inicialização). Trocado pela **0.6.0** (SDL 1.2, sem SFML/OpenAL), com opções leves e
    um vigia no `jogo-etr` que mata o jogo se a MemAvailable cair abaixo de 40 MB (registro em `/tmp/jogo-etr.log`).
    Se travar de novo com memória sobrando, a causa é o driver lima e o jogo sai da loja.
- **OpenTTD (Alan, 08/12 16:3x): OK, funcionando.** Aviso "nenhuma GPU compatível" (pede OpenGL 3.2) é benigno; o `jogo-openttd` (REV 3) passa a gravar `videodriver = sdl`, `video_hw_accel = false` e `participate_survey = 1` (sem a pergunta da pesquisa).
- **XMoto, tela preta (Alan, 08/12):** novo core (SIGSEGV) logo depois de o Wi-Fi travar (vigia em laço de reinício,
  `-110` do mt7601u); o OpenTTD aberto ficou em **estado D** (preso no kernel: rede com o Wi-Fi travado). Diagnóstico pelo
  console USB (`scripts/uconsole.py /dev/ttyACM0`), já que o SSH caiu. Causa provável da tela preta: o XMoto desenha com
  OpenGL antigo (`glBegin`, sem VBO/FBO), que o lima mostra errado (mesma família do Tux Racer 0.8.4). Correção: compilar
  também o desenho por software (`-DUSE_SDLGFX=ON`) e abrir com `--drawlib SDLGFX --nowww` (sem acesso à internet).
- **Build do Tux Racer 0.6 barrado pelo `verificar`:** sobraram no target os arquivos do `brogue-ce` e do `sfml` (saíram da
  loja). Limpos pelo `.files-list.txt` + `dirclean`.
- **Armadilha (minha):** laço de espera `while pgrep -f 03-build-linux.sh` casa com a própria linha de comando e nunca
  termina (a mesma do `pkill -f`). Esperar pelo PID ou por um arquivo de resultado.

### 08/12 (noite) — Preparação para trocar o Wi-Fi por RTL8188EUS

- O Alan vai trocar o módulo MT7601UN (travamentos `-110` frequentes) por um **RTL8188EUS** (Wi-Fi só, sem Bluetooth).
- No kernel 6.12 o 8188EU está no `rtl8xxxu` **fora** do `RTL8XXXU_UNTESTED` (IDs 0bda:8179/0179). Mudanças:
  - `linux.fragment`: `CONFIG_WLAN_VENDOR_REALTEK=y`, `CONFIG_RTL8XXXU=m` (o `CONFIG_MT7601U=m` continua: imagem serve às duas placas);
  - defconfig: `BR2_PACKAGE_LINUX_FIRMWARE_RTL_81XX=y` (`rtlwifi/rtl8188eufw.bin`);
  - `S30modules` carrega `rtl8xxxu`; `vigia-wifi` conta erros de `mt7601u` ou `rtl8xxxu` (o reinício pelo unbind do
    `ehci 1c14000.usb` já era genérico).
- **Sem cabo:** o zImage saiu **idêntico** ao da BETA 0.7 (mesmo SHA256; kernel "#3 SMP Sun Nov 29"): ligar um driver como
  módulo (`=m`) com o cfg80211/mac80211 já em módulo não muda o kernel principal, só acrescenta o `rtl8xxxu.ko`. Logo,
  atualização normal pela rede. O firmware só entrou depois de `linux-firmware-dirclean` (opção nova do pacote).
- Publicado no build **20261208-2046** (kernel #3 igual, zImage idêntico; `rtl8xxxu.ko` + `rtlwifi/rtl8188eufw.bin` na imagem). Inclui também SDL2 com OpenGL (XMoto), Tux Racer 0.6 e OpenTTD REV 3.
- **Troca feita pelo Alan (08/12, 21h):** o tablet (ainda no build 1828, sem o `rtl8xxxu`) enxerga o módulo novo na USB:
  `0bda:0179` "802.11n NIC" (RTL8188EUS/ETV, na tabela do `rtl8xxxu`), sem `wlan0`. Sem Wi-Fi → atualização pelo cabo (`15`).
- **MAC:** a reserva DHCP (192.168.23.69) e as regras do FortiGate estão no MAC do módulo antigo (`02:00:00:00:00:01`).
  O `wifi-sobe` agora aplica o MAC de `/mnt/sd/wifi-mac`, se existir (gravado pelo console com o MAC antigo).
- O auto mode do Claude Code barrou encadear o `15` (grava a NAND) depois do build sem supervisão: o `15` roda só com o
  Alan acompanhando.
- **Wi-Fi novo funcionando (08/12, 21:47):** a 1ª tentativa do `15` parou na cópia do sistema (sinal −91 dBm a 1 Mbit/s:
  **antena não soldada**). Com a antena: −63/−67 dBm, TX 39 Mbit/s MCS 4, ping 0% de perda. `15` com `DESDE=3` concluiu:
  build **20261208-2114** em `ubi0:sistema-a`, boot autônomo pela NAND, `rtl8xxxu` carregado, MAC `02:00:00:00:00:01`
  (via `/mnt/sd/wifi-mac`), IP 192.168.23.69. Core `lancador` sig6 às 21:42 = durante o reboot do processo (benigno).
- Lição: com a parte inicial do boot apagada (FEL) o tablet não "quebra": desligar e ligar cai no FEL e o `15` retoma.

### 08/12 (noite) — Brisa Wi-Fi: liga/desliga, potência e economia (pedido do Alan)

Pedido: app de ajuste do Wi-Fi melhorado, dentro do painel existente, e tirar a limitação de potência (sinal fraco).
- Antes: o `wifi-sobe` e o `vigia-wifi` fixavam **10 dBm** (`txpower fixed 1000`, herança do MT7601, 24–27/11).
- Novo comando **`wifi`** (`/usr/bin/wifi`): `liga|desliga|alterna`, `potencia 0|5..20` (0 = automática, o máximo do
  módulo), `economia 0|1`, `aplica`, `radio`. Preferências em `/mnt/sd/estacao.conf` (`wifi_ligado`, `wifi_potencia`,
  `wifi_economia`) e cópia `/tmp/wifi-pref` para o vigia ler sem processos. O `iw` roda em segundo plano (isolamento).
  Testado no notebook em área isolada (`WIFI_CONF`/`WIFI_PREF`).
- **Padrão novo: potência automática** (o RTL8188EUS não tem o problema do MT7601). Economia de energia: desligada.
- `wifi-sobe`: respeita o desligado e aplica `wifi radio` antes de associar e 8 s depois.
- `vigia-wifi`: desligado pelo usuário → publica `estado=desligado` e não reinicia nada; reaplica a potência escolhida
  só se for fixa.
- Painel rápido (lançador): **toque na peça Wi-Fi = liga/desliga; segurar (≥ 450 ms) = Configurações → Wi-Fi**
  (marca "›" no canto). Desligado aparece como "Wi-Fi desligado".
- Configurações → Wi-Fi: grupo RÁDIO (chave Wi-Fi, Potência −/+ 5/8/11/14/17/20 dBm/Máxima, Economia de energia),
  qualidade do sinal em palavras, grupo DETALHES (IP, velocidade, potência atual, MAC, módulo) e "Reiniciar o Wi-Fi"
  (`vigia-wifi --reinicia`). Prévia PNG conferida antes do build.

### 09/12 — Jogos aprovados

O Alan: "Todos os jogos funcionaram." Lote 1 (Quake, Wolf3D, Heretic, Cave Story, Flare) e lote 2 (XMoto com SDL2+OpenGL,
Extreme Tux Racer 0.6.0, OpenTTD) aprovados. Brogue CE segue retirado (tela minúscula). Próximo: bugs do Alan, um por um.

### 09/12 — Brisa no GitHub (conta themaxalan-dot)

O "Bitbucket" das premissas era confusão de nomes: a conta criada pelo Alan é no GitHub (`themaxalan-dot`, `gh` logado
com escopo `repo`, chave SSH do notebook). Decisão: tudo no GitHub, Bitbucket descartado.
- **Repositórios (privados):** `brisa-os` (árvore completa: buildroot-ext, scripts, docs, patches, CLAUDE.md),
  `brisa-loja` (cliente, app, `loja.py`, receitas e o guia "crie sua própria loja") e um `brisa-<função>` por programa
  (26 programas, mapa em `scripts/github/repos.conf`). Programas = cópias sincronizadas; o desenvolvimento segue no
  `brisa-os`.
- **Versões no `brisa-os`:** estável `beta-0.7` (Latest) e instável `instavel` (pré-lançamento, build 2203), substituída
  a cada `16` (o `16` chama o `17 instavel` e o `17 loja`; `GITHUB=0` desliga).
- **Apps compilados:** release `pacotes` do `brisa-loja`, envio incremental (só pacotes novos; apaga os retirados).
- **Segurança da exportação** (`scripts/17-publica-github.sh`): só os caminhos do mapa; nunca `authorized_keys`;
  trocas de `privado/github-sanitiza.sed` (rede Wi-Fi, MAC, IPs 10.10.x → 192.168.x, usuário do NAS, nome → "autor");
  barra o envio se sobrar padrão de `privado/github-proibidos.txt`. `privado/` nunca é exportada. Ensaio local
  (`ENSAIO=1`) limpo antes do envio; commits com o e-mail noreply do GitHub.
- **Limite do GitHub:** "too many repositories, too quickly" após 10 criações seguidas; o resto foi criado com pausas.
- **Licenças dos apps da loja** conferidas no `show-info`: terceiros com licenças livres ou dados de jogos de
  distribuição gratuita (shareware id/Raven/Apogee, aventuras freeware do ScummVM, Tyrian, Cave Story freeware);
  nenhuma ROM. Nossos pacotes ganharam `<PKG>_LICENSE = GPL-3.0+`.
- **Antes de tornar público:** imagem sem a chave SSH do autor (o rootfs publicado ainda tem `authorized_keys` e o
  `loja.conf` do NAS), fontes de terceiros (`make legal-info`), `lojactl` com espelho HTTPS (curl).
- **09/12 (tarde):** pedido do Alan: autor **Alan Grossi**, com os méritos divididos com o Claude ("criamos juntos");
  hardware bem claro em todo o projeto; todos os repositórios como um projeto só. Feito: commits como "Alan Grossi"
  (e-mail noreply) com o Claude como coautor; `AUTORES.md` e seções "Hardware" e "Autores" em todos os LEIA-ME
  (`scripts/github/hardware.md`, `autores.md`); descrição com o hardware, página do projeto e tópicos iguais em todos
  (`allwinner-a13`, `ainol-novo7`, `brisa-os`...); notas das versões com o hardware no topo. As trocas "Alan → autor"
  saíram do `privado/github-sanitiza.sed` (o usuário do NAS continua trocado). Organização: nomes `brisa-os`,
  `brisaos` e `brisa-linux` livres; o Alan cria a organização no site (a API não cria) e eu transfiro os repositórios
  e publico o perfil (`scripts/github/README-perfil-org.md`, repositório `.github`).
- **09/12:** organização **Brisa-OS** criada pelo Alan (github.com/Brisa-OS); os 11 repositórios transferidos (o GitHub redireciona os endereços antigos), o `17` usa `DONO=Brisa-OS`; perfil só para membros (`.github-private`, `scripts/github/publica-perfil.sh`; `REPO=.github` quando abrir).
- **09/12:** organização completa: 27 repositórios + `.github-private` (perfil para membros), todos privados, sincronizados; nenhum envio barrado.

### 09/12 — Ajustes para abrir o projeto ao público (pedido do Alan)

- **Overlay privado:** `privado/overlay/` (fora do GitHub) com `root/.ssh/authorized_keys`, `etc/loja.conf` (NAS +
  GitHub) e `etc/brisa-local.conf` (`NAS_PADRAO`, `BACKUP_URL`). O `03` o copia para `~/build/ainol-a13/privado-overlay`
  e o põe por cima do overlay público (`BR2_ROOTFS_OVERLAY` com os dois); `PUBLICO=1` compila sem ele. A chave saiu
  do overlay público.
- **Padrões genéricos no código:** `lojactl`/`atualiza-sistema`/Armazenamento → loja do GitHub; Arquivos (NAS) e
  `backup` leem `/etc/brisa-local.conf` (vazio no público); exemplos de IP 192.168.0.x (Ponte, painel).
- **`lojactl` com HTTPS:** `baixa()` (https pelo curl, desiste abaixo de 1 KB/s por 30 s; http pelo wget) e `url()`
  (Releases do GitHub: tudo numa pasta, `icone-<id>.png`). Testado no notebook em área isolada contra o NAS
  (catálogo + instalar Calculadora). O `17 loja` sobe os ícones avulsos e a `retirados.lista`.
- **Imagem pública:** `scripts/18-imagem-publica.py` refaz o cpio da imagem testada (sem extrair; donos/permissões/nós
  intactos): tira os arquivos do overlay privado e a `authorized_keys`, põe a versão pública do `loja.conf`, aplica as
  trocas de texto e as binárias de mesmo tamanho (`privado/github-binario.txt`) e barra padrões proibidos ("PRIVATE KEY"
  só em texto: as bibliotecas de cripto têm a frase). BETA 0.7: 3441 → 3440 arquivos, ok. O `17 estavel/instavel`
  sempre publica a variante pública (sem o `sdcard.img`, que leva a imagem do autor), com SHA256SUMS refeito.
- **Fontes de terceiros:** `make legal-info` (243 pacotes; os nossos não entram, o código está nos repositórios) →
  versão `fontes` do `brisa-os` (`17 fontes`, partes de 1,9 GB, sem as ferramentas do host).
- Licenças dos nossos pacotes: `<PKG>_LICENSE = GPL-3.0+`.
- **09/12:** tudo pronto e conferido (imagens publicadas sem a chave; build 20261209-1657 do tablet com a chave e o NAS, publicado no NAS). Tornar público: `scripts/github/torna-publico.sh` (o modo automático do Claude barra mudar a visibilidade; o Alan roda).

### 12/12 — Projeto público; endereço da loja e caminhos do NAS configuráveis

- **Público:** o Alan rodou `scripts/github/torna-publico.sh` (1º: o gh 2.45 não tem `--accept-visibility-change-consequences`;
  trocado por `gh api -X PATCH ... visibility=public`): 28 públicos + `.github-private`. Tablet atualizado para o
  20261209-1657: SSH pela chave do overlay privado ok, loja NAS + GitHub, X/lançador ok.
- **Loja pelo GitHub testada** (notebook, área isolada): catálogo + 67 ícones + instalação ok. Achado: o `17 loja`
  comparava só o NOME do pacote; pacote recompilado com a mesma versão ficava velho no GitHub (SHA256 não conferia).
  Agora compara o SHA256 do catálogo publicado e o tamanho de cada arquivo (84 pacotes reenviados).
- **Pedido do Alan: configurar o endereço da loja e do NAS.**
  - Loja: botão ⚙ no cabeçalho da Loja → `configuracoes loja` → janela "Endereço da loja" (Padrão/Testar/Salvar;
    vários endereços separados por espaço). Grava `/mnt/sd/loja.conf` (só caracteres de endereço: o shell lê), que
    vale por cima do `/etc/loja.conf` no `lojactl`, `atualiza-sistema` e Armazenamento. Linha "Endereço da loja" em
    Configurações → Sistema. "Testar" = `curl` no `loja.lista` (prazo 10 s).
  - NAS: `nas` aceita caminhos — item de pastas `Dados/Fotos` (monta `//servidor/Dados/Fotos` em
    `/mnt/nas/Dados-Fotos`) e servidor com endereço completo (`\\servidor\Dados\Fotos`, `//…`, `smb://…`). Formulário
    do Arquivos: "Servidor ou caminho", "Pastas ou caminhos", exemplos nos campos vazios. Prévias PNG conferidas.
- **Build 20261212-1447** publicado (NAS + GitHub instável + loja). Tablet segue no 20261209-1657 até o Alan atualizar.
- **microSD não reconhecido (12/12):** nenhum evento no kernel ao tirar/pôr o cartão; o pino de detecção (gpio-192, `cd`,
  ativo em baixo) fica sempre em "presente". Rebind do `sunxi-mmc 1c0f000.mmc` (autorizado pelo Alan): o driver sobe,
  mas o controlador fica com clock 0 e o cartão não é lido (sem `mmcblk0`). Suspeita: slot (detecção travada e/ou
  contatos de dados; o slot já tinha mau contato em 28/11) ou o cartão. Próximo: testar o cartão no notebook.
- **Cartão no notebook (12/12): lido normalmente** (2 GB, partições boot/swap/dados do projeto). O defeito é do slot do
  tablet. Com o detector em "presente", o rebind faz o kernel tentar o cartão e ele não responde (o kernel não loga
  falha de varredura): contatos de dados/alimentação do slot. Lembrar: o slot JÁ é o substituto (de sucata, trocado pelo
  Alan) e já teve o pino de GND mal soldado; primeiro conferir essas soldas (GND e chave de detecção). O Alan vai verificar.
- **Extreme Tux Racer "abre e fecha" (12/12):** o pacote `etr-0.6.0-3` tinha só o `jogo-etr` (sem binário nem dados):
  os arquivos do etr tinham sumido do `target` (limpeza da troca 0.8.4 → 0.6.0, 08/12) com o stamp de instalado
  intacto, e o `loja.py` empacotou o que restou. Correção: `make etr-reinstall`, REV 4 (365 arquivos, 32 MB), NAS +
  GitHub. O `loja.py` agora barra pacote de receita sem nenhum arquivo no target. Obs.: o `17 loja` reenviou 95
  pacotes (o empacotar regrava todos; o gzip muda): otimizar depois.
- **Tux Racer, 2ª causa (12/12):** com o rev 4 o jogo abria a tela inicial e caía (core: SIGSEGV em
  `TTexture::DrawFrame`). Saída: "could not load image ... .png" para TODAS as texturas: o `SDL_image` estava
  compilado **sem PNG** (`BR2_PACKAGE_SDL_IMAGE_PNG` desligado). `package/etr/Config.in` agora dá `select` na
  opção; `sdl_image-dirclean`; receita REV 5.
- **NAS: SMB ou SFTP (pedido do Alan, opção 1 + 3):** `nas` com `TIPO=smb|sftp`, `DOMINIO` (SMB, `domain=`) e
  `CHAVE` (SFTP: chave privada, `IdentityFile`, chmod 600). SFTP pelo `sshfs` do app **Ponte** (fica fora da
  imagem, por leveza); servidor aceita `host:porta` e `sftp://`; `known_hosts` em `/mnt/sd/.ssh` (accept-new). A senha
  (ou frase da chave) vai ao ssh pelo `nas-askpass` (`SSH_ASKPASS_REQUIRE=force`), que a lê do `nas.conf`: nunca na
  linha de comando. Formulário do Arquivos: pílulas SMB | SFTP e 5ª linha Domínio/Chave (prévias conferidas).
  **Não testado com servidor SFTP real ainda.**
- **Página do projeto bilíngue (pedido do Alan):** padrão `README.md` (PT) + `README.en.md` (EN) em todos os
  repositórios (`17`: `README-<repo>.en.md` ou `README-programa.en.modelo` + `repos-en.conf`; `hardware.en.md`,
  `autores.en.md`); perfil da organização nas duas línguas; `docs/15-compatibilidade.md` e
  `docs/16-portar-para-outra-placa.md` (+ `docs/en/`). Base da lista: nosso DTS e U-Boot vêm do "Q8 tablet" A13 do
  kernel oficial (há Q8 A23/A33 também). Faltam as capturas reais em `docs/imagens/` (inicio, menu, loja).
- **Página publicada (12/12):** `17 codigo` (27 repositórios com README.md + README.en.md) + perfil público e privado.
  Capturas do Alan em `docs/imagens/` (inicio, menu, loja, jogos = DOOM com o controle). A captura da Loja das 15:48
  mostrava o IP do NAS no subtítulo ("catálogo atualizado de http://..."): usada a das 15:49. Cuidado com isso em
  capturas futuras.
- **Lote 3 de jogos (pedido do Alan, 12/12):** pacotes novos `sgt-puzzles` (GTK2, binários `sgt-*`, menu em painel
  "Quebra-cabeças" com os 40 em português), `libretro-2048`, `libretro-mrboom`, `libretro-dinothawr` (licença não
  comercial: redistribuição grátis permitida), `rocksndiamonds` 4.4.2.4 (SDL2, dados inclusos, `BASE_PATH`),
  `nsnake` (xterm), `gb-ucity` (µCity, GPL-3) e `gb-libbet` (zlib). O Tobu Tobu Girl saiu: não publica a ROM e
  compilar exige o GBDK antigo; no lugar, Libbet. Receitas com script `jogo-<id>` e perfil do controle.
- **Testes do lote 3 (12/12):** L1 Quebra-cabeças ✅, L2 2048 ✅ (joystick ruim em jogo de grade → `modo=direcional`
  nos perfis de 2048, Dinothawr, Rocks'n'Diamonds e Cobrinha, REV 2), L3 Mr.Boom ✅ (fluido), L4 Dinothawr ✅.
  **L5 Rocks'n'Diamonds abria e fechava:** SIGSEGV antes de qualquer log (core truncado; falha em `strnlen` da libc).
  Teste A/B com HOME em /tmp: sem `setup.conf` abre; com o nosso `setup.conf` de 3 linhas (fullscreen/sound) cai.
  O jogo não aceita um setup.conf incompleto. `jogo-rocksndiamonds` REV 3: não cria mais o arquivo e apaga o da REV 1.
  Sem ele, a janela já ocupa a área útil (792×414, Matchbox). Testado no tablet em /tmp antes de publicar.
- **L6 Cobrinha não abria (12/12):** o nSnake exige terminal ≥ 80x24 ("Your console screen is smaller than 80x24");
  com `-fs 16` o xterm tinha bem menos. Medido no tablet (`stty size`): fs 12 = 21x78, 11 = 22x87, 10 = 24x98.
  `jogo-nsnake` REV 3 com `-fs 10`; testado no tablet antes de publicar.
- **"Não apareceu para atualizar" (12/12):** versão do nSnake = hash do git (40 caracteres) + REV; o app da Loja
  guarda a versão em 32 bytes, então a instalada e a nova ficavam iguais depois do corte (o `lojactl` via; a tela,
  não). `loja.py`: versão de app com mais de 16 caracteres é encurtada para 8 (como já era nas bibliotecas): nsnake
  `d018237c-3`. E o `loja.c` passa a guardar 64 (vale na próxima imagem).
- **L6 Cobrinha "não dá para ver nada" (12/12):** captura mostrou o xterm com **fundo branco** (as cores do nSnake
  somem) e o controle em **joystick** apesar do `modo=direcional` do perfil do jogo: o `padrao.conf` do usuário
  (08/12, `modo=joystick`) era lido DEPOIS do perfil do jogo. Nova ordem no `controle.c`: padrão embutido → padrão do
  usuário → perfil do jogo → ajuste do usuário para o jogo (o `grava_perfil` usa a mesma base). `jogo-nsnake` REV 4 com
  `-bg black -fg white`. O `loja.c` guarda a versão em 64 bytes (vai na imagem).
- **L6 Cobrinha "extremamente lenta" (12/12, build 2221):** medição logo depois deu ~100 forks/s com o tablet "parado"
  (8 min após o boot: `lojactl auto` atualizando apps; o R'n'D tem 956 arquivos = 956 links criados um a um). Minutos
  depois, repouso = 1 fork/3 s, e nSnake + controle: 4 teclas em 0,24 s, 19 forks/4 s, controle 12% CPU. Hipótese: a
  lentidão coincidiu com a atualização automática. Refazer o teste com o tablet quieto. Pendência: `lojactl` criar
  os links sem um processo por arquivo (ex.: `cp -s`/um só `ln` por pasta) e mostrar "atualizando apps" na barra.
- **L6 Cobrinha lenta, causa real (12/12):** com o Alan jogando: X 64%, CPU 100%. Medido com a mesma partida:
  xterm sem controle = 12% de CPU; com controle = 100%. Fonte de bitmap (`-fn 9x15`) não mudou nada (não é o Xft).
  O controle é uma janela com recorte XShape por pixel (círculos → centenas de retângulos); cada desenho do xterm
  (um por trecho de texto) é recortado contra isso. Jogos SDL (um desenho por quadro) não sentem. Correção:
  chave `recorte=N` no perfil (`recorte_em_faixas`: máscara agrupada em faixas de N px, N vezes menos retângulos,
  cantos em degrau); nsnake usa `recorte=8` (REV 5). A lentidão "depois do boot" (lojactl) era outro problema.
- **Estudo do controle virtual (14/12), `docs/17-estudo-controle-virtual.md`:** Stella 6.7 sozinho = **26,4 fps**
  (precisa de 60), stella 82% da CPU; com controle, igual (controle ~1%). Opções de áudio/máquina do tempo/vsync não
  mudam. Wi-Fi: ~12 interrupções/s, repouso 7%, então desligar no jogo ganha 1–2%. Cobrinha: custo é o X desenhando o
  xterm; o recorte do controle agrava. Caminhos: RetroArch + overlay próprio (stella2014), controle por eventos +
  uinput + retângulos/invisível, Cobrinha nativa. Nota BusyBox: `$12` no ash = `$1` + "2"; usar `${12}`.
- **Loja (14/12):** dois apps de htop (`htop` e `monitor`): ficou só o **Monitor (htop)** (o instalado no tablet); `htop` foi para `receitas-fora/` (o lojactl remove de quem tinha; arquivos usados por outro app ficam). Ícone novo do Monitor (barras de CPU + linha de atividade) e JANELA=monitor (instância única), REV 2.
- **Build (14/12):** pacote que sai de todas as receitas (stella, nsnake) deixa os arquivos no target e o `verificar` acusa ("usr/bin/stella precisa de libSDL2, que foi para a loja"). Remover pela lista: `grep '^PKG,' $O/build/packages-file-list.txt` → apagar do target e tirar as linhas da lista.
- **Correção (14/12, Alan):** o htop fica (ele gosta): `htop` voltou de `receitas-fora/`, com o ícone novo (barras de CPU) e JANELA=htop, REV 2; o Monitor (htop) também fica, com o ícone antigo.
- **Decisão (14/12, Alan):** fica só o **htop** (ícone novo); o Monitor (htop) foi para `receitas-fora/` (era o mesmo programa). No tablet, o lojactl remove o atalho do Monitor; o htop continua (arquivos compartilhados ficam).
- **Testes do build 20261214-2006 (Alan, 14/12):** **Atari (RetroArch stella2014 + overlay) ✅ "muito leve, som ótimo"**, mas
  sem multitoque (um botão por vez). Causa: no RetroArch 1.19.1, `udev_input_touch_state()` sai com `break` no caso
  `RETRO_DEVICE_POINTER`/`RARCH_DEVICE_POINTER_SCREEN` e devolve 0 para qualquer dedo; o overlay só via o "mouse
  virtual" (um dedo). Patch `package/retroarch/0002-udev-multitoque-overlay.patch`: devolve o dedo N (slots ativos,
  `udev_translate_touch_pos`). **Cobrinha ✅**, mas o direcional ficou longe: ⚙ com Lado (esquerda/direita), Tamanho
  (56–100 px) e Espaçamento (0–30 px), salvo em `~/.estacao/cobrinha.conf`; o painel cresce com o tamanho (REV 7).
  **Controle (eventos/Mostrar):** ok no DOOM; o Alan vai testar em mais jogos.
- **Atari "não atualiza" (14/12):** o patch 0002 não mudou nada porque o código de toque do driver udev do RetroArch
  1.19.1 é experimental e só compila com `-DUDEV_TOUCH_SUPPORT` (não definido em lugar nenhum): o touch virava mouse
  de um dedo, o binário saiu idêntico, a assinatura da `bib-retroarch` não mudou e o lojactl (que compara só a
  assinatura quando existe) corretamente não ofereceu nada. `retroarch.mk` com `-DUDEV_TOUCH_SUPPORT`; build
  `20261214-2106` publicado (bib-retroarch 48025967…). Lição: conferir se a assinatura mudou antes de publicar.
- **Cobrinha nativa ✅ concluída (Alan, 14/12):** "ficou perfeita" com os ajustes (lado, tamanho, espaçamento).
- **Controle: sensibilidade do joystick (14/12, pedido do Alan):** `sensibilidade=1..5` = zona morta 50/40/30/20/12% do raio (3 = padrão de antes), linha "Sensibilidade" na configuração (−/+). Build `20261214-2121`.
- **Atari sem multitoque, causa real (14/12, teste em conjunto):** o tablet já tinha o RetroArch novo (assinatura
  48025967), mas o log não listava "[udev]: Mouse/Touch #0": o contexto de vídeo **X11+EGL** (`xegl_ctx.c`, o nosso,
  por causa do GLES/lima) **sempre usa a entrada do X** e ignora `input_driver = "udev"` (o contexto GLX respeita).
  A entrada do X vê o touch como mouse de um dedo. Patch `0003-xegl-respeita-udev.patch` (mesma lógica do
  `x_ctx.c`). Conferir no tablet: `retroarch --verbose --log-file /tmp/ra.log ...` deve listar o silead_ts.
- **Atari: multitoque ✅ (Alan, 14/12), mas lento.** Medido (River Raid, 60 fps nos dois casos): com `input_driver
  = "x"` CPU total 68%; com `"udev"` 100% (retroarch igual, 51%; **o X foi a 46%**, ~6.900 trocas de contexto
  voluntárias/s no X e ~7.000 involuntárias/s no retroarch = idas e voltas ao X). A única chamada ao X própria do
  udev é o `XQueryPointer` a cada `udev_input_poll` (só serve a mouse relativo). Patch
  `0004-udev-sem-xquerypointer.patch`: só pergunta ao X se houver mouse relativo. A conferir no tablet.
- **Controle: sensibilidade refeita (14/12).** Alan: "não percebi diferença, mesmo com 1; quero até 10 ou 15, que mesmo
  no final ande devagar". A zona morta não muda velocidade (tecla é liga/desliga). Agora o joystick **pulsa** a tecla
  de direção (ciclo de 150 ms): fração apertada = (20% + 80%·(n−1)/14) × (50% + 50% do quanto o dedo saiu do centro
  no eixo); n = 1..15, 15 = sempre apertada (como antes, padrão). Chave nova `joy_vel=` (a `sensibilidade=` antiga é
  ignorada). O desenho não muda a cada pulso (só as teclas, por XTest); acorda a cada 10 ms só enquanto pulsa.
- **Atari ainda lento com o 0004 (15/12):** o tablet atualizou sozinho às 03:37 (atualização automática, por isso nada
  apareceu na Loja). X caiu de ~6.900 para ~3.000 trocas de contexto/s, mas seguiu a 40% (CPU 100%). Segunda ida e volta:
  `video_driver_has_focus()` → `x11_has_focus()` → `XGetInputFocus`, chamado pelo udev a cada consulta de ponteiro
  do overlay (~50 por quadro). Patch `0005-x11-foco-sem-ida-e-volta.patch`: consulta o X no máximo a cada 100 ms.
- **Atari ✅ jogável (Alan, 15/12, build 20261215-0832, RetroArch 1b2c8289):** com o 0005 "ficou bom, dá para jogar";
  ainda dá uma "engasgadinha" ao apertar mais de um botão junto. Medição pós-0005 não feita (tablet voltou a ficar
  fora do SSH). Próximo: medir CPU com dois dedos e ver se a engasgada é do udev (leitura do multitoque) ou do X.
  Liberado migrar os outros emuladores do RetroArch para os overlays `dois`/`quatro`.
- **Overlays em todos os emuladores do RetroArch (15/12, pedido do Alan):** modelos novos no `gera-overlay.py`:
  `gba` (B A + L R), `pce` (II I, SELECT/RUN), `megadrive` (A B C = RetroPad Y B A, MODE/START). Receitas REV 6
  com `input_driver = "udev"` + overlay: NES e Game Boy → `dois`; PC Engine → `pce`; GBA → `gba`; Mega Drive →
  `megadrive`; SNES → `quatro`. Abrem sem o controle virtual (o `retroarch-sistema` detecta o overlay).
- **Pulso do joystick "aos trancos" (Alan, 15/12, Wolfenstein, sens. 2):** medido antes no Wolf3D (sens. 5): ~5 apertos/s, 31% do tempo, controle 4,9% de CPU com toque contínuo, X 15,6%. Ciclo encurtado de 150 para 60 ms, com aperto mínimo de 20 ms (o ciclo se alonga só nos níveis baixos: 1 → 100 ms, 2 → 78 ms).
- **Overlays nos 6 emuladores ✅ (Alan, 15/12):** "ficaram perfeitos, super leves" (build 20261215-1034).
- **Decisão do Alan (15/12): jogos do RetroArch usam os botões do próprio RetroArch; o nosso controle fica só para o
  que não tiver opção.** "O controle do RetroArch é muito superior ao nosso." Levados para o overlay (sem `jogar`):
  Libbet, µCity, Mr.Boom, Dinothawr, 2048 (`dois`); Wolfenstein 3D, Cave Story (`quatro`); Quake (modelo novo `quake`:
  FOGO = R2, PULO = L2, ◀/▶ = X/A, passo lateral). Continuam com o nosso controle: DOOM/Freedoom (prboom), Heretic
  (chocolate-doom), Tux Racer, Flare, DOSBox, ScummVM e os demais nativos.
- **Toque virava tiro no Wolfenstein (Alan, 15/12):** com `udev`, o toque fora dos botões é emulado como mouse (clique = tiro no ECWolf). `retroarch.cfg` base: `input_touch_vmouse_mouse = "false"` e `input_touch_vmouse_gesture = "false"` (os gestos de canto alternavam modos de mouse, e ≡/✕ ficam nos cantos). Os botões leem os dedos direto (patch 0002) e não dependem disso.
- **Travamento no Wolfenstein (Alan, 15/12 ~14:35, build 20261215-1353):** congelou ao atirar num inimigo. Tela, toque,
  SSH e console USB sem resposta (nem Enter); o **watchdog (15 s) não reiniciou** → o kernel seguia vivo (suspeitas:
  memória esgotada/swap ou GPU/X presa). Sem core. Sem registro: com dados na NAND, kernel e estado iam para `/tmp`.
  `S05cartao`: kernel (`/dev/kmsg`) e estado (carga, memória, 4 processos com mais CPU) agora vão para o próprio
  `boot-NNN.log` no cartão, com sync a cada 30 s. Próximo: reproduzir e ler o `boot-NNN.log` do boot travado.
- **Toque fora dos botões não atira mais ✅ (Alan, 15/12).**
- **Concluídos pelo Alan (15/12):** µCity, Tux Racer, sensibilidade do joystick, NAS (SMB/SFTP). Próximo: lojactl leve ao instalar/atualizar.
- **Loja leve (15/12, item da lista de 12/12):** `lojactl` em lote (`lote`: até 64 caminhos por comando; teste de
  link com builtins `[ -L ]`/`-ef`; na atualização sai só o que deixou de existir no pacote). Teste isolado (BusyBox,
  app de 151 arquivos, contando `clone`/`fork`): instalar 339 → 55 processos; atualizar 791 → 57; `ativar` no boot
  149 → 3 (no tablet: 43 apps, 2.062 arquivos → ~2.000 processos a menos a cada boot); remover 459 → 19. Corrigido:
  remover o último app apagava a própria raiz (`find -mindepth 1`). Aviso na barra: `/tmp/loja-atualizando`
  ("i/n Nome") enquanto `auto`/`atualizar-todos` rodam; o lançador mostra a pílula azul "Atualizando i/n: Nome".
- **Flare (15/12, investigação):** o controle virtual não abre de propósito: o Flare 1.14 usa os controles de toque
  próprios (`touch_controls=1`, `touch_scale=1.2`; aparecem só durante a partida). Menus pequenos: o Flare desenha em
  1:1 (800x480, mínimo 640x480 do fantasycore) e não tem escala de interface. Saídas: mod com `virtual_height` < 480
  (pode cortar menus) ou patch aumentando a área de toque. Aguardando o Alan testar os círculos de toque na partida.
- **Backup no NAS repaginado (15/12, pacote novo `backup-nas`, receita `backup` REV 2):** app nativo com 3 telas
  (o que copiar: 9 itens; destino: NAS do Arquivos/SMB/SFTP/WebDAV com "Testar e salvar"; restaurar com lista e
  confirmação) + `backup-nas-motor`. Decisões do Alan: **senhas (nas.conf, vpn.conf, ponte.conf) ficam de fora**;
  **guardar só os últimos 5** no destino (`MANTER=5`; no WebDAV via DELETE, se o NAS aceitar). Lê o `backup.conf`
  antigo (vira WebDAV) e restaura backups antigos. Pendência: o app Armazenamento só entende o destino por URL.
- **Backup no NAS ✅ (Alan, 15/12):** teste feito com sucesso (build 20261215-1512).
- **Armazenamento ↔ Backup 2.0 (15/12):** a aba NAS lista os backups pelo `backup-nas-motor listar` (qualquer destino); sem o app novo, segue o curl antigo (WebDAV).
- **Rumo à 1.0 — área de boot e bateria (15/12):**
  - `vigia-boot.log` (44 leituras de 07 a 15/12): U-Boot pior 3–5/40 bits, kernel 3–8/40, **nenhuma falha** (só a
    1ª leitura, de 07/12, logo após regravar, teve 27/40). Área de boot saudável (alerta ≥ 20).
  - `bateria.csv` (1.770 linhas, 07–15/12; uma descarga completa em 12/12): ~**1.600 mAh úteis** a ~360 mA (4,4 h).
    O % do AXP209 não é linear: cai 1%/5 min no começo e despenca no fim (36% → 4% em 45 min). Tabela de correção
    `est_bateria_real()` no `estacao.h` (barra do lançador e Sobre) e `real()` no `guarda-bateria` (mesmos pontos):
    AXP 50% = 31% reais, 20% = 10%, 5% = 2%. **Aviso de bateria baixa agora em 10% reais** (~25 min antes do fim;
    antes saía em 5% do AXP = ~2% reais, ~13 min); desligamento de proteção igual (AXP ≤ 3% ou < 3,45 V).
    Limitação: uma descarga só, numa carga de ~360 mA; refazer a tabela com mais descargas (jogo, tela apagada).
  - Anomalia no CSV: uma sessão com duração negativa (relógio voltou no boot antes do NTP); não afeta a guarda.
- **RPG na loja (15/12):** GBHack (roguelike tipo NetHack, MIT, 256 KB) e Labirinth (aventura/RPG do GB Studio,
  CC BY-SA 4.0, 512 KB, em inglês), ROMs livres de Game Boy Color pelo gambatte com os botões do RetroArch (`dois`).
  Pacotes `gb-gbhack`/`gb-labirinth` (espelho gbdev/database, commit d345ef2, sha256 conferido). Descartados:
  Infinity (licença não comercial), Aevilia (abandonado), EasyRPG (núcleo novo + jogo livre de RPG Maker).
- **GBHack ✅ funciona (Alan, 15/12)**, mas ele não sabe como jogar: fica na loja; seguir procurando RPG livre feito para Linux/toque, ou construir um próprio.
- **Botões com nome nos jogos do RetroArch (15/12): descartado pelo Alan** antes de publicar ("fica melhor com o X, com a O… fica como está"). Overlays e REVs revertidos; nada chegou ao tablet.
- **Labirinth ✅ (Alan, 15/12): "funcionou lindamente bem".** Alan escolheu fazer o RPG próprio **Brisa Masmorra** (esboço em docs/08).
- **GitHub (15/12):** `17 loja` falhava com HTTP 422 "already exists" (o `delete-asset` ainda não tinha valido): upload
  com `--clobber`; reenviados 103 pacotes e 76 ícones. Repositórios novos (privados): `brisa-backup` e `brisa-cobrinha`
  (repos.conf e repos-en.conf), conferidos sem senha nem endereço.
- **Em paralelo (15/12):** Brisa Masmorra (RPG próprio, v1) e menus maiores no Flare, cada um com um ajudante.
- **Flare: menus no toque (15/12, REV 2, aguardando teste):** `virtual_height` < 480 descartado (o fantasycore exige
  640x480 e os menus de 416 px cortavam + faixa preta). Solução: patch `patches/flare-engine/0001-toque-area-minima-44px.patch`
  (com `touch_controls=1`, a área de toque de botões, caixas, abas e pino do deslizante vira ≥ 44x44 px, centrada no
  desenho; na soltura +24 px para o widget apertado, cobrindo a deriva do touch; "+" de poderes fica de fora) e mod
  `brisa_toque` (só posições, para as áreas de 44 px não se sobreporem: tela inicial com passo 44, OK/Padrões/Cancelar
  numa linha, "Morte permanente" ao lado do nome etc.). `jogo-flare` roda `--mods=fantasycore,empyrean_campaign,brisa_toque`.
  Validado no notebook (SDL dummy + toques injetados: o original ignora toques 7–10 px fora, o patch acerta).
  Limites: ícones da barra de ações e grades do inventário seguem com 32 px. **Build: `flare-engine-dirclean` antes.**
- **Testes do Alan (15/12, noite):** Libbet ✅; pendrive ✅ (considerado funcionando); Wolfenstein jogado por bastante
  tempo **sem travar** (o travamento de 15/12 à tarde não se repetiu); Wi-Fi: **os ajustes de potência do sinal e de
  economia de energia não fazem diferença** → investigar. Pedidos: uinput, estudo do Bluetooth, **inglês como 2º idioma**
  (planejar idioma escolhido nas Configurações e lido por todos os apps e pelo sistema).
- **Brisa Masmorra v1 (15/12):** pacote `masmorra` (C + cairo, arte Kenney Tiny Dungeon CC0 dentro do pacote,
  tiles.png sha256 d24e60a4…), receita REV 1; robô de teste com ASan/UBSan (12 partidas) OK; ARM sem avisos (78 KB).
  Teste: `scripts/testa-masmorra.sh`.
- **Bluetooth (15/12): estudo pronto (docs/18) e cancelado por enquanto pelo Alan.**
- **Wi-Fi: potência e economia não faziam nada (15/12):** o `rtl8xxxu` não declara `SUPPORTS_PS` (power_save on →
  -EOPNOTSUPP, o script escondia o erro) e o `rtl8xxxu_config` ignora `CONF_CHANGE_POWER` (o `iw set txpower` só muda o
  número exibido; o chip usa sempre a calibração do eFuse). O MT7601 também ignorava: os "10 dBm fixos" de 24–27/11 nunca
  valeram. Correção: **potência saiu da interface** (DETALHES: "Potência: fixa"); **Economia** (desligada por padrão) agora
  **desliga o rádio** 2 min após a tela apagar se passou < 30 KB (rx+tx); religa ao acender (`wifi tela apagada|acesa`
  chamado pelo `energia`; `vigia-wifi` publica `estado=dormindo` e não reinicia o módulo). Com a economia ligada e a tela
  apagada o SSH/scripts/18 não alcançam o tablet. Entra no próximo build.
- **Idiomas (15/12): plano + prova de conceito** (`docs/19-idiomas.md`). Inventário: ~1.110 textos em C, ~270 em shell,
  154 de receitas, 70 itens de painel. Achado: a imagem não tem **nenhum locale** (whitelist `C en_US`, nada gerado) e
  nenhum `LANG`, então os terceiros já rodam em inglês/"C". Mecanismo escolhido: catálogo `texto<TAB>tradução` com o
  português como chave (`package/comum/idioma.h` + `idioma.sh`, `scripts/idioma.py`). O Sobre foi convertido (1.1, modo
  PNG novo); compila no ARM sem aviso novo (+4 KB); prévias em `docs/imagens/idioma-sobre-{pt,en}.png`. Shell medido: o
  `read` do ash lê um byte por chamada (20 ms por busca relendo o arquivo) e `${v#*padrão}` numa variável grande é
  quadrático (750 ms). Adotado: carga única repartida por tamanho do texto, ~0,25 ms por busca (notebook) e zero
  processos. Ainda não testado no tablet: entra no próximo build, sem efeito enquanto `idioma` não for gravado.

- **Idiomas, fase 1 (15/12, docs/19 "Fase 1 — feito"; decisões D1–D6 do Alan):** Configurações 2.1 **inteira**
  traduzível (175 textos) com a linha **"Idioma / Language"** (Português / English) em Tela → Aparência; script novo
  `aplicar-idioma` (SIGHUP no lançador e no menu + `redesenha`); lançador 3.1 (painel rápido, datas, alarme, aviso de
  atualizações, `Name[xx]`) e menu 2.1 (categorias, cabeçalho, `Name[xx]`); Sobre 1.2 com **vírgula decimal** no
  português (`idioma_dec` no `idioma.h`, sem `setlocale`); **locale C.UTF-8** (`BR2_GENERATE_LOCALE`, ~457 KB medidos)
  e `LANG=C.UTF-8` no `.xinitrc` (o BusyBox não tem suporte a locale; `LC_NUMERIC`/`LC_TIME` do C.UTF-8 = C).
  `idioma_confere` passou a comparar inode + mtime em ns (duas gravações no mesmo segundo). ARM sem aviso novo nos 4
  apps; `idioma.py verificar` 0/0; prévias PT/EN no notebook. **D3 não foi aplicada:** o `/mnt/sd` já é o volume
  `ubi0:dados` da NAND (o microSD fica em `/mnt/cartao`) e o `/root` é bind de `/mnt/sd/root` — tema, fonte e idioma
  já estão na NAND; o aviso do docs/19 estava errado e foi corrigido. Falta: o `verificar` no `scripts/03`, `Name[en]`
  nos `.desktop`. Nada publicado; entra no próximo build.
- **Imagem 32 → 36 MB no build 20261215-1840 (15/12):** 269 arquivos do Flare (13,8 MB, `usr/share/flare/mods/default`,
  unifont 12 MB) vazaram para a imagem. Causa: `flare-engine-dirclean` sem apagar antes os arquivos dele do target; ao
  reinstalar, o Buildroot só registra no `.files-list.txt` o que é **novo** no target, então a pasta `default` ficou sem dono
  e o `loja.py` não a tirou da imagem (pacote da loja). Correção: apagar `usr/share/flare*` do target + dirclean de
  flare-engine e flare-game (lista agora com 126 arquivos, unifont incluso). Sai no próximo build. **Regra: dirclean de
  pacote do Buildroot (não local) = apagar antes os arquivos dele do target, como o 03 faz para os locais.**
- **Flare ✅ concluído (Alan, 15/12): "ficou ótimo agora"** (área de toque ≥ 44 px + mod brisa_toque, REV 2).
- **Brisa Masmorra ✅ (Alan, 15/12): "ficou muito bom, funcionou".** v2 (rolar o mapa, largar itens, baús, mais itens/monstros, som) só se o Alan pedir.
- **Caderno (Alan, 15/12):** ferramentas de terminal (H2–H7), Arquivos 2.0 (A1) e versão "Brisa 0.8 beta" (B1) ✅ concluídos.
- **Controle virtual: saída por uinput (15/12, docs/17 §5):** opção nova **Saída: Teclado (X) / Teclado (uinput) /
  Gamepad** (`saida=x|teclado|gamepad`, por jogo; padrão XTest). Teclado uinput = mesmas teclas (evdev = keycode − 8),
  registrado com as teclas 1..255 para o udev marcar `ID_INPUT_KEYBOARD` e o X (CONFIG_UDEV + 40-libinput.conf, sem
  mudar a config) adotá-lo. Gamepad = "Microsoft X-Box 360 pad" 045e:028e (botões/eixos do xpad), direcional = hat,
  joystick = ABS_X/Y com a deflexão real (sem PWM). Sem `/dev/uinput` cai no XTest. Testado no notebook com o
  `/dev/uinput` real (sem sudo): `ID_INPUT_JOYSTICK=1`, SDL2 abre como GameController "X360 Controller" com mapeamento
  do banco, botões/hat/eixos/soltar certos; teclado com `ID_INPUT_KEYBOARD=1` (não enviei teclas para não digitar no
  notebook). ARM sem aviso novo (os 5 avisos são antigos). Falta no tablet: `DISPLAY=:0 xinput list | grep Brisa` com
  `saida=teclado`, e um jogo com controle (OpenTyrian, LTris) com `saida=gamepad`. Nada compilado no Buildroot.
- **Idiomas fase 1 ✅ (Alan, 15/12, build 20261215-1913): "perfeito, o idioma funcionou"**, Sobre traduzido; I1–I3 aprovados.
- **Brisa Masmorra v2 (15/12, aguardando build):** evolução com escolha de melhoria por nível, ficha, ouro, mercador
  (andares 2/4/6, Comprar/Vender), 8 andares, baús e mímicos, pergaminhos, anéis, armaduras, monstros com manhas, arrastar
  o mapa (> 20 px), Largar, diário rolável; salvo v2 (o da v1 vira jogo novo com aviso). Robô ASan/UBSan/LSan OK; ARM sem
  avisos (114 KB). README próprio PT/EN com 10 capturas (o `17` agora mantém o README exportado pelo pacote).
  **Repositório `brisa-masmorra` público** (Alan, 15/12): https://github.com/Brisa-OS/brisa-masmorra
- **Brisa Wi-Fi ✅ concluído (Alan, 15/12):** W1–W5 aprovados (painel rápido, potência fixa, economia que desliga o rádio, estado após reiniciar).
- **Slot do microSD ✅ consertado pelo Alan (15/12):** no boot o kernel lê o cartão (mmcblk0: p1 p2 p3), monta `/mnt/cartao` (ext4) e ativa o swap de 512 MiB no p2. Aviso: 'mounting unchecked fs, running e2fsck is recommended' no p3. A chave de FEL no setor 16 do SD volta a ser opção para os testes do kexec.

### 15/12 — Idiomas, fase 2 (ajudante; só no notebook)

- Apps convertidos para `_()` com catálogo `en`: alternador, toque-longo, calculadora, loja 3.1, painel, carga,
  arquivos, armazenamento, calendário, relógio, backup-nas, vpn-fortinet, cobrinha, ponte, imagens e tocador.
- Scripts convertidos: lojactl, atualiza-sistema, abrir, nas, pendrive, vigia-wifi, painel-roda/pergunta e
  backup-nas-motor.
- `Name[en]` nos `.desktop`; `NOME_en`/`DESCRICAO_en` nas receitas; `loja-en.lista`.
- `LANG` no Weston; `scripts/03` só avisa quando o `idioma.py verificar` falha.
- Detalhes, pendências e testes em `docs/19-idiomas.md` ("Fase 2 — feito").
- **Atenção:** no próximo build, todos os apps da loja aparecem uma vez como atualização (o `.desktop` mudou).

### 15/12 — VPU (cedrus) e vídeo pela GPU: causa provável dos riscos verdes (ajudante; detalhes em `docs/23-vpu-e-video.md`)

- **Releitura do sintoma de 28/11:** as linhas zeradas (Y 12–15/28–31, UV 4–7/12–15/…) são **as 4 últimas linhas de
  cada macrobloco** (luma 16, croma 8), justamente as que o H.264 só grava depois do deblocking da linha de baixo
  (escrita atrasada).
- **Descartadas, com evidência:**
  - layout: o cedrus 6.12 só tem NV12_32L32 no sun5i, e o GStreamer 1.22 usa a mesma geometria;
  - cache: o vb2-dma-contig entrega memória coerente sem cache, e o `DMA_BUF_IOCTL_SYNC` não tinha efeito;
  - clocks: lidos no tablet pelo debugfs, montado e desmontado: VE 320, DDR 384, MBUS 200, AHB 300 MHz;
  - SRAM C1: mapeada para o VE.
- **Causa provável:** `cedrus_hw.c` fixa `VE_MODE_DDR_MODE_BW_128` (ddr_mode=3) + `REC_WR_MODE_2MB`, com um FIXME
  ("only valid on 32-bits DDR's, we should test it on the A13"). A CedarX oficial (`VeSetDramType`) usa **ddr_mode=2 e
  rec_wr_mode=0 para DDR3 de 16 bits**, que é a RAM do tablet. Patch preparado (não integrado; aplica limpo):
  `patches/linux-proposto/0002-media-cedrus-a13-dram-16-bits.patch`. O cedrus é embutido: precisa de kernel novo.
- **videos 3.0 (código, não publicado):**
  - a GPU desladrilha no shader: textura "um ladrilho por linha", passo 1 no FBO em resolução nativa e passo 2
    escalado com filtro linear. As contas foram simuladas em fp16, com 0 erros de 240p a 1024x576;
  - zero cópia pela importação do dmabuf (R8/GR88 linear, que o lima aceita);
  - reserva: upload do buffer ladrilhado cru;
  - sonda que anuncia GstVideoMeta, senão o `v4l2slh264dec` copia cada quadro;
  - saiu o `DMA_BUF_IOCTL_SYNC`; `VIDEOS_STATS=1` mostra as estatísticas.
  Compila limpo com o `arm-linux-gcc`.
- **mpv/FFmpeg 4.4.4:** sem v4l2-request (só v4l2_m2m, que é stateful), então não usam o VPU. O caminho é o
  GStreamer v4l2codecs.
- **Não testado no tablet:** o app Vídeos (videos-hw/GStreamer) não está instalado, e não instalei. Testes T0–T4 em
  `docs/23` com o `scripts/teste-vpu.sh` (só GStreamer do sistema, quadros em `/tmp`) e o
  `scripts/analisa-nv12-32l32.py`.

### 15/12 — Brisa Tela Remota: projeto e protótipo (ajudante; só no notebook; detalhes em `docs/24-tela-remota.md`)
- **Decisão do Alan:** o homelab roda o navegador e grava a tela; um app leve mostra a transmissão ao vivo com som.
  Escolhidos Xvfb + Chromium + PulseAudio nulo → GStreamer → H.264 Constrained Baseline 3.0 (x264 zerolatency, sem
  B-frames, GOP 2 s) + Opus, por **HTTP pela 8088** (formato BTL1 próprio, cabeçalho de 16 bytes), e entrada por POST
  + xdotool. Prontas comparadas (Sunshine/Moonlight, Neko, VNC, xpra, RDP): nenhuma passa pela 8088 com toque e VPU
  stateless; o Moonlight fica como plano B (exige UDP).
- **Medido em loopback** (servidor em modo teste com openh264, `nice 15`, 3 x 20 s, `logs/tela-remota-20261215-2017.log`):
  captura → decodificado 18–21 ms; comando "x" → imagem **54 ms** (mediana, 15 qps); banda 69 kbit/s com a tela
  parada e ~1 Mbit/s rolando; servidor 18% de um núcleo. Achados: o Nagle somava 40 ms em cada POST (`TCP_NODELAY`
  resolve); o quadrado de medição branco saía com Y=210 no compositor (trocado por preto + referência na mesma coluna);
  o descarte no servidor (fila > 300 ms → espera quadro-chave) segurou um cliente a 40 kB/s.
- **App `tela`** (`buildroot-ext/package/tela/`, fora do build): compila com o `arm-linux-gcc` (47 KB). Interface
  `decod.h` para o VPU combinada com o `videos` 3.0 (`QF_NV12_32L32` e `QF_DMABUF_32L32`). **Não testado no tablet**
  (precisa da `bib-ffmpeg` pela loja). No tablet só leitura por SSH: sem libavcodec/GStreamer na imagem, ALSA `sun4i-codec`.

- **15/12 ~20:52 — T0 do VPU (kernel #3):** riscos confirmados (luma linhas 12–15 e croma 4–7 zeradas em 880/880 macroblocos, 20 quadros; 10 s de vídeo em 5,4 s). **Chave de FEL gravada no SD** pelo tablet (setores 16–31, sha256 19db8994…, autorizado pelo Alan) para o T1 (kernel kexec+cedrus+XZ pela RAM, RAIZ=nand).
- **15/12 ~20:52 — T1 do VPU (kernel #5 kexec+cedrus 16 bits+XZ, pela RAM, raiz na NAND):** boot OK, mas **riscos IDÊNTICOS** ao T0 (luma 12–15, croma 4–7 em 880/880 MBs): **hipótese da DRAM de 16 bits descartada** (ou o ajuste não basta). Decodificação 5,4 s/10 s, CPU 295 jiffies. Chave de FEL apagada (setores 16–31 zerados) e tablet reiniciado no kernel #3 da NAND.
- **VPU, rodada 2 (15/12, noite):** T0 (kernel #3) e T1 (kernel #5, com o patch 0002 do ddr_mode, pela RAM) deram
  resultados idênticos: luma 12–15 e croma 4–7 zeradas em 880/880 MBs já no quadro I; VPU 5,4 s para 10 s de vídeo.
  - **O ddr_mode está descartado.**
  - **Não é erro de leitura/stride:** o quadro 0 desladrilhado (`logs/teste-vpu-20261215-2051-quadro0.png`) tem a
    imagem contínua e alinhada; só faltam as linhas.
  - **Causa nova, na libvdpau-sunxi:** "Engine version 0x1625 needs two extra buffers". O VE do A13 (0x1625) exige o
    buffer de deblocking e o de intra-predição **na DRAM** (`VE_BUF_CTRL=0xa`) em qualquer largura. O mainline só faz
    isso acima de 2048 e usa a SRAM interna abaixo disso, então a escrita atrasada das 4 linhas de baixo de cada MB
    nunca acontece.
  - **Patch:** `patches/linux-proposto/0003-media-cedrus-a13-h264-buffers-na-dram.patch` (sobre o 0002).
  - **Kernel #6** (0002+0003+kexec) compilado isolado em `~/build/ainol-a13/kernel-kexec` e copiado para
    `~/build/ainol-a13/kexec-teste/zImage` (o #5 ficou em `zImage-5`). **Não testado:** falta o T1b pela RAM. Detalhes
    em `docs/23` §7.
- **15/12 ~21:00 — ✅ VPU CONSERTADO (T1b, kernel #6 pela RAM, raiz na NAND):** com o patch 0003 (VE 0x1625 do A13 precisa dos
  buffers de deblocking e intra-predição na DRAM em qualquer largura, como na libvdpau-sunxi; o mainline só faz isso > 2048 px)
  os 20 quadros saem **sem nenhuma linha zerada** (antes 880/880 MBs) e a imagem está limpa (`logs/teste-vpu-20261215-2100-quadro0.png`).
  10 s de vídeo 360p decodificados em 5,2 s. O 0002 (ddr_mode) sozinho não mudava nada; vai junto por seguir a CedarX.
  **Idiomas fase 2 aprovados pelo Alan** (I4). Integrados no build: `patches/linux/0002`+`0003`, `linux.fragment` K0 (KEXEC,
  CMDLINE watchdog/panic, XZ) → build `k0-vpu` + videos 3.0 (desladrilha na GPU, receita videos-hw REV 4). Kernel novo
  exige gravação pelo cabo (`scripts/15`), autorizada pelo Alan ("se precisar pode gravar o novo kernel na NAND").
- **15/12 21:17 — Masmorra v2 aprovada pelo Alan** ("ficou ótimo", M2).
- **15/12 ~21:35 — Tyrian deslocado e X-Moto caindo (teste do controle com Saída → Gamepad):**
  - **O gamepad não estava ativo nesse teste:** neste boot o kernel não registrou nenhum dispositivo uinput (o `dmesg` não
    tem "input: Microsoft X-Box 360 pad"), nenhum `.conf` em `/mnt/sd/controles` tem `saida=` e o OpenTyrian disse
    "no joysticks detected" (`/tmp/lancador.log`). Os dois jogos rodaram com o controle no XTest (teclas). Para testar o
    gamepad: Controle virtual → jogo → Saída → Gamepad (grava `saida=gamepad` em `/mnt/sd/controles/<jogo>.conf`).
  - **Tyrian à esquerda:** o `opentyrian.cfg` tinha `fullscreen 'no'` (padrão do jogo): o OpenTyrian (SDL 1.2) abre uma
    janela de 640x400 (Scale2x) que o Matchbox estica para 800x480, e o SDL desenha no canto superior esquerdo. Em tela
    cheia o SDL 1.2 usa o único modo do X (800x480, modesetting) e **centraliza** (80 px nas laterais, 40 em cima e
    embaixo); a tela cheia "agarra" teclado e ponteiro no X, mas o controle lê o toque pelo `/dev/input` e as teclas
    do Home vêm do `teclas` (evdev): nada muda para eles (o PrBoom já roda assim). O OpenTyrian não tem opção de linha de
    comando para isso. **Correção:** script `jogo-tyrian` (receita `tyrian`, REV 2, `EXEC="jogo-tyrian"`), como o do
    Rocks'n'Diamonds: liga `'fullscreen' 'yes'` no cfg (ou cria o mínimo) e chama `jogar tyrian opentyrian`. Testado o
    sed no notebook. Alt+Enter no jogo continua alternando.
  - **X-Moto, SIGSEGV (core 21:27):** core truncado em 30 MiB (sem a pilha), mas os registradores bastaram. O binário do
    tablet é o do target (md5 igual) e o `.text` do `buildroot-build/src/xmoto` é idêntico (ambos sem símbolos; o
    `~basic_stringbuf` era só o símbolo dinâmico mais próximo). A função (0xb26d8) usa `gettext("OK")` e varre
    `m_pButtons`: é o `UIMsgBox::paint()`. Ele cai em `getFont()->getGlyph(s)` com a fonte da caixa (+116) **NULL** e o
    `m_textEdit` com **1 caractere: " "** (0x20), em uma caixa de 1 botão sem campo de texto (`m_bTextInput` = 0).
    Causa: o `UIMsgBox::textInput()` guarda todo `SDL_TEXTINPUT` mesmo sem campo de texto; o ✕ do controle é **espaço**
    no perfil do xmoto, então apertar ✕ com qualquer caixa de mensagem aberta derruba o jogo (vale também para o teclado).
    Não tem relação com o gamepad. Os cores de 08/12 podem ser o mesmo erro (não guardados).
    **Correção:** `buildroot-ext/package/xmoto/0001-caixa-de-mensagem-sem-texto.patch` (textInput ignora quando não há
    campo; paint só mede texto de caixa com campo e fonte). `GUI.cpp` com o patch compila isolado com o `arm-linux-g++`.
    Receita `xmoto` REV 4. **Falta:** `xmoto-dirclean` + build + loja, e o Alan testar ✕ numa caixa de mensagem.
- **15/12 22:13–22:21 — K0 gravado pelo cabo (scripts/15, APAGA_CHAVE_SD=1):** sistema 20261215-2154 em sistema-a, kernel #1 (XZ 4.387.728 B, KEXEC, cedrus 0002+0003) e DTB com conferência OK; boot pela NAND OK, chave de FEL apagada. Apps Vídeos 3.0-4, X-Moto 0.6.3-4, Tyrian -2 instalados. ⚠️ Imagem publicada com 45 MB (X-Moto vazou por `xmoto-dirclean` manual) → diretriz nova: `scripts/dirclean.sh` + guarda de +2 MB no 03; limpar no próximo build.
- **VPU, rodada 3 (15/12, noite):** com o kernel #1 (patches 0002 e 0003) **os riscos sumiram**; o videos 3.0 (REV 6)
  toca com som.
  - **Sintel 480p:** a zero cópia foi recusada ("imported bo size is smaller than expected: 224256 < 229376") e o
    plano B fez 11 q/s, com 72 ms por quadro.
  - **Decodificação pura** (gst → fakesink): 240 quadros de 480p em 3,3 s (~72 q/s). O gargalo é a entrega à GPU.
  - **Causa da recusa:** o lima arredonda a altura importada para múltiplo de 16 linhas, e o UV (216 linhas de 1024)
    passava do fim do BO. Correção no `videos.c`: a imagem do UV começa `kuv` linhas antes (dentro do Y) e termina no
    fim do plano; o shader soma `kuv`. Conferido para 180p/240p/360p/480p/720p.
  - **Causa dos 72 ms:** a memória do VPU é sem cache, e o lima reladrilha lendo em pedaços pequenos (~9 MB/s).
    Agora: memcpy em bloco para um buffer com cache, depois a textura, com anel de 3 texturas; o `VIDEOS_STATS`
    separa cópia e textura.
  - Compila limpo, **não testado**. Testes T5–T7 em `docs/23` §8.
- **16/12 00:15 — Vídeos 3.0-7 (zero cópia corrigida + plano B em bloco) instalado pela loja:** Sintel 480p toca com imagem certa; processo videos 6% de CPU (antes 33% com a cópia a 11 qps), tablet 75–81% ocioso. O VIDEOS_STATS não imprimiu nada no caminho novo (a conferir); fluidez a confirmar pelo Alan. Antes (REV 5→6): áudio AAC por avdec_aac direto (decodebin dentro do pad-added dava not-negotiated → 'stream in the wrong format').
- **Vídeos, rodada 4 (16/12):** o 3.0-7 congelava no 1º quadro com a zero cópia. O plano B (`VIDEOS_ZC=0`) tocava a
  12 q/s (cópia 6,7 ms + textura 5 ms).
  - **Causa:** o cache de EGLImage fazia `gst_memory_ref`, e a memória do v4l2codecs só volta ao pool com refcount 0.
    O pool esgotava.
  - **Correção:** cache sem ref (ponteiro + fd + inode); a sonda pede min 4 buffers; o plano B solta o buffer logo
    após a cópia; um pipe acorda o laço principal. Compila limpo, não testado. Detalhes em `docs/23` §9.
- **16/12 07:20–07:45 — "Sistema pesado" / Arquivos abre pastas ao arrastar (build 20261215-2253, kernel K0):**
  - **Repouso normal:** 96% ocioso em 10 s (o resto é o próprio SSH), forks só do teste, CPU a 1008 MHz no arrasto
    (schedutil sobe na hora). Relógios iguais aos do U-Boot `dbg-384-mbus200-axi3` (devmem: PLL5 0xB1049091 = DRAM
    384 MHz, MBUS 0x81000002 = 200 MHz, AXI/AHB/APB0 0x00020192). Kernel HZ=100, PREEMPT_NONE, NO_HZ_IDLE. i2c0
    (AXP) ~14 irq/s em repouso; gsl1680 em borda (3677 irq em 8 h). DTS sem mudança desde 28/11; os patches 0002/0003
    só mexem no cedrus. **Nada no kernel K0 explica lentidão.**
  - **Lógica do arrasto sem mudança:** o laço de eventos do `arquivos.c` é o mesmo de antes da fase 2 dos idiomas
    (diff com a cópia `orig/`); o `idioma_confere()` custa só um `stat()` por quadro. `toque-longo` e `standby-tela`
    leem o event2 sem grab; nada mais injeta cliques.
  - **Arrasto simulado (xdotool, 25 passos de 10 px):** a lista rola certo e **não** entra em pasta (lógica ok com
    eventos limpos), mas cada quadro custa **~60 ms de CPU do X** + ~12 ms do arquivos (X 165 ticks e arquivos 30 em
    25 quadros; controle sem botão: X 14 ticks). Causa: o app desenha direto na janela (XRender sobre glamor/lima);
    cada canto arredondado/círculo vira trapézio, que o glamor faz por software (lê e reenvia a textura). Vale para
    todos os apps com `cairo_push_group` na janela xlib (todos os nossos). Com o X a ~15 q/s o arrasto engasga e o
    retorno visual atrasa em relação ao dedo.
  - **Hipótese para "o arrastar vira toque":** o touch solta e aperta de novo no meio do arrasto (silead com
    INPUT_MT_DROP_UNUSED: um quadro sem dedo encerra o contato); o 2º aperto, solto a < 12 px, é um toque e abre o
    que estiver embaixo. **Não medido** (sem dedo no tablet): captura `evtest` de 1 h deixada em `/tmp/toque.ev` desde
    07:42; analisar com `python3 -I /home/usuario/.claude/jobs/b7e42680/tmp/toque/analisa-evtest.py <arquivo>` (conta "piscadas" solta→aperta < 300 ms).
  - **Correção (arquivos 2.2, só código, não publicado):** `arquivos.c` desenha numa imagem na memória (pixman) e
    copia o quadro pronto para a janela (MIT-SHM, que o X e a cairo têm); sem `push_group`. No arrasto: só redesenha
    se a rolagem mudou (pasta curta = nenhum quadro), copia só a área da lista e não relê tema/idioma. Toque: soltar
    a > 12 px de onde apertou é arrasto (mesmo sem MotionNotify); apertar < 300 ms depois de um arrasto, na lista,
    continua o arrasto (não abre). Compila com o `arm-linux-gcc` (só os avisos antigos de truncamento).
    **Falta:** build + Alan testar (arrastar rápido em /root e numa pasta longa, toque normal, toque longo, menu ⋮,
    renomear) e medir de novo o X por quadro. Se o ganho se confirmar, levar o mesmo esquema (imagem + cópia) para o
    `estacao.h` e os outros apps (lançador, menu, loja, configurações).
- **Vídeos, rodada 5 (16/12):**
  - Com o `GST_DEBUG=basesink:5`, o fakesink recebe 24 q/s no horário (jitter −32 ms, sem QoS). O app exibe 12 q/s
    porque a thread principal leva ~83 ms por ciclo e o handoff descarta 1 de cada 2. O gargalo é o `desenha_video`
    (swap com intervalo 1 no X/DRI + GPU).
  - **Mudanças:** swap interval 0 (`VIDEOS_VSYNC=1` volta ao 1); stats com recebidos/descartados, desenho e swap;
    `VIDEOS_STATS=2` com `glFinish`; shader mais curto (equivalência conferida em fp16). Compila limpo, não testado.
    Detalhes em `docs/23` §10.
- **Vídeos, rodada 6 (16/12):** o `VIDEOS_STATS=2` mostrou o passo 1 (desladrilhar no shader) com 79 ms de GPU em
  480p e 14 ms em 180p; o swap custa 1 ms. O Mali-400 com o lima não dá conta.
  - **Novo padrão:** desladrilhar na CPU, só no quadro exibido. Cada fileira de ladrilhos é lida com memcpy em bloco
    da memória sem cache para um rascunho com cache e reembaralhada a partir dele. Depois, textura linear em anel de 3
    + o shader simples. O buffer volta na hora. `VIDEOS_GPU=1` mantém o shader para teste.
  - Compila limpo; o desladrilhar foi conferido contra a referência. **Não testado no tablet.** Detalhes em `docs/23`
    §11.
- **16/12 ~09:30 — Vídeos 3.0-10 (rodada 6: desladrilha na CPU com memcpy em bloco; GPU só YUV→RGB+escala), medido no tablet:** 180p 24 q/s (CPU ~33%), 360p 24 q/s, 480p 23,8 q/s (0 descartados, CPU ~99% no instante), 720p 23,5 q/s (CPU ~99%). Antes: GPU desladrilhando 79 ms/quadro em 480p. Falta: teste visual do Alan; 480p/720p no limite da CPU (próximo: cache no buffer do cedrus, V4L2_MEMORY_FLAG_NON_COHERENT).
- **Vídeos, rodada 7 (16/12):** "trava ao tocar em Tela cheia" **não reproduzido** com `xdotool`: 4 idas e voltas, 24
  q/s contínuos e capturas com o vídeo andando. O core (SIGABRT) mostrou o trabalho normal (memcpy do
  desladrilhar).
  - **Bug real corrigido:** tocar no vídeo não escondia a barra (faltava ButtonPress no `vwin`, o grab implícito ia
    para a janela-mãe).
  - Novo aviso "SEM QUADRO NOVO há X s" no `VIDEOS_STATS`, para reproduzir com toque real. Detalhes em `docs/23` §12.
- **16/12 — Vídeos 3.0-11 aprovado pelo Alan** (V1–V3 ✅): VPU (cedrus 0002+0003) + desladrilhar na CPU + GPU YUV→RGB; 180p–720p a 24 q/s com som. Frente da VPU concluída.
- **16/12 — Câmera: estudo + app "Brisa Câmera" (`docs/25-camera.md`, nada gravado, tablet só lido por SSH):**
  - **Hardware:** não existe câmera no Linux hoje (o único `/dev/video0` é o cedrus). O `i2c-2` está `disabled` no DT.
    O `i2cdetect -r -y 1` viu só 0x40 (GSL), 0x4c (acelerômetro) e 0x51 (RTC). O LDO4 está desligado e sem uso.
  - Placa "single camera" e lente só na frente: muito provavelmente **uma câmera só, dianteira VGA**. O "defeito" da
    traseira deve ser ausência.
  - Os 8 fex de clones apontam quase todos para **GC0308 em TWI2 0x21** (0x42 no fex), PE0–PE11, power AXP GPIO2,
    reset AXP GPIO3 e standby PB10. Não temos o fex original deste tablet.
  - **Kernel 6.12:** `sun4i-csi` já compilado e serve para o CSI0 do A13 com o compatível `sun4i-a10-csi1` (sem
    patch; o mbus já trata o DMA). Falta o nó no DTS (o `sun5i.dtsi` não tem).
  - O `gc0308.c` existe; o fragment precisa de `MEDIA_CAMERA_SUPPORT` + `VIDEO_CAMERA_SENSOR` + `VIDEO_GC0308`.
  - Rascunhos em `docs/25-rascunhos/`; o do DTS compila com o `dtc`.
  - **Pegadinha anotada:** o CSI só entrega YUV420M e espera YUYV8_2X8, e o gc0308 começa em UYVY. O app acerta o
    formato no subdev.
  - **App:** `buildroot-ext/package/camera/` (C + cairo + GLES2 + libjpeg, ~700 linhas), **fora** do Config.in e do
    defconfig.
  - **Teste no notebook (webcam YUYV):** prévia pela GPU, foto JPEG direto do YUV, miniatura, telas de opções, "sem
    câmera" e duas câmeras. O caminho 4:2:0 foi conferido com quadro sintético. Compila limpo para ARM.
  - **Próximo (exige o Alan):** T1, identificar o sensor com o DTB "sonda" pela RAM (FEL, `RAIZ=nand scripts/04`,
    chave de FEL no SD); depois T2/T3 (`camera --teste-foto` por SSH e toque).
- **16/12 10:15–10:30 — Arquivos 2.3 (Opções, dois toques, ordem; desenho em cache). Só código, sem build:**
  - **Medida do 2.2 no tablet (build 20261216-0858)**, com `tmp/toque/arrasto3.sh` (vaivém de 25 passos na lista de
    /root, cada passo muda a rolagem): arquivos **98 ticks/25 quadros ≈ 39 ms por quadro**, X 24–29 ticks (≈ 14 são do
    próprio xdotool) ≈ 0,5 ms. O X deixou de ser o gargalo (no 2.1 eram ~60 ms do X + 12 ms do app). Agora o custo é
    o app redesenhar tudo a cada quadro: degradê da tela, cantos e círculos, textos, a coluna dos lugares (com
    `/proc/mounts` e o estacao.conf relidos a cada quadro).
  - **Desenho 2.3:** o degradê fica numa imagem (refeita só ao mudar tema/fonte/tamanho). Cada linha da lista fica
    pronta numa imagem ARGB (cache de 12, `i % 12`; refeita ao mudar pasta/ordem/opção/tema/idioma/marca). No arrasto
    (`pinta(1)`) só se copia o fundo da área da lista, as linhas guardadas e a barra de rolagem. As zonas de toque são
    refeitas no quadro inteiro ao soltar. Medida no notebook (`ARQ_BENCH=100`, 11 itens): quadro inteiro 4,1 ms,
    inteiro com linhas guardadas 2,2 ms, **arrasto 0,4 ms (10x menos)**. No tablet, pela proporção, ~4 ms por quadro
    (contra 39). **Falta medir** depois do build: `arrasto3.sh` e
    `ARQ_BENCH=100 ARQ_PNG=/tmp/b.png ARQ_DIR=/root arquivos` (modo prévia do binário instalado, sem X).
  - **Opções (⚙ na barra; `~/.estacao/arquivos.conf`):**
    - interruptores: dois toques para abrir (**padrão ligado**), pastas primeiro, mostrar ocultos (saiu da coluna
      lateral), confirmar antes de excluir, tamanho e data na lista;
    - pílulas: pasta ao abrir (Início/Última; a última só é gravada ao fechar o app), tamanho dos itens
      (Normal 62 px / Grande 76 px), ordem da lista.
    - Linhas de 64 px com a zona na linha inteira; "Pronto" fecha.
  - **Dois toques:** o 1º toque marca a linha (fundo e borda na cor de destaque, "toque de novo para abrir/entrar").
    O 2º toque no mesmo item abre. Arrastar nunca marca nem abre; trocar de pasta desmarca; ⋮ e segurar o dedo
    continuam abrindo as ações.
  - **Ordem:** botão "Nome ▲" na barra abre o menu: Nome, Data de modificação, Tamanho, Tipo (extensão),
    Crescente/Decrescente. Tocar no critério atual inverte o sentido. Data e tamanho começam do maior/mais novo.
    **Último uso (atime) ficou de fora:** `/root` e `/mnt/sd` (ubifs) e `/mnt/cartao` (ext4) montam com `noatime`.
  - **Barra:** quando "Colar aqui" aparece, "+ Nova pasta" vira um "+" de 52 px, para o título caber.
  - **Idioma:** 34 textos novos com `_()`/`N_()` no `arquivos/idiomas/en.txt` ("Ocultos: sim/não" saíram);
    `idioma.py verificar en`: 0 erros, 0 avisos. `ARQUIVOS_VERSION = 2.3`.
  - **Conferência:** compila limpo com o `arm-linux-gcc` (sem avisos além dos antigos de truncamento). Prévias PT/EN
    em `/home/usuario/.claude/jobs/b7e42680/tmp/toque/v23-*.png`.
  - **Testar:** arrasto rápido (não abre nada); toque, marca e 2º toque; Opções (cada interruptor, Grande, Última
    pasta após fechar e abrir); menu da ordem pela barra e pelas Opções; excluir sem confirmação; Colar aqui;
    tema escuro; inglês.
- **16/12 10:50–11:05 — Câmera T1 (kernel #7 de teste pela RAM: sun4i-csi + gc0308 + DTS do rascunho docs/25):** o CSI e o LDO4
  (vcc-csi 2,8 V) sobem; **nenhum sensor responde** (ENXIO no reg 0x00) em i2c2 0x21/0x31/0x30/0x3c/0x33/0x18 nem em i2c1
  0x21/0x30/0x3c (sonda com 9 nós gc0308 ligados ao CSI por endpoints). Também "clk: failed to reparent csi to osc24M: -22"
  (MCLK pode não estar saindo em PE1). Hipóteses: alimentação (polaridade do AXP GPIO2/reset GPIO3/PB10), MCLK, ou módulo
  ausente/desconectado. Próximo: confirmar com o Alan se a câmera funcionava no Android e se o flat está conectado; conferir
  o MCLK (parent do clock "csi"). Chave de FEL apagada e tablet de volta ao kernel da NAND.
- **16/12 — Arquivos 2.3 aprovado pelo Alan (AR1–AR6 ✅):** arrasto sem abrir pasta, dois toques, ordenação, Opções.
- **16/12 — Vídeos aprovado (VI1/VI2 ✅):** tela cheia sem barra, 5 min tocando sem a tela apagar. Câmera: Alan informa que a **frontal está conectada** e a **traseira tem o flat rasgado** (desconectada): o tablet é de DUAS câmeras → o pino de standby/reset da frontal deve ser outro (csi_stby_b etc.), não o PB10 do rascunho.
- **16/12 — Câmera, análise do T1 + sonda 2 (`docs/25` §6):**
  - **Bug do rascunho:** `assigned-clock-parents = <&osc24M>` está errado; o pai "hosc" do relógio `csi` é o
    `CLK_HOSC` da CCU, daí o -22. Com o erro, o `i2c_device_probe` desiste antes do driver: o i2c2 0x21 nem foi
    sondado.
  - **Segundo problema:** o MCLK (PE1) só era ligado ao pino quando o CSI sondava; o sensor podia sondar antes.
  - **Lido por devmem (só leitura):** PG3/PG4 estão no UART1 (`PG_CFG0=0x00044666`, ttyS0 sem uso) e
    `CSI_CLK=0`. Nos fex de 2 câmeras (8 nossos + 23 do sunxi-boards) a câmera "b" usa PG3 (stby) e PG4 (reset),
    PB4 ou AXP GPIO2. Com o TX do UART em 1, a frontal ficaria presa em standby.
  - **Sonda 2** (DTB no `kexec-teste-cam/`; o antigo está guardado como `.dtb.sonda1`): UART1 desligado, MCLK pelo
    `CLK_HOSC`, PE em hog e alimentação sempre ligada. O gc0308 em 0x21 controla PG3/PG4; hogs em PB10=0, PB4=0 e
    AXP3=1.
  - **Se o probe falhar:** `docs/25-rascunhos/sonda-cam.sh` (devmem + i2cset, só no boot de teste) roda 6
    combinações com `i2cdetect`.
  - O rascunho principal está corrigido (CLK_HOSC e pinos em hog).
- **16/12 ~11:30 — Câmera, sonda 2 (kernel #7 + DTB sonda2 pela RAM):** sem o erro de reparent (MCLK por CLK_HOSC; PE0–PE11 em
  hog; uart1 desligado para liberar PG3/PG4). gc0308 em i2c2 0x21: ENXIO de novo. `docs/25-rascunhos/sonda-cam.sh` (MCLK
  ligado à mão, CSI_CLK=0x80000000) com 6 combinações de PB10/PB4/PG3/PG4/AXP GPIO2/GPIO3: **nada responde em i2c-2**; em
  i2c-1 só 0x40/0x4c/0x51 e em i2c-0 só o AXP (0x34). Conclusão: o sensor frontal não responde em nenhum barramento com
  nenhuma combinação conhecida dos clones → falta informação do hardware real (firmware original deste tablet ou
  inspeção da placa: trilhas do I2C/alimentação no conector da câmera). Câmera **estacionada** (app pronto na loja).
  Chave de FEL apagada; tablet de volta ao kernel da NAND.
- **16/12 — Tela Remota vira projeto à parte e Brisa Monitor entra na lista.** Alan escolheu o servidor: **VM Ubuntu Server
  24.04 LTS no Proxmox**. Feito: `servidor/tela-remota/` → `projetos/brisa-tela/servidor/`, `buildroot-ext/package/tela/src/` →
  `projetos/brisa-tela/cliente/` (o `tela.mk` aponta para `$(BR2_EXTERNAL)/../projetos/...`; o `03` copia `projetos/` sem
  `servidor/`, `coletor/` e `docs/`; o cliente compila para ARM no lugar novo). Novos: `instalar-ubuntu.sh` (Docker do
  repositório do Ubuntu, token em `/etc/brisa-tela`, ufw, serviço `brisa-tela-firewall`), `firewall-docker.sh` (DOCKER-USER:
  8095 só NAS/administração; contêiner sem LAN exceto DNS), compose para a VM (sub-rede fixa 172.30.0.0/24), docs de
  instalação/rede/protocolo/multiarquitetura. Docker dentro da VM porque no Ubuntu 24.04 o Chromium/Firefox só existem em
  snap. Nada rodou numa VM ainda. `docs/26-monitor-de-recursos.md`: coletor no NAS (o tablet só alcança o NAS:8088 e o WOL
  é broadcast de camada 2), métodos nativos (SSH de comando forçado em Linux e Windows, API do Proxmox com token só
  leitura, SNMPv3/API do FortiGate), WOL, alertas com histerese, fases e decisões.
- **16/12 — Tela Remota: Firefox ESR e repositório.** Alan pediu navegador com versão LTS → **Firefox ESR** (o Chromium não tem
  LTS). Servidor: URL/título lidos do `sessionstore-backups/recovery.jsonlz4` com um leitor LZ4 em Python puro (sem WebDriver;
  testado com um Firefox headless real no notebook: leu a URL certa); endereço novo mandado para a instância em execução
  (`firefox-esr --profile ... URL`, mesma aba pelo `user.js`) — **a validar na VM** (plano B: Ctrl+L pelo xdotool). `sessao.sh`
  reescreve o `user.js` a cada início (antes crescia com `>>`). Dockerfile com `firefox-esr`. Repositório **Brisa-OS/brisa-tela**
  criado (privado) pelo `scripts/17-publica-github.sh codigo brisa-tela` (ensaio antes; IPs da casa trocados pelo sanitizador).
- **16/12 ~12:20 — Câmera, módulo trocado pelo Alan + busca ampla** (`docs/25-rascunhos/varre-gpio-cam.sh`, log
  `logs/varre-cam-20261216.log`). Alan: há **um só conector**, com as duas câmeras no mesmo flat. Linhas do I2C2 em nível alto
  (pull-ups vivos: o barramento está bom). Varredura: MCLK 24 MHz + base (AXP GPIO2/3=1, PB10=0, PG3=0, PG4 pulso), cada pino
  livre (função 0/7) de PB (5–9, 11–14, 19–23) e PG (5–9) em 1 e em 0, AXP GPIO0/1 e GPIO2 invertido, com o LDO4 em 2,8/3,3/1,8 V;
  i2cdetect em todos os endereços de i2c-0/1/2 a cada estado: **nenhum dispositivo novo**. Hipóteses que sobram: pinagem do
  módulo diferente da placa (mesmo conector não garante mesma pinagem entre fabricantes), alimentação vinda de um regulador
  da placa com enable em pino que não é GPIO livre, ou trilha/conector. Próximo: fotos do conector/flat e medição com
  multímetro. Chave de FEL apagada; tablet de volta à NAND.
- **16/12 12:27 — Câmera, módulo 3** (`scripts/teste-camera.sh modulo3`, log `logs/teste-camera-*-modulo3.log`): mesmo resultado, nenhum dispositivo em i2c-0/1/2 em 132 estados. **Três módulos diferentes mudos** → o problema está quase certamente do lado da placa (alimentação/enable que não alcançamos, conector ou trilha). Próximo: medir com multímetro no conector com o kernel de teste segurando a câmera ligada.
- **16/12 12:38 — Câmera, módulo 4:** mudo também (132 estados, nada em i2c-0/1/2). Alan notou que alguns pinos da varredura fazem a **tela piscar branco ou apagar**: há um GPIO livre ligado à alimentação/controle do painel LCD → candidato a cortar o painel no standby (hoje só o backlight apaga). Próximo: medir a corrente da bateria (AXP) por pino, sem carregador, para achar o pino e o ganho.
- **16/12 13:00 — menu do Power** (build `20261216-1240`, rootfs 34,66 MB): `standby-tela` mede o tempo apertado (toque curto apaga/acende ao soltar; ≥ 1,5 s abre o `menu-energia`, pacote `carga` 1.2: Desligar/Reiniciar/Cancelar, soltar no mesmo botão, fecha em 15 s). Tablet atualizado pelo `18`; menu aberto por SSH e capturado (ok). Caderno PW1–PW5.
- **16/12 13:33 — menu do Power v2** (pedido do Alan: mais bonito, centralizado, só botões): janela override-redirect com cópia da tela (XGetImage, RGB565) escurecida, painel arredondado com 3 botões redondos (⏻ ↻ ✕); tocar fora cancela; instância única por flock. Captura no tablet ok.
- **16/12 — Menu do Power aprovado pelo Alan (PW1–PW5 ✅).**
- **16/12 15:42 — Tela Remota funcionando no tablet** (build `20261216-1525`, app `tela` 0.1-1 + `bib-ffmpeg` compartilhada com o Vídeos; acesso direto 192.168.23.69 → 192.168.21.22:8095 liberado pelo Alan no FortiGate; token gravado em `/mnt/sd/tela.conf` (600) direto do servidor). Medido com `TELA_MEDE=1`: **13 qps**, **toque→tela 161 ms**, 326 kbit/s, app com ~19% de CPU. Sem token: 403. Ajustes vistos: faixas pretas (640x344 numa área ~800x362: casar a proporção), fontes CJK faltando no contêiner (quadradinhos), barra de título do Matchbox ocupa espaço. Correção de build: `override CFLAGS` no Makefile do cliente (o Buildroot passava CFLAGS e sumia o -I do estacao.h).
- **16/12 ~16h — Tela Remota alfa 0.1 aprovada como alfa pelo Alan** ("é incrível, quase inacreditável"), com problemas: rolar clica em tudo, muito zoom, vídeo pediu para reabrir (log: reconexões a cada ~1 min, 'Can't record audio fast enough'), decodificação na CPU, não sabe quando há vídeo. Plano em `projetos/brisa-tela/docs/roteiro.md` (0.2a toque, 0.2b tela 1:1 + zoom, 0.2c estabilidade, 0.3 VPU, 0.4 extensão do Brisa no Firefox, 0.5 vídeo em tela cheia).
- **16/12 17:51 — Tela Remota 0.2 instalada** (app 0.2-2, servidor imagem 0.3): toque decidido ao soltar + filtro de repique de 70 ms, roda na posição do dedo (24,6 px/dente medidos), inércia, tela 1:1 (o app pediu 792x358; RandR no Xvfb), zoom −/+, log `/tmp/tela.log` no tablet, contêiner 3 GB, fontes CJK. Testes TR7–TR12.
- **17/12 — Wi-Fi "instável" (Alan pensou em trocar a placa de novo): hardware OK.** RTL8188EUS no lugar de uso: −71/−73 dBm, MCS 0/1 (6–13 Mbit/s), 139 beacons perdidos, ping 2–115 ms, 0% de perda, 18 h sem reassociar. A 1–2 m do roteador: **−35/−38 dBm, MCS 4–6 (39–58 Mbit/s), ping 2–10 ms, download 4,1 MB/s (~33 Mbit/s)**. Conclusão: cobertura/antena no lugar de uso, não defeito. Software possível: `wireless-regdb` + país BR (hoje "country 00"; ganho pequeno); o rtl8xxxu escolhe marchas baixas com sinal fraco. Tela Remota: perfil vídeo a 1,2 Mbit/s precisa de folga → ajustar pela qualidade do enlace.
- **17/12 11:14 — build `20261217-1059` no tablet: Wi-Fi com HT40** (`/etc/modprobe.d/rtl8xxxu.conf`: `options rtl8xxxu ht40_2g=1`; o rtl8xxxu vem com 40 MHz desligado em 2,4 GHz). Associou em 40 MHz. A −69 dBm: tx 40,5 Mbit/s MCS2 40MHz, rx 54 MCS3 40MHz, download 2,5 MB/s (~20 Mbit/s), ping 2–29 ms (antes, a −71 dBm em 20 MHz: 6–13 Mbit/s, picos de 115 ms). Falta medir colado no roteador. Tela Remota 0.4 no mesmo build (teclado automático por foco da página, VPU com compliance=flexible, 'i' a cada 0,5 s).
- **17/12 13:05 — Tela Remota 0.4-6: VPU estável no modo vídeo.** Causas achadas no teste do Alan (TR13 ❌): (1) o VPU caía para software 10 s depois de abrir, na troca de perfil (pipeline novo no servidor = SPS novo; o v4l2slh264dec não troca de sequência com quadros presos) → o servidor manda um pacote 'I' a cada pipeline novo e o app recria o VPU (até 3 falhas seguidas antes de ir ao software; erro do GStreamer no log); (2) com espera síncrona o VPU dava só 20 qps (48 ms por quadro) → entrega assíncrona pelo handoff (`ao_quadro`): **24,0 qps, 1,2 Mbit/s, 0 descartes, app 43% de CPU**. (3) YouTube "Something went wrong" após 40–60 s em vários vídeos, no servidor (WebGL ok, filtro 480p não é a causa: já acontecia antes) → provável anti-robô sem login; teste: Alan entra numa conta Google pela Tela Remota. Extensão do Brisa (0.4) no servidor: limita sites a H.264 ≤480p30 (Big Buck Bunny 4K60 → 854x480) e liga o perfil vídeo sozinha.
- **17/12 ~14h — Tela Remota 0.4-7: campo local para os campos da página.** Letras perdidas no login: (1) xdotool tecla a tecla perde caracteres (remapeia o teclado do X); (2) sem gerenciador de janelas o foco do X ficava em PointerRoot e o Firefox se achava inativo (sem cursor, foco não avisado). Correção: o servidor mantém o foco do X no Firefox; a extensão (0.4.2) recebe texto por long-poll (GET 127.0.0.1:8096/cmd) e insere com `execCommand('insertText')`; o app abre um campo local na barra quando a página foca um campo (senha em bolinhas + olho; Enviar = 'T', Enter = 'E' texto + Enter confiável pelo xdotool); senha apagada da memória ao enviar; nada vai para log. Teste no servidor: 40 caracteres com símbolos entraram exatos. Desenho do app de YouTube separado: `docs/27-app-youtube.md`.
- **17/12 ~19h — Tela Remota pausada (0.4-8: teclado não recria a tela, campo local substitui o texto, VPU travado → software) e Brisa YT 0.1** (`projetos/brisa-yt`): servidor yt-dlp + ffmpeg (contêiner brisa-yt, 172.30.0.10:8097, acessado por /yt/ na porta 8095 do Tela, sem porta nova no FortiGate); remux do H.264 do YouTube (360p sem CPU), 180p por x264 Baseline, ao vivo por HLS; miniaturas 160x90 em paleta (~12 KB). App `yt` (loja 0.1-1) + Vídeos 3.1 (`--rede`, socket + fdsrc). Teste do tablet: busca ok, vídeo 360p a >4x o tempo real. Falha minha: o laço `while pgrep -f 03-build-linux` casava com o próprio shell e nunca saía (armadilha já conhecida do pkill -f).
- **18/12 — Brisa YT 0.2** (loja 0.2-3, Vídeos 3.1-14; servidor 0.2.0): Configurações (dois toques, qualidade, ordem da busca, Shorts, histórico, CPU, conta), abas Vídeos/Canais (canais em inglês para o yt-dlp ler os inscritos), histórico no servidor (posição vem do Vídeos por /tmp/videos-rede.pos), continuar de onde parou (`videos --rede URL TÍTULO INÍCIO`). Login B: conta logada no Firefox da Tela Remota; o brisa-yt monta o volume do perfil só leitura e exporta os cookies a cada 60 s. Login de TV com código descartado (YouTube bloqueou OAuth para o yt-dlp). Tela Remota: uBlock com 32 listas por policies.json (3rdparty toOverwrite.filterLists); terra.com.br limpo.
- **18/12 tarde — login do Brisa YT pelo notebook:** `scripts/vnc-servidor.sh` (x11vnc no contêiner da Tela, ouvindo só no IP da rede interna, -once -timeout 120; túnel SSH do notebook; o x11vnc -inetd pelo docker exec não respondeu). Tela Remota 0.5 (⚙; teclado manual). Brisa VNC 0.1 (cliente libvncclient + servidor x11vnc). GitHub: repos brisa-yt e brisa-vnc; sanitizador troca 192.168.21.x, 10.10.2.x, SERVIDOR-CASA e o usuário de serviço.
- **18/12 ~15:50 — Alan logou a conta Google pelo VNC do notebook.** O servidor detectou (conta=firefox); Meus canais e Novidades vieram certos. **Achado:** com os cookies o yt-dlp usa o cliente "tv", o desafio "n" falha e só sobram miniaturas ("Requested format is not available"); o vídeo passou a vir **sem conta** (cliente anônimo funciona), com a conta só como reserva (idade restrita) e para as listas. Servidor 0.3.0 atualizado.
- **18/12 — rolagem do Brisa YT "presa":** o Alan relatou que arrastar sempre rolava o mesmo pedaço (a posição seguia o dedo de forma absoluta). Causa provável: o touch às vezes não manda a soltura, e o toque novo chega como pulo do ponteiro com o botão apertado, contando da âncora antiga; além disso o laço juntava movimentos atravessando outros eventos. Correção (yt 0.3-2): movimentos lidos em ordem, pulo > 30 px após pausa > 120 ms = âncora nova, limite da rolagem aplicado no arrasto. **x11vnc 0.9.16 não ligava com o gcc 13** (multiple definition de pointerMutex, -fno-common): patch `buildroot-ext/patches/x11vnc/0001`.
- **18/12 16:30 — Brisa VNC 0.1-2:** o x11vnc morria no tablet (`shmget: Function not implemented`: kernel sem SysV IPC) → `-noshm -noipv6`; o notebook conectou (RFB 003.008). Pasta do app servidor renomeada para `projetos/brisa-vnc/compartilhar` (o 03 não copia `servidor/`). Cliente: risco no olho da senha (caminho do cairo aberto antes do est_olho) e aviso "Conectando…"; `VNC_LOG=1` grava /tmp/vnc.log. Instalados: tela 0.5-1, yt 0.3-2, vnc 0.1-2, vnc-servidor 0.1-2.
- **18/12 19:20 — Tela Remota sem imagem (branco):** uma 2ª janela do Firefox (sem título) ficou por cima da principal (sem gerenciador de janelas no Xvfb, a mais nova fica em cima); a página carregava atrás. Correções no servidor: `browser.link.open_newwindow.restriction=0` (popups viram aba) e o `encaixa_navegador` fecha janelas extras. **Sites em versão celular por padrão** (user-agent Firefox Android + toque; `TELA_UA=desktop` volta). Cliente tela 0.5-2: opção "Voltar à última página" (desligada = começa no buscador). **VNC: senha sempre recusada** — libvncserver com OpenSSL 3 (DES simples só no provedor legacy) → `-DWITH_OPENSSL=OFF` no `external.mk`.
- **18/12 ~20h — Alan aprovou a rodada:** Brisa YT 0.3-3 (YT1–YT12, inclusive toque ao soltar, seleção de 1 s, rolagem, abas da conta, servidor próprio na 8097), Tela Remota 0.5-2 (TR18–TR25: sites abrindo, versão celular, teclado só no ⌨, última página) e Brisa VNC Servidor 0.1-3 (VN1–VN1c). Cliente VNC (VN2) ainda sem teste. Disco do notebook: 5,7 → 16 GB livres (flatpaks, snaps, caches, versões antigas do Claude Code, árvores de U-Boot regeneráveis). `03`: dirclean em um make só (build ~5 min); `loja.py` não regrava pacote igual (empacotar 9 s; arquivo preso no CIFS derrubava o build).
- **18/12 ~20h40 — Brisa YT 0.4 + Vídeos 3.2:** velocidade (setpts + atempo, AAC 96k) e legenda queimada (yt-dlp baixa o .vtt, cache em /tmp/legendas; filtro subtitles com deslocamento setpts=PTS±t/TB para o pulo) no servidor 0.4.0; só recodifica quando v≠1 ou com legenda. Vídeos: botões 1× e CC trocam v=/leg= na URL e reabrem na posição; posição = início + tocado × X-Velocidade. Testado no servidor: 1,5× e legenda pt/en num TED (quadro conferido).
- **18/12 21:25 — erro "Could not demultiplex stream" num vídeo AO VIVO:** o ffmpeg do servidor falhava ao escrever o cabeçalho ("Error parsing AAC extradata": o AAC do HLS chega sem configuração no começo). Servidor 0.4.1: ao vivo recodifica só o som (AAC 96k) e sonda mais (analyzeduration/probesize 8M); 3 de 3 tentativas ok. Ao vivo ignora velocidade e legenda.
- **18/12 ~21h45 — Alan aprovou velocidade, legenda e live (YT13–YT15).** Servidor 0.4.2 manda `X-AoVivo`; Vídeos 3.2-16 troca 1×/CC pelo selo AO VIVO e desliga o pulo na barra em transmissão ao vivo.
- **19/12 — A3 girar a tela (retrato/paisagem).** Levantamento por SSH: X com **modesetting** + glamor e toque **libinput**
  (silead_ts, com "Coordinate Transformation Matrix" e a calibração do SD em "libinput Calibration Matrix"). `xrandr -o left`
  funciona (quadro 480x800 alocado) e volta com `-o normal`; o Matchbox redimensiona sozinho o lançador e a barra. Feito:
  comando **`gira-tela`** (overlay: `xrandr -o` + matriz do toque; `tela_rotacao` no estacao.conf; reaplicado pelo `.xinitrc`
  antes do lançador; reinicia lançador/barra e toque-longo e fecha o teclado); **Configurações → Tela → Orientação**
  (Paisagem/Retrato, ids 130/131); Configurações com a coluna lateral só de ícones abaixo de 600 px; lançador com o dock em
  várias fileiras dentro do vidro e a barra sem RAM/CPU quando falta espaço. Prévias PNG em 480x800 (lançador, menu,
  Configurações): ok; o menu iniciar já se adaptava. Falta: teste de toque em retrato (matriz) pelo Alan; o `teclado` (svkbd)
  abre com geometria fixa 800x230 (a frente do teclado ajusta).
- **19/12 — frente A4/A6/A10 (docs/28):**
  - **Brisa Monitor 0.1** (A4, decisão do Alan: sem servidor): `docs/26` reescrito; app `monitor` (pacote
    `brisa-monitor`, receita `brisa-monitor`, Diagnóstico). Ping por socket ICMP próprio, porta TCP e HTTP sem fork,
    SSH Linux a cada 5 min (chave do Monitor em `/mnt/sd/monitor`, linha do `authorized_keys` copiada pelo botão Chave
    SSH), WOL (broadcast dirigido / unicast / repetidor por SSH), histerese 3/2, Wi-Fi fora = cinza, queda acende a tela
    (SIGUSR2 do standby-tela). Prévias PNG ok; checagens de porta/HTTP testadas no notebook (NAS 8088 → 200; porta 22 do
    servidor aberta; porta 9 fechada). Para funcionar de verdade falta o FortiGate liberar ICMP/portas do tablet.
  - **Sobre o tablet 2.0** (A6): em vez de um app novo, o Sobre ganhou abas (Resumo, CPU, GPU, Memória, Tela, Energia,
    Armazenamento, Rede, Sistema); tocar num cartão do Resumo abre a aba. Corrigido "MB em RAM (initramfs)" (a raiz é a
    NAND desde a 0.4). Sem fork; só a aba aberta é coletada. REV 2.
  - **A10:** GPIO0 do AXP209 = enable do painel (todos os fex + DTS mainline); dá para desligar o painel por DPMS sem
    mexer em DTS. Plano de medição em `docs/08` (A10).
- **19/12 ~08h — A5 kernel pela rede (kexec) implementado, ainda sem efeito no boot:** o K0 com KEXEC já está na NAND desde 15/12 (conferido: `/sys/kernel/kexec_loaded`). O volume do seletor tem só 76 KB livres, então o seletor usa o kexec do próprio sistema (`chroot /novo /usr/sbin/kexec`). Mudanças: `seletor/init` (kexec + `brisa.kx` + watchdog armado + `/degradado`), `S99zconfirma`, `atualiza-sistema` (kernel no manifesto; subcomando novo `seletor`), `post-build` (seletor em `/usr/lib/estacao/seletor-init`), DTS com `/memory`, `BR2_PACKAGE_KEXEC` (116 KB), 03 compila só o DTB quando o DTS muda, 16 publica zImage/DTB com SHA256, 13 copia `/boot` e grava `kexec-ok`. Build 07:47 conferido: kernel intacto (#1 de 15/12, vmlinux de 15/12), DTB com `memory@40000000`, kexec em `/usr/sbin`. **Nada instalado no seletor ainda.** O passo a autorizar é `atualiza-sistema seletor` no tablet (sem cabo) + reinício; depois, T1 com um kernel #2 pela rede. Detalhes: `docs/20` §7.
- **19/12 — A7 Controle virtual 3.1 (configurável):** o 3.0 já tinha direcional/joystick, 2/4/6 botões, tamanho, teclas por jogo e a tela `controle --config` (aberta por Configurações → Jogos → Configurar). Novos no perfil e na tela: `joy_flutuante=1` (a base nasce sob o dedo no lado da direção, abaixo dos L/R e fora dos botões; volta ao lugar ao soltar; o recorte da janela é refeito só no encostar/soltar), `lado=canhoto` (direção à direita), `visual=vazado` (sem compositor não há transparência real: a máscara Shape cobre só contorno + símbolo; o joystick fica cheio), `turbo=<botão>` (aperta/solta a cada 40 ms enquanto seguro; o laço só acorda a 10 ms com o turbo seguro), `atalhos=1` (MENU/SALVAR/CARREGAR/PAUSA no alto, teclas `menu/salvar/carregar/pausa`, padrão F1/F2/F4/p do RetroArch; no modo gamepad vão pelo XTest). Seletor de teclas ganhou F3, F4, F6–F8. Configurações (`configuracoes.c`) não mudou: o botão "Configurar" (799) já abre a tela. Prévias PNG ok; build `logs/build-20261219-*-a7-controle.log`.
- **19/12 08:23 — tablet no build `20261219-0807`** (teclados A2, girar a tela A3, kernel pela rede A5, Monitor A4, Sobre 2.0 A6). **Seletor novo instalado** (`atualiza-sistema seletor`, autorizado pelo Alan) e reinício conferido: `seletor: iniciando sistema-b`, `atualiza-sistema estado` → "kernel pela rede: sim". Kernel continua o K0 (#1 de 15/12). Próximo: T1 (kernel #2 pela rede com kexec).

### 19/12 — A8 jogos de DOS como apps + A11 idiomas fases 4–5 (frente paralela)
- **A8:** mecanismo genérico `dos-jogo <id>` (pacote novo `dos-jogo`, que agora também leva `dos-roda`, `dos-acha-exe` e
  `dosbox-jogo.conf`, antes na raiz da receita `dosbox`; `dosbox.receita` REV 7 declara `dos-jogo`). Cada jogo = pacote
  `dos-<id>` com o **zip original do shareware, sem mudança** (`/usr/share/estacao/dos/<id>.zip`) + ficha `<id>.ini`
  (PASTA, INTERNO, NOME, DESCRICAO, EXE, MODO e teclas do controle). Na 1ª vez extrai em Início/DOS/<PASTA> (gravável; o
  jogo aparece também na lista do DOSBox) e chama o `dos-roda`. Jogos: **Commander Keen 1**, **Duke Nukem 1**,
  **Cosmo's Cosmic Adventure** (episódios shareware da Apogee). Wolfenstein 3D não entrou (já existe na loja pelo ECWolf).
- **Licença:** VENDOR.DOC da Apogee: distribuição gratuita/não comercial permitida do pacote completo no formato original
  (por isso o zip vai intacto e só é extraído no tablet). Fonte: espelho Apogee do FUNET
  (`http://ftp.funet.fi/pub/msdos/games/apogee/`, o mesmo do game-data-packager do Debian). SHA256 nos `.hash`:
  1keen.zip `db2cca0b…0be1`, 1duke.zip `c6c7aab5…dc5f`, 1cosmo.zip `c4ca7e40…1b61` (zips internos em Deflate: o `unzip`
  do BusyBox abre). Os arquivos 3D Realms (`share/1keen.zip`, `1duke.zip`) conferiram com o Debian mas usam `.SHR`
  (precisa do INSTALL.EXE), por isso ficou o formato Apogee/DEICE (KEEN.1 etc. = zip).
- **A11 fase 4:** `ra-idioma` (pacote retroarch) grava `/root/.config/estacao/retroarch-idioma.cfg` com
  `user_language` (7 = pt-BR, 0 = inglês; enum `RETRO_LANGUAGE` do libretro.h) e todos os lançadores do RetroArch o
  acrescentam no `--appendconfig "A.cfg|…"` (retroarch-sistema e jogo-quake/wolf3d/cavestory/jogo2048/mrboom/dinothawr,
  REVs +1). ScummVM: `scummvm-estacao` grava `gui_language=pt_BR` ou `C` na seção `[scummvm]` ao abrir (translations.dat
  já vem no pacote; awk testado com ini vazio, sem seção, com seção e com idioma antigo). REV 5.
- **A11 fase 5:** Brisa Teclados com `idioma.h` ("Colar" → "Paste"; catálogo `package/brisa-teclado/idiomas/en.txt`;
  prévia em inglês conferida; receita REV 2). **svkbd** (teclado padrão) ficou como está: o único rótulo em português é
  "Colar" e trocar exige um layout `en` duplicado nos patches gerados (`gera-svkbd-*`): pendente, baixa prioridade.
- **19/12 — Alan aprovou** TC1–TC9 (teclados, com ajustes depois), GT1–GT6 (rotação; interface em retrato a melhorar), MO1–MO7 (Monitor) e SB1–SB2 (Sobre 2.0, concluído).
- **19/12 08:58 — T1 do kernel pela rede ✅:** build `20261219-0844` com kernel #2 (`CONFIG_LOG_BUF_SHIFT=18`, log do kernel em 256 KB) publicado (16) e instalado pelo 18, **sem cabo**: o seletor fez kexec do K0 para o #2 (`/mnt/seletor/kexec.log`: "12.97 kexec a #2 SMP Sat Dec 19 08:41:55"); `/proc/sys/kernel/version` = #2; Wi-Fi, /dev/video0 (VPU) e /dev/dri ok. Game Boy e NES falharam na 1ª atualização pela loja (download), ok na 2ª. **Daí em diante kernel novo = 03 → 16 → 18.**
- **19/12 — A12 Tela Remota repensada (estudo):** `docs/24` §"Repensar (19/12)": problema é a interação fina atravessar a rede (digitar ~160–300 ms/letra, letras perdidas, campo local sem ver a página). Proposta: R1 campo IME sobreposto com envio por palavra → R4 "modo página" (imagem + mapa de links/campos, rolagem local) → R2 leitura / R3 NetSurf. Feito: chave **Sites na versão de computador** (app 6ª opção, comando `A`, servidor reabre o Firefox na mesma página); compilado, não publicado (TR26).
- **19/12 — A13: correção não linear das bordas do toque (frente paralela).**
  - **Escolha: tabela no driver (patch `buildroot-ext/patches/linux/0004-input-silead-correcao-das-bordas.patch`)**, não filtro uinput.
    Motivos: zero processo/fork e zero latência a mais (a correção é ~20 operações inteiras no IRQ thread, por toque); vale para
    X, Weston e qualquer leitor do evdev; um filtro uinput exigiria um serviço lendo e reescrevendo cada evento (CPU em repouso,
    ponto de falha, "grab" do dispositivo) e duplicaria o dispositivo para o libinput. A matriz afim do libinput (calibra-toque)
    continua por cima, para escala/deslocamento globais.
  - **Como funciona:** parâmetro `silead.correcao=nx,ny,dx00,dy00,...` (grade até 9×9; usamos 7×5), gravável em
    `/sys/module/silead/parameters/correcao`; interpolação bilinear dos 4 nós em volta do toque, em unidades do evdev
    (depois do giro/inversão do DT = o que o libinput recebe). Vazio/inválido = comportamento original. Testado: módulo compila
    sem avisos (módulo externo contra a árvore do build); a matemática conferida no notebook (nó com dy=−20 → meio do nó −20,
    meio caminho −10, cantos sem efeito).
  - **App "Teste de toque" 1.0** (`package/teste-toque`, loja, Diagnóstico): 35 alvos (grade 7×5 com cantos e bordas, alvos
    nos nós da tabela, a 18 px da borda); lê aperto e soltura **direto do evdev** (sem o X no meio); errou > 70 px = repete;
    segurar 3 s = cancela. Resultado: erro médio/máximo no aperto e deriva até soltar, setas 3×, `/mnt/sd/toque-mapa.csv`.
    "Aplicar" = tabela atual + erro medido (refina a cada rodada) → `/mnt/sd/toque-correcao.conf` → `toque-correcao aplicar`.
    Modo **Desenhar** com até 10 dedos (cores por dedo). Só em paisagem. Catálogo `en` completo.
  - **Boot:** `S30modules` chama `toque-correcao aplicar` depois do `modprobe silead` (só se o arquivo existir).
    `toque-correcao desligar` zera e renomeia o arquivo.
  - **Limite:** a tabela corrige o erro **sistemático** (posição); a **deriva** entre apertar e soltar (faixa de baixo) é temporal
    e não muda com tabela — o app mede as duas; o teclado já usa a posição do aperto.
  - Kernel: depende do kernel #3 (patch 0004) — vai pela rede (03 → 16 → 18).
- **19/12 — interface em retrato (pedido do Alan após GT1–GT6: "a interface fica ruim quando vira").** Revisão por prévias PNG em
  480×800 (e 800×480 para conferir que a paisagem não mudou):
  - **Configurações:** pílulas de duas opções (Idioma, Orientação, Papel de parede) cobriam o rótulo → `botao_dir_w` 20% mais estreito
    quando W < 600 (altura 38 e zona 50 iguais). Todas as 9 seções conferidas.
  - **Arquivos:** coluna dos lugares só com ícones (66 px) em retrato; "+ Nova pasta" vira "+", ordem 104 → 76 px, "Colar aqui" → "Colar"
    (e sem o "+" quando há algo para colar); título e caminho recortados na área livre (o caminho longo passava por baixo dos botões —
    também em paisagem). Prévia com `ARQ_W`/`ARQ_H`.
  - **Loja:** coluna de categorias só com ícones em retrato; atualizações pendentes = ponto verde. Prévia com `LOJA_W`/`LOJA_H`.
  - **Cortina (painel rápido):** 4 colunas × 3 fileiras em retrato (5 colunas davam blocos de 82 px com nomes cortados); paisagem continua
    5×2 e 318 px. Prévia nova `LANCADOR_PAINEL=arquivo.png`.
  - **Menu do Power:** em retrato o painel ocupava os 480 px inteiros → passo (W−60)/3.
  - **Brisa Teclados:** layout próprio em retrato (largura < 600): completo = números + QWERTY com 10 por fileira (48 px por tecla, antes
    ~33 px com 21 úteis) e camada "?123" com símbolos, Esc, Tab, setas e Del; alturas 250/240/200 px. Numérico: setas 0,4 → 0,6.
  - Lançador (tela inicial, dock, barra) e menu iniciar: já estavam aceitáveis (A3), sem mudança.
  - svkbd padrão: não capturado no tablet (o Alan estava usando); conferir no RT6.
- **19/12 09:42 — fim da rodada: tablet no build `20261219-0928`** (retrato, Teste de toque + correção das bordas no módulo `silead.ko` — kernel continua #2, o módulo bastou; `/sys/module/silead/parameters/correcao` presente e vazio; Tela 0.5-3 com chave celular/computador, servidor já publicado; Brisa Teclados 0.1-3 com layout de retrato). Caderno único da rodada no `docs/13`. GitHub da loja falhou de novo (openttd preso no CIFS).
- **19/12 — Loja 3.2 (pedido do Alan, testando em retrato):** (1) **ícones nas categorias** no lugar da letra na caixa: mesmo glifo e cor do menu iniciar, agora em `estacao.h` (`est_categoria`, `est_icone_categoria`; o `menu-iniciar.c` ainda usa as tabelas próprias, com os mesmos valores — pode migrar para a função comum quando a frente de retrato terminar). (2) **Tela de detalhes**: tocar no cartão (fora do botão) abre tela cheia com ícone, nome, versão, categoria e estado, botões grandes Abrir/Instalar/Atualizar/Remover (zona com folga), "Sobre este app" (descrição inteira com quebra de linha) e "Informações": desenvolvedor, licença, site, versão (e a instalada), compilado em, publicado na loja, na loja desde, download e espaço ocupado (+ bibliotecas), bibliotecas, identificador. Rola com o dedo; Voltar grande no alto (e Esc). (3) **Catálogo**: `loja.lista` ganhou as colunas 13–17 (licença, site, desenvolvedor, compilado, empacotado) **no fim** — o `lojactl` lê colunas fixas até a 12 e não muda; dados do `loja-info.json` (licença, URLs), help do Config.in (site do projeto) e `.stamp_target_installed` (data de compilação); receita aceita `DESENVOLVEDOR=` e `SITE=` opcionais. Retrato: "Atualizar tudo (N)" vira "Atualizar (N)" (o título "Loja…" era cortado). Prévias PNG `LOJA_DET=<id>` e `LOJA_ROL=<px>`.
- **19/12 ~10:30 — retrato, rodada 2 (feedback do Alan com capturas reais):**
  - **Nitidez:** sem causa em software. X em 24 bits (`Depth 24`, bpp 32), rotação do modesetting/glamor com transformação identidade (90° exato, sem filtro), fontes sem subpixel (`10-sub-pixel-none`, hinting leve); a captura sai nítida. Provável causa física: painel **TN**, cujo pior ângulo de visão é o eixo vertical do vidro (= horizontal de quem segura em retrato). Melhorado o que dava: ícones do menu reduzidos com `CAIRO_FILTER_GOOD` (72 → 54/58 px).
  - **Menu iniciar:** em retrato, lateral só com ícones (72 px, item 60 px, contagem num selo discreto) e grade de **3 colunas** (cartões 126×122, ícone 58); antes era 1 coluna de cartões "em pé". Paisagem idêntica.
  - **Configurações:** lateral com 62 px por item em retrato (antes 44); linhas com controle mais altas em retrato (74 px). **Texto da linha agora limitado pela borda do controle real** (botão, chave, − +, marcador), desenhado depois dele: título com "…" (encolhe no máximo até 13), subtítulo **quebra em até 3 linhas** (o "Endereço da loja" passava por baixo do "Alterar"; "Atualizar apps automaticamente" encolhia). `info()` com valor limitado pela largura que sobra depois do rótulo (mínimo 11,5 + "…").
  - **Atualizações reestruturada:** cartão "Sistema instalado" (Versão, Vertente, Build, Instalado em, Kernel · pela rede, Lado em uso + próximo boot), cartão "Disponível" com quebra de linha, botões **um por linha em retrato** (48 px), 2×2 em paisagem, cartão "Opções" (atualizar apps automaticamente) e texto explicativo em 12,5 com quebra.
  - **Tela inicial "espichada":** o papel de parede (JPEG 3840×2160) já é recortado proporcionalmente (cover, sem distorção; prévia idêntica à captura). Corrigido: ao mudar de tamanho (ConfigureNotify) o lançador recorta o papel de novo (antes ficava o de 800×480 até reiniciar o lançador).
- **19/12 10:52 — tablet no build `20261219-1039`**: Loja 3.2 (ícones de categoria, tela de detalhes, catálogo com colunas 13–17) e Retrato rodada 2 (menu 3 colunas, Configurações com quebra de texto, Atualizações reestruturada). Nitidez em retrato: sem causa em software (24 bits, rotação exata, sem filtro); provável ângulo de visão do painel TN.
- **19/12 — regra dos ícones (Alan):** auditoria de 87 receitas + 9 atalhos do sistema (`docs/12`, seção Ícones). 44 ícones que eram só texto numa caixa foram trocados: 12 oficiais tirados do código-fonte (Chocolate Doom, DOSBox, X-Moto, Vim, OpenTTD, ScummVM, ETR, Flare, R'n'D, Stella, OpenTyrian, Dinothawr) e 32 desenhos próprios (`scripts/icones-loja.py`); REV +1 nas 44. 15 receitas apontavam para o tema Pop do notebook: ícone copiado para a pasta da receita (o build não depende mais do notebook). `loja.py` avisa no build app sem ícone (exceção só com `SEM_ICONE="motivo"`). Regra no `docs/10` §4. Antigos guardados em `$CLAUDE_JOB_DIR/tmp/icones-antigos` (temporário).
- **19/12 ~11h20 — toque com orientação (pedido do Alan):** o Teste de toque e o calibrador ignoravam o `gira-tela`.
  Pipeline real: sensor → *libinput Calibration Matrix* (espaço do **sensor**) → *Coordinate Transformation Matrix* do X
  (a rotação do `gira-tela`, aplicada **depois**) → tela. Correções:
  - **calibra-toque 1.1:** lê `tela_rotacao`, mostra os 9 alvos na tela girada e leva toque e alvo de volta ao espaço do
    painel (inversa da rotação) antes dos mínimos quadrados; a matriz salva no SD continua do sensor e vale em todas as
    orientações (antes, calibrar em retrato gravava uma matriz do espaço da tela como se fosse do sensor = toque errado
    depois). Resíduo calculado como calibração → rotação, comparado ao alvo na tela.
  - **teste-toque 1.1 (REV 2):** `sensor_p_tela`/`tela_p_sensor` com a rotação; os 35 alvos continuam nos nós do sensor
    (em retrato a grade aparece 5×7) e o erro vai para a tabela em unidades do sensor, como antes; retrato liberado
    (antes pedia para girar para paisagem); painel de resultado e botões do desenho para 480 px; lê a calibração do
    SD primeiro (`/etc` só é copiado no boot).
  - Verificação numérica nas 4 orientações (`gira`/`desgira` = matrizes do `gira-tela`, ida e volta, ajuste com painel
    distorcido acha a mesma matriz do sensor em qualquer orientação, correção leva a leitura ao alvo): tudo OK.
    Prévias PNG 800×480 e 480×800 conferidas.
- **19/12 ~12h — trava no ponto do aperto por região (escopo aprovado pelo Alan):** patch novo
  `buildroot-ext/patches/linux/0005-input-silead-trava-no-ponto-do-aperto.patch` (depende do 0004; aplica limpo numa árvore
  nova pelo `BR2_GLOBAL_PATCH_DIR`; na árvore já extraída foi aplicado à mão + `linux-rebuild`, como o 0004).
  - Driver: por slot (depois do `input_mt_assign_slots`), contato novo guarda a posição já corrigida (0004) e o raio R
    da grade; enquanto o dedo não passa de R do aperto, reporta o aperto; passou uma vez, solta até levantar (arrasto
    normal). Slot sem contato no quadro (ou caneta) = próximo contato é aperto novo. Parâmetro
    `/sys/module/silead/parameters/trava` = `nx,ny,r…` (unidades do evdev = px do sensor; 0..799 × 0..479, quase 1:1 com
    a tela em paisagem), interpolação bilinear, 0/vazio = desligada.
  - Padrão (grade 7×5, sem arquivo): 0 no meio, 14 nas laterais e no topo, 24–26 na fileira 4 e 28–30 na borda de baixo.
    `toque-correcao` ganhou `trava-aplicar|trava-desligar|trava-padrao` (arquivo `/mnt/sd/toque-trava.conf`; desligar
    grava "0" para não voltar no boot); o `S30modules` passa a chamar `toque-correcao aplicar` sempre.
  - Teste de toque: a medição **desliga a trava** (guarda e restaura; também se o app for morto) e mede o escorregamento
    aperto→soltar por nó no espaço do sensor; "Aplicar trava" grava p90 da vizinhança 3×3 + 4 px (0 se p90 < 3; limite
    40). Tela "Trava do aperto": mapa da grade na orientação atual (tamanho do ponto = raio), − + por fileira do sensor
    (2 px), Salvar/Padrão/Desligar. Botão "Aplicar" do resultado virou "Aplicar correção". Catálogo `en` completo.
  - Limite conhecido: a trava atrasa o início de um arrasto/rolagem em até R px nas regiões travadas (é o objetivo: o
    toque curto não vira arrasto).
- **19/12 12:34 — retomada dos testes: tablet no build `20261219-1209`** (ajustes RT9, botão Retrato na cortina, Teste de toque 1.1 e Calibrar 1.1 com orientação, trava no ponto do aperto no silead.ko (padrão ativo: `/sys/module/silead/parameters/trava`), 44 ícones novos); todos os apps em dia. Kernel #2 (só o módulo mudou).
- **19/12 — Teste de toque 2.0 (interface refeita; motor igual ao da 1.1).** Pedido do Alan: "difícil entender quando está
  ativo, se está calibrado, se está funcionando". O que mudou:
  - **Tela inicial = painel de estado**, relido do driver (`/sys/module/silead/parameters/correcao` e `trava`) e do SD
    toda vez que a tela volta:
    - dois cartões com selo: **Correção das bordas** (✓ LIGADA "Calibrada em 19/12 13:10 · erro X px" / DESLIGADA
      "Ainda não calibrada" ou "Desligada por você" / INDISPONÍVEL) e **Trava do aperto** (✓ LIGADA "Ajuste padrão" ou
      "personalizado" / DESLIGADA);
    - botões Calibrar agora/de novo, Ligar/Desligar, Ajustar; cartão "Conferir o toque" (desenho livre);
    - "Detalhes técnicos" separado; ‹ Sair/‹ Voltar sempre no alto à esquerda.
  - **Calibrar = assistente em 3 passos** com barra de progresso:
    1. 35 alvos, com o alvo atual pulsando (redesenho a 60 ms só nessa tela);
    2. resultado com mapa verde/amarelo/vermelho (< 6 / < 12 / ≥ 12 px), um botão **Salvar e usar** + Descartar e a caixa
       "Ajustar também a trava (recomendado)";
    3. conferência com 9 alvos (cantos, meios das bordas e centro) → **Antes X px → Depois Y px** (os mesmos 9 pontos
       medidos antes da correção nova), com **Concluir**/**Desfazer**.
  - **Desfazer** restaura exatamente o estado anterior: `toque-correcao.conf` (ou `.desligado`), `toque-trava.conf` e o info.
  - Arquivo novo `/mnt/sd/toque-correcao.info` (`data=`, `antes=`, `depois=`), lido pelo cartão da correção.
  - Trava: fileiras com nomes da tela ("Borda de baixo", "Borda direita" em retrato) em vez de "fileira 5 do sensor".
  - Catálogo `en` refeito (106 textos; os antigos que saíram foram removidos). Versão 2.0, receita REV 3.
  - Prévias 800×480 e 480×800 (pt e en) em `logs/previas/teste-toque-2.0/`, conferidas antes do build. Ainda não foi
    para o tablet (o Alan pediu tudo de uma vez no fim dos testes). Caderno: TT1–TT16 reescritos para a 2.0.
- **19/12 tarde — reteste:** ✅ RT8–RT13, OR1–OR2, IC1–IC4, CT1–CT3, DJ1–DJ5, ID1–ID2, TR26, LJ1–LJ7. Adiados: CV2–CV8 (controle), ID3 + Copiar/Colar 2.0. Em refatoração: Teste de toque 2.0 (interface), perfis de controle por jogo de DOS, Copiar/Colar 2.0. Ajustes do RT9 no código (lateral só-ícones centrada, parênteses na 2ª linha, Disponível). Tudo vai num build único no fim.
- **19/12 ~13h — controle por jogo de DOS (pedido do Alan: "configurar o controle específico para os jogos em DOS, um a um"):**
  antes o `dos-roda` passava o CAMINHO do `controle.conf` da pasta como perfil, e o controle ignorava o ajuste do usuário para
  perfis com "/" (e os jogos de DOS não apareciam na tela de configuração). Agora cada jogo tem o perfil **`dos-<pasta>`**
  (pasta de Início/DOS em minúsculas, sem espaços): `dos-roda` chama `jogar dos-<pasta>`; o controle acha a pasta e lê, em
  ordem, padrao.conf do usuário → `dos.conf` do sistema (se houver) → `controle.conf` da pasta → ajuste do usuário
  `CONTROLES/dos-<pasta>.conf`. Liga/desliga por jogo: `controle_dos-<pasta>`. Tela de configuração (Controle 3.2): lista
  agrupada **Padrão → Emuladores (retroarch, stella) → Jogos → Jogos de DOS** (varre Início/DOS/*/ com jogo.ini ou
  controle.conf; nome do `NOME=`); em retrato a lateral some e o nome do jogo no alto vira seletor ("toque para trocar de
  jogo" → lista em tela cheia) — antes o painel de opções era cortado pela lateral em 480 px. Compatível com KEEN4/PRINCE/
  LEMMINGS (base = controle.conf da pasta, se houver) e com a lista do app DOSBox. REV: controle 6, dosbox 9, dos-keen1/
  dos-duke1/dos-cosmo1 3. Prévias: `$CLAUDE_JOB_DIR/tmp/cv-pais.png`, `cv-ret.png`, `cv-ret1.png`. Observação: em retrato o
  subtítulo de "Mostrar"/"Lado" fica sob a 1ª pílula (layout antigo de posições fixas).

### 19/12 — Copiar/Colar/Selecionar 2.0: `brisa-texto` (um daemon no lugar de dois)

**Antes (medido por SSH, só leitura, build `20261219-1209`):** dois processos residentes — `area-transf` (RSS 1,4 MB,
dormia no XFixes, 0 ticks) e `toque-longo` (RSS 2,6 MB, `poll` com prazo de 200 ms = **acordava 5×/s em repouso**,
~1 tick a cada 10 s). Dois mecanismos de menu (o `toque-longo` para apps de fora e o `est_mt` do `estacao.h`, com visual
e botões diferentes), Copiar dos apps nativos criando processo (`sh -c "area-transf --copia < /tmp/…"`), sem Recortar,
sem Selecionar palavra, sem aviso de cópia, sem estender a seleção, e o menu abria **com o dedo ainda na tela** (o
soltar caía no menu).

**Depois:** `package/brisa-texto` (C, ~34 KB) substitui os dois pacotes (removidos do `Config.in`/defconfig e do target
com `scripts/dirclean.sh area-transf toque-longo`; `area-transf` vira link para `brisa-texto` por compatibilidade):
- área de transferência: XFixes (sem polling), PRIMARY ↔ CLIPBOARD iguais, guarda o texto quando o dono fecha;
- gesto: `poll` **sem prazo** em repouso (só acorda com toque ou evento do X; prazo só com o dedo na tela ou com o aviso
  na tela); 0,7 s parado → anel (janela recortada com Shape, sem entrada) → arrastar estende a seleção no próprio app
  (o X continua recebendo o toque) → soltar → barra override-redirect acima do dedo com as ações válidas (tabela
  `TERMINAIS`/`NATIVOS`); toque fora fecha (grab do ponteiro só depois de soltar);
- teclas: Copiar Ctrl+C, Recortar Ctrl+X, Selecionar tudo Ctrl+A, Colar Shift+Insert (a mesma da tecla Colar dos
  teclados virtuais), Selecionar palavra = toque duplo, Mais… = botão 3;
- aviso "Copiado" (1,2 s) sempre que a CLIPBOARD muda de dono (qualquer app) ou um app nosso copia;
- `estacao.h`: `est_barra()` (barra comum, quebra em fileiras em retrato), `est_mt_*` com Recortar e visual igual ao
  universal, `est_copia_dp(dp, txt)` (propriedade na raiz + ClientMessage `_BRISA_TEXTO_COPIA`, **sem fork**), `est_cola`
  até 64 KB (quebra de linha vira espaço), `est_tr` (barra traduzida pelo `idioma.h`). Nomes antigos mantidos: nenhum
  app precisou mudar (Configurações: rótulo "Segurar o dedo" e `killall -HUP brisa-texto`);
- `.xinitrc` e `gira-tela` chamam `brisa-texto`. Catálogo `comum/idiomas/en.txt`: Recortar, Copiado, Selecionar palavra.
Testes CP1–CP12 no `docs/13`. Não foi para o tablet (instalação única no fim da rodada de testes).
- **19/12 13:52 — instalação única: tablet no build `20261219-1336`** (Teste de toque 2.0, controle 3.2 com perfis por jogo de DOS, Copiar/Colar 2.0 `brisa-texto` (2,6 MB; area-transf e toque-longo removidos), ajustes do RT9); 23 apps atualizados.
- **19/12 ~15h — Alan aprovou** o reteste do RT9 e o **Teste de toque 2.0 inteiro (TT1–TT16)**: correção das bordas (erro médio 9,2 → 5,6 px), retrato, Desfazer, trava do aperto (borda de baixo, rolagem, ajuste manual, multitoque). Pendentes só os adiados: CV2–CV14 e CP1–CP12 + ID3.
- **19/12 ~15h — Alan testou o Copiar/Colar 2.0:** copiar e colar funcionaram; **selecionar está ruim** (não se vê o que está sendo marcado). Frente "Selecionar 2.1" aberta: palavra no toque longo, alças nas pontas, lupa, seleção real nos campos nativos.

### 19/12 — Selecionar 2.1 (marcar o texto como no celular)

Pedido do Alan (teste do Copiar/Colar 2.0): copiar e colar funcionaram, mas "o selecionar está muito ruim … marcar o texto que está sendo selecionado".

**Diagnóstico (lendo o código e o tablet, só leitura):**
- O X recebe o toque pelo libinput (silead_ts, Calibration Matrix do SD; ABS_X 0–799). O toque emula o botão 1: no 2.0, segurar e arrastar selecionava pelo próprio app (xterm, leafpad, NetSurf realçam ao vivo), mas **o dedo cobria o ponto da seleção**, o começo ficava onde o dedo apertou (impreciso), a trava do aperto segura os primeiros px e, sem arrastar, nada ficava marcado (o "Selecionar palavra" era um 2º passo na barra).
- Nos nossos campos (estacao.h) só existia "tudo ou nada" (`est_mt.tudo`), com o realce do campo inteiro e a tela escurecida por baixo da barra.
- O XTest não consegue mexer no botão 1 enquanto o dedo está na tela (o botão já está apertado no ponteiro mestre; e a janela da alça ficaria com a pega implícita). Por isso as alças só funcionam com o **toque preso pelo brisa-texto** (EVIOCGRAB) depois que o dedo sobe.

**O que mudou (brisa-texto 2.1 + estacao.h):**
- Toque longo e soltar sem arrastar → **palavra** (toque duplo emulado) nos apps de texto (`TEXTO_APPS`: leafpad, NetSurf, terminais…); nos outros o toque duplo podia apertar um botão duas vezes, então lá sai só a barra com "Selecionar palavra" (que então põe as alças). Arrastar sem soltar → o app seleciona, com **lupa 2×** (XGetImage 84×36 a até 30 q/s, só durante o arrasto).
- Ao soltar: **pontas achadas por comparação** da janela do app antes (foto tirada no disparo, antes do anel) e depois (1ª/última fileira que mudou com largura ≥ 6 px) → **alças** (janelas em gota 44×30) e barra **acima da seleção** (sem "Selecionar palavra"; "Selecionar tudo" leva as alças ao texto todo).
- Com as alças: **EVIOCGRAB** no touch; o mapa bruto→tela usa a faixa do eixo + `libinput Calibration Matrix` + `Coordinate Transformation Matrix` (rotação) e é conferido com o ponteiro do X ao soltar (erro > 40 px → sem alças, só a barra como no 2.0; o erro vai para `/tmp/brisa-texto.log`). Alça → Shift+botão 1 (xterm: botão 3 = estender) pelo XTest; fora → tudo some e o toque é **repassado ao vivo** (apertar/arrastar/soltar) — o toque fora funciona normalmente; 60 s parado → solta.
- Campos nativos: seleção real `[ini, fim)` com realce, palavra no toque longo (separadores espaço `/ : . @ ? & = # , ;`), arrasto com lupa, alças (zonas 9010/9011), barra Copiar · Recortar · Colar · **Apagar** (9005) · Selecionar tudo acima do campo, sem escurecer a tela. API compatível (`est_mt.tudo` = há seleção); novas: `est_mt_liga`, `est_mt_campo`, `est_mt_aperta`, `est_mt_cola`. Ligadas em VPN Fortinet, Backup no NAS, Ponte, Arquivos e Configurações.
- Custo em repouso: igual (poll sem prazo); com as alças na tela, um prazo de 60 s. libXi passa a ser dependência do brisa-texto (já estava na imagem).
- Prévias: `docs/previas/selecionar-2.1/`. Testes CP13–CP27 no `docs/13`.
- **Build `20261219-1513`** (rc=0; rootfs 34,8 MB, dentro do limite): brisa-texto 2.1 (38 KB) + estacao.h com a seleção nos campos (VPN, Backup, Ponte, Arquivos, Configurações). **Ainda não publicado** (16/18 ficam com a sessão principal).
- **19/12 15:28 — tablet no build `20261219-1513`** (Selecionar 2.1: palavra no toque longo, alças, lupa, seleção por trecho nos campos nativos). Testes CP13–CP27.

### 19/12 (tarde) — Selecionar 2.2: seleção por teclado + teste automatizado (`brisa-texto-teste`)

- **Relato do Alan (2.1, build `20261219-1513`):** "não marca o texto selecionado … fica pulando para um texto maior".
  O log do daemon mostrava o mapa do toque certo (erro 2–3 px), então o problema era o jeito de estender.
- **Causa (código do GTK 2.24.33, `gtk_text_view_start_selection_drag`):** o 2.1 estendia com Shift+botão 1 na ponta
  da alça. Com o clique **dentro** da seleção o GTK move a ponta "mexida por último" (insert), não a que o dedo
  segura: puxar a alça do fim para dentro mexia o início → seleção pulando. Também no GTK 2.24 ←/→ sem Shift com
  seleção vão para a ponta dela (`cancel_selection`) e Shift+Ctrl+A / Ctrl+\ desmarcam sem mover o cursor.
- **2.2 (`package/brisa-texto/src/brisa-texto.c`):** editores GTK (`TECLAS_APPS`) por teclado: palavra = clique +
  Ctrl+→ Ctrl+← Ctrl+Shift+→ (2ª tentativa Ctrl+← Ctrl+Shift+→ quando o dedo estava no fim da palavra; nada realçou
  → toque duplo do 2.1); ao pegar a alça a seleção é refeita com a âncora do outro lado (← ou → + Shift×nº de letras
  do PRIMARY, até 4000); o arrasto manda só a diferença em Shift+setas e confere a ponta real pela tela a cada envio
  (as nossas janelas visíveis são tapadas com a "foto de antes" na comparação); passar do fim da linha desfaz e trava
  aquele sentido. Foco vai para a janela do app antes das teclas; `XSetErrorHandler` (janela que some no meio não
  derruba mais o daemon). xterm (botão 3) e NetSurf (2.1) sem mudança.
- **Teste automatizado `brisa-texto-teste`** (mesmo pacote, entra na imagem): touchscreen virtual pelo uinput com as
  faixas e propriedades do silead; o X o adota (udev + calibração), o teste lê as matrizes DELE e inverte o mapa;
  o daemon passa a ler esse dispositivo (`_BRISA_TEXTO_TOQUE` na raiz + ClientMessage `_BRISA_TEXTO_REABRE`; volta
  sozinho ao silead se o dispositivo sumir). Leafpad com texto conhecido (caixas das palavras achadas selecionando
  cada uma pelo teclado), xterm (caixas pela tinta) e uma janela nativa própria (classe `brisa-texto-teste`, em
  `NATIVOS`, publica seleção e caixas). Confere PRIMARY, realce na tela e alças/barra (janelas com nome
  "brisa-texto …"; a barra publica os botões em `_BRISA_TEXTO_BOTOES`). Relatório `/tmp/brisa-texto-teste.txt`.
- Não testado no notebook (sem Xvfb/leafpad; o XTest iria para a área de trabalho do Alan). Só compilação no host
  (gcc -Wall limpo). Rodar no tablet só com autorização (dirige a interface).

- **Build `20261219-1617`** (rc=0; rootfs 34,8 MB): brisa-texto 2.2 (47 KB) + brisa-texto-teste (51 KB). Não publicado (16/18 com a sessão principal).

- **19/12 (noite) — Theme Hospital pelo CorsixTH (frente nova, pedido do Alan):** pacote `buildroot-ext/package/corsixth` (CorsixTH
  **0.70.3**, MIT, tarball da tag no GitHub, sha256 `83bb4469…93b1ed8`) + receita `corsixth` (REV 1, Jogos, ícone = logo do CorsixTH).
  Decisões: **Lua 5.4** (LuaJIT no ARM 32 bits exige `gcc-multilib` no notebook — `sudo apt install gcc-multilib`, só com o Alan;
  seria a melhoria de desempenho nº 1, já que a lógica do jogo é toda em Lua); **sem vídeos** (o CorsixTH 0.70 usa `ch_layout`/
  `swr_alloc_set_opts2`, FFmpeg ≥ 5.1; o nosso é 4.4); **sem RtMidi** e **sem procurar atualização** (curl); música desligada no
  `config.txt` inicial (MIDI por software pesa no A8). O Lua 5.4 não muda o mpv (só reage a Lua 5.1/LuaJIT).
  **Toque:** patch `0001-toque-arrastar-o-mapa-com-um-dedo` (Lua, `game_ui.lua`: um toque que começa no mapa vira arrasto depois de
  14 px, com inércia; não vale com construir sala/pôr objeto/contratar abertos; dois dedos cancelam); pinça e arrasto de 2 dedos já
  são do CorsixTH (SDL2 com XInput2 multitoque); `prevent_edge_scrolling = true` (o ponteiro fica parado onde o dedo soltou e rolaria
  sem parar perto da borda), `capture_mouse = false`. **Pendente fora desta frente:** pôr `corsix-th` na lista NATIVOS do
  `brisa-texto` (segurar = botão direito, como nos outros jogos).
  **Lançador `jogo-hospital`:** procura DATA+LEVELS+QDATA (maiúsculas ou minúsculas) em `/mnt/cartao/Jogos/ThemeHospital`,
  `/root/Jogos/ThemeHospital`, `/mnt/sd/Jogos/ThemeHospital` (ou "Theme Hospital", uma pasta abaixo, ou `.iso`); sem os arquivos, cria
  a pasta e abre a tela nativa **`hospital-dados`** (estacao.h + idioma, catálogo `hospital`); com eles, grava o `config.txt` uma vez
  (800×480 tela cheia, pt_br/en pelo idioma do sistema, fonte DejaVu) e atualiza a pasta/idioma a cada abertura; fecha o teclado
  virtual; em retrato vira para paisagem durante o jogo e volta. Classe da janela `corsix-th` (`SDL_VIDEO_X11_WMCLASS`), também
  usada pela tela de dados (o `unico` acha os dois).
  Conferido no notebook: busca com os dados do NAS descompactados em tmp (achou a pasta e o caso "uma pasta abaixo"), `luac -p` do
  `game_ui.lua` com o patch, `patch --dry-run` na fonte limpa, prévias da tela (`docs/previas/theme-hospital/`). Nada de dados do
  jogo no projeto. Testes TH1–TH11 no `docs/13`.
- **19/12 noite — frentes de jogos abertas:** Theme Hospital (CorsixTH), Diablo (DevilutionX), Heroes 3 (VCMI). StarCraft/AoE inviáveis; RCT2 adiado (pesado, sem dados no NAS). Selecionar 2.2: teste automático (uinput) rodou no tablet, 1/16 passou; frente iterando.
- **19/12 (noite) — Heroes III pelo VCMI (frente aberta pelo Alan):** pacote `buildroot-ext/package/vcmi` (VCMI 1.7.5, GPL-2, sha256
  conferido; FuzzyLite do submódulo no commit `13b3122f` da tag, baixado como EXTRA_DOWNLOADS) + receita `vcmi` ("Heroes III", ícone do VCMI),
  lançador `jogo-heroes3` e tela nativa `heroes3-dados` (cópia adaptada do `hospital-dados`). Só o cliente (servidor embutido), sem launcher/editor
  Qt, sem vídeos, sem Lua/ERM, sem MMAI (onnxruntime) e Nullkiller2. Deps declaradas: boost (date_time, filesystem, locale, program_options,
  system, thread, atomic: o `dirclean.sh boost` antes do build, porque opção de pacote do Buildroot não recompila sozinha), minizip-zlib, tbb,
  libsquish, SDL2 (image, mixer, ttf). O boost vai para a loja (bib compartilhada com o `mpd` da Música). O libvcmi mora em `usr/lib/vcmi`
  (RPATH): link `usr/lib/libvcmi.so` para o `loja.py verificar` achar. Configuração inicial (settings.json na 1ª vez): 800×480 com escala
  automática (o VCMI exige 800×600 lógicos → ~80%), opengles2, 30 q/s, sem vsync, sem animação de terreno/objetos, toque nativo ligado,
  interface em português. Dados e jogos salvos em `Jogos/Heroes3/.vcmi` (XDG_DATA_HOME, no cartão).
  **Dados do Alan no NAS não servem:** (1) `1. Windows/9. Heroes…/` são duas cópias da **HD Edition** (RAR com ISO de 3,2 GB e um repack):
  o VCMI recusa a HD Edition (não tem os `H3ab_*.lod` do Armageddon's Blade; `launcher/firstLaunch`); (2) o CD de Mac (`Heroes3InstallDisc.toast`)
  é o **Complete** (tem os nomes `H3AB_BMP.LOD`), mas é HFS clássico (partição Apple a partir do bloco 37, o 7z não lê) com os dados dentro de um
  instalador **Installer VISE** (compressão proprietária, sem extrator livre confiável); o Play Disc está em StuffIt 5 (sem `unar` no notebook).
  Caminho viável: o **Heroes III Complete da GOG** (instalador Inno → `innoextract`, ou instalar num PC e copiar Data/Maps/Mp3). Testes H3-1…H3-7 no `docs/13`.
- **19/12 noite — diretriz do Alan (jogos com dados originais):** código, receitas, patches e lançadores no GitHub (`projetos/brisa-jogos/<id>/`, repo `brisa-jogos` privado), com LEIA-ME passo a passo (o que ter, quais arquivos, como copiar) e impressões de desempenho no A13; dados nunca.
- **19/12 noite — regra nova (Alan):** iterar ao vivo (programa compilado avulso, rodando de /tmp no tablet, sem sobrescrever o sistema) e gerar imagem só quando der certo. CLAUDE.md (Fluxo 1) atualizado.
- **19/12 22h — 1ª rodada do `brisa-texto-teste` no tablet (build 1617: 1/16; build 2208: 1/14).** Achados e correções
  (fonte atualizada, ainda não em imagem):
  - restos do anel/lupa entravam na comparação de tela (alças no lugar errado): a "foto de antes" agora é tirada
    depois do clique (sem anel); maior faixa contínua por fileira (cursor e restos soltos não contam); janelas sem
    `save_under` (o X devolvia pixels velhos ao mover a lupa);
  - a fila do evdev enchia durante o arrasto (medir na tela leva dezenas de ms) e o "soltou" se perdia → alça presa:
    teclas só com a fila vazia, `SYN_DROPPED` relê o estado, 1,5 s parado confere o BTN_TOUCH (soltar perdido);
  - depois do `_BRISA_TEXTO_REABRE` o daemon ficava sem toque aberto até o próximo evento do X: reabre na hora e,
    sem toque aberto, tenta de novo a cada 3 s;
  - teste: caixas das palavras pela maior faixa (o cursor no início do texto puxava tudo para x=8); xterm por pixels
    escuros. Caixas certas na 2ª rodada (ex.: beta 58–98, gama 108–148).
  **Build `logs/build-20261219-2223-vcmi.log` OK** (rc=0; `loja.py verificar` sem problemas; imagem 34,8 MB, sem vazamento): loja `vcmi 1.7.5-1`
  11,1 MB para baixar / 27,1 MB instalado + `bib-boost` 1,0 MB (16 arquivos) e as bibs SDL2 já existentes. `vcmiclient` 8,3 MB, `libvcmi.so` 8,5 MB
  (RUNPATH `/usr/lib/vcmi`), IAs 2,4 MB. Não publicado (16/18) nem testado no tablet: falta a cópia certa dos dados (Complete/SoD).
  Diretriz dos jogos: `projetos/brisa-jogos/vcmi/` (LEIA-ME.md com o passo a passo dos dados + cópias do pacote, receita, lançador e ícone).
  **Build:** o 1º (`logs/build-20261219-2211-corsixth.log`) passou sem o corsixth: o `Config.in` dependia de `BR2_USE_DYNAMIC_LIB`,
  símbolo que não existe nesta versão do Buildroot, e a opção sumia em silêncio (lição: conferir `grep CORSIXTH .config`).
  Corrigido; o corsixth entrou no build da frente VCMI (`logs/build-20261219-2223-vcmi.log`, rc=0): pacote **`corsixth 0.70.3-1`**
  (2,8 MB baixados, 12,6 MB instalados; leva lua 5.4 + lpeg + luafilesystem; bibliotecas sdl2/sdl2_mixer/flac/ogg/tremor já
  compartilhadas), `loja.py verificar` ok, **lua/lpeg/luafilesystem/corsixth fora da imagem** (`loja-excluir.txt`). Meu 2º build
  (`…-2233-corsixth-2.log`) falhou no **devilutionx** de outra frente (`/usr/lib/libSDL2_image.so` do notebook no link), não no
  corsixth. Dados do jogo no NAS (`Jogos/3. MS-Dos/DOScollection/Theme Hospital (1997)(Bullfrog Productions)(F).zip`): em
  inglês (lang-0.dat) e **sem `sound/data/SOUND-0.DAT`** (sem efeitos e locutor). LEIA-ME para o GitHub em
  `projetos/brisa-jogos/corsixth/` (+ `repos.conf.trecho`).
- **19–20/12 — StarCraft (Stratagus + Stargus) e Freeciv 3.2.7 (frente de jogos).** Pacotes `stratagus`/`stargus`/`freeciv` em
  `buildroot-ext/package/`, receitas `starcraft` e `freeciv` (Jogos), cópias + LEIA-ME em `projetos/brisa-jogos/{starcraft,freeciv}/`.
  - **Stratagus** (commit `f9e030b`): Lua 5.1 exata embutida (`BUILD_VENDORED_LUA`, toluapp do host compilado com HOSTCC; a lua do
    sistema é 5.4 por causa do CorsixTH); patch `0001` = **segurar 450 ms = botão direito** (arrastar > 12 px continua sendo
    arrasto; `BRISA_TOQUE_LONGO=0` desliga). Rolagem pela borda desligada no arquivo de início (`SetMouseScroll(false)`, o toque
    nas bordas é impreciso): o mapa anda pelo minimapa. Compilado: `stratagus` 3,4 MB (sem debug).
  - **Stargus** (`b6b90dc`): só scripts Lua + lançador; dados extraídos **no notebook** com o `startool` (host, `-DWITH_CASCLIB=OFF`,
    rodar da pasta do stargus por causa do `dataset/units.json`, `stardat.mpq` com link na pasta de destino). O notebook não tem
    ffmpeg: `wav2ogg.c` (libvorbis dos tarballs do `dl`) + ffmpeg falso (`projetos/brisa-jogos/starcraft/ferramentas/`); som
    589 MB em WAV → 67 MB em Ogg. Resultado: 2829 ok / 4 nok, ~130 MB (gráficos 20, sons 67, 38 mapas, 34 missões). **Dados
    proprietários: fora do projeto, da loja e do GitHub**; ficam no cartão (`/mnt/cartao/Jogos/StarCraft`). Sem dados, o
    lançador abre a tela nativa `starcraft-dados`.
  - **Freeciv 3.2.7** (cliente SDL2 + servidor; sem gtk/qt, sem ICU pelo patch `0001` (~30 MB a menos), `localeprefix` próprio para
    escapar do `LOCALE_PURGE`); patch `0002`: o meson do freeciv punha `''` em `cross_lib_path` quando o arquivo de cross não
    define a propriedade ("Search directory . is not an absolute path"). Compilado: `freeciv-sdl2` 1,2 MB, `freeciv-server` 1,8 MB,
    `libfreeciv.so` 2,1 MB (curl, sqlite, bz2, lzma, z).
  - **1º build (`logs/build-20261219-2242-starcraft-freeciv.log`) não levou os pacotes:** os `Config.in` dependiam de
    `BR2_USE_DYNAMIC_LIB` (não existe nesta versão; a mesma armadilha do CorsixTH) → trocado por `!BR2_STATIC_LIBS`; e o build caiu
    no **devilutionx** de outra frente. Antes do 2º build: compilação de teste isolada dos dois (fora da fila, ~1 GB, apagada).
  - Para o Alan: segurar o dedo = botão direito (mover/atacar); o "brisa-texto" precisa tratar o `stratagus` (excluir, senão a
    barra de texto aparece) e o `freeciv` (NATIVOS); os `.mo` do 7kaa em `/usr/share/locale` podem ser apagados pelo
    `LOCALE_PURGE` (frente do 7kaa). Testes SC1–SC8 e FC1–FC6 no `docs/13`.
- **19–20/12 (noite) — Diablo pelo DevilutionX (frente Diablo):** pacote `buildroot-ext/package/devilutionx` (DevilutionX 1.5.5, tarball `devilutionx-src.tar.xz` oficial, sha256 `dfe7894d…de6a`, licença *Sustainable Use License 1.0*; só um jogador, `NONET`, sem LTO, bibliotecas do sistema SDL2/SDL2_image/fmt/zlib/bzip2, nada baixado no build) + receita `devilutionx` (Jogos, ícone do DevilutionX CC BY 4.0) + lançador `jogo-diablo` (procura `DIABDAT.MPQ` em `/mnt/cartao/Jogos/Diablo`, Início e `/mnt/sd/Jogos`; escreve `diablo.ini` 800×480 sem ampliação, áudio 22 kHz, sem vídeo de abertura, idioma do sistema; fecha o teclado e volta a paisagem) + tela nativa `diablo-dados` (prévias em `docs/previas/diablo/`). Build `logs/build-diablo-b-20261219-2343.log` rc=0, imagem sem crescer; pacote da loja `devilutionx 1.5.5-1` (6,5 MB baixados, 8,2 MB instalados, + bib-fmt, bib-sdl2, bib-sdl2_image). Dois tropeços: (1) `depends on BR2_USE_DYNAMIC_LIB` não existe neste Buildroot → pacote nunca ligava; trocado por `!BR2_STATIC_LIBS`; (2) o `sdl2_image-config.cmake` do staging (SDL2_image 2.8, autotools) tem `libdir "/usr/lib"` **absoluto** → o devilutionx linkou o `/usr/lib/libSDL2_image.so` do notebook e quebrou o build `2233-corsixth-2` das outras frentes; o `.mk` tira o `find_package(SDL2_image CONFIG)` do finder do DevilutionX (vai pelo pkg-config do staging). Conferido com `readelf -d`: só sonames, sem RPATH. **Dados:** os do Alan saíram do NAS (só leitura): `DIABDAT.MPQ` (517 MB, md5 `011bc6518e6166206231080a4440b373`) do CD híbrido PC/Mac `Diablo_CD.toast_.sit` (StuffIt 5, aberto com o `unar` dos .deb oficiais extraídos sem instalar) e os 4 MPQ do Hellfire do `HELLFIRE.toast_.zip`; ficaram fora do projeto, no tmp do job, para a sessão principal copiar a `/mnt/cartao/Jogos/Diablo`. **Pendente:** o `brisa-texto` (toque longo) precisa ignorar a janela `devilutionx`: segurar o direcional do controle virtual por 0,7 s abriria a barra/botão 3 (teste DI6). Projeto para o GitHub: `projetos/brisa-jogos/devilutionx/` (LEIA-ME PT-BR + inglês). Testes DI1–DI9 no `docs/13`.
- **20/12 madrugada — Dune II (OpenDUNE) e Seven Kingdoms (7kaa) na loja** (build `logs/build-20261220-d2sk-6.log`; não publicados no tablet):
  - **Dune II:** OpenDUNE commit `5b3905d` (GPL-2), pacote `opendune` + tela nativa `dune2-dados` (adaptada do `hospital-dados`), patch 0001 (tela cheia
    `FULLSCREEN_DESKTOP`: o X só tem 800x480), 30 q/s, sem música (MIDI). Dados do Alan: `Dune II … (1993)(Avalon Interactive).zip` = **1.07 US**, abriu no
    notebook (OpenDUNE nativo, SDL offscreen, ~82 MB RSS x86-64); o zip de 1992 (`english.pak` 50 KB) é 1.0 e não serve; o da Westwood traz só o instalador
    (`hdinst.exe` + `dune2.rnc`). Dados preparados (sem o treinador `trnr.*`) em `$CLAUDE_JOB_DIR/tmp/Dune2` (7,2 MB) para copiar a `/mnt/cartao/Jogos/Dune2`.
    Configure próprio do OpenDUNE: `--host` exige `<triplet>-gcc` no PATH (o toolchain só tem `arm-linux-gcc`) → usar só `--cc-host`; ele liga o SDL2_image
    sozinho pelo pkg-config (declarado como dependência).
  - **Seven Kingdoms:** 7kaa 2.15.5 (código e dados GPL-2), pacote `seven-kingdoms` (43 MB baixados, 104 MB instalados), OpenAL, sem multijogador (exige
    FPU x87). Patch 0001 (`SK_TOQUE=1`): tocar = clique, arrastar = caixa, **segurar 0,55 s = botão direito**, descarta o direito do toque longo do sistema
    com o dedo na tela. Tradução pt_BR (parcial, 590/1634): a imagem só tem o locale C.UTF-8 e o gettext do glibc **ignora o `LANGUAGE` com C/C.UTF-8**
    (conferido no notebook) → o pacote gera com o `host-localedef` C.UTF-8 + LC_MESSAGES do pt_BR em `/usr/share/7kaa/locales` (`LOCPATH`, 0,4 MB); os
    `.mo` ficam em `/usr/share/7kaa/locale` (`SKLOCALE`) porque o *locale purge* apaga `/usr/share/locale/pt_BR`.
  - **Armadilhas novas:** (1) `BR2_USE_DYNAMIC_LIB` **não existe** neste Buildroot: `depends on` nele nunca liga o pacote (build passa, loja gera pacote
    vazio "0-1" com "já faz parte da imagem") → usar `!BR2_STATIC_LIBS` (o `devilutionx` tinha o mesmo); (2) frentes paralelas **não podem tirar receitas** da
    pasta durante o build das outras: os arquivos do pacote ficam no target sem receita e o `loja.py verificar` aborta tudo ("IMAGEM (freeciv) precisa de
    libSDL2… que foi para a loja").
  - Projeto: `projetos/brisa-jogos/opendune/` e `projetos/brisa-jogos/seven-kingdoms/` (LEIA-ME PT-BR + resumo em inglês). Testes D2-1…D2-8 e SK1…SK8 no `docs/13`.
    Pendente: `opendune` e `7kaa` na lista NATIVOS do `brisa-texto` (para o toque longo não abrir a barra de copiar/colar dentro dos jogos).
  - **Builds (20/12):** `-2` caiu na instalação do stratagus (o CMake transforma `-DGAMEDIR=bin` de PATH em absoluto relativo à
    pasta de build → arquivos em `target/home/usuario/...`; corrigido para `/usr/bin` e a árvore errada apagada do target); `-3`
    compilou os meus, mas o `verificar` barrou opendune/seven-kingdoms (receitas de outra frente entraram no meio do build);
    **`logs/build-20261220-0058-starcraft-freeciv-4.log` e `…-0117-…-5.log`: rc=0**, `verificar` ok, imagem **34,96 MB** (sem
    vazamento). Loja: **`starcraft f9e030b2-1`** 1,6 MB baixados / 4,1 MB instalados (stratagus + stargus + `starcraft-dados`);
    **`freeciv 3.2.7-1`** 11,3 MB / 16,3 MB (era 23,1 / 40,2: saíram as fontes CJK do tema, 25 MB, e os modpacks/ruledit sem uso).
    Não publicado (16/18) nem testado no tablet. Lição: meu wrapper tirava as receitas quando o build falhava → arquivos no target
    sem receita derrubavam o `verificar` dos outros; agora as receitas ficam no lugar e o wrapper só roda o `03`.
  - **Build `logs/build-20261220-0143-starcraft-freeciv-6.log` (rc=0, imagem 34,96 MB):** o meson do Freeciv instalava os `.mo` em
    `/usr/share/locale` (o `LOCALE_PURGE` apagava o pt_BR), mas o binário procura em `LOCALEDIR=/usr/share/freeciv/share/locale` →
    o hook agora move `freeciv-core`/`freeciv-nations` de pt_BR e pt para lá (conferido no pacote da loja) e descarta os outros
    idiomas. Receita `starcraft` com `DESENVOLVEDOR` certo (Stratagus/Stargus, não Blizzard).
- **20/12 ~02h — frentes de jogos concluídas (build):** Theme Hospital (corsixth 0.70.3), Diablo/Hellfire (devilutionx 1.5.5), Heroes 3 (vcmi 1.7.5; faltam dados GOG Complete), Dune II (opendune), Seven Kingdoms (7kaa 2.15.5, dados livres), StarCraft (stratagus+stargus), Freeciv 3.2.7. Dados preparados (proprietários, fora do projeto) em `~/build/ainol-a13/dados-jogos/` (Diablo 661 MB, Dune2 7 MB, StarCraft 130 MB) para copiar a /mnt/cartao/Jogos/ quando a rede notebook→tablet voltar (cabo do notebook desligado desde ~23h).
- **20/12 07:26 — rede notebook→tablet de volta.** Não era cabo (o notebook usa a Wi-Fi "MinhaRede", mesma rede em 2,4/5 GHz): o ARP do notebook para o tablet tinha ficado FAILED desde a reconexão das 23:04; o tablet via o MAC do notebook. Voltou depois de um ping do tablet para o notebook (pelo console USB) — se repetir, pingar o notebook a partir do tablet pelo /dev/ttyACM0.
- **20/12 ~07:45 — Heroes 3: dados GOG do Alan** (`Jogos/1. Windows/Heroes of Might and Magic 3: Complete/`, setup 4.0 (3.2) 77075): extraídos com innoextract avulso (sem instalar) → `~/build/ainol-a13/dados-jogos/Heroes3` (Data 260 MB, Maps 5 MB, Mp3 76 MB; vídeos descartados — VCMI sem vídeo). CD do Mac reconferido: Play Disc só tem Heroes3.snd/heroes3.vid; o Install Disc guarda tudo num Installer VISE (SVCT) sem extrator livre → inviável. Link GOG no LEIA-ME do vcmi.
- **20/12 — página inicial repaginada (GitHub):** banner próprio (`docs/imagens/banner.png`/.en/.svg, gerado com pycairo por `$CLAUDE_JOB_DIR/tmp/pagina/banner.py`), selos, "Em números", galeria 3×2 + telas extras (retrato, teclados), "Novidades 19–20/12" e tabela dos 7 jogos com motores livres no README do brisa-os (pt/en, `scripts/github/README-brisa-os*.md`) e no perfil da organização (`scripts/github/README-perfil-org.md`, repositórios .github e .github-private). Publicado: brisa-os 4fbdd4f, .github d01ce12, .github-private e2ec2e6.
- **20/12 — DIRETRIZ BÁSICA nova (Alan): testes automatizados antes do teste humano** (≥ 90% passando, sem travar, retrato e paisagem). CLAUDE.md (Regras), docs/10 §5b, memória.
- **20/12 — Brisa Impérios:** documento de projeto `docs/29` (RTS original, arte do 0 A.D. renderizada, toque, metas de desempenho, testes automatizados, fases); Alan propôs servidor próprio (§12).
- **20/12 — Brisa Impérios: decisões do Alan:** nome mantido, código GPL-3, Atenienses e Romanos na fase 1, sem multijogador na v1.
- **20/12 08:20 — candidata BETA 0.8 no tablet (build `20261220-0807`)** + 7 jogos instalados pela loja e dados copiados. Loja: 37/130 pacotes do NAS com SHA ≠ catálogo (bib-sdl2, bib-flac, ffmpeg…) → apagados e reempacotados; `scripts/verifica-loja.py` criado; o tablet precisou de `lojactl atualizar`. Brisa Monitor 0.2 aberto (NetBox como inventário, 4 grupos, WOL, modo painel).
- **20/12 08:45 — Brisa Impérios Fase 0 (linha de arte) concluída:**
  - **Servidor:** Blender 4.5.18 LTS e 0 A.D. 0.28.0 no servidor do projeto, com hash conferido.
  - **Leitor próprio do 0 A.D.:** `.pmd`/`.psa`/actors, porque o pacote não traz `.dae`.
  - **Renders:** aldeã, hoplita, casa (fundação, 50% e pronta), 2 árvores e 6 terrenos; 8 direções e máscara da cor do jogador.
  - **Atlas e cena de prova:** atlas 1×/2×, cena de 800×480 e GIF da aldeã.
  - **Conferências:** 67/67 OK.
  - **Projeção por civilização:** ~3.100 quadros, ~20 min de render, ~4,5 MB.
  - **Onde está:** `projetos/brisa-imperios/`; detalhes no `docs/29` §13.

### 20/12 — Brisa Monitor 0.2 (NetBox, 4 grupos, Proxmox, painel) — teste automático 38/38
- **Pedido do Alan:**
  - usar o inventário NetBox;
  - separar físicos, rede, Linux e Windows;
  - acompanhar a saúde e detectar quedas;
  - WOL nos físicos;
  - painel em tela cheia que não apaga no carregador;
  - agente só se não houver outro jeito.
- **Feito:**
  - importação pela API do NetBox (4 consultas, com paginação);
  - leitor de JSON próprio (`json-mini.h`, sem biblioteca nova);
  - classificação por papel, plataforma, etiqueta, nome e portas;
  - saúde pela API do Proxmox (`cluster/resources`, 1 chamada/host/60 s; VM parada = "desligada", sem alarme);
  - "atenção" por limites; problemas sempre no começo;
  - WOL com MAC da interface do IP principal e broadcast dirigido calculado do prefixo;
  - modo painel (tela cheia, escuro, páginas girando, SIGUSR1 ao `standby-tela` só com carregador).
  - Detalhes no `docs/26` §9.
- **Sem agente:** o Proxmox cobre CPU/RAM/estado das VMs Linux e Windows; disco por dentro só no Linux (SSH).
- **Segredos:** tokens em `/mnt/sd/monitor/{netbox,proxmox}.conf` (root 600), passados ao curl por `-K` com arquivo
  temporário apagado. O `.env` do projeto de inventário **não foi lido**.
- **Rede (medido 20/12):**
  - o notebook alcança o NetBox (`192.168.10.61`, API 4.6) e o pve1:8006;
  - o tablet não alcança nenhum dos dois, e o ping a 192.168.10.x falha.
  - Regras propostas no `docs/26` §9.7 (decisão do Alan).
- **Teste automático `monitor-teste`:**
  - 38/38 (100%) no tablet, binário em `/tmp`, ~30 s;
  - 1º erro achado pelo próprio teste: a área de teste em `/tmp/monitor-teste` apagava o script com o mesmo nome →
    `/tmp/monitor-teste.d`.
  - App real aberto pela RAM com dados de teste: abas, contadores e cartões ok; Painel 800×480 sem a barra; Sair volta
    a 792×414.
- **Pacote:**
  - `brisa-monitor` 0.2 instala `monitor` + `monitor-teste`;
  - receita REV 3 com descrição nova;
  - prévias em `docs/imagens/monitor-0.2*.png`.
  - Falta: os passos do Alan (tokens + FortiGate) para o MO8–MO15.
- **Build (20/12, 09:04):** `03` com flock OK (sem estouro de tamanho). Pacote `brisa-monitor-0.2-3.tar.gz` (46 KB, `monitor` + `monitor-teste`) em `loja/`; `verifica-loja.py` 0 ruins de 130. **Não publicado** no GitHub nem instalado no tablet pela loja (o tablet só rodou o binário em /tmp).
- **20/12 09:10 — Theme Hospital no tablet:** 1ª abertura quebrou (CorsixTH `app.lua:589 findMusicDir → lfs.dir('')`, depois cascata 'ui' nil); 2ª abertura chegou ao menu em PT com aviso de arquivos corrompidos (SMK de 1 kB na cópia DOS do NAS; vídeos desligados → cosmético). Aberta a frente de **testes automatizados dos 7 jogos** (`jogos-teste`: 1º e 2º início, tempo, captura, toque virtual, RAM/CPU, sem core). Monitor 0.2 compilado (38/38 no teste automático).
- **20/12 — Brisa Impérios:** Alan aprovou a Fase 0 (32 px no 1× + zoom 2×); **Fase 1 (protótipo jogável) aberta**. Testes no tablet entre frentes coordenados por `flock /tmp/tablet-teste.lock`.
- **20/12 — ideia guardada (Alan): Quake** (docs/28).
- **20/12 (manhã) — teste automatizado dos 7 jogos (`jogos-teste`).** Ferramentas em `scripts/testes/jogos/` (`toque-virtual.c`:
  dedo pelo uinput com conferência do ponteiro e releitura da calibração do udev; `tela-foto.c`: foto pelo X **sem o flash** do
  `captura`, com % de cor dominante e diferença para uma foto de referência; `jogos-teste`: roteiro BusyBox) e executor
  `scripts/jogos-teste.sh` (compila, copia para `/tmp/jogos-teste-bin`, `SOBREPOE=` para lançadores/binários de teste no PATH,
  roda sob `flock /tmp/tablet-teste.lock`, traz `logs/jogos-teste-*/`). Achados:
  - **Theme Hospital:** o erro do Alan só aparece com o diretório atual `/` (o do lançador); rodado do SSH (`/root`) passava. Causa:
    `findMusicDir(lfs.currentdir())` → `"/"` sem a barra final = `lfs.dir("")`. Correção: `cd "$C"` no `jogo-hospital`. Patch
    `corsixth/0002`: com `movies = false` não acusa os `.SMK` de 1 kB das cópias sem vídeo. Sem `Sound-0.dat` na cópia do NAS: aviso conhecido.
  - **Dune II:** 1ª abertura com introdução obrigatória (~3 min) até existir o `ONETIME.DAT` no `savedir` → o lançador cria.
  - **Seven Kingdoms:** menu parado a 83% de CPU (laços sem pausa) → patch `0002` (flip a 30 q/s + `SDL_Delay(2)`): 45%.
  - **Freeciv:** não abria ("executar como superusuário") → `FREECIV_CFLAGS += -DALWAYS_ROOT`; 1º início em janela decorada
    (a migração das opções do cliente sdl desfazia o `--fullscreen`) → patch `0003`.
  - **StarCraft:** `gcn::Exception` / tela preta: o menu do Stargus usa `videos/mainmenu/*.gif`, e a extração de 19/12 foi sem
    `--video`. Refeita no notebook (startool + ffmpeg baixado sem sudo em `$JOB/tmp/ff` + `convert-ffmpeg` no lugar do
    ImageMagick, sem os `.ogv`): 12 MB copiados para `/mnt/cartao/Jogos/StarCraft`. Lançador e tela de dados exigem `videos/`.
  - **Heroes III:** ok; sem música (SDL2_mixer do Buildroot com `--disable-music-mp3`) — pendente de decisão (dr_mp3 embutido, ~60 KB).
  - CPU no menu (medido 10 s): CorsixTH 85%, DevilutionX 85%, VCMI 87%, Stratagus 92% (99% de quadros lentos), Freeciv 37%,
    7kaa 45%, OpenDUNE 10%. RAM: 16–65 MB; memória disponível nunca abaixo de 280 MB.
  - Resultado: 6 jogos 18/18 ao vivo; StarCraft 14/18 só por critério do teste (menu animado, mensagens benignas), ajustado.

- **20/12 — Brisa Impérios, Fase 1 (protótipo) no tablet, de /tmp:**
  - Resultados: simulação 31/31, toque 24/24 (100%) e bench 60 s.
  - Medidas: 41–62 q/s jogando, 36 q/s com a câmera sempre andando, RSS 16 MB, 40 MB de texturas, CPU 70%.
  - Achados:
    - o awk do BusyBox não tem `^` ("Math support is not compiled in");
    - um `cat binário | ssh` encadeado depois de outro `ssh` chegou vazio: conferir md5 no tablet;
    - o terreno desenhado a cada quadro custava 49 ms; com textura cache caiu para 14 ms.
  - Detalhes: `docs/29` §14.
- **20/12 10:18 — build com as correções dos jogos** (`03` sob flock, dirclean de seven-kingdoms/freeciv/corsixth/stargus,
  sem estouro de tamanho); receitas REV 2 (corsixth, opendune, seven-kingdoms, freeciv, starcraft); `verifica-loja.py` 0 ruins
  de 130; tablet: `lojactl atualizar && atualizar-todos` = 6 apps (os 5 jogos + Brisa Monitor 0.2, que já estava no catálogo).
  **Reteste com os pacotes instalados** (`logs/jogos-teste-20261220-1039`): 6 jogos 18/18, Theme Hospital 17/18 (o toque de
  90 ms em "Próxima dica" não pegou 1 vez; com 250 ms 18/18 → conhecido, JT8 para o Alan). **Renderizador** (pedido do Alan,
  `/proc/<pid>/maps`): **todos os 7 pela GPU** (lima via sun4i-drm); a CPU alta de CorsixTH/DevilutionX/VCMI/Stratagus no menu
  é do próprio laço dos jogos, não de desenho em software.
- **20/12 ~11h — retorno do Alan (dedo):** Diablo ✅ perfeito (só controle virtual sobre o painel: Missões/Personagem inacessíveis); Theme Hospital ❌ zoom afastado deixa o jogo a 92% CPU ("trava"), objeto preso ao dedo e arrasto vira zoom (soltar perdido → dedo-fantasma); Heroes 3 ❌ fechou ao carregar o mapa (SIGABRT na thread runNetwork, core 1220-110005); Dune II ✅ perfeito, com som. Ideia do Alan: VCMI cliente-servidor com o vcmiserver no SERVIDOR-CASA.
- **20/12 11:07 — Brisa Impérios, Fase 2 (jogo mínimo) no tablet, de /tmp** (`roda.sh` sob `flock /tmp/tablet-teste.lock`):
  - 1ª rodada:
    - simulação 46/46;
    - toque 30/34 (88%);
    - 27,6 q/s no início e 20 q/s sem tocar, com 27% de CPU (na Fase 1 eram 72%);
    - RSS 26 MB;
    - bench 24,4 q/s; com 100 unidades lutando, 21,0 q/s;
    - 110 unidades: 0,37 ms por passo de simulação.
  - Achados:
    - **CPU de 94% em pausa** vinha da thread de áudio, que fazia underrun no ALSA com buffer de 1024; com 2048, o jogo pausado
      fica em ~1% de CPU, com ou sem som;
    - a arte 2× leva 6,6 s para carregar (síncrono) e ocupava 110 MB de texturas, porque as faixas por animação deixavam
      50% de vazio. O reempacotamento em prateleiras (`exporta.py`) desceu o 2× de 20,9 para 14,9 Mpx;
    - o lock do tablet ficou preso duas vezes por processos que herdaram o fd do `flock`: primeiro o `jogo-diablo`/`devilutionx`
      da outra frente; depois, duas instâncias `imperios.n --pausa` da minha medição, que **não fecharam com SIGTERM em pausa**
      (mortas com `kill -9`). Regra: medição avulsa termina com `kill`, espera 1 s e `kill -9`; jogo aberto sob `flock` fecha o fd
      antes (`exec 3>&-`). Pendente: o Impérios pausado precisa sair com SIGTERM;
    - tablet no escritório (Wi-Fi fraco): rodada no tablet desacoplada do SSH (`setsid nohup sh -c "flock … roda.sh > log; echo FIM > .fim"`),
      e o relatório é lido depois;
    - a IA × IA fechava só 3 de 12 partidas em 30 min. Com ondas maiores, aríetes direto no centro, até 4 quartéis,
      rebalanceamento de aldeãs a cada 5 s e "vai com tudo" com 1,5× de vantagem, fecha 8 de 12 (Atenas 9 × Roma 3).
      O teste voltou a exigir conquista (≥ 8 de 12).
  - Atalho do Alan: `sh /tmp/imperios/jogar` (Terminal), Fase 2. Detalhes em `docs/29` §15.
- **20/12 11h–12h — Theme Hospital (zoom e toque), Heroes III (aborto), MP3, Diablo (controle):**
  - **TH, zoom afastado:** medido no tablet com o hospital cheio (nível 1, 60 s em velocidade máxima; gancho
    `scripts/testes/jogos/corsix-mede.lua`), em passos por segundo do laço do jogo: 13,6 com zoom 1,75; 7–8 com 0,6; 5,1 com 0,5.
    Nenhum zoom chega a 15 passos/s, e afastar derruba tudo (o mapa inteiro fica em ~0,21). Patch **0003**: o zoom não
    afasta além de 1.
  - **TH, "objeto preso" e "arrastar dá zoom":** o SDL faz o mouse do toque seguindo um único dedo. Se o soltar desse dedo se
    perde, o botão fica apertado para sempre: o objeto, que só é posto no mouseUp, fica no cursor, e nenhum toque clica.
    O dedo-fantasma transforma todo arrasto em pinça, e o limiar do CorsixTH é 0,002 (~1,6 px).
    Patch **0004**:
    - o toque vira mouse no C (`SDL_HINT_TOUCH_MOUSE_EVENTS=0`); um dedo parado há mais de 1,5 s, que desceu há mais de
      3 s, é descartado quando outro desce;
    - a pinça só vale com 2 dedos reais e ~30 px de abertura;
    - o soltar depois de 2 dedos não clica;
    - **dois dedos tocados e soltos logo = cancelar** (tira o objeto ou o funcionário do cursor; sem nada pendente, Esc);
    - sem zoom pela pinça ao pôr objeto ou funcionário ou ao construir sala.
    Teste dentro do jogo: `corsixth-dentro.sh`, com o gancho `corsix-toque.lua` e `toque-virtual` com vários dedos
    (`D/M/U slot`, `F` = 2 dedos). Passos: zoom_minimo, pinca, deriva de 20 px, fantasma, cancelar e por_objeto.
  - **Heroes III fechava ao terminar de carregar o mapa** (core `runNetwork` SIGABRT, 10:21 e 11:00): o VCMI 1.7 tem o
    **Nullkiller2** como IA de aventura padrão, mas o pacote sai com `ENABLE_NULLKILLER2_AI=OFF`, então vinha
    "Cannot open dynamic library libNullkiller2.so" e depois "Disaster happened". Correções:
    - `vcmi.mk` troca o padrão do schema para Nullkiller (o build falha se sobrar Nullkiller2);
    - o `jogo-heroes3` corrige configs antigas;
    - vcmi REV 2.
    As IAs (aventura e batalha) rodam no processo do cliente (`client/Client.cpp`); o servidor é uma thread `runServer`
    no próprio vcmiclient. Rede: TCP 3030. Teste novo: `vcmi-dentro.sh` (`--testmap "MAPS/good to go"`, com 3 turnos de
    IA, IAs carregadas, música RUNNING e sem core).
  - **SDL2_mixer com MP3** (dr_mp3 embutido, sem libmad/mpg123): `external.mk` acrescenta
    `--enable-music-mp3 --enable-music-mp3-drmp3`. A lib foi de 223 para 256 KB, só na bib da Loja; a imagem ficou em 33,34 MiB.
  - **Trava do tablet presa:** um jogo lançado em segundo plano dentro do `flock` herda o fd e segura a trava enquanto roda
    (aconteceu com o meu Diablo e com o `imperios.n`). O `jogos-teste` e os `*-dentro.sh` lançam com `3>&- … 9>&-`.
  - **Diablo, controle sobre o painel:** print `logs/diablo-controle/d6.png`. Já existe um painel do controle virtual no
    canto superior direito (Personagem/Missões/Inventário/Mapa). Proposta: direcional e botões acima do painel (640×128),
    um pouco menores; patch só como proposta (`projetos/brisa-jogos/devilutionx/proposta-controle-acima-do-painel.patch`),
    binário de teste rodado de /tmp e print `logs/diablo-controle/d-proposta.png`. Aguarda o Alan.
  - Build 11:20 OK, `verifica-loja` com 0 ruins de 130.
  - Wi-Fi do escritório mais fraco: o `jogos-teste.sh` agora faz retentativas e confere o md5 das cópias.
- **20/12 12:14:45 — GPU do tablet travada (lima pp0)**:
  - **Sintoma:** o dmesg mostra `pp0 job timeout` / `pp0 bus stop timeout` a cada 10 s (320 vezes até 13:09), começando em
    uptime 14058 s, com outra frente sob a trava de testes.
  - **Efeito:**
    - a rodada 3 do Impérios (12:16) abriu o jogo, mas o 1º `Present` nunca voltou: o jogo não publicou o estado;
    - a `captura` ficou presa em `do_sys_poll` (`XGetImage`), porque o X/glamor também esperava a GPU;
    - o teste de toque, sem prazo, seguiu às cegas e segurou a fila por 35 min, até o coordenador matar os processos.
      O shell `teste-toque.sh` e a `captura` sobraram e foram mortos depois.
  - **Lições:**
    - todo passo de teste no tablet tem prazo: `flock … timeout 2700 sh roda.sh`, `timeout` por passo e captura com 15 s;
    - teste que não vê o estado do jogo em 20 s aborta e anota o `wchan` das threads;
    - antes de cada rodada, conferir a GPU: a contagem de `job timeout` no dmesg não pode subir em 12 s (o `roda.sh` do
      Impérios aborta com código 4).
  - O lima não se recuperou sozinho. Recuperar (reboot) é decisão do Alan e do coordenador.
- **20/12 12:14 — GPU lima travou** (pp0 job timeout) no fim da rodada jogos-teste (Freeciv); X congelado, fila parada ~50 min. Premissa nova do Alan: >15 min avisa, >30 min reinicia + análise; `scripts/vigia-frentes.sh`, `docs/30-aprendizado.md`.
- **20/12 12:24–14:00 — Diablo (patch 0001), Loja, reteste e GPU:**
  - O Alan aprovou a proposta do controle: `devilutionx/0001-controle-acima-do-painel.patch`, REV 2. Build 12:24 OK,
    verifica-loja com 0 ruins de 130, Loja atualizada no tablet (FIM 0). O save do Alan (`~/.local/share/diasurgical/devilution/single_0.sv`,
    herói Cathan) está intacto, com cópia em `/mnt/sd/backup-diablo-20261220`.
  - Rodada `jogos-teste-20261220-1154` (válida, terminou às 12:11):
    - Heroes dentro do mapa: 23/23 (mapa, 3 turnos de IA, música RUNNING, sem core);
    - Diablo, Dune, 7K, StarCraft e Freeciv: 18/18;
    - TH dentro do jogo falhou: o script abria o jogo com o diretório atual "/", com a mesma queda do lançador antigo.
      Corrigido; falta retestar.
  - GPU travou às 12:14 (fim dessa rodada) e às 13:52 (teste de telas do Impérios). Ver `docs/30`. Mudanças no
    `jogos-teste`:
    - GPU conferida antes e depois de cada jogo;
    - fechamento pela janela → SIGTERM → SIGKILL; o Freeciv fecha por SIGTERM, porque pela janela sai com X BadWindow;
    - tela acesa e frequência da CPU registrada.
  - Freeciv com 4 abrir/fechar controlados (`jogos-teste-20261220-1347`, 13:47–13:49): nenhum erro da lima.
  - O reteste de TH, Heroes e Diablo das 13:58 foi inválido (depois do travamento) e foi interrompido. Refazer depois
    do reboot.

### 20/12 13:47–13:58 — Brisa Impérios, rodada 5 (CPU a 1008 MHz) e GPU travada às 13:52:48
- **Resultados:**
  - simulação 52/52: 0,19 ms/passo; 110 unidades lutando a 0,33 ms; 8 de 12 partidas IA×IA fechadas por conquista;
  - abertura: 7614 ms, RAM +1,3 MB, CPU 69%, pulada com um toque em 1,9 s; 22 quadros gravados → `projetos/brisa-imperios/midia/abertura.gif`.
- **Toque, 29/35:**
  - o 1º q/s deu 19,9 (limite);
  - o "Menu" se perdeu porque o menu de ordens ficou aberto (o toque fora dele só fechava o menu);
  - a aldeã tocada era vizinha de um hoplita: o toque caiu no hoplita.
- **Correções:**
  - toque fora do menu de ordens executa o botão da barra;
  - o teste escolhe uma aldeã isolada. Achado lateral: awk com contador não inicializado (`docs/30`).
- **GPU:** travou às 13:52:48 com `ppmmu0 page fault … read` e depois job timeouts. Foi no segundo em que a tela de nome abriu
  o teclado do sistema (dock → resize da janela GL em tela cheia). Os benches foram abortados (rc 137).
- **Correção:** o Impérios ganhou teclado próprio na tela de nome (sem janela externa nem resize). O teste digita
  "José Conceição" tocando as teclas do jogo.
- **Pendências:**
  - o tablet precisa de reboot (pedido ao coordenador);
  - depois, a rodada 6.

### 20/12 14:30–15:30 — Brisa Impérios: causa dos travamentos da GPU e rodadas 6–8
- **GPU (lima, ppmmu page fault):** reproduzida isolada pelo `estresse-gpu.sh` (abre, 2–5 s, SIGTERM).
  - modo antigo: travou na 2ª volta e, no controle, na 7ª;
  - com a saída GL em ordem (glFinish, liberar texturas, renderizador e janela, `_exit` com `alarm`) e a fila de lixo de
    texturas: 30/30 sem travar.
  - Causa: o `_exit` direto depois de desenhar, que entrou na rodada 4. Detalhes e regra em `docs/30`.
- **Rodadas 6–8:** nenhum travamento. A rodada 8 deu simulação 53/53, toque 35/35 e telas 24/25 (a falha é de tempo do
  teste, já corrigida). Bench 25,0 e 21,1 q/s. Números completos no `docs/29` §16.
- **Também:**
  - pontuação nova (vitória vazia 200 em vez de 1099);
  - teclado próprio na tela de nome;
  - `--teste` numa passada só, e `ranking_dir()` sem cache;
  - testes com `IMPERIOS_PERFIL` em `/tmp`; o ranking real do tablet está vazio.

### 20/12 15:00–16:00 — reteste dentro dos jogos: windowclose, TH congelado (REV 3), config do TH
- **Reteste 15:03** (`logs/jogos-teste-20261220-1516`), válido (sem erro de GPU, CPU a 1008 MHz):
  - **Heroes 3 no mapa:** 5/5 (mapa "good to go", 3 turnos de IA em 34 s, IAs NK1, música RUNNING, sem core).
  - **TH-dentro:** 0/8.
  - **Diablo-dentro:** ficou na tela de dificuldade; o OK não pegou (o teste agora repete o OK até 2x).
  - **Falhas "log" em todos:** "X Error BadWindow", causado pelo nosso fechamento com `xdotool windowclose` (= XDestroyWindow).
    Trocado por `windowquit` (WM_DELETE). Lição no docs/30.
- **TH-dentro, causas encontradas:**
  1. **Bug do patch 0004 (REV 3, já na loja):**
     - `SDL_RegisterEvents(1)` devolve SDL_USEREVENT, que é o mesmo número do `SDL_USEREVENT_TICK` do jogo;
     - o filtro do "toque com 2 dedos" engolia todos os ticks: o menu funciona, mas dentro da partida o mundo não anda;
     - correção: reservar antes os SDL_USEREVENT+0..4 fixos; receita REV 4;
     - sem o teste dentro do jogo, só o Alan teria percebido.
  2. **Config do jogo ausente:** o 1º início do jogos-teste apaga a config; o corsix-th aberto direto (sem o jogo-hospital) cria uma
     com `X:\ThemeHospital` ("Palette Pref01V.pal not found"). O `corsixth-dentro.sh` agora garante a pasta do jogo
     (`jogo-hospital --procura`) e só devolve o backup se ele existir.
  3. Erro meu: subi os scripts para `/tmp/jogos-teste` (relatórios) em vez de `/tmp/jogos-teste-bin`.
- **Alternador/est_unico** (correção do coordenador: WM_DELETE → 1 s → SIGTERM → 5 s → XKillClient):
  - entra na imagem do build 15:22;
  - teste novo `scripts/testes/jogos/alternador-fecha.sh`: abre o TH, toca o ✕ do alternador, confere status 143/0 e a lima sem erro.
- **16:14–16:55: build `20261220-1618`** (TH REV 4 + alternador/est_unico): verifica-loja 0/130, 16 e 18 OK (5 apps atualizados).
  **Reteste 16:46** (`logs/jogos-teste-20261220-1646`, CPU a 1008 MHz, sem erro de GPU, nenhum SIGKILL, nenhum BadWindow):
  | Jogo | Total | Dentro do jogo |
  |---|---|---|
  | TH | 25/26 (96%) | 8/8: nível em 8 s, zoom mínimo 1,0, pinça 1→4, deriva de 20 px e dedo-fantasma sem zoom e com botão solto, planta cancelada com 2 dedos, objeto posto |
  | Heroes 3 | 22/23 (95%) | mapa com 3 turnos de IA em 31 s, música RUNNING, sem core |
  | Diablo | 24/24 (100%) | Personagem/Missões/Inventário/Feitiços abrem e fecham pelo painel |
  Falhas conhecidas (só no 1º início): toque em "Próxima dica" do TH sem efeito (0%) e Heroes ainda com a tela preta aos 20 s.
- **alternador-fecha.sh:** 4/5. Abre por cima do jogo, X limpo, lima sem erro. O passo "fecha" **não dá para testar pela
  máquina**: com um jogo SDL em tela cheia segurando o ponteiro, o alternador lê o toque direto do `/dev/input` do touch
  real ("silead") e ignora o dispositivo virtual. O ✕ sobre um jogo fica para o dedo do Alan (caderno).
