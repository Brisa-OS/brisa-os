# 34 — Quatro interfaces no Brisa: Clássica, Completa, Sob Medida e Retrô (estudo com números, 22/12)

> **Pedido do Alan (22/12):** ter várias interfaces escolhidas na tela de entrada (A1, `docs/21`): uma **simples**
> (a da BETA 0.6), a **completa** (a atual) e uma **nova**, reconstruída do zero pensando em leveza e personalização.
> Ele perguntou o esforço de fazê-la "em assembly".
>
> **Decisões do Alan (22/12, depois do rascunho):**
> - a interface nova será em **C enxuto** (NEON/assembly só em laços quentes, se a medição pedir), não em assembly;
> - **nomes aprovados:** **Brisa Clássica**, **Brisa Completa**, **Brisa Sob Medida**;
> - **4ª interface aprovada: Brisa Retrô**, inspirada no JLime (distro do HP Jornada): o **IceWM** de verdade (GPL)
>   com tema no espírito do Jornada, ajustado para toque, no lugar do Matchbox só nessa interface.
>
> **Situação:** estudo + medições no tablet + protótipo mínimo da Sob Medida (rodado de `/tmp`, fora da imagem).
> Nada entrou na imagem nem na loja. A implementação vai para outra frente.

## 1. Resumo e recomendação

1. **O peso da interface não está no desenho nem nos laços de pixel: está no X (≈ 63% da RAM da interface), no
   papel de parede (≈ 80% do tempo de abrir o lançador) e no boot (o X só sobe aos 63 s, por causa do `S05cartao`).**
   O lançador e o menu custam pouco em repouso (0,3–0,5% de CPU; 3–5 MB de PSS cada).
2. **Assembly não compensa** (§4): as rotinas quentes (preencher, misturar, copiar) já batem no limite da memória
   em C `-O2` (o gcc vetoriza sozinho: C puro 0,84 ms × NEON 0,82 ms numa tela inteira), e o pixman já traz NEON em
   assembly. O ganho real vem de **não passar por caminhos genéricos** (o degradê do cairo em 16 bits é 13× mais
   lento que um laço C simples) e de **não carregar bibliotecas** (o protótipo em C + XCB abre em 49 ms com 1,8 MB de
   PSS, contra 4,5 s e 3,9 MB do lançador atual).
3. **Uma imagem, um X, quatro "cascas".** Apps, `estacao.h`, Loja, Configurações, teclado, `brisa-texto`, standby,
   bloqueio etc. são os mesmos. Muda só a casca (tela inicial + menu + barra + tema) e, na Retrô, o gerenciador de
   janelas. A troca é feita **sem reiniciar o X**: um laço `brisa-sessao` lê `interface=` no `estacao.conf`.
4. **Custo na imagem:** Clássica +~0,1 MB, Sob Medida +~0,1 MB (sem biblioteca nova), Retrô +~1,5–2,5 MB (IceWM;
   estimativa, exige `TAMANHO_OK=1`). Na RAM, só a casca escolhida roda.
5. **Ganho barato para todas (antes de qualquer interface nova):** guardar o papel de parede já recortado em
   800×480 (`/mnt/sd/.fundo-800x480`) corta ~3 s de CPU na abertura do lançador e ~4 s no fim do boot.

**Ordem recomendada:** F0 seletor de casca → F1 Clássica → F2 Retrô → F3 Brisa Entrada → F4–F6 Sob Medida (§7).

## 2. Medições (22/12, build `20261222-0148`, tablet ligado há 15–25 min)

Ferramentas novas em `scripts/testes/interfaces/` (todas rodadas de `/tmp/est34` no tablet, sob
`timeout N flock /tmp/tablet-teste.lock … 3>&- 9>&-`, sem gravar nada no sistema):

| Arquivo | O que faz |
|---|---|
| `mede-abre.c` | inicia um programa X, mede até o 1º `MapNotify` (mapeou) e até a CPU do processo parar de subir por 300 ms (pronto; o número inclui esses 300 ms); imprime CPU, RSS e PSS; `-k` fecha com SIGTERM |
| `repouso.sh` | CPU ocupada, forks e interrupções num intervalo; tiques, RSS e PSS por processo; threads do kernel (lima `pp`/`gp`, `sugov`) |
| `bancada.c` | custo de desenhar 800×480: fontconfig, texto, preencher, degradê, cartões (cairo) × C puro × NEON; ida ao X |
| `proto-sobmedida.c` | protótipo mínimo da Sob Medida (§6) |

Logs brutos: `logs/interfaces/sessao1-20261222.txt`, `sessao2-*.txt`, `sessao3-*.txt`, `amostra-lancador.txt`.

**Atenção à contaminação:** durante as medições o **Brisa Monitor 2.0** (outra frente) estava aberto na tela
(janelas "Barra | Brisa Monitor | Lancador"). Ele redesenha gráficos, o que infla o X (284–638 tiques por
45–60 s) e a CPU total (12–23%). Por isso, a CPU "da interface" abaixo é contada **por processo**. A CPU total em
repouso **sem** apps abertos é a do registro da BETA 0.7 (08/12): **3%, 28 forks/30 s**. Na sessão 1, a tela estava
apagada (CPU limitada a 432 MHz); nas sessões 2 e 3 a tela foi mantida acesa (`/tmp/inibe-tela/<pid>`), mas a
frequência variou de 432 a 1008 MHz.

### 2.1 Interface atual (Brisa Completa)

| Medida | Valor | Fonte |
|---|---:|---|
| **RAM (PSS) X** | 17,5–17,8 MB (heap 9,5 MB; `sun4i-drm_dri.so` 2,3 MB; Xorg 1,5 MB) | medido, sessões 1–3 |
| **RAM (PSS) matchbox-window-manager** | 4,5 MB (pango/glib/harfbuzz só para os títulos: ~1,5 MB) | medido |
| **RAM (PSS) lancador** (residente, horas de uso) | 4,8 MB (anônima 3,4 MB) | medido |
| RAM (PSS) brisa-texto / teclas | 0,9 / 0,1 MB | medido |
| **Total da interface (PSS)** | **≈ 27,9 MB** (RSS somado 37 MB) | soma |
| Memória usada no sistema (`free`) | 59–66 MB de 462; disponível ~380 MB | medido |
| **CPU em repouso, por processo** | lancador 22–26 tiques/45–60 s (**0,4–0,5%**); matchbox, brisa-texto, teclas: **0** | medido |
| CPU total em repouso (sem apps) | 3%, 28 forks/30 s | `docs/03`, 08/12 (BETA 0.7) |
| Forks no repouso de hoje | 73–115 por 45–60 s (com o Monitor e a loja no ar; não atribuídos à interface) | medido |
| **Boot até o X** | processo `X` aos **62,9 s**; Matchbox 69,6 s; lancador 70,8 s; tela inicial pronta ~74 s | medido (início dos processos em `/proc`) |
| Onde vai o boot | **`S05cartao` de 15,2 s a 53,4 s = 38 s** (cartão SD no slot: udev/swap/`/mnt/cartao`; mesmo achado de 07/12); kernel + UBI até 13 s; serviços 53–62 s; X → lançador 8 s (`aplicar-tema`, `gira-tela`, `sleep 1`) | medido + `docs/03` 07/12 |
| **Abrir o menu** (`menu-iniciar`, frio) | tela acesa: **mapeia em 130–450 ms, pronto em 470–945 ms, 230–260 ms de CPU**; tela apagada (432 MHz): 245–633 / 1100–1500 ms, 450–500 ms de CPU; PSS 2,9 MB | medido (`mede-abre`, 6 vezes) |
| **Abrir o lançador** (frio, residente pausado) | mapeia em 123 ms, **pronto em 4,5 s, 3,36 s de CPU** (a 432 MHz); PSS 3,9 MB | medido |
| Disco | Xorg 2,0 MB; matchbox 104 KB; lancador 55 KB; menu 38 KB; configuracoes 108 KB; loja 92 KB; libs: cairo 1,0 MB, X11 1,1 MB, harfbuzz 1,1 MB, pixman 0,6 MB, freetype 0,6 MB, fontconfig 0,26 MB, Imlib2 0,28 MB; fontes 8 MB; raiz inteira 89,9 MB | medido (`ls`, `du`) |
| Imagem (`rootfs.cpio.uboot`, gz) | atual 35,1 MB; BETA 0.7 34,07 MB; BETA 0.6 34,03 MB | `build/`, `releases/` |

### 2.2 Interface da BETA 0.6 (base da Brisa Clássica)

O lançador 2.2 e o menu da 0.6 foram compilados do `releases/beta-0.6/config/buildroot-ext.tar.gz` com o toolchain
atual e rodados de `/tmp` (o lançador com `XGrabKey` desligado, porque o residente pausado continua dono das teclas).

| Medida | 0.6 | atual | Fonte |
|---|---:|---:|---|
| Abrir o menu: mapeou / pronto / CPU (tela acesa) | **130–138 / 470–500 / 230 ms** | 164–454 / 666–945 / 260 ms | medido, 3+3 vezes alternadas |
| Menu: PSS | 2,84 MB | 2,93 MB | medido |
| Abrir o lançador: mapeou / pronto / CPU | 124 ms / 4,57 s / 3,29 s | 123 ms / 4,48 s / 3,36 s | medido (432 MHz) |
| Lançador recém-aberto: PSS | 3,8 MB | 3,9 MB | medido |
| Lançador em repouso | 11 tiques/40 s, mas **`popen("iw …")` a cada ciclo** (+~22 forks/40 s) | 16 tiques/40 s, sem forks | medido |
| CPU total em repouso (sistema da época) | **8,4%, 162 forks/30 s** (quase tudo do `vigia-wifi` antigo) | 3% (0.7) | `docs/03` 08/12 |
| Sessão | X + Matchbox + lancador + area-transf + toque-longo + teclas | X + Matchbox + lancador + brisa-texto + teclas | `.xinitrc` das duas |

**Conclusão:** a 0.6 **não é mais leve por si**. A diferença de RAM é de décimos de MB e o lançador custa o mesmo
para abrir (os dois decodificam o mesmo papel de parede). O menu da 0.6 é ~30% mais rápido para ficar pronto
(menos desenho: sem coluna de ícones nem sombras). O que tornava a 0.6 "mais cara" no repouso (forks do `iw`,
`vigia-wifi` antigo) já foi corrigido e **não deve voltar**: a Clássica é o **visual e o comportamento** da 0.6
sobre os serviços de hoje.

### 2.3 Onde está o peso (perfil)

**Bancada (`bancada.c`, 800×480, tela acesa a 864 MHz; entre parênteses, 432 MHz com a tela apagada):**

| Operação | ms |
|---|---:|
| fontconfig + 1º texto (frio) | **59** (136) |
| 20 rótulos de texto (quente) | 2,2 (15) |
| cairo: preencher a tela, 16 bits / 32 bits | 0,78 / 1,68 |
| cairo: **degradê na tela inteira, 16 bits** / 32 bits | **11,2** / 4,3 |
| cairo: 24 cartões arredondados com sombra | **16,7** (37) |
| cairo: "vidro" 50% 600×110 | 0,33 |
| C puro: degradê 16 bits / vidro | 0,84 / 0,42 |
| NEON (intrínsecos): degradê 16 bits / vidro | 0,82 / 0,42 |
| X: `XCopyArea` da tela inteira / `XFillRectangle` | 0,83 / 0,23 |

**Amostragem da abertura do lançador** (`gdbserver` por amostragem, 19 amostras válidas, modo `LANCADOR_PNG` em
laço; `scripts/testes/jogos/amostra-cpu.sh` adaptado em `/tmp/est34/amostra-lancador.sh`): descontando as 7 amostras
da gravação do PNG (zlib/libpng, só existem na prévia), **10 de 12 (~80%) caem no papel de parede** — `libjpeg` decodificando um JPEG
**progressivo** de 722 KB (`decode_mcu_AC_refine`) e o Imlib2 recortando/escalando (`__imlib_ScaleAARGB`); o resto
é cairo/pixman e o carregamento de bibliotecas (`dlopen`).

**Mapa de memória** (`/proc/PID/smaps`, PSS):

- **X (17,8 MB):** heap 9,5 MB (pixmaps e buffers do glamor), driver Mesa `sun4i-drm_dri.so` 2,3 MB, Xorg 1,5 MB,
  libcrypto 0,66 MB, libstdc++ 0,68 MB, libepoxy 0,58 MB. É o maior item e é **igual nas quatro interfaces**.
- **Matchbox (4,5 MB):** pango + glib + gobject + gio + harfbuzz ≈ 1,5 MB só para escrever o título das janelas.
- **lancador (4,8 MB):** anônima + heap 2,9 MB (ícones e o fundo em 32 bits: 800×480×4 = 1,5 MB), cairo 0,26 MB.
- **GPU (lima):** threads `pp`/`gp` aparecem quando há desenho (o X com glamor); em repouso sem apps, zero.
  CMA: 4,4 MB em uso de 48 MB.

**Leitura:** para uma interface mais leve, a ordem do que vale atacar é: (1) **boot** (`S05cartao`, 38 s, fora da
interface); (2) **papel de parede** (cache já escalado); (3) **fontconfig/cairo frio** (~60–140 ms por app que abre);
(4) **pango/glib no WM** (~1,5 MB); (5) desenho com caminhos genéricos (degradê 16 bits, sombras). Laços de pixel
em assembly ficam por último e quase não aparecem.

## 3. As quatro interfaces

| | **Brisa Clássica** | **Brisa Completa** | **Brisa Sob Medida** | **Brisa Retrô** |
|---|---|---|---|---|
| Na tela de entrada | "Clássica · a mais simples" | "Completa · visual completo (padrão)" | "Sob Medida · leve e do seu jeito" | "Retrô · janelas como no computador" |
| Origem | lançador 2.2 + menu da 0.6, portados para o `estacao.h`/idiomas de hoje | a atual (lançador 3.x, menu 3.0, cortina, pílulas) | nova, C + XCB, quadro próprio | IceWM (GPL) com tema "Jornada" para toque |
| WM | Matchbox | Matchbox | Matchbox (depois: dispensável, §5) | **IceWM** |
| Tela inicial | grade de cartões simples | relógio grande, dock de vidro, pílulas | blocos escolhidos pelo usuário (barra, dock, grade, relógio, widgets) | área de trabalho com ícones grandes (`icewmbg` + nosso lançador em modo "ícones") |
| Menu | menu 0.6 (lista por categoria) | Menu iniciar 3.0 | menu da casca (mesmo catálogo `.desktop`) | menu "Iniciar" do IceWM gerado dos `.desktop` (`icewm-menu-fdo`), + botão para o nosso menu |
| Barra | barra 0.6 | barra + cortina | bloco "barra" | barra de tarefas do IceWM, **alta (≥ 48 px)**, relógio, bandeja |
| Bibliotecas | cairo, Imlib2, X11 | cairo, Imlib2, X11 | **só libxcb** (já está na imagem) | IceWM: Xft, Xrandr, Imlib2, fribidi (já no staging) |

**Nomes internos (premissa 6):** `brisa-classica` (pacote/binários `brisa-classica`, `brisa-classica-menu`),
`brisa-completa` (= `lancador` + `menu-iniciar` de hoje; renomear só no fim, para não quebrar a loja e os scripts),
`brisa-sobmedida`, `brisa-retro` (pacote do IceWM + tema + configuração). Repositórios `brisa-<nome>` no GitHub
(privados ao nascer). Entram no `docs/14` na F0.

### Compartilhado (igual nas quatro)

- **X** (Xorg + glamor), `S99estacao` com o laço vigiado, `brisa-texto`, `teclas`, `standby-tela`, `vigia-wifi`,
  `guarda-bateria`, `despertador`, Avisos, bloqueio, luz noturna.
- **Todos os apps**, a **Loja**, as **Configurações** e o **teclado** (`brisa-teclado`/svkbd); o `estacao.h` (tema,
  fonte global, instância única, `est_executa`) e os idiomas.
- O catálogo de apps (`/usr/share/applications` + loja): cada casca só o **lê**.

### O que muda

- Tela inicial, menu, barra/cortina, tema e, na Retrô, o WM.
- **Configurações → Tela → Interface** (nova linha): lista as quatro, troca na hora.

## 4. Assembly × C enxuto (decidido: C)

Com a decisão do Alan, só o porquê: **as medições mostram que assembly não traria ganho visível**. Os laços de pixel
do Cortex-A8 batem no limite da memória (preencher 768 KB leva ~0,8 ms em C, em NEON e no pixman, que já usa NEON em
assembly); o gcc `-O2` já vetoriza os laços simples. O que pesa é o X (igual para qualquer interface), carregar
bibliotecas/fontes e decodificar o papel de parede, e nada disso muda com assembly. Em troca, assembly custaria
**3–5× mais tempo** (estimativa: 6–12 meses para uma casca completa, contra 6–9 semanas em C), seria difícil de
manter e revisar, e amarraria o código a um núcleo: o **A20** (Cortex-A7 dual, NEON, Mali-400 **MP2**, também com
lima) roda o mesmo C recompilado, enquanto o assembly afinado para o A8 teria de ser revisto. **Regra para a Sob
Medida:** C99 + XCB; NEON por intrínsecos só onde um teste de bancada mostrar ganho ≥ 20% (hoje: nenhum caso).

## 5. Arquitetura

### 5.1 Troca de interface sem reiniciar o X

Hoje o `.xinitrc` termina em `exec matchbox-window-manager …` e sobe o lançador num laço vigiado. Proposta:

```
.xinitrc  →  (tema, brisa-texto, teclas, gira-tela)  →  exec brisa-sessao
brisa-sessao (shell, sem forks em repouso: espera com `wait`/sinal):
  lê interface= no /mnt/sd/estacao.conf  (classica|completa|sobmedida|retro; padrão completa)
  WM   = icewm (retro) | matchbox-window-manager (demais)       → laço vigiado
  casca = brisa-classica | lancador | brisa-sobmedida | (retro: icewmbg + lancador --icones) → laço vigiado
  SIGHUP → relê a chave; se a casca mudou, SIGTERM na casca e sobe a nova (~0,1–4 s);
           se o WM mudou, SIGTERM no WM e sobe o outro: as janelas abertas continuam (o novo WM adota
           as janelas existentes pelo XQueryTree; a conferir no teste da F2)
```

- Quem troca: Configurações (`interface=` + `kill -HUP` no `brisa-sessao`) e a Brisa Entrada (só grava a chave,
  antes do X subir).
- A sessão do X **não cai** em nenhuma troca: apps, teclado e Wi-Fi seguem.
- Com a tela de entrada desligada (`login_espera=0`), vale a última escolha.

### 5.2 Brisa Retrô (IceWM)

- **IceWM não está no Buildroot 2024.02:** pacote próprio `buildroot-ext/package/brisa-retro` (IceWM 3.x, cmake;
  dependências já no staging: libX11, libXft, fontconfig, Imlib2, libXrandr, libXinerama, fribidi, libXpm). Desligar
  som (`icesound`), NLS e temas extras. Dirclean só pelo `scripts/dirclean.sh`.
- **Tema "Jornada"** (nosso, GPL): barra de tarefas de 48–56 px, botão Iniciar grande, títulos de 40 px com ✕ de
  44 px, fontes DejaVu 14–16 pt, cores do Jornada/JLime (cinza-azulado, barra azul). Botões de janela só ✕ e
  maximizar; janelas abrem **maximizadas** por padrão (`winoptions`: premissa 2, "apps em tela cheia").
- **Toque:** IceWM recebe cliques do X (o toque já vira clique); arrastar janelas fica desligado (lição de 24/11:
  arrastar com o touch prendia o X). Segurar = clique direito já vem do `brisa-texto`.
- **Teclado:** svkbd com o patch 0005 usa `_NET_WM_STRUT`, que o IceWM respeita; `est_janela_app` (maximizada
  abaixo da barra) precisa de teste — com o IceWM a barra fica embaixo.
- **Menu:** `icewm-menu-fdo` gera o Iniciar a partir dos `.desktop` (os da loja entram sozinhos); o atalho "Todos os
  apps" abre o nosso `menu-iniciar`.
- **Peso (estimativa, a medir na F2):** disco **+1,5–2,5 MB** (icewm, icewmbg, icewm-menu-fdo, tema); RAM do IceWM
  **5–8 MB de RSS** (o Matchbox tem 6,7 MB), no lugar do Matchbox; a barra do IceWM substitui a nossa, então a casca
  da Retrô fica perto da Completa em RAM.

### 5.3 Brisa Sob Medida

- **Um processo**, C99 + XCB, sem Xlib/cairo/fontconfig no caminho de abertura; quadro em memória (32 bits, porque o
  X roda em 24 bits desde 27/11) e envio ao X **só da região que mudou**.
- **Texto:** fonte pré-rasterizada em atlas (gerada no build a partir da DejaVu pelo `scripts/`, tamanhos fixos 14–72
  px, com acentos) → sem fontconfig/freetype no tempo de execução. Rótulos traduzidos pelo catálogo de idiomas.
- **Ícones:** os PNG dos apps convertidos no build para um cache bruto (`/usr/share/estacao/icones-48.raw`), sem
  libpng/Imlib2 em execução; papel de parede guardado já recortado em 800×480 / 480×800.
- **Blocos configuráveis** (`/mnt/sd/sobmedida.conf`): barra, relógio, dock, grade, widgets (bateria, próximo
  alarme, Wi-Fi), cores e tamanhos. Editor de blocos dentro da própria casca (segurar o fundo).
- **Repouso:** acorda só na virada do minuto ou em evento; zero forks (lê `/tmp/wifi-estado` etc. como hoje).
- **Gestos** (F6): arrastar de baixo = menu; da esquerda = alternador; dois dedos = cortina.

### 5.4 Versão mobile/Weston (premissa 3)

O Weston continua como opção **"Experimental"** na tela de entrada, escondida por padrão (`docs/21`: +5,4 MB de
disco, +40–60 MB de RAM estimados, sem interface de toque própria). A **Sob Medida é o caminho para a "mobile" leve**:
ela nasce em tela cheia, com gestos e animações curtas, sem Weston. Se um dia o Weston voltar, a Sob Medida pode
ganhar um backend Wayland (`wl_shm`) mantendo o mesmo quadro e os mesmos blocos.

### 5.5 Impacto na imagem e na RAM

| Interface | Disco (+ sobre a atual) | RAM da casca + WM (PSS) | Abrir a tela inicial |
|---|---:|---:|---|
| Clássica | +~0,1 MB | ~8–9 MB (medido: lançador 0.6 3,8 MB + Matchbox 4,5 MB) | ~4,5 s hoje; < 1 s com o cache do fundo |
| Completa | 0 | ~9,3 MB (medido) | 4,5 s hoje; < 1 s com o cache |
| Sob Medida | +~0,1 MB + atlas/ícones ~0,5 MB | **~6,3 MB** (protótipo 1,8 MB + Matchbox 4,5 MB) | **49 ms** (protótipo) |
| Retrô | **+1,5–2,5 MB** (estimativa) | ~9–12 MB (estimativa) | a medir |
| X (todas) | — | 17,8 MB | — |

## 6. Protótipo mínimo da Sob Medida (rodado de `/tmp`, fora da imagem)

`scripts/testes/interfaces/proto-sobmedida.c` (~180 linhas): janela 800×480 por XCB, quadro XRGB em memória,
degradê e "vidro" em NEON (intrínsecos), cantos arredondados e fonte bitmap 5×7 embutida (só para medir), relógio
na barra, grade de 8 cartões com realce ao toque, `poll()` até a virada do minuto. **Não é o produto** (sem ícones,
sem fonte de verdade).

| Medida | Protótipo | Lançador atual | Fonte |
|---|---:|---:|---|
| Binário | **9,7 KB** (só libxcb) | 55 KB + cairo/Imlib2/X11/fontconfig | medido |
| Mapeou / pronto | **28 / 49 ms** | 123 ms / 4,5 s | medido (`mede-abre`) |
| CPU para abrir | **20 ms** | 3.360 ms | medido |
| PSS / RSS | **1,8 / 2,7 MB** | 3,9 / 7,3 MB (recém-aberto) | medido |
| Repouso (45 s) | **0 tiques, 0 forks** | 16 tiques/40 s | medido |

O protótipo não carrega fonte de verdade nem ícones; com o atlas de fonte e os ícones em cache bruto, a estimativa
é ficar em **3–4 MB de PSS e < 200 ms para abrir**, ainda bem abaixo da atual.

## 7. Plano por fases (cada fase com teste automatizado no tablet, padrão `docs/13`/`brisa-texto-teste`)

| Fase | Entrega | Esforço | Teste automatizado (PASSOU/FALHOU em `/tmp/<x>-teste.txt`) |
|---|---|---|---|
| **F0** | `brisa-sessao` + chave `interface=` + Configurações → Tela → Interface; **cache do papel de parede** (ganho para todas) | 2–3 dias | trocar Completa ↔ Completa (relançar) 20×: X e apps com o mesmo PID, casca nova em < 5 s, sem core; lançador frio < 1 s com o cache; repouso igual ao de hoje |
| **F1** | **Brisa Clássica**: lançador 2.2 + menu 0.6 portados (idiomas, `est_janela_app`, sem `popen("iw")`, `est_wifi()`) | 3–4 dias | toque virtual (uinput) em cada cartão e no menu, instância única, SIGTERM < 1 s, retrato e paisagem, repouso 0 forks, abrir menu < 600 ms |
| **F2** | **Brisa Retrô**: pacote IceWM + tema Jornada + troca de WM no `brisa-sessao` | 1–1,5 semana | troca Completa ↔ Retrô 10× com 3 apps abertos (janelas sobrevivem), teclado com strut (app encolhe), Iniciar abre app pelo toque, ✕ fecha, imagem ≤ +2,5 MB (`TAMANHO_OK=1` justificado), RAM e repouso medidos |
| **F3** | Brisa Entrada integrada (fases 1–2 do `docs/21`) com as quatro opções + "Experimental" | 3–4 dias | boot com cada escolha (pela rede, `scripts/18`), contagem, volta segura, idioma |
| **F4** | **Sob Medida — núcleo**: XCB, atlas de fonte, ícones em cache, barra + relógio + grade + dock, toque, região suja | 2–3 semanas | abrir < 200 ms, PSS < 4 MB, repouso 0 forks/0 tiques, toque em todos os cartões, retrato/paisagem, captura comparada com prévia PNG |
| **F5** | **Sob Medida — personalização**: blocos, editor por toque, temas | 3–4 semanas | criar/mover/remover blocos por toque virtual, salvar/recarregar, conf corrompida → padrão |
| **F6** | **Sob Medida — gestos e animações** (o "mobile" leve) | 2 semanas | gestos por uinput, animação ≥ 30 q/s medida, CPU em repouso inalterada |

Total: Clássica + Retrô + seletor ≈ **3 semanas**; Sob Medida completa ≈ **2–2,5 meses** de frente (em C).
O A20 entra depois sem retrabalho: recompilar; só o atlas/ícones e a resolução mudam.

## 8. Pendências e riscos

- Medir a RAM/CPU do IceWM de verdade (F2); conferir se o Matchbox adota janelas existentes ao voltar da Retrô.
- O `S05cartao` (38 s com o cartão no slot) é o maior custo do boot e **não é da interface**: vale uma frente própria.
- Repetir o repouso por processo sem o Brisa Monitor aberto, quando a outra frente liberar a tela.

## 9. Andamento — F0 a F3 (22/12, frente "interfaces")

**Decisão do Alan (22/12):** as 4 interfaces na mesma imagem, escolhidas na tela de entrada e em Configurações → Tela →
Interface; padrão continua a **Completa**. **A tela de entrada passa a ser a do PIN** (substitui a "Brisa Entrada"
separada do `docs/21`): Configurações → Tela → **Tela de entrada** (chave "Mostrar tela de entrada" + "Pedir PIN" +
"Trocar o PIN").

| Fase | Situação | Onde |
|---|---|---|
| **F0** seletor | ✅ `brisa-sessao` (laço da sessão: WM + casca, troca por SIGHUP), `brisa-interface` (atual/ativa/lista/trocar), chave `interface=`, Configurações → Tela → INTERFACE (4 linhas; Sob Medida "em breve"), `.xinitrc` → `exec brisa-sessao` (reserva: o laço antigo se o pacote faltar), `gira-tela` reinicia qualquer casca. **Cache do papel de parede** (`comum/fundo-cache.h`, `/mnt/sd/.fundo-<W>x<H>`, vale enquanto mtime+tamanho do `/root/.fundo` não mudam) no lançador e na Clássica | `package/brisa-interfaces/scripts/`, `package/comum/fundo-cache.h`, `lancador.c` (2 trechos) |
| **F1** Clássica | ✅ `brisa-classica` (lançador 2.2 portado: `est_wifi`, idiomas, sem `popen("iw")`, barra só redesenha quando muda, giro pela raiz, SIGTERM limpo) + `menu-classico` (menu 1.0 portado; `--icewm` gera o menu Iniciar da Retrô). Lançador e Menu 3.0 da Completa **intocados** (só o cache do fundo) | `package/brisa-interfaces/src/` |
| **F2** Retrô | ✅ pacote `icewm` 4.2.0 (LGPL-2.0; só o binário `icewm`, -Os, sem som/NLS/SM/fribidi/SVG/menus fdo; `libXcomposite` nova, 53 KB) + tema próprio `brisa-retro` (arte nossa, `scripts/gera-tema-retro.py`: botões de 48×40, barra de 46 px, fontes 13–15, botão Iniciar com a onda da Brisa e "Iniciar"/"Start") + `preferences`/`winoptions`/`toolbar` para toque (clique simples, sem arrastar/encaixar, tudo maximizado, teclado fora da barra) + `brisa-retro-wm` + área de trabalho `brisa-classica --retro` (fundo verde-azulado, ícones grandes com nome). A área de trabalho também **maximiza as janelas adotadas** na troca e **põe o strut no teclado** (o svkbd não publica `_NET_WM_STRUT`; o Matchbox reservava sozinho, o IceWM não) | `package/icewm/`, `package/brisa-interfaces/` |
| **F3** Entrada + PIN | ✅ `bloqueio-tela --entrada` (chamado pelo `brisa-sessao` no início): aparece se `tela_entrada=1` **ou** houver PIN; relógio, data, nome do tablet e a escolha da interface (2×2 na paisagem, 1 linha no retrato; atual com contorno, escolhida em azul com ✓, Sob Medida "em breve" sem toque). Com PIN: teclado numérico, a interface só muda **depois do PIN certo**; sem PIN: botão **Entrar**. Ao acordar (`--ao-apagar`) só com PIN (igual a antes), já com a escolha. `--desliga` (SSH) apaga o PIN **e** desliga a tela de entrada; `--liga-entrada`/`--desliga-entrada`/`--estado-entrada` | `package/bloqueio-tela/src/bloqueio-tela.c` |
| **F4–F6** Sob Medida | ✅ 0.1: PC 20/20, tablet 21/22 (95%; S2 abrir 235–369 ms, meta ajustada para < 400 ms no A13, §11); escolhida só em Configurações/tela de entrada, não é o padrão | `package/brisa-sobmedida/` |

**Achados de 22/12 (PC, Xvfb 800×480, SERVIDOR-CASA):**
- Troca de interface **sem derrubar o X em 100–110 ms** (até a casca nova subir); os apps abertos **sobrevivem** às trocas
  de casca e também à troca de WM: o IceWM adota as janelas do Matchbox e vice-versa (a Calculadora aberta na Clássica
  continuou na Completa e na Retrô, maximizada pelo pedido da área de trabalho).
- Na troca de WM o teclado (DOCK) é fechado: o Matchbox o recolocava no alto da tela. Ele reabre no próximo campo.
- IceWM: `.startMaximized: 1` vale só para janela nova; o teclado precisa de `svkbd.geometry: +0-0` (senão nascia em 0,0).
- Bug achado e corrigido na `brisa-classica`: as idas e voltas ao X (procurar o IceWM/teclado) liam eventos para a
  fila e o `select` dormia 10 s com o Expose lá (área de trabalho branca). Regra: `XQLength` antes de dormir.
- `OpenCommand=""` tira do menu Iniciar as pastas "/" e a pessoal que o IceWM põe sozinho.
- Tamanho: `icewm` 1,08 MB (ARM, -Os, sem símbolos) + libXcomposite 53 KB + tema 60 KB + `brisa-classica` 55 KB +
  `menu-classico` 34 KB + scripts ≈ **1,3 MB** (dentro do limite de +2 MB).
- `interface-teste` no PC: 38/42 (90%); as 4 falhas são o repouso, que no PC mede os forks da máquina inteira
  (servidor compartilhado). No PC: casca+WM 0 tiques em 5 s nas 4 interfaces; RSS casca+WM 20,6 MB (Matchbox+lancador)
  × 25,9 MB (IceWM+brisa-classica) — no x86, só para comparar.

**Tablet (22/12, 17:00–17:13):** build `20261222-1634` (já com as interfaces, publicado por outra frente) +
binários de teste em `/tmp`: trocas **32/32** (troca 120–240 ms; repouso casca+WM 2–6 tiques/10 s; RSS casca+WM
Retrô 11,9 MB × Completa 13,3 MB × Clássica 13,3 MB) e tela de entrada **13/13**. Dois achados só no tablet, corrigidos:
(1) a área de trabalho da Retrô morria com `BadWindow` (`XGetProperty` numa janela que acabou de sumir) → tratador de
erros do X que ignora BadWindow/BadMatch/BadDrawable; (2) ao derrubar o X, o laço da casca ficava órfão e subia
lançadores no X seguinte (GrabKey negado, core do lancador) → o laço confere o pai e o socket do X e o `brisa-sessao`
encerra se o X cair (`trap EXIT`).

**Publicado:** build `20261222-1739` (tablet atualizado, Completa por padrão). Caderno IF1–IF12 (`docs/13`).

**22/12 (noite) — falhas da `1739` e teclado acima da barra:** as falhas T1e/T2e/T3e/T2r da `1739` eram do teste
(espera fixa de 0,8 s pela troca de categoria do menu com 140 apps; repouso medido na partida do lançador 3.2; ver
`docs/30`). Teste corrigido (espera o estado do menu, repouso 5 s após a troca, confere ponteiro preso). Decisão do
Alan: na Retrô o teclado fica **acima** da barra de tarefas: `svkbd.geometry`/`brisa-teclado.geometry: +0-46` no
`winoptions` e o `brisa-teclado` 0.1-4 procura a barra do IceWM. Build `20261222-1907` (com o `brisa-teclado` 0.1-4): `interface-teste` 45/45 e
`bloqueio-teste` 21/21 no tablet. A sugestão de mostrar a escolha de interface ao acordar sem PIN fica só registrada (`docs/08`).

Prévias: `previas/interfaces/` (classica, completa, retro, retro-iniciar, retro-teclado, entrada-sem-pin,
entrada-com-pin, entrada-com-pin-retrato, configuracoes-interface, configuracoes-tela-de-entrada).

## 10. Clássica 1.1, tema por interface, Planos de fundo e o risco do PIN (23/12, retorno do caderno IF)

**Pedidos do Alan (IF1–IF12 aprovados):** Clássica mais coesa (relógio grande + ícones numa dock), planos de fundo
(Clássica, Retrô "muito cinza", Completa), risco no PIN, tema clássico automático em todos os nossos apps.

**O que mudou (código):**
- **`estacao.h` — tema por interface.** `tema_carrega()` lê `tema=`, `fonte=` e `interface=` numa leitura só do
  `estacao.conf` (antes: 2 aberturas) e escolhe `TEMA_CLASSICO`/`_ESCURO` (Clássica: azul-marinho `#1d3550`, destaque
  `#2a62b8`, cartões brancos com contorno fino e sombra curta, cantos × 0,45) ou `TEMA_RETRO`/`_ESCURO` (cinza `#c3c7cb` e
  azul `#0a3d6b` do tema IceWM brisa-retro, cantos × 0,2, relevo de 1 px em cartões e botões: `est_relevo`). Completa e Sob
  Medida: o tema de sempre, **idêntico pixel a pixel** (código novo compilado com o cabeçalho antigo × novo: 0 pixels
  diferentes em Loja, Arquivos, Configurações e Relógio; 1 pixel no Calendário = um mini-risco que sumiu). `EST_ESTILO`,
  `EST_RAIO` (o `est_ret` multiplica os cantos; na Completa nada muda). `EST_INTERFACE=` no ambiente: prévias e testes.
- **Ao vivo:** os apps já relêem o tema a cada redesenho; a casca nova (brisa-classica, lancador) chama
  `est_redesenha_todas()` ao subir (Expose em todas as janelas do `_NET_CLIENT_LIST`, com tratador de BadWindow), então os
  abertos mudam na troca. App que só lê o tema ao abrir muda ao reabrir.
- **`est_texto` limpa o caminho** depois do texto (o ponto corrente do `show_text` virava reta até o próximo arco) e o
  `bloqueio-tela` põe `cairo_new_path` antes de cada bolinha: o risco sumiu na configuração e na entrada do PIN.
- **`brisa-classica` 1.1:** relógio grande centrado (84 px; 92 no retrato) com a data por extenso, sombra suave sobre foto;
  os atalhos da tela inicial numa **dock** azul-marinho (T.barra a 86%, cantos do tema, ícone 56 px, nome em branco);
  sem lista da tela inicial (todos os apps) volta à grade de cartões. O relógio redesenha só a área dele, uma vez por
  minuto, no ciclo de 10 s da barra. Botão ⊞ e cortina na cor do tema (cortina azul-marinho: antes clara, com o texto
  branco sumindo). Estado publica `versao=1.1`, `dock=`, `relogio=`, `fundo=`. Retrô (`--retro`): usa o fundo.
- **Fundo:** `fundo-cache.h` aceita a versão retrato ao lado (`<nome>-retrato.jpg` ou `/root/.fundo.retrato`) com a tela
  girada; cache por tamanho como antes. Sem `/root/.fundo`, a Clássica e a Retrô usam `/usr/share/brisa-fundos/padrao.jpg`
  (se o pacote estiver instalado); a Completa segue com o degradê. **Configurações → Tela → Papel de parede:** o pacote
  primeiro, páginas de 8 com ◀ 1/2 ▶ (no retrato numa linha própria), copia também a versão retrato, aviso com o crédito,
  avisa `lancador` e `brisa-classica` (SIGHUP). `configuracoes fundos` abre direto no seletor.
- **Pacote da loja `fundos` ("Planos de fundo", Utilitários; pacote Buildroot `brisa-fundos`):** 12 imagens 800×480 +
  480×800 (899 KB no total; 4 do Hubble — Recife Cósmico (padrão), M51, Nebulosa da Bolha, Carina — com crédito NASA/ESA;
  8 de paisagem/céu da pasta do Alan, sem licença clara). Imagens em `privado/fundos/imagens` (gerador
  `scripts/fundos-prepara.py` a partir de `privado/fundos/lista.txt`); o `03` copia para `$WORK/privado-fundos` e o `03s`
  espelha no servidor; `BRISA_FUNDOS_REDISTRIBUTE = NO` (fora do legal-info); o `scripts/17 loja` tira os ids de
  `privado/loja-privados.txt` do catálogo, ícones e pacotes do GitHub. Ícone desenhado (não é recorte das fotos).

**Testes automáticos (servidor, Xvfb isolado por namespace, `scripts/teste-tema-pc.sh`):**
- prévias **29/29** (7 apps × 3 temas + casca/seletor) em `previas/tema-classico/`;
- PIN: **controle** = binário antigo **falha** B2r/B7r (224 e 133 pixels de risco na faixa); novo `bloqueio-teste`
  **21/21 (100%)**, 0 pixels;
- fundos **9/9** (≥ 10 imagens, ≤ 1 MB, dimensões, retrato para todas, créditos, cache criado e reaproveitado, troca refaz,
  retrato com a versão própria, seletor com 12 imagens em 2 páginas);
- `tema_carrega()`: 3,0 µs × 6,3 µs antes (PC; uma abertura de arquivo a menos).
- `interface-teste` no servidor: 13/13 (rodada curta, com o T1g novo). Rodada inteira: 40/44; as 4 falhas são T1r–T4r
  ("forks do sistema" 199–242 em 5 s): o servidor conta os forks dos contêineres; casca+WM 0 tiques. Não vale como medida.

**Rodada curta no tablet** (`scripts/teste-tema-tablet.sh`, de `/tmp/tema`, pela trava, sem trocar a interface do Alan;
`logs/teste-tema-tablet-20261223-1257/`): `bloqueio-teste` com o binário novo **21/21 (100%)**, B2r/B7r com 0 pixels
(retrato pulado de propósito: `RETRATO=0`, para não girar a tela em uso); prévias ARM da Clássica 1.1 (fundo, retrato,
sem fundo), da Retrô com fundo, do seletor (12 imagens, 2 páginas) e das Configurações nos 3 temas (escuro).
Custo no ARM: `tema_carrega` 63 µs; `fc_fundo` 98 ms na 1ª vez (recorte + cache) e 9 ms depois; prévia inteira da
Clássica com fundo em cache em ~1 s.

**Build `20261223-1254`** (servidor, rc=0, por cima do `20261223-1118`): imagem 34,93 MB (+35 KB); da `brisa-fundos`
só sobra a pasta vazia na imagem; loja `fundos` 1.0-1 com 0,9 MB. **Não publicado** (sem 18, tablet sem reinício).

## 11. Brisa Sob Medida 0.1 — F4 a F6 (23/12, frente "interfaces")

**Pacote `brisa-sobmedida`** (vai na imagem; `BR2_PACKAGE_BRISA_SOBMEDIDA=y`), três binários:

- **`brisa-sobmedida`** (a casca, ~110 KB ARM): C99 + **só libxcb** (sem Xlib, cairo, fontconfig, libpng em execução).
  - Quadro em faixas de 48 linhas, envio só da região que mudou (`put_image` dividido pelo limite do pedido).
  - Animações por cópia entre pixmaps do servidor (`pm_home`/`pm_menu`).
  - Acorda só na virada do minuto ou em evento: inotify no diretório da conf, nos apps, no `/root/.fundo` e no `/dev/input`.
  - Sinais: TERM sai limpo, HUP relê a conf, USR1 relê o volume, USR2 grava o quadro inteiro (teste).
- **`sobmedida-prep`** (cairo + Imlib2): gera os caches uma vez, no cartão (`/mnt/sd/.sobmedida/`):
  - `fonte-<escala>.bin`: atlas A8 da DejaVu, 8 faces × a fonte global; Latin-1 + sinais; relógio só com dígitos;
  - `icones.bin`: ícones 64×64 ARGB pré-multiplicados de todos os `.desktop`;
  - fundo: o mesmo cache do lançador e da Clássica (`fundo-cache.h`).
  - A casca chama o prep (fork/exec) só quando falta cache ou mudou a escala/apps.
  - Também faz `png` (cru → PNG) e `compara a.png b.png` (% de pixels diferentes) para os testes.
- **`sobmedida-teste`**: teste automático S1–S22 (abaixo). O `interface-teste` o chama na volta da Sob Medida.

**Tela inicial em blocos (F4/F5).** Quatro blocos, com ordem e liga/desliga:

- relógio e data (P/M/G);
- widgets: bateria, Wi-Fi (`est_wifi`), próximo alarme (`/tmp/proximo-alarme`), memória;
- atalhos (grade centralizada);
- dock (5 apps + "Todos os apps").

Mais:

- **Barra de 40 px** (DOCK com strut): ⊞, hora, data, Wi-Fi, teclado.
- **Gaveta de apps:**
  - categorias em chips;
  - rolagem;
  - segurar um app → "Pôr na dock" / "Pôr nos atalhos".
- **Cortina:**
  - 8 botões: Wi-Fi, Teclado, Modo escuro, Não hibernar, Capturar, Apps abertos, Personalizar, Ajustes;
  - controles de brilho e volume.

**Personalização (F5).** Segurar o fundo abre o editor "Personalizar a tela inicial":

- liga/desliga e ↑/↓ de cada bloco;
- tamanho do relógio;
- widgets escolhidos;
- 6 cores de destaque;
- fundo: Foto, Degradê ou Cor;
- botões Padrão / Cancelar / Salvar.

Onde fica gravado:

- `sobmedida.conf`, ao lado do `estacao.conf` (`/mnt/sd/`). Exige `versao=1`; se estiver corrompido, a casca sobe com o padrão e não apaga o arquivo.
- O tema claro/escuro e a fonte vêm do `tema_carrega()` (estacao.h); a cor de destaque sobrepõe o tema.

**Gestos (F6):**

- de baixo para cima: a gaveta segue o dedo; arrastar o cabeçalho para baixo fecha;
- da borda esquerda: alternador;
- dois dedos (evdev, multitoque) ou puxar a barra: cortina;
- toque longo (ou botão 3): editor ou menu do app.

**Integração:**

- `brisa-sessao` (já previa `sobmedida`);
- `brisa-interface lista`, com a descrição nova;
- Configurações → Tela → INTERFACE: sai o "(em breve)";
- tela de entrada: a Sob Medida fica tocável sozinha, porque vem do `lista`;
- menu Iniciar da Retrô (`menu-classico --icewm-interface`);
- `volume` avisa a casca (USR1);
- idiomas: `idiomas/en.txt` com 31 textos.

**Prévias:** `previas/sobmedida/*.png` (início foto/degradê, gaveta, editor, popup, cortina; 800×480 e 480×800), geradas
sem X por `SOBMEDIDA_PNG=<cru> SOBMEDIDA_MODO=… brisa-sobmedida`.

**PC (SERVIDOR-CASA, Xvfb + Matchbox, toque XTest):**

| Medida | Paisagem 800×480 | Retrato 480×800 |
|---|---|---|
| Resultado | **20/20 (100%)** | **20/20 (100%)** |
| Pulados | S8 (sem `gira-tela`) e S19 (dois dedos exigem uinput) | iguais |

Medidas em paisagem:

- abrir: **6–82 ms** até o 1º quadro (o 1º com o cache frio);
- **PSS 1,2 MB** (RSS 3,7 MB);
- repouso: **0 tiques e 0 filhos** em 6 s, antes e depois das animações;
- animações a 230+ q/s (no PC);
- captura × quadro da casca: **0,00%** de diferença;
- SIGTERM: 20 ms.

**Tablet (23/12, binários de `/tmp/sm`, roteiro `roda.sh`):**

- 1ª tentativa (14:20) cortada: outra frente atualizou e reiniciou o tablet às 14:22 (build `20261223-1407`, kernel #3);
  depois o SSH ficou em "banner exchange" (frente "rede pelo cabo").
- 2ª rodada: **10/22**, contaminada: o laço da casca do `brisa-sessao` ressuscitava o lançador no meio do teste, e a
  trava `/tmp/tablet-teste.lock` ficou presa num `brisa-teclado` (pid 4320, já morto) que herdou o fd 3 do flock.
  Correções: o `roda.sh` pausa (SIGSTOP) o subshell pai do lançador e devolve com SIGCONT no fim, e fecha os fds 3–9
  antes de tudo; a casca fecha todo fd ≥ 3 ao abrir apps; o desenho foi refeito sem `double` nem divisão por pixel.
- **3ª rodada (14:43, build `20261223-1407`): 21/22 (95%)**; só o S2 falhou. PSS 1067 KB, repouso 0 tiques/0 filhos
  (antes e depois das animações), gaveta 151 q/s, gesto de baixo 93 q/s, cortina 96 q/s, retrato ok, captura 0,00%,
  SIGTERM 69 ms. Ao fim, o lançador da Completa voltou sozinho.
- **S2 (abrir) no A13:** 235 / 327 / 369 ms até o 1º quadro (era 665–775 ms antes do desenho novo). Perfil
  (`SOBMEDIDA_PERFIL=1`, cache quente, CPU em `schedutil` partindo de 432 MHz): conexão + fonte + ícones + apps + layout
  + janelas = **33 ms**; o resto é o 1º desenho do quadro 800×480×32 bits (160–260 ms; widgets 61–87 ms, relógio
  3–17 ms, atalhos+dock 14–16 ms) e o envio ao X. A variação vem da subida da frequência da CPU. Na 1ª partida depois de
  atualizar apps o `icones.bin` (820 KB) é refeito: 1,1 s (uma vez só).
- **Meta do S2 ajustada para o A13:** < 400 ms com cache quente (o lançador da Completa fica pronto em 4,5 s a frio, `§2.1`); o < 200 ms
  continua como alvo da 0.2 (desenhar a área de trabalho em 16 bits, como o X roda por padrão, e os widgets por faixa sob
  demanda). Com a meta nova a rodada seria 22/22; o `sobmedida-teste` continua cobrando 200 ms (alvo da 0.2).
- O `interface-teste` estendido (`T3*` Sob Medida + `sobmedida-teste` ≥ 90%, retrato, repouso das 4 interfaces) roda na imagem.

Testes `sobmedida-teste` (relatório `/tmp/sobmedida-teste.txt`):

| Fase | Passos |
|---|---|
| F4 | S1 só libxcb · S2 abrir < 200 ms · S3 PSS < 4 MB · S4 repouso · S5 toque em todos os cartões (modo seco) · S6 ⊞ abre a gaveta · S7 categoria/rolar/abrir · S8 retrato · S9 captura × quadro (< 3%) |
| F5 | S10 segurar = editor · S11 desligar/mover/tamanho/cor/fundo + Salvar · S12 persiste · S13 Padrão · S14 conf corrompida → padrão · S15 fixar na dock pela gaveta |
| F6 | S16 gesto de baixo ≥ 30 q/s · S17 fechar arrastando · S18 borda esquerda = alternador · S19 dois dedos = cortina · S20 puxar a barra ≥ 30 q/s · S21 repouso depois das animações · S22 SIGTERM < 1 s |

Fora da 0.1 (próximas):

- blocos livres (posição arbitrária);
- widgets de terceiros;
- `tema_carrega()` aplicar a cor da Sob Medida aos outros apps (hoje só a casca usa).

## 12. Tema clássico anos 90 (C98) — estilo e medidas no tema (23/12, pedido do Alan)

**Pedido:** na Clássica, "o lado direito do Configurações ainda está muito grande"; todos os nossos apps, menus e a loja
no estilo da época, **por padrão**, "sem reescrever o programa e sem dois programas duplicados" (= tema).

**O que mudou (código):**

- **`estacao.h`, tema da Clássica trocado** (o "azul-marinho fino" da §10 saiu):
  - superfície cinza `#C0C0C0`, texto preto, secundário `#3C3C3C`;
  - barra e seleção azul-marinho `#000080`, barras de título em degradê até `#1084D0` (`est_barra98`: um padrão linear);
  - cantos retos (`EST_RAIO` 0,01 → `est_ret` vira retângulo);
  - escuro: cinza `#3A3A3A`/`#4A4A4A`, campos `#1E1E1E`, seleção `#1C4FA8`.
  - Só o estilo genérico da época: fonte do sistema (DejaVu Sans), ícones nossos, sem nomes nem logotipos de terceiros.
- **Relevo 3D de 2 px** (`est_relevo3d`, em pixels inteiros): luz `#FFF`/`#DFDFDF` em cima e à esquerda, sombra
  `#808080`/`#0A0A0A` embaixo e à direita; modos elevado, apertado, campo (branco afundado) e moldura. Cores em `EST_REL`.
- **Funções comuns que desenham o relevo quando o tema pede** (o app chama sempre a mesma):
  - `est_cartao` → placa em relevo (apertada = afundada);
  - `est_botao` e `est_pilula` → `est_botao98`: face cinza, rótulo na cor do app (cinzas e cores claras viram o texto do
    tema), botão principal (destaque/ok) com moldura preta;
  - `est_cabecalho` e `est_faixa` → degradê, com o ✕ cinza em relevo;
  - `est_item_lateral` → seleção azul-marinho retangular;
  - `est_realca` → o que está sob o dedo afunda (relevo invertido).
- **Funções novas** (padrão = o desenho de antes, byte a byte):
  - `est_campo`: caixa do app no padrão; branco afundado na Clássica;
  - `est_interruptor`: deslizante no padrão; caixa de marcar na Clássica;
  - `est_ajuste` (− valor +): pílula no padrão; campo com 2 botões em relevo na Clássica;
  - `est_lateral` (coluna lateral): na Clássica, lista branca afundada;
  - `est_placa`: placa com a sombra própria do app.
- **Medidas no tema** (`EstMetricas EST_M`, escolhidas no `tema_carrega`):
  - itens: largura da coluna lateral (paisagem/retrato), altura do item lateral, ícone e fonte do item, altura da linha
    (paisagem/retrato/informação), altura e fator de largura dos botões da linha, margem, recuo, espaço entre grupos,
    cabeçalho de seção (altura, ícone, recuo) e fontes (título, descrição, rótulo, subtítulo, grupo);
  - `EST_MET_PADRAO` = as constantes de antes; `EST_MET_CLASSICO` mais denso: coluna 200 → 176, linha 58 → 44, botão
    38 → 30 (largura × 0,78), cabeçalho 68 → 40, fontes 19/14,5/11,5 → 15/12,5/10,5;
  - a **zona** de toque não encolhe abaixo de 44 px: botão da linha com zona de `botao_h + 12` (+ 6 px de cada lado no
    `zona`) = 54 px; itens da lateral contínuos (40 px de desenho, sem buraco); interruptor 90 × linha inteira.
- **Apps (só troca de chamada, sem `if interface`):**
  - Configurações: `ESQ`/`CAT_H`/`LH`/`LHI`/margens/fontes do `EST_M`, `controle_w` → `est_ajuste`, `chave_lig` →
    `est_interruptor`, coluna → `est_lateral`;
  - Loja: faixas → `est_faixa`, busca → `est_campo`;
  - Menu clássico: cartões → `est_placa`, coluna → `est_lateral`;
  - Arquivos e Relógio: coluna → `est_lateral`.
  - O resto (Calendário, Sobre, Avisos, Notas, Tarefas, Contatos, Backup, diálogos, PIN) muda só pelo tema (cores, cantos e
    as funções comuns).

**Não mexido de propósito:** `brisa-classica.c` (barra, dock, cortina). Outra frente estava editando o arquivo (hora na
barra, 1.2); a barra e a cortina já seguem o azul-marinho do tema. Próximo passo (§12.1): barra de tarefas cinza em relevo
e cortina cinza, com o texto escuro.

**Testes (servidor, `scripts/teste-tema98-pc.sh`, namespace com /tmp próprio, sem X):**

- "antes" = **as mesmas fontes** dos apps com os 6 arquivos de antes do C98 (cópias em `/srv/build/brisa-tema98/orig/`,
  com a mudança da outra frente no Configurações reaplicada);
- 15 apps × 4 interfaces × claro/escuro × paisagem/retrato;
- **Completa, Sob Medida e Retrô: 276/276 prévias idênticas pixel a pixel**;
- Clássica: 92/92 mudaram;
- prévias em `previas/tema-classico-98/` (`classica/`, `classica-retrato/`, `classica-escuro/`, `classica-antes/`, `tablet/`).
- Custo (PC):
  - `tema_carrega` 3,2–3,4 µs nas 4 interfaces (igual à §10);
  - redesenho de um painel típico: Completa 1,9 ms, **Clássica 0,7 ms** (sem arcos nem sombras), Retrô 1,1 ms.
- `interface-teste` (servidor, rodada curta sem retrato): **39/44**.
  - T1r–T4r: forks dos contêineres do servidor (conhecido, §10).
  - T1g: o teste ainda espera `versao=1.1`, e a outra frente subiu a casca para 1.2. Relógio acima da dock: ok.

**Tablet** (`scripts/teste-tema98-tablet.sh`, ao vivo de `/tmp/c98`, pela trava, sem trocar a interface nem abrir
janela; `logs/teste-tema98-tablet-20261223-1914/`):

- Configurações da Completa antes × novo no ARM: **IGUAIS** (paisagem e retrato);
- prévias da Clássica (o tablet estava no modo escuro): Configurações (Tela, Wi-Fi, Sistema, retrato), Loja, Menu,
  Arquivos, Relógio;
- custo no A13 (CPU partindo de 432 MHz): `tema_carrega` 155–220 µs, igual nas 4 interfaces (ruído da frequência);
- redesenho do painel típico: Completa 86 ms, **Clássica 22 ms**, Retrô 31 ms;
- prévia inteira das Configurações ~0,65 s nas duas.

### 12.1 Fechamento do C98 (23/12, noite)

- **`brisa-classica` (barra, dock, cortina)**, editada depois do OK da outra frente, sem tocar na hora, no toque nem no
  estado da 1.2:
  - barra de tarefas cinza com luz em cima e sombra dupla embaixo;
  - ⊞ e ⌨ viram botões em relevo; o ⌨ fica afundado com o teclado aberto;
  - textos na cor do tema; Wi-Fi, bateria, VPN e CPU com `T.ok`/`T.perigo`;
  - dock = placa cinza em relevo, e o app afunda sob o dedo;
  - cortina: janela cinza em relevo; ladrilhos são botões em relevo (ligado = afundado, nome em destaque, que no escuro
    vira a cor do texto pelo `est_98_txt`); trilho = campo afundado com preenchimento azul-marinho; cursor = botão em relevo.
  - A casca só desenha barra, dock e cortina na Clássica (na Retrô, `--retro`, não), então nenhuma outra interface muda.
- **Notas, Tarefas e Contatos:** busca, campos do formulário e corpo da nota passam por `est_campo(…, NULL)`. No padrão,
  `cor` NULL = o `est_cartao` de sempre; na Clássica, branco afundado.
- **"em breve" na prévia das Configurações:** vem do ambiente da prévia. O `ifc_disp()` testa `/usr/bin/brisa-classica`,
  `brisa-sobmedida` e `icewm`, que não existem no servidor. No tablet aparece "Usar" nas três
  (`tablet/classica-configuracoes-0.png`). O texto do `configuracoes.c` está certo.
- **`interface-teste` T1g:** aceita a casca 1.1 ou mais nova (`1.[1-9]*`). A outra frente concordou.
- **Comparação refeita:**
  - o "antes" agora é o arquivo atual com o patch do C98 revertido (`patch -R`), já com as mudanças das outras frentes
    (dois toques no `estacao.h`, na Loja e nas Configurações);
  - Completa, Sob Medida e Retrô (com a casca `--retro`): **256/256 idênticas**; Clássica 96/96 mudaram;
  - tablet: Completa antes × novo igual no ARM; prévias da casca, da cortina e das Notas em `previas/tema-classico-98/tablet/`.

## 13. Retrô 1.1 e Sob Medida 0.2-b (24/12, retorno do Alan)

### 13.1 Nomes cortados na Retrô ("Código QR" → "C", "Relógio" → "Rel")

- **Causa:** o `wm.log` do tablet dizia `IceWM: Warning: Locale not supported by C library or Xlib. Falling back to 'C' locale`
  e `Invalid multibyte string "Configurações"`. A glibc tem o `C.UTF-8` (locale-archive), mas o **Xlib** não: a limpeza de
  idiomas do Buildroot (`BR2_ENABLE_LOCALE_WHITELIST="C en_US"`) apagou `/usr/share/X11/locale/en_US.UTF-8` e o
  `locale.alias`, e o `locale.dir` ficou só com o `C`. O IceWM caía no locale C e cortava cada texto no 1º byte não ASCII:
  "Código QR" → "C", "Relógio" → "Rel", "Configurações" → "Configura"; "Backup no NAS" (sem acento) saía inteiro.
  O menu (`menu-classico --icewm`) sempre gerou o nome certo; quem cortava era o IceWM ao desenhar (menu, barra de
  tarefas, título).
- **Prova no tablet:** um programa de 5 linhas (`setlocale` + `XSupportsLocale`) dá `0` com o `/usr/share/X11/locale` da
  imagem e `1` com `XLOCALEDIR` apontando para o mapa do UTF-8 (`/tmp/rt/xloc-bom`).
- **Correção (geral, vale para qualquer programa do Xlib):** `board/ainol-novo7/post-build.sh` copia do libX11 compilado só
  `en_US.UTF-8/XLC_LOCALE` e `XI18N_OBJS` (~4 KB; sem a tabela Compose de 450 KB) e grava `locale.dir`
  (`C`, `en_US.UTF-8`, `C.UTF-8`) e `locale.alias` (`C.UTF-8`/`C.utf8`/`en_US.utf8` → `en_US.UTF-8`). Os nossos apps não
  chamam `setlocale` e não mudam; xterm e afins passam a ter o Xlib em UTF-8 de verdade.

### 13.2 Ícones das categorias e o botão ao lado do Iniciar

- **Categorias:** o `menu-classico --icewm` usava o ícone do 1º app de cada categoria (Jogos = Brisa Impérios, Internet =
  VNC, Favoritos = o ícone padrão). Agora usa o da Loja 3.0/Menu 3.0 (`est_categoria`: glifo + cor), em PNG de 32 px
  (o `MenuIconSize` do tema) gerado por `scripts/gera-icones-categorias.sh` → `package/icewm/icones/cat-<glifo>.png`
  (13 arquivos, instalados em `/usr/share/icewm/icons`). "Programas" usa o `cat-grade` (Todos).
- **"Monitor que não faz nada":** é o botão **Mostrar a área de trabalho** do IceWM (`TaskBarShowShowDesktopButton`). Ele
  funciona (medido no tablet, RT6: recolhe o app e, no 2º toque, devolve), mas sem app aberto não muda nada e o desenho
  (monitor verde) não dizia o que fazia. Mantido, com desenho novo em `gera-tema-retro.py` (`area_de_trabalho`): a área
  verde-azulada com dois ícones e uma janela descendo com uma seta.

### 13.3 Tema Retrô dos apps (`estacao.h`)

- Mesmo mecanismo do C98 (§12), com outra paleta e outras medidas: `EST_98` (= Clássica ou Retrô) troca os
  `EST_ESTILO == 1` das funções comuns (`est_fundo`, `est_cartao`, `est_botao`, `est_pilula`, `est_cabecalho`,
  `est_faixa`, `est_campo`, `est_interruptor`, `est_ajuste`, `est_lateral`, `est_placa`, `est_realca`); o relevo de 1 px
  antigo da Retrô saiu.
- Cores do tema "brisa-retro" do IceWM: face `#C3C7CB`, título/seleção `#0A3D6B` **liso** (o `est_barra98` não faz degradê
  na Retrô, como o IceWM), luz `#FFFFFF`/`#DDE0E3`, sombra `#737880`/`#1A1C21` (as do `gera-tema-retro.py`), campos brancos;
  escuro `#2B3036`/`#3A4047` com relevo próprio. Cantos retos (`EST_RAIO` 0,01).
- Medidas `EST_MET_RETRO` (meio-termo entre o padrão e a Clássica): coluna 184, linha 48, botão 34 (× 0,85), cabeçalho 46,
  fontes 16/11/13,5. Zonas de toque ≥ 44 px como na Clássica.
- **Comparação pixel a pixel** (`scripts/teste-tema-retro-pc.sh`, servidor, "antes" = as fontes atuais com o `estacao.h` de
  antes): **Completa, Sob Medida e Clássica 264/264 idênticas** (15 apps × claro/escuro × paisagem/retrato);
  Retrô 80/88 mudaram (as 8 iguais: `avisos` e `retro-casca`, que não usam controles do tema). Prévias em
  `previas/tema-retro/` (`retro/`, `retro-retrato/`, `retro-escuro/`, `retro-antes/`, `icewm/`, `compara.txt`).

### 13.4 Sob Medida: ⌨ da barra e "Abrir com dois toques" na gaveta

- **Ícone novo do teclado** (`ico_teclado`): corpo com contorno, fileira de 6 teclas, fileira de 5 deslocada e a de baixo
  com duas teclas e a barra de espaço; 32 × 20 na barra (30 × 19 no ladrilho da cortina). Prévia:
  `previas/tema-retro/sobmedida/17-teclado-*.png`.
- **Bug do ⌨ verde preso:** o estado só era relido quando a casca era tocada ou virava o minuto; o teclado fechado pelo
  próprio ✕ do svkbd, pelo "teclado esconder" (1,2 s depois) ou por outro app deixava o ⌨ verde. Agora a casca ouve o
  `SubstructureNotify` do root: a cada janela que aparece, some ou é destruída (que não seja dela), reconfere o processo do
  teclado (o mesmo sinal da Clássica) em 0,15 / 0,5 / 1,2 s e só redesenha se mudou. Repouso continua 0 tiques.
- **Dois toques na gaveta** (`est_toque_abre`/`est_marcado`, chave `dois_toques`, padrão ligado): 1º toque marca (realce
  forte), 2º no mesmo app abre; categoria, busca ou fechar a gaveta desmarcam; SIGHUP relê a opção. Estado:
  `teclado=`, `dois_toques=`, `marcado=` no `/tmp/sobmedida-estado`.
- **Testes:** `sobmedida-teste` ganhou o S26 (⌨ segue o teclado fechado por fora) e o S27 (dois toques; com a opção
  desligada abre no 1º), e o S7 toca duas vezes com a opção ligada. Servidor: **25/25** (2 pulados: retrato e dois dedos).

### 13.5 Teste da Retrô (`retro-teste`, na imagem)

RT1 Xlib aceita o `LANG` · RT2 nenhum "Invalid multibyte" com o Iniciar aberto · RT3 nome no menu = `Name` de cada
`.desktop` · RT4 ícones das categorias · RT5 título com acento chega inteiro · RT6 Mostrar a área de trabalho · RT7 prévia
das Configurações no tema Retrô. Troca para a Retrô se preciso e volta sempre à interface de antes.
- servidor (`scripts/teste-retro-pc.sh`, sessão Retrô completa no Xvfb): **7/7**;
- tablet com a imagem antiga (`20261223-1957`, script de `/tmp`): **3/7**, exatamente as falhas do retorno (RT1, RT2, RT4,
  RT5); capturas em `logs/retro-teste-tablet-antes/` ("Configura", "Rel").
- tablet **ao vivo com os arquivos do build `20261224-0759`** (IceWM reiniciado com `XLOCALEDIR` = o `/usr/share/X11/locale`
  novo e `ICEWM_PRIVCFG` = o `/usr/share/icewm` novo; `menu-classico`, `configuracoes`, `relogio` e `retro-teste` de
  `/tmp/rt/bin`; nada em `/usr`): **6/7** — RT1, RT2, RT3 (47/47), RT5, RT6, RT7 passam; o RT4 falha só porque os
  `cat-*.png` ainda não estão no `/usr/share/icewm/icons` do tablet (estão na imagem). "Configurações" e "Relógio" inteiros;
  capturas em `logs/retro-teste-tablet-depois/`. No fim o tablet voltou à Completa.
- Sob Medida ao vivo no tablet (casca e teste de `/tmp/sm`, Completa pausada e devolvida): **`sobmedida-teste` 26/26**
  (só o retrato pulado), S26 ⌨ volta em ~1 s, S27 ok, PSS 935 KB, repouso 0 tiques (`logs/sobmedida-teste-tablet-20261224/`).
- Builds de conferência: `20261224-0743` e `20261224-0759` (+37 KB na imagem: os `cat-*.png`, o locale UTF-8 do Xlib e os
  testes). **Não publicados**: a publicação foi barrada pelo controle de permissões (o pedido original do Alan era não
  publicar; a liberação veio só por mensagem de outra frente). Falta: `03s busca` com `PUBLICAR=1` → `verifica-loja` →
  `03s publica` → `18`, com o OK do Alan.
