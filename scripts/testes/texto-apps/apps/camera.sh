# camera (F6b, fork A): tela cheia (800×480 / 480×800), sem X, V4L2 nem EGL (câmeras fictícias do CAMERA_TELA):
#   sem = nenhuma câmera; inativa = duas achadas e desativadas; duas = duas ativas + erro ao abrir; opcoes = Opções.
TELAS="sem inativa duas opcoes"
previa_app() { if [ "$W" -lt 600 ]; then W=480; H=800; else W=800; H=480; fi
  CAMERA_TELA=$tl CAMERA_PNG=$p CAMERA_W=$W CAMERA_H=$H "$B/camera"; }
