# avisos (F6, fork A): tela 0 = vazia (texto de ajuda), 1 = lista (formato seq⇥tempo⇥origem⇥nivel⇥texto em avisos.txt)
TELAS="0 1"
fixture_app() {
  rm -rf "$X/avisos" "$X/avisos-vazio"; mkdir -p "$X/avisos" "$X/avisos-vazio"; t=$(date +%s)
  printf '1\t%s\tsistema\tinfo\tAtualização do sistema disponível: build 20261224 com melhorias na tela inicial e no menu iniciar\n2\t%s\tbateria\talerta\tBateria em 5%%: ligue o carregador\n3\t%s\tMonitor de recursos\tinfo\tpve2 voltou ao ar depois de 12 minutos fora\n' $((t-7200)) $((t-600)) $((t-60)) > "$X/avisos/avisos.txt"
  echo 1 > "$X/avisos/avisos.lido"
}
previa_app() { [ "$tl" = 1 ] && d=$X/avisos || d=$X/avisos-vazio; AVISOS_DIR=$d AVISOS_PNG=$p AVISOS_W=$W AVISOS_H=$H "$B/avisos"; }
