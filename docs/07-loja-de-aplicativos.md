# Loja de aplicativos (Estação A13)

Criada em 27/11/2026. Objetivo: instalar apps no tablet **sem gerar imagem nova** e sem gastar a
RAM do sistema (que roda todo da memória).

## Visão geral

```
PC (Buildroot br-out-weston)                 NAS 192.168.10.30:8088              Tablet
 receitas  ──03-build-linux.sh──► loja/  ───(nginx, só leitura)───►  loja (app) / lojactl
 buildroot-ext/loja/receitas        loja.lista, loja.json              /mnt/sd/loja/raiz/usr/...
                                    pacotes/<id>-<ver>.tar.gz          links /usr/... (boot: S06loja)
                                    icones/<id>.png
```

- **Mesmo build da imagem:** cada receita liga o pacote do Buildroot no `br-out-weston`. Assim o
  toolchain e as bibliotecas são os mesmos, e não é preciso outra saída de ~11 GB.
- **Saem da imagem:** o `scripts/loja.py excluir` compara o `show-info` sem e com as receitas. O
  que só os apps usam (hoje: ffmpeg, libass, sdl, sdl_mixer, sdl_net, xlib_libXpresent e os
  próprios apps) vai para o `loja-excluir.txt`. O `post-fakeroot.sh` apaga esses arquivos da
  **cópia** do target que vira a imagem; o target de verdade fica intacto.
- **Pacote:** `tar.gz` com os arquivos do app e das dependências exclusivas dele. Também leva o
  `.desktop` (`loja-<id>.desktop`) e os ícones de 72 e 32 px. Ficam de fora os headers, `.a`,
  docs, man e traduções que não sejam pt.
- **No tablet:** `lojactl instalar ID` baixa, confere o SHA256 e extrai em `/mnt/sd/loja/raiz`.
  Depois cria links `/usr/...` → raiz (que quase não ocupam RAM). O `S06loja` recria os links a
  cada boot. Um arquivo da imagem nunca é sobrescrito. Na remoção, os arquivos que outro app
  instalado também usa (ex.: SDL) ficam. O lançador recebe SIGHUP e relê os apps.

## Catálogo (`loja.lista`, TSV, uma linha por app)

`id  versão  nome  categoria  bytes-do-pacote  kb-instalado  sha256  arquivo  descrição`

O `loja.json` traz o mesmo conteúdo, legível, para o espelho no GitHub. Versão = versão do pacote
no Buildroot + `-REV` da receita.

## Servidor

- NAS (OMV 7): o site próprio `/etc/nginx/sites-available/loja-a13` aponta a porta **8088** para
  a pasta `loja/` do projeto. Só aceita GET/HEAD.
- Porta própria por decisão do Alan: a regra do FortiGate libera só a loja, e o painel do OMV
  (porta 80) fica fechado para a rede Wi-Fi.
- Regras liberadas no FortiGate: tablet `192.168.23.69` (reserva DHCP, MAC `02:00:00:00:00:01`) e
  notebook pelo Wi-Fi `192.168.23.57` → `192.168.10.30` TCP 8088.
- Espelhos no tablet: `/etc/loja.conf` (`ESPELHOS="url1 url2"`); vale o primeiro que responder.
  O GitHub entra depois, como 2º espelho.

## Primeiros apps

| id | Pacote | Categoria |
|---|---|---|
| editor | leafpad | Escritório |
| calculadora | xapp_xcalc | Utilitários |
| area-remota | rdesktop + script `area-remota` | Internet |
| ltris | ltris (SDL) | Jogos |
| lbreakout2 | lbreakout2 (SDL) | Jogos |
| video | mpv (ffmpeg, libass) | Multimídia |

Para adicionar um app, crie `buildroot-ext/loja/receitas/<id>.receita` (ver o LEIA-ME dessa
pasta) e rode `scripts/03-build-linux.sh`.

## Pendências

- Espelho no GitHub (Releases + `loja.json`).
- Lançadores do Weston: o painel do Weston é fixo (`weston.ini`), então os apps instalados
  aparecem só no lançador do Matchbox. Falta gerar o painel a partir dos `.desktop`.

## Bugs/pedidos da sessão Weston (anotados 27/11, corrigir em lote após o próximo teste)

- Botões físicos (volume +/−, Home) não funcionam no Weston: quem tratava era o `lancador` (X). Plano: serviço que lê /dev/input direto (vale nas duas sessões).
- Falta a barra de status no Weston (bateria/carregando, Wi-Fi, CPU, RAM, **GPU**) e o painel rápido de brilho/volume ao tocar nela. Plano: widget no canto direito do painel do Weston.

## Princípio: mais de um app por tipo (Alan, 27/11)

A loja permite manter 2 ou 3 alternativas para a mesma função (imagens, documentos, PDF...). O sistema não depende de um app específico: o "Abrir com..." e o "Sempre usar para .ext" do Arquivos (`/mnt/sd/abrir-com.conf`) escolhem qual usar. Não é para encher a loja de duplicatas — só não há a regra de "um só".

## Atualização de 28/11 (ALFA 0.8)

### Bibliotecas compartilhadas
- `loja.py empacotar`: todo pacote do Buildroot usado por **2+ receitas** vai para um pacote `bib-<maior>`,
  agrupado pelo conjunto de apps que o usa (ex.: `bib-libgtk2`, `bib-sdl`, `bib-painel`, `bib-pppd`).
- O app lista as bibliotecas na coluna `depende`; um app pode ser só "casca" (atalho + menu + raiz).
- Categoria `Bibliotecas` fica escondida no app da loja.

### Catálogo (TSV, 12 colunas)
`id versão nome categoria bytes kb sha256 arquivo descrição adicionado depende assinatura`
- `assinatura` = hash do conteúdo (nomes + bytes, sem datas): muda só quando algo muda de verdade,
  inclusive uma biblioteca.

### lojactl
- `instalar` instala as bibliotecas que faltam ou mudaram antes do app.
- `remover` tira a biblioteca quando nenhum app a usa (`bibs_orfas`).
- `atualizar` marca com `*` a versão instalada de apps com conteúdo novo (a loja mostra "Atualizar").
- `pendentes` lista os apps com versão nova.
- `auto` atualiza sozinho; o S06loja roda 5 min após o boot e a cada 6 h. A chave `loja_auto` fica em
  Configurações → Sistema; log em `/mnt/sd/logs/loja-auto.log`.
- Trava `/tmp/lojactl.trava`: uma operação por vez (loja aberta × automático).
- Teste isolado: `LOJA_BASE`, `LOJA_SISTEMA`, `LOJA_TRAVA`.

### Exclusão da imagem
- Só o `busybox` usa as dependências da config base (`SO_ORDEM`): o busybox.mk "depende" de nmap, lsof,
  whois etc. apenas para a ordem de compilação.
- Para os demais pacotes valem as dependências reais (o Mesa com Wayland precisa do `libwayland`).

### Instância única
- O atalho gerado é `Exec=unico 'JANELA' COMANDO`.
- `JANELA` sai do comando, ou do `-T`/`-e` para apps de terminal, ou da receita.
- `UNICO="0"` desliga (Editor, SSH, Área remota).
- Apps nativos que já se protegem (`PROPRIOS_UNICOS`) não são embrulhados.

### Campos novos da receita
`JANELA`, `UNICO`.

### Apps novos
| App | Composição |
|---|---|
| seguranca | nmap, arp-scan, tcpdump, ngrep, mtr, whois, iperf3 + `detecta-waf` |
| ferramentas-sistema | wavemon, lsof, strace, sysstat, i2c-tools |
| sobre | — |
| planilha | sc-im, pacote próprio |
| vpn | `vpn-fortinet` + openfortivpn |
| vpn-texto | painel |
| backup | painel; o script `backup` está na imagem |


## Catálogo: colunas 13–17 e tela de detalhes (19/12, Loja 3.2)

`loja.lista` (TAB): 1 id · 2 versão-REV · 3 nome · 4 categoria · 5 bytes · 6 KB instalado · 7 sha256 · 8 arquivo · 9 descrição ·
10 adicionado · 11 depende (bib-*) · 12 assinatura · **13 licença · 14 site · 15 desenvolvedor · 16 compilado (epoch) ·
17 empacotado (epoch)**. Colunas novas sempre **no fim**: o `lojactl` de imagens antigas lê posições fixas (até a 12).

- licença e URLs: `loja-info.json` (`make show-info`); site do projeto = última URL do help do `Config.in` do pacote
  (Buildroot ou `buildroot-ext`); sem ela, o servidor do download (downloads./cdn. → www., SourceForge → página do projeto);
- desenvolvedor: pacote local (`SITE_METHOD local`) = "Brisa OS"; terceiros = "Projeto <NOME> (código aberto), empacotado
  pelo Brisa OS"; a receita pode fixar `DESENVOLVEDOR=` e `SITE=`;
- compilado: data do `.stamp_target_installed` do pacote principal; empacotado: data em que o `.tar.gz` foi gravado (pacote
  reaproveitado mantém a data anterior).

O app Loja mostra tudo isso na tela de detalhes (tocar no cartão), com o tamanho das bibliotecas somado ao do app.
