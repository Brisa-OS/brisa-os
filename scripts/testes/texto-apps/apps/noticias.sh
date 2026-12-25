# F6 (fork B): prévia do noticias — telas: 0 1 2
TELAS="0 1 2"
previa_app() { env NOTICIAS_TELA=$tl NOTICIAS_PNG=$p NOTICIAS_W=$W NOTICIAS_H=$H HOME=/tmp/home "$B/noticias"; }
