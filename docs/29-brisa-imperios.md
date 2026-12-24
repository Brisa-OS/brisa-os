# 29 — Brisa Impérios (documento de projeto)

> Jogo de estratégia histórica em tempo real, **original**, feito para toque e para o Ainol Novo 7 (A13, 1 núcleo
> a 1 GHz, 462 MB de RAM, Mali-400). Pedido do Alan em 20/12/2026. Nome definido (20/12). Repositório próprio:
> `brisa-imperios` (Brisa-OS, nasce privado).

## 1. Ideia em uma frase

Comece com uma vila e alguns aldeões, colete comida, madeira, pedra e ouro, avance pelas eras da Antiguidade e vença
pela conquista, pela maravilha ou pela sobrevivência. Partidas curtas (15–30 min), jogáveis só com o dedo, numa
tela de 7".

## 2. Limites (o que o jogo **não** é)

- **Não é um clone do Age of Empires.** As mecânicas do gênero (coleta, eras, treino, construção) são livres. A arte,
  os sons, os nomes, a interface e o visual de qualquer jogo comercial **não** são usados nem imitados. Nada de "quase
  igual".
- Identidade própria: nome, interface Brisa (tema, `estacao.h`), arte vinda do **0 A.D.** (livre, ver §6) e sons livres.
- Nomes de eras, unidades e prédios são **históricos e genéricos** (Idade do Bronze, hoplita, quartel), não os de
  outro jogo.

## 3. Restrições do hardware (metas que mandam no desenho)

| Recurso | Meta |
|---|---|
| Quadros | ≥ 20 q/s rolando o mapa com 100 unidades; simulação fixa em 10 passos/s, desacoplada do desenho |
| RAM | ≤ 120 MB no total (arte em atlas compactados, carregados por civilização) |
| Mapa | até 96×96 blocos (pequeno 64×64 como padrão) |
| Unidades | até ~150 no total (2–4 jogadores) |
| CPU em repouso | 0 com o jogo pausado/em segundo plano |
| Tela | 800×480 paisagem (retrato: só menus) |
| Download | ≤ 40 MB por civilização inicial |

Renderização 2D isométrica com sprites pré-renderizados (sem 3D no tablet). SDL2 com textura de GPU (GLES2 pelo
SDL_Renderer) para blit de sprites; cairo só nos menus. A simulação é determinística (inteiros/ponto fixo), o que
deixa salvar, repetir e testar automaticamente.

## 4. Regras do jogo (versão 1)

### Recursos
Comida (caça, coleta de frutos, fazenda, pesca), madeira, pedra e ouro. Aldeões carregam até 10 e levam ao centro
ou a um depósito.

### Eras (4)
1. **Era da Pedra** — centro da vila, casa, depósito, celeiro, quartel.
2. **Era do Bronze** — mercado, arqueiros, cavalaria leve, muralha de madeira, fazenda.
3. **Era do Ferro** — templo, oficina de cerco, infantaria pesada, torres, navios.
4. **Era Imperial** — maravilha, unidades de elite, muralha de pedra.

Avançar de era custa recursos e tempo, e exige duas construções da era atual.

### Unidades (núcleo, comum a todos)
Aldeão, lanceiro, arqueiro, batedor a cavalo, espadachim, cavaleiro, catapulta, sacerdote (cura e converte), barco
de pesca, galé. Pedra-papel-tesoura simples: lança > cavalaria > arqueiros > infantaria > lança.

### Civilizações (por fase)
- **Fase 1:** Atenienses (helênicos) e Romanos (republicanos), que já têm arte completa no 0 A.D.
- **Fase 2:** Cartagineses, Egípcios (ptolomaicos), Persas.
- **Fase 3:** Celtas (bretões/gauleses), Ibéricos, Maurianos.

Cada civilização: 1 bônus econômico, 1 unidade única e prédios com a sua arquitetura (o 0 A.D. tem tudo isso).

### Vitória
Conquista (destruir os centros e as unidades militares), Maravilha (manter de pé por 5 min) e Sobrevivência (em
cenários).

### Modos
Partida avulsa contra o computador (2–4 jogadores, 3 níveis), cenários curtos de tutorial e, depois, uma campanha
histórica simples. Multijogador fica fora da versão 1 (custo de rede e sincronia).

## 5. Toque (o mais importante)

| Gesto | Ação |
|---|---|
| Tocar numa unidade/prédio | seleciona |
| Tocar no chão com seleção | mover (ou atacar/coletar conforme o alvo: a ação contextual) |
| Arrastar a partir de área vazia | caixa de seleção |
| Toque duplo numa unidade | seleciona todas do mesmo tipo na tela |
| Arrastar com 2 dedos / pinça | rolar / zoom (2 níveis) |
| Segurar 0,5 s | menu radial de ordens (patrulhar, parar, formação, guarnecer) |
| Minimapa (canto) | tocar = pular; arrastar = rolar |
| Barra inferior | botões ≥ 44 px: construir, treinar, eras, grupos 1–4 |

Regras da casa: alvos ≥ 44 px com área de toque maior que o desenho; nada depende de mouse ou teclado; a borda de
baixo tem botões maiores (a trava do aperto ajuda); retorno visual a cada toque (anel e marcador no destino). O
`brisa-texto` ignora a janela do jogo (lista IGNORADOS).

## 6. Arte: 0 A.D. renderizado em 2D

### Licenças
- **Arte do 0 A.D.** (modelos, texturas, animações): **CC BY-SA 3.0** → podemos usar e modificar, com **crédito**
  (Wildfire Games e os autores) e a **mesma licença** para a arte derivada.
- **Código do 0 A.D.:** GPL-2.0+ (não usamos o motor; só a arte).
- **Música e sons do 0 A.D.:** conferir arquivo por arquivo (a maioria CC BY-SA). Na dúvida, sons de bancos CC0.
- Consequências: os sprites gerados ficam sob CC BY-SA 3.0, num repositório/pasta de arte separado com
  `CREDITOS.md`; o código do Brisa Impérios pode ser MIT ou GPL (decisão abaixo).

### Linha de produção (no notebook, automatizada)
1. Baixar a versão estável do 0 A.D. (arquivos `public.zip` do mod `public`) e conferir o hash.
2. Extrair os modelos (COLLADA/`.dae` e `.pmd`), texturas (`.dds`/`.png`) e as animações das unidades e prédios
   escolhidos.
3. **Blender sem tela** (`blender -b -P renderiza.py`), versão portátil em `~/build/ferramentas` (sem sudo):
   câmera ortográfica isométrica fixa (ângulo e escala iguais para tudo), luz fixa, fundo transparente.
4. Para cada unidade: **8 direções** × animações (parado, andar, atacar, coletar, morrer), 8–12 quadros cada;
   prédios em 1 direção, com estágios de construção (fundação, 50%, pronto) e destruído.
5. Cor do jogador: renderizar uma máscara separada do tecido (o 0 A.D. já marca a cor do jogador nas texturas) e
   tingir no tablet.
6. Reduzir para o tamanho do jogo (aldeão ~32 px de altura no zoom normal), quantizar e montar **atlas** por
   civilização (PNG indexado ou ETC1 para a GPU do Mali), com um `.json` de quadros.
7. Terreno: tiles isométricos (64×32) gerados das texturas de terreno do 0 A.D., com transições.
8. Tudo reprodutível: `scripts/imperios-arte.sh` refaz a arte inteira a partir do `public.zip`.

### Tamanho estimado
Por civilização: ~25 unidades × 8 direções × ~40 quadros ≈ 8 000 quadros pequenos → ~15–25 MB em atlas. Terreno,
recursos e interface: ~10 MB. Meta da fase 1 (2 civilizações): ~50 MB instalados.

## 7. Arquitetura do código

C (C11) + SDL2 (desenho e entrada) + cairo/`estacao.h` (menus, tema, idioma). Módulos:

| Módulo | Função |
|---|---|
| `mapa` | grade isométrica, alturas simples, água, recursos; gerador aleatório (continental, ilhas, costa) |
| `sim` | passo fixo de 100 ms: ordens, coleta, produção, combate, eras; determinístico, sem `float` |
| `caminho` | A* hierárquico em blocos de 8×8 + campo de fluxo para grupos; cache de rotas |
| `ia` | máquina de estados por objetivo (economia → expansão → exército → ataque); 3 níveis; roda a 2 Hz |
| `desenho` | câmera, ordenação por profundidade, atlas, névoa de guerra, minimapa, interface |
| `toque` | gestos (§5) sobre os eventos multitoque do SDL |
| `dados` | civilizações, unidades e custos em arquivos de texto (fácil de equilibrar e de traduzir) |
| `salvar` | estado da simulação + semente |
| `teste` | modo sem tela (`--teste`) e roteiros de toque (ver §8) |

## 8. Testes automatizados (diretriz de 20/12)

- **Simulação sem tela:** `imperios --teste partida.txt` roda N minutos acelerados e confere invariantes: recursos
  nunca negativos, unidades dentro do mapa, sem travar em rota, a IA chega à era 2 em tempo X, partidas iguais com a
  mesma semente (determinismo).
- **Desempenho no tablet:** cena padrão com 100 e 150 unidades → q/s, RAM, tempo do passo da IA e do caminho;
  relatório em `/tmp/imperios-teste.txt`.
- **Toque:** roteiros com o toque virtual (`uinput`, base do `brisa-texto-teste`): selecionar, caixa, mover,
  construir, treinar, minimapa; confere o estado da simulação depois de cada gesto.
- Maturidade mínima para o caderno do Alan: ≥ 90% passando, ≥ 20 q/s na cena padrão, sem core.

## 9. Fases e esforço (estimativa honesta)

| Fase | Entrega | Conteúdo |
|---|---|---|
| **0 — Linha de arte** | sprites de 1 aldeão, 1 soldado, 1 casa e o terreno, renderizados do 0 A.D. | Blender sem tela, atlas, prova de tamanho e nitidez no tablet |
| **1 — Protótipo** | mapa pequeno, câmera, toque, aldeões coletando madeira e comida, casas, centro, 1 unidade militar, combate simples | mede q/s e RAM no tablet; teste automático da simulação |
| **2 — Jogo mínimo** | 4 recursos, 2 eras, 6 unidades, 8 prédios, IA fácil, vitória por conquista, 1 civilização | primeira partida completa |
| **3 — Versão 1** | 4 eras, 2 civilizações, IA em 3 níveis, névoa, minimapa, salvar, sons, tutorial | entra na loja |
| **4 — Expansão** | +3 civilizações, maravilha, navios, cenários e campanha | |

Fases 0–1: algumas semanas de frentes em paralelo. Versão 1: meses. A IA e o equilíbrio são o que mais consome tempo
depois da arte.

## 10. Decisões do Alan (20/12)

**Decidido:** escala (20/12) **32 px no zoom 1× + zoom 2× por pinça**; nome **Brisa Impérios**; código **GPL-3**; fase 1 com **Atenienses e Romanos**; **sem multijogador** na v1; pt e en desde o início.

Perguntas originais:

1. **Nome:** "Brisa Impérios" fica?
2. **Licença do código:** MIT (como os apps da Brisa) ou GPL-3 (combina com a arte CC BY-SA)? Sugestão: **GPL-3**.
3. **Civilizações da fase 1:** Atenienses e Romanos?
4. **Escopo da v1:** sem multijogador (sugestão), só contra o computador.
5. **Idioma:** pt e en desde o início (catálogo `idioma.h`).

## 11. Riscos

- **Desempenho:** 150 unidades com caminho e IA num núcleo de 1 GHz. Mitigação: passo fixo a 10 Hz, IA a 2 Hz,
  campos de fluxo para grupos, limite de população.
- **Arte em escala pequena:** modelos do 0 A.D. feitos para 3D de perto podem ficar ilegíveis com 32 px. Mitigação:
  a fase 0 prova isso antes de tudo (contorno, saturação, escala maior).
- **Tamanho:** 8 direções × muitas animações pesa. Mitigação: 5 direções espelhadas (o 0 A.D. é simétrico na maioria),
  menos quadros nas animações raras.
- **Licença:** manter os créditos e a CC BY-SA na arte derivada; nada de outro jogo comercial.

## 12. Infraestrutura: servidor próprio (proposta do Alan, 20/12)

Um servidor só para o Brisa Impérios, independente do notebook:
- **VM no Proxmox**, Ubuntu 24.04: 6–8 vCPU, 12–16 GB de RAM, 100 GB de disco (Blender + arte + builds).
- **O que roda lá:** Blender portátil sem tela (linha de arte, §6), o SDK do Buildroot (`make sdk`: toolchain + sysroot
  relocáveis, ~300 MB — compila o jogo para o tablet sem o Buildroot inteiro), SDL2/cairo de host + Xvfb para testar
  o jogo no próprio servidor (simulação e desenho), git e `gh` para o repositório `brisa-imperios`.
- **Controle:** (a) eu comando pelo SSH a partir do notebook (chave dedicada, sem senha guardada); ou (b) uma sessão
  do Claude Code rodando na VM, com Remote Control, que recebe tarefas por mensagem e trabalha sozinha mesmo com o
  notebook desligado. Dá para começar por (a) e ligar (b) depois.
- **Rede:** a VM precisa de saída para a internet (downloads, GitHub) e, para os testes no tablet, de SSH até
  192.168.23.69 (regra no FortiGate, feita pelo Alan).
- **Entrega:** o pacote do jogo volta para a loja pelo fluxo normal (receita no `buildroot-ext` + `loja.py`), ou o
  servidor gera o `.tar.gz` com o SDK e eu publico no NAS.

## 13. Fase 0 — resultado (20/12)

**Linha de arte pronta e conferida automaticamente: 67/67 conferências OK (100%).** Código, LEIA-ME e créditos
em `projetos/brisa-imperios/` (`arte/zad.py`, `arte/renderiza.py`, `arte/pos.py`, `arte/fase0.json`,
`arte/imperios-arte.sh`); prévias em `projetos/brisa-imperios/previas/`. Nada de arte bruta do 0 A.D. no projeto; o
repositório no GitHub ainda não foi criado.

- **Servidor:** Blender 4.5.18 LTS portátil e 0 A.D. 0.28.0 (`art/` + `simulation/templates/`, 2,7 GB) em
  `/srv/brisa-imperios/`, os dois com o sha256 oficial conferido; 8 pacotes apt de bibliotecas (lista no LEIA-ME).
  Tudo com `nice -n 15 ionice -c3` e 6 threads; os contêineres do Tela/YT não foram tocados.
- **Achado:** o `public.zip` não traz `.dae`/`.png`: só malhas `.pmd`, animações `.psa` e texturas `.dds` em cache.
  Fizemos o leitor próprio (`zad.py`: PMD/PSA, actors com variantes e props aninhados, skinning em numpy) e o Blender
  só renderiza (Cycles na CPU, sem OpenGL). Os prop points do PMD já vêm relativos ao osso.
- **Actor completo:** a aldeã (corpo, cabeça, machado na coleta) e o hoplita (corpo, cabeça, capacete pilos, escudo
  aspis com as 2 partes, lança) montados como no jogo; casa grega com os 5 props de telhado/decoração; fundação
  `fndn_4x4`; obra a 50% = casa cortada na metade da altura + andaime da fundação.
- **Câmera:** ortográfica 30°/45° (tile 64×32), render a 4× e redução para 1× e 2×; aldeã com **32 px** no 1×;
  prédios/árvores a 0,6× da escala das unidades. Detalhes no LEIA-ME.
- **Cor do jogador:** máscara separada de 1 bit; o tingimento pela luminância fica bom (azul/vermelho na cena).
  A casa grega quase não tem área de cor do jogador (8 px no 1×): prédios vão precisar de bandeira/faixa própria na
  Fase 1 para identificar o dono.
- **Terreno:** 6 terrenos (grama, grama 2, terra, areia, água provisória, chão de floresta) em blocos 4×4 sem costura.
- **Medidas (servidor, 6 threads):**
  - aldeã 0,08 s/quadro, hoplita 0,14 s/quadro, casa 1,5 s/quadro (só a cor; a máscara custa ~+120%);
  - rodada inteira (363 quadros + máscaras + pós) em ~100 s;
  - atlas paletizados: aldeã 208 quadros = 52 KB (1×) + 143 KB (2×); hoplita 144 quadros = 49 + 139 KB; casa
    3 estados = 10 + 34 KB;
  - atlas 1× da aldeã = 288×1160 px → ~650 KB na RAM em 16 bits.
- **Projeção por civilização:** 2 tipos de apoio com 6 coletas + 10 militares (idle 4, andar 8, ataque 6, morte 6;
  8 direções) + 22 prédios × 3 estados ≈ **3.100 quadros**, **~20 min de render** e **~4,5 MB de atlas (1×+2×)**.
  Na RAM, só o 1×: ~14 MB por civilização em 16 bits, ou ~7 MB mantendo os índices de 8 bits + paleta por cor de
  jogador. Duas civilizações por partida = 15–30 MB, dentro da meta de ≤ 120 MB do §3. O download (1×+2× ≈ 4,5 MB)
  fica bem abaixo de 40 MB.
- **Teste automatizado da fase:** `imperios-arte.sh` sai com 0 só se o Blender terminar e o `pos.py` conferir
  contagem e tamanho de todos os quadros, atlas × JSON, os tiles de 64×32/128×64, as cenas de 800×480/1600×960 e a
  altura da aldeã (28–36 px). Relatório em `saida/<data>/final/relatorio.txt` (cópia em `previas/relatorio-fase0.txt`).
- **Pendências para a Fase 1:**
  - fixar a correspondência direção → rumo na tela;
  - água animada de verdade;
  - pontinhos nas junções de 4 losangos (fundo tapa hoje);
  - sombra elíptica das unidades;
  - bandeira nos prédios;
  - variar cabeças/roupas por semente.

## 14. Fase 1 — protótipo jogável (20/12)

**Protótipo rodando no tablet, com os três testes automáticos passando:** simulação 31/31, toque 24/24 (100%) e bench.
Código em `projetos/brisa-imperios/src/` (C11, GPL-3), dados do jogo em `projetos/brisa-imperios/dados/` (0,9 MB,
CC BY-SA 3.0) e prévias e relatórios em `previas/fase1-*`. Nada foi para a imagem nem para a loja. Rodou de `/tmp/imperios`
no tablet.

- **Arte nova (servidor, `arte/fase1.json`, 101/101 conferências):**
  - aldeã colhendo frutas, construindo e morrendo;
  - hoplita morrendo;
  - centro da cidade ateniense em 3 estados (fundação `fndn_6x6`, obra com andaime, pronto);
  - arbusto de frutas.
  
  O `zad.py` passou a ignorar `<animation>` sem arquivo (os prédios defensivos têm só eventos). O `pos.py` junta tudo
  sozinho quando acha os trabalhos da Fase 1, e o `arte/exporta.py` converte os atlas para o formato do jogo (`.txt` de
  linhas, sem JSON).
- **Simulação (`jogo.h`, `sim.c`, `mapa.c`, `caminho.c`, `ia.c`):**
  - só inteiros, 10 passos/s, comandos numa fila (jogador e IA iguais), portanto determinística;
  - mapa 64×64 simétrico por ponto (lago, florestas, 6 arbustos por base);
  - A* em 8 direções, sem cortar quina, com alvo "ao lado de";
  - coleta com ida e volta ao centro (carga 10);
  - obra com várias aldeãs, treino com fila de 5 e população (centro 10, casa +5, teto 50);
  - combate corpo a corpo (prédio leva 1/3 do dano), auto-ataque dos hoplitas parados, morte com animação, vitória.
- **IA vermelha:**
  - pensa 1×/s e divide as aldeãs entre comida e madeira;
  - faz casa quando falta população e treina até 9 aldeãs, depois hoplitas;
  - ataca quando junta 3 hoplitas parados.
- **Direção dos sprites:** d0 olha para cima-direita na tela e gira no sentido horário. Rumo `(di,dj)` no mapa →
  `d = (2 − octante(di, −dj)) mod 8` (`direcao()` em `sim.c`). Pendência da Fase 0 resolvida.
- **Tela (`tela.c`, SDL2 com o renderizador `opengles2`):**
  - atlas tingidos por jogador ao carregar, uma textura por animação (o atlas 2× da aldeã tem 3.896 px de altura, perto
    do limite de 4.096 do Mali-400);
  - sombra elíptica, anéis de seleção, barras de vida/obra/treino e bandeira com a cor do dono nos prédios;
  - água "anda" trocando o tile do bloco a cada 0,7 s;
  - barra de cima (madeira, comida, população, relógio), minimapa e barra de baixo com botões de 96×56;
  - pausa e vitória/derrota.
  
  O terreno é desenhado numa textura do tamanho da tela e só é refeito quando a câmera anda ou a água muda. Isso
  levou o desenho de 49 para 14 ms por quadro.
- **Toque (§5):**
  - tocar seleciona, ou dá a ordem conforme o alvo: coletar, atacar, construir ou entregar;
  - arrastar faz a caixa e o toque duplo pega todas do mesmo tipo na tela;
  - dois dedos rolam e a pinça alterna o zoom 1×/2×;
  - segurar 0,5 s abre o menu de ordens (só "Parar" por enquanto);
  - o minimapa pula e rola, e o modo construir mostra um fantasma verde/vermelho.
  
  Unidades e recursos ganham dos prédios grandes no mesmo ponto: antes, tocar numa árvore perto do centro selecionava
  o centro.
- **Testes automáticos:**
  - `imperios --teste` (simulação, 31 conferências):
    - mapa, comandos e invariantes a cada passo;
    - 15 min de IA × IA duas vezes com o mesmo hash (determinismo);
    - tempo por passo.
  - `teste-toque.sh` + `imperios-toque` (dedo virtual pelo uinput, como o `brisa-texto-teste`):
    - 24 conferências pelo estado que o jogo publica (`--estado`);
    - capturas em `/tmp/imperios-capturas/`.
  - `imperios --bench 60`: IA × IA com a câmera passeando e trocando de zoom.
- **Medidas no tablet:**

  | Medida | Valor |
  |---|---|
  | Simulação | 0,15 ms/passo (pior 16 ms) |
  | Abertura | 3,6 s, arte carregada em 2,5 s |
  | Quadros por segundo | 41 no início; 62 parado depois de 1 min; 36 no bench com a câmera sempre andando (pior quadro 79 ms) |
  | CPU do jogo | 69–72% (o laço não dorme entre quadros) |
  | RAM | RSS 16 MB; texturas 40 MB na GPU (CMA) |
  
  Meta do §3 (≤ 120 MB, ≥ 20 q/s) cumprida com folga.
- **Conhecido / próximo:**
  - aldeãs que terminam a obra ficam paradas (deviam voltar a coletar);
  - IA × IA não é equilibrada (o azul, que pensa primeiro, perde na semente 11);
  - sem névoa, sem som e sem textos traduzidos (pt fixo);
  - o menu de segurar só tem "Parar";
  - CPU alta porque desenha sem parar: limitar a 30 q/s quando nada muda;
  - transições de terreno com borda dura;
  - retrato: o lançador vai forçar paisagem, como os outros jogos.

## 15. Fase 2 — jogo mínimo (20/12)

- **O que entrou:**
  - **Conteúdo:** 4 recursos (madeira, comida, pedra, metal), 2 eras (avanço no centro: 300 madeira, 500 comida, 100 metal, 40 s).
    Unidades: aldeã, infantaria (hoplita/legionário), escaramuçador, 4ª unidade (arqueiro/triário, era II), cavaleiro e aríete (era II).
    Prédios: centro, casa, armazém, celeiro, fazenda (comida sem fim), quartel, torre (atira) e templo (cura; era II).
    Civilizações: Atenienses e Romanos, com tabelas próprias (`TIPOS_CIV`).
  - **Combate:** dano por tipo (corte, lança, distância, cerco), com multiplicadores (lança × cavalo 3×, aríete só em prédio).
    O dano de cada passo é aplicado no fim dele, para todos ao mesmo tempo: quem é processado primeiro não leva vantagem.
  - **Ordens novas** (menu de segurar): Parar, Atacar aqui (ataque em movimento), Trabalhar (aldeãs), Recuar.
  - **Pendências da Fase 1 resolvidas:**
    - a aldeã volta a coletar depois da obra; na fazenda nova, ela já começa a trabalhar nela;
    - unidades não entram em prédio novo (o passo que entraria num ladrilho ocupado vira recálculo de caminho);
    - o A* tem um orçamento por passo (6000 nós) e o que passar disso fica para o passo seguinte: 110 unidades lutando
      dão 0,37 ms por passo no tablet (o pior passo caiu de 131 ms para 8,5 ms).
  - **Desenho:**
    - os 28 grupos de arte foram renderizados no servidor (25 min);
    - o `exporta.py` recorta cada quadro no pixel visível e reempacota em prateleiras, o que dá 3,9 Mpx em 1× e 14,9 Mpx em 2×
      (antes: 5,3 e 20,9);
    - o zoom 2× só é carregado quando é usado;
    - bordas suaves entre terrenos: o vizinho "mais alto" invade metade do ladrilho em degradê, desenhado na textura-cache
      do terreno, sem custo por quadro;
    - flechas e dardos aparecem no desenho;
    - barra de cima com os 4 recursos, a população e a era.
  - **Interface:** página "Construir" com os 8 prédios (custo em quadradinhos coloridos); quartel e centro com treino; botão Era II.
  - **Ritmo:** 30 q/s com toque recente, 20 q/s depois de 8 s sem toque; em pausa, só desenha com evento.
  - **Som:** SDL2_mixer com 9 efeitos do 0 A.D. (CC BY-SA 3.0, créditos e origem de cada arquivo no `CREDITOS.md`).
  - **Textos:** pt/en (`texto.c`), lidos de `idioma=` no `/mnt/sd/estacao.conf` ou de `--idioma`.
  - **Opções:** `--civ 1` joga com os Romanos; no Menu, "Jogar com".
- **IA (fácil):**
  - economia por metas, com rebalanceamento a cada 5 s (estoque > 400–800 → falta < 80–200);
  - armazém perto de onde se coleta; celeiro e fazendas quando as frutas acabam; até 4 quartéis; torre; templo; era II;
  - ondas de ataque de 6, 9, 12… até 18 unidades; com vantagem de 1,5× sobre o exército inimigo, vai com tudo;
  - aríetes direto no centro.
- **Testes automáticos:**
  - `imperios --teste`: 46 conferências, entre elas:
    - os 4 recursos e cada prédio;
    - a volta ao trabalho;
    - as eras e as unidades de era II;
    - o templo curando e a torre atirando;
    - o escaramuçador atirando a 4 ladrilhos;
    - o aríete;
    - as ordens novas;
    - o determinismo: o mesmo hash no notebook e no tablet;
    - o equilíbrio em 12 partidas IA × IA (6 sementes × 2 lados), com conquista em ≤ 30 min em pelo menos 8;
    - 110 unidades lutando.
  - `teste-toque.sh`: 34 conferências, entre elas:
    - página Construir, casa, quartel;
    - treinar no centro, Era II;
    - menu de segurar (Atacar aqui, Parar, Trabalhar);
    - CPU em pausa e sem tocar;
    - som;
    - inglês + Romanos.
  - `roda.sh`: simulação, toque, bench normal e bench com 100 unidades (`--exercito 100`).
- **Medidas no tablet (1ª rodada, 20/12 11:07):**

  | Medida | Valor |
  |---|---|
  | Simulação | 46/46; 0,19 ms/passo em 15 min de IA × IA; 110 unidades: 0,37 ms/passo (pior 8,5 ms) |
  | Abertura | 5,1 s; arte 1× em 1,6 s (22 MB de texturas, antes do reempacotamento) |
  | Quadros por segundo | 27,6 no início (16 ms de desenho + 9 ms de present, 104 itens); 20 q/s sem tocar |
  | CPU do jogo | 27% sem tocar, com IA (na Fase 1: 69–72%) |
  | RAM | RSS 26 MB; texturas 110 MB com o 2× carregado (antes do reempacotamento; estimado ~75 MB depois) |
  | Bench 60 s | 24,4 q/s (CPU 69%); com 100 unidades lutando: 21,0 q/s (CPU 76%) |
  | Toque | 30/34 (88%) |

- **2ª rodada (20/12 11:46, depois das correções; rodada desacoplada do SSH):**

  | Medida | Valor |
  |---|---|
  | Simulação | 46/46; IA × IA fecha **8 de 12** por conquista em ≤ 30 min; 110 unidades: 0,36 ms/passo (pior 13,7 ms) |
  | Toque | **32/35 (91,4%)**: pinça 2× e centro passaram |
  | Quadros por segundo | 26,8 no início; 20 sem tocar com CPU de 27% |
  | Arte 2× | 80,3 MB de texturas (eram 110), carregada em 5,4–5,8 s |
  | Bench 60 s | 24,9 q/s (CPU 68%); com 100 unidades lutando, **21,5 q/s** (CPU 75%) |
  | RAM | RSS 26 MB |

  Falhas:
  - Era II: o teste exigia exatamente −500 de comida e as aldeãs coletaram +10 no meio (o teste passou a aceitar ±20);
  - CPU de 97% pausado pelo **Menu** (pela opção `--pausa` fica em 1%): o redesenho em pausa passou a ter teto de 30 q/s;
    a origem está sendo medida por thread e por tipo de evento;
  - SIGTERM: o jogo saía do laço, mas a liberação (`Mix_CloseAudio`/`SDL_Quit`) pendurava. Agora sai com `_exit`, e
    `alarm(5)` é a garantia.

- **Falhas da 1ª rodada:**
  - pinça: o carregamento da arte 2× (6,6 s, síncrono) passou do tempo do teste;
  - centro: com aldeãs selecionadas, tocar no centro entrega recursos em vez de selecionar o centro (é o comportamento
    certo; o teste mudou);
  - CPU de 94% com o jogo pausado: a investigar (suspeita: thread de áudio/ALSA com underrun).
- **Conhecido:**
  - a IA × IA é sensível a ajustes finos: 12 partidas é uma amostra pequena e o resultado oscila entre 5 e 8 conquistas;
  - o carregamento do 2× trava a tela por ~6 s, com o aviso "Carregando…";
  - pausado, o jogo não fechou com SIGTERM (medição de 20/12; precisou de `kill -9`): a investigar.

## 16. Fase 2b — abertura, vitória/derrota e ranking local (pedido do Alan, 20/12)

- **Abertura (≤ 8 s, pulável com um toque):** é a própria partida recém-criada, numa cópia descartável do estado do jogo
  (300 KB), e por isso não usa vídeo nem arte nova.
  - **Cena:**
    - céu de amanhecer em degradê com o sol nascendo;
    - a câmera desce sobre a vila do jogador;
    - uma coluna de 8 hoplitas e 2 cavaleiros marcha diante do centro, animada pela própria simulação;
    - faixas de cinema.
  - **Logotipo:** "Brisa Impérios" em Cinzel (OFL 1.1, 31 KB), com a corneta da era tocando.
  - **Fim:** escurece aos 7,0 s e acaba aos 7,6 s. Um toque em qualquer lugar pula.
  - **Quando aparece:** só ao abrir o jogo. Menu → "Abertura: ligada/desligada" grava no perfil.
  - **Por que não Blender:** um fundo renderizado no servidor pesaria MB e mostraria uma vila diferente da que o jogador
    vê. A cena com os sprites da própria partida custa só a fonte. Se o Alan quiser um quadro pintado, ele entra depois
    como camada de fundo do céu.
- **Fim de partida:**
  - **Vitória:**
    - a câmera vai ao centro conquistado e a bandeira da cor do jogador sobe ondulando no mastro (2,4 s);
    - as unidades do vencedor pulam, comemorando;
    - o título "Vitória!" aparece em Cinzel.
  - **Derrota (versão sóbria):** a tela escurece, a bandeira inimiga sobe sobre o nosso centro e nada comemora.
  - **Painel (aos 3,6 s, ou antes com um toque):**
    - tempo da partida;
    - recursos coletados (4);
    - unidades treinadas e perdas;
    - inimigos abatidos;
    - prédios construídos;
    - pontos;
    - posição no ranking ("Novo recorde!").
  - **Botões grandes:** Jogar de novo e Menu.
  - **Pontos** (`jogo_pontos`, na simulação e testado):
    - 1 ponto por 10 recursos coletados;
    - 10 por inimigo abatido;
    - 5 por unidade treinada;
    - 15 por prédio construído;
    - 100 pela era II;
    - vitória: +500 e um bônus de rapidez que vai de +600 (vitória em 0 s) a 0 (30 min).
- **Ranking local (offline):**
  - **Perfil e nome:**
    - o arquivo é `~/.local/share/brisa-imperios/perfil`, com `nome=`, `abertura=` e `aparelho=` (16 hex aleatórios);
    - na 1ª vez o jogo pede o nome, num campo no alto da tela, com o **teclado próprio do jogo** embaixo:
      - letras, mais uma página com acentos e números;
      - maiúscula automática no começo de cada palavra;
      - teclas de 76×54 px.
      O teclado do sistema foi abandonado aqui em 20/12: o dock dele encolhe a janela GL em tela cheia, e numa dessas
      a GPU travou (ver `docs/30`). O teclado físico continua valendo;
    - o nome aceita acentos e é limpo (sem tab ou controle, cortado sem quebrar uma letra);
    - Menu → "Nome" troca o nome.
  - **Arquivo** `~/.local/share/brisa-imperios/ranking`:
    - texto TSV "brisa-imperios ranking v1", gravado de forma atômica (`.novo` + fsync + rename);
    - guarda as 100 melhores partidas;
    - ordem: vitórias primeiro, depois pontos ↓, tempo ↑ e data;
    - linha estragada é ignorada.
  - **Tela Ranking** (Menu → Ranking): top 10, com filtro Todas/Atenienses/Romanos. A partida que acabou de terminar
    fica destacada.
- **Proposta (não implementada): ranking online no SERVIDOR-CASA.**
  - **Servidor:** um serviço pequeno (contêiner próprio, como o `brisa-yt`), que recebe `POST /imperios/v1/partidas`
    com as linhas TSV v1 do próprio arquivo.
  - **Identidade e assinatura:**
    - `id` é único por partida, e reenviar não duplica;
    - `aparelho` + `nome` identificam o jogador;
    - um token por tablet (no `/mnt/sd`, como o do `brisa-yt`) assina o envio.
  - **Consulta:** devolve `GET /imperios/v1/ranking?civ=&dif=` no mesmo formato.
  - **No tablet:** o jogo nunca espera a rede. Um `imperios-sinc`, chamado na saída do jogo ou pelo vigia, envia o que
    ainda não subiu e baixa o top global para `ranking-global`.
  - **Antitrapaça mínima:** o servidor confere a coerência entre pontos e tempo e guarda a semente. Repetir a partida
    pela simulação determinística, para validar, fica para depois.
  - **Privacidade:** só o nome escolhido no jogo (nada de e-mail ou conta).
- **Testes automáticos:**
  - `imperios --teste` ganhou o bloco 8, com 6 conferências:
    - os pontos;
    - 120 partidas → 100 guardadas e ordenadas;
    - nome com acentos e tab;
    - gravação atômica e releitura igual;
    - linhas estragadas;
    - filtro por civilização;
    - o perfil.
  - `teste-telas.sh` (toque de verdade pelo uinput + xdotool):
    - abertura inteira (duração ≤ 8 s, CPU e pico de RAM ≤ +20 MB);
    - abertura pulada por toque;
    - nome na 1ª vez com acentos e ⌫;
    - o teclado abre e fecha;
    - não pede o nome de novo;
    - vitória e derrota forçadas (`--teste-vitoria N`/`--teste-derrota N` derrubam o centro e as unidades de um lado
      no segundo N), gravando no ranking;
    - painel e botões;
    - Ranking pelo Menu;
    - persistência e filtro depois de reabrir;
    - opção da abertura;
    - CPU no menu.
  - Os quadros da abertura e da vitória vão para `/tmp/imperios-capturas-telas/` e, no notebook, viram GIF.

- **Medidas no tablet (20/12, rodadas 4 e 5):**

  | Medida | Valor |
  |---|---|
  | Abertura inteira | 7614–7615 ms (meta ≤ 8 s) |
  | Abertura: RAM | RSS 15,8 → pico 17,1 MB (+1,3 MB; meta ≤ +20 MB); texturas extras: o logotipo, ~170 KB |
  | Abertura: CPU | 69–71% (30 q/s animando); depois dela, a partida a 29 q/s |
  | Pular com um toque | 1,9–2,3 s depois de abrir (toque a 1,5 s) |
  | Arte nova | 31 KB (a fonte); a cena usa os sprites da partida |
  | Vitória forçada | tela de fim, bandeira, painel; 1099 pontos, 1º lugar, recorde; gravada no ranking |
  | Derrota forçada | versão escura, 0 pontos, 2º lugar (vitórias antes das derrotas) |
  | Ranking | 2 partidas depois de reabrir, na ordem certa; filtro Romanos 1 / Atenienses 1 |
  | Menu parado (ranking/opções) | CPU 6% |
  | Simulação (`--teste`, 52 conferências) | 52/52, inclusive pontos e ranking |

  O GIF e os quadros da abertura estão em `projetos/brisa-imperios/midia/`, gravados pelo próprio jogo
  (`--quadros DIR`: 400×240 a cada 250 ms).
- **Pendente:**
  - a rodada 6, com o teclado próprio e a correção do menu de ordens, espera o reboot do tablet (a GPU travou às 13:52);
  - o GIF da vitória sai dessa rodada.

- **Pontuação revista (20/12, pedido do coordenador):** a fórmula antiga dava +500 por vencer e até +600 por vencer
  rápido. Uma vitória forçada em 3 s, sem nada feito, valia 1099 pontos e ficava em 1º lugar. A nova:

  | Parcela | Pontos |
  |---|---|
  | Feito | 1 por 10 recursos coletados + 10 por inimigo abatido + 5 por unidade treinada + 15 por prédio + 100 pela era II |
  | Vitória | +200 fixos |
  | Rapidez (só com vitória) | min(feito/2, 300) × (30 min − tempo)/30 min; zero depois de 30 min |

  - O ranking ordena por pontos e, no empate, a vitória vem antes.
  - Exemplos da simulação:
    - vitória vazia aos 3 s: 200;
    - partida de 5 min perdida: 541;
    - a mesma partida vencida: 966.
  - Conferência no `--teste`: a vitória vazia vale ≤ 250, menos que a partida real perdida, e no máximo metade da vencida;
    depois de 30 min não há bônus de rapidez.
- **Testes isolados do perfil real:** todo teste usa `IMPERIOS_PERFIL` em `/tmp`. O `roda.sh` exporta
  `/tmp/imperios-perfil-roda`, e o toque e as telas usam pastas próprias. O ranking real do tablet
  (`/root/.local/share/brisa-imperios`) foi conferido e está vazio.
  - O "perfil volta vazio" do 2º relatório vinha do `--teste`, que rodava a bateria duas vezes no mesmo processo.
  - Na 2ª volta, o `ranking_dir()` guardado em cache apontava para a pasta da 1ª, já apagada.
  - Correção: o `--teste` roda uma vez só e o `ranking_dir()` deixou de usar cache.

- **Rodadas 6–8 no tablet (20/12, CPU a 1008 MHz, saída GL corrigida, nenhum travamento da GPU):**

  | Rodada | Simulação | Toque | Telas |
  |---|---|---|---|
  | 6 | 52/52 | 35/35 | 22/25 |
  | 7 | — | 34/35 | 25/25 |
  | **8** | **53/53** | **35/35** | **24/25 (96%)** |

  Medidas da rodada 8:
  - **Simulação:**
    - 0,19 ms/passo; 110 unidades a 0,34 ms;
    - 8 de 12 partidas IA×IA terminam em conquista;
    - pontuação nova conferida: vitória vazia 200, partida real perdida 541, vencida 966.
  - **Toque:**
    - 1º q/s 28,3 e 20,0 parado (CPU 30%);
    - Era II gasta 500 de 500;
    - pausado com 6% de CPU.
  - **Telas:**
    - abertura de 7,6 s, com +1,5 MB de RAM, pulada com um toque em 1,8 s;
    - vitória forçada gravada com 200 pontos e derrota com 0.
  - **Bench:** 25,0 q/s na partida normal e 21,1 q/s com 100 unidades (meta ≥ 20).

  A falha das telas é de tempo do teste: conferiu o nome antes de o estado ser atualizado. O texto era "José
  Conceição", certo. Corrigido com uma espera até o valor aparecer; confirmar na próxima rodada.
- **Mídia para o Alan** (`projetos/brisa-imperios/midia/`):
  - `abertura.gif`, `vitoria.gif`, `derrota.gif`, gravados pelo próprio jogo no tablet;
  - capturas `abertura-*.png`, `vitoria-1.png`, `vitoria-painel.png`, `derrota-painel.png`, `ranking-1.png`.
  Os painéis `vitoria-painel.png` e `derrota-painel.png` foram regravados com a pontuação nova (200 e 0).

## 17. Fase 3 — rumo à v1.0 (proposta de 20/12; F3.1, F3.2, F3.3 e F3.7 começados em 20/12 sem as 4 decisões do Alan)

Ponto de partida (fim da 2b):
- 2 civilizações, 2 eras, 6 unidades, 8 prédios, IA fácil com conquista;
- toque, zoom, minimapa, som, pt/en, abertura, vitória/derrota e ranking local;
- testes: simulação 53, toque 35, telas 25.

A meta da v1.0 é a linha "3 — Versão 1" do §9, ajustada ao que já existe. Cada bloco entra com teste automático
(≥ 90%) e mede q/s e RAM no tablet antes de chamar o Alan.

| # | Bloco | Conteúdo | Teste automático | Esforço |
|---|---|---|---|---|
| F3.1 | **Dificuldade** | IA em 3 níveis (Fácil, Normal, Difícil); muda ritmo de coleta, tamanho das ondas, momento do ataque e uso de aríetes. Sem trapaça de recursos no Normal. Escolha na tela de nova partida; entra no ranking | IA×IA por nível: Difícil vence Fácil ≥ 10/12; partidas fecham em ≤ 30 min (≥ 8/12 no Normal) | médio |
| F3.2 | **Salvar e carregar** | 1 salvamento automático ao sair ou pausar + 3 vagas manuais. A simulação é determinística: grava o estado do `Jogo` (≈ 300 KB, comprimido) com versão e checksum, de forma atômica | salva → carrega → 600 passos = mesmo hash que sem salvar; arquivo estragado ou de outra versão é recusado sem travar; reabrir continua a partida | médio |
| F3.3 | **Ajuda e tutorial** | Tutorial curto em 5 passos guiados (selecionar, coletar, construir casa, treinar, atacar), com seta e balão sobre o alvo, pulável. Tela "Como jogar" com os gestos (pinça, dois dedos, segurar) | o dedo virtual cumpre os 5 passos; cada um avança sozinho; pular grava no perfil | médio |
| F3.4 | **Cenários** (no lugar da campanha na v1.0) | 3 a 5 cenários curtos com objetivo e texto: "Defenda a vila por 10 min", "Destrua o acampamento", "Chegue à Era II antes de…". Formato de texto simples (mapa + objetivos + gatilhos), validado no carregamento. A campanha histórica fica para a Fase 4 | cada cenário: vitória e derrota forçadas, objetivo cumprido por roteiro de IA; carregamento rejeita arquivo inválido | médio-alto |
| F3.5 | **Eras III–IV e conteúdo** | Era III (templo, torres, infantaria pesada, cerco) e IV (elite, muralha de pedra). Só com arte já renderizada do 0 A.D.: +~1–2 MB de atlas por era | simulação: avanço de era, custos, IA usa as unidades novas; RAM ≤ 140 MB com 2× | alto |
| F3.6 | **Névoa de guerra** | Explorado, visível ou escuro. Desenho barato: máscara por ladrilho no cache de terreno, só refeita ao mudar | q/s ≥ 20 com 100 unidades e névoa; a IA não "vê" através dela (teste de simulação) | médio |
| F3.7 | **Menu principal e opções** | Tela inicial: Jogar (civilização, dificuldade, mapa, semente), Cenários, Continuar, Ranking, Opções (som, idioma, abertura, nome), Créditos | toque percorre todas as telas; CPU parada ≤ 10% | baixo |
| F3.8 | **Empacotar: loja** | Receita `loja/receitas/brisa-imperios.receita`: binário, dados (~7 MB), ícone e `.desktop`, `UNICO=1`, sem nada na imagem. Teste pelo `loja.py verificar`; atualização pela loja | `loja.py verificar` limpo; instala e desinstala na área isolada (`LOJA_BASE`); abre pelo menu | baixo |
| F3.9 | **Repositório GitHub** | `Brisa-OS/brisa-imperios`, privado de início, **GPL-3** no código, CC BY-SA 3.0 na arte derivada do 0 A.D. (`CREDITOS.md` com artistas e Cinzel/OFL), LEIA-ME, `arte/` com a linha de produção, sem binários. Publicado pelo `scripts/17-publica-github.sh` (sanitizador) | sanitizador sem achados; build limpo a partir do clone; licenças conferidas arquivo por arquivo | baixo |

**Ordem sugerida:**
1. F3.7 + F3.2: menu e salvar, o que o Alan sente primeiro jogando.
2. F3.1: dificuldade.
3. F3.3: tutorial.
4. F3.8 + F3.9: loja e GitHub, o que já permite instalar pelo menu.
5. F3.6: névoa.
6. F3.4: cenários.
7. F3.5: eras III–IV, a parte mais cara.

A v1.0 pode sair sem a F3.5, com 2 eras, se o Alan preferir publicar antes.

**Decisões do Alan (21/12, "pode seguir com as suas sugestões"):** (1) v1.0 com **2 eras** (F3.5 fica para depois da 1.0);
(2) **2–3 cenários** na F3.4; (3) repositório `Brisa-OS/brisa-imperios` **privado até a 1.0**; (4) **3 vagas** manuais + salvamento automático.

**Fora da v1.0** (Fase 4):
- campanha histórica;
- +3 civilizações;
- maravilha e navios;
- ranking online no SERVIDOR-CASA (formato já pronto, §16).

**Decisões do Alan necessárias:**
1. A v1.0 sai com 2 eras (rápido) ou espera as 4?
2. Cenários na v1.0 ou só na Fase 4?
3. Repositório público na v1.0 ou continua privado?
4. Quantas vagas de salvamento?

### 17.1 Andamento (20/12, só notebook/servidor; tablet não usado)
- **F3.1 dificuldade:** tabela `NIVEIS` em `ia.c` (Fácil/Normal/Difícil; Normal = Fase 2). Sim: Difícil×Fácil 12/12,
  Normal×Fácil 12/12, Difícil×Normal 12/12 (metas ≥ 11/10/8). Nível vai para o ranking (`dif=`).
- **F3.2 salvar/carregar:** `salva.c` (BIMPSAVE v1, RLE + FNV-1a, gravação atômica). Vaga 0 = automática (pausa, foco
  perdido, sair no meio; apagada no fim da partida), vagas 1..N com N = `vagas=` do perfil (**provisório 3**, 1–9, muda nas
  Opções). Sim: hash idêntico após 600 passos, arquivos estragados/truncados/outra versão recusados.
- **F3.7 menu principal:** Continuar, Nova partida (civilização + nível com descrição), Carregar, Ranking, Como jogar,
  Opções (idioma pt/en, som, abertura, nome, vagas), Créditos, Sair. Pausa: Continuar, Salvar, Ranking, Como jogar, Opções,
  Menu principal, Sair. `--direto` mantém o fluxo da Fase 2b (testes antigos); `--dif N`.
- **F3.3 tutorial:** 5 passos guiados (selecionar aldeã, cortar árvore, fundar casa, treinar aldeã, pinça) com balão,
  seta pulando sobre o alvo e "Pular"; IA vermelha desligada; `tutorial=1` no perfil. "Como jogar" = tabela de gestos.
- **Testes:** `imperios-teste` **61/61**; `teste-menu.sh` (novo, 26 passos no PC: Xvfb + xdotool no contêiner
  `imperios-pc-teste` do SERVIDOR-CASA) **26/26** em 4 de 5 rodadas (1 rodada com toque perdido no Menu; o teste agora espera
  `pausa=1`). No tablet o mesmo script roda com o dedo virtual e mede CPU no menu parado (meta ≤ 10%) e a pinça do passo 5.
  Tablet (rodada 9, 20/12 18:15): teste-menu 28/28, total 86/88 (97,7%); `/root/Jogos/BrisaImperios` com a Fase 3.
- **F3.6 névoa de guerra (20/12):** `vis[jog][ladrilho]` no `Jogo` (bit 0 = à vista, bit 1 = explorado), refeita a cada 2
  passos (0,024 ms com 100 unidades). Tela: losangos pretos com degradê nos cantos numa só `SDL_RenderGeometry` (inexplorado
  preto, explorado 50%), minimapa com névoa e contorno; inimigo fora da vista e coisas inexploradas não são desenhados nem
  tocáveis. **IA sem ver através:** só mira o que vê (prédios explorados ficam na memória), estima o exército inimigo pelo
  maior que viu menos as baixas, sem base conhecida ataca o ponto espelhado do próprio centro; recursos: prefere explorados.
  `ia_trapacas` conta ordens contra inimigo fora da vista (teste: 0). Salvamento v2. `--ve-tudo` (depuração, só desenho).
  Tablet, rodada 10: sim 67/67, menu 28/28, toque 35/35, telas 25/25 (**155/155**); bench 25,1 q/s, **100 unidades 21,3 q/s**.
- **F3.8 receita da loja (20/12):** pacote `buildroot-ext/package/brisa-imperios` (`brisa-imperios-jogo` + lançador
  `brisa-imperios` com paisagem e `SDL_VIDEO_X11_WMCLASS`, dados em `/usr/share/brisa-imperios`), receita **pendente** em
  `buildroot-ext/loja/receitas-pendentes/` (o 03 não lê; UNICO padrão, JANELA `brisa-imperios`, NOME_en "Brisa Empires").
  `scripts/testa-receita-pendente.sh ID`: compila sob a trava, `loja.py verificar` com todas as receitas (passou), empacota
  só o app fora do NAS (`~/build/ainol-a13/loja-pendente-brisa-imperios/loja`: 213 arquivos, 8,7 MB instalado, 7,2 MB
  baixado contando as SDL2, que na loja real vão para a `bib-`), devolve a `.config` e tira os 187 arquivos do target.
  **Não publicado:** depois do OK do Alan, mover a receita para `receitas/` e seguir 03 → 16.
- **Decisões do Alan (20/12, aplicadas em 21/12):** v1.0 com 2 eras (F3.5 depois); 2–3 cenários; repositório privado até a
  1.0; 3 vagas + automático (padrão `vagas=3` no `perfil_carrega`, confirmado; o Alan pode mudar de 1 a 9 em Opções).
- **F3.4 cenários (21/12):** `src/cenario.{h,c}` (sem SDL): arquivo `dados/cenarios/<id>.cen` em texto (chave valor),
  validado inteiro no carregamento (chave desconhecida, faixa, obrigatórias; o menu não lista o recusado e o motivo vai
  para o log). Tipos `defender` (vence ao chegar ao prazo com o centro de pé; ondas roteirizadas que nascem na base
  vermelha e atacam em movimento), `destruir` (vence ao derrubar o prédio-alvo, que conta como centro; perde no prazo) e
  `era` (vence na Era II; perde no prazo). Estado em `Jogo.cen` (último campo). 3 cenários: **Defenda a vila** (10 min,
  ondas de 3 +1 a cada 90 s desde 2:00, IA normal, torre e 2 soldados extras), **Destrua o acampamento** (Romanos contra um
  quartel + torre + 5 soldados atenienses, sem IA, 15 min) e **Corrida para a Era II** (100/120/0/0, 10 min: com 7 min a IA
  difícil não chegava; ela chega em 7:40). Menu: "Cenários" (lista, objetivo, recorde), barra com o objetivo e o tempo,
  "Jogar de novo" repete o cenário, `--cenario ID` para os testes. **Ranking por cenário:** 10ª coluna opcional
  (`cenario`), "Todas" = partidas livres, botão que passa pelos cenários; `RANK_MAX` 100 → 200. **Salvamento v3**
  (+ `SalvaInfo.cen`); o v2 carrega como partida livre (cabeçalho antigo convertido, `Jogo.cen` zerado).
  Testes: sim **81/81** (montagem determinística, vitória e derrota forçadas, 1ª onda, **IA de azul cumpre cada objetivo e o
  azul parado perde**, 10 arquivos inválidos recusados, salvar v3/v2, ranking por cenário); teste-menu 38 (Cenários, começar,
  autossalvamento com o cenário), teste-telas 30 (vitória no cenário → ranking dele, Jogar de novo, filtro).
  **Tablet, rodada 15 (21/12 08:47–09:01): 184/184** (sim 81, menu 38, toque 35, telas 30); bench 24,9 q/s, 100 unidades 21,3.
- **F3.9 GitHub (21/12):** `Brisa-OS/brisa-imperios` **privado**, criado pelo `scripts/17` (linha no `repos.conf`):
  `src/`, `dados/` (com os cenários), `arte/`, `previas/`, `midia/`, `CREDITOS.md`, README pt/en, `docs/linha-de-arte.md`
  (o LEIA-ME antigo), `buildroot/brisa-imperios` (pacote) e `loja/` (receita pendente + ícone); LICENSE GPL-3 (o GitHub
  reconhece GPL-3.0). Antes: grep sem IP interno, segredo, e-mail ou nome pessoal (tiradas duas menções ao Alan: um
  comentário do `arte/gif.py` e um nome de teste no `teste.c`); ensaio do 17 sem achados; clone limpo compila e passa 81/81.
- **Retorno do Alan sobre a 0.4 (21/12) → 0.5:** cinco pedidos, todos feitos e testados no PC (Xvfb, contêiner no servidor):
  1. **Animações "andando para trás":** a arte era renderizada com `180−45·d` (meia-volta). Corrigido nos dados
     (`arte/vira-direcoes.py` troca os blocos d↔d+4 em 24 arquivos; linha `direcoes d0=cima-dir` impede girar duas vezes) e na
     linha de arte (`renderiza.py` −45·d, `pos.py`/`exporta.py` com a marca). **Passada:** `arte/passada.py` mede a abertura
     dos pés e grava `passada walk <ladrilhos>` (aldeã 0,8, hoplita 0,84, legionário 0,88…); o jogo avança o ciclo pelo
     hodômetro (o pé não escorrega). Prévia: `previas/animacao-21-12/` (grade por direção, antes × depois, GIFs andando).
  2. **Construir:** prédio escolhido → fantasma no mapa (no lugar livre mais perto do meio da tela), **verde/vermelho**,
     arrastar com o dedo, barra **✓ Confirmar** (desativado com "lugar ocupado") / **↻ Girar** / **✕ Cancelar**. A arte dos
     prédios tem uma vista só: **↻ espelha** (prédio fundado guarda `dir 4`; colisão igual). Tocar no chão só leva o fantasma.
  3. **Zoom contínuo:** escala 0,75×–2,5× proporcional à pinça, ancorada no ponto médio (pinça e rolagem no mesmo gesto);
     arte 2× a partir de 1,45× (volta abaixo de 1,3×). Mundo com `SDL_RenderSetScale`, interface em px de tela, atlas
     com filtro linear, cache do terreno em escala livre (textura fixa, recorte esticado). PC: roda do mouse; `--escala S`.
  4. **Coleta junto ao recurso:** `ALC_COLETA` 190/256 (era 260), recurso sem ladrilho livre em volta é pulado
     (`acessivel`), chegou fora do alcance → outro recurso. Teste da simulação: distância máx **0,74** ladrilho da borda em
     221 622 amostras (meta ≤ 0,75).
  5. **Câmera e seleção:** 1 dedo arrastando = câmera sempre (a seleção fica); ordem só com toque curto; **segurar 0,5 s e
     arrastar** = caixa; botão **Desmarcar** na barra quando há seleção. Tutorial (5/5, 3/5) e Como jogar atualizados (pt/en).
  Testes novos no teste-menu: 10c (arrastar sem ordem, Desmarcar, caixa), 10d (zoom: 1,3× sem degrau com o ponto parado,
  limites 2,5/0,75, troca de arte), 10e (construir: verde, vermelho, arrastar, girar, cancelar, confirmar); `roda.sh`
  ganhou bench em 0,75× e 1,7×. **PC: teste-menu 49/49, sim 82/82.**
- **Retorno do Alan sobre a 0.5 (21/12, noite) → 0.6:**
  1. **Obra parada retomável:** a simulação já deixava retomar; o defeito era o toque: a aldeã construtora fica em cima da
     obra e ganhava o toque (unidade vence prédio). Agora, com aldeãs selecionadas, tocar numa delas em cima de um prédio em
     obra vale pelo prédio (`ent_em_f` só prédios). O prédio em obra também é selecionável e abre o painel.
  2. **Pedra × ouro:** a pedra existia a ~6 ladrilhos da base, mas fora da vista inicial, e a arte antiga (bloco cortado alto)
     parecia ruína; o "metal" (rochas com veios dourados) é o que o Alan chamou de ouro. Agora: **pedra nova** (o monte de rochas
     sem veios, claro, espelhado, 0,85×) e **ouro** com veios grossos e vivos (`arte/recursos-icones.py`, marcas `pedra v2`/`ouro v2`
     no atlas); "Metal" virou **"Ouro"** em toda a interface (pt/en, README, receita). A câmera inicial foi para
     `base −1, −2` para a pedra entrar na tela (mover a pedra desequilibrava a IA: conquistas 7/12 → 5/12, Atenas 11 × Roma 1).
  3. **Ícones dos recursos** (`dados/icones.png`, 4×48 px desenhados no script): barra de cima (22 px), custos (13 px) e painel.
  4. **Toque num prédio com aldeã selecionada:** pronto → seleciona o prédio e esquece a aldeã (exceção: a fazenda pronta,
     que é recurso, continua mandando trabalhar); em obra → todas as aldeãs selecionadas vão construir (sim: 2 aldeãs = 2×).
  5. **Painel do prédio** (96 px acima da barra, com 1 prédio selecionado, pronto ou em obra): retrato, vida, progresso da obra
     ou a fila (ícones com o progresso do 1º), texto do papel (casa +5 pop., fazenda, depósito "Recebe:" com ícones) e
     **cartões grandes** 104×84 do que treina/pesquisa (figura, nome, custo com ícones). Toque/arraste no painel não vai ao mapa.
  Testes novos: sim (obra parada fica parada, retomada termina, 2 aldeãs ≥ 2× mais rápido) e teste-menu 10f (Parar no meio, toque na
  obra com a aldeã em cima, obra clicável com painel, várias aldeãs, centro pronto seleciona sem ordem, cartão do painel treina e a
  fila aparece) + início (pedra e ouro na tela, ícones carregados). Estado: `ent` ganhou o % da obra; linhas `painel` e `icones`.
  Correção de teste: o estado agora é publicado no quadro seguinte a cada toque (`est_pedido`). **PC: teste-menu 56/56, sim 85/85.**
  **Tablet (rodada 14, 22/12 01:5x, build `20261222-0051`): 206/208 (99%)** — os 7 passos novos OK no tablet; falharam só os
  tempos de saída por SIGTERM na abertura (2,6 s) e no menu (1,1 s), saída limpa (conhecido). Publicado: pacote `0.6-1` → 16 → 18.

## Melhorias futuras (pedidos do Alan)

- ✅ **feito na 0.6 (22/12)** — **(21/12) Ícones dos recursos na barra superior:** hoje ouro, madeira, pedra e comida aparecem com símbolos genéricos; trocar por um
  ícone que represente cada recurso (moedas/barra de ouro, toras, bloco de pedra, trigo/pão), legível em 800×480 (~20 px), de
  preferência tirado da arte do 0 A.D. (CC BY-SA, créditos no `CREDITOS.md`) ou desenhado no mesmo estilo; o mesmo ícone no custo
  dos prédios/unidades e no painel de coleta.
  **Tablet:** rodada 12 (16:01) 197/198 (a falha era do teste: awk do BusyBox sem `^`), mas **0,75× rolando dava 15,3 q/s**: a
  cache do terreno era refeita inteira a cada quadro com a câmera andando. **Cache rolante** (duas texturas em pingue-pongue,
  origem presa ao px virtual inteiro, resto fracionário no deslocamento da cópia): ao rolar ou mudar a escala no mesmo nível
  de arte, copia o que já tinha e desenha só as faixas novas (clip). **Rodada 13 (21/12 17:54): 198/198** (sim 82, menu 51,
  toque 35, telas 30); bench 1× **27,4** q/s (era 24,1), 100 unidades **26,0** (era 20,7), **0,75× 27,2**, 1,7× 30,0. Duas
  tentativas anteriores da rodada 13 foram derrubadas pelo `scripts/18` da outra frente (reboot no meio); o 18 agora pega
  `flock /tmp/tablet-teste.lock` no tablet.
  **GitHub (21/12 18:53):** `Brisa-OS/brisa-imperios` (privado) atualizado pelo `scripts/17` (ensaio antes: 271 arquivos, sem
  IP/chave/perfil/dado proprietário; menções ao autor nos comentários novos trocadas por "teste de uso", crédito só no README/AUTORES).
  **Melhorias futuras (coordenador, 21/12):** ícones de recursos na barra; prédios com 4 vistas (para o ↻ girar de verdade, hoje
  espelha); Eras III–IV depois da 1.0.
