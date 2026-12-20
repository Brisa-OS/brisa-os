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
   `/usr`, `/etc` ou a NAND ao vivo: um reboot volta ao sistema limpo. Quando funcionar, gerar a imagem (03 → 16 → 18).
   Continua proibido ler o /dev/fb0 com o X rodando (use `captura`). Se o tablet travar durante um teste ao vivo,
   registrar no `docs/03` (em 28/11 um teste em /tmp coincidiu com travamento).
2. **Build:** `scripts/03-build-linux.sh`. Padrões: saída `~/build/ainol-a13/br-out-weston`,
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
  - rodar qualquer comando com `sudo` (ele mesmo roda, com `!`);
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
