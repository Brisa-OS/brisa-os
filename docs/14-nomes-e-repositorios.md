# 14 — Nomes e repositórios (Brisa)

> **Decisão do Alan (08/12):** o sistema operacional se chama **Brisa** ("Brisa OS"). Cada programa
> desenvolvido por nós usa **marca + função** ("Brisa Arquivos") e tem **repositório próprio no GitHub** (09/12: era
> "Bitbucket" por confusão de nomes; conta `themaxalan-dot`),
> com o nome `brisa-<função>`. Na tela, o nome curto continua aparecendo onde já aparece ("Arquivos"). O nome
> completo vai no "Sobre", nos LEIA-ME e nos repositórios.
>
> **Antes de publicar:** conteúdo revisado; sem segredos (PSK, senhas, `nas.conf`, `vpn.conf`, `backups/tablet/`);
> licença definida por repositório.
>
> **09/12 — criados (privados) e publicados** pelo `scripts/17-publica-github.sh`, a partir de `scripts/github/repos.conf`
> (mapa programa → arquivos). A exportação nunca leva `root/.ssh/authorized_keys`, aplica `privado/github-sanitiza.sed`
> (rede de casa, MAC, nomes) e barra o envio se sobrar algo de `privado/github-proibidos.txt`. A pasta `privado/` não é
> exportada. Licenças: `brisa-os` GPL-2.0; programas GPL-3.0; `brisa-teclado` MIT.

> **24/12 (tarde) — REGRA: PORTUGUÊS PRINCIPAL + INGLÊS COMO OPÇÃO (correção do Alan; vale para a organização inteira e
> substitui o "README.md = inglês" do item abaixo):**
> - em todos os repositórios, **`README.md` = português** e **`README.en.md` = inglês**; no topo dos dois, o seletor
>   "🇧🇷 Português · 🇺🇸 English" (a língua da página sem link, a outra com link). Quem faz é o `leia_me` do `scripts/17`
>   (função `seletor`: troca qualquer seletor antigo das 3 primeiras linhas pelo padrão);
> - **descrição de cada repositório = "português · inglês"** (campo único, até 350 caracteres): o português vem do
>   `repos.conf`, o inglês do `repos-en.conf`; quando não cabe, o 5º campo do `repos-en.conf` traz um português curto
>   (hoje: brisa-tela, brisa-jogos, brisa-heroes-remoto); a organização: "Linux leve … · Lightweight …";
> - **perfil** (`.github` e `.github-private`): português primeiro, inglês num bloco recolhível "🇺🇸 English"
>   (`scripts/github/README-perfil-org.md`, `publica-perfil.sh`).
>
> **24/12 (tarde) — os 9 privados ficaram PÚBLICOS** (decisão do Alan: "pode tornar tudo público"): brisa-cobrinha,
> brisa-vnc, brisa-backup, brisa-jogos, brisa-info, brisa-heroes-remoto, brisa-yt, brisa-tela e brisa-imperios. O
> `.github-private` continua privado (perfil interno). Antes de abrir:
> - **limpeza na origem:** brisa-tela (`docs/rede-e-portas.md` genérico com IPs de documentação RFC 5737; a versão real
>   da casa foi para `docs/casa-rede-e-portas.md`, que com o `docs/servidor-casa.md` fica **fora do export**;
>   `instalacao-ubuntu-24.04.md` genérico; instalador sem IPs padrão; README do Navegador Brisa 0.8); brisa-heroes-remoto
>   (`projetos/brisa-heroes-remoto/docs/desenho.md` público novo, o `docs/31` deixou de ser exportado como desenho);
>   brisa-info (seção "Fontes e termos" com cada fonte só por nome, link e termos; `instala.sh` pede `TABLET_IP`/
>   `ADMIN_REDE`/`DNS_LAN` na 1ª instalação); brisa-yt (aviso de uso pessoal e Termos do YouTube, conta só como opção
>   genérica, `docker-compose.exemplo.yml` público; `servidor/login/` e o compose real fora do export); brisa-jogos
>   (`CREDITOS.md`; ícone do DevilutionX trocado por um nosso, receita REV 3; VCMI e Freeciv com atribuição GPL-2.0);
>   brisa-imperios (`dados/LICENCA-ARTE.md`: código GPL-3.0, arte do 0 A.D. CC BY-SA 3.0, modificações listadas; ícone
>   da loja creditado); brisa-vnc/cobrinha/backup com README próprio em PT e EN (`scripts/github/README-<repo>*.md`);
> - **exclusões no export:** sintaxe nova `!caminho` (relativo ao destino) no `repos.conf`;
> - **histórico:** sem segredos (varredura `git log -p` de todos os commits: tokens só de exemplo, sem PSK, chaves,
>   10.10.x, MAC real, e-mail pessoal), mas os commits antigos tinham a topologia (sanitizada) e caminhos do notebook:
>   os 9 foram **reescritos com um único commit limpo** (órfão + `push -f`) antes de abrir.

> **24/12 — vitrine em inglês (pedido do Alan: visibilidade, inglês em todas as páginas; a ordem dos idiomas foi
> CORRIGIDA no mesmo dia, ver acima):**
> - ~~**README.md = inglês**~~ (o que o GitHub mostra) e **README.pt-BR.md = português** em todos os repositórios. Os modelos
>   continuam como `README*.md` (pt) + `README*.en.md` (en); o `scripts/17` troca no fim do `leia_me` e reaponta os
>   links de idioma (README próprio sem a linha de idioma ganha uma no topo). README em inglês próprios para os
>   projetos à parte: `scripts/github/README-{brisa-tela,brisa-yt,brisa-info,brisa-heroes-remoto,brisa-vnc,brisa-jogos}.en.md`.
> - **Descrição, tópicos e página** vêm de `scripts/github/repos-en.conf` (`repo | descrição en | tópicos extras | nome
>   de exibição`): descrição em inglês + "· part of Brisa OS, Linux for the Ainol Novo 7 tablet (Allwinner A13)";
>   tópicos = 12 comuns (`linux`, `embedded-linux`, `buildroot`, `allwinner-a13`, `touchscreen`, `lightweight`…) + os
>   do repositório, até 20 (substituídos pela API, não somados); página = `brisa-os` (no `brisa-os`: a versão estável).
>   Só a vitrine, sem código: `scripts/17-publica-github.sh vitrine [repo...]`.
> - **Perfil:** `scripts/github/publica-perfil.sh` publica nos dois (`.github` e `.github-private`), inglês primeiro e
>   português em `<details>`, barra padrões proibidos; `ORG=1` ajusta a organização (nome "Brisa OS", descrição em
>   inglês, blog = `brisa-os`, local "Brazil"; nunca e-mail).
> - **Logo:** `scripts/github/gera-logo.py privado/github scripts/github/repos-en.conf` → `privado/github/logo-org-500.png`
>   (+ `.svg`, prévia 40 px) e `privado/github/social/<repo>.png` (1280×640). O upload (avatar e social preview) é do
>   Alan, pelo navegador. Visibilidade dos privados não mudava (decisão revista à tarde: os 9 abertos, ver acima).

## Programas nossos (pacotes em `buildroot-ext/package/`)

| Pacote | Nome | Repositório | O que é |
|---|---|---|---|
| `comum` (`estacao.h`) | Brisa Base | `brisa-base` | Biblioteca comum dos apps (tema, toque, janela, teclado) |
| `lancador` | Brisa Início | `brisa-inicio` | Tela inicial, barra de status, painel rápido |
| `menu-iniciar` | Brisa Menu | `brisa-menu` | Menu iniciar por categorias |
| `alternador` | Brisa Alternador | `brisa-alternador` | Troca de apps (botão Home) |
| `configuracoes` | Brisa Configurações | `brisa-configuracoes` | Configurações do sistema |
| `loja` (+ `lojactl`, `scripts/loja.py`) | Brisa Loja | `brisa-loja` | Loja de apps (cliente, receitas, empacotador) |
| `arquivos` | Brisa Arquivos | `brisa-arquivos` | Gerenciador de arquivos (com NAS e pendrive) |
| `armazenamento` | Brisa Armazenamento | `brisa-armazenamento` | Uso do armazenamento |
| `galeria` | Brisa Galeria | `brisa-galeria` | Visualizador de imagens |
| `tocador` | Brisa Música | `brisa-musica` | Tocador de música |
| `videos` | Brisa Vídeos | `brisa-videos` | Vídeos |
| `calculadora` | Brisa Calculadora | `brisa-calculadora` | Calculadora |
| `calendario` | Brisa Calendário | `brisa-calendario` | Calendário com feriados |
| `relogio` (+ `despertador`) | Brisa Relógio | `brisa-relogio` | Alarmes, cronômetro, temporizador |
| `controle` (+ `jogar`) | Brisa Controle | `brisa-controle` | Controle virtual dos jogos |
| `ponte` | Brisa Ponte | `brisa-ponte` | Ponte (ver `docs/13`) |
| `painel` (+ `painel-roda`, `pergunta`) | Brisa Painel | `brisa-painel` | Ferramentas de terminal em painel de toque |
| `vpn-fortinet` | Brisa VPN | `brisa-vpn` | VPN Fortinet (gráfica + texto) |
| `config-wifi` (+ `wifi-redes`, `wifi-sobe`, `vigia-wifi`) | Brisa Wi-Fi | `brisa-wifi` | Wi-Fi: redes, conexão e vigia |
| `sobre` | Brisa Sobre | `brisa-sobre` | Sobre o tablet |
| `captura` | Brisa Captura | `brisa-captura` | Captura de tela |
| `area-transf`, `toque-longo` | Brisa Copiar e Colar | `brisa-copiar-colar` | Área de transferência e menu de toque longo |
| `botoes-tela`, `teclas` | Brisa Botões | `brisa-botoes` | Botões físicos e na tela |
| `standby-tela` | Brisa Energia | `brisa-energia` | Tela apagada, energia; com `carga` (tela de carga, guarda-bateria, `aviso`, `desligar`) |
| `calibra-toque` (+ `touch-guiado`, `touch-teste`) | Brisa Toque | `brisa-toque` | Calibração e teste do touch |
| `svkbd` (patches 0004+) | Brisa Teclado | `brisa-teclado` | Patches do teclado virtual sobre o svkbd (upstream: suckless) |
| `brisa-interfaces` (`brisa-sessao`, `brisa-interface`, `brisa-classica`, `menu-classico`, `brisa-retro-wm`, `interface-teste`) | Brisa Interfaces (Clássica e Retrô) | `brisa-interfaces` | Seletor de interface (22/12, `docs/34`): laço da sessão, Brisa Clássica (tela inicial da BETA 0.6 atualizada) e a área de trabalho/menu Iniciar da Brisa Retrô |
| `brisa-sobmedida` (`brisa-sobmedida`, `sobmedida-prep`, `sobmedida-teste`) | Brisa Sob Medida | `brisa-interfaces` | Interface leve em C + libxcb (23/12, `docs/34` F4–F6): blocos personalizáveis (relógio, widgets, atalhos, dock), gaveta de apps, cortina e gestos |
| `icewm` (tema `brisa-retro` + configuração) | — (IceWM, terceiro) | `brisa-os` | WM da Retrô; o tema e a configuração para toque são nossos (`scripts/gera-tema-retro.py`) |

## Sistema (fora dos apps)

| Parte | Repositório | Conteúdo |
|---|---|---|
| BR2_EXTERNAL (DTS, configs, overlay, seletor A/B, receitas) | `brisa-os` | O sistema em si; aponta os apps por versão |
| Scripts do notebook (03, 04, 12–16, FEL, NAND) | `brisa-os` (pasta `scripts/`) | Build, boot pelo FEL, gravação na NAND, publicação |
| Patches do U-Boot e do kernel | `brisa-os` (pasta `patches/`) | Incluindo o modo SLC da NAND (Hynix BTR) |

## Projetos à parte (pasta `projetos/`, decisão de 16/12)

Sistemas cliente-servidor que servem além do tablet: servidor, protocolo e clientes de várias arquiteturas no mesmo
repositório. O Brisa OS só consome o cliente (pacote da loja, compilado a partir de `projetos/<nome>/cliente`; o
`scripts/03` copia `projetos/` para o lado do `buildroot-ext`).

| Pasta | Nome | Repositório | O que é |
|---|---|---|---|
| `projetos/brisa-tela` (pacote `tela`) | **Navegador Brisa** (antiga Brisa Tela Remota, 23/12) | `brisa-tela` (criado 16/12, público 24/12) | Navegador completo no servidor (Firefox no SERVIDOR-CASA): modo página (imagem que rola no tablet), modo leitura, campo local, despacho de vídeo/documento para os apps do tablet e vídeo ao vivo quando preciso (`docs/24`). Os outros navegadores (NetSurf, Dillo, Links, Lynx) continuam; o padrão se escolhe em Configurações → Apps padrão; links de qualquer app: `abre-link URL` |
| `projetos/brisa-yt` (pacote `yt`) | Brisa YT | `brisa-yt` (18/12, público 24/12) | YouTube leve: servidor com yt-dlp + ffmpeg (contêiner no SERVIDOR-CASA, `/yt/` na porta do Tela), app de toque, toca pelo Vídeos (VPU) |
| `projetos/brisa-vnc` (pacotes `vnc`, `vnc-servidor`) | Brisa VNC / Brisa VNC Servidor | `brisa-vnc` (18/12, público 24/12) | Cliente VNC de toque (libvncclient) e servidor x11vnc com senha nova a cada vez |
| `projetos/brisa-imperios` (pacote `brisa-imperios`, receita pendente) | Brisa Impérios | `brisa-imperios` (21/12, público 24/12) | Estratégia em tempo real para toque; código GPL-3, arte e sons do 0 A.D. CC BY-SA 3.0 |
| `projetos/brisa-jogos/<id>` (corsixth, devilutionx, vcmi, opendune, 7kaa, stargus, freeciv) | Brisa Jogos | `brisa-jogos` (público 24/12) | Jogos com motor livre: receita, pacote, patches, lançador e LEIA-ME passo a passo (dados originais nunca no repositório) + impressões de desempenho no A13 |
| `projetos/brisa-imperios` | Brisa Impérios | `brisa-imperios` (público 24/12; código GPL-3, arte CC BY-SA 3.0 do 0 A.D.) | Estratégia histórica em tempo real, original, feita para toque (docs/29) |
| `buildroot-ext/package/brisa-notas` (app `notas`, receita pendente) | Brisa Notas | `brisa-notas` (a criar, privado) | Notas rápidas em .txt (`/root/Notas`), busca sem acento, lixeira, salva sozinho (C1, `docs/28`) |
| `buildroot-ext/package/brisa-tarefas` (app `tarefas`, receita pendente) | Brisa Tarefas | `brisa-tarefas` (a criar, privado) | Listas de tarefas/compras no formato todo.txt (`/root/Tarefas`), ✓ grande, reordenar, limpar feitos (C2, `docs/28`) |
| `buildroot-ext/package/brisa-senhas` (app `senhas`, receita `senhas`) | Brisa Senhas | `brisa-senhas` (a criar, privado) | Cofre de senhas KeePass `.kdbx` 4 (`kdbx.c` próprio sobre OpenSSL/expat/zlib) + gerador; `senhas gerar`/`senhas escolher` para outros apps (C16, `docs/28`) |
| `projetos/brisa-monitor` (futuro) | Brisa Monitor | `brisa-monitor` | Coletor no homelab + painel no tablet: recursos, alertas de inatividade, Wake-on-LAN (`docs/26`) |

## Fora (terceiros, só empacotados)
RetroArch e núcleos, DOSBox, ScummVM, sc-im, openfortivpn, Freedoom, jogos: não ganham nome Brisa nem repositório
próprio; patches nossos ficam no `brisa-os`.

## Pendente
- [x] Conta GitHub `themaxalan-dot` e acesso (`gh`, chave SSH) — 09/12.
- [x] Antes de tornar público (09/12): imagem pública (`scripts/18-imagem-publica.py`, overlay privado em `privado/overlay`),
      fontes de terceiros (versão `fontes`), `lojactl` com HTTPS e Releases do GitHub.
- [ ] Trocar "Estação" por "Brisa" na interface (Sobre, tela de boot, `/etc/estacao-versao` → `/etc/brisa-versao`,
      textos). Os nomes internos (`estacao.h`, `estacao.conf`) ficam por compatibilidade, até uma migração planejada.
- [x] Licença de cada repositório: GPL-3.0 nos apps (`<PKG>_LICENSE` nos `.mk`), GPL-2.0 no `brisa-os`, MIT no teclado.
- **GitHub (24/12):** avatar da organização (logo do Brisa, `privado/github/logo-org-500.png`) e social preview dos 28 repositórios públicos enviados pelo navegador (conferido: `usesCustomOpenGraphImage` = true nos 28); 6 fixados na página da organização (brisa-os, loja, masmorra, arquivos, configuracoes, base).
