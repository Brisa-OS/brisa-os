#!/bin/bash
# gera-icones-categorias.sh — ícones das categorias para o menu Iniciar da Retrô (IceWM), 24/12/2026, docs/34 §13.
# Os mesmos da Loja 3.0 e do Menu 3.0: est_icone_categoria() do estacao.h (caixa colorida + glifo branco), desenhados
# em 32 px (MenuIconSize do tema brisa-retro: sem reescala). Saída: buildroot-ext/package/icewm/icones/cat-<glifo>.png
# Roda no servidor (gcc + cairo):  ssh admin@192.168.21.22 "bash '<projeto>/scripts/gera-icones-categorias.sh'"
set -eu
P="$(cd "$(dirname "$0")/.." && pwd)"; D="$P/buildroot-ext/package/icewm/icones"; T=$(mktemp -d)
cat > "$T/g.c" <<'C'
#include "estacao.h"
int main(int argc, char **argv) {
    static const char *cats[] = {"Favoritos", "Todos", "Internet", "Escritório", "Multimídia", "Jogos", "Emuladores", "Utilitários",
                                 "Desenvolvimento", "Diagnóstico", "Segurança", "Sistema", "Outros"};
    setenv("EST_INTERFACE", "completa", 1); tema_carrega();
    for (unsigned i = 0; i < sizeof cats / sizeof *cats; i++) {
        const char *g, *cor; est_categoria(cats[i], &g, &cor);
        int t = argc > 2 ? atoi(argv[2]) : 32;
        cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, t, t); cairo_t *c = cairo_create(s);
        est_icone_categoria(c, cats[i], t / 2.0, t / 2.0, t - 2, 0);
        char p[600]; snprintf(p, sizeof p, "%s/cat-%s.png", argv[1], g); cairo_surface_write_to_png(s, p); printf("%s\n", p);
        cairo_destroy(c); cairo_surface_destroy(s);
    }
    return 0;
}
C
gcc -O1 -w -I"$P/buildroot-ext/package/comum" -o "$T/g" "$T/g.c" $(pkg-config --cflags --libs cairo) -lm
"$T/g" "$D" 32; rm -rf "$T"
