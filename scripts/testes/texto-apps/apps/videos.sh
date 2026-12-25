# videos (F6b, 24/12): só a barra do player, prévia sem X nem GStreamer (VIDEOS_TELA): arquivo local, Brisa YT
# (--rede: velocidade e legenda) e ao vivo. Em retrato (480) a barra vai para duas fileiras.
TELAS="arquivo rede vivo"
CC_EXTRA=$(pkg-config --cflags --libs gstreamer-1.0 gstreamer-video-1.0 gstreamer-allocators-1.0 egl glesv2 2>/dev/null)
previa_app() { VIDEOS_TELA=$tl VIDEOS_PNG=$p VIDEOS_W=$W VIDEOS_H=$H "$B/videos"; }
