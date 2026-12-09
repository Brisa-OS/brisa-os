/*
 * captura 1.0: captura de tela SEGURA da Estação A13.
 *   captura [SEGUNDOS]     espera (opcional) e salva /root/Imagens/Capturas/captura-AAAAMMDD-HHMMSS.png
 * Lê a tela pelo próprio servidor X (XGetImage na janela raiz): nunca o /dev/fb0 com o X rodando
 * (isso coincidiu com travamentos, 25/11). Confirma com um "flash" branco de 120 ms.
 * Atalho: Home + Volume − (daemon teclas).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cairo/cairo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>

static int bits(unsigned long m) { int s = 0; if (!m) return 0; while (!(m & 1)) { m >>= 1; s++; } return s; }
int main(int argc, char **argv) {
    if (argc > 1) sleep(atoi(argv[1]));
    Display *d = XOpenDisplay(NULL); if (!d) { fprintf(stderr, "captura: sem X\n"); return 1; }
    int scr = DefaultScreen(d); Window raiz = RootWindow(d, scr);
    int W = DisplayWidth(d, scr), H = DisplayHeight(d, scr);
    XImage *im = XGetImage(d, raiz, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!im) { fprintf(stderr, "captura: XGetImage falhou\n"); return 1; }
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
    unsigned char *p = cairo_image_surface_get_data(s); int st = cairo_image_surface_get_stride(s);
    int sr = bits(im->red_mask), sg = bits(im->green_mask), sb = bits(im->blue_mask);
    unsigned long mr = im->red_mask >> sr, mg = im->green_mask >> sg, mb = im->blue_mask >> sb;
    for (int y = 0; y < H; y++) {
        uint32_t *o = (uint32_t *)(p + y * st);
        for (int x = 0; x < W; x++) {   /* funciona em 16 e 24 bits */
            unsigned long px = XGetPixel(im, x, y);
            unsigned r = ((px >> sr) & mr) * 255 / (mr ? mr : 1), g = ((px >> sg) & mg) * 255 / (mg ? mg : 1), b = ((px >> sb) & mb) * 255 / (mb ? mb : 1);
            o[x] = (r << 16) | (g << 8) | b;
        }
    }
    cairo_surface_mark_dirty(s); XDestroyImage(im);
    mkdir("/root/Imagens", 0755); mkdir("/root/Imagens/Capturas", 0755);
    char arq[160]; time_t t = time(NULL); struct tm *tm = localtime(&t);
    strftime(arq, sizeof arq, "/root/Imagens/Capturas/captura-%Y%m%d-%H%M%S.png", tm);
    int ok = cairo_surface_write_to_png(s, arq) == CAIRO_STATUS_SUCCESS; cairo_surface_destroy(s);
    if (!ok) { fprintf(stderr, "captura: não consegui gravar %s\n", arq); return 1; }
    sync();
    /* flash branco: janela override-redirect por 120 ms */
    XSetWindowAttributes a = {0}; a.override_redirect = True; a.background_pixel = WhitePixel(d, scr);
    Window f = XCreateWindow(d, raiz, 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel, &a);
    XMapRaised(d, f); XFlush(d); usleep(120000); XDestroyWindow(d, f); XCloseDisplay(d);
    printf("%s\n", arq);
    return 0;
}
