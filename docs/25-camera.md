# 25 — Câmera (Brisa Câmera): hardware, kernel e app

> **16/12 (tarde): ESTACIONADA por decisão do Alan.** Quatro módulos diferentes (no único conector, que leva as duas
> câmeras no mesmo flat) ficaram mudos em todas as sondas: DTB com gc0308 em 9 endereços, MCLK corrigido, e busca ampla
> (`scripts/teste-camera.sh` + `docs/25-rascunhos/varre-gpio-cam.sh`: todos os GPIOs livres de PB/PG, AXP GPIO0–3, LDO4 em
> 2,8/3,3/1,8 V, i2cdetect em i2c-0/1/2, 132 estados por módulo). Barramento I2C2 com pull-ups vivos. Conclusão: defeito ou
> alimentação do lado da placa. O app **Câmera** fica na Loja (mostra "Nenhuma câmera encontrada"). Para retomar: medir com
> multímetro as tensões no conector com o kernel de teste (`~/build/ainol-a13/kexec-teste-cam/`: zImage #7 + DTB sonda 2;
> o `.config` e o DTS ficaram em `docs/25-rascunhos/`; a árvore do kernel de teste foi apagada para liberar disco).


Pedido do Alan (16/12/2026): app de câmera próprio, extremamente leve. Ele precisa alternar entre traseira e
dianteira, desativar uma câmera nas opções (a traseira deste tablet está com defeito; desativada, o botão de
trocar some) e tirar fotos.

## 1. Hardware: o que se sabe e com que evidência

**Situação hoje:** não existe câmera no Linux. O único `/dev/video0` é o `cedrus` (VPU).

| Item | Evidência | Conclusão |
|---|---|---|
| Placa | `docs/01`: SC3076N_V02_12090800; um conector "CAMERA (câmera única)" | O ID aparece em fóruns como "A13-SC3076N-V02 **single camera**" (`docs/02`, `docs/03`) |
| Furo da lente | Foto `fotos/20261124_*.jpg`: lente na moldura frontal | **Dianteira** existe |
| Ficha do produto | Wikipedia (série NOVO7): o Rainbow não aparece; o único modelo A13 listado (Legend) tem "0.3 MP (front)" e nenhuma traseira | Indício de câmera **VGA frontal** só |
| I2C hoje (16/12, SSH, só leitura) | `i2c-0`: AXP209 0x34. `i2c-1`: 0x40 GSL1680 (UU), 0x4c acelerômetro, 0x51 RTC. **O `i2c-2` está `disabled` no DT** | O sensor não aparece porque o barramento dele (TWI2, pelos fex) está desligado e o sensor está sem alimentação/MCLK |
| Reguladores (16/12) | `ldo4 disabled 3300000 users=0` | LDO4 livre: candidato a AVDD/IOVDD da câmera (2,8 V, "axp20_hdmi" nos fex) |

**Não temos o firmware Android original deste tablet.** Os 8 `sys_config.fex` em `firmwares/extraidos/` são de
clones A13 (Q8). Mesmo assim, a seção `[csi0_para]` é quase sempre igual:

| fex | `csi_mname` (a) | TWI / end. 8 bits | `csi_mname_b` (b) | reset / power_en / stby |
|---|---|---|---|---|
| hero-q8-v2.6 (firmware do nosso touch) | **gc0308** | 2 / 0x42 | — | power3 / power2 / PB10 |
| a13-404-techknow | gc0308 | 2 / 0x42 | — | power3 / power2 / PB10 |
| t730-v6.1 | gc0308 | 2 / 0x42 | gc0308 | power3 / — / PB10 (b: stby power2) |
| f761k-v3.0 | gc0308 | 2 / 0x42 | gc0308 | power3 / — / PB10 |
| q8-v6.6-ococci ("2cam siv121d") | gc0309 | 2 / 0x42 | gc0309 | power3 / power2 / PB10 (b: PG4/PG3) |
| q8-v2.6-generic | gc0329 | 2 / 0x62 | gc2035 (0x78) | power03 / power02 / PB4 (b: PB10) |
| alphard-730 | gc0329 | 1 / 0x62 | gc0308 (0x42) | power3 / — / PB10 |
| genesis-gt7200 | hi253 | 2 / 0x40 | hi704 (0x60) | power3 / power2 fix / PG3 |

Em todos: CSI0 de 8 bits em **PE0–PE11** (PCK, CK = MCLK, HSYNC, VSYNC, D0–D7), `power2`/`power3` = GPIO2/GPIO3
do AXP209. No sunxi-3.4 as duas câmeras dividem o mesmo barramento paralelo e o mesmo CSI0: quem não está em uso
fica em standby, com as saídas em alta impedância.

**Hipótese de trabalho:** uma câmera só (dianteira, VGA), muito provavelmente **GC0308** em **I2C2, endereço 7 bits
0x21** (0x42 no fex), alimentada pelo **AXP GPIO2** (+ LDO4?), reset no **AXP GPIO3** (ativo em 0) e standby em
**PB10** (1 = dormindo). Confirmação só com o passo T1 (seção 5): não dá para sondar sem mudar o DT, porque o I2C2
está desligado e o sensor precisa de alimentação e MCLK para responder.

> **Corrigido em 16/12 (Alan):** o tablet tem **duas** câmeras. A frontal está conectada; a traseira tem o flat
> rasgado e está desconectada. A hipótese "câmera única" acima estava errada; ver §6.

## 2. Suporte no kernel 6.12.119 (conferido na árvore do build)

| Peça | Situação |
|---|---|
| Driver do CSI: `drivers/media/platform/sunxi/sun4i-csi` | **Já compilado** (`CONFIG_VIDEO_SUN4I_CSI=y`). Compatíveis: `allwinner,sun4i-a10-csi1` e `allwinner,sun7i-a20-csi0`. Não há `sun4i-a10-csi0` nem sun5i. O CSI0 do A13 é o bloco do A10 com 1 canal: serve o `sun4i-a10-csi1` como alternativa (sem relógio de ISP; só `bus` + `ram`), **sem patch** |
| Nó do CSI no `sun5i.dtsi` | **Não existe.** Precisa entrar no nosso DTS: `csi@1c09000`, IRQ 42 (conferir), `CLK_AHB_CSI` + `CLK_DRAM_CSI`, `RST_CSI` (existem no `ccu-sun5i`) |
| Pinos | O `pinctrl-sun5i` tem a função `csi0` em PE0–PE11 (só falta o grupo no DTS). O PE está livre: o UART1 do tablet usa os pinos PG |
| DMA | `sunxi_mbus` aplica o deslocamento da DRAM para `allwinner,sun4i-a10-csi1` em plataformas `allwinner,sun5i-a13` ✅ |
| MCLK do sensor | Relógio `csi` (registrador 0x134, pais hosc/pll-video): o **sensor** pede pelo `clocks`; 24 MHz do hosc |
| Sensor GC0308 | `drivers/media/i2c/gc0308.c` existe (mainline desde o 6.7). Pede `vdd28-supply`, `powerdown-gpios`, `reset-gpios`, MCLK de 24 MHz; formatos YUYV/UYVY/RGB565; 640x480, 320x240, 160x120. **Não compilado** hoje |
| Menu de sensores | `CONFIG_MEDIA_SUPPORT_FILTER=y` sem `CONFIG_MEDIA_CAMERA_SUPPORT`: o menu inteiro está escondido |
| Outros sensores dos fex | GC0309, GC0329, GC2035, HI704, HI253 e SIV121D **não têm driver mainline** (só o `gc2145`, que é outro chip) |

**Formato que o app recebe:** o `sun4i-csi` só entrega **YUV420M** (3 planos, API multiplanar) a partir de
`YUYV8_2X8` no barramento. O gc0308 começa em **UYVY8_2X8**: o link sensor↔CSI não valida e o STREAMON falha.
O app acerta isso sozinho (`VIDIOC_SUBDEV_S_FMT` no `/dev/v4l-subdevN` do sensor antes de ligar). Alternativa
de kernel (mais limpa, para depois): patch de 1 linha no `sun4i_v4l2.c` aceitando UYVY.

**Duas câmeras no mesmo CSI (outros tablets):** o `sun4i-csi` aceita **um** endpoint só
(`fwnode_graph_get_endpoint_by_id(..., 0, 0, ...)`). Para duas câmeras de verdade seria preciso um patch no
driver (2 endpoints + `VIDIOC_S_INPUT` ligando um e pondo o outro em standby). Não é o caso deste tablet.

**Sensor sem driver mainline (se o T1 achar GC0309/GC0329/SIV121D...):** portar do sunxi-3.4
(`drivers/media/video/sunxi_csi/device/<sensor>.c`) usando o `gc0308.c` como esqueleto (regmap/CCI, controles,
power on/off). O que muda é a tabela de registradores de inicialização (copiada) e o ID. Custo: ~500–800 linhas,
1–2 dias com testes. O GC0309 é muito parecido com o GC0308 (mesmo fabricante, mesma geração): o mais barato.

## 3. Mudanças no DTS e no kernel (RASCUNHOS, não aplicados)

- `docs/25-rascunhos/dts-camera.rascunho`: bloco para o fim do `sun5i-a13-ainol-novo7.dts`: regulador fixo no
  AXP GPIO2 (vin = LDO4 em 2,8 V), grupo `csi0_8bits_pins`, nó `csi@1c09000` (compatível
  `"allwinner,sun5i-a13-csi0", "allwinner,sun4i-a10-csi1"`), `&i2c2` ligado com `camera@21`
  (`galaxycore,gc0308`, MCLK 24 MHz do `osc24M`, PB10 standby, AXP GPIO3 reset) e os endpoints paralelos de 8 bits.
  Conferido: **compila com o `dtc` do kernel** (cópia temporária, junto do DTS atual).
  No fim há a variante "sonda" para identificar o sensor.
- `docs/25-rascunhos/linux-camera.fragment.rascunho`: `CONFIG_MEDIA_CAMERA_SUPPORT=y`,
  `CONFIG_VIDEO_CAMERA_SENSOR=y`, `CONFIG_VIDEO_GC0308=y`. O resto (CSI, V4L2, subdev API, fwnode) já está ligado.

**Kernel novo só pelo cabo, por enquanto:** o K0 com kexec já está na NAND, mas o seletor ainda não faz kexec
(`docs/20`). Por isso os testes T1/T2 são pela **RAM via FEL**, sem gravar nada.

## 4. App: Brisa Câmera (`buildroot-ext/package/camera/`)

Pacote pronto, **fora do `Config.in` principal e do defconfig** (integração depois do kernel com câmera).

- `src/camera.c` (~700 linhas, C + cairo + `estacao.h` + `idioma.h`), `camera.mk`, `Config.in` (X11, cairo,
  jpeg, EGL/GLES), `idiomas/en.txt` (19 textos; `scripts/idioma.py verificar en`: 0 erros),
  `raiz/usr/share/applications/camera.desktop` (Multimídia) e o ícone `raiz/usr/share/estacao/icones/camera.png`.
- **Captura:** V4L2 por mmap, 4 buffers, `select()` no fd do vídeo e no do X (nada de laço ocupado). Formatos:
  YUV420M (sun4i-csi), YUV420 e YUYV (webcams). Os buffers do dma-contig são **memória sem cache**: cada quadro
  vai para uma cópia com cache com um `memcpy` em bloco por plano (lição do `videos`). O buffer volta na hora e
  tudo o mais lê da cópia.
- **Tela:** cheia; prévia 640x480 1:1 à esquerda (numa tela 800x480 cabe exato) e coluna de 160 px à direita com
  Opções (⚙), Sair (✕), Trocar (só com duas ativas), disparo (círculo de 88 px, zona de 140x124) e a miniatura
  da última foto (galeria). Prévia pela **GPU (GLES2)**: os planos sobem como texturas `LUMINANCE` e o shader faz
  YUV→RGB (YUYV: uma textura `LUMINANCE_ALPHA`). A dianteira é espelhada só na prévia (opção).
- **Foto:** JPEG direto dos planos YUV (`libjpeg` com `raw_data_in`, 4:2:0 ou 4:2:2, qualidade 90), sem passar por
  RGB, em `~/Imagens/Câmera/foto-AAAAMMDD-HHMMSS.jpg` (grava em `.tmp` e renomeia). Depois vem um "flash"
  branco de 1 quadro, o aviso "Foto salva" e a miniatura 120x90 tirada do quadro. Ao abrir, a miniatura da
  última foto sai do JPEG decodificado em 1/8.
- **Galeria:** `abrir <última foto>` (app Imagens); sem foto, abre `arquivos ~/Imagens`.
- **Opções** (tela própria, no tema do sistema): interruptores "Câmera traseira", "Câmera dianteira" (com o
  dispositivo achado ou "Não encontrada") e "Espelhar a prévia da dianteira". Tudo fica em
  `~/.estacao/camera.conf` (`traseira=0`, `dianteira=1`, `espelhar=1`, `atual=dianteira`).
- **Mapeamento câmera ↔ /dev/videoN:** (1) `traseira_dev=`/`dianteira_dev=` no `camera.conf` (caminho ou parte do
  `card`); (2) nome do dispositivo com front/back/rear; (3) ordem: uma câmera só = dianteira, duas = traseira e
  dianteira. O `cedrus` (M2M) e nós de metadados ficam de fora. Também opcionais: `<câmera>_hflip`/`_vflip`
  (controles V4L2).
- **Sem câmera:** "Nenhuma câmera encontrada" ou "Nenhuma câmera ativa: ative uma em Opções". Botões continuam
  funcionando.
- **Economia:** se a janela fica coberta (`VisibilityNotify`), desmapeada ou a tela apaga (`bl_power`, lido 1x/s
  sem processo), o app **fecha o dispositivo**: o CSI para e o sensor volta ao standby. Ele reabre sozinho.
- Instância única (`est_ja_aberto(d, "camera")`), tema/idioma carregados antes de desenhar.
- **Diagnóstico por SSH (sem X, não altera o sistema):** `camera --teste-foto /tmp/t.jpg` mostra o mapeamento, o
  formato e a taxa de quadros e grava uma foto. Para testar no notebook: `CAMERA_JANELA=1`, `CAMERA_SAI=N`,
  `CAMERA_FOTO=N`, `CAMERA_PNG=arq`, `CAMERA_OPCOES=1`.

**Testado (16/12):**
- **Notebook:** compilado para x86 com os cabeçalhos do staging; webcam USB em YUYV.
  - `--teste-foto`: 20 quadros em 0,7 s, JPEG certo.
  - Janela: prévia pela GPU espelhada, disparo, "Foto salva" e miniatura.
  - Telas conferidas: Opções, "nenhuma ativa" e duas câmeras (troca visível).
  - Caminho 4:2:0 (o do tablet) num quadro sintético: o JPEG e a miniatura saem com as cores certas.
- **ARM:** compila limpo com o `arm-linux-gcc` do Buildroot (`-Wall`, 69 KB).
- **Falta testar no tablet:**
  - o shader 4:2:0 na Mali;
  - o custo do `memcpy` + upload por quadro (medir CPU com `top`).

**Melhorias possíveis (só se a medição pedir):**
- zero cópia: `VIDIOC_EXPBUF` + `EGL_EXT_image_dma_buf_import` em R8 por plano, como o `videos`;
- 320x240 no sensor.

## 5. Plano de teste (exige o Alan: FEL, chave de FEL no SD, nada gravado na NAND)

| # | O quê | Como | Resultado esperado |
|---|---|---|---|
| T0 | (feito) sondas de leitura | SSH: `i2cdetect -r -y 1`, `/sys/bus/i2c`, reguladores | só AXP, GSL, acelerômetro, RTC; i2c-2 desligado ✅ |
| T1 | **identificar o sensor** | build com o fragment + DTS "sonda" (`camera@21`, depois 0x31/0x30/0x3c/0x33/0x18; depois `&i2c1`) → `RAIZ=nand scripts/04-fel-boot-linux.sh` com a chave de FEL no SD → `dmesg \| grep -i -E "gc0308\|csi"` por SSH | "invalid chip ID (xx)" ou probe ok |
| T2 | prévia e foto por SSH | probe ok → `v4l2-ctl`/`media-ctl` se houver; `camera --teste-foto /tmp/t.jpg` e copiar a foto para o notebook | foto 640x480 com cores certas; ajustar hsync/vsync/pclk se vier deslocada |
| T3 | app no tablet | imagem com `BR2_PACKAGE_CAMERA=y` (ou pacote na loja) → tocar: prévia, disparo, galeria, opções, trocar some com uma ativa | Alan aprova por toque |
| T4 | gravar o kernel | só depois de T1–T3, pelo cabo (`15`) ou pelo K0/kexec quando o seletor estiver pronto | — |

**Riscos:**
- Sensor sem driver mainline: precisa portar (seção 2).
- Pinos de alimentação diferentes dos fex: tentar LDO4 em 3,3 V, ou o power2 ativo em 0.
- O LDO4 alimentar outra coisa: hoje ele está sem uso; conferir no T1 se nada mudou.
- O `sun4i-csi` nunca foi usado no sun5i mainline. Se o IRQ estiver errado, o STREAMON passa mas não chega
  quadro (o `--teste-foto` avisa "nenhum quadro chegou").
- CMA: 4 buffers de 460 KB cabem folgados nos 48 MB.

## 6. T1 falhou; sonda 2 (16/12, tarde)

**Resultado do T1** (kernel #7 de teste pela RAM, DTS do rascunho; registro no `docs/03`):
- o CSI e o LDO4 subiram;
- nenhum sensor respondeu (ENXIO) em i2c2 0x21/0x31/0x30/0x3c/0x33/0x18 nem em i2c1;
- apareceu `clk: failed to reparent csi to osc24M: -22`.

**Causas encontradas no rascunho (corrigidas):**
1. **Pai do MCLK errado.** O relógio `csi` (0x134) aceita os pais `hosc`, `pll-video0`, `pll-video1`,
   `pll-video0-2x` e `pll-video1-2x`. O "hosc" é o gate `CLK_HOSC` da própria CCU (`SUNXI_CCU_GATE(hosc_clk,
   "hosc", "osc24M")`), não o nó `osc24M`, e por isso o reparent dava -22.
   - Pior: o `i2c_device_probe` roda o `of_clk_set_defaults` antes do driver e desiste com o erro. O
     `camera@21` do i2c2 (o único com `assigned-clock-parents`) **nem chegou ao gc0308**.
   - Correção: `assigned-clock-parents = <&ccu CLK_HOSC>`, ou só `assigned-clock-rates = <24000000>` (o mux da
     CCU já escolhe o hosc/1).
2. **MCLK fora do pino na hora da sonda.** Quem fazia o mux de PE0–PE11 era o nó do CSI. Com
   `fw_devlink=permissive`, o sensor pode sondar antes do CSI e ler o ID sem MCLK em PE1. Correção: os pinos viram
   hog do próprio `&pio`.
   - Conferido no `pinctrl-sun5i.c`: PE1 tem a função 3 `csi0` (CK = MCLK).
   - Lido no tablet (devmem, 16/12): `CSI_CLK (0x01C20134) = 0` (desligado) e PE inteiro em entrada (0).
3. **Pinos da frontal.** Num tablet de duas câmeras os sensores dividem o I2C e os dados. Cada um tem o seu
   standby e reset (e às vezes a alimentação). Tabela dos fex com câmera "b" (os 8 nossos + 23 do
   linux-sunxi/sunxi-boards `sys_config/a13`, só texto):

| fex | a (sensor, stby / reset / power) | b (sensor, stby / reset / power) |
|---|---|---|
| q8-v6.6-ococci ("2cam siv121d") | gc0309: PB10 / power3 / power2 | gc0309: **PG3 / PG4** / power2 |
| q8-94v-0 | siv120d: PB10 / power3 / power2 | siv120d: **PG3 / PG4** / power2 |
| hsg_h702 | gc0329: PG3 / PG4 / power2 | (vazio): PB10 / power3 / power2 |
| genesis-gt7200 | hi253: PG3 / power3 | hi704: PG4 / power3 |
| t730-v6.1, f761k-v3.0 ("2cam") | gc0308: PB10 / power3 / — | gc0308: **power2** / power3 / — |
| tzx-q8-713b6, 713b-v2.1 | gc0308: PB10 / power3 | gc0308: **PB4** / power3 |
| inet_86vs/86vz | gc0308: PB10 / power3 / power2 | gt2005 (0x78): PG3 / power3 / power2 |
| gld_kf026 | gc0308: PB10 / power3 / power2 | gt2005: PG4 (init 0) / power3 / power2 |
| prestigio_pmp3670b | gc0308: PG4 / power3 / power2 | gt2005 |
| q8-v2.6-generic, forfun_q88db | gc0329 (0x62): PB4 ou PB10 | gc2035 (0x78) |

   - **Par típico:** frontal VGA GC0308/GC0309/GC0329/SIV12x em 0x21/0x31/0x33; traseira GT2005, GC2035 ou HI253
     (2 MP) em 0x3c/0x20.
   - Candidatos a standby da frontal: PB10, PG3, PB4, AXP GPIO2. Candidatos a reset: AXP GPIO3, PG4.
   - **Achado no tablet:** PG3/PG4 estão no **UART1** (`PG_CFG0 = 0x00044666`, função 4; o `ttyS0` não é usado,
     tx/rx 0). O TX em repouso fica em 1, ou seja, o standby da frontal ficaria **preso em "dormindo"** se ela for
     a "b" do ococci/q8-94v-0.
   - Na sonda 1 o AXP GPIO2 ia a 1 (como alimentação): se ele for o standby da "b" (t730), isso também a mantinha
     dormindo.

**Sonda 2:** `docs/25-rascunhos/dts-camera-sonda2.rascunho`. DTB compilado no `~/build/ainol-a13/kernel-kexec`
(`allwinner/sun5i-a13-ainol-novo7-sonda2.dtb`) e copiado para `~/build/ainol-a13/kexec-teste-cam/`, com o DTB
da sonda 1 guardado como `.dtb.sonda1`.
- `&uart1` desligado (PG3/PG4 livres).
- MCLK pelo `CLK_HOSC`; PE0–PE11 em hog do pinctrl.
- LDO4 2,8 V e AXP GPIO2 sempre ligados.
- gc0308 em i2c2 0x21 controlando PG3 (powerdown) e PG4 (reset).
- Hogs: PB10 = 0, PB4 = 0, AXP GPIO3 = 1. A traseira está desconectada, então os pinos dela podem ficar "acordados".

**O que procurar no `dmesg`:**
- `gc0308 2-0021: ... -22` ou `reparent` → o DTB não é o da sonda 2.
- `gc0308 2-0021: invalid chip ID (xx)` → há sensor em 0x21. Ele é outro: `a0` = GC0309; outro valor = anotar.
- `gc0308 2-0021: failed to read chip ID` → em 0x21, com essa combinação, ninguém respondeu: rodar o script.
- Probe ok, sem erro, e aparecem `/dev/video1` e `/dev/v4l-subdev*` → é GC0308: `camera --teste-foto /tmp/t.jpg`
  (a imagem tem o binário? senão `v4l2-ctl`).
- `sun4i-csi 1c09000.csi` com erro, ou `gpio-hog`/`hog` com erro → anotar.
- `cat /sys/kernel/debug/gpio` (debugfs ligado no kernel #7; montar com `mount -t debugfs none /sys/kernel/debug`):
  conferir cam-stby-pb10, cam-stby-pb4 e cam-reset-a.

**Se o probe falhar:** `scripts/ssh-tablet.sh 'sh -s' < docs/25-rascunhos/sonda-cam.sh`. O script **escreve
registradores** (devmem no PIO e no relógio do CSI, `i2cset -f` nos GPIOs do AXP), então é **só no boot de teste
pela RAM**.
- Ele liga o MCLK à mão (0x01C20134 = 0x80000000) e roda 6 combinações de PB10/PB4/PG3/PG4/AXP2/AXP3: as duas
  polaridades de standby, AXP2 como alimentação ou como standby, PG4 como reset ou como standby.
- A cada combinação ele faz o `i2cdetect -r` dos barramentos 2 e 1. Um endereço novo é o sensor, e a linha
  "COMBINAÇÃO" mostra os pinos que o acordaram.
