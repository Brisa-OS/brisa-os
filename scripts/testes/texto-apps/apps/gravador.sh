# gravador (F6, fork A): tela 0 = vazio; 1 = com gravações (nomes longos)
TELAS="0 1"
fixture_app() {
  rm -rf "$X/grav-vazio" "$X/grav"; mkdir -p "$X/grav-vazio" "$X/grav"
  head -c 40000 /dev/zero > "$X/grav/Reunião de condomínio sobre a reforma da fachada.ogg"
  head -c 9000 /dev/zero > "$X/grav/Ideia.ogg"
}
previa_app() { [ "$tl" = 1 ] && d=$X/grav || d=$X/grav-vazio; GRAVADOR_DIR=$d GRAVADOR_PNG=$p GRAVADOR_W=$W GRAVADOR_H=$H "$B/gravador"; }
