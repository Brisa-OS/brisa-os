# Estudo de caso: controle virtual e desempenho dos jogos (14/12/2026)

Pedido do Alan: "a Cobrinha está horrível e o Atari injogável; acho que é o controle virtual. Entenda como esses
controles são criados e se existe forma de deixá-lo extremamente leve."

## 1. Medições no tablet (build 20261212-2253, CPU 1008 MHz, schedutil)

| Cenário | Resultado |
|---|---|
| Tablet parado (Wi-Fi ligado, SSH aberto) | 7–9% de CPU; Wi-Fi USB (ehci) ≈ 12 interrupções/s |
| Stella (River Raid), **sem** controle | **26,4 fps** (precisa de 60); stella 82–84% da CPU, X 9% |
| Stella **com** controle (recorte por pixel, 8 ou 16) | mesma coisa; o controle gasta ~1%, o X não muda |
| Stella sem áudio / áudio baixo / sem máquina do tempo / sem vsync | sem diferença (o limite é a emulação) |
| Cobrinha (nSnake no xterm) | medições de 27% a 100% conforme a tela (o menu tem um fundo animado de texto colorido) |
| Controle parado (sem toque) | 1–5%: varre o `/proc` inteiro e dá `XRaiseWindow` a cada 300 ms |

**Conclusões:**
- **Atari:** o controle **não** é o culpado. O Stella 6.7 (emulação exata, ciclo a ciclo) não passa de ~26 fps
  num Cortex-A8 a 1 GHz, mesmo sozinho. Nenhuma opção do Stella mudou isso.
- **Cobrinha:** o custo é o X desenhando um terminal de texto colorido inteiro a cada quadro (sem aceleração).
  O recorte do controle piora (cada pedaço de texto é recortado contra a forma dos botões), mas o problema de base
  é jogo de terminal num xterm.
- **Wi-Fi:** desligar durante o jogo economizaria no máximo 1–2%. Não resolve.

## 2. Como os controles virtuais são feitos

| Forma | Quem usa | Custo | Observação |
|---|---|---|---|
| **A. Desenhado pelo próprio jogo/emulador** (no mesmo quadro, pela GPU) | RetroArch (*overlays*), PPSSPP, DraStic, quase todo emulador de Android | ~0 | a imagem dos botões é uma textura somada ao quadro do jogo; o toque é lido pelo emulador |
| **B. Janela separada, composta pela GPU** | Android (SurfaceFlinger), Wayland (layer-shell: wvkbd, Phosh) | baixo | exige compositor (no nosso caso, a vertente "mobile"/Weston) |
| **C. Janela recortada por cima (X11 + Shape)** | **o nosso**, teclados virtuais antigos do X | baixo a alto | sem compositor, o X recorta tudo o que o jogo desenha contra a forma dos botões; custo cresce com a complexidade da forma e com o número de desenhos do jogo |
| **D. Zonas invisíveis** (lê o touch direto, sem desenhar nada) | alguns jogos de celular, "modo sem HUD" | zero | não aparece nada na tela; dá para mostrar o mapa por alguns segundos ao abrir |
| **E. Gamepad virtual no kernel (uinput)** | Steam Input, Waydroid, gerenciadores de controle | ~0 | o jogo vê um controle "de verdade" (SDL GameController), não teclas; independe de foco e do X |

O nosso já faz certo o mais caro: lê o touch direto do `/dev/input` (multitoque) e só redesenha quando um botão muda.

## 3. Caminhos para ficar extremamente leve

1. **Emuladores pelo RetroArch com o overlay dele (forma A):** o RetroArch já está na loja (`bib-retroarch`) e
   desenha os botões no mesmo quadro pela GPU. Para o Atari, trocar o Stella 6.7 pelo núcleo **stella2014**
   (versão antiga, feita para aparelhos fracos). Vale também para Game Boy, NES etc.
2. **Controle atual mais leve (C → C+E):**
   - trocar a varredura do `/proc` + `XRaiseWindow` a cada 300 ms por eventos (o alternador avisa por sinal; o
     controle só se ergue quando a pilha de janelas muda);
   - recorte em retângulos simples (um por botão) por padrão;
   - enviar as teclas por **uinput** (gamepad virtual) em vez do XTest;
   - opção "**botões invisíveis**" (forma D) para quem já decorou: zero custo de desenho.
3. **Jogos de terminal:** não rodar no xterm com controle por cima. Para a Cobrinha, uma versão nativa (C + cairo,
   como os nossos apps) ou um núcleo libretro desenhado pela GPU.
4. **Desligar o Wi-Fi no jogo:** possível (o `vigia-wifi` precisaria saber que é de propósito), mas o ganho medido
   é de 1–2%. Fica como opção de economia de bateria, não de desempenho.

## 4. Implementado (14/12)

1. **Atari pelo RetroArch:** pacote `libretro-stella2014`; RetroArch com `--enable-udev` (multitoque direto do
   kernel); overlays próprios gerados por `scripts/gera-overlay.py` (modelos `atari`, `dois`, `quatro`: direcional
   `dpad_area`, botões, SELECT/START, ≡ = menu do RetroArch, ✕ = sair), instalados com o RetroArch em
   `/usr/share/estacao/retroarch/overlays/`. O `retroarch-sistema` abre o jogo **sem** o controle virtual quando o
   `.cfg` do sistema liga `input_overlay_enable` (e usa `input_driver = "udev"`). O app "Stella" (mesmo id `stella`)
   virou "Atari 2600" (REV 5). Os outros emuladores continuam com o controle até o Atari ser aprovado.
2. **Controle mais leve:** sobe por cima do jogo só em `MapNotify`/`ConfigureNotify` de outra janela (máx. a cada
   200 ms), em vez de `XRaiseWindow` a cada 300 ms; alternador detectado pelo `flock` de `/tmp/alternador.lock`
   (antes: varredura do `/proc`); espera de 500 ms; nova opção **Mostrar: Sempre / No início (3 s) / Nunca**
   (`mostrar=`), escondido = nada por cima do jogo. **uinput ficou para depois:** o kernel não tem
   `CONFIG_INPUT_UINPUT` (exige kernel novo pelo cabo) e cada jogo precisaria de mapeamento de gamepad.
3. **Cobrinha nativa:** pacote `cobrinha` (C + cairo), direcional na própria janela, deslizar no campo, desenho
   incremental (2–3 células por passo), recorde em `~/.estacao/cobrinha.recorde`. Receita `nsnake` (mesmo id) REV 6.

## 5. uinput — 15/12

Com o módulo `uinput` carregado no boot (pacote `uinput-modulo`, `S30modules`; `/dev/uinput` só do root), o controle
ganhou a opção **Saída** (por jogo, como as outras; chave `saida=` no `.conf`):

| Saída | Chave | Como envia | Para quê |
|---|---|---|---|
| **Teclado (X)** (padrão) | `saida=x` ou ausente | XTest (`XTestFakeKeyEvent`), como antes | todos os jogos |
| **Teclado (uinput)** | `saida=teclado` | teclado virtual "Brisa Controle (teclado)" no kernel; código evdev = keycode do X − 8 (mesmas teclas do perfil) | sem a extensão XTest e sem round-trip; programas que leem o `/dev/input` direto também veem as teclas |
| **Gamepad** | `saida=gamepad` | "Microsoft X-Box 360 pad" virtual (BUS_USB 045e:028e, versão 0x0114, mesmos botões e eixos do `xpad`) | jogos que leem controle (SDL_Joystick/GameController pelo evdev) |

- **Gamepad:** ✕ = A (BTN_SOUTH), ○ = B (BTN_EAST), □ = X, △ = Y (como o `xpad`: BTN_X = botão da esquerda), L/R =
  LB/RB, SELECT = Back, START = Start; **direcional = hat** (ABS_HAT0X/Y, a cruz de um controle de verdade);
  **joystick = ABS_X/ABS_Y com a deflexão real** (zona morta de 15% reescalada, sem o pulso/PWM das teclas; a
  "Sensibilidade" não se aplica). O SDL 2.28 do projeto é compilado com `SDL_JOYSTICK_LINUX` + libudev (dinâmica) e o
  SDL 1.2 com `SDL_JOYSTICK_LINUX` + `SDL_INPUT_LINUXEV` (lê o `/dev/input/event*`; o kernel não tem `joydev`).
  Testado de verdade no notebook (uinput acessível sem sudo): o udev marca `ID_INPUT_JOYSTICK=1` (sem `ID_INPUT_KEY`,
  então o X o ignora) e o SDL2 o abre como GameController **"X360 Controller"** com o mapeamento pronto do
  SDL_GameControllerDB (`a:b0,b:b1,…,dpup:h0.1…`); A, Y, START, hat cima+direita, eixo (0,5; −1) → (16384, −32767), LB e
  o zerar na saída chegaram certos.
- **Teclado uinput e o X:** o Xorg 21.1.11 do projeto é compilado com `CONFIG_UDEV` (hotplug), `AutoAddDevices` não é
  desligado no `10-ainol.conf` e o `40-libinput.conf` adota todo dispositivo com `MatchIsKeyboard`. Por isso o controle
  registra as teclas 1..255 (teclado "completo"): o udev marca `ID_INPUT_KEYBOARD=1` (conferido no notebook); com só
  algumas teclas sairia `ID_INPUT_KEY` e o X **não** o adotaria. Nenhuma mudança na config do X foi necessária.
  Observação: as teclas continuam indo para a janela com foco (é o X que entrega); a vantagem é não depender do XTest.
- **Queda:** sem `/dev/uinput` (módulo ausente, sem permissão), o controle fica no XTest sem erro (só uma linha no
  stderr). O controle roda como root (sessão X do root), então abre o `/dev/uinput` e os jogos (root) leem o
  `/dev/input/eventN` novo (`root:input 0660`).
- **Leveza:** nenhum laço novo; cada mudança vira um único `write()` (eventos acumulados + `EV_SYN`). Ao sair, solta
  tudo, zera eixos e hat e faz `UI_DEV_DESTROY` (se o controle for morto, o kernel destrói o dispositivo e solta as
  teclas ao fechar o descritor).
- **Jogos (`jogar`) que leem controle:** OpenTyrian (abre todos os joysticks sozinho), LTris (SDL 1.2, joystick 0),
  X-Moto (lista os joysticks; associar nas opções), Heretic/chocolate-doom 3.0.1 (precisa ligar o joystick no
  `chocolate-setup`/config: `use_joystick`, `joystick_index`/`joystick_guid`), PrBoom (DOOM/Freedoom; `use_joystick=1`
  no `prboom.cfg`, lê só os eixos: usar o modo **Joystick**), DOSBox (`joysticktype=auto`; o jogo de DOS precisa
  aceitar joystick). LBreakout2 não tem joystick: fica no teclado. Nenhuma config de jogo foi mudada.
