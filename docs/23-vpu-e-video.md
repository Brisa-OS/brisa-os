# VPU (cedrus) e vídeo pela GPU: diagnóstico, correção e plano para a transmissão ao vivo (15/12/2026)

Pedido do Alan (15/12): "vamos resolver o problema da VPU e da GPU integrada no tablet; qualquer coisa reduzimos a
resolução (240p)". O objetivo final é um app leve que recebe **vídeo ao vivo** de um servidor (a tela de um navegador
remoto, com som) e mostra em tela cheia com baixa latência. O caminho é: H.264 pelo VPU (cedrus, V4L2 stateless) →
exibição pela GPU (lima), sem desladrilhar na CPU.

Este documento é diagnóstico + correção **preparada**. Nada foi publicado nem gravado no tablet. No tablet só rodei
leitura por SSH: estado, `dmesg`, e o debugfs montado e desmontado em seguida (`sram`, `clk_summary`).

## 1. O sintoma (28/11, `docs/03`)

Nos quadros crus do VPU há linhas de 32 bytes zeradas, nas mesmas posições de cada ladrilho 32x32 e em todos os quadros:
- luma: linhas 12–15 e 28–31 do ladrilho;
- croma: linhas 4–7, 12–15, 20–23 e 28–31.

Zero em Y, U e V aparece verde. `DMA_BUF_IOCTL_SYNC` não mudou nada.

**Leitura nova (15/12):** um ladrilho 32x32 de luma tem 2x2 macroblocos de 16x16. As linhas 12–15 e 28–31 são **as 4
últimas linhas de cada macrobloco**. No croma (4:2:0) o macrobloco tem 8 linhas: as linhas 4–7, 12–15… são de novo as 4
últimas de cada macrobloco. Ou seja, **faltam as 4 linhas de baixo de todo macrobloco**, e o resto está certo.

No H.264, o filtro de deblocking da borda horizontal mexe nas 3 linhas acima da borda. Por isso o decodificador só grava
as últimas linhas de um macrobloco depois de filtrar a linha de macroblocos de baixo: é uma **escrita atrasada**, feita
por outro caminho (buffer interno na SRAM → DRAM). As linhas que faltam são exatamente as dessa escrita atrasada.

## 2. Hipóteses, em ordem de custo

| Hipótese | Resultado | Evidência |
|---|---|---|
| (a) layout errado (não é NV12_32L32) | **Descartada** | O cedrus 6.12 só tem `NV12_32L32` para o sun5i (sem `CEDRUS_CAPABILITY_UNTILED`): `VE_PRIMARY_OUT_FMT_TILED_32_NV12`, Y alinhado a 32 e croma a `ALIGN(h,64)/2`. O GStreamer 1.22 (`video-info.c`, `gstv4l2format.c`) usa a mesma geometria, com ladrilhos em ordem linear. Um layout errado embaralharia pixels; não zeraria só as linhas de baixo dos macroblocos |
| (b) cache/coerência da CPU | **Descartada** | O vb2-dma-contig entrega memória coerente, mapeada sem cache no ARM32. Por isso o `DMA_BUF_IOCTL_SYNC` não muda nada. Erro de cache seria em linhas de 64 B (2 linhas do ladrilho) em lugares variáveis, e não "4 de cada 16" fixas em todo quadro |
| (c) banda/clock (MBUS 200, DRAM 384, VE 320 MHz) | **Improvável** | Clocks lidos no tablet: `ve` 320 MHz, `pll-ddr` 384, `mbus` 200, `ahb` 300, `dram-ve` ligado ao VE. A SRAM C1 está mapeada para o VE (`/sys/kernel/debug/sram`: `C1 … ve*`). O offset do MBUS também está certo (`sunxi_mbus.c` lista `sun5i-a13-video-engine`). Escrita perdida por banda seria aleatória, não determinística por macrobloco |
| (d) bug do cedrus no A13 | **Causa provável** | §3 (ddr_mode) foi **descartado** no T1; ver §7 (buffers do deblocking) |

## 3. Primeira hipótese (DESCARTADA no T1, ver §7): o cedrus programa o VE para DRAM de 32 bits, e o A13 tem DDR3 de 16 bits

`drivers/staging/media/sunxi/cedrus/cedrus_hw.c` (6.12.119), `cedrus_engine_enable()`:

```c
	/*
	 * FIXME: This is only valid on 32-bits DDR's, we should test
	 * it on the A13/A33.
	 */
	reg |= VE_MODE_REC_WR_MODE_2MB;
	reg |= VE_MODE_DDR_MODE_BW_128;     /* ddr_mode = 3 */
```

Na CedarX oficial da Allwinner (`sunxi-cedarx/SOURCE/common/ve.c`, `VeSetDramType()`, repositório
`allwinner-zh/media-codec`), o mesmo registrador (`VE_MODE_SELECT`, campo `ddr_mode` nos bits 17:16) depende do tipo de
DRAM:

| DRAM | `ddr_mode` | `rec_wr_mode` (bit 20) |
|---|---|---|
| DDR1 16 bits | 0 | 0 |
| DDR1 32 / DDR2 16 bits | 1 | 0 |
| DDR2 32 / **DDR3 16 bits** | **2** | 0 |
| DDR3 32/64 bits | 3 | 1 |

O comentário do `ve.h` diz: `00: 16-DDR1, 01: 32-DDR1 or DDR2, 10: 32-DDR2 or 16-DDR3, 11: 32-DDR3`. Os bits batem com
o `cedrus_regs.h` do mainline.

O tablet tem **2× Hynix H5TQ2G83EFR (DDR3 x8) num barramento de 16 bits** (`docs/01`). O valor certo é `ddr_mode = 2`
com `rec_wr_mode = 0` (1MB). O mainline grava `3 + 1` (DDR3 de 32 bits), e o próprio autor deixou um FIXME pedindo
teste no A13. O `rec_wr_mode` é o modo de escrita do quadro **reconstruído**, justamente onde entram as linhas atrasadas
do deblocking. Isso casa com o padrão medido: só as escritas atrasadas se perdem.

Outros relatos: na lista do gstreamer-devel (dez/2021, "Sunxi NV12 detiling"), um usuário com A20 viu só quadros
verdes; um relato da Bootlin diz que "o A13 parece funcionar". Nenhum dos dois isola a causa.

**Grau de certeza:** alto, mas falta confirmar no tablet com o kernel corrigido (teste T1 abaixo). Há um teste barato
antes disso: o **MPEG-2 não tem deblocking**. Se o `v4l2slmpeg2dec` der quadros sem riscos com o kernel atual, a
hipótese fica ainda mais forte (o `scripts/teste-vpu.sh` já faz isso se houver um `.mpg` em `/root/Videos`).

### Correção (preparada, não aplicada ao build)

`patches/linux-proposto/0002-media-cedrus-a13-dram-16-bits.patch` (aplica limpo no 6.12.119, `patch --dry-run`):
- nova capability `CEDRUS_CAPABILITY_DDR_16BIT` só na variante `sun5i_a13`;
- com ela, `cedrus_engine_enable()` usa `VE_MODE_DDR_MODE_BW_256` (= 2) e `VE_MODE_REC_WR_MODE_1MB`;
- os outros SoCs não mudam.

Para integrar (sessão principal, coordenando com o build de kernel em andamento):
1. copiar para `buildroot-ext/patches/linux/0002-media-cedrus-a13-dram-16-bits.patch`;
2. `make linux-dirclean` (patch só entra na extração) e o build normal;
3. o cedrus é **embutido** (`CONFIG_VIDEO_SUNXI_CEDRUS=y`), então é kernel novo: pelo cabo (`15`/`14`, confirmação do
   Alan) ou, para testar sem gravar o kernel, boot pela RAM (`RAIZ=nand scripts/04-fel-boot-linux.sh`). Para isso é
   preciso entrar em FEL com a chave no SD (o `entra-fel.sh` apaga a `spl`). Quando houver kexec (`docs/20`), sai pela
   rede;
4. o zImage tem só ~20 KB de folga nos 3 blocos (`docs/20`); o patch acrescenta poucas dezenas de bytes.

## 4. Exibição pela GPU sem desladrilhar na CPU (videos 3.0, implementado, sem publicar)

### O que o lima aceita (Mesa 24.0.9)
- Não existe modifier DRM para o ladrilhado 32x32 da Allwinner no lima: ele só importa `LINEAR` e
  `ARM_16X16_BLOCK_U_INTERLEAVED` (`lima_resource_from_handle`). Importar o NV12_32L32 "como imagem" não dá.
- O lima importa **dmabuf linear** com offset alinhado a 64 bytes, e amostra `R8_UNORM` (como L8) e `R8G8_UNORM` (como
  L8A8).

### A ideia
O plano ladrilhado é uma fila de ladrilhos de 1024 bytes. Visto como textura de **1024 texels de largura, um ladrilho
por linha**, o byte (ix, iy) do ladrilho n fica na coluna `iy*32+ix` e na linha n. O croma vira textura de 512 pares UV
por linha. O shader calcula o ladrilho e a posição de cada pixel e lê o byte certo.

O Mali-400 só tem `mediump` (fp16) no fragment shader, então tudo foi montado para ficar exato em fp16:
- inteiros abaixo de 2048;
- coordenadas `(2k+1)/2048`;
- largura até 1024 e até 512 linhas de ladrilho (854x480 usa 405).

Simulei a conta em fp16 (`struct 'e'`, emulando cada operação) contra um desladrilhador de referência em 400x240,
426x240, 480x272, 640x360, 800x480, 854x480 e 1024x576: **0 erros** de endereço em Y e UV.

### Como ficou o `package/videos/src/videos.c` (versão 3.0)
1. **Passo 1** (resolução nativa, num FBO RGBA): desladrilha, converte YUV→RGB (BT.601) e faz 1 fragmento por pixel
   do vídeo, com amostragem NEAREST.
2. **Passo 2**: desenha o FBO escalado na janela com filtro linear. A escala fica suave, e o custo por pixel da tela é
   uma leitura de textura.
3. **Zero cópia**: o dmabuf do VPU é importado como `EGLImage` R8 (Y) e GR88 (UV), com
   `EGL_EXT_image_dma_buf_import` + `glEGLImageTargetTexture2DOES`. Há um cache de até 12 imagens por `GstMemory` do
   pool. A CPU não toca nos pixels.
4. **Reserva automática**: se o EGL recusar, o buffer ladrilhado **cru** sobe com `glTexSubImage2D` (1 cópia, sem o
   desladrilhar da CPU). Acima de 1024 de largura, volta ao desladrilhar antigo na CPU.
5. **Sonda de alocação** no fakesink: ela anuncia `GstVideoMeta`. Sem ela, o `v4l2slh264dec` **copia cada quadro**
   para memória comum sempre que stride/offset do VPU diferem do padrão ("GstVideoMeta support required, copying
   frames", `gstv4l2codech264dec.c`), e aí o buffer deixa de ser o dmabuf.
6. O handoff só guarda uma referência ao buffer. O quadro anterior volta ao decodificador quando o novo já foi
   desenhado, e um quadro atrasado é descartado.
7. Saiu o `DMA_BUF_IOCTL_SYNC`: ele subia a CPU de sistema a ~41% e não tinha efeito.
8. `VIDEOS_STATS=1` imprime quadros/s, o modo ("VPU->GPU zero cópia", "1 cópia" ou "CPU") e os ms por quadro para
   entregar à GPU. `VIDEOS_ZC=0` força a reserva com 1 cópia, para comparar.
9. `tema_carrega()` foi para logo depois do `XOpenDisplay` (armadilha de 08/12).

Também mudou:
- `VIDEOS_VERSION = 3.0` no `videos.mk`.

Conferido:
- compila com o `arm-linux-gcc` do Buildroot contra o staging, com `-Wall` e sem avisos (binário de teste apagado).

Falta:
- subir o `REV` da receita `videos-hw` (fora do pacote; fica para a sessão principal).

### mpv / FFmpeg / libva: descartados para o VPU
- **FFmpeg 4.4.4 do Buildroot:** sem hwaccel v4l2-request. Ele só tem `v4l2_m2m`, que é para decodificadores
  **stateful**, e o cedrus é stateless. O suporte existe só nos patches do LibreELEC/Kwiboo, e portá-los para o 4.4 é
  trabalho grande. O mpv do Buildroot não usa o VPU.
- **libva-v4l2-request:** abandonado e preso à API de controles antiga. Descartado.
- **GStreamer `v4l2codecs` (1.22):** funciona com o cedrus no mainline e já está na receita. **É o caminho.**

## 5. Resolução e custo (a medir no tablet)

Não deu para medir agora: o tablet não tem o app Vídeos (videos-hw) nem o GStreamer instalados (`lojactl lista`:
versão instalada "-"), e o pedido foi não instalar.

Medida antiga (27/11): BBB 360p, 10 s, VPU→fakesink = 1,8 s (0,5 s de CPU), ou seja, ~5,5x tempo real em 360p.

Estimativa por bytes:

| Resolução | Bytes por quadro | Margem do VPU |
|---|---|---|
| 240p | ~150 KB | sobra |
| 360p | ~370 KB | sobra (medido ~5,5x tempo real) |
| 480p | ~620 KB | provavelmente ok a 30 q/s |

O custo de exibir é na GPU:
- passo 1: ~0,1–0,4 Mpx;
- passo 2: 800x480 = 0,38 Mpx com 1 leitura.

Com zero cópia, a CPU fica só com o parse do H.264 e o áudio.

Testes para o Alan (depois de instalar o app Vídeos pela loja):

| # | Teste | Como | Esperado |
|---|---|---|---|
| T0 | Confirmar o bug no kernel atual | `scripts/teste-vpu.sh` (decodifica 6 quadros crus do BBB 360p, traz e analisa) | "riscos verdes PRESENTES", luma `[...,N,N,N,N]` nas posições 12–15 |
| T1 | Kernel com o patch 0002 | idem | "sem o padrão de riscos verdes" e o PPM do 1º quadro limpo |
| T2 | videos 3.0 (após o build do pacote) | `VIDEOS_STATS=1 videos /root/Videos/big-buck-bunny-360p-10s.mp4` num terminal | "VPU->GPU zero cópia", ~24–30 q/s, < 1 ms/quadro; `top` com CPU baixa |
| T3 | Reserva | `VIDEOS_ZC=0 VIDEOS_STATS=1 videos …` | "VPU->GPU 1 cópia", ms/quadro maior, imagem igual |
| T4 | 240p/480p | clipes gerados no homelab (`ffmpeg -c:v libx264 -profile:v baseline -s 426x240 / 854x480 -g 30`) | medir q/s e CPU nos dois |

## 6. Plano: cliente de transmissão ao vivo ("tela remota")

**Servidor (homelab):**
- navegador sem cabeça (Chromium/Firefox) num Xvfb/Wayland virtual;
- captura com `ffmpeg -f x11grab` ou GStreamer `ximagesrc`;
- **H.264 Baseline (ou Main sem B-frames)**, `-tune zerolatency`, GOP de 1–2 s ou intra-refresh;
- 400x240 (metade exata de 800x480: escala 2x limpa) ou 640x360, 20–30 q/s, 300–800 kbit/s;
- áudio em Opus 48 kHz;
- transporte: RTP/UDP na LAN (menor latência), ou MPEG-TS/SRT se precisar atravessar a VPN.

**Tablet (app novo, "Brisa Tela Remota", nativo em C como o `videos`):**
- `udpsrc ! rtpjitterbuffer latency=40 ! rtph264depay ! h264parse ! v4l2slh264dec ! fakesink sync=false` (o mesmo
  handoff/passo 1/passo 2 do `videos` 3.0);
- áudio: `udpsrc ! rtpjitterbuffer ! rtpopusdepay ! opusdec ! alsasink`, com `sync` no relógio do pipeline;
- toque → eventos de mouse para o servidor (UDP/TCP pequeno), teclado pelo svkbd;
- tela cheia, instância única, conforme o `docs/10`.

**Plugins a acrescentar na receita:**
- `gst1-plugins-good`: `udp`, `rtp`, `rtpmanager`;
- `gst1-plugins-base`: `opus` (+ `libopus`).

**Latência esperada:**
- captura + codificação: ~30–50 ms;
- rede LAN: < 5 ms;
- jitterbuffer: 40 ms;
- VPU: ~5–10 ms em 240p;
- GPU + vsync: ≤ 33 ms;
- **total: ~100–150 ms.**

**Ordem:** (1) T0/T1 para fechar a causa; (2) T2/T3 para o videos 3.0; (3) protótipo do servidor com um
`gst-launch` no homelab e, no tablet, `gst-launch-1.0 … ! v4l2slh264dec ! fakesink` para medir; (4) o app.

## 7. Rodada 2 (15/12, noite): o ddr_mode NÃO era a causa; nova causa (buffers do deblocking na DRAM)

**T0 × T1 (sessão principal):**
- logs: `logs/teste-vpu-20261215-2048.log` (kernel #3) e `-2051.log` (kernel #5, com o 0002, pela RAM via FEL);
- os dois são **idênticos**: luma 12–15 e croma 4–7 zeradas em 880 de 880 MBs, já no quadro 0 (I);
- VPU: 5,4 s para 10 s de vídeo.

**Hipótese do ddr_mode descartada.** O 0002 não fez mal, mas não corrige.

**(b) Erro de leitura/stride descartado:** o quadro 0 desladrilhado (`logs/teste-vpu-20261215-2051-quadro0.png`)
mostra a imagem contínua e alinhada entre as faixas. Não há conteúdo deslocado nem repetido, só as linhas ausentes:
- a cada 16 linhas, 4 linhas verde-claras (8–11: Y certo, UV zero);
- e 4 verde-escuras (12–15: Y e UV zero).

Nos quadros P aparecem algumas linhas 14–15 não-zero, e zeros em 10–11. Isso é compatível com a referência também
sem essas linhas, e não com geometria errada.

**(d) Causa nova, achada na libvdpau-sunxi (`h264.c`):**

```c
if (cedrus_get_ve_version(...) == 0x1625 || decoder->width >= 2048) {
	// Engine version 0x1625 needs two extra buffers
	writel(decoder->width >= 2048 ? 0x5 : 0xa, regs + 0x50);   /* VE_BUF_CTRL */
	writel(extra + 0x50000,        regs + 0x54);                /* deblocking na DRAM */
	writel(extra + 0x50000 + size, regs + 0x58);                /* intra-predição na DRAM */
}
```

O VE do **A13/A10s é a versão 0x1625**. Nele, o buffer de linhas do deblocking e o de intra-predição precisam ficar
**na DRAM em qualquer largura**: `0xa` = `INTRAPRED_EXT_RAM | DBLK_EXT_RAM`. O mainline só faz isso para largura
> 2048; abaixo disso grava `INT_SRAM` (0). Assim, as linhas que o deblocking guarda para gravar depois (as 4 de baixo
de cada MB) nunca saem do VE. Isso bate exatamente com o padrão.

**Correção:** `patches/linux-proposto/0003-media-cedrus-a13-h264-buffers-na-dram.patch`, sobre o 0002, aplica limpo na
árvore `~/build/ainol-a13/kernel-kexec`:
- capability `CEDRUS_CAPABILITY_H264_EXT_BUFS` na variante `sun5i_a13`;
- no `cedrus_h264_start`, aloca os dois buffers com os tamanhos da libvdpau:
  - deblocking: `ALIGN((mbs+32)*192, 4096)`;
  - intra-predição: `ALIGN((mbs+64)*80, 4096)`;
- no `cedrus_h264_setup`, grava `VE_BUF_CTRL = EXT|EXT` e os endereços nos registradores 0x54/0x58;
- o `stop` já libera pelos tamanhos (sem mudança).

**Kernel #6 pronto para teste** (não gravado, não executado): `~/build/ainol-a13/kexec-teste/zImage`, com
0002 + 0003 + KEXEC + XZ, compilado sem avisos (`make -j2 zImage`, nice 15). O #5 ficou guardado em `zImage-5`.

**T1b:** `L=~/build/ainol-a13/kexec-teste RAIZ=nand scripts/04-fel-boot-linux.sh` → `uname -v` = #6 →
`scripts/teste-vpu.sh`. Esperado: "sem o padrão de riscos verdes".

Se falhar, próximos passos, por ordem:
1. conferir a versão do VE: `VE_VERSION`, registrador 0x0f0 >> 16. Exige um `dev_info` no probe; lê com o clock
   ligado;
2. testar um H.264 sem deblocking (x264 `no-deblock`) e um MPEG-2. Não há codificador no notebook: gerar no homelab
   ou baixar um ffmpeg estático.

Os registradores `EXTRA_BUFFER1/2` da libvdpau correspondem ao `neighbor_info`/`pic_info` do mainline, que já os
programa em qualquer largura.

## 8. Rodada 3 (15/12, noite): riscos resolvidos; zero cópia recusada e 480p a 11 q/s

**Situação:** kernel #1 na NAND, com 0002 + 0003: **os riscos sumiram**. O videos 3.0 (REV 6) toca com som.

Sintel 480p (854x480, High):
```
imported bo size is smaller than expected: 224256 (BO) < 229376 (expected)
videos: EGL recusou o dmabuf do VPU (0x3003); uso a cópia para textura
videos: 854x480 VPU->GPU 1 cópia 11.1 quadros/s 72 ms/quadro
```

**Decodificação pura** (gst-launch → fakesink, 240 quadros):
- 480p: **3,3 s** (~72 q/s, 144 jiffies de CPU);
- o VPU sobra, o gargalo é a entrega à GPU.

**Por que a importação falhou:** o lima arredonda para múltiplo de 16 a altura de uma imagem importada e exige
`pitch × altura16 ≤ BO − offset`. No 854x480 o cedrus dá:
- bytesperline 864 (27 ladrilhos);
- Y = 864×480 = 414720 (405 linhas de ladrilho);
- UV = 864×256 = 221184 (216 linhas);
- sizeimage 635904 (BO 638976 com a página).

O UV pedia 224 × 1024 = 229376 bytes, mas só há 224256 depois do offset do UV.

**Correção (videos.c):**
- a imagem GR88 do UV começa `kuv = (16 − nuv%16)%16` linhas **antes** (dentro do Y) e tem `nuv + kuv` linhas,
  terminando exatamente no fim do plano;
- a do Y usa a altura arredondada (avança sobre o UV, que vem logo depois);
- o shader soma `kuv` na linha do UV e usa `1/altura` real;
- antes de importar, confere os limites contra o `maxsize` da memória.

Conferido por cálculo, em fp16, para 854x480, 640x360, 320x180, 426x240 e 1280x720: offsets múltiplos de 64, fim do
UV = sizeimage, 0 erros de linha. O 720p continua na reserva da CPU (largura > 1024: limite do fp16 no `gl_FragCoord`).

**Por que a cópia custava 72 ms:** o buffer do VPU é memória coerente, mapeada **sem cache** na CPU. O
`glTexSubImage2D` do lima reladrilha para o formato do Mali (blocos 16x16) lendo o buffer em pedaços pequenos, e cada
leitura sem cache vai à DRAM: ~620 KB em 72 ms ≈ 9 MB/s. Além disso, a mesma textura sendo regravada enquanto a GPU
ainda desenha o quadro anterior faz o lima esperar.

**Plano B novo:**
- 1 `memcpy` em bloco por plano (a glibc ARMv7 escolhe o memcpy NEON) para um buffer **com cache**;
- `glTexSubImage2D` a partir dele;
- **anel de 3 pares de texturas**, para não esperar a GPU;
- `VIDEOS_STATS=1` agora separa os tempos: `cópia X + textura Y` ms.

Compila sem avisos com o `arm-linux-gcc` (nice).

**Testes (após o build do pacote):**
- **T5:** `VIDEOS_STATS=1 videos /root/Videos/sintel-trailer-480p.mp4`. Esperado: "VPU->GPU zero cópia", ~24 q/s e
  CPU baixa.
- **T6:** o mesmo com `VIDEOS_ZC=0`, para medir o plano B (cópia + textura). Se a cópia ainda passar de ~15 ms, a
  próxima saída é pedir ao cedrus buffers com cache (`V4L2_MEMORY_FLAG_NON_COHERENT`), o que muda o GStreamer.
- **T7:** 180p, 360p e 640x360, para conferir a geometria em alturas não múltiplas de 32.

## 9. Rodada 4 (16/12): o 3.0-7 congelava no 1º quadro com a zero cópia

**Sintoma:**
- 480p, 180p e 360p (caminho da GPU) abrem e param;
- o 720p (caminho da CPU) toca.

**Medido no tablet:**
- `VIDEOS_ZC=1`: congela, o `VIDEOS_STATS` não imprime nada;
- `VIDEOS_ZC=0`: toca a ~12 q/s com cópia 6,7 ms + textura 5 ms (antes eram 72 ms).

**Causa:** o cache de EGLImage fazia `gst_memory_ref` em cada memória do pool. No v4l2codecs, a memória só volta ao
alocador quando o refcount do `GstMemory` zera (`dispose = gst_v4l2_codec_allocator_release`). Depois de usar todos
os buffers (DPB + max(2, min) + 4), o decodificador fica sem saída e para.

**Correção (videos.c, compila limpo, não testado):**
- cache sem ref, identificado por ponteiro + fd + inode do dmabuf (`fstat`). O EGLImage tem a sua própria
  importação, então nunca aponta para memória liberada;
- a sonda de alocação pede `min = 4` buffers (`gst_query_add_allocation_pool`), de folga para o quadro exibido e o
  pendente;
- plano B: o buffer volta ao decodificador logo após o memcpy. A zero cópia segura só o quadro exibido, até o próximo;
- um pipe acorda o laço principal quando chega um quadro (antes ele esperava até 8 ms no `select`).

**Teste T5/T6 de novo:**
- `VIDEOS_STATS=1 videos …480p`: esperado "zero cópia" a ~24 q/s;
- `VIDEOS_ZC=0`: ver se os 12 q/s sobem, já que o buffer agora é solto na hora.

## 10. Rodada 5 (16/12): 12 q/s nos dois caminhos

**Medido com o app instalado (3.0-8, Sintel 480p, `GST_DEBUG=basesink:5`):**
- o fakesink recebe **24 quadros/s no horário**: jitter −32 ms (adiantado), sem QoS e sem descarte no GStreamer;
- depois do arranque (~2 s para alcançar o relógio), a entrega é constante;
- o app exibe ~11,7 q/s com 3 ms de entrega à GPU.

Ou seja, a thread principal leva ~83 ms por ciclo (dois períodos do quadro), e o handoff descarta 1 de cada 2. O
tempo não está no GStreamer nem na entrega à GPU: está no `desenha_video`. A suspeita é o `eglSwapBuffers` com
intervalo 1 no X (DRI + glamor), que inclui esperar a GPU pelo passo 1.

**Mudanças (videos.c, compila limpo, não testado):**
- `eglSwapInterval(0)` por padrão; `VIDEOS_VSYNC=1` volta ao 1;
- `VIDEOS_STATS=1` agora também mostra:
  - quadros recebidos/descartados no handoff;
  - ms de desenho e de swap por quadro;
- `VIDEOS_STATS=2` faz `glFinish` depois do passo 1 e antes do swap, e mostra o tempo real da GPU (só para
  diagnóstico, deixa mais lento);
- shader do passo 1 mais curto: o ladrilho do croma sai do de luma (`ct = (t.x, floor(t.y/2))`). Equivalência
  conferida em fp16, com 0 diferenças.

**Teste T8:**
- `VIDEOS_STATS=1 videos …480p`: esperado ~24 q/s e 0 descartados;
- se não chegar lá, `VIDEOS_STATS=2` diz se o gargalo é a GPU (passo 1) ou o swap;
- se for a GPU, o próximo passo é o passo 1 em meia resolução de croma, ou o 480p reduzido para 640x360.

## 11. Rodada 6 (16/12): o desladrilhar na GPU é lento demais no Mali-400; volta para a CPU (otimizado)

**Medição com `VIDEOS_STATS=2` (3.0-9):**

| Vídeo | Passo 1 na GPU (`glFinish`) | Swap | Resultado |
|---|---|---|---|
| 854x480 | **79,4 ms** | 1 ms | 10 q/s, 28 de 49 descartados |
| 320x180 | 14,4 ms | — | 24 q/s |

São ~190–250 ns por pixel, e o custo cresce com a área. O shader com leituras dependentes em mediump é pesado
demais no Mali-400 com o lima. Para comparar, o caminho CPU do 720p fazia 19 q/s.

**Decisão:** opção (a), a mais leve. O desladrilhar na GPU fica só como teste (`VIDEOS_GPU=1`).

**Padrão novo (videos.c, compila limpo, não testado):**
- o handoff só guarda a referência ao buffer; o trabalho é feito na thread principal, e só para o quadro que vai ser
  exibido (quadro descartado não custa nada);
- `passo_cpu`: cada fileira de ladrilhos (tx × 1024 bytes, contígua) é lida do buffer sem cache com um memcpy em
  bloco (NEON da glibc) para um rascunho com cache (~27 KB). O reembaralhamento em pedaços de 32 bytes sai do
  rascunho e grava Y/UV lineares num buffer com cache. O desladrilhar foi conferido contra a referência em 854x480,
  427x240, 640x360 e 320x90;
- o buffer volta ao decodificador logo em seguida;
- textura linear (LUMINANCE + LUMINANCE_ALPHA) num anel de 3 com `glTexSubImage2D`, sem esperar a GPU, e o shader
  simples YUV→RGB com escala bilinear (o mesmo do 720p);
- `VIDEOS_STATS` mostra "VPU, desladrilha na CPU" e separa cópia/desladrilhar de textura.

**Estimativa para 480p:**
- leitura em bloco ~7 ms (medido no plano B: 620 KB);
- reembaralhamento ~1–2 ms;
- textura ~5 ms;
- desenho/swap: alguns ms.

Total ~15–20 ms por quadro: deve passar de 24 q/s.

**Teste T9:** `VIDEOS_STATS=1` com 480p, 360p, 180p e 720p. Meta: 480p ≥ 24 q/s com CPU total < 60% (`top`).

## 12. Rodada 7 (16/12): "trava ao tocar em Tela cheia" — não reproduzido com xdotool

A rodada 6 foi aprovada pelo Alan: 180p a 720p a 24 q/s, 0 descartados.

**Teste com o 3.0-10 instalado (Sintel 480p, `xdotool` no botão em (668,437)):**
- quatro idas e voltas entre tela cheia e janela: o stats seguiu a 24 q/s sem descartes;
- as capturas mostram o vídeo andando em tela cheia (0:11 → 0:14 → 0:21);
- logo após entrar em tela cheia, a área de vídeo pode ficar preta por ~1–3 s.

**Core por SIGABRT (`salva-core`) + `/proc/PID/maps`:**
- a thread principal estava em `__memcpy_neon`, chamada do `desl_plano` (fileira de 27 ladrilhos do dmabuf para o
  rascunho), ou seja, trabalho normal;
- as threads do GStreamer estavam em espera de futex (normal).

O `videos` gasta ~40% de CPU tanto antes quanto depois, e o Xorg fica ocioso. O painel marcava CPU 90% no total.

**Bug real achado:** tocar no vídeo não esconde a barra. O `vwin` não selecionava ButtonPress; o press subia para a
janela-mãe, que pegava o grab implícito, e o release nunca chegava ao vídeo. Corrigido com `ButtonPressMask` no
`vwin`.

**Diagnóstico novo:** com `VIDEOS_STATS=1`, se passar mais de 2 s sem quadro novo durante a reprodução, aparece
"SEM QUADRO NOVO há X s" com o total de quadros recebidos no handoff, o estado do pipeline, a barra, a tela cheia e o
tamanho.

**Pendente:** reproduzir com toque real:
1. `VIDEOS_STATS=1 videos … 2> /tmp/v.log` num terminal SSH;
2. o Alan toca em Tela cheia;
3. ler o log. Se aparecer "SEM QUADRO NOVO" com o handoff parado, o problema está no GStreamer; com o handoff
   subindo, está no desenho.

Suspeita lateral: a instalação do sistema em segundo plano, durante o teste, pode ter pesado.

## Arquivos
- `patches/linux-proposto/0002-media-cedrus-a13-dram-16-bits.patch`: modo de DRAM de 16 bits (CedarX). **Não resolveu**
  (T1, 15/12); é inócuo.
- `patches/linux-proposto/0003-media-cedrus-a13-h264-buffers-na-dram.patch`: buffers de deblocking/intra-predição na
  DRAM no VE 0x1625 (§7). É a causa provável atual; vai por cima do 0002.
- `buildroot-ext/package/videos/src/videos.c` (3.0) e `videos.mk`: exibição pela GPU, zero cópia.
- `scripts/teste-vpu.sh`: teste no tablet só com o GStreamer do app Vídeos (grava quadros crus em `/tmp`, traz e
  analisa).
- `scripts/analisa-nv12-32l32.py`: conta as linhas zeradas por posição no macrobloco e grava o 1º quadro em PPM.
  Autotestado com quadros sintéticos com e sem o defeito.
