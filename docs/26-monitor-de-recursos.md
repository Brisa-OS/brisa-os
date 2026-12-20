# Brisa Monitor: o tablet vigia o homelab, sem servidor e sem agente (revisto em 20/12/2026)

> **Decisões do Alan:**
> - 19/12: o Monitor é **independente de servidor**. O próprio tablet faz as verificações, mostra o estado e manda o Wake-on-LAN.
> - 20/12: usar o **inventário do NetBox** do Alan e separar as máquinas em **físicos, ativos de rede, Linux e Windows**.
>   Também acompanhar a saúde geral, detectar quedas, acordar os físicos por WOL e ter um **modo painel** em tela cheia
>   que não apaga no carregador.
> - Agente nos servidores: "não gostaria, mas é um caminho caso não exista outra forma". A 0.2 **não precisa de agente**
>   (§9).
>
> **Situação:** app `monitor` **0.2** (pacote `buildroot-ext/package/brisa-monitor`, receita `brisa-monitor` REV 3).
> O teste automático `monitor-teste` passa **38/38** no tablet (20/12). O app real foi aberto pela RAM, com a tela
> conferida e o Painel/Sair acionados pelo xdotool. Faltam o token do NetBox, o token do Proxmox e as regras do
> FortiGate (§6), que são do Alan.

## 1. Arquitetura

```
 Tablet (app "Brisa Monitor", C + cairo)                          Máquinas do homelab
 ┌───────────────────────────────────────────┐   ICMP eco        ┌──────────────────────────────┐
 │ ~/.estacao/monitor.conf (lista de máquinas)│──────────────────►│ qualquer IP                  │
 │ laço: uma máquina por vez, com prazo        │   TCP connect     │ portas (22, 445, 3389, 8006) │
 │  - ping: socket ICMP próprio (sem fork)     │──────────────────►│                              │
 │  - porta: connect() não bloqueante          │   HTTP GET        │ sites internos               │
 │  - http: GET mínimo, só a linha de status   │──────────────────►│                              │
 │  - ssh (Linux): 1 fork a cada 5 min         │   ssh com chave   │ Linux: lê /proc (load, RAM,  │
 │  - wol: pacote mágico UDP 9                 │──────────────────►│ disco, uptime), sem agente   │
 │ cartões verde/vermelho, alerta na tela      │   UDP 9 (WOL)     │ placa com WOL                │
 └───────────────────────────────────────────┘                   └──────────────────────────────┘
```

Por que dá para fazer sem servidor:
- **ping e porta TCP** não precisam de nada no alvo; o tablet roda como root, então o socket ICMP é aberto direto
  pelo app (sem `fork` do `ping`);
- **SSH** já está na imagem (OpenSSH); a chave do Monitor é só dele (`/mnt/sd/monitor/id_ed25519`, gerada no
  1º uso) e o alvo pode prendê-la a um comando de leitura (seção 3);
- **WOL** é um pacote UDP que o tablet monta sozinho.

Limites (aceitos pelo desenho):
- só vigia **enquanto o app está aberto** (fase 1). Na fase 3, opcional: serviço leve `monitor-vigia` com intervalo
  longo (5 min) que só acende a tela quando algo cai;
- o tablet dorme e troca de rede: o Monitor marca "sem rede" (cinza) em vez de vermelho quando o próprio Wi-Fi está
  fora (`est_wifi_livre()`/`/tmp/wifi-estado`), para não dar alarme falso.

## 2. Verificações e intervalos (leveza: CPU em repouso = forks)

| Tipo | Como | Intervalo padrão | Custo no tablet |
|---|---|---|---|
| `ping` | socket `SOCK_RAW` ICMP, 1 eco, prazo 1,5 s | 30 s | sem fork |
| `porta` | `connect()` não bloqueante, prazo 2 s | 30 s | sem fork |
| `http` | GET em texto (HTTP; HTTPS só pela porta) e código de status | 60 s | sem fork |
| `ssh` (Linux) | `ssh -o BatchMode=yes -o ConnectTimeout=5 …` lendo `/proc/loadavg`, `/proc/meminfo`, `df -P /`, `/proc/uptime` | 300 s | 1 fork a cada 5 min por máquina |
| `wol` | pacote mágico (6×FF + 16×MAC) para o broadcast configurado, UDP 9 | só ao tocar **Acordar** | — |

Alerta: 3 falhas seguidas = **vermelho** (≈ 90 s); volta ao verde depois de 2 sucessos (histerese). Ao ficar vermelho:
cartão vermelho no alto, faixa de aviso e a tela acende (`SIGUSR2` no `standby-tela`, o mesmo do alarme do Relógio).

## 3. Linux por SSH (sem agente)

No alvo, uma linha no `authorized_keys` prende a chave do Monitor a um comando só de leitura:
```
command="cat /proc/loadavg /proc/uptime; grep -E '^(MemTotal|MemAvailable):' /proc/meminfo; df -P /",no-pty,no-port-forwarding,no-agent-forwarding,no-X11-forwarding ssh-ed25519 AAAA... brisa-monitor
```
O app mostra a chave pública em **Detalhes → Chave SSH** para copiar (área de transferência). Windows e Proxmox: fase 2
(OpenSSH do Windows com o mesmo método; API do Proxmox com token só leitura, que exige HTTPS → `curl`).

## 4. Wake-on-LAN

O tablet está na Wi-Fi **192.168.23.0/24**, roteada pelo FortiGate. O pacote mágico é broadcast, e broadcast não atravessa
roteador. Três caminhos, em ordem de preferência:
1. **Broadcast dirigido** (ex.: `192.168.10.255` para a rede do NAS): o tablet manda; o FortiGate precisa encaminhar
   (por padrão o FortiOS **não** encaminha broadcast dirigido; exige regra + `set broadcast-forward enable` na interface);
2. **Unicast para o IP do alvo** (funciona enquanto o FortiGate ainda tem o ARP do alvo, alguns minutos depois de
   desligar; com ARP estático no FortiGate funciona sempre);
3. **Repetidor por SSH**: o tablet pede, por SSH, a uma máquina sempre ligada da mesma rede (o NAS) para mandar o pacote
   (`wakeonlan`/`etherwake`). Não é um servidor nosso, só um comando, mas depende dessa máquina.

O `monitor.conf` aceita os três (`wol_destino=192.168.10.255`, `wol_destino=<ip>` ou `wol_ssh=usuario@nas`).
Pré-requisitos na máquina: WOL ligado na BIOS/UEFI; Linux `ethtool -s <if> wol g` persistente; Windows sem
"Inicialização rápida". Depois de mandar, o cartão mostra "acordando…" até o ping responder (prazo 3 min).

## 5. Arquivo de configuração (`~/.estacao/monitor.conf`)

```
# nome | ip | verificações (vírgulas) | mac (WOL, opcional) | opções
NAS        | 192.168.10.30 | ping,porta:445,http:8088 | aa:bb:cc:dd:ee:ff | wol_destino=192.168.10.255
SERVIDOR-CASA| 192.168.21.22 | ping,porta:22,ssh:sa_monitor |                 |
Internet   | 1.1.1.1     | ping                      |                   |
```
O app cria um exemplo no 1º uso. Edição: pelo Editor (fase 1); formulário nativo de adicionar/editar (fase 2).

## 6. Rede: o que o FortiGate precisa liberar

Hoje a Wi-Fi só alcança o NAS (8088) e o SERVIDOR-CASA (8095/8097). Para o Monitor funcionar, **do IP do tablet
(192.168.23.69)** para cada máquina vigiada:

| Para | Porta | Quando |
|---|---|---|
| máquinas vigiadas | ICMP eco | sempre (verificação básica) |
| máquinas vigiadas | as portas TCP escolhidas (22, 445, 3389, 8006…) | se configuradas |
| máquinas Linux | TCP 22 | métricas por SSH |
| broadcast da rede do alvo ou o IP do alvo | UDP 9 | WOL (seção 4) |

Restringir à origem 192.168.23.69 mantém o resto da Wi-Fi de convidados fora do homelab.

## 7. Fases

| Fase | O quê | Situação |
|---|---|---|
| 1 | App: lista, ping/porta/http/ssh, cartões, detalhes, Acordar (WOL), alertas na tela | código pronto (19/12) |
| 2 | Formulário de máquinas; Windows por OpenSSH; Proxmox pela API (ligar VM) | — |
| 3 | `monitor-vigia` (serviço leve, 5 min) e modo painel (carregador ligado = tela acesa com brilho baixo) | — |
| 4 | Histórico curto (mini-gráfico 24 h no SD), janelas de manutenção | — |

## 8. Decisões que faltam do Alan (0.1, mantidas para referência)

1. **Lista de máquinas**: nome, IP, MAC (as que têm WOL), quais são Linux.
2. **FortiGate**: liberar ICMP/portas do tablet para essas máquinas (seção 6).
3. **WOL**: broadcast dirigido, unicast com ARP estático ou repetidor pelo NAS (seção 4)?
4. **Serviço em segundo plano** (fase 3): quer que vigie com o app fechado?


## 9. Versão 0.2 (20/12): NetBox, 4 grupos, Proxmox, painel

### 9.1 De onde vem a lista
- **Mais… → Importar do NetBox** faz 4 consultas, só de leitura, à API do NetBox 4.x (`?fields=` para respostas
  pequenas, com paginação pelo `next`):
  - `dcim/devices` (status active);
  - `virtualization/virtual-machines`;
  - `dcim/interfaces` (MAC, para o WOL);
  - `ipam/ip-addresses` (para achar a interface do IP principal).
- O resultado vai para `~/.estacao/monitor-netbox.conf`, gerado e não editável.
- A lista manual (`monitor.conf`) continua e **vence** quando o nome se repete. `nome | - | | | ignorar=1` tira da tela
  uma máquina do NetBox.
- Entram só máquinas com IPv4 principal. VMs com status planned/staged/decommissioning ficam de fora. VMs `offline`
  entram com `desligada_ok=1` (cinza, sem alarme).
- **Segredo:** `/mnt/sd/monitor/netbox.conf` (root 600) com `url=http://<netbox>` e `token=<token só leitura>`.
  - O token v2 (`nbt_…`) vai como `Bearer` e o antigo, como `Token`.
  - O token vai para o `curl` por um arquivo temporário (`-K`, apagado em seguida), nunca na linha de comando nem no
    log. O teste confere isso.

### 9.2 Classificação nos 4 grupos (abas Todos · Físicos · Rede · Linux · Windows)
| Origem | Regra (na ordem) | Grupo |
|---|---|---|
| Dispositivo (DCIM) | papel/plataforma/etiqueta com switch, firewall, router, access-point, wireless, rede, network, modem, gateway, FortiGate; ou nome `sw…`, `fgt…`, `ap-…` | **Rede** |
| Dispositivo (DCIM) | todo o resto (hipervisores, NAS, PBS, desktops) | **Físicos** (com WOL) |
| VM | plataforma/etiqueta com windows/microsoft | **Windows** |
| VM | plataforma/etiqueta com linux, ubuntu, debian, rocky, alma, proxmox, docker… | **Linux** |
| VM | nome com `win`, `ad-`, `dc0` / `lnx`, `linux`, `ubuntu` | Windows / Linux |
| VM | sem pistas: porta 3389 ou 5985 aberta → Windows; 22 aberta → Linux; nada → Linux | idem |

- **Verificações geradas:**
  - Rede: `ping`;
  - Linux: `ping,porta:22`;
  - Windows: `ping,porta:3389`;
  - Físicos: `ping` + 22, ou 3389 se a plataforma for Windows, + `porta:8006` nos hipervisores Proxmox.
- O motivo da classificação fica anotado em cada linha do arquivo gerado (`motivo=…`).

### 9.3 Saúde sem agente
- **Proxmox:** `/mnt/sd/monitor/proxmox.conf` (root 600) tem uma linha por host:
  `https://<pve>:8006 | usuario@pve!token=<segredo>`.
  - A cada 60 s, **uma** chamada `GET /api2/json/cluster/resources` por host traz nós, VMs, contêineres e storages.
  - O cartão mostra "CPU · RAM · disco · ligada N d".
  - VM `stopped` = **desligada** (cinza): aviso azul "foi desligada", sem a faixa vermelha.
  - Nó: pior storage do nó como disco.
  - Token no Proxmox: papel **PVEAuditor** em `/`, privilege separation ligada (só leitura).
- **SSH (Linux):** continua como na 0.1 (chave presa a um comando de leitura).
- **Atenção (amarelo):** CPU ≥ 90%, RAM ≥ 92% ou disco ≥ 90%. Os limites mudam no `monitor.conf` com `@limite_cpu=`,
  `@limite_ram=` e `@limite_disco=`.
- **Ordem na tela:** fora do ar → atenção → acordando → com falhas → resto. O problema aparece sempre primeiro, em
  qualquer aba e no painel.

### 9.4 Wake-on-LAN dos físicos
- MAC da interface que tem o IP principal no NetBox; se não houver, a 1ª interface que não é de gerência (o IPMI/BMC
  fica de fora).
- O broadcast dirigido é calculado do prefixo do IP (ex.: `/24` → `.255`) e gravado como `wol_destino`.
- **Acordar** manda para o broadcast dirigido, o unicast e o broadcast local (3× cada).
- Com `@wol_ssh=usuario@maquina` (repetidor padrão) ou `wol_ssh=` na linha, também pede a uma máquina da mesma rede.

### 9.5 Modo painel (tablet fixo no carregador)
- Botão **Painel**, `monitor --painel` ou `@painel=1` no `monitor.conf` (abre direto no painel).
- Tela cheia (`_NET_WM_STATE_FULLSCREEN`) com tema escuro.
- Cabeçalho: relógio, "Tudo no ar" / "N fora do ar" e resumo por grupo (Físicos 2/3 · Rede 3/3…).
- Grade de 4×3 cartões; as páginas giram a cada 10 s e os problemas aparecem primeiro.
- **Tela sempre acesa no carregador:** com `axp20x-ac` ou `axp20x-usb` online, avisa o `standby-tela` a cada 10 s
  (SIGUSR1, como o Vídeos).
- Na bateria, a tela apaga normalmente e o painel mostra "sem carregador".
- **Sair** (ou Esc) volta à janela normal.
- `@som=1`: toca o `alarme.wav` (app Relógio) quando uma máquina cai.

### 9.6 Teste automático (`monitor-teste`, instalado junto)
- Roda sem X, numa área isolada (`/tmp/monitor-teste.d`, com HOME e segredos falsos), com respostas gravadas do NetBox e
  do Proxmox e alvos reais do próprio tablet:
  - `127.0.0.1` responde;
  - `192.0.2.x` nunca responde;
  - o NAS responde em 8088.
- **38 passos:**
  - importação (contagem, filtros, paginação, token fora do arquivo);
  - os 4 grupos e o caso "sem pistas";
  - lista manual vencendo e `ignorar`;
  - MAC certo, MAC normalizado e broadcast calculado;
  - ping, porta e HTTP reais;
  - FORA DO AR;
  - Proxmox (desligada, atenção de CPU e de storage, texto);
  - NetBox offline;
  - WOL conferido byte a byte;
  - NetBox inacessível (erro claro, lista mantida, token não fica em /tmp);
  - 5 prévias PNG.
- Uso: `monitor-teste` (ou `MONITOR_BIN=/tmp/monitor monitor-teste` para um binário de teste). Relatório em
  `/tmp/monitor-teste.txt`.
- 20/12: **38/38 (100%)**, em ~30 s.

### 9.7 O que o Alan precisa fazer (nada disso foi feito por mim)
1. **Token do NetBox, só leitura:** em *Admin → API Tokens → Add*, usuário de leitura (ou o seu, com "Write enabled"
   desligado), descrição `brisa-monitor`. Gravar no tablet: `/mnt/sd/monitor/netbox.conf`
   (`url=http://192.168.10.61` e `token=nbt_…`, `chmod 600`).
2. **Token do Proxmox, só leitura:** em cada host,
   `pveum user add monitor@pve`
   `pveum aclmod / -user monitor@pve -role PVEAuditor`
   `pveum user token add monitor@pve brisa --privsep 0`
   Gravar no tablet: `/mnt/sd/monitor/proxmox.conf` (`https://192.168.10.40:8006 | monitor@pve!brisa=<segredo>`, e uma
   linha para o pve2).
3. **FortiGate:** hoje o tablet (192.168.23.69) **não alcança** o NetBox nem os Proxmox (testado em 20/12: NetBox e
   8006 sem resposta; ping a 192.168.10.x falha). Política nova, só com origem **192.168.23.69**:

| Para | Serviço | Para quê |
|---|---|---|
| 192.168.10.61 (NetBox) | TCP 80 | importar a lista |
| 192.168.10.40, 192.168.10.41 (Proxmox) | TCP 8006 | saúde das VMs |
| redes vigiadas (192.168.10.0/24, 192.168.21.0/24, 192.168.2.0/24…) | ICMP eco + TCP 22, 3389, 8006 | verificações |
| broadcast dirigido da rede dos físicos (ex.: 192.168.10.255) | UDP 9 | WOL (`set broadcast-forward enable` na interface; ou repetidor por SSH, §4) |

4. Depois: **Mais… → Importar do NetBox**, conferir as abas e, para o tablet fixo, **Painel** com o carregador ligado.

### 9.8 Por que não precisa de agente
- **Linux e Windows em VM:** o Proxmox já entrega o estado, a CPU e a RAM de cada VM.
- **Disco por dentro da VM:**
  - Linux: pelo SSH com a chave presa a um comando de leitura;
  - Windows: precisaria do QEMU guest agent (que é do Proxmox, não nosso) ou de WinRM.
- **Físicos fora do Proxmox:** ping, portas e WOL.
- **Ativos de rede:** ping. Uma fase seguinte pode ler a API do FortiGate (token só leitura) ou SNMP v2c/v3 (interfaces
  e uptime) sem instalar nada.
- O agente fica só para o caso de o Alan querer disco/serviços dos Windows sem WinRM nem guest agent.
