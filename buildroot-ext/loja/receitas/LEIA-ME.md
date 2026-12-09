# Receitas da Loja de aplicativos

Uma receita por app (`<id>.receita`, formato `CHAVE="valor"`). O `03-build-linux.sh` compila o
pacote do Buildroot junto com a imagem, mas os arquivos dele (e das dependências que só ele usa)
**saem da imagem** e viram `loja/pacotes/<id>-<versão>.tar.gz` (ver `scripts/loja.py`).

| Chave | O quê |
|---|---|
| PACOTE | nome do pacote no Buildroot (ex.: `leafpad`) |
| CONFIG | linhas extras do defconfig, separadas por espaço (ex.: `BR2_PACKAGE_SDL_X11=y`) |
| NOME, DESCRICAO, CATEGORIA | o que aparece na loja |
| EXEC | comando do lançador |
| ICONE | candidatos separados por espaço: caminho no PC (svg/png) ou `alvo:<caminho no target>`; vale o 1º que existir |
| REV | revisão da receita (sobe quando muda algo sem mudar a versão do pacote) |

Arquivos extras do app: `<id>/raiz/...` (entram no pacote com o mesmo caminho).
