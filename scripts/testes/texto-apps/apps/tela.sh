# tela (Navegador Brisa, F6b 24/12): prévia sem X nem rede (TELA_PNG do tela.c); não lê o /mnt/sd/tela.conf
TELAS="principal semservidor semconexao estat endereco campo senha conf menu"
previa_app() { env TELA_TELA=$tl TELA_PNG=$p TELA_W=$W TELA_H=$H HOME=$X "$B/tela"; }
