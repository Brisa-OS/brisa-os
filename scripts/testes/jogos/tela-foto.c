/*
 * tela-foto (20/12/2026) — foto da tela para testes automatizados, SEM o flash do "captura".
 *   tela-foto [-o ARQ.png] [-r REF.png]
 * Lê a janela raiz pelo X (XGetImage; nunca o /dev/fb0) e escreve uma linha:
 *   dominante=P lum=L dif=D
 *   P = % de pixels da cor mais comum (4 bits por canal): ≥ 98 = tela lisa (preta, branca ou de uma cor só)
 *   L = luminância média 0–255
 *   D = % de pixels diferentes da foto REF.png (|Δ| > 24 em algum canal); -1 sem -r
 *   -p X,Y (22/12, até 8 vezes): acrescenta " px=R,G,B" (cor do pixel) para cada ponto, na ordem
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cairo/cairo.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int bits(unsigned long m) { int s = 0; if (!m) return 0; while (!(m & 1)) { m >>= 1; s++; } return s; }

int main(int argc, char **argv) {
    const char *saida = NULL, *ref = NULL; int o, px_x[8], px_y[8], npx = 0;
    while ((o = getopt(argc, argv, "o:r:p:")) != -1) {
        if (o == 'o') saida = optarg; else if (o == 'r') ref = optarg;
        else if (o == 'p' && npx < 8 && sscanf(optarg, "%d,%d", &px_x[npx], &px_y[npx]) == 2) npx++;
        else return 2;
    }
    Display *d = XOpenDisplay(NULL); if (!d) { fprintf(stderr, "tela-foto: sem X\n"); return 1; }
    int scr = DefaultScreen(d); int W = DisplayWidth(d, scr), H = DisplayHeight(d, scr);
    XImage *im = XGetImage(d, RootWindow(d, scr), 0, 0, W, H, AllPlanes, ZPixmap);
    if (!im) { fprintf(stderr, "tela-foto: XGetImage falhou\n"); return 1; }
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
    unsigned char *p = cairo_image_surface_get_data(s); int st = cairo_image_surface_get_stride(s);
    int sr = bits(im->red_mask), sg = bits(im->green_mask), sb = bits(im->blue_mask);
    unsigned long mr = im->red_mask >> sr, mg = im->green_mask >> sg, mb = im->blue_mask >> sb;
    static unsigned hist[4096]; double lum = 0;
    for (int y = 0; y < H; y++) {
        uint32_t *l = (uint32_t *)(p + y * st);
        for (int x = 0; x < W; x++) {
            unsigned long px;
            if (im->bits_per_pixel == 16) px = ((uint16_t *)(im->data + y * im->bytes_per_line))[x];
            else if (im->bits_per_pixel == 32) px = ((uint32_t *)(im->data + y * im->bytes_per_line))[x];
            else px = XGetPixel(im, x, y);
            unsigned r = ((px >> sr) & mr) * 255 / (mr ? mr : 1), g = ((px >> sg) & mg) * 255 / (mg ? mg : 1), b = ((px >> sb) & mb) * 255 / (mb ? mb : 1);
            l[x] = (r << 16) | (g << 8) | b;
            hist[((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4)]++;
            lum += 0.299 * r + 0.587 * g + 0.114 * b;
        }
    }
    cairo_surface_mark_dirty(s); XDestroyImage(im); XCloseDisplay(d);
    unsigned m = 0; for (int i = 0; i < 4096; i++) if (hist[i] > m) m = hist[i];
    double dif = -1;
    if (ref) {
        cairo_surface_t *r = cairo_image_surface_create_from_png(ref);
        if (cairo_surface_status(r) == CAIRO_STATUS_SUCCESS && cairo_image_surface_get_width(r) == W && cairo_image_surface_get_height(r) == H) {
            unsigned char *q = cairo_image_surface_get_data(r); int sq = cairo_image_surface_get_stride(r); long n = 0;
            for (int y = 0; y < H; y++) {
                uint32_t *a = (uint32_t *)(p + y * st), *b = (uint32_t *)(q + y * sq);
                for (int x = 0; x < W; x++) {
                    int dr = (int)((a[x] >> 16) & 255) - (int)((b[x] >> 16) & 255), dg = (int)((a[x] >> 8) & 255) - (int)((b[x] >> 8) & 255), db = (int)(a[x] & 255) - (int)(b[x] & 255);
                    if (abs(dr) > 24 || abs(dg) > 24 || abs(db) > 24) n++;
                }
            }
            dif = 100.0 * n / ((double)W * H);
        }
        cairo_surface_destroy(r);
    }
    if (saida && cairo_surface_write_to_png(s, saida) != CAIRO_STATUS_SUCCESS) { fprintf(stderr, "tela-foto: não gravei %s\n", saida); return 1; }
    printf("dominante=%.1f lum=%.0f dif=%.1f", 100.0 * m / ((double)W * H), lum / ((double)W * H), dif);
    for (int i = 0; i < npx; i++) {
        uint32_t c = 0; if (px_x[i] >= 0 && px_y[i] >= 0 && px_x[i] < W && px_y[i] < H) c = ((uint32_t *)(p + px_y[i] * st))[px_x[i]];
        printf(" px=%u,%u,%u", (c >> 16) & 255, (c >> 8) & 255, c & 255);
    }
    printf("\n");
    cairo_surface_destroy(s);
    return 0;
}
