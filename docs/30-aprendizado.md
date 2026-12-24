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

### 20/12 17:10 — imagem da release "instavel" foi para o GitHub SEM a limpeza (corrigido em minutos)
- **O que houve:** o `scripts/18-imagem-publica.py` quebrou com a regra nova do sanitizador `s/10\.10\.2\.\([0-9]\)/…\1/`.
  O sed usa BRE, em que `\(` é grupo, e o conversor passava o padrão direto ao `re` do Python, em que `\(` é parêntese literal:
  "invalid group reference". O `17` fazia `18 … && mv`, então a falha deixava o rootfs ORIGINAL no lugar, e ele subiu para a
  release (repositório privado). O asset foi apagado logo em seguida e republicado limpo (conferido: só sobra a frase
  o cabeçalho PEM de chave privada das bibliotecas de criptografia, como previsto).
- **Correções:**
  - `bre_para_re()` no 18, que converte `\( \) \{ \}` do BRE;
  - o 17 agora ABORTA se a imagem pública não sair ("nada enviado").
- **Regra:** etapa de limpeza que falha tem que barrar o envio, nunca cair no original; depois de publicar uma imagem, baixar o
  asset e passar o `github-proibidos.txt` nele.
- **21/12 — teste com a tela apagada mede outro tablet:** com a tela apagada o `energia` limita a CPU a 432 MHz (máx 1008);
  o teste-menu do Brisa Impérios caiu de 38/38 para 34/38 só por prazo. **Regra:** todo teste com medida de tempo acende a tela
  (`kill -USR2` no `standby-tela` se existir `/tmp/standby-tela.acende`), mantém acesa (USR1 a cada 10 s) e **aborta se
  `scaling_max_freq` ≠ `cpuinfo_max_freq`**; antes de culpar o build, A/B com o binário anterior no mesmo ambiente.

## 21/12 — espelho da loja parado desde 19/12 por um pacote órfão preso no NAS
- **Sintoma:** `scripts/17 loja` falhava em `loja/pacotes/openttd-15.3-3.tar.gz` (EBUSY pelo CIFS; nem `cat`/`mv` respondem; nenhum processo local segura o arquivo → trava do lado do servidor SMB).
- **Causa de fundo:** o 17 listava *todos* os `.tar.gz` da pasta, inclusive versões antigas que já saíram do catálogo (a 15.3-3 foi substituída pela 15.3-4 em 19/12).
- **Correção:** o 17 agora sobe só o que está em `loja.lista` (coluna 8). Rodado: 66 pacotes atrasados enviados, 131/131 no GitHub (inclui brisa-imperios-0.4-1).
- **Pendente (NAS, Alan):** o arquivo órfão continua preso; some ao reiniciar o SMB do OMV e então pode ser apagado (não está no catálogo).
- **Regra:** publicação dirigida pelo catálogo, nunca pela listagem da pasta; e o "16" deveria remover versões antigas (fica a ideia).

## 21/12 — Heroes Remoto: dois tropeços de build no servidor
- **`docker build … | grep … | head -20` matou o build:** quando o `head` fecha, o pipe quebra e o `docker build` morre
  por SIGPIPE, sem erro aparente. **Regra:** saída de build vai para um arquivo de log (`> build.log 2>&1`), e o filtro
  roda depois, no arquivo.
- **`docker compose build` recompilou o que o `docker build` já tinha feito:** o compose usa o BuildKit, que não enxerga
  o cache do construtor antigo, e recomeçou a compilação de ~1 h do VCMI (cancelada em 230/797). **Regra:** compilação
  longa vira **imagem própria com nome** (`Dockerfile.vcmi` → `brisa-heroes-vcmi:1.7.5`), e a imagem do serviço só faz
  `COPY --from=<imagem>`. O instalador só recompila se a imagem faltar.
- (Lembrete repetido) `pgrep -f "docker build"` casou com o shell do próprio `ssh` que fazia a pergunta.

## 21/12 — Reboot do host não recria o contêiner: o /tmp velho trava o X e o Pulse
- **Sintoma:** depois do reboot do SERVIDOR-CASA (aumento de recursos), o `brisa-tela` entrou em laço de reinício
  (`unless-stopped`, 12 reinícios). A 8095 aceitava a conexão pelo docker-proxy e a resetava, e não havia `tela-servidor.py`.
- **Causa:** o reboot **reinicia** o contêiner, não o **recria**. A camada gravável guarda o `/tmp` da sessão anterior:
  `/tmp/.X99-lock` de 19/12 (o Xvfb acha que o :99 está ocupado e não sobe) e `$XDG_RUNTIME_DIR/pulse/pid` (o PulseAudio diz
  "Daemon already running", e o `pulsesrc` responde "Connection refused"). O pipeline cai, o servidor sai e o Docker reinicia, num laço sem fim.
- **Correção (regra para todo contêiner com Xvfb/Pulse):** (1) `tmpfs` no `/tmp` do compose, para um `/tmp` limpo a cada início;
  (2) o script de sessão apaga `/tmp/.X<n>-lock`, `/tmp/.X11-unix/X<n>` e `$XDG_RUNTIME_DIR/pulse` antes de subir. Ficou
  no `brisa-heroes` (implantado) e no projeto `brisa-tela` (entra na próxima atualização da Tela, com o OK do Alan).
  Remédio imediato sem a correção: `docker compose up -d --force-recreate` (camada nova; os volumes ficam).
- **Teste que pega:** depois de mexer num serviço com X, reiniciar o contêiner com `docker restart` (não só recriar) e conferir que ele sobe.

## 21/12 17:16 — trava do tablet presa ~40 min por um daemon que herdou o fd
- **Sintoma:** três frentes na fila da `/tmp/tablet-teste.lock`; o `/proc/locks` apontava para um PID que já não existia.
- **Causa:** um teste religou o `S98standby` dentro da sessão com `flock`; o `standby-tela` novo (daemon, ppid 1) herdou o fd 3
  da trava e a segurou indefinidamente. O vigia não viu: o tablet **não tem `stat`** e o `estado_tablet` dava dono vazio.
- **Correção:** `standby-tela` morto e religado com `setsid ... 3>&- ... 9>&-`; o vigia usa `ls -i` e, se o PID do
  `/proc/locks` morreu, procura o processo que tem o fd aberto (`/proc/*/fd`).
- **Regra:** serviço/daemon religado dentro de teste → `setsid` + fechar todos os fds herdados; para achar quem segura uma
  trava `flock`, varrer `/proc/*/fd` (o PID do `/proc/locks` é só quem a pegou).

### 21/12 — trava do tablet presa ~40 min por um daemon religado dentro do teste
- **O que houve:** o `ao-vivo-standby.sh` (dentro de `flock /tmp/tablet-teste.lock`) religou o `S98standby`. O standby-tela novo
  (daemon, ppid 1) herdou o fd da trava e a segurou depois do fim do teste.
- **Regra:** todo processo que sobrevive ao teste (daemon, serviço religado, `sleep` em segundo plano, jogo) sai com
  `setsid … < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-`. Depois do teste, conferir `/proc/locks` contra os pids vivos.
- O tablet não tem `stat`: use `ls -i`/`ls -l`.

## 21/12 17:40 — atualização pela rede reiniciou o tablet no meio de testes
- **Sintoma:** a rodada 13 do Impérios perdeu os resultados em /tmp duas vezes (16:25 e 17:30): o `scripts/18` de outra frente
  reiniciou o tablet com a trava de testes segura.
- **Correção:** o 18 roda `atualiza-sistema` + reboot **dentro** de `flock /tmp/tablet-teste.lock` no tablet (com `timeout`,
  porque o flock do BusyBox não tem `-w`); o reboot em segundo plano herda o fd e segura a trava até o tablet cair.
- **Regra:** qualquer coisa que reinicie o tablet (exceto o vigia em travamento claro de GPU) pega a trava de testes antes.
  Testes longos copiam os relatórios parciais para fora do /tmp (notebook ou /mnt/sd/logs).

### 21/12 — awk do BusyBox sem matemática (teste do Impérios)
- **Sintoma:** passo do zoom contínuo falhou só no tablet ("Math support is not compiled in"); o `vazio()` do teste devolvia nada
  e o passo seguinte passou por sorte.
- **Regra:** em scripts de teste que rodam no tablet, awk só com `+ - * /` e comparações (nada de `^`, `log`, `sqrt`, `sin`);
  conferir um awk novo no tablet antes da rodada.

### 21/12 — validar o oráculo antes de bissecionar (Heroes `--testmap`)
- O teste do Heroes contava linhas de log erradas (3 por turno) e "passava" com 3 turnos que eram só o carregamento. Quando o
  contador foi corrigido, a falha (bug do modo espectador do `--testmap` do VCMI) apareceu e parecia regressão da REV 3; a bisseção
  (NK, flags, estado salvo) gastou ~1 h e uma REV de recuo. Regra: antes de bissecionar uma "regressão", rodar o teste novo contra
  a versão boa conhecida; se ela também falha, o problema está no teste (ou é antigo), não na mudança.

### 21/12 — pacote da loja compila o código ao vivo de `projetos/`
- **Sintoma:** a versão 0.4-1 do Brisa Impérios na loja mudou de conteúdo sem mudar de versão: o build de outra frente empacotou
  o `src/` que eu estava editando (ainda sem a bateria do tablet) e o 18 dela instalou no tablet.
- **Regra:** quem mexe num projeto que vira pacote (`*_SITE_METHOD = local` apontando para `projetos/`) trabalha numa cópia
  ou só grava no `src/` o que já passou no PC; o que vai para a loja sem teste no tablet precisa ser avisado ao coordenador.
  A loja compara por assinatura de conteúdo, não pela versão.

## 21/12 — Build no servidor (docs/32): três tropeços
- **Pacote órfão preso no CIFS derrubou o primeiro rsync do projeto** (`openttd-15.3-3.tar.gz`, EBUSY). **Regra:** espelhar a
  loja pelo catálogo (`loja.json`), nunca pela listagem da pasta (o `03s` já faz isso).
- **Dependência do host fora do Buildroot:** o `heretic-shareware` usa o `7z` do host (`command -v 7z`), e o servidor novo
  não tinha. O build parou aos 139 min. **Regra:** máquina de build nova recebe `p7zip-full`; antes do 1º build, rodar
  `grep -rhoE "command -v [a-z0-9_.-]+" buildroot-ext/package` e instalar o que faltar.
- **Script editado enquanto rodava:** o `03s … espera` (em segundo plano) morreu com "syntax error", porque o bash lê o
  script aos poucos e o arquivo mudou embaixo dele. **Regra:** scripts longos nossos têm o corpo entre `{ … exit; }`, e a
  gravação se faz em arquivo novo + `mv` (o `03s` já está assim).
- **fakeroot quebrado pelo logind (`semop(1): encountered an error: Identifier removed`):** o build roda como `admin`
  (uid ≥ 1000) e o `systemd-logind` (`RemoveIPC=yes`, o padrão) apaga os semáforos SysV do usuário quando a última sessão
  SSH dele fecha. O `faked` perde o IPC no meio do `post-fakeroot`, e a imagem sairia com dono e permissões errados. Foi
  parado e refeito. **Correção:** `/etc/systemd/logind.conf.d/brisa-build.conf` com `RemoveIPC=no` + restart do logind
  (testado: um semáforo criado numa sessão sobrevive ao logout). **Regra:** máquina de build em que o usuário entra e sai
  por SSH precisa de `RemoveIPC=no`; conferir `grep -c "Identifier removed"` no log de todo build.

## 21/12 — Xvfb compartilhado no SERVIDOR-CASA (Loja 4.0)
Várias frentes rodam testes em Xvfb no mesmo servidor. Número de display fixo (:93/:94) colidiu com outra frente: o teste
conversou com o X errado e o resultado parecia travamento/crash do app. **Regra:** script de teste no PC sorteia um display
livre (conferir `/tmp/.X11-unix/X<n>` e `/tmp/.X<n>-lock`), como o `scripts/teste-loja-pc.sh`. E o `tt_calibra` toca num ponto
sem zona de toque (senão abre coisas e o resto do teste fica fora de sincronia).

**21/12 22:48 — alarme falso do vigia (build "parado"):** o build terminou às 22:31 (`== OK`), mas a trava do build continuou com
`16 && 18`, e o 18 espera a trava do tablet (StarCraft sc5 levando ~5 min só para carregar). O vigia media só o log do build →
ALERTA 15 min e, aos 30, mataria o 18. Correção: com o 18 segurando a trava do build e nenhum `make` rodando, a parte do build não
vigia (o 18 tem prazo próprio de 75 min e a espera é vigiada pela parte do tablet). Ao religar o vigia: não usar `pkill -f` com
padrão que case com o próprio shell (matou a chamada; armadilha já conhecida).

**21/12 23h — dois `18` na fila:** frentes paralelas publicaram builds seguidos (2157, 2227) e cada uma enfileirou seu 18; o 2º
reinstalava/reiniciava no meio do 1º (rc=255, "esperado 2157", apps sem atualizar). Correção no 18: já dentro da trava do tablet, se
o build mudou desde a conferência, sai com 5 (outro 18 chegou antes) e segue só para `lojactl atualizar-todos`; o rc=255 com build
mudado conta igual.
Efeito colateral (23h): editei o 18 enquanto outra frente o executava → "erro de sintaxe na linha 44" (o bash lê o script aos
pedaços durante a execução). Regra: script que pode estar rodando (18, 03, 16, vigia) se edita gravando um arquivo novo e trocando
com `mv` (inode novo), nunca editando no lugar.

## 22/12 — Teste longo pendurado num ssh; texto digitado virando atalho (StarCraft)
- **O que houve:** (1) `timeout 3000 ssh … flock … explora.sh` esperou a trava por ~50 min; o ssh do PC deu timeout, o
  `explora` morreu com o SIGHUP no meio e deixou o Stratagus aberto e o volume em 0% (o trap não roda). (2) O caderno do
  StarCraft "digitou" o nome do save com a janela ainda não aberta: as letras foram para os atalhos do menu e o jogo gravou
  `game.sav` (nome padrão).
- **Regras:** teste longo no tablet = `setsid nohup sh -c "timeout N flock /tmp/tablet-teste.lock …" > /tmp/x.txt` e o PC só
  consulta o arquivo (o ssh nunca segura o teste). Antes de digitar num jogo: conferir que a janela de texto abriu (tela mudou)
  e tocar no campo; nomes de teste sem letras de atalho. Teste que salva no jogo guarda a pasta de saves inteira antes e a
  devolve no fim (nada do Alan se perde mesmo se o teste errar).
- **Medir antes de corrigir (CPU):** `scripts/testes/jogos/amostra-cpu.sh PID binário` (gdbserver por túnel SSH) achou em 15
  amostras o que o `top` não mostra (névoa "enhanced" do Stargus); a 2ª ideia (tela RGBA) foi medida, não ajudou e saiu.

- **(22/12) Rodada na fila da trava × reinício do tablet:** a rodada enfileirada no `/tmp` do tablet some quando outra frente
  reinicia (18): aconteceu 2× com o Impérios. O sondador local deve detectar o reinício (uptime caiu) e **reenfileirar**,
  não só desistir. O BusyBox `flock` **não tem `-w`**: prazo de espera = `timeout N flock …` (como o 18). As conferências de
  "tablet livre" (toque parado, janela) vão **dentro** da trava (`dentro.sh`), senão uma fila cheia nunca deixa a rodada entrar.
  Depois do build `20261221-2034` a janela ativa ociosa pode ser "Barra" (não só "Lancador").

## 22/12 — Laço de teste segurou a trava do tablet depois do prazo (estudo das interfaces, `docs/34`)
- **O que houve:** `setsid timeout 110 flock /tmp/tablet-teste.lock sh -c "while :; do …; done" &` — o `timeout` matou o
  `flock`, mas o `sh` do laço (filho dele, com o fd da trava herdado) continuou rodando e **segurando a trava** por ~8 min além
  do prazo, com 4 frentes na fila. Achado pelo `fuser /tmp/tablet-teste.lock` no fim; morto à mão.
- **Regra:** o prazo vai **dentro** da trava, em volta do trabalho: `flock /tmp/tablet-teste.lock timeout 100 sh -c "…"`
  (o `timeout` mata o laço; ao sair, a trava se solta). Fora da trava, só a espera (`timeout N flock … timeout M …`). No fim de
  todo teste: `fuser /tmp/tablet-teste.lock` e conferir que nenhum PID é nosso.
- Repetido: `pkill -f` com padrão que casa com o próprio shell matou a chamada (armadilha já conhecida).

## 22/12 — Filho do teste herdou o tratador de SIGTERM e matou o app (frente "apps alfa → beta")
- **O que houve:** no `tempo-teste`/`radio-teste`, o `tt_serve_clip_bg` (fork do teste que serve o CLIPBOARD para o Colar)
  era encerrado com `kill(filho, SIGTERM)`. O filho herdava o `signal(SIGTERM, ao_sair)` do teste, e o `ao_sair` faz
  `tt_encerra(app)`: matar o servidor da área de transferência **fechava o app sob teste**. Os passos seguintes falharam com
  "RSS -1" e "janelas 0" (parecia queda do app; o gdb mostrou saída normal).
- **Regra:** filho de teste volta os sinais ao padrão logo depois do `fork` (`teste-toque.h` já faz no `tt_serve_clip_bg`, com
  `tt_app = 0`) e, de preferência, termina sozinho pelo prazo (`waitpid`) em vez de levar SIGTERM.
- Também: duas rodadas no servidor ao mesmo tempo com displays fixos/sorteados podem cair no **mesmo display** (Livros e Rádio
  no `:171`): a captura da falha mostrou o app errado. Sortear e conferir `/tmp/.X11-unix/X<n>` antes de subir o Xvfb.

### 22/12 — teste com HOME isolado não abre o app no tablet (Brisa Monitor 2.0)
- **Sintoma:** `monitor-teste` 22/22 no PC (Xvfb) e 20 falhas no tablet; `saida.log`: "monitor: sem DISPLAY" com o X no ar.
- **Causa:** o teste lança o app com `HOME=<área isolada>`; o X do tablet sobe pelo startx com `-auth`, e o Xlib procura o
  cookie em `$HOME/.Xauthority`. No Xvfb do PC não há cookie, então o erro não aparece lá.
- **Regra:** teste que muda o HOME do app exporta antes `XAUTHORITY=<HOME real>/.Xauthority` (o `monitor-teste` faz isso no
  `main`). Passos que só conferem "nenhuma zona ruim" passam no vazio quando o app nem abriu: conferir também a tela.

**22/12 15:09 — vigia matou um build na fila:** com várias frentes, um `03` esperava a trava do build sem ter criado log ainda; o
vigia via o log mais novo (de 805 min atrás) "parado" e matou a sessão de quem esperava. Correção: só conta como build parado com um
`make` do Buildroot rodando. A frente que perdeu o build precisa relançar o `03`. (Ao religar o vigia: matar pelo PID, nunca
`pgrep -f`/`pkill -f` com o nome do script — casa com o próprio shell; aconteceu de novo.)

## 22/12 — Virada do build para o servidor: o que a comparação de equivalência achou (`docs/32` "Medições")
- **Build incremental velho ≠ config atual.** Os pacotes base do notebook são de 25/11; a config ganhou depois mesa-GL, gnutls,
  nettle, xz e bzip2, e o Buildroot **não recompila quem depende** quando uma opção opcional aparece. Um build do zero (servidor)
  ligou sozinho cairo-GL e chrony-gnutls: mais pesado e diferente do que o Alan testa. **Regra:** dependência opcional que não
  queremos vai explícita no `external.mk` (`<PKG>_CONF_OPTS += --without-…`), como já fazíamos com ffmpeg/mpg123; conferir com
  `readelf -d` (NEEDED) ao comparar builds, não só a lista de arquivos.
- **Variável de ambiente do build vaza para a imagem:** o `TMPDIR=/srv/build/tmp` da unidade foi parar no `session.conf` do dbus
  (`unix:tmpdir=…`, inexistente no tablet). **Regra:** o build roda com o ambiente mínimo do notebook (sem `TMPDIR`); ao comparar,
  procurar o caminho da máquina de build dentro da imagem (`grep -rl --binary-files=text /srv/build`) e comparar com a lista
  equivalente do notebook (a pasta pessoal, `~`).
- **O `packages-file-list.txt` do notebook perdeu a autoria de arquivos antigos** (OpenSSH servidor, Muttrc, temas do
  fluxbox/openbox): eles não saem com a loja nem com os "órfãos" e estão no tablet desde novembro. O servidor (build limpo) não
  tem isso. **Regra:** a lista de arquivos da imagem de um build limpo é a referência; vazamento de target velho só some com
  build do zero (ou limpeza do target).
- **Caminho fixo de máquina em script** (`~/build/ainol-a13/buildroot` no `loja.py`, `mkimage` do `br-out-weston` no
  `18-imagem-publica.py`): quebra calado em outra máquina (o "site" de 59 apps da loja saiu errado). **Regra:** usar `WORK`/variável
  ou não depender do build (o cabeçalho do U-Boot agora é escrito em Python).
- **Comparar sempre logo depois do build:** o `03s sobe` espelha a `loja/` do NAS no servidor por cima; o `loja.json` copiado
  depois de um `sobe` novo já era o do notebook (falso "igual").

### 22/12 — "loja fora do ar" que não estava (falso alarme)
Testei a 8088 do NAS pelo cabo do notebook e pelo servidor: timeout. O FortiGate só libera a 8088 para a Wi-Fi 192.168.23.0/24.
**Regra:** checar a loja do notebook com `curl --interface wlp2s0 http://192.168.10.30:8088/` (ou do próprio tablet); timeout pelo
cabo/servidor é normal. Antes de culpar o NAS, comparar uma porta sem serviço (timeout igual = filtro no caminho, não o nginx).

## 22/12 — interfaces (regras novas)
- Laço `select` + Xlib: idas e voltas ao X (XGetWindowProperty, XQueryTree) leem eventos para a fila; conferir
  `XQLength(d)` antes de dormir no `select` (senão o Expose espera o próximo prazo: tela branca por 10 s).
- Casca/WM que olha janelas de outros apps: instalar `XSetErrorHandler` que ignora BadWindow (a janela some entre a
  lista e a consulta; sem isso o Xlib encerra o programa).
- Laço vigia de processos em shell: conferir o pai (`kill -0 $PAI`) e o socket do X antes de relançar; senão, ao
  derrubar o X, ele sobrevive e sobe processos no X seguinte.
- Teste com X de teste no tablet: parar o laço do `S99estacao` com `/tmp/.x-parar`, subir `startx` de `/tmp` com
  setsid e fds fechados, e no fim `S99estacao start` (o tablet volta ao normal sem reiniciar).

### 22/12 (noite) — daemon religado dentro da trava herdou o fd da trava (frente "sistema")
- O `sistema-tablet-final2.sh` religou o `brisa-texto` da imagem com `setsid ... &` dentro de
  `flock /tmp/tablet-teste.lock timeout N sh …`: o daemon herdou o fd do `flock` e segurou a trava depois do fim da rodada
  (o `interface-teste` da outra frente ficou esperando até o `kill` manual).
- **Regra:** todo daemon religado dentro da trava fecha os fds antes do `setsid`:
  `( for f in 3 4 5 6 7 8 9; do eval "exec $f>&-"; done; exec setsid prog < /dev/null > log 2>&1 ) &`.
  No fim de cada rodada, `fuser /tmp/tablet-teste.lock` não pode listar nada seu.
- Medida de repouso logo depois do 18: o `S06loja` roda o `lojactl auto` 5 min após o boot; medir CPU em repouso só com
  uptime > 8 min.

### 22/12 (noite) — `interface-teste` na imagem 1739: 41/45 → causa no teste, não nas interfaces
- **T1e (menu da Clássica + Calculadora):** o menu abria (130–400 ms); o que falhava era o passo seguinte: o teste
  esperava 0,8 s fixos depois de tocar na categoria e, com ~140 apps da loja e ícones lidos do cartão, o `menu-classico`
  ainda não tinha trocado de categoria → não achava `app=calculadora`. T2e/T3e eram consequência (nenhuma Calculadora
  aberta para atravessar as trocas). **Regra:** depois de um toque que muda o estado, esperar o arquivo de estado mudar
  (com prazo), nunca um `sleep` fixo calibrado no PC.
- Na rodada do coordenador o menu nem abriu em 20 s, e uma reprodução logo depois de outra frente também falhou; minutos
  depois, abria sempre. Suspeita: ponteiro preso por outro cliente (barra de seleção do `brisa-texto` de um teste de outra
  frente). O teste agora pergunta antes de tocar (`brisa-classica --ponteiro`: tenta `XGrabPointer` na raiz, livre/preso),
  espera até 5 s e anota no detalhe do T1e.
- **T2r (repouso da Completa, 7 tiques/10 s):** medido 2 s depois da troca, ainda pegava a partida do lançador 3.2
  (ícones, fundo, temperatura). Em repouso de verdade o lançador gasta 11 tiques em 30 s (≈ 3,7/10 s). O teste agora mede
  5 s depois da troca: Completa 2 tiques/10 s.

### 23/12 — calibrador do toque gravou matriz ruim (resíduo 207–570 px) e não tinha como cancelar
- **O que houve:** o `calibra-toque` 1.x abriu por acidente (Configurações → Calibrar, ou menu Diagnóstico → Calibrar toque:
  um toque só abria), zerava a matriz na hora, não tinha Cancelar nem prazo, aplicava e **gravava no SD** qualquer resultado
  (resíduos de até 570 px no alvo 1) e terminava com "toque para sair" (com o toque já errado). Morto à força, deixava
  `/tmp/calibrando`, que escondia os botões flutuantes para sempre.
- **Regras (valem para toda tela que muda algo do sistema que pode tirar o próprio controle do usuário — toque, tela, rede):**
  1. abrir não muda nada: tela inicial com "Começar / Cancelar" e prazo de inatividade (20 s) que cancela sozinho;
  2. Cancelar sempre visível (≥ 44 px) e o botão físico (Home) também cancela (o `teclas` manda SIGTERM quando existe
     `/tmp/calibrando`);
  3. resultado fora do histórico bom é **recusado** sem aplicar (calibra-toque: média > 15 px ou máximo > 30 px; as boas
     do histórico ficam em 4–9 px de média e ≤ 18 px de máximo; ruins, 34–570 px);
  4. aplicado = provisório, com confirmação e contagem regressiva (15 s; sem resposta volta ao anterior); **só o Salvar
     grava**, e guarda a anterior (`.anterior`);
  5. qualquer saída restaura (atexit + SIGTERM/INT/HUP pelo laço + restauração assíncrona nos sinais de erro); arquivos de
     marca guardam o PID para que os outros reconheçam o órfão (`botoes-tela` apaga `/tmp/calibrando` de dono morto).
- **Teste que mexe em configuração de entrada:** nunca no dispositivo de verdade. O `calibra-teste` calibra o próprio
  dispositivo virtual do uinput (`brisa-teste-toque`) e o caminho do SD vem de variável; a matriz do `silead_ts` e o md5
  do conf do SD são conferidos antes e depois (e restaurados se mudarem). `teste-toque.h` ganhou `tt_remapeia()` para o
  teste seguir tocando no lugar certo depois que o app troca a matriz do dispositivo.
- **Janela override-redirect não recebe tecla** sem `XGrabKeyboard` (o foco fica no app do Matchbox): no Xvfb passava, no
  tablet a XF86HomePage do XTest não chegava (C10). BusyBox `flock` não tem `-w`: o prazo é o `timeout` de fora.

## 23/12 — Backup 3.0 e Diagnóstico (A6)
- **Repouso em máquina compartilhada:** contar forks do sistema inteiro (`/proc/stat processes`) no servidor dá falso FALHOU
  (outras frentes criam processos). Teste de repouso conta os **filhos do próprio app** (varredura de `/proc/*/stat` pelo ppid)
  e os tiques de CPU do app; o delta global só como informação.
- **Arquivo com nome de minuto:** dois backups no mesmo minuto têm o mesmo nome (o segundo substitui o primeiro) e o teste
  que conta arquivos acha que nada aconteceu. Teste identifica o arquivo novo pelo **mtime**, não pela contagem.
- **Serviço de fundo sem cron:** o tablet não tem cron. Serviço de app da loja = `/usr/lib/estacao/servicos/<app>` rodado pelo
  `.xinitrc` (vai para o fundo sozinho, `flock` de instância única, fecha os fds, sai se não tiver o que fazer) **e** iniciado
  pelo próprio app quando a opção liga. Cancelar um processo do fundo: `setsid` no **neto** (o que vira o motor), para o
  `kill(-pgid)` pegar o motor e os filhos (tar/gzip/curl).
- **App GL de teste dentro de outro app:** o teste de GPU roda num binário à parte (`sobre-gpu`) com SIGTERM tratado
  (desmonta o GL e sai com código 3); o app principal fala com ele por pipe e o fecha com SIGTERM + espera, nunca `kill -9`.
  O teste automático roda a GPU duas vezes seguidas e de novo depois de um SIGTERM no meio (o caso que travava o lima).
- **Altura real da janela:** no tablet a janela de app em paisagem tem **418 px** (barra do lançador + título do Matchbox), no
  Xvfb do servidor 448. Layout que "cabe" no PC pode sair da janela no tablet: prévias e testes de PC devem usar 800×418 e
  472×734 (o B2/R1 do tablet pegou o Restaurar fora da janela).
- **Teste de medição de toque com toque virtual:** o uinput passa pela calibração do tablet e erra sozinho (~13 px). Não
  exigir erro pequeno do app; exigir que o app registre **o mesmo ponto que o X entregou** (`XQueryPointer` depois de cada toque).

### 23/12 — Freeciv: "o patch trava o menu" era lentidão + espera fixa; a CPU estava no som e na animação
- Falha só no tablet e não no PC: antes de culpar o patch, **repetir no tablet com o mesmo binário** e um contador do laço
  (variável de ambiente, ex.: FC_DEPURA). O "menu não aparece" de 22/12 não se repetiu em 4 aberturas: o tablet estava
  ocupado e o teste tocava depois de 12 s fixos. **Regra:** o teste espera o estado (foto/arquivo) com prazo antes de tocar.
- **CPU de app parado: medir por fio** (`/proc/<pid>/task/*/stat`) antes de otimizar o laço. No Freeciv o laço era 2%;
  36% era o fio de áudio do SDL (música ogg; volume 0% não reduz) e 15% só misturando silêncio. Som aberto sem tocar custa.
- **Quem pinta a tela parada:** `gdb -p` (sudo no servidor, ptrace_scope) com `watch <flag de sujo>` + `bt` mostra a origem
  em segundos (no Freeciv: animação da unidade em foco a 10 Hz, cada pintura sobe a textura inteira).
- Xvfb no servidor compartilhado: conferir `/tmp/.X<n>-lock` antes de usar um display (usei o :93 de outra frente).
- Rodar teste longo no servidor com `setsid nohup` e ler o resultado depois: `timeout` no ssh mata o script e deixa
  órfãos (Xvfb, cliente, freeciv-server) que seguram o display.

## 23/12 — Estado do usuário com um escritor só (SI1, volume lembrado)
- **Preferência do usuário tem UM ponto de gravação** (comando ou função única), chamado por todas as interfaces. Quem
  muda o valor de forma passageira (alarme, teste, jogo) mexe só no estado ao vivo (amixer) e **nunca** no arquivo;
  "gravar o valor atual ao desligar" é proibido para preferência (grava o passageiro: o volume do alarme virou o lembrado).
- Cache de "último valor gravado" num processo é falso quando há outro escritor: compare com o **arquivo**, não com a memória.
- Ao mudar o caminho de uma ação de hardware (botões), conferir **todas as interfaces** (Completa, Clássica, Retrô):
  `killall -USR1 lancador` não existia na Clássica/Retrô.
- Teste que toca o sistema de verdade com o Alan perto: volume ≤ 10% por poucos segundos, `VOLUME_SEM_AVISO=1` para não
  avisar (e fazer gravar) a casca de verdade, arquivo em `VOLUME_ARQ` de teste, 25% no fim.
- **Processo filho que repete algo (som em laço) precisa morrer com o pai:** `getppid()` a cada volta + handler de SIGTERM
  no pai que para o filho e devolve o estado. Senão, kill/desligar deixam o laço órfão e o volume alto.
- "Perdido por desenho" precisa de janela de tolerância: um evento que cai durante o boot (antes do serviço subir) não é
  "perdido", é atrasado; conferir até a hora em que o serviço sobe, não até a hora do boot.

### 23/12 — Freeciv: "Sair" que não sai, saída lenta e SIGTERM perdido em laço aninhado (SI6)
- **Parou:** o Alan fechou o Freeciv pelo Sair do menu e a tela ficou parada (reiniciou o tablet).
- **Causas (PC + gdb):** o Sair do menu inicial do Freeciv original não sai (só fecha o menu); a saída esperava todo
  efeito de som acabar (5–8 s de janela congelada); um SIGTERM recebido durante o arrasto de um diálogo era consumido pelo
  laço aninhado; e o cliente saía sem desmontar o GL (risco da lima: tela congelada até reiniciar).
- **Correção:** patch `0008-saida-limpa` (marca de saída para todos os laços, GL desmontado em ordem, som ≤ 1 s,
  `alarm(10)` + `_exit` depois do GL). Teste `freeciv-sair-pc.sh` (PC) e `freeciv-sair-dentro.sh` (tablet).
- **Regras:**
  - todo jogo de terceiros que entra na loja ganha um teste de **todas** as saídas (menu inicial, menu do jogo, SIGTERM,
    ✕ do alternador, SIGTERM com o dedo segurando), cada uma medindo o tempo e conferindo que o servidor/filhos saíram;
  - "saiu" não basta: medir em quantos segundos; uma saída de 5–8 s com a tela congelada parece travamento para quem usa;
  - SIGTERM perdido: procurar laços de eventos aninhados (gdb com `break` no laço + `bt`); repor o evento não resolve,
    uma marca global de saída sim;
  - conferir no código do jogo se a saída desmonta o renderizador e a janela (muitos só fazem `exit`).

## 23/12 — Risco no PIN, tema por interface e imagens sem licença (Clássica 1.1, docs/34 §10)
- **Risco do fim do texto até o 1º círculo (caderno IF, Alan):** `cairo_show_text` deixa o ponto corrente no fim do texto;
  o `cairo_arc` seguinte liga esse ponto ao início do arco com uma reta. Regra: `cairo_new_path` (ou `new_sub_path`) antes de
  todo arco que vem depois de texto. Agora o `est_texto` limpa o caminho no fim (vale para todos os apps); a mesma correção
  sumiu com 1 pixel solto no "hoje" do Calendário. O teste lê a tela entre o texto e as bolinhas e conta pixels fora do
  fundo (`bloqueio-teste` B2r/B7r); o binário antigo serve de controle (o teste tem de FALHAR nele).
- **Tema por interface sem recompilar app por app:** o `tema_carrega()` (já chamado a cada redesenho) lê `interface=` na
  mesma leitura do `estacao.conf` e escolhe a paleta + o fator dos cantos (`EST_RAIO` dentro do `est_ret`). Custo: 1
  `fopen` por redesenho em vez de 2 (3,0 µs × 6,3 µs no PC). Para a troca valer na hora, a casca nova pede Expose a todas as
  janelas (`est_redesenha_todas`, com tratador de erro do X: janela que some no meio dá BadWindow).
- **Prova de "nada mudou" na interface padrão:** compilar o código NOVO do app com o cabeçalho ANTIGO e comparar os PNG de
  prévia pixel a pixel (0 diferenças em Loja, Arquivos, Configurações, Relógio).
- **Conteúdo sem licença clara (planos de fundo):** fica em `privado/` (nunca exportado), entra só num pacote da loja
  (`<PKG>_REDISTRIBUTE = NO` para o legal-info) e sai do espelho do GitHub por uma lista (`privado/loja-privados.txt`
  no `scripts/17 loja`). O ícone do pacote é desenho nosso, não recorte das imagens.
- **sh -c com caminho com espaços:** o projeto mora em ".../Ainol Novo 7 Rainbow"; dentro de `sh -c '…'` (namespace de
  teste), atribuição sem aspas quebra. Copiar para um caminho sem espaços antes (`/srv/build/<frente>/…`).

### 23/12 — rede pelo cabo USB: símbolo do kernel com nome errado passou calado
- **Parou:** nada chegou ao tablet, mas o build `20261223-1354` saiu com o kernel **sem gadget USB nenhum** (sem console
  `ttyACM0`): o fragmento pedia `CONFIG_USB_G_CDC_COMPOSITE=y`, que no 6.12 se chama `CONFIG_USB_CDC_COMPOSITE`; o kconfig
  ignora símbolo desconhecido sem aviso e, com `# CONFIG_USB_G_SERIAL is not set`, sobrou nada.
- **Correção:** o `03` confere cada `CONFIG_X=y|m` do `linux.fragment` no `.config` do kernel e aborta com **código 5** se
  faltar (testado contra o `.config` ruim: acusou `U_SERIAL_CONSOLE` e os demais). O gadget virou configfs (`S01usb` + `usb-modo`).
- **Regra:** opção nova de kernel → conferir o nome no `Kconfig` da árvore (`grep "config X" drivers/...`) antes do build;
  a guarda do `03` pega o resto.

### 23/12 — rsync do 03s caiu em "file has vanished: scripts/.__smb002B"
- **Causa:** trocar com `mv` um script que está rodando (o `18`) num compartilhamento CIFS deixa o arquivo antigo, aberto,
  renomeado para `.__smbXXXX` até o processo terminar; o rsync o lista e ele some no meio (código 24).
- **Correção:** `--exclude ".__smb*"` no espelhamento do `03s`.
- **Regra:** ao esperar um processo com `pgrep -f padrão`, o laço de espera casa consigo mesmo (o padrão está na linha de
  comando dele) e nunca termina: usar `pgrep -f "^/bin/bash scripts/18"` ou o PID.

### 23/12 — cliques fantasmas nas listas (Notícias e outras)
- **Parou:** no caderno (NO5), arrastar a lista de Notícias abria notícias sem querer.
- **Causa:** cada app decidia "foi clique" de um jeito: tolerância de 30–40 px ("o dedo escorregou"), olhando **um eixo só** e
  **sem limite de tempo**. Deslize de lado, diagonal curta, segurar parado e o "soluço" do touch (solta e aperta de novo no fim
  da rolagem, visto no Arquivos em 16/12) viravam cliques. Medido no PC: com a lógica antiga, os 4 gestos abriram a notícia.
- **Correção:** `est_toque_eh_clique()` no `estacao.h` (`EstGesto`: deslocamento máximo nos 2 eixos ≤ 12 px, 24 px na faixa de baixo
  da tela, onde o touch deriva; duração ≤ 400 ms; um toque que começa até 300 ms depois de uma rolagem é "emenda" e não abre).
  Decide **na soltura**. Aplicado em 15 apps com lista; teste comum `tt_gestos_fantasma()` / `tt_passo_fantasma()` no `teste-toque.h`.
- **Regra:** lista que rola abre item só com `est_gesto_clique()`. Nunca uma tolerância própria. O teste do app passa pelos 4 gestos.

### 23/12 — calibrador: a matriz afim não alcança os cantos de um touch que "comprime" nas bordas
- **Achado:** o mínimo quadrado puro dá erro baixo no meio (2–3 px) mas deixa os cantos 10–20 px longe da borda quando o sensor
  comprime perto da borda (modelo do CT8: linear até 93% e comprimido depois). Uma afim não corrige as duas coisas.
- **Correção (2.1):** alvos a 4% da borda (eram mais para dentro) e, se um canto bruto cair > 2,5 px aquém da borda, um 2º ajuste
  com restrição (os 4 cantos brutos a ≤ 2 px da borda; QP pequeno por conjuntos ativos). Só é aceito se o meio ficar ≤ 12 px
  e a média/máximo nos limites de 15/30 px. Senão fica o mínimo quadrado (o log mostra os dois).
- **Regra:** medir sempre o custo no meio de qualquer correção de borda, e testar com um modelo de sensor realista.

### 23/12 — alternador: casar a janela com o .desktop pelo comando, não pela 1ª palavra do Exec
- **Achado:** o alternador 1.2 comparava a 1ª palavra do `Exec` com a classe da janela; nos apps da loja ela é sempre
  `unico`, então **nenhum** app da loja achava ícone/nome. O Freeciv (título vazio) virava "<unnamed>".
- **Correção (1.3):** o `unico` exporta `BRISA_APP_CMD`; o alternador lê o `environ` do processo da janela e casa com o
  comando do .desktop. Os filhos herdam a variável, então o casamento também exige que JANELA/classe bata. Depois vêm JANELA/StartupWMClass e o programa.
- **Regra:** identificar um app sempre por algo que ele carrega (ambiente/classe), nunca pelo invólucro que o lançou.

### 23/12 — teste no tablet interrompido por atualização de outra frente
- A 1ª rodada da Sob Medida (14:20) morreu no reboot do `scripts/18` de outra frente (14:22). O `18` pega a trava de testes, mas o
  teste que estava esperando a mesma trava começou antes do reboot e foi cortado.
- **Regra:** quem pega a trava para reiniciar deve segurá-la até o tablet voltar. Um teste longo confere `uptime` no fim: uptime menor que a duração = rodada inválida, repetir.

### 23/12 — trava de testes presa num daemon que o teste abriu
- **Achado:** depois da 1ª rodada da Sob Medida, a `/tmp/tablet-teste.lock` ficou presa no `brisa-teclado`. O teste abriu o teclado, o daemon herdou o fd 3 da trava (o `flock` do BusyBox não fecha o fd no exec) e continuou vivo. Toda espera pela trava passou a vencer o prazo.
- **Diagnóstico:** `for p in /proc/[0-9]*; do ls -l $p/fd | grep -q tablet-teste.lock && echo $p; done`.
- **Regra:**
  - o script de teste fecha os fds 3–9 logo no início (`exec 3>&- … 9>&-`); o `flock` pai continua segurando a trava;
  - casca e lançadores fecham todo fd ≥ 3 ao iniciar, para não passar nada herdado aos apps.

### 23/12 — Navegador Brisa: atalhos de teclado do xdotool dependem do foco do X
- **Achado:** no teste em retrato (R1), o ◀ (`xdotool key alt+Left`) não voltava. A janela do Firefox no Xvfb nem sempre tinha o
  foco do X depois de um clique em outro lugar (campo local, menu), e a tecla ia para o lugar errado.
- **Correção (0.7):** voltar, avançar e recarregar vão pela extensão (`tabs.goBack/goForward/reload`). O xdotool fica só como reserva.
- **Regra:** um comando de navegação ao navegador remoto vai pela API dele (extensão), nunca por tecla simulada.

### 23/12 — estado do teste "velho" em modo sem redesenho
- **Achado:** o app só publicava o estado do teste ao redesenhar a barra (1x/s no ao vivo). No modo página a barra não é redesenhada
  parado, e o teste lia uma posição de rolagem e um valor de campo antigos (R4-5, R4-11 falhavam com o app certo).
- **Regra:** o estado do teste é publicado também ao fim de cada gesto e 1x/s em qualquer modo. Não pode depender do desenho.

### 23/12 — extensão do Firefox instalada por política só atualiza se a versão mudar
- **Achado:** o servidor novo pedia `pg_html` e a extensão respondia vazio em 8 ms: o perfil guardava a extensão antiga, porque
  o `manifest.json` continuava na mesma versão (0.7.0). A imagem do contêiner tinha o `.xpi` novo, mas o Firefox não o reinstalou.
- **Regra:** qualquer mudança em `conteudo.js`/`fundo.js` sobe a `version` do `manifest.json`.

### 23/12 — 5 s em toda conexão SSH ao tablet (achado na frente do cabo USB)
- **Sintoma:** SSH pelo cabo dava "Connection timed out during banner exchange" com prazo de 4 s; pelo Wi-Fi passava (prazo de
  10 s), mas também levava ~5,5 s. O dropbear de teste com `-F -E` mostrou 5–6 s entre "Child connection" e a autenticação.
- **Causa:** o Buildroot liga o DNS reverso do dropbear por padrão (`DO_HOST_LOOKUP`); o DNS 192.168.10.3 não responde à Wi-Fi do
  tablet (`nslookup` leva 5 s), então cada conexão esperava o prazo do resolvedor. Todos os testes e o vigia pagavam isso.
- **Correção:** `BR2_PACKAGE_DROPBEAR_DISABLE_REVERSEDNS=y` + `03s dirclean dropbear` (build `1434`): SSH 0,3–0,6 s pelo cabo, 1 s pelo Wi-Fi.
- **Regra:** "SSH lento" se mede no servidor (`dropbear -F -E -p 2222` de `/tmp`) antes de culpar a rede; atraso redondo de 5 s = DNS.

### 23/12 — tecla Ctrl presa no X do servidor: o link abria numa aba escondida
- **Achado:** depois da fase R1 (ao vivo), o 1º toque do modo página num link não navegava, nem um clique manual do xdotool.
  O ponteiro estava no lugar certo (captura do Xvfb). Só funcionou depois de soltar os modificadores (`keyup ctrl shift alt
  super`): um Ctrl ficou apertado de um atalho/gesto interrompido, e Ctrl+clique abria o link numa aba nova, em segundo plano.
- **Correção (servidor 0.8):** antes de todo clique (`t` do ao vivo e `P` do modo página), soltar os modificadores e o botão 1.
- **Regra:** quem injeta entrada num X compartilhado começa cada gesto do zero (soltar botões e teclas presos). Para depurar,
  tirar uma captura do Xvfb do contêiner (`ffmpeg -f x11grab`, gravando fora do tmpfs para o `docker cp` achar).

### 23/12 — ssh junta os argumentos numa linha só
- **Achado:** `ssh srv bash -s -- "$R" "$F" "paisagem retrato"` chegou lá como 4 palavras, e o retrato nunca rodava. O relatório
  de retrato que aparecia era o velho, de outra rodada.
- **Regra:** argumento com espaço para o ssh vai com aspas simples dentro das duplas. Conferir a data na 1ª linha do relatório.

### 23/12 — laço de som "não decente": um processo por repetição deixa buraco
- **Achado:** o alarme rodava `aplay alarme.wav` em laço, com 250 ms de espera entre um e outro. Somando os 430 ms de silêncio no
  fim do arquivo e a partida do `aplay`, cada repetição de 1,2 s tinha ~0,8 s de buraco. O "bip-bip" ficava irregular.
- **Correção (Relógio 1.3):** um `aplay -t raw` só, lendo de um cano. O filho lê o WAV uma vez e escreve o PCM sem parar. O
  silêncio do começo e do fim é cortado para a maior pausa interna do próprio som (180 ms), para o ritmo ficar regular. Medido no
  PCM que chega ao `aplay`: emenda extra de 0 ms, e o maior silêncio é o do próprio som. No tablet: 1 `aplay` em 6 s e 0 underrun.
- **Regra:** som em laço é um fluxo contínuo para um único tocador, nunca "toca, espera, toca". Para medir, olhe o fluxo (um
  `aplay` de mentira que grava o PCM no ritmo real) e os underruns do `aplay` de verdade.

### 23/12 — valor gravado na conf vence o padrão novo
- **Achado:** o pedido era "alarme a 100%". O padrão do `relogio_volume` passou de 70 para 100, mas o tablet tinha
  `relogio_volume=70` gravado no `estacao.conf` (de um ajuste ou teste antigo), e o padrão novo nunca valeria.
- **Regra:** quando o significado ou o padrão de uma opção muda, use uma **chave nova** (`relogio_volume_toque`) e deixe a velha
  ser ignorada. Antes de prometer o comportamento novo, confira o `estacao.conf` do tablet.

### 23/12 — estado de teste publicado antes da barra ser desenhada
- **Achado:** na Clássica e na Sob Medida, as zonas novas (hora e data da barra) são calculadas ao desenhar a barra. O estado do
  teste era publicado no redesenho da área de trabalho, que vem **antes** da barra. O teste lia `zona_hora=-1` ou o valor antigo.
- **Regra:** quem calcula zonas ao desenhar publica o estado **depois** de cada desenho que muda zonas. Isso só vale com o teste
  ligado (`CLASSICA_ESTADO`, `/tmp/interface-teste.on`), então não custa nada no uso normal.

### 23/12 — `flock -w` não existe no BusyBox
- **Achado:** `flock -w 60 /tmp/tablet-teste.lock …` saiu com "invalid option -- 'w'" e o teste não rodou.
- **Regra:** no tablet, o prazo da trava é por fora: `timeout N flock /tmp/tablet-teste.lock timeout M sh -c '…'`.

### 23/12 — relógio do IceWM: um comando só, decidido pela posição do dedo
- **Achado:** o IceWM tem só um `ClockCommand` (clique único com `TaskBarLaunchOnSingleClick=1`). Ele roda o comando por
  `runCommandOnce`; o resto da linha passa por `wordexp`, ou por `sh -c` se tiver `;&|`.
- **Solução:** `TimeFormat="%d/%m %H:%M"` e `ClockCommand="brisa-classica --toque-relogio"`. O comando desce pelo
  `XQueryPointer` até a janela mais funda debaixo do ponteiro (cada applet do IceWM é uma janela X). Dedo na metade esquerda abre
  o Calendário; na direita, o Relógio. Testado no Xvfb com um `xclock` no lugar.

### 23/12 — comparação "antes × novo" com outra frente mexendo no mesmo arquivo
- **Achado:** o "antes" do Configurações veio do espelho do servidor (build das 14:55). Entre a minha cópia e a edição,
  outra frente pôs a chave "Mostrar a hora na barra" no mesmo arquivo. O "antes" ficou sem essa mudança, e a comparação
  deixou de medir só o tema. Passou por sorte: a linha nova só aparece na Clássica.
- **Regra:**
  - o "antes" é o arquivo ATUAL com só a minha mudança revertida;
  - conferir com `diff antes atual`: só as minhas linhas podem aparecer;
  - antes de cada edição, reler o arquivo comum, com troca exata (`assert count == 1`). Um `sed` às cegas pode apagar a
    mudança da outra frente.

### 23/12 — medidas no tema sem mudar um pixel da Completa
- **Regra:** cada constante virou um campo com o valor antigo, e as contas derivadas mantêm a forma exata. Exemplos:
  `8 * it / 26` com it = 26 dá 8,0; `x + it + 16` dá o 42 de antes; `(W < 600 ? 0.8 : 1) * 1.0`.
  Quando o resultado em ponto flutuante pode mudar (`(a - b) + b`), a função recebe os dois valores, como o `xd` do
  `est_ajuste`.
- **Prova:** a comparação PNG a PNG das 3 interfaces que não podem mudar, em claro/escuro e paisagem/retrato
  (`scripts/teste-tema98-pc.sh compara`).

### 23/12 — `flock` do BusyBox não tem `-w`
- `flock -w 240 arquivo cmd` no tablet só imprime o uso e sai (o teste "rodou" em 0 s). Prazo = `timeout N flock arquivo cmd`.

### 23/12 — A Loja sai no SIGHUP (não é "reler")
- O Menu iniciar relê a lista no SIGHUP, mas a Loja usa o mesmo tratador do SIGTERM e **fecha**. Um `killall -HUP loja` vindo das
  Configurações (para reler uma opção) fecharia a Loja na cara do usuário. Regra: antes de mandar sinal a um app, conferir o
  `sigaction` dele. Opção global nova (ex.: `dois_toques`) é lida ao abrir; só quem trata SIGHUP como "reler" recebe o sinal.

### 23/12 — App da loja que vira parte da imagem
- Sair da loja tem dois caminhos, e os dois são necessários. (1) A receita vai para `receitas-fora/`, entra no
  `retirados.lista` e o `lojactl atualizar` remove o pacote. Isso só acontece quando o catálogo é baixado. (2) O
  `lojactl ativar` do boot do sistema novo (sem a marca `loja-ativado`) vê que um `usr/bin/` do pacote é um **arquivo de
  verdade** da imagem e remove o pacote na hora. Sem (2), o `loja-<id>.desktop` aparecia ao lado do da imagem até a próxima
  atualização do catálogo.
- A remoção só apaga o que está na `.lista` do pacote (a raiz no cartão e os links); dados do app (`/mnt/sd/alarmes.txt`,
  `~/.estacao`) ficam. Serviço que antes só o lançador da Completa subia vai para o gancho `/usr/lib/estacao/servicos/`
  (vale para as 4 interfaces).

### 23/12 — Mudar o padrão de um toque quebra os testes que "tocam para abrir"
- Com "dois toques" ligado, todo passo de teste que tocava uma vez para abrir passou a só marcar. Correção: um helper
  `toca_abre()` (toca; se o estado publica `marcado=` e não abriu, toca de novo) e passos próprios com `EST_DOIS_TOQUES=0|1`
  no ambiente do app. O teste escolhe o modo, em vez de depender do `estacao.conf` da máquina.

### 24/12 — Texto cortado no 1º acento = locale do Xlib, não do app
- Sintoma: na Retrô "Código QR" → "C", "Relógio" → "Rel", mas "Backup no NAS" inteiro. O `.desktop` e o menu gerado estavam
  certos; o `wm.log` do IceWM dizia `Locale not supported by C library or Xlib`. A glibc tinha o `C.UTF-8`; o Xlib não
  (o `BR2_ENABLE_LOCALE_PURGE` apaga `/usr/share/X11/locale/en_US.UTF-8` e o `locale.alias`, porque a lista branca tem
  `en_US`, não `en_US.UTF-8`). Programa do Xlib que faz `setlocale` cai no locale C e para no 1º byte não ASCII.
- Regra: texto cortado exatamente antes de um acento → olhar o log do programa e testar `XSupportsLocale()` no tablet (com
  `XLOCALEDIR=/tmp/...` dá para provar a correção sem mexer em `/usr`). Correção no `post-build.sh` (só o mapa UTF-8, ~4 KB).
- O servidor (Ubuntu, Xlib completo) não reproduz: o teste que pega isso é o `retro-teste` no tablet (RT1/RT2/RT5).

### 24/12 — Estado na barra que depende de outro programa: ouvir o X, não só o toque
- O ⌨ da Sob Medida relia o teclado só quando a casca era tocada; fechado pelo ✕ do svkbd ou pelo "teclado esconder", ficava
  verde. Correção barata: `SubstructureNotify` no root e reconferir em 0,15/0,5/1,2 s a cada map/unmap/destroy de janela
  alheia (o `killall` leva um instante para o processo sumir). Sem eventos, sem trabalho: repouso continua 0 tiques.
- O teste tem de fechar o teclado **por fora** (`teclado fechar`) e esperar o estado mudar sozinho (S26).

### 24/12 — `captura` não recebe caminho
- `captura <arg>` = espera `<arg>` segundos e grava em `/root/Imagens/Capturas/captura-<data>.png`. Teste que chama
  `captura $D/x.png` não falha: grava na pasta de imagens do usuário. Nos testes: `captura` e mover o mais novo dessa pasta
  para o diretório do teste (corrigido no `retro-teste` e no `interface-teste`).

### 24/12 — IceWM do PC tem o próprio LIBDIR
- O IceWM compilado para o PC (prefixo `/srv/build/brisa-interfaces/pc`) acha `taskbar/desktop.xpm` no LIBDIR dele antes do
  `desktop.png` do tema; no tablet o LIBDIR é `/usr/share/icewm` e só existe o tema. Para o PC espelhar o tablet, o
  `teste-retro-pc.sh` monta o mesmo diretório nos dois lugares.

### 24/12 — BusyBox `flock` sem `-w` (de novo) e trava ocupada por outra frente
- `flock -w 30 …` no tablet só imprime o uso; o teste "não rodou" em silêncio. Sempre `timeout N flock arquivo cmd`.
- A outra frente trocava o modo do USB (`usb-modo arquivos`) com a trava: o SSH pelo cabo some no meio. Teste no tablet:
  esperar a trava (é para isso que ela existe) e, se o SSH cair, reler o relatório depois.

### 24/12 — redesenho por relógio, não por mudança (Configurações → Sistema, 16–21 tiques/10 s)
- O ciclo de 2 s das Configurações redesenhava a tela toda em toda seção que não fosse Tela/Som/Energia, mudasse algo ou não.
  No A13 um desenho completo custa 5–9 tiques. Regra: **todo timer de app compara uma assinatura barata (sem processo) do
  que a tela mostra e só redesenha se mudou** (`sec_assinatura()`: minuto, `/tmp/wifi-estado`, log da atualização).
- Não pôr na assinatura valor que o próprio desenho altera (MHz da CPU sobe ao desenhar → laço) nem que oscila sem
  significado (RAM livre, mesmo em faixas de 8 MB, mudava 4×/10 s no servidor). Esses valores são relidos junto com o que
  muda de verdade (o minuto).
- Teste: `energia-teste` E19 percorre as 10 seções e mede tiques e redesenhos do ciclo (`redesenhos_ciclo` no estado).

### 24/12 — casca da tela inicial: testar sem derrubar a sessão
- Para rodar um lançador/Clássica de teste no tablet: `kill -STOP` no laço da casca do `brisa-sessao` (pai do
  `/tmp/brisa-casca.pid`), encerrar a casca, testar, `kill -CONT` (o laço sobe a da imagem em ~2 s). Duas cascas juntas brigam
  pelo `XGrabKey` (o lançador sai com BadAccess). Base: `scripts/testes/casca-toque/casca-toque-tablet.sh`.
- Marca de "dois toques" numa tela que fica sempre atrás (lançador): sem prazo, a marca sobrevivia até a volta à tela
  inicial e o 1º toque abria direto. Apagar no ciclo que já existe (10 s, marca ≥ 8 s), sem timer novo.

### 24/12 — MTP abria a sessão e parava: o kernel jogava fora o 2º comando (A14)
- **Achado:** com o `umtprd` (FunctionFS), o PC mandava OpenSession (chegava, resposta enviada) e depois GetDeviceInfo, que
  **nunca** chegava ao daemon; a libmtp esperava 20 s e o gvfs dizia "Unable to open MTP device". Instrumentando o `umtprd`
  (read/write com retorno no log): o `read()` seguinte era enfileirado **depois** que o PC já tinha mandado o pacote.
- **Causa:** o `musb_ep_restart()` do 6.12 (commit "usb: musb: Fix hardware lockup on first Rx endpoint request", nov/2024)
  dá FLUSHFIFO no endpoint OUT quando o 1º pedido chega à fila vazia: o pacote que esperava no FIFO some. A rede (ECM) e o
  console (ACM) não sentem porque mantêm vários pedidos na fila; daemon síncrono (MTP, um `read()` por vez) perde todo
  comando que chega logo depois da resposta.
- **Correção:** `patches/linux/0006-usb-musb-rx-pacote-antes-do-pedido.patch`: com RxPktRdy e endpoint ligado, o pacote
  fica e é lido por um work item (`musb_g_rx` fora do `usb_ep_queue`, que era o motivo do flush); sem pacote, o flush de antes.
- **Regra:** "funciona com ECM/ACM" não prova o caminho OUT de um gadget novo: testar com um daemon síncrono. Para depurar
  FunctionFS sem tracing no kernel: compilar o daemon com log em cada `read`/`write` e comparar com o `LIBMTP_DEBUG` do PC.

### 24/12 — configfs: cada `printf` é um write, e o atributo guarda só o último
- O `report_desc` do HID, escrito com vários `printf` seguidos, ficou só com o último pedaço ("collection stack underflow"
  no PC). Atributo binário do configfs = **uma escrita só** (um `printf` com o descritor inteiro, ou `cat` de um arquivo).

### 24/12 — `timeout N flock … timeout M cmd`: o N vale para tudo
- `timeout 30 flock trava timeout 120 sh -c '…'` corta em 30 s (o `flock` roda o comando como filho). N = espera pela
  trava + M. E um teste que derruba a rede do cabo roda no tablet com `setsid` (o SSH pode cair no meio).
