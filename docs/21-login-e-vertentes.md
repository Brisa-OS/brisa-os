# 21 — Tela de entrada (login) e unificação das vertentes (estudo + protótipo, 15/12)

> **Pedido:** item 6 da lista de 15/12 (`docs/08`): tela de login para escolher **Leve / Mobile** e **idioma**, e o
> caminho para **uma imagem só** com as duas interfaces (premissa 3 do `CLAUDE.md`: "a escolha será feita numa tela
> de login").
>
> **Situação:** estudo + protótipo `buildroot-ext/package/login/` (C + cairo, compila cruzado sem avisos, prévias
> PNG em PT e EN). **Nada integrado ao boot**: o `S99estacao`, o `.xinitrc`, o defconfig e o `buildroot-ext/Config.in`
> estão como estavam, e o pacote não está no `source` do `Config.in`. Nada publicado, nada no tablet.

## 1. Resumo e recomendação

1. **Unificar já é barato.** Só o Weston ocupa a mais: **~5,4 MB** sem compressão (Weston 3,8 MB, Xwayland 1,5 MB, seatd
   e xcb-util 0,1 MB). A imagem leve de hoje tem 81 MB (cpio) / 93 MB (tar), e o volume `sistema-a/b` tem **300 MiB**.
   O motivo de separar as vertentes era **o rootfs inteiro na RAM** (27/11), e ele sumiu na BETA 0.4: agora a raiz é
   UBIFS na NAND. Na leve, o Weston no disco não custa RAM nenhuma.
2. **A tela de entrada roda no framebuffer, sem X** (como o `modo-carga`). É a opção mais leve: não sobe um X só para
   perguntar, não precisa derrubar o X para entrar no Weston e o processo some ao entrar (~3–4 MB enquanto está na
   tela, zero depois).
3. **Entra sozinha com a última escolha** em 5 s (chave `login_espera`; 0 = nem mostra). Qualquer toque para a
   contagem. Se a contagem ficar parada 60 s sem toque, ela recomeça. Sem senha (PIN como opção futura).
4. **A "mobile" de hoje não é um produto.** É o desktop-shell do Weston, reprovado pelo Alan em 27/11: botões
   pequenos, arrasto quebrado, sem lista de apps. Unificar e ligar o login é pouco trabalho (fases 1 e 2). Fazer uma
   mobile que valha a escolha (fase 3) é o trabalho grande, e o risco dela é **RAM e retrabalho da interface**, não
   espaço em disco.

**Ordem recomendada:** fase 1 (imagem única) → fase 2 (login no boot com volta segura). Mobile = "experimental"
até a fase 3. Até lá, o login pode ficar desligado por padrão (`login_espera=0`) ou mostrar a Mobile como
experimental.

## 2. Estado atual

### Como a sessão sobe hoje

| Etapa | Onde | O que faz |
|---|---|---|
| `S03carga` | pacote `carga` | `modo-carga`: se o tablet foi ligado pelo carregador, mostra a bateria no `/dev/fb0` (sem X) |
| `S05cartao` | overlay | monta `ubi0:dados` em `/mnt/sd`, faz o bind de `/root`, copia a calibração para o X (`99-calibracao-toque.conf`) e para o libinput/Weston (regra udev) |
| `S99estacao start` | overlay | lê `sessao=` da **cmdline**. `weston` (e o binário existe) → `weston` com seatd, **sem laço de volta**. Senão → laço vigiado `startx /root/.xinitrc[-<sessao>]` (volta sozinho se o X cair; 5 quedas rápidas = desiste) |
| `/root/.xinitrc` | overlay | tema, `LANG=C.UTF-8`, `aplicar-tema`, lançador vigiado, `area-transf`, `toque-longo`, `teclas`, `exec matchbox-window-manager` |

- A escolha da sessão só existe na cmdline (`sessao=weston|fluxbox|openbox`), ou seja, é coisa de desenvolvedor
  (FEL/U-Boot). No boot pela NAND a cmdline é fixa: na prática a sessão é sempre a Matchbox.
- `/root/.config/weston.ini` já existe: desktop-shell, painel no topo, um lançador (`menu-iniciar`), saída
  `Unknown-1`, teclado `br`.

### O que a vertente mobile tem a mais

`buildroot-ext/configs/weston.fragment`: `SEATD`, `WESTON` (DRM, desktop-shell, Xwayland, clientes de
demonstração) e `XWAYLAND`. O `scripts/03` **sempre** compila com o fragmento. Na leve, o
`loja.py excluir` tira da imagem os pacotes que só ele trouxe. Lista do build atual
(`~/build/ainol-a13/br-out-weston/vertente-excluir.txt`) com o tamanho no `target/`:

| Pacote | Arquivos | Tamanho |
|---|---:|---:|
| weston (libweston, shells, backends, clientes demo, imagens) | 98 | 3.806 KiB |
| xwayland | 6 | 1.483 KiB |
| seatd | 7 | 68 KiB |
| xcb-util, -cursor, -image, -renderutil | 32 | 60 KiB |
| **total** | | **~5,4 MiB** |

As bibliotecas pesadas (Mesa com EGL/GLES e `libwayland`, libinput, xkbcommon, pixman, cairo) **já estão na leve**,
porque o X/glamor e os apps também usam. Em 28/11 isso foi conferido: tirar o `libwayland` derrubou o glamor.

### Espaço

| Item | Leve (build 15/12) | Unificada (estimativa) | Limite |
|---|---:|---:|---:|
| rootfs.cpio (sem compressão) | 81,3 MB | ~87 MB | RAM no boot pelo FEL (04) |
| rootfs.tar | 93,3 MB | ~99 MB | volume `sistema-a/b`: **300 MiB** |
| rootfs.cpio.gz | 34,6 MB | ~36,5 MB | download do `atualiza-sistema` |

Cabe com folga nos dois volumes A/B. No boot pela RAM (04/FEL), 87 MB descompactados + 36 MB compactados ficam
abaixo dos 144 MB que já subiam em 27/11 com `cma=48M`.

### RAM (medido por SSH, só leitura, 15/12 19:22, build 20261212-1447, sessão Leve, 26 min ligado, em repouso)

| Medida | Valor |
|---|---:|
| MemTotal | 473 MB (462 MiB) |
| usado (`free`, sem cache) | **63 MiB** |
| MemAvailable | 375 MiB |
| swap (zram + SD) | 704 MiB, 0 em uso |
| CMA | 48 MiB, 4,4 MiB em uso |
| X (Xorg) | 19,3 MiB RSS (10,8 anônima) |
| matchbox-window-manager | 7,1 MiB |
| lancador | 7,5 MiB |
| toque-longo / area-transf / teclas / vigia-wifi | 2,6 / 1,3 / 0,9 / 1,4 MiB |

- **Mobile: sem medição recente.** O diário de 27/11 registra o Weston com ~35 MB de CMA (com `cma=96M`, ainda com o
  desktop-shell). Estimativa para a sessão Weston + Xwayland + desktop-shell + nossos apps X pelo Xwayland:
  **+40 a +60 MiB** em relação à leve, ou seja, ~105–125 MiB usados em repouso e ~310 MiB disponíveis. Os apps em
  si cabem. Quem pode apertar são os jogos (RetroArch, ETR: o `jogo-etr` já mata o jogo abaixo de 40 MB), que
  rodariam pelo Xwayland, com uma cópia a mais por quadro.
- **CMA:** o Weston aloca os buffers de varredura (scanout) no CMA, porque o sun4i-drm não tem IOMMU. Com
  `cma=48M`, conferir o `CmaFree` na 1ª medição da fase 3 (em 27/11 ele usava ~35 MB).
- **Medir antes de decidir** (diretriz do Alan): na fase 1, uma imagem unificada pelo FEL com `sessao=weston` e o
  mesmo `free`/`meminfo`/RSS acima.

## 3. A tela de entrada

### Onde ela roda: comparação

| Opção | RAM durante | Custo para entrar na Leve | Custo para entrar na Mobile | Toque | Observação |
|---|---|---|---|---|---|
| **A. Framebuffer direto** (cairo no `/dev/fb0`, evdev) ✅ | ~3–4 MiB, só enquanto aparece | nenhum (o login sai e o `startx` sobe) | nenhum | lê o `silead_ts` e aplica a mesma matriz do X | mesma técnica do `modo-carga` (aprovado em 06/12); sem teclado virtual (para PIN, teclado numérico desenhado no próprio login) |
| B. X mínimo antes da sessão | ~20 MiB (X) | pode reaproveitar o X (o `.xinitrc` roda o login e depois `exec matchbox`) | **derrubar o X** e subir o Weston: +2–4 s, tela pisca, dois mestres DRM em sequência | xinput/libinput do X (calibrado) | o login vira mais um app X do `estacao.h`, mas a Mobile paga sempre o X à toa |
| C. Login dentro de cada sessão | 0 a mais | já está na sessão | já está na sessão | normal | não serve para escolher a sessão (seria trocar e reiniciar) |
| D. Display manager (LightDM, SDDM, greetd + gtkgreet) | 20–60 MiB, com dependências (PAM, GTK, dbus) | | | | pesado e feito para mouse e teclado: viola as premissas 1 e 2 |

**Escolha: A.** É o único caminho que não sobe nada a mais e trata as duas interfaces da mesma forma. O `S99estacao`
chama o login, lê a escolha e sobe **uma** sessão. Antes do X e do Weston, desenhar no `/dev/fb0` é seguro: é o
mesmo argumento do `modo-carga`. Depois que um servidor gráfico pega o DRM, mexer no fb deixa de ser seguro
(travamentos de 24/11), mas aí o login já saiu.

### Desenho (prévias)

Prévias em `/home/usuario/.claude/jobs/b7e42680/tmp/login/` (800×480, tema claro):

| Arquivo | Cena |
|---|---|
| `login-pt.png` | Português, Leve escolhida, contagem em 4 s |
| `login-en.png` | English, Mobile escolhida, contagem em 3 s |
| `login-en-sem-mobile.png` | English, imagem sem Weston: Mobile esmaecida, pílula "unavailable" |
| `login-pt-sem-mobile-parado.png` | contagem parada (o anel vira o ícone de energia; o rodapé muda) |

Layout, na linguagem da Loja 3.0 e da tela inicial 3.0 (`est_fundo`, `est_cartao`, `est_glifo`, `est_pilula`, tema
claro/escuro e fonte global do `estacao.conf`):

- **Topo:** marca "Brisa" (quadrado azul com a casa) à esquerda; hora grande e data por extenso à direita, no
  idioma escolhido.
- **"Como você quer usar o tablet?"**, depois **INTERFACE**: dois cartões de 350×132 px, **Leve** (grade, azul,
  "A mais rápida e econômica · Xorg + Matchbox · recomendada") e **Mobile** (mão, roxo, "Gestos e animações
  (experimental) · Weston · usa mais memória"). O escolhido tem borda azul e selo ✓. Sem `/usr/bin/weston`, a Mobile
  fica esmaecida e não aceita toque.
- **IDIOMA · LANGUAGE**: o rótulo aparece sempre nos dois idiomas, e cada nome de idioma na própria língua
  (`docs/19` §6). São duas pílulas de 160×56, **Português** e **English**. A troca é **ao vivo** (recarrega o
  catálogo) e só é gravada ao entrar.
- **Entrar**: pílula verde de 220×72 com um anel que esvazia e os segundos restantes.
- **Rodapé:** "Entra sozinho com a última escolha · toque para mudar" ou, com a contagem parada, "Escolha e toque em
  Entrar · a escolha fica guardada".
- **Toque:** todos os alvos medem ≥ 56 px e aceitam toque 10 px além do desenho. A zona vale **pelo ponto do
  aperto**, e a ação acontece ao soltar: a faixa de baixo do touch deriva 10–36 px ao soltar (armadilha do
  `CLAUDE.md`).
- **Teclas:** Home = Entrar; volume +/− = troca a interface (dá para entrar sem tocar na tela, caso o touch falhe).

### Comportamento e chaves

| Chave (`estacao.conf`) | Valores | Uso |
|---|---|---|
| `sessao` | `leve` (padrão) / `mobile` | última interface; o login grava ao entrar |
| `idioma` | `pt` (padrão) / `en` | a mesma chave do `docs/19`; o login grava ao entrar |
| `login_espera` | 0–60 s (padrão 5) | 0 = não mostra a tela (boot direto com a última escolha) |
| `login_pin` (futuro) | hash | PIN opcional; teclado numérico desenhado no próprio login |

- O resultado vai no **stdout** (`leve` ou `mobile`). Sem `/dev/fb0`, com `login_espera=0` ou com SIGTERM/SIGINT, o
  login imprime a última escolha e sai.
- Sai do modo gráfico do tty1 (`KD_GRAPHICS` → `KD_TEXT`) antes de devolver a escolha.
- O `estacao.conf` fica no volume `dados` da NAND (`/mnt/sd`, montado pelo `S05cartao`, que roda antes do `S99`).

### Protótipo: arquivos

| Arquivo | O que é |
|---|---|
| `buildroot-ext/package/login/src/login.c` | o app (~300 linhas): desenho, fb, evdev, calibração, contagem, prévia PNG |
| `buildroot-ext/package/login/idiomas/en.txt` | catálogo inglês (14 textos; dias e meses vêm do `comum`) |
| `buildroot-ext/package/login/login.mk` | instala `/usr/sbin/brisa-entrada` e o catálogo; dependência só do `cairo` (sem X) |
| `buildroot-ext/package/login/Config.in` | `BR2_PACKAGE_LOGIN` (**sem** `source` no `buildroot-ext/Config.in`) |
| `buildroot-ext/package/comum/estacao.h` | **mudança pequena:** `est_tecla_colar`/`est_cola` passaram para dentro do `#ifdef _X11_XLIB_H_` (como o resto do código X do cabeçalho). Sem isso, um programa sem Xlib não compilava com o `estacao.h`. Os apps X não mudam: eles já incluíam a Xlib antes, senão não compilariam. O `sobre` foi recompilado e conferido |

- **Prévia no PC:** `LOGIN_PNG=saida.png [ESTACAO_IDIOMA=en] [LOGIN_SEL=leve|mobile] [LOGIN_MOBILE=0|1]
  [LOGIN_CONTA=3] [LOGIN_PARADO=1] ESTACAO_IDIOMAS=<pasta>`. É compilado com o gcc do PC e os cabeçalhos do staging,
  como no `testa-masmorra.sh`.
- **Compilação cruzada conferida:** `arm-linux-gcc -std=gnu99 -O2 -Wall -Wextra -Werror` + `pkg-config cairo` do
  host do Buildroot → ELF ARM EABI5 de 41 KB, **zero avisos**.
- **Nome:** pela premissa 6, "**Brisa Entrada**" (repositório `brisa-entrada`). O binário instalado se chama
  `brisa-entrada`, para não confundir com o `/bin/login` do BusyBox. Entra no `docs/14` quando o Alan aprovar.
- **Não testado no tablet:** o toque no evdev (nome `silead_ts`, eixos MT vs ABS_X), a matriz aplicada fora do X e o
  tempo da 1ª fonte do fontconfig no boot (o `modo-carga` já usa o mesmo caminho).

## 4. Plano em fases

### Fase 1 — imagem única (esforço: ~½ dia + 1 rodada de teste)

- **`scripts/03`:** nova `VERTENTE=unica` (padrão) que pula o `loja.py excluir … vertente` (como a `mobile` já faz).
  Para não quebrar os scripts 04, 13, 14, 15, 16 e 17, que leem `build/linux-${VERTENTE:-leve}`, há dois caminhos:
  (a) a `unica` grava em `build/linux-leve` por enquanto (mudança mínima, nome enganoso), ou (b) `DEST=build/linux`
  e o padrão `linux` nos seis scripts (mais limpo, um commit só). **Recomendo (b).**
- **defconfig:** mover o `weston.fragment` para o `ainol_novo7_defconfig` e apagar o fragmento e o código de
  vertentes do 03 (`vertente-*.json`).
  - Aproveitar para **tirar `BR2_PACKAGE_WESTON_DEMO_CLIENTS`**: os clientes de demonstração (`weston-flower`,
    `-smoke`, `-clickdot`, `-cliptest`...) ocupam parte dos 3,8 MB. Fica o que a sessão usa: desktop-/kiosk-shell,
    `weston-keyboard`, `weston-touch-calibrator`, `weston-terminal`. Conferir no `show-info` se ainda vem algum
    junto.
  - `<pkg>-dirclean` do weston depois de mudar a opção.
- **Conferir:** `libwayland-server.so.0` e `libglamoregl.so` no cpio (armadilha de 28/11), tamanho do tar (< 300 MiB
  com folga), boot pelo FEL com `cma=48M`.
- **Medir:** Leve na imagem única = mesma RAM de hoje (esperado: idêntica). Mobile pelo FEL com `sessao=weston`:
  `free`, `meminfo`, CMA e RSS de `weston`/`Xwayland`.
- **Atualização pela rede:** o `atualiza-sistema` baixa ~2 MB a mais, e o kernel é o mesmo (não precisa de cabo).

### Fase 2 — tela de entrada no boot, com volta segura (esforço: ~1 dia + teste)

1. Ligar o pacote: `source` no `buildroot-ext/Config.in` e `BR2_PACKAGE_LOGIN=y` no defconfig.
2. **`S99estacao`**, esboço (não aplicado):

   ```sh
   S=$(sed -n 's/.*sessao=\([a-z]*\).*/\1/p' /proc/cmdline)        # a cmdline continua mandando (FEL/teste)
   if [ -z "$S" ] && [ -x /usr/sbin/brisa-entrada ]; then
     S=$(timeout 600 brisa-entrada 2>> /tmp/entrada.log)           # timeout do BusyBox devolve 0 ao matar:
   fi                                                               # vale o TEXTO, não o código de saída
   case $S in mobile) command -v weston > /dev/null || S=leve ;; weston) S=mobile ;; *) S=leve ;; esac
   ```
3. **Volta segura (Mobile → Leve):** o Weston ganha o mesmo laço vigiado do X. Se ele cair em menos de 20 s
   **duas vezes seguidas**, o `S99` registra em `/mnt/sd/logs/weston-caiu-*.log`, grava `sessao=leve` e sobe a Leve.
   Assim um Weston quebrado nunca deixa o tablet sem interface.
4. **O login quebrado nunca bloqueia:** saída vazia ou estranha = `leve`. O `timeout` cobre travamento. Sem fb ou
   sem toque, o login entra sozinho.
5. **O login só aparece no boot e em "Trocar interface"**, nunca nas voltas automáticas do X caído. "Trocar
   interface" (Configurações → Sistema e um botão no painel rápido) cria `/tmp/.trocar-sessao` e encerra a sessão.
   O laço do `S99` vê a marca, roda o login com a contagem parada e sobe a nova sessão.
6. **Sem piscar o console:** o login deixa a última tela ("Entrando…") e **mantém o tty1 em `KD_GRAPHICS`** (opção
   `--mantem`). O X e o Weston assumem o VT. Se a sessão não subir, o `S99` volta o tty para `KD_TEXT` (o console
   precisa ficar acessível para diagnóstico).
7. **Configurações → Sistema:** "Tela de entrada no boot" (Desligada / 3 s / 5 s / 10 s → `login_espera`) e "Trocar
   interface".
8. **Tempo de boot:** com a espera de 5 s, o boot fica ~5 s mais longo. Proposta: 3 s por padrão e 0 enquanto a
   Mobile for experimental, para quem não usa a Mobile não pagar nada.

### Fase 3 — Mobile "de verdade" (esforço: semanas; é aqui que mora o risco)

O que existe hoje no Weston é o desktop-shell, reprovado em 27/11 (`docs/08`, seções A–D). Para a Mobile valer a
escolha:

| Caminho | Ideia | Esforço | Riscos |
|---|---|---|---|
| **3a. kiosk-shell + nossa interface pelo Xwayland** | `shell=kiosk-shell.so`: todo app em tela cheia, sem decoração. Lançador, menu, Loja e Configurações continuam sendo os apps X de hoje, abertos pelo Xwayland | médio (1–2 semanas) | barra de status, alternador, teclado (svkbd dock) e `toque-longo` dependem de EWMH/xinput/XTest do **X**: no Xwayland eles só enxergam as janelas X e não reservam área. O alternador e o Home precisam de outro caminho (o kiosk-shell não tem lista de janelas). Na prática o resultado vira uma Leve mais pesada |
| **3b. shell próprio da Brisa (plugin libweston)** | um `brisa-shell.so` em C: barra de status, Home/alternador com cartões, gestos de borda (deslizar de baixo = início, do lado = voltar), teclado `weston-keyboard` | alto (3–6 semanas) | API do libweston muda entre versões (12 → 13 → 14), código novo e grande para manter, nossos apps continuam X (Xwayland) até serem portados |
| **3c. apps nativos Wayland** | portar o `estacao.h` para `wl_shm` + cairo (ou SDL2, que já tem Wayland) | muito alto (todos os apps) | dobra a superfície de teste; contra a premissa 1 se for só pela Mobile |
| **3d. cage / labwc** | compositor quiosque mínimo (cage = 1 app) ou empilhador leve (labwc, estilo Openbox) | baixo a médio | cage não tem troca de apps; labwc é "de computador" como o desktop-shell; nenhum dos dois está no Buildroot 2024.02 (pacote próprio) |

**Recomendação para a fase 3:** só começar depois de a fase 1 **medir** a RAM real da Mobile. Se for seguir,
**3a primeiro**, como experimento barato: dá para avaliar em 1–2 semanas se gestos e animações compensam a memória.
**3b** só se o Alan quiser mesmo uma experiência de celular diferente da Leve. Até lá a Mobile aparece no login
como "experimental".

**Riscos de RAM da fase 3:**
- Weston + Xwayland custam ~40–60 MiB a mais em repouso, mais uma cópia por quadro nos jogos pelo Xwayland;
- buffers de varredura no CMA de 48 MiB;
- o `gpu=0` não existe no Weston (o renderer em software com pixman é muito mais lento na tela inteira).

Mitigação:
- o vigia de memória dos jogos (40 MB) passa a valer nas duas sessões;
- zram já ativo;
- a Leve continua a principal e o padrão.

## 5. O que o Alan precisa decidir

1. **Unificar agora (fase 1)?** Custa ~5 MB de NAND e nada de RAM na Leve. Recomendo sim. Pasta nova
   `build/linux` (recomendado) ou manter o nome `build/linux-leve`?
2. **Tirar os clientes de demonstração do Weston** na unificação? Recomendo sim.
3. **Tela de entrada:** aprovar o visual das prévias (2 cartões + 2 pílulas + Entrar com contagem) e o nome **Brisa
   Entrada** (`brisa-entrada`).
4. **Espera padrão:** 0 s (não aparece; só pelas Configurações), 3 s ou 5 s? Sugiro **0 enquanto a Mobile for
   experimental** e 3 s depois.
5. **Mobile experimental no login já na fase 2**, ou escondida até a fase 3?
6. **Fase 3:** testar o caminho 3a (kiosk-shell + nossos apps pelo Xwayland) ou adiar a Mobile até haver motivo
   (ex.: um app que só exista em Wayland)?
7. **PIN** opcional: entra na fase 2 ou fica para depois?

## Decisões do Alan (15/12): "pode seguir" com as recomendações
1. Unificar as vertentes agora (fase 1): uma imagem só, com o Weston.
2. Tirar os clientes de demonstração do Weston (`WESTON_DEMO_CLIENTS`).
3. Visual e nome "Brisa Entrada" (`brisa-entrada`) aprovados.
4. Espera padrão 0 s (não mostra; entra direto na Leve) enquanto a Mobile for experimental; depois 3 s.
5. Mobile escondida na tela de entrada até a fase 3.
6. Mobile de verdade (fase 3) fica para depois.
7. PIN opcional fica para depois.
Execução: depois do build da fase 2 dos idiomas (mexe em scripts 03/04/13–17 e no defconfig; não misturar).

## Atualização 22/12 — a tela de entrada virou a do PIN (docs/34 §9, F3)
Decisão do Alan (22/12): a "Brisa Entrada" separada (`package/login`, framebuffer) **não segue**. A tela de entrada é o
`bloqueio-tela --entrada`, dentro da sessão X, e escolhe a **interface** (Clássica / Completa / Sob Medida "em breve" /
Retrô) em vez da vertente:
- Configurações → Tela → **Tela de entrada**: "Mostrar tela de entrada" (`tela_entrada=1`) e "Pedir PIN" (+ Trocar o PIN);
- ao ligar, aparece se uma das duas estiver ligada; as duas desligadas = direto para a interface salva;
- com PIN: teclado numérico, e a interface escolhida só vale depois do PIN certo; sem PIN: botão **Entrar**;
- ao acordar da tela apagada: só com PIN (sugestão guardada: mostrar também a escolha sem PIN ao acordar, se o Alan quiser);
- segurança igual à do bloqueio (hash SHA-256 iterado com sal, espera depois de 5 erros, `bloqueio-tela --desliga` por
  SSH apaga o PIN **e** desliga a tela de entrada).
A Mobile/Weston (`sessao=weston`) continua fora da escolha até a fase 3 deste documento.
