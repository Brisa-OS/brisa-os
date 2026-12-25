# tocador (Música), F6: lista + painel; tela 1 = tocando a 1ª faixa; tela 2 = pasta vazia
TELAS="0 1 2"
previa_app() {
  local dir=$X/tocador; [ "$tl" = 2 ] && dir=$X/tocador-vazio
  TOCADOR_DIR=$dir TOCADOR_TELA=$tl TOCADOR_PNG=$p TOCADOR_W=$W TOCADOR_H=$H "$B/tocador"
}
fixture_app() {
  mkdir -p "$X/tocador" "$X/tocador-vazio"
  for n in "01 - Aquarela do Brasil (versão ao vivo no Theatro Municipal do Rio de Janeiro, 1985).mp3" "02 - Garota de Ipanema.mp3" "03 - Asa Branca.mp3"; do : > "$X/tocador/$n"; done
}
