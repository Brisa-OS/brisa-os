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
| TH1 | Pôr um objeto no chão sem o "mouse travar" | Comprar uma planta, tocar no chão | |
| TH2 | Arrastar e tocar não dão zoom; zoom só com a pinça | Arrastar o mapa com 1 dedo; pinça com 2 | |
| TH3 | Cancelar a colocação | Com o objeto no cursor, tocar com 2 dedos ao mesmo tempo | |
| TH4 | O tempo anda dentro da partida (REV 4) | Pacientes chegam, o relógio avança | |
| DI1 | Controle acima do painel; botões do painel acessíveis | Jogar na cidade; tocar Personagem/Inventário | |
| HE1 | Iniciar um mapa sem o jogo fechar; música toca | Novo jogo, mapa pequeno | |
| AL1 | ✕ do alternador fecha um jogo aberto (sem travar a tela) | Com o TH aberto, segurar Home → ✕ no cartão; o TH pergunta "sair?" e fecha sozinho em ~1–6 s | |
Conhecido: no 1º início do TH o toque em "Próxima dica" às vezes não pega; o Heroes demora mais de 20 s na 1ª abertura.
