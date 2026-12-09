# Estado do projeto — Estação A13 (Ainol Novo 7 Rainbow)

Visão consolidada em 27/11/2026: o que **já funciona**, o que **aprendemos** e o que
**esperamos**. O detalhe de cada teste está em `docs/03-diagnostico-e-achados.md`; a lista de
trabalho em `docs/08-pendencias-weston.md`.

## 1. Linha do tempo das versões

| Versão | Data | O que trouxe |
|---|---|---|
| ALFA 0.1 | 23–24/11 | Linux mainline pelo FEL: tela, touch GSL1680, Xorg + Matchbox, base estável |
| ALFA 0.2 | 24/11 | Sem Wi-Fi automático (associação travava a placa); teclado xvkbd |
| ALFA 0.3 | 24/11 | Wi-Fi pela interface (config-wifi), NetSurf com HTTPS + favoritos, hora pela internet + RTC |
| ALFA 0.4 | 24/11 | microSD persistente, DRAM 384 MHz, lançador 2.0 com barra de status, botões com ícones |
| ALFA 0.5 / BETA 0.1 | 25/11 | CPU dinâmica até 1008 MHz (correção AXI/AHB), teclas de volume/Home, calibração de 9 pontos, kernel 6.1 |
| **BETA 0.2** | 25/11 | **Kernel 6.12.119**, todas as melhorias de interface portadas (aprovada pelo autor) |
| ALFA 0.6/0.7 | 27/11 | Loja de aplicativos, menu iniciar, GPU no Xorg (glamor), Configurações, Arquivos, alternador; duas vertentes (leve/mobile) |
| ALFA 0.8 → BETA 0.3 | 28/11 | Loja com bibliotecas compartilhadas e atualização automática; Segurança/Diagnóstico/Escritório; VPN Fortinet; backup no NAS; energia; captura de tela; fonte global; teclado refeito (Shift visível, ?123, Term, Tab, Copiar/Colar, dock que encolhe o app, tecla presa); copiar e colar; instância única; sem zumbis |
| **BETA 0.4** | 28/11 | **Roda da memória interna (NAND):** boot autônomo sem notebook e sem SD; sistema e dados no UBI em modo SLC (patch de pares Hynix BTR); zram; +74 MB de RAM |
| **BETA 0.5** | 29/11 | **Atualiza sozinha pela rede** (A/B na NAND com seletor de boot e volta automática); Wi-Fi com várias redes; Armazenamento; toque longo Copiar/Colar; olho nas senhas; NAS no Arquivos; pendrives; kernel #2 |
| **BETA 0.6** | 07/12 | **Energia e boot confiável:** tela de carga com o tablet desligado, guarda da bateria (5%/3%), watchdog; área de boot da NAND em blocos cheios + vigia-boot (causa do "tablet morto"); jogos e emuladores com lista em toque; loja com verificação obrigatória de dependências e atalhos; `releases/beta-0.6/` |
| **BETA 0.7** | 08/12 | **Interface nova, leve e robusta:** vigia-wifi, X/lançador vigiados, salva-core; CPU em repouso 3%; Loja 3.0, tela inicial 3.0, menu 2.0, Configurações 2.0; apps Calendário e Relógio (alarmes) integrados à tela inicial; `releases/beta-0.7/` |

## 2. Funcionalidades aplicadas e funcionais

### Plataforma
- ✅ **Boot pelo FEL**, sem gravar a NAND: U-Boot `dbg-384-mbus200-axi3` + kernel + DTB + initramfs
  pela RAM; o `reboot` do tablet volta ao FEL e o script armado reenvia a imagem.
- ✅ **Kernel 6.12.119** (Buildroot 2024.02.6, DTS próprio `sun5i-a13-ainol-novo7`).
- ✅ **CPU dinâmica 240–1008 MHz** (schedutil; OPPs 1008@1,40 / 912@1,35 / 864@1,30 / 624–240@1,20 V).
  Validada com teste noturno e com troca de frequência sob carga.
- ✅ **DRAM 384 MHz** (MBUS 200 MHz), validada com memtest.
- ✅ **microSD persistente:** swap de 512 MB, `/root` no cartão, Wi-Fi salvo, calibração, brilho,
  log do kernel que sobrevive a travamento (`/mnt/sd/logs/boot-NNN.log`) e `estado.log` a cada 30 s.
- ✅ **Wi-Fi MT7601U** com TX 10 dBm e power-save desligado; **DHCP com renovação** e hostname
  `ainol-novo7` (reserva no FortiGate). Hora pela internet (chrony) + RTC.
- ✅ **SSH** (dropbear, chave do notebook).
- ✅ **Standby da tela:** 30 s sem toque apaga, o botão Power acende/apaga (funciona nas duas sessões).
- ✅ **Áudio** (codec do A13; alto-falante ressoldado) e MPD.

### Interface leve (Xorg + Matchbox) — BETA 0.2
- ✅ **Lançador 2.0:** grade de cartões com ícones, papel de parede, barra de status com
  hora/data, CPU, RAM, Wi-Fi (sinal/desconectado) e bateria (carregando/na tomada).
- ✅ **Painel rápido de brilho e volume** ao tocar na barra (brilho lembrado no SD).
- ✅ **Botões físicos:** volume + / − e Home (fecha tudo e volta à tela inicial).
- ✅ **Tema de janelas Estacao:** barra de título de 33 px, título centralizado e ✕ de 44 px.
- ✅ **Botões flutuantes** Wi-Fi / Teclado (svkbd) / Mouse (modo clique direito).
- ✅ **Calibração do toque de 9 pontos**, por cima de tudo, salva no SD.
- ✅ Apps: NetSurf, Busca/Google, Documentos PDF (MuPDF), Imagens (feh + menu + "definir fundo"),
  Música (MPD + barra de botões grandes), Arquivos (MC), Terminal, Monitor (htop), Estresse, Wi-Fi.

### Loja de aplicativos (27/11) — testada pelo autor
- ✅ Apps compilados no mesmo build da imagem, tirados da imagem e empacotados (`tar.gz` + SHA256).
- ✅ Servidor: NAS `http://192.168.10.30:8088/` (nginx, só leitura), liberado no FortiGate só para isso.
- ✅ No tablet: app **Loja** (cartões com Instalar / Atualizar / Remover) + `lojactl`; os apps ficam
  no SD e entram no sistema por links simbólicos, recriados a cada boot.
- ✅ 1º lote: Editor de texto, Calculadora, Área remota (RDP), LTris, LBreakout2, Vídeos (mpv).
- ✅ Instalar e remover testados na tela; o app aparece no menu.

### Menu iniciar (27/11)
- ✅ Tela cheia, categorias à esquerda (Internet, Escritório, Multimídia, Jogos, Utilitários,
  Diagnóstico, Sistema) e grade de apps com nome; os apps da Loja entram sozinhos na categoria certa.
- ⏳ Por enquanto só no painel do Weston; falta levar para o Matchbox.

### Sessão Weston (2ª opção, `sessao=weston`)
- ✅ Sobe sozinha com a **GPU Mali-400 via lima (GL ES 2.0)**, Xwayland para os apps X e a
  calibração do toque via udev/libinput.
- ❌ Interface "de computador" (janelas flutuantes, botões pequenos) → ficou como 2ª opção; a
  versão mobile futura será em modo quiosque.

### BETA 0.3 (= ALFA 0.8, 28/11) — `releases/beta-0.3/`; detalhes em `docs/08` e no diário
- **Loja:**
  - pacotes `bib-*` com as bibliotecas usadas por 2+ apps (loja 63 → 46 MB);
  - coluna "assinatura" (hash do conteúdo) → **atualização automática** (`lojactl auto`, no boot +5 min e a
    cada 6 h, chave em Configurações → Sistema);
  - trava compartilhada com a loja aberta.
- **Novas categorias:**
  - Segurança: "Ferramentas de rede" (nmap, arp-scan, WAF, whois, mtr, tcpdump, ngrep, iperf3);
  - Diagnóstico: "Ferramentas do sistema" e "Sobre o tablet" (estilo CPU-Z);
  - Escritório: Planilha (sc-im).
  - App genérico **`painel`**: botões grandes que rodam ferramentas de terminal, com `pergunta` para entrada.
- **Internet:**
  - **VPN Fortinet** (openfortivpn, VPN SSL): app gráfico nativo e versão modo texto, com código 2FA
    opcional; senha nunca gravada.
- **Utilitários:**
  - **Backup no NAS** (WebDAV no site da loja, 8088, com senha; pasta `backups/tablet/` — fora do GitHub).
- **Sistema:**
  - energia (tela escurece antes de apagar; CPU ≤ 432 MHz com a tela apagada; "Modo economia" ≤ 624 MHz);
  - **captura de tela** (`captura`, via X; segurar Home ~1 s ou botão no painel rápido);
  - tamanho do texto global (Configurações → Tela);
  - módulos gconv (NetSurf abre páginas não UTF-8).
- **Teclado (svkbd, patches 0004–0009):**
  - Shift visível (maiúsculas e símbolos);
  - layout com números, ç, @ : / direto, **Tab**;
  - tela ?123 com símbolos e acentos;
  - tela **Term** (Esc, Ctrl, Alt, setas, ^C, ^D);
  - **Copiar/Colar**;
  - dock gerenciado (o app encolhe acima do teclado);
  - sem atraso de 100 ms;
  - tecla presa do aperto até soltar (touch impreciso embaixo);
  - repetição só em ⌫/Del/setas.
- **Copiar e colar:** `area-transf` (selecionar = copiar; guarda o texto); colar com Shift+Insert nos apps
  GTK/xterm/NetSurf e nos nossos (`est_cola`).
- **Terminal:** barra de rolagem larga, arrastável com o dedo, 2000 linhas.
- **Instância única** (padrão: nenhum app abre 2x):
  - `est_ja_aberto`/`est_unico` nos nossos apps; `unico` nos atalhos da loja;
  - exceções: Editor, SSH, Área remota, terminais.
- **Zumbis:** corrigidos com fork duplo (`est_executa`, lançador).
- ❌/⏸ **Vídeo pelo VPU:** decodifica bem, mas o desladrilhamento sai com riscos verdes → despriorizado
  (padrão segue o mpv).

## 3. Lições aprendidas

### Hardware e boot
1. **"Trava acima de 624 MHz" não era a CPU:** o U-Boot fixa os divisores AXI/AHB para a frequência
   do boot, e o cpufreq do Linux não mexe neles. Foi preciso corrigir no U-Boot (patch 0002).
   Suspeitar de "limite do chip" só depois de descartar a configuração.
2. **Testes de controle inválidos enganam:** o script não mandava `source` para U-Boot fora de uma
   pasta e invalidou dois testes. Conferir no log se o teste rodou do jeito planejado.
3. **"Travamento por memória" pode ser teste mal dimensionado** (memtest de 300 MB com rootfs na
   RAM). Dimensionar pelo MemAvailable.
4. **Defeito físico simples primeiro:** o microSD "não funcionava" por um GND mal soldado no slot;
   o som, por um alto-falante solto.
5. **SPL antigo no SD rouba o boot:** o `wipefs` não apaga a área do SPL (setores 16 a 1 MiB). É
   preciso zerar.
6. **Wi-Fi MT7601 com potência alta trava a placa:** TX a 10 dBm, sem a configuração "qualquer rede
   aberta".

### Software e Buildroot
7. **O Buildroot não percebe mudança em pacote local nem remove arquivo antigo do target.** O 03
   agora faz `dirclean` dos pacotes locais. Opção de pacote mudou? Faça `dirclean` dele.
8. **O olddefconfig descarta opção sem avisar** quando falta dependência
   (`WESTON_XWAYLAND` → `LIBEPOXY`; glamor → `MESA3D_OPENGL_GLX`). Conferir o `.config` final.
   E ao ligar um recurso novo (ex.: GLX), as **dependências já compiladas sem ele** (libepoxy,
   xorgproto no staging) precisam de `dirclean` também, senão faltam cabeçalhos.
9. **BusyBox não é GNU:** o tar não tem `-z`, `dmesg` não tem `-w`. Testar scripts no próprio tablet
   numa área isolada (`/tmp`) antes de gerar imagem.
10. **`udhcpc -q` sai depois do 1º lease e não renova:** o tablet sumia do DHCP do firewall.
11. **Weston no Buildroot:** o seatd já é serviço (não usar `seatd-launch`); o Xwayland precisa do
    `/tmp/.X11-unix`.
12. **Ler o /dev/fb0 com o X rodando trava a placa;** trocar binários ao vivo também coincidiu
    com travamentos. Regra: mudança só por imagem nova + boot.
13. **`pkill -f` com padrão amplo mata o próprio shell de controle.**

### Processo
14. **Leveza e toque primeiro:** o Weston desktop-shell funcionou tecnicamente, mas a experiência de
    "computador" foi reprovada. Avaliar a usabilidade com o dedo antes de investir.
15. **Disco pequeno exige disciplina:** um build ativo; versões para o NAS; builds antigos
    compactados e conferidos antes de apagar.
16. **Rede segmentada:** abrir só a porta do serviço (8088), nunca o painel do NAS.
17. **Testes curtos (~10 min)** e com critério claro; mudanças em lote, depois de ouvir o autor.

### Lições de 28/11
18. **Medir antes de corrigir:**
    - xdotool para geometria de janelas (o teclado não encolhia o app);
    - evtest para o touch (deriva de 10–36 px na faixa de baixo);
    - captura de tela para ver o que o usuário vê;
    - console USB (`/dev/ttyACM0`) quando o tablet está fora da rede.
19. **BusyBox não é GNU:**
    - `date +%N` não existe (o teclado fechava sozinho);
    - `tar` sem `-z`;
    - `wget` sem HTTPS;
    - conferir cada recurso.
20. **Hardware limita atalhos:** o LRADC (escada de resistores) não detecta dois botões juntos.
21. **Exclusões da loja/vertente:** só o `busybox` tem dependências "de ordem"; tratar todo pacote da base
    pela config base tirou o `libwayland` e o X não subiu. Conferir no cpio as bibliotecas do X depois de
    mexer em exclusões.
22. **`rsync -a` preserva a data:** mudança em `linux.fragment` durante outro build não entrou (dar `touch` e
    conferir o `.config` do kernel).
23. **Janela override-redirect é invisível ao WM:** o svkbd "dock" não reservava espaço.
24. **Variáveis do sh são globais:** funções do `lojactl` sobrescreviam o `id` do app.
25. **Log "parado" sem erro não é necessariamente o cliente:** a VPN pendurava na autenticação por causa
    de um AD da infraestrutura.
26. **Perguntas campo a campo num xterm são ruins no toque:** preferir app nativo (C + cairo) quando houver
    formulário; manter versão modo texto como alternativa.

### Lições de 02/12
27. **Dependência implícita quebra app da loja:** o configure acha no staging uma biblioteca que o `.mk` não
    declara (SDL_net no DOSBox, libass no RetroArch, sqlite no Mutt); a loja calcula as dependências pelos pacotes
    declarados e não a leva. Funciona enquanto outro app tiver instalado a bib e quebra quando ela sai. **Barreira:**
    `loja.py verificar` (roda no `empacotar`): todo ELF de app, das bibs e da imagem precisa resolver o NEEDED,
    senão o build para sem publicar.
28. **Motor de jogo que lê o botão por quadro perde o toque** (apertar e soltar no mesmo poll): segurar o soltar
    alguns quadros no backend (patch `scummvm/0001`).
29. **Registrar o status a cada resultado:** a queda de energia de 02/12 levou o que só estava na conversa.

### Lições de 03–07/12
30. **Comando de atalho longo é cortado em silêncio:** o lançador guardava o `Exec` em 256 bytes ("unterminated quoted
    string" só no log). Limite verificado no build (`checa_exec`) e comandos longos em scripts.
31. **O `timeout` do BusyBox devolve 0 ao matar:** um programa que "sai na hora" pode ter sido morto pelo próprio teste.
32. **Dois defeitos podem se sobrepor:** o conector de carga quebrado escondeu o U-Boot corrompido. Separar as partes
    (FEL com a chave do SD; `RAIZ=nand` sobe o sistema da NAND com o boot pelo cabo; `CONFERE=1` lê o boot sem gravar).
33. **NAND MLC: nunca deixar bloco incompleto.** A última página gravada de um bloco aberto sai com ~30/40 bits
    corrigidos e fica ilegível em dias. A hipótese inicial (falta de randomizador) caiu com um experimento de 10 min
    num bloco livre (XOR deu o mesmo resultado): testar a hipótese antes de mexer no driver.
34. **Rajadas de `error -71` em full-speed a cada Power** = USB física ruim (conector), não placa morta.

## 4. O que esperamos (roadmap)

Ordem combinada com o autor (detalhes e decisões em `docs/08`).

**Feito até a ALFA 0.8 (27–28/11):**
- correções do teste da 0.7;
- controle virtual para jogos;
- categorias Segurança, Diagnóstico e Escritório;
- base sólida da loja: bibliotecas compartilhadas e atualização automática;
- VPN (FortiGate SSL em vez de WireGuard, decisão do autor);
- backup no NAS;
- energia;
- captura de tela;
- fonte global;
- teclado refeito;
- copiar e colar;
- instância única;
- zumbis.

**Próximos passos:**
1. ✅ **BETA 0.3 congelada** em `releases/beta-0.3/` (28/11).
1b. ✅ **BETA 0.4: roda da NAND interna**, independente do notebook e do SD (28/11) — `docs/11-nand-interna.md`.
2. **Revisão app por app** (pedido do autor: primeiro o geral, depois cada app): Ferramentas de rede, Sobre,
   Planilha, Tocador, Galeria, VPN, Arquivos etc.
3. **Pastas do NAS no Arquivos**: SMB (exige 445 no FortiGate) ou WebDAV pela 8088 (sem mexer no firewall).
4. **Navegação pesada e YouTube via homelab** (proxy/navegador remoto).
5. **Menu de toque longo** com Copiar/Colar/Selecionar tudo nos nossos campos de texto.
6. **Teclado:** observar a faixa de baixo depois da "tecla presa"; se ainda falhar, erguer o teclado ou
   aumentar a última fileira.
7. **Espelho da loja no GitHub** — sem `backups/tablet/` e sem segredos.
8. **Versão mobile** (Weston em modo quiosque) e **tela de login** para escolher a interface.
9. **Versão final:**
   - ✅ rodar da **NAND interna** — feito na BETA 0.4;
   - ✅ **atualização do sistema pela rede, sem notebook** (29/11): Configurações → Atualizações; A/B na NAND com seletor de boot e volta automática; bateria > 60%;
   - atualização do sistema pela loja;
   - unificar as vertentes.
10. **Despriorizados/futuro:**
    - vídeo pelo VPU (riscos verdes no desladrilhamento);
    - Galeria com escala pela GPU;
    - correção não linear das bordas do touch;
    - travamento ao soltar o cabo USB.

## BETA 0.5 (29/11/2026) — atualiza sozinha pela rede
- `releases/beta-0.5/`, build `20261129-1631`, aprovada pelo autor.
- **Novidades:**
  - atualização do sistema pela rede (A/B + seletor de boot, volta automática, bateria > 60%);
  - Wi-Fi com várias redes;
  - app Armazenamento;
  - toque longo Copiar/Colar/Selecionar tudo (campos nativos + menu universal no `toque-longo`);
  - olho nas senhas;
  - NAS SMB no Arquivos;
  - pendrives (não testado);
  - foco do teclado.
- **Lições:**
  - depois do `pivot_root`, usar o BusyBox do seletor;
  - o UBI não renomeia volume montado;
  - sem foco definido, o X manda as teclas para a janela sob o dedo (o svkbd);
  - casar erros pelo texto, não por números soltos;
  - `set -e` e os scripts que saem com 1 quando dão certo.
- **Próximos:**
  - navegação pelo homelab;
  - revisão app por app;
  - GitHub;
  - mobile/login;
  - kernel pela rede;
  - pendrive (cabo OTG);
  - velocidade da NAND;
  - VPU.
