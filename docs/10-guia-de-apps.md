# Guia de apps da Estação A13 — premissas e checklist

Este é o documento de referência para **qualquer app novo** (nosso ou de terceiros empacotado na loja). Ele junta as premissas do Alan (27–28/11/2026) e as lições dos testes. Leia antes de começar e confira o checklist no fim antes de publicar.

## 1. Premissas do projeto (valem para tudo)

1. **Leveza em primeiro lugar.**
   - Entre duas soluções, a mais leve é a primeira opção: C + cairo antes de GTK, shell do BusyBox antes de Python.
   - Nada fica rodando em segundo plano sem necessidade (dormir em `select`/`poll`, nunca em laço com `usleep`).
   - Software pesado vai para a **loja** (instalado no microSD); só o essencial fica na imagem (que roda em RAM).
2. **Pensado para toque.**
   - Alvos com **44 px ou mais**, e a área de toque maior que o desenho (as bordas do touch são imprecisas; `zona()` já soma 6 px).
   - **A faixa de baixo da tela (~3–4 cm) é imprecisa**: o dedo deriva 10–36 px entre apertar e soltar (medido em 28/11). Botões importantes lá embaixo precisam ser grandes. A ação acontece no *soltar* dentro da mesma zona do *apertar*, com tolerância.
   - Nada depende de mouse, de botão do meio, de clique duplo ou de teclado físico.
   - Retorno visual imediato ao tocar (`est_realca` no ButtonPress).
3. **Tela cheia / maximizado.**
   - Apps normais abrem maximizados **abaixo da barra de status**, com título e ✕ na barra do Matchbox (`est_janela_app`).
   - Tela cheia só para telas de sistema, jogos e vídeo.
4. **Sempre duas alternativas quando fizer sentido.**
   - A versão **super leve** (Xorg + Matchbox) é a principal; a "mobile" (Weston) é a segunda opção.
   - Na loja, oferecer também a versão **modo texto** quando ela for útil (ex.: VPN gráfica + VPN modo texto).
5. **Visual "profissional".**
   - Tela inicial limpa, só com os essenciais; o resto fica no menu iniciar, por categoria.
   - Seguir o tema claro/escuro e a fonte global (ver §3).
6. **Português do Brasil** em tudo que o usuário vê.

## 2. Regras de comportamento (decididas em 28/11)

| Regra | Como aplicar |
|---|---|
| **Nenhum app abre 2x** | Tocar de novo traz a janela existente para a frente. App nativo: `est_ja_aberto(d, "classe")` logo após o `XOpenDisplay`. App da loja: o atalho passa pelo `unico` automaticamente. |
| Visualizador chamado com **outro arquivo** | Troca pelo novo: `est_unico(d, "classe", argc > 1)`. |
| Exceções à instância única | Editor de texto, terminal, SSH, Área remota, janelas de ferramentas dos painéis. Na receita: `UNICO="0"`. |
| **Formulário = app nativo** | Entrada de dados (servidor, usuário, senha...) é tela nativa com campos, não perguntas num xterm (lição da VPN). |
| **Campo visível acima do teclado** | O teclado virtual (dock, 230 px) encolhe a janela. Mesmo assim, ao focar um campo, mostre-o no alto (modo compacto) e chame `teclado mostrar` / `teclado esconder`. |
| **Colar** | Todo campo de texto aceita a tecla "Colar" (Shift+Insert) e Ctrl+V: `if (est_tecla_colar(&e.xkey)) est_cola(d, win, buf, sizeof buf);` |
| **Seleção no campo** (2.1, 19/12) | Segurar o dedo → o `brisa-texto` manda o botão 3 (app da lista `NATIVOS`) com o dedo ainda na tela → `est_mt_abre(x, y, senha)` seleciona a **palavra** sob o dedo (separadores: espaço `/ : . @ ? & = # , ;`) e, sem soltar, arrastar estende (lupa 2× acima). Ao soltar: realce, **duas alças** (gotas abaixo do texto, toque 48 px) e a barra **acima do campo**: Copiar / Recortar / Colar / Apagar / Selecionar tudo (só o que vale). Arrastar uma alça muda a ponta (com lupa). Toque fora desmarca. Ligação no app: `est_mt_liga(d, win, desenha)` depois do `XMapRaised`; no desenho do campo **em foco**, antes do texto, `est_mt_campo(cr, campo, desenhado, tx, base, tam, maxw, topo, alt)` com os mesmos números do `est_texto` (substitui o antigo `est_mt_realce`); no ButtonPress do botão 1, primeiro `if (est_mt_aperta(x, y)) { alvo = -2; continue; }`; com a barra aberta `est_mt_toque(z, …)` (ela se fecha sozinha: **não** zerar `est_mt.aberto` depois — "Selecionar tudo" e as alças a mantêm); ao digitar `if (est_mt_substitui(v)) l = strlen(v);` (apaga a seleção; a letra vai no fim, onde está o cursor); tecla Colar `est_mt_cola(d, win, v, tam)` (cola no lugar da seleção). `est_mt.tudo` = "há seleção" (zerar = desmarcar). Senha: a seleção é sempre o campo todo e sem Copiar/Recortar. Ignorar o ButtonRelease que vem logo depois de abrir a barra. |
| **Copiar de dentro do app** (19/12) | `est_copia_dp(d, texto)`: grava o texto na raiz e avisa o `brisa-texto` por ClientMessage — **sem processo novo**; o texto continua colável depois que o app fecha e aparece o aviso "Copiado". `est_copia(texto)` (sem Display) continua valendo. Linha de comando: `brisa-texto --copia < arq`, `brisa-texto --mostra` (`area-transf` é link para ele). |
| **Copiar segredo** (21/12) | Senha, PSK, token: `est_copia_secreta_dp(d, texto)` — não entra no histórico do **Copiados** (o `brisa-texto` 2.3 guarda os últimos 10 textos só na RAM) nem fica na propriedade da raiz; `est_copia_secreta_dp(d, "")` esvazia o Colar. Linha de comando: `brisa-texto --copia --secreto`. |
| **Foco do teclado** (29/11) | Ao abrir um campo: `est_foca(d, win)` antes do `teclado mostrar`. Sem isso o X pode ficar em PointerRoot e as teclas do teclado virtual vão para o próprio teclado. |
| **Senha** (29/11) | Mascarada, com o botão de olho `est_olho` (zona própria, alterna `est_ver_senha`; zerar ao fechar o campo). |
| **Leveza no desenho** (29/11) | A função de desenho não cria processos (`popen`, `system`, `est_sistema`): leia estados de fora num cache (ao abrir e num temporizador) e só desenhe. Use buffer duplo (`cairo_push_group`). Não grave na NAND a cada movimento do dedo (só ao soltar). |
| **Gesto universal** (2.1, 19/12) | Apps de fora: segurar 0,7 s → anel; **soltar sem arrastar** → a palavra sob o dedo é selecionada (toque duplo emulado) nos apps de texto (`TEXTO_APPS` + terminais; app de texto novo entra nessa lista); nos outros sai só a barra com "Selecionar palavra"; **arrastar** sem soltar → o app seleciona, com **lupa 2×** acima do dedo. Ao soltar: **alças** nas pontas (achadas comparando a janela antes/depois, XGetImage só nessa hora) e a barra **acima da seleção**: Selecionar tudo (Ctrl+A; as alças vão para o texto todo) / Copiar (Ctrl+C) / Recortar (Ctrl+X) / Colar (Shift+Insert) / Mais… (clique direito). Com as alças na tela o toque fica com o `brisa-texto` (EVIOCGRAB): alça → arrasto (Shift+botão 1; no xterm botão 3 = estender); fora → some tudo e o toque é **repassado ao vivo** ao X (o toque fora funciona normalmente); 60 s parado → some. Se o mapa toque→tela (matrizes do libinput) não bater com o ponteiro (> 40 px) fica só a barra, sem alças. Terminais (`TERMINAIS`): Copiar (a seleção já está copiada) / Colar / Mais…. App nativo com seleção própria ou sem texto entra em `NATIVOS` do `package/brisa-texto/src/brisa-texto.c`. Desligar: Configurações → "Segurar o dedo" (`clique_longo`). |
| **Seleção por teclado** (2.2, 19/12) | Editores GTK (`TECLAS_APPS` no `brisa-texto.c`: leafpad, mousepad, geany, abiword, gnumeric) não usam mais o Shift+clique para estender (no GTK 2.24 o clique dentro da seleção mexe a ponta errada). Palavra: clique simples no ponto + Ctrl+→ Ctrl+← Ctrl+Shift+→ (se o realce não cobrir o dedo, Ctrl+← Ctrl+Shift+→; se nada realçar, toque duplo). Alça: ← ou → sem Shift (no GTK vão para a ponta) + Shift+→/← × nº de letras do PRIMARY põe o cursor na ponta da alça; o arrasto vira Shift+setas pela diferença (largura média da letra e altura da linha medidas na seleção), conferindo a ponta real na tela a cada envio; andar na horizontal não troca de linha (trava no fim da linha). Editor GTK novo entra em `TECLAS_APPS`. **Teste automatizado:** `DISPLAY=:0 brisa-texto-teste [leafpad|xterm|nativo]` (toque virtual pelo uinput; relatório `/tmp/brisa-texto-teste.txt`) — rodar depois de mexer no `brisa-texto` ou no `est_mt_*`. |
| **Senhas nunca gravadas** | Senha só na memória e zerada depois (`memset`); campo mascarado (•). Configurações sensíveis no SD com permissão 600; nunca no projeto. |
| **Abrir outro programa** | `est_executa(cmd)` (fork duplo: sem zumbis). Nunca `fork()` + `exec` direto sem recolher o filho. |
| **Abrir um link** (23/12, Alan) | Sempre `est_executa("abre-link 'URL'")` (endereço sem esquema ganha https://). Ele usa o **navegador padrão** (Configurações → Apps padrão: Navegador Brisa, NetSurf, Dillo, Links, Lynx). Nunca chamar um navegador fixo. Arquivo `.html` local: `abrir ARQUIVO` (vai para um navegador que funciona sem servidor). |
| **Rodar comando e esperar** | `est_sistema(cmd)` (funciona com SIGCHLD ignorado; `system()` puro devolve -1). |
| **Configurações do usuário** | `conf_le` / `conf_le_int` / `conf_grava` (em `/mnt/sd/estacao.conf`), sem `sync()` a cada gravação. |
| **Apps de terminal** | Viram **painel**: arquivo `.painel` (botões grandes) que roda cada ferramenta via `painel-roda`; dados de entrada com `$(pergunta "Texto" [padrão])`; rede da Wi-Fi com `$(rede-local)`. |

## 3. Base técnica dos apps nativos

- **Cabeçalho comum:** `buildroot-ext/package/comum/estacao.h`. Ele traz:
  - tema claro/escuro (`tema_carrega()` a cada redesenho) e fonte global (`EST_FONTE`, aplicada no `est_texto`);
  - desenho: `est_fundo`, `est_cartao`, `est_botao`, `est_texto` (reduz a fonte até caber), `est_cabecalho`, `est_faixa`;
  - **controles que mudam com a interface (C98, 23/12):** `est_campo` (caixa de texto), `est_interruptor` (liga/desliga),
    `est_ajuste` (− valor +), `est_lateral` (coluna lateral), `est_placa` (cartão com sombra própria). Use essas
    funções em vez de desenhar à mão, e as medidas do tema (`EST_M.linha`, `EST_M.botao_h`, `EST_M.lateral`…) em vez de
    constantes: a Clássica sai no estilo anos 90, compacta, sem `if` de interface no app (`docs/34` §12);
  - toque: `zona()`, `zona_em()`, `est_realca()`, `est_marca_toque()`;
  - janela e processo: `est_janela_app()`, `est_pediu_fechar()`, `est_ja_aberto()`, `est_unico()`, `est_executa()`, `est_sistema()`, `est_cola()`.
- **Modelo mínimo** (ver `package/calculadora` ou `package/sobre`):
  1. `XOpenDisplay` → `if (est_ja_aberto(d, "meuapp")) return 0;`
  2. Janela do tamanho da tela + `est_janela_app(d, win, "Nome", "meuapp")`.
  3. Superfície cairo; desenhar com `cairo_push_group` → `cairo_pop_group_to_source` (sem piscar).
  4. Laço de eventos tratando:
     - `Expose` e `ConfigureNotify` (redimensionar a superfície);
     - `ButtonPress` com realce, `ButtonRelease` executando a ação se a zona for a mesma;
     - `KeyPress` com Esc, colar e campos;
     - `est_pediu_fechar`.
  5. Atualizações periódicas com `select` e timeout (ex.: 1 s), nunca laço ocupado.
  6. **Lista que rola (23/12):** abrir item só com `est_gesto_aperta`/`est_gesto_move`/`est_gesto_clique` (`EstGesto`, ≤ 12 px
     nos 2 eixos, 24 px na faixa de baixo, ≤ 400 ms, sem "emenda" de rolagem); nunca tolerância própria. No teste do app:
     `tt_passo_fantasma()` (`teste-toque.h`).
- **Pacote Buildroot local:** `package/<app>/Config.in` + `<app>.mk` (`SITE_METHOD = local`, compila com `$(TARGET_CC)` e `-I.../package/comum`) e um `source` em `buildroot-ext/Config.in`.
- **Teste de compilação rápido** (sem build completo): compilar com o `arm-*-gcc` de `~/build/ainol-a13/br-out-weston/host/bin`, usando o `pkg-config` dele.

## 4. App na loja (receita)

- Arquivo `buildroot-ext/loja/receitas/<id>.receita`:

```
PACOTE="pacote-principal outros-pacotes"   # pacotes do Buildroot (o 1º dá a versão)
CONFIG="BR2_PACKAGE_..._OPCAO=y"            # opções extras (mudou opção? <pkg>-dirclean)
NOME="Nome no menu"
DESCRICAO="Uma frase clara do que faz."
CATEGORIA="Internet|Multimídia|Escritório|Utilitários|Jogos|Diagnóstico|Segurança"
EXEC="comando"                              # sem "unico": o loja.py acrescenta
ICONE="<id>/icone.png"                      # PNG 128x128: oficial do projeto ou desenho (scripts/icones-loja.py); nunca só texto
REV="1"                                     # suba a cada mudança da receita/raiz
# opcionais: JANELA="classe ou título"  UNICO="0"  SEM_DESKTOP="1"
```

- **Arquivos extras** em `loja/receitas/<id>/raiz/` (scripts em `usr/bin`, painéis em `usr/share/estacao/paineis`).
- **Bibliotecas:** pacotes usados por 2+ apps viram `bib-*` sozinhos. Não duplique bibliotecas à mão.
- **Atualização:** a assinatura do conteúdo muda sozinha; os tablets atualizam automaticamente. Subir o `REV` deixa a versão visível.
- **Nada da loja na imagem:** o build tira da imagem tudo o que só a loja usa. Confira o aviso "já faz parte da imagem" no log.
- **Ícone e categoria obrigatórios:** app sem categoria fica perdido.
- **REGRA DOS ÍCONES (Alan, 19/12):** "Todos os programas da loja devem ter ícones; só não vai ter ícone o programa em que
  realmente não for possível conseguir um ícone ou não existir nenhuma alternativa viável. Isso vale para todos os
  programas instalados também." Na prática:
  1. **ícone oficial** do projeto, tirado do código-fonte que o Buildroot baixou (licença livre do próprio projeto);
  2. senão, **desenho próprio** (pictograma em cairo no `scripts/icones-loja.py`), coerente com o estilo da Estação;
  3. **nunca** só uma letra ou palavra numa caixa colorida (o `gera-icone.py` de texto ficou só para rascunho);
  4. o PNG fica **dentro da pasta da receita** (`<id>/icone.png`, 128 px): nada de caminho do tema do notebook
     (`/usr/share/icons/Pop/...`), que some se o notebook mudar;
  5. exceção só com justificativa na receita: `SEM_ICONE="motivo"` (o `loja.py` avisa no build quem está sem ícone);
  6. mudou o ícone → subir o `REV`, para os tablets receberem.

## 5. Processo

1. **Medir antes de corrigir.** Ferramentas por SSH:
   - `xdotool` para janelas;
   - `evtest` para o touch;
   - `captura` para ver a tela;
   - console USB `/dev/ttyACM0` com o tablet fora da rede.

   Mostrar os números ao Alan.
2. **Testar scripts numa área isolada** antes da imagem (ex.: `LOJA_BASE`/`LOJA_SISTEMA`/`LOJA_TRAVA` no `lojactl`; BusyBox do notebook com cuidado: o do tablet tem outros recursos).
3. **Mudança = imagem nova + boot**, ou pacote novo na loja. Nunca trocar binários ao vivo.
4. **BusyBox não é GNU:**
   - sem `date +%N`;
   - `tar` sem `-z` (use `gzip -dc |`);
   - `wget` sem HTTPS (use `curl`).

   Conferir antes de usar.
5. **Variáveis do sh são globais**: em funções de scripts, use nomes próprios (bug do `lojactl` em 28/11).
6. **Registrar tudo**:
   - diário em `docs/03`;
   - lista em `docs/08`;
   - visão geral em `docs/09`;
   - loja em `docs/07`;
   - este guia, se surgir regra nova.
7. **Primeiro o geral, depois cada app:** a revisão fina de cada app vem depois que a base está estável.

## 5b. Teste automatizado (diretriz do Alan, 20/12)

Todo app novo ou melhoria tem um **teste automatizado** que roda no tablet antes de qualquer teste humano:
- programa/script nosso (`<app>-teste`), no mesmo pacote, executado por SSH (`scripts/ssh-tablet.sh 'DISPLAY=:0 <app>-teste'`);
- gestos por toque virtual (`uinput`, como o `brisa-texto-teste`), `xdotool`, `captura` e leitura do estado real;
- relatório `/tmp/<app>-teste.txt` com PASSOU/FALHOU por passo + capturas; mede também CPU/forks em repouso;
- **maturidade mínima para o caderno do Alan:** ≥ 90% passando, sem travar nem gerar core, retrato e paisagem;
- o caderno (`docs/13`) cita o teste e lista o que ainda falha como "conhecido".
- **base pronta (21/12):** `package/comum/teste-toque.h` (toque uinput ou XTest, toque longo, digitação com acento, CLIPBOARD,
  CPU/RSS, relatório) + o app publicando estado e zonas com `<APP>_ESTADO` (`tu_estado_*` do `texto-util.h`); exemplos:
  `notas-teste`, `tarefas-teste`. Iterar no PC antes: Xvfb + matchbox no SERVIDOR-CASA (`scripts/teste-notas-tarefas-pc.sh`).
- **Acentos:** o `XLookupString` devolve Latin-1; converter o keysym com `tu_utf8_de_keysym` (`texto-util.h`).
- **Busca em listas (22/12):** use `package/comum/busca.h` (a da Loja 4.0 e do Menu 3.0): textos dobrados com `tu_dobra`,
  `bu_palavras` + `bu_pontua(nome, categoria, resto, …)`; 2ª passada com `aproximado=1` só se a 1ª não achou nada.

## 6. Checklist antes de publicar

- [ ] Alvos ≥ 44 px; nada essencial pequeno na faixa de baixo; ação no soltar, com realce no apertar.
- [ ] Maximizado abaixo da barra (`est_janela_app`), ✕ funciona (`est_pediu_fechar`), Esc fecha ou volta.
- [ ] Tema claro e escuro conferidos; fonte global (Pequeno a Muito grande) não quebra o layout.
- [ ] Instância única (`est_ja_aberto`/`est_unico` ou `unico`), ou exceção justificada (`UNICO="0"`).
- [ ] Campos de texto: teclado abre e fecha, campo visível acima dele, colar funciona, senha mascarada e nunca gravada.
- [ ] Sem laço ocupado; CPU parada em repouso (conferir com `top` por SSH).
- [ ] Processos filhos com `est_executa`/`est_sistema` (sem zumbis).
- [ ] Textos em PT-BR; mensagens de erro claras.
- [ ] Receita com NOME, DESCRICAO, CATEGORIA, **ícone de verdade** (oficial ou desenho, nunca só texto; regra dos ícones, §4), 128 px na pasta da receita, e REV; versão modo texto, se fizer sentido.
- [ ] Compila com o toolchain do Buildroot; build passou; o app aparece na loja/menu.
- [ ] Testado no tablet por toque, pelo Alan; resultado registrado em `docs/03` e `docs/08`.

### Jogos e controle na tela (15/12, decisão do Alan)
- Jogo que roda pelo **RetroArch** (núcleo libretro) usa os **botões do próprio RetroArch** (overlay de
  `scripts/gera-overlay.py`, com `input_driver = "udev"` no `.cfg` do jogo), **nunca** o nosso controle (`jogar`).
- O **Brisa Controle** (`jogar`) fica só para jogos nativos sem outra opção (DOOM/prboom, Flare, DOSBox, ScummVM...).
- Antes de empacotar um jogo novo, procurar primeiro um núcleo libretro dele.

## Regra de GPU (20/12)
App que desenha pela GPU (SDL_Renderer/GLES) **sai desmontando o GL**: `SDL_RenderFlush` + `glFinish`, liberar texturas, `SDL_DestroyRenderer`, `SDL_DestroyWindow`, só então sair. Nunca destruir textura no meio do quadro (fila liberada após o present). Sair "seco" (`_exit`, `kill -9`) trava a GPU (lima) no próximo app GL. Detalhes: `docs/30-aprendizado.md`.
