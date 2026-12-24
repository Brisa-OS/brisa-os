# 35 — Wake-on-LAN pelo FortiGate (guia para o Alan, 22/12/2026)

Objetivo: o **Brisa Monitor** (tablet, Wi-Fi 192.168.23.69) liga os servidores físicos que estão em outra rede.
O FortiGate (FortiOS 7.2.11) é o gateway, e quem aplica a configuração é o Alan; o Claude não mexe no firewall.

## Por que no FortiGate
- O pacote mágico do WoL é um **broadcast de camada 2**: ele não atravessa um roteador sozinho. Da Wi-Fi ele não chega na rede
  dos servidores.
- Um relé numa VM (ex.: SERVIDOR-CASA) **não serve para a queda de luz**: a VM está desligada se o host físico estiver desligado.
  O FortiGate volta sozinho com a energia, então é o lugar certo.
- Fazer junto: na BIOS/UEFI de cada servidor físico, ligar **"AC Power Recovery" / "Restore on AC power loss" = Power On**.
  Assim a queda de luz se resolve sem o tablet. O WoL fica para quando uma máquina foi desligada de propósito.

## Antes de começar (levantar)
1. A **interface do FortiGate** da rede dos servidores (ex.: `internal`, `port3`, uma VLAN):
   `show system interface` ou *Rede → Interfaces*.
2. Um **IP livre** nessa rede para ser o "endereço de WoL" (ex.: `192.168.21.250`). Precisa estar fora do DHCP e sem nenhuma
   máquina usando: `execute ping 192.168.21.250` não deve responder, e `get system arp` não deve listá-lo.
3. O **MAC** da placa de rede de cada servidor que vai ser ligado (no Proxmox: `ip link`, interface física da `vmbr0`).
4. Nos servidores: WoL ligado na BIOS e na placa. No Linux/Proxmox: `ethtool <nic>` deve mostrar `Wake-on: g`; se não mostrar,
   rodar `ethtool -s <nic> wol g` e torná-lo permanente (no Proxmox, uma linha `post-up ethtool -s <nic> wol g` na interface
   física em `/etc/network/interfaces`).

Nos exemplos abaixo, troque `INTERFACE_SRV` pela interface do item 1 e `192.168.21.250` pelo IP do item 2.

## Opção A (recomendada): ARP estático para FF:FF:FF:FF:FF:FF
O FortiGate passa a entregar o que chega para `192.168.21.250` como **broadcast** na rede dos servidores (técnica da nota técnica
da Fortinet "How to route Wake-On-Lan magic packet through a FortiGate"). Só esse IP e só a porta UDP 9 ficam liberados.

```
config firewall address
    edit "WOL-servidores"
        set associated-interface "INTERFACE_SRV"
        set subnet 192.168.21.250 255.255.255.255
    next
    edit "Tablet-Ainol"
        set subnet 192.168.23.69 255.255.255.255
    next
end

config firewall service custom
    edit "WOL-UDP9"
        set udp-portrange 9
    next
end

config system arp-table
    edit 0
        set interface "INTERFACE_SRV"
        set ip 192.168.21.250
        set mac ff:ff:ff:ff:ff:ff
    next
end

config firewall policy
    edit 0
        set name "Tablet-WOL-servidores"
        set srcintf "INTERFACE_WIFI"
        set dstintf "INTERFACE_SRV"
        set srcaddr "Tablet-Ainol"
        set dstaddr "WOL-servidores"
        set action accept
        set schedule "always"
        set service "WOL-UDP9"
        set nat disable
        set logtraffic all
    next
end
```

- `edit 0` cria a entrada com o próximo número livre.
- Pela interface gráfica: *Política e Objetos → Endereços / Serviços / Política de firewall*. A tabela ARP estática só existe
  na CLI (há um console CLI no canto superior direito da interface web).
- Coloque a política **acima** de qualquer política que negue o tráfego da Wi-Fi para os servidores.
- Para testar do notebook pela Wi-Fi, inclua o IP Wi-Fi do notebook (192.168.23.66) no `srcaddr`, ou crie um grupo com os dois.
- **Não use o IP de um servidor** no ARP estático: ele acordaria, mas o resto do tráfego para ele quebraria (ressalva da própria
  Fortinet). Use sempre um IP livre.

### Testar
1. No FortiGate, deixe um sniffer aberto: `diagnose sniffer packet INTERFACE_SRV 'udp and port 9' 4`.
2. Do notebook pela Wi-Fi (pacote `wakeonlan`, MAC na ordem normal):
   `wakeonlan -i 192.168.21.250 -p 9 AA:BB:CC:DD:EE:FF`.
3. O sniffer deve mostrar o pacote saindo para `192.168.21.250.9`, com destino de camada 2 `ff:ff:ff:ff:ff:ff`.
4. Com o servidor desligado (desligamento normal, na tomada), ele deve ligar em poucos segundos.
5. Se o pacote não aparecer no sniffer: confira o `diagnose debug flow` (política) e se a entrada está em `get system arp`.

## Opção B: o próprio FortiGate manda o pacote (manual)
Para ligar um servidor na hora, sem tablet nem política, pelo console CLI do FortiGate (funciona até no celular, pela interface
web):

```
execute wake-on-lan <interface> <MAC> <protocolo> <porta> <IP> <senha>
```

- Exemplo da nota técnica da Fortinet: `execute wake-on-lan portX aa:bb:cc:dd:ee:ff 2 9 10.0.0.1 Test1234`.
- A nota não explica `protocolo` nem `senha`: use `?` depois de cada campo para ver a ajuda do seu FortiOS antes de rodar.
- Não confirmei se o comando existe no 7.2.11: a nota é de 09/2024 e cita a referência de CLI do 8.0. **Confira com**
  `execute wake-on-lan ?`. Se existir, é o plano B para a queda de luz.

## Opção C (não recomendada): broadcast dirigido
Encaminhar broadcast na interface dos servidores (`set broadcast-forward enable`) e uma política para `192.168.21.255`. Abre mais
do que o necessário, e a própria comunidade relata casos em que não funcionou. Fica só como registro.

## Do lado do Brisa Monitor (2.0-5)
Cada ativo é uma linha do `~/.estacao/monitor.conf` no tablet (o formulário Editar grava sozinho):
```
nome | ip | verificações | mac | opções
pve1 | 192.168.21.10 | ping,porta:8006 | aa:bb:cc:dd:ee:ff | grupo=fisico wol=192.168.21.250 wol_porta=9
```
- **`mac`**: 4ª coluna (vem do NetBox ou é digitado em Editar → "MAC (para Ligar)"); também vale `mac=aa:bb:..` nas opções.
  Aceita `AA-BB-…` e grava `aa:bb:…`.
- **`wol=`** (destino do Ligar; Editar → "Destino do Ligar (wol=)"): para a Opção A, **`wol=192.168.21.250`** (o IP livre do ARP
  estático). Sem `wol=`, o app usa o broadcast /24 do IP do ativo. O nome antigo `wol_destino=` continua aceito.
- **`wol_porta=`** (opcional): só essa porta. Sem ela, as portas gerais `@wol_portas=9,7`. Como a política do FortiGate libera
  **só UDP 9**, use `wol_porta=9` nos físicos (ou `@wol_portas=9` no topo do arquivo, para todos).
- **Botão Ligar**: manda o pacote mágico (102 bytes: 6× FF + 16× MAC) em UDP unicast para o `wol=` (2 vezes) e também para
  255.255.255.255 e o IP do ativo (inofensivos: o primeiro fica na Wi-Fi, o segundo morre no FortiGate se o servidor está
  desligado). O cartão fica **LIGANDO…** e o app **acompanha o ping a cada 5 s por até 3 min**: se o ativo volta, mostra e manda
  à Central de avisos "**X respondeu depois do Ligar (N s)**"; se não, "**X não respondeu ao Ligar em 3 min**" (alerta).
  Na tela do teste o resultado aparece no estado do ativo (`ligando` → `respondeu` | `nao_respondeu`).
- **Teste automático** (`monitor-teste`, passos M23–M25): o pacote vai só para 127.0.0.1 (portas 40011/40012) com MACs falsos e é
  conferido byte a byte (102 bytes, 6× FF + 16× MAC); a máquina "que volta" é uma porta TCP local aberta pelo teste e a "muda"
  é 192.0.2.20 (rede de documentação). **Nenhuma máquina real é ligada.**
- Alternativa sem FortiGate: o relé `projetos/brisa-wol-rele` (`@wol_rele=host:40009`), mas só num aparelho **físico** que volte
  sozinho com a energia. Não instalado.
- Atenção à rede: os exemplos usam 192.168.21.x; confira em qual rede os físicos estão de fato. O IP livre do ARP estático tem de
  ser **dessa** rede.

## Fontes
- Fortinet Community, "Technical Tip: How to route Wake-On-Lan (WOL) magic packet through a FortiGate":
  https://community.fortinet.com/t5/FortiGate/Technical-Tip-How-to-route-Wake-On-Lan-WOL-magic-packet-through/ta-p/198103
  (exemplos antigos, FortiOS 3–5; a sintaxe do `arp-table`, do endereço e da política é a mesma no 7.2).
- Fortinet Community, "Technical Tip: How to initiate a Wake-On-Lan (WoL) packet from the FortiGate":
  https://community.fortinet.com/t5/FortiGate/Technical-Tip-How-to-initiate-a-Wake-On-Lan-WoL-packet-from-the/ta-p/340143
