[🇺🇸 English](README.en.md) · 🇧🇷 Português

# Brisa Jogos

Jogos clássicos de PC num tablet de 2012 (Allwinner A13, 1 núcleo a 1 GHz, 512 MB de RAM) com **motores livres**,
empacotados para o **[Brisa OS](https://github.com/@DONO@/brisa-os)** com controles de toque.

| Pasta | Jogo | Motor | Dados |
|---|---|---|---|
| `corsixth/` | Theme Hospital | CorsixTH | do jogo original |
| `devilutionx/` | Diablo + Hellfire | DevilutionX | do jogo original |
| `vcmi/` | Heroes of Might and Magic III | VCMI | do jogo original |
| `opendune/` | Dune II | OpenDUNE | do jogo original |
| `starcraft/` | StarCraft | Stratagus + Stargus | do jogo original |
| `seven-kingdoms/` | Seven Kingdoms | 7kaa | livres, já vêm no app |
| `freeciv/` | Freeciv | Freeciv | livres, já vêm no app |

Cada pasta tem o pacote do Buildroot (`buildroot/`), a receita e o lançador da loja (`loja/`), os patches de toque e um
passo a passo (`LEIA-ME.md`) de quais arquivos copiar da **sua cópia** do jogo (CD, GOG ou Steam), com as impressões
de desempenho no A13.

**Os dados originais dos jogos NÃO estão neste repositório, na loja nem na imagem do sistema**, e nunca estarão.

@HARDWARE@

@AUTORES@

## Licença

Receitas, lançadores, testes e guias nossos: GPL-2.0 ou posterior. Cada motor mantém a sua licença, e os patches de
cada pasta seguem a licença do motor que modificam (o DevilutionX tem código disponível sob a *Sustainable Use License*,
não é software livre). Origem e licença dos motores e dos ícones: [`CREDITOS.md`](CREDITOS.md).

Os nomes dos jogos são marcas dos seus donos; este projeto não tem ligação com eles.
