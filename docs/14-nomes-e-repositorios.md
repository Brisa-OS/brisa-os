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

## Sistema (fora dos apps)

| Parte | Repositório | Conteúdo |
|---|---|---|
| BR2_EXTERNAL (DTS, configs, overlay, seletor A/B, receitas) | `brisa-os` | O sistema em si; aponta os apps por versão |
| Scripts do notebook (03, 04, 12–16, FEL, NAND) | `brisa-os` (pasta `scripts/`) | Build, boot pelo FEL, gravação na NAND, publicação |
| Patches do U-Boot e do kernel | `brisa-os` (pasta `patches/`) | Incluindo o modo SLC da NAND (Hynix BTR) |

## Fora (terceiros, só empacotados)
RetroArch e núcleos, DOSBox, ScummVM, sc-im, openfortivpn, Freedoom, jogos: não ganham nome Brisa nem repositório
próprio; patches nossos ficam no `brisa-os`.

## Pendente
- [x] Conta GitHub `themaxalan-dot` e acesso (`gh`, chave SSH) — 09/12.
- [ ] Antes de tornar público: imagem "pública" sem a chave SSH do autor (`authorized_keys`) e com a loja do GitHub
      no `loja.conf`; fontes de terceiros (`make legal-info`) junto dos apps compilados; `lojactl` com HTTPS (curl).
- [ ] Trocar "Estação" por "Brisa" na interface (Sobre, tela de boot, `/etc/estacao-versao` → `/etc/brisa-versao`,
      textos). Os nomes internos (`estacao.h`, `estacao.conf`) ficam por compatibilidade, até uma migração planejada.
- [x] Licença de cada repositório: GPL-3.0 nos apps (`<PKG>_LICENSE` nos `.mk`), GPL-2.0 no `brisa-os`, MIT no teclado.
