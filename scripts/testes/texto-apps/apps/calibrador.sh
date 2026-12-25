# calibrador (calibra-toque), F6: tela cheia de sistema (sem a barra: H + 62); fases 0 início, 1 alvos, 2 ruim, 3 confirma, 4 salvo
TELAS="0 1 2 3 4"
previa_app() { CALIBRADOR_TELA=$tl CALIBRADOR_PNG=$p CALIBRADOR_W=$W CALIBRADOR_H=$((H + 62)) "$B/calibrador"; }
