# 19 — Idiomas: português + inglês como 2º idioma (plano, 15/12)

> **Pedido do Alan (15/12):** "o inglês vai ter que ser segundo idioma, planeje uma forma de manter mais de um idioma,
> com possibilidade de escolha nas configurações e que de alguma forma os aplicativos leiam qual o idioma selecionado e
> apliquem de forma geral em todos os aplicativos e no sistema."
>
> **Situação:** plano + prova de conceito (o app **Sobre** convertido). Nada publicado e nada no tablet. O padrão continua
> português: sem a chave `idioma`, tudo fica exatamente como hoje.

## 1. Resumo e decisão recomendada

**Catálogo próprio em texto, com o português como chave**, lido por duas funções pequenas:

- **C:** `package/comum/idioma.h`, um cabeçalho separado do `estacao.h` (só os apps convertidos o incluem). O texto
  vira `_("Memória")`. Em português não há catálogo: o custo é zero. Em inglês o catálogo é lido uma vez para uma
  tabela de dispersão (cerca de 10 KB para 300 textos).
- **Shell:** `package/comum/idioma.sh`, instalado em `/usr/lib/estacao/idioma.sh`. `t_var VAR "Texto"` usa só builtins
  do ash, sem nenhum processo.
- **O idioma fica numa chave:** `idioma=pt|en` no `estacao.conf`, no mesmo lugar do tema e da fonte. Os apps veem a
  troca **ao vivo**, pelo mesmo caminho do tema: a chave é relida no redesenho, e um `stat()` evita reler quando nada
  mudou.
- **Catálogos:** um por programa, guardado no próprio pacote (`package/<app>/idiomas/en.txt`). Assim cada repositório
  `brisa-<app>` no GitHub leva a sua tradução sozinho.
- **Loja:** campos `NOME_en`/`DESCRICAO_en` na receita. Eles viram `Name[en]`/`Comment[en]` no `.desktop` e uma lista à
  parte (`loja-en.lista`), sem mudar o formato que as imagens antigas leem.
- **Programas de terceiros:** hoje **todos já rodam em inglês**. A imagem não tem nenhum locale gerado (whitelist
  `C en_US`, `BR2_GENERATE_LOCALE=""`) e ninguém exporta `LANG`. Para o inglês não precisam de nada. Deixá-los em
  português é uma fase opcional, que custa espaço (§7).

## 2. Tamanho do trabalho

Contagem de 15/12 feita com `scripts/idioma.py inventario`. A contagem é heurística, com margem de ±15%: ela conta os
literais que parecem texto para o usuário e deixa de fora caminhos, comandos, chaves e cores.

### Apps nativos em C (`buildroot-ext/package/*/src`)

| Pacote | textos | com formato (`%d`, `%s`...) | observação |
|---|---:|---:|---|
| configuracoes | ~189 | 26 | o maior; tem a tela nova de idioma |
| arquivos | ~94 | 25 | |
| backup-nas | ~92 (+16 no shell `backup-nas-motor`) | 16 | |
| armazenamento | ~92 | 24 | |
| masmorra | ~86 | 27 | jogo; mensagens montadas com `snprintf` |
| relogio (+ despertador) | ~74 | 18 | dias da semana |
| sobre | ~67 → **49 marcados** | 21 | **convertido (prova de conceito)** |
| controle | ~63 | 4 | |
| lancador | ~53 | 15 | data por extenso na tela inicial |
| calendario | ~49 | 5 | meses, dias e feriados (nomes próprios) |
| loja | ~35 | 11 | e mais o catálogo (receitas) |
| ponte | ~35 | 4 | |
| menu-iniciar | ~32 | 1 | categorias (já no `comum`) |
| config-wifi | ~24 | 4 | |
| vpn-fortinet | ~23 | 1 | |
| calibra-toque | ~16 | 10 | |
| videos | ~16 | 3 | |
| cobrinha | ~15 | 1 | |
| carga (`aviso`, `modo-carga`) | ~12 (+8 no shell `guarda-bateria`) | 6 | `modo-carga` roda antes do SD montar |
| tocador | ~12 | 5 | |
| alternador | ~9 | 2 | |
| galeria | ~7 | 3 | |
| painel | ~3 (+7 no shell) | 1 | e mais os textos dos `.painel` |
| toque-longo, calculadora, teclas, standby-tela, botoes-tela | ~13 no total | 4 | |
| **total em C** | **~1.110** | **~237** | |

### Scripts de shell (cerca de 270 textos)

| Script | textos | Repositório |
|---|---:|---|
| `backup-nas-motor` | ~40 | brisa-… (backup) |
| `vpn` (receitas `vpn` e `vpn-texto`, o mesmo arquivo) | ~36 | brisa-vpn |
| `lojactl` | ~32 | brisa-loja |
| `atualiza-sistema` | ~26 | brisa-configuracoes |
| `backup` | ~21 | |
| `wifi-redes`, `nas`, `vigia-wifi`, `wifi`, `pendrive`, `abrir` | ~28 | brisa-wifi / brisa-arquivos |
| `guarda-bateria`, `vigia-boot`, `S99estacao`, `S05cartao`, `S06loja` | ~15 | brisa-energia / brisa-os |
| receitas: `teste-gpu`, `detecta-waf`, `ponte-sftp`, `dos-jogos`, `dos-roda`, `estresse`, `area-remota` | ~25 | brisa-loja |
| `touch-guiado`, `touch-teste`, `painel-roda`, `pergunta`, `navegador` | ~10 | |

Muitos desses textos são log ou saída de terminal que o usuário quase nunca vê. **O que aparece na tela** (o `aviso`, o
`pergunta` e o progresso da loja e da atualização) soma uns 100 textos.

### Outros textos

| O quê | Quantidade | Onde |
|---|---:|---|
| Receitas da loja | 77 receitas × (NOME + DESCRICAO) = **154** | `buildroot-ext/loja/receitas/*.receita` |
| Categorias | 10 (Internet, Escritório, Multimídia, Jogos, Emuladores, Utilitários, Diagnóstico, Segurança, Desenvolvimento, Bibliotecas) + Favoritos e Todos | `menu-iniciar.c` (`CATS[]`), `X-Categoria` das receitas: **já no `comum/idiomas/en.txt`** |
| Painéis | 4 painéis: 70 itens (título + descrição) + 13 grupos + 4 títulos | `loja/receitas/*/raiz/usr/share/estacao/paineis/*.painel` |
| `.desktop` da imagem | 19 arquivos (24 linhas `Name`/`Comment`) | `rootfs_overlay/usr/share/applications` |
| Teclado (svkbd) | ~6 rótulos (`Term`, `Colar`, `?123`...) | patches `0004+` (layout novo por idioma: fase 5) |
| Arte com texto | ícones (`gera-icone.py`): só símbolos; tela de carga sem texto fixo | conferir na conversão |

**Total:** cerca de **1.550 textos**. Em inglês o catálogo inteiro tem uns 90 KB na imagem.

## 3. Mecanismos comparados (leveza em primeiro lugar)

A imagem usa **glibc** (toolchain Bootlin `armv7-eabihf--glibc--bleeding-edge`, gcc 13.2). O gettext já vem no glibc
(`BR2_TOOLCHAIN_HAS_FULL_GETTEXT=y`): não há libintl à parte. Por outro lado, a imagem não tem **nenhum locale
gerado** (`/usr/lib/locale` não existe), e o `BR2_ENABLE_LOCALE_PURGE` com whitelist `C en_US` apaga os `.mo` dos outros
idiomas.

| Mecanismo | Custo na imagem | Custo de CPU/RAM | Dependências | Simplicidade | Problemas |
|---|---|---|---|---|---|
| **gettext completo** (`setlocale` + `bindtextdomain` + `.mo`) | locale `pt_BR.UTF-8` + `en_US.UTF-8` gerados: **3–6 MB** (estimativa; `C.utf8` sozinho tem 408 KB no notebook) | `.mo` mapeado com mmap, busca por hash: ótimo | `msgfmt`/xgettext no host (`host-gettext`) | média: `setlocale` em todo app, `LANG` válido, `.po` | sem locale gerado o `setlocale` falha e o gettext **não traduz nada** (ele ignora `LANGUAGE` com o locale "C"). Exige gerar locales e mexer no purge. A troca ao vivo exige reiniciar o app |
| **gettext "leve"** (ler `.mo` com função própria, sem `setlocale`) | só os `.mo` (~60 KB) | igual ao gettext | `msgfmt` no host | média: formato binário, parser próprio de `.mo` | arquivo binário (diff ruim no Git, o shell não consegue ler com builtins); continua precisando do `msgfmt` |
| **Catálogo próprio em texto** (`texto<TAB>tradução`, pt como chave) ✅ | ~90 KB no total (texto puro) | leitura única + hash (~10 KB por app); o shell usa só builtins | nenhuma | **alta**: editor de texto, diff legível; o mesmo arquivo serve ao C e ao shell | sem contexto e sem plural completo (§9); o próprio `idioma.py` faz a conferência que o `msgfmt -c` faria |
| **Tabelas compiladas no binário** (`const char *EN[]` por app) | ~igual ao catálogo, só que dentro de cada binário | zero leitura | nenhuma | baixa: recompila para corrigir uma palavra; o shell e a loja não aproveitam | trocar um texto = build + publicação; não serve aos scripts |

**Por que o catálogo em texto:** é o mais leve que atende os três mundos (C, shell e loja) com **um formato só**. Não
depende de gerar locales nem de `setlocale`. Português (o padrão) não lê arquivo nenhum. E a tradução pode ser
corrigida sem recompilar: basta mudar o `.txt` do pacote, que no tablet vira uma atualização da loja ou do sistema. Se
um dia for preciso usar Weblate/Poedit, um conversor `.txt ↔ .po` cabe em 30 linhas no `idioma.py`.

## 4. Formato e localização dos catálogos

```
# Brisa Sobre — catálogo inglês (texto em português<TAB>tradução)
Memória	Memory
%ld MB usados de %ld MB	%ld MB used of %ld MB
Ligado há	Uptime
```

- Uma linha por texto, **TAB** entre o original e a tradução. `#` é comentário. Escapes: `\n`, `\t` e `\\`.
- Linha com tradução vazia é ignorada (o texto aparece em português). O `extrair` cria as linhas assim, à espera do
  tradutor.
- **No código-fonte:** `buildroot-ext/package/<app>/idiomas/<código>.txt` (ex.: `en.txt`, um dia `es.txt`). Os textos
  comuns (OK, Cancelar, categorias, dias e meses) ficam em `package/comum/idiomas/en.txt`.
- **No tablet:** `/usr/share/estacao/idiomas/<código>/<app>.txt` e `/usr/share/estacao/idiomas/<código>/comum.txt`. O
  `.mk` de cada app instala o seu (ver `package/sobre/sobre.mk`). O `post-build.sh` instala o `comum` e o `idioma.sh`.
- **Scripts do overlay** (`lojactl`, `atualiza-sistema`...): o catálogo vai direto no overlay
  (`rootfs_overlay/usr/share/estacao/idiomas/en/<script>.txt`), e o `repos.conf` o leva para o repositório dono do
  script.
- **Apps da loja e painéis:** o catálogo vai na `raiz` da receita (`.../raiz/usr/share/estacao/idiomas/en/<id>.txt`) e
  chega ao tablet junto com o app.
- **Repositórios no GitHub:** o `repos.conf` copia `@P/<app>=>.`, então a pasta `idiomas/` vai junto sem mudança. O
  `brisa-base` leva `idioma.h`, `idioma.sh` e `idiomas/en.txt`.

## 5. Uso nos programas

### C (`#include "idioma.h"` depois do `estacao.h`)

```c
tema_carrega(); idioma_inicia("sobre");                 /* uma vez, logo depois do XOpenDisplay */
est_janela_app(d, win, _("Sobre o tablet"), "sobre");
est_texto(cr, _("Memória"), ...);
lin(c, "RAM", _("%ld MB usados de %ld MB"), usado, total);   /* o gcc confere os argumentos (format_arg) */
static const char *TIT[] = {N_("Processador"), ...};    /* tabela estática: marca com N_ e traduz no uso: _(TIT[i]) */
_n("%d arquivo", "%d arquivos", n)                      /* plural simples (n == 1) */
if (idioma_confere()) est_janela_app(d, win, _("Sobre o tablet"), "sobre");   /* idioma trocado: título novo */
```

- **Formatos:** `idioma_tr` tem `__attribute__((format_arg(1)))`, então o `-Wall` continua conferindo os argumentos do
  `printf` contra o texto original (testado: `_("%s arquivos")` com um `long` dá aviso). A tradução é conferida pelo
  `idioma.py verificar`: tradução com `%d` onde o original tinha `%ld` é **erro**.
- **Ordem diferente:** em inglês a data muda de ordem ("15 de dezembro" vira "December 15"). Use posicionais no original
  **e** na tradução: `"%1$d de %2$s"` → `"%2$s %1$d"`. O glibc aceita, e o `verificar` compara os tipos posição a
  posição.
- **Textos que vêm de fora** (estado do `/sys`, `Charging`...) são mapeados no código para textos marcados, como o Sobre
  faz com `carregando`/`descarregando`.
- **Ponteiros:** o catálogo velho **não é liberado** quando o idioma troca. Um ponteiro guardado antes continua válido
  (vaza alguns KB por troca, que é rara).

### Shell (`/usr/lib/estacao/idioma.sh`)

```sh
IDIOMA_APP=carga . /usr/lib/estacao/idioma.sh
t_var tit "Bateria muito baixa"
t_var msg "Restam {1}%. Conecte o carregador: com 3% o tablet desliga sozinho para proteger a bateria." "$c"
aviso "$tit" "$msg" 60 &
echo "$(t 'Falha ao baixar')"        # imprime, mas cria um subshell: só fora de laços de serviço
```

- `t_var` não cria processos (`read`, `case`, `${v#}`, `eval`). Com `strace`, zero `fork`/`clone`. Em português ele não
  lê arquivo nenhum.
- Argumentos `{1}`…`{9}` em qualquer ordem. Um argumento que contém `{1}` não entra em laço (testado).
- Funciona com `set -e`: as funções sempre terminam com status 0.
- **Medido no notebook (busybox ash, catálogo de 300 textos):**

  | Variante | Tempo |
  |---|---|
  | ler o arquivo a cada busca | ~20 ms por busca (o `read` do ash lê **um byte por chamada**: 19 mil `read()`) |
  | uma variável só com `${v#*padrão}` | **750 ms** por busca (o ash casa os prefixos em tempo quadrático) |
  | **adotada:** carga única, repartida em variáveis pelo tamanho do texto (`_ID_L<n>`) | carga ~70 ms (uma vez, só em inglês) e **~0,25 ms por busca** |

  No A13 isso deve ficar perto de 10× (estimativa): carga de ~0,1–0,5 s e ~3 ms por busca. Para manter a carga
  pequena, **um catálogo por script** (dezenas de linhas, não centenas).

### Painéis, `.desktop` e loja

- **`.painel`:** o `painel.c` chama `idioma_inicia("painel-<nome>")` e passa `TITULO`, grupos, títulos e descrições
  por `_()`. O catálogo `painel-<nome>.txt` vai na raiz da receita. Os comandos não mudam.
- **`.desktop`:** chaves padrão do freedesktop `Name[en]=` e `Comment[en]=`. O `lancador`, o `menu-iniciar` e o
  `arquivos` (que hoje leem `Name=`) passam a preferir `Name[<idioma>]`. `X-Categoria` continua em português (é a
  chave), e o menu a traduz pelo `comum`.
- **Receitas:** campos opcionais `NOME_en="..."` e `DESCRICAO_en="..."`. O `loja.py`:
  - escreve `Name[en]`/`Comment[en]` no `.desktop` gerado;
  - põe `nome_en`/`descricao_en` no `loja.json`;
  - gera **`loja-en.lista`** (`id<TAB>nome<TAB>descrição`). A `loja.lista` atual não muda de formato: imagens antigas
    leem colunas fixas (`$12` no `lojactl`).

  O app Loja lê a `loja-<idioma>.lista`, se existir, e usa o nome e a descrição dela.
- **Bibliotecas** (`Bibliotecas: …` / `Usadas por: …`): textos gerados pelo `loja.py`, traduzidos no próprio `loja.py`.

## 6. Escolha do idioma: onde fica, a tela e a propagação

### Onde fica

A chave **`idioma=pt|en`** fica no `estacao.conf` (`est_conf_arq()`: `/mnt/sd/estacao.conf`, ou `/tmp/estacao.conf`
sem SD), igual a `tema` e `fonte`:

- o C lê com o `conf_le`;
- o shell lê com `while IFS='=' read` (mesma regra de arquivo, sem processo);
- para testes e prévias, a variável `ESTACAO_IDIOMA=en` tem prioridade, e `ESTACAO_IDIOMAS=<pasta>` troca a pasta dos
  catálogos.

> ✅ **Corrigido na fase 1 (15/12):** o aviso que estava aqui ("o idioma depende do microSD") estava errado. Desde a
> BETA 0.4 o `/mnt/sd` é o volume UBI `dados` **da NAND** (o `S05cartao` monta `ubi0:dados` em `/mnt/sd` e cria o
> marcador `lost+found`); o microSD, quando existe, fica em `/mnt/cartao`. O `estacao.conf` já está na NAND, no mesmo
> volume do `/root` (que é um `mount --bind` de `/mnt/sd/root`). Ver "Fase 1 — feito", D3.

### A tela (Brisa Configurações)

Na seção **Tela → Aparência**, logo abaixo de "Tamanho do texto", entra a linha **"Idioma / Language"** com duas pílulas
grandes, **Português** e **English**. O rótulo fica nos dois idiomas, para quem trocou sem querer achar o caminho de
volta. O nome de cada idioma aparece sempre na própria língua. Ao tocar:

```c
conf_grava("idioma", "en"); est_executa("aplicar-idioma");
```

### Como os apps ficam sabendo

O caminho é o mesmo do tema. Ele foi conferido no `estacao.h`: o `tema_carrega()` relê o `estacao.conf` a cada
redesenho, e o `aplicar-tema` avisa quem não redesenha sozinho.

| Quem | Como muda | Quando |
|---|---|---|
| Apps nativos abertos | `idioma_confere()` no redesenho/temporizador: um `stat()` do `estacao.conf`; se o arquivo mudou e o idioma é outro, recarrega o catálogo e devolve 1 (o app troca o título da janela) | **ao vivo** |
| Lançador e barra | `aplicar-idioma` manda `killall -HUP lancador` (o lançador relê os `.desktop` e o catálogo) | ao vivo |
| Janelas sem temporizador | `aplicar-idioma` chama o `redesenha` (já existe, no pacote `captura`): todas recebem `Expose` → `desenha()` → `idioma_confere()` | ao vivo |
| Títulos do Matchbox de apps sem `idioma_confere` | trocam quando o app reabre | ao reabrir |
| Scripts | `idioma.sh` lê na carga; serviços longos chamam `idioma_le` quando forem mostrar algo | próximo aviso |
| Terceiros (NetSurf, mpv, htop, MuPDF, GTK) | `LANG` exportado pelo `.xinitrc` a partir da chave (§7) | **próxima sessão** ("Reiniciar a interface": o `S99estacao` já reabre o X se ele cair) |
| RetroArch e ScummVM | têm idioma próprio: `aplicar-idioma` grava `user_language` no `retroarch.cfg` e `gui_language` no `scummvm.ini` (conferir os códigos na fase 4) | ao abrir o jogo |

Uma propriedade no X (como `_ESTACAO_IDIOMA` na raiz) foi descartada. Ela daria o mesmo resultado com mais código (um
`PropertyNotify` em cada app), e o tema já mostrou que reler a configuração no redesenho basta.

### `aplicar-idioma` (script novo, fase 1)

```sh
#!/bin/sh
# aplicar-idioma: avisa a sessão da troca de idioma (chave "idioma" do estacao.conf)
export DISPLAY=${DISPLAY:-:0}
killall -HUP lancador 2>/dev/null     # relê .desktop e catálogo
redesenha                             # Expose em todas as janelas → os nossos apps trocam ao vivo
# fase 4: user_language do RetroArch, gui_language do ScummVM
exit 0
```

## 7. Programas de terceiros e locales do glibc

Situação levantada no build atual (`br-out-weston`):

- `BR2_ENABLE_LOCALE_WHITELIST="C en_US"` e `BR2_GENERATE_LOCALE=""`: **nenhum locale** em `/usr/lib/locale`, e
  `/usr/share/locale` vazio (4 KB).
- Nenhum `LANG`/`LC_*` no `.xinitrc` ou no `S99estacao`.

Ou seja, todos os terceiros já rodam no locale "C", em inglês.

| Programa | Tradução própria | Português disponível? |
|---|---|---|
| NetSurf 3.10 | `Messages` em `de en fr it ja nl` | **não** (fica em inglês de qualquer jeito) |
| mpv 0.35, htop 3.3, MuPDF 1.22, DOSBox | não têm | — |
| RetroArch 1.19 | interna (`user_language` no `.cfg`) | sim, sem precisar de locale |
| ScummVM 2.8 | interna (`gui_language`) | sim, se o pacote trouxer as traduções (conferir) |
| sylpheed, leafpad, mc (gettext) | `.mo` | sim, mas o purge apaga hoje |

**Recomendação:**

1. **Fase 1 (de graça):** o `.xinitrc` exporta `LANG=en_US.UTF-8` ou `pt_BR.UTF-8` conforme a chave. Sem locale gerado
   isso não muda nada, mas já deixa o lugar pronto.
2. **Fase 4 (opcional, decisão D4):**
   - gerar `C.UTF-8` (**408 KB**, medido no notebook). Isso só corrige o UTF-8 em htop/mc/sc-im, que hoje podem
     tratar acento como lixo;
   - **ou** gerar `pt_BR.UTF-8 en_US.UTF-8` e pôr `pt_BR pt` na whitelist (3–6 MB a medir). Assim GTK, sylpheed e mc
     ficam em português no modo português.

   Pela premissa nº 1, a sugestão é **só `C.UTF-8`**: a maioria dos terceiros nem tem português.

## 8. Fluxo de tradução

1. **Converter:** no `.c`, envolver os textos com `_()`/`N_()`/`_n()`; no shell, usar `t_var`. Na mesma passada,
   incluir o `idioma.h` e chamar `idioma_inicia("<app>")`.
2. **Extrair:** `scripts/idioma.py extrair <pacote> [en]` acrescenta no fim de `package/<pacote>/idiomas/en.txt` os
   textos marcados que faltam, com a tradução vazia.
3. **Traduzir:** preencher depois do TAB. Claude traduz e o Alan revisa no tablet. Texto curto em botão: conferir a
   largura (§9).
4. **Verificar:** `scripts/idioma.py verificar [en]`:
   - **ERRO** (código de saída 1) se os formatos não batem (`%ld` × `%d`, tipos diferentes, `{1}` faltando);
   - **AVISO** para texto sem tradução, texto marcado fora do catálogo e texto obsoleto.

   Proposta: o `scripts/03` chama o `verificar`. Avisos não param o build; o erro de formato **para**, porque formato
   errado derruba o app.
5. **Loja:** o `loja.py verificar` ganha **aviso** (não erro) para receita sem `NOME_en`/`DESCRICAO_en`.
6. **Prévia:** apps com modo PNG geram as duas versões no notebook (`ESTACAO_IDIOMA=en ESTACAO_IDIOMAS=<pasta>`).
7. **GitHub:** nada a mudar no `17-publica-github.sh`. O `repos.conf` já copia o pacote inteiro (com `idiomas/`).
   Faltam só as linhas dos catálogos de scripts do overlay (ex.: `@O/usr/share/estacao/idiomas/en/lojactl.txt=>...`) e
   do `idioma.sh` no `brisa-base`. Os README em inglês (`*.en.md`) já existem.

## 9. Riscos e cuidados

| Risco | Cuidado |
|---|---|
| **Textos montados com `snprintf`** (≈237 formatos): frases cortadas em pedaços (`"Restam " + n + " min"`) não se traduzem | ao converter, juntar numa frase só com formato (`_("Restam %d min")`); data e hora com posicionais |
| **Formato errado na tradução** derruba o app (`%s` lendo um `int`) | `format_arg` no gcc (original × argumentos) + `idioma.py verificar` (original × tradução), que barra o build |
| **Plural**: `_n` só separa 1 de "outros" (serve para pt, en e es) | idiomas com mais formas (ru, pl) ficam fora; se um dia entrarem, `_n` ganha uma regra por idioma |
| **Mesmo texto, sentidos diferentes** ("Livre" = free / available) | raro no inglês; quando acontecer, `_("Livre|memória")` com contexto (o `idioma.h` pode cortar o `\|…` se não houver tradução; ainda não implementado) |
| **Largura dos botões** | o inglês costuma ser 10–30% mais **curto** que o português, então o risco é baixo. O `est_texto` já reduz a fonte até caber; para um 3º idioma (alemão), conferir pela prévia PNG |
| **Arte com texto** | ícones só com símbolo (`gera-icone.py`); conferir as telas de carga/boot (`modo-carga` roda antes do SD montar: fica em português ou lê a chave de outro lugar, D3) |
| **Teclado** | rótulos dos patches do svkbd (`Term`, `Colar`): layout `en` à parte na fase 5; o layout de letras (ç, acentos) continua o mesmo |
| **Dados do usuário/sistema** (nome da rede, `Charging` do `/sys`) | não traduzir dado; traduzir só o estado mapeado |
| **Número decimal** | hoje é ponto nos dois idiomas (sem `setlocale`); manter assim (decidir se o pt quer vírgula: D5) |
| **Desempenho** | português = custo zero. Inglês, no C: um `fopen` por app (~10 KB) + `stat()` por redesenho. No shell, ver a medição no §5. CPU em repouso inalterada (nada roda em segundo plano) |
| **Imagem antiga + loja nova** | `loja-en.lista` à parte e campos novos opcionais: o cliente antigo ignora |

## 10. Prova de conceito (15/12)

### Arquivos

| Arquivo | O que é |
|---|---|
| `buildroot-ext/package/comum/idioma.h` | **novo**: `_()`, `N_()`, `_n()`, `idioma_inicia()`, `idioma_confere()`; catálogo em hash; não toca no `estacao.h` |
| `buildroot-ext/package/comum/idioma.sh` | **novo**: `t_var`, `t`, `idioma_le` (só builtins) |
| `buildroot-ext/package/comum/idiomas/en.txt` | **novo**: 51 textos comuns (botões, estados, categorias, dias, meses) |
| `buildroot-ext/package/sobre/src/sobre.c` | **convertido** (1.1): 49 textos marcados; `idioma_confere()` troca o título ao vivo; **modo PNG novo** (`SOBRE_PNG=saida.png`) |
| `buildroot-ext/package/sobre/idiomas/en.txt` | **novo**: catálogo inglês do Sobre (49 textos) |
| `buildroot-ext/package/sobre/sobre.mk` | versão 1.1; instala `idiomas/*.txt` em `/usr/share/estacao/idiomas/<código>/sobre.txt` |
| `buildroot-ext/board/ainol-novo7/post-build.sh` | +6 linhas: instala `idioma.sh` e `comum/idiomas/*.txt` |
| `scripts/idioma.py` | **novo**: `inventario`, `extrair`, `verificar` |
| `docs/imagens/idioma-sobre-pt.png`, `idioma-sobre-en.png` | prévias (dados do notebook, não do tablet) |

### Conferido

- **Compilador cruzado:** `arm-linux-gcc -std=gnu99 -O2 -Wall` (flags do `.mk`) compila sem nenhum aviso novo. Os 12
  avisos `-Wformat-truncation` que aparecem já existiam no `sobre.c` original (são os caminhos do `/sys`), com a mesma
  contagem antes e depois.
- **Tamanho:** o binário sem símbolos passou de 26,1 KB para 30,2 KB (+4 KB, incluindo o modo PNG).
- `format_arg` funciona: `snprintf(b, n, _("%s arquivos"), (long)1)` dá aviso `-Wformat`.
- **Troca ao vivo** (teste no notebook com `estacao.conf`): `pt` → "Memória"; grava `idioma=en` → `idioma_confere()`
  devolve 1 → "Memory"/"Cancel". Texto sem tradução continua em português. Uma segunda chamada devolve 0 (só o `stat`).
- **Shell** com o busybox ash e com `set -e`:
  - pt e en corretos;
  - `{1}`/`{2}` invertidos na tradução;
  - zero processos no `t_var`;
  - sintaxe também válida no `dash`.
- `idioma.py verificar`: 0 erro, 0 aviso. Uma linha de teste com `%d` no lugar de `%ld` foi barrada como **ERRO**.

### Como repetir a prévia

```sh
P=buildroot-ext/package; T=/tmp/idioma; mkdir -p $T/cat/en
cp $P/comum/idiomas/en.txt $T/cat/en/comum.txt; cp $P/sobre/idiomas/en.txt $T/cat/en/sobre.txt
gcc -std=gnu99 -O2 -Wall -I$P/comum -I/tmp/claude-1000/lojaprev/inc -o $T/sobre-pc $P/sobre/src/sobre.c \
    -l:libcairo.so.2 -l:libX11.so.6 -lm
SOBRE_PNG=$T/pt.png $T/sobre-pc
ESTACAO_IDIOMA=en ESTACAO_IDIOMAS=$T/cat SOBRE_PNG=$T/en.png $T/sobre-pc
```

Ainda **não** testado no tablet: entra no próximo build, sem efeito visível enquanto `idioma` não for gravado.

## 11. Plano em fases

O esforço está em horas de trabalho do Claude do terminal, sem contar o tempo de revisão do Alan no tablet.

| Fase | O quê | Esforço | Resultado visível |
|---|---|---|---|
| **0** ✅ | Mecanismo (`idioma.h`, `idioma.sh`, `idioma.py`), `comum/idiomas/en.txt`, Sobre convertido | feito | prévias PT/EN |
| **1. Base e escolha** | linha "Idioma / Language" no Configurações + `aplicar-idioma` + `LANG` no `.xinitrc`; o `verificar` no `scripts/03`; o `idioma.sh` e o `comum` no `repos.conf`; **converter o `configuracoes`** (~190 textos) | 5–7 h | o idioma troca e as Configurações mudam ao vivo |
| **2. Casca do sistema** | `lancador` (barra, data por extenso, painel rápido), `menu-iniciar` (categorias + `Name[en]`), `alternador`, `toque-longo`, `aviso`, `.desktop` da imagem (`Name[en]`), `painel` + 4 `.painel` | 6–8 h | tela inicial, menu e avisos em inglês |
| **3. Apps do dia a dia** | `arquivos`, `armazenamento`, `config-wifi`, `galeria`, `tocador`, `videos`, `calculadora`, `calendario` (meses e dias pelo `comum`; feriados ficam com o nome brasileiro), `relogio`, `loja` (app + `loja-en.lista` + `NOME_en` nas 77 receitas) | 10–14 h | uso comum todo em inglês |
| **4. Sistema e scripts** | `lojactl`, `atualiza-sistema`, `guarda-bateria`, `wifi*`, `nas`, `pendrive`, `backup`/`backup-nas` (C + motor), `vpn-fortinet` + `vpn`; RetroArch/ScummVM no `aplicar-idioma`; locale `C.UTF-8` (D4) | 8–10 h | avisos e progresso em inglês |
| **5. Resto** | `ponte`, `controle`, `calibra-toque`, `cobrinha`, `masmorra` (muitas frases montadas), `standby-tela`, `teclas`, `botoes-tela`, `modo-carga`; layout `en` do svkbd; painéis das receitas | 8–10 h | 100% |

**Total:** cerca de 40–50 h, em 5 rodadas. Cada fase é um build normal (`scripts/03` → `scripts/18`). O padrão continua
português, então dá para publicar no meio do caminho: o que ainda não foi convertido simplesmente aparece em português.

## 12. Decisões para o Alan

- **D1 — Mecanismo:** aprovar o catálogo próprio em texto (§3) no lugar do gettext? *Recomendado: sim.*
- **D2 — Onde fica a escolha:** a linha "Idioma / Language" em Configurações → Tela → Aparência (ao lado de "Tamanho do
  texto") ou numa seção própria "Idioma e região"? E a futura tela de login também deve oferecer o idioma?
- **D3 — Onde guardar a chave:** no `estacao.conf` do microSD, igual ao tema (com o slot falhando, o tablet volta ao
  português no boot), ou mover as preferências da interface (`tema`, `fonte`, `idioma`) para a NAND
  (`/root/.estacao/`)? A segunda opção resolve também o tema e vale para o `modo-carga`, que roda antes do SD.
- **D4 — Terceiros:** só `C.UTF-8` (~400 KB: acentos corretos e terceiros em inglês) ou também `pt_BR.UTF-8` +
  `.mo` (3–6 MB a medir: GTK, sylpheed e mc em português)?
- **D5 — Detalhes do português:** número decimal com vírgula no modo pt (hoje é ponto)? Feriados do calendário traduzidos
  ou com o nome brasileiro?
- **D6 — Ordem:** seguir as fases 1→5 como estão, ou priorizar algum app (ex.: Loja e Arquivos antes da casca)?

## Decisões do Alan (15/12): "pode seguir" com as recomendações
- D1: catálogo em texto (português como chave), sem gettext.
- D2: "Idioma / Language" em Configurações → Tela (junto de tema e fonte); a futura tela de login também oferece.
- D3: tema, fonte e idioma passam para a NAND (`/root/.estacao`), com migração do que estiver no SD.
- D4: só `C.UTF-8` (acentos certos); programas de terceiros ficam em inglês.
- D5: vírgula decimal no modo português; feriados do calendário não são traduzidos no modo inglês.
- D6: fase 1 = Configurações + `aplicar-idioma` + `LANG` no `.xinitrc`; depois app por app.

## Fase 1 — feito (15/12)

Nada publicado e nada no tablet: entra no próximo build (`scripts/03` → `scripts/18`).

### D3 (tema, fonte e idioma "na NAND"): já estão — nada foi mudado

Ao procurar onde o `estacao.h` e os scripts leem o `estacao.conf`, a premissa da D3 não se confirmou:

- `est_conf_arq()` devolve `/mnt/sd/estacao.conf` quando existe `/mnt/sd/lost+found`. Esse marcador é criado pelo
  `S05cartao` (`nand_dados`) ao montar **`ubi0:dados` (NAND) em `/mnt/sd`**. O microSD, se houver, vai para
  `/mnt/cartao`. Então tema, fonte, idioma e todas as outras chaves **já ficam na NAND** desde a BETA 0.4.
- `/root/.estacao/` é `/mnt/sd/root/.estacao/` (bind mount): **o mesmo volume UBI**. Mover as chaves para lá não muda
  nada físico; só traria risco (todos os apps incluem o `estacao.h`, e apps antigos da loja leriam o lugar antigo).
- O `/tmp/estacao.conf` só é usado se a NAND não montar (e aí o `/root` também está na RAM).
- `modo-carga` (S03carga) roda **antes** do S05cartao: nem `/mnt/sd` nem `/root/.estacao` existem nessa hora. Ele não
  lê tema nem idioma (desenha só a bateria, sem texto fixo), então não há o que mudar.
- Nenhum registro no diário de "tema voltou ao claro" com o slot do microSD falhando (12/12).

Decisão tomada aqui: **não migrar** e corrigir o aviso do §6. Se o Alan quiser mesmo um arquivo separado para as
preferências da interface, o desenho pronto é: `conf_le/conf_grava` desviam `tema|fonte|idioma` para
`/root/.estacao/interface.conf`, com leitura de volta no arquivo antigo e gravação espelhada nele (para apps antigos e
para a volta A/B). Custo: uma checagem de chave por leitura; ganho: nenhum enquanto `/mnt/sd` for a NAND.

Melhoria feita no caminho: o `idioma_confere()` compara **inode + mtime em ns** do `estacao.conf` (antes só o mtime em
segundos). Como o `conf_grava` troca o arquivo por `rename`, duas gravações no mesmo segundo (tema e idioma em seguida)
agora são percebidas. Continua um `stat()` por redesenho, sem ler o arquivo.

### D2: "Idioma / Language" nas Configurações (2.1)

- **Tela → Aparência**, entre "Tamanho do texto" e "Papel de parede": duas pílulas **Português** e **English** (38 px
  desenhadas, zona de 50 px de altura e 120 de largura, como os outros botões da linha). O rótulo fica sempre
  "Idioma / Language"; o nome de cada idioma, na própria língua. A pílula do idioma atual fica cheia.
- Ao tocar: `conf_grava("idioma", "pt|en")` → `aplicar-idioma` → a própria tela recarrega o catálogo na hora, troca o
  título da janela e mostra "Idioma trocado. Programas de outros fabricantes continuam em inglês." já no idioma novo.
- **O app inteiro foi convertido** (não só a seção Tela): 175 textos no `configuracoes/idiomas/en.txt` + os do comum.
  Ficaram de fora de propósito: nomes próprios (NetSurf, Dillo, Kernel, CPU, VPN), unidades (`%d s`, `%d min`, `dBm`,
  `Mbit/s`), os fusos "UTC−2 (Noronha)" etc. (só o de Brasília tem tradução, igual), e as linhas que vêm prontas do
  `atualiza-sistema` (mensagens do script: fase 4).
- `secao_hora`: data por extenso com posicionais (`%1$s, %2$d de %3$s de %4$d` → `%1$s, %3$s %2$d, %4$d`).
- "Dados" (Sistema → Sobre) passou de `%.0f MB` para `%ld MB` arredondado (mesmo texto do Sobre: um só no catálogo).

### `aplicar-idioma` (novo, `rootfs_overlay/usr/bin`)

`killall -HUP lancador` (relê apps, catálogo e redesenha barra e painel) + `killall -HUP menu-iniciar` + `redesenha`
(Expose em todas as janelas → os apps convertidos chamam `idioma_confere()` no desenho). Entrou no `repos.conf`
(brisa-configuracoes). RetroArch/ScummVM: fase 4.

### Lançador (3.1) e menu (2.1)

- **Menu:** categorias por `_()` (as chaves `X-Categoria` continuam em português), cabeçalho, contagem, "Loja", textos de
  lista vazia; nome do app por **`Name[<idioma>]`** do `.desktop`, se existir (hoje nenhum tem: fase 2). Troca ao vivo
  (`idioma_confere` no desenho relê os apps).
- **Lançador:** os 10 nomes do painel rápido, "Wi-Fi desligado", data da barra (`Tue, Dec 15`), data da tela inicial
  (`Tuesday, December 15`), "amanhã" do alarme, aviso de atualizações (com `_n` para o plural) e `Name[<idioma>]`.
  O SIGHUP do `aplicar-idioma` relê tudo.
- Comum (`comum/idiomas/en.txt`, 75 textos): + Sistema, Outros, Esquecer, Configurações, dias e meses abreviados
  (`dom`…`sáb`, `jan`…`dez`) e "amanhã".

### D4: locale C.UTF-8 e `LANG`

- `configs/ainol_novo7_defconfig`: `BR2_GENERATE_LOCALE="C.UTF-8"` (o Buildroot compila o `host-localedef` e baixa o
  código do glibc na 1ª vez). Medido no notebook com o `localedef` e o `I18NPATH` do staging: **`locale-archive` de
  457 KB**. O `localedef` cria a pasta `C.utf8`, que o purge (`BR2_ENABLE_LOCALE_WHITELIST="C en_US"`) apaga depois:
  fica só o arquivo. O glibc acha `LANG=C.UTF-8` no arquivo (normaliza `UTF-8` → `utf8`).
- `.xinitrc`: `export LANG=C.UTF-8` (sem `LC_ALL`). Vale para tudo o que a sessão X abre (xterm, painéis, NetSurf,
  htop, mc, sc-im). A sessão Weston (vertente mobile) não recebeu: fica para quando ela voltar.
- **Xlib:** testado no notebook (libX11 1.8.7, a mesma versão da imagem) com `XLOCALEDIR` vazio: `XSupportsLocale()`
  devolve 1 para `C.UTF-8` mesmo sem os arquivos de `/usr/share/X11/locale` (o purge deixa só `C`). Não precisa de nada
  em `/usr/share/X11/locale`.
- **Quem depende de `LANG` vazio:** o BusyBox da imagem é compilado **sem** `CONFIG_LOCALE_SUPPORT` (sort, date, awk,
  grep, tr ignoram o `LANG`). Dos binários que chamam `setlocale` (xterm, htop, mc, mpv, NetSurf, GTK, retroarch...),
  o C.UTF-8 tem `LC_NUMERIC` com ponto e `LC_TIME`/`LC_COLLATE` iguais aos do C, então números, datas e ordenação não
  mudam; só o conjunto de caracteres passa a ser UTF-8 (o objetivo). Os serviços do init e o SSH continuam sem `LANG`.

### D5: vírgula decimal

`idioma_dec(valor, casas)` no `idioma.h`: formata com `%.*f` e troca o ponto por vírgula **fora do inglês**; sem
`setlocale` (o `strtod`/`sscanf`/awk continuam com ponto). Quatro buffers em rodízio (até 4 números no mesmo
`printf`). Usado no Sobre (1.2): temperatura (`37,0 °C`), carga média (`1,74  2,12  2,07`), tensão (`10,94 V`) e
cartão SD (`%s GB livres de %s GB`). As Configurações não mostram números com casas decimais.

### Testes (notebook)

- Prévias PT e EN (modo PNG, `-DSEM_IMLIB`, includes de `/tmp/claude-1000/lojaprev/inc`) em
  `/home/usuario/.claude/jobs/b7e42680/tmp/idioma2/`: Configurações (Tela, Wi-Fi, Data e hora, Sistema, Atualizações),
  menu, lançador e Sobre. "Touch and keyboard" não cabia na coluna (cortava em "Touch and keyb…"): virou
  "Touch & keyboard".
- Troca ao vivo (`unshare` com `/tmp` próprio, `conf_grava` de verdade): pt → grava `tema` (confere = 0) → grava
  `idioma=en` **no mesmo segundo** (confere = 1, "Settings", `37.0`) → de novo só o `stat` (0) → volta a pt
  (1, "Configurações", `2,50`).
- **ARM** (`arm-linux-gcc -std=gnu99 -O2 -Wall`, sysroot do staging) dos 4 apps que incluem o `idioma.h`
  (configuracoes, lancador, menu-iniciar, sobre): **nenhum aviso novo** (mesma lista que as fontes do último build:
  8, 3, 2 e 12 avisos antigos, quase todos `-Wformat-truncation`). Binários sem símbolos: configuracoes 79,3 → 83,4 KB,
  lancador 50,7 → 54,8 KB, menu 34,3 → 38,4 KB, sobre igual. O `estacao.h` **não** foi alterado.
- `scripts/idioma.py verificar en`: 0 erro, 0 aviso (comum 75, configuracoes 175, lancador 15, menu-iniciar 6,
  sobre 49). O `idioma.py` agora considera o catálogo comum: `extrair` não repete no app o que já está no comum e o
  `verificar` não avisa por isso.

### O que ficou para a fase 2

- `scripts/03` chamar o `idioma.py verificar` (não mexi: havia um build rodando com ele, e editar um script de shell
  em execução pode quebrá-lo).
- `Name[en]`/`Comment[en]` nos 19 `.desktop` da imagem (o lançador e o menu já leem; sem eles os nomes dos apps
  ficam em português) e `NOME_en` nas receitas (`loja.py`).
- `alternador`, `toque-longo`, `aviso`, `painel` + `.painel`, e os textos que vêm de scripts (`atualiza-sistema`,
  `lojactl`).
- Weston: `LANG` na sessão mobile.

## Fase 2 — feito (15/12)

Tudo conferido no notebook: nada compilado pelo Buildroot, nada publicado e o tablet não foi usado.

### Apps em C (catálogo `package/<pkg>/idiomas/en.txt`, instalado pelo `.mk` em `/usr/share/estacao/idiomas/en/<app>.txt`)

| App | Versão | Textos | Observações |
|---|---|---:|---|
| alternador | 1.1 | 5 | |
| toque-longo | 2.1 | (comum) | menu Copiar/Colar/Selecionar tudo pelo catálogo comum |
| calculadora | 1.1 | 1 | |
| loja | 3.1 | 40 | categorias com `N_`; nome e descrição dos apps vêm da `loja-<lg>.lista`; `idioma_confere` recarrega |
| painel (+ painel-roda, pergunta) | 1.1 | 3 + comum | o catálogo de cada painel é `painel-<nome>.txt` e vai junto com a receita; `PAINEL_CATALOGO` |
| carga (aviso, guarda-bateria, vigia-boot) | 1.1 | 6 | o modo-carga segue em português (roda antes do `/mnt/sd`) |
| arquivos | 2.1 | 73 | "Abrir com" lê `Name[<lg>]`; o `arquivos_ocultar` continua com as chaves em pt |
| armazenamento | 1.1 | 70 | vírgula decimal só fora do inglês |
| calendario | 1.1 | 32 + comum | meses/dias pelo comum; data com posicionais (`%1$s`); iniciais S M T W T F S; **feriados com o nome brasileiro** |
| relogio (+ relogio-comum.h) | 1.1 | 79 | `_n()` para "dia/dias"; traduz "Alarme"/"Temporizador" que o despertador manda; o despertador fica sem catálogo |
| backup-nas (+ backup-nas-motor) | 2.1 | 106 | o motor usa `idioma.sh` (catálogo backup-nas); prefixos `OK: `/`ERRO: ` fixos |
| vpn-fortinet | 1.1 | 25 | as linhas `ERRO ...` do script `vpn` são traduzidas no app pela chave (`MSG_DO_SCRIPT`) |
| cobrinha | 1.1 | 19 | |
| ponte | 1.1 | 29 | o texto "Conexão encerrada..." dentro do comando do xterm ficou em pt |
| galeria (imagens) | 1.1 | 8 | catálogo `imagens` |
| tocador | 1.1 | 5 | |

### Scripts (catálogos em `rootfs_overlay/usr/share/estacao/idiomas/en/`)

`lojactl`, `atualiza-sistema` (o `estacao-instalacao` sai no idioma), `abrir`, `nas` (o prefixo `erro` casa também com
"error"), `pendrive`, `vigia-wifi` (catálogo `wifi`). Prefixos de protocolo nunca traduzidos: `OK: `, `ERRO: `,
`baixando `, `[i/n] `, `SEM_APP: `.

**Scripts que vão pela loja** (`backup-nas-motor`, `painel-roda`, `pergunta`): carregam o `idioma.sh` só se ele
existir; numa imagem antiga caem num `t_var` mínimo (português, com `{1}..{9}`), sem quebrar.

Armadilha: aspas escapadas (`\"`) dentro do texto em shell não casam com a chave extraída. Use “ ” nos textos.

### `.desktop`, receitas e loja

- `Name[en]`/`Comment[en]` nos `.desktop` do overlay e da raiz das receitas `SEM_DESKTOP`.
- `NOME_en`/`DESCRICAO_en` em 75 receitas (etr e masmorra ficaram de fora: outros ajudantes).
- `loja.py`: o `.desktop` gerado ganha `Name[en]`/`Comment[en]`, o `loja.json` recebe `nome_en`/`descricao_en` e sai
  uma `loja-en.lista` à parte (id, nome, descrição). A `loja.lista` não muda (o lojactl antigo lê `$12`). O
  `lojactl` novo baixa a `loja-$IDIOMA.lista`; o `17` publica `loja-??.lista`.
- **Efeito colateral:** o `.desktop` dos pacotes muda, e com ele a assinatura. **Todos os apps da loja aparecem
  como atualização uma vez.**

### Outros

- Weston: `LANG=C.UTF-8` na sessão (`S99estacao`).
- `scripts/03`: chama `idioma.py verificar` antes do build. Só **avisa**, nunca interrompe.
- `idioma.py`: o `verificar` cobre overlay, receitas e painéis; o extrator também reconhece `diz "..."`.
- "Estação" → "Brisa" no texto visível: página inicial do navegador (`favoritos.html`: título e `<h1>`), `Comment`
  do tema de ícones, cabeçalho da Loja e `loja.json` ("Loja Brisa"). O resto das ocorrências está em comentários,
  em patches e no `Config.in`, e os nomes internos ficaram.

### Ficou para depois

- **controle** (Controle virtual): outro ajudante estava mexendo na lógica; converter depois que ele terminar.
- **videos** (VPU despriorizado), **calibra-toque** (Xlib com fonte do core, sem `estacao.h`), **config-wifi**
  (GTK antigo, fora da imagem), script `vpn` em modo texto, `wifi-redes`, backup antigo.
- masmorra e etr: dos outros ajudantes.
- `standby-tela`, `teclas` e `botoes-tela` não têm texto visível.

### Testes

- ARM (`arm-linux-gcc`, sysroot do staging): todos compilam, sem avisos novos. Avisos antes → depois:

  | App | Antes | Depois |
  |---|---:|---:|
  | arquivos | 13 | 12 |
  | armazenamento | 6 | 5 |
  | calendario | 3 | 1 |
  | vpn-fortinet | 3 | 2 |
  | demais | = | = |

- `sh -n` em todos os scripts mexidos. `idioma.py verificar en`: 0 erros, 0 avisos.
- `lojactl`, `atualiza-sistema` e `backup-nas-motor` testados em pt e en numa área em `/tmp`.
- Prévias PT/EN em `~/.claude/jobs/b7e42680/tmp/idioma3/prev/`: loja, arquivos, calendário, relógio, backup e cobrinha.

## Fases 4–5 (19/12)

- **RetroArch:** `ra-idioma` grava `user_language` (7 pt-BR / 0 inglês) em `/root/.config/estacao/retroarch-idioma.cfg`;
  os lançadores usam `--appendconfig "<emulador>.cfg|$(ra-idioma)"`. Vale ao abrir o jogo.
- **ScummVM:** `scummvm-estacao` grava `gui_language=pt_BR|C` em `[scummvm]` do `scummvm.ini` ao abrir.
- **Brisa Teclados:** `idioma.h`; "Colar" → "Paste" (`package/brisa-teclado/idiomas/en.txt`).
- **svkbd:** pendente (layout `en` duplicado nos patches; só "Colar" muda; baixa prioridade).
