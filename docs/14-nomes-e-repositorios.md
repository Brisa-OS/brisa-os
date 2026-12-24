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
| `projetos/brisa-tela` (pacote `tela`) | **Navegador Brisa** (antiga Brisa Tela Remota, 23/12) | `brisa-tela` (criado 16/12, privado) | Navegador completo no servidor (Firefox no SERVIDOR-CASA): modo página (imagem que rola no tablet), modo leitura, campo local, despacho de vídeo/documento para os apps do tablet e vídeo ao vivo quando preciso (`docs/24`). Os outros navegadores (NetSurf, Dillo, Links, Lynx) continuam; o padrão se escolhe em Configurações → Apps padrão; links de qualquer app: `abre-link URL` |
| `projetos/brisa-yt` (pacote `yt`) | Brisa YT | `brisa-yt` (18/12, privado) | YouTube leve: servidor com yt-dlp + ffmpeg (contêiner no SERVIDOR-CASA, `/yt/` na porta do Tela), app de toque, toca pelo Vídeos (VPU) |
| `projetos/brisa-vnc` (pacotes `vnc`, `vnc-servidor`) | Brisa VNC / Brisa VNC Servidor | `brisa-vnc` (18/12, privado) | Cliente VNC de toque (libvncclient) e servidor x11vnc com senha nova a cada vez |
| `projetos/brisa-imperios` (pacote `brisa-imperios`, receita pendente) | Brisa Impérios | `brisa-imperios` (21/12, **privado até a 1.0**) | Estratégia em tempo real para toque; código GPL-3, arte e sons do 0 A.D. CC BY-SA 3.0 |
| `projetos/brisa-jogos/<id>` (corsixth, devilutionx, vcmi, opendune, 7kaa, stargus, freeciv) | Brisa Jogos | `brisa-jogos` (a criar, privado) | Jogos com motor livre: receita, pacote, patches, lançador e LEIA-ME passo a passo (dados originais nunca no repositório) + impressões de desempenho no A13 |
| `projetos/brisa-imperios` | Brisa Impérios | `brisa-imperios` (a criar, privado; código GPL-3, arte CC BY-SA 3.0 do 0 A.D.) | Estratégia histórica em tempo real, original, feita para toque (docs/29) |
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
