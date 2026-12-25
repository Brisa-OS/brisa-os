# F6 (fork B): prévia do qr — telas: 0 1 2
TELAS="0 1 2"
previa_app() { env QR_TELA=$tl QR_PNG=$p QR_W=$W QR_H=$H HOME=/tmp/home "$B/qr"; }
