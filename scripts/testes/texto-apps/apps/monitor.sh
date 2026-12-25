# monitor (F6, fork A): mais telas da prévia (MONITOR_TELA do monitor.c; nomes sem "-", que o analisa usa como separador)
TELAS="lista detalhe detalheok reconhecer edita novo mais painel painelativo"
previa_app() { case $tl in detalheok) t=detalhe-ok;; painelativo) t=painel-ativo;; *) t=$tl;; esac
  MONITOR_TELA=$t MONITOR_PNG=$p MONITOR_W=$W MONITOR_H=$H "$B/monitor"; }
