🇧🇷 Português · [🇺🇸 English](CHANGELOG.en.md)

# Histórico de versões

Formato inspirado no [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). As datas são de 2026. As versões
**estáveis** ficam nas [Releases](https://github.com/Brisa-OS/brisa-os/releases) (*Latest*); a **instável**
(`instavel`) é trocada a cada build. Detalhes de cada passo: [`docs/03-diagnostico-e-achados.md`](docs/03-diagnostico-e-achados.md)
e [`docs/09-estado-do-projeto.md`](docs/09-estado-do-projeto.md).

## [Instável] — a caminho da 0.8

- **4 interfaces** com tela de entrada e PIN opcional: Completa (padrão), Clássica (tema Win98 opcional), Sob Medida
  (blocos personalizáveis em C + XCB) e Retrô (IceWM).
- **Navegador Brisa 0.8:** um Firefox completo no servidor de casa, mostrado como página que rola; modo leitura,
  campo local, vídeo despachado para o decodificador do tablet.
- **Kernel pela rede** (`kexec`, sem cabo e sem FEL), com volta automática ao anterior.
- **Menu 3.0** com busca; sino de avisos e temperatura na barra; **Brisa Teclados** (completo, só letras e numérico);
  **retrato** pela cortina; **luz noturna**; **bloqueio com PIN** (desligado por padrão).
- **Brisa Senhas** (cofre KeePass `.kdbx` 4) com o botão 🔑 nos campos de senha dos apps.
- Apps novos na loja: Tempo, Rádio e podcasts, Notícias, Conversor, Livros (EPUB/CBZ), Código QR, Compartilhar,
  Contatos, Gravador, Notas, Tarefas, Brisa Monitor, Brisa YT, Brisa Impérios e jogos clássicos em motores livres.
- **Backup no NAS 3.0** (agenda, progresso, restaurar) e **Sobre 3.0** (testes de CPU, GPU e toque).
- **Vídeo pelo VPU** consertado: H.264 de 180p a 720p a 24 quadros/s com som.

## [0.7 beta] — 08/12 — interface nova, leve e robusta

- Vigia do Wi-Fi (reinicia só o módulo), X e tela inicial vigiados, núcleo de falha salvo (`salva-core`).
- **CPU em repouso de 8–10% para 3%** (processos criados em 30 s: de 162 para 28).
- Loja 3.0, tela inicial 3.0, menu 2.0, Configurações 2.0; apps Calendário e Relógio (alarmes).

## [0.6 beta] — 07/12 — energia e boot confiável

- Tela de carga com o tablet desligado, guarda da bateria (aviso em 5%, desliga em 3%), watchdog.
- Área de boot da NAND gravada em **blocos cheios** (a causa do "tablet morto") e `vigia-boot`.
- Emuladores e DOSBox com lista de jogos em toque; a loja passa a verificar bibliotecas e atalhos.

## [0.5 beta] — 29/11 — atualiza sozinha pela rede

- **Atualização A/B** na NAND, com seletor de boot e volta automática.
- Wi-Fi com várias redes, app Armazenamento, toque longo Copiar/Colar/Selecionar tudo, olho nas senhas, NAS (SMB) no
  Arquivos, pendrives.

## [0.4 beta] — 28/11 — roda da memória interna

- SPL, U-Boot e kernel na NAND; sistema e dados no UBI em **modo SLC** (patch de pares da NAND Hynix BTR); zram.
- O tablet liga sozinho, sem notebook e sem microSD.

## [0.3 beta] — 28/11 — base sólida

- GPU no Xorg (glamor sobre o lima), menu iniciar com categorias, alternador de apps, modo escuro, fonte global.
- Loja com bibliotecas compartilhadas e atualização automática; VPN Fortinet; backup no NAS; captura de tela.
- Teclado svkbd refeito (Shift visível, `?123`, Tab, Copiar/Colar, dock que encolhe o app, tecla presa).
- Copiar e colar em todo o sistema, instância única dos apps, sem processos zumbis.

## [0.2 beta] — 25/11

- Kernel **6.12.119 LTS** e as melhorias de interface portadas.

## [0.1 beta] — 25/11 — primeira versão estável

- CPU dinâmica até **1008 MHz** (correção dos divisores AXI/AHB), teclas de volume e Home, calibração de 9 pontos.
- 6 h 38 min de teste noturno sem travar.

## Alfas 0.1–0.6 — 23 a 27/11

- 0.1: Linux mainline pelo FEL, tela, touch GSL1680, Xorg + Matchbox.
- 0.2: fim dos travamentos (Wi-Fi conectando sozinho, cpufreq, eco no console USB).
- 0.3: Wi-Fi pela interface, NetSurf com HTTPS, hora pela internet + RTC.
- 0.4: microSD persistente, DRAM 384 MHz, lançador 2.0 com barra de status.
- 0.5: CPU até 1008 MHz.
- 0.6: vertente leve com GPU, loja de aplicativos, menu iniciar.
