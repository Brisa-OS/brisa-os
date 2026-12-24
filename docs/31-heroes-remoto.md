# 31 — Brisa Heroes Remoto (Heroes III no servidor, tablet só mostra)

**Situação (21/12/2026):** desenho fechado; servidor e cliente escritos; detalhes por marco no §8.
Projeto à parte: `projetos/brisa-heroes-remoto/` (repositório futuro `Brisa-OS/brisa-heroes-remoto`, privado).
O app local (`vcmi`, `jogo-heroes3`) continua igual: o remoto é uma **segunda vertente**, não substitui o local.

## 1. Problema

- No tablet, o turno da IA leva ~10 s num mapa pequeno: CPU de um núcleo, e a IA do VCMI roda no cliente (o "modo
  servidor" do VCMI não alivia, porque a IA continua no processo do jogador).
- A tela fica pequena: o VCMI exige tela lógica de no mínimo 800×600. Em 800×480 a interface fica em **80%**.

## 2. Desenho escolhido

```
 tablet (app heroes-remoto)                         SERVIDOR-CASA (contêiner brisa-heroes, 172.29.0.10)
 ┌──────────────────────────┐  GET /heroes/fluxo   ┌───────────────────────────────────────────────┐
 │ VPU (H.264) → GLES2      │◄─────────────────────┤ heroes-servidor.py = tela-servidor.py (BTL1)  │
 │ Opus → ALSA              │  BTL1: H.264 + Opus  │   + troca das partes do navegador pelo jogo   │
 │ toque → t/b/B/d/m/u/w    │─────────────────────►│ xdotool → Xvfb 1600×960 ← VCMI 1.7.5 (160%)   │
 └──────────────────────────┘  POST /heroes/e      │ PulseAudio nulo → Opus                        │
        TCP 8098 (FortiGate: tablet → servidor; DOCKER-USER: só tablet e notebook)              │
                                                   │ volumes: brisa-heroes-dados (só leitura)       │
                                                   │          brisa-heroes-jogo (saves, settings)   │
                                                   └───────────────────────────────────────────────┘
```

### 2.1 Transporte: Tela Remota (BTL1), e não VNC

| Critério | Tela Remota (BTL1) | Brisa VNC (libvncclient) |
|---|---|---|
| Decodificação no tablet | **VPU** (H.264, já otimizado em 16–17/12): 43% de CPU a 24 q/s no vídeo, menos a 15 q/s | software (Tight/ZRLE em zlib/JPEG na CPU); cada mudança grande na tela custa CPU |
| Tela que muda muito (animação do mapa, batalha) | custo fixo por quadro (vídeo) | piora com a área alterada |
| Latência toque → tela | medida 161 ms na Wi-Fi (Tela, 16/12), com descarte no servidor quando a fila passa de 300 ms | sem controle de fila; na Wi-Fi fraca a fila cresce |
| Som | Opus junto, sincronizado | não tem |
| Toque do jogo | protocolo de texto simples; comandos novos entram sem quebrar nada (BTL1 §5) | botões do mouse do RFB (dá), mas sem "segurar" com prazo próprio nem reconexão pronta |
| Situação | em uso diário (Tela 0.5, YT) | cliente VN2 ainda sem teste |

**Escolha: BTL1.** O servidor do Heroes **importa** o `tela-servidor.py` do projeto `brisa-tela` sem alterá-lo
(`heroes-servidor.py` troca só as funções do navegador), e o cliente usa os mesmos `rede.c`, `decod-vpu.c`,
`decod-lavc.c`, `desenho-gl.c` e `audio.c` da Tela. Assim, o que for otimizado na Tela vale para os dois.

### 2.2 Rede e porta

- **Porta própria 8098** (decisão do Alan, 21/12, opção A): regra no FortiGate **tablet 192.168.23.69 → 192.168.21.22 TCP
  8098** (o Alan libera). O caminho `/heroes/` dentro da 8095 da Tela exigiria mexer no `brisa-tela` em produção.
- No servidor: cadeia `BRISA-HEROES` no `DOCKER-USER` (`servidor/firewall-docker.sh`, serviço
  `brisa-heroes-firewall.service`, configuração `/etc/brisa-heroes/firewall.conf`):
  - a 8098 só aceita o tablet e o notebook (192.168.2.50 e 192.168.23.66);
  - o contêiner **não abre conexão nenhuma** (o jogo não precisa de rede), nem para a Internet nem para a LAN.
- Rede Docker própria `brisa-heroes` (172.29.0.0/24), separada da Tela (172.30) e do YT (172.31).
- Token: `/etc/brisa-heroes/heroes.env` (`TELA_TOKEN=`, root 600, gerado pelo `implanta.sh`); no tablet
  `/mnt/sd/heroes.conf` (`servidor=http://192.168.21.22:8098/heroes` e `token=`, permissão 600). Nunca no projeto.

### 2.3 Resolução e legibilidade

- **Limite do VCMI:** altura lógica mínima de 600. Em 480 px de altura a interface nunca passa de **80%**, em qualquer
  resolução (800×480 a 80% = 1000×600 lógico, que é o que o tablet já usa). Ampliar de verdade só com lupa no cliente
  (ideia para a 0.2, §7).
- **Escolha:** tela virtual **1600×960 (5:3) com interface 160%** = 1000×600 lógico, o mesmo leiaute do tablet, mas
  desenhado em 2× (filtro **xBRZ2**, letras TTF em 1,2×) e reduzido no servidor para 800×480 com filtro 4-tap
  (`HEROES_REDUZ`). O tablet recebe o vídeo já no tamanho exato (1:1, sem escala na GPU), com texto mais nítido que o
  80% "vizinho mais próximo" do local. Alternativas medidas no marco 2 (§8): 1000×600 a 100% e reduzir; 800×480 a 80%.
- O cliente pede o tamanho dele em `/fluxo?w=&h=`. Só o vídeo muda: a tela do jogo fica fixa (o jogo nunca é recriado
  por causa do tablet). Em retrato, o lançador vira a tela para paisagem (como o `jogo-heroes3`); o app também
  funciona em retrato, com faixas.

### 2.4 Toque

| Gesto no tablet | Comando BTL1 | No VCMI do servidor |
|---|---|---|
| tocar | `t x y` (posição do APERTAR; filtro de repique de 70 ms) | clique esquerdo |
| **segurar 0,5 s** | `b x y` … `B x y` ao soltar (**novos**) | botão direito **apertado enquanto o dedo estiver na tela**: a janela de informação do Heroes só fica aberta assim (um "clique direito" instantâneo a fecharia na hora) |
| arrastar | `d` → `m` (≤ 30/s) → `u` | botão esquerdo arrastando + `adventure.leftButtonDrag`: **rola o mapa**; nas outras telas move barras e controles. O clique no mapa acontece ao soltar sem arrastar |
| pinça | — (0.1) | o VCMI aceita zoom pela roda (`w`); no tablet o X só entrega um ponteiro. Na 0.1, zoom −/+ no menu ≡ |
| ≡ no canto superior esquerdo | menu do app | Esc, Enter, Espaço, Zoom −/+, Voltar ao jogo, Sair |

- O `brisa-texto` (toque longo do sistema) precisa ignorar a janela: `heroes-remoto` entrou em `IGNORADOS`
  (`package/brisa-texto/src/brisa-texto.c`, 21/12). Vale a partir do **próximo build da imagem**. Antes disso, segurar o
  dedo mostra também o anel do sistema (conhecido).
- O teclado do sistema **não** é aberto (app GL em tela cheia não abre o svkbd: docs/30, 20/12). Nomes de jogo salvo
  ficam com o nome automático do VCMI na 0.1.

### 2.5 Partida contínua

- O VCMI roda no contêiner o tempo todo; o espectador (tablet) entra e sai. Queda do Wi-Fi ou sair do app não mexem no
  jogo: o app reconecta sozinho (5 s sem bytes = conexão morta) e volta à **mesma partida**.
- Se o VCMI fechar (Sair no menu do jogo), o `sessao-heroes.sh` o abre de novo no menu principal.
- **Repouso sem espectador (21/12):** depois de `HEROES_OCIOSO_S` (60 s) sem tablet conectado, o servidor desliga o
  pipeline (captura + x264) e congela o VCMI com SIGSTOP, inclusive no meio do turno da IA. O tablet que conecta
  acorda tudo antes do 1º quadro (SIGCONT + pipeline novo): é a mesma partida, e o contêiner parado no menu deixa de
  gastar CPU (era 141%). Comando `R` = está em repouso? (testes). Testado no notebook com um processo falso
  `vcmiclient`: congelou em 6 s, voltou com vídeo ao conectar (770 KB em 4 s) e congelou de novo.
- Salvamentos e configuração no volume `brisa-heroes-jogo` (sobrevivem a recriar o contêiner).

### 2.6 Som

O VCMI toca no PulseAudio nulo do contêiner (`SDL_AUDIODRIVER=pulseaudio`), e o mesmo caminho da Tela manda Opus a
48 kbit/s. Já na 0.1, sem custo extra de desenvolvimento.

## 3. Dados do jogo (proprietários)

- Ficam **só** no volume Docker `brisa-heroes-dados` (montado só leitura em `/dados/Heroes3`), copiados do NAS por
  `servidor/carrega-dados.sh` (tar pelo SSH, sem cópia intermediária). Uso pessoal do Alan, que pediu o jogo no servidor.
- **Nunca** no repositório, na loja, na imagem nem no GitHub. O LEIA-ME explica como cada um põe os próprios dados.

## 4. Arquivos

| Caminho | O que é |
|---|---|
| `projetos/brisa-heroes-remoto/servidor/Dockerfile` | 2 estágios: compila o VCMI 1.7.5 (mesmas opções do tablet + Nullkiller2; `-j 6`, `nice`) e monta Debian 13 + Xvfb + PulseAudio + GStreamer |
| `servidor/heroes-servidor.py` | importa o `tela-servidor.py` e troca: tela fixa + redução, coordenadas, entrada de jogo (`b`/`B`), `q`/`D`/`H` para os testes, `/heroes/captura` (PNG) |
| `servidor/sessao-heroes.sh`, `vcmi-config.py` | Xvfb, PulseAudio, VCMI (reabre se sair) e as chaves obrigatórias do `settings.json` |
| `servidor/docker-compose.yml`, `firewall-docker.sh`, `implanta.sh`, `carrega-dados.sh` | contêiner, firewall, instalação a partir do notebook, carga dos dados |
| `cliente/heroes-remoto.c` + `Makefile` | app do tablet (usa os módulos de `projetos/brisa-tela/cliente`) |
| `cliente/heroes-remoto-teste`, `heroes-remoto-toque.c` | teste automático no tablet e o dedo virtual (uinput; cópia do `imperios-toque`) |
| `cliente/teste-pc/` | o cliente no PC (contêiner com Xvfb + Mesa, decodificação por software) |
| `buildroot-ext/package/heroes-remoto/`, `loja/receitas/heroes-remoto.receita` (+ `heroes-remoto/raiz`, ícone) | pacote e receita da loja (`UNICO` padrão, `JANELA=heroes-remoto`) |

## 5. Teste automático (`heroes-remoto-teste`, no tablet)

Por SSH, sob a trava: `flock -n /tmp/tablet-teste.lock timeout 400 sh heroes-remoto-teste 3>&- 9>&-`. Confere a GPU
antes e depois, a CPU no máximo (tela acesa), aborta se o IRQ do touch subir (toque humano) e confere a janela antes
de cada toque. Passos: 1. servidor fora do ar → aviso claro; 2. conecta, imagem chega, vídeo flui, captura com
imagem; 3. dedo virtual; 4. tocar = clique (contador e último evento no servidor); 5. segurar = `b`+`B`, a janela de
informação aparece com o dedo na tela e some ao soltar (impressão 40×24 da tela do servidor), com o tempo
segurar→janela; 6. arrastar = `d`/`u`; 7. CPU, RAM e forks; 8. sair e voltar = **mesmo PID do VCMI** (mesma
partida); 9. GPU sem erro novo. Relatório `/tmp/heroes-remoto-teste.txt`; o Alan só é chamado com ≥ 90%.

## 6. Operação

- Instalar/atualizar (do notebook): `TABLET_IP=192.168.23.69 ADMIN_REDE="192.168.2.50/32 192.168.23.66/32"
  projetos/brisa-heroes-remoto/servidor/implanta.sh admin@192.168.21.22`.
- Dados: `servidor/carrega-dados.sh ~/build/ainol-a13/dados-jogos/Heroes3 admin@192.168.21.22`.
- Logs: `sudo docker logs brisa-heroes`; o do jogo em `/tmp/vcmi.log` do contêiner.
- Captura da tela do servidor: `curl -H "X-Tela-Token: …" http://192.168.21.22:8098/heroes/captura > tela.png`.

## 7. Ideias para depois (0.2)

- Lupa no cliente (ampliar 2× uma região, local, na GPU) para quem quiser letras maiores que 80%.
- Pinça → zoom do mapa (XInput2 multitoque no cliente).
- Teclado próprio (desenhado no app) para nomear jogos salvos sem o svkbd.
- Caminho `/heroes/` também pela 8095, numa atualização planejada da Tela.

## 8. Diário por marco

(preenchido a cada entrega; o resumo vai para o `docs/03`)

**Marco 1 — desenho (21/12):** este documento. Transporte BTL1, porta 8098 (opção A do Alan), 1600×960 a 160%.

**Marco 2 — contêiner no servidor (21/12, ~16:10):**
- VCMI 1.7.5 compilado no SERVIDOR-CASA (Debian 13, mesmas opções do tablet + Nullkiller2; `nice 15`, 6 threads, ~55 min)
  na imagem `brisa-heroes-vcmi:1.7.5` (1,66 GB, só de compilação); imagem final `brisa-heroes-servidor:0.1`.
- Dados: 340 MB no volume `brisa-heroes-dados` (`carrega-dados.sh`, 28 s pelo cabo).
- Contêiner `brisa-heroes` de pé (`restart: unless-stopped`), firewall `brisa-heroes-firewall.service` habilitado; sem
  token = 403. **Prova:** `logs/heroes-remoto/captura-servidor-1.png` (menu do Heroes III Complete em 1600×960).
- Fluxo BTL1 lido do notebook: 15 q/s de vídeo 800×480, Opus, ~920 kbit/s no total.
- **CPU do contêiner: 141% no menu** (VCMI a 30 q/s em software, 1600×960, com xBRZ e captura). Correção já no
  projeto (vale na próxima implantação): `targetfps` 15, igual ao vídeo (`HEROES_QPS_JOGO`). Medir de novo e comparar
  com 1000×600 a 100%.
- Interface do jogo em inglês (dados do Complete em inglês; o `language=portuguese` só traduz os textos do VCMI). A
  tradução do jogo no tablet vem de onde? Conferir com o `jogo-heroes3` antes da 0.2.
- Incidente: o `docker compose build` (BuildKit) não usou o cache do `docker build` antigo e recompilou o VCMI;
  cancelado em 230/797. Agora a compilação fica no `Dockerfile.vcmi` (imagem própria) e o `implanta.sh` só a refaz se
  ela faltar.
- 21/12 ~16:20: `brisa-heroes` **parado** (`docker stop`, pedido do coordenador: fica parado depois do reboot, sem
  disputar CPU com a Tela e o YT) até a otimização entrar: `targetfps` 15 + repouso sem espectador (prontos no projeto) e
  a comparação 1600×960/160% × 1000×600/100%.
- 21/12 ~16:15: servidor liberado para o Alan desligar e aumentar os recursos. Tudo persistente (imagens, volumes,
  serviço do firewall, contêiner com reinício automático).

**Pós-reboot do servidor (21/12, ~16:22–16:31; 16 vCPU, 14 GB):**
- Implantação nova em 9 s (sem recompilar o VCMI). Proteção contra `/tmp` velho (limpeza no `sessao-heroes.sh` + tmpfs
  no `/tmp`); `docker restart` (sem recriar) testado: volta normal.
- **Resolução** (`servidor/mede-resolucao.sh`, `logs/heroes-remoto/resolucao-20261221-1625/`), CPU do contêiner:

  | tela do jogo | com espectador | sem espectador | em repouso | kbit/s |
  |---|---|---|---|---|
  | 1600×960 a 160% | 93% | 88% | 2% | 909 |
  | 1000×600 a 100% | 70% | 60% | 1% | 927 |

  No 800×480 que chega ao tablet, os quadros das duas são indistinguíveis (recorte lado a lado). **Padrão passa a 1000×600
  a 100%** (−25% de CPU). O repouso de 60 s leva o contêiner a 1–2%.
- **Marco 3 — cliente no PC: 7/7** (`cliente/teste-pc.sh`, `logs/heroes-remoto/pc-20261221-1631/`): conecta, imagem a
  15 q/s (decodificação em software 1,2 ms/quadro), clique = `t`, segurar = `b`+`B`, arrastar = `d`+`u`, sai com SIGTERM,
  reconecta na mesma partida (mesmo PID do VCMI). A 1ª rodada deu 6/7 por erro do próprio teste (`confere $?` invertido).

**Marco 4 — pacote da loja (21/12, 16:33):** `scripts/testa-receita-pendente.sh heroes-remoto` (com o build.lock;
`.config` devolvida, target limpo). Pacote `heroes-remoto 0.1-1` (13,2 MB; leva ffmpeg/gstreamer porque o catálogo de teste
só tem ele; na loja real eles viram `bib-*` com a Tela) em `~/build/ainol-a13/loja-pendente-heroes-remoto/loja`, **fora do
NAS**. A receita mudou para `buildroot-ext/loja/receitas-pendentes/`: em `receitas/` o próximo `03` de qualquer frente a
publicaria. Aprovado pelo Alan → mover para `receitas/` e seguir 03 → 16 → 18.

**Porta 8098 pelo FortiGate:** ativa (21/12, 16:32). Pelo curl o tablet chega à porta, e sem token a resposta é 403.
`/mnt/sd/heroes.conf` (600) criado com o token passado por pipe do servidor ao tablet (não grava no notebook nem em log).

**Marco 5 — tablet, 1ª rodada (16:35, binários em `/tmp/hr`): 13/20**, mas o funcional passou: conecta em 2,9 s com
**VPU**, 13–15 q/s, 886 kbit/s; tocar/segurar/arrastar certos no servidor; CPU 35%, RAM 20 MB, RTT 37 ms, atraso
captura→tela ~0; reconecta na mesma partida; GPU sem erro. As falhas eram do próprio teste: `confere $?` invertido (6 passos),
`confere $(…)` sem saída quando falhava (o rótulo sumia) e o "segurar" mirava a arte do menu, onde o botão direito não abre
nada (agora mira "New Game"; a ajuda "Start a new game." aparece enquanto o botão está apertado, conferido pela captura).

**Marco 5 — confirmação (17:25): 20/20** com o cliente corrigido (o `estado=sem-conexao` agora exige o aviso "fora do ar" já
na tela; antes valia o estado inicial). Logs: `logs/heroes-remoto/tablet-20261221-1648/` (1ª rodada 20/20) e o relatório de 17:25.

**Publicação (aprovada pelo Alan, 21/12):** receita em `loja/receitas/`; build `20261221-1720` (imagem 34.965.212 bytes, não
cresceu; `heroes-remoto 0.1-1` com 46 KB + `bib-ffmpeg`/`bib-gst1-plugins-base`/`bib-libogg`/`bib-libvorbis`/`bib-openjpeg`,
compartilhadas com a Tela); `verifica-loja` 0 ruins; 16 publicado; 18: tablet no build 1720. `lojactl instalar heroes-remoto` OK:
atalho "Heroes III Remoto" em Jogos, ícone `loja-heroes-remoto.png`; o Heroes III local (vcmi) segue intacto, com nome, ícone,
janela e configuração próprios. GitHub: `Brisa-OS/brisa-heroes-remoto` (privado).

**0.2 (21/12, pedido do Alan): "Sair" por dentro do jogo fecha o app do tablet.** O `sessao-heroes.sh` conta as saídas
voluntárias do VCMI (código 0) em `/tmp/heroes-fim`; o servidor anuncia `fim=N` na resposta do `q` (o cliente já consulta a
cada 2 s); o cliente fecha limpo quando N sobe (se N cair, o contêiner reiniciou: só refaz a base). Crash (SIGABRT/SEGV) não
conta: o VCMI reabre e o app continua. O VCMI reabre no menu para a próxima conexão. Comando de teste `Z` (simula crash).
Teste no tablet **25/25**: passos 10 (crash → app aberto, imagem volta) e 11 (QUIT + ✓ pelo toque virtual → app fecha em
1,9 s, servidor reabre o VCMI). Build `20261221-2034` (imagem 34.970.238 bytes), loja `heroes-remoto 0.2-1`.
