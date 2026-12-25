/*
 * menu-energia (16/12): menu de "segurar o Power" — Desligar, Reiniciar, Cancelar.
 *   Aberto pelo standby-tela quando o botão Power fica apertado ≥ 1,5 s (toque curto continua apagando/acendendo a tela).
 *   v2 (16/12, pedido do Alan): painel FLUTUANTE no centro, só com os três botões redondos, sobre a tela atual
 *   escurecida (cópia da tela tirada antes de abrir: sem compositor, sem transparência de verdade). Janela
 *   override-redirect (sem barra de título do Matchbox). Tocar fora do painel = Cancelar. Fecha sozinho em 15 s.
 *   O próprio menu é a confirmação (como no Android): um toque executa. Desligar usa "desligar" (apaga a marca do AXP).
 * Instância única por flock(/tmp/menu-energia.lock) (janela override-redirect não entra no _NET_CLIENT_LIST).
 * O AXP209 continua desligando à força se o Power ficar apertado ~6 s (saída de emergência, no hardware).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cairo/cairo-xlib.h>
#include <fcntl.h>
#include <stdint.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"

enum { Z_DESLIGAR = 1, Z_REINICIAR, Z_CANCELAR, Z_FORA };
static Display *d; static Window win; static int W = 800, H = 480;
static cairo_surface_t *sup, *fundo; static cairo_t *cr;
static int executando, apertado;   /* executando: 1 desligando, 2 reiniciando; apertado: zona sob o dedo */

static void arredondado(double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}
static void icone(int qual, double cx, double cy, double r) {
    cairo_set_source_rgb(cr, 1, 1, 1); cairo_set_line_width(cr, r * 0.16); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    if (qual == Z_DESLIGAR) {          /* ⏻ */
        cairo_new_path(cr); cairo_arc(cr, cx, cy + r * 0.05, r * 0.5, -M_PI / 2 + 0.75, 3 * M_PI / 2 - 0.75); cairo_stroke(cr);
        cairo_move_to(cr, cx, cy - r * 0.6); cairo_line_to(cr, cx, cy - r * 0.05); cairo_stroke(cr);
    } else if (qual == Z_REINICIAR) {  /* ↻ */
        double a0 = -M_PI / 2 + 0.5, a1 = 3 * M_PI / 2 - 0.2, rr = r * 0.5;
        cairo_new_path(cr); cairo_arc(cr, cx, cy, rr, a0, a1); cairo_stroke(cr);
        double px = cx + rr * cos(a0), py = cy + rr * sin(a0), s = r * 0.22;   /* ponta da seta no início do arco */
        cairo_move_to(cr, px - s * 1.1, py - s * 0.9); cairo_line_to(cr, px, py); cairo_line_to(cr, px - s * 1.2, py + s * 0.6);
        cairo_stroke(cr);
    } else {                           /* ✕ */
        double s = r * 0.32;
        cairo_move_to(cr, cx - s, cy - s); cairo_line_to(cr, cx + s, cy + s);
        cairo_move_to(cr, cx + s, cy - s); cairo_line_to(cr, cx - s, cy + s); cairo_stroke(cr);
    }
}
static void desenha(void) {
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    if (fundo) { cairo_set_source_surface(cr, fundo, 0, 0); cairo_paint(cr); }
    else { cairo_set_source_rgb(cr, 0, 0, 0); cairo_paint(cr); }
    cairo_set_source_rgba(cr, 0, 0, 0, 0.62); cairo_paint(cr);     /* escurece o que está atrás */
    zona(0, 0, W, H, Z_FORA);                                        /* fora do painel = cancelar */
    double r = 44, passo = W < 560 ? (W - 60) / 3.0 : 150, pw = passo * 3 + 30,   /* retrato (19/12): 140 px por botão, margem nas bordas */
           ph = 196, px = (W - pw) / 2, py = (H - ph) / 2;
    /* sombra + painel */
    arredondado(px + 4, py + 8, pw, ph, 28); cairo_set_source_rgba(cr, 0, 0, 0, 0.35); cairo_fill(cr);
    arredondado(px, py, pw, ph, 28); est_cor(cr, T.cartao, 0.97); cairo_fill(cr);
    if (executando) {
        est_cor(cr, T.texto, 1);
        est_texto(cr, executando == 1 ? _("Desligando…") : _("Reiniciando…"), W / 2.0, py + ph / 2 + 8, 24, 1, 1, pw - 30);
    } else {
        const char *rot[3] = {_("Desligar"), _("Reiniciar"), _("Cancelar")};
        const char *cor[3] = {T.perigo, T.destaque, T.texto2};
        for (int i = 0; i < 3; i++) {
            double cx = px + 15 + passo * i + passo / 2, cy = py + 82;
            int z = Z_DESLIGAR + i;
            cairo_new_path(cr); cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
            est_cor(cr, cor[i], apertado == z ? 0.7 : 1); cairo_fill(cr);
            icone(z, cx, cy, r);
            est_cor(cr, T.texto, 1); est_texto(cr, rot[i], cx, cy + r + 34, 18, 1, 1, passo - 8);
            zona(cx - passo / 2, py, passo, ph, z);                  /* área de toque = coluna inteira do painel */
        }
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); XFlush(d);
}
/* 25/12: um teste automático com a trava /tmp/tablet-teste.lock segura NUNCA desliga nem reinicia o tablet pelo menu
 * (em 24/12 20:56 um toque do teste geral caiu no "Desligar" e o tablet ficou desligado 4 h). Só anota. */
static int teste_rodando(void) {
    int fd = open("/tmp/tablet-teste.lock", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    int preso = flock(fd, LOCK_SH | LOCK_NB) < 0;
    close(fd); return preso;
}
static void executa(int qual) {
    if (teste_rodando() || getenv("MENU_ABRE_LOG")) {
        FILE *f = fopen("/tmp/menu-energia-teste.log", "a");
        if (f) { fprintf(f, "%s recusado: teste em andamento\n", qual == 1 ? "desligar" : "reiniciar"); fclose(f); }
        exit(0);
    }
    executando = qual; desenha(); XSync(d, False);
    est_executa(qual == 1 ? "desligar" : "sync; reboot");
    sleep(30);   /* o sistema vai cair; se não cair, fecha o menu */
}
int main(void) {
    int lk = open("/tmp/menu-energia.lock", O_CREAT | O_RDWR, 0600);
    if (lk >= 0 && flock(lk, LOCK_EX | LOCK_NB) < 0) return 0;      /* já aberto */
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega(); idioma_inicia("carga");
    int scr = DefaultScreen(d); Window raiz = RootWindow(d, scr); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    /* cópia da tela atual (antes de mapear a nossa janela) para servir de fundo escurecido. XGetImage na raiz
       devolve o que está na tela (com as janelas dos apps); a tela do tablet é de 16 bits (RGB565) por padrão. */
    fundo = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
    XImage *im = XGetImage(d, raiz, 0, 0, W, H, AllPlanes, ZPixmap);
    if (im) {
        cairo_surface_flush(fundo);
        unsigned char *dst = cairo_image_surface_get_data(fundo); int ds = cairo_image_surface_get_stride(fundo);
        for (int y = 0; y < H; y++) {
            uint32_t *o = (uint32_t *)(dst + y * ds);
            if (im->bits_per_pixel == 16) {
                const uint16_t *i16 = (const uint16_t *)(im->data + y * im->bytes_per_line);
                for (int x = 0; x < W; x++) { unsigned v = i16[x];
                    o[x] = ((v >> 11 & 31) * 255 / 31) << 16 | ((v >> 5 & 63) * 255 / 63) << 8 | (v & 31) * 255 / 31; }
            } else if (im->bits_per_pixel == 32) {
                memcpy(o, im->data + y * im->bytes_per_line, W * 4);
            } else {
                for (int x = 0; x < W; x++) o[x] = XGetPixel(im, x, y) & 0xffffff;
            }
        }
        cairo_surface_mark_dirty(fundo); XDestroyImage(im);
    } else { cairo_surface_destroy(fundo); fundo = NULL; }
    XSetWindowAttributes at = {0};
    at.override_redirect = True; at.background_pixel = BlackPixel(d, scr);
    win = XCreateWindow(d, raiz, 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent,
                        CWOverrideRedirect | CWBackPixel, &at);
    XClassHint ch = {"menu-energia", "menu-energia"}; XSetClassHint(d, win, &ch);
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | KeyPressMask);
    XMapRaised(d, win);
    XGrabPointer(d, win, False, ButtonPressMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    time_t fim = time(NULL) + 15; int alvo = -1;
    for (;;) {
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (e.type == KeyPress) return 0;
            if (e.type == Expose && e.xexpose.count == 0) desenha();
            else if (e.type == ButtonPress && e.xbutton.button == 1) {
                alvo = zona_em(e.xbutton.x, e.xbutton.y); apertado = alvo; desenha(); fim = time(NULL) + 15;
            } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
                int z = zona_em(e.xbutton.x, e.xbutton.y); apertado = 0;
                if (alvo > 0 && z == alvo) {   /* soltar no mesmo lugar (o dedo que escapa não dispara) */
                    if (z == Z_CANCELAR || z == Z_FORA) return 0;
                    executa(z == Z_DESLIGAR ? 1 : 2); return 0;
                }
                alvo = -1; desenha();
            }
        }
        if (time(NULL) >= fim) return 0;
        struct pollfd p = {ConnectionNumber(d), POLLIN, 0}; poll(&p, 1, 1000);
    }
}
