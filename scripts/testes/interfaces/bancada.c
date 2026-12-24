/* bancada.c (22/12/2026, docs/34-interfaces.md): onde está o custo de desenhar uma tela 800x480 no A13.
 * Mede, em ms por operação: fontconfig + 1º texto, texto já aquecido, preenchimento, degradê, cartões
 * arredondados (cairo/pixman, que já usa NEON em assembly), e as mesmas rotinas em C puro e em NEON
 * (intrínsecos) para comparar; e, com DISPLAY, a ida ao X (XPutImage e XCopyArea de 800x480).
 * Compilar: arm-linux-gcc -O2 -mfpu=neon -mfloat-abi=hard -o bancada bancada.c $(pkg-config --cflags --libs cairo x11) -lm */
#include <cairo.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <arm_neon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <math.h>

#define W 800
#define H 480
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
#define MEDE(nome, n, ...) do { double _t = agora(); for (int _k = 0; _k < (n); _k++) { __VA_ARGS__; } \
    printf("%-34s %8.2f ms\n", nome, (agora() - _t) / (n)); fflush(stdout); } while (0)

static void cartao(cairo_t *c, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(c);
    cairo_arc(c, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(c, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(c, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(c, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(c);
}

/* degradê vertical 565: C puro */
static void degrade_c(uint16_t *p, uint16_t a, uint16_t b) {
    for (int y = 0; y < H; y++) {
        int t = y * 256 / H;
        int r = (((a >> 11) * (256 - t)) + ((b >> 11) * t)) >> 8, g = ((((a >> 5) & 63) * (256 - t)) + (((b >> 5) & 63) * t)) >> 8,
            bl = (((a & 31) * (256 - t)) + ((b & 31) * t)) >> 8;
        uint16_t c = r << 11 | g << 5 | bl; uint16_t *l = p + y * W;
        for (int x = 0; x < W; x++) l[x] = c;
    }
}
/* o mesmo com NEON (8 pixels por instrução de gravação) */
static void degrade_neon(uint16_t *p, uint16_t a, uint16_t b) {
    for (int y = 0; y < H; y++) {
        int t = y * 256 / H;
        int r = (((a >> 11) * (256 - t)) + ((b >> 11) * t)) >> 8, g = ((((a >> 5) & 63) * (256 - t)) + (((b >> 5) & 63) * t)) >> 8,
            bl = (((a & 31) * (256 - t)) + ((b & 31) * t)) >> 8;
        uint16x8_t v = vdupq_n_u16(r << 11 | g << 5 | bl); uint16_t *l = p + y * W;
        for (int x = 0; x < W; x += 32) { vst1q_u16(l + x, v); vst1q_u16(l + x + 8, v); vst1q_u16(l + x + 16, v); vst1q_u16(l + x + 24, v); }
    }
}
/* mistura 50% de um retângulo (vidro do dock): C puro x NEON */
static void vidro_c(uint16_t *p, int x0, int y0, int w, int h) {
    for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) {
        uint16_t s = p[y * W + x]; p[y * W + x] = ((s >> 1) & 0x7bef) + 0x4208;   /* 50% com cinza claro */
    }
}
static void vidro_neon(uint16_t *p, int x0, int y0, int w, int h) {
    uint16x8_t m = vdupq_n_u16(0x7bef), k = vdupq_n_u16(0x4208);
    for (int y = y0; y < y0 + h; y++) { uint16_t *l = p + y * W + x0; int x = 0;
        for (; x + 8 <= w; x += 8) vst1q_u16(l + x, vaddq_u16(vandq_u16(vshrq_n_u16(vld1q_u16(l + x), 1), m), k));
        for (; x < w; x++) l[x] = ((l[x] >> 1) & 0x7bef) + 0x4208; }
}

int main(void) {
    static uint16_t buf[W * H] __attribute__((aligned(16))), buf2[W * H] __attribute__((aligned(16)));
    printf("# bancada 800x480, %s\n", getenv("DISPLAY") ? "com X" : "sem X");
    cairo_surface_t *s16 = cairo_image_surface_create(CAIRO_FORMAT_RGB16_565, W, H);
    cairo_surface_t *s32 = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t *c = cairo_create(s16), *c32 = cairo_create(s32);
    double t = agora();
    cairo_select_font_face(c, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(c, 18);
    cairo_move_to(c, 10, 30); cairo_show_text(c, "Aplicativos 12:34");
    printf("%-34s %8.2f ms\n", "fontconfig + 1o texto (frio)", agora() - t);
    MEDE("texto 20 rotulos (quente)", 20, for (int j = 0; j < 20; j++) { cairo_move_to(c, 10, 30 + j * 20); cairo_show_text(c, "Configuracoes do tablet"); });
    MEDE("cairo preencher tela 565", 50, cairo_set_source_rgb(c, .2, .3, .4); cairo_paint(c));
    MEDE("cairo preencher tela ARGB32", 50, cairo_set_source_rgb(c32, .2, .3, .4); cairo_paint(c32));
    cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(g, 0, .1, .2, .5); cairo_pattern_add_color_stop_rgb(g, 1, .4, .1, .3);
    MEDE("cairo degrade tela 565", 20, cairo_set_source(c, g); cairo_paint(c));
    MEDE("cairo degrade tela ARGB32", 20, cairo_set_source(c32, g); cairo_paint(c32));
    MEDE("cairo 24 cartoes arredond.+sombra", 10,
        for (int j = 0; j < 24; j++) { double x = 20 + (j % 6) * 128, y = 60 + (j / 6) * 100;
            cairo_set_source_rgba(c, 0, 0, 0, .15); cartao(c, x + 2, y + 3, 112, 88, 14); cairo_fill(c);
            cairo_set_source_rgb(c, .95, .96, .98); cartao(c, x, y, 112, 88, 14); cairo_fill(c); });
    MEDE("cairo vidro 50% 600x110", 20, cairo_set_source_rgba(c, .9, .9, .9, .5); cairo_rectangle(c, 100, 360, 600, 110); cairo_fill(c));
    MEDE("C puro degrade 565", 50, degrade_c(buf, 0x1234, 0xa18c));
    MEDE("NEON degrade 565", 50, degrade_neon(buf, 0x1234, 0xa18c));
    MEDE("C puro vidro 600x110", 50, vidro_c(buf, 100, 360, 600, 110));
    MEDE("NEON vidro 600x110", 50, vidro_neon(buf, 100, 360, 600, 110));
    MEDE("memcpy tela 565 (768 KB)", 50, memcpy(buf2, buf, sizeof buf));
    if (getenv("DISPLAY")) {
        Display *d = XOpenDisplay(NULL);
        if (d) {
            int scr = DefaultScreen(d), dep = DefaultDepth(d, scr);
            printf("# X: profundidade %d\n", dep);
            Window w = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, 0);
            XSetWindowAttributes at = { .override_redirect = True }; XChangeWindowAttributes(d, w, CWOverrideRedirect, &at);
            XMapRaised(d, w); XSync(d, False); GC gc = XCreateGC(d, w, 0, NULL);
            Pixmap pm = XCreatePixmap(d, w, W, H, dep);
            if (dep == 16) {
                XImage *im = XCreateImage(d, DefaultVisual(d, scr), 16, ZPixmap, 0, (char *)buf, W, H, 16, 0);
                MEDE("XPutImage 800x480 -> janela", 20, XPutImage(d, w, gc, im, 0, 0, 0, 0, W, H); XSync(d, False));
                MEDE("XPutImage 800x480 -> pixmap", 20, XPutImage(d, pm, gc, im, 0, 0, 0, 0, W, H); XSync(d, False));
                im->data = NULL; XDestroyImage(im);
            }
            MEDE("XCopyArea pixmap -> janela", 20, XCopyArea(d, pm, w, gc, 0, 0, W, H, 0, 0); XSync(d, False));
            MEDE("XFillRectangle tela inteira", 20, XFillRectangle(d, w, gc, 0, 0, W, H); XSync(d, False));
            XFreePixmap(d, pm); XDestroyWindow(d, w); XCloseDisplay(d);
        }
    }
    cairo_pattern_destroy(g); cairo_destroy(c); cairo_destroy(c32); cairo_surface_destroy(s16); cairo_surface_destroy(s32);
    return 0;
}
