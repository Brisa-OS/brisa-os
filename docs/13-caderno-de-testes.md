# Caderno de testes — o que falta (atualizado em 07/12/2026; BETA 0.6 congelada)

Como usar:
- marque ✅ (ok), ❌ (falhou: anote o que viu) ou ➖ (não testado);
- os itens com **[loja]** precisam ser instalados antes, pela Loja.

Os 27 testes aprovados saíram daqui e estão registrados em `docs/03-diagnostico-e-achados.md` (29/11, noite):
- **cortina:** A1 a A11;
- **VPN:** B1, B2, B4, B6;
- **navegador e teclado:** C2 a C5;
- **Ponte:** D1, D6, D8;
- **Arquivos:** E1, E2;
- **terminal:** H1 (htop).

Aprovados em 02/12 (build `20261129-2239`): C1 (ícones do NetSurf), B5 (VPN modo texto), B3 (atalho VPN aceso)
e o atalho do Google fora do sistema. Também F3 (Tyrian).

**Corrigidos em 02/12 (atualize os apps pela Loja e teste de novo):** F1, F2, F4–F7, G8, G9 e G10.

## Ainda não testados
### Ponte [loja]
| # | Teste | Como | Esperado | Resultado |
|---|---|---|---|---|
| D2 | Terminal | Toque em Terminal | Abre o terminal já conectado (com senha salva, sem perguntar) | |
| D3 | Sem senha salva | Edite (⋮), apague a senha e conecte | O terminal pede a senha | |
| D4 | Arquivos (SFTP) | Toque em Arquivos | Abre o Arquivos na pasta do servidor (lugar "Remoto") | |
| D5 | Copiar arquivo | No Arquivos, copie um arquivo do Remoto para Início | O arquivo chega | |
| D7 | Editar e excluir | ⋮ → mude algo → Salvar; ⋮ → Excluir → Confirmar | Funciona | |

### Jogos [loja]
| # | Teste | Como | Esperado | Resultado |
|---|---|---|---|---|
| F1 | DOOM | Abra | Tela cheia + controle virtual (✕ atira, ○ usa/abre porta, □ corre, START = Enter) | ✅ 02/12 (tela não apaga mais) |
| F2 | Freedoom Fase 1 e 2 | Abra cada um | Idem, com as fases livres | ✅ 02/12 |
| F4 | Beneath a Steel Sky | Abra | Aventura com vozes; toque = andar/usar; **segurar = examinar** | ✅ 02/12 |
| F5 | Flight of the Amazon Queen | Idem | Idem | ✅ 02/12 |
| F6 | Lure of the Temptress | Idem | Idem | ✅ 02/12 |
| F7 | Drascula | Idem | Idem (em inglês, com música) | ✅ 02/12 (após o patch de toque do ScummVM) |
| F8 | Desempenho | Durante F1 a F7 | Anote se ficou lento ou com som picotado | ✅ 02/12 (som ok) |

### Emuladores [loja] (as ROMs são suas)
**ROMs de teste já copiadas (02/12)**: 5 por sistema (GB: 3; Master System junto do Mega Drive; Atari em Dados/roms/atari2600). Copie as ROMs para **Início/ROMs/<sistema>** (NES, SNES, GameBoy, GBA, MegaDrive, PCEngine). As pastas são criadas
na 1ª abertura de cada app.

| # | Teste | Como | Esperado | Resultado |
|---|---|---|---|---|
| G1 | NES | Abra → lista de jogos → toque num jogo (03/12: lista própria em vez do Load Content) | O jogo roda; controle virtual; fechar volta à lista | ✅ 03/12 (lista de jogos; som imperfeito, aceito); ✅ 15/12 botões na tela do RetroArch (multitoque, leve) |
| G2 | Menu pelo SELECT | Durante o jogo, toque em SELECT | Abre o menu do RetroArch (salvar e carregar estado, sair) | |
| G3 | Super Nintendo | Idem G1 (lista de jogos) | Anote a velocidade (é o mais pesado) | ✅ 03/12 (som imperfeito, aceito); ✅ 15/12 botões na tela do RetroArch (multitoque, leve) |
| G4 | Game Boy / Color | Idem | | ✅ 03/12 (som imperfeito, aceito); ✅ 15/12 botões na tela do RetroArch (multitoque, leve) |
| G5 | GBA | Idem (bios opcional em ROMs/bios) | | ✅ 03/12 (som imperfeito, aceito); ✅ 15/12 botões na tela do RetroArch (multitoque, leve) |
| G6 | Mega Drive / Master System | Idem | | ✅ 03/12 (som imperfeito, aceito); ✅ 15/12 botões na tela do RetroArch (multitoque, leve) |
| G7 | PC Engine | Idem | | ✅ 03/12 (som imperfeito, aceito); ✅ 15/12 botões na tela do RetroArch (multitoque, leve) |
| G8 | Stella (Atari 2600) | Abra e escolha a ROM | | ✅ 02/12 (Enduro); ✅ 15/12 RetroArch stella2014 + overlay multitoque (leve engasgo com 2 botões) |
| G9 | ScummVM | Abra → Adicionar jogo (seus jogos LucasArts em Dados/jogos) | | ✅ 02/12 (lista o Drascula) |
| G10 | DOSBox | Abra | Lista "Jogos de DOS" (03/12) + Prompt do DOS | ✅ 02/12; ✅ 03/12 (lista) |

### DOS [loja: DOSBox] (jogos já copiados para Início/DOS = C:)
| # | Teste | Como | Esperado | Resultado |
|---|---|---|---|---|
| G11 | Commander Keen 4 | DOSBox → lista Jogos de DOS → Keen 4 | Roda; ✕ pula, ○ pula-pula, □ atira (Keen 1 do NAS estava corrompido) | |
| G12 | Prince of Persia | Lista → Prince of Persia | Roda; ✕ = Shift, ○ pula | |
| G13 | Lemmings | Lista → Lemmings | Roda; o toque funciona como mouse? | |

### Terminal e utilitários [loja]
| # | Teste | Esperado | Resultado |
|---|---|---|---|
| H2 | ncdu | Mostra o que ocupa espaço em Dados | |
| H3 | nano / Vim | Editam com o teclado virtual | |
| H4 | tmux | Abre a sessão "principal"; fechar e reabrir volta à mesma sessão | |
| H5 | Git | Terminal com `git --version` | |
| H6 | Irssi / Mutt | Abrem (configure se quiser usar) | |
| H7 | Sylpheed | Abre o cliente de e-mail gráfico | |

## Pendências conhecidas (não precisa testar)
- Pendrive: falta o cabo OTG.
- Python e Ranger: fora da loja (deixariam a imagem pesada).
- NAS com a VPN ligada: o FortiGate da empresa manda 10.0.0.0/8 pela VPN (cobre a rede de casa).

### Energia [sistema] (06/12, pacote carga)
| # | Teste | Como | Esperado | Resultado |
|---|---|---|---|---|
| E1 | Tela de carga | Configurações → Desligar; depois conecte o carregador | Liga sozinho e mostra só a bateria "Carregando · N%"; apaga em 20 s; Power curto acende | ✅ 07/12 |
| E2 | Ligar a partir da tela de carga | Segure o Power ~2 s | "Ligando…" e o sistema sobe normal | ✅ 07/12 |
| E3 | Tirar o carregador na tela de carga | Desconecte | "Carregador desconectado: desligando" e desliga | ✅ 07/12 |
| E4 | Ligar pelo Power com carregador | Tablet desligado, carregador conectado, aperte o Power | Boot normal (sem tela de carga) | ✅ 07/12 |
| E5 | Bateria baixa | (por SSH, com intervalo curto) ou deixar descarregar | Aviso com 5%; desliga sozinho com 3% | ✅ 07/12 (simulado: aviso 5%; 2 leituras de 3% → desligar) |
| E6 | Watchdog | (por SSH) travamento forçado | Reinicia sozinho em ~15 s | ✅ 07/12 (pânico às 19:49:40 → boot às ~19:50:02) |

## Rodada 08/12 — Brisa 0.8 beta (build 20261208-1226)

| # | Teste | Resultado |
|---|---|---|
| J1 | Quake: abre, ✕ atira, ○ pula, □/△ andam de lado, START menu, desempenho | ✅ (09/12) |
| J2 | Wolfenstein 3D: abre, anda e atira | ✅ (09/12) |
| J3 | Heretic: abre em tela cheia, ✕ atira, ○ abre portas, □/△ itens | ✅ (09/12) |
| J4 | Cave Story: abre, ✕ pula, □ atira | ✅ (09/12) |
| O1 | OpenTTD: abre, interface 125%, arrasto do mapa | ✅ (Alan, 08/12) |
| J5 | Flare: abre em tela cheia, toque anda/ataca, controles de toque do jogo | ✅ (09/12) |
| C1 | Controle virtual (app): tela de configuração, prévia, Testar | |
| C2 | Joystick num jogo (ex.: DOOM): diagonais, dedo escorregando, resposta | |
| C3 | 6 botões (L/R), tamanho 130%, trocar uma tecla e jogar | |
| A1 | Arquivos 2.0: lugares na lateral, voltar, nova pasta, copiar/colar, menu ⋮, NAS | |
| B1 | Sobre/Configurações mostram "Brisa 0.8 beta" | |

### Brisa Wi-Fi (build seguinte ao 2114)

| # | Teste | Resultado |
|---|---|---|
| W1 | Painel rápido: tocar na peça Wi-Fi desliga; tocar de novo liga e reconecta sozinho | |
| W2 | Painel rápido: segurar a peça Wi-Fi abre Configurações → Wi-Fi | |
| W3 | Configurações → Wi-Fi: Potência "Máxima" → sinal melhor que antes (antes: 10 dBm fixos) | |
| W4 | Trocar a potência (ex.: 11 dBm) e conferir em DETALHES → Potência atual (até 1 min) | |
| W5 | Desligar o Wi-Fi, reiniciar o tablet: continua desligado; ligar de novo funciona | |

| J6 | XMoto (SDL2 com OpenGL, build 1841+) | ✅ (09/12) |
| J7 | Extreme Tux Racer 0.6.0 (troca da 0.8.4, que travava) | ✅ (09/12) |

## Lote 3 de jogos + NAS SFTP + Tux Racer (12/12, build 20261212-1636)

| # | Teste | Como | Resultado |
|---|---|---|---|
| L1 | Quebra-cabeças | Loja → Jogos → instalar; abrir 3 puzzles (Campo Minado, Sudoku, Quinze); toque funciona | ✅ 12/12 (Alan: "funcionou perfeitamente") |
| L2 | 2048 | abre direto; setas do controle movem; SELECT abre o menu | ✅ 12/12 (abre direto; joystick ruim para grade → padrão direcional nos jogos de grade, REV 2) |
| L3 | Mr.Boom | abre; joga contra o computador; ✕ bomba | ✅ 12/12 (fluido) |
| L4 | Dinothawr | abre na 1ª fase; empurra blocos | ✅ 12/12 (carrega as fases) |
| L5 | Rocks'n'Diamonds | tela cheia; entra numa fase; ○ pega sem andar; SELECT volta | ✅ 12/12 (após REV 3: setup.conf incompleto derrubava o jogo) |
| L6 | Cobrinha | terminal em tela cheia; setas guiam; ○ pausa | ✅ 14/12 (Cobrinha nativa, com ajustes) |
| L7 | µCity e Libbet | abrem direto no jogo (Game Boy) | ✅ 15/12 µCity "redondinho" (Libbet não testado) |
| L8 | Extreme Tux Racer (rev 5) | abre e corre uma pista | ✅ 15/12 (concluído pelo Alan) |
| N1 | NAS SMB com domínio | Arquivos → NAS → SMB; conecta como antes | ✅ 15/12 (concluído pelo Alan) |
| N2 | NAS SFTP | Arquivos → NAS → SFTP (precisa do Ponte); senha ou chave | ✅ 15/12 (concluído pelo Alan) |
