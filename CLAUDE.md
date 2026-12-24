# CLAUDE.md — Projeto Ainol Novo 7 Rainbow (tablet Allwinner A13)

Contexto para o Claude do terminal (Claude Code), que executa este projeto. Antes de agir, leia
este arquivo, `docs/09-estado-do-projeto.md` (funcionalidades, lições aprendidas e roadmap),
`docs/08-pendencias-weston.md` (lista de trabalho atual) e o fim de
`docs/03-diagnostico-e-achados.md`. **Antes de criar ou mexer em qualquer app, leia
`docs/10-guia-de-apps.md`** (premissas, regras de comportamento, base técnica e checklist). Para a stack e a loja, veja `docs/06-estacao-linux-leve.md`
e `docs/07-loja-de-aplicativos.md`.

## Objetivo (revisado em 24/11/2026)

O tablet vira uma **estação Linux leve para tarefas básicas** (PDA moderno): Buildroot + Xorg +
Matchbox, interface touch própria (lançador, menu iniciar, loja), apps nativos leves (NetSurf,
MuPDF, mpv, ssh, RDP), com o processamento pesado no homelab. A central multimídia da moto
saiu deste tablet, e o Android (Trilha B) deixou de ser prioridade.

## Premissas do projeto (Alan, 27/11/2026)

1. **Leveza em primeiro lugar:** entre duas soluções, a mais leve é a primeira opção.
2. **Pensado para toque:** alvos grandes (≥ 44 px, área de toque maior que o desenho, porque as
   bordas do touch são imprecisas), apps em **tela cheia**, nada que dependa de mouse/teclado.
3. **Sempre duas alternativas:** a versão **super leve** é a principal (**Xorg + Matchbox com GPU**);
   a versão **"mobile"** é a 2ª opção (Weston). A escolha será feita numa tela de login (futura).
4. Visual "profissional": tela inicial limpa, só com os essenciais; o resto fica no menu iniciar,
   organizado por categorias.
5. (28/11) **Nenhum app abre 2x** (salvo exceções); **formulário = app nativo** (e versão modo texto
   quando fizer sentido); campo sempre visível acima do teclado; senha nunca gravada. Detalhes e
   checklist: `docs/10-guia-de-apps.md`.
6. (08/12, revisada 09/12) **Todo programa desenvolvido por nós tem nome próprio e repositório próprio no GitHub**
   (organização **`Brisa-OS`**, github.com/Brisa-OS, dona: conta `themaxalan-dot` do Alan; o Bitbucket foi descartado: era confusão de nomes). **Nome do sistema: Brisa** ("Brisa OS");
   programas = marca + função ("Brisa Arquivos"), repositório `brisa-<função>`; o `brisa-os` tem a árvore completa e
   as versões **estável** (Latest) e **instável** (`instavel`); o `brisa-loja` tem o guia "crie sua loja" e os apps
   compilados. Publicar: `scripts/17-publica-github.sh` (limpa com `privado/`, barra segredos; repos nascem privados).
   Tabela completa: `docs/14-nomes-e-repositorios.md`.

## Estado atual (atualizar ao fim de cada sessão)

- **Última versão aprovada:** 🏷️ **BETA 0.7** (`releases/beta-0.7/`, 08/12, build `20261208-1053`): **interface nova, leve e robusta**:
  - vigia-wifi (reinicia só o módulo), X/lançador vigiados, salva-core, tela preta corrigida;
  - CPU em repouso 3% (era 8–10%; forks 162 → 28 em 30 s);
  - Loja 3.0 (referência visual), tela inicial 3.0, menu 2.0, Configurações 2.0;
  - apps da loja Calendário e Relógio (alarmes com `despertador`), integrados à hora/data da tela inicial.
  - Anterior: **BETA 0.6** (`releases/beta-0.6/`, 07/12, build `20261207-2029`): **energia e boot confiável**:
  - tela de carga com o tablet desligado, guarda da bateria (aviso 5%, desliga 3%, curva em `/root/.estacao/bateria.csv`), watchdog;
  - área de boot da NAND em **blocos cheios** (`scripts/14`) + `vigia-boot` (histórico em `/root/.estacao/vigia-boot.log`);
  - emuladores e DOSBox com lista de jogos em toque; `loja.py verificar` (bibliotecas, comandos, Exec ≤ 190).
  - Anterior: **BETA 0.5** (`releases/beta-0.5/`, 29/11, build `20261129-1631`): **atualiza sozinha pela rede**:
  - A/B na NAND com seletor de boot e volta automática;
  - Wi-Fi com várias redes;
  - app Armazenamento;
  - toque longo Copiar/Colar/Selecionar tudo (campos + menu universal);
  - olho nas senhas;
  - NAS (SMB) no Arquivos;
  - pendrives (não testado);
  - kernel #2 (módulos).
  - Anterior: BETA 0.4 (`releases/beta-0.4/`, 28/11): **roda da memória interna** (SPL/U-Boot/kernel na NAND, UBI SLC).
  - Anteriores: BETA 0.3 (base sólida, 28/11), BETA 0.2.
- **Conteúdo da BETA 0.3 (= ALFA 0.8 aprovada), vertente leve** (`build/linux-leve`, ~33 MB em RAM): tudo da 0.7 mais:
  - **loja:** bibliotecas compartilhadas (`bib-*`) e atualização automática;
  - **novas categorias:**
    - Segurança: Ferramentas de rede;
    - Diagnóstico: Ferramentas do sistema e Sobre o tablet;
    - Escritório: Planilha sc-im;
  - **novos apps:**
    - VPN Fortinet (gráfica + texto);
    - backup no NAS;
  - **sistema:**
    - energia;
    - captura de tela (segurar Home);
    - fonte global;
    - gconv;
  - **teclado svkbd refeito** (patches 0004–0009: Shift visível, ?123, Term, Tab, Copiar/Colar, dock que
    encolhe o app, sem atraso, tecla presa, repetição só em ⌫/Del/setas);
  - **comportamento geral:**
    - copiar e colar (`area-transf`);
    - barra de rolagem no terminal;
    - instância única;
    - sem zumbis.
  - Vídeo pelo VPU: ✅ resolvido em 16/12 (ver abaixo). Testado e aprovado: backup, captura (novo gatilho), VPN (falha era AD da
    infra), teclado novo, terminal encaixado no teclado.
- **15–16/12 — kernel K0 gravado pelo cabo** (XZ 4,4 MB, `CONFIG_KEXEC`, cmdline watchdog/panic, cedrus `patches/linux/0002`+`0003`):
  **VPU consertado** (o VE 0x1625 do A13 precisa dos buffers de deblocking/intra-predição na DRAM em qualquer largura);
  **Vídeos 3.0-11** aprovado: 180p–720p a 24 q/s com som (desladrilha na CPU com memcpy em bloco; a GPU do Mali-400 levava
  79 ms/quadro no shader). Diagnóstico: `scripts/teste-vpu.sh`, `docs/23-vpu-e-video.md`. Idiomas fase 2, Masmorra v2,
  Gamepad, Tyrian e X-Moto aprovados.
- **16/12 — build `20261216-1036` no tablet:** Arquivos 2.3 (AR1–AR6 ✅), Vídeos tela cheia/tela acesa (VI1–VI2 ✅), app Câmera
  (CA1 ✅). **Menu do Power** (segurar 1,5 s: Desligar/Reiniciar/Cancelar, painel flutuante; build `20261216-1307`, PW1–PW5 ✅). **Câmera: sensor não responde** (2 sondas pela RAM, todos os endereços/pinos dos clones; frontal conectada, traseira
  com flat rasgado) → **estacionada** (Alan, 16/12: 4 módulos testados, todos mudos; defeito do lado da placa; `docs/25`). **Tela Remota virou projeto à
  parte** (`projetos/brisa-tela/`, servidor em VM Ubuntu 24.04 no Proxmox, aguardando o Alan criar a VM). **Brisa Monitor**
  planejado (`docs/26`). Imagem limpa: ver diretriz básica nas Regras.
- **17–18/12 — Brisa YT** (`projetos/brisa-yt`, app `yt` 0.3 + Vídeos 3.1 `--rede`): YouTube com o trabalho pesado no
  servidor (contêiner `brisa-yt` no SERVIDOR-CASA, acessado por `/yt/` na porta 8095 do Tela; token em `/etc/brisa-yt/yt.env` e
  `/mnt/sd/yt.conf`). 0.2: Configurações (dois toques, qualidade, ordem, Shorts, histórico, CPU), abas Vídeos/Canais, histórico com
  "continuar"; 0.3: início com Novidades / Meus canais (da conta) / Favoritos. **Conta (login "B"):** o Google fica logado no
  Firefox da Tela Remota; o brisa-yt lê os cookies do perfil (volume `brisa-tela_perfil`, só leitura) a cada 60 s. Para logar
  com o teclado do notebook: `scripts/vnc-servidor.sh` (VNC por túnel SSH até o contêiner, sem porta nova).
  YT1–YT5 aprovados (vídeo de 21 min sem travar); YT6–YT10 pendentes. Login de TV por código: impossível (YouTube barrou o OAuth do yt-dlp).
- **18/12 — Tela Remota 0.5** (pausada para uso geral): ⚙ Configurações; teclado só abre no ⌨ (pedido do Alan); uBlock com 32 listas.
  **Brisa VNC** (`projetos/brisa-vnc`, apps `vnc` cliente de toque com libvncclient e `vnc-servidor` com x11vnc e senha nova a cada vez).
  Repositórios novos no GitHub: `brisa-yt`, `brisa-vnc` (privados); o sanitizador passou a trocar 192.168.21.x, 10.10.2.x e o nome do servidor.
- **18/12 (noite) — rodada aprovada pelo Alan:** Brisa YT 0.3-3 (YT1–YT12), Tela Remota 0.5-2 (TR18–TR25), Brisa VNC Servidor 0.1-3 (VN1).
  **Brisa YT independente** da Tela: porta 8097 (FortiGate liberado), rede `brisa-yt_yt`, firewall `brisa-yt-firewall.service`, login pelo
  contêiner `brisa-yt-login` (`scripts/yt-login.sh` no notebook); `/mnt/sd/yt.conf` aponta para :8097. Tela Remota: sites em versão
  celular por padrão (`TELA_UA=desktop` volta), janelas extras do Firefox fechadas. Pendentes: VN2 (cliente VNC), YT13 (velocidade e
  legenda, em desenvolvimento). Notebook com 16 GB livres; sudo sem senha só para limpeza (`/etc/sudoers.d/claude-limpeza`).
- **19/12 — frentes em paralelo (`docs/28`):** tablet no build `20261220-1618` (candidata BETA 0.8; jogos com testes dentro do jogo, alternador sem matar app GL; caderno único no `docs/13`): **Brisa Teclados** 0.1 (completo/numérico/só letras, loja +
  Configurações → Toque e teclado), **girar a tela** (`gira-tela`, Configurações → Tela → Orientação), **kernel pela rede** (seletor com
  kexec instalado; **T1 ✅ 19/12: kernel #2 entrou pela rede**; kernel novo = build → 16 → 18, sem cabo; `docs/20` §7), **Brisa Monitor** 0.1 (sem servidor) e **Sobre 2.0**.
  Testes TC1–TC9, GT1–GT6, MO1–MO7, SB1–SB2 no `docs/13`. Builds: só com `flock ~/build/ainol-a13/build.lock scripts/03…`.
- **20/12 — jogos + Brisa Impérios (`docs/29`):** 7 jogos com testes automáticos dentro do jogo (TH REV 4, Diablo controles
  acima do painel, Heroes 3 com MP3; TH1–TH4, DI1, HE1, AL1 no `docs/13`); GPU lima: causa achada (app GL saindo sem desmontar)
  e regra no guia; `scripts/vigia-frentes.sh` (alertas 15/30 min, ociosidade, reinício automático se a GPU travar).
  **Brisa Impérios Fase 3** (menu, 3 níveis, salvar/carregar, tutorial, névoa, SIGTERM < 1 s, toque duplo) em
  `/root/Jogos/BrisaImperios/jogar` (rodadas 13–14 no tablet ≥ 99%); receita da loja pronta em `receitas-pendentes/` (publicar só
  com OK do Alan). GitHub: `brisa-jogos` (privado) criado. Pendentes do Alan: 4 decisões da Fase 3, OK da loja, tokens do Monitor, recursos do servidor.
- **21/12 — Brisa Impérios na loja** (OK do Alan): build `20261221-0910` publicado e no tablet; pacote 0.4-1 (6,2 MB + bib-sdl2 compartilhadas), categoria Jogos; teste-menu da versão da loja 38/38. Teste com prazo só com a tela acesa (tela apagada = CPU 432 MHz; `docs/30`).
- **21/12 (noite) — C6/C7/C8/C14/C15 alfa 0.1** (`docs/03`, caderno AV/LN/BQ/CT/GV no `docs/13`): Avisos (`aviso "texto"` + app, imagem), Luz noturna (matriz de cor do DE_BE por `/dev/mem`: o sun4i-drm não tem gamma; Configurações → Tela), Bloqueio com PIN (**desligado por padrão**; hash com sal; recuperação `scripts/ssh-tablet.sh 'bloqueio-tela --desliga'`), Contatos e Gravador (loja; o gravador lê de um `arecord`: `snd_pcm_readi` direto dá EIO no sun4i-codec). Testes: `scripts/teste-c-pc.sh <app>`, `scripts/teste-c-tablet.sh` (tablet: 17/17, 11/11, 21/21, 20/20, 14/15). Build `20261221-2303` publicado e no tablet.
- **21/12 (noite) — Brisa Info + C3/C9/C10/C11 alfa 0.1** (`docs/33`, caderno TE/RA/NO/CO no `docs/13`): contêiner `brisa-info` no SERVIDOR-CASA (porta 8099, token em `/etc/brisa-info/info.env` e `/mnt/sd/info.conf`), apps da loja Tempo, Rádio e podcasts, Notícias e Conversor (`package/comum/info-cliente.h`). Testes PC 100%, tablet 16/16, 21/22, 18/18, 19/19 (`scripts/teste-info-pc.sh`, `scripts/teste-info-tablet.sh`). Instalados no tablet (build `20261221-2227`); GitHub `brisa-info` (privado).
- **22/12 (madrugada) — C13/C12/C4/C5 alfa 0.1** (`docs/03`, caderno CP/QR/CM/LV no `docs/13`): Copiados (histórico de 10 textos só na RAM no `brisa-texto` 2.3, imagem; `est_copia_secreta_dp` para senhas), Código QR, Compartilhar (HTTP 8080, código de 6 dígitos) e Livros (EPUB/CBZ, libmupdf) na loja. Build `20261222-0148` publicado e no tablet; tablet 100/100/100/95%. Testes: `scripts/teste-c-lote2-pc.sh`, `scripts/teste-c-lote2-tablet.sh`.
- **21/12 — Brisa Heroes Remoto 0.1** (`projetos/brisa-heroes-remoto`, `docs/31`): Heroes III (VCMI 1.7.5) inteiro no contêiner
  `brisa-heroes` do SERVIDOR-CASA (porta 8098 liberada no FortiGate, DOCKER-USER só tablet/notebook, token em `/etc/brisa-heroes/heroes.env`
  e `/mnt/sd/heroes.conf`; dados do jogo só no volume `brisa-heroes-dados`); o tablet só mostra (BTL1 da Tela, VPU) e manda o toque.
  1000×600, repouso sem espectador (60 s → SIGSTOP, CPU ~1%), proteção contra /tmp velho. Teste automático 20/20 no tablet, PC 7/7.
  Na loja ("Heroes III Remoto", Jogos), build `20261221-1720` no tablet; GitHub `brisa-heroes-remoto` (privado). Caderno HR1–HR6.
- **21/12 (tarde) — Brisa Impérios 0.5 na loja** (retorno do Alan sobre a 0.4): animações na direção certa (arte girada 180°) e passada sem escorregar, construir com fantasma verde/vermelho + ✓/↻ (espelha)/✕, zoom contínuo 0,75–2,5× pela pinça (cache do terreno rolante), coleta junto ao recurso (≤ 0,74 ladrilho), 1 dedo = câmera + botão Desmarcar. PC 49/49 + sim 82/82; tablet rodada 13 **198/198**, 0,75× 27 q/s, 100 unidades 26 q/s. Build `20261221-1817` no tablet (`docs/29`).
- **22/12 (madrugada) — Brisa Impérios 0.6 na loja** (retorno sobre a 0.5): obra parada retomável e clicável, prédio pronto seleciona (esquece a aldeã), várias aldeãs na obra, pedra nova/ouro forte ("Metal" → "Ouro"), ícones dos recursos, painel do prédio com cartões. PC 56/56 + sim 85/85; tablet rodada 14 **206/208**. Caderno IM1–IM8 (`docs/13`).
- **22/12 — virada do build para o servidor** (`docs/32`): equivalência medida (imagem do servidor 34,9 MB, sem os 75 arquivos
  vazados do target velho do notebook; cairo GLESv2 e chrony sem gnutls fixados no `external.mk`; sem `TMPDIR`). Fluxo novo no
  item 2 do Fluxo de trabalho. 1ª publicação pelo servidor = "kernel novo" (só o carimbo). **22/12 (Alan): build do notebook limpo** — `br-out-weston` ficou só com `host/` (toolchain, mkimage, gdb) e `images/` (2 GB; eram 19 GB); essencial (configs, vmlinux) em `backups/build-cache/br-out-weston-notebook-20261222-1645-essencial.tar.zst`.
- **22/12 (tarde) — apps da loja alfa → beta** (build `20261222-1634` no tablet): 🔑 do Senhas nos campos de senha (VPN, Backup, Ponte,
  Arquivos, Configurações, VNC; `chave-teste` 32/32 no tablet), QR 0.2 (Wi-Fi com a senha original do cofre), Gravador 0.2 (ganho;
  microfone fraco = físico), Tempo/Rádio com toque longo na busca, Notícias 0.2 (fontes no app; servidor brisa-info 0.2.0), Livros 0.2
  (sumário e busca, 27/27 no tablet). Freeciv: patches "Carregando"/laço ocioso travaram o menu → `patches/freeciv-pendente/`. `docs/03`, `docs/13`.
- **22/12 (tarde) — frente "sistema"** (`docs/03`, caderno SI1–SI10 no `docs/13`): volume lembrado, temperatura e avisos no lançador 3.2,
  avisos do sistema (a janela da carga virou `aviso-janela`: colidia com o `aviso`), alternador 1.2, acentos (`est_lookup`), loja (0 KB,
  `.versao`, chmod em lote), Copiados C7 (`_BRISA_TEXTO_GERACAO`), boot: `lojactl ativar` com marca (os 38 s eram do S06loja). Testes
  `scripts/testes/sistema/` (PC 100%). Publicado; tablet ainda no `0148` porque o nginx 8088 do NAS caiu (~16:40).
- **22/12 (noite) — rodada completa no tablet, build `20261222-1907` (pelo servidor):** Menu iniciar 3.0 (busca), Sistema (volume
  lembrado, temperatura e sino de avisos no lançador 3.2, boot X aos 35 s), Monitor 2.0-5 (WoL com `wol=`/`wol_porta=`, painel, editar,
  reconhecer; guia do FortiGate em `docs/35`), Interfaces F0–F3 (Clássica, Retrô/IceWM, tela de entrada + PIN; teclado acima da barra na
  Retrô), apps alfa→beta (🔑 Senhas em 6 apps, Livros 0.2…). Testes na imagem: interfaces 45/45, bloqueio 21/21, monitor 27/27, lançador 11/12.
  Builds só no servidor (03s); build do notebook limpo (só `host/` e `images/`). Aguardando o caderno do Alan (MN, SI, MO16–29, IF1–12).
- **23/12 — Backup no NAS 3.0 + A6 Diagnóstico no Sobre 3.0** (`docs/03`, caderno BK1–BK9/DG1–DG7 no `docs/13`): backup com estado, progresso, agenda (`backup-nas --agenda`, gancho novo `/usr/lib/estacao/servicos/*` no `.xinitrc`), restaurar com confirmação; Sobre com a aba Testes (CPU, GPU pelo `sobre-gpu`, toque com 15 alvos/desenho). Tablet: backup 18/19, sobre 17/17 (`scripts/teste-a6-tablet.sh`). Build `20261223-0806` publicado e no tablet.
- **23/12 (manhã) — build `20261223-0904` no tablet:** calibrador 2.0 (Começar/Cancelar, recusa toques ruins, Salvar em 15 s; CT1–CT10),
  Backup no NAS 3.0 (agenda, restaurar; BK1–BK9), Sobre 3.0 com aba Testes CPU/GPU/toque (DG1–DG7), Freeciv REV 4 (menu 41% → 2% de CPU;
  música desligada por padrão; FC9–FC12), `S96audio` confere e registra o volume no boot. Aguardando o caderno completo do Alan.
- **23/12 (tarde) — rede pelo cabo USB, Wi-Fi de reserva** (`docs/03`, caderno CB1–CB5): kernel #3 com gadget configfs (ACM + ECM;
  `usb-modo`, `S01usb`; funções para os modos USB do A14 já no kernel, +27,5 KB), `scripts/ip-tablet.sh` (cabo primeiro), 18 servindo a
  imagem do notebook pelo cabo, dropbear sem DNS reverso (SSH 5,5 s → 0,3–0,6 s). Guarda nova no `03`: opção do `linux.fragment` fora do
  `.config` = código 5. Build `20261223-1434` publicado e no tablet; `scripts/teste-cabo.sh` 10/10.
- **23/12 (tarde) — build `20261223-1451` no tablet, Alan testando (nada publica/18 até ele acabar):** Freeciv REV 5 (saída limpa, 12/12), volume com escritor único `/usr/bin/volume` + alarme em laço ≤ 10 min, Clássica 1.1 (relógio + dock), tema por interface no `estacao.h`, PIN sem risco, planos de fundo (pacote `fundos`, privado, fora do GitHub), Energia e bateria em Configurações 2.2, clique só com toque curto (15 apps), calibrador 2.1 (bordas), alternador 1.3, Brisa Sob Medida 0.1 (21/22). Caderno: FC13–16, SI1/4/6, IF13–22, AN/SM, EN/NO6/NO7/CT11, CB. Decisões do Alan: música do Freeciv desligada; "Teste de GPU" fora da loja (`receitas-fora/`); navegadores existentes ficam, com navegador padrão escolhível. Pendente: OK do Alan para subir o servidor 0.8 da Tela (docker compose negado pelo classificador); seção Sistema das Configurações gasta 16–21 tiques/10 s parada.
- **23/12 (tarde) — Navegador Brisa 0.8** (antiga Tela Remota; `docs/24` "Navegador", caderno NV/NP no `docs/13`): modo página (padrão),
  campo local, modo leitura, despacho (YouTube → Vídeos, documento → app local), navegador padrão escolhível (NetSurf e os outros ficam),
  `abre-link URL`, aviso sem servidor. Testes PC 50/50 e 49/50, tablet 49/50 (`scripts/teste-tela-pc.sh`, `scripts/teste-tela-tablet.sh`).
  Servidor de produção na 0.8 inicial (a 2ª subida está pendente). Imagem e loja **não publicadas**: aguardam o coordenador.
- **24/12 (manhã) — Retrô 1.1 + Sob Medida (retorno do Alan, `docs/34` §13):** nomes cortados na Retrô = Xlib sem o locale
  UTF-8 (purga de idiomas do Buildroot; correção no `post-build.sh`); ícones das categorias da Loja no Iniciar; botão Mostrar a
  área de trabalho redesenhado; tema Retrô dos apps (`EST_98`, cores do IceWM; Completa/Sob Medida/Clássica 264/264 idênticas);
  Sob Medida: ícone de teclado novo, ⌨ segue o teclado, gaveta com dois toques. Testes: `retro-teste` (imagem) e
  `scripts/teste-retro-pc.sh`/`teste-tema-retro-pc.sh`; tablet ao vivo 6/7 e 26/26. Build `20261224-0759` **não publicado**
  (permissão barrou; publicar com o OK do Alan). Caderno RT11–RT17, SM17–SM19.
- **Rumo à 1.0 (desde 07/12):** alguns dias de uso acompanhando `/root/.estacao/vigia-boot.log` (área de boot, aviso ≥20/40) e `/root/.estacao/bateria.csv` (calibrar 0–100%); testes pendentes: Ponte D2–D5/D7, G2, G11–G13, H2–H7; pendrive (cabo OTG). Histórico de 02–07/12 (ALFA 0.9, conector de carga, U-Boot corrompido, blocos cheios) no diário `docs/03`.
- **No tablet:** build `20261216-1307` (16/12). **Publicado no NAS e GitHub (instável):** `20261215-1034` (overlays de toque em todos os emuladores do RetroArch; RetroArch com patches 0003–0005; sensibilidade do joystick por pulso 1–15; Atari pelo RetroArch stella2014 com overlay próprio, udev com UDEV_TOUCH_SUPPORT e patch de multitoque; sensibilidade do joystick; controle leve com "Mostrar"; Cobrinha nativa com ajustes; só o htop na loja); antes `20261212-1447` (endereço da loja configurável em Configurações → Sistema / ⚙ da Loja; caminhos no NAS do Arquivos). Slot do microSD: **consertado pelo Alan (15/12)**; cartão lido no boot (mmcblk0 p1–p3, `/mnt/cartao` ext4, swap no p2). Antes (12/12): detecção presa em "presente", cartão ilegível.
- **Lista de trabalho:** `docs/08-pendencias-weston.md` e roadmap em `docs/09-estado-do-projeto.md`.
  **Frente atual (28/11): sistema na NAND interna** (`docs/11-nand-interna.md`):
  - fases 1–3 prontas: dados e raiz na NAND (UBI em modo SLC com o esquema de pares BTR, kernel com patch);
  - boot `RAIZ=nand scripts/04-fel-boot-linux.sh` (só kernel + DTB pelo FEL);
  - instalação/atualização com `scripts/13-instala-sistema-nand.sh`;
  - swap em zram + SD;
  - **fase 4 pronta:** boot autônomo pela NAND (ver Fluxo de trabalho, item 3);
  - ✅ BETA 0.4 congelada (boot sem cabo e sem SD aprovado pelo Alan).
  **29/11:** Wi-Fi com várias redes; **atualização do sistema pela rede** aprovada pelo Alan ("Funcionou
  lindamente", atualizar e reverter):
  - volumes UBI `sistema` (seletor de boot, `board/ainol-novo7/seletor/init`), `sistema-a`/`sistema-b` (300 MiB) e `dados`;
  - publicar: `scripts/03` → `scripts/16-publica-sistema.sh` (NAS `/sistema/manifesto.txt`);
  - no tablet: `atualiza-sistema` (Configurações → Atualizações), exige bateria > 60% e o mesmo kernel;
  - kernel novo continua pelo cabo (`15`); `SO_SELETOR=1 scripts/13...` regrava só o seletor.
  **29/11 (tarde), BETA 0.5 (congelada):** app Armazenamento; toque longo (campos nativos + menu universal
  no `toque-longo`); olho nas senhas; NAS no Arquivos (SMB, `nas`, `/mnt/sd/nas.conf` com senha por decisão
  do Alan; FortiGate 192.168.23.69 → NAS TCP 445); pendrives (`pendrive` + udev; módulos usb-storage/exfat/ntfs3/cifs,
  kernel #2 pelo cabo); foco do teclado (`est_foca` + `teclado`).
  **Frente atual (29/11):** revisão dos apps (o Alan anota) + ampliar a loja, lotes 1 e 2 de
  `docs/12-catalogo-de-apps.md` (o lote 3, com VLC, SuperTux, Minetest, Kodi e Midori, foi descartado pelo Alan).
  Ícones novos: `scripts/gera-icone.py`.
  **02/12 (noite), rodada de jogos:** tablet no build `20261202-1746` (publicado); apps do build `1759` (SDL2 com GLES,
  DOSBox com patch 0001, `scummvm-estacao`) já instalados pela loja. Aprovados: DOOM (tela não apaga), DOSBox,
  ScummVM, Stella e as 4 aventuras (Drascula, Flight of the Amazon Queen, Lure, Beneath a Steel Sky), com o patch
  `package/scummvm/0001-toque-segura-clique.patch` (build `20261202-2006`, só pela loja). Aventuras sem controle
  virtual (toque = mouse, segurar = verbos). ROMs de teste copiadas (02/12) para os emuladores G1–G8 e 3 jogos de DOS (G11–G13) em Início/DOS; ideia: jogos de DOS como apps (`docs/08`). Faltam no caderno: G1–G8, G11–G13, Ponte, terminal. Futuro: configurações do Controle virtual (joystick, 2/4/6 botões), em `docs/08`.
  Próximo:
  - revisão app por app;
  - NAS no Arquivos;
  - navegação via homelab;
  - menu de toque longo (copiar/colar);
  - espelho GitHub;
  - mobile/login;
  - NAND na versão final.

## Fluxo de trabalho (obrigatório)

1. **Iterar ao vivo, imagem quando der certo (Alan, 19/12; substitui "mudança = nova imagem").** Para testar e
   ajustar, pode compilar só o programa (toolchain do Buildroot, `$O/host/bin/arm-linux-gcc` com o sysroot do staging)
   e rodá-lo **de `/tmp`** no tablet por SSH (matar a instância da imagem e subir a de teste). Nunca sobrescrever
   `/usr`, `/etc` ou a NAND ao vivo: um reboot volta ao sistema limpo. Quando funcionar, gerar a imagem (03s → busca → publica → 18).
   Continua proibido ler o /dev/fb0 com o X rodando (use `captura`). Se o tablet travar durante um teste ao vivo,
   registrar no `docs/03` (em 28/11 um teste em /tmp coincidiu com travamento).
2. **Build no servidor SERVIDOR-CASA (Alan, 22/12; `docs/32` "Virada"):** o notebook só publica e fala com o tablet.
   - build: `scripts/03s-build-servidor.sh` (espelha o projeto do NAS, roda o 03 no servidor com nice/ionice e 12 threads,
     espera e traz o retorno); dirclean: `scripts/03s-build-servidor.sh dirclean <pkg>`;
   - trazer: `PUBLICAR=1 scripts/03s-build-servidor.sh busca` (imagens em `build/linux-<V>` e a loja em `loja/`);
   - `python3 scripts/verifica-loja.py` (continua antes de publicar: "0 ruins");
   - publicar: `scripts/03s-build-servidor.sh publica` (no lugar do 16; trava de publicação `~/build/ainol-a13/publica.lock`);
   - depois: `scripts/18-atualiza-tablet-rede.sh` (sem mudança). Fila do tablet: `scripts/fila-tablet.sh`.
   - A 1ª publicação pelo servidor leva "kernel novo" (mesma fonte, outro carimbo; vai pela rede com kexec).
   O `03` abaixo continua sendo o que roda no servidor (no notebook só em emergência, e seria um build do zero: desde 22/12 o notebook não tem mais `build/` nem `target/`). Padrões: saída `~/build/ainol-a13/br-out-weston`,
   kernel 6.12.119, `gpu.fragment` (Mesa/lima) + `weston.fragment` (sempre compilado), loja
   ligada (`LOJA=0` desliga). **Duas vertentes** do mesmo build (decisão de 27/11, por causa da
   RAM; unificar depois): `VERTENTE=leve` (padrão, Xorg+Matchbox+GPU, Weston fora da imagem →
   `build/linux-leve`) e `VERTENTE=mobile` (com Weston → `build/linux-mobile`). O 04 usa o mesmo
   `VERTENTE=`. Ele recompila sozinho os pacotes locais (`<pkg>-dirclean`).
   - Mudou opção de um pacote do Buildroot? Dirclean **só** com `scripts/dirclean.sh <pkg>` (nunca `make <pkg>-dirclean` à mão).
   - O Buildroot não remove do target os arquivos que saíram do overlay.
3. **O tablet dá boot sozinho pela NAND desde 28/11** (SPL + U-Boot + kernel na NAND, sistema e dados
   no UBI). O `reboot` **não cai mais no FEL**. Fluxo de desenvolvimento:
   - **FEL:** `scripts/entra-fel.sh` (o Linux apaga a partição `spl` e reinicia → a ROM cai no FEL). Para
     voltar ao boot autônomo, regravar com o `14` (abaixo).
   - **Testar uma imagem pela RAM (sem gravar):** `scripts/04-fel-boot-linux.sh 5` (como antes).
   - **Raiz na NAND pelo FEL:** `RAIZ=nand scripts/04-fel-boot-linux.sh 5`.
   - **Atualizar o sistema na NAND:** boot pela RAM (04) → `scripts/13-instala-sistema-nand.sh`.
   - **Atualizar boot/kernel/DTB na NAND:** em FEL → `scripts/14-grava-boot-nand.sh` (lê de volta e
     compara) → `reset` pelo console do U-Boot (`stream-cmd.py ... "reset"`).
     `APAGA_CHAVE_SD=1` apaga a "chave de FEL" do SD.
   - **Atualização completa num comando:** `scripts/15-atualiza-tablet.sh` (FEL → RAM → 13 → 14 → reset).
   - **Um processo de FEL por vez:** dois `sunxi-fel` no mesmo USB derrubam o envio. Erro `usb_bulk_send` ou
     reset no meio: ver `journalctl -k | grep "error -71"` (link físico: cabo, conector ou porta).
   - **Não usar `go 0xffff0020` no A13:** trava, mesmo com caches desligados.
   - **U-Boot de produção sem console USB:** com console, sem cabo, o boot travava.
   - **Kernel/DTB só pelo U-Boot:** o Linux grava com randomizador e o U-Boot, sem.
   **Deploy pela RAM (como antes):** `EXTRA_ARGS="..." scripts/04-fel-boot-linux.sh 120` fica esperando o FEL. Depois,
   `reboot` no tablet (o reboot cai no FEL), via SSH com a autorização do Alan. Se o envio pelo
   USB falhar (`usb_bulk_send ERROR`), o Alan desliga e liga o tablet, e o script reenvia.
   - Parâmetros de cmdline (padrão inclui `cma=48M`: com 96 MB o initramfs não cabia na RAM): `sessao=weston|fluxbox|openbox`, `gpu=0` (X sem aceleração),
     `prof=24` (24 bits; o padrão é 16), `memtest`.
4. **Testes curtos** (~10 min, não 25). Script do tablet: testar antes numa área isolada em `/tmp`
   (ex.: `LOJA_BASE`/`LOJA_SISTEMA` no `lojactl`), não só depois da imagem.
5. **NAS é prioritário; o notebook só guarda arquivos de trabalho** (Alan, 28/11): build ativo
   (`~/build/ainol-a13/br-out-weston`), código do Buildroot + `dl`, cópia `buildroot-ext-k612` e a árvore
   `uboot-dbg` (= U-Boot 2024.10 + patches 0001/0002 do NAS). Nada duplicado: o que é do projeto vive no NAS.
   **Disco do notebook (77 GB):** só **um** build do Buildroot (~11 GB) aqui. Versão aprovada vai
   para `releases/` (NAS) e builds antigos viram `.tar.zst` em `backups/build-cache/` (conferir
   e só então apagar daqui). O Alan quer limpar o NAS depois.
6. **Depois de cada build publicado (Alan, 15/12, autorização permanente):** atualizar o tablet pela rede com
   `scripts/18-atualiza-tablet-rede.sh` (atualiza-sistema → reinicia → confere o build → `lojactl atualizar-todos`)
   e só então avisar o Alan para testar. Vale reiniciar o tablet para isso sem perguntar. Gravar a NAND pelo cabo
   (13/14/15) continua exigindo confirmação.
7. Registrar cada resultado em `docs/03-diagnostico-e-achados.md`, atualizar o "Estado atual" e a
   lista em `docs/08`.

## Regras para o Claude do terminal

- **Autonomia:** pode pesquisar, baixar, compilar e rodar tudo o que **não grava na NAND e não usa
  sudo**. Trabalhar em scripts versionados em `scripts/`, com log em `logs/`.
- **Pedir confirmação do Alan antes de:**
  - gravar ou apagar a NAND;
  - rodar qualquer comando com `sudo` no notebook (ele mesmo roda, com `!`). **Exceção: o SERVIDOR-CASA é do Claude (Alan, 21/12):** instalar, atualizar, Docker, sudo, formatar, sem pedir. Disco de build separado em `/srv/build` (sdb 128 GB, LABEL brisa-build, `nofail`, para poder desalocar); 16 vCPU/16 GB. Cuidar para não derrubar a Tela/YT/Heroes em uso (builds com nice, ≤ 12 threads);
  - gravar um microSD (confirmar o `/dev/sdX` com `lsblk`);
  - reiniciar o tablet (exceção: a atualização pela rede do `scripts/18` depois de cada build);
  - mexer no NAS ou no firewall.
- **Etapas físicas são do Alan:** ligar e desligar, entrar em FEL, trocar o microSD, soldar.
  Dizer exatamente o que fazer e esperar.
- **Segredos fora do projeto:** senhas de Wi-Fi (só o PSK derivado), senhas do NAS (nunca
  gravar; apagar arquivos temporários), chaves. Repositório público (GitHub) só com conteúdo
  revisado.
- Firmwares de terceiros: conferir hash e tamanho e usar só imagens **A13 / sun5i**.
- **DIRETRIZ BÁSICA — testes automatizados antes do teste humano (Alan, 20/12):** todo desenvolvimento novo ou melhoria
  vem com **teste automatizado** e só vai para o caderno do Alan depois de uma **maturidade mínima**:
  - o teste roda no próprio tablet (programa ou script nosso que vai na imagem/pacote), por SSH, sem ninguém tocando:
    toque virtual pelo `uinput` (base: `brisa-texto-teste`), `xdotool`, `captura`, leitura de estado (seleção, arquivos,
    `/tmp/*-estado`, logs), CPU/RAM/forks em repouso; relatório PASSOU/FALHOU por passo em `/tmp/<app>-teste.txt`;
  - **maturidade mínima** para chamar o Alan: ≥ 90% dos passos passando, nenhum travamento/core, custo em repouso dentro
    do esperado, retrato e paisagem quando a tela for afetada; o que falhar vai listado no caderno como "conhecido";
  - iterar ao vivo (Fluxo 1: binário em `/tmp`), imagem só quando passar; o caderno (`docs/13`) cita o teste e o
    resultado; o teste humano fica para o que a máquina não mede (sensação do toque, legibilidade, gosto).
- **PREMISSA — nada parado sem aviso (Alan, 20/12):** frente/teste/build parado **> 15 min → avisar o Alan**; **> 30 min →
  reiniciar o processo e avaliar os logs** (causa, correção, regra nova em `docs/30-aprendizado.md`, processo de melhoria contínua).
  Ferramenta: `scripts/vigia-frentes.sh` em segundo plano (trava `/tmp/tablet-teste.lock`, build, GPU lima); logs em `logs/travamentos/`.
  **Reinício automático (Alan, 20/12):** problema claro (ex.: GPU lima travada, X congelado) → o Claude/vigia reinicia o tablet
  sozinho, salva os logs e segue, sem esperar o Alan. Agilidade: nenhuma frente fica parada esperando confirmação para isso.
  Todo teste no tablet com prazo (`timeout`), fecha os fds da trava (`3>&- 9>&-`), confere a janela antes de tocar e a GPU antes de começar.
- **DIRETRIZ BÁSICA — imagem limpa (Alan, 15/12):** jogo, app da loja ou qualquer programa não essencial **nunca pode
  vazar para dentro da imagem do sistema**. O `make <pkg>-dirclean` à mão deixa no target os arquivos antigos do pacote
  sem dono, a loja não os leva e eles entram na imagem (08/12: 64 MB; 15/12: Flare +13,8 MB; X-Moto 33 → 45 MB).
  Regras:
  - dirclean só pelo `scripts/dirclean.sh <pkg>` (tira os arquivos do target antes);
  - o `03` aborta (código 4) se a imagem crescer mais de 2 MB em relação à anterior; crescimento esperado = `TAMANHO_OK=1`
    e justificar no `docs/03`;
  - antes de publicar, conferir o tamanho do sistema (~33–35 MB na vertente leve) e, se vazou, limpar e recompilar
    antes de gravar ou atualizar o tablet.
- **Diretrizes de produto (Alan, 28/11):**
  - **nenhum app abre 2x**: tocar de novo traz a janela para a frente; visualizadores com outro arquivo
    trocam pelo novo; exceções na receita (`UNICO="0"`): Editor, SSH, Área remota, terminais;
  - **duas versões quando fizer sentido** (ex.: VPN gráfica + modo texto na loja);
  - **formulário = app nativo** (C + cairo + `estacao.h`), não perguntas num xterm;
  - **teclado:** repetição só em ⌫, Del e setas; campos sempre visíveis acima do teclado;
  - **primeiro o geral, depois cada app** (revisão por app vem depois).
- **Diretrizes de código:**
  - apps nativos usam `package/comum/estacao.h`:
    - tema e fonte global;
    - zonas de toque e realce;
    - `est_executa` com fork duplo;
    - instância única: `est_ja_aberto`/`est_unico`;
    - colar: `est_cola`/`est_tecla_colar`;
    - nunca `system()` com SIGCHLD ignorado: usar `est_sistema`;
  - ferramentas de terminal entram como **painel** (arquivo `.painel` + `painel-roda`/`pergunta`);
  - app da loja = receita em `loja/receitas/<id>.receita` (+ `<id>/raiz`, `icone.png`), campos `PACOTE`,
    `CONFIG`, `REV`, `JANELA`, `UNICO`, `SEM_DESKTOP`;
  - patches do svkbd são gerados por `scripts/gera-svkbd-NNNN.py` e `scripts/regera-svkbd-patch.sh`
    (sobre o código original + patches anteriores);
  - depois de mudar patch/opção de pacote do Buildroot: `scripts/dirclean.sh <pkg>` (o `03` já faz isso sozinho para os pacotes de `buildroot-ext/package` que mudaram).
- **Testes no tablet por SSH:** permitido diagnosticar e rodar nossas ferramentas sem alterar o sistema:
  - `xdotool` para medir janelas;
  - `evtest` para o touch;
  - `captura` para ver a tela;
  - console USB `/dev/ttyACM0` quando o tablet está em outra rede.
  Binários de teste rodam de /tmp (regra 1 do Fluxo, 19/12); nada de sobrescrever o sistema ao vivo.
- Idioma: português do Brasil, tom técnico e objetivo.

## Ambiente e rede

- Pop!_OS. Pasta do projeto (no NAS, CIFS): `/media/intel-nas-dados/Embarcados/Tablets/Ainol Novo 7 Rainbow`.
  O build roda em disco local (`~/build/ainol-a13`), porque o CIFS não lida bem com symlinks.
- `sunxi-fel` em `/usr/bin`. Console USB do tablet: `/dev/ttyACM0`.
- **Tablet:** Wi-Fi "MinhaRede", **192.168.23.69** (reserva DHCP, MAC `02:00:00:00:00:01` — desde 08/12 o módulo é RTL8188EUS usando esse MAC via `/mnt/sd/wifi-mac`,
  hostname `ainol-novo7`). SSH por chave: `scripts/ssh-tablet.sh 'cmd'`.
- **Cabo USB = rede (23/12, preferência do Alan: primeiro o cabo, depois o Wi-Fi):** tablet **192.168.7.2/30** (`usb0`, gadget
  configfs ACM+ECM montado pelo `S01usb` → `usb-modo rede`, mesmo VID:PID 0525:a4a7 do g_serial; o console `/dev/ttyACM0` continua),
  notebook **192.168.7.1** (perfil NetworkManager `brisa-cabo`, achado pelo MAC 02:b7:15:a1:3a:01, `never-default`; criado sem sudo).
  `scripts/ip-tablet.sh` escolhe o caminho (ping de 1 s no cabo; sem resposta → Wi-Fi e marca de 30 s em `/tmp/brisa-cabo-falhou`;
  `TABLET_VIA=cabo|wifi` força); `ssh-tablet.sh`, scp dos scripts e o vigia herdam. O `18` com cabo serve imagem e loja do notebook
  (`http.server` só em 192.168.7.1:48088, `LOJA_ESPELHOS=` só nos comandos da atualização). Teste: `scripts/teste-cabo.sh`.
  Só existe no kernel #3+ (kexec); num boot degradado no K0 não há `usb0` e tudo cai no Wi-Fi.
- **NAS** 192.168.10.30 (openmediavault 7): a loja fica em `http://192.168.10.30:8088/` (nginx, site
  `loja-a13`, só leitura, pasta `loja/` do projeto). O painel do OMV (porta 80) não é exposto
  à Wi-Fi.
  No mesmo site: `/backup/` com escrita (WebDAV) e senha (usuário `tablet`; senha só com o Alan e no
  SD do tablet), gravando em `backups/tablet/`. Cópia da config anterior em `/root/loja-a13.antes-backup.*`.
- **VPN:** FortiGate FortiOS 7.2.11, VPN SSL (endereço só no `/mnt/sd/vpn.conf` do tablet); no tablet, openfortivpn (app "VPN
  Fortinet"). Testes fora de casa pelo roteador do celular (o tablet fica fora do alcance do SSH).
- **FortiGate:** a Wi-Fi 192.168.23.0/24 só alcança o NAS em TCP 8088 (tablet e notebook-Wi-Fi
  192.168.23.57).

## Armadilhas conhecidas (detalhes no diário)

- U-Boot via FEL: usar a variante `dbg-384-mbus200-axi3` (DRAM 384, AXI/AHB para 1008 MHz,
  patch 0002). O `reboot` do tablet cai no FEL.
- LRADC: teclas a 600/800/1150 mV (volume −/+ e Home). Touch: GSL1680 fw16, com calibração
  salva no SD (vale para o X e, via udev, para o libinput).
- Weston:
  - o seatd já roda como serviço (não usar `seatd-launch`);
  - `WESTON_XWAYLAND` exige `LIBEPOXY`;
  - precisa do `/tmp/.X11-unix`;
  - o painel aparece como `Unknown-1`.
- O glamor do Xorg exige o Mesa com OpenGL GLX. O tar do BusyBox não tem `-z` (use `gzip -dc |`).
- DHCP: o `udhcpc` roda sem `-q` (com `-q` o lease vencia e o tablet sumia do FortiGate).
- Matar processos: não usar `pkill -f` com padrões que casem com o próprio shell.
- **BusyBox `sleep` com filhos em segundo plano (08/12):** o `sleep` é nofork e volta na hora quando um filho termina (SIGCHLD); laço `while sleep 10` com filho em background vira laço apertado (o vigia-wifi travou o tablet a 100% de CPU). Use espera por prazo **sem processo** (`dorme`: `read u _ < /proc/uptime` + `sleep 1`; o `$(date +%s)` a cada segundo era a maior fonte de CPU em repouso). **CPU em repouso = forks (08/12):** em scripts de serviço, builtins (`read`, `case`, `${v#}`) em vez de `$(sed …)`; medir pelo delta de `processes` em `/proc/stat`.
- **BusyBox:** `date` sem `%N`; `wget` sem HTTPS (use `curl`, que está na imagem); `tar` com `-X` mas sem `-z`.
- **LRADC:** dois botões juntos viram outra tensão (sem combinações tipo Home+Volume).
- **Touch:** a faixa de baixo (~3–4 cm) deriva 10–36 px entre apertar e soltar; o teclado usa "tecla presa".
- **Build:**
  - o 03 copia o `buildroot-ext` com `rsync -a` para `~/build/ainol-a13/buildroot-ext-k612`: ao mudar o
    `linux.fragment`, dar `touch` nele e conferir `CONFIG_*` no `.config` do kernel;
  - o `linux-reconfigure` manual usa a cópia antiga;
  - exclusões: só o `busybox` usa as dependências da config base (`SO_ORDEM` no `loja.py`);
  - depois de mexer, conferir no cpio `libwayland-server.so.0` e `libglamoregl.so`.
- **Loja:**
  - **dependência implícita (02/12):** o configure de um pacote acha no staging uma lib que o `.mk` não declara
    (SDL_net, libass, sqlite) e a loja não a leva → app não abre no tablet. O `loja.py verificar` (dentro do
    `empacotar`) barra o build; correção = declarar a dependência ou desligar a opção, + `<pkg>-dirclean`;
  - **comando de outro pacote da loja (03/12):** script que chama `painel`/`pergunta` (bib-painel) sem `painel` no PACOTE → "not found" no tablet; o `verificar` barra (só scripts de shell nossos);
  - **Exec do atalho ≤ 190 bytes (03/12):** imagens até a 0.9 cortam em 256 (lançador/menu) e 200 (Arquivos); comando longo vai para um script. O `loja.py` (`checa_exec`) barra;
  - o catálogo novo (bibliotecas, assinatura) exige o `lojactl` novo (imagem 0.8+);
  - não publicar catálogo novo para imagem antiga sem avisar;
  - `backups/tablet/` (backup do tablet no NAS) tem PSK e arquivos pessoais: **fora do GitHub**.
- **VPN:** "Connected to gateway" sem "Authenticated" nem erro = autenticação pendurada no servidor
  (FortiToken push ou AD); o app espera 90 s.
- **Wi-Fi isolado (07/12):** app nenhum chama `iw`/`ip`/`getifaddrs` direto para mostrar o estado: com o MT7601 travado (`-110` na USB) eles ficam presos no kernel (estado D) e levam junto quem espera. Use `est_wifi()`/`est_wifi_livre()` (`/tmp/wifi-estado`, publicado pelo `vigia-wifi`) e `est_le_cmd()` (comando com prazo). O `vigia-wifi` reinicia só o módulo (unbind/bind do `ehci-platform 1c14000.usb` = LDO3 desligado e religado); a associação fica no `wifi-sobe`. O X volta sozinho se cair (`S99estacao`).
- **GPU lima — sair desmontando o GL (20/12):** app GL que sai sem desmontar (`_exit`/`kill -9` logo após desenhar) faz o PRÓXIMO app GL
  ter `ppmmu0 page fault` → GPU travada (só reinício). Todo app nosso: `RenderFlush`+`glFinish`, liberar texturas, `DestroyRenderer`,
  `DestroyWindow` antes de sair; nunca destruir textura no meio do quadro. Testes fecham com SIGTERM e esperam; `kill -9` só em último caso
  (reproduzido 2/7 voltas no modo antigo, 30/30 sem travar corrigido; `docs/30`).
- **Tema antes de desenhar (08/12):** `tema_carrega()` logo após o `XOpenDisplay` em todo app: desenhar antes (ex.: timer da barra antes do 1º `Expose`, comum no boot) usava `T` nulo e dava SIGSEGV (tela preta sem ícones). Crash de qualquer programa: core em `/mnt/sd/logs/cores/` (`salva-core`) → `arm-linux-gdb -ex "set sysroot $O/staging" $O/build/<pkg>/<bin> core`.
- **NAND — área de boot (07/12):** nunca deixar bloco MLC incompleto: a última página gravada sai com ~30/40 bits corrigidos e fica ilegível em dias (o U-Boot "matou" o tablet). O `14` preenche cada parte até o fim dos blocos de 2 MiB com dados aleatórios. A partição `uboot`/`kernel` é somente leitura no Linux; `spl` é gravável.
- **NAND (28/11):**
  - o modo SLC exige o esquema de pares do chip: patch `patches/linux/0001` (família Hynix BTR);
  - o U-Boot 2024.10 não entende o modo SLC: o kernel fica fora do UBI;
  - a ROM procura boot no SD **antes** da NAND: um `fel-sdboot.sunxi` no setor 16 do SD é uma "chave de FEL";
  - o slot do microSD tem mau contato (card removed / error -110): reencaixar com firmeza;
  - mudança no DTS próprio não recompila o DTB: `rsync` + `linux-rebuild` (ou `linux-dirclean`) e conferir com `dtc`.
- **Seletor A/B (29/11):** depois do `pivot_root` o PATH já é do sistema novo (o `chroot` fica em `/usr/sbin`):
  usar `mnt/seletor/bin/busybox chroot` (senão: kernel panic com exitcode=0x7f00). O UBI não renomeia volume montado.
  Testar mudança no seletor pelo FEL (`RAIZ=nand`) com a chave de FEL no SD antes de gravar o boot.
- **svkbd:** sem o patch 0005 a janela dock é override-redirect (o WM não reserva espaço).

## Mapa da pasta

| Caminho | O que é |
|---|---|
| `docs/00-ponte-chat.md` | Recados entre o Claude do chat (app) e o do terminal |
| `docs/01-hardware.md`, `02-fases.md` | Identificação da placa; plano por fases |
| `docs/03-diagnostico-e-achados.md` | Diário de testes (registrar tudo) |
| `docs/04-ferramentas-e-links.md`, `05-opcoes-de-sistema.md` | Ferramentas/firmwares; comparativo de sistemas |
| `docs/06-estacao-linux-leve.md` | Objetivo "PDA" e stack |
| `docs/07-loja-de-aplicativos.md` | Arquitetura da loja (receitas → pacotes → NAS → lojactl) |
| `docs/08-pendencias-weston.md` | **Lista de trabalho**, decisões e pedidos do Alan |
| `docs/11-nand-interna.md` | **Sistema na NAND interna:** chip, suporte, plano em fases e diário |
| `docs/10-guia-de-apps.md` | **Premissas e checklist para apps novos** (toque, instância única, teclado, loja) |
| `docs/13-caderno-de-testes.md` | **Caderno de testes** da rodada atual (o Alan marca ✅/❌) |
| `docs/12-catalogo-de-apps.md` | **Apps a compilar para a loja** (lotes 1 e 2; lote 3 descartado) |
| `docs/14-nomes-e-repositorios.md` | **Nomes Brisa** de cada programa e repositório no Bitbucket |
| `docs/26-monitor-de-recursos.md` | **Brisa Monitor** (planejado): coletor no NAS + painel no tablet, alertas, Wake-on-LAN |
| `docs/27-app-youtube.md` | **App de vídeos online** (desenho, 17/12): yt-dlp no servidor, H.264 ≤480p pelo VPU no tablet; separado da Tela Remota |
| `docs/28-cronograma.md` | **Ideias guardadas e cronograma** (19/12): A1–A13 a desenvolver, B1–B6 a aperfeiçoar, frentes paralelas |
| `docs/35-wake-on-lan-fortigate.md` | **Wake-on-LAN pelo FortiGate** (guia para o Alan aplicar): ARP estático ff:ff…, política UDP 9, teste com sniffer |
| `docs/34-interfaces.md` | **4 interfaces** (aprovadas 22/12): Clássica, Completa (padrão), Sob Medida (C enxuto), Retrô (IceWM); medições, arquitetura `brisa-sessao`, fases F0–F6 |
| `projetos/` | **Projetos à parte** (cliente-servidor, repo próprio): `brisa-tela` (Tela Remota: servidor em VM Ubuntu 24.04, protocolo BTL1, cliente multiarquitetura). O `03` copia `projetos/` (sem `servidor/`, `docs/`) para o build |
| `docs/19-idiomas.md` | **Idiomas** (pt + en): catálogo próprio (`idioma.h`, `idioma.sh`, `scripts/idioma.py`), plano em fases, decisões pendentes |
| `docs/09-estado-do-projeto.md` | **Visão geral:** versões, funcionalidades prontas, lições aprendidas, roadmap |
| `buildroot-ext/` | BR2_EXTERNAL: DTS, configs (`ainol_novo7_defconfig`, `weston.fragment`), overlay, pacotes próprios (lancador, menu-iniciar, loja, botoes-tela, calibra-toque, config-wifi, standby-tela, svkbd), `loja/receitas/` |
| `loja/` | O que o NAS serve: `loja.lista`, `loja.json`, `pacotes/`, `icones/` (gerado pelo build) |
| `scripts/` | 03 build, 04 boot FEL, 11 log do kernel, 14 Wi-Fi/SSH, 15 preparar SD, `loja.py`, `ssh-tablet.sh` |
| `releases/` | Versões: alfa-0.1…0.5, beta-0.1, **beta-0.2** (imagens, U-Boot, config, LEIA-ME, SHA256SUMS) |
| `build/linux-leve/`, `build/linux-mobile/` | Imagens do build atual por vertente (zImage, DTB, rootfs.cpio.uboot, U-Boot) |
| `backups/tablet/` | Backups do tablet (WebDAV do NAS) — **não publicar** |
| `backups/build-cache/` | Builds antigos compactados |
| `ferramentas/` | Ferramentas de terceiros revisadas (awutils para imagens LiveSuit) |
| `firmwares/`, `patches/`, `logs/`, `fotos/` | Firmwares (ver LEIA-ME), patches do U-Boot, logs, fotos |
