/*
 * coerencia-shim.c — teste geral de coerência visual (24/12/2026). LD_PRELOAD nas prévias *_PNG do servidor (nunca vai
 * para o tablet nem para a imagem). Com COER_LOG=<arq>, anota o que cada app desenha com o cairo:
 *   F <família> <inclinação> <peso>                     cairo_select_font_face
 *   T <família> <tam> <rrggbb> <x> <y> <texto>          cairo_show_text (coordenadas do dispositivo)
 *   R <rrggbb|pat> <alfa> <x> <y> <w> <h>               cairo_fill / fill_preserve (caixa do caminho, dispositivo)
 *   A <raio>                                            cairo_arc (raio no dispositivo; cantos arredondados)
 *   P <rrggbb|pat>                                      cairo_paint
 *   I <ok|FALTA> <arquivo>                              cairo_image_surface_create_from_png / imlib_load_image
 * Só registra o que vai para uma superfície do tamanho da janela (as superfícies pequenas — ícones em cache, máscaras —
 * também passam, mas o analisador separa pela posição).
 * gcc -shared -fPIC -O2 -o coerencia-shim.so coerencia-shim.c $(pkg-config --cflags cairo) -ldl
 */
#define _GNU_SOURCE
#include <cairo/cairo.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static FILE *lf; static int ok = -1;
static int abre(void) {
    if (ok < 0) { const char *e = getenv("COER_LOG"); ok = e && *e && (lf = fopen(e, "a")) != NULL; }
    return ok;
}
#define REAL(nome, tipo) typedef __typeof__(tipo) T_##nome; static T_##nome r_##nome; if (!r_##nome) r_##nome = (tipo)dlsym(RTLD_NEXT, #nome)

/* cor atual por contexto (poucos contextos ao mesmo tempo: tabela pequena) */
typedef struct { cairo_t *c; double r, g, b, a; int pat; char fam[48]; double tam; } Est;
static Est tab[64];
static Est *est(cairo_t *c) {
    for (int i = 0; i < 64; i++) if (tab[i].c == c) return &tab[i];
    for (int i = 0; i < 64; i++) if (!tab[i].c) { tab[i].c = c; tab[i].a = 1; strcpy(tab[i].fam, "?"); tab[i].tam = 10; return &tab[i]; }
    tab[0].c = c; return &tab[0];
}
static void hex(Est *e, char *o) {
    if (e->pat) { strcpy(o, "pat"); return; }
    sprintf(o, "%02x%02x%02x", (int)lround(e->r * 255), (int)lround(e->g * 255), (int)lround(e->b * 255));
}

void cairo_set_source_rgba(cairo_t *c, double r, double g, double b, double a) {
    REAL(cairo_set_source_rgba, void (*)(cairo_t *, double, double, double, double));
    Est *e = est(c); e->r = r; e->g = g; e->b = b; e->a = a; e->pat = 0;
    r_cairo_set_source_rgba(c, r, g, b, a);
}
void cairo_set_source_rgb(cairo_t *c, double r, double g, double b) {
    REAL(cairo_set_source_rgb, void (*)(cairo_t *, double, double, double));
    Est *e = est(c); e->r = r; e->g = g; e->b = b; e->a = 1; e->pat = 0;
    r_cairo_set_source_rgb(c, r, g, b);
}
void cairo_set_source(cairo_t *c, cairo_pattern_t *p) {
    REAL(cairo_set_source, void (*)(cairo_t *, cairo_pattern_t *));
    Est *e = est(c); double r, g, b, a;
    if (cairo_pattern_get_rgba(p, &r, &g, &b, &a) == CAIRO_STATUS_SUCCESS) { e->r = r; e->g = g; e->b = b; e->a = a; e->pat = 0; }
    else e->pat = 1;
    r_cairo_set_source(c, p);
}
void cairo_set_source_surface(cairo_t *c, cairo_surface_t *s, double x, double y) {
    REAL(cairo_set_source_surface, void (*)(cairo_t *, cairo_surface_t *, double, double));
    est(c)->pat = 1; r_cairo_set_source_surface(c, s, x, y);
}
void cairo_select_font_face(cairo_t *c, const char *f, cairo_font_slant_t s, cairo_font_weight_t w) {
    REAL(cairo_select_font_face, void (*)(cairo_t *, const char *, cairo_font_slant_t, cairo_font_weight_t));
    Est *e = est(c); snprintf(e->fam, sizeof e->fam, "%s", f ? f : "?");
    for (char *p = e->fam; *p; p++) if (*p == ' ') *p = '_';
    r_cairo_select_font_face(c, f, s, w);
}
void cairo_set_font_size(cairo_t *c, double t) {
    REAL(cairo_set_font_size, void (*)(cairo_t *, double));
    est(c)->tam = t; r_cairo_set_font_size(c, t);
}
void cairo_show_text(cairo_t *c, const char *s) {
    REAL(cairo_show_text, void (*)(cairo_t *, const char *));
    if (abre() && s && *s) {
        Est *e = est(c); char h[8]; hex(e, h); double x = 0, y = 0;
        if (cairo_has_current_point(c)) cairo_get_current_point(c, &x, &y);
        cairo_user_to_device(c, &x, &y);
        double dx = e->tam, dy = 0; cairo_user_to_device_distance(c, &dx, &dy);
        double tam = sqrt(dx * dx + dy * dy);
        fprintf(lf, "T %s %.1f %s %.2f %.0f %.0f %s\n", e->fam, tam, h, e->a, x, y, s); fflush(lf);
    }
    r_cairo_show_text(c, s);
}
static void anota_fill(cairo_t *c) {
    if (!abre()) return;
    Est *e = est(c); char h[8]; hex(e, h); double x1, y1, x2, y2;
    cairo_fill_extents(c, &x1, &y1, &x2, &y2);
    cairo_user_to_device(c, &x1, &y1); cairo_user_to_device(c, &x2, &y2);
    if (x2 < x1) { double t = x1; x1 = x2; x2 = t; }
    if (y2 < y1) { double t = y1; y1 = y2; y2 = t; }
    if (x2 - x1 < 1 || y2 - y1 < 1) return;
    fprintf(lf, "R %s %.2f %.0f %.0f %.0f %.0f\n", h, e->a, x1, y1, x2 - x1, y2 - y1); fflush(lf);
}
void cairo_fill(cairo_t *c) { REAL(cairo_fill, void (*)(cairo_t *)); anota_fill(c); r_cairo_fill(c); }
void cairo_fill_preserve(cairo_t *c) { REAL(cairo_fill_preserve, void (*)(cairo_t *)); anota_fill(c); r_cairo_fill_preserve(c); }
void cairo_paint(cairo_t *c) {
    REAL(cairo_paint, void (*)(cairo_t *));
    if (abre()) { Est *e = est(c); char h[8]; hex(e, h); fprintf(lf, "P %s\n", h); fflush(lf); }
    r_cairo_paint(c);
}
void cairo_arc(cairo_t *c, double xc, double yc, double r, double a1, double a2) {
    REAL(cairo_arc, void (*)(cairo_t *, double, double, double, double, double));
    if (abre() && fabs(a2 - a1) < 1.6 && fabs(a2 - a1) > 1.5) {   /* só quartos de círculo = cantos */
        double dx = r, dy = 0; cairo_user_to_device_distance(c, &dx, &dy);
        fprintf(lf, "A %.1f\n", sqrt(dx * dx + dy * dy));
    }
    r_cairo_arc(c, xc, yc, r, a1, a2);
}
cairo_surface_t *cairo_image_surface_create_from_png(const char *f) {
    REAL(cairo_image_surface_create_from_png, cairo_surface_t *(*)(const char *));
    cairo_surface_t *s = r_cairo_image_surface_create_from_png(f);
    if (abre()) { fprintf(lf, "I %s %s\n", cairo_surface_status(s) == CAIRO_STATUS_SUCCESS ? "ok" : "FALTA", f ? f : "?"); fflush(lf); }
    return s;
}
void *imlib_load_image(const char *f) {
    REAL(imlib_load_image, void *(*)(const char *));
    void *i = r_imlib_load_image ? r_imlib_load_image(f) : NULL;
    if (abre()) { fprintf(lf, "I %s %s\n", i ? "ok" : "FALTA", f ? f : "?"); fflush(lf); }
    return i;
}
