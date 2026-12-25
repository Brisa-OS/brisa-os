# F6 (fork B): prévia do conversor — telas: 0 1 2 3
TELAS="0 1 2 3"
previa_app() { env CONVERSOR_TELA=$tl CONVERSOR_PNG=$p CONVERSOR_W=$W CONVERSOR_H=$H HOME=/tmp/home "$B/conversor"; }
