# Kernel e DTB pela rede, com volta segura — estudo e plano (15/12/2026)

Objetivo do roadmap: atualizar **kernel + DTB sem cabo**, com volta automática. Hoje o kernel só muda pelo cabo
(FEL → `scripts/14`/`15`) e o `atualiza-sistema` recusa build com kernel diferente (`kernel=` do manifesto).

Este documento é **estudo + plano**. Nada foi gravado, compilado ou executado no tablet. O SSH foi usado só para
leitura (`/proc/mtd`, sysfs do MTD, `dmesg`, `ubinfo`, `/proc/device-tree`). Os rascunhos estão em
`docs/20-rascunhos/` (sufixo `.rascunho`, fora do `buildroot-ext`, não integrados).

## 1. Situação medida (15/12, só leitura)

| Item | Valor |
|---|---|
| MTD | `spl` 0–8 MiB (gravável, flags 0x400); `uboot` 8–16 MiB e `kernel` 16–32 MiB **somente leitura** no Linux; `ubi` 32 MiB–4 GiB em `slc-mode` (flags 0x4400), 2032 MiB, 0 PEBs ruins |
| Área `kernel` | zImage em 0x1000000 (3 blocos de 2 MiB, cheios), DTB em 0x1800000 (1 bloco); 0x1600000 e 0x1A00000–0x1FFFFFF livres |
| Kernel na NAND | `#3 SMP Sun Nov 29 18:52:07 -03 2026` (= `/etc/estacao-kernel` do build `20261215-1840`) |
| zImage atual | 6.270.440 bytes; o limite de 3 blocos é 6.291.456 → **sobram 20 KB** |
| U-Boot de produção | `bootcmd` fixo: `nand read` 7 MiB de 0x1000000 + DTB de 0x1800000 → `bootz`; sem ambiente gravável (`ENV_IS_IN_FAT`, no SD); watchdog **não** é armado (`WATCHDOG_AUTOSTART` desligado); tem `CMD_I2C`, `AXP209_POWER`, `HUSH`, `SETEXPR` |
| `.config` do kernel | `# CONFIG_KEXEC is not set` (`ARCH_SUPPORTS_KEXEC=y`, `PM_SLEEP_SMP=y`, `ATAGS=y`, `AUTO_ZRELADDR=y`), `KERNEL_GZIP`, `SUNXI_WATCHDOG=y`, `WATCHDOG_HANDLE_BOOT_ENABLED=y`, `WATCHDOG_OPEN_TIMEOUT=0` |
| Buildroot | `# BR2_PACKAGE_KEXEC is not set` |
| `vigia-boot` | uboot pior 5–6/40, kernel 6–7/40, 0 falhas (vários boots em 15/12) |
| DT que o U-Boot entrega | `/memory` = 0x40000000 + 0x1e000000 (480 MiB; o topo é o framebuffer simplefb em 0x5e000000), `/chosen/framebuffer-lcd0-tve0`, `serial-number`. O DTS próprio **não** tem `/memory` |

### Correção de uma premissa: o "randomizador Linux × U-Boot"
O CLAUDE.md (Fluxo, item 3) e o `docs/11` dizem que "o Linux grava com randomizador e o U-Boot, sem". Isso está
**desatualizado**:
- `docs/03` (07/12, noite) já registrou: "o Linux lê o que o U-Boot grava (ambos sem randomizador neste chip)"; o
  experimento do "bloco aberto" gravou o U-Boot **pelo Linux** em blocos livres da `spl` e leu de volta com ECC normal.
- O `vigia-boot` lê todo dia, pelo Linux, o U-Boot e o kernel gravados pelo U-Boot: pior página 5–7/40, 0 falhas.
  Se os dois lados embaralhassem de jeitos diferentes, daria falha de ECC em todas as páginas.
- No código, os dois drivers `sunxi_nand` têm o mesmo randomizador (mesmas tabelas de semente, ligado por
  `NAND_NEED_SCRAMBLING`). O U-Boot 2024.10 liga essa flag pela tabela de IDs completos (entrada
  "H27UBG8T2BTR-BC", `ad d7 94 da 74 c3`); o Linux, pela decodificação Hynix (tecnologia < 32 nm). Se os dois
  ligam ou os dois desligam depende do ID exato, mas **o resultado medido é que os formatos são compatíveis** no
  sentido U-Boot → Linux.
- **Não testado:** o sentido Linux → U-Boot (o U-Boot lendo o que o Linux gravou). É o teste B1 abaixo, se um dia
  a alternativa (b) for adiante. Para a alternativa recomendada (c) ele não é necessário.

Sugestão: corrigir a frase do CLAUDE.md quando o Alan aprovar este estudo (não alterei aqui).

## 2. Alternativas

### (a) Kernel + DTB em volumes UBI (`kernel-a`/`kernel-b`) e (d) `ubifsload` de arquivo no UBIFS
Mesmo obstáculo nas duas: **o U-Boot 2024.10 não tem a emulação SLC** (`grep` por `SLC_ON_MLC`/`pairing` em
`drivers/mtd` e `include/linux/mtd` do U-Boot: nada). O UBI desta NAND só existe lido página "de baixo" de cada par
MLC, com o esquema BTR do nosso `patches/linux/0001`.

Para o U-Boot ler seria preciso portar:
1. a emulação SLC do mtdcore/mtdpart do Linux (5.8+) e o `mtd_pairing_scheme`;
2. o nosso esquema de pares BTR;
3. a ligação com o `ubi part`/`ubifsmount` do U-Boot (e conferir que o UBI do U-Boot entende a geometria
   PEB 1 MiB / LEB 1008 KiB das partições SLC).

Riscos:
- **o UBI do U-Boot grava ao anexar** (contadores de apagamento, correção de PEBs "corrompidos", nivelamento): um
  bug aqui corrompe os volumes do Linux (sistema e **dados**);
- o anexo varre 2032 PEBs sem fastmap: segundos a mais em todo boot;
- versões diferentes de UBI/UBIFS no U-Boot e no Linux;
- cada iteração é uma gravação do U-Boot pelo cabo; um U-Boot que não sobe só volta pelo FEL, e o FEL hoje depende
  da chave no microSD (slot com mau contato, detecção presa desde 12/12) ou do Linux apagando a `spl`, que não
  roda se o U-Boot não sobe.

Esforço alto (dias de porte + validação), risco alto, ganho igual ao de (c). Variante (d) usando `ubi`/`ubifsload`
num volume pequeno "boot" tem o mesmo problema. **Descartadas.**

### (b) Duas áreas MTD de kernel (A/B) fora do UBI, gravadas pelo Linux
Tecnicamente viável (formatos compatíveis, ver 1), mas pede bastante coisa:
- **Espaço:** a partição `kernel` tem 16 MiB = 8 blocos. Dois lados de (3 blocos de kernel + 1 de DTB) ocupam
  exatamente os 16 MiB, com o kernel limitado a 6 MiB (hoje ele tem 5,98 MiB). Ampliar exigiria mexer no início do
  UBI (reformatar = apagar sistema e dados) ou usar os blocos livres das partições `uboot`/`spl` (gambiarra).
- **U-Boot novo** (pelo cabo): `bootcmd` que escolhe A/B **e** conta tentativas. Não há ambiente gravável; contar na
  NAND seria gravar uma página por boot (bloco MLC aberto = página fraca, a lição 33). O lugar certo seria o buffer
  de dados do AXP209 (registros 0x04–0x0F, preservados enquanto houver bateria; o reg 0x04 já é usado pelo
  `modo-carga`), com `i2c md/mw` no `bootcmd`. Lógica nova no U-Boot = toda falha dela é tablet no FEL.
- **DTB novo** (pelo cabo) com a partição `kernel` gravável.
- **Gravação pelo Linux:** `flash_erase` + `nandwrite` com a imagem completada até o fim dos blocos (como o `14`). A
  queda de energia no meio só estraga o lado inativo; o risco real é **gravar no lado errado/offset errado** (o
  boot da NAND inteira passa a ser gravável pelo Linux).
- **Contagem de bits corrigidos:** igual à de hoje se os blocos forem gravados cheios; o `vigia-boot` passaria a
  ler os dois lados.

Esforço médio-alto, dois componentes críticos novos (U-Boot e DTB), risco médio-alto. Fica como **plano B**, e o
aprendizado (Linux grava no formato do U-Boot) serve para uma ideia futura: o "refresco" periódico do U-Boot/K0 pelo
próprio Linux.

### (c) kexec: kernel "K0" fixo na NAND, kernel de cada sistema dentro do sistema — **RECOMENDADA**
- **A ideia:**
  - o U-Boot e o `bootcmd` **não mudam**;
  - o kernel da NAND vira o "K0": o mesmo kernel de hoje **mais `CONFIG_KEXEC`**, gravado pelo cabo **uma última
    vez**;
  - cada sistema A/B leva o próprio kernel em `/boot/zImage` + `/boot/<dtb>` (os volumes têm 300 MiB; +6,3 MB).
- **O boot:** o seletor (que já é o `/sbin/init` do K0) escolhe o lado como hoje, compara `/etc/estacao-kernel` do
  lado com o K0 e:
  - **igual:** `pivot_root` direto (boot idêntico ao de hoje, zero custo);
  - **diferente:** `kexec -l` do kernel do lado, com cmdline + `brisa.kx=<lado>`, arma o watchdog e `kexec -e`. O
    kernel novo monta `ubi0:sistema` de novo; o seletor vê `brisa.kx` e só faz o `pivot_root` (sem contar de novo,
    sem kexec de novo).
- **Atualização pela rede:** o `atualiza-sistema` baixa o cpio **e** o zImage/DTB (SHA256 no manifesto) para o lado
  inativo. Kernel e módulos (`/lib/modules`) andam juntos, sempre coerentes.
- **Volta automática:** a mesma de hoje (`/pendente` + 3 tentativas). Agora ela vale também para o kernel: o lado
  antigo tem o kernel antigo, já provado.

Por que é o caminho mais seguro:
- **Nada novo no boot da NAND além de um kernel com uma opção a mais.** A área crítica (SPL/U-Boot/K0) continua só
  pelo cabo, gravada pelo `14` já validado, e quase nunca mais precisa mudar.
- O kernel novo nunca vai para a área de boot: um kernel ruim fica dentro do sistema e é descartado pela volta.
- Testável quase todo **sem gravar a NAND**: K0 pelo FEL (RAM ou `RAIZ=nand`).
- Fácil de desligar: sem `/bin/kexec` no seletor ou sem `/boot/zImage` no sistema, o seletor faz exatamente o de hoje.

Questões técnicas avaliadas:

| Ponto | Avaliação |
|---|---|
| kexec em ARMv7/A13 | `ARCH_SUPPORTS_KEXEC=y`; o `KEXEC` exige `!SMP \|\| PM_SLEEP_SMP` (temos `PM_SLEEP_SMP=y`; o A13 tem 1 núcleo, nada de CPUs secundárias para parar). O Cortex-A8 desliga MMU/caches no `soft_restart` sem problema conhecido. O kexec é usado em sunxi (A10/A20) com kernels mainline. **A confirmar no T1** |
| DTB | O `kexec-tools` (ARM) aceita `--dtb=`, põe o cmdline em `/chosen` e acha a RAM pelo `/proc/iomem`. **Mas o DTB do arquivo não tem as correções do U-Boot:** `/memory` (480 MiB), simplefb e `serial-number`. Solução: pôr `/memory` no DTS com o mesmo valor que o U-Boot passa (`dts-memoria.diff.rascunho`; o U-Boot sobrescreve no boot normal). Sem o simplefb, a tela fica parada uns segundos até o `sun4i-drm` assumir (aceitável) |
| Watchdog através do kexec | O `sunxi_wdt` chama `watchdog_stop_on_reboot()`, e o `kexec -e` passa pelo notifier de reboot → **o watchdog seria desligado**. Correção sem mexer no código: `watchdog.stop_on_reboot=0` no cmdline embutido (`CONFIG_CMDLINE` + `CONFIG_CMDLINE_EXTEND`, porque o cmdline do U-Boot é fixo). O `sunxi_wdt` não tem `.shutdown`. O seletor abre `/dev/watchdog` sem o "V" logo antes do `kexec -e` (16 s, o máximo do sun5i). O kernel novo, ao sondar o `sunxi_wdt`, vê o watchdog ligado (`WDOG_HW_RUNNING`) e o alimenta sozinho até o `S04watchdog` abrir o dispositivo |
| Travamento depois do kernel | `watchdog.open_timeout=180`: se o userspace não abrir o watchdog em 3 min, reset. `panic=10` cobre o pânico. Cada reset volta pelo K0 e conta como tentativa |
| Tempo do watchdog | Entre o `kexec -e` e a sonda do `sunxi_wdt` no kernel novo há descompressão (+1–2 s com XZ) e o início do kernel: cabe em 16 s, mas **medir no T1**. Se não couber, o seletor pode adiar o armamento (só arma para lado `pendente`) |
| Tamanho do K0 | 20 KB de folga em 3 blocos. O `14` recusa kernel de 4 blocos (o `bootcmd` lê 0x700000 e o DTB fica em 0x1800000). O `KEXEC` deve somar poucos KB: medir. Se estourar, `CONFIG_KERNEL_XZ` (~25–30% menor), que vale também para os kernels dos sistemas |
| Dispositivos vivos no kexec | O kexec acontece no seletor, antes de qualquer serviço: Wi-Fi (módulo) não carregado, X parado. Ficam o DRM/fbcon (só leitura do framebuffer), o MUSB gadget (console ttyGS0) e o EHCI (com `.shutdown`). Risco baixo; T1 mede |
| Módulos | Cada sistema leva os módulos do próprio kernel. Se o kexec falhar e o sistema subir no K0, os módulos não batem (sem Wi-Fi). O rascunho do seletor prefere então o **outro lado**, se ele rodar no próprio K0 |
| Tempo de boot | Lado com kernel = K0: igual a hoje. Kernel diferente: +~4–8 s (ler 6 MB do UBIFS, 2º boot do kernel, 2º anexo do UBI ~2,5 s). Medir |
| Seletor | Continua sendo ponto único (como hoje). Mudança só em shell, com o caminho antigo intacto se faltar algo. Testado primeiro pelo FEL com a chave no SD, como em 29/11. Precisa do `kexec` estático (ou com as libs já copiadas: `libc`, `ld-linux`) no volume `sistema` (16 MiB: sobra) |
| Área de boot degradando | Igual a hoje (`vigia-boot`). Com (c) a área de boot quase nunca mais é regravada, então a manutenção pelo cabo continua sendo o único caso de cabo |

## 3. Recomendação: (c) kexec

O plano, em passos:

| # | Passo | Grava NAND? | Precisa do Alan |
|---|---|---|---|
| 1 | Integrar `linux-kexec.fragment` (KEXEC, cmdline embutido, talvez XZ), `BR2_PACKAGE_KEXEC` (estático, sem zlib) e `/memory` no DTS. Build (`03`) → kernel "#4". Conferir: `CONFIG_*` no `.config`, `dtc -I dtb` com `/memory`, tamanho do zImage ≤ 6 MiB (3 blocos) | não | aprovar o plano |
| 2 | **T1 (RAM):** FEL → `04` (sistema na RAM, kernel #4) → `kexec -l` do mesmo #4 com `--initrd` e `--dtb` → `kexec -e`. Medir: volta do SSH, `Memory:` 480 MiB, DRM, NAND/UBI, tempo total | **não** | entrar em FEL e confirmar o reinício |
| 3 | **T1b (watchdog):** kexec num kernel que trava cedo (DTB sem `/memory`), com o watchdog aberto antes. Esperado: reset em ≤ 16 s → ROM → FEL (chave no SD). Prova que o watchdog atravessa o kexec | **não** | chave de FEL no SD; reinícios |
| 4 | **T2 (seletor pelo FEL):** `SO_SELETOR=1 scripts/13` com o seletor-rascunho + `kexec` + `kexec-ok`; `sistema-b` com um build que leva **kernel #3** em `/boot` (o antigo); `ativo=b`, `pendente=0`. Boot `RAIZ=nand scripts/04` (kernel #4 pelo cabo, NAND do boot intocada) → o seletor faz kexec #4→#3 → `brisa.kx=b` → `S99zconfirma` apaga o `pendente`. Depois `atualiza-sistema voltar` → `a` sem kexec | só UBI (`sistema`, `sistema-b`), reversível | **confirmação** (regrava o seletor) + chave no SD |
| 5 | **T3 (volta automática):** `sistema-b` com zImage quebrado (truncado → `kexec -l` recusa; e DTB sem `/memory` → trava depois do kexec). 4 boots `RAIZ=nand` seguidos (cada reset cai no FEL por causa da chave; o `04` reenvia) → no 4º o seletor volta para `a` sozinho | só UBI | idem |
| 6 | **Gravar o K0 (#4) na NAND:** `scripts/15` (ou `13` + `14`) com o kernel #4 — a **última gravação de kernel pelo cabo**. `CONFERE=1` antes e depois; `vigia-boot` nos dias seguintes | **sim** (área de boot) | **cabo + confirmação explícita** |
| 7 | Integrar `16` (zImage/DTB + SHA256 no manifesto) e `atualiza-sistema` (aceita kernel novo se o seletor tiver `kexec-ok`) — ver `atualiza-sistema-kernel.diff.rascunho`. Publicar um build com kernel #5 (mudança inócua) → `scripts/18` → kexec #4→#5 → confirmação → `voltar` → #4 sem kexec | só UBI (fluxo normal da rede) | aviso para testar (item 6 do Fluxo já autoriza o `18`) |
| 8 | Documentar (CLAUDE.md: Fluxo item 3, Armadilhas "Kernel/DTB só pelo U-Boot" corrigida; `docs/11`, `docs/03`, `docs/08`) | — | — |

Ordem obrigatória: **2 → 3 → 4 → 5 antes do 6.** Se o T1 ou o T1b falharem (kexec instável no A13 ou watchdog que
não atravessa), parar e reavaliar; nada terá sido gravado na área de boot.

### Volta automática, por camada
| Falha do kernel novo | O que acontece |
|---|---|
| `kexec -l` recusa (arquivo ruim) | O seletor segue sem kexec: prefere o outro lado se ele roda no K0; senão sobe no K0, degradado. O `pendente` continua → `S99zconfirma` apaga ao fim do boot (ponto a decidir: talvez **não** confirmar boot degradado — ver Pendências) |
| Trava na descompressão/início (antes do `sunxi_wdt`) | Watchdog armado pelo seletor (16 s) → reset → U-Boot → K0 → seletor conta +1 |
| Trava depois do `sunxi_wdt` e antes do `S04watchdog` | O núcleo alimenta o watchdog até o `open_timeout=180` → reset → +1 |
| Pânico | `panic=10` → reset → +1 (e o watchdog, se o pânico for antes) |
| Userspace sobe mas não chega ao `S99zconfirma` | O `watchdog` do BusyBox continua alimentando; o usuário segura o Power → +1 (como hoje) |
| 4ª tentativa | O seletor volta para o outro lado (kernel antigo) e apaga o `pendente` |
| Sobe e "funciona", mas o Wi-Fi não | Sem volta automática (como hoje com o sistema): Configurações → Atualizações → Voltar, local |

### O que pode "matar" o tablet (exigir FEL/cabo) neste plano
- **Passo 6** (gravar o K0): é a mesma operação de hoje com o `14`, com conferência. Um K0 ruim = FEL.
- **Seletor com erro de sintaxe/lógica** (passos 4/7): o sistema não sobe em nenhum lado. Mitigação: testado pelo
  FEL com a chave no SD antes; o seletor velho abre shell de emergência em vez de pânico; mudança pequena.
- **K0 + watchdog em laço:** se o kexec travar *sempre*, os 3 retries + volta resolvem, desde que o outro lado suba.
  Se os dois lados tiverem kernel diferente do K0 e o kexec estiver quebrado, o seletor ainda sobe no K0 (degradado,
  sem Wi-Fi provavelmente), mas sobe: não é tijolo, e o console USB (ttyGS0) responde.
- **Área de boot degradando** (independente deste plano): `vigia-boot` avisa; manutenção pelo cabo.

Nada no plano mexe no U-Boot, no SPL ou no layout do UBI.

## 4. O que exige o cabo e a confirmação do Alan
- **Cabo + confirmação:** passo 6 (gravar o K0 com KEXEC, uma vez). Depois, só manutenção da área de boot (se o
  `vigia-boot` avisar) ou um K0 novo (raro: só se o próprio kexec precisar de correção).
- **Confirmação (sem gravar a área de boot):**
  - reinícios para os testes T1–T3;
  - regravar o seletor (volume UBI `sistema`) no T2 e no passo 7;
  - entrar em FEL;
  - colocar e tirar a chave de FEL no SD (etapa física).
- **Sem pedir (regra 6 do Fluxo):** depois de integrado e aprovado, cada build publicado (com ou sem kernel novo)
  segue pelo `scripts/18`.

## 5. Pendências e pontos a decidir
1. **Boot degradado** (kexec falhou, sistema no K0): o `S99zconfirma` deve confirmar? Proposta: o seletor grava
   `/degradado` e o `S99zconfirma` não apaga o `pendente` nesse caso, para a volta acontecer.
2. Kernel **XZ** (tamanho/tempo): medir no passo 1.
3. `kexec-tools` estático no Buildroot (`BR2_STATIC_LIBS` não é global aqui): talvez compilar só ele estático
   (`KEXEC_CONF_ENV += LDFLAGS=-static`) ou copiar as libs para o seletor (já há `libc`/`ld-linux` lá).
4. `/kexec.log` no seletor cresce sem limite (rascunho): limitar a N linhas ou só gravar na falha.
5. `etc/estacao-kernel` tem de bater exatamente com a versão dentro do zImage: conferência no `16`.
6. Ideia futura (de b): refresco da área de boot pelo próprio Linux, depois do teste B1 (U-Boot lê o que o Linux
   grava, num bloco livre da `spl`).

## 6. Rascunhos (`docs/20-rascunhos/`, não integrados, não executáveis)
| Arquivo | Para |
|---|---|
| `seletor-init-kexec.rascunho` | novo `board/ainol-novo7/seletor/init` (kexec + `brisa.kx` + watchdog + volta) |
| `linux-kexec.fragment.rascunho` | acréscimos ao `linux.fragment` e ao defconfig |
| `dts-memoria.diff.rascunho` | nó `/memory` no DTS |
| `atualiza-sistema-kernel.diff.rascunho` | mudanças no `16`, no `atualiza-sistema` e no `13` |
| `21-teste-kexec.sh.rascunho` | roteiro dos testes T1–T3 (FEL/RAM, sem gravar a área de boot) |

## 7. Implementação (19/12/2026) — alternativa (c), sem cabo

Pedido do Alan (19/12): "A5 acho que é o mais prioritário, assim você consegue enviar os kernels sem o cabo e sem a
minha ajuda". O passo 6 do plano (K0 com `CONFIG_KEXEC` na NAND) **já foi feito em 15/12** junto com o kernel do
VPU (`#1 SMP Tue Dec 15 21:51:46 -03 2026`, XZ 4,4 MB, cmdline embutido `watchdog.stop_on_reboot=0
watchdog.open_timeout=180 panic=10`; conferido no tablet: `/sys/kernel/kexec_loaded` existe). Então **nada mais precisa
do cabo**: o resto está no volume UBI `sistema` (seletor) e nos volumes `sistema-a/b`.

Mudanças em relação aos rascunhos:
- **O kexec vem do sistema, não do seletor.** O volume `sistema` tem 1,9 MiB úteis e só 76 KB livres (medido 19/12):
  não cabe um kexec estático. O seletor monta o lado escolhido em `/novo`, monta `proc`/`sys` dentro dele e roda
  `chroot /novo /usr/sbin/kexec -l /boot/zImage --dtb=/boot/sun5i-a13-ainol-novo7.dtb --command-line="<cmdline atual> brisa.kx=<lado>"`.
  Vantagem: o kexec anda junto com o kernel/sistema (sempre coerente).
- **DTB:** com `--dtb` o kexec-tools (ARM) não acrescenta `/memory`: o DTS ganhou `memory@40000000` (480 MiB, igual ao
  U-Boot; no boot normal o U-Boot sobrescreve). Sem DTB no sistema, o kexec usa o `/sys/firmware/fdt` do boot atual.
- **Boot degradado não confirma** (pendência 1): se o kexec falha e o sistema sobe no K0, o seletor grava `/degradado`
  e o `S99zconfirma` não apaga o `/pendente` → a volta automática acontece.
- `/kexec.log` limitado a ~20 linhas.

| Arquivo | Mudança |
|---|---|
| `buildroot-ext/board/ainol-novo7/seletor/init` | kexec (1ª passada) + `brisa.kx` (2ª passada) + watchdog armado + `/degradado`; sem `/boot/zImage` ou kernel igual = caminho antigo |
| `buildroot-ext/board/ainol-novo7/rootfs_overlay/etc/init.d/S99zconfirma` | não confirma boot degradado |
| `buildroot-ext/board/ainol-novo7/rootfs_overlay/usr/bin/atualiza-sistema` | `verificar` aceita kernel novo com `$S/kexec-ok`; `instalar` baixa zImage/DTB (SHA256) para `/boot` do lado novo e confere (`usr/sbin/kexec`, `etc/estacao-kernel`); **`atualiza-sistema seletor`** instala o seletor que veio no sistema (`sh -n`, guarda `sbin/init.anterior`, troca com `mv`, grava `kexec-ok`); `estado` mostra o kernel |
| `buildroot-ext/board/ainol-novo7/post-build.sh` | instala o seletor na imagem em `/usr/lib/estacao/seletor-init` |
| `buildroot-ext/board/ainol-novo7/sun5i-a13-ainol-novo7.dts` | nó `/memory` |
| `buildroot-ext/configs/ainol_novo7_defconfig` | `BR2_PACKAGE_KEXEC=y` (com liblzma, sem zlib) |
| `scripts/03-build-linux.sh` | DTS mudou → compila **só o DTB** no kernel já construído (não religa o vmlinux; a versão do kernel não muda) |
| `scripts/16-publica-sistema.sh` | publica `zImage-<build>` e `dtb-<build>` com SHA256 no manifesto; confere que o `vmlinux` do build é o `kernel=` do manifesto e que o zImage é o do build |
| `scripts/13-instala-sistema-nand.sh` | copia zImage/DTB para `sistema-a/boot`; grava `kexec-ok` |

### Como fica o fluxo
1. Este build (kernel = K0) vai pela rede normalmente (`scripts/18`): o sistema novo traz o kexec, o seletor novo em
   `/usr/lib/estacao/seletor-init` e o `atualiza-sistema` novo. Nada muda no boot ainda.
2. **Passo único a autorizar (sem cabo):** no tablet, `atualiza-sistema seletor` (grava o `/sbin/init` do volume UBI
   `sistema`). Com kernel igual ao K0 o seletor novo faz exatamente o mesmo de antes; confere-se com um reinício.
3. **T1 (sem cabo):** publicar um build com kernel novo (#2, mudança inócua) → `scripts/18` → o seletor faz kexec
   K0 → #2 → `brisa.kx` → confirma. Conferir: `cat /proc/sys/kernel/version` (#2), `/mnt/seletor/kexec.log`,
   `dmesg | grep seletor`, Wi-Fi, tela, VPU.
4. **T3 (volta):** `atualiza-sistema voltar` → o lado antigo (kernel = K0) sobe sem kexec.
5. Daí em diante: kernel novo = build normal + `16` + `18`, sem cabo.

### Segurança
- Se o seletor novo tiver erro, nenhum sistema sobe: a volta é pelo FEL (chave de FEL no SD + `SO_SELETOR=1 scripts/13`
  com o `sbin/init.anterior`). Mitigação: `sh -n` antes de trocar; o seletor só difere do antigo no bloco do kexec,
  que não roda enquanto o kernel do sistema for igual ao K0.
- Kernel novo ruim: watchdog (16 s) / `open_timeout=180` / `panic=10` → reset → K0 → +1 tentativa → depois de 3, volta
  ao lado antigo. Boot degradado (kexec falhou) também não confirma.
- A área de boot da NAND (SPL/U-Boot/K0) não é tocada.
