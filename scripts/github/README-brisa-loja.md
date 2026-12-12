🇧🇷 Português · [🇺🇸 English](README.en.md)

# Brisa Loja — e como criar a sua própria loja de aplicativos

A loja do **[Brisa OS](https://github.com/@DONO@/brisa-os)** instala apps no tablet **sem gerar imagem nova
do sistema** e sem gastar a RAM (o sistema roda inteiro da memória). Este repositório traz:

- o **cliente** do tablet (`raiz/usr/bin/lojactl`) e o **app da loja** (`pacote/`, em C + cairo);
- o **empacotador** (`ferramentas/loja.py`), que transforma pacotes do Buildroot em pacotes da loja;
- as **receitas** de todos os nossos apps (`receitas/`);
- os **apps já compilados**, na página [Releases](https://github.com/@DONO@/brisa-loja/releases)
  (versão `pacotes`).

@HARDWARE@

## Como funciona

```
PC (Buildroot)                          Servidor HTTP (só leitura)              Tablet
 receitas/<id>.receita                   loja.lista  (catálogo)                  app "Loja"  →  lojactl
   └─ 03-build-linux.sh + loja.py ──►    loja.json   (o mesmo, legível)            baixa, confere o SHA256,
      (mesmo build do sistema)           pacotes/<id>-<versão>.tar.gz              extrai em /mnt/sd/loja/raiz
                                         icones/<id>.png                            e liga em /usr/... por links
```

1. **Mesmo build do sistema.** Cada receita liga um pacote do Buildroot no build da imagem. Toolchain e bibliotecas
   são os mesmos, então o app sempre "casa" com o sistema.
2. **O app sai da imagem.** Tudo o que só os apps usam é tirado da cópia que vira a imagem e empacotado à parte.
3. **Bibliotecas compartilhadas.** Um pacote usado por 2 ou mais apps vira um pacote `bib-*` (ex.: `bib-sdl2`),
   instalado uma vez só e removido quando nenhum app precisa mais dele.
4. **No tablet,** o `lojactl` instala no cartão (`/mnt/sd/loja/raiz`) e cria links em `/usr/...` (quase não ocupam
   RAM). Um arquivo do sistema nunca é sobrescrito. A cada boot os links são recriados.
5. **Atualização automática:** o catálogo traz uma *assinatura* do conteúdo de cada pacote; mudou o conteúdo (até
   de uma biblioteca), o app aparece em "Atualizações".

## Passo 1 — escrever uma receita

Uma receita por app: `receitas/<id>.receita`, no formato `CHAVE="valor"`.

```sh
PACOTE="calculadora"            # pacote do Buildroot (do Buildroot ou do seu BR2_EXTERNAL)
NOME="Calculadora"
DESCRICAO="Calculadora com botões grandes para toque."
CATEGORIA="Utilitários"         # Internet, Escritório, Multimídia, Jogos, Utilitários, Diagnóstico, Segurança...
EXEC="calculadora"              # comando do atalho (até 190 bytes; comando longo vai para um script)
ICONE="calculadora/icone.png"   # caminho na pasta de receitas, ou alvo:<caminho no target>
REV="1"                         # suba quando mudar algo sem mudar a versão do pacote
```

| Chave | Para quê |
|---|---|
| `PACOTE` | pacotes do Buildroot, separados por espaço (o 1º dá a versão) |
| `CONFIG` | opções extras do defconfig (ex.: `BR2_PACKAGE_SDL2_OPENGLES=y`) |
| `NOME`, `DESCRICAO`, `CATEGORIA`, `EXEC`, `ICONE`, `REV` | o que a loja mostra e o atalho |
| `JANELA` | nome da janela, para a instância única (tocar de novo traz o app para a frente) |
| `UNICO="0"` | permite abrir o app mais de uma vez (terminais, editores) |
| `SEM_DESKTOP="1"` | o pacote já traz o próprio atalho |

Arquivos extras do app (scripts, configurações, dados) vão em `receitas/<id>/raiz/...` e entram no pacote com o
mesmo caminho. Exemplo real: `receitas/etr/raiz/usr/bin/jogo-etr` prepara a configuração do jogo antes de abrir.

**Armadilhas que já aprendemos:**
- **Dependência implícita:** o `configure` de um pacote acha no build uma biblioteca que o `.mk` não declara, e o
  app não abre no tablet. O `loja.py verificar` barra o build; a correção é declarar a dependência ou desligar a
  opção (e dar `<pacote>-dirclean`).
- **Opção de compilação faltando:** uma biblioteca compilada sem um recurso que o app usa (ex.: SDL_image sem PNG:
  o jogo cai na primeira textura). Faça o `Config.in` do pacote dar `select` na opção.
- **Comando de outro pacote:** script que chama um comando de outro app precisa dele no `PACOTE`.
- **Mudou opção de um pacote?** `make <pacote>-dirclean` antes de compilar de novo.

## Passo 2 — compilar e empacotar

No `brisa-os`, o `scripts/03-build-linux.sh` faz tudo. Por dentro, ele chama:

```bash
loja.py fragmento RECEITAS                    # opções do defconfig vindas das receitas
loja.py excluir BASE.json NOVO.json RECEITAS  # o que sai da imagem (só os apps usam)
loja.py empacotar OUT RECEITAS LOJA           # LOJA/pacotes/*.tar.gz, loja.lista, loja.json, icones/
loja.py verificar OUT RECEITAS                # confere as bibliotecas de apps e imagem (erro = para o build)
```

O resultado é uma pasta `loja/` pronta para servir.

## Passo 3 — servir a loja

Qualquer servidor HTTP estático serve. Exemplo com nginx (só leitura):

```nginx
server {
    listen 8088;
    root /caminho/para/loja;
    autoindex off;
    limit_except GET HEAD { deny all; }
}
```

A própria página de Releases deste repositório funciona como loja (é o espelho padrão do Brisa): o `lojactl` baixa
de espelhos `https://` pelo `curl` e entende o formato das Releases, onde tudo fica numa pasta só
(`pacotes/X` → `X`, `icones/ID.png` → `icone-ID.png`). Para servir a sua loja no GitHub, publique os mesmos
arquivos numa Release e use o endereço `https://github.com/<você>/<repo>/releases/download/<versão>`.

## Passo 4 — apontar o tablet para a sua loja

**Pela tela, sem recompilar:** na Loja, toque no ⚙ (ou em Configurações → Sistema → Endereço da loja), digite o
endereço, toque em **Testar** e em **Salvar**. Ele fica em `/mnt/sd/loja.conf`, que vale por cima do da imagem e
sobrevive às atualizações do sistema. **Padrão** volta ao endereço da imagem.

Na imagem, `/etc/loja.conf` lista os espelhos padrão; vale o primeiro que responder:

```sh
ESPELHOS="http://192.168.0.10:8088 https://github.com/@DONO@/brisa-loja/releases/download/pacotes"
```

Comandos do cliente:

```bash
lojactl atualizar          # baixa o catálogo
lojactl instalar <id>      # instala (com as bibliotecas que faltam)
lojactl remover <id>       # remove (e as bibliotecas órfãs)
lojactl pendentes          # apps com versão nova
lojactl atualizar-todos    # atualiza todos os apps com versão nova
lojactl auto               # atualiza sozinho (o sistema roda 5 min após o boot e a cada 6 h)
```

Para testar sem mexer no sistema: `LOJA_BASE`, `LOJA_SISTEMA` e `LOJA_TRAVA` apontam para uma pasta em `/tmp`.

## Retirar um app

Mova a receita para `receitas-fora/` no projeto: o build gera `retirados.lista` e o `lojactl` remove o app dos
tablets na próxima atualização.

## Os apps compilados

A versão [`pacotes`](https://github.com/@DONO@/brisa-loja/releases/tag/pacotes) traz o catálogo
(`loja.lista`, `loja.json`), os ícones (`icones.tar`) e os pacotes `<id>-<versão>.tar.gz`, compilados para o
Brisa OS (ARMv7, Cortex-A8, glibc). Eles só funcionam no sistema da mesma versão.

Os programas de terceiros mantêm as licenças deles; o código-fonte e a licença de cada um (gerados pelo Buildroot,
`make legal-info`) ficam na versão [`fontes`](https://github.com/@DONO@/brisa-os/releases/tag/fontes) do `brisa-os`. Os dados de jogos incluídos são versões de distribuição livre (shareware ou liberadas pelos
autores).

@AUTORES@

## Licença

GPL-3.0 (cliente, app e empacotador). Detalhes da arquitetura: `docs/arquitetura.md`.
