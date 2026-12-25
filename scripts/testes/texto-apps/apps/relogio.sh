# relogio: abas 0–3, formulário e a tela do alarme tocando; dois alarmes de exemplo (um com nome comprido)
TELAS="0 1 2 3 form toque"
fixture_app() {
  mkdir -p $X/relogio
  printf '1\t07:00\t62\t1\tTrabalho\n2\t21:30\t127\t0\tRemédio da pressão depois do jantar\n' > $X/relogio/alarmes.txt
}
previa_app() {
  case $tl in form) export REL_FORM=1;; toque) export REL_TOQUE=alarme;; *) export REL_ABA=$tl;; esac
  RELOGIO_DIR=$X/relogio HOME=$X/relogio REL_PNG=$p REL_W=$W REL_H=$H "$B/relogio"
}
