# bloqueio (F6, fork C): o modo --png já existia (trava = PIN com seletor, entrada = sem PIN, novo = definir PIN). Tela cheia: +62.
TELAS="trava entrada novo"
previa_app() { BLOQUEIO_DIR=/tmp/fx/bloqueio "$B/bloqueio" --png "$p" "$tl" "$W" "$((H + 62))"; }
