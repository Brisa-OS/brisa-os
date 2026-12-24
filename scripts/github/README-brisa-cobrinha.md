🇧🇷 Português · [🇺🇸 English](README.en.md)

# Brisa Cobrinha

**O jogo da cobrinha, feito para o dedo.** Coma, cresça e não bata em si mesma: a velocidade sobe com o tamanho e o
recorde fica guardado.

Escrito em C com cairo e Xlib para o tablet do **[Brisa OS](https://github.com/@DONO@/brisa-os)** (1 núcleo a 1 GHz,
512 MB de RAM, tela 800×480). Substituiu o nSnake num terminal, que ficava injogável no tablet: aqui a cada passo só
as células que mudam (cabeça, pescoço, rabo, comida) são desenhadas. Está na loja do Brisa, na categoria **Jogos**.

## Como se joga

- **Direcional grande** ao lado do campo (≥ 76 px, com área de toque maior que o desenho): a cobra vira **já no
  toque**, sem esperar soltar, e guarda até 2 viradas na fila para curvas rápidas.
- **Deslizar o dedo** no campo também vira a cobra.
- Nada fica por cima do jogo: os controles moram na própria janela.
- **⚙ Ajustes:** lado do direcional (direita ou esquerda), tamanho e espaçamento dos botões.
- Teclado (opcional): setas, `P`/espaço pausa, `Enter` recomeça, `Esc` sai.
- O recorde fica em `~/.estacao/cobrinha.recorde`.

## Conteúdo

- `src/cobrinha.c`: o jogo inteiro (um arquivo);
- `idiomas/en.txt`: catálogo de tradução para o inglês;
- `Config.in` e `cobrinha.mk`: pacote do Buildroot (BR2_EXTERNAL do `brisa-os`).

## Compilar

Dentro do `brisa-os`, pelo `scripts/03-build-linux.sh`. Fora dele, num Linux com X11 e cairo, com os cabeçalhos do
[brisa-base](https://github.com/@DONO@/brisa-base) (`estacao.h`, `idioma.h`):

```bash
gcc -std=gnu99 -O2 -I<caminho do brisa-base> src/cobrinha.c $(pkg-config --cflags --libs cairo cairo-xlib x11) -lm -o cobrinha
```

@HARDWARE@

@AUTORES@

## Licença

GPL-3.0 ou posterior.
