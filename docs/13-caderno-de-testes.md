# Caderno de testes — o que falta (atualizado em 18/12/2026; BETA 0.7 + apps da loja)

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
| H2 | ncdu | Mostra o que ocupa espaço em Dados | ✅ 15/12 |
| H3 | nano / Vim | Editam com o teclado virtual | ✅ 15/12 |
| H4 | tmux | Abre a sessão "principal"; fechar e reabrir volta à mesma sessão | ✅ 15/12 |
| H5 | Git | Terminal com `git --version` | ✅ 15/12 |
| H6 | Irssi / Mutt | Abrem (configure se quiser usar) | ✅ 15/12 |
| H7 | Sylpheed | Abre o cliente de e-mail gráfico | ✅ 15/12 |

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
| A1 | Arquivos 2.0: lugares na lateral, voltar, nova pasta, copiar/colar, menu ⋮, NAS | ✅ 15/12 |
| B1 | Sobre/Configurações mostram "Brisa 0.8 beta" | ✅ 15/12 |

### Brisa Wi-Fi (build seguinte ao 2114)

| # | Teste | Resultado |
|---|---|---|
| W1 | Painel rápido: tocar na peça Wi-Fi desliga; tocar de novo liga e reconecta sozinho | ✅ 15/12 |
| W2 | Painel rápido: segurar a peça Wi-Fi abre Configurações → Wi-Fi | ✅ 15/12 |
| W3 | Configurações → Wi-Fi: o ajuste de potência sumiu; DETALHES mostra "Potência: fixa" (15/12: o módulo não permite ajuste) | ✅ 15/12 |
| W4 | Economia ligada → apagar a tela, esperar ~3 min, acender: o Wi-Fi volta em 5–15 s (com rádio tocando não pode cair). Depois desligar a economia | ✅ 15/12 |
| W5 | Desligar o Wi-Fi, reiniciar o tablet: continua desligado; ligar de novo funciona | ✅ 15/12 |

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

## Rodada de 15/12 (build 20261215-1840 e seguinte)
| # | Teste | Resultado |
|---|---|---|
| M1 | Brisa Masmorra (Loja → Jogos): tela cheia; tocar numa casa anda; tocar no monstro ataca; Mochila; segurar Esperar; sair pelo ✕ e voltar continua | ✅ 15/12 |
| M2 | Masmorra v2: experiência e níveis, vender itens e comprar na loja | ✅ 15/12 |
| J1 | Tyrian em tela cheia, centralizado | ✅ 15/12 |
| J2 | X-Moto não cai mais (✕ com caixa de mensagem); controle ruim de manejar, aceito | ✅ 15/12 |
| J3 | Controle virtual: Saída → Gamepad | ✅ 15/12 |
| V1 | Vídeos 3.0 pelo VPU sem riscos verdes (imagem OK; som: ver V2) | ✅ 15/12 |
| V2 | Vídeos com som (180p/360p/480p/720p) fluidos a 24 q/s pelo VPU | ✅ 16/12 |
| V3 | Vídeos: Tela cheia e tocar no vídeo esconde a barra | ✅ 16/12 |
| A2 | Arquivos 2.2: arrastar a lista não abre pasta; rolagem acompanha o dedo | ✅ 16/12 (resolvido na 2.3, AR1–AR6) |
| I1 | Configurações → Tela → Idioma: English muda na hora Configurações, lançador (datas, painel rápido) e menu; voltar para Português | ✅ 15/12 |
| I2 | Trocar tema e idioma em seguida: os dois valem; reiniciar: o idioma fica | ✅ 15/12 |
| I3 | Sobre em português mostra vírgula (37,0 °C); acentos certos no terminal/htop | ✅ 15/12 |
| I4 | Idiomas fase 2: apps (Loja, Arquivos, Calendário, Relógio, Backup, VPN, Ponte…) e nomes no menu em inglês; volta ao português | ✅ 15/12 |

## Rodada 16/12 — build 20261216-1036 (Arquivos 2.3, Vídeos 3.0-12, Câmera 1.0)

| # | Teste | Resultado |
|---|---|---|
| AR1 | Arquivos: arrastar a lista rápido (Início e Sistema → /usr/bin): rola junto com o dedo e **não abre nada** | ✅ 16/12 |
| AR2 | Dois toques: 1º toque marca (borda azul + "toque de novo para abrir"), 2º toque no mesmo item abre; trocar de pasta desmarca | ✅ 16/12 |
| AR3 | Botão "Nome ▲": ordenar por Nome, Data, Tamanho, Tipo; tocar de novo no critério inverte ▲/▼ | ✅ 16/12 |
| AR4 | ⚙ Opções: desligar "Dois toques" (volta a abrir com 1 toque); Pastas primeiro; Mostrar ocultos; Tamanho e data | ✅ 16/12 |
| AR5 | Opções: itens Grande; Pasta ao abrir = Última (fechar e abrir o Arquivos volta na mesma pasta) | ✅ 16/12 |
| AR6 | Excluir com "Confirmar antes de excluir" ligado e desligado; segurar o dedo/⋮ ainda abre as ações; NAS e "Abrir com" | ✅ 16/12 |
| VI1 | Vídeos: Tela cheia esconde a barra; tocar no vídeo mostra/esconde a barra | ✅ 16/12 |
| VI2 | Vídeos: deixar um vídeo longo (Big Buck Bunny 360p) tocando > 1 min sem tocar na tela: **a tela não apaga**; pausar: volta a apagar após o tempo normal | ✅ 16/12 |
| CA1 | Câmera (Loja → Multimídia): abre, mostra "Nenhuma câmera encontrada" sem travar; ⚙ Opções abre e fecha (o sensor ainda não foi ligado no kernel) | ✅ 16/12 |

## Menu do Power (16/12, build 20261216-1307: painel flutuante v2)

| # | Teste | Resultado |
|---|---|---|
| PW1 | Toque curto no Power: apaga a tela (ao soltar); toque curto de novo: acende | ✅ 16/12 |
| PW2 | Segurar o Power ~2 s com a tela acesa: painel flutuante sobre a tela escurecida; **Cancelar** ou tocar fora fecha; sem tocar, fecha sozinho em 15 s | ✅ 16/12 |
| PW3 | Segurar o Power com a tela **apagada**: a tela acende e o menu abre | ✅ 16/12 |
| PW4 | **Reiniciar** pelo menu: reinicia e volta normal | ✅ 16/12 |
| PW5 | **Desligar** pelo menu: desliga; com o carregador, mostra a tela de carga | ✅ 16/12 |

## Tela Remota (16/12, build 20261216-1525, servidor SERVIDOR-CASA)

| # | Teste | Resultado |
|---|---|---|
| TR1 | Loja → Internet → **Tela Remota** abre e mostra a página do servidor (Wikipedia) em segundos | ✅ 16/12 (alfa 0.1: "incrível"; problemas em projetos/brisa-tela/docs/roteiro.md) |
| TR2 | Tocar num link abre a página; arrastar o dedo rola; segurar = botão direito | |
| TR3 | Barra: ◀ voltar, ▶ avançar, ⟳ recarregar; tocar no título → digitar endereço com o teclado e abrir | |
| TR4 | Digitar num campo da página (busca do DuckDuckGo) com o teclado ⌨ | |
| TR5 | Som: abrir um vídeo (YouTube/outro) e ouvir; a imagem acompanha | |
| TR6 | ✕ fecha; abrir de novo reconecta sozinho | |

### Tela Remota 0.2 (16/12, app 0.2-2, servidor imagem 0.3)

| # | Teste | Resultado |
|---|---|---|
| TR7 | Rolar arrastando o dedo (devagar e rápido): rola sem clicar em links; ao soltar rápido, continua rolando e desacelera; tocar para a rolagem | ✅ 17/12 ("um pouco melhor") |
| TR8 | Tocar em links/botões: abre só o tocado | ✅ 17/12 |
| TR9 | Imagem nítida, sem zoom e sem faixas pretas; botões **−/+** mudam o tamanho do conteúdo (e o site lembra) | ✅ 17/12 |
| TR10 | Tela cheia (⤢) e voltar: a página se ajusta ao novo tamanho em ~1 s | ✅ 17/12 |
| TR11 | Vídeo (YouTube) por 5 min: sem "erro, reabra o vídeo" e sem quedas | ❌ 17/12: toca e para (tablet atrasava a decodificação: 149 descartes) → VPU na 0.3 |
| TR12 | Página com japonês/chinês (ex.: wikipedia.org) sem quadradinhos | ✅ 17/12 |

### Tela Remota 0.4 + Wi-Fi 40 MHz (17/12, build 20261217-1059, app 0.4-4)

| # | Teste | Resultado |
|---|---|---|
| TR13 | Vídeo no YouTube por 5 min (VPU): a imagem não para; a barra mostra "VPU" e "· vídeo" | |
| TR14 | Tocar num campo da página (busca do YouTube/Google): o teclado sobe sozinho; tocar fora: desce | |
| TR15 | Ao parar o vídeo, em ~4 s some o "· vídeo" (volta ao modo leitura) | |
| WF1 | Wi-Fi colado no roteador: medir de novo (40 MHz) | |

## Rodada 18/12 — Brisa YT, Tela Remota e Brisa VNC (apps da loja)

Versões no tablet: **yt 0.3-3**, **tela 0.5-2**, **vnc 0.1-3**, **vnc-servidor 0.1-3**, Vídeos 3.1.
Servidores (SERVIDOR-CASA): **Brisa YT independente** (porta 8097, contêiner/rede/firewall próprios) e **Tela Remota**
(porta 8095, Firefox em versão celular). Os TR14 e TR16 da 0.4 saíram: na 0.5 o teclado só abre no ⌨ (pedido do Alan).

### Brisa YT
| # | Teste | Resultado |
|---|---|---|
| YT1 | Buscar (ex.: "receita de bolo"): 10 resultados com miniatura em poucos segundos; **Próxima ▶** traz mais 10, **◀ Anterior** volta || ✅ (Alan, 18/12) |
| YT2 | Tocar num vídeo: abre o Vídeos e toca com som; a barra de progresso pula; ✕ volta à lista | ✅ (17/12: 21 min sem travar) |
| YT3 | "Canal ›" abre os vídeos do canal; ☆ Favoritar; o canal aparece em **Favoritos** e pode ser removido || ✅ (Alan, 18/12) |
| YT4 | ⚙ Qualidade: 180/240/360/480/720p; testar 180p e 480p || ✅ (Alan, 18/12) |
| YT5 | Vídeo ao vivo (ex.: telejornal "AO VIVO") toca || ✅ (Alan, 18/12) |
| YT6 | **Toque ao soltar:** o 1º toque marca (moldura), o 2º no mesmo lugar abre; escorregar o dedo não faz nada | ✅ (18/12) |
| YT6b | **Seleção de 1 s:** a marca some sozinha depois de 1 s | ✅ (18/12) |
| YT6c | **Arrastar/rolar** nunca abre nem marca; a rolagem começa de qualquer ponto da tela | ✅ (18/12) |
| YT7 | Busca → abas **Vídeos / Canais**; em Canais: foto, inscritos, ☆; tocar no canal mostra os vídeos dele || ✅ (Alan, 18/12) |
| YT8 | ⚙ Configurações: ordem (Recentes, Mais vistos, Curtidos), Mostrar Shorts, Decodificar na CPU || ✅ (Alan, 18/12) |
| YT9 | Histórico: assistir um pedaço e voltar: barra vermelha na miniatura e "continuar"; ⏱ lista os assistidos; abrir de novo continua de onde parou || ✅ (Alan, 18/12) |
| YT10 | Conta: abas **Novidades** e **Meus canais** com a sua conta; o app abre em Novidades | ✅ (18/12) |
| YT11 | Login novo pelo notebook: `scripts/yt-login.sh` abre o Firefox do login na janela VNC; ao fechar, em até 1 min a conta vale no app || ✅ (Alan, 18/12) |
| YT12 | Servidor próprio: o app funciona com a Tela Remota desligada (porta 8097) || ✅ (Alan, 18/12) |
| YT13 | ⚙ **Velocidade** padrão (0,75×–2×): o vídeo abre na velocidade escolhida, voz normal (sem afinar); a barra de tempo segue o vídeo original | ✅ (Alan, 18/12) |
| YT14 | ⚙ **Legenda** padrão (Português/Inglês/Traduzida): o texto aparece na imagem (ex.: uma palestra TED); vídeo sem legenda toca normal | ✅ (Alan, 18/12) |
| YT15 | No vídeo: botão **"1×"** troca a velocidade e **"CC"** troca a legenda na hora, continuando do mesmo ponto | ✅ (Alan, 18/12) |
| YT17 | Vídeo **ao vivo**: no lugar de 1×/CC aparece o selo vermelho **AO VIVO**; a barra não pula | |
| YT16 | ⚙ **Conta**: a janela explica o `scripts/yt-login.sh` (entrar/sair pelo computador) | |

### Tela Remota
| # | Teste | Resultado |
|---|---|---|
| TR18 | Qualquer site abre (sem tela branca) | ✅ (18/12) |
| TR19 | Sites na **versão de celular** (ex.: UOL, g1) | ✅ (18/12) |
| TR20 | Páginas sem anúncios nem avisos de cookies (uBlock com 32 listas) || ✅ (Alan, 18/12) |
| TR21 | ⚙ abre as Configurações; com "Abrir o teclado sozinho" desligado (padrão) o teclado só abre no ⌨ | ✅ (18/12) |
| TR22 | ⌨ num campo da página abre o **campo do tablet**; digitar rápido não perde letras; **Enviar**/Enter coloca o texto || ✅ (Alan, 18/12) |
| TR23 | Senha: bolinhas, 👁 mostra/esconde || ✅ (Alan, 18/12) |
| TR24 | ⚙ **"Voltar à última página"** ligada: fechar e abrir o app continua na mesma página; desligada: abre no buscador || ✅ (Alan, 18/12) |
| TR25 | Link que abriria janela nova (popup) abre na mesma tela || ✅ (Alan, 18/12) |

### Brisa VNC (loja → Internet)
| # | Teste | Resultado |
|---|---|---|
| VN1 | **Servidor:** Ligar mostra `192.168.23.69:5900` e uma senha de 6 dígitos; no notebook `vncviewer 192.168.23.69:0` + a senha: vê e controla o tablet || ✅ (Alan, 18/12) |
| VN1b | "Só ver": o notebook vê mas não mexe || ✅ (Alan, 18/12) |
| VN1c | Desligar: o notebook cai; ligar de novo gera outra senha; fechar o app com o servidor ligado e abrir de novo mostra a mesma senha || ✅ (Alan, 18/12) |
| VN2 | **Cliente:** conectar num computador com servidor VNC (endereço + senha; o 👁 mostra a senha) | |
| VN2b | Na sessão: tocar = clique, segurar = botão direito, arrastar = arrastar, ▲▼ rolam, ⌨ digita, **Ajustar / 1:1** (em 1:1 arrastar move a vista) | |
| VN2c | "Recentes": o endereço usado aparece na lista (sem a senha); Esquecer apaga | |

### Rodada 19/12 — Brisa Monitor 0.1 e Sobre o tablet 2.0
| # | Teste | Resultado |
|---|---|---|
| MO1 | Loja → Diagnóstico → **Brisa Monitor**: abre com 2 máquinas de exemplo (NAS, Internet) e fica verde/vermelho em até 1 min | ✅ (Alan, 19/12) |
| MO2 | **Editar lista** abre o editor com o `monitor.conf`; ao salvar, a lista do Monitor muda sozinha em ~5 s | ✅ (Alan, 19/12) |
| MO3 | Tocar num cartão → detalhes (cada verificação com bolinha verde/vermelha, hora da última); **Fechar** e tocar fora fecham | ✅ (Alan, 19/12) |
| MO4 | Máquina que cai (ex.: desligar um PC): fica vermelha em ~90 s, faixa "fora do ar" e a tela acende se estava apagada | ✅ (Alan, 19/12) |
| MO5 | Desligar o Wi-Fi do tablet: tudo cinza "sem rede no tablet", sem alarme | ✅ (Alan, 19/12) |
| MO6 | **Chave SSH**: aviso "linha copiada"; colar no `authorized_keys` de um Linux com `ssh:usuario` → cartão mostra carga/RAM/disco/dias | ✅ (Alan, 19/12) |
| MO7 | **Acordar** numa máquina com MAC e WOL ligado: "acordando…" (amarelo) e volta ao verde quando liga (depende do FortiGate/WOL, `docs/26` §4) | ✅ (Alan, 19/12) |
| SB1 | Sobre o tablet: abas no alto; Resumo igual ao de antes; tocar num cartão abre a aba dele | ✅ (Alan, 19/12) |
| SB2 | Abas CPU, GPU, Memória, Tela, Energia, Armazenamento, Rede, Sistema mostram dados e atualizam a cada segundo, sem travar | ✅ (Alan, 19/12) |
## 🗂️ Caderno único da rodada 19/12 (testar melhoria por melhoria; ajustes pontuais depois)

Ordem sugerida (o detalhe de cada teste está nas seções abaixo). Antes: o tablet já está no build final da rodada
(kernel #3 pela rede). Instalar pela Loja: **Teste de toque**, **Brisa Teclados** (atualizar), **Commander Keen 1 /
Duke Nukem 1 / Cosmo**.

| # | Melhoria | Testes | Situação |
|---|---|---|---|
| 1 | Brisa Teclados 0.1 | TC1–TC9 | ✅ aprovado (ajustes depois) |
| 2 | Girar a tela | GT1–GT6 | ✅ aprovado |
| 3 | Brisa Monitor 0.1 | MO1–MO7 | ✅ aprovado |
| 4 | Sobre 2.0 | SB1–SB2 | ✅ concluído |
| 5 | **Interface em retrato** (Configurações, Arquivos, Loja, cortina, menu do Power, teclados em retrato) | RT1–RT7 | a testar |
| 6 | **Teste de toque 2.0** (painel de estado, calibração em 3 passos) | TT1–TT8 | a testar |
| 7 | **Controle virtual 3.1** (joystick flutuante, canhoto, vazado, turbo, atalhos) | CV1–CV8 | ⏸️ adiado (Alan, 19/12: voltar depois; CV1 ✅) |
| 8 | **Jogos de DOS como apps** (Keen 1, Duke 1, Cosmo) | DJ1–DJ5 | ✅ concluído (Alan, 19/12) |
| 9 | **Idiomas fases 4–5** (RetroArch, ScummVM, "Paste") | ID1–ID3 | ✅ ID1–ID2; ID3 adiado |
| 10 | **Tela Remota: sites celular/computador** (⚙ da Tela) | TR26 | ✅ (Alan, 19/12) |
| 11 | Kernel pela rede (T1) | — | ✅ feito por mim (kernel #2 e #3 sem cabo) |
| 12 | **Retrato rodada 2** (menu em 3 colunas, lateral das Configurações, texto que quebra sem invadir botão, Atualizações nova, papel de parede) | RT8–RT13 | ✅ (Alan, 19/12; ajustes do RT9 no build final) |
| 13 | **Loja 3.2** (ícones nas categorias, tela de detalhes do app) | LJ1–LJ7 | ✅ concluída (Alan, 19/12) |
| 14 | **Botão Retrato na cortina** | OR1–OR2 | ✅ (Alan, 19/12) |
| 15 | **Ícones em todos os apps** (44 novos) | IC1–IC4 | ✅ (Alan, 19/12) |
| 16 | **Teste de toque 2.0 e calibração em retrato** | TT1–TT11, CT1–CT3 | ✅ (Alan, 19/12) |
| 17 | **Trava no ponto do aperto** (por região, no driver) | TT12–TT16 | ✅ (Alan, 19/12) |

**Build 20261219-1336 (19/12 13:52):** reteste do RT9 (ajustes) → TT1–TT16 (Teste de toque 2.0). Adiados a pedido do Alan: CV2–CV14 (controle, inclusive perfis de DOS), CP1–CP12 + ID3 (Copiar/Colar 2.0).

**Ordem da retomada (19/12 tarde, anterior):** RT9–RT13 → OR1–OR2 → IC1–IC4 → CT1–CT3 → TT1–TT16 → CV1–CV8 → ID2–ID3 → TR26.

## Rodada 19/12 — Brisa Teclados (A2) e Girar a tela (A3)

Antes: Loja → instalar **Brisa Teclados**. Trocar o modelo em Configurações → Toque e teclado → **Modelo do teclado**
(cada toque passa para o próximo: Padrão → Completo → Numérico → Só letras).

| # | Teste | Resultado |
|---|---|---|
| TC1 | **Completo**: abrir o ⌨ num campo; digitar uma frase com maiúscula (⇧ uma vez), números e "ç"; o balão mostra a letra antes de soltar | ✅ (Alan, 19/12) |
| TC2 | Completo: tocar na **borda** entre duas teclas não digita nada (zona morta de 6 px); no centro sempre acerta | ✅ (Alan, 19/12) |
| TC3 | Completo: fileira de baixo (espaço, setas, Del) acerta mesmo arrastando um pouco o dedo; ⌫ e setas repetem segurando, letras não | ✅ (Alan, 19/12) |
| TC4 | Completo: "áç#" → acentos (á ã é ê ó õ ú) e símbolos; ⇧ duas vezes rápido = CAPS (⇪) | ✅ (Alan, 19/12) |
| TC5 | Completo: Ctrl + c/v no terminal; "Colar" cola o que foi copiado | ✅ (Alan, 19/12) |
| TC6 | **Numérico**: números, vírgula, ponto e ↵ num campo (ex.: Calculadora/Planilha) | ✅ (Alan, 19/12) |
| TC7 | **Só letras**: ocupa menos tela; "?123" → números e símbolos; "áé" → acentos; "abc" volta | ✅ (Alan, 19/12) |
| TC8 | ✕ fecha o teclado; o app volta ao tamanho cheio; abrir outro campo reabre no modelo escolhido | ✅ (Alan, 19/12) |
| TC9 | Voltar para **Padrão**: o teclado antigo (svkbd) volta | ✅ (Alan, 19/12) |
| GT1 | Configurações → Tela → **Orientação → Retrato**: a tela gira, o lançador volta em ~2 s com o dock em 2 fileiras, barra com hora/⌨/Wi-Fi/bateria | ✅ (Alan, 19/12) |
| GT2 | Retrato: tocar nos 4 cantos e no centro: o toque cai onde o dedo está | ✅ (Alan, 19/12) |
| GT3 | Retrato: menu iniciar, Configurações (lateral só com ícones) e um app usáveis | ✅ (Alan, 19/12) |
| GT4 | Retrato: abrir o teclado (Padrão e Brisa) e digitar num campo | ✅ (Alan, 19/12) |
| GT5 | Reiniciar em retrato: volta em retrato com o toque certo | ✅ (Alan, 19/12) |
| GT6 | Voltar para **Paisagem**: tudo como antes | ✅ (Alan, 19/12) |
## Rodada 19/12 — Controle virtual 3.1 (A7)

Configurações → Jogos → **Configurar** (ou o app "Controle virtual"). Testar com um jogo do RetroArch (ex.: NES) e "Testar".

| # | Teste | Resultado |
|---|---|---|
| CV1 | Padrão sem mudar nada: controle igual ao de antes (direcional, 4 botões) | ✅ (Alan, 19/12) |
| CV2 | Direção **Joystick** + Joystick **Flutuante**: encostar o dedo em qualquer ponto da metade esquerda (abaixo do L) faz a base nascer ali; soltar = volta ao lugar | |
| CV3 | Lado **Canhoto**: direção/joystick à direita, botões à esquerda; o flutuante passa a valer na metade direita | |
| CV4 | Visual **Vazado**: dá para ver o jogo dentro dos botões (só o contorno e o símbolo cobrem); os toques continuam valendo no botão inteiro | |
| CV5 | **Turbo** no ✕: segurar o ✕ dispara repetido (ex.: tiro num jogo de nave); os outros botões normais | |
| CV6 | **Atalhos = Sim**: MENU abre o menu do RetroArch (F1), SALVAR/CARREGAR estado (F2/F4), PAUSA (p) | |
| CV7 | Botões 2 e 6: turbo só oferece os botões visíveis; L/R aparecem com 6 | |
| CV8 | Saída **Gamepad** com Atalhos: os atalhos ainda funcionam (vão pelo X) | |

## Rodada 19/12 — Jogos de DOS como apps (A8) e idiomas fases 4–5 (A11)

| # | Teste | Resultado |
|---|---|---|
| DJ1 | Loja → Jogos → **Commander Keen 1**: instala, abre direto no jogo (1ª vez extrai em Início/DOS/KEEN1); ✕ pula, ○ pogo | ✅ (Alan, 19/12) |
| DJ2 | Loja → **Duke Nukem 1**: abre; ✕ pula, ○ atira, □ usa/abre | ✅ (Alan, 19/12) |
| DJ3 | Loja → **Cosmo's Cosmic Adventure**: abre; ✕ pula, ○ bomba | ✅ (Alan, 19/12) |
| DJ4 | Salvar um jogo, sair e abrir de novo: o save continua (pasta gravável em Início/DOS) | ✅ (Alan, 19/12) |
| DJ5 | App **DOSBox** → lista: os 3 jogos aparecem também ali (com KEEN4/PRINCE/LEMMINGS) e abrem | ✅ (Alan, 19/12) |
| ID1 | Configurações → Idioma = **English** → abrir um emulador (ex.: NES → menu): RetroArch em inglês; voltar para Português: menu em português | ✅ (Alan, 19/12) |
| ID2 | Idioma English → **ScummVM**: menus em inglês; Português: em português | ✅ (Alan, 19/12) |
| ID3 | Idioma English → **Brisa Teclados**: a tecla "Colar" vira **"Paste"** (muda ao vivo ao redesenhar) | ⏸️ adiado (junto com o Copiar/Colar 2.0) |
| # | Teste (Tela Remota 0.5-3, 19/12) | Resultado |
|---|---|---|
| TR26 | ⚙ → **Sites na versão de computador** ligada: o navegador reabre na mesma página em ~3 s, no layout de computador; desligar volta à versão de celular | ✅ (Alan, 19/12) |
## Rodada 19/12 — Teste de toque e correção das bordas (A13)

Antes: tablet no build com o kernel #3 (patch 0004); Loja → Diagnóstico → instalar **Teste de toque** (2.0, REV 3). Em paisagem.

| # | Teste | Resultado |
|---|---|---|
| TT1 | Abrir o **Teste de toque 2.0**: tela inicial com 2 cartões, cada um com selo colorido: **Correção das bordas** (cinza DESLIGADA "Ainda não calibrada" ou verde ✓ LIGADA "Calibrada em <data> · erro X px") e **Trava do aperto** (verde ✓ LIGADA "Ajuste padrão"); **‹ Sair** no alto à esquerda | ✅ (Alan, 19/12) |
| TT2 | **Calibrar agora** → "Passo 1 de 3 · Toque nos alvos" com barra de progresso e "(n de 35)"; alvo vermelho pulsando; tocar longe pede para repetir; segurar 3 s cancela e volta com "Calibração cancelada. Nada foi mudado." | ✅ (Alan, 19/12) |
| TT3 | "Passo 2 de 3 · Resultado": mapa verde/amarelo/vermelho dos 35 pontos, erro médio e pior ponto; caixa "Ajustar também a trava" marcada; **Descartar** volta sem mudar nada (cartão igual ao de antes) | ✅ (Alan, 19/12) |
| TT4 | **Salvar e usar** → "Passo 3 de 3 · Conferir" (9 alvos) → tela **Antes X px → Depois Y px** com a frase (mais preciso / parecido / piorou); **Concluir** → cartão verde ✓ LIGADA com a data e o erro de agora | ✅ (Alan, 19/12) |
| TT5 | No uso normal (teclado, menu, botões perto das bordas) o toque está igual ou melhor; nada "pula" | ✅ (Alan, 19/12; erro 9,2 → 5,6 px) |
| TT6 | **Conferir o toque** (cartão de baixo): linhas seguem o dedo, inclusive nas bordas; 2–5 dedos, cada um com uma cor; contador "n dedos na tela"; **‹ Voltar**/Limpar no alto à esquerda | ✅ (Alan, 19/12) |
| TT7 | Reiniciar e abrir de novo: cartão continua ✓ LIGADA com a mesma data (o estado vem do driver e do cartão SD) | ✅ (Alan, 19/12) |
| TT8 | **Desligar** a correção → selo DESLIGADA "Desligada por você", botões **Ligar**/Calibrar; reiniciar: continua desligada; **Ligar** → volta ✓ LIGADA com a calibração guardada | ✅ (Alan, 19/12) |
## Rodada 19/12 — interface em retrato (RT)

Configurações → Tela → Orientação → **Retrato** antes; voltar para **Paisagem** no fim e conferir que tudo ficou como antes.

| # | Teste | Resultado |
|---|---|---|
| RT1 | **Configurações** em retrato: nenhuma pílula cobre o rótulo (Idioma, Orientação, Papel de parede); todas as seções usáveis | |
| RT2 | **Arquivos** em retrato: lateral só com ícones; cabeçalho com voltar, título, "+", ordem e ⚙ sem sobrepor; copiar algo → "Colar" aparece | |
| RT3 | **Loja** em retrato: lateral só com ícones (ponto verde se houver atualização); cartões com Instalar inteiros | |
| RT4 | **Cortina** (puxar a barra) em retrato: 4 colunas, nomes inteiros, brilho/volume funcionando | |
| RT5 | **Menu do Power** (segurar 1,5 s) em retrato: painel com margem nas bordas, três botões acertáveis | |
| RT6 | **Teclados** em retrato: Brisa completo (números + QWERTY, "?123" com Esc/Tab/setas), numérico, só letras e o **Padrão (svkbd)** | |
| RT7 | Voltar para **Paisagem**: Configurações, Arquivos, Loja, cortina e teclados iguais a antes | |
| RT8 | **Menu iniciar** em retrato: lateral só com ícones (contagem pequena ao lado), apps em **3 colunas**, ícones nítidos; paisagem igual a antes | ✅ (Alan, 19/12) |
| RT9 | **Configurações** em retrato: ícones da lateral mais espaçados, fáceis de acertar (inclusive o 1º e o último) | ✅ (Alan, 19/12, reteste no build 1336) |
| RT10 | Configurações → **Sistema**: "Endereço da loja" quebra em linhas **sem passar por baixo do Alterar**; "Atualizar apps automaticamente" em tamanho normal | ✅ (Alan, 19/12) |
| RT11 | Configurações → **Atualizações**: cartão "Sistema instalado" com Versão, Vertente, Build, Instalado em, Kernel, Lado em uso — nada cortado nem sobreposto | ✅ (Alan, 19/12) |
| RT12 | Atualizações: "Procurar atualização" → o resultado aparece no cartão "Disponível" com quebra de linha; botões um por linha em retrato, 2×2 em paisagem | ✅ (Alan, 19/12) |
| RT13 | Tela inicial em retrato: papel de parede sem distorção; girar com o lançador aberto refaz o recorte | ✅ (Alan, 19/12) |
## Rodada 19/12 — Loja 3.2: ícones nas categorias e tela de detalhes (LJ)

| # | Teste | Resultado |
|---|---|---|
| LJ1 | Lateral da Loja (paisagem e retrato): cada categoria com **ícone** (globo, controle, joystick, play, documento, pulso, escudo, chave, código), mesmas cores do menu iniciar | ✅ (Alan, 19/12: "ficou ótima") |
| LJ2 | Tocar no **cartão** de um app (fora do botão) abre a **tela de detalhes**; tocar no botão Instalar/Remover continua fazendo a ação direto | ✅ (Alan, 19/12: "ficou ótima") |
| LJ3 | Detalhes: ícone, nome, versão, categoria, estado; "Sobre este app" com a descrição inteira (quebra de linha, nada cortado) | ✅ (Alan, 19/12: "ficou ótima") |
| LJ4 | Detalhes → Informações: desenvolvedor (Brisa OS nos nossos; "Projeto X..." nos de terceiros), licença, site, compilado em, publicado, download/espaço com bibliotecas | ✅ (Alan, 19/12: "ficou ótima") |
| LJ5 | Detalhes: Instalar (app não instalado), depois **Abrir** e **Remover**; o estado muda na hora (Instalando..., instalado) | ✅ (Alan, 19/12: "ficou ótima") |
| LJ6 | Detalhes: rolar com o dedo até o fim; **Voltar** (alto à esquerda) volta para a lista na mesma categoria | ✅ (Alan, 19/12: "ficou ótima") |
| LJ7 | Retrato: cabeçalho mostra "Loja de aplicat..." e "Atualizar (N)" sem sobrepor; detalhes em retrato com valores na linha de baixo | ✅ (Alan, 19/12: "ficou ótima") |
## Rodada 19/12 (tarde) — Orientação na cortina

| # | Teste | Resultado |
|---|---|---|
| OR1 | Cortina (puxar a barra) tem o bloco **Retrato** (ícone de aparelho com seta): tocar gira para retrato; o bloco fica aceso em retrato; tocar de novo volta para paisagem | ✅ (Alan, 19/12) |
| OR2 | Cortina em paisagem com 6 colunas (2 fileiras, nomes inteiros); em retrato 4 colunas (3 fileiras) | ✅ (Alan, 19/12) |
## Rodada 19/12 — ícones de todos os apps (IC)

| # | Teste | Resultado |
|---|---|---|
| IC1 | **Loja**, cada categoria: nenhum app com ícone só de texto/letra (ex.: Jogos: Game Boy, NES, SNES, Mega Drive, PC Engine com desenho do console; DOOM, Freedoom 1/2, Heretic, Quake, Wolf3D) | ✅ (Alan, 19/12) |
| IC2 | **Menu iniciar → Todos**: os apps instalados mostram o mesmo ícone novo (depois do `atualizar-todos`) | ✅ (Alan, 19/12) |
| IC3 | Ícones oficiais nítidos em 72 px: ScummVM, Vim, OpenTTD, Stella, X-Moto, DOSBox, Tux Racer, Flare | ✅ (Alan, 19/12) |
| IC4 | Tela de detalhes da Loja (ícone grande) sem borrão nos desenhos próprios | ✅ (Alan, 19/12) |
## Rodada 19/12 — toque com orientação (Teste de toque 1.1 e calibrador)

| # | Teste | Resultado |
|---|---|---|
| TT9 | **Retrato**: tela inicial com os cartões um embaixo do outro; Calibrar: alvos espalhados na tela em pé, cada toque cai no alvo certo; barra de passos legível | ✅ (Alan, 19/12) |
| TT10 | Retrato: Resultado (mapa em pé, Salvar e usar/Descartar embaixo) → Conferir → Antes/Depois; voltar para **Paisagem**: o toque **não piorou** (a tabela é do sensor, vale nas duas) | ✅ (Alan, 19/12) |
| TT11 | **Desfazer** na tela Antes/Depois: volta exatamente ao estado anterior (cartão com a data antiga, ou "Ainda não calibrada"/"Desligada por você"); com resultado pior o Desfazer fica vermelho | ✅ (Alan, 19/12) |
| TT12 | **Trava do aperto** ✓ LIGADA (padrão sem configurar). Tocar botões perto da **borda de baixo** (barra, teclado, Configurações): o clique sai no botão mesmo deslizando um pouco o dedo | ✅ (Alan, 19/12) |
| TT13 | Com a trava: **rolar** listas (menu, Loja, Arquivos) começando na faixa de baixo: rola depois de um pequeno deslocamento (~1 cm), sem travar | ✅ (Alan, 19/12) |
| TT14 | Calibrar com "Ajustar também a trava" marcado → depois, cartão da trava "Ajuste personalizado."; desmarcado → a trava fica como estava | ✅ (Alan, 19/12) |
| TT15 | **Ajustar** (paisagem e retrato): faixas com nomes da tela ("Borda de baixo", "Borda direita"…), − + mudam o valor, **Salvar** ("Trava salva e em uso"), **Voltar ao padrão**; ‹ Voltar sem salvar avisa; **Desligar** no cartão → DESLIGADA (e reiniciar: continua); **Ligar** volta ao padrão | ✅ (Alan, 19/12) |
| TT16 | Multitoque com a trava: pinça/2 dedos no Conferir o toque e no controle virtual continua funcionando; **Detalhes técnicos** mostra os parâmetros do driver e os arquivos do SD | ✅ (Alan, 19/12) |
| CT1 | **Retrato** → Configurações → Toque e teclado → **Calibrar**: os 9 alvos aparecem nos cantos/meios da tela em pé; erro máximo informado no fim | ✅ (Alan, 19/12) |
| CT2 | Depois do CT1, em retrato: tocar nos 4 cantos e no centro do menu/apps: o toque cai onde o dedo está | ✅ (Alan, 19/12) |
| CT3 | Depois do CT1, voltar para **Paisagem**: o toque continua certo (a calibração é do sensor); reiniciar o tablet: continua certo | ✅ (Alan, 19/12) |
## Rodada 19/12 (tarde) — Controle por jogo de DOS (Controle 3.2)

| # | Teste | Resultado |
|---|---|---|
| CV9 | Configurações → Jogos → Configurar: a lista tem grupos **Emuladores / Jogos / Jogos de DOS**; os jogos de DOS aparecem com o nome (Commander Keen 1, Duke Nukem 1, Cosmo, e os da pasta DOS: KEEN4, PRINCE…) | |
| CV10 | Escolher **Commander Keen 1** → mudar (ex.: Joystick, Canhoto) → abrir o Keen 1: vale o ajuste; abrir o **Duke 1**: continua o controle dele (ajuste não vazou) | |
| CV11 | Keen 1 → **Restaurar o padrão deste jogo**: volta às teclas do jogo (✕ pula, ○ pogo) | |
| CV12 | Desligar "Usar o controle neste jogo" só no Cosmo: o Cosmo abre sem controle; os outros com | |
| CV13 | **Retrato**: o painel usa a largura toda; tocar no nome do jogo no alto ("toque para trocar de jogo") abre a lista em tela cheia; escolher volta ao painel | |
| CV14 | App **DOSBox** → lista → KEEN4/PRINCE/LEMMINGS continuam abrindo com o controle de antes | |

## Rodada 19/12 — Copiar/Colar/Selecionar 2.0 (`brisa-texto`, CP)

Um daemon só (`brisa-texto`) no lugar de `area-transf` + `toque-longo`. Gesto: **segurar 0,7 s → aparece um anel azul em
volta do dedo → (arrastar estende a seleção) → soltar → barra**. Prévias: `docs/imagens/previa-barra-*.png`.

| # | Teste | Resultado |
|---|---|---|
| CP1 | **Campo nativo** (Configurações → Wi-Fi, senha de outra rede; ou Arquivos → Renomear): segurar no campo → barra **Selecionar tudo / Copiar / Recortar / Colar** (mesmo visual da barra universal); Copiar → aviso **"Copiado"** embaixo; Colar em outro campo cola o texto | |
| CP2 | Campo de **senha**: a barra só tem Selecionar tudo e Colar | |
| CP3 | Campo nativo → **Recortar**: o campo esvazia e o texto cola em outro lugar; Selecionar tudo + digitar substitui o texto | |
| CP4 | **xterm** (Terminal): arrastar o dedo seleciona (já fica copiado); segurar → anel → soltar → barra **Copiar / Colar / Mais…**; Copiar → "Copiado"; Colar cola; Mais… abre o menu do xterm | |
| CP5 | **NetSurf**: segurar numa palavra → soltar → **Selecionar palavra** (marca a palavra); de novo → **Copiar** → "Copiado"; colar na barra de endereço (segurar → Colar) | |
| CP6 | **Leafpad**: segurar → anel → **arrastar** (seleciona) → soltar → **Recortar**; segurar noutro ponto → **Colar**; **Selecionar tudo** marca o texto todo | |
| CP7 | Tocar **fora** da barra fecha sem fazer nada; arrastar antes de 0,7 s (rolar a página) **não** abre a barra | |
| CP8 | **Teclados**: copiar algo e apertar **Colar** no teclado virtual (svkbd e Brisa Teclado) num campo nativo, no xterm e no leafpad | |
| CP9 | **App que fecha**: copiar no leafpad (ou num campo nativo) → fechar o app → colar no xterm/outro app: o texto continua lá | |
| CP10 | Configurações → **"Segurar o dedo"** desligado: segurar não faz nada (nem anel); religado volta sem reiniciar | |
| CP11 | Girar a tela (cortina): o gesto continua funcionando em retrato (a barra quebra em 2 linhas) | |
| CP12 | Custo: em repouso o `brisa-texto` não acorda (CPU 0, forks do sistema iguais aos de antes); `pidof area-transf toque-longo` vazio | |

### Selecionar 2.1 (19/12) — marcar o texto como no celular (palavra, alças, lupa)

Pedido do Alan: "o selecionar está muito ruim … de alguma forma marcar o texto que está sendo selecionado".
Prévias: `docs/previas/selecionar-2.1/` (paisagem e retrato; campo nativo e app comum, com e sem lupa). **Build `20261219-1513`.**

| # | Teste | Resultado |
|---|---|---|
| CP13 | **leafpad:** segurar o dedo numa palavra até o anel e soltar → a **palavra fica marcada** (azul), aparecem **duas alças** (gotas) embaixo das pontas e a barra **acima** da seleção | |
| CP14 | **leafpad:** arrastar a **alça do fim** para a direita/linha de baixo → a marcação acompanha o dedo ao vivo; uma **lupa 2×** acima do dedo mostra onde está a ponta; ao soltar, a barra volta acima | |
| CP15 | **leafpad:** arrastar a **alça do início** para a esquerda → estende para trás; depois Copiar → "Copiado" e colar em outro lugar traz o trecho exato | |
| CP16 | Com as alças na tela, **tocar fora** (outro ponto do texto, um botão, rolar) → alças e barra somem e **o toque funciona normalmente** (o botão responde, a rolagem rola) | |
| CP17 | Segurar e **arrastar sem soltar** (como antes) → seleção pelo app com a **lupa** acima do dedo; ao soltar, alças nas pontas certas | |
| CP18 | Barra → **Selecionar tudo** (leafpad) → o texto todo marcado e as alças vão para o início e o fim | |
| CP19 | **xterm (Terminal):** segurar numa palavra e soltar → palavra marcada; arrastar uma alça → a seleção estende (botão 3 do xterm); Colar em outro lugar traz o trecho | |
| CP20 | **NetSurf:** segurar numa palavra de texto comum (fora de link) e soltar → palavra marcada; arrastar alça (Shift+arrasto) estende; Copiar | |
| CP21 | **Campo nativo** (VPN Fortinet, endereço `https://vpn.exemplo.com.br:8443`): segurar em "exemplo" → só "exemplo" marcado, alças, barra **Copiar · Recortar · Colar · Apagar · Selecionar tudo** acima do campo | |
| CP22 | Campo nativo: segurar e **arrastar sem soltar** → estende por letra com a lupa; arrastar as alças depois de soltar → muda as pontas (com lupa) | |
| CP23 | Campo nativo: **Recortar** / **Apagar** tiram só o trecho marcado; **Colar** com trecho marcado substitui só ele; digitar com trecho marcado apaga o trecho (a letra vai no fim) | |
| CP24 | Campo de **senha** (VPN, Wi-Fi em Configurações): segurar → o campo todo marcado, sem Copiar/Recortar e sem alças; Colar/Apagar funcionam | |
| CP25 | Arquivos → Renomear `foto.jpg`: segurar em "foto" → só "foto" marcado (o ponto separa) | |
| CP26 | Deixar as alças na tela sem tocar → somem sozinhas em ~60 s e o toque volta ao normal; em **retrato** tudo igual (alças nas pontas, barra quebra em 2 linhas) | |
| CP26b | App que não é de texto (ex.: botão de outro app GTK): segurar e soltar → **não** clica duas vezes; sai só a barra com "Selecionar palavra" | |
| CP27 | Custo: em repouso o `brisa-texto` não acorda (CPU 0); `cat /tmp/brisa-texto.log` mostra "mapa … erro x,y" pequeno (≤ 2 px) depois de uma seleção | |

### Selecionar 2.2 (19/12) — seleção por teclado nos editores + teste automatizado

Pedido do Alan (testando o 2.1): "não marca o texto selecionado, e fica muito doido quando eu tento ajustar … fica
pulando para um texto maior". Causa achada no GTK 2.24 (`gtk_text_view_start_selection_drag`): o Shift+clique que o
2.1 usava para estender, quando cai **dentro** da seleção, mexe a ponta "mexida por último" e não a da alça → a
seleção pulava. No 2.2 os editores GTK (`TECLAS_APPS`: leafpad, mousepad, geany…) vão **por teclado**: palavra =
clique + Ctrl+→ Ctrl+← Ctrl+Shift+→ (conferida na tela); alça = a seleção é refeita com a âncora na outra ponta e o
arrasto vira Shift+setas, conferindo a ponta real a cada passo (a alça fica na ponta real). xterm e NetSurf como antes.

**Teste automatizado (antes do Alan):** por SSH, com ninguém tocando a tela:
`scripts/ssh-tablet.sh 'DISPLAY=:0 brisa-texto-teste'` (~1–2 min) → relatório `/tmp/brisa-texto-teste.txt`
(PASSOU/FALHOU por passo) e capturas em `/tmp/brisa-texto-teste/`. Passos: leafpad L1–L10 (palavra, alça do fim,
alça do início, linha de baixo, encolher, Selecionar tudo, tocar fora, fim/começo da palavra, arrastar sem soltar),
xterm X1–X3, campo nativo N1–N3. Só `leafpad`, `xterm` ou `nativo` como argumento roda uma parte.

| # | Teste | Resultado |
|---|---|---|
| CP28 | (build `20261219-1617`) `brisa-texto-teste` no tablet: todos os passos PASSOU (rodado por mim, com o Alan longe da tela) | |
| CP29 | **leafpad:** segurar numa palavra e soltar → a palavra **fica marcada** (azul), duas alças e a barra; vale tocando no começo, no meio e no fim da palavra | |
| CP30 | **leafpad:** arrastar a alça do fim devagar → a marcação anda **letra por letra** atrás do dedo, sem pular; descer para a linha de baixo e voltar → encolhe certinho | |
| CP31 | **leafpad:** alça do início para a esquerda e depois para a direita (encolhendo) → só a ponta do início se mexe | |
| CP32 | Dedo além do fim da linha arrastando a alça → a ponta para no fim da linha (não fica indo e voltando) | |

## Rodada 19/12 (noite) — Theme Hospital pelo CorsixTH (TH)

Pré-requisito: os arquivos do jogo original no cartão, em `/mnt/cartao/Jogos/ThemeHospital` (pasta com DATA, LEVELS e QDATA).
Prévias da tela "faltam os arquivos": `docs/previas/theme-hospital/`.

| # | Teste | Resultado |
|---|---|---|
| TH1 | **Sem os arquivos** (pasta vazia): tocar no Theme Hospital abre a tela "Faltam os arquivos do jogo" com onde copiar (Cartão microSD › Jogos › ThemeHospital) e o que copiar; a pasta já existe no Arquivos | |
| TH2 | Na tela: **Abrir o Arquivos** abre a pasta; **Procurar de novo** sem arquivos mostra o aviso vermelho; **Fechar** fecha; tocar no ícone de novo com a tela aberta só traz ela para a frente | |
| TH3 | **Com os arquivos**: abre em tela cheia 800×480, menus em português, sem vídeo de abertura; o tempo até o menu (anotar segundos) | |
| TH4 | Toque simples = clique (botões do menu, da barra de baixo, construir sala); **arrastar com um dedo no mapa rola**; soltar depois do arrasto **não** clica em ninguém | |
| TH5 | Construir uma sala (arrastar a planta), pôr objetos e contratar: o arrasto **não** rola o mapa nessas horas (vale o da ferramenta) | |
| TH6 | **Dois dedos**: pinça dá zoom; o mapa não "pula" quando o segundo dedo encosta | |
| TH7 | **Segurar** o dedo = botão direito (cancelar, girar objeto); deixar o dedo parado perto da borda **não** rola o mapa sozinho | |
| TH8 | Desempenho: hospital pequeno e médio sem travar (anotar se fica lento com muita gente); RAM livre durante o jogo (`free`) | |
| TH9 | Som dos efeitos e do locutor; salvar e carregar o jogo; sair pelo menu volta ao lançador | |
| TH10 | Em **retrato**: o jogo vira a tela para paisagem e, ao sair, volta para retrato | |
| TH11 | Idioma do sistema em inglês: o jogo abre em inglês | |

## Rodada 19/12 (noite) — Heroes III pelo VCMI (H3)

Pré-requisito: os arquivos do **Heroes III Complete ou Shadow of Death** (Data com `H3ab_bmp.lod`, Maps, Mp3) em
`/mnt/cartao/Jogos/Heroes3`. **Os dados do NAS não servem** (ver `docs/03`, 19/12 noite): a HD Edition não tem o
Armageddon's Blade e o CD de Mac traz os dados num instalador VISE. Prévias da tela de dados: `docs/previas/heroes3/`.

| # | Teste | Resultado |
|---|---|---|
| H3-1 | **Sem os arquivos**: tocar no Heroes III abre a tela "Faltam os arquivos do jogo" (onde copiar: Cartão microSD › Jogos › Heroes3; o que copiar: Data, Maps, Mp3; aviso da HD Edition); a pasta já existe no Arquivos | |
| H3-2 | Na tela: **Abrir o Arquivos** abre a pasta; **Procurar de novo** sem arquivos mostra o aviso vermelho; **Fechar** fecha; tocar no ícone de novo com a tela aberta traz a mesma janela | |
| H3-3 | **Com os arquivos**: abre em tela cheia, interface em português (textos do jogo na língua dos dados), sem vídeo; anotar o tempo até o menu e a RAM livre (`free`) | |
| H3-4 | Toque = clique; **segurar** = botão direito (informação de criatura/objeto); arrastar o dedo no mapa rola; botões do menu acertam com o dedo | |
| H3-5 | Mapa pequeno (S) contra o computador: turnos do computador terminam em tempo razoável (anotar segundos); combate (BattleAI) sem travar | |
| H3-6 | Salvar e carregar (os jogos salvos ficam em `Jogos/Heroes3/.vcmi/vcmi/Saves`); sair pelo menu volta ao lançador | |
| H3-7 | Em **retrato**: o jogo vira a tela para paisagem e, ao sair, volta; idioma do sistema em inglês → interface em inglês | |

## Rodada 19/12 (noite) — Diablo pelo DevilutionX (DI)

Pré-requisito: `DIABDAT.MPQ` (e, para o Hellfire, `hellfire.mpq`, `hfmonk.mpq`, `hfmusic.mpq`, `hfvoice.mpq`) em
`/mnt/cartao/Jogos/Diablo`. Os do Alan já foram extraídos do NAS (CD do Diablo e do Hellfire); a sessão principal copia
para o cartão. Prévias da tela de dados: `docs/previas/diablo/`. Guia completo: `projetos/brisa-jogos/devilutionx/LEIA-ME.md`.

| # | Teste | Resultado |
|---|---|---|
| DI1 | **Sem os arquivos** (pasta vazia): tocar no Diablo abre a tela "Faltam os arquivos do jogo" (onde copiar: Cartão microSD › Jogos › Diablo; o que copiar: DIABDAT.MPQ e os do Hellfire) | |
| DI2 | Na tela: **Abrir o Arquivos** abre a pasta; **Procurar de novo** sem arquivos mostra o aviso vermelho; **Fechar** fecha; em retrato os botões ficam um embaixo do outro | |
| DI3 | **Com os arquivos**: abre em tela cheia (800×480), sem vídeo de abertura, em português; com os do Hellfire pergunta **Diablo ou Hellfire** | |
| DI4 | Criar personagem e entrar na cidade: aparece o **controle virtual**; o direcional anda; atacar/conversar com os personagens funciona; poções e magia pelos botões | |
| DI5 | Descer à masmorra (nível 1–2) e lutar: anotar **fluidez** (trava? som picota?) e o tempo para entrar numa fase nova | |
| DI6 | Inventário, loja do ferreiro e menus pelo toque; **segurar** o direcional não abre a barra de copiar/colar nem dispara o botão direito (ver `brisa-texto`) | |
| DI7 | Salvar e sair pelo menu; abrir de novo e continuar o personagem; tocar no ícone com o jogo aberto traz a janela (não abre 2×) | |
| DI8 | Em **retrato**: o jogo vira a tela para paisagem e, ao sair, volta; idioma do sistema em inglês → jogo em inglês | |
| DI9 | Memória e CPU em jogo (`top` por SSH): anotar RSS do `devilutionx` e se o tablet continua respondendo | |


## Rodada 19/12 (noite) — Dune II pelo OpenDUNE (D2)

Pré-requisito: os arquivos da versão 1.07 em `/mnt/cartao/Jogos/Dune2` (`DUNE2.EXE` + `.PAK`; os do NAS do Alan, versão US
1.07, já foram preparados e conferidos no notebook). Prévia da tela de ajuda: `projetos/brisa-jogos/opendune/faltam-arquivos-800x480.png`.

| # | Teste | Resultado |
|---|---|---|
| D2-1 | **Sem os arquivos** (pasta vazia): tocar no Dune II abre a tela "Faltam os arquivos do jogo" (Cartão microSD › Jogos › Dune2; DUNE2.EXE e os .PAK); **Abrir o Arquivos**, **Procurar de novo** (aviso vermelho) e **Fechar** funcionam | |
| D2-2 | **Com os arquivos**: abre em tela cheia (320×200 ampliado, barras finas nas laterais), abertura/menu do jogo com som (efeitos e vozes; sem música); anotar segundos até o menu | |
| D2-3 | Toque = mouse de um botão: escolher a casa (Atreides/Harkonnen/Ordos), passar o briefing do mentat, botões da lateral respondem no lugar certo (inclusive perto das bordas) | |
| D2-4 | Primeira missão: selecionar unidade, tocar no mapa → ela anda; construir (Construction Yard → ícone pronto → local); **rolar pelo radar** | |
| D2-5 | Desempenho numa batalha (várias unidades): sem engasgos fortes; anotar a CPU (`top`) e a memória (RSS do `opendune`) | |
| D2-6 | **Options** → salvar e carregar um jogo; sair volta ao sistema; tocar no ícone com o jogo aberto só traz para a frente | |
| D2-7 | Em **retrato**: o jogo vira a tela para paisagem e, ao sair, volta para retrato | |
| D2-8 | Segurar o dedo no jogo **não** abre a barra de copiar/colar do sistema (precisa de `opendune` na lista NATIVOS do `brisa-texto`) | |

## Rodada 19/12 (noite) — Seven Kingdoms (SK)

Não precisa de arquivos: o jogo inteiro vem no pacote da Loja.

| # | Teste | Resultado |
|---|---|---|
| SK1 | Instalar pela Loja (~43 MB) e abrir: tela cheia, jogo 640×480 centrado (barras nas laterais), **menus em português**; anotar segundos até o menu | |
| SK2 | Idioma do sistema em inglês → o jogo abre em inglês | |
| SK3 | **Tocar e soltar** = clique: botões do menu, selecionar unidade/construção | |
| SK4 | **Segurar parado ~0,5 s** no mapa com unidade selecionada → ela **anda/ataca** (botão direito), e a seleção **não** se perde ao soltar | |
| SK5 | **Tocar e arrastar** = caixa de seleção de várias unidades; **dois dedos** rolam o mapa sem selecionar nada; tocar no minimapa move a vista | |
| SK6 | Tutorial/1ª partida contra o computador por uns minutos: desempenho (anotar CPU e RSS do `7kaa`), música e efeitos | |
| SK7 | Salvar/carregar; sair volta ao sistema; tocar no ícone com o jogo aberto só traz para a frente | |
| SK8 | Em **retrato**: vira para paisagem durante o jogo e volta depois; segurar o dedo não abre a barra de copiar/colar (precisa de `7kaa` nos NATIVOS do `brisa-texto`) | |

## Rodada 19/12 (noite) — StarCraft pelo Stratagus + Stargus (SC)

Dados convertidos no notebook a partir do `Starcraft.zip` do NAS (startool, ~130 MB); a sessão principal copia para
`/mnt/cartao/Jogos/StarCraft`. Passo a passo: `projetos/brisa-jogos/starcraft/LEIA-ME.md`.

| # | Teste | Resultado |
|---|---|---|
| SC1 | **Sem os dados** (pasta vazia): tocar no StarCraft abre a tela "Faltam os arquivos do jogo" (Cartão microSD › Jogos › StarCraft; o que copiar: pasta do startool); a pasta já existe no Arquivos | |
| SC2 | Com os dados: abre em tela cheia 800×480 até o menu principal; anotar segundos até o menu | |
| SC3 | **Partida avulsa** (Single player → um mapa de 2 jogadores, Terran contra o computador): mapa, unidades e interface desenhados; música e efeitos tocam | |
| SC4 | **Tocar** = clique (selecionar SCV, botões do painel); **segurar parado ~0,5 s** = botão direito (a unidade anda/coleta/ataca) e soltar não faz mais nada | |
| SC5 | **Arrastar** = caixa de seleção; tocar no **minimapa** move a vista; a tela **não** rola sozinha depois de tocar perto da borda | |
| SC6 | Jogar ~10 min (construir base, coletar, atacar): desempenho (anotar CPU e RSS do `stratagus` no Monitor), travadas com muitas unidades | |
| SC7 | Campanha: abrir a 1ª missão Terran (anotar o que falha) | |
| SC8 | Salvar/carregar; sair volta ao sistema; tocar no ícone com o jogo aberto só traz para a frente; em retrato vira para paisagem e volta; segurar o dedo não abre a barra de copiar/colar (precisa de `stratagus` fora do toque longo do `brisa-texto`) | |

## Rodada 19/12 (noite) — Freeciv (FC)

Não precisa de arquivos: dados livres no pacote da Loja.

| # | Teste | Resultado |
|---|---|---|
| FC1 | Instalar pela Loja e abrir: tela cheia, **menus em português**; anotar segundos até o menu | |
| FC2 | Idioma do sistema em inglês → o jogo abre em inglês | |
| FC3 | **Começar novo jogo** (mapa pequeno, 3 adversários): o servidor local sobe sozinho e o jogo começa; anotar segundos | |
| FC4 | Toque: selecionar unidade, mover pelo painel de ordens, fundar cidade, abrir a cidade e trocar a produção; tocar no minimapa move a vista | |
| FC5 | Jogar ~20 turnos: tempo do turno da IA, CPU e RSS de `freeciv-sdl2` + `freeciv-server` no Monitor | |
| FC6 | Salvar/carregar; sair volta ao sistema (o `freeciv-server` não fica rodando); tocar no ícone com o jogo aberto só traz para a frente; retrato → paisagem e volta | |

## Rodada 20/12 — teste automatizado dos jogos (JT, máquina; para o Alan conferir depois)

`scripts/jogos-teste.sh [jogo…]` (notebook) → `jogos-teste` no tablet, de `/tmp`, com trava `/tmp/tablet-teste.lock`.
Por jogo, 2 aberturas (1º início sem estado + 2º), 9 passos cada: janela, tela estável, vivo após 20 s, tela não lisa,
tela cheia 800×480, toque virtual (uinput) muda a tela, volta ao lançador, sem core, log sem erro; mede RAM, CPU no menu
(10 s) e o renderizador (`/proc/<pid>/maps`: lima/sun4i-drm = GPU). Relatórios e fotos em `logs/jogos-teste-*/`.
**Resultado final com os pacotes da Loja instalados** (build de 20/12 10:18, `logs/jogos-teste-20261220-1039`):

| # | Jogo | Antes | Final | Abre em | RAM | CPU menu | Render | Corrigido |
|---|---|---|---|---|---|---|---|---|
| JT1 | Theme Hospital | 12/18 (tela preta, `app.lua:589`) | 17/18 → 18/18* | 1,2 s | 35 MB | 86% | GPU | `cd` no lançador; patch `0002` (aviso dos vídeos) |
| JT2 | Diablo/Hellfire | 16/18 | 18/18 | 1,2 s | 19–21 MB | 42–86% | GPU | — |
| JT3 | Heroes III | 12/18 | 18/18 | 2,3–3,5 s | 56–57 MB | 87% | GPU | — |
| JT4 | Dune II | 15/18 (intro de 3 min sem pular) | 18/18 | 1,2 s | 16 MB | 9% | GPU | `ONETIME.DAT` no lançador |
| JT5 | Seven Kingdoms | 16/18 | 18/18 | 1,2 s | 23 MB | 42–48% (era 83%) | GPU | patch `0002` (30 q/s + pausa) |
| JT6 | Freeciv | 8/18 (recusava root) | 18/18 | 3,7–4,7 s | 35–36 MB | 36% | GPU | `ALWAYS_ROOT`; patch `0003` (tela cheia) |
| JT7 | StarCraft | 10/18 (tela preta, sem vídeos) | 18/18 | 3,6–5,0 s | 65 MB | 90–94% | GPU | vídeos convertidos; lançador exige `videos/` |

\* Theme Hospital: o toque de 90 ms em "Próxima dica" não pegou em 1 de 4 vezes; com 250 ms, 18/18. **Conhecidos:**
Theme Hospital sem efeitos sonoros com a cópia do NAS (sem `SOUND/DATA/Sound-0.dat`); Heroes III sem música (SDL2_mixer sem MP3)
e o VCMI não fecha com SIGTERM (sair pelo menu); StarCraft lento (o Stratagus acusa 99% de quadros atrasados);
CorsixTH, DevilutionX, VCMI e Stratagus desenham sem parar (~85–94% de CPU com o menu parado, mesmo pela GPU).

| # | Para o Alan (o que a máquina não mede) | Resultado |
|---|---|---|
| JT8 | Theme Hospital: toques rápidos nos botões pegam? (se não, segurar um pouco mais) | |
| JT9 | Cada jogo: jogar 5 min e dizer se a sensação do toque e a velocidade são aceitáveis | |

## Rodada 20/12 — Brisa Monitor 0.2 (MO)

> **Teste automático primeiro (diretriz de 20/12):** `monitor-teste` 38/38 (100%) no tablet, com o binário em /tmp. O app
> real abriu pela RAM; o Painel em tela cheia e o Sair foram acionados pelo xdotool. **Antes de testar:** fazer os
> passos 1–3 do `docs/26` §9.7 (tokens do NetBox e do Proxmox, regra do FortiGate).

| # | Teste | Resultado |
|---|---|---|
| MO8 | **Mais… → Importar do NetBox**: aviso "NetBox: N máquinas (x físicos, y rede, z Linux, w Windows)" e as máquinas aparecem | |
| MO9 | Abas **Físicos / Rede / Linux / Windows**: cada máquina no grupo certo (anotar as que caíram no grupo errado) | |
| MO10 | Com o Proxmox configurado: as VMs mostram "CPU · RAM · ligada N d"; uma VM parada no Proxmox fica cinza "desligada", sem faixa vermelha | |
| MO11 | Máquina com CPU/RAM/disco alto: amarelo "atenção: …" e vai para o começo da lista | |
| MO12 | Físico: **Acordar (WOL)** liga a máquina (depende do FortiGate, §9.7) | |
| MO13 | **Painel**: tela cheia escura, relógio, resumo por grupo, páginas girando; no carregador a tela não apaga em 5 min; **Sair** volta | |
| MO14 | Uma máquina cai com o painel aberto: faixa vermelha, cartão vermelho no começo (com `@som=1`, toca o alarme) | |
| MO15 | `@painel=1` no `monitor.conf`: o Monitor já abre no painel | |


## Rodada 20/12 (tarde) — TH, Diablo, Heroes e o ✕ do alternador (build `20261220-1618`)
Máquina: `logs/jogos-teste-20261220-1646` (TH 96%, Heroes 95%, Diablo 100%; dentro do jogo 8/8, 5/5 e 5/5) e
`scripts/testes/jogos/alternador-fecha.sh` (4/5; o "fecha" precisa do dedo de verdade).
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| TH1 | Pôr um objeto no chão sem o "mouse travar" | Comprar uma planta, tocar no chão | ✅ |
| TH2 | Arrastar e tocar não dão zoom; zoom só com a pinça | Arrastar o mapa com 1 dedo; pinça com 2 | ✅ |
| TH3 | Cancelar a colocação | Com o objeto no cursor, tocar com 2 dedos ao mesmo tempo | ✅ |
| TH4 | O tempo anda dentro da partida (REV 4) | Pacientes chegam, o relógio avança | ✅ |
| DI1 | Controle acima do painel; botões do painel acessíveis | Jogar na cidade; tocar Personagem/Inventário | ✅ |
| HE1 | Iniciar um mapa sem o jogo fechar; música toca | Novo jogo, mapa pequeno | ✅ (funciona; pesado e tela pequena) |
| AL1 | ✕ do alternador fecha um jogo aberto (sem travar a tela) | Com o TH aberto, segurar Home → ✕ no cartão; o TH pergunta "sair?" e fecha sozinho em ~1–6 s | |
| HE2 | Mapa maior que antes (zoom 125%); pinça aproxima/afasta | Novo jogo, mapa pequeno; dois dedos no mapa | |
| HE3 | Letras maiores e legíveis (fontes 1,2x) | Ler a barra de recursos, nomes de cidades e janelas | |
| HE4 | ✕ do alternador fecha o jogo sozinho em ~2 s, sem pergunta e sem travar (REV 5) | Segurar Home → ✕ no cartão do Heroes; abrir outro jogo depois | |
| HE5 | A tela não apaga com o Heroes em tela cheia | Jogar/parar sem tocar por mais de 1 min | |
Conhecido: no 1º início do TH o toque em "Próxima dica" às vezes não pega; o Heroes demora mais de 20 s na 1ª abertura.
Heroes REV 5 (21/12, build 20261221-1904): fechar pelo ✕ sai direto (o "sair?" do menu do jogo continua). Máquina: `vcmi-fecha`
2 s a quente (6 s na 1ª vez após o boot, no limite do alternador: conhecido, ajuste do alternador no `docs/08`), GPU limpa com o Impérios
logo depois; `vcmi-humano` 5 turnos sem queda (jogo pronto em 70 s logo após o boot), fecha em 4 s. Tela apagando com o jogo em
tela cheia: corrigido no build 20261221-1752 (`standby-inibe-teste` 8/8). Heroes: zoom do mapa 125% e fontes 1,2x (REV 4); a escala
80% e a IA mais leve voltam depois de passarem no teste novo (`vcmi-humano`: REV 4 com 5 turnos, sem queda).

Alan, 21/12: TH e Diablo CONCLUÍDOS. Heroes funciona, mas está pesado e com a tela pequena; nos três a tela apagava com o jogo em tela cheia (inibição em andamento).

## Rodada 21/12 — Brisa Heroes Remoto 0.1 (HR): o Heroes III roda no servidor, o tablet só mostra
Máquina: `heroes-remoto-teste` no tablet **20/20** (`logs/heroes-remoto/tablet-20261221-1648/`) + cliente no PC 7/7. Conecta em ~3 s
com o VPU, 13–15 q/s, CPU do app 35%, RAM 21 MB, RTT 10–40 ms; o servidor congela o jogo 60 s depois que o tablet sai (CPU ~1%).
Já instalado pela loja (Jogos → **Heroes III Remoto**; o Heroes III local continua lá, separado). Confirmação automática 20/20 às 17:25.
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| HR1 | Abrir e conectar | Menu → Jogos → Heroes III Remoto; o menu do Heroes aparece em ~3 s, tela cheia, com ≡ no canto | |
| HR2 | Tocar = clique; arrastar = rolar o mapa | Novo jogo (mapa pequeno); tocar no herói e num destino; arrastar o mapa com 1 dedo | |
| HR3 | Segurar = informação | Segurar o dedo num monstro/cidade: a janela de informação fica aberta enquanto o dedo está na tela | |
| HR4 | Sensação: atraso do toque, nitidez das letras | Jogar uns 3 turnos | |
| HR5 | Sair e voltar na mesma partida | ≡ → Sair; abrir de novo: a partida está onde ficou | |
| HR6 | Som | A música e os efeitos tocam no tablet | |
| HR7 | (0.2) Sair por dentro do jogo fecha o app | Menu do Heroes → Quit → ✓: o app do tablet fecha sozinho em ~2 s; abrir de novo mostra o menu do jogo | |
Conhecido: interface em inglês (dados do Complete em inglês); letras do tamanho do Heroes original em 800×480 (lupa fica para a 0.2);
pinça para zoom ainda não (o zoom fica no ≡ → Zoom −/+).

### Resultado do Alan — 21/12 (noite)
- **Brisa Monitor:** ✅ concluído ("ficou ótimo"); melhorias depois.
- **Seven Kingdoms:** ✅ concluído (leve, toques ok, menus ok). Desinstalado do tablet.
- **Heroes III (local):** ✅ concluído (funciona, lento no A13; mantido para o A20). Desinstalado do tablet; dados em /root/Jogos/Heroes3 mantidos.
- **Freeciv:** ❌ travou ao tocar em "Novo jogo" e depois fechou sozinho.
- **StarCraft:** ❌ abriu e travou no carregamento; fechou sozinho depois → criar caderno de testes automatizados.
- **Heroes III Remoto:** ✅ funciona bem; ❌ "Sair" dentro do jogo reinicia o jogo em vez de fechar o app do tablet.
- **Brisa Impérios 0.5:** ❌ construção parada pela metade não pôde ser retomada; não achou Pedra (só Ouro); ícones dos recursos
  não aparecem; com aldeão selecionado, tocar num prédio pronto deve selecionar o prédio (esquecer o aldeão) e num prédio em
  obra o aldeão vai ajudar a construir (mais rápido); tocar num prédio deve abrir um menu mais visual.

## Rodada 22/12 (manhã) — Freeciv REV 3 (FC) e StarCraft REV 4 (SC): correções do resultado de 21/12

**Freeciv** (causa: segurar o dedo fora do mapa, ou na espera do servidor quando o mapa ainda não existe, dava tile nulo →
SIGSEGV; patch `0004-toque-segurar-fora-do-mapa`). Máquina: `scripts/testes/jogos/freeciv-dentro.sh` (menu → Iniciar Novo Jogo
→ segurar/arrastar na espera e na passagem → mapa → segurar fora do mapa → 3 turnos conferidos pelos salvamentos → fecha;
core/OOM/GPU): **binário corrigido 14/14 e 16/16**; original 1 queda em 3 (mesma assinatura do core do Alan).

| Nº | O que testar | Como | ✅/❌ |
|---|---|---|---|
| FC7 | "Novo jogo" não trava nem fecha | Menu → Iniciar Novo Jogo; enquanto espera, tocar/segurar na tela; depois Iniciar | |
| FC8 | Segurar o dedo na área preta ao redor do mapa e arrastar não derruba o jogo | No mapa | |

Conhecido: depois de "Iniciar Novo Jogo" a tela fica parada **30–100 s** sem aviso (o servidor local está subindo; não é
travamento); CPU ~38% com o jogo parado (não é a animação do cursor: desligada, continua igual); o 1º toque às vezes não pega.

**StarCraft** (duas causas. 1) Os dados extraídos no PC sem o ImageMagick não têm os recortes do painel `ui/?console_left/middle/right.png`;
ao carregar a partida o Stratagus fechava com "Can't load the graphic" e caía. Agora o `jogo-starcraft` gera os recortes que
faltarem com o `starcraft-dados --consoles`, só criando, sem trocar nada. 2) Carregada, a partida andava a ~1 ciclo/s
(o normal é 19): a névoa "enhanced" do Stargus (desfoque bilinear em software a cada quadro) tomava quase toda a CPU,
medido com amostras do gdbserver (`scripts/testes/jogos/amostra-cpu.sh`); a REV 4 usa a névoa "fast", por ladrilho, como
no StarCraft original: **~5,5 ciclos/s**, 7× mais rápido). **Caderno automatizado** pedido pelo Alan:
`scripts/testes/jogos/starcraft-dentro.sh` (roda no tablet: `sh /tmp/jogos-teste-bin/starcraft-dentro.sh`, relatório
PASSOU/FALHOU por passo):

| Passo (máquina) | O que confere |
|---|---|
| abrir | o jogo abre em tela cheia (RAM) |
| single_player, skirmish | os toques nos menus mudam a tela |
| partida_carregada | tecla Start → partida carregada (memória parada + tela do jogo), tempo e **pico de RAM** |
| memoria | memória livre e swap depois de carregar |
| selecionar, minimapa, mover | tocar no Centro de Comando, rolar pelo minimapa, arrastar (seleção) e segurar (mover) |
| cpu_jogo | CPU do jogo (informativo) |
| menu_do_jogo, salvar, vivo_apos_salvar | MENU → Save Game → nome de teste `kumquat` (a pasta de saves inteira é guardada antes e devolvida no fim: os saves do Alan não são tocados) |
| sair | MENU → End Mission → Exit Program fecha o jogo (sem SIGKILL) |
| ritmo | fotos do contador "Cycle" do painel a 60 s (informativo) |
| sem_core, sem_oom, gpu | nenhum core novo, o OOM não agiu, GPU limpa |

| Nº | O que testar | Como | ✅/❌ |
|---|---|---|---|
| SC9 | Partida avulsa carrega e dá para jogar | Single Player → Skirmish → Start; esperar (ver abaixo) | |
| SC10 | Salvar e sair pelo menu do jogo | MENU → Save Game; MENU → End Mission → Exit Program | |

**Máquina (22/12): 17/17 três vezes com o lançador de teste e 17/17 com a REV 4 da loja no build `20261222-0051`** (carregar 93–100 s, pico RSS ~390 MB com
~85 MB de swap, salvar/sair pelo menu ok, sem core/OOM/GPU).

Conhecido: carregar a partida leva **~1,5 min** (tela parada); o jogo anda a **~30% da velocidade normal** (~5,5 de 19 ciclos/s:
o Stratagus desenha tudo em software; tentei a tela em RGBA para poupar conversões e não mudou nada, ficou fora); CPU 80–100%;
a memória fica no limite (livre ~10 MB, swap ~85 MB). Na 1ª abertura o lançador cria os recortes do painel (uma vez só).

## Rodada 22/12 (manhã) — Brisa Notas (NT), Brisa Tarefas (TF) e Brisa Senhas 0.1 alfa (SE)
Máquina (21/12, no tablet, ao vivo de `/tmp`, com retrato): **notas-teste 30/30, tarefas-teste 26/26** (rodada 6,
`logs/teste-notas-tarefas-tablet-20261221-2124/`); **senhas-teste 27/27** (`logs/teste-notas-tarefas-tablet-20261221-2140/`; PC 23/23 nas duas orientações; cofre do tablet
conferido no KeePassXC). Os três já estão na loja (Escritório: Notas, Tarefas; Segurança: Senhas).
O toque longo de verdade (segurar o dedo) nos três só chega com a imagem nova (brisa-texto com os apps na lista de nativos).
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| NT1 | Instalar e abrir | Loja → Escritório → Notas → Instalar; abrir pelo menu | |
| NT2 | Criar e salvar sozinho | + ; escrever uma lista com acentos (ç, ã, é); voltar: a nota aparece com o título da 1ª linha | |
| NT3 | Busca sem acento | Na lista, digitar "acucar" acha a nota com "Açúcar" | |
| NT4 | Cursor pelo toque e teclado | Tocar no meio de uma linha, digitar: entra no lugar; o cursor fica acima do teclado | |
| NT5 | Segurar = selecionar | Segurar numa palavra: seleciona, arrastar estende; Copiar/Colar/Apagar | |
| NT6 | Lixeira | Apagar uma nota → Desfazer; apagar de novo → Lixeira → Restaurar | |
| NT7 | Sensação | Tamanho das letras, rolagem com o dedo, retrato | |
| TF1 | Nova lista | Loja → Escritório → Tarefas; "+ Nova lista" Compras; escrever itens com Enter | |
| TF2 | ✓ grande | Marcar/desmarcar itens: o feito risca e desce; desmarcar volta | |
| TF3 | Reordenar | Arrastar a alça ≡ de um item para o topo | |
| TF4 | Limpar feitos | "Limpar feitos" + Desfazer | |
| TF5 | Várias listas | Criar "Casa"; ⋯ → Renomear; ⋯ → Apagar → Desfazer | |
| SE1 | Criar cofre | Loja → Segurança → Senhas; criar senha-mestra (2×); ~4 s para abrir | |
| SE2 | Guardar uma senha | + ; Título, Usuário, Senha (ou Gerar → Usar na entrada); Salvar | |
| SE3 | Copiar e limpar | Abrir a entrada → Copiar (senha); colar em outro app; depois de 30 s colar de novo: vazio (ou um espaço) | |
| SE4 | Tranca sozinho | Apagar a tela (Power) com o cofre aberto: ao acender pede a senha; 5 min sem toque também tranca | |
| SE5 | Gerador | Gerar: tamanho −/+, ligar/desligar A-Z, a-z, 0-9, #$% | |
| SE6 | KeePassXC | Copiar `/root/Senhas/senhas.kdbx` para o PC e abrir no KeePassXC com a senha-mestra (e o contrário) | |
| SE7 | Senha errada | Trancar; senha errada não abre, avisa | |
Conhecido (alfa): cofres do KeePassXC com Argon2 pesado (64 MiB, muitas passadas) demoram para abrir no A13; KDBX 3.1 abre só para
leitura; um cofre só (`/root/Senhas/senhas.kdbx`, ou `senhas arquivo.kdbx`); sem arquivo-chave; os campos de senha dos outros apps
ainda não chamam o `senhas escolher`.

## Rodada 22/12 (manhã) — Loja 4.0 (LJ)
Máquina: `loja-teste` (30 passos, numa loja só do teste em `/tmp`, sem tocar a loja de verdade): **PC 27/27 paisagem + 30/30
retrato** (`logs/teste-loja-pc-*.txt`); **tablet 29/30 (97%)**, a falha era do próprio teste; **na imagem instalada: 30/30 (100%)** (`logs/teste-loja-tablet-20261221-2301/`). Build no tablet: `20261221-2227`. Prévias antes/depois em `previas/loja4/`.
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| LJ1 | Visual novo | Abrir a Loja: chips no alto, faixa Novidades, cartões menores em 2 colunas. Gostou? Legível? | |
| LJ2 | Busca enquanto digita | Tocar em "Buscar apps": o teclado abre e o campo continua à vista; digitar "doom" | |
| LJ3 | Erro de digitação e acento | Buscar "dood" (aparece DOOM como aproximado) e "dóóm" | |
| LJ4 | Busca por categoria/função | Buscar "emuladores", "navegador", "musica" | |
| LJ5 | Chips | Arrastar a fileira de chips de lado; tocar em Jogos, Instalados, Atualizações, Início | |
| LJ6 | Página do app | Tocar num cartão: descrição, versão, tamanho, Instalar/Abrir/Remover; Voltar | |
| LJ7 | Instalar com progresso | Instalar um app pequeno (ex.: Calculadora): o botão mostra a % do download; depois vira "Abrir" | |
| LJ8 | Abrir e Remover | "Abrir" no cartão abre o app; na página do app, Remover desinstala | |
| LJ9 | Retrato | Girar a tela: 1 coluna, busca no alto (2ª fileira), chips | |
| LJ10 | Sensação | Rolar a lista com o dedo; toques nos cartões e botões (área de toque ok?) | |
Conhecido: o toast de aviso fica por 6 s sobre o pé da lista (só informa; a lista rola por baixo).

## Rodada 22/12 (manhã) — Brisa Info: Tempo (TE), Rádio e podcasts (RA), Notícias (NO), Conversor (CO) — alfa 0.1
Servidor novo `brisa-info` (SERVIDOR-CASA, porta 8099, `docs/33`). Apps na loja (não vão na imagem). Máquina no PC (Xvfb,
paisagem + retrato): tempo-teste 15/15, radio-teste 22/22, noticias-teste 17/17, conversor-teste 18/18 (100%); no tablet: tempo 16/16, noticias 18/18,
radio 21/22 (R18 = tempo de espera do teste), conversor 19/19 (`logs/teste-info-tablet-*`). Instalar pela Loja se ainda não estiverem: Utilitários → Tempo e Conversor; Multimídia → Rádio e podcasts;
Internet → Notícias. Som do tablet deixado em 25%.
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| TE1 | Abrir e cidade | Tempo: mostra a cidade automática (Chapecó), agora, 8 horas e 6 dias com ícones | |
| TE2 | Trocar a cidade | Tocar na cidade → digitar (ex.: "Florianópolis") → escolher; fechar e abrir: lembra | |
| TE3 | Legibilidade e ícones | Os ícones (sol, nuvem, chuva, lua) e os números estão claros, em paisagem e retrato | |
| RA1 | Rádio | Aba Rádios → tocar uma rádio: começa em poucos segundos; ■ para | |
| RA2 | Buscar rádio | 🔍 → digitar o nome de uma rádio conhecida → tocar | |
| RA3 | Podcast | Aba Podcasts → NerdCast → episódio mais novo; −15/+30; ⏸ e ▶ continuam do mesmo ponto | |
| RA4 | Continua de onde parou | Fechar o app no meio de um episódio; abrir de novo e tocar o mesmo: volta ao ponto | |
| RA5 | Seguir podcast | Podcasts → 🔍 → buscar um podcast → tocar = seguir; dentro dele, "Deixar de seguir" | |
| NO1 | Manchetes | Notícias: lista com várias fontes; tocar abre o resumo em texto grande | |
| NO2 | Tamanho do texto | A− / A+ dentro da notícia; fecha e abre: o tamanho fica | |
| NO3 | Fonte | Botão da fonte → escolher só uma (ex.: BBC Brasil) → voltar para Todas | |
| CO1 | Medidas | Conversor: Comprimento pé → metro, digitar pelo teclado da tela; ⇅ troca | |
| CO2 | Categorias | Tocar no nome da categoria: Massa, Temperatura, Volume (xícara/colher), Área (alqueire), Velocidade, Dados | |
| CO3 | Moedas | Moedas: dólar/euro em reais com a cotação do dia; sem Wi-Fi usa a última guardada | |
Conhecido: temperatura na tela inicial ainda não (o Tempo já grava `/tmp/tempo-agora`, falta o lançador ler, `docs/33`);
toque longo (copiar/colar) não aparece nos campos de busca desses apps; fontes de notícias só se mudam no servidor.

## Rodada 22/12 (manhã) — Avisos (AV), Luz noturna (LN), Bloqueio com PIN (BQ), Contatos (CT), Gravador (GV) — alfa 0.1
Máquina: `scripts/teste-c-pc.sh <app>` (Xvfb no SERVIDOR-CASA) — avisos 15/15, luz 10/10, bloqueio 19/19, contatos 18/18,
gravador 11/11, nas duas orientações; **tablet: avisos 17/17, luz 11/11 (registros de verdade), bloqueio 21/21, contatos 20/20,
gravador 14/15** (`scripts/teste-c-tablet.sh`; detalhes no `docs/03`, 21/12). Build `20261221-2303`.
Os testes também ficam no tablet: `avisos-teste`, `luz-noturna-teste`, `bloqueio-teste`, `contatos-teste`, `gravador-teste`.
**Se o PIN travar você fora:** `scripts/ssh-tablet.sh 'bloqueio-tela --desliga'` (apaga o PIN e fecha a tela de bloqueio).
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| AV1 | Central de avisos | Menu → Utilitários → Avisos: abre vazia; por SSH `aviso "teste de aviso"`: aparece um balão no alto por ~5 s | |
| AV2 | Lista | Abrir Avisos: o aviso novo com ponto azul; tocar expande; Limpar pede confirmação | |
| LN1 | Tom quente | Configurações → Tela → Luz noturna → "ligada agora": a tela fica amarelada em ~2 s; "desligada" volta. **A captura não mostra: só a olho** | |
| LN2 | Intensidade | Com a luz ligada, Intensidade −/+ (10–100%): o tom muda na hora. Gostou do tom em 50%? | |
| LN3 | Horário | "pelo horário", Começa às = hora atual − 30 min: a tela esquenta; Termina às = antes de agora: volta | |
| LN4 | Brilho à noite | Pelo horário, Brilho à noite 30%: dentro do horário o brilho cai; ao sair, volta ao de antes | |
| BQ1 | Ligar o PIN | Configurações → Tela → Bloqueio → chave: pede o PIN novo 2 vezes (4 a 8 dígitos) | |
| BQ2 | Acordar | Apagar a tela (Power) e acender: teclado numérico grande; PIN certo abre na hora | |
| BQ3 | PIN errado | Errar 5 vezes: espera de 30 s com contagem, o teclado não aceita números; depois o certo abre | |
| BQ4 | Trocar / desligar | "Trocar o PIN" pede o atual e o novo; desligar a chave pede o atual | |
| BQ5 | Primeiro toque | Ao acordar com um toque na tela: o toque que acende não deve digitar número (observar) | |
| CT1 | Criar | Loja → Escritório → Contatos; "+": nome com acento, celular, e-mail; Salvar mostra a ficha | |
| CT2 | Busca | Buscar "joao" acha "João"; buscar parte do número acha pelo telefone | |
| CT3 | Ficha | Copiar o número e colar em outro app; tocar no e-mail (abre o e-mail, ou avisa que copiou) | |
| CT4 | Importar | Copiar para `/root/Contatos` um `.vcf` exportado do celular: ao abrir, um contato por arquivo | |
| CT5 | Editar / apagar | Editar a empresa; apagar (pede confirmação) | |
| GV1 | Gravar | Loja → Multimídia → Gravador: tocar no botão vermelho, falar ~10 s perto do tablet, tocar de novo | |
| GV2 | Ouvir | Tocar na gravação → Ouvir (volume baixo): a voz está audível? Pausar/Continuar | |
| GV3 | Tela apagada | Gravar, deixar a tela apagar (ou Power), falar, acender e parar: a gravação tem tudo | |
| GV4 | Renomear / apagar | Renomear com o teclado; apagar com confirmação | |
Conhecido (alfa): a barra/cortina ainda não mostra o número de avisos não lidos (`aviso --nao-lidos` já conta); alarmes, bateria,
backup, Monitor e Loja ainda não chamam o `aviso`; o ganho do microfone é fixo (Mic1 Boost 5; `GRAVADOR_GANHO=0..7` para testar);
a luz noturna não aparece na `captura` (é aplicada depois da imagem).

## Rodada 22/12 (manhã) — Copiados (CP), Código QR (QR), Compartilhar (CM), Livros (LV) — alfa 0.1
Máquina: `scripts/teste-c-lote2-pc.sh <app>` (Xvfb no SERVIDOR-CASA): Copiados 20/20, QR 25/25, Compartilhar 24/24, Livros 22/22,
todos 100% em paisagem e retrato. **Tablet (build `20261222-0148`):** Compartilhar 25/25, Livros 23/23, QR 27/27 (100%),
Copiados 20/21 (95%: C7, ver "conhecido"). Detalhes no `docs/03` (21/12, C13/C12/C4/C5); script `scripts/teste-c-lote2-tablet.sh`.
Os testes também ficam no tablet: `copiados-teste`, `qr-teste`, `compartilhar-teste`, `livros-teste`.
Copiados vem na imagem (brisa-texto 2.3); QR, Compartilhar e Livros vêm da loja.
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| CP1 | Histórico | Copiar 3 textos diferentes (toque longo → Copiar, em apps diferentes); Menu → Utilitários → Copiados: os 3, o último em cima, com "agora/há X min" | |
| CP2 | Voltar um antigo | Tocar no 3º: o painel fecha e "Copiado"; colar num campo: sai o texto antigo | |
| CP3 | Apagar / limpar | 🗑 num item; "Limpar tudo" pede confirmação. Reiniciar o tablet: o histórico some (nunca vai para o disco) | |
| CP4 | Senhas | Copiar uma senha no Senhas: ela **não** aparece no Copiados | |
| QR1 | Texto / link | Loja → Utilitários → Código QR; digitar um link (sem https): o celular lê e abre o site | |
| QR2 | Wi-Fi | Aba Wi-Fi → escolher a rede salva: o celular lê e **conecta**? (o tablet só guarda o PSK derivado, 64 hex, não a senha digitada: o QR leva esse PSK; Android costuma aceitar, iPhone pode recusar — anotar qual celular) | |
| QR3 | Ampliar | Tocar no QR: fica grande na tela toda; tocar de novo volta | |
| CM1 | Ligar | Loja → Utilitários → Compartilhar → Ligar: aparece endereço, código de 6 dígitos, QR e "desliga às HH:MM" | |
| CM2 | Celular entra | Ler o QR com o celular (mesma Wi-Fi): abre a página já logado; pelo endereço digitado, pede o código | |
| CM3 | Mandar | Do celular, enviar uma foto e um PDF: o app mostra "recebido"; os arquivos estão em Arquivos → Compartilhado | |
| CM4 | Baixar | Pôr um arquivo em `/root/Compartilhado` (Arquivos) e baixar no celular pela lista | |
| CM5 | Desligar | Desligar pelo botão (o celular perde o acesso); ou esperar 15 min sem uso: desliga sozinho | |
| LV1 | Estante | Mandar um EPUB pelo Compartilhar e movê-lo para `/root/Livros` (ou pôr pelo NAS); Loja → Escritório → Livros: aparece na estante | |
| LV2 | Ler | Abrir: tela cheia; tocar na borda direita/esquerda e arrastar viram a página. Virar é rápido o bastante? Texto legível? | |
| LV3 | Letra | Tocar no meio → A+ / A−: o texto repagina e fica no mesmo trecho. Tamanho bom no padrão (20)? | |
| LV4 | Lembrar | Voltar à estante (mostra o % lido), fechar e abrir de novo: continua na mesma página | |
| LV5 | Quadrinho | Um CBZ: as páginas cabem na tela, borda escura em volta | |
Conhecido (alfa): o Livros não tem sumário nem busca; páginas de EPUB com fontes CJK aparecem em "tofu" (a libmupdf foi compilada sem
essas fontes, para ficar leve); o Compartilhar aceita só IPs de rede privada (celular na mesma Wi-Fi), em HTTP simples (sem
criptografia: o código protege o acesso, não o conteúdo na rede); QR de Wi-Fi com PSK em hex (ver QR2); Copiados: uma cópia feita
logo depois de um texto enorme (> 64 KB) pode demorar a aparecer no topo (teste C7 no tablet).

## Rodada 22/12 (madrugada) — Brisa Impérios 0.6 (IM): retorno sobre a 0.5

Pela loja (`brisa-imperios 0.6-1`, Jogos). **Teste automático no tablet (rodada 14): 206/208 (99%)**: simulação 85/85,
menu 56/58, toque 35/35, telas 30/30; 0,75× 27 q/s, 1,7× 30 q/s, 100 unidades 25,7 q/s. Conhecido: fechar pelo SIGTERM na
abertura e no menu levou 2,6 s e 1,1 s (metas 1,6/1,0 s; na 0.5 eram 0,8/0,7 s), sai limpo com o GL desmontado.

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| IM1 | Fundar uma casa, tocar ⏹ Parar no meio, depois tocar na obra com a aldeã selecionada | ela volta a construir (o toque vale pela obra mesmo com a aldeã em cima) | |
| IM2 | Tocar num prédio em obra (sem aldeã selecionada) | seleciona e abre o painel com "Em obra: N%" | |
| IM3 | Selecionar 2–3 aldeãs e tocar na obra | todas vão construir, mais rápido | |
| IM4 | Com aldeã selecionada, tocar no centro (pronto) | seleciona o centro e esquece a aldeã (fazenda pronta continua mandando trabalhar) | |
| IM5 | Começo da partida: achar a pedra e o ouro | pedra = monte claro sem veios, à esquerda da vila; ouro = rochas com veios amarelos fortes | |
| IM6 | Barra de cima e custos | ícones de madeira, comida, pedra e ouro (em vez de quadradinhos) | |
| IM7 | Tocar no centro: painel | retrato, vida, fila com progresso, cartões grandes Aldeã / Era II com custo; tocar no cartão treina | |
| IM8 | Opinião geral do painel (tamanho, legibilidade) | — | |

### Resultado do Alan (22/12, tarde)
"Os demais itens eu dei uma testada e acho que está bom. Vamos considerar OK." → **rodada 22/12 (manhã) aprovada**: LJ, NT, TF, SE,
TE, RA, NO, CO, AV, LN, BQ, CT, GV, CP, QR, CM, LV, IM, FC, SC ✅ (alfa 0.1; os "conhecidos" de cada seção continuam valendo).
Exceção: **Brisa Monitor** → repaginar (Monitor 2.0, ver `docs/26` e `docs/08`): Wake-on-LAN, modo painel em tela cheia
(dashboard rotativo com gráfico de disponibilidade), edição fácil de cada ativo (o que monitorar) e reconhecer alerta por um tempo.
Queda de energia em 22/12 (~14:35): tablet reiniciou com o Monitor aberto; servidor e contêineres voltaram sozinhos.

## Rodada 22/12 (tarde) — Brisa Monitor 2.0 (MO16–MO27): retorno sobre a 0.2

Pela loja (`brisa-monitor 2.0-5`, Diagnóstico). Desenho em `docs/26` §10 e WOL pelo FortiGate em `docs/35`; prévias em `previas/monitor2/`.
**Teste automático `monitor-teste`** (toque virtual, área isolada, nenhuma máquina real ligada; WOL conferido por ouvinte UDP em
127.0.0.1): **PC (Xvfb) 25/25 em paisagem e 25/25 em retrato**; relé de WOL testado em 127.0.0.1 (pacote válido repetido,
inválido ignorado). **Tablet (2.0-5, rodada final 22/12 18:10): 27/27 (100%)**, com M23–M25 (Ligar por ativo); antes (2.0-4, 17:21): 23/24 (96%) + parte de rede N1–N39 **39/39** (rodada anterior, mesmo binário) =
62/63; repouso 2 tiques de CPU em 15 s, RSS 5,7 MB, SIGTERM 124 ms; retrato ok. Conhecido: M16 (o teste leu o painel já
na 2ª página e não "viu" o resumo; a captura mostra o painel girando normalmente: falha de tempo do teste, não do app).
Substitui MO8–MO15 da 0.2 (o painel agora é por toque; "Sair" = tocar em qualquer lugar).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| MO16 | Abrir o Monitor | visual novo (cabeçalho, chips com contagem, cartões com ícone de estado e etiqueta); tudo legível | ✅ (23/12) |
| MO17 | Tocar num ativo → **Editar** → mudar o grupo e digitar um MAC → **Salvar** | o campo fica acima do teclado; volta ao ativo com os dados novos; continua depois de fechar e abrir | ✅ (23/12) |
| MO18 | **+** → Novo ativo com IP errado (ex.: 10.10.20) | aviso vermelho; corrigido, o ativo entra na lista | ✅ (23/12) |
| MO19 | Editar um ativo que veio do NetBox e depois ⋯ → **Importar do NetBox** | a mudança continua; "Voltar aos dados do NetBox" desfaz | ✅ (23/12) |
| MO20 | Ativo fora do ar → **Reconhecer** → 30 min | sai da faixa vermelha e da contagem; cartão roxo "RECONHECIDO"; sem novo aviso | ✅ (23/12) |
| MO21 | Desligar algo de teste (ou tirar o cabo de um aparelho) e religar | Central de avisos: "X fora do ar" (balão) e depois "X voltou (fora por N)" | ✅ (23/12) |
| MO22 | **Ligar** num ativo com MAC | aviso "Pedido de ligar enviado…"; cartão "LIGANDO…". Só liga de verdade com o broadcast dirigido ou o relé (`docs/26` §10.3) | ✅ (23/12) |
| MO23 | Página do ativo | gráfico de 24 h (barras por hora), Saúde (CPU/RAM/disco) nos do Proxmox | ✅ (23/12) |
| MO24 | Botão **Painel** (quadradinhos) | tela cheia escura; resumo com relógio e blocos; depois cada ativo, girando a cada ~8 s | ✅ (23/12) |
| MO25 | Painel aberto por 5 min fora do carregador | a tela não apaga; tocar em qualquer lugar volta à lista | ✅ (23/12) |
| MO26 | Girar o tablet (retrato) | lista, ativo, formulário e painel se arrumam | ✅ (23/12) |
| MO27 | Opinião geral (painel como quiosque com `@painel=1`?) | — | ✅ (23/12) |
| MO28 | Depois do ARP estático do `docs/35`: Editar um físico → "Destino do Ligar (wol=)" = 192.168.21.250 → Salvar | linha com `wol=192.168.21.250` (e `wol_porta=9` se quiser só a 9) | |
| MO29 | Desligar um físico de teste e tocar **Ligar** | "LIGANDO…"; em até 3 min: "X respondeu depois do Ligar (N s)" ou "X não respondeu ao Ligar em 3 min" (tela e Central de avisos) | |

## Rodada 22/12 (tarde) — Menu iniciar 3.0 (MN)

Build `20261222-1528` (também nos `1551`/`1634`). Prévias antes/depois em `previas/menu3/`. **Tablet ainda no `0148`** (download do 18 falhando: Wi-Fi a 36 KB/s); o teste ao vivo foi com o mesmo código rodando de /tmp. **Teste automático `menu-teste`** (na imagem;
`scripts/teste-menu-tablet.sh`): tablet ao vivo **33/34 (97%)**, PC 30/30 + 33/33; abrir a janela: 588 ms (2.1) → 281 ms;
repouso 0% de CPU, 5,4 MB; Enter na busca abriu a Calculadora de verdade em 0,5 s. O que a máquina não mede fica aqui.

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| MN1 | Abrir o menu (⊞ da barra) | abre no Início: Recentes (vazio na 1ª vez), Favoritos e Todos os apps; parece mais rápido que antes | ✅ (23/12) |
| MN2 | Tocar em "Buscar apps" e digitar "nave" | teclado abre, o campo continua à vista em cima; os resultados aparecem enquanto digita | ✅ (23/12) |
| MN3 | Buscar com erro e sem acento ("musica", "configuracoes", "calculdora") | acha Tocador de música, Configurações, Calculadora ("resultados aproximados" no erro) | ✅ (23/12) |
| MN4 | Digitar um nome e tocar Enter no teclado | abre o 1º resultado e o menu fecha | ✅ (23/12) |
| MN5 | Reabrir o menu depois de usar 2–3 apps por ele | "Recentes" no topo, do mais recente ao mais antigo | ✅ (23/12) |
| MN6 | Chips: arrastar de lado e tocar numa categoria | lista só daquela categoria; Início volta tudo | ✅ (23/12) |
| MN7 | Segurar o dedo num app / tocar na ★ | entra (ou sai) dos Favoritos, com aviso embaixo; não abre o app | ✅ (23/12) |
| MN8 | Botões do cabeçalho: sacola, engrenagem, ⏻ | abrem Loja, Configurações e o menu do Power (Desligar/Reiniciar/Cancelar) | ✅ (23/12) |
| MN9 | Girar para retrato e abrir | 4 colunas, busca em linha própria, alvos confortáveis | ✅ (23/12) |
| MN10 | Opinião geral (visual, tamanho dos ícones e textos, tema escuro) | — | ✅ (23/12) |

Conhecido: buscar "navegador" mostra primeiro apps que citam "navegador" na descrição (Compartilhar) e o NetSurf depois
(o .desktop dele não tem descrição; entra por sinônimo do Exec); Recentes só contam o que foi aberto pelo menu.

## Rodada 22/12 (tarde) — apps da loja alfa → beta: 🔑 Senhas nos campos (SN), Gravador (GV), Freeciv (FC), Brisa Info (TE/RA/NO), Livros (LV), QR (QR)
Máquina (Xvfb no SERVIDOR-CASA, paisagem e retrato): `chave-teste` 32/32 (`scripts/teste-chave-pc.sh`), `qr-teste` 28/28,
`gravador-teste` 12/12, Tempo 17/17, Rádio 24/24, Notícias 19/19 (`scripts/teste-info-pc.sh`), Livros 26/26
(`scripts/teste-c-lote2-pc.sh livros`). Tablet (rodada final, `scripts/teste-alfa-beta-tablet.sh` + `scripts/teste-freeciv-tablet.sh`):
chave 32/32, Livros 27/27, Rádio 23/24 (R18 = servidor). **Build `20261222-1634` no tablet** (sistema + 15 apps pela rede). Pela loja: vpn REV 8, backup 3, ponte 3, vnc 4, qr 2, senhas 2, gravador 2, tempo 2, radio 2,
noticias 2, livros 3; Arquivos e Configurações na imagem.
| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| SN1 | 🔑 no Wi-Fi | Configurações → Wi-Fi → rede com senha: tocar na 🔑 ao lado do olho; escolher a senha no Senhas: o campo vem preenchido (mascarado) e conecta | ✅ (23/12) |
| SN2 | 🔑 nos outros | VPN Fortinet, Backup no NAS (destino SMB), Ponte (novo servidor), Arquivos (NAS), VNC: a 🔑 aparece e preenche; cancelar no Senhas não muda o campo | ✅ (23/12) |
| SN3 | Sem Senhas | (se quiser) remover o Senhas pela loja: a 🔑 some dos campos | ✅ (23/12) |
| QR4 | Wi-Fi com a senha original | Código QR → Wi-Fi → rede salva → 🔑 → escolher a senha dessa rede no Senhas: nota "Senha original (do Senhas)"; o **iPhone** também conecta pelo QR. Senha errada: aviso e o QR continua com o PSK | ✅ (23/12) |
| GV5 | Ganho do microfone | Gravador → "Microfone: N de 7" − / +: o medidor sobe com o ganho? Falar **perto** do tablet: a gravação fica audível em 6–7? (medição: o sinal que chega do microfone é muito fraco, ver "conhecido") | ✅ aceito (23/12: microfone fraco é físico; fica assim) |
| TE6 | Toque longo (Tempo) | Tempo → cidade → digitar; segurar o dedo no texto: seleção + Copiar/Colar/Selecionar tudo; colar outro nome refaz a busca | ✅ (23/12) |
| RA5 | Toque longo (Rádio) | Rádio → lupa → o mesmo de TE6 | ✅ (23/12) |
| NO5 | Escolher fontes | Notícias → Fontes: desmarcar ✓ de algumas; Voltar: "Todas" vem sem elas; continua assim depois de fechar e abrir | ❌ (23/12: cliques fantasmas ao arrastar a lista abrem notícias) |
| LV6 | Sumário | Livros → abrir um EPUB → tocar no meio → ☰: o índice do livro (capítulo atual marcado); tocar num item vai até ele | ✅ (23/12) |
| LV7 | Buscar | Barra → lupa → digitar uma palavra → Buscar: a lista enche aos poucos (sem travar), com o trecho; tocar abre a página com a palavra em amarelo | ✅ (23/12) |
Conhecido: Freeciv sem as melhorias desta rodada (aviso "Carregando" e CPU parada): os patches travavam o menu no tablet e
voltaram para depuração; microfone do Gravador muito fraco também com o ganho máximo (só MIC1 responde ao tom, +3 dB; parece físico, `docs/03`);
Livros: busca só em EPUB/FB2 (CBZ é imagem); a busca percorre o livro inteiro (livro grande leva alguns segundos, com contador).

## Rodada 22/12 (tarde) — pendências de sistema (SI): volume, temperatura, avisos, alternador, acentos, loja, Copiados, boot
Testes automáticos (`scripts/testes/sistema/`): **servidor** — alternador 5/5, acentos 5/5, lançador 12/12 (paisagem) e 12/12
(retrato), sistema 17/17 (S96audio, aviso, despertador, backup, lojactl com espelho de mentira, ativar do boot); **tablet**
(`0148` + binários de `/tmp`) — alternador 5/5, acentos 5/5; C7 do Copiados reproduzido com o brisa-texto antigo (FALHOU).
Rodadas no tablet: `1634` (`sistema-tablet-final.sh`): boot S06loja 31,8 → 11,5 s, X aos 59 s (no `1739`: **35 s**), volume 25%,
lançador 10/12, copiados 19/20; L11 era critério do teste; L12 e C7 corrigidos (barra redesenhava com o status da bateria
oscilando; a calibração do teste tocava num item do painel). Rodada final de L12/C7: ver o fim desta seção.

| # | Como testar | Esperado | ✅/❌ |
|---|---|---|---|
| SI1 | Pôr o volume em ~30% (botões), reiniciar | volta em ~30% (não mais 80%) | ❌ (23/12: voltou alto; arquivo 71 = volume do alarme) → **corrigido, aguarda build no tablet**: o arquivo é gravado só pelo comando `volume` (botões em qualquer interface, cortinas, Configurações); o `stop` do S96audio não grava mais; o alarme nunca grava. Teste `volume-alarme-teste.sh` V1–V6: servidor 6/6, tablet 5/6 (V2 era critério: passo de 5% arredonda 8→17 no codec; corrigido). **Retestar:** pôr ~30% pelos botões, reiniciar → ~30% → ✅ reteste (23/12, build 1451) |
| SI2 | Abrir o Tempo uma vez; voltar à tela inicial | "NN°C" ao lado do relógio; tocar abre o Tempo; atualiza sozinho a cada ~30 min sem o app | ✅ (23/12) |
| SI3 | `aviso "teste"` por SSH (ou esperar um aviso do sistema) | sino com o número na barra; cortina com "Avisos (N)"; tocar abre a central e o número some | ✅ (23/12) |
| SI4 | Criar alarme "uma vez" para daqui a 2 min, desligar o tablet antes e ligar depois | aviso "Alarme perdido: HH:MM · rótulo" na central (uma vez só) | ❌ (23/12: aviso apareceu, sem som; pedir toque em laço até parar, máx. 10 min) → **corrigido, aguarda build**: o perdido era só aviso por desenho; agora o perdido há **até 10 min** toca de verdade (tela + som em laço) e o alarme toca até Parar/Soneca por **no máximo 10 min** (antes 5), no volume do alarme, devolvendo o volume ao parar (também no desligar). O alarme que caía entre o boot e o despertador subir sumia sem aviso: agora toca. Teste A1–A6: servidor 6/6 (com o "daqui a 1 min"), tablet 5/5 (sem o de 1 min). **Retestar:** (a) alarme para daqui a 2 min com o tablet ligado: toca até Parar; (b) desligar antes, ligar logo depois da hora: toca; (c) ligar > 10 min depois: só o aviso "Alarme perdido" → ✅ reteste (23/12, build 1451) |
| SI5 | Bateria < 15% (ou backup terminado/falho, atualização automática da loja) | aviso na central (o balão da bateria continua) | ✅ (23/12) |
| SI6 | Fechar um jogo GL (Heroes, Freeciv) pelo ✕ do alternador logo após o boot | fecha sem travar a GPU; o próximo jogo GL abre normal | ❌ (23/12: sem ✕ achado; Sair do menu travou) → **corrigido no Freeciv REV 5, aguarda build no tablet** (FC13–FC16). O ✕ fica no alternador: **segurar Home** → cartão "freeciv" → ✕ (o jogo é tela cheia, sem barra). Teste: PC `freeciv-sair-pc.sh` 9/9 ×3; tablet `teste-freeciv-sair-tablet.sh` 11/12 (o Sair do menu inicial não pegou no 1º toque do teste; reconferir) → ✅ reteste (23/12, build 1451) |
| SI7 | Digitar "ação é ç" no Calendário, Backup, Configurações (nome de rede) | acentos gravados certos (antes saíam bytes quebrados) | ✅ (23/12) |
| SI8 | Loja: cartões de apps pequenos | tamanho em KB (nada de "0 KB"); app em dia não mostra "Atualizar" | ✅ (23/12) |
| SI9 | Copiados: copiar um texto enorme e logo depois um curto; abrir Copiados | o curto aparece no topo | ✅ (23/12) |
| SI10 | Tempo do boot (ligar até a tela inicial) | bem mais rápido que antes (~38 s a menos no 2º boot após a atualização) | ✅ (23/12) |

## Rodada 22/12 (tarde) — Interfaces (IF): Clássica, Completa, Retrô e tela de entrada com PIN

Prévias em `previas/interfaces/`. **Teste automático `interface-teste`** (na imagem; relatório `/tmp/interface-teste.txt`):
tablet **32/32** nas trocas (Clássica → Completa → Retrô → Completa: troca em 120–240 ms sem derrubar o X, WM e casca
certos, menu e app por cada interface, app aberto atravessa as trocas, teclado na Retrô com o app acima, retrato,
sem órfãos, GPU limpa; repouso casca+WM 2–6 tiques em 10 s, RSS 11,9 MB na Retrô × 13,3 MB na Completa) e **13/13** na
tela de entrada (4 combinações, PIN errado não troca, PIN certo aplica a Retrô, `--desliga`). PC 100% (fora o repouso,
que no servidor compartilhado conta os forks da máquina toda). O tablet termina sempre na Completa, sem PIN e sem tela
de entrada. O que a máquina não mede fica aqui.

**Imagem `1739` (rodada do coordenador): 41/45** — T1e/T2e/T3e/T2r falharam por causa do teste (espera fixa pela troca
de categoria do menu; repouso medido na partida do lançador), corrigido. **Imagem `20261222-1907` (atual): `interface-teste`
45/45 (100%) e `bloqueio-teste` 21/21**: menu da Clássica em 430 ms; repouso 2/3/5/2 tiques em 10 s; na Retrô o
teclado (Brisa Teclados 0.1-4) fica **acima** da barra de tarefas (y 204–434, barra em 434; app 0–204).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| IF1 | Configurações → Tela → INTERFACE: tocar "Usar" na Clássica | em ~1 s a tela inicial vira a da BETA 0.6 (barra em cima, cartões grandes); o app aberto continua | ✅ (23/12) |
| IF2 | Na Clássica: ⊞ da barra, categorias, abrir um app; puxar a barra para baixo (cortina) | menu da 0.6 com categorias; cortina com Wi-Fi, brilho, volume e atalhos | ✅ (23/12) |
| IF3 | Voltar para a Completa (Configurações ou menu) | tudo como antes; nada duplicado | ✅ (23/12) |
| IF4 | Escolher a **Retrô** | barra de tarefas cinza embaixo com "Iniciar", relógio, ícones grandes na área de trabalho, janelas com título azul e botões grandes | ✅ (23/12) |
| IF5 | Na Retrô: Iniciar → Programas → uma categoria → um app; botões da janela (minimizar, restaurar, ✕); trocar de app pela barra | tudo pelo toque, sem precisar de precisão; a janela nasce maximizada | ✅ (23/12) |
| IF6 | Na Retrô: abrir o teclado (botão da barra ou campo de texto) | o teclado abre **acima da barra de tarefas** (ela continua visível) e o app encolhe acima dele | ✅ (23/12) |
| IF7 | Na Retrô: Iniciar → Interface → Completa | volta à Completa com os apps abertos | ✅ (23/12) |
| IF8 | Configurações → Tela → TELA DE ENTRADA: ligar "Mostrar tela de entrada" e reiniciar | ao ligar aparece relógio, nome, a escolha de interface e o botão **Entrar**; escolher Retrô + Entrar | ✅ (23/12) |
| IF9 | Ligar também "Pedir PIN" (definir um PIN) e reiniciar | a tela de entrada pede o PIN; trocar a interface só vale com o PIN certo; ao acender a tela pede o PIN de novo | ✅ (23/12) |
| IF10 | Desligar as duas chaves | volta a entrar direto, sem tela de entrada | ✅ (23/12) |
| IF11 | Girar para retrato em cada interface | tudo se arruma na largura nova | ✅ (23/12) |
| IF12 | Opinião geral (visual da Retrô e da Clássica, nomes, descrições) | — | ✅ (23/12) |

Conhecido: Sob Medida aparece como "em breve" (outra frente);
recuperação por SSH: `scripts/ssh-tablet.sh 'bloqueio-tela --desliga'` (apaga o PIN e desliga a tela de entrada).

Rodada final no `1823` (22/12, 18:40): C1–C7 7/7 (C7 corrigido: era a calibração do teste); L11 ok; **L12 conhecido** (8 tiques em
30 s com o sistema ocupado; antes 13 em 25 s). Lançador no total 11/12 (92%), copiados 20/20, alternador 5/5, acentos 5/5;
servidor 100%. `brisa-monitor 2.0-5` no tablet.

## Rodada 23/12 — Backup repaginado (BK) e Diagnóstico A6 no Sobre 3.0 (DG)

**Backup no NAS 3.0** (loja, `backup` REV 4): visual da Loja 4.0/Monitor 2.0; estado do último backup (quando, tamanho,
resultado), botão grande **Fazer backup agora** com progresso (arquivos feitos/total, nome do arquivo, Cancelar), "O que
entra" com o tamanho de cada item, **Backup automático** (Desligado/Diário/Semanal; serviço `backup-nas --agenda`, só com
Wi-Fi e bateria ≥ 30% ou na tomada), **Restaurar** com lista e confirmação, 🔑 Senhas no destino, aviso na central no fim
(ok/falha/restaurado). Fechar o app não para o backup. Teste: `backup-nas-teste` (`scripts/teste-backup-pc.sh`, `scripts/teste-a6-tablet.sh backup`).

**Sobre o tablet 3.0** (loja, `sobre` REV 3): aba nova **Testes** (categoria Diagnóstico, sem app novo): **Processador**
(10 s de carga: pontos, frequência mín–máx, temperatura antes → depois, "limitou a frequência"?), **GPU** (`sobre-gpu`, 8 s
em tela cheia pelo GLES2 do lima: q/s, quadros, erros do lima no log; sai desmontando o GL, inclusive no SIGTERM) e **Toque**
(15 alvos em tela cheia, erro médio/pior/por região, deriva ao soltar, CSV em `~/.estacao/toque-x.csv` para o A13;
**Desenhar** livre). "Calibrar…" abre o Teste de toque (calibração) quando instalado. Teste: `sobre-teste`
(`scripts/teste-sobre-pc.sh`, `scripts/teste-a6-tablet.sh sobre`).

Resultados automáticos: servidor (Xvfb, paisagem e retrato) **backup 18/18** e **sobre 15/15** nas duas orientações;
tablet (ao vivo de `/tmp`, 23/12 08:00): **backup 18/19 (95%)** e **sobre 17/17 (100%)**, paisagem e retrato. Conhecido: B17
(repouso do backup) deu 5 tiques em 10 s com a tela apagada (CPU a 432 MHz; na rodada anterior, 0); no tablet o teste rodou com a
tela apagada, então CPU 432 MHz e GPU ~17 q/s — com a tela acesa os números sobem. O toque virtual erra ~13 px pelo X (calibração
do harness); o teste confere que o app mede exatamente o que o X entrega (diferença 0,0 px).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| BK1 | Abrir **Backup no NAS** | cabeçalho escuro com o destino; cartão de estado claro (em dia / antigo / falhou / nenhum) | |
| BK2 | "O que entra": tocar nos itens | marca/desmarca; cada item com o tamanho; "Senhas ficam fora" | |
| BK3 | **Fazer backup agora** | progresso com arquivos e nome; no fim "Backup em dia" e aviso na central | |
| BK4 | Fechar o app no meio de um backup e abrir de novo | o backup continua; a tela volta acompanhando | |
| BK5 | **Cancelar** no meio | para em ~1 s; estado "Último backup cancelado"; nada pela metade no NAS | |
| BK6 | Backup automático **Diário** | mostra "Próximo: …"; no dia seguinte (com Wi-Fi) o backup sai sozinho e avisa | |
| BK7 | **Restaurar um backup…** → escolher → Cancelar; depois de verdade | a confirmação aparece; Cancelar não mexe; de verdade restaura e avisa | |
| BK8 | Destino: trocar o tipo, 🔑 Senhas, olho, Testar e salvar | campos acima do teclado; a 🔑 preenche; senha escondida (olho mostra) | |
| BK9 | Girar para retrato | tudo em uma coluna, alvos grandes | |
| DG1 | Sobre o tablet → aba **Testes** (abas em 2 linhas no retrato) | três cartões: Processador, GPU, Toque | |
| DG2 | Processador → **Testar (10 s)** | gráfico ao vivo (MHz e °C); no fim pontos, frequência e temperatura | |
| DG3 | GPU → **Testar (8 s)**, duas vezes seguidas; depois abrir um jogo GL | engrenagens em tela cheia; q/s; "Erros do lima: nenhum"; o jogo abre normal | |
| DG4 | Tocar na tela durante o teste da GPU | encerra na hora ("interrompido"); a GPU continua boa | |
| DG5 | Toque → **Alvos** (15 alvos) | erro médio e por região; setas mostram para onde o toque puxa; Repetir/Voltar | |
| DG6 | Toque → **Desenhar** | o traço segue o dedo sem atraso; Limpar/Voltar | |
| DG7 | Opinião: textos, cores, utilidade dos números | — | |

## Rodada 23/12 — Calibrador do toque 2.0 seguro (CT)

Pedido do Alan (23/12): o calibrador abriu por acidente, não tinha como cancelar e gravou no SD uma matriz ruim (resíduos
até 570 px). Agora funciona como a troca de resolução de um PC: tela inicial **Começar / Cancelar** (abrir não muda nada),
**Cancelar** sempre visível, **20 s sem toque** cancela, **Home** cancela, resultado ruim é **recusado** ("Toques imprecisos —
Refazer / Cancelar"; limites média 15 px / máximo 30 px), resultado bom pede **"O toque está certo? Salvar / Refazer /
Cancelar"** com 15 s (sem resposta volta à anterior). Só o **Salvar** grava no SD, guardando a anterior em
`/mnt/sd/calibracao-toque.conf.anterior`. Os botões flutuantes não ficam mais escondidos por um `/tmp/calibrando` órfão.

**Teste automático `calibra-teste`** (na imagem; relatório `/tmp/calibra-teste.txt`; nunca toca no `silead_ts` nem no SD:
calibra o dispositivo virtual do teste). Resultados: ver `docs/03` (23/12). O que a máquina não mede fica aqui.

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| CT1 | Configurações → Toque e teclado → Calibrar | abre a tela "Calibrar o toque" com **Começar** e **Cancelar**; o toque continua certo | ✅ (23/12) |
| CT2 | Na tela inicial, não tocar em nada por 20 s | fecha sozinho; toque igual a antes | ✅ (23/12) |
| CT3 | Começar, tocar em 2–3 alvos e tocar em **Cancelar** | volta à tela anterior com o toque de antes | ✅ (23/12) |
| CT4 | Começar, tocar em 2–3 alvos e apertar o botão **Home** | cancela (não abre o alternador); toque de antes; os botões flutuantes voltam | ✅ (23/12) |
| CT5 | Começar e tocar de propósito longe dos alvos | "Toques imprecisos" com os números; nada mudou; Refazer volta ao alvo 1 | ✅ (23/12) |
| CT6 | Calibrar com cuidado | "O toque está certo?" com contagem de 15 s; tocar em pontos mostra a marca sob o dedo | ✅ (23/12) |
| CT7 | Na confirmação, não responder | depois de 15 s volta à calibração anterior (nada gravado) | ✅ (23/12) |
| CT8 | Calibrar de novo e tocar em **Salvar** | "Calibração salva"; depois de reiniciar o tablet o toque continua certo | ✅ (23/12) |
| CT9 | Retrato (Configurações → Tela → Orientação) e calibrar | alvos e botões cabem na tela; o toque fica certo nas duas orientações | ✅ (23/12) |
| CT10 | Opinião: textos, tamanho dos botões, prazos de 20 s e 15 s | — | ✅ (23/12) |

## Rodada 23/12 — Freeciv REV 4 (FC): aviso "Carregando", CPU parada menor, som leve

Máquina: PC `scripts/testes/jogos/freeciv-pc.sh` (servidor, Xvfb) **11/11 ×3**; tablet `scripts/teste-freeciv-tablet.sh`
(freeciv-dentro) **17/17**; abertura e CPU por fio `scripts/teste-freeciv-inicio-tablet.sh`. Medido (REV 3 → REV 4): menu
parado 41% → 2%, mapa parado 37% → 8%. Conhecido: SIGTERM com o dedo segurando um diálogo não fecha (já era assim no REV 3).

| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| FC9 | Ao tocar em "Iniciar Novo Jogo" aparece "Carregando a partida… (cerca de 1 minuto)" até a sala abrir | Menu | |
| FC10 | Parado no mapa a seleção da unidade pisca mais devagar; ao tocar volta ao normal na hora, sem atraso no toque | Mapa, 5 s sem tocar | |
| FC11 | Música vem desligada; efeitos de som tocam (ex.: fundar cidade); Opções → Som → música liga e toca | Jogo, volume 25% | |
| FC12 | Jogo responde normal ao toque depois de ficar parado (menu e mapa); Monitor mostra o Freeciv parado com CPU baixa | Monitor | |

**Freeciv REV 5 (23/12, patch `0008-saida-limpa`):** Máquina: PC `scripts/testes/jogos/freeciv-sair-pc.sh` **9/9 ×3** (REV 4: 6/8);
tablet `scripts/teste-freeciv-sair-tablet.sh` **11/12**, sem erro da lima (falhou só o Sair do menu inicial no teste, provável
toque perdido; o teste agora repete o toque). Conhecido: no alternador o cartão aparece como "<unnamed>" com ícone genérico.

| # | Teste | Como | ✅/❌ |
|---|---|---|---|
| FC13 | **Sair do menu inicial** fecha o jogo (antes só sumia o menu e ficava uma tela vazia) | Menu inicial → Sair | ✅ (23/12) |
| FC14 | Na partida, Opções (botão no canto superior esquerdo ou Esc) → **Sair** fecha em ~2 s e volta ao lançador; abrir outro jogo GL depois funciona | Partida | ✅ (23/12) |
| FC15 | **Segurar Home** → alternador → ✕ do cartão "freeciv" fecha o jogo em ~1 s | Partida aberta | ✅ (23/12) |
| FC16 | Segurando um diálogo (ex.: Pesquisa) com o dedo, fechar pelo ✕ do alternador: fecha | Partida | ✅ (23/12) |

## Rodada 23/12 — Clássica 1.1, tema por interface, Planos de fundo e o risco do PIN (IF13–IF22)

Pedidos do Alan no caderno IF (23/12). Prévias em `previas/tema-classico/` (`completa/`, `classica/`, `retro/`: 7 apps em
cada tema; `classica-1.1/`: tela inicial com e sem fundo, retrato, cortina, Retrô com fundo, seletor; `pin/`: antes e
depois). **Testes automáticos:** `scripts/teste-tema-pc.sh` (servidor, Xvfb isolado) e `scripts/teste-tema-tablet.sh`
(rodada curta no tablet, de `/tmp`). Resultados no `docs/34` §10. Entra no build da imagem (Clássica, tema, PIN) e na loja
(`fundos`, só no NAS); **não publicado** até o OK do coordenador.

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| IF13 | Escolher a **Clássica** | relógio grande no meio (hora + "quarta-feira, 23 de dezembro") e os atalhos numa **dock** azul-marinho embaixo; a barra de cima igual | ✅ (23/12) |
| IF14 | Na Clássica, abrir Configurações, Loja, Arquivos, Calendário, Relógio | todos no **visual clássico** (cantos menores, contorno fino, azul-marinho), sem reabrir: quem estava aberto muda na hora | ✅ (23/12) |
| IF15 | Voltar para a **Completa** | os apps voltam ao visual de sempre (idêntico ao de antes, medido pixel a pixel) | ✅ (23/12) |
| IF16 | Escolher a **Retrô** com um app aberto | o app fica cinza/azul como o IceWM (cantos retos, relevo); a área de trabalho com o plano de fundo | ✅ (23/12) |
| IF17 | Loja → instalar **Planos de fundo** (Utilitários) → Configurações → Tela → Papel de parede → Escolher | 12 imagens em 2 páginas (◀ 1/2 ▶); tocar numa: vira o fundo na hora; aviso com o crédito nas do Hubble | ✅ (23/12) |
| IF18 | Com o pacote instalado e **sem** papel de parede escolhido | Clássica e Retrô usam o padrão (Recife Cósmico, Hubble); a Completa segue com o degradê | ✅ (23/12) |
| IF19 | Girar para **retrato** com um fundo do pacote | a versão retrato própria (não um pedaço esticado), relógio e dock arrumados | ✅ (23/12) |
| IF20 | Configurações → Tela → Bloqueio/Trocar o PIN | **sem o risco** do fim do texto até a 1ª bolinha | ✅ (23/12) |
| IF21 | Tela de entrada com PIN (ao ligar ou ao acender a tela) | **sem o risco** | ✅ (23/12) |
| IF22 | Opinião: o tema clássico combina com a Clássica? A Retrô ficou boa com fundo? | — | ✅ (23/12) |

Conhecido: apps de terceiros (GTK, SDL, jogos) não mudam de tema; o modo escuro tem versão clássica e retrô (mesma chave).

## Rodada 23/12 — rede pelo cabo USB, Wi-Fi de reserva (CB1–CB5)

Pedido do Alan (23/12): "tente primeiro pelo cabo, se estiver conectado, e depois pelo Wi-Fi". Kernel #3 (kexec) com gadget
configfs: console ACM (`/dev/ttyACM0`, como antes) + rede CDC-ECM (tablet 192.168.7.2, notebook 192.168.7.1, perfil
`brisa-cabo` do NetworkManager). **Teste automático:** `scripts/teste-cabo.sh` (C1–C10; resultado no `docs/03` 23/12).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| CB1 | Com o cabo no notebook: `scripts/ssh-tablet.sh 'echo $SSH_CLIENT'` | começa com `192.168.7.1` (entrou pelo cabo) | ✅ (23/12, Alan) |
| CB2 | Tirar o cabo e repetir | responde pelo Wi-Fi (`192.168.23.x`) em ~2 s, sem travar | ✅ (23/12, Alan) |
| CB3 | Recolocar o cabo e esperar ~30 s | volta a entrar pelo cabo; o notebook mostra a conexão "brisa-cabo" | ✅ (23/12, Alan) |
| CB4 | Console de emergência: `screen /dev/ttyACM0 115200` (ou o `stream-cmd.py`) | prompt do tablet, como antes | ✅ (23/12, Alan) |
| CB5 | Com o cabo, um build novo pelo `18` | o log diz "caminho: CABO" e a atualização fica bem mais rápida que pelo Wi-Fi do quarto | |

Conhecido: no 1º boot com o kernel #3 a atualização veio pelo Wi-Fi (o sistema anterior não tinha o `LOJA_ESPELHOS`); num
boot degradado (kernel da NAND) não existe `usb0` e tudo segue pelo Wi-Fi.

## Rodada 23/12 — Alternador 1.3 (nomes) e Brisa Sob Medida 0.1 (AN, SM)

**Teste automático:**

- `alternador-teste nomes`: tablet **10/10** (29/29 apps da loja certos, Freeciv incluído);
- regressão A1–A5: 5/5;
- `sobmedida-teste`: PC 20/20 em paisagem e em retrato;
- tablet: resultado no `docs/03`;
- `interface-teste` agora percorre também a Sob Medida.

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| AN1 | Abrir o Freeciv e segurar Home | o cartão diz "Freeciv", com o ícone do jogo (não "<unnamed>") | ✅ (23/12) |
| AN2 | Abrir 3 apps da loja (ex.: Calculadora, Notícias, um jogo SDL) e segurar Home | nome e ícone de cada um iguais aos do menu | ✅ (23/12) |
| SM1 | Configurações → Tela → Interface → Sob Medida | troca em < 5 s, sem derrubar o X; os apps abertos continuam | ✅ (23/12) |
| SM2 | Tela inicial | relógio grande, widgets (bateria, Wi-Fi, alarme) e dock legíveis, sem nada cortado | ✅ (23/12) |
| SM3 | Arrastar de baixo para cima | a gaveta de apps sobe seguindo o dedo, sem engasgar | ✅ (23/12) |
| SM4 | Na gaveta: tocar numa categoria, rolar, abrir um app | troca de categoria, rola e abre; a gaveta fecha | ✅ (23/12) |
| SM5 | Na gaveta, segurar um app → "Pôr na dock" | o app aparece na dock | ✅ (23/12) |
| SM6 | Segurar o fundo (num espaço vazio) | abre "Personalizar a tela inicial" | ✅ (23/12) |
| SM7 | No editor: desligar Widgets, subir a Dock, relógio G, cor verde, Salvar | a tela muda na hora e continua assim depois de reiniciar o tablet | ✅ (23/12) |
| SM8 | Editor → Padrão → Salvar | volta ao desenho original | ✅ (23/12) |
| SM9 | Dois dedos na tela, ou puxar a barra de cima para baixo | abre a cortina (brilho, volume, 8 botões); tocar fora fecha | ✅ (23/12) |
| SM10 | Arrastar da borda esquerda | abre o alternador | ✅ (23/12) |
| SM11 | Girar para retrato (Configurações → Tela → Orientação) | a Sob Medida se refaz no retrato, sem cortar nada | ✅ (23/12) |
| SM12 | Sensação geral: toque, legibilidade, gosto das cores | (opinião) | ✅ (23/12) |

Conhecido: a 0.1 não tem blocos em posição livre nem widgets de terceiros. A cor de destaque vale só na casca.

## Rodada 23/12 — Energia e bateria (EN), cliques fantasmas nas listas (NO6), calibrador "cobre a tela" (CT11)

Pedidos do Alan (23/12). **Testes automáticos:** `energia-teste` (18/18 no servidor, paisagem e retrato), passos NO6a/b,
R2b, K6b, L2b, M3b, LJ6 nos testes dos apps (todos 100% no servidor; a lógica antiga abria nos 4 gestos), `calibra-teste`
25/25 (C22–C24). Resultados no `docs/03` (23/12 tarde).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| EN1 | Configurações → **Energia e bateria** | no topo: %, estado (na bateria/carregando), estimativa ("dura ~…"/"cheia em ~…") e curva de 24 h | ✅ (23/12) |
| EN2 | Aviso de bateria baixa: mudar para 15 % | grava; o aviso aparece com 15 % (o desligamento continua em 3 %) | ✅ (23/12) |
| EN3 | Brilho, Apagar a tela após, Manter a tela acesa | funcionam aqui; o ☕ da cortina acompanha | ✅ (23/12) |
| EN4 | Modo economia e Economia do Wi-Fi | alternam aqui; não aparecem mais repetidos em Tela/Wi-Fi/Sistema (lá só "Energia ›") | ✅ (23/12) |
| EN5 | Tela → "Energia ›", Wi-Fi → "Energia ›", Sistema → "Energia e desligar" | os três levam para Energia e bateria | ✅ (23/12) |
| EN6 | Na cortina, **segurar** ☕ ou Economia | abre Configurações → Energia e bateria | ✅ (23/12) |
| EN7 | Retrato | tudo cabe, rola; curva abaixo do cartão | ✅ (23/12) |
| EN8 | Opinião: estimativa confiável? (depende do `bateria.csv`) | — | ✅ (23/12) |
| NO6 | Notícias: arrastar a lista devagar, de lado, em diagonal, segurar o dedo num item, rolar até o fim | nada abre; só toque curto e parado abre | ✅ (23/12) |
| NO7 | Mesmo gesto em Rádio, Livros, Loja, Menu, Contatos, Monitor (e Tempo, Senhas, Notas, Tarefas…) | idem; toque normal continua abrindo de primeira (inclusive na parte de baixo da tela) | ✅ (23/12) |
| CT11 | Calibrar com cuidado (alvos agora mais perto das bordas) e Salvar | os 4 cantos e as bordas alcançáveis (barra, botões de canto); o meio continua certo | ✅ (23/12) |

Conhecido: o limiar é 12 px (24 px na faixa de baixo); se ainda houver fantasma, o próximo passo é o toque duplo como opção.

## Rodada 23/12 — Navegador Brisa 0.8 (antiga Tela Remota): campo local (NV-R1), modo página (NV-R4), leitura (NV-R2), despacho (NV-R3), navegador padrão (NP)

Teste automático: `tela-teste` (fases r1, r4, r2, r3) no PC (`scripts/teste-tela-pc.sh`, Xvfb, paisagem e retrato) e no tablet
(`scripts/teste-tela-tablet.sh`), mais `despacho-teste` (classificador). Resultados no `docs/24` (Andamento) e no `docs/03`.

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| NV1 | Abrir o **Navegador Brisa** (menu → Internet) | abre no **modo página**: a página aparece como imagem e rola no dedo, liso, sem atraso de rede | |
| NV2 | Rolar uma página longa (notícia, Wikipedia) até o fim, com e sem inércia | os pedaços de baixo chegam sozinhos; "Carregando…" só por instantes | |
| NV3 | Tocar num link | realce azul rápido e a página nova chega no modo página | |
| NV4 | Tocar num campo (busca do DuckDuckGo, login) | o **campo local** abre exatamente por cima do campo, com o texto que já estava lá; o teclado sobe | |
| NV5 | Digitar com acentos, apagar, Enter | o texto vai a cada palavra/pausa; Enter envia o formulário | |
| NV6 | Campo de senha | bolinhas, olho mostra; nada da senha aparece em lugar nenhum | |
| NV7 | Botão ▶ (barra) | liga o **ao vivo** (vídeo da página); o botão vira 📄 e volta ao modo página | |
| NV8 | Página com vídeo tocando com som | passa sozinha para o ao vivo; quando o vídeo acaba, volta ao modo página | |
| NV9 | ⋮ → **Modo leitura** numa notícia | só o texto do artigo, letra grande, fundo de papel, imagens reduzidas; ◀ volta à página | |
| NV10 | No modo leitura: ⋮ → Texto maior / menor | a letra muda e fica lembrada | |
| NV11 | Tocar num vídeo do YouTube (resultado de busca, link) | abre no **Vídeos** pelo Brisa YT; o navegador fica na página | |
| NV12 | Tocar num link de PDF/EPUB | "Baixando… N KB" na barra; abre no MuPDF/Livros; arquivo em `/mnt/cartao/Downloads` (ou `/tmp/Downloads`) | |
| NV13 | Retrato | barra cabe (✕ ◀ endereço ▶/📄 ⌨ ⋮), página e leitura na largura | |
| NV14 | Opinião: o modo página é bom para o dia a dia? O que ainda pede o ao vivo? | — | |
| NP1 | Configurações → Apps padrão → **Navegador padrão** | lista: Navegador do Brisa (pelo servidor), NetSurf e os outros instalados; escolher grava | |
| NP2 | Com o **NetSurf** como padrão: abrir um link de outro app (Notícias, QR, Avisos) | abre no NetSurf | |
| NP3 | Com o **Navegador Brisa** como padrão: idem, com o navegador já aberto | a janela aberta vai para o endereço (não abre outra) | |
| NP4 | Wi-Fi desligado (ou servidor fora): abrir o Navegador Brisa | aviso "Sem conexão com o servidor" + botão **Abrir em outro navegador** → abre o NetSurf (ou o padrão que funciona sem rede) | |
| NP5 | NetSurf, Dillo, Links, Lynx | continuam no menu e na loja, como antes | |
| NP6 | Arquivos: abrir um `.html` do cartão | abre no navegador que funciona sem rede (o nosso não lê arquivo local) | |

Conhecido: o modo página não mostra animações nem atualiza sozinho o que a página muda sem toque (use ⟳ ou o ao vivo);
páginas acima de ~30 mil px param no corte ("o resto só no modo ao vivo"); o modo leitura não tem links clicáveis.

## Rodada 23/12 (noite) — hora/data abre Relógio/Calendário em todas as interfaces (HO), Clássica: hora da barra (HO), busca da gaveta da Sob Medida (SM13–SM16), alarme 100% e laço contínuo (DP)

Testes automáticos: `scripts/testes/hora-alarme/hora-alarme-pc.sh` (servidor, Xvfb: `hora-alarme-teste.sh` AL/CL/TR **14/14** +
`sobmedida-teste` **23/23**, com S23–S25 novos) e `hora-alarme-tablet.sh` (tablet, parte do alarme, som baixo: **6/6**, sem
underrun). Ainda **não estão na imagem nem na loja** (aguardam publicação): Clássica 1.2, Sob Medida 0.2, Configurações (chave
nova), IceWM (relógio da Retrô), `volume temp`, Relógio 1.3 (loja).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| HO1 | **Completa:** tocar na hora grande e na data | hora → Relógio, data → Calendário (como já era) | ✅ (24/12) |
| HO2 | **Clássica:** tocar na hora e na data da **barra de cima**, e na hora e na data do **relógio grande** | hora → Relógio, data → Calendário (antes não abria nada) | ✅ (24/12) |
| HO3 | **Clássica:** esperar o minuto virar olhando a barra e o relógio grande | os dois viram **juntos** (medido: 0 ms entre eles, ~30 ms depois do :00) | ✅ (24/12) |
| HO4 | **Clássica:** Configurações → Tela → BRISA CLÁSSICA → **Mostrar a hora na barra** (desligar/ligar) | desligado: a hora some da barra e a data vai para o lugar (tocar nela continua abrindo o Calendário); ligado: volta. Padrão: ligado | ✅ (24/12) |
| HO5 | **Retrô:** relógio da barra de tarefas agora mostra **data e hora** (`23/12 14:30`); tocar na data e na hora | data → Calendário, hora → Relógio | ✅ (24/12) |
| HO6 | **Sob Medida:** tocar na hora e na data do relógio grande; na gaveta aberta, na hora e na data da barra | hora → Relógio, data → Calendário | ✅ (24/12) |
| SM13 | **Sob Medida → gaveta:** campo **Buscar apps** entre "Apps" e o ✕; tocar nele | borda azul, cursor, o teclado sobe; o campo fica visível acima dele | ✅ (24/12) |
| SM14 | Digitar "conf", "jog", "navegador", com e sem acento | a grade filtra a cada letra (como a busca do Menu 3.0); sem resultado: "Nenhum app encontrado" | ✅ (24/12) |
| SM15 | ⌫, o (x) dentro do campo, Enter; tocar numa categoria durante a busca | ⌫ apaga; (x) limpa e mantém o teclado; Enter esconde o teclado e mantém o filtro; categoria limpa a busca | ✅ (24/12) |
| SM16 | Abrir um app pela busca; fechar a gaveta (✕ ou arrastando) e reabrir | o app abre e o teclado some; a gaveta reabre sem busca, com a lista inteira | ✅ (24/12) |
| DP1 | Relógio → alarme para daqui a 1–2 min, com o volume do sistema em ~25% | toca a **100%** (ajuste novo `relogio_volume_toque`; o antigo 70% do tablet fica ignorado) | ✅ (24/12) |
| DP2 | Ouvir 20–30 s do alarme | **laço contínuo**: bip-bip, bip-bip… no ritmo regular, sem o buraco de ~0,8 s entre as repetições | ✅ (24/12) |
| DP3 | **Parar** e, em outro alarme, **Soneca** | o som para na hora e o volume volta ao de antes (25%); o volume lembrado não muda | ✅ (24/12) |
| DP4 | Opinião: o ritmo do bip ficou bom? (a pausa entre os pares é a do próprio som, 180 ms) | — | ✅ (24/12) |

Conhecido: a rodada no tablet foi só do alarme (o Alan estava usando a Completa; não troquei a interface). Clássica, Retrô e
busca da Sob Medida foram medidas no servidor; o relógio da Retrô foi testado com um xclock no lugar do relógio do IceWM.

**Decisões do Alan (23/12, noite):** Relógio e alarme **na imagem**; **"Abrir com dois toques"** global, ligado por padrão.
Testes automáticos: Loja D1–D7 (`loja-teste`, servidor paisagem e retrato), Menu MD1–MD4 (`menu-teste`, idem), migração do
pacote da loja num `lojactl ativar` isolado (`LOJA_BASE`/`LOJA_SISTEMA`). **Só valem depois de publicar** (a imagem do tablet
ainda é a 1451).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| RL1 | Depois da atualização: Menu → Utilitários → **Relógio** | um ícone só do Relógio (o da Loja sumiu sozinho no boot: "agora faz parte do sistema") e a Loja não lista mais o Relógio | ✅ (24/12) |
| RL2 | Os alarmes que já existiam | continuam lá, com o mesmo horário e ligados/desligados como antes | ✅ (24/12) |
| RL3 | Na **Clássica**, na **Retrô** e na **Sob Medida**: criar um alarme para daqui a 2 min e esperar com o app fechado | toca (antes só a Completa subia o despertador) | ✅ (24/12) |
| DT1 | Configurações → Toque e teclado → **Abrir com dois toques** | aparece ligado | ✅ (24/12) |
| DT2 | Loja: tocar uma vez num app | o cartão fica realçado com "toque de novo para abrir"; nada abre | ✅ (24/12) |
| DT3 | Loja: tocar de novo no mesmo app | abre a página do app | ✅ (24/12) |
| DT4 | Loja: os gestos do NO6 (arrastar devagar, de lado, em diagonal, segurar o dedo) | nada abre e nada fica marcado | ✅ (24/12) |
| DT5 | Menu (⊞): tocar uma vez num app e depois de novo | o 1º realça o ícone e o 2º abre | ✅ (24/12) |
| DT6 | Desligar a opção e repetir DT2 e DT5 | abre com um toque, como antes | ✅ (24/12) |
| DT7 | Opinião: o realce e o "toque de novo" ficaram claros? Os cliques fantasmas na Loja sumiram? | — | ✅ (24/12) |

Conhecido: a opção vale para a Loja e o Menu iniciar. O Arquivos continua com a opção própria (Opções → dois toques, já ligada).
O lançador da Completa e a gaveta da Sob Medida ainda abrem com um toque.

### Tema clássico anos 90 — C98 (23/12, `docs/34` §12)

Todos os nossos apps, a loja e os menus ganham o estilo da época **quando a interface é a Clássica**: cinza C0C0C0, relevo
3D, barras azul-marinho em degradê, campos brancos afundados, cantos retos. As outras interfaces não mudam: Completa, Sob
Medida e Retrô deram **276/276 prévias idênticas pixel a pixel** (`scripts/teste-tema98-pc.sh`). No tablet, a Completa
antes × novo saiu igual no ARM (`scripts/teste-tema98-tablet.sh`). Prévias em `previas/tema-classico-98/`. **Ainda não está
na imagem do tablet**: só depois de publicar (o build de conferência rodou no servidor).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| C98-1 | Trocar para a **Clássica** e abrir Configurações | cinza com relevo, coluna da esquerda numa lista branca afundada, seleção azul-marinho; o lado direito **mais compacto** (linhas de 44 px, botões de 30 px, título menor) | |
| C98-2 | Configurações → Tela: tocar nos botões, no − / + de "Tamanho do texto" e na caixa de "Modo escuro" | tudo responde de primeira, mesmo com o desenho menor (a zona de toque é a linha inteira, ≥ 44 px); a caixa de marcar faz o papel do interruptor | |
| C98-3 | Segurar o dedo num botão ou cartão (Loja, Configurações, Calendário) | o botão "afunda" (relevo invertido) enquanto o dedo está nele | |
| C98-4 | Loja na Clássica: barra de cima, busca, abas e cartões | barra em degradê azul, busca branca afundada, cartões e botões cinza em relevo | |
| C98-5 | Menu de apps (⊞) da Clássica | categorias numa lista branca, apps em placas cinza em relevo | |
| C98-6 | Arquivos, Relógio, Calendário, Sobre, Avisos, Backup na Clássica | mesmo estilo, nada cortado nem sobreposto | |
| C98-7 | Modo escuro ligado na Clássica | versão escura do mesmo estilo (cinza-escuro, campos quase pretos), texto legível | |
| C98-8 | Girar para retrato na Clássica (Configurações e Loja) | coluna de ícones mais estreita, linhas e botões compactos, nada cortado | |
| C98-9 | Voltar para a **Completa** (e a Sob Medida) | tudo **exatamente** como antes (medido: 0 pixels diferentes) | |
| C98-10 | Opinião: o estilo ficou "anos 90" o bastante? E o tamanho do texto no lado direito das Configurações? | — | |

Conhecido: a barra de cima, a dock e a cortina da Clássica continuam azul-marinho (o `brisa-classica` estava sendo mexido
por outra frente); barra cinza em relevo fica para o próximo passo. Notas, Tarefas e Contatos usam campos próprios (ainda
cinza, não brancos).

**C98, fechamento (23/12, noite):** a barra, a dock e a cortina da Clássica também ficaram cinza em relevo, e Notas,
Tarefas e Contatos ganharam campos brancos afundados (Completa, Sob Medida e Retrô: 256/256 idênticas).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| C98-11 | Barra de cima da Clássica: ⊞, hora, data, ⌨, Wi-Fi, bateria | barra cinza com relevo; ⊞ e ⌨ como botões (o ⌨ fica afundado com o teclado aberto); hora e data continuam abrindo Relógio/Calendário | |
| C98-12 | Puxar a cortina: ligar/desligar ladrilhos, arrastar brilho e volume | janela cinza; ladrilho ligado fica afundado; trilho branco afundado com barra azul-marinho e cursor em relevo | |
| C98-13 | Dock e Notas/Tarefas/Contatos (buscar, criar, editar) | dock cinza em relevo (o ícone afunda ao tocar); campos brancos afundados, cursor e teclado como antes | |

## Rodada 24/12 — Retrô 1.1 (RT11–RT17) e Sob Medida: ⌨ e dois toques (SM17–SM19)

Retorno do Alan (24/12) — `docs/34` §13. Testes automáticos: **`retro-teste`** (na imagem; passos RT1–RT7 do script,
não confundir com os RT1–RT10 de retrato acima) — servidor **7/7** (`scripts/teste-retro-pc.sh`), tablet com a imagem
antiga **3/7** (as falhas do retorno), ao vivo com os arquivos do build `20261224-0759` **6/7** (RT4 só falta o ícone em
`/usr`, que está na imagem); **`sobmedida-teste`** 25/25 no
servidor e **26/26 no tablet** ao vivo (S26 ⌨, S27 dois toques); tema Retrô: **Completa, Sob Medida e Clássica 264/264 prévias idênticas**, Retrô
80/88 mudaram (`scripts/teste-tema-retro-pc.sh`, prévias em `previas/tema-retro/`).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| RT11 | **Retrô:** abrir Código QR, Relógio, Calendário, Configurações; olhar a barra de tarefas, o título da janela e o menu Iniciar | nomes **inteiros e com acento** em todo lugar ("Código QR", "Relógio", "Configurações"), iguais ao nome do app | |
| RT12 | Iniciar → Programas: ícones das categorias | os mesmos da Loja/Menu 3.0 (estrela = Favoritos, globo = Internet, controle = Jogos, chave = Utilitários…) | |
| RT13 | Botão ao lado do Iniciar (desenho novo: área de trabalho com uma janela descendo), com um app aberto | 1º toque recolhe os apps e mostra os ícones da área de trabalho; 2º toque devolve o app | |
| RT14 | **Apps na Retrô:** Configurações (Tela, Wi-Fi, Sistema), Loja, Arquivos, Relógio, Calendário | cinza do IceWM (C3C7CB) com relevo, botões/campos/caixas de marcar em relevo, faixas azul-escuro lisas como o título da janela; nada cortado | |
| RT15 | Retrô no **modo escuro** e em **retrato** | relevo escuro legível; nada sai da tela | |
| RT16 | Voltar para **Completa** e **Sob Medida** | exatamente como antes (medido: 0 pixels diferentes) | |
| RT17 | **Clássica** | exatamente como a C98 de ontem (medido: 0 pixels diferentes) | |
| SM17 | **Sob Medida:** ícone do teclado ao lado do relógio (barra) e na cortina | parece um teclado (contorno, fileiras de teclas, barra de espaço), legível | |
| SM18 | Tocar no ⌨ (fica verde) e fechar o teclado **pelo ✕ do próprio teclado**; também abrir um campo de texto num app e sair dele | o ⌨ volta ao normal sozinho em menos de 1 s, sem tocar na barra | |
| SM19 | **Gaveta** com "Abrir com dois toques" ligado (padrão): tocar num app; tocar de novo; desligar em Configurações → Toque e teclado e repetir | 1º toque realça (não abre), 2º abre; desligado abre no 1º; trocar categoria/buscar/fechar desmarca | |

### Rodada 24/12 — dois toques na tela inicial (DT8–DT13), Configurações paradas (CF1–CF2), Monitor quiosque (MO30)

"Abrir com dois toques" (Configurações → Toque e teclado, **ligada por padrão**) passa a valer também no **dock da
Completa** (lançador 3.5) e na **dock/área de trabalho da Clássica e da Retrô** (`brisa-classica` 1.3). Arrastar, deslizar
ou segurar o dedo sobre um ícone não abre nada (mesma regra do NO6). Testes automáticos: `casca-toque-teste` (na imagem;
`scripts/testes/casca-toque/casca-toque-pc.sh` e `casca-toque-tablet.sh`): servidor lançador, Clássica e Retrô 10/10 em
paisagem e retrato; tablet Clássica 10/10, lançador 9/10 (repouso 5 tiques em 20 s: é a barra, que já custava isso; o
limite passou a 6). Configurações: `energia-teste` E19 (repouso em cada uma das 10 seções). Monitor: `monitor-teste` M27.

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| DT8 | Completa: tocar uma vez num ícone do dock | o ícone fica realçado (moldura branca) com o balão "toque de novo para abrir"; nada abre | |
| DT9 | Completa: tocar de novo no mesmo ícone | o app abre | |
| DT10 | Completa: arrastar o dedo sobre o dock, de lado, em diagonal, e segurar o dedo num ícone | nada abre e nada fica marcado | |
| DT11 | Tocar num ícone e esperar ~10–20 s sem fazer nada (ou tocar fora dos ícones) | a marca some sozinha | |
| DT12 | Clássica (e Retrô, na área de trabalho): repetir DT8–DT10 | mesmo comportamento (Clássica: contorno azul e balão acima da dock; Retrô: contorno pontilhado e balão embaixo do ícone) | |
| DT13 | Desligar "Abrir com dois toques" e tocar uma vez num ícone da Completa e da Clássica | abre com um toque (a Clássica relê a opção em até 10 s) | |
| CF1 | Configurações → Sistema, Wi-Fi, Data e hora: deixar parado | as informações (memória, ligado há, sinal, hora) se atualizam a cada minuto; a hora pode virar com até 10 s de atraso | |
| CF2 | Opinião: as Configurações ficaram mais leves paradas (bateria)? | — | |
| DT14 | Arquivos → Opções → "Dois toques para abrir": desligar | as Configurações (Toque e teclado) também mostram desligado, e a Loja/Menu/tela inicial abrem com um toque; ligar de novo volta tudo | |
| MO30 | Monitor → ⋯ → **Abrir no painel (modo quiosque)** | vem desligado; ligar e fechar o app: ao abrir de novo entra direto no painel; desligar volta a abrir na lista | |

Teste automático do Monitor no tablet (24/12, `monitor-teste` corrigido, de /tmp, build 0823): **67/68 + N23 repetido = 68/68** (M23–M25 Ligar por ativo e M16 painel passando; M27 quiosque ✅). Os 4 que falhavam (M16, M23–M25) eram do teste, não do app (`docs/03`, 24/12).

Conhecido: hora/data, temperatura e aviso de atualizações da tela inicial continuam abrindo com **um** toque (não são lista de
apps); só ganharam a regra de toque × rolagem. A gaveta da Sob Medida é de outra frente.

## Rodada 24/12 — Modos de conexão USB (A14): Carregar, Arquivos (MTP), Rede, Teclado e touchpad (USB1–USB14)

Como no Android: um modo por vez pelo `usb-modo carga|arquivos|rede|hid`, **o console de emergência (ttyACM0 no PC)
fica em todos**. Troca ao vivo (desliga o UDC, troca as funções, religa: ~1 s), mesmo VID:PID 0525:a4a7 (o `entra-fel.sh`
e a regra do ModemManager continuam valendo; o bcdDevice muda por modo). O tablet sempre liga em **Rede**; ao ligar o
cabo num computador, o modo lembrado é aplicado e aparece o aviso. Arquivos = MTP (umtprd) com **Tablet** (pasta pessoal)
e **Cartão**, sem desmontar; nesse modo a rede do cabo sai (o MUSB do A13 não tem endpoints para os três) e o SSH vai
pelo Wi-Fi. Kernel novo (#4) com a correção do MUSB que perdia o 2º comando do MTP (`docs/30`).
Testes automáticos: `usb-teste` no tablet (modos 10/10, app 12/12, aviso 5/5; app e aviso também em retrato 12/12 e
5/5) e `scripts/teste-usb.sh` no notebook (lado do PC: lsusb, console, MTP, LED do Caps Lock, texto numa janela de teste).

| # | O que testar | Esperado | ✅/❌ |
|---|---|---|---|
| USB1 | Configurações → **USB** (nova seção, ícone de pendrive) | mostra o modo atual e se o computador está conectado; 4 linhas Carregar / Arquivos / Rede / Teclado e touchpad com "Usar" ("Em uso" na atual) | |
| USB2 | Tocar **Usar** em Carregar e depois em Rede | troca em ~1 s, sem reiniciar; no notebook o `lsusb` mostra o tablet de novo; o console `ttyACM0` continua | |
| USB3 | Desligar e religar o cabo no notebook | aparece "Conectado ao computador" com os 4 modos, o atual marcado; tocar fora ou Fechar fecha; some sozinho em 30 s | |
| USB4 | No aviso, escolher **Arquivos** | o notebook mostra "Brisa OS (tablet)" no gerenciador de arquivos (MTP), com **Tablet** e **Cartão** | |
| USB5 | Copiar uma foto do notebook para Cartão/Downloads e outra do tablet para o notebook | as duas chegam inteiras; o tablet continua usando o cartão normalmente (nada desmontado) | |
| USB6 | Religar o cabo depois de escolher Arquivos | volta direto em Arquivos (padrão lembrado) e o aviso aparece de novo | |
| USB7 | Escolher **Teclado e touchpad** | abre o app; arrastar no quadro grande move o ponteiro do notebook, toque curto clica | |
| USB8 | Faixa "rolar" à direita, botões Esquerdo / Direito / Arrastar (segura o botão para arrastar janelas) | rola a página; menu do botão direito; arrastar janela com Arrastar ligado | |
| USB9 | ⌨ abre o teclado do tablet; digitar "Olá, ação! ç / ?" num editor do notebook | o texto sai igual no notebook (layout ABNT2); Esc/Tab/Enter/⌫ da barra funcionam | |
| USB10 | Botão ABNT2 ↔ US e Vel 1–5 | US para PC com teclado americano; a velocidade muda o quanto o ponteiro anda | |
| USB11 | Fechar o app (✕) com Arrastar ligado | nenhum botão ou tecla fica preso no notebook | |
| USB12 | Configurações → USB → "Internet do computador pelo cabo" (depois do comando do notebook abaixo), Wi-Fi desligado | o tablet navega pela internet do notebook; com o Wi-Fi de volta, o Wi-Fi tem prioridade | |
| USB13 | Desligar "Avisar ao conectar no computador" e religar o cabo | não pergunta: aplica o modo lembrado em silêncio | |
| USB14 | Opinião: os nomes e as descrições dos modos estão claros? | — | |

Comando do notebook para o USB12 (compartilhar a internet do notebook pelo perfil do cabo; é o Alan quem roda):
`nmcli connection modify brisa-cabo ipv4.method shared ipv4.addresses 192.168.7.1/30 && nmcli connection up brisa-cabo`
(voltar: `nmcli connection modify brisa-cabo ipv4.method manual`). Conhecido: no modo Arquivos não há rede pelo cabo (limite
de endpoints do A13); o Windows só reconhece o MTP e o console (o ECM precisa de driver).

## ★ Rodada ÚNICA 24/12 — build `20261224-0823` (kernel #4) — roteiro do Alan
Ordem sugerida (o detalhe de cada item está na seção citada acima):
1. **Tema clássico anos 90** — C98-1…C98-13 (seção "Tema clássico anos 90 — C98").
2. **Retrô 1.1** — RT11–RT17; **Sob Medida** — SM17–SM19 (seção "Rodada 24/12 — Retrô 1.1").
3. **Dois toques na tela inicial** — DT8–DT14 (Completa, Clássica, Retrô, Arquivos); **Configurações paradas** — CF1–CF2; **Monitor "Abrir no painel"** — MO30.
4. **Navegador Brisa 0.8** — NV1–NV14 e **navegador padrão** — NP1–NP6.
5. **Modos USB** — USB1–USB14 (Configurações → USB; internet do PC pelo cabo já liberada no notebook).
Testes automáticos no tablet com este build: casca-toque 10/10; USB 13/14 (U8 conhecido: acentos digitados pelo modo teclado saem como tecla morta — layout); internet pelo cabo OK (ping 12 ms, HTTP 200); Monitor 60/64 (M16, M23–M25 em análise, ver MO).
Conhecidos: QR — toque curto na aba Texto logo após rolar troca o modo; hora da seção Data e hora das Configurações pode virar com até 10 s de atraso.
