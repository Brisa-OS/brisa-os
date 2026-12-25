# F6 (fork B): prévia do calculadora — telas: 0
TELAS="0"
previa_app() { env CALCULADORA_TELA=$tl CALCULADORA_PNG=$p CALCULADORA_W=$W CALCULADORA_H=$H HOME=/tmp/home "$B/calculadora"; }
