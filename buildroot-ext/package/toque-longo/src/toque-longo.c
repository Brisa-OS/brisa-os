/*
 * toque-longo 2.0 (29/11): segurar o dedo parado ~0,7 s abre o menu universal de texto do sistema:
 *   Copiar (Ctrl+C) · Colar (Shift+Insert) · Selecionar tudo (Ctrl+A) · Mais… (menu do próprio app = clique direito)
 * Vale para qualquer app (terminal, navegador, GTK...). No terminal: o que se seleciona já está copiado
 * (area-transf), então Copiar não manda tecla (Ctrl+C no terminal interromperia o programa) e não há
 * Selecionar tudo. Nos nossos apps nativos (lista NATIVOS) continua o clique direito: eles têm o próprio
 * menu (estacao.h: est_mt_*).
 * Lê o touch (silead_ts) direto do /dev/input, sem grab (o X continua recebendo tudo normal); o menu é uma
 * janela override-redirect que pega o ponteiro depois que o dedo sobe (toque fora = fecha).
 * Ligado/desligado pela chave "clique_longo" do /mnt/sd/estacao.conf (SIGHUP relê).
 * 2.1 (15/12): rótulos traduzíveis (idioma.h; o catálogo comum já tem Copiar/Colar/Selecionar tudo/Mais…).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"

#define ESPERA_MS 700
#define TOLERANCIA 40      /* movimento máximo em unidades cruas do touch (~1/2 dedo) */
static volatile sig_atomic_t reler = 1;
static void hup(int s) { (void)s; reler = 1; }
static int abre_touch(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128];
    if (!dir) return -1;
    while ((e = readdir(dir))) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(nome, sizeof nome, f) && strstr(nome, "silead")) {
            fclose(f); snprintf(p, sizeof p, "/dev/input/%s", e->d_name); closedir(dir); return open(p, O_RDONLY);
        }
        fclose(f);
    }
    closedir(dir); return -1;
}
static long agora_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000; }

/* nossos apps (têm o próprio menu de toque longo ou não têm texto): continuam com o clique direito */
static const char *NATIVOS[] = {"lancador", "menu-iniciar", "alternador", "configuracoes", "arquivos", "vpn-fortinet",
    "armazenamento", "sobre", "loja", "calculadora", "captura", "calibra-toque", "botoes-tela", "standby-tela",
    "svkbd", "brisa-teclado", "teclas", "galeria", "tocador", "videos", "controle",
    /* jogos e visualizadores: sem texto, o menu só atrapalharia */
    "lbreakout2", "ltris", "mpv", "feh", "mupdf", "mupdf-x11", "imagens",
    /* jogos e emuladores da loja (29/11): segurar = botão direito (ScummVM: examinar) */
    "prboom", "opentyrian", "stella", "scummvm", "dosbox", "retroarch", NULL};
static const char *TERMINAIS[] = {"xterm", "uxterm", "urxvt", "st", "st-256color", "painel", NULL};
static int na_lista(const char *s, const char **l) { for (int i = 0; l[i]; i++) if (!strcasecmp(s, l[i])) return 1; return 0; }

static Display *d; static int scr;
/* classe (res_name) do primeiro cliente sob o ponteiro, descendo da raiz; "" se for a raiz */
static void classe_sob_ponteiro(char *nome, size_t n, int *px, int *py) {
    Window raiz = RootWindow(d, scr), w = raiz, r, filho; int rx, ry, wx, wy; unsigned m;
    nome[0] = 0; *px = *py = 0;
    if (!XQueryPointer(d, raiz, &r, &filho, &rx, &ry, &wx, &wy, &m)) return;
    *px = rx; *py = ry;
    for (int i = 0; i < 8 && filho; i++) {
        w = filho; XClassHint ch = {0};
        if (XGetClassHint(d, w, &ch)) {
            if (ch.res_name) snprintf(nome, n, "%s", ch.res_name);
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
            if (nome[0]) return;
        }
        if (!XQueryPointer(d, w, &r, &filho, &rx, &ry, &wx, &wy, &m)) return;
    }
}
static void tecla(KeySym mod, KeySym k) {
    KeyCode cm = mod ? XKeysymToKeycode(d, mod) : 0, ck = XKeysymToKeycode(d, k);
    if (!ck) return;
    if (cm) XTestFakeKeyEvent(d, cm, True, 0);
    XTestFakeKeyEvent(d, ck, True, 0); XTestFakeKeyEvent(d, ck, False, 0);
    if (cm) XTestFakeKeyEvent(d, cm, False, 0);
    XFlush(d);
}
static void clique_direito(int x, int y) {
    XTestFakeMotionEvent(d, scr, x, y, 0); XTestFakeButtonEvent(d, 3, True, 0); XTestFakeButtonEvent(d, 3, False, 0); XFlush(d);
}

/* ---- o menu ---- */
enum { COPIAR, COLAR, TUDO, MAIS };
static const char *ROT[4] = {N_("Copiar"), N_("Colar"), N_("Selecionar tudo"), N_("Mais…")};
static Window menu; static cairo_surface_t *sup; static cairo_t *cr;
static int aberto, pegou, terminal, nb, ids[4], mx, my, mw, mh, ox, oy;   /* ox,oy = onde o dedo segurou */
#define BW 118
#define BH 54
#define G 8
static void desenha_menu(int apertado) {
    tema_carrega(); idioma_confere();
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE); est_cor(cr, T.lateral, 1); cairo_paint(cr); cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2); cairo_rectangle(cr, 1, 1, mw - 2, mh - 2); cairo_stroke(cr);
    for (int i = 0; i < nb; i++) {
        double x = G + i * (BW + G);
        est_botao(cr, x, G, BW, BH, _(ROT[ids[i]]), ids[i] == COLAR ? T.ok : ids[i] == MAIS ? "#5b7894" : T.destaque, 14);
        if (i == apertado) { cairo_set_source_rgba(cr, 0, 0, 0, 0.28); est_ret(cr, x, G, BW, BH, 12); cairo_fill(cr); }
    }
    cairo_surface_flush(sup); XFlush(d);
}
static void abre_menu(int x, int y, int term) {
    terminal = term; nb = 0;
    ids[nb++] = COPIAR;            /* no terminal não manda tecla: a seleção já está copiada */
    ids[nb++] = COLAR;
    if (!term) ids[nb++] = TUDO;
    ids[nb++] = MAIS;
    mw = nb * BW + (nb + 1) * G; mh = BH + 2 * G;
    int W = DisplayWidth(d, scr), H = DisplayHeight(d, scr);
    mx = x - mw / 2; my = y - mh - 40;                 /* acima do dedo */
    if (my < 2) my = y + 40;
    if (mx < 2) mx = 2;
    if (mx + mw > W - 2) mx = W - 2 - mw;
    if (my + mh > H - 2) my = H - 2 - mh;
    ox = x; oy = y;
    XSetWindowAttributes a = {0}; a.override_redirect = True; a.save_under = True;
    menu = XCreateWindow(d, RootWindow(d, scr), mx, my, mw, mh, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWSaveUnder, &a);
    XSelectInput(d, menu, ExposureMask | ButtonPressMask | ButtonReleaseMask);
    XMapRaised(d, menu);
    sup = cairo_xlib_surface_create(d, menu, DefaultVisual(d, scr), mw, mh); cr = cairo_create(sup);
    desenha_menu(-1); aberto = 1; pegou = 0;
}
static void fecha_menu(void) {
    if (!aberto) return;
    XUngrabPointer(d, CurrentTime); cairo_destroy(cr); cairo_surface_destroy(sup); XDestroyWindow(d, menu); XFlush(d);
    aberto = pegou = 0;
}
static int botao_em(int x, int y) {   /* coordenadas da janela do menu → índice do botão (-1 = fora) */
    if (y < 0 || y > mh || x < 0 || x > mw) return -1;
    for (int i = 0; i < nb; i++) { int bx = G + i * (BW + G); if (x >= bx - G / 2 && x < bx + BW + G / 2) return i; }
    return -1;
}
static void executa(int acao) {
    fecha_menu(); usleep(60000);   /* o foco volta ao app antes das teclas */
    switch (acao) {
    case COPIAR: if (!terminal) tecla(XK_Control_L, XK_c); break;   /* terminal: a seleção já foi copiada */
    case COLAR:  tecla(XK_Shift_L, XK_Insert); break;
    case TUDO:   tecla(XK_Control_L, XK_a); break;
    case MAIS:   clique_direito(ox, oy); break;
    }
}

int main(void) {
    signal(SIGHUP, hup);
    int fd = -1, ligado = 1;
    for (int i = 0; i < 30 && !(d = XOpenDisplay(NULL)); i++) sleep(1);
    if (!d) return 1;
    scr = DefaultScreen(d);
    for (int i = 0; i < 30 && (fd = abre_touch()) < 0; i++) sleep(1);
    if (fd < 0) return 1;
    int tocando = 0, disparou = 0, primeiro = 0, x0 = 0, y0 = 0, x = 0, y = 0, aperto = -1; long t0 = 0;
    for (;;) {
        if (reler) { reler = 0; ligado = conf_le_int("clique_longo", 1); }
        /* eventos do X (só o menu) */
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (!aberto) continue;
            if (e.type == Expose) desenha_menu(-1);
            else if (e.type == ButtonPress) { aperto = botao_em(e.xbutton.x, e.xbutton.y); desenha_menu(aperto); }
            else if (e.type == ButtonRelease) {
                int b = botao_em(e.xbutton.x, e.xbutton.y);
                if (b >= 0 && b == aperto) executa(ids[b]); else fecha_menu();   /* toque fora: fecha */
                aperto = -1;
            }
        }
        /* depois que o dedo sobe, o menu pega o ponteiro (antes disso o app ainda tem o "grab" do toque) */
        if (aberto && !pegou && !tocando) {
            pegou = XGrabPointer(d, menu, False, ButtonPressMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime) == GrabSuccess;
        }
        int espera = 200;
        if (tocando && !disparou && ligado && !aberto) { long r = ESPERA_MS - (agora_ms() - t0); espera = r > 0 ? (int)r : 0; }
        struct pollfd pf[2] = {{fd, POLLIN, 0}, {ConnectionNumber(d), POLLIN, 0}};
        int n = poll(pf, 2, espera);
        if (n == 0 && tocando && !disparou && ligado && !aberto) {   /* segurou parado */
            disparou = 1;
            char cl[64]; int px, py; classe_sob_ponteiro(cl, sizeof cl, &px, &py);
            if (!cl[0] || na_lista(cl, NATIVOS)) { XTestFakeButtonEvent(d, 3, True, 0); XTestFakeButtonEvent(d, 3, False, 0); XFlush(d); }
            else abre_menu(px, py, na_lista(cl, TERMINAIS));
            continue;
        }
        if (n <= 0 || !(pf[0].revents & POLLIN)) continue;
        struct input_event ev;
        if (read(fd, &ev, sizeof ev) != sizeof ev) continue;
        if (ev.type == EV_ABS && (ev.code == ABS_X || ev.code == ABS_MT_POSITION_X)) x = ev.value;
        if (ev.type == EV_ABS && (ev.code == ABS_Y || ev.code == ABS_MT_POSITION_Y)) y = ev.value;
        if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
            if (ev.value) { tocando = 1; disparou = 0; primeiro = 1; t0 = agora_ms(); }
            else tocando = 0;
        }
        if (ev.type == EV_SYN && tocando) {
            if (primeiro) { x0 = x; y0 = y; primeiro = 0; }   /* posição inicial = 1º quadro completo do toque */
            else if (!disparou && (abs(x - x0) > TOLERANCIA || abs(y - y0) > TOLERANCIA)) disparou = 1;   /* arrastou */
        }
    }
}
