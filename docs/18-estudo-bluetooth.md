# Estudo: Bluetooth no Brisa OS (15/12/2026)

> **Situação (15/12): CANCELADO por enquanto (decisão do Alan).** O estudo fica guardado para retomar no futuro; nada foi implementado nem comprado.

Pedido do Alan (08/12 e 12/12): estudar o Bluetooth. Só estudo: nada foi implementado, compilado ou publicado. No
tablet foram rodados só comandos de leitura por SSH. No notebook, o Kconfig foi resolvido numa cópia do `.config` em
`/tmp` (só `conf --olddefconfig`, sem compilar).

**Resumo:** o tablet **não tem Bluetooth**. Dá para ter Bluetooth completo **sem trocar o kernel (sem cabo)**: o kernel
atual já tem embutido tudo o que o `CONFIG_BT=m` exige, e todo o resto entra como módulo. Recomendação: **adaptador USB
Realtek RTL8761B (ex.: TP-Link UB500) no OTG**, BlueZ 5.72 (o D-Bus já roda), **bluez-alsa** para fones, e o app nativo
"Brisa Bluetooth" em Configurações. Prioridade de uso: teclado/mouse/controle (HID) > fone/caixa (A2DP) > o resto.

## 1. Hardware: o tablet tem Bluetooth?

**Não.** Evidências (SSH, 15/12, build `20261212-1447`):

| Verificação | Resultado |
|---|---|
| Dispositivos USB | `2-1 0bda:0179 "802.11n NIC"` (RTL8188EUS, Wi-Fi só) no EHCI interno; `usb1` = MUSB (OTG), vazio |
| `/sys/class/bluetooth` | não existe (e o kernel nem tem `CONFIG_BT`) |
| rfkill | só `rfkill0 wlan phy0` |
| DTS (`/proc/device-tree/soc`) | UARTs `serial@1c28000..c00` existem no SoC, mas nenhum chip BT ligado por UART/SDIO na placa |
| Placa (docs/01) | SC3076N_V02: único rádio é o módulo Wi-Fi USB (original IMLK033A/MT7601UN, também sem BT) |

Portanto, há dois caminhos físicos:

1. **Adaptador USB Bluetooth no micro-USB OTG** (sem solda; o OTG em modo host já foi testado com pendrive).
2. **Trocar o módulo Wi-Fi interno por um combo Wi-Fi + BT USB** (RTL8723BU), como já anotado em `docs/08`. Exige solda,
   medir corrente do LDO3 (AXP209, ~200 mA) e tem convivência Wi-Fi/BT numa antena só. Fica para depois do caminho 1.

Observações do OTG:
- O tablet carrega pelo conector DC, então o adaptador no OTG não impede a carga.
- Com o adaptador no OTG, o console USB (`/dev/ttyACM0`, gadget) e o pendrive ficam indisponíveis (só um conector).
  Um mini-hub OTG resolve o pendrive, não o console.
- Hoje o MUSB está em `b_peripheral` (console); o pino ID do cabo OTG faz a troca para host sozinho.

## 2. Kernel: o que falta e se dá para fazer sem o cabo

`.config` atual (`~/build/ainol-a13/br-out-weston/build/linux-6.12.119/.config`): `# CONFIG_BT is not set`.

### 2.1 O que o `CONFIG_BT` exige e o que já está embutido

`net/bluetooth/Kconfig` (6.12): `depends on RFKILL || !RFKILL`; `select CRC16, CRYPTO, CRYPTO_SKCIPHER, CRYPTO_LIB_AES,
CRYPTO_CMAC, CRYPTO_ECB, CRYPTO_SHA256, CRYPTO_ECDH`; `imply CRYPTO_AES`.

| Requisito | No kernel atual | Com `BT=m` |
|---|---|---|
| `RFKILL` | `=y` (e `RFKILL_LEDS`, `RFKILL_INPUT`) | ok (com `RFKILL=y`, BT pode ser `m`) |
| `CRC16`, `CRYPTO_LIB_AES`, `CRYPTO_AES`, `CRYPTO_ECB`, `CRYPTO_SKCIPHER` | `=y` | ok |
| `CRYPTO_CMAC`, `CRYPTO_HMAC`, `CRYPTO_SHA256` | `=m` (já carregados hoje pelo Wi-Fi/cifs) | ok |
| `CRYPTO_ECDH` (+ `ECC`, `KPP`, `RNG`, `DRBG`, `JITTERENTROPY`, `SHA3`) | não | entram como **`m`** |
| `LEDS_CLASS`, `LEDS_TRIGGERS` (para `BT_LEDS`) | `=y` | ok |
| `HID` / `USB_HID` / `HID_GENERIC` / `INPUT_EVDEV` / `INPUT_FF_MEMLESS` | `=y` | ok (HIDP usa o HID embutido) |
| `MODULES=y`, `MODVERSIONS` não, `MODULE_SIG` não | sim | módulo compilado contra a mesma árvore carrega |

### 2.2 Teste do Kconfig (cópia em `/tmp`, sem compilar)

Acrescentei ao `.config` copiado: `BT=m, BT_BREDR, BT_LE, BT_RFCOMM=m (+TTY), BT_BNEP=m, BT_HIDP=m, BT_LEDS,
BT_HCIBTUSB=m (+RTL, BCM, MTK, AUTOSUSPEND), UHID=m, INPUT_UINPUT=m, CRYPTO_USER_API_HASH=m,
CRYPTO_USER_API_SKCIPHER=m, HID_PLAYSTATION=m, LEDS_CLASS_MULTICOLOR=m, HID_SONY=m, HID_NINTENDO=m`.

Resultado do `olddefconfig` (diferença inteira):
- **Novos `=m`:** `BT, BT_RFCOMM, BT_BNEP, BT_HIDP, BT_HCIBTUSB, BT_RTL, BT_BCM, BT_INTEL, BT_MTK, UHID, INPUT_UINPUT,
  CRYPTO_ECDH, CRYPTO_ECC, CRYPTO_KPP, CRYPTO_RNG, CRYPTO_RNG_DEFAULT, CRYPTO_DRBG, CRYPTO_DRBG_MENU,
  CRYPTO_JITTERENTROPY, CRYPTO_SHA3, CRYPTO_USER_API, CRYPTO_USER_API_HASH, CRYPTO_USER_API_SKCIPHER,
  HID_PLAYSTATION, HID_SONY, HID_NINTENDO, LEDS_CLASS_MULTICOLOR`.
- **Novos `=y`:** só opções `bool` **internas desses módulos** (`BT_BREDR, BT_LE, BT_LE_L2CAP_ECRED, BT_LEDS,
  BT_DEBUGFS, BT_RFCOMM_TTY, BT_BNEP_*_FILTER, BT_HCIBTUSB_*, CRYPTO_DRBG_HMAC, CRYPTO_USER_API_ENABLE_OBSOLETE`).
- Nenhum símbolo embutido mudou de `n`/`m` para `y`.
- Procurei no fonte (`grep` por `CONFIG_<símbolo>` e `CONFIG_<símbolo>_MODULE` fora dos diretórios dos próprios
  módulos) por código embutido que dependa desses símbolos: **nenhuma ocorrência**. A única referência a `CONFIG_BT` fora
  de `net/bluetooth` e `drivers/bluetooth` é `arch/arm/mach-pxa/gumstix.c` (não compilado aqui).

**Conclusão:** o Bluetooth inteiro cabe em módulos, e o `zImage` deve sair idêntico. É o mesmo caso do `rtl8xxxu=m` de
08/12 (zImage com o mesmo SHA256, kernel "#3") e do `uinput-modulo` de 15/12. Entrega pela imagem, com atualização
normal pela rede, **sem cabo**. A checagem obrigatória no build: **SHA256 do zImage igual ao da NAND**. Se mudar,
parar e não publicar.

Forma recomendada: acrescentar ao `linux.fragment` só opções `=m` (como em 08/12), não copiar fontes à mão como o
`uinput-modulo`. O Bluetooth tem dezenas de arquivos e opções `bool` internas (`BT_LE`, `BT_BREDR`...), que fora da
árvore exigiriam `-DCONFIG_...` manuais.

**O que exigiria o cabo** (opções que mudam código embutido; deixar para um lote futuro de kernel):
- `CONFIG_HID_BATTERY_STRENGTH=y` (bateria de teclado/mouse/controle via HID): altera `hid-input.c`, embutido. Sem ele,
  a bateria ainda aparece pelo BlueZ (`org.bluez.Battery1`, perfil GATT de bateria) na maioria dos aparelhos BLE.
- `CONFIG_INPUT_JOYDEV` (`/dev/input/js*`): o SDL2/RetroArch usam evdev, então não faz falta.

### 2.3 Opções para o `linux.fragment` (quando implementar)

```
# Bluetooth (adaptador USB no OTG): tudo em módulo, kernel principal igual
CONFIG_BT=m
CONFIG_BT_BREDR=y
CONFIG_BT_LE=y
CONFIG_BT_RFCOMM=m
CONFIG_BT_RFCOMM_TTY=y
CONFIG_BT_BNEP=m
CONFIG_BT_BNEP_MC_FILTER=y
CONFIG_BT_BNEP_PROTO_FILTER=y
CONFIG_BT_HIDP=m
CONFIG_BT_HCIBTUSB=m
CONFIG_BT_HCIBTUSB_RTL=y
CONFIG_BT_HCIBTUSB_BCM=y
CONFIG_BT_HCIBTUSB_AUTOSUSPEND=y
CONFIG_UHID=m
CONFIG_CRYPTO_USER_API_HASH=m
CONFIG_CRYPTO_USER_API_SKCIPHER=m
# controles de jogo
CONFIG_LEDS_CLASS_MULTICOLOR=m
CONFIG_HID_PLAYSTATION=m
CONFIG_HID_SONY=m
CONFIG_HID_NINTENDO=m
```

Funções de cada um:
- `UHID` é o que faz funcionar os teclados, mouses e controles **BLE** (HID over GATT, perfil "hog" do BlueZ).
- `CRYPTO_USER_API_*` (AF_ALG) é usado pelo `bluetoothd` para funções criptográficas do LE.
- `BT_HCIBTUSB_AUTOSUSPEND` deixa o adaptador dormir na USB quando ocioso.
- O `INPUT_UINPUT` já existe como `uinput-modulo` e, em módulo, serve ao AVRCP (teclas de mídia do fone).
- Firmware: `BR2_PACKAGE_LINUX_FIRMWARE_RTL_87XX_BT=y` traz o `rtl_bt/rtl8761bu_fw.bin` + `_config.bin` (e o
  `rtl8723b_fw.bin` do combo interno). O linux-firmware do Buildroot é o 20240115.

Depois: `linux-firmware-dirclean` (opção nova, lição de 08/12), `S30modules` com `btusb` (ou só via udev quando o adaptador
aparecer) e `/etc/modprobe.d/bluetooth.conf` com `options bluetooth disable_ertm=1` (controles Xbox antigos).

## 3. Adaptador USB: qual comprar

| Chip (exemplo) | BT | Firmware | Linux | Avaliação |
|---|---|---|---|---|
| **Realtek RTL8761B/BU** (TP-Link **UB500**, UGREEN CM390, Edimax BT-8500) | 5.0 (5.1/5.3 nos mais novos) | `rtl_bt/rtl8761bu_fw.bin` + `_config.bin` (linux-firmware, livre para redistribuir, já no Buildroot) | `btusb` + `btrtl`, mainline desde ~5.15/5.16 (temos 6.12) | **Recomendado.** Barato, fácil de achar, alcance bom |
| CSR8510 A10 "genérico" (`0a12:0001`) | 4.0 | nenhum | `btusb` | Original funciona, mas a maioria à venda é **clone falso**: o kernel tem quirks ("Unbranded CSR clone detected"), e lotes novos ainda travam. Loteria |
| Broadcom BCM20702 (ASUS USB-BT400) | 4.0 | `.hcd` **fora** do linux-firmware (extraído do driver Windows) | `btusb` + `btbcm` | Funciona com firmware de terceiros: evitar (regra de firmwares do projeto) |
| Realtek RTL8723BU (combo interno, futuro) | 4.0 + Wi-Fi n | `rtl8723b_fw.bin` + `rtlwifi/rtl8723bu_nic.bin` | `btusb` + `rtl8xxxu` | Opção da solda (docs/08). Convivência Wi-Fi/BT fraca no `rtl8xxxu` |

**Recomendação:** um adaptador com **RTL8761B/BU**, de preferência **TP-Link UB500** (o mais documentado). Mais um
**adaptador OTG micro-USB macho → USB-A fêmea** curto ou em "L", para não fazer alavanca no conector.

Problema conhecido do RTL8761B: às vezes ele não volta depois de um reboot sem tirar e pôr de novo (kernel bug 214111).
O tablet reinicia pouco, e o unbind/bind (como no `vigia-wifi`) é a saída.

Consumo: adaptador BT USB parado ≈ 10–30 mA, transmitindo áudio ≈ 30–60 mA (5 V). É menos que um pendrive, que já
funcionou no OTG. **Medir** a bateria em uso de áudio na fase 3 (`bateria.csv`).

## 4. Espaço do usuário: BlueZ e alternativas

**O D-Bus já roda no tablet** (`dbus-daemon --system`, 832 kB de RSS, `BR2_PACKAGE_DBUS=y`), e `libglib2` e `expat` já
estão na imagem. Então o BlueZ não traz o custo do D-Bus.

| Componente | Pacote Buildroot | Função | RAM estimada (RSS) |
|---|---|---|---|
| `bluetoothd` (BlueZ 5.72) | `bluez5_utils` + `_CLIENT` (bluetoothctl) + `_PLUGINS_HID` + `_PLUGINS_HOG` + `_PLUGINS_AUDIO` (+ `_NETWORK` p/ PAN) | pilha, pareamento, HID, perfis | ~2–4 MB |
| `bluealsa` (bluez-alsa 4.1.1) | `bluez-alsa` (puxa `sbc`) | A2DP/HFP direto para o ALSA | ~2–3 MB + buffers do fluxo |
| `bt-agent`, `bt-network` | `bluez-tools` | agente de pareamento e PAN pela linha de comando | ~1 MB enquanto rodam |
| Módulos (`bluetooth`, `btusb`, `btrtl`, `hidp`, `rfcomm`, `bnep`, `ecdh`...) | kernel | — | ~0,8–1,2 MB de memória do kernel |
| `obexd` | `bluez5_utils_OBEX` (+libical) | transferência de arquivos | ~2 MB, **exige o D-Bus de sessão** (não temos) |

Os valores de RAM são estimativas (de outras placas ARM e do tamanho dos binários), a medir na fase 1. O total ativo é
**~5–8 MB** com áudio, dentro da folga do tablet (hoje ~390 MB disponíveis). Disco: ~3–4 MB na imagem (300 MiB por slot).

CPU:
- `bluetoothd` parado é orientado a eventos (~0%), dentro da premissa de CPU em repouso.
- Varredura (`scan`) custa só durante a procura.
- Áudio A2DP: codificação SBC (a libsbc tem otimização ARM/NEON), estimada em **3–8%** de um núcleo no A13. Medir.

**Custo zero sem adaptador:** nada de BT no boot. Uma regra udev ao aparecer o `hci0` (ou o USB do adaptador) carrega
os módulos e sobe o `bluetoothd` (e o `bluealsa`); ao sair, para os dois.

Alternativas avaliadas:
- **BTstack** (pilha inteira em espaço de usuário via libusb, sem `CONFIG_BT`): leve, mas a licença é **só para uso não
  comercial** (conflita com o Brisa público), não usa o HID do kernel e exigiria refazer tudo. Descartado.
- **BlueZ sem D-Bus:** não existe. O `bluetoothd` é D-Bus por desenho. O caminho "sem daemon" (`hciconfig`/`hcitool`) é
  obsoleto, não faz LE/HOG nem pareamento seguro moderno. Descartado.
- **PulseAudio / PipeWire para o fone:**
  - PulseAudio: ~8–15 MB e um servidor de som permanente entre todos os apps e o ALSA.
  - PipeWire: ainda mais pesado (+ WirePlumber).
  - **bluez-alsa** expõe o fone como um PCM do ALSA (`bluealsa`) e só trabalha quando há fluxo. Pela premissa 1
    (leveza), é a escolha.

## 5. Casos de uso e prioridade

| # | Caso | O que precisa | Esforço | Prioridade |
|---|---|---|---|---|
| 1 | **Teclado e mouse BT** (clássico e BLE) | `bluetoothd` + `hidp`/`uhid`; o X recebe pelo evdev/libinput como USB | baixo | **Alta**: muda o uso de "PDA" (SSH, editor, planilha, RDP) |
| 2 | **Controle de jogo** | 8BitDo: modo Switch → `hid-nintendo`, ou D-input → `hid-generic`. PS4/PS5 → `hid-playstation`. Xbox One S/Series → `hid-microsoft` (embutido) / `hid-generic` + `disable_ertm=1` | baixo | **Alta**: os jogos já são parte grande da loja e o controle virtual tem limites (docs/17) |
| 3 | **Fone / caixa (A2DP)** | `bluez-alsa` + saída de áudio escolhida em Configurações → Som | médio | Média: bom para vídeo e música. Latência de 150–250 ms ruim para jogos (o mpv compensa o atraso) |
| 4 | **Internet pelo celular (PAN/BNEP)** | `bnep` + plugin `network` + `bt-network -c <MAC> nap` + `udhcpc` no `bnep0` | médio | Baixa: o roteador do celular por Wi-Fi já funciona. Vantagem: gasta menos bateria do celular. ~1–2 Mbit/s |
| 5 | **Transferir arquivos (OBEX)** | `obexd` com D-Bus de sessão, ou `obexftp`/`openobex` | médio/alto | Baixa: o NAS (SMB/SFTP) já cobre |
| 6 | Fone com microfone (HFP) | bluez-alsa HFP + oFono ou modo `hfp-ag` | alto | Muito baixa |

Controle Xbox com o **xpadneo** (driver fora da árvore, mais completo que o `hid-microsoft`): pode virar um
`kernel-module` como o `uinput-modulo` se o caminho genérico não bastar. Só se o Alan tiver um.

## 6. Interface: app "Brisa Bluetooth"

O app fica em **Configurações → Bluetooth**, nova seção depois de Wi-Fi e no mesmo visual (alvos ≥ 44 px, tela cheia,
instância única).

**Tela:**
- **Barra do topo:** interruptor grande **Ligado/Desligado**. Desligar faz `power off` no controlador. Se o adaptador
  não estiver no OTG, a tela mostra "Conecte um adaptador Bluetooth" e um link "qual comprar".
- **Meus aparelhos** (pareados), um por linha com ícone pela classe (fone, teclado, mouse, controle, celular), nome,
  estado e bateria (quando o BlueZ informa):
  - toque = conectar/desconectar;
  - segurar = menu Renomear / **Esquecer**.
- **Procurar:** botão grande. Faz varredura de 20 s com indicador e lista os "Encontrados" ao vivo (sem nome repetido;
  sem nome → endereço). Toque = **Parear**.
- **Diálogos de pareamento**, nativos e com o campo acima do teclado:
  - *Senha numérica no teclado BT:* "Digite **123456** no teclado e Enter" (dígitos grandes).
  - *Confirmação:* "O código **123456** aparece no outro aparelho?" com **Sim / Não**.
  - *PIN legado* (aparelhos antigos): campo numérico, "0000" como sugestão.
  - *Just Works* (fones, controles): sem pergunta.
  - Ao parear: `trust` automático, para reconectar sozinho.
- **Som:** quando um fone A2DP conecta, aparece "Tocar o som por: [Alto-falante] [Fone BT]". A troca grava o PCM padrão
  num arquivo de execução (`/etc/asound.conf` incluindo `/tmp/asound-saida.conf`). Vale para os apps abertos depois. Se
  o fone cair, volta para o alto-falante.

**Comunicação com o `bluetoothd` (duas etapas):**
1. **Primeira versão:** `bluetoothctl` não interativo (`power`, `devices Paired`, `info`, `pair`, `trust`, `connect`,
   `disconnect`, `remove`, `--timeout 20 scan on`). Sempre com prazo, via `est_le_cmd()` (lição do Wi-Fi: nada que possa
   pendurar a interface). O agente de pareamento é o `bt-agent` (bluez-tools) como serviço, que resolve sozinho os casos
   "Just Works"/confirmação. Para teclados com senha, o app roda `bluetoothctl` em coprocesso e lê a linha "Passkey".
2. **Versão final:** um serviço pequeno **`vigia-bt`** em C + libdbus (a lib já está na imagem):
   - assina os sinais `InterfacesAdded`/`PropertiesChanged` (orientado a eventos, sem laço de consulta, sem forks em
     repouso);
   - é o próprio **Agent1**;
   - publica o estado em `/tmp/bt-estado`, como o `vigia-wifi` faz com `/tmp/wifi-estado`;
   - recebe comandos por FIFO.

   O app e a barra leem com um `est_bt()` novo no `estacao.h`. Assim nenhum app fala direto com o rádio (a regra
   "Wi-Fi isolado" de 07/12, aplicada ao BT).

**Barra:** ícone BT só quando ligado; variante "conectado"; variante com bateria baixa do aparelho. Toque = painel rápido
(liga/desliga, aparelhos conectados); segurar = abre Configurações → Bluetooth. É o mesmo gesto do Brisa Wi-Fi, e o
lançador lê `/tmp/bt-estado` como já lê `/tmp/wifi-estado`.

**Versão texto** (premissa 5): comando `bt` (`bt liga|desliga|lista|procura|pareia <MAC>|esquece <MAC>`), que é o mesmo
que a interface usa (como o `wifi`). Repositório: **`brisa-bluetooth`** (premissa 6; acrescentar em `docs/14` quando
implementar).

## 7. Plano em fases

| Fase | O que | Esforço | Cabo? | Compra? |
|---|---|---|---|---|
| 0 | Comprar o adaptador (RTL8761B, ex. TP-Link UB500) + adaptador OTG curto | — | não | **sim** |
| 1 | Base: opções `=m` no `linux.fragment` (§2.3), firmware `RTL_87XX_BT`, `bluez5_utils` (client, hid, hog), udev que sobe e desce o `bluetoothd`. Conferir **zImage idêntico**. Medir RAM/CPU. Teste por SSH com `bluetoothctl` | 0,5–1 dia | **não** (zImage igual; se mudar, para) | — |
| 2 | HID: teclado, mouse, controle (8BitDo/PS4). `bt-agent`, `disable_ertm`. Mapeamento no RetroArch/SDL. Caderno de testes | 1 dia | não | controle, se o Alan não tiver |
| 3 | App "Brisa Bluetooth" v1 (`bluetoothctl` com prazo) + comando `bt` + ícone e painel da barra | 2–3 dias | não | — |
| 4 | Áudio: `bluez-alsa`, escolha da saída em Configurações → Som, volta automática ao alto-falante. Medir CPU e bateria | 1–2 dias | não | — |
| 5 | `vigia-bt` em C + libdbus (eventos, Agent1, `/tmp/bt-estado`); app e barra passam a usar `est_bt()` | 2–3 dias | não | — |
| 6 | Opcionais: PAN (`bt-network`), OBEX, bateria por HID (`HID_BATTERY_STRENGTH`, **exige kernel novo → cabo**, no próximo lote de kernel) | 1 dia cada | só a bateria HID | — |
| 7 | Combo interno RTL8723BU no lugar do RTL8188EUS (Wi-Fi + BT sem nada no OTG): corrente do LDO3, antena, coexistência | hardware + 1 dia | não (drivers em módulo); **solda** | **sim** (módulo RTL8723BU) |

Fases 1–4 = Bluetooth útil (teclado, mouse, controle e fone), em ~5–7 dias de trabalho, tudo pela rede e sem cabo.

## O que o Alan precisa decidir ou comprar

1. **Comprar** um adaptador USB **RTL8761B/BU** (sugestão: TP-Link UB500) e um adaptador **OTG micro-USB → USB-A** curto.
   Evitar "CSR 4.0" genérico (clones falsos) e Broadcom (firmware fora do linux-firmware).
2. **Decidir a prioridade:** sugestão: HID (teclado, mouse, controle) primeiro, depois o fone (bluez-alsa). PAN e OBEX só
   se houver uso real.
3. **Dizer quais aparelhos tem para teste:** teclado/mouse BT? Qual controle (8BitDo, PS4, Xbox)? Fone/caixa?
4. **Aceitar a limitação do OTG:** com o adaptador conectado, ficam de fora o console USB e o pendrive (ou usar um mini-hub).
5. **Mais tarde:** se quer o combo interno (RTL8723BU, solda) para não ocupar o OTG.

## Fontes

- Kernel 6.12.119 da árvore do build: `net/bluetooth/Kconfig`, `drivers/bluetooth/Kconfig`, `drivers/hid/Kconfig`
  (local); documentação: https://www.kernel.org/doc/html/v6.12/
- Buildroot local (`package/bluez5_utils` 5.72, `package/bluez-alsa` 4.1.1, `package/bluez-tools`,
  `package/linux-firmware` 20240115 com `RTL_87XX_BT`).
- BlueZ: https://www.bluez.org/ e https://github.com/bluez/bluez
- bluez-alsa: https://github.com/arkq/bluez-alsa
- Firmware Realtek BT (linux-firmware): https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/tree/rtl_bt
- TP-Link UB500 / RTL8761B no Linux: https://wiki.gentoo.org/wiki/UB500 ;
  renomeação do firmware `rtl8761bu`: https://lore.kernel.org/all/20210528164608.27941-1-joakim.tjernlund@infinera.com/T/ ;
  problema após reboot: https://bugzilla.kernel.org/show_bug.cgi?id=214111 ; https://bbs.archlinux.org/viewtopic.php?id=270649
- Clones falsos de CSR: https://lore.kernel.org/all/906e95ce-b0e5-239e-f544-f34d8424c8da@gmail.com/T/ ;
  https://lkml.iu.edu/hypermail/linux/kernel/2201.0/00112.html ; https://bbs.archlinux.org/viewtopic.php?id=284273
- Firmware Broadcom BCM20702 (fora do linux-firmware): https://github.com/winterheart/broadcom-bt-firmware
- Configuração de kernel para BlueZ (AF_ALG, UHID, HIDP): https://wiki.gentoo.org/wiki/Bluetooth ;
  https://wiki.archlinux.org/title/Bluetooth
- Fones no Linux: https://wiki.archlinux.org/title/Bluetooth_headset
- BTstack (licença não comercial): https://github.com/bluekitchen/btstack
- xpadneo (Xbox por BT): https://github.com/atar-axis/xpadneo
