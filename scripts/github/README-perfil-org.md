<p align="center"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/banner.png" alt="Brisa OS: um tablet de 2012 transformado num PDA moderno" width="100%"></p>

<p align="center">
<b>Um sistema Linux leve, feito para o dedo, para dar vida nova a tablets parados na gaveta.</b><br>
<sub>🇺🇸 A lightweight, finger-first Linux system to bring forgotten tablets back to life. <a href="#-english">Read in English ↓</a></sub>
</p>

<p align="center">
  <a href="https://github.com/Brisa-OS/brisa-os/releases/latest"><img alt="estável" src="https://img.shields.io/github/v/release/Brisa-OS/brisa-os?label=est%C3%A1vel&color=2ea44f"></a>
  <img alt="~35 MB" src="https://img.shields.io/badge/sistema-~35%20MB-1f6feb">
  <img alt="3% de CPU em repouso" src="https://img.shields.io/badge/CPU%20em%20repouso-3%25-1f6feb">
  <img alt="100+ apps" src="https://img.shields.io/badge/loja-100%2B%20apps-8250df">
  <img alt="Linux 6.12" src="https://img.shields.io/badge/Linux-6.12-555">
  <img alt="GPL" src="https://img.shields.io/badge/licen%C3%A7a-GPL-555">
</p>

**O Brisa** roda num tablet **Ainol Novo 7 Rainbow** de 2012: Allwinner A13, **1 núcleo a 1 GHz, 512 MB de RAM**,
tela 800×480. O Android desistiu dele; o Brisa o transforma num "PDA moderno" para o dia a dia, com o pesado
(navegador moderno, YouTube, jogos grandes) num servidor de casa.

| 🪶 ~35 MB | 💤 3% de CPU | 🛍️ 100+ apps | 🧩 4 interfaces | 🔁 A/B + kernel pela rede | 🎬 720p H.264 | 🌐 pt · en |
|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
| o sistema inteiro | em repouso | na loja, fora da imagem | Completa · Clássica · Sob Medida · Retrô | sem cabo | VPU de hardware | interface |

<table>
<tr>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/interface-completa.png" alt="Completa"><br><sub>Completa</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/interface-classica.png" alt="Clássica"><br><sub>Clássica</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/interface-retro.png" alt="Retrô"><br><sub>Retrô</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/interface-sobmedida.png" alt="Sob Medida"><br><sub>Sob Medida</sub></td>
</tr>
<tr>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/app-loja.png" alt="Loja"><br><sub>Loja</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/app-menu.png" alt="Menu iniciar"><br><sub>Menu iniciar</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/app-arquivos.png" alt="Arquivos"><br><sub>Arquivos</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/app-navegador.png" alt="Navegador Brisa"><br><sub>Navegador Brisa</sub></td>
</tr>
<tr>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/app-monitor.png" alt="Monitor"><br><sub>Monitor</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/app-livros.png" alt="Livros"><br><sub>Livros</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/app-tempo.png" alt="Tempo"><br><sub>Tempo</sub></td>
<td align="center" width="25%"><img src="https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/docs/imagens/jogo-imperios.png" alt="Brisa Impérios"><br><sub>Brisa Impérios</sub></td>
</tr>
</table>

<p align="center"><sub>Capturas reais do tablet (800×480). Papel de parede: <i>Recife Cósmico</i>, NASA, ESA e STScI (CC BY 4.0). Mais na <a href="https://github.com/Brisa-OS/brisa-os#galeria">galeria do brisa-os</a>.</sub></p>

## Comece aqui

| | |
|---|---|
| **[brisa-os](https://github.com/Brisa-OS/brisa-os)** | o sistema completo, os scripts de build e as versões **estável** e **instável** |
| **[brisa-loja](https://github.com/Brisa-OS/brisa-loja)** | a loja de apps e o guia **"crie a sua própria loja"** |
| **[O Brisa roda no meu tablet?](https://github.com/Brisa-OS/brisa-os/blob/main/docs/15-compatibilidade.md)** | quais processadores são mais fáceis de adaptar |
| **[Portar para outra placa](https://github.com/Brisa-OS/brisa-os/blob/main/docs/16-portar-para-outra-placa.md)** | levar o Brisa para outro tablet |

## Por que é diferente

- 🪶 **Leve de verdade:** C + cairo + Xlib, sem toolkit; cada app tem poucas centenas de KB e o sistema fica em 3% de CPU parado.
- 👆 **Feito para o dedo:** alvos grandes, apps em tela cheia, três teclados na tela feitos por nós, retrato e
  paisagem, toque longo para copiar e colar em todo lugar. Nada depende de mouse.
- 🛡️ **Difícil de quebrar:** atualização A/B pela Wi-Fi com volta automática, kernel novo por `kexec`, vigias da
  Wi-Fi, da tela e da área de boot, guarda da bateria.
- 🏠 **O pesado fica em casa:** navegador, YouTube, Heroes III e notícias rodam em contêineres Docker no seu
  servidor; o tablet só mostra.
- 📖 **Aberto:** todo o código, o diário de cada problema resolvido e imagens prontas para gravar.

## Programas

Cada programa tem repositório próprio (cópia sincronizada do `brisa-os`), com README em português e em inglês.

| Interface | Apps | Sistema |
|---|---|---|
| [brisa-base](https://github.com/Brisa-OS/brisa-base) — biblioteca comum | [brisa-arquivos](https://github.com/Brisa-OS/brisa-arquivos) — arquivos | [brisa-wifi](https://github.com/Brisa-OS/brisa-wifi) — Wi-Fi |
| [brisa-inicio](https://github.com/Brisa-OS/brisa-inicio) — tela inicial | [brisa-galeria](https://github.com/Brisa-OS/brisa-galeria) — imagens | [brisa-energia](https://github.com/Brisa-OS/brisa-energia) — energia |
| [brisa-menu](https://github.com/Brisa-OS/brisa-menu) — menu iniciar | [brisa-musica](https://github.com/Brisa-OS/brisa-musica) — música | [brisa-toque](https://github.com/Brisa-OS/brisa-toque) — toque |
| [brisa-alternador](https://github.com/Brisa-OS/brisa-alternador) — troca de apps | [brisa-videos](https://github.com/Brisa-OS/brisa-videos) — vídeos | [brisa-botoes](https://github.com/Brisa-OS/brisa-botoes) — botões |
| [brisa-configuracoes](https://github.com/Brisa-OS/brisa-configuracoes) — configurações | [brisa-calculadora](https://github.com/Brisa-OS/brisa-calculadora) — calculadora | [brisa-captura](https://github.com/Brisa-OS/brisa-captura) — captura de tela |
| [brisa-teclado](https://github.com/Brisa-OS/brisa-teclado) — teclado | [brisa-calendario](https://github.com/Brisa-OS/brisa-calendario) — calendário | [brisa-copiar-colar](https://github.com/Brisa-OS/brisa-copiar-colar) — copiar e colar |
| [brisa-painel](https://github.com/Brisa-OS/brisa-painel) — terminal em toque | [brisa-relogio](https://github.com/Brisa-OS/brisa-relogio) — relógio | [brisa-armazenamento](https://github.com/Brisa-OS/brisa-armazenamento) — armazenamento |
| [brisa-loja](https://github.com/Brisa-OS/brisa-loja) — loja de apps | [brisa-controle](https://github.com/Brisa-OS/brisa-controle) — controle de jogos | [brisa-sobre](https://github.com/Brisa-OS/brisa-sobre) — sobre |
| [brisa-interfaces](https://github.com/Brisa-OS/brisa-interfaces) — Clássica, Retrô e Sob Medida | [brisa-ponte](https://github.com/Brisa-OS/brisa-ponte) — SSH / RDP | [brisa-backup](https://github.com/Brisa-OS/brisa-backup) — backup |
| [brisa-texto](https://github.com/Brisa-OS/brisa-texto) — campos de texto e Copiados | [brisa-vpn](https://github.com/Brisa-OS/brisa-vpn) — VPN | [brisa-vnc](https://github.com/Brisa-OS/brisa-vnc) — VNC |
| [brisa-avisos](https://github.com/Brisa-OS/brisa-avisos) — central de avisos | [brisa-livros](https://github.com/Brisa-OS/brisa-livros) — livros e quadrinhos | [brisa-usb](https://github.com/Brisa-OS/brisa-usb) — modos do cabo USB |
| [brisa-bloqueio](https://github.com/Brisa-OS/brisa-bloqueio) — bloqueio com PIN | [brisa-notas](https://github.com/Brisa-OS/brisa-notas) — notas | [brisa-monitor](https://github.com/Brisa-OS/brisa-monitor) — vigia da rede de casa |
| [brisa-luz-noturna](https://github.com/Brisa-OS/brisa-luz-noturna) — luz noturna | [brisa-tarefas](https://github.com/Brisa-OS/brisa-tarefas) — tarefas | [brisa-senhas](https://github.com/Brisa-OS/brisa-senhas) — cofre KeePass |
| [brisa-entrada](https://github.com/Brisa-OS/brisa-entrada) — tela de entrada (protótipo) | [brisa-contatos](https://github.com/Brisa-OS/brisa-contatos) — contatos | [brisa-compartilhar](https://github.com/Brisa-OS/brisa-compartilhar) — arquivos com o celular |
|  | [brisa-gravador](https://github.com/Brisa-OS/brisa-gravador) — gravador de voz | [brisa-qr](https://github.com/Brisa-OS/brisa-qr) — código QR |
|  |  | [brisa-camera](https://github.com/Brisa-OS/brisa-camera) — câmera |

| Servidor de casa | Jogos |
|---|---|
| [brisa-tela](https://github.com/Brisa-OS/brisa-tela) — Navegador Brisa (Firefox no servidor) | [brisa-imperios](https://github.com/Brisa-OS/brisa-imperios) — estratégia em tempo real para toque |
| [brisa-yt](https://github.com/Brisa-OS/brisa-yt) — YouTube leve | [brisa-masmorra](https://github.com/Brisa-OS/brisa-masmorra) — RPG de masmorra |
| [brisa-info](https://github.com/Brisa-OS/brisa-info) — tempo, notícias, rádio e câmbio | [brisa-cobrinha](https://github.com/Brisa-OS/brisa-cobrinha) — cobrinha |
| [brisa-heroes-remoto](https://github.com/Brisa-OS/brisa-heroes-remoto) — Heroes III no servidor | [brisa-jogos](https://github.com/Brisa-OS/brisa-jogos) — clássicos em motores livres |

## Autores

Criado em parceria por **Alan Grossi** e **Claude** (Anthropic), em 2026. Ideias, relatos de defeito e "roda no meu
tablet também!" são bem-vindos nas [issues](https://github.com/Brisa-OS/brisa-os/issues).

---

<details>
<summary><b>🇺🇸 English</b></summary>

## 🇺🇸 English

**Brisa** ("breeze" in Portuguese) runs on a 2012 **Ainol Novo 7 Rainbow** tablet: Allwinner A13, **one core at
1 GHz, 512 MB of RAM**, 800×480 screen. Android gave up on it; Brisa turns it into a "modern PDA" for everyday tasks,
with the heavy lifting (modern web, YouTube, big games) done by a server at home.

- 🪶 **~35 MB** whole system · 💤 **3%** idle CPU · 🛍️ **100+ apps** in the store, out of the image
- 🧩 **4 interfaces** (Full, Classic, Custom and Retro) · 🔁 **A/B updates over Wi-Fi**, kernel included
- 🎬 **720p** video on the hardware decoder · 🌐 interface in **Portuguese and English**

**Why it is different:** truly light (C + cairo + Xlib, no toolkit); made for fingers (big targets, full-screen apps,
our own on-screen keyboards, long press to copy and paste); hard to break (A/B updates with automatic rollback,
watchdogs, battery guard); heavy work stays at home (browser, YouTube, Heroes III and news in Docker containers on
your own server); open (all the code, the engineering diary and ready-to-flash images).

**Start here:** [brisa-os](https://github.com/Brisa-OS/brisa-os/blob/main/README.en.md) (the system, **stable** and
**unstable** downloads) · [brisa-loja](https://github.com/Brisa-OS/brisa-loja/blob/main/README.en.md) (the store and
the **"create your own store"** guide) · [will Brisa run on my tablet?](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/compatibility.md)
· [porting](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/porting.md)

Each program has its own repository (tables above; names are in Portuguese), with the README in Portuguese
(`README.md`) and in English (`README.en.md`).

Created together by **Alan Grossi** and **Claude** (Anthropic), 2026.

</details>
