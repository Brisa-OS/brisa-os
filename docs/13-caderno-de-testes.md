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
| TR16 | Tocar num campo da página (busca, e-mail, senha): a barra vira um **campo do tablet**; digitar rápido não perde letras; **Enviar** coloca o texto no campo; **Enter** do teclado coloca e confirma | |
| TR17 | Senha: aparece em bolinhas, o 👁 mostra/esconde; login na conta Google pela Tela Remota | |
| YT1 | Brisa YT: buscar (ex.: "receita de bolo"): 10 resultados com miniatura em poucos segundos; **Próxima ▶** traz mais 10, **◀ Anterior** volta | |
| YT2 | Tocar num vídeo: abre o Vídeos e toca com som (360p); tocar na barra de progresso pula; ✕ volta à lista | ✅ (Alan, 17/12: 21 min sem travar) |
| YT3 | "Canal ›" abre os vídeos do canal; ☆ Favoritar; o canal aparece na tela inicial (★) e pode ser removido | |
| YT4 | Qualidade: tocar em "360p" troca 180/240/360/480/720; testar 180p e 480p | |
| YT5 | Vídeo ao vivo (ex.: telejornal "AO VIVO") toca | |
| YT6 | Brisa YT 0.2 — dois toques: o 1º toque num vídeo/canal só marca (moldura azul), o 2º abre; rolar nunca abre | |
| YT7 | Busca → abas **Vídeos / Canais**; em Canais: foto, inscritos, ☆; tocar no canal (ex.: Nofaxu) mostra os vídeos dele | |
| YT8 | ⚙ Configurações: qualidade, ordem (Recentes, Mais vistos, Curtidos), Mostrar Shorts, Decodificar na CPU | |
| YT9 | Histórico: assistir um pedaço, voltar: barra vermelha na miniatura, "continuar"; ⏱ lista os assistidos; abrir de novo continua de onde parou | |
| YT10 | Conta: ⚙ → Entrar… → Abrir o login → logar na Tela Remota → fechar; em até 1 min ⚙ mostra "conectada" | |
| TR16b | Tela Remota: páginas sem anúncios nem avisos de cookies (uBlock com 32 listas) | |
| TR17 | Tela Remota 0.5: ⚙ abre as Configurações; com "Abrir o teclado sozinho" desligado (padrão) o teclado só abre no ⌨; o ⌨ num campo da página abre o campo local | |
| VN1 | Brisa VNC Servidor: Ligar mostra IP:5900 e uma senha; do notebook (Remmina/vncviewer) ver e controlar o tablet; Desligar | |
| VN2 | Brisa VNC (cliente): conectar no notebook ou outra máquina; tocar = clique, segurar = botão direito, ▲▼ rola, ⌨ digita, Ajustar/1:1 | |
