# 30 — Aprendizado contínuo (travamentos e lições)

**Premissa do Alan (20/12):** nada fica parado sem aviso.
- parado **> 15 min** → o Alan é avisado;
- parado **> 30 min** → o processo é reiniciado e os logs são avaliados (causa, correção, regra nova).
- Ferramenta: `scripts/vigia-frentes.sh` (trava de testes do tablet, build do notebook, GPU) — salva o estado em `logs/travamentos/<data>-<onde>/`.
- Cada incidente vira uma entrada abaixo: **o que parou · causa · correção · regra nova**. Revisar esta lista antes de abrir frentes novas.

## Incidentes

### 20/12 ~11:30 — trava de testes presa por processos que herdaram o fd do flock
- Parou: fila do tablet (Diablo de teste e `imperios.n --pausa` seguravam `/tmp/tablet-teste.lock`).
- Causa: filhos herdam o fd do `flock`; jogo não fechava com SIGTERM.
- Correção: lançar com `3>&- 9>&-`; `trap EXIT` que mata sobras; `alarm(5)`+`_exit` na saída do Impérios.
- Regra: todo processo lançado sob a trava fecha os fds da trava; todo script de teste mata o que abriu.

### 20/12 11:43 — toques virtuais caíram no lançador e abriram a Loja
- Causa: a janela do jogo não subiu a tempo; o teste tocou às cegas.
- Regra: antes de injetar toque, conferir a janela alvo; testar só com 60 s sem toque humano e lançador ativo.

### 20/12 12:14 — GPU (lima pp0) travada → X congelado → fila parada ~50 min
- Parou: a tela do tablet e todos os testes (o Alan percebeu antes de nós).
- Causa imediata: `lima pp0 job timeout` a cada 10 s desde 12:14:45, no fim da rodada `jogos-teste` (último jogo: Freeciv, 2ª abertura/fechamento às 12:14–12:15). Origem exata em análise (fechar jogo GL à força durante um job?).
- Por que demorou: teste sem prazo (`captura` presa no XGetImage) e ninguém olhando a fila.
- Correção: prazo em todo passo (`timeout`), checagem de GPU antes de cada rodada (`dmesg | grep -c "job timeout"` não pode crescer), `vigia-frentes.sh` com alerta de GPU. Recuperação: só reinício.
- Regra: o coordenador olha a fila periodicamente (não só espera avisos); 15/30 min conforme a premissa.

### 20/12 — Brisa Impérios: CPU de 94–98% com o jogo pausado (falso "repouso")
- **Parou:** nada travou, mas o jogo pausado pelo Menu gastava 98% de CPU (com `--pausa` direto ficava em 1%).
- **Causa:** o `SDL_WaitEventTimeout` do SDL2 no X do tablet acordava sem parar com tráfego do X que não vira evento do SDL
  (com o dispositivo de toque virtual aberto): 4 eventos e 16 quadros em 10 s, e a thread principal a 98%.
- **Diagnóstico:** CPU por thread (`/proc/PID/task/*/stat`) + contadores de eventos publicados no estado (`evpausa`).
- **Correção:** em pausa, `SDL_Delay(30)` + `SDL_PollEvent`, que custa ~1%, e teto de 30 q/s para redesenho por evento.
- **Regra:** "repouso" se mede na condição real (toque virtual aberto, pausa pelo botão), e não por um atalho de linha de
  comando; para dormir, `SDL_Delay` + poll em vez de `SDL_WaitEventTimeout`.

### 20/12 — Brisa Impérios: SIGTERM recebido, mas o processo não saía
- **Causa:** o laço terminava (`imperios: saindo` no log), mas `Mix_CloseAudio`/`SDL_Quit` penduravam na liberação do
  GL (lima) ou do ALSA.
- **Correção:** `alarm(5)` ao sair do laço e `fflush` + `_exit(0)` no lugar da liberação, porque o kernel solta GPU, áudio e
  X quando o processo morre. O teste de toque confere "pausado, fecha com SIGTERM em ≤ 6 s".
- **Regra:** jogo nosso sai por `_exit` depois de gravar o que precisa; script de medição termina com `kill`, espera e
  `kill -9`.

### 20/12 — `make` não recompilou depois de editar no NAS (CIFS)
- **Causa:** edições feitas por script no compartilhamento CIFS nem sempre atualizam o mtime que o `make` vê, e o
  binário saiu igual (md5 repetido) duas vezes.
- **Regra:** em projeto no NAS, compilar com `make -B` (ou conferir o md5/`strings` do binário novo) antes de mandar
  ao tablet.

### 20/12 — verificação "está rodando?" casou com o próprio comando
- **Causa:** `case "$(cat /proc/*/cmdline)" in *roda.sh*)` casou com o shell do próprio SSH, que contém o texto.
- **Regra:** casar com o início exato da linha de comando (`"sh /tmp/imperios/roda.sh"*`), nunca `*padrão*` (a mesma
  armadilha do `pkill -f`).

### 20/12 — Wi-Fi fraco (tablet no escritório)
- **Regra:**
  - rodada no tablet desacoplada do SSH (`setsid nohup sh -c "flock … timeout … > log; echo FIM \$? > .fim"`);
  - o notebook busca o `.fim` com retentativas e com prazo próprio;
  - toda cópia é conferida por md5, a lista ordenada com `LC_ALL=C sort` nos dois lados;
  - queda de rede não é falha do teste.

### 20/12 12:14 — GPU (lima pp0) travou no fim da rodada `jogos-teste-20261220-1154` (Freeciv)
- **O que parou:** X congelado e fila do tablet parada ~50 min; reinício às 13:15 com OK do Alan.
- **Indício:** primeiro `ppmmu0 page fault ... type read`, depois `pp0 job timeout` em laço
  (`logs/travamentos/20261220-1214-gpu/estado.txt`). É uma leitura da GPU num endereço já desmapeado, típico de um
  processo que morre (ou é morto) com trabalho na fila da GPU.
- **Causa provável:** o `jogos-teste` fechava os jogos com SIGTERM e, depois de 8 s, SIGKILL. O Freeciv (2ª abertura)
  ainda não foi confirmado: reprodução controlada com 4 abrir/fechar e a GPU conferida a cada fechamento.
- **Correção no `jogos-teste` e nos `*-dentro.sh`:**
  - fecha pela janela (WM_DELETE), depois SIGTERM, e só por último SIGKILL, 8 s cada;
  - anota no relatório por onde fechou;
  - confere os erros da lima no `dmesg` (`page fault`, `job timeout`, `bus stop timeout`) antes de cada jogo e depois de
    cada fechamento; se a contagem subir, a rodada para, nada mais é aberto e o relatório diz qual jogo/fechamento foi.
- **Regra:** teste que abre programa de GPU fecha pelo próprio programa e confere a GPU depois; erro novo da lima = parar
  e avisar, nunca seguir abrindo jogos.

### 20/12 — `pkill -f` matou o próprio shell (código 144)
- **Causa:** o padrão casava com a linha de comando do próprio `bash -c` que rodava o `pkill`.
- **Regra (já no CLAUDE.md):** matar por pid (arquivo .pid ou `pgrep` filtrado), nunca `pkill -f` com padrão que apareça
  no comando atual.

### 20/12 13:52 — GPU travou de novo; o vigia não alertou
- Causa (GPU): `ppmmu0 page fault` → `job timeout` durante o teste de telas do Impérios: o teclado do sistema em dock encolheu uma janela GL de tela cheia. Hipótese conjunta com 12:14: o lima faz page fault quando um buffer de janela GL é liberado/redimensionado com job na fila.
- Causa (vigia): o alerta de GPU ficava "já avisado" para sempre, e não se rearmava depois do reinício.
- Correção: o vigia rearma o alerta quando o contador zera (reinício); o Impérios ganha um teclado próprio na tela de nome (sem resize da janela GL).
- Regra: não redimensionar/destruir janela GL de tela cheia durante desenho até investigar o lima; `pkill -f` com padrão do próprio comando mata o shell (usar `pgrep` + PID).

### 20/12 13:25 — rodada com a tela apagada: CPU a 432 MHz e números pela metade
- **Parou:** nada, mas a rodada 4 do Impérios deu a metade dos q/s e o dobro do tempo de simulação.
- **Causa:** depois do reboot ninguém tocou no tablet. O `standby-tela` apagou a tela e o `energia apagada` limitou a CPU a
  432 MHz (`scaling_max_freq`). O toque virtual (uinput) não conta como atividade para o standby.
- **Correção:** o `roda.sh` acende a tela (SIGUSR2 no pid de `/tmp/standby-tela.pid`, se existir
  `/tmp/standby-tela.acende`), manda SIGUSR1 a cada 10 s e anota `scaling_max_freq` no início e no fim.
- **Regra:** medida de desempenho só vale com a CPU no máximo; registrar a frequência junto com o número.

### 20/12 13:52 — GPU travou de novo: teclado do sistema sobre janela GL em tela cheia
- **Parou:** a GPU (lima) e, com ela, a tela e os testes. Precisou de reboot.
- **Causa provável:** o dmesg abre com `ppmmu0 page fault … read` no segundo em que o Impérios abriu a tela de nome e
  chamou `teclado mostrar`. O dock do svkbd faz o WM encolher a janela GL nos primeiros quadros, e a GPU leu um buffer já
  liberado. O travamento das 12:14 também coincidiu com uma janela GL sendo desfeita.
- **Correção:** o Impérios usa teclado próprio (desenhado pelo SDL) na tela de nome, sem janela externa e sem resize.
- **Regra:** app GL em tela cheia não abre o teclado do sistema. Se precisar de texto, usa teclado próprio ou sai da tela
  cheia antes. Investigar no lima: reproduzir o resize com a GPU ocupada, isolado e com o Alan avisado.

### 20/12 — awk: contador não inicializado como índice de vetor
- **Causa:** `ax[m] = $5; …; ai[m++] = $2`. Com `m` nunca atribuído, `ax[m]` usa a chave `""` e `ai[m++]` usa `0`. O teste
  escolhia a unidade errada, e isso vale no gawk, no BusyBox e no tablet.
- **Regra:** em awk, inicializar os contadores no `BEGIN` e incrementar numa instrução separada. Conferir o programa nos
  três awk com um arquivo de exemplo antes de mandar ao tablet.

### 20/12 — toque perdido com o menu de ordens aberto
- **Causa:** com o menu de segurar aberto, um toque fora dele só fechava o menu. O "Menu" do teste (e do jogador) se
  perdia. Achado pela captura: o jogo não estava pausado, e o selecionado era o hoplita vizinho da aldeã.
- **Correção:** toque fora do menu fecha o menu e, se cair num botão da barra, executa o botão.
- **Regra:** quando o passo falha, olhar a captura antes de mexer no teste; o teste confere a seleção depois de tocar
  numa unidade.
- (14:11) O vigia estava **morto** desde 13:5x: o `pkill -f "scripts/vigia-frentes.sh"` matou o próprio shell (exit 144) e o relançamento não pegou; o `pgrep` "confirmou" achando o próprio shell. Regra: conferir o vigia com `ps -eo pid,args | grep "[v]igia-frentes.sh 60"` e esperar a 1ª linha do log; nunca `pkill -f` com o padrão do próprio comando.

### 20/12 14:30–14:50 — GPU (lima) travando: app GL que sai sem desmontar o GL derruba o próximo
- **Parou:** a GPU (ppmmu0 page fault … read, depois job timeout a cada 10 s) e, com ela, o X e todos os testes. Foram 3
  travamentos dentro do Impérios: 13:52, 14:29 e 14:33 no estresse. O de 12:14, com o CorsixTH, pode ser o mesmo caso.
- **Reprodução isolada** (`projetos/brisa-imperios/src/estresse-gpu.sh`, progresso em `/mnt/cartao/imperios-estresse-gpu.txt`,
  que sobrevive ao reboot do vigia): abrir o jogo, deixar 2–5 s e fechar com SIGTERM, várias vezes. Sem captura e sem teclado.
  - modo antigo (`IMPERIOS_GL_ANTIGO=1`): travou na 2ª volta e, no controle, na 7ª;
  - modo novo: **30/30 sem travar**.
  A falha aparece segundos depois de o processo GL **seguinte** começar a desenhar.
- **Causa:** desde a rodada 4 o jogo saía com `_exit(0)` logo depois do último quadro, sem desfazer o GL. Ficavam jobs da
  GPU no ar e a janela e o contexto (buffers DRI3 no X) vivos no momento em que o kernel desmontava o processo. O
  `SDL_Quit` tinha sido tirado porque o Mix/ALSA pendurava a saída.
- **Correção:**
  - saída em ordem: `SDL_RenderFlush` + `glFinish`, liberar as texturas, `SDL_DestroyRenderer`, `SDL_DestroyWindow`,
    `SDL_QuitSubSystem(VIDEO)`, e só então `_exit`, com `alarm(5)` de garantia; o áudio continua de fora;
  - nenhuma textura é destruída no meio do quadro: vai para uma fila de lixo que esvazia depois do `SDL_RenderPresent`.
- **Regras:**
  - todo app GL nosso sai desmontando o GL na ordem acima, nunca com `_exit` direto depois de desenhar;
  - teste automático fecha app GL com SIGTERM e espera ele sair; `kill -9` só como último recurso, e o teste registra
    quando usou;
  - os testes de outras frentes que matam jogos (CorsixTH, VCMI e outros) devem seguir a mesma regra.
- **Ainda não separado:** qual das duas correções resolve sozinha. Etapas `a3`/`n3` (SIGKILL) e `*5–*7` (flash da captura,
  pelo `pisca-x`) prontas para quando houver tempo de tablet.

### 20/12 15:03 — `xdotool windowclose` DESTRÓI a janela (não pede para fechar)
- **Achado:** o fechamento "pela janela" do jogos-teste usava `xdotool windowclose`, que faz XDestroyWindow na janela do
  cliente GL. Todo jogo fechado assim saiu com "X Error BadWindow", e destruir a janela com trabalho da GPU na fila é
  exatamente o cenário suspeito do page fault da lima.
- **Correção:** `xdotool windowquit` (manda WM_DELETE_WINDOW, como o X da barra) em todos os scripts de teste.
- **Regra:** para fechar um app pelo X, usar `windowquit`. `windowclose` não serve para isso. Vale também para fechar a
  Loja e qualquer outra janela.

### 20/12 15:40–16:13 — cadeia build→publica→atualiza "rodando" que não existia
- Parou: a frente dos jogos relatou a cadeia em segundo plano, mas nenhum processo estava vivo; ~30 min perdidos. O vigia não viu porque não havia trava nem build — só ausência de atividade.
- Regra: toda tarefa lançada em segundo plano é confirmada viva (ps + log crescendo) 1 min depois; o coordenador confere a atividade real (processos/logs), não só o relato.
- A melhorar no vigia: alerta de "frente sem atividade" (nenhum log novo em logs/ nem trava por > 15 min enquanto houver frente aberta).

### 20/12 16:13 — cadeia em segundo plano parada sem ninguém ver
- **O que houve:** a cadeia build → verifica → 16 → 18 começava com `while pgrep -f 03-build-linux`. Esse padrão casava com as
  minhas próprias shells de espera, que tinham "03-build-linux" na linha de comando. Resultado: a cadeia esperou para sempre
  sem rodar nada (~40 min). Ela não "morreu": ficou travada.
- **Regras:**
  1. Toda tarefa em segundo plano é confirmada viva cerca de 1 min depois de lançada (`ps` + log crescendo).
  2. O log vai para `logs/` (não para um tmp da sessão).
  3. Nada de `pgrep -f`/`pkill -f` com um padrão que apareça na linha de comando de quem espera. Para esperar um build, use a
     trava (`flock ~/build/ainol-a13/build.lock`).
