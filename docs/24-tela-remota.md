# Brisa Tela Remota: navegador no homelab, vídeo e som ao vivo no tablet (15/12/2026)

> **Situação (15/12): PROJETO + PROTÓTIPO.** O servidor rodou no notebook em **modo teste** (padrão de vídeo + tique de
> áudio, sem Xvfb e sem navegador, que o notebook não tem) e foi medido em loopback com um cliente de teste. O app do
> tablet **compila** com o `arm-linux-gcc` do Buildroot, mas **não foi instalado nem rodado no tablet**. Nada foi
> integrado ao build (sem `source` no `Config.in`), nada foi publicado, e não houve acesso ao NAS, ao homelab nem ao
> firewall. No tablet só rodaram comandos de leitura por SSH (`ls` de bibliotecas, `/proc/asound/cards`, `free`).

> **16/12: virou projeto à parte, `projetos/brisa-tela/`** (servidor, cliente, documentação de instalação, rede e
> protocolo; repositório `brisa-tela`). **Decisão do Alan:** o servidor roda numa **VM Ubuntu Server 24.04 LTS no
> Proxmox** (Docker dentro da VM, por causa do Chromium só em snap no Ubuntu). Passo a passo:
> `projetos/brisa-tela/docs/instalacao-ubuntu-24.04.md`; portas: `projetos/brisa-tela/docs/rede-e-portas.md`.
> Os caminhos `servidor/tela-remota/` e `buildroot-ext/package/tela/src/` citados abaixo agora são
> `projetos/brisa-tela/servidor/` e `projetos/brisa-tela/cliente/`.

Nome: **Brisa Tela Remota**. Servidor `brisa-tela-servidor` (`projetos/brisa-tela/servidor/`), app `tela`
(pacote `buildroot-ext/package/tela/`, código em `projetos/brisa-tela/cliente/`). A base é a decisão do Alan de 15/12: "servidor Linux processa todo o pesado, grava a
tela, um APP leve acessa esse serviço rodando no servidor e abre a transmissão ao vivo". Este documento substitui o
caminho C (RDP) do `docs/22`, e tem som e vídeo de verdade sem abrir porta nova.

## Resumo

| Pergunta | Resposta |
|---|---|
| Arquitetura | Navegador (Chromium em quiosque) num **Xvfb** de 640x344 + **PulseAudio nulo** → **GStreamer** (`ximagesrc` + `pulsesrc`) → **H.264 Constrained Baseline nível 3.0** (x264 `zerolatency`, sem B-frames, GOP 2 s, 15 qps, ~600 kbit/s) + **Opus** 48 kbit/s → **HTTP pela 8088** (nginx do NAS, `location /tela/`) num formato próprio bem simples (**BTL1**, cabeçalho de 16 bytes por pacote). Toques e texto voltam por **POST** na mesma 8088 e o servidor injeta com **xdotool**. |
| Pronta serve melhor? | **Não, para este tablet.** A mais próxima é Sunshine + moonlight-embedded (C, ARM, Opus, latência ótima), mas exige UDP e 5 portas no FortiGate, não passa pelo nginx, não tem barra de endereço nem gesto de rolar, e o teclado virtual (XTEST) não chega a ela. Fica como **plano B** para um teste de uma sessão (§2). |
| Transporte | **HTTP com fluxo contínuo** (TCP) pela 8088, sem porta nova. A latência do TCP na Wi-Fi é controlada no servidor: fila acima de 300 ms → descarta o vídeo até o próximo quadro-chave e pede um novo (§3). |
| Medido (loopback, notebook) | captura → quadro decodificado **18–21 ms**; comando "x" → mudança visível no quadro decodificado **54 ms** (mediana, 15 qps); RTT do canal de entrada **1 ms**; servidor **18% de um núcleo** x86; banda **69 kbit/s** com a tela quase parada e **~1 Mbit/s** na rolagem contínua (§7). |
| Previsão no tablet | Software (CPU): **640x344 a 15 qps** cabe (~25% de CPU lendo, ~60–75% no pior caso, rolando a tela toda); **426x240 a 25 qps** para vídeo. Toque → tela estimado em **100–150 ms** na Wi-Fi. A medir (§8). |
| Depende do VPU | Só a **resolução cheia** (800x480 a 25–30 qps, perfil `vpu`). O protocolo e o servidor não mudam: o app troca o decodificador pela interface `decod.h` (§4.3). |
| Alan precisa | Escolher **onde** roda (VM Debian no Proxmox ou compose no NAS), aplicar a `location /tela/` no nginx da 8088, gerar o token e as regras `DOCKER-USER` (§9). **Sem UDP e sem porta nova no FortiGate**, se o NAS alcançar a VM. |

## 1. Arquitetura

```
 HOMELAB (contêiner brisa-tela ou VM Debian)                         NAS 192.168.10.30        TABLET 192.168.23.69
 ┌───────────────────────────────────────────────────────────┐      ┌────────────────┐     ┌──────────────────────────┐
 │ Xvfb :99 640x344 ── Chromium --kiosk (CDP 127.0.0.1:9222) │      │ nginx :8088     │     │ app "tela" (C, estacao.h)│
 │ PulseAudio: sink nulo "tela"  ◄── som do Chromium         │      │ location /tela/ │     │ thread fluxo:            │
 │                                                           │      │  allow tablet   │     │  BTL1 → decod.h          │
 │ tela-servidor.py (Python + GStreamer):                    │      │  proxy_buffering│     │   (lavc; VPU depois)     │
 │  ximagesrc ─► compositor(+MARCA) ─► x264enc ─► h264parse ─┼─BTL1─┼► off ───────────┼─────┼►  → 1 quadro pendente   │
 │  pulsesrc tela.monitor ─► opusenc ────────────────────────┤ HTTP │  (8095 interna) │Wi-Fi│   → GLES2 (YUV→RGB, esc.)│
 │  HTTP :8095  GET /tela/fluxo  GET /tela/ts (depuração)    │      │                 │     │  áudio: Opus → ALSA      │
 │              POST /tela/e  ◄── toques/teclas/navegação ◄──┼──────┼◄────────────────┼─────┼─ thread comandos (POST)  │
 │  xdotool (DISPLAY=:99)  ◄── t/r/w/k/s/v/a/f/n             │      └────────────────┘     │ barra: ✕ ◀ ▶ ⟳ endereço ⌨│
 └───────────────────────────────────────────────────────────┘                             └──────────────────────────┘
```

- **Uma sessão, um espectador.** Um segundo cliente derruba o primeiro (o tablet que reconecta não briga com a
  conexão velha). Perfil do navegador num volume: cookies e logins persistem.
- **Nada de proxy aberto para a LAN:** o navegador do contêiner só sai para a Internet (§6).

## 2. Alternativas prontas, comparadas antes de fazer a nossa

| Opção | Cliente no A13 | Vídeo/som | Rede | Toque/teclado | Veredito |
|---|---|---|---|---|---|
| **Sunshine + moonlight-embedded** | C, roda em ARM; decodifica por FFmpeg (software) ou por plataformas de hardware (MMAL, i.MX, Rockchip MPP, `v4l2m2m` **stateful**; o cedrus é **stateless**, então VPU não); saída SDL ou X11/EGL | H.264/HEVC com FEC, **Opus**; latência excelente | **UDP 47998–48000 + TCP 47984/47989/48010**: 5 portas no FortiGate, nada pelo nginx; pareamento por PIN | lê o teclado/mouse direto do **evdev** (o svkbd injeta por XTEST e não chega); com `-platform sdl` passa pelo X, mas o toque vira mouse relativo; sem endereço, voltar, rolar por arraste | **Plano B** (uma sessão de teste), se a nossa empacar. Sunshine no contêiner também pede `/dev/uinput` |
| Neko (m1k1o/neko) | precisa de navegador com **WebRTC** | ótimo | UDP (WebRTC) | bom num navegador | **não roda** no NetSurf; um cliente WebRTC nativo (DTLS/SRTP/ICE) é pesado demais |
| x11vnc / TigerVNC | viewer VNC (FLTK) | **sem codec H.264** (Tight/JPEG), **sem som** | TCP 5900 | mouse | **não** (pior que RDP, já descartado no `docs/22`) |
| xpra | cliente Python + GTK3 (pesado) ou HTML5 | x264/vpx + som | TCP | — | **não** (512 MB de RAM) |
| xrdp + FreeRDP (GFX/AVC420) | FreeRDP (~8 MB, não está na loja) | H.264 por software + conversão RGB na CPU | TCP 3389 (porta nova) | toque = mouse, arrastar seleciona | possível, mas pesado e sem gestos; era o caminho C do `docs/22` |
| WRP (`docs/22` B) | NetSurf (já existe) | imagens, **sem vídeo nem som** | HTTP 8088 | clique em imagem | complementar (leitura), não resolve vídeo |
| **Nossa (Brisa Tela Remota)** | ~47 KB (sem símbolos) + libavcodec (bib da loja) | H.264 Baseline + Opus, perfis por resolução | **HTTP 8088, sem porta nova** | toque nativo: tocar, arrastar = rolar, segurar = botão direito, svkbd, endereço/voltar | **escolhida**: ~560 linhas de Python + ~1.000 de C, encaixa na interface do VPU |

Conclusão honesta: nenhuma pronta atende ao mesmo tempo a **8088 sem porta nova**, o **toque** (rolar por arraste, teclado
virtual por XTEST) e o **VPU stateless** do A13. O Moonlight ganha em latência e robustez de rede (UDP + FEC) e vale como
experiência se a nossa não ficar boa na Wi-Fi, mas aí a decisão de abrir UDP no FortiGate volta para o Alan.

## 3. Transporte

| Transporte | Passa pela 8088? | Latência na Wi-Fi | Perda de pacote | No tablet | Escolha |
|---|---|---|---|---|---|
| RTP/UDP (H.264 + Opus) | não (UDP, porta nova) | a menor | quadro corrompido até o próximo IDR (precisa NACK/FEC) | jitter buffer próprio, ~300 linhas | não (porta nova) |
| SRT | não (UDP) | baixa, com ARQ (latência fixa ≥120 ms) | recupera | +libsrt | não |
| MPEG-TS por HTTP | sim | TCP: engasga na perda; o multiplexador TS soma atraso | TCP recupera | libavformat (demux) | só **depuração** (`/tela/ts`, ffplay/mpv) |
| WebSocket | sim (com `Upgrade` no nginx) | igual ao HTTP (TCP) | TCP | +~150 linhas de quadros WS | desnecessário: um sentido só basta |
| **HTTP com fluxo BTL1** + POST para entrada | **sim** | TCP, com **descarte no servidor** | TCP recupera; o atraso vira descarte | ~250 linhas (`rede.c`), sem biblioteca | **escolhido** |

**Formato BTL1** (big-endian): `tipo(1) flags(1) reservado(2) tamanho(4) carimbo_us(8)` + dados.
Tipos: `I` informação (`w=640 h=344 qps=15 ... audio=opus/48000/2`), `V` uma unidade de acesso H.264 Annex-B
(`flags&1` = quadro-chave; SPS/PPS repetidos em cada IDR), `A` um pacote Opus (ou MP2), `K` "vivo" (a cada 1 s sem
dados). O carimbo é o relógio MONOTONIC do servidor no instante da **captura**; o app acerta o relógio pelo ping.

**Por que dá certo em TCP:**
- `GET .../fluxo HTTP/1.0`: o nginx não usa *chunked* e os bytes chegam crus;
- `proxy_buffering off` + `X-Accel-Buffering: no`: o nginx não segura o fluxo;
- `TCP_NODELAY` dos dois lados. Sem ele o Nagle somava 40 ms em cada POST (medido: RTT de 41 → 1 ms);
- **descarte no servidor:** `SO_SNDBUF` de 64 KB, e a fila fica no Python, onde dá para medir. Se o pacote mais velho
  passa de 300 ms (`TELA_ATRASO_MAX_MS`), o vídeo da fila vai fora, o servidor espera o próximo quadro-chave e pede um
  ao codificador (`GstForceKeyUnit`). O áudio velho também é descartado. Testado com um cliente limitado a 40 kB/s:
  23 descartes em 6 s, sem a fila crescer;
- o app reconecta sozinho (5 s sem bytes = conexão morta; o servidor manda `K` todo segundo).

**Canal de entrada:** `POST /tela/e`, conexão mantida (keep-alive), uma linha por comando. Coordenadas em pixels da tela
**remota** (o app converte).

| Comando | Faz | Comando | Faz |
|---|---|---|---|
| `t x y` | toque = clique esquerdo | `r x y` | toque longo = clique direito |
| `d/m/u x y` | aperta/move/solta (arrastar de verdade; fase 4) | `w dx dy` | rolar (dentes da roda; o app manda 1 a cada 40 px de arraste) |
| `k tecla` | tecla X (`Return`, `BackSpace`, `ctrl+l`) | `s texto` | digita texto UTF-8 |
| `n endereço` | abre o endereço (ou busca no DuckDuckGo HTML) | `v` / `a` / `f` | voltar / avançar / recarregar |
| `i` | responde `u <url>\t<título>` | `p id t` | ping: responde `p id t <relógio do servidor>` |
| `c` | pede quadro-chave | `x` | **MARCA**: inverte um quadrado preto de 24x24 no canto (medição) |

## 4. Servidor (`servidor/tela-remota/`)

### 4.1 Sessão e captura
- `sessao.sh`: Xvfb `-screen 0 640x344x24` + PulseAudio só com `module-null-sink sink_name=tela` (o servidor lê
  `tela.monitor`) + Chromium em laço (se cair, sobe de novo) + `exec tela-servidor.py`.
- **Chromium** em quiosque, com CDP em `127.0.0.1:9222` (só dentro do contêiner): `/json/list` dá a URL e o título,
  `/json/new?<url>` (PUT) abre o endereço. Flags principais: `--kiosk --force-device-scale-factor=1
  --disable-smooth-scrolling` (rolar com animação gasta quadros e banda) `--autoplay-policy=no-user-gesture-required
  --overscroll-history-navigation=0 --disable-gpu --disable-dev-shm-usage`. `TELA_UA` com um user-agent de celular faz
  os sites mandarem a versão leve. `TELA_NAVEGADOR=firefox` também funciona (endereço por `firefox --new-tab`, sem
  título).
- Por que **Xvfb** e não Weston headless/cage: o `ximagesrc` e o `xdotool` são diretos e maduros; no Wayland a injeção
  precisaria de protocolo de teclado/ponteiro virtual (wlroots) ou uinput, e a captura de PipeWire/portal. O Xvfb com
  Chromium usa ~0,5–1 GB de RAM por sessão.

### 4.2 Codificação (valores padrão; todos por variável de ambiente)

| Item | Valor | Por quê |
|---|---|---|
| Vídeo | H.264 **Constrained Baseline**, nível 3.0, **sem B-frames**, CAVLC (`cabac=0`), sem `8x8dct`/`weightp` | o mais barato de decodificar em software no Cortex-A8; e o cedrus decodifica |
| Codificador | `x264enc tune=zerolatency speed-preset=superfast` (contêiner); `openh264enc usage-type=screen complexity=low` (reserva; foi o usado no notebook, que não tem x264) | zero lookahead, slices em threads, saída quadro a quadro |
| Resolução / qps | **640x344 a 15 qps** (texto); 426x240 a 25 qps (vídeo); 800x480 a 25 qps só com VPU | 640x344 escala ×1,25 até 800x430 (a área abaixo da barra) |
| Taxa | 600 kbit/s, VBV de 0,5 s (`vbv-maxrate` = 1,3×) | tela parada custa quase nada (69 kbit/s medido); rolar a tela inteira estoura no openh264 (~1 Mbit/s) |
| GOP | 2 s (`key-int-max = 2 × qps`) + quadro-chave sob demanda (`c`, descarte, conexão nova) | recuperação rápida sem rajadas grandes |
| Nível | 3.0 vale até 640x344 a 30 qps e 800x480 **a 27 qps**; 800x480 a 30 qps precisa do 3.1 | conta de macroblocos (1.500 MB/quadro) |
| Áudio | **Opus 48 kbit/s, quadros de 20 ms**, 48 kHz estéreo | ver abaixo |

**Áudio, qual decodifica leve no A13:** o FFmpeg 4.4 da imagem tem os decodificadores `opus` (nativo, ponto flutuante,
sem otimização NEON em ARM 32 bits), `aac` e `mp2/mp3`; não tem o `libopus`. Estimativa (a medir, §8) num Cortex-A8
de 1 GHz: **Opus 48k estéreo ~4–8%**, AAC-LC 96k ~3–5%, **MP2 128–192k ~1–2%** (o mais leve, porém o dobro da banda e
mais atraso por quadro). Escolha: **Opus** (atraso baixo, qualidade boa a 48 kbit/s, aguenta perda); se a medição der
mais que ~8%, o servidor troca para **MP2** (`TELA_AUDIO=mp2`) e o app já entende os dois. Outra opção é ligar o
`libopus` (que tem NEON) no FFmpeg do Buildroot (`BR2_PACKAGE_OPUS` + `--enable-libopus`).

### 4.3 Interface com o VPU (combinar com quem conserta o cedrus)
`buildroot-ext/package/tela/src/decod.h` define o contrato: `envia(AU Annex-B, carimbo, chave)`, `pega(&Quadro)` sem
bloquear, `solta(&Quadro)` de qualquer thread e `rapido(liga)` opcional. Formatos de quadro:

| Formato | Quem entrega | Desenhista (`desenho-gl.c`) |
|---|---|---|
| `QF_I420` | `decod-lavc.c` (software, **pronto**) | 3 texturas L8 do tamanho do passo do libavcodec (sem cópia extra) |
| `QF_NV12` | VPU com desladrilhamento já feito, ou outro decodificador | Y L8 + UV L8A8 (**pronto**) |
| `QF_NV12_32L32` | `decod-vpu.c`, 1ª etapa (GStreamer `v4l2slh264dec`, como o `videos`) | desladrilha na CPU (~1 ms/quadro) e cai no NV12 (**pronto**) |
| `QF_DMABUF_32L32` | `decod-vpu.c`, 2ª etapa | **a fazer**: trazer do `videos` 3.0 a importação EGL R8/GR88 "um ladrilho por linha" + desladrilhar no shader (`docs/23` §4) |

O servidor já manda o que o VPU precisa: Baseline, sem reordenação, SPS/PPS em cada IDR. Quando o VPU funcionar,
basta o perfil `vpu` no servidor (`TELA_LARG=800 TELA_ALT=480 TELA_QPS=25 TELA_KBPS=1500`).

## 5. App no tablet (`buildroot-ext/package/tela/`)

- **C + cairo + `estacao.h`**, ~1.000 linhas em 6 módulos: `tela.c` (janela, barra, gestos), `rede.c` (HTTP),
  `decod-lavc.c`, `decod-vpu.c` (vazio, ver §4.3), `desenho-gl.c` (GLES2), `audio.c` (Opus/MP2 → ALSA).
  Compila com `arm-linux-gcc` (47 KB sem símbolos). Depende de libX11, cairo, EGL/GLESv2 (já na imagem),
  **libavcodec/libavutil** (FFmpeg 4.4; não está na imagem, viria como `bib-ffmpeg` da loja, a mesma do mpv) e alsa-lib.
- **Threads, nenhuma em laço ocupado:**
  - **fluxo:** bloqueada no `read` do socket. Decodifica e publica **1 quadro pendente**; se a tela não acompanhou,
    fica o mais novo. Acorda a principal por um pipe;
  - **comandos:** dorme numa condição. Manda os comandos em lote e faz ping a cada 2 s;
  - **áudio:** dorme no `snd_pcm_writei`. Espera 60 ms de pacotes antes de tocar e, acima de 300 ms de fila,
    descarta o excesso;
  - **principal:** `select(X, pipe)` com prazo de 1 s (a barra se redesenha no máximo 1x por segundo).

  Com a janela coberta (`VisibilityFullyObscured`), a thread do fluxo **fecha a conexão** e dorme: o app escondido
  não gasta CPU nem rede.
- **Decodificação adaptativa:** se a média passar de 50 ms por quadro, o app desliga o filtro de desblocagem
  (`skip_loop_filter`, cerca de 20–30% mais rápido, com blocos visíveis) e religa abaixo de 25 ms.
- **Barra (alto, 56 px, alvos de 48–52 px):** ✕ Sair · ◀ Voltar · ▶ Avançar · ⟳ Recarregar · **endereço** (título +
  linha de estado: latência, RTT, qps, kbit/s, decodificador) · ⌨ Teclado · ⤢ Tela cheia. Fica em cima porque a faixa
  de baixo do touch é imprecisa.
- **Endereço:** tocar abre o campo com o texto todo selecionado, o `est_foca` e o `teclado mostrar`. Enter ou "Ir"
  abre o endereço; Colar e toque longo (Copiar/Colar/Selecionar tudo) seguem o `estacao.h`.
- **Gestos no vídeo:**
  - **tocar** = clique na posição do **apertar** (o dedo deriva ao soltar);
  - **arrastar** (>14 px) = rolar (1 dente da roda a cada 40 px, `tela_passo_rolagem` no `estacao.conf`);
  - **segurar** = clique direito. É o botão 3 do `toque-longo`, então o `tela` **precisa entrar na lista `NATIVOS`**
    do `toque-longo.c` (mudança de imagem);
  - **⌨:** liga o teclado virtual. As teclas vão para a página remota (texto por `s`, especiais por `k`), e "Colar"
    cola na página o texto da área de transferência do tablet.
- **Tela não apaga** enquanto conectado e visível (SIGUSR1 ao `standby-tela` a cada 20 s, como o Controle).
- **Instância única** (`est_ja_aberto`), janela normal do Matchbox (o teclado-dock encolhe a janela; o vídeo se ajusta
  mantendo a proporção) e botão de tela cheia.
- **Configuração:** `/mnt/sd/tela.conf` (`servidor=http://192.168.10.30:8088/tela`, `token=...`, chmod 600), modelo em
  `tela.conf.exemplo`. Depois: um campo em Configurações → Sistema, como o endereço da loja.
- **Medição no próprio app:** `TELA_MEDE=1` manda a MARCA a cada segundo e mostra "toque→tela" na barra (com o
  servidor em `TELA_MODO=teste`).

## 6. Segurança e rede

- **Nada exposto para fora:** o serviço escuta em `127.0.0.1:8095` (compose no NAS) ou no IP da VM, liberado só para o
  NAS. O tablet só fala com o nginx da 8088 (`nginx-tela.conf`): `allow 192.168.23.69; allow <LAN>; deny all;`,
  `limit_req` no `/tela/e`. Fora de casa, só pela VPN.
- **Token:** `X-Tela-Token` (ou `?t=`), comparado em tempo constante. No servidor, num `.env` fora do projeto
  (`tela.env.exemplo`); no tablet, no `/mnt/sd/tela.conf` (600), como o `nas.conf`. Opcional: `auth_basic` do nginx
  por cima.
- **O navegador remoto é um proxy para a Internet:** a rede do contêiner não pode alcançar a LAN. Regras para o Alan
  aplicar no host (exigem root):
  ```
  # sub-rede da rede "tela" do compose (docker network inspect tela-remota_tela), ex.: 172.30.0.0/24
  iptables -I DOCKER-USER -s 172.30.0.0/24 -d 10.0.0.0/8     -j REJECT
  iptables -I DOCKER-USER -s 172.30.0.0/24 -d 192.168.0.0/16 -j REJECT
  iptables -I DOCKER-USER -s 172.30.0.0/24 -d 172.16.0.0/12  -m conntrack ! --ctstate ESTABLISHED,RELATED -j REJECT
  ```
  (o DNS do Docker, 127.0.0.11, continua funcionando). Numa VM dedicada, o mesmo vale no firewall do Proxmox.
- **Entrada validada:** teclas só `[A-Za-z0-9_+]`, coordenadas limitadas à tela, endereço só `http`/`https` (nada de
  `file:`, `chrome:`, `javascript:`), no máximo 200 linhas e 64 KB por POST.
- **Chromium sem sandbox no Docker** (`TELA_SEM_SANDBOX=1`, padrão do Dockerfile): o contêiner é a barreira
  (`no-new-privileges`, usuário sem root, limite de memória e CPU). Numa VM, dá para ligar o sandbox.

## 7. Medições do protótipo (notebook, loopback, 15/12)

Como foi: `servidor/tela-remota/prototipo-mede.sh 20` (3 cenários de 20 s, servidor e cliente com `nice -n 15`,
tudo encerrado no fim; logs em `logs/tela-remota-20261215-2017.log` e `-2018.log`). Servidor em **modo teste**
(`videotestsrc` + `audiotestsrc`, codificador **openh264**, porque o notebook não tem x264, ffmpeg, Xvfb nem Chromium);
cliente `cliente-teste.py` (GStreamer: `openh264dec` + `opusdec`, sem janela e sem som). Carga do notebook antes:
load 2,3–2,8.

| Cenário | Resolução / qps / alvo | Conteúdo | Banda vídeo | Captura → decodificado (mediana / p95) | MARCA "x" → quadro decodificado | CPU servidor |
|---|---|---|---|---|---|---|
| A | 640x344 / 15 / 600k | **rolagem contínua** (pior caso) | 982 kbit/s | 20 / 24 ms | 26 ms (n=9, detecção ruidosa no padrão que rola) | 18% |
| B | 640x344 / 15 / 600k | quase parado (bola) | **69 kbit/s** | 18 / 21 ms | **54 / 66 ms** (n=16) | 18% |
| C | 426x240 / 25 / 500k | rolagem contínua | 763 kbit/s | 21 / 23 ms | 16 ms (n=3) | 19% |

Outros resultados:
- RTT do POST: **1 ms**. Era 41 ms antes do `TCP_NODELAY` no servidor: o Nagle segurava a resposta.
- Os quadros chegaram completos (15,0 e 25,0 qps), com 1 quadro-chave a cada 2 s. O `/tela/ts` gerou MPEG-TS válido
  (`gst-discoverer`: H.264 Constrained Baseline + Opus).
- O `rede.c` do app (compilado para o notebook num teste sem X) leu o fluxo e as respostas do servidor. Token errado
  deu `-2` (recusado).
- O descarte foi testado com um cliente limitado a 40 kB/s: 23 descartes, a fila não cresceu.
- O áudio de teste saiu com 9 kbit/s (tique com silêncio: o Opus quase não gasta). Som contínuo vai a ~48 kbit/s.

**Leitura dos números:**
- **Toque → imagem.** No loopback, o que sobra é esperar o próximo quadro (0–67 ms a 15 qps, média ~33 ms), mais
  ~20 ms de codificar, enviar e decodificar. Daí os 54 ms do cenário B, que é o número confiável.
- **Previsão para o tablet**, somando:
  - Wi-Fi: 2 × 2–5 ms;
  - decodificação no A13: 15–40 ms por quadro de 640x344;
  - envio para a GPU e desenho: ~5–10 ms;
  - latência do próprio touch e da tela.

  Total: **~100–150 ms** de toque a imagem. É bom para navegar; para vídeo, o que conta é a fluidez, não o atraso.
- **Banda:** com a tela parada, quase nada. Rolando a tela toda, o openh264 estourou o alvo (982 em vez de 600 kbit/s).
  O x264 com VBV deve segurar perto do alvo (a medir no contêiner). Mesmo 1 Mbit/s é folgado na Wi-Fi do tablet
  (10–30 Mbit/s).
- **CPU do servidor:** ~18% de um núcleo x86 com openh264 + compositor + Python. Somando o Chromium, uma sessão cabe
  em 2 vCPU e 1,5 GB.

## 8. O que falta medir no tablet (sem alterar o sistema ao vivo)

Pelo fluxo do projeto, o app só roda no tablet como **pacote da loja** (nunca binário em `/tmp`). Na fase 2:
1. receita `tela` (+ `bib-ffmpeg`) na loja, publicar e instalar pela loja;
2. com o servidor em modo teste no notebook (`TELA_MODO=teste`, porta local; o tablet alcança o notebook? Se não, o
   servidor tem que estar atrás da 8088 do NAS, ou seja, depois da fase 1), rodar `TELA_MEDE=1 tela` e anotar:
   - CPU (`top`) com 640x344/15 e 426x240/25, nos conteúdos "rolar" e "bola";
   - quadros por segundo exibidos;
   - "toque→tela";
   - CPU do áudio: Opus vs. MP2, com `TELA_AUDIO=mp2`.
3. Critério: **CPU < 70% rolando, < 30% lendo, 0 engasgos de som**. Senão, baixar para 534x288 ou 12 qps, ou MP2.

## 9. Plano em fases

| Fase | O quê | Quem | Situação |
|---|---|---|---|
| 0 | Projeto, servidor (modo teste e real), cliente de medição, app (compila), medições em loopback | nós | **feito (15/12)** |
| 1 | Subir o contêiner no homelab + `location /tela/` na 8088. Testar do notebook pela Wi-Fi (192.168.23.57 → NAS:8088, o mesmo caminho do tablet) com `cliente-teste.py` e com `ffplay "http://192.168.10.30:8088/tela/ts?t=…"` (`TELA_TS=1`) | **Alan** (instalar, nginx, token, `DOCKER-USER`), nós (ajustes do x264, Chromium) | depende das decisões |
| 2 | App no tablet pela loja: receita `tela` + `bib-ffmpeg` + ícone (`scripts/gera-icone.py`); `tela` na lista `NATIVOS` do `toque-longo` (imagem); campo servidor/token em Configurações; medições do §8; caderno de testes (`docs/13`) | nós; testes no tablet: Alan | — |
| 3 | VPU: `decod-vpu.c` (1ª etapa `QF_NV12_32L32`, 2ª zero cópia `QF_DMABUF_32L32`) e perfil `vpu` 800x480 | quem conserta o cedrus + nós | depende do `docs/23` |
| 4 | Refinamentos: resolução que acompanha o teclado (o servidor redimensiona o Xvfb/Chromium quando o dock abre), taxa adaptativa (descartes → baixa a taxa), modo "arrastar de verdade" (`d/m/u`, para controles deslizantes e seleção), favoritos, só áudio com a tela apagada | nós | — |

## 10. Decisões do Alan

1. ✅ **Onde roda (Alan, 16/12):** VM Ubuntu Server 24.04 LTS no Proxmox, com o contêiner dentro (instalador
   `projetos/brisa-tela/servidor/instalar-ubuntu.sh`).
2. **Porta interna:** 8095 (sugestão). Se for VM, o NAS alcança a VM pela LAN? Se sim, **o FortiGate não muda**. Se
   não, abrir NAS → VM:8095/TCP (LAN → LAN, não a Wi-Fi).
3. **Nada de UDP nem porta nova para a Wi-Fi.** Só se um dia quisermos testar o Moonlight (plano B): UDP
   47998–48000 + TCP 47984/47989/48010, do tablet para a VM.
4. **Token:** gravado no `/mnt/sd/tela.conf` (como o `nas.conf`) ou pedido a cada uso? Somar `auth_basic` no nginx?
5. ✅ **Navegador (Alan, 16/12: "pense em versões LTS"):** **Firefox ESR** (suporte estendido; o Chromium não tem LTS).
   URL e título lidos do arquivo de sessão (`recovery.jsonlz4`, leitor LZ4 em Python puro, testado com um Firefox de
   verdade); endereço enviado à instância em execução. Chromium continua como opção (`TELA_NAVEGADOR=chromium`).
6. **Perfil padrão:** 640x344 a 15 qps (texto legível) ou 426x240 a 25 qps (vídeo mais fluido, texto ruim)? Dá para
   trocar por botão na fase 4.
7. **Tela acesa** enquanto conectado (gasta bateria; hoje é o padrão)?
8. **Nome e projeto (16/12):** "Brisa Tela Remota", projeto à parte `brisa-tela` (Alan: "talvez faça sentido virar um
   projeto à parte"; recomendado, estrutura já montada; repositório `Brisa-OS/brisa-tela` criado em 16/12, privado).
9. **Prioridade** frente ao `docs/22`: este projeto cobre o caminho C (RDP) e, em 240p, também o YouTube dentro do
   navegador remoto. O "tubo" (A) continua mais leve para vídeo longo, com HLS em cache, avançar e voltar.

## Arquivos

| Caminho | O que é |
|---|---|
| `servidor/tela-remota/tela-servidor.py` | servidor (HTTP + GStreamer + injeção), modos `real` e `teste` |
| `servidor/tela-remota/sessao.sh` | Xvfb + PulseAudio nulo + navegador (laço) + servidor |
| `servidor/tela-remota/Dockerfile`, `docker-compose.yml`, `tela.env.exemplo` | contêiner (rascunho, **não construído**) |
| `servidor/tela-remota/nginx-tela.conf` | `location /tela/` para o site `loja-a13` (8088) |
| `servidor/tela-remota/cliente-teste.py`, `prototipo-mede.sh` | cliente de medição e roteiro de teste em loopback |
| `buildroot-ext/package/tela/src/` | app: `tela.c`, `rede.[ch]`, `decod.h`, `decod-lavc.c`, `decod-vpu.c`, `desenho-gl.[ch]`, `audio.[ch]`, `Makefile` |
| `buildroot-ext/package/tela/Config.in`, `tela.mk`, `tela.conf.exemplo` | pacote (fora do build: sem `source`) |
| `logs/tela-remota-20261215-2017.log`, `-2018.log` | medições |

Para repetir a medição: `servidor/tela-remota/prototipo-mede.sh 20 ABC` (precisa de `python3-gi` e do GStreamer com
`openh264` ou `x264`, `opus`, `mpegtsmux`; sem sudo).

## Repensar (19/12) — estudo e proposta (frente A12)

> Pedido do Alan (17/12): "digitar pela rede é ruim; repensar o app". A Tela Remota ficou pausada na 0.5-2 (18/12,
> TR18–TR25 aprovados). Este estudo não muda nada em produção; a única mudança de código é a chave
> celular/computador (abaixo), que entra no próximo build/deploy da sessão principal.

### 1. O que medimos e o que dói

| Medida / relato | Valor | Fonte |
|---|---|---|
| toque → tela (Wi-Fi) | **161 ms** (alfa 0.1); 24 qps e 1,2 Mbit/s no perfil vídeo com VPU | diário 16–17/12 |
| app no tablet | 19% de CPU (software), **43%** (VPU + desladrilhar, 24 qps) | diário 17/12 |
| servidor | 17% de um núcleo + Firefox (~734 MB; contêiner com 3 GB) | roteiro |
| Wi-Fi no lugar de uso | −69…−73 dBm, ping 2–115 ms (picos) | diário 17/12 |
| **digitação tecla a tecla** | cada letra = POST + xdotool + quadro de volta: ~160–300 ms por letra, **letras perdidas** (xdotool remapeia o teclado do X) | diário 17/12 14h |
| campo local (0.4-7) | resolveu a perda (texto inteiro pela extensão, `insertText`), mas o usuário **não vê a página enquanto digita** e o campo **substitui** o texto do site | diário 17/12 |
| teclado e tamanho da tela | abrir o teclado encolhia a área → o servidor recriava a tela (1–2 s parado); 0.4-8 só encolhe o quadro | diário 17/12 19h |

Conclusão: o problema não é a banda nem o vídeo (o VPU resolveu), é que **toda interação fina (digitar, selecionar,
rolar com precisão) atravessa a rede duas vezes** e depende de pixels. O app é bom para **ver** (vídeo, páginas
pesadas) e ruim para **escrever**.

### 2. Alternativas

| # | Alternativa | Como | Leveza no tablet | Custo de fazer | Resolve a digitação? |
|---|---|---|---|---|---|
| **R1** | **Campo local "IME"** (evolução do 0.4-7) | o campo local fica **sobreposto ao campo da página** (posição vinda da extensão), mostra o texto que já existe (a extensão manda `value`), e envia **a cada palavra/pausa de 300 ms** (`insertText` incremental), não só no fim | igual a hoje | baixo (extensão + tela.c) | **sim**: eco local imediato, a página recebe em lote |
| **R2** | **Modo leitura** | o servidor extrai o artigo (Readability do Firefox/`readability-lxml`) e manda **texto + imagens reduzidas** (HTML simples); o tablet mostra num visualizador nativo (cairo, rolagem local a 60 qps, zero rede para rolar) | muito leve (texto) | médio | não se aplica (leitura) |
| **R3** | **Navegador local + servidor só para o pesado** | NetSurf (já na imagem) para sites simples e formulários; botão "abrir na Tela Remota" para os pesados (JS, vídeo); o servidor também pode servir de **proxy que limpa** a página (uBlock + modo celular) para o NetSurf | NetSurf já existe | baixo/médio | **sim** para sites simples (tudo local) |
| **R4** | **Renderização no servidor tipo Opera Mini/Browsh** | o servidor tira **uma imagem da página inteira** (PNG/WebP em paleta) + **mapa de links e campos** (retângulos); o tablet rola localmente a imagem, toque num link = navega, toque num campo = campo nativo; vídeo continua pelo fluxo atual | leve (imagem estática; sem decodificar vídeo para ler) | médio/alto | **sim** (campos nativos) e a rolagem fica local |
| **R5** | **Otimizar o BTL1** | quadros só quando a tela muda (já quase), região alterada, perfil de leitura a 5 qps, teclado sem recriar a tela | igual | baixo | **não** (a latência por letra continua) |

### 3. Recomendação (fases)

1. **Fase 1 — R1 (campo IME) + chave celular/computador** (0.6): menor custo e ataca exatamente a reclamação. O texto
   aparece na hora no tablet, sobre o campo da página; o servidor recebe por palavra. Senha continua em bolinhas e
   nunca em log.
2. **Fase 2 — R4 "modo página"** (0.7): para ler e preencher sem vídeo, a página vira imagem + mapa de links/campos,
   com rolagem **local** (acaba o "rolar pela rede"). O modo vídeo atual entra só quando a extensão detecta `<video>`
   tocando (a 0.4 já detecta) ou pelo botão ▶.
3. **Fase 3 — R2 modo leitura** (botão 📖 na barra) e **R3** integração com o NetSurf (abrir aqui ↔ abrir no tablet).
4. **R5** entra aos poucos junto das fases (sem projeto próprio).

Com as fases 1–2 a Tela Remota deixa de ser "um espelho" e vira um **navegador remoto com interação local**: só
vídeo e páginas pesadas atravessam a rede como pixels.

### 4. Decisões para o Alan
1. Aprovar a ordem **R1 → R4 → R2/R3** (ou escolher outra).
2. R4: aceitar que o "modo página" seja o **padrão** ao abrir (o vídeo ao vivo só quando há vídeo)?
3. R3: o NetSurf continua como navegador leve do sistema e a Tela Remota vira o "navegador pesado" (dois apps), ou
   um app só com os dois modos?

### 5. Feito nesta frente (19/12): chave "Sites na versão de computador"
- **App** (`projetos/brisa-tela/cliente/tela.c`, receita `tela` REV 3): 6ª opção no ⚙ (`tela_computador`, padrão
  desligado = celular, zona 965). Ao abrir e a cada troca o app manda o comando **`A celular|computador`**.
- **Servidor** (`tela-servidor.py`): `define_ua()` grava `/tmp/tela-ua`, guarda a página atual em `/tmp/tela-reabre`
  e fecha o Firefox com SIGTERM **só se o modo mudou**; o laço do `sessao.sh` reabre em ~2 s com o `user.js` novo,
  na mesma página. O `TELA_UA` do ambiente continua valendo enquanto o app não mandar nada.
- Compilado cruzado sem erro; **não publicado**: falta o build (03) e o deploy do servidor (scp dos 2 arquivos para
  `/opt/brisa-tela` + `docker compose up -d --build`), feitos pela sessão principal. Teste: TR26 no `docs/13`.

## Navegador (23/12) — decisão do Alan e andamento (R1 → R4 → R2/R3)

### Decisão do Alan (23/12)
- Seguir **R1 → R4 → R2/R3** num **app só** de navegação: a Tela Remota evolui para o **"Navegador"** do Brisa (o app
  continua sendo o `tela`, repositório `brisa-tela`).
- **Despacho:** vídeo → app **Vídeos** (`--rede`) ou **Brisa YT** (YouTube); só texto/documento (EPUB/CBZ, PDF, TXT) →
  programa local (Livros, MuPDF, Editor), baixando se preciso; navegação → **modo página (R4) como padrão**, R1 para
  digitar, R2 (modo leitura) para artigos, e o vídeo ao vivo só quando necessário (vídeo na página ou botão).
- Medir: tempo até a 1ª página, KB por página, CPU do tablet parado e rolando. Teste automatizado em cada fase.

### Correção do Alan (23/12, vale sobre a decisão acima)
- **Todos os navegadores que já existem ficam** (NetSurf e os da loja), intactos no menu e na loja. Nada de tirar o
  NetSurf do menu nem fundi-lo no nosso app.
- O nosso pode ser o **padrão**, mas com **opção de escolher outro**: Configurações → "Navegador padrão", com a lista
  dos instalados (o nosso depende do servidor; os outros funcionam sem rede).
- Todo app que abre link usa o navegador padrão por **um comando único** (`abre-link URL`), nunca um navegador fixo.
- **Sem servidor** (Wi-Fi fora, servidor fora do ar): o nosso avisa e oferece abrir no navegador que funciona sem rede.

### Andamento
**R1 — campo local (0.6, 23/12).** Ao tocar num campo da página (ou no ⌨), um campo NOSSO abre exatamente por cima dele
(retângulo do campo em pixels da tela, vindo da extensão: `F tipo x y w h multi\tdica\tvalor`), já com o texto que estava
lá (senha: nunca vem). O texto vai a cada palavra/pontuação ou 300 ms de pausa pelo comando novo `T` (troca o valor do
campo pela extensão: `select` + `insertText`, dispara `input`); Enter = `E` (texto + Enter). Multilinha com `\x1f`.
Barra durante a edição: Cancelar (volta o original) · dica · olho · Enviar/Pronto. ⋮ = Mais opções (Avançar, Recarregar,
Texto ±, Tela cheia, Configurações, Abrir em outro navegador, Modo leitura). `tela URL` abre o endereço.

**R4 — modo página (0.7, padrão).** `GET /tela/pagina?w=&h=` devolve o mapa da página inteira (tamanho, pedaços de 1024 px,
links/campos/botões com posição e href) e `GET /tela/pagina/<id>/<k>.png` cada pedaço (captura do documento pela extensão,
`tabs.captureTab` com `rect`, PNG de paleta 128 cores pelo Pillow). O tablet rola localmente (pedaços viram pixmaps do X;
rolar = cópia no servidor X, sem rede). Toque num link/botão = `P x y` (clique de verdade no Firefox, que rola até lá);
toque num campo abre o R1 por cima da imagem. A página é refeita sozinha quando o servidor avisa versão nova (`g versao
carregando`: endereço novo, fim do carregamento, mudança no DOM até 4 s depois de um toque). Ao vivo: botão ▶ na barra,
ou sozinho quando a página toca vídeo com som (`v 2 src`); sem vídeo por 6 s volta ao modo página. Configurações →
"Abrir no modo página" (`tela_pagina`, padrão 1).

**R2 — modo leitura (0.8).** ⋮ → Modo leitura: o servidor pede o HTML atual à extensão (`pg_html`) e passa pelo
Readability (`python3-readability`); devolve texto simples (`titulo=`, `h`, `p`, `l`, `i <url>`). O tablet diagrama
(cairo, quebra por palavra, papel claro, letra 18 × fonte global × ajuste próprio `tela_leitura_pct`) e desenha os
pedaços localmente, no mesmo mecanismo do modo página. Imagens: `/tela/leitura/img?u=` (≤ 480 px, paleta).
◀/⟳/endereço saem do modo leitura.

**R3 — despacho (0.8).** Link tocado, endereço digitado, endereço vindo de outro app e mudança de endereço no navegador
passam por `desp_tipo()` (`despacho.c`): YouTube (watch, youtu.be, shorts, live) → `videos --rede <brisa-yt>/yt/video/<id>?q=`
(token do `/mnt/sd/yt.conf` pelo ambiente); vídeo direto (mp4/webm/mkv/mov…) → `videos --rede <tela>/video?u=` (ffmpeg no
servidor: H.264 Baseline ≤ 480p + AAC em Matroska; o servidor aceita `X-YT-Token` com o token da Tela); documento
(pdf/epub/cbz/txt/xps/fb2/mobi) → `/tela/baixa?u=` direto para `/mnt/cartao/Downloads` (ou `/tmp/Downloads`) e `abrir`
(Livros, MuPDF, Editor). Quando o navegador chega sozinho num desses endereços, despacha e volta (`v`).

**Navegador padrão (correção do Alan).** Configurações → Apps padrão → Navegador padrão: "Navegador do Brisa (pelo
servidor)" primeiro, NetSurf, Dillo, Links, Lynx (os instalados). `navegador [URL]` respeita a escolha; o nosso trata a
URL (instância única: a 2ª cópia passa o endereço pela propriedade `_TELA_ABRIR` da raiz e sai). `abre-link URL` é o
comando único para apps (`docs/10`). `navegador --offline [URL]` = o padrão se não for o nosso, senão o 1º instalado sem
ele; usado pelo botão "Abrir em outro navegador" (aviso "Sem conexão com o servidor" depois de 6 s sem resposta, ou
"Servidor não configurado") e pelo `abrir` para `.html` local. NetSurf e os outros continuam intactos no menu e na loja.
Receita: "Navegador Brisa" (REV 5).

**Ao vivo pausado sem espectador (23/12, aprovado pelo Alan; só no servidor).** Depois de `TELA_PAUSA_S` (padrão 60 s) sem
cliente do fluxo (`/tela/fluxo` ou `/tela/ts`), o pipeline de captura e codificação vai para NULL. O Firefox continua vivo,
e o modo página e o modo leitura funcionam igual (usam a extensão, não o pipeline). O 1º pedido de fluxo religa (NULL →
PLAYING, ~7 ms; o x264 recomeça com um quadro-chave) e reenvia o `I`. Mudanças de tamanho e de perfil com o ao vivo pausado
remontam o pipeline sem ligar. `/tela/estado` mostra `ao_vivo=pausado|ligado`. Também na mesma data: uma `queue` em cada
entrada do compositor acabou com o "clock problem" contínuo (latência máxima 0 < mínima).

Medido no servidor de teste (800×424, 15 q/s):

| Situação | CPU do contêiner | 1º quadro do ao vivo |
|---|---|---|
| Ao vivo ligado, sem ninguém assistindo | ~14–19% | 35 ms |
| Ao vivo pausado (Firefox parado) | **0,2–2,8%** | **~0,47 s** |
| Produção (~21:39, pausado, DuckDuckGo aberto) | 1,7–5% | 1,38 s |
