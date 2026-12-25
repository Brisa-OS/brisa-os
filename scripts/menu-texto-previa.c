/* menu-texto-previa — prévia PNG do menu de texto (Copiar/Colar…) num trecho de texto selecionado.
 * Compilar com -I<dir do estacao.h>; -DANTES imita o desenho do brisa-texto até 25/12 (fundo da janela + borda).
 * uso: menu-texto-previa saida.png W H [acoes: 0 = seleção comum, 1 = sem Colar, 2 = depois de Selecionar tudo, 3 = terminal] */
#include <cairo/cairo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <X11/Xlib.h>
#include "estacao.h"
#include "idioma.h"
int main(int argc, char **argv) {
    if (argc < 4) return 2;
    int W = atoi(argv[2]), H = atoi(argv[3]), modo = argc > 4 ? atoi(argv[4]) : 0;
    idioma_inicia("brisa-texto");
    tema_carrega(); est_tela(W, H);
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cairo_t *c = cairo_create(s);
    /* "app": página branca com texto (um editor) */
    est_cor(c, "#ffffff", 1); cairo_paint(c);
    est_cor(c, "#d8dde3", 1); cairo_rectangle(c, 0, 0, W, 30); cairo_fill(c);
    const char *l[] = {"Lista de compras para o Natal", "arroz, feijão, farofa, peru", "panetone e uva-passa", "(sem uva-passa no arroz!)"};
    cairo_select_font_face(c, "DejaVu Sans Mono", 0, 0); cairo_set_font_size(c, 17);
    double y0 = 150, lh = 24, cw; { cairo_text_extents_t te; cairo_text_extents(c, "m", &te); cw = te.x_advance; }
    /* seleção: "feijão" na linha 2 (col 7..13) */
    double sx = 12 + 7 * cw, sw = 6 * cw, sy = y0 + lh - 18;
    est_cor(c, "#86abd9", 1); cairo_rectangle(c, sx, sy, sw, 22); cairo_fill(c);
    for (int i = 0; i < 4; i++) { est_cor(c, "#1d1d1d", 1); cairo_move_to(c, 12, y0 + i * lh); cairo_show_text(c, l[i]); }
    est_alca(c, sx, sy + 22, T.destaque); est_alca(c, sx + sw, sy + 22, T.destaque);
    /* ações como no brisa-texto */
    const char *rot[6], *cor[6]; int n = 0;
    if (modo != 3) { rot[n] = _("Recortar"); cor[n++] = T.destaque; }
    rot[n] = _("Copiar"); cor[n++] = T.destaque;
    if (modo != 1) { rot[n] = _("Colar"); cor[n++] = T.ok; }
    if (modo != 2 && modo != 3) { rot[n] = _("Selecionar tudo"); cor[n++] = "#5b7894"; }
    rot[n] = _("Mais…"); cor[n++] = "#5b7894";
    double bw, bh; est_barra(NULL, c, 0, 0, W - 8, n, rot, cor, NULL, -1, &bw, &bh);
    double bx = sx + sw / 2 - bw / 2, by = sy - bh - 12;
    if (bx < 4) bx = 4;
    if (bx + bw > W - 4) bx = W - 4 - bw;
#ifdef ANTES
    est_cor(c, T.lateral, 1); cairo_rectangle(c, bx, by, bw, bh); cairo_fill(c);
    est_cor(c, T.destaque, 1); cairo_set_line_width(c, 2); cairo_rectangle(c, bx + 1, by + 1, bw - 2, bh - 2); cairo_stroke(c);
#endif
    est_barra(c, c, bx, by, W - 8, n, rot, cor, NULL, -1, NULL, NULL);
    cairo_surface_write_to_png(s, argv[1]);
    printf("%s: barra %.0fx%.0f em %.0f,%.0f\n", argv[1], bw, bh, bx, by);
    return 0;
}
