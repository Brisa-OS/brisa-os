# Brisa Monitor: painel de recursos, alertas de inatividade e Wake-on-LAN do homelab (16/12/2026)

> **Situação: PROJETO (planejamento).** Pedido do Alan (16/12): "transformar esse tablet em um monitor de recursos com
> wakeonlan para os meus servidores privados [...] usar os recursos nativos dos sistemas operacionais Linux, Windows,
> virtualizadores, rede, para monitorar eles e gerar alertas de inatividade; um aplicativo para o tablet,
> desenvolvido por nós." Nada foi implementado. Quando começar, vira projeto à parte, como a Tela Remota:
> `projetos/brisa-monitor/` (coletor + cliente), repositório `brisa-monitor`.

## 1. A restrição que define a arquitetura

O tablet está na **Wi-Fi de convidados (192.168.23.0/24)** e o FortiGate só deixa ele falar com o **NAS na 8088**. Isso
tem três consequências:
1. o tablet **não consegue** pingar nem consultar os servidores diretamente (e abrir isso no FortiGate seria dar à Wi-Fi
   de convidados acesso ao homelab);
2. o **Wake-on-LAN** é um broadcast de camada 2: não atravessa roteador, então tem que sair de dentro da rede dos
   servidores;
3. um tablet que dorme, perde o Wi-Fi e tem bateria **não é um bom vigia 24 h**.

Portanto: **um coletor leve roda no homelab, e o tablet é a tela e o botão.**

```
 Servidores (Linux, Windows, Proxmox, rede)        Coletor (contêiner no NAS, sempre ligado)         Tablet (Wi-Fi)
 ┌──────────────────────────────┐   ping/TCP/SSH/  ┌──────────────────────────────────────┐  HTTP   ┌──────────────────┐
 │ Linux: SSH (comando forçado) │◄── API/SNMP ─────│ brisa-monitor-coletor (Python, stdlib)│  8088   │ app "Monitor"    │
 │ Windows: OpenSSH/WinRM       │                  │  verificações a cada 30–60 s          │◄────────│ (C + cairo)      │
 │ Proxmox: API 8006 (token RO) │                  │  histórico curto (24 h, SQLite)       │ estado  │ cartões verde/   │
 │ FortiGate: API/SNMPv3        │◄── magic packet ─│  alertas com histerese                │  .json  │ amarelo/vermelho │
 │ placas com WOL               │   (UDP 9, L2)    │  ações: WOL, ligar VM (Proxmox API)   │◄────────│ Acordar / Ligar  │
 └──────────────────────────────┘                  │  HTTP 127.0.0.1:8096 → nginx /monitor/│  POST   │ alerta com som   │
                                                    └──────────────────────────────────────┘         └──────────────────┘
```

**Por que no NAS e não na VM nova ou no Proxmox:** o vigia tem que estar fora do que vigia. Se o Proxmox cair, um
coletor numa VM cai junto e ninguém avisa. O NAS é outra máquina, está sempre ligado e já serve o tablet na 8088.
(Alternativa: um Raspberry Pi/LXC separado. O tablet ainda avisa se o próprio coletor parar de responder: ver §5.)

## 2. Como monitorar cada tipo de alvo com recursos nativos (sem agente sempre que possível)

| Alvo | Método nativo | O que dá para ler | O que instalar no alvo |
|---|---|---|---|
| Qualquer coisa com IP | **ICMP ping**, **conexão TCP** numa porta (22, 445, 3389, 8006…), **HTTP(S)** com código e validade do certificado | de pé ou não, latência, serviço respondendo, certificado vencendo | nada |
| **Linux** (Ubuntu, Debian, OMV) | **SSH com chave de comando forçado** (`command="/usr/local/bin/brisa-coleta",no-pty,no-port-forwarding` no `authorized_keys`): o script só lê `/proc` e imprime chave=valor | CPU (load), RAM, disco por ponto de montagem, uptime, `systemctl --failed`, temperatura, SMART (`smartctl -H`), atualizações pendentes | só o script de leitura (~40 linhas, sem serviço) e a chave |
| | alternativa: **SNMPv3** (`snmpd`, leitura) | CPU, RAM, disco, interfaces | `snmpd` |
| **Windows** 10/11/Server 2019+ | **OpenSSH Server** (recurso nativo do Windows) + PowerShell com comando forçado: `Get-CimInstance Win32_OperatingSystem/LogicalDisk`, `Get-Service` | mesmo conjunto do Linux, serviços parados, última atualização | habilitar o OpenSSH Server (recurso opcional) |
| | alternativa: **WinRM** (5985/5986) | idem | `winrm quickconfig` |
| **Proxmox VE** | **API REST 8006** com **token só leitura** (papel `PVEAuditor`) | nós, VMs/CTs (rodando/parada, CPU, RAM), storages, ZFS, **último backup (vzdump)** de cada VM | nada (token criado no painel) |
| | ação: **ligar VM/CT** pela API (`POST /nodes/{n}/qemu/{id}/status/start`) | — | token separado com `VM.PowerMgmt` só nas VMs liberadas |
| VMware ESXi / Hyper-V | API do vSphere (só leitura) / `Get-VM` pelo mesmo SSH do Windows | estado das VMs | conforme o caso |
| **Rede**: FortiGate, switches, AP | **SNMPv3** ou a **API REST do FortiGate** (perfil de administrador só leitura) | interfaces, banda, CPU/sessões do FortiGate, link de Internet, VPN | habilitar SNMPv3/API só para o IP do coletor |
| Internet | ping a 1.1.1.1/8.8.8.8 + DNS + HTTP externo | queda do link, DNS fora | nada |
| Nobreak (se houver) | **NUT** (porta 3493) | na bateria, carga, autonomia | `nut-server` |

Princípios: **credenciais só leitura**, uma por alvo; segredos em `/etc/brisa-monitor/` no NAS (fora do projeto);
nenhuma senha no tablet (ele só tem o token do coletor).

## 3. Wake-on-LAN

- O coletor manda o **magic packet** (UDP 9, broadcast da rede do alvo, 6×`FF` + 16×MAC). O contêiner precisa de
  `network_mode: host` (broadcast na interface do NAS) ou de um IP na mesma rede dos alvos.
- **VM** não usa WOL: o botão "Ligar" chama a API do Proxmox.
- **Servidor físico** (inclusive o próprio Proxmox): WOL. Pré-requisitos por máquina:
  - BIOS/UEFI com "Wake on LAN"/"Power on by PCI-E" ligado;
  - Linux: `ethtool -s <if> wol g`, persistente (netplan `wakeonlan: true` ou um `.link` do systemd);
  - Windows: placa com "Wake on Magic Packet" e **Inicialização rápida desligada**.
- Depois do pacote, o coletor acompanha: "acordando…" até o ping responder (prazo de 3 min) ou "não acordou".
- Ações sempre pedem **confirmação no tablet** e ficam num registro (quem, quando, o quê).

## 4. Alertas

| Regra | Padrão |
|---|---|
| Inatividade | 3 verificações seguidas falhando (≈ 90 s) = vermelho; volta ao verde só após 2 seguidas ok (histerese) |
| Recursos | disco > 90%, RAM > 95% por 5 min, temperatura acima do limite, SMART com falha |
| Serviços | `systemctl --failed` não vazio; serviço Windows marcado como essencial parado |
| Proxmox | VM marcada "deve estar ligada" parada; último backup com mais de 26 h |
| Certificados | vencendo em menos de 14 dias |
| O próprio coletor | o tablet não recebe estado novo há 3 min → alerta local "coletor sem resposta" |

No tablet: cartão vermelho + **som** + tela acende (usa o mesmo aviso do standby-tela que o Vídeos usa); botão
**Silenciar** (1 h / até voltar). Depois, opcional: o coletor também avisa por **ntfy**/Telegram/e-mail, para quando
o tablet não estiver por perto.

## 5. App do tablet ("Monitor", C + cairo + `estacao.h`)

- Tela cheia; grade de **cartões grandes** (≥ 44 px de toque) por alvo, agrupados (Servidores, VMs, Rede, Internet).
- Toque num cartão: detalhes (CPU, RAM, discos, serviços, últimos 24 h em mini-gráfico) e ações (**Acordar**,
  **Ligar VM**, **Silenciar**).
- Lê **um** `GET /monitor/estado.json` (poucos KB) a cada 30 s, com `If-None-Match` (nada muda = resposta vazia).
  Nada de consultar os servidores direto. CPU no tablet ≈ zero entre leituras.
- **Modo painel**: com o carregador ligado, tela sempre acesa com brilho baixo, como "monitor de parede"; na bateria,
  só alerta. Respeita o guarda-bateria.
- Instância única; idioma pt/en (`idioma.h`); entra pela Loja (categoria Diagnóstico).

## 6. Coletor (servidor)

- **Python só com a biblioteca padrão** (sockets, `subprocess` para `ssh`/`ping`, `urllib` para APIs, `sqlite3`),
  num contêiner pequeno no NAS (OMV com compose). Uma thread por verificação, com prazo; uma VM lenta não trava as
  outras.
- Configuração em um arquivo (`alvos.toml`): nome, grupo, IP, MAC (WOL), métodos, limites, "deve estar ligado".
- API (atrás do nginx, `location /monitor/`, mesmo padrão da Tela Remota: `allow` tablet + LAN, token):
  `GET /monitor/estado.json`, `GET /monitor/historico?alvo=…`, `POST /monitor/acao` (`acordar`, `ligar`,
  `silenciar`).
- Alternativas prontas avaliadas: **Uptime Kuma** e **Gatus** (bons em "de pé ou não", sem recursos de CPU/disco e
  sem WOL), **Zabbix/Prometheus+Grafana** (completos, mas pesados para um painel de tablet e exigem agente).
  O coletor próprio é pequeno e entrega exatamente o JSON que o tablet precisa. Se um dia houver Prometheus no
  homelab, o coletor pode ler dele em vez de coletar.

## 7. Rede e portas

| Origem → destino | Porta | Para quê |
|---|---|---|
| Tablet → NAS | TCP 8088 (já existe) | `/monitor/` (estado e ações) |
| NAS (coletor) → servidores | ICMP; TCP 22 (SSH); TCP 8006 (Proxmox); TCP 5985/5986 (WinRM, se usado); UDP 161 (SNMP); TCP 443 (API do FortiGate); TCP 3493 (NUT) | verificações |
| NAS (coletor) → broadcast da rede dos servidores | UDP 9 | Wake-on-LAN |
| NAS (coletor) → Internet | ICMP, UDP/TCP 53, TCP 443 | verificar o link; ntfy/Telegram (opcional) |

Se o NAS e os servidores estiverem em redes diferentes, o WOL precisa de **broadcast direcionado** liberado no
FortiGate para a rede de destino, ou de um pequeno repetidor dentro dessa rede (decisão do Alan).

## 8. Plano em fases

| Fase | O quê |
|---|---|
| 0 | Inventário com o Alan: lista de máquinas (nome, IP, MAC, SO, físico/VM), redes, o que é "essencial" |
| 1 | Coletor com ping/TCP/HTTP + WOL + `estado.json`; app do tablet com cartões, alertas e "Acordar" |
| 2 | Linux e Windows por SSH (script de leitura), Proxmox pela API (estado, backups, ligar VM) |
| 3 | Rede (FortiGate/SNMP), histórico de 24 h com mini-gráficos, modo painel, ntfy |
| 4 | Ajustes: limites por alvo, janelas de manutenção (não alertar), exportar relatório |

## 9. Decisões do Alan

1. Onde roda o coletor: **NAS** (recomendado), Raspberry Pi/LXC dedicado ou a VM nova?
2. Inventário inicial (fase 0) e quais máquinas têm WOL.
3. Windows: OpenSSH (recomendado, mesmo método do Linux) ou WinRM?
4. Rede: FortiGate pela API REST ou SNMPv3?
5. Avisos fora do tablet (ntfy/Telegram/e-mail)?
6. Nome: "Brisa Monitor" (`brisa-monitor`)?
