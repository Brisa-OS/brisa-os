# Estudo: navegação pesada e YouTube pelo homelab (15/12/2026)

> **Situação (15/12): ESTUDO.** Nada foi instalado, compilado ou publicado, e nem o NAS nem o firewall foram
> acessados. No tablet só rodaram comandos de leitura por SSH (`lojactl lista`, `free`). No notebook só foi lido o
> `.config` do build e o `config.h` do mpv já compilado. Rascunhos em `docs/22-rascunhos/` (arquivos `.rascunho`,
> **não executados**).

Frente 7 da lista de trabalho (`docs/08`). Objetivo do projeto (`CLAUDE.md`, `docs/06`): "processamento pesado no
homelab". O `docs/06` já previa no backend o **WRP/WebOne**, um **servidor RDP/VNC com navegador moderno** e o
**FFmpeg para transcodificar**, com a regra "nada exposto, proxy autenticado e sem open-proxy".

## Resumo

| # | Caminho | Para quê | No tablet | Alan precisa | Esforço |
|---|---|---|---|---|---|
| **A** (1º) | **Serviço "tubo"** (yt-dlp + ffmpeg no homelab) + **app nativo** de vídeos (busca → lista → toca no mpv) | YouTube | app C + cairo + **libmpv** (já compilada) | subir 1 contêiner e acrescentar `location /tubo/` no nginx da 8088 (**sem porta nova**) | médio (2–3 sessões) |
| **B** (2º) | **WRP** (Chrome headless → imagem clicável ou HTML simples) | ler sites pesados (notícias, consultas, páginas com JS) no NetSurf | nada além de um favorito (NetSurf/Dillo já existem) | subir 1 contêiner e acrescentar `location /wrp/` (**sem porta nova**) | pequeno (1 sessão) |
| **C** (3º) | **Firefox remoto por RDP** (contêiner xrdp + Firefox em modo quiosque) | sites interativos de verdade (login, webmail, Google Docs, banco) | `rdesktop` (já na loja: Área remota e Ponte) + atalho "Navegador remoto" | subir 1 contêiner e **abrir TCP 3389** (Wi-Fi → host) no FortiGate | pequeno no tablet, médio no homelab |

Descartados para o tablet: noVNC, KasmVNC, Selkies (o `linuxserver/firefox` atual), Guacamole e o cliente HTML5 do
Xpra (todos exigem um navegador moderno com JS, WebSocket ou WebRTC: o NetSurf não roda), o cliente nativo do Xpra
(Python + GTK3, pesado demais para 512 MB), Browservice (anima a tela com JS no cliente: NetSurf/Dillo não executam),
Carbonyl (Chromium no terminal: resolução de "meio caractere", projeto parado desde 2023) e Invidious/Piped como
caminho principal (ver §2.3).

## 0. O que o tablet tem hoje (conferido em 15/12)

- **CPU** Cortex-A8 1 GHz com NEON; **RAM** 462 MB visíveis, ~375 MB disponíveis com a interface parada; swap
  zram + SD.
- **Remoto:** a loja tem **`rdesktop` 1.9.0** (Área remota e Ponte), e **não o FreeRDP** (o `docs/06` cita o FreeRDP,
  mas o que foi para a loja foi o rdesktop). Não há cliente VNC na loja (o `x11vnc` é servidor).
- **Vídeo:** o build tem o **mpv 0.35.1** + **FFmpeg 4.4.4** (todos os decodificadores) e o GStreamer com gst-libav.
  No `config.h` do mpv compilado: `HAVE_LUA 0` (**sem OSC**: a barra de controle precisa ser nossa), `HAVE_XV 0`
  (sem `--vo=xv`), `HAVE_EGL_X11 1` e `HAVE_GL 1` (dá para tentar o `--vo=gpu` com GLES2 na Mali/lima), `HAVE_ALSA 1`,
  `HAVE_LIBASS 1`, e a **`libmpv.so.2` também é gerada** (útil para o app nativo). O receita `video` (mpv) existe, mas
  **o mpv não está instalado no tablet agora** (`lojactl lista`), então não deu para medir hoje.
- **Medições já feitas** (`docs/03`, 27–28/11): Big Buck Bunny **360p H.264**, 10 s de vídeo: **VPU (cedrus) = 1,8 s**,
  **software (avdec_h264) = 13 s**, ou seja, a CPU **não decodifica 360p H.264 comum em tempo real** (~0,77×). O VPU
  decodifica com folga, mas o desladrilhamento ainda sai com riscos verdes (despriorizado).
- **Rede:** Wi-Fi 2.4 GHz com sinal −47 a −63 dBm. Na prática, 10–30 Mbit/s úteis e alguns ms de RTT até a LAN.
  **A Wi-Fi 192.168.23.0/24 só alcança o NAS em TCP 8088** (FortiGate). Na 8088 já roda o nginx do OMV com a loja (só
  leitura) e o `/backup/` (WebDAV com `auth_basic`).

**Consequência:** tudo o que couber em **HTTP atrás do nginx da 8088** funciona **sem mexer no FortiGate**. É o caso
de A e de B. Só o C (RDP, TCP puro) precisa de porta nova.

## 1. Navegador renderizado no servidor

### 1.1 Comparação

| Opção | Cliente no tablet | Decodificação no A13 | Banda (Wi-Fi 2.4) | Latência percebida | Toque | Áudio | Veredito |
|---|---|---|---|---|---|---|---|
| **RDP → xrdp + Firefox** | `rdesktop` (já existe, C, ~1 MB) | bitmaps RDP 16 bits (RLE/planar): **leve** | quadros parados: quase nada; rolar a tela cheia 800×480: 2–8 Mbit/s | boa na LAN (~30–80 ms por quadro) | toque = mouse: arrastar **seleciona texto**, não rola (ver §1.3) | `rdesktop -r sound:local` + módulo de som do xrdp (PulseAudio/PipeWire): funciona, mas com corte | **C**: o mais completo |
| RDP com FreeRDP 2/3 (GFX/H.264) | FreeRDP (não está na loja; +5–8 MB) | o modo H.264 (AVC420) é software no A13: **pesado**; sem GFX, igual ao rdesktop | menor com H.264 | idem | idem + resolução dinâmica (`/dynamic-resolution`, que o xrdp 0.10 aceita) | melhor que o rdesktop | só se o rdesktop não bastar |
| VNC nativo (TigerVNC/TightVNC viewer) | não existe na loja (FLTK ~2 MB) | Tight/JPEG com libjpeg-turbo NEON: médio | média | pior que RDP | idem | **não tem** | não vale (RDP é melhor e já existe) |
| noVNC / KasmVNC / Selkies / Guacamole | precisam de navegador moderno (JS, canvas, WebSocket/WebRTC) | — | — | — | — | — | **não roda** no NetSurf |
| Xpra | HTML5 (idem) ou cliente Python+GTK3 | — | codecs leves (rgb/png/jpeg) | boa | — | sim | **pesado demais** no tablet |
| **WRP** | **NetSurf/Dillo** (já existem) | **só um PNG/GIF/JPEG por página** | 50–300 kB por clique | 1–3 s por clique (Chrome renderiza, o NetSurf baixa a imagem) | toque = clique (ISMAP); rolagem e zoom por botões da página do WRP | não | **B**: ótimo para **ler** |
| Browservice | navegador antigo **com JS** | imagens | média | boa | — | não | NetSurf/Dillo sem JS: **não** |
| Carbonyl | terminal (xterm) por SSH | texto colorido | baixa | boa | mouse do xterm | não | curiosidade; resolução ruim, projeto parado |

### 1.2 WRP (caminho B)

[WRP](https://github.com/tenox7/wrp) (Go) comanda um **Chrome headless** (chromedp) e entrega ao cliente:

- **modo ISMAP:** a página vira **uma imagem clicável** (GIF, PNG ou JPEG, com `-t`, `-q` e `-g` para geometria),
  com botões de rolar e de zoom. Para o NetSurf, o melhor é **PNG** ou **JPEG q≈60**, com geometria **780×1600**
  (largura da tela menos a barra de rolagem);
- **modo HTML simples** ("reader"): o WRP converte a página para um **HTML enxuto**, que o NetSurf desenha com texto
  nativo (fonte da Brisa, seleção, copiar). Para artigos é o mais confortável;
- **caixa "K"** para enviar teclas à página remota (Backspace, Enter, setas), que é como se preenchem campos e se faz
  login (o README cita até o Gmail). Com `-profile <pasta>`, os cookies e logins persistem entre sessões;
- contêiner pronto `tenox7/wrp:latest`, porta 8080. **Não tem autenticação própria**: tem que ficar atrás do
  `auth_basic` do nginx.

**Custo no tablet:** zero de app novo. O NetSurf decodifica a imagem com libpng/libjpeg-turbo: uma página de
780×1600 ocupa ~5 MB de RAM decodificada. **Risco a testar:** o NetSurf precisa enviar o clique como `?x,y` no
`<img ismap>`. Se não enviar, usar o modo HTML simples (ou o Dillo, que trata ISMAP).

**Segurança:** o WRP é, por definição, um **proxy aberto** para qualquer URL. Então: só atrás do `auth_basic`, só
para 192.168.23.0/24 e a LAN, nunca publicado para fora, e o contêiner sem acesso às redes internas (§3.3, para não
virar ponte da Wi-Fi para a LAN).

### 1.3 Firefox remoto por RDP (caminho C)

- **Servidor:** um contêiner Debian com **xrdp + Firefox ESR em modo quiosque** (sem área de trabalho, sessão de
  800×480). Base possível: `lscr.io/linuxserver/rdesktop` (xrdp na 3389, `ubuntu-xfce` etc.; **há sinais de que a
  LinuxServer o descontinuou: conferir antes**) ou uma imagem própria pequena (Dockerfile: `xrdp xorgxrdp firefox-esr
  pulseaudio-module-xrdp`, sessão `startwm.sh` → `firefox --kiosk`). O `linuxserver/firefox` atual usa
  **KasmVNC/Selkies**, que exigem navegador moderno no cliente: **não serve**.
- **Firefox ajustado para a tela:** `layout.css.devPixelsPerPx=1.25`, user-agent móvel opcional (sites entregam a
  versão leve), `browser.gesture.*`, sem animações (`ui.prefersReducedMotion=1`), `general.smoothScroll=false`
  (rolar com animação custa quadros no RDP).
- **Rolagem por toque:** no RDP, o toque chega como mouse, e arrastar **seleciona texto**. Alternativas (testar
  nessa ordem): (1) extensão "arrastar para rolar" no Firefox do servidor (ex.: *Grab and Drag*), que resolve no
  servidor sem tocar no tablet; (2) teclas de volume → PgUp/PgDn quando a janela é do `rdesktop` (o `teclas` já mapeia
  o LRADC); (3) faixa lateral nossa com ▲▼ que manda roda do mouse (`xdotool click 4/5`).
- **Teclado virtual:** o `svkbd` digita no `rdesktop` (janela X comum). Com o rdesktop em `-f` (tela cheia), o teclado
  cobre a parte de baixo, e o rdesktop não muda de resolução com a sessão aberta. Com o **FreeRDP +
  `/dynamic-resolution`**, a sessão encolheria para 800×250 com o teclado aberto (motivo forte para trocar, se o C
  for adiante). Já é a regra da Ponte: "fecha o teclado antes" (`docs/08`, item 9).
- **YouTube pelo RDP:** funciona mal (bitmaps 16 bits a 5–10 qps, 5–15 Mbit/s, áudio dessincronizado). Para vídeo, o
  caminho é o A.
- **Custo no homelab:** Firefox ≈ 0,8–1,5 GB de RAM por sessão + 1 núcleo quando a página é pesada.

## 2. YouTube sem navegador pesado

### 2.1 O que o A13 decodifica (estimativa a confirmar)

A única medição de software é a do `docs/03`: 360p H.264 a **0,77× do tempo real** (gst-libav, sem ajustes, perfil
provavelmente High com CABAC e deblocking). A carga de decodificação cresce com os pixels e com as ferramentas do
perfil. **Estimativas**, a medir com o protocolo do §2.5:

| Formato que o homelab entrega | Pixels vs. 360p | Previsão no A13 (mpv, software) |
|---|---|---|
| H.264 **High** 640×360 30 qps (como vem do YouTube) | 1,0× | ❌ não roda em tempo real (medido) |
| H.264 **Baseline** 640×360 25 qps, `-tune fastdecode` (sem CABAC, sem deblock) | 1,0× | ⚠ no limite (~80–100% de CPU) |
| H.264 Baseline + fastdecode **480×270** 25 qps | 0,56× | ✅ provável (~45–65% de CPU) |
| **MPEG-4 Parte 2** (`mpeg4`, "Xvid") 480×270 25 qps | 0,56× | ✅ provável e mais leve que H.264 (~30–45%) |
| H.264 Baseline 640×360 com `--vd-lavc-skiploopfilter=all --vd-lavc-fast` | 1,0× | ⚠ testar |

O A13 tem outros dois custos além de decodificar:

1. **Converter YUV→RGB e escalar.** Com `--vo=x11` isso é feito pelo swscale na CPU, e pode custar tanto quanto a
   decodificação. Não há Xv (`HAVE_XV 0`). Alternativas: `--vo=gpu --gpu-context=x11egl` com GLES2 (lima), que faz a
   conversão e a escala na GPU (testar, porque o mpv trata o GLES2 como suporte limitado), ou o servidor já entregar o
   tamanho final (800×450 é grande demais para decodificar; 480×270 escalado pela GPU é o meio-termo) com
   `--vo=x11 --sws-scaler=fast-bilinear`.
2. **Áudio:** AAC estéreo 44,1 kHz a 96 kbit/s custa ~3–5% de CPU. MP3 é parecido.

**Banda:** 480×270 a ~500 kbit/s + 96 kbit/s de áudio ≈ **0,6 Mbit/s**, folgado até com o Wi-Fi ruim.

O VPU (cedrus) decodificaria 480p ou mais sem esforço. Se um dia os riscos verdes forem resolvidos, o mesmo serviço
passa a entregar H.264 Main 480p (só muda o perfil no servidor). Por isso o serviço deve aceitar um parâmetro
`perfil=`.

### 2.2 Onde roda o yt-dlp

- **No servidor, sempre.** Desde a versão 2025.11.12, o yt-dlp exige um **runtime de JavaScript externo** (Deno
  recomendado, mais o componente `yt-dlp-ejs`) para o YouTube. Python + Deno no A13 seria centenas de MB e minutos por
  vídeo. Além disso, o YouTube muda toda semana: atualizar um contêiner é trivial, atualizar o tablet não.
- O tablet não fala com o YouTube: só com o serviço no homelab (HTTP na 8088). Isso também tira do tablet o TLS
  pesado com o Google.

### 2.3 Invidious / Piped

- **Piped:** o front-end é uma SPA em Vue (JS): **não abre no NetSurf**. A API até serviria, mas é mais uma peça.
- **Invidious:** funciona **sem JS** e o NetSurf provavelmente abre a página (lista, busca). Mas os links diretos
  (`/latest_version?id=…&itag=18`) dependem do itag 18 (360p H.264 Baseline + AAC), que o YouTube está retirando, e o
  360p sem ajustes já não roda no A13 (§2.1). Além disso, ele quebra sempre que o YouTube aperta o cerco (po_token,
  "companion"), e é um serviço grande (Crystal + PostgreSQL).
- **Conclusão:** não vale como caminho principal. Um serviço pequeno nosso, com yt-dlp + ffmpeg, entrega o formato
  certo para o A13 e é mais simples de manter.

### 2.4 Caminho A: serviço "tubo" + app nativo

**Serviço (homelab, contêiner `brisa-tubo-servidor`)**, Python + yt-dlp + Deno + ffmpeg, atrás do nginx da 8088 em
`/tubo/`. A API é texto puro (TSV), fácil de ler em C sem biblioteca de JSON:

| Rota | Faz | Resposta |
|---|---|---|
| `GET /tubo/busca?q=…&n=20` | `yt-dlp "ytsearch20:…" --flat-playlist -J` | TSV: `id⇥título⇥canal⇥duração_s⇥data` |
| `GET /tubo/canal?u=…` / `GET /tubo/inscricoes` | vídeos recentes de um canal ou da lista de inscrições (arquivo no servidor, sem conta Google) | TSV igual |
| `GET /tubo/mini/<id>.png` | miniatura reduzida para **160×90 PNG** (o cairo lê PNG direto, sem libjpeg no app) | PNG ~15 kB |
| `GET /tubo/prepara/<id>?perfil=270` | baixa (`-f "bv*[height<=480]+ba/b[height<=480]"`) e transcodifica em segundo plano para **HLS** em `cache/<id>-<perfil>/` | `ok` / `pronto` / `erro` |
| `GET /tubo/estado/<id>?perfil=270` | progresso (%) | `baixando 40` / `pronto` |
| `GET /tubo/cache/<id>-<perfil>/index.m3u8` | **servido pelo nginx** como arquivo estático | HLS (segmentos de 4 s) |
| `GET /tubo/arquivo/<id>?perfil=270` | MP4 inteiro (`+faststart`) para **guardar no SD** e ver sem rede | MP4 |

Por que HLS gerado num cache em vez de "transcodificar e mandar pelo cano": o mpv começa a tocar com o primeiro
segmento (~5 s depois do toque), dá para **avançar e voltar** até onde já foi transcodificado, uma queda de Wi-Fi não
perde o vídeo, e o segundo acesso é instantâneo. O cache é limpo por idade (ex.: 3 dias ou 5 GB).

Perfis (o tablet escolhe; padrão `270`):

- `270`: `-vf scale=-2:270,fps=25 -c:v libx264 -profile:v baseline -preset veryfast -tune fastdecode -b:v 500k
  -maxrate 700k -bufsize 1400k -g 100 -c:a aac -ac 2 -ar 44100 -b:a 96k`;
- `270m4`: igual, com `-c:v mpeg4 -q:v 5` (se a medição mostrar que é mais leve);
- `360`: Baseline 640×360 (se o A13 aguentar, ou para o VPU no futuro);
- `audio`: só áudio (AAC 96k), para podcasts e música com a tela apagada (~3% de CPU).

**Segurança do serviço:** só aceita IDs de 11 caracteres `[A-Za-z0-9_-]` e URLs do YouTube (não é proxy genérico),
fica atrás do `auth_basic` (usuário próprio, ex. `tubo`; a senha fica só no SD do tablet, como a do `/backup/`),
`limit_req` no nginx, no máximo 2 transcodificações ao mesmo tempo, e o contêiner sem acesso à LAN além do nginx.

**App no tablet.** Nome a decidir, porque **"Brisa Vídeos" já é o `videos`** (player do VPU, `docs/14`). Proposta:
**"Brisa Tubo"** (pacote `tubo`, repositório `brisa-tubo`), ou uma aba "Online" dentro do Brisa Vídeos. App nativo C +
cairo + `estacao.h`:

- **Tela 1, Busca:** campo grande no topo (teclado com o campo visível acima dele), botões "Inscrições" e
  "Guardados" (vídeos no SD). A busca usa `est_le_cmd("curl …", prazo)` (curl já está na imagem) e nunca chama
  rede direto na thread de desenho; Wi-Fi indisponível = aviso via `est_wifi_livre()`.
- **Tela 2, Lista:** cartões de 800×96 com a miniatura 160×90, o título em 2 linhas e o canal/duração (alvos ≥ 44 px),
  rolagem por arraste igual à da Loja 3.0, e as miniaturas baixadas aos poucos para `/tmp/tubo/`.
- **Tela 3, Tocando:** o vídeo numa janela filha via **libmpv** (`mpv_create`, `wid`, `vo=gpu` ou `x11`, `hwdec=no`,
  `cache=yes`) ou, mais simples no início, `mpv --wid=<janela> --input-ipc-server=/tmp/tubo.sock`. Embaixo, uma
  **barra nossa** (o mpv não tem OSC): ⏮ 10 s, ⏯, ⏭ 10 s, barra de progresso tocável, "Só áudio", "Guardar" e ✕.
  Comandos pelo IPC JSON (`{"command":["seek",10]}`). A barra some depois de 4 s e volta com um toque. A tela não
  apaga enquanto toca (como no DOOM).
- **Guardar:** baixa `/tubo/arquivo/<id>` para `/mnt/sd/Videos/`, e o app toca dali sem rede.
- **Instância única** (`est_unico`): abrir outro vídeo pelo Arquivos/navegador troca o que está tocando.
- **Configuração:** `/mnt/sd/tubo.conf` (endereço, usuário, senha e perfil), editável em Configurações → Sistema,
  como o endereço da loja. **Endereço padrão = o da loja** (`http://192.168.10.30:8088/tubo/`).
- **Integração com o NetSurf (bônus):** um link `tubo:` ou um botão "Abrir no Brisa Tubo" na página de favoritos:
  colou um link do YouTube → o app toca.

Rascunhos em `docs/22-rascunhos/` (nada executado): `docker-compose.yml.rascunho` (tubo + WRP; o RDP comentado),
`Dockerfile-tubo.rascunho`, `tubo-servidor.py.rascunho` (API acima), `nginx-loja-a13.rascunho` (locations com
`auth_basic`, `allow`/`deny` e `limit_req`), `tubo.receita.rascunho` e `tubo.c.rascunho` (esqueleto do app).

### 2.5 Protocolo de medição (antes de fixar os perfis)

Sem alterar o sistema: instalar o app `video` (mpv) pela loja, copiar para o `/mnt/sd/Videos/` 5 arquivos de 30 s
gerados no notebook a partir do mesmo trecho (`270` H.264 Baseline fastdecode, `270m4` MPEG-4, `360` Baseline, `360`
High e `480` Baseline) e, para cada um, rodar
`mpv --vo=x11 --hwdec=no --frames=750 --untimed --no-audio arq` (decodificação + exibição, sem relógio) e o mesmo com
`--vo=gpu --gpu-context=x11egl`. Anotar o tempo (`time`) e os quadros perdidos de uma reprodução normal
(`--term-status-msg='${frame-drop-count}'`). Critério: **< 70% de CPU e 0 quadros perdidos** com áudio. Vai para o
`docs/13` como teste novo.

## 3. Infra no homelab

### 3.1 Onde roda

O projeto **não menciona Docker nem Compose** no NAS (nada em `docs/`). O `docs/06` cita **Proxmox** no homelab.
Opções, em ordem de preferência:

1. **VM ou LXC Debian no Proxmox** ("brisa-servicos", 2 vCPU, 3 GB de RAM, 20 GB de disco), com Docker + Compose:
   isola o Chrome/Firefox (superfícies de ataque grandes) do NAS. O nginx do NAS (8088) faz proxy para ela pela LAN,
   **se o NAS alcançar a VM** (mesma rede ou regra LAN→LAN). Nesse caso, o FortiGate não muda para A e B.
2. **No próprio NAS (OMV 7 + plugin `openmediavault-compose` do omv-extras)**: mais simples (as portas ficam em
   `127.0.0.1` e o nginx da 8088 faz o proxy local), mas o Chrome headless e o ffmpeg ficam no mesmo host dos dados.
   Aceitável para A e B se o NAS tiver CPU/RAM sobrando (a transcodificação 270p com `veryfast` usa ~0,5 núcleo x86).
3. Para o C (RDP), qualquer um dos dois, mas com **porta nova no FortiGate**.

### 3.2 Portas no FortiGate

| Caminho | Porta nova? | Regra |
|---|---|---|
| A (tubo) | **não** (vai pela 8088) | — (só se o serviço ficar na VM e o NAS não a alcançar: NAS → VM:8090) |
| B (WRP) | **não** (vai pela 8088) | idem (NAS → VM:8091) |
| C (RDP) | **sim** | 192.168.23.69 (só o tablet) → VM:3389/TCP |
| Fora de casa | — | a VPN Fortinet (app já existe) com as mesmas regras do perfil da VPN |

### 3.3 Segurança

- **Nada publicado para a Internet** (nem NAT, nem porta na WAN). Acesso fora de casa só pela VPN.
- **Autenticação:** `auth_basic` no nginx para `/tubo/` e `/wrp/` (usuário `tablet` ou próprio; senha só com o Alan
  e no SD, nunca no repositório). O RDP tem usuário e senha do xrdp, e a senha **não é gravada** no tablet (premissa 5).
- **`allow 192.168.23.69; allow <LAN>; deny all;`** nas locations novas.
- **Contêineres sem acesso à LAN:** o Chrome do WRP e o Firefox do RDP só saem para a Internet (regras `DOCKER-USER`
  bloqueando 10.0.0.0/8, 172.16.0.0/12 e 192.168.0.0/16, exceto o necessário). Sem isso, a Wi-Fi de convidados
  ganharia, pelo navegador remoto, acesso ao painel do OMV, ao FortiGate etc.
- **Sem segredos no compose:** senhas em `.env` fora do projeto (ou `htpasswd` no NAS).
- **Atualização:** imagem do tubo reconstruída semanalmente (o yt-dlp muda com frequência), e o WRP e o Firefox com
  tag fixa, atualizados à mão.
- **Uso pessoal:** baixar/transcodificar do YouTube é para uso doméstico do Alan; o cache não é compartilhado.

## 4. Recomendação

1. **A, Brisa Tubo (fazer primeiro):** resolve o pedido mais concreto (YouTube) com o menor custo no tablet, sem porta
   nova.
   - **Alan:** (a) decidir **onde** roda (VM no Proxmox ou compose no NAS); (b) subir o `docker-compose` (rascunho);
     (c) acrescentar as `location /tubo/` no site `loja-a13` (rascunho) e criar o usuário/senha; (d) gravar a senha
     no `/mnt/sd/tubo.conf` (ou pelo app).
   - **Nós:** (1) medir o mpv (§2.5) para fixar o perfil; (2) escrever o `tubo-servidor` (≈200 linhas de Python) e o
     Dockerfile; (3) o app `tubo` em C + cairo + libmpv (ou mpv `--wid` + IPC); (4) receita na loja (categoria
     Multimídia) + ícone (`scripts/gera-icone.py`); (5) caderno de testes. **Esforço:** 2–3 sessões.
2. **B, WRP (fazer junto, é barato):** dá os "sites pesados" para leitura no NetSurf que já existe.
   - **Alan:** contêiner `tenox7/wrp` + `location /wrp/` com `auth_basic`.
   - **Nós:** testar o ISMAP e o modo HTML simples no NetSurf e no Dillo, escolher geometria/formato, pôr "Navegação
     pelo homelab" na página de favoritos (`favoritos.html`) e, se o ISMAP não funcionar no NetSurf, um patch pequeno
     ou o padrão "HTML simples". **Esforço:** 1 sessão.
3. **C, Firefox remoto por RDP (se B não bastar):** para o que exige interação de verdade.
   - **Alan:** contêiner xrdp + Firefox, **regra no FortiGate** (tablet → 3389) e conta do xrdp.
   - **Nós:** servidor "Navegador remoto" pré-cadastrado na Ponte, rolagem por toque (extensão no Firefox remoto ou
     teclas de volume → PgUp/PgDn) e avaliar o FreeRDP com `/dynamic-resolution` para conviver com o teclado.
     **Esforço:** 1 sessão no tablet + a configuração do contêiner.

## 5. Decisões do Alan

1. **Onde rodam os serviços:** VM/LXC no Proxmox (recomendado) ou compose no NAS (OMV 7)? Já existe Docker em algum
   dos dois?
2. **Se for na VM:** o NAS alcança a VM pela LAN (para o nginx da 8088 fazer proxy)? Senão, abrir 192.168.23.69 →
   VM:porta.
3. **Caminhos:** A + B agora e C depois (recomendado)? Ou já os três?
4. **Nome do app de YouTube:** "Brisa Tubo" (`brisa-tubo`) ou aba "Online" no Brisa Vídeos?
5. **Autenticação:** reutilizar o usuário `tablet` do `/backup/` ou criar um usuário por serviço?
6. **Senha do tubo/WRP no SD** (como o `nas.conf`), ou pedir a cada uso?
7. **Tamanho/idade do cache** de vídeos no servidor (sugestão: 5 GB ou 3 dias).
8. **Para o C:** aceita abrir a 3389 no FortiGate só para o IP do tablet?

## Fontes

- WRP: <https://github.com/tenox7/wrp> (modos ISMAP e HTML simples, caixa "K", imagem `tenox7/wrp`, porta 8080).
- Browservice (JS no cliente): <https://github.com/ttalvitie/browservice>.
- yt-dlp exige runtime JS (2025.11.12): <https://github.com/yt-dlp/yt-dlp/issues/15012>,
  <https://github.com/yt-dlp/ejs>.
- LinuxServer rdesktop (xrdp, 3389; status de manutenção a conferir): <https://docs.linuxserver.io/images/docker-rdesktop>.
- Medições de vídeo do A13: `docs/03` (27–28/11).
