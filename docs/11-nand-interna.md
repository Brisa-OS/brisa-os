# Sistema na memória interna (NAND) — plano e diário

Objetivo (autor, 28/11): rodar a estação da **memória interna do tablet**, sem depender do microSD e,
na versão final, sem o notebook (sem FEL). Ponto de partida: **BETA 0.3**.

## O chip
- **Hynix H27UBG8T2BTR**, NAND **MLC**, 32 Gb = **4 GB**, TSOP-48 (FLASH1); FLASH2 (BGA) não populado.
- Tecnologia de 26 nm: o kernel mainline **não faz read-retry** nela (o driver Hynix só faz para 1x nm).
- Controlador do A13: `allwinner,sun4i-a10-nand` (`&nfc` no `sun5i.dtsi`, pinos PC0–PC15, CS0 = PC4, RB0 = PC6).

## Estado do suporte (pesquisa de 28/11)
- **Linux:** desde o 5.8 existe o **modo SLC emulado** (`slc-mode` na partição do DTS). Grava só a página
  "de baixo" de cada par MLC: metade da capacidade (~2 GB), mas confiável. O UBI/UBIFS rodam por cima.
  O nosso kernel (6.12) tem.
- **Referência:** o C.H.I.P. (NextThing; SoC R8, derivado do A13) usava NAND MLC Hynix nesse esquema;
  há patches de modo SLC para o U-Boot (Hynix/Toshiba, 2021).
- **Boot pela NAND:** a ROM do A13 lê o SPL (boot0) num formato próprio (ECC "syndrome", randomizador,
  cópias redundantes). Já foi feito no A13 com imagens montadas à mão (`sunxi-nand-image-builder`, do
  sunxi-tools), mas **não há caminho pronto no U-Boot mainline para MLC**. É a parte mais difícil.

## Plano em fases

| Fase | O que | Risco | Estado |
|---|---|---|---|
| 1 | Driver `sunxi_nand` + MTD; NAND como uma partição **read-only** no DTS; conferir ID/ECC/blocos ruins | nenhum (o kernel recusa gravar; sem BBT na flash) | ⏳ build 28/11 |
| 2 | **Backup bruto** da NAND inteira (`nanddump --raw --oob`) para o NAS, com SHA256 | nenhum (leitura) | — |
| 3 | Apagar o Android; UBI em **modo SLC emulado**; sistema e dados na NAND; kernel ainda pelo FEL | médio (volta com o backup) | — |
| 4 | **Boot autônomo**: SPL no formato da ROM + U-Boot com NAND + kernel no UBI | alto (FEL pelo botão sempre recupera) | — |

**Regras:**
- Nenhuma gravação na NAND (fases 3–4) sem a confirmação explícita do autor.
- Backup bruto antes de tudo: não temos a imagem original deste tablet, só imagens Android genéricas de A13 (`firmwares/android/`).
- A ROM sempre entra em FEL (botão/USB), então um SPL ruim na NAND não "tijola" o tablet.

## Diário
- **28/11:** BETA 0.3 congelada. Pesquisa feita. Kernel sem MTD até então (`/proc/mtd` inexistente). Fase 1 implementada:
  - `linux.fragment`: MTD, RAW_NAND, NAND_SUNXI, OF_PARTS, UBI, UBIFS;
  - DTS: `&nfc` com a partição "nand-inteira" read-only;
  - defconfig: `BR2_PACKAGE_MTD` (mtd-utils).
- **28/11 — fase 1 OK (só leitura):**
  - O kernel detecta a NAND: Hynix (`0xad 0xd7`), 4096 MiB MLC, bloco 2 MiB, página 8 KiB, OOB 640 B, 2048 blocos.
  - **1566 blocos aparecem como "ruins"**, sempre em pares. Não é desgaste: o firmware Allwinner grava com
    randomizador (inclusive o byte de bloco bom do OOB).
  - A varredura em bruto da primeira e da última página de cada bloco deu:
    - 616 blocos aleatórios (Allwinner) e 993 de entropia média (dados/ECC do FTL);
    - 439 blocos apagados;
    - **nenhuma** marca de defeito de fábrica (OOB[0]=00 com página zerada): as ferramentas Allwinner já
      apagaram as originais.
- **Backup parcial** em `backups/nand-original/`: primeiros 128 MiB brutos (boot0/boot1/tabela), com SHA256.
  Não foi feita cópia completa: o conteúdo estava corrompido (o tablet entrava direto em FEL) e talvez nem
  fosse deste aparelho (autor).
- **Próximo — fase 3 (grava, precisa da confirmação do autor):**
  - O Linux não apaga blocos marcados como ruins ("attempt to erase a bad block"): o **scrub** tem que ser
    pelo **U-Boot** (`nand scrub.chip -y`). Um U-Boot com NAND também é necessário na fase 4.
  - Depois do scrub, as partições no DTS ficam assim:
    - reserva dos primeiros blocos para o boot (SPL/U-Boot, fase 4);
    - o resto como UBI com `slc-mode` (~2 GB úteis).
  - Por fim: `ubiformat` + volumes (rootfs/dados) e boot com `root=ubi0:...` (kernel ainda pelo FEL).
- **28/11 — U-Boot com NAND (sem gravar nada):**
  - `scripts/12-build-uboot-nand.sh` reproduz a variante em uso `dbg-384-mbus200-axi3`:
    - base q8_a13_tablet + v0 + MBUS 200;
    - MUSB **só gadget** (sem host) + console ACM, `BOOTDELAY=-1`;
    - patches 0001/0002.
    - **Mesmo tamanho e mesmos textos do binário em uso**: a config dele, que não estava registrada, agora
      está em `build/uboot-variantes/dbg-384-mbus200-axi3/uboot.config-reconstruida`.
  - **Incidente (corrigido):** o script com `NAND=0` usou o nome da variante em uso e sobrescreveu o binário.
    Ele foi restaurado da `releases/beta-0.3` (SHA256 confere com a beta-0.2) e o SPL foi extraído dele; o
    tablet nunca usou o binário errado. O script agora nunca usa esse nome.
  - Variante **`dbg-384-mbus200-axi3-nand`**:
    - `NAND_SUNXI`, `CMD_NAND`, `CMD_MTD`;
    - geometria 2 MiB / 8 KiB / 640 B;
    - patch **0003** (`sun5i-a13-q8-tablet-u-boot.dtsi`, que inclui o `sunxi-u-boot.dtsi` e habilita `&nfc`).
    - O build gera também **`sunxi-spl-with-ecc.bin`** (SPL no formato da ROM para NAND, peça da fase 4).
  - **Teste via FEL** (`UBOOT_PRE="nand info; nand bad"` no `04-fel-boot-linux.sh`):
    - NAND OK, ECC hw 40 bits/1024 B;
    - os mesmos 1566 blocos "ruins" (marca Allwinner);
    - o Linux subiu normalmente depois.
  - Armadilhas: kconfig sem valor trava o `make` (agora `< /dev/null`); `pkill -f` matou o próprio shell de novo.
- **28/11 — autorização do autor:** "pode apagar a nand inteira sim, refaça a tabela de partição dela, lembra que precisamos de SWAP". Swap: na NAND não (UBI não dá bloco gravável; mtdblock mataria a MLC) → zram + swap do SD quando presente.
- **28/11 — scrub feito** (U-Boot `nand scrub.chip -y`, autorizado): a NAND inteira apagou sem erro, **0 blocos ruins**.
- **28/11 — fase 3a (em build): dados na NAND, sistema ainda pelo FEL.**
  - **Partições no DTS:**
    - `spl` 0–8 MiB, `uboot` 8–16 MiB e `reserva` 16–32 MiB, todas read-only até a fase 4;
    - `ubi` 32 MiB–4 GiB com `slc-mode` (~2 GB úteis).
  - **`S05cartao` novo:**
    - anexa o UBI e, no 1º boot, cria os volumes `sistema` (512 MiB, para a 3b) e `dados` (o resto);
    - monta `ubi0:dados` em `/mnt/sd` (mesmo caminho dos apps);
    - cria o marcador `lost+found` (Loja/Arquivos/Configurações);
    - migra uma vez o conteúdo do SD;
    - com SD: swap do SD (prioridade 10) e dados do SD em `/mnt/cartao`;
    - sem NAND preparada: SD como antes.
  - **Swap:** zram de 192 MB (lz4, prioridade 100).
  - **Logs contínuos na RAM** quando os dados estão na NAND (sem sync a cada 2 s); o log de cada boot é salvo uma vez.
  - **Próximo — 3b:** raiz no volume `sistema` (boot pelo FEL sem initramfs, `root=ubi0:sistema`). O FEL com
    initramfs fica como modo de instalação/atualização.
- **28/11 — fase 3a no tablet:** as partições foram criadas e logo apagadas: o kernel exige esquema de pares (`master->pairing`) para `slc-mode` e o driver Hynix só define para o H27UCG8T2ETR (dist3). Pela família, o nosso (26 nm "BTR") usa o esquema documentado no `mtd.h` a partir do H27UCG8T2BTR-BC: (0,4), (1,5), (2,8) … (251,255). Patch `patches/linux/0001-mtd-hynix-pares-btr-slc-mode.patch` (mapeamento validado em Python: bijeção correta) + randomizador. Validar com escrita/leitura em massa e estatística do ECC antes de confiar. Swap: o `swapon` do BusyBox não tem `-p` (nenhum swap subiu) → corrigido. Os dados continuaram no SD (fallback funcionou).
- **28/11 — fase 3a FUNCIONANDO (dados na NAND):**
  - **Com o patch de pares:**
    - partições `spl`/`uboot`/`reserva`/`ubi` criadas;
    - UBI em modo SLC com 2032 MiB, PEB 1 MiB, LEB 1008 KiB, **0 PEBs ruins**;
    - volumes `sistema` (512 MiB) e `dados` (1,3 GB) criados no 1º boot;
    - `ubi0:dados` montado em `/mnt/sd`.
  - **Migração do SD feita** (17:13); o SD fica intacto em `/mnt/cartao`.
  - **Swap:** zram 192 MB (prio −2) + SD 512 MB (prio −3).
  - **Validação do esquema de pares:** 600 MB aleatórios gravados e relidos (com drop_caches):
    - **SHA256 idêntico, 0 falhas de ECC, 745 bits corrigidos** (~0,01 bit por página de 8 KiB; capacidade de 40 bits/KiB);
    - 0 erros de UBI/UBIFS.
    - Com o esquema errado haveria milhares de correções/falhas: **esquema BTR validado**.
  - **Velocidade:** 1,6 MB/s gravando (inclui o urandom) e 1,2 MB/s lendo (inclui o sha256): medir a NAND isolada depois.
- **Pendência descoberta:** o app de Wi-Fi guarda **uma rede só** (ao conectar no roteador do celular, a rede de casa
  sumiu do `wpa.conf`). Guardar várias redes (`network={}` múltiplos, prioridade).
- **Próximo — 3b:** raiz no volume `sistema`.
- **28/11 — fase 3b FUNCIONANDO (raiz na NAND):**
  - `scripts/13-instala-sistema-nand.sh`:
    - roda com o sistema na RAM (FEL normal);
    - esvazia o volume `sistema` (`ubiupdatevol -t`) e extrai o `rootfs.cpio` da imagem (78,7 MB, 1min21s);
    - grava `/etc/estacao-instalacao`.
  - **Boot:** `RAIZ=nand scripts/04-fel-boot-linux.sh 120` carrega só kernel + DTB
    (`boot-nand-raiz.cmd`: `ubi.mtd=ubi root=ubi0:sistema rootfstype=ubifs rw rootwait`).
  - **Resultado:**
    - raiz `ubi0:sistema` (UBIFS); envio pelo FEL em 13 s (antes ~1 min);
    - **RAM disponível 402 MB** (antes 328);
    - X com glamor, lançador, teclas, dados e swap OK.
  - **Atualizar o sistema:** boot normal pelo FEL (raiz na RAM) → `13-instala-sistema-nand.sh` → boot `RAIZ=nand`.
  - **Pendência:** `/etc/estacao-versao` ainda dizia "ALFA 0.7" → corrigido no overlay (próximo build).
- **Próximo — fase 4 (boot autônomo, grava SPL/U-Boot na NAND; precisa da confirmação do autor):**
  - gravar `sunxi-spl-with-ecc.bin` em `spl` (cópias redundantes) e `u-boot-dtb.img` em `uboot` (0x800000);
  - U-Boot com `bootcmd` que lê kernel+DTB do UBI (`ubi part ubi; ubifsmount ubi0:sistema; ubifsload ... /boot/zImage`);
  - o post-fakeroot tira o /boot da imagem: manter zImage+DTB no volume `sistema` (ou num volume `boot`);
  - **ressalva:** o U-Boot precisa entender o modo SLC (patches do C.H.I.P., 2021) ou ler o kernel de uma partição
    MTD fora do UBI.
- **28/11 — autorização do autor para a fase 4:** "pode seguir, grava tudo o que precisar, quero o tablet 100% independente do computador e do cartão SD".
- **28/11 — 🎉 FASE 4 FUNCIONANDO: boot autônomo pela NAND.**
  - **U-Boot de produção** `nand-boot-384-mbus200-axi3` (`BOOT=nand scripts/12-build-uboot-nand.sh`):
    - BOOTDELAY=3, sem gravar ambiente;
    - `bootcmd`: `nand read` do kernel (0x1000000, 7 MiB) e do DTB (0x1800000) → `bootz` com `root=ubi0:sistema`.
  - **Gravação pelo FEL** (`scripts/14-grava-boot-nand.sh`, via U-Boot dbg com NAND):
    - apaga só 0–32 MiB;
    - SPL bruto (24 páginas de 8 KiB + OOB) em 0x0 e 0x400000;
    - U-Boot em 0x800000, kernel em 0x1000000, DTB em 0x1800000;
    - **lê de volta e compara** (cmp.b: tudo igual).
  - **`reset` → ROM → SPL (NAND) → U-Boot (NAND) → kernel (NAND) → raiz ubi0:sistema**:
    - X, lançador e Wi-Fi OK;
    - `cmdline` com `loglevel=4` (o do bootcmd da NAND).
  - **Kernel e DTB são gravados pelo U-Boot** (sem randomizador): não regravar por Linux (que usa randomizador)
    sem adaptar.
  - **Pendentes:**
    - teste físico sem SD e sem USB (autor);
    - fluxo de desenvolvimento: o `reboot` agora cai na NAND, não no FEL (entrar em FEL interrompendo o U-Boot
      pelo console USB e `go 0xffff0020`);
    - DTS: renomear `reserva` → `kernel`;
    - atualização do sistema sem notebook (loja).
- **28/11 — boot sem cabo USB travava:** o U-Boot de produção tinha console USB (ACM); sem host, a escrita bloqueava. Corrigido no build (sem preboot/ACM; flag de FEL no AXP209 reg 0x04 = 0x46, conferido que o Linux grava). Tentativa de FEL com `go 0xffff0020` a partir do U-Boot com ACM **travou** o tablet (USB ocupado pelo U-Boot). Caminho de transição: interromper o U-Boot e apagar só as cópias do SPL (`APAGAR_SPL=1 scripts/entra-fel.sh`) → a ROM cai no FEL → regravar com `14-grava-boot-nand.sh`. Pedido novo do autor: app de Armazenamento (docs/08).
- **28/11 — ajustes da fase 4:**
  - **Boot sem cabo USB travava:** o U-Boot de produção tinha console USB (ACM) e, sem host, a escrita bloqueava.
    Removido (sem preboot/ACM, BOOTDELAY=1).
  - **"go 0xffff0020" trava o A13**, com ou sem caches (testado 2x: com o U-Boot ACM e com a flag do AXP209).
    Método da flag removido.
  - **FEL para desenvolvimento:** `entra-fel.sh` faz o Linux apagar a partição `spl` (agora gravável) e reiniciar →
    sem SPL a ROM cai no FEL. **Validado sem chave no SD:** entra-fel → FEL → 14 → reset → boot pela NAND.
  - **"Chave de FEL" no SD:** `fel-sdboot.sunxi` no setor 16 (antes da 1ª partição, que começa em 1 MiB); a ROM
    procura no SD antes da NAND. Usada uma vez; apagada pelo U-Boot (`APAGA_CHAVE_SD=1` no 14).
  - **SD do autor formatado pelo tablet** (pedido dele, tabela de partições mantida): ext2 (o mke2fs do BusyBox;
    montado pelo driver ext4), swap, ext2.
  - **DTS:** `spl` gravável; `reserva` → `kernel`. Armadilha: o DTB só foi regerado com `rsync` + `linux-rebuild`.
  - **Pendente:** o teste do autor sem cabo USB; BETA 0.4 em `releases/`.
- **28/11 — 🏷️ BETA 0.4 congelada** (`releases/beta-0.4/`). Teste do autor: boot sem cabo USB e sem SD OK.
- **29/11 — sistema A/B com seletor de boot (atualização pela rede):**
  - **Layout UBI:** `sistema` = seletor (16 MiB, BusyBox + `/sbin/init` em `board/ainol-novo7/seletor/init`),
    `sistema-a`/`sistema-b` (300 MiB) e `dados` (1,2 GiB).
  - **Reestruturação feita pelo `13`:** dados salvos em `backups/tablet/dados-antes-ab-20261128-2001.tar` e devolvidos.
  - **Por que seletor:** o UBI só renomeia volumes **não montados** (abre com exclusividade), então a troca de nomes
    com a raiz montada não funciona.
  - **1º boot pelo seletor → kernel panic** "Attempted to kill init! exitcode=0x7f00" (127 = comando não encontrado):
    depois do `pivot_root` o PATH aponta para o sistema novo, onde o `chroot` fica em `/usr/sbin`. Corrigido: usa
    `mnt/seletor/bin/busybox chroot`, e uma falha agora abre um shell de emergência em vez de panic.
  - **Recuperação:** chave de FEL no SD; testar o seletor pelo FEL (`RAIZ=nand`) antes de apagar a chave.
