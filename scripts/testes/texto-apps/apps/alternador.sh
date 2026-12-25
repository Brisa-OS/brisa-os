# alternador (F6, fork C): janelas de exemplo fixas; tela 1 = nenhum app aberto. Tela cheia (override-redirect): +62 px.
TELAS="0 1"
previa_app() { ALTERNADOR_TELA=$tl ALTERNADOR_PNG=$p ALTERNADOR_W=$W ALTERNADOR_H=$((H + 62)) "$B/alternador"; }
