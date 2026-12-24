/*
 * botoes-tela: pequenos botões sempre visíveis (override-redirect, sempre por cima) que
 * executam comandos. Uso: botoes-tela X Y "rótulo|comando" ["rótulo|comando" ...]
 * Ex.: botoes-tela 600 0 "Teclado|teclado" "Dir|botao-direito"
 * Rótulo "@nome" desenha o ícone /usr/share/estacao/icones/botoes/nome.png.
 * BOTAO_L / BOTAO_A: largura/altura (padrão 96x34). BOTAO_M: margem de toque (px) em volta
 * da caixa: a janela (área que aceita o toque) fica maior que o botão desenhado.
 */
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define MAXB 8
typedef struct { Window w; char rot[32], cmd[256]; cairo_surface_t *ico; } Bt;
static Bt b[MAXB]; static int nb;
static Display *d; static XftFont *f; static XftColor ct; static int scr;
static unsigned long cbt, cap; static int marg;
static unsigned long cor(const char *s) { XColor c; XParseColor(d, DefaultColormap(d, scr), s, &c); XAllocColor(d, DefaultColormap(d, scr), &c); return c.pixel; }
static void desenha(Bt *x, int ap) {
    XWindowAttributes a; XGetWindowAttributes(d, x->w, &a);
    XSetWindowBackground(d, x->w, ap ? cap : cbt); XClearWindow(d, x->w);
    if (x->ico) {
        cairo_surface_t *s = cairo_xlib_surface_create(d, x->w, DefaultVisual(d, scr), a.width, a.height);
        cairo_t *c = cairo_create(s);
        if (marg > 0) {   /* moldura clara = área de toque extra; caixa arredondada no meio */
            cairo_set_source_rgb(c, 0.86, 0.91, 0.95); cairo_paint(c);
            double bx = marg, by = marg, w = a.width - 2 * marg, h = a.height - 2 * marg, r = 8;
            cairo_new_sub_path(c);
            cairo_arc(c, bx + w - r, by + r, r, -M_PI / 2, 0); cairo_arc(c, bx + w - r, by + h - r, r, 0, M_PI / 2);
            cairo_arc(c, bx + r, by + h - r, r, M_PI / 2, M_PI); cairo_arc(c, bx + r, by + r, r, M_PI, 3 * M_PI / 2);
            cairo_close_path(c);
            char est[64]; snprintf(est, sizeof est, "/tmp/estado-%s", x->rot + 1);
            if (ap) cairo_set_source_rgb(c, 0.36, 0.55, 0.75);
            else if (access(est, F_OK) == 0) cairo_set_source_rgb(c, 0.93, 0.55, 0.15);   /* modo ligado: laranja */
            else cairo_set_source_rgb(c, 0.12, 0.23, 0.34);
            cairo_fill(c);
        }
        int iw = cairo_image_surface_get_width(x->ico), ih = cairo_image_surface_get_height(x->ico);
        cairo_set_source_surface(c, x->ico, (a.width - iw) / 2, (a.height - ih) / 2); cairo_paint(c);
        cairo_destroy(c); cairo_surface_destroy(s); XFlush(d); return;
    }
    XftDraw *xd = XftDrawCreate(d, x->w, DefaultVisual(d, scr), DefaultColormap(d, scr));
    XGlyphInfo g; XftTextExtentsUtf8(d, f, (FcChar8 *)x->rot, strlen(x->rot), &g);
    XftDrawStringUtf8(xd, &ct, f, (a.width - g.xOff) / 2, a.height / 2 + f->ascent / 2 - 1, (FcChar8 *)x->rot, strlen(x->rot));
    XftDrawDestroy(xd); XFlush(d);
}
/* calibração do toque em andamento? (23/12) /tmp/calibrando órfão (calibrador morto com SIGKILL) escondia os botões
   para sempre: o calibra-toque 2.0 grava o PID (dono morto = órfão); arquivo vazio (teste-toque) vale por 10 min */
static int calibrando(void) {
    FILE *fc = fopen("/tmp/calibrando", "r"); if (!fc) return 0;
    int pid = 0; if (fscanf(fc, "%d", &pid) != 1) pid = 0;
    fclose(fc);
    if (pid > 0) { if (kill(pid, 0) == 0 || errno == EPERM) return 1; unlink("/tmp/calibrando"); return 0; }
    struct stat st; if (stat("/tmp/calibrando", &st) == 0 && time(NULL) - st.st_mtime > 600) { unlink("/tmp/calibrando"); return 0; }
    return 1;
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "uso: botoes-tela X Y \"rótulo|cmd\" ...\n"); return 1; }
    signal(SIGCHLD, SIG_IGN);
    if (!(d = XOpenDisplay(NULL))) return 1;
    scr = DefaultScreen(d);
    f = XftFontOpenName(d, scr, "DejaVu Sans:bold:size=11");
    XftColorAllocName(d, DefaultVisual(d, scr), DefaultColormap(d, scr), "#ffffff", &ct);
    cbt = cor(getenv("BOTAO_COR") ? getenv("BOTAO_COR") : "#2d5a87"); cap = cor("#5b8cc0");
    marg = getenv("BOTAO_M") ? atoi(getenv("BOTAO_M")) : 0;
    int x = atoi(argv[1]), y = atoi(argv[2]), bw = getenv("BOTAO_L") ? atoi(getenv("BOTAO_L")) : 96, bh = getenv("BOTAO_A") ? atoi(getenv("BOTAO_A")) : 34;
    for (int i = 3; i < argc && nb < MAXB; i++) {
        char *p = strchr(argv[i], '|'); if (!p) continue;
        snprintf(b[nb].rot, sizeof b[nb].rot, "%.*s", (int)(p - argv[i]), argv[i]);
        snprintf(b[nb].cmd, sizeof b[nb].cmd, "%s", p + 1);
        b[nb].ico = NULL;
        if (b[nb].rot[0] == '@') {
            char ip[256]; snprintf(ip, sizeof ip, "/usr/share/estacao/icones/botoes/%s.png", b[nb].rot + 1);
            cairo_surface_t *is = cairo_image_surface_create_from_png(ip);
            if (cairo_surface_status(is) == CAIRO_STATUS_SUCCESS) b[nb].ico = is; else cairo_surface_destroy(is);
        }
        XSetWindowAttributes at; at.override_redirect = True; at.background_pixel = cbt;
        b[nb].w = XCreateWindow(d, RootWindow(d, scr), x + nb * (bw + (marg ? 2 * marg : 4)), y, bw + 2 * marg, bh + 2 * marg, 1, CopyFromParent, InputOutput,
                                CopyFromParent, CWOverrideRedirect | CWBackPixel, &at);
        XSelectInput(d, b[nb].w, ExposureMask | ButtonPressMask | ButtonReleaseMask);
        XMapRaised(d, b[nb].w); nb++;
    }
    XEvent e; int sel = -1;
    for (;;) {
        /* mantém por cima a cada 2 s (novas janelas podem cobrir) */
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            struct timeval tv = {1, 0};
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0)
                {   /* durante a calibração do toque (/tmp/calibrando) os botões somem da tela */
                    static int escondido;
                    int cal = calibrando();
                    for (int i = 0; i < nb; i++) {
                        if (cal) { if (!escondido) XUnmapWindow(d, b[i].w); continue; }
                        if (escondido) XMapRaised(d, b[i].w);
                        XRaiseWindow(d, b[i].w); if (b[i].ico) desenha(&b[i], 0);
                    }
                    escondido = cal;
                }
            XFlush(d);
        }
        XNextEvent(d, &e);
        for (int i = 0; i < nb; i++) if (e.xany.window == b[i].w) {
            if (e.type == Expose) desenha(&b[i], 0);
            else if (e.type == ButtonPress) { sel = i; desenha(&b[i], 1); }
            else if (e.type == ButtonRelease && sel == i) {
                desenha(&b[i], 0); sel = -1;
                if (fork() == 0) { setsid(); execl("/bin/sh", "sh", "-c", b[i].cmd, (char *)NULL); _exit(127); }
            }
        }
    }
}
