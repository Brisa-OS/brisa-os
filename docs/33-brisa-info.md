# 33 — Brisa Info (C3 Tempo, C9 Rádio e podcasts, C10 Notícias, C11 Conversor)

Criado em 21/12/2026 (noite, lista C do `docs/28`, alfa 0.1). Projeto: `projetos/brisa-info/` (repositório `brisa-info`,
privado, organização Brisa-OS). README do projeto com a API completa: `projetos/brisa-info/README.md`.

## Ideia

O tablet não busca nada na Internet para esses apps. O contêiner `brisa-info` no SERVIDOR-CASA junta as fontes, limpa e
guarda em cache. O tablet recebe linhas de texto com TAB entre os campos e MP3 simples. Leveza: nenhum app roda nada
em repouso, e sem rede cada app mostra a última resposta boa (`/root/.estacao/info/`).

## Servidor (SERVIDOR-CASA, 192.168.21.22)

- Contêiner `brisa-info` (imagem `brisa-info-servidor:0.1`, Debian trixie slim + python3 + ffmpeg + tini), porta **8099**,
  rede `brisa-info` 172.28.0.0/24, volume `brisa-info-dados` (`/dados`), limite de 512 MB de RAM e 2 CPUs.
- Instalado em `/opt/brisa-info` pelo `servidor/instala.sh`.
- **Token:** `/etc/brisa-info/info.env` no servidor e `/mnt/sd/info.conf` no tablet (`servidor=`, `token=`; root 600).
  Nunca no projeto.
- **Firewall:**
  - `brisa-info-firewall.service` cria a cadeia `BRISA-INFO` em `DOCKER-USER`. A 8099 só aceita o tablet 192.168.23.69
    e a administração (192.168.2.50, 192.168.23.66).
  - O contêiner só sai para a Internet e para o DNS.
  - Regra `ufw allow from 192.168.23.69 to any port 8099`.
  - A porta 8099 já estava liberada no FortiGate pelo Alan.
- **Fontes, sem chave de API:**

  | Dado | Fonte |
  |---|---|
  | Tempo | Open-Meteo (previsão e geocodificação) |
  | Cidade automática | ip-api.com (resolveu Chapecó, SC) |
  | Câmbio | AwesomeAPI, com open.er-api.com de reserva; cache de 1 h |
  | Rádios | Radio Browser (as 40 mais ouvidas do Brasil, e busca) |
  | Busca de podcasts | iTunes Search |
  | Notícias e podcasts | RSS, RDF e Atom |

- **Padrões em `/dados`:**
  - `feeds.tsv` com 13 fontes: G1, Folha, BBC Brasil, Agência Brasil, UOL, CNN Brasil, Estadão, Poder360, DW Brasil, ge,
    Tecnoblog, Canaltech e Olhar Digital.
  - `podcasts.tsv` com 5 podcasts: NerdCast, Xadrez Verbal, Mamilos, Durma com essa e O Assunto.
  - `cidade.txt` com `auto`.
- **Áudio:**
  - Rádio: o ffmpeg converte para MP3 de 96 kbit/s (aceita AAC, HLS e HTTPS).
  - Podcast: MP3 mono de 64 kbit/s CBR, então posição = t × 8000 bytes e `?t=` pula para o ponto certo. Os 2 episódios
    mais novos de cada podcast seguido ficam convertidos em `/dados/pod`.
  - No máximo 6 transmissões ao mesmo tempo.
- **Atualizar:** copiar `projetos/brisa-info/servidor/` para o servidor e rodar `sudo bash instala.sh` (o token
  existente é mantido).

## Apps (loja)

Os apps são da loja e não entram na imagem. Todos usam `package/comum/info-cliente.h`: HTTP assíncrono num processo
filho, cache em disco e tocador (`mpg123 -q -` lendo o socket, assim o token não aparece na linha de comando).

| App | Pacote | Classe | O que faz |
|---|---|---|---|
| Tempo | `brisa-tempo` | `tempo` | agora + 8 horas + 6 dias com ícones desenhados; cidade automática ou escolhida pela busca (`tempo_cidade` no estacao.conf); atualiza a cada 30 min só enquanto aberto; escreve `/tmp/tempo-agora` |
| Rádio e podcasts | `brisa-radio` + `mpg123` (bib) | `radio` | abas Rádios e Podcasts; busca; seguir e deixar de seguir; barra de tocar com −15 s, ⏯ e +30 s; continua o episódio de onde parou (`podcasts-pos.txt`) |
| Notícias | `brisa-noticias` | `noticias` | lista com todas as fontes ou uma só; leitura em texto grande (A−/A+, 0,85–1,75, guardado); rolagem por arraste |
| Conversor | `brisa-conversor` | `conversor` | 8 categorias, teclado numérico próprio, ⇅ para trocar as unidades, lembra as escolhas; Moedas com a cotação do dia e a última cotação guardada quando não há rede |

**Pausa do podcast (21/12):** a pausa não usa SIGSTOP. O mpg123 parado assim sai com "Cannot flush to my output" quando
volta, por causa do underrun do ALSA. A pausa para o mpg123 e guarda a posição; o ▶ pede de novo a partir dela. Na rádio
ao vivo, a pausa só para.

## Testes automáticos

Cada app tem o seu teste: `tempo-teste` (T1–T15 + R1), `radio-teste` (R1–R22 + RT), `noticias-teste` (N1–N17 + RT) e
`conversor-teste` (C1–C18 + RT). Todos são instalados com o app.

- **PC:** `scripts/teste-info-pc.sh <apps>`. Usa Xvfb + matchbox no SERVIDOR-CASA, em paisagem e retrato.
  - O som vai para a placa ALSA falsa `snd-dummy`, carregada em `/etc/modules-load.d`.
  - `R=`/`DISP=` permitem duas rodadas ao mesmo tempo.
- **Tablet:** `scripts/teste-info-tablet.sh [apps]`.
  - Roda de `/tmp`, sob `flock /tmp/tablet-teste.lock`, com prazo.
  - Antes, confere o X e o dmesg da lima.
  - O radio-teste põe o volume (`Power Amplifier`) em 25%.
  - Os relatórios ficam em `logs/teste-info-tablet-*`.

Resultados: ver o `docs/03` (21–22/12).

## Pendências / ideias

- **Temperatura na barra/tela inicial:** o lançador não foi alterado (é arquivo comum e a rotina precisaria de
  atualização periódica sem o app aberto). O Tempo já escreve `/tmp/tempo-agora`
  (`temp<TAB>código<TAB>dia<TAB>cidade<TAB>epoch`) para um futuro chip no lançador, que precisaria também de um pedido
  leve a cada 30 min.
- O `brisa-texto` (toque longo) não conhece os campos de busca desses apps (lista NATIVOS); colar funciona pelo teclado.
- Editar as fontes de notícias pelo tablet (hoje só no `feeds.tsv` do servidor).
- Podcasts: baixar o episódio para ouvir sem rede.
