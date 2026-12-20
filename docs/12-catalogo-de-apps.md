# Catálogo de apps para a loja (29/11/2026)

> **Decisão do Alan (29/11):** fazer o lote 1 e o lote 2. O lote 3 (VLC, SuperTux, Minetest, SuperTuxKart,
> Stellarium, Kodi, Midori) está **descartado**: não compilar nem propor de novo sem pedido.

Pedido do Alan: revisar os apps e ampliar a loja com jogos, emuladores (DOOM incluído), VLC (avaliar) e
programas de terminal e gráficos que caibam no tablet com pequenas adaptações para toque.

**Critérios do tablet:**
- Cortex-A8 a 1 GHz, 512 MB de RAM (~380 MB livres com a interface);
- Mali-400 com lima: GLES 2 e OpenGL 2.1 limitado;
- tela 800×480 de toque, sem teclado físico (teclado virtual e controle virtual do sistema).

**Como entram:** pela receita da loja (`buildroot-ext/loja/receitas/`). As dependências usadas por 2+ apps viram
bibliotecas `bib-*` compartilhadas. Os jogos usam o comando `jogar` (controle virtual por perfil) e os apps de
terminal usam `xterm` (com `com-teclado` quando se digita).

## Lote 1: pacotes prontos do Buildroot (compilando, 29/11)
| App | Categoria | Adaptação para toque | Observação |
|---|---|---|---|
| **DOOM** (PrBoom + episódio shareware) | Jogos | controle virtual (perfil `doom`: ✕ atira, ○ usa, □ corre, △ mapa) | SDL 1.2 (biblioteca já existente), 800×480 |
| **Tyrian** (OpenTyrian + dados) | Jogos | controle virtual | jogo completo, liberado como freeware |
| **Stella** (Atari 2600) | Emuladores | controle virtual; ROMs em Dados/roms | SDL2 |
| htop | Diagnóstico | o toque já funciona no htop | |
| ncdu | Diagnóstico | setas pelo teclado virtual | começa em /mnt/sd |
| nano, Vim, tmux, Git, Python 3 | Desenvolvimento | com o teclado virtual aberto | Python vira biblioteca compartilhada (o Ranger também usa) |
| Ranger | Utilitários | terminal | |
| Irssi (IRC), Mutt (e-mail) | Internet | teclado virtual | |
| Sylpheed (e-mail gráfico) | Internet | GTK2 (biblioteca já existente) | revisar o tamanho da janela |

Junto vão as novas categorias do menu iniciar: **Emuladores**, **Desenvolvimento** e **Segurança** (os apps de
Segurança caíam em "Outros").

## Lote 2: emuladores e jogos com pacote próprio (BR2_EXTERNAL)
| App | Viabilidade no A13 | Plano |
|---|---|---|
| **RetroArch + núcleos leves** | Boa: é o padrão dos portáteis ARM da mesma classe; GLES2 no Mali-400; **controle de toque próprio** (overlays) | NES (fceumm/QuickNES), SNES (snes9x2005), Game Boy/GBC (gambatte), GBA (gpsp, com dynarec ARM), Mega Drive/Master System (picodrive, com dynarec ARM), PC Engine (beetle-pce-fast). Uma interface só para todos |
| **ScummVM** | Ótima: point-and-click é perfeito para toque | SDL2; jogos livres (Beneath a Steel Sky, Flight of the Amazon Queen, Lure of the Temptress, Drascula) |
| **DOSBox** (0.74 ou Staging) | Média: jogos de DOS até ~486 | SDL; controle virtual e teclado |
| **Freedoom 1 e 2** | Ótima: WADs livres e completos para o PrBoom | só dados |
| Chocolate Doom / Heretic / Hexen | Boa | só se pedirem (os WADs de Heretic e Hexen são comerciais) |
| Frotz + aventuras de texto livres | Ótima: teclado virtual | jogos com licença livre |
| Jogos de tabuleiro (xboard + Stockfish, sudoku, minas) | Boa | avaliar: o Stockfish é pesado, limitar o nível |

## Lote 3: DESCARTADO (decisão do Alan, 29/11: "o lote 3 fica fora, alternativas descartadas")
| App | Situação |
|---|---|
| **VLC 3.0.21** | O Buildroot tem, mas a interface gráfica é Qt5 (+30 a 40 MB e ~60 MB de RAM). A decodificação é por software, igual ao mpv, e o VLC 3 **não usa o VPU (cedrus)**. **Viável sem a interface Qt** (núcleo + interface ncurses ou skins2, ou como motor do nosso tocador), mas sem ganho sobre o mpv atual. Recomendação: só se o Alan quiser o nome VLC; a versão sem Qt fica como "experimental" |
| SuperTux | Exige OpenGL de desktop (GLEW/GLX); com lima pode funcionar em GL 2.1, mas é arriscado |
| Minetest, SuperTuxKart, Stellarium | Pesados demais para o Mali-400 e 512 MB |
| Kodi | Pesado demais (e duplica o que já temos) |
| Midori (WebKit) | Pesado; a navegação pesada vai para o homelab |

## Terminal e rede: candidatos para o painel "Ferramentas de rede"
mtr, iperf3, tcpdump e nmap (conferir o que o painel já tem), rsync, Transmission (daemon + interface web
local), espeak (voz).

## Lote 2: pacotes escritos (29/11)
Em `buildroot-ext/package/`, com hash conferido quando o projeto publica (ScummVM, DOSBox) ou registrado no
download (Freedoom, jogos do ScummVM, RetroArch).

- **Freedoom 0.13.0** (`freedoom`): `freedoom1.wad` e `freedoom2.wad`. Apps "Freedoom: Fase 1/2" usam o PrBoom
  (que vira `bib-prboom`, compartilhado com o DOOM).
- **ScummVM 2.8.1** (`scummvm`):
  - engines sky, queen, lure, drascula e scumm; SDL2 sem OpenGL;
  - app "ScummVM" para os jogos do usuário (Dados/jogos);
  - jogos gratuitos oficiais, cada um com seu pacote de dados e app:
    - Beneath a Steel Sky (CD com vozes);
    - Flight of the Amazon Queen (com vozes);
    - Lure of the Temptress;
    - Drascula (inglês + trilha; o pacote internacional não tem português).
- **DOSBox 0.74-3** (`dosbox`):
  - SDL 1.2, núcleo dinâmico ARM;
  - janela 800×400 (o teclado virtual encaixa);
  - C: = Início/DOS.
- **RetroArch 1.19.1** (`retroarch`):
  - GLES2 por EGL no X11 (driver `gl` + contexto `xegl`), menu RGUI (sem assets), ALSA;
  - sem Qt, rede, ffmpeg nem atualizador online;
  - configuração comum em `/usr/share/estacao/retroarch/retroarch.cfg`;
  - um app por sistema, cada um com a sua pasta de ROMs em Início/ROMs:
    - NES (fceumm);
    - SNES (snes9x2005);
    - Game Boy/Color (gambatte);
    - GBA (gpsp);
    - Mega Drive/Master System (picodrive);
    - PC Engine (beetle-pce-fast).
  - **Controle virtual:** perfil `retroarch` (✕=z ○=x □=a △=s START=Return); o **SELECT abre o menu** do RetroArch (F1).
  - **Lições do configure** (testado fora do Buildroot):
    - `CROSS_COMPILE` não pode ficar vazio (senão ele põe `-L/usr/lib64` do notebook);
    - `--enable-neon` exige `-mfpu=neon`;
    - o driver `gl` não aparece no `strings` (nome curto); conferir pelo `gl2.o`.
- **toque-longo:** jogos e emuladores usam o clique direito (no ScummVM, segurar = examinar).
- **Menu iniciar:** categorias Emuladores, Desenvolvimento e Segurança.

## Theme Hospital pelo CorsixTH (19/12, pedido do Alan)
| App | Categoria | Adaptação para toque | Observação |
|---|---|---|---|
| **Theme Hospital** (CorsixTH 0.70.3, MIT; receita `corsixth`, pacote `buildroot-ext/package/corsixth`) | Jogos | toque = botão esquerdo; **arrastar com um dedo rola o mapa** (patch 0001); dois dedos = pinça/zoom e arrasto (do próprio CorsixTH, XInput2 do SDL2); segurar = botão direito (`brisa-texto`, se `corsix-th` estiver na lista NATIVOS); sem rolagem pela borda | **Precisa dos arquivos do jogo original** (não vêm na loja nem no GitHub): pasta com DATA, LEVELS e QDATA em `/mnt/cartao/Jogos/ThemeHospital` (ou Início › Jogos › ThemeHospital, ou um `.iso`). Sem eles abre a tela nativa `hospital-dados`. Lua 5.4 (LuaJIT exigiria gcc-multilib no notebook), sem vídeos (FFmpeg 4.4 < 5.1 exigido), sem música (MIDI pesado; liga no próprio jogo). Ícone: logo do CorsixTH (`Original_Logo.svg`, MIT) |

## Heroes III pelo VCMI (19/12, pedido do Alan)
| App | Categoria | Adaptação para toque | Observação |
|---|---|---|---|
| **Heroes III** (VCMI 1.7.5, GPL-2; receita `vcmi`, pacote `buildroot-ext/package/vcmi`) | Jogos | toque nativo do VCMI (o mesmo do Android: segurar = botão direito, arrastar rola o mapa), resolução 800×480 com escala automática | **Precisa dos arquivos do Heroes III Complete ou Shadow of Death** (Data com `H3ab_bmp.lod`, Maps, Mp3) em `/mnt/cartao/Jogos/Heroes3`; sem eles abre a tela nativa `heroes3-dados`. A **HD Edition não serve** (o VCMI recusa: falta o Armageddon's Blade). Só o cliente (servidor embutido); sem launcher/editor Qt, sem vídeos, sem Lua/ERM; IAs Nullkiller, BattleAI e StupidAI (sem MMAI/onnxruntime e Nullkiller2). FuzzyLite do submódulo fixado no commit da tag. Ícone: o do VCMI (`clientapp/icons`, GPL) |

Onde comprar os dados: [Heroes of Might and Magic 3: Complete (GOG)](https://www.gog.com/en/game/heroes_of_might_and_magic_3_complete_edition). Dados do Alan (GOG, 20/12) já extraídos em `~/build/ainol-a13/dados-jogos/Heroes3`.

## Diablo pelo DevilutionX (19/12, pedido do Alan)
| App | Categoria | Adaptação para toque | Observação |
|---|---|---|---|
| **Diablo** (DevilutionX 1.5.5, Sustainable Use License; receita `devilutionx`, pacote `buildroot-ext/package/devilutionx`) | Jogos | controle virtual de toque nativo do DevilutionX (direcional à esquerda; atacar, magia, poções e menu à direita) via XInput2 multitoque do SDL2; menus por toque | **Precisa do `DIABDAT.MPQ`** do jogo original (CD, GOG ou Battle.net; não vem na loja nem no GitHub) em `/mnt/cartao/Jogos/Diablo`; com `hellfire.mpq`, `hfmonk.mpq`, `hfmusic.mpq`, `hfvoice.mpq` também o Hellfire. Sem eles abre a tela nativa `diablo-dados`. Só um jogador (`NONET`), 800×480 sem ampliação, áudio 22 kHz, sem vídeo de abertura. Os dados do Alan saíram do NAS (CD híbrido PC/Mac em `.sit` + CD do Hellfire em `.toast`). Ícone: o do DevilutionX (CC BY 4.0). Projeto: `projetos/brisa-jogos/devilutionx/` |

## Dune II pelo OpenDUNE e Seven Kingdoms (19/12, pedido do Alan)
| App | Categoria | Adaptação para toque | Observação |
|---|---|---|---|
| **Dune II** (OpenDUNE commit `5b3905d`, GPL-2; receita `opendune`, pacote `buildroot-ext/package/opendune`) | Jogos | o original é de **um botão** de mouse: toque = clique; ordens pelos botões da lateral ou tocando no mapa; rolar pelo radar | **Precisa dos arquivos da versão 1.07** (EU, HitSquad ou US; 1.0/1.1 não servem; não vêm na loja nem no GitHub): `DUNE2.EXE` + `.PAK` em `/mnt/cartao/Jogos/Dune2`; sem eles abre a tela nativa `dune2-dados`. Tela cheia sem trocar o modo (patch 0001), 30 q/s, sem música (MIDI; efeitos e vozes sim). Dados do Alan: `Dune II … (1993)(Avalon Interactive).zip` (US 1.07, testado no notebook). Ícone próprio. Projeto: `projetos/brisa-jogos/opendune/` |
| **Seven Kingdoms** (7kaa 2.15.5, GPL-2, código **e dados** livres; receita `seven-kingdoms`, pacote `buildroot-ext/package/seven-kingdoms`) | Jogos | patch 0001 (`SK_TOQUE=1`): tocar = clique esquerdo, arrastar = caixa de seleção, **segurar parado 0,55 s = botão direito** (ordens), dois dedos = rolar (do próprio 7kaa); descarta o botão direito do toque longo do sistema com o dedo na tela | Jogo completo na loja (~100 MB instalados), estilo Age of Empires. 800×600 fixo → 640×480 centrado. Português do Brasil (tradução do 7kfans, `LANGUAGE` com o locale C.UTF-8) ou inglês. Só um jogador (multijogador exige FPU x87). OpenAL. Ícone próprio. Projeto: `projetos/brisa-jogos/seven-kingdoms/` |

## StarCraft pelo Stratagus + Stargus e Freeciv (19/12, pedido do Alan)
| App | Categoria | Adaptação para toque | Observação |
|---|---|---|---|
| **StarCraft** (Stratagus commit `f9e030b` + Stargus commit `b6b90dc`, GPL-2; receita `starcraft`, pacotes `buildroot-ext/package/stratagus` e `stargus`) | Jogos | patch `stratagus/0001`: tocar = clique, **segurar parado 0,45 s = botão direito** (mover/atacar), arrastar = caixa de seleção; rolar pela borda desligado (minimapa) | **Precisa dos dados do StarCraft original** (CD/instalação de 1998; Remastered/CASC e Brood War não), convertidos num PC com o `startool` (~130 MB: graphics, sounds em Ogg, maps, campaigns) em `/mnt/cartao/Jogos/StarCraft`; sem eles abre a tela nativa `starcraft-dados`. Lua 5.1 + tolua++ embutidos (estáticos; o sistema tem o 5.4), sem OpenMP/Theora. Só partidas avulsas confiáveis; campanha com falhas. Dados do Alan: `Starcraft.zip` (STARDAT.MPQ + StarCraft.mpq, convertidos no notebook). Ícone próprio. Projeto: `projetos/brisa-jogos/starcraft/` |
| **Freeciv** (3.2.7, GPL-2+, código **e dados** livres; receita `freeciv`, pacote `buildroot-ext/package/freeciv`) | Jogos | cliente SDL2 (interface própria): toque = clique, painel de ordens da unidade, minimapa | Jogo completo na loja, por turnos (estilo Civilization), servidor local iniciado pelo cliente. Sem ICU (patch 0001, −30 MB), sem GTK/Qt/ferramentas/cenários; regras classic + civ2civ3, peças amplio2 + trident. Traduções em `/usr/share/freeciv/share/locale` (fora do purge de locales), `LANGUAGE` com o locale C.UTF-8. Ícone oficial. Projeto: `projetos/brisa-jogos/freeciv/` |

## Ícones dos apps — auditoria de 19/12 (regra dos ícones, `docs/10` §4)

Auditoria: 87 receitas da loja + 9 atalhos da imagem do sistema. Ferramenta: `scripts/icones-loja.py` (gera e faz a folha
de contato com `--folha arquivo.png`).

| Situação antes | Apps | O que foi feito |
|---|---|---|
| **Só texto numa caixa** (gerados pelo `gera-icone.py`) | 44 | trocados (abaixo) e REV +1 |
| Ícone do **tema Pop do notebook** (caminho `/usr/share/icons/Pop/...`) | 15: area-remota, controle, dillo, editor, irssi, links-grafico, lynx, musica-texto, mutt, nano, ncdu, teste-gpu, tocador, video, videos-hw | mesma imagem copiada para `<id>/icone.png` (128 px); o build não depende mais do notebook. Pop icon theme: CC-BY-SA 4.0 (System76) |
| Ícone do próprio pacote no alvo (`alvo:`) | lbreakout2, ltris, sylpheed | mantidos (oficiais do projeto) |
| Ícone próprio já bom | ~25 (armazenamento, backup, calendario, camera, htop, imagens, masmorra, relogio, sobre, vnc, vpn, yt, ...) | mantidos |
| Imagem do sistema (alternador, arquivos, calibra-toque, configuracoes, loja, wifi, xterm, apps, navegador) | 9 | todos com ícone em `/usr/share/estacao/icones` (72 px) — ok |
| Sem ícone nenhum | 0 | — |

**Ícones oficiais** (tirados do código-fonte do Buildroot): doom (Chocolate Doom), dosbox, xmoto, vim (vimlogo.svg),
openttd, scummvm (svg), etr (Extreme Tux Racer, svg), flare, rocksndiamonds, stella, tyrian (OpenTyrian), dinothawr.
Todos de projetos livres (GPL/licença Vim/CC-BY-SA), distribuídos junto do próprio programa.

**Desenhos próprios** (pictogramas em cairo, nada de texto como ícone): gameboy, gba, gbhack, nes, snes, megadrive,
pcengine, freedoom1/2 (crânio com selo 1/2), heretic, quake, wolf3d, cavestory, dos-keen1, dos-duke1, dos-cosmo1, bass,
drascula, fotaq, lure, libbet, labirinth, ucity, mrboom, nsnake, puzzles, jogo2048, git (logo oficial do Git, CC-BY 3.0,
redesenhado), tmux, brisa-monitor, tela, ponte. Sem fonte oficial no código baixado (jogos de Game Boy, shareware de DOS,
aventuras do ScummVM) ou projeto sem ícone (tmux, nsnake, quake shareware).

Repetidos de propósito (versão gráfica e de texto do mesmo app): editor/nano, video/videos-hw, lynx/musica-texto,
vpn/vpn-texto. Retirados da loja (ícone sobrando em `loja/icones/`): brogue, monitor (antigo), python, ranger.
