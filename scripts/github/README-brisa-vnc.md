🇧🇷 Português · [🇺🇸 English](README.en.md)

# Brisa VNC

Dois apps de toque pequenos para o **[Brisa OS](https://github.com/@DONO@/brisa-os)**, um sistema Linux leve e feito
para o dedo para tablets antigos:

- **Brisa VNC** (`cliente/`): cliente VNC feito para o dedo (libvncclient + cairo), para ver e controlar outro
  computador pelo tablet.
- **Brisa VNC Servidor** (`compartilhar/`): mostra a tela do tablet para um computador com o x11vnc e uma **senha
  nova de 6 dígitos a cada vez**.

Os dois estão na loja do Brisa (receitas em `loja/`).

## Como se usa

**Brisa VNC (cliente)**

1. Digite o endereço (`host` ou `host:porta`; sem porta, 5900) e a senha. O olho mostra a senha; ela **nunca é
   gravada**. Os últimos endereços ficam numa lista (sem senha) para tocar e conectar.
2. Na sessão:

| Gesto / botão | O que faz |
|---|---|
| tocar | clique |
| segurar | botão direito |
| arrastar (em *Ajustar*) | arrastar com o botão apertado |
| arrastar (em *1:1*) | mover a vista |
| *Ajustar* / *1:1* | a tela remota inteira cabe / tamanho real |
| ▲ ▼ | roda do mouse |
| ⌨ | teclado na tela; as teclas vão para o computador remoto |

**Brisa VNC Servidor**

- *Ligar* sobe o x11vnc na tela do tablet (porta 5900) com uma senha nova, mostrada na tela; *só ver* impede o
  controle. O serviço continua ligado com o app fechado, até tocar em *Desligar* (a senha temporária é apagada).

## Conteúdo

| Pasta | O quê |
|---|---|
| `cliente/` | `vnc.c` + `Makefile` (cliente) |
| `compartilhar/` | `vnc-servidor.c` + `Makefile` (servidor) |
| `loja/` | receitas e ícones da loja do Brisa |

## Compilar

Dentro do `brisa-os`, os pacotes são compilados pelo Buildroot (`scripts/03-build-linux.sh`). Fora dele, num Linux
com X11, libvncclient e cairo, com o cabeçalho `estacao.h` do [brisa-base](https://github.com/@DONO@/brisa-base):

```bash
make -C cliente ESTACAO=<caminho do brisa-base>
make -C compartilhar ESTACAO=<caminho do brisa-base>
```

O servidor precisa do `x11vnc` instalado.

@HARDWARE@

@AUTORES@

## Licença

GPL-3.0 ou posterior.
