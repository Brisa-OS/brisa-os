# App de vídeos online (YouTube) — desenho para decidir depois (17/12/2026)

Pedido do Alan (17/12): "pense em um app exclusivo para Youtube, aproveitando o processamento do nosso servidor, mas
com um APP separado [...] mantemos esse [Tela Remota] generalista, e depois pensamos em um só para o Youtube."

## Por que um app separado

Na Tela Remota o YouTube roda dentro do Firefox do servidor e chega ao tablet como **vídeo da tela**: a página é
decodificada no servidor, recapturada, codificada de novo e decodificada no tablet. Funciona, mas:
- gasta CPU no servidor (Firefox + YouTube + x264) e imagem de segunda geração no tablet;
- o player do YouTube sem login para depois de 40–60 s ("Something went wrong", 17/12);
- a interface é a do site (feita para mouse e telas grandes).

No app próprio o tablet toca **o vídeo em si** (H.264 até 480p) pelo VPU, como o app Vídeos 3.0 já faz com arquivos
(720p a 24 q/s aprovado em 16/12), com interface de toque nossa.

## Desenho

```
tablet (app nativo, C + cairo + estacao.h)            servidor SERVIDOR-CASA (mesmo contêiner ou outro)
  busca / inscrições / histórico   --- HTTP JSON --->  serviço "tubo": yt-dlp (biblioteca Python)
  lista com miniaturas (JPEG pequeno) <------------    busca, metadados, miniaturas reduzidas (320x180)
  tocar                             --- /video?id= ->  escolhe H.264 ≤ 480p + AAC/Opus; remux (ffmpeg -c copy)
  VPU (v4l2slh264dec) + som         <--- MPEG-TS ---   em fluxo contínuo; transcodifica só se não houver H.264
```

- **Servidor:** `yt-dlp` resolve o vídeo (inclui as defesas do YouTube, atualizado pelo `pip`); `ffmpeg` só remuxa
  (sem recodificar = quase zero de CPU). Busca e listas pelo próprio yt-dlp (`ytsearch20:`).
- **Tablet:** reaproveita o tocador do Vídeos 3.0 (pipeline GStreamer do VPU); avançar/voltar por faixa de tempo
  (o servidor aceita `?t=`); tela cheia por padrão; tela não apaga enquanto toca.
- **Conta Google:** opcional; cookies só no servidor (arquivo fora do projeto), nunca no tablet nem no Git.
- **Leveza:** a lista é JSON + JPEG pequeno; o vídeo vem pronto para o VPU (Baseline/Main ≤ 480p).

## Nome e repositório (a decidir)

Sugestão seguindo a regra "marca + função": **Brisa Vídeos Online** (ou "Brisa YT"), repositório `brisa-yt`, como
projeto à parte em `projetos/` (servidor + cliente), igual ao `brisa-tela`.

## Perguntas para o Alan

1. Nome: "Brisa YT" ou outro?
2. Conta Google: usar (inscrições, histórico) ou só busca anônima?
3. Mesmo servidor (SERVIDOR-CASA) e mesmo contêiner, ou contêiner separado?
