# galeria (Imagens), F6: tela 0 = miniaturas; 1 = foto aberta (barra de botões); 2 = pasta vazia
TELAS="0 1 2"
previa_app() {
  local dir=$X/galeria; [ "$tl" = 2 ] && dir=$X/galeria-vazia
  GALERIA_DIR=$dir GALERIA_TELA=$tl GALERIA_PNG=$p GALERIA_W=$W GALERIA_H=$H "$B/galeria"
}
fixture_app() {
  mkdir -p "$X/galeria" "$X/galeria-vazia"
  python3 -c '
import sys
from PIL import Image
d = sys.argv[1]
for i, (n, c) in enumerate([("praia de copacabana ao entardecer no verão de 2026.jpg", (40, 120, 200)), ("natal.png", (200, 40, 40)), ("gato.jpg", (90, 160, 60))]):
    Image.new("RGB", (320 + 80 * i, 240), c).save(d + "/" + n)
' "$X/galeria"
}
