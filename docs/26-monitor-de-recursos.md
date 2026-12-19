# Brisa Monitor: o tablet vigia o homelab, sem servidor (revisto em 19/12/2026)

> **Decisão do Alan (19/12):** o Monitor é **independente de servidor**: o próprio tablet faz as verificações,
> mostra o estado e manda o Wake-on-LAN. Não há coletor, contêiner nem API no homelab.
> A versão anterior deste documento (16/12, coletor no NAS) está no histórico do diário (`docs/03`, 16/12).
>
> **Situação:** app `monitor` 0.1 (pacote `buildroot-ext/package/brisa-monitor`, receita `brisa-monitor`, categoria
> Diagnóstico). Fase 1 (ping, TCP, HTTP, SSH Linux, WOL, alertas na tela) implementada; falta o teste no tablet e as
> regras do FortiGate (seção 6).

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

## 8. Decisões que faltam do Alan

1. **Lista de máquinas**: nome, IP, MAC (as que têm WOL), quais são Linux.
2. **FortiGate**: liberar ICMP/portas do tablet para essas máquinas (seção 6).
3. **WOL**: broadcast dirigido, unicast com ARP estático ou repetidor pelo NAS (seção 4)?
4. **Serviço em segundo plano** (fase 3): quer que vigie com o app fechado?
