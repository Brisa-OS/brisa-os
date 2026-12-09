# Catálogo de apps para a loja (29/11/2026)

> **Decisão do autor (29/11):** fazer o lote 1 e o lote 2. O lote 3 (VLC, SuperTux, Minetest, SuperTuxKart,
> Stellarium, Kodi, Midori) está **descartado**: não compilar nem propor de novo sem pedido.

Pedido do autor: revisar os apps e ampliar a loja com jogos, emuladores (DOOM incluído), VLC (avaliar) e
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

## Lote 3: DESCARTADO (decisão do autor, 29/11: "o lote 3 fica fora, alternativas descartadas")
| App | Situação |
|---|---|
| **VLC 3.0.21** | O Buildroot tem, mas a interface gráfica é Qt5 (+30 a 40 MB e ~60 MB de RAM). A decodificação é por software, igual ao mpv, e o VLC 3 **não usa o VPU (cedrus)**. **Viável sem a interface Qt** (núcleo + interface ncurses ou skins2, ou como motor do nosso tocador), mas sem ganho sobre o mpv atual. Recomendação: só se o autor quiser o nome VLC; a versão sem Qt fica como "experimental" |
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
