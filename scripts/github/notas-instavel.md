<p align="center"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/banner.png" alt="Brisa OS" width="100%"></p>

## 🧪 Brisa — versão instável · build `@BUILD@`

O build **mais novo** do Brisa OS, publicado em **@DATA@** e trocado a cada build. Para o dia a dia, prefira a
**versão estável** (*Latest*). O que mudou: [`CHANGELOG.md`](https://github.com/Brisa-OS/brisa-os/blob/main/CHANGELOG.md).

> **Hardware:** tablet **Ainol Novo 7 Rainbow** — Allwinner A13 (Cortex-A8, Mali-400), 512 MB de RAM, NAND de 4 GB,
> tela 800×480. Não serve para outros aparelhos sem adaptação ([compatibilidade](https://github.com/Brisa-OS/brisa-os/blob/main/docs/15-compatibilidade.md)).

### Destaques

| | |
|---|---|
| 🧩 **4 interfaces** | Completa, Clássica, Sob Medida e Retrô, escolhidas na tela de entrada |
| 🌐 **Navegador Brisa** | Firefox completo no servidor de casa, mostrado como página que rola |
| 🔁 **Kernel pela rede** | troca por `kexec`, sem cabo, com volta automática |
| 🛍️ **Loja** | 100+ apps: Tempo, Notícias, Livros, Senhas (KeePass), Brisa Impérios… |

### Arquivos

| Arquivo | Para quê |
|---|---|
| `zImage`, `sun5i-a13-ainol-novo7.dtb`, `rootfs.cpio.uboot` | kernel, device tree e sistema |
| `boot-fel.scr`, `u-boot-sunxi-with-spl.bin`, `sunxi-spl.bin` | boot pela USB (modo FEL) |
| `SHA256SUMS` | conferência (`sha256sum -c SHA256SUMS`) |

**Testar sem gravar nada:** tablet em modo FEL e `scripts/04-fel-boot-linux.sh 5`. Passo a passo completo no
[README](https://github.com/Brisa-OS/brisa-os#instalação-passo-a-passo). A imagem pública vem **sem** chave SSH.

<details>
<summary>🇺🇸 English</summary>

**Unstable** Brisa OS build `@BUILD@` (published @DATA@), replaced on every build. For daily use prefer the
**stable** release (*Latest*). Changes: [`CHANGELOG.en.md`](https://github.com/Brisa-OS/brisa-os/blob/main/CHANGELOG.en.md).
For the **Ainol Novo 7 Rainbow** (Allwinner A13, 512 MB RAM, 800×480) only. Boot from RAM without flashing:
FEL mode + `scripts/04-fel-boot-linux.sh 5` ([step-by-step](https://github.com/Brisa-OS/brisa-os/blob/main/README.en.md#step-by-step-install)).
The public image ships **without** an SSH key.

</details>
