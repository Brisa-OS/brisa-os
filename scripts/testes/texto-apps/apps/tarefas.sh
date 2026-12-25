# tarefas (F6, fork A): fixture no formato todo.txt (o do texto-apps.sh usava "[ ]").
TELAS="0 1"
fixture_app() {
  rm -rf "$X/tarefas"; mkdir -p "$X/tarefas"
  printf '(A) 2026-12-20 Comprar presentes de Natal para toda a família e embrulhar\n2026-12-20 Revisar o orçamento\nx 2026-12-21 2026-12-20 Ligar para a operadora de telefonia\n' > "$X/tarefas/Casa e família.txt"
  printf '2026-12-22 Ideia\n' > "$X/tarefas/Trabalho.txt"
}
previa_app() { TAREFAS_DIR=$X/tarefas TAREFAS_TELA=$tl TAREFAS_PNG=$p TAREFAS_W=$W TAREFAS_H=$H "$B/tarefas"; }
