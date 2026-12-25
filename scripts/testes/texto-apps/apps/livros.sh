# F6 (fork B): prévia do livros — telas: 0 1
TELAS="0 1"
previa_app() { env LIVROS_TELA=$tl LIVROS_PNG=$p LIVROS_W=$W LIVROS_H=$H HOME=/tmp/home "$B/livros"; }
