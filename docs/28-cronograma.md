# 28 — Ideias guardadas e cronograma (19/12/2026)

Pedido do Alan (19/12): listar todas as ideias guardadas, montar um cronograma com atividades paralelas, primeiro
**desenvolver as ideias novas**, depois **aperfeiçoar o que já existe**. Brisa YT considerado **concluído** (0.4, 18/12).

Regras que valem para o cronograma:
- **um build do sistema por vez** (mesmo `O=` do Buildroot); em paralelo: servidor, código, docs, compilação avulsa;
- etapas físicas (solda, módulo, medições com multímetro) são do Alan;
- gravar a NAND pelo cabo continua pedindo confirmação.

## 1. Todas as ideias guardadas

### A. Desenvolver (novas)
| # | Ideia | Origem | Situação | Documento |
|---|---|---|---|---|
| A1 | **Tela de entrada (login)**: escolher Leve/Mobile e idioma; **uma imagem só** com as duas interfaces | premissa 3; 15/12 | protótipo `package/login` (não integrado) | `docs/21` |
| A2 | **Teclados na loja** + escolha em Configurações → Teclado (o padrão vem no sistema) | Alan 18/12 | ideia | `docs/08` |
| A3 | **Girar a tela** (retrato/paisagem), botão na cortina ou em Configurações | Alan 16/12 e 18/12 | ideia | `docs/08` |
| A4 | **Brisa Monitor**: recursos do homelab, alertas de inatividade, Wake-on-LAN | Alan 16/12 | planejado; faltam as decisões do §9 | `docs/26` |
| A5 | **Kernel e DTB pela rede** com volta segura (hoje só pelo cabo) | roadmap | estudo + rascunhos | `docs/20` |
| A6 | **Categoria Diagnóstico**: Info do sistema (CPU/GPU/memória/tela/energia/rede), comandos úteis, testes de GPU, CPU e toque | Alan 27/11 | ideia | `docs/08` |
| A7 | **Controle virtual configurável**: joystick analógico, 2/4/6 botões, tamanho/posição, perfis por jogo, turbo | Alan 02/12 | estudo | `docs/17`, `docs/08` |
| A8 | **Jogos de DOS como apps** da loja (Prince of Persia, Commander Keen, Lemmings) | Alan 02/12 | ideia | `docs/08` |
| A9 | **Bluetooth** (fones, teclado, controle de jogo): adaptador USB no OTG primeiro; depois combo RTL8723BU interno | Alan 08/12 | estudo | `docs/18` |
| A10 | **Economia: cortar o painel LCD** no standby (hoje só o backlight) | 16/12 | ideia (achar o GPIO, medir corrente) | `docs/03` 16/12 |
| A11 | **Idiomas fases 4–5**: idioma do RetroArch/ScummVM, teclado com rótulos em inglês | 12/12 | fases 1–3 prontas | `docs/19` |
| A12 | **Tela Remota repensada** (pausada: digitar pela rede é ruim) + chave celular/computador | Alan 17–18/12 | pausada | `docs/24` |
| A13 | **Correção não linear das bordas do touch** (sai do teste de toque do A6) | roadmap | despriorizado | `docs/09` |
| A14 | **Modos de conexão USB** (como o Android): só carregar, rede pelo cabo (ECM/NCM; base pronta na frente de 23/12), passar arquivos (MTP com umtprd, ou armazenamento em massa de uma área do cartão), console, teclado/mouse do PC no tablet (ou o tablet como teclado/touchpad do PC, HID), tablet como 2ª tela do PC (VNC pelo cabo), internet do PC compartilhada; escolha num aviso ao conectar + Configurações → USB; trocar ao vivo pelo configfs/libcomposite | Alan 23/12 | **alfa 0.1 (24/12)**: `usb-modo` carga/arquivos (MTP)/rede/hid, aviso ao conectar, Configurações → USB, app Teclado e touchpad; MTP aguarda o kernel #4 (patch 0006); 2ª tela e teclado do PC no tablet ficam para depois | `docs/03` 24/12, caderno USB1–USB14 |

### B. Aperfeiçoar (o que já existe)
| # | Item | Situação |
|---|---|---|
| B1 | **Rumo à 1.0**: acompanhar `vigia-boot.log` e `bateria.csv` (calibrar 0–100%); testes pendentes Ponte D2–D5/D7, G2, G11–G13, H2–H7, pendrive (cabo OTG) | em aberto desde 07/12 |
| B2 | **Revisão app por app** (Ferramentas de rede, Sobre, Planilha, Tocador, Galeria, VPN, Arquivos…) | pedido de 28/11 |
| B3 | **Brisa VNC cliente** (VN2) | aguarda teste |
| B4 | Som dos emuladores (latência, taxa, vsync) | baixa prioridade |
| B5 | Galeria com escala pela GPU | despriorizado |
| B6 | Câmera | **estacionada** (defeito do lado da placa) |

## 2. Cronograma revisto (Alan, 19/12 manhã): desenvolvimento em paralelo, sem ociosidade

Decisões do Alan: **A5 é a prioridade** (kernel sem cabo); A2, A3 e A4 começam já; A6 e A10 entram em paralelo;
A1 fica para depois; os outros (A7–A9, A11–A13, B*) depois destes. **Brisa Monitor independente de servidor** (o
tablet monitora direto). Autonomia total para desenvolver.

| Frente | Item | Quem | Estado (19/12) |
|---|---|---|---|
| 1 | **A5** kernel/DTB pela rede com volta segura | frente paralela | em desenvolvimento; 1 gravação pelo cabo com o Alan no fim |
| 2 | **A2** Brisa Teclados (completo, numérico, só letras) + seletor em Configurações | sessão principal | ✅ aprovado 19/12 (ajustes depois) |
| 3 | **A3** girar a tela (`gira-tela`, matriz do toque, Configurações → Tela) | frente paralela | ✅ aprovado 19/12 (interface em retrato a melhorar) |
| 4 | **A4** Brisa Monitor no tablet (ping/portas/HTTP/SSH, WOL, alertas) | frente paralela | ✅ 0.1 aprovado 19/12 |
| 4 | **A6** Info do sistema (Diagnóstico) | mesma frente do A4 | ✅ concluído (Sobre 2.0) |
| 4 | **A10** painel LCD no standby: achar o GPIO, plano de medição | mesma frente do A4 | estudo |
| 1 | **A5** — T1 ✅ 19/12: kernel #2 entrou pela rede, sem cabo | — | concluído |
| 5 | **A7** Controle virtual 3.1 (joystick flutuante, canhoto, vazado, turbo, atalhos) | frente paralela | no tablet; testes CV1–CV8 |
| 6 | **A8** jogos de DOS como apps (Keen 1, Duke 1, Cosmo) + **A11** idiomas fases 4–5 | frente paralela | no tablet; testes DJ1–DJ5, ID1–ID3 |
| 7 | **A13** bordas do touch (Teste de toque 2.0 + correção no driver + trava do aperto) | — | ✅ aprovado 19/12 |
| 8 | **Interface em retrato** (rodadas 1 e 2) | — | ✅ aprovado 19/12 |
| 9 | **A12** Tela Remota repensada (estudo + chave celular/computador) | — | ✅ chave aprovada (TR26); fases R1→R4 aguardam decisão do Alan |
| — | Depois: A9 (adaptador BT), A10 (medições do Alan), ajustes do teclado (lista do Alan), B1–B6; A1 por último | — | — |

**Testes (Alan, 19/12):** no fim da rodada, um caderno único (`docs/13`) e testes melhoria por melhoria; depois, ajustes pontuais por app.

Regras das frentes: build só com `flock ~/build/ainol-a13/build.lock scripts/03-build-linux.sh` (um por vez); só a
sessão principal atualiza o tablet (`scripts/18`); NAND pelo cabo só com o Alan.

## 2b. Cronograma original (19/12, antes da revisão)

Três frentes paralelas: **Tablet** (builds, uma de cada vez), **Servidor/homelab** (não disputa o build) e
**Alan** (decisões, etapas físicas e testes).

| Período | Frente Tablet (build) | Frente Servidor / código em paralelo | Frente Alan |
|---|---|---|---|
| **19–20/12** | **A1** tela de entrada + imagem única (integrar o protótipo, boot pela escolha, idioma) | **A4** Brisa Monitor fase 0–1: coletor em contêiner no SERVIDOR-CASA (sem porta nova até a decisão) | decisões do Monitor (`docs/26` §9) e inventário das máquinas; testar A1 |
| **21–22/12** | **A2** teclados na loja (2–3 modelos: "simples", "numérico grande", "completo") + seletor em Configurações | **A6** app Info do sistema (código e prévia PNG, sem build) | escolher os modelos de teclado; comprar adaptador Bluetooth USB (A9) |
| **23–24/12** | **A3** girar a tela (xrandr + matriz do toque + apps em 480×800) | **A4** painel do Monitor no tablet (app) + Wake-on-LAN | testar A2/A3; medir corrente do painel (A10) |
| **26–28/12** | **A6** categoria Diagnóstico (Info do sistema, testes de GPU/CPU/toque) | **A4** alertas (inatividade, disco, temperatura) | testar A4 e A6 |
| **29–31/12** | **A7** controle virtual configurável + **A8** jogos de DOS como apps | **A5** kernel pela rede: preparar e testar pela RAM (FEL) | testar A7/A8; confirmar a gravação do boot (A5) |
| **02–03/01** | **A5** kernel/DTB pela rede (gravação do boot pelo cabo, com o Alan) | **A9** Bluetooth: BlueZ + bluez-alsa + HID (com o adaptador) | plugar o adaptador; testar fone/controle |
| **05–06/01** | **A11** idiomas fases 4–5; **A10** painel LCD (se o GPIO aparecer) | **A12** Tela Remota: proposta nova (estudo) | decidir o rumo da Tela Remota |
| **07–10/01** | **Aperfeiçoar:** B1 (rumo à 1.0), B2 (revisão app por app), B3, A13 | GitHub, docs, releases | rodada de testes da **BETA 0.8** → caminho da **1.0** |

Entre um item e outro: **diário (`docs/03`), caderno (`docs/13`), CLAUDE.md e GitHub** a cada resultado.

## 3. Decisões que destravam o cronograma
1. **Brisa Monitor** (A4): as perguntas do §9 do `docs/26` (quais máquinas, quais alertas, onde mostrar, WOL).
2. **Teclados** (A2): quais modelos (sugestão: simples só letras grandes; numérico grande; completo atual).
3. **Ordem**: confirmar A1 → A2 → A3 como primeiros (ou trocar).

### Frentes de jogos (19/12, noite — Alan)
| Jogo | Motor livre | Dados (NAS do Alan, só leitura; nunca no projeto/GitHub) | Estado |
|---|---|---|---|
| Theme Hospital | CorsixTH | `Jogos/3. MS-Dos/…/Theme Hospital (1997)…(F).zip` | em desenvolvimento |
| Diablo 1 | DevilutionX | `Jogos/2. Mac OS/Diablo/` (CD do Mac; alternativa: shareware) | em desenvolvimento |
| Heroes 3 | VCMI (sem launcher Qt) | `Jogos/2. Mac OS/Heroes…III/` e `Jogos/1. Windows/9. Heroes…/` (HD) | em desenvolvimento |
| Dune II | OpenDUNE | `Jogos/3. MS-Dos/DOScollection/Dune II … (1993)(Avalon Interactive).zip` (US 1.07; preparado no notebook) | ✅ na loja (opendune 5b3905d5-1, 0,3 MB); falta testar no tablet (D2) |
| Seven Kingdoms | 7kaa (código e dados livres) | não precisa (vem no pacote) | ✅ na loja (seven-kingdoms 2.15.5-1, 43 MB); falta testar no tablet (SK) |
| StarCraft | Stratagus + Stargus (scripts livres; patch "segurar = botão direito") | `Jogos/1. Windows/6. StarCraft/Starcraft.zip` (STARDAT.MPQ + StarCraft.mpq; convertidos no notebook com o startool, ~130 MB) | em desenvolvimento (build) — partidas avulsas; campanha com falhas |
| Freeciv | Freeciv 3.2.7 (cliente SDL2 + servidor local; código e dados livres) | não precisa (vem no pacote) | em desenvolvimento (build) |
| RollerCoaster Tycoon 2 | OpenRCT2 | não há no NAS (Steam do Alan) | experimento futuro, provavelmente pesado |
| Age of Empires | — | — | inviável (sem motor livre jogável leve) |

### Brisa Impérios (20/12) — `docs/29`
RTS histórico original, arte do 0 A.D. (CC BY-SA) renderizada em 2D. Fase 0 (linha de arte) → 1 (protótipo) → 2 (jogo mínimo) → 3 (v1 na loja). Proposta: servidor próprio (VM no Proxmox) para arte e builds. Decidido (20/12): nome Brisa Impérios, GPL-3, Atenienses e Romanos, sem multijogador na v1; servidor = SERVIDOR-CASA. **Fase 0 ✅** (arte 67/67). **Fase 1 ✅ 20/12** (protótipo no tablet de /tmp: simulação 31/31, toque 24/24, 41–62 q/s, RSS 16 MB; §14). Próximo: Fase 2 (jogo mínimo: 4 recursos, 2 eras, 6 unidades, 8 prédios, romanos).

### Ideia guardada (Alan, 20/12): Quake
- Motor livre (código GPL desde 1999). Caminhos: (a) **núcleo TyrQuake do RetroArch** (já temos RetroArch + overlays de toque; renderização por software, leve), (b) TyrQuake/QuakeSpasm nativo com SDL2 (QuakeSpasm exige OpenGL de PC; no Mali-400 só com port GLES2).
- Dados: o **episódio shareware** (`pak0.pak`) pode ser distribuído livremente → dá para pôr na loja; o jogo completo (`pak1.pak`) vem da GOG/Steam (Quake da id Software) e segue a regra dos jogos com dados originais (brisa-jogos, LEIA-ME passo a passo). Alternativa livre: **LibreQuake** (dados BSD).
- Expectativa no A13: o Quake rodava em Pentium 75–100 em software a 320×200; o Cortex-A8 de 1 GHz deve dar ~20–30 q/s em 320×240/400×240. Controle: controle virtual (2 analógicos ou analógico + mira por arrasto).
- Com teste automático desde o início (diretriz de 20/12).

## C. Ferramentas básicas do dia a dia que ainda faltam (lista de 21/12, a pedido do Alan)
Já temos: calculadora, calendário, relógio (alarmes/cronômetro), editor, planilha, PDF, imagens, música, vídeos, YT, câmera
(sensor mudo), navegadores, e-mail, SSH/VNC/RDP/VPN, Arquivos (NAS/pendrive), backup, Monitor. Faltam (peso = leveza):

| # | Ferramenta | Para quê | Como (leve) | Prioridade |
|---|---|---|---|---|
| C1 | **Notas rápidas** | anotar na hora, lista de notas com busca, salva sozinho | app nativo (cairo), arquivos .txt em `/root/Notas`, cópia no NAS pelo backup | alta |
| C2 | **Tarefas / lista de compras** | checklist com ✓ grande, várias listas | app nativo, formato todo.txt (abre em qualquer editor) | alta |
| C3 | **Previsão do tempo** | hoje + 5 dias, na tela inicial também | servidor busca (Open-Meteo, sem chave), tablet só lê JSON | alta |
| C4 | **Compartilhar (celular ↔ tablet)** | mandar foto/arquivo do celular sem cabo | mini servidor web no tablet com código de 6 dígitos na tela, só na rede local, liga/desliga | alta |
| C5 | **Leitor de e-books (EPUB/CBZ)** | ler livros e quadrinhos em tela cheia, lembra a página | MuPDF já abre EPUB/CBZ: atalho + tela cheia + "continuar de onde parei" | alta |
| C6 | **Gravador de voz** | lembretes falados, reunião | `arecord` + app nativo (gravar/parar/ouvir/apagar), Opus/OGG | média |
| C7 | **Bloqueio de tela com PIN** | tablet esquecido na mesa | teclado numérico grande ao acordar do standby; PIN só como hash | média |
| C8 | **Luz noturna / brilho por horário** | ler à noite sem cansar a vista | gamma do X (xrandr) + brilho, agenda em Configurações | média |
| C9 | **Rádio e podcasts** | ouvir rádio online e podcasts | mpv/mpg123 já existem: lista de rádios + RSS de podcasts (servidor baixa e converte) | média |
| C10 | **Notícias (RSS)** | manchetes leves sem abrir o navegador | servidor junta os feeds, tablet mostra títulos/resumo em texto | média |
| C11 | **Conversor de unidades e moedas** | medidas, câmbio do dia | app nativo; câmbio pelo servidor (cache diário) | baixa |
| C12 | **Gerador de QR code** | passar Wi-Fi/link/texto para o celular | libqrencode (pequena) + app nativo; leitura de QR só quando a câmera funcionar | baixa |
| C13 | **Histórico da área de transferência** | colar algo copiado antes | estender o `area-transf` (últimos 10, toque longo → escolher) | baixa |
| C14 | **Central de avisos** | ver alarmes, bateria, backups e alertas do Monitor num lugar só | arquivo de eventos + lista na cortina/barra | baixa |
| C15 | **Contatos** | telefones/e-mails à mão | vCard local (abre no e-mail), sync CardDAV opcional se houver servidor | baixa |
| C16 | **Cofre de senhas + gerador (Brisa Senhas)** | guardar e gerar senhas, integrado ao sistema (campos de senha oferecem "gerar" e "preencher") | cofre KeePass `.kdbx` (compatível com KeePassXC/celular), cifrado; senha-mestra **nunca gravada**, cofre fecha sozinho (tempo/standby); cópia cifrada no NAS pelo backup | **aprovado pelo Alan (21/12)** |

**Decisão do Alan (21/12):** todas as ideias C1–C16 aprovadas, inclusive o cofre e gerador de senhas integrado ao sistema.
Exceção consciente à premissa "senha nunca gravada": senhas ficam **só dentro do cofre cifrado**; a senha-mestra nunca é gravada,
e nenhum app grava senha fora do cofre. Ordem proposta: C1 Notas → C2 Tarefas → C16 Senhas → C5 Livros → C4 Compartilhar → C3 Tempo
→ C7 PIN → C8 Luz noturna → C6 Gravador → C9/C10 Rádio/Notícias → C11–C15. Cada uma com teste automático (≥ 90%) antes do caderno.

**Noite de 21→22/12 (Alan: "compilar todos os apps da lista, nem que fiquem alpha 0.1, sem a minha intervenção; depois modernizar a
Loja com ícones menores e busca; todos com testes automatizados"):** frentes em paralelo —
(1) C1 Notas, C2 Tarefas, C16 Senhas; (2) C5 Livros, C4 Compartilhar, C12 QR, C13 histórico do copiar/colar; (3) serviço brisa-info
(porta 8099) + C3 Tempo, C9 Rádio/podcasts, C10 Notícias, C11 Conversor; (4) C6 Gravador, C7 PIN (desligado por padrão), C8 Luz
noturna, C14 Avisos, C15 Contatos; (5) Loja 4.0 (busca, ícones menores, Novidades, Instalados/Atualizações); seguem também
Impérios 0.6, Freeciv e StarCraft. Publicação autorizada na loja; cada app com teste automático (PC + tablet, ≥ 90%).

**22/12 (tarde) — Alan: "pode fazer tudo o que estiver no caderno"; Menu iniciar 3.0 com busca; ideia de 3 interfaces.**
Frentes: Monitor 2.0 (WoL, painel, edição, reconhecer); sistema (volume lembrado, temperatura e avisos na barra, alternador GL,
acentos Latin-1, loja 0 KB/.versao/lojactl leve, Copiados C7); Menu iniciar 3.0; apps alfa→beta (Senhas nos campos de senha,
Gravador, Freeciv, Brisa Info, Livros); estudo das 3 interfaces (`docs/34`: Simples = linha da 0.6, Completa = atual, Nova =
do zero, leve e personalizável; medir e avaliar o "assembly"). Depois: Backup repaginado, A6 Diagnóstico, A10 LCD no standby,
retrato, Teclados (aguarda o Alan dizer os ajustes).

**22/12 — Alan aprovou as 4 interfaces** (Clássica, Completa = padrão, Sob Medida, Retrô/IceWM estilo JLime); frente F0–F2 + Retrô iniciada (`docs/34`).

**22/12 — Alan:** a interface também se escolhe na **tela do PIN**. Com PIN configurado, ela vira a tela de login com o seletor de
interface, aplicado depois do PIN certo. Sem PIN, o tablet abre direto na interface salva. Configurações continua tendo a opção.
**22/12 (ajuste) — Tela de entrada:** chave própria em Configurações, que trabalha junto com o PIN. Aparece se a tela de entrada OU o
PIN estiverem ligados; com os dois desligados, entra direto. Mostra o seletor de interface; com PIN, aplica só depois do PIN certo; sem PIN, botão Entrar.
