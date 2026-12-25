# heroes-remoto (F6b, 24/12): Heroes Remoto — janela de estado (sem configuração, reconectando, erro do servidor) e menu.
# Tela cheia: 800×480 / 480×800 (no lugar do 800×418 / 480×738 da janela comum). Sem X, rede nem GL.
# Liga com o cliente da Tela (rede, decodificadores, GL, áudio): no servidor (FFmpeg novo) o áudio é o teste-pc/audio-nulo.c.
TELAS="config conectando erro menu"
# o caminho do NAS tem espaços (o CC_EXTRA é dividido em palavras): atalho $R/nas → projeto (criado fora do namespace)
[ -n "${R:-}" ] && [ ! -e "$R/nas" ] && [ "$(id -u)" != 0 ] && ln -s "$NASP" "$R/nas" 2>/dev/null
if [ "${T_ARV:-novo}" = antes ]; then TC="$R/antes/proj-tela/src"; else TC="$R/nas/projetos/brisa-tela/cliente"; fi
if [ -n "${ARM:-}" ]; then AUD="$TC/audio.c"; else AUD="$R/nas/projetos/brisa-heroes-remoto/cliente/teste-pc/audio-nulo.c"; fi
# as libs vão de novo no fim: as fontes do CC_EXTRA entram depois das libs da TAB (ligação com --as-needed)
CC_EXTRA="-I$TC $TC/rede.c $TC/decod-lavc.c $TC/decod-vpu.c $TC/desenho-gl.c $AUD $(pkg-config --libs egl glesv2 libavcodec libavutil alsa gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0 2>/dev/null)"
previa_app() {
  if [ "$W" -gt "$H" ]; then PW=800; PH=480; else PW=480; PH=800; fi
  HEROES_CONF=$X/nada.conf HEROES_REMOTO_TELA=$tl HEROES_REMOTO_PNG=$p HEROES_REMOTO_W=$PW HEROES_REMOTO_H=$PH "$B/heroes-remoto"
}
