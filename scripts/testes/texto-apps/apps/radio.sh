# F6 (fork B): prévia do radio — telas: 0 1 2
TELAS="0 1 2"
previa_app() { env RADIO_TELA=$tl RADIO_PNG=$p RADIO_W=$W RADIO_H=$H HOME=/tmp/home "$B/radio"; }
