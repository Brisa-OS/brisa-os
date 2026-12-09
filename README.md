# Brisa OS

Sistema Linux leve, feito para toque, para o tablet **Ainol Novo 7 Rainbow** (Allwinner A13, Cortex-A8, 512 MB de
RAM, NAND de 4 GB, tela de 800×480). A ideia é um "PDA moderno": tarefas básicas no próprio tablet (arquivos,
música, vídeo, calendário, jogos leves, terminal, SSH, área remota) e o processamento pesado num servidor de casa.

- **Base:** Buildroot 2024.02, kernel 6.12, Xorg + Matchbox, GPU Mali-400 pelo Mesa/lima.
- **Roda inteiro da RAM** (~33 MB), com o sistema na NAND interna (UBI em modo SLC) e **atualização A/B pela rede**,
  com volta automática se a versão nova não subir.
- **Interface própria** em C + cairo, pensada para o dedo: tela inicial, menu iniciar por categorias, painel rápido,
  configurações, loja de aplicativos, teclado virtual adaptado.
- **Loja de aplicativos:** os apps são compilados junto com o sistema, mas ficam fora da imagem e são instalados
  sob demanda. Veja o [brisa-loja](https://github.com/themaxalan-dot/brisa-loja).

## Hardware

O Brisa OS foi feito para **um aparelho específico**. Em outro hardware não funciona sem adaptação (DTS, U-Boot,
drivers e calibração do touch são deste tablet).

| Item | Peça |
|---|---|
| Tablet | **Ainol Novo 7 Rainbow** (7"), placa-mãe genérica **SC3076N_V02** (revisão V02, 2012; usada por várias marcas) |
| SoC | **Allwinner A13** (sun5i): 1 núcleo **ARM Cortex-A8** a 1 GHz, GPU **Mali-400 MP1** (Mesa/lima) |
| PMIC | X-Powers **AXP209** |
| RAM | **512 MB** DDR3 (2× SK Hynix H5TQ2G83EFR, barramento de 16 bits) |
| Armazenamento | NAND **Hynix H27UBG8T2BTR** de 4 GB (MLC, usada em modo SLC = ~2 GB) + microSD |
| Tela | LCD RGB de 7", **800×480**, backlight de LEDs |
| Touch | capacitivo, sensor LT70020A1 com controlador **Silead GSL1680** (I2C) |
| Wi-Fi | **Realtek RTL8188EUS** (USB, 802.11n; trocado pelo autor, driver `rtl8xxxu`). Original: MediaTek MT7601U |
| Bateria | 3,7 V, 2300 mAh |
| Botões | Liga, Volume −/+, Home (LRADC) |
| Conectores | micro-USB OTG (também usado no modo FEL para gravação), microSD, carregador DC, fone |

Detalhes, fotos da placa e o diário da engenharia reversa: [`docs/01-hardware.md`](https://github.com/themaxalan-dot/brisa-os/blob/main/docs/01-hardware.md).

## Versões

Na página [Releases](https://github.com/themaxalan-dot/brisa-os/releases) ficam sempre duas:

| Versão | O que é |
|---|---|
| **Estável** (marcada como *Latest*) | a última versão aprovada depois de dias de uso |
| **Instável** (`instavel`, pré-lançamento) | o build mais recente; substituída a cada build publicado |

## Programas do Brisa

Cada programa nosso também tem repositório próprio (cópia sincronizada daqui):

| Programa | Repositório | | Programa | Repositório |
|---|---|---|---|---|
| Brisa Base (biblioteca comum) | `brisa-base` | | Brisa Relógio | `brisa-relogio` |
| Brisa Início (tela inicial) | `brisa-inicio` | | Brisa Controle (jogos) | `brisa-controle` |
| Brisa Menu | `brisa-menu` | | Brisa Ponte (área remota) | `brisa-ponte` |
| Brisa Alternador | `brisa-alternador` | | Brisa Painel | `brisa-painel` |
| Brisa Configurações | `brisa-configuracoes` | | Brisa VPN | `brisa-vpn` |
| Brisa Loja | `brisa-loja` | | Brisa Wi-Fi | `brisa-wifi` |
| Brisa Arquivos | `brisa-arquivos` | | Brisa Sobre | `brisa-sobre` |
| Brisa Armazenamento | `brisa-armazenamento` | | Brisa Captura | `brisa-captura` |
| Brisa Galeria | `brisa-galeria` | | Brisa Copiar e Colar | `brisa-copiar-colar` |
| Brisa Música | `brisa-musica` | | Brisa Botões | `brisa-botoes` |
| Brisa Vídeos | `brisa-videos` | | Brisa Energia | `brisa-energia` |
| Brisa Calculadora | `brisa-calculadora` | | Brisa Toque | `brisa-toque` |
| Brisa Calendário | `brisa-calendario` | | Brisa Teclado | `brisa-teclado` |

## Organização

| Pasta | O que é |
|---|---|
| `buildroot-ext/` | BR2_EXTERNAL: DTS da placa, defconfig, overlay, seletor de boot A/B, pacotes próprios, receitas da loja |
| `scripts/` | build (`03`), boot pelo FEL (`04`), gravação na NAND (`12`–`15`), publicação (`16`, `17`), `loja.py` |
| `patches/` | patches do U-Boot e do kernel (inclui o modo SLC da NAND Hynix) |
| `docs/` | o diário completo do projeto, em português: hardware, decisões, testes, lições aprendidas |
| `CLAUDE.md` | instruções e estado do projeto (o desenvolvimento é feito com o Claude Code) |

Comece por `docs/09-estado-do-projeto.md` (visão geral) e `docs/01-hardware.md`.

## Compilar

```bash
# Buildroot 2024.02 num disco local (não em rede: o Buildroot usa links simbólicos)
scripts/03-build-linux.sh          # imagem + pacotes da loja em ~/build/ainol-a13/br-out-weston
scripts/04-fel-boot-linux.sh 5     # testa pela RAM, com o tablet em modo FEL (USB)
```

Gravar na NAND (`scripts/13`, `14`, `15`) **apaga o sistema original do tablet**: leia `docs/11-nand-interna.md` antes.

## Autores

Criado em parceria por **Alan Grossi** e **Claude** (Anthropic), em 2026: o Alan define o produto, monta e testa o
hardware e aprova cada versão; o Claude, pelo Claude Code, escreve o código, os scripts de build e a documentação.
Os commits levam os dois nomes.

## Licença

GPL-2.0 (como o Buildroot e o kernel). Os programas do Brisa (`buildroot-ext/package/*` nossos) são GPL-3.0, e o
teclado (patches do svkbd) é MIT, como o original. Pacotes de terceiros mantêm as licenças deles.
