# Pendências e lista de trabalho

> **Situação em 28/11 (noite): 🏷️ BETA 0.4 — o tablet roda da memória interna, sem notebook e sem SD** (`docs/11`).
> Próximos: app Armazenamento, toque longo copiar/colar (Wi-Fi com várias redes ✅ e atualização pela rede ✅, 29/11).
>
> **Situação anterior (28/11, fim da tarde):**
> - **BETA 0.3 congelada** (`releases/beta-0.3/`) depois dos testes do Alan; a correção do "i" repetindo (patch 0010 + `xset r off`) entrou nela. Zumbis: 0.
> - Aprovados pelo Alan:
>   - backup no NAS;
>   - captura de tela;
>   - teclado novo;
>   - terminal encaixado com o teclado.
> - VPN: a falha era de um AD da infraestrutura, não do tablet.
> - **A testar no boot:**
>   - teclado (faixa de baixo com "tecla presa", Tab, tela Term, Copiar/Colar, repetição só em ⌫/Del/setas);
>   - barra de rolagem do terminal;
>   - Navegador sem faixa vazia e com páginas não UTF-8;
>   - copiar e colar;
>   - instância única;
>   - ausência de zumbis.
> - **Pendentes:**
>   - **App "Armazenamento"** (pedido do Alan, 28/11): espaço da NAND interna (volumes `sistema` e `dados`, UBI em
>     SLC, blocos ruins/saúde), do microSD (`/mnt/cartao`, swap), de pendrives e do NAS; quanto cada app da
>     loja ocupa; zram/swap e RAM. App nativo (C + cairo), categoria Diagnóstico ou Utilitários;
>   - ~~Wi-Fi com várias redes salvas~~ ✅ feito em 29/11 (`wifi-redes` + Configurações);
>   - ~~Atualização do sistema pela rede~~ ✅ 29/11 (A/B com seletor; atualizar e reverter aprovados pelo Alan);
>   - atualização do **kernel** pela rede (hoje só pelo cabo; randomizador Linux × U-Boot);
>   - PDF com `unico` (receita corrigida, vai no próximo build);
>   - ~~menu de toque longo com Copiar/Colar~~ ✅ 29/11: campos dos nossos apps (`est_mt_*`) + menu universal do sistema (`toque-longo` 2.0); menu universal em teste pelo Alan;
>   - ~~NAS no Arquivos~~ ✅ 29/11 (SMB, `nas` + formulário no Arquivos; regra 445 no FortiGate feita pelo Alan);
>   - ~~App Armazenamento~~ ✅ 29/11 (aprovado);
>   - olho 👁 nos campos de senha ✅ 29/11;
>   - **pendrive pelo OTG: não testado** (o Alan vai montar um cabo OTG);
>   - **frente atual (29/11): revisão dos apps (o Alan anota) + ampliar a loja**: lote 1 (Buildroot) e lote 2
>     (RetroArch, ScummVM, DOSBox, Freedoom...), ver `docs/12-catalogo-de-apps.md`; lote 3 descartado (VLC etc.);
>   - navegação via homelab;
>   - revisão app por app;
>   - GitHub;
>   - mobile/login;
>   - NAND.
> - Vídeo pelo VPU: despriorizado.


O que a sessão Matchbox (BETA 0.2) tinha e ainda falta na sessão Weston. Cada item está
marcado como **CORRIGIR** (já tem caminho), **DECISÃO** (o Alan escolhe) ou **VERIFICAR** (pode
já funcionar; confirmar no teste).

## Projetos grandes (Alan, 16/12)

Câmera: **estacionada** (16/12, 4 módulos mudos; `docs/25`). Menu do Power (segurar 1,5 s → Desligar/Reiniciar/Cancelar): ✅ aprovado 16/12.


| Projeto | Situação | Próximo passo | Documento |
|---|---|---|---|
| **Brisa Tela Remota** (navegação pesada cliente-servidor) | 0.5 (18/12): VPU, extensão, campo local, ⚙ (teclado só no ⌨), uBlock 32 listas. **Pausada** (Alan, 17/12: digitar pela rede é ruim; repensar o app) | repensar; serve de navegador do login do Brisa YT | `projetos/brisa-tela/docs/roteiro.md`, `docs/24` |
| **Brisa YT** (YouTube pelo servidor) | 0.3 (18/12): busca, canais, favoritos, histórico, Configurações, Novidades/Meus canais da conta; YT1–YT5 ✅ | Alan: login pelo VNC do notebook (`scripts/vnc-servidor.sh`) e testes YT6–YT10; depois SponsorBlock (pular patrocínios) | `projetos/brisa-yt`, `docs/27` |
| **Brisa VNC** (cliente de toque + servidor x11vnc) | 0.1 (18/12) na loja | teste do Alan (VN1–VN2) | `projetos/brisa-vnc` |
| **Rotação da tela** (botão para mudar a orientação retrato/paisagem) | **feito 19/12 (A3), aguarda teste**: `gira-tela` + Configurações → Tela → Orientação; falta conferir o toque em retrato e o teclado (svkbd 800x230 fixo) | levantar: `xrandr -o` no X (fbdev/modesetting do sun4i), rotação do toque (matriz do libinput/evdev + calibração), lançador/menu/teclado em 480x800; botão na cortina ou em Configurações | — |
| Economia: cortar o **painel LCD** no standby (hoje só o backlight) | ideia (16/12): um GPIO livre apaga/pisca o painel na varredura da câmera | medir a corrente da bateria (AXP) por pino, sem carregador; declarar o pino como alimentação do painel no DTS | `docs/03` 16/12 |
| **Brisa Monitor** (recursos + alertas de inatividade + Wake-on-LAN do homelab) | **planejado** (arquitetura, métodos nativos por SO, WOL, alertas, portas, fases) | Alan: decisões do §9 e inventário das máquinas (fase 0) | `docs/26-monitor-de-recursos.md` |

## Melhorias futuras (Alan, 18/12)

| Pedido | Ideia |
|---|---|
| **Teclados na loja** | O sistema vem com o teclado padrão (svkbd); a loja oferece outros modelos (mais leve, mais simples, numérico grande…). Em Configurações → Teclado, se houver mais de um instalado, escolher qual fica ativo (o comando `teclado mostrar/esconder` passa a chamar o escolhido). |
| **Girar a tela (retrato/paisagem)** | Modo retrato 480×800 e paisagem 800×480: `xrandr --rotate` + matriz do touch (libinput/calibração) + apps que usam tamanho fixo; opção em Configurações → Tela. Estudar o custo no glamor/lima. |
| **Brisa YT independente da Tela Remota** | Hoje o brisa-yt passa pela porta 8095 da Tela (proxy `/yt/`), está na rede do contêiner dela e lê os cookies do Firefox dela. Plano: porta própria (8097, regra no FortiGate), rede própria e login próprio (contêiner de login só quando pedido, com VNC pelo notebook). |
| **Tela Remota: versão celular** | Feito 18/12 (user-agent de Firefox Android por padrão). Futuro: chave em Configurações para alternar celular/computador. |

## A. Funções que eram do `lancador` (no Weston ele não roda)

| # | Item | Situação | Plano |
|---|---|---|---|
| A1 | Botões físicos volume + / − | CORRIGIR | serviço que lê o /dev/input direto (vale nas duas sessões) |
| A2 | Botão Home (de cima): fecha tudo e volta ao início | CORRIGIR | mesmo serviço; o `inicio` também precisa fechar as janelas do Weston |
| A3 | Barra de status: hora/data, CPU, RAM, Wi-Fi, bateria/carregando, aviso de volume | CORRIGIR | widget no canto direito do painel; **+ GPU** (pedido novo) |
| A4 | Painel rápido de brilho e volume ao tocar na barra | CORRIGIR | abre a partir do widget A3 |
| A5 | Brilho salvo no SD volta no boot | CORRIGIR | passa para o S05cartao (hoje quem restaura é o lancador) |
| A6 | Papel de parede (`/root/.fundo`, "Definir como fundo" no visualizador) | CORRIGIR | `background-image` do weston.ini, gerado no boot |

## B. Botões flutuantes e entrada

| # | Item | Situação | Plano / pergunta |
|---|---|---|---|
| B1 | Botões flutuantes Wi-Fi / Teclado / Mouse (`botoes-tela`) | DECISÃO | levar para o painel ou para o menu? (no Weston, uma janela flutuante não fica sempre por cima) |
| B2 | Teclado virtual para apps X (svkbd) | DECISÃO | o `weston-keyboard` só aparece em apps Wayland. Opções: botão "Teclado" chamando o svkbd pelo Xwayland, ou só o teclado do Weston |
| B3 | Modo "clique direito" (`botao-direito`, usa xinput) | DECISÃO | já estava na lista para repensar; no Weston o xinput não vale. Opção: segurar o dedo = clique direito |
| B4 | Calibração do toque (`calibra-toque`, app X) | VERIFICAR / DECISÃO | no Xwayland as coordenadas já chegam calibradas, então recalibrar lá distorce. Opções: rodar a calibração só no Matchbox, ou usar o `weston-touch-calibrator` |
| B5 | Standby da tela (30 s sem toque apaga, Power acende) | VERIFICAR | é independente do X (lê o /dev/input); deve funcionar |
| B6 | Copiar/Colar/Selecionar 2.0 (`brisa-texto`, 19/12) | PRONTO, A TESTAR | um daemon no lugar de `area-transf` + `toque-longo`; barra comum no `estacao.h`; testes CP1–CP12 no `docs/13`; vai para o tablet na instalação única do fim da rodada. No Weston: o gesto depende do XTest/XFixes (só apps X) |

## C. Janelas (Matchbox era "tudo maximizado, barra de título grande")

| # | Item | Situação | Plano / pergunta |
|---|---|---|---|
| C1 | Barra de título 33 px com ✕ de 44 px (tema Estacao) | CORRIGIR | as decorações do Weston para apps X são pequenas e difíceis de acertar no toque |
| C2 | Apps abrindo maximizados | DECISÃO | no Weston as janelas abrem no tamanho natural e flutuam. Maximizar tudo (como no Matchbox) ou deixar livre? |
| C3 | Diálogos fixos (arrastar com o toque travava o X, 24/11) | VERIFICAR | no Weston o arrasto é do compositor; confirmar que não trava |

## D. Apps da interface que usam posição fixa na tela

| # | Item | Situação | Plano |
|---|---|---|---|
| D1 | Barra de controle da Música (⏮⏯⏭⏹✕ em 498,364) | VERIFICAR | depende do `botoes-tela`; no Weston a posição pode ser ignorada |
| D2 | Menu do visualizador de imagens (`imagens-menu`) | VERIFICAR | idem |
| D3 | Estresse (xterm + stress-ng + x11perf) | VERIFICAR | deve abrir pelo Xwayland |

## E. Loja / menu

| # | Item | Situação |
|---|---|---|
| E1 | Testar instalar/remover pela Loja e o app aparecendo no menu | VERIFICAR (próximo teste) |
| E2 | Espelho da loja no GitHub | CORRIGIR (depois) |
| E3 | Calculadora (xcalc) é feia/pequena | DECISÃO: trocar? |

- [x] **Loja 3.0 (08/12):** botão "Atualizar tudo" (`lojactl atualizar-todos`), categoria "Atualizações" e visual
  repaginado. **Aprovada pelo Alan** ("ficou perfeita, vamos manter").
- [ ] **Repaginada geral + CPU em repouso (08/12, tarde):** lançador 3.0 (relógio, dock, aviso de atualizações), menu 2.0,
  Configurações 2.0 (cartões, rolagem); vigia-wifi sem processos a cada segundo, S02cpufreq, barra só quando muda.
  **Falta:** teste do Alan e medir a CPU em repouso de novo (antes: ~8%, 162 processos/30 s).
- [ ] **Calendário (08/12):** app da loja (Escritório) + relógio da tela inicial/barra abre o app. **Falta:** teste do Alan
- [ ] **Relógio (08/12):** app da loja (Utilitários): alarmes com serviço `despertador`, cronômetro, temporizador, lembretes do Calendário; hora da tela inicial → Relógio, data → Calendário, pílula do próximo alarme; Calendário REV 2 mostra os alarmes do dia. **Falta:** teste do Alan (alarme com a tela apagada, soneca, volume, lembrete)
  (instalar pela loja, tocar no relógio, criar/remover compromisso com o teclado, feriados).

## Por último (pedido do Alan)

- **Tela de login / escolha da interface** (Weston, Matchbox, Fluxbox, Openbox) na versão final,
  no lugar do `sessao=` do cmdline.

## Resultado do teste de 27/11 (Alan)

- ✅ Loja: instalar e remover funcionando; app aparece no menu. ✅ Standby funcionando (B5).
- ❌ Interface do Weston (desktop-shell) "de computador": botões de fechar/minimizar pequenos e próximos, minimizados somem (não há lista de apps abertos), **arrastar janela não funciona**.
- **Decidido:** janelas **sempre em tela cheia** (C2).
- **Novo — alternador de apps no botão voltar/Home:** tela com cartões dos apps abertos → tocar = volta para a frente; ✕ = fecha aquele; "Fechar todos".
- **Novo — app de Configurações** centralizando tudo: tempo de standby, papel de parede, modo escuro, Wi-Fi, brilho/volume, calibração do toque, sessão padrão etc.
- **Novo (depois) — modernizar a barra de música** mantendo os botões grandes (aprovados).
- **Decisão de rumo pendente:** (A) voltar ao Matchbox como principal + menu iniciar + alternador (recomendado: tela cheia, barra de título grande, status/botões físicos já prontos; EWMH facilita o alternador) ou (B) Weston kiosk-shell refazendo status/teclas/alternador.

## Decisão de rumo (Alan, 27/11) — caminho A

- **Principal = Xorg + Matchbox COM GPU** (glamor sobre o lima). Weston fica como 2ª opção.
- Ordem: (1) GPU no Matchbox funcionando → (2) menu iniciar com categorias no Matchbox, tela inicial **limpa só com ícones essenciais** (ex.: gerenciador de arquivos) → (3) alternador de apps no botão voltar → (4) app de Configurações.
- **Gerenciador de arquivos gráfico** no lugar do MC (leve e touch) — depois da GPU.
- Implementação da GPU: `10-ainol.conf` com `AccelMethod glamor` + DRI3; Mesa com OpenGL GLX (exigência do Buildroot para o glamor); cmdline `gpu=0` (sem aceleração) e `prof=24` (24 bits) para testar sem recompilar; mesa-demos (glxinfo/glxgears/es2gears) para medir.

## Futuro (Alan, 27/11)

- **Rodar o sistema da memória interna do tablet** em vez do microSD + FEL: mais desempenho e dispensa o cartão. Atenção: no A13 o armazenamento interno costuma ser **NAND MLC** (não eMMC), e o suporte a NAND MLC no kernel mainline é limitado (UBI/MTD) → estudar antes (identificar o chip, testar sem apagar o Android/backup). Gravar na NAND exige confirmação do Alan (CLAUDE.md).

## Categoria "Diagnóstico" no menu (Alan, 27/11)

Já na próxima imagem: categoria **Diagnóstico** no menu iniciar com Monitor (htop), Estresse e Calibrar toque.
A fazer (apps leves, tela cheia, para toque):
- **Info do sistema** (estilo CPU-Z/GPU-Z), com abas:
  - **CPU:** modelo, frequência atual/min/máx, governor, OPPs/tensões, carga;
  - **GPU:** lima, renderer GL/GLES, frequência (devfreq), memória CMA;
  - **Memória:** RAM/swap/CMA;
  - **Tela:** resolução, DPI, profundidade, glamor ligado?;
  - **Energia:** AXP209, bateria, tensão/corrente, carregando;
  - **Armazenamento:** SD, partições, uso;
  - **Rede:** Wi-Fi, sinal, IP, MAC;
  - **Sistema:** kernel, versão da imagem, uptime.
- **Visualizador de comandos úteis** em formato de app (cpuinfo, meminfo, dmesg, lsusb, i2cdetect, iw, df, interrupções) — botões que mostram a saída rolável.
- **Teste de GPU** (glxgears/es2gears com FPS na tela, comparando gpu=0 e glamor).
- **Teste de CPU** (benchmark curto + frequência/tensão em tempo real).
- **Teste de toque** (desenhar com o dedo, multitoque, mapa de precisão nas bordas — base para a correção não linear).
- Calibrador do toque (já existe) fica nesta categoria.

## RAM: rootfs inteiro na memória (27/11)

- O initramfs descompactado ocupa ~150 MB dos 463 MB e estourou a RAM no boot (ver diário 27/11 18h). Correção imediata: `cma=48M`.
- **Prioridade alta (leveza):** rodar o rootfs do **microSD** (squashfs somente-leitura + overlay em RAM, ou ext4) em vez de tudo em RAM → libera ~150 MB. Combina com "boot pelo SD sem FEL" e, no futuro, com a NAND.
- Também: tirar da imagem o que é só de teste (mesa-demos, stress-ng/x11perf/memtester podem virar pacotes da loja; categoria Diagnóstico).

## Duas vertentes (Alan, 27/11)

Por falta de RAM, o Weston saiu da imagem principal. **Vertente leve** (atual, padrão): Xorg + Matchbox + GPU. **Vertente mobile**: com o Weston (`VERTENTE=mobile`). Mesmo build; o 03 tira da imagem leve o que só o Weston usa. Unificar depois (provavelmente quando o rootfs sair da RAM para o SD). Próxima ALFA = vertente leve com GPU.

## ALFA 0.6 testada (27/11) e proposta de ALFA 0.7

- ✅ GPU no Matchbox: "ficou bem fluido" (Alan). ❌ Painel de brilho/volume não abre ao tocar na barra (era ok na BETA 0.2; suspeita: 24 bits/glamor ou toque na borda superior com a calibração nova).
- Proposta ALFA 0.7 ("interface completa"): (1) corrigir painel de brilho; (2) botão ⊞ do menu iniciar na barra do Matchbox; (3) tela inicial limpa (Navegador, Arquivos, Loja, Configurações); (4) alternador de apps no Home; (5) app Configurações (brilho, volume, standby, fundo, modo escuro, Wi-Fi, calibração, data/hora, sobre); (6) botões flutuantes → barra/Configurações; (7) clique direito = segurar o dedo; (8) gerenciador de arquivos gráfico (próprio ou PCManFM — decisão); (9) Diagnóstico (info estilo CPU-Z/GPU-Z, comandos, testes); (10) calculadora própria.
- Versão seguinte: boot pelo SD sem FEL; rootfs do SD (libera ~150 MB de RAM, reunifica vertentes); ferramentas de teste → loja; espelho GitHub.

## Enxugar a imagem / mover apps para a loja (levantamento 27/11, imagem leve = 135 MB de arquivos)

Apps instalados pela loja ficam no SD (links) → **não ocupam RAM**. Candidatos (tamanho com dependências exclusivas):
- **Loja:** NetSurf + GTK2/GLib/at-spi (~16 MB), MuPDF (4,9), OpenSSH cliente (4,2; dropbear fica), mesa-demos (3,3), MC (2,3), stress-ng/x11perf/memtester (~2,5), Música/MPD+codecs (~2,5), htop (0,2).
- **Remover:** Fluxbox+Openbox (~2,5), xvkbd + fontes adobe-100dpi/lucidatypewriter (~7,8).
- **Enxugar base:** DejaVu só Sans/Bold/Mono (9,2→~2), eudev sem hwdb (8,9→~0,5), módulos do kernel não usados (7,0), tzdata só America/Sao_Paulo (1,0).
- Proposta: lista de "apps padrão" instalada automaticamente no 1º boot com Wi-Fi. Economia: ~40 MB (ou ~25 MB mantendo o navegador). **Aguardando decisões do Alan.**

## ALFA 0.7 — teste da imagem enxuta (27/11) e próximo lote

- ✅ Imagem enxuta: rootfs 145 → **83 MB** (FEL 67,5 → 35,5 MB); RAM disponível 267 → **335 MB**. Apps padrão (navegador, pdf, musica) instalados sozinhos no 1º boot.
- Próximo lote (pronto, aguardando retorno do teste para compilar): teclado com tecla ✕ (patch svkbd), em dock embaixo, cores do sistema; teclado automático (patch NetSurf place/remove_caret; com-teclado no Terminal/SSH/Editor/RDP; nossos apps chamam direto); tecla ⌨ na barra; **barra 20 → 29 px** (escala 1,45); menu iniciar e Loja no tema comum (modo escuro); gtkrc escuro; **Wi-Fi dentro das Configurações** (procurar, senha com teclado, esquecer) → config-wifi (GTK) sai da imagem. Antes do build: `netsurf-dirclean`.

## Pedidos do Alan (27/11, noite)

- **Escritório:** editor de texto e editor de planilhas compatíveis com toque/mobile (pesquisar opções leves; candidatos a avaliar: Leafpad já existe; planilha: sc-im (terminal), Gnumeric (pesado), ou app próprio simples).
- **Janelas:** apps normais maximizam ABAIXO da barra de status (barra de título do Matchbox com nome + ✕); só telas de sistema (menu, alternador) e "fullscreen" de verdade cobrem tudo. Feito para Calculadora, Configurações, Arquivos e Loja (WM_DELETE_WINDOW tratado).
- **Loja com categorias:** Novos (top 5 dos últimos 7 dias, registro em loja/adicionados.json), Todos, Instalados e as categorias do catálogo.
- **Menu iniciar:** Favoritos 1º (★ no cartão ou segurar o dedo), Todos 2º.
- **Imagens** foi para a loja (+ apps padrão: navegador, pdf, musica, imagens; instalados uma vez por app).

## Lista de bugs/pedidos do Alan — teste ALFA 0.7 (27/11 noite) — PRÓXIMO LOTE

1. Modo escuro não muda a barra superior nem vale para o sistema todo (Matchbox theme escuro via matchbox-remote, xrdb p/ xterm, svkbd).
2. Menu iniciar lento; ★ marca e desmarca sozinha. Causa provável: `conf_grava()` faz `sync()` (lento no SD; o S05cartao já faz sync a cada 2 s) → tirar. Testar menu maximizado em vez de tela cheia.
3. Bateria para em 97% → escalar (97% = 100%; "Full" = 100%).
4. Configurações lentas (+/− do standby trava): mesma causa do `sync()` no conf_grava.
5. Papel de parede: pede para instalar Imagens mesmo instalado → fazer seletor com miniaturas dentro das Configurações (imlib2).
6. Som de teste melhor (curto, livre) e volume de 5 em 5%.
7. Teclado: abrir sempre no QWERTY simples; tema com "riscos azuis" (provavelmente rótulos de shift com cor #7fb3ff) → corrigir cores/camadas.
8. Arquivos: "abrir com…" quando não houver app, e app padrão por tipo de arquivo.
9. Arquivos: imagem/PDF não abrem. Diagnóstico: `abrir foto.jpg` retorna rc=0 na hora, mas o feh não fica rodando (sai logo) → investigar o feh (rodar em primeiro plano e ver o erro).
10. Música pelo Arquivos sem controles → mpv com OSC grande sempre visível (ou integrar ao app Música).
11. App Imagens: refazer do zero (galeria própria cairo+imlib2: miniaturas, deslizar, zoom, girar, definir fundo).
12. Jogos: preferir jogos touch; controle virtual na tela (D-pad + botões via XTest; opção leve = barra encaixada embaixo; transparente exigiria compositor).
13. Loja: categoria Segurança — nmap (+ncat, scripts NSE http-waf-*), curl, tcpdump, mtr, iperf3, aircrack-ng (MT7601 tem modo monitor); python/perl (sqlmap, wafw00f, nikto) só opcionais.
14. Proxy nas Configurações (Navegador/curl); "navegador remoto" via RDP no homelab; YouTube via homelab (transcodificar) e/ou testar VPU cedrus.
15. **Base sólida — APROVADO pelo Alan (27/11):** atualização automática dos apps; bibliotecas compartilhadas como pacote (ex.: base GTK); pastas do NAS (SMB) no Arquivos; WireGuard; backup das configs no NAS; atualização do sistema pela loja; economia de energia; captura de tela via X; fonte global.
16. Escritório: editor de texto e planilha compatíveis com toque (pedido anterior).

## Lote "tudo junto" (27/11 noite) — em build
- Correções do 2º teste: papel de parede (est_sistema), fuso escolhível (Brasil + UTC), teclado 230 px sem "riscos" (patch 0003), retorno visual ao tocar em todos os apps, fila de ações na loja, rolagem da coluna de categorias, Tocador de música + Música (modo texto), Calculadora na loja, arquivos de receitas fora da imagem.
- **Alternador supremo:** serviço `teclas` lê volume/Home direto do /dev/input com EVIOCGRAB; alternador override-redirect + grab, por cima de tudo; fecha à força (XKillClient) o app que não sair em ~1 s.
- **Menu atualizado** por SIGHUP da loja; favoritos de apps desinstalados ficam guardados.
- **Navegador padrão:** comando `navegador` (tela inicial, Busca, Google); sem navegador → `loja --categoria Internet --aviso ...`. Configurações → **Apps padrão** (navegador padrão + "Sempre abrir com" do Arquivos, com "Esquecer").
- **Navegadores na loja:** Dillo, Links (gráfico), Lynx (texto), além do NetSurf.
- Loja: altura das categorias 44 px (as categorias Multimídia/Utilitários ficavam cortadas embaixo e pareciam "apps sem categoria").

## 28/11 — Lote "categorias novas da loja" (em build)
- **Vídeo por hardware: despriorizado** (riscos verdes no desladrilhamento do VPU; ver diário 28/11). Padrão segue mpv.
- **App `painel`** (novo, pacote compartilhado pela loja): botões grandes que rodam ferramentas de terminal a partir de um arquivo `.painel`; `pergunta` abre o teclado para pedir dados; `rede-local` dá a rede da Wi-Fi.
- **Segurança → "Ferramentas de rede"**: nmap (sem NSE), arp-scan, detecção de WAF (`detecta-waf`, curl: cabeçalhos + carga suspeita), whois, mtr, tcpdump (captura 30 s em /root/capturas), ngrep, iperf3, terminal.
- **Diagnóstico → "Ferramentas do sistema"**: wavemon, evtest, i2cdetect, lsusb, temperatura/energia, mpstat/iostat, meminfo, interrupções, lsof, dmesg, log do X, strace.
- **Diagnóstico → "Sobre o tablet"** (app nativo, estilo CPU-Z): CPU (freq/governor/uso/temperatura), memória (RAM/swap/CMA), bateria AXP209, Wi-Fi (iw), GPU/VPU/tela, sistema/SD.
- **Escritório → "Planilha (sc-im)"** (pacote próprio, sem Lua/xlsx). O Arquivos abre .csv/.tsv/.sc nela (próxima imagem).
- A testar: usabilidade do sc-im no toque (é guiado por teclado; se ficar ruim, avaliar planilha touch própria).
- **28/11 — testado pelo Alan:** os 4 apps novos funcionam; há melhorias a fazer em cada um, que ficam para a rodada de revisão por app (decisão: primeiro o geral, depois cada app).

## 28/11 — Lote "base sólida" (itens 2 e 4 aprovados pelo Alan; em build)
Decisões do Alan: boot pelo SD/NAND fica para a versão final (quer NAND interna, sem depender do SD);
VPN: tem FortiGate (FortiOS 7.2.11) → em vez de WireGuard, cliente **openfortivpn** (VPN SSL; FortiClient
oficial não existe para ARMv7). Falta o Alan confirmar se usa VPN SSL ou IPsec.
- **Loja — bibliotecas compartilhadas:** `loja.py` separa em pacotes `bib-*` o que 2+ apps usam (8 pacotes:
  gtk2, ffmpeg, gnutls, openjpeg, libmad, vorbis, sdl, sdl_mixer, painel). Loja no NAS: 63 → 46 MB.
  Catálogo ganhou as colunas `depende` e `assinatura` (hash do conteúdo, sem datas). App da loja esconde
  a categoria "Bibliotecas". **Exige a imagem nova** (lojactl antigo não instala as bibliotecas).
- **Loja — atualização automática:** `lojactl pendentes|auto`, trava compartilhada com a loja; S06loja roda
  5 min após o boot e a cada 6 h (log /mnt/sd/logs/loja-auto.log); chave em Configurações → Sistema.
  Apps com conteúdo novo aparecem como "Atualizar" (versão instalada ganha "*").
- **Energia:** tela escurece 5 s antes de apagar; tela apagada = CPU até 432 MHz (`/usr/bin/energia`);
  "Modo economia" (Configurações → Sistema) = CPU até 624 MHz. Wi-Fi power_save continua desligado (travamentos).
- **Captura de tela:** app `captura` (XGetImage, nunca /dev/fb0) → /root/Imagens/Capturas; atalho Home + Volume −
  (o Home agora age ao soltar).
- **Tamanho do texto global:** chave `fonte` (90/100/115/125%) em Configurações → Tela; vale ao vivo nos apps
  com estacao.h e na Loja; GTK via /tmp/gtkrc-fonte (na próxima abertura). Lançador e xterm não mudam.
- **Backup no NAS:** script `backup enviar|listar|restaurar` (curl PUT; destino/senha em /mnt/sd/backup.conf).
  **Pendente: autorização do Alan** para criar no NAS a pasta /backup/ com WebDAV + senha no site loja-a13 (8088).

## Pendente — copiar e colar texto (pedido do Alan, 28/11)
Hoje não há como copiar/colar no toque (o X tem seleção PRIMARY/CLIPBOARD, mas sem mouse/menu não dá
para usar). Ideia leve, a avaliar:
- **Área de transferência única** com `xsel` ou `xclip` (pequenos) + um gerenciador mínimo que copia a
  PRIMARY para a CLIPBOARD (o que se seleciona arrastando o dedo vira "copiado").
- **Teclas no teclado virtual** (svkbd, tela ?123): "Copiar" (Ctrl+C / Ctrl+Shift+C no xterm) e "Colar"
  (Shift+Insert, que funciona no xterm, GTK e NetSurf).
- **Toque longo** (toque-longo já vira clique direito): menu "Copiar / Colar / Selecionar tudo" nos nossos apps
  com campos de texto (VPN, Configurações → Wi-Fi, Arquivos) e colar nos apps GTK pelo menu de contexto deles.
- Colar senha/endereço vindo do notebook: opcional, via arquivo no NAS ou SSH (`xsel -b`).

## Pendente — teclado virtual cobre o campo de texto (28/11)
O svkbd abre como "dock" (-d), mas o Matchbox não encolhe as janelas dos apps: o teclado fica por cima da
metade de baixo e o campo some (Alan não via o que digitava). No app da VPN foi contornado (modo compacto
com o campo no alto). Solução geral a fazer: reservar a área do teclado (strut/_NET_WORKAREA) e redimensionar
a janela ativa ao abrir/fechar o teclado (no script `teclado`, via xdotool/wmctrl leve ou um helper em C),
ou rolar o conteúdo nos nossos apps.

## 28/11 — em andamento
- **Teclado:** patch svkbd 0005 (dock gerenciado: o Matchbox encolhe o app — medido 414→184 px) ✔; `redesenha`
  ao fechar o teclado (o NetSurf deixava faixa vazia) e patch 0006 (sem os 100 ms de atraso por toque) — em build.
- **NetSurf "BadEncoding"** em páginas sem UTF-8: faltavam os módulos gconv da glibc → defconfig copia
  ISO8859-1/15, CP1252, UTF-16/32 — em build.
- **Captura de tela:** segurar Home ~1 s + botão no painel rápido ✔ (Home+Vol− é impossível no LRADC).
- **Copiar e colar (começado):** daemon `area-transf` (PRIMARY = CLIPBOARD, guarda o texto); falta o patch svkbd
  0007 (teclas Copiar = Ctrl+Insert e Colar = Shift+Insert na tela ?123) e colar nos nossos apps (VPN, Wi-Fi).

## 28/11 — instância única e zumbis (decisão do Alan: nenhum app abre 2x, salvo exceções)
- Zumbis: eram filhos do lançador (o `est_sistema` desliga o SIG_IGN do SIGCHLD por um instante). `est_executa`
  e o lançador agora usam fork duplo (o app vira filho do init).
- Instância única: nossos apps com `est_ja_aberto`/`est_unico` (visualizadores com outro arquivo trocam pelo novo);
  alternador já tinha trava (liga/desliga); calibrador fecha o alternador ao abrir (ele segurava o toque).
  Apps da loja: atalho passa pelo script `unico JANELA CMD` (xdotool); receita pode fixar `JANELA=` ou marcar
  `UNICO="0"`. Exceções atuais: Editor, Cliente SSH, Área remota, terminais/painéis. Navegador com URL de outro app
  abre mesmo assim.
- Teclado: repetição só em ⌫, Del e setas (opinião do Claude + Alan); tecla presa do aperto até soltar.

## Revisão dos apps pelo Alan (29/11, noite)
1. **NetSurf:** ícones da barra de navegação aparecem como "folha com X" (ícone faltando); não dá para saber o que é cada um.
2. **Atalho DuckDuckGo:** o teclado abre, a tela encolhe, e o teclado fecha em seguida; não dá para digitar na busca.
3. **SSH:** o app atual não faz sentido → trocar por app gráfico que salva servidores (usuário e senha) e, ao tocar,
   abre o terminal já conectado. Nome criativo.
4. **WinSCP:** algo simples para transferir arquivos (no app novo ou no Arquivos).
5. **Arquivos:** configuração para escolher quais lugares aparecem (Cartão, NAS, Dados...), para ficar mais limpo.
6. **Atalho Google:** remover; melhor como item da página de favoritos.
7. **Links (gráfico):** o teclado não abre sozinho e o que se digita não aparece.
8. **VPN (gráfica e texto):** fica "conectando" para sempre, sem erro; a senha já entra. Pelo celular, com o mesmo
   usuário e senha, conecta. Revisar logs (o Alan pode fazer troubleshooting no firewall).
9. **RDP:** a tela ficou cortada ao meio e depois fechou sozinha; merece versão gráfica (formulário).

### Resposta à revisão (29/11, noite): causa e correção
1. **NetSurf sem ícones:** o tablet só tinha o hicolor vazio, sem `index.theme`, e o GTK2 não lê SVG (sem librsvg).
   → `scripts/gera-icones-gtk.py` desenha em cairo os 26 ícones de ação que o NetSurf pede (PNG 16/24/32/48) e
   o overlay ganha um `index.theme` mínimo.
2. **Teclado fecha na busca:** abrir o teclado encolhe a janela, o NetSurf refaz o layout e tira o cursor do campo
   (o patch 0001 manda "esconder"). No A8 isso levava mais que 0,7 s. → `teclado esconder` é ignorado nos 3 s
   depois de abrir, e a tolerância subiu para 1,2 s.
3. e 4. **App Ponte** (substitui "Cliente SSH" e "Área remota"):
   - servidores salvos em `/mnt/sd/ponte.conf` (600, senha opcional gravada por decisão do Alan);
   - SSH: "Terminal" (dbclient do sistema) e "Arquivos" (sshfs → `/mnt/remoto/<nome>` → Arquivos, lugar "Remoto";
     exige o FUSE, kernel `CONFIG_FUSE_FS=m`, na próxima atualização pelo cabo);
   - RDP: "Conectar".
5. **Arquivos:** botão "Lugares" (☑/☐ Dados, Cartão, Pendrive, NAS, Remoto, Sistema; chave `arquivos_ocultar`).
6. **Atalho Google:** removido (já está na página de favoritos).
7. **Links:** abre pelo `com-teclado` (abre o teclado e devolve o foco à janela; as teclas iam para o próprio teclado).
8. **VPN:**
   - **o túnel conectava** ("Tunnel is up and running" no log), mas o app gráfico não fechava os descritores no filho
     → o `openfortivpn` e o `pppd` herdavam o pipe, que nunca fechava, e o app ficava "conectando" para sempre;
     → o filho fecha tudo acima de 2;
   - versão texto: espera 180 s (antes 90) e mostra a etapa.
   - **Atenção:** o FortiGate da empresa empurra a rota 10.0.0.0/8, que cobre a rede de casa (10.10.x): com a VPN
     ligada, o NAS (192.168.10.30) passa a ir pela VPN.
9. **RDP:** o script abria o `rdesktop` com o teclado virtual aberto (230 px dos 480: tela "cortada ao meio") → a
   Ponte fecha o teclado antes; log em `/tmp/ponte-rdp.log`.
- **Lote 1:** Python e Ranger saíram: ligar o Python faz pacotes da base dependerem dele (extensões opcionais) e
  ele ficava na imagem (782 arquivos). O Vim levava o `/bin/vi` do BusyBox junto → o `post-fakeroot` devolve o link.

### Pedidos do Alan (29/11, noite): VPN em segundo plano e cortina
- **VPN em segundo plano:** ao conectar, o app mostra "Conectada" e fecha em 2 s (o túnel segue, em sessão própria).
  Na barra aparece um **cadeado verde "VPN"** ao lado do Wi-Fi; tocar nele abre o app (para desligar).
- **Cortina** (substitui o painel rápido do toque na barra), no `lancador`:
  - **gestos:**
    - arrastar da barra para baixo abre (desce em 4 passos);
    - arrastar para cima fecha;
    - toque fora fecha (a cortina pega o ponteiro enquanto está aberta, até por cima de apps);
    - ⊞ e ⌨ da barra continuam por toque;
  - **10 atalhos com ícones desenhados** (acesos = ligados): Wi-Fi (com o nome da rede), VPN, **Não hibernar**,
    Economia, Modo escuro, Teclado, Capturar tela, Apps abertos, Armazenamento e Ajustes. O "Não hibernar" reinicia
    o `standby-tela` sem prazo, com a marca em `/tmp/nao-hibernar` (vale até desligar);
  - **brilho e volume em barras deslizantes** (toque ou arraste; o amixer é limitado a ~8×/s no arraste);
  - os estados são atualizados a cada 5 s enquanto a cortina está aberta.

## 02/12 (noite) — estado e pedidos do Alan
- ✅ **Resolvido (aprovado pelo Alan):** Drascula sem interação por toque → patch no backend SDL do ScummVM (reter o soltar do botão
  esquerdo por 150 ms): patch `scummvm/0001` feito, build disparado às 20:00. Aventuras ScummVM ficam **sem** controle virtual (toque = mouse; segurar = botão direito).
  Detalhes no diário (02/12, noite).
- **Aprovados na 3ª rodada de jogos:** DOOM (tela não apaga), DOSBox, ScummVM (lista), Stella abre.
- ✅ **Feito 19/12 (Controle 3.1, A7):** joystick flutuante, 2/4/6 botões, tamanho, destro/canhoto, visual vazado (no lugar da transparência, que exige compositor), turbo, atalhos menu/salvar/carregar/pausa, teclas por jogo na tela; testes CV1–CV8 no `docs/13`.
- **Futuro — Configurações do "Controle virtual"** (pedido do Alan, 02/12): fazer as diagonais/verticais no pad é
  ruim. Ideias:
  - **lado esquerdo configurável:** direcional (pad, como hoje) **ou joystick analógico** (círculo com "pino" que
    segue o dedo; 8 direções com diagonais, zona morta, joystick "flutuante" que nasce onde o dedo toca);
  - **número de botões:** 2 (A/B, estilo NES/Atari), 4 (como hoje) ou 6 (com L/R, para SNES/GBA/PS);
  - tamanho, posição (canhoto/destro) e transparência dos botões;
  - mapeamento das teclas por jogo pela interface (hoje só pelo `.conf` do perfil), com perfis prontos por emulador;
  - turbo (repetição automática) num botão; vibração não existe no tablet;
  - botões extras de atalho (menu do emulador, salvar/carregar estado, pausa);
  - um app de configuração nativo (formulário = app nativo) dentro de Configurações → Jogos.
- **Jogos de DOS como apps — FEITO 19/12 (A8):** `dos-jogo <id>` + pacote `dos-<id>` (zip shareware original + ficha `.ini`). Para um jogo novo: copiar `package/dos-keen1` (trocar SITE/SOURCE/.hash/ficha) e `loja/receitas/dos-keen1.receita`; só jogos com licença de distribuição gratuita. Keen 1, Duke 1, Cosmo 1 prontos (testes DJ1–DJ5). Pendente: svkbd com rótulos em inglês (A11 fase 5).
- **Futuro — jogos de DOS como apps** (ideia do Alan, 02/12): cada jogo vira um app da loja (receita) que chama o
  DOSBox com parâmetros (`-c "mount c ..." -c "JOGO.EXE"`, conf próprio), sem prompt. Escolher jogos que funcionem
  **com o controle virtual** (perfil de teclas por jogo via `jogar`) ou **só com mouse/toque**. Testes iniciais:
  Prince of Persia e Commander Keen 1 (controle), Lemmings (mouse).

### Emuladores — som (03/12, futuro, baixa prioridade)
- Alan: som dos emuladores RetroArch "não está perfeito, vamos deixar assim". Ideias quando voltar: `audio_latency` 128–160,
  `audio_out_rate` 32000, `audio_sync`/`video_vsync` (o vsync no A13 pode segurar o áudio), `audio_resampler = nearest`,
  e testar com o cpufreq fixo em 1008 MHz para separar CPU de configuração.
- Robustez do sistema: watchdog (BusyBox `watchdog` + `/dev/watchdog` sunxi) e `panic=10` (exige regravar o boot da NAND),
  depois do travamento no reboot pós-atualização de 03/12.

### Energia: tela de carregamento e proteção da bateria (pedido do Alan, 06/12) — PRIORIDADE ALTA
**Status 06/12 (noite): implementado no pacote `carga` (build em andamento; falta testar no tablet).** Ver diário 06/12.
Contexto: em 06/12 o tablet não ligava e não parecia carregar (Alan: "não tem relação com a nossa versão"); com a
bateria zerada não há nenhum sinal de vida, ao contrário dos tablets originais (Android mostra a bateria carregando).
1. **Modo carga ("Carregando")**: o AXP209 liga a placa quando o carregador é conectado. No boot (script cedo, antes do X),
   ler a origem do boot no AXP209 (REG 0x00, bit 0 = ligado por ACIN/VBUS; conferir no datasheet e medir) e, se não foi o
   botão Power, mostrar só a bateria (percentual + animação, via fbdev, programa C leve) em vez da sessão:
   - CPU no mínimo e tela que apaga em ~15 s;
   - Power curto acende a tela;
   - Power longo (~2 s) segue o boot normal;
   - carregador removido → desliga.
   Testar também com a bateria quase zerada (o boot do U-Boot a 384 MHz precisa caber na corrente da USB).
2. **Desligamento com bateria crítica**: ≤ 5% sem tomada → aviso na tela; ≤ 3% → `poweroff` limpo. Evita a descarga
   profunda (bateria de lítio zerada fica em pré-carga lenta no AXP ou deixa de aceitar carga).
3. **LED de carga:** descartado — o tablet não tem LED (Alan, 06/12).
4. Junto: watchdog + `panic=10` (travamento no reboot pós-atualização de 03/12 deixou o tablet travado e drenando).

### Calibração da bateria (06/12) — depende dos dados do `bateria.csv`
- Dados: bateria **2400 mAh**; 3,5 V em repouso com o tablet "morto" (≈ 5–10%). O medidor do AXP209 (REG 0xB9) para em ~97%.
- Plano:
  1. coletar uma carga completa e uma descarga com uso normal (`/root/.estacao/bateria.csv`);
  2. montar a curva tensão × carga (compensando a queda pela corrente: R interna ≈ ΔV/ΔI das leituras);
  3. definir 0% ≈ 3,45 V sob carga leve (desligamento da guarda) e 100% = "Full" do AXP (4,2 V, corrente < ~10% de 2400 mA);
  4. usar o mesmo cálculo na barra, na tela de carga e na guarda (hoje: capacidade do AXP × 100/97).
- No kernel (exige regravar o DTB pelo cabo, com o Alan): nó `simple-battery` com `charge-full-design-microamp-hours = <2400000>`,
  `voltage-min-design-microvolt`, `voltage-max-design-microvolt = <4200000>` e `constant-charge-current-max-microamp`
  (~1200 mA = 0,5 C) em `monitored-battery` do `axp20x-battery`.

- **(07/12, rumo à 1.0) ✅ mitigado em 08/12 (vigia-wifi, build 0725) — Wi-Fi mt7601u travou** no fim de um teste de estresse (`-110`, wpa_supplicant/iw pendurados; detalhes no
  diário `docs/03`). Reproduzir com o log do kernel no SD e ping contínuo; mitigação candidata: um vigia que reinicie a
  porta USB `2-1` ou avise na tela. Junto: CPU presa em 432 MHz numa rodada, buraco de 25 min na `bateria.csv`.

## Pós-BETA 0.7 — pedidos do Alan (08/12, fim da tarde)

- [ ] **Mais jogos na loja** (Quake e da mesma época, corrida — mais de um —, estratégia, RPG):
  - [x] Lote 1 (build 1226, "tudo funciona", Alan): Quake, Wolfenstein 3D, Heretic, Cave Story, Flare (Hexen fora: licença);
  - [x] Lote 2 (aprovado 09/12): XMoto (SDL2 com OpenGL), Extreme Tux Racer 0.6.0 (a 0.8.4/SFML travava o tablet),
    OpenTTD 15.3 + OpenGFX/OpenSFX. Brogue CE retirado (tela minúscula); falta um RPG no lugar.
- [ ] **Bugs da rodada (depois do lote 2, um por um — Alan):** o Alan tem "algumas coisas para corrigir" do build 1226.
- [x] **Controle virtual 3.0** (build 1226): mais opções; configurar os botões (teclas, quantidade 2/4/6, tamanho, posição);
  **joystick analógico** no lugar dos direcionais (opção por jogo).
- [x] **Arquivos repaginado** (2.0, build 1226) no visual da Loja 3.0 (ainda está no visual antigo).
- [ ] **Nome próprio para cada programa nosso + repositório próprio no Bitbucket** (premissa 6 do CLAUDE.md):
  tabela em `docs/14-nomes-e-repositorios.md`; falta o workspace do Bitbucket (Alan) e trocar "Estação" por "Brisa" na interface.
- [x] **Nome do sistema operacional:** **Brisa** (Alan, 08/12); programas "Brisa + função".

## Futuro — Bluetooth (pedido do Alan, 08/12)

- [ ] **Bluetooth**: trocar o módulo Wi-Fi (IMLK033A / MT7601UN, USB interno, alimentado pelo LDO3 do AXP209) por um
  combo USB Wi-Fi + BT com driver mainline. Candidatos: **RTL8723BU** (b/g/n + BT 4.0; `rtl8xxxu` + `btusb`/`btrtl`) e
  **RTL8821CU** (a/b/g/n/ac + BT 4.2; `rtw88_8821cu` desde o 6.2). Pontos a medir antes: corrente (LDO3 do AXP209 dá até
  ~200 mA; o combo pode pedir 300+ mA de pico → talvez alimentar do DCDC/5 V com regulador próprio), espaço/antena, e se
  o módulo novo usa as mesmas 4 linhas (VCC, D+, D−, GND). Alternativa sem solda: adaptador BT USB no OTG (testa o
  software antes). Software: `btusb`/`btrtl` + firmware `rtl_bt`, BlueZ (`bluetoothctl`), **bluez-alsa** para fones
  (mais leve que PulseAudio/PipeWire); HID (teclado, mouse, **controle de jogo**) é o caso mais simples. Bônus: tirar o
  MT7601U pode acabar com os travamentos `-110` do Wi-Fi.
- [x] **Trocar o Wi-Fi por RTL8188EUS** (feito 08/12, build 2114, sinal −63 dBm) (Alan, 08/12): sistema preparado com os dois drivers (ver `docs/03`), **pela rede, sem
  cabo** (kernel igual); depois, a solda. Para Bluetooth no futuro: RTL8723BU.

- [x] **Brisa Wi-Fi (08/12, pedido do Alan; concluído 15/12):** comando `wifi` + painel rápido (toque liga/desliga, segurar abre ajustes)
  + Configurações → Wi-Fi (potência, economia, detalhes, reiniciar). Potência agora automática (era 10 dBm fixos).
  Falta: teste do Alan no tablet (ver caderno W1–W5).

## Pedidos do Alan (12/12)
- [x] **NAS no Arquivos para qualquer pessoa** (12/12: SMB com domínio + SFTP com chave; falta testar SFTP real): o formulário já grava servidor/usuário/senha/pastas em `/mnt/sd/nas.conf`
  (sem recompilar). Falta: opção de **certificado/chave** (definir com o Alan: SFTP com chave SSH, Kerberos/AD ou
  arquivo de credenciais), domínio, e tirar o `NAS_PADRAO` como sugestão quando vazio.
- [~] **Página inicial do projeto bilíngue (12/12: escrita; faltam capturas reais e publicar) (PT-BR + EN) como padrão de todos os repositórios**, com lista de
  tablets/SoCs possivelmente compatíveis, guia "como recompilar para outra placa" e nossa avaliação de quais
  processadores são mais fáceis (Allwinner A10/A13/A20/A33/H3, Rockchip RK3066/3188, Amlogic etc.).

- **(12/12) `lojactl` pesado ao instalar/atualizar:** ~100 processos/s por minutos (um `ln` por arquivo; R'n'D = 956). Deixa jogos e a interface lentos logo após o boot (atualização automática aos 5 min). Criar os links em lote e avisar na barra que há atualização em andamento.
- **(14/12) Controle virtual por uinput:** ligar `CONFIG_INPUT_UINPUT` no kernel (atualização pelo cabo) e oferecer saída como gamepad virtual. Depois de aprovar o Atari com overlay, migrar os outros emuladores (NES, GB, SNES, GBA, Mega Drive, PC Engine) para os overlays `dois`/`quatro`.
- **(14/12, pedido do Alan) Repaginar o app de Backup no NAS:** ficou para trás. Escolher **o que** entra no backup (pastas/itens), **em qual NAS** conectar (servidor, protocolo como no Arquivos: SMB/SFTP/WebDAV), **usuário e senha** (sem gravar a senha no projeto; olho na senha), testar conexão, e visual no padrão atual (Loja 3.0/Configurações 2.0). Fazer depois dos testes dos jogos.
- **(14/12, Alan) Extreme Tux Racer:** funciona, mas (1) desempenho baixo; (2) difícil acessar as configurações: fazer o toque funcionar dentro do jogo junto com o controle virtual (menus por toque).
- ✅ **(14/12, Alan; concluído 15/12) Flare:** o controle virtual não abre (só toque) e os botões dos menus são pequenos demais para o touch impreciso; melhorar a navegação (escala da interface, controle virtual, ou toque com zonas maiores).

## RPG para toque (pesquisa de 15/12; decisão do Alan pendente)
GBHack fica na loja (funciona, mas o Alan não soube jogar). Nenhum RPG livre pronto é ao mesmo tempo leve, feito para
toque e com arte livre. Opções:
1. **EasyRPG** (núcleo libretro, GPLv3, leve): controle direcional + OK; gargalo = jogos com licença clara (RTP livre CC-BY).
2. **Shattered Pixel Dungeon** (GPLv3, feito para celular, toque direto): Java + libGDX + LWJGL3; sem JVM/LWJGL arm32
   no Buildroot; 150–250 MB de RAM. Só com prova de conceito.
3. **FreeDink** (GPLv3 + dados zlib, SDL2, leve): RPG de ação; teclado → controle virtual.
4. **RPG nosso, "Brisa Masmorra"**: masmorra por turnos tipo Pixel Dungeon, toque na casa = anda (A*), toque no inimigo =
   ataca; células de 48 px; barra lateral com Mochila/Esperar/Usar/Menu; C + cairo (`estacao.h`) ou SDL2; arte Kenney
   "Tiny Dungeon" (CC0); mapas procedurais. < 20 MB de RAM.
Descartados: POWDER (licença não livre), DCSS/Angband (texto miúdo), Valyria Tear (GL de PC), DevilutionX (dados não livres),
Andor's Trail (Java/conteúdo não livre). FreedroidRPG: vale teste rápido (clique para andar, menus pequenos).

## Bluetooth — cancelado por enquanto (Alan, 15/12)
Estudo em `docs/18-estudo-bluetooth.md` (tablet sem chip BT; adaptador USB RTL8761B no OTG; módulos sem trocar o kernel;
BlueZ + bluez-alsa). Nada implementado; retomar só se o Alan pedir.

## Idiomas — inglês como 2º idioma (pedido do Alan, 15/12)
- Plano e prova de conceito em `docs/19-idiomas.md`: catálogo próprio em texto (português como chave), `idioma.h` (C),
  `idioma.sh` (shell, só builtins), chave `idioma=pt|en` no `estacao.conf`, troca ao vivo como o tema. **Sobre** convertido.
- **Aguardando o Alan:** decisões D1–D6 (§12 do docs/19). Depois: fase 1 (Configurações + `aplicar-idioma`).

## Fila de melhorias (15/12, noite — Alan: "enfileirar as melhorias mapeadas e trabalhar em paralelo")
Cada frente com um ajudante, em arquivos separados; build, publicação e atualização do tablet só pela sessão principal.
| # | Frente | Tipo | Situação |
|---|---|---|---|
| 1 | Idiomas fase 2 (demais apps, `.desktop` Name[en], receitas NOME_en, mensagens de scripts, Weston) + trocar "Estação" por "Brisa" nos textos | código | em andamento |
| 2 | Brisa Masmorra v2 (evolução, mercador, baús…) + README bilíngue e repositório público | código | em andamento |
| 3 | Extreme Tux Racer: desempenho + menus por toque | código | em andamento |
| 4 | Controle virtual como gamepad pelo uinput (módulo já no tablet) | código | em andamento |
| 5 | Kernel/DTB pela rede (sem cabo), com volta segura | estudo + plano (gravar NAND só com o Alan) | em andamento |
| 6 | Tela de login (escolher leve/mobile e idioma) + vertente mobile (Weston) | estudo + protótipo | protótipo pronto (15/12): `docs/21-login-e-vertentes.md`, `package/login/` (fora do build); **decidido (15/12):** unificar já, Brisa Entrada escondida (0 s), Mobile depois; execução após o build dos idiomas f2 |
| 7 | Navegação pesada/YouTube pelo homelab | estudo pronto (docs/22) + **Brisa Tela Remota** (docs/24) | **decidido (15/12):** servidor no homelab grava a tela do navegador e o app `tela` mostra ao vivo com som. Protótipo pronto (servidor em modo teste medido em loopback: 54 ms do comando à imagem; app compila, não testado no tablet); aguarda o Alan: onde instalar, `location /tela/` na 8088, token (docs/24 §10) |
| 8 | Página do projeto: capturas reais e lista de SoCs | depois do 1 | na fila |
| 9 | Despriorizados: VPU, Galeria pela GPU, bordas do touch, travamento ao soltar o cabo USB, velocidade da NAND, unificar vertentes | — | na fila |

## A10 — Cortar o painel LCD no standby (plano, 19/12)

**Achado (DTS + fex de 8 firmwares clones):** em todos os `sys_config.fex` do A13 Q8 `lcd_power = port:power0` e
`lcd_bl_en = port:power1`, ou seja, **GPIO0 do AXP209 = alimentação/enable do painel** e **GPIO1 do AXP209 = enable do
backlight**; PWM do brilho em PB02. O DTS do mainline que usamos (`sun5i-a13-q8-tablet.dts`) já declara isso: o
`panel` (simple-panel `bananapi,s070wv20-ct16`) tem `enable-gpios = <&axp_gpio 0>` e o `backlight` tem
`enable-gpios = <&axp_gpio 1>`. O X usa o driver **modesetting** (DRM), então o painel já é desligável por software:
**DPMS off** → o DRM desliga o CRTC → o `panel-simple` faz disable/unprepare → GPIO0 do AXP vai a 0.
Hoje o `standby-tela` só escreve `bl_power=4` (apaga a luz; o painel e o TCON seguem ligados) e o `.xinitrc` faz
`xset -dpms`.
Os pinos que "piscaram/apagaram a tela" na varredura da câmera (16/12) eram do PIO do A13 (linhas do LCD/TCON),
não o enable: não servem para isso.

**O que medir (Alan, sem carregador, tablet parado, Wi-Fi ligado; leitura por SSH em
`/sys/class/power_supply/axp20x-battery/current_now`, média de 30 s em cada estado):**
1. tela acesa, brilho atual;
2. standby de hoje (`bl_power=4`);
3. `bl_power=4` + `xset dpms force off` (painel + TCON desligados pelo DRM);
4. (opcional) só `xset dpms force off`.
O ganho esperado do painel + TCON é de 10–40 mA (o backlight é o grosso).

**Se 3 ganhar ≥ 5 mA:** `standby-tela` passa a apagar com DPMS (`DPMSForceLevel(Off)` via libXext, sem fork) além do
`bl_power`, e acende com `DPMSForceLevel(On)`; manter `xset -dpms` (o X não apaga sozinho). Riscos a testar: o painel
volta sem lixo/cores trocadas; o toque continua preso (EVIOCGRAB) durante o apagado; o alarme do Relógio (SIGUSR2)
acende certo. Teste em imagem nova (nada ao vivo). Sem mudança de DTS nem de kernel.

## Ajustes depois da 1ª versão (Alan, 19/12)
- **Brisa Teclados 0.1** aprovado (TC1–TC9); "precisamos fazer alguns ajustes" — levantar com o Alan quais.
- **Girar a tela** aprovado (GT1–GT6), mas "a interface fica ruim quando vira": revisar lançador, menu, Configurações e apps em 480×800.
- Brisa Monitor 0.1 aprovado (MO1–MO7); Sobre 2.0 **concluído** (SB1–SB2).

## A13 — bordas do touch (19/12)
- [x] Patch do driver silead com tabela de correção (`patches/linux/0004`), app **Teste de toque** (loja), `toque-correcao` no boot.
- [ ] Alan: instalar o app, **Medir e calibrar** (35 toques), Aplicar, medir de novo para conferir; mandar o `/mnt/sd/toque-mapa.csv` se quiser análise.
- [ ] Se a deriva da faixa de baixo continuar ruim: estudar filtro no próprio driver (média das últimas leituras no começo do toque), à parte da tabela.
- **Interface em retrato (19/12):** ajustes feitos em Configurações, Arquivos, Loja, cortina, menu do Power e Brisa Teclados (ver `docs/03`,
  testes RT1–RT7). Falta conferir no tablet o svkbd padrão em retrato e apps de terceiros (NetSurf, terminal).
- Retrato, rodada 2 (19/12): menu iniciar só com ícones + 3 colunas, Configurações (texto da linha não invade o controle, quebra em até 3 linhas), Atualizações reestruturada — **feito**, testes RT8–RT13. Nitidez: provável ângulo de visão do painel TN (sem causa em software). Tela inicial em retrato: avaliar com o Alan (relógio centralizado? dock com 4 colunas?) se a sensação de "espichado" continuar.

## Ajustes anotados no reteste (19/12 tarde) — compilar tudo junto no fim dos testes
- [x] RT9: ícone da lateral (só ícones) maior e centrado na caixa de seleção (`est_item_lateral`, vale para Configurações e Arquivos).
- [x] RT9: "Instalado em": o que está entre parênteses vai inteiro para a linha de baixo (`info()`).
- [x] RT9: cartão Disponível: texto todo em peso normal e quebra com mais folga (vazava à direita).
- [ ] X de fechar ainda difícil: reavaliar depois da calibração (CT1) e da trava (TT12).
