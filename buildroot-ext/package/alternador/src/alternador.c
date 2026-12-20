/*
 * alternador 1.0: apps abertos em cartões (botão Home / "Apps abertos" do painel).
 * Tocar no cartão = traz o app para a frente; ✕ = fecha o app; "Fechar todos"; "Tela inicial".
 * Usa EWMH do Matchbox: _NET_CLIENT_LIST, _NET_ACTIVE_WINDOW, _NET_CLOSE_WINDOW, _NET_SHOWING_DESKTOP.
 * Rodando de novo (Home outra vez) fecha o alternador.
 * 1.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <signal.h>
#include <sys/file.h>
#include "estacao.h"
#include "idioma.h"

#define TOPO 52
#define RODAPE 70
#define MAXJ 32
typedef struct { Window w; char nome[96], classe[48]; cairo_surface_t *ico; } Jan;
static Jan jan[MAXJ]; static int nj;
static Display *d; static Window win, raiz; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static Atom A_LISTA, A_ATIVA, A_FECHA, A_DESK, A_TIPO, A_DOCK, A_DESKTOP, A_NOME, A_UTF8;

static unsigned char *prop(Window w, Atom a, Atom tipo, unsigned long *n) {
    Atom t; int f; unsigned long resto; unsigned char *p = NULL;
    if (XGetWindowProperty(d, w, a, 0, 4096, False, tipo, &t, &f, n, &resto, &p) != Success) return NULL;
    return p;
}
/* ícone: procura o .desktop cujo Exec começa pelo nome do programa (res_name) */
static cairo_surface_t *icone_de(const char *res) {
    DIR *dir = opendir("/usr/share/applications"); struct dirent *e; char p[512], l[512];
    if (dir) while ((e = readdir(dir))) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext) continue;
        snprintf(p, sizeof p, "/usr/share/applications/%s", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue; int ok = 0;
        while (fgets(l, sizeof l, f)) if (!strncmp(l, "Exec=", 5)) {
            char *x = l + 5, *esp = strchr(x, ' '); size_t n = esp ? (size_t)(esp - x) : strcspn(x, "\r\n");
            char prog[128]; snprintf(prog, sizeof prog, "%.*s", (int)n, x); char *b = strrchr(prog, '/');
            if (!strcasecmp(b ? b + 1 : prog, res)) ok = 1;
            break;
        }
        fclose(f);
        if (ok) { char base[256]; snprintf(base, sizeof base, "%.*s", (int)(ext - e->d_name), e->d_name); closedir(dir); return est_icone(base); }
    }
    if (dir) closedir(dir);
    return est_icone(res);
}
static void le_janelas(void) {
    for (int i = 0; i < nj; i++) if (jan[i].ico) cairo_surface_destroy(jan[i].ico);
    nj = 0; unsigned long n = 0; Window *l = (Window *)prop(raiz, A_LISTA, XA_WINDOW, &n);
    for (unsigned long i = 0; l && i < n && nj < MAXJ; i++) {
        Window w = l[i]; if (w == win) continue;
        unsigned long nt = 0; Atom *tp = (Atom *)prop(w, A_TIPO, XA_ATOM, &nt); int pula = 0;
        for (unsigned long k = 0; tp && k < nt; k++) if (tp[k] == A_DOCK || tp[k] == A_DESKTOP) pula = 1;
        if (tp) XFree(tp);
        XClassHint ch = {0}; XGetClassHint(d, w, &ch);
        if (ch.res_name && (!strcmp(ch.res_name, "svkbd") || !strncmp(ch.res_name, "svkbd", 5) || !strcmp(ch.res_name, "brisa-teclado") || !strcmp(ch.res_name, "lancador"))) pula = 1;
        if (!pula) {
            Jan *j = &jan[nj]; memset(j, 0, sizeof *j); j->w = w;
            unsigned long nn = 0; unsigned char *nm = prop(w, A_NOME, A_UTF8, &nn);
            if (nm && nn) snprintf(j->nome, sizeof j->nome, "%s", nm);
            else { char *s = NULL; if (XFetchName(d, w, &s) && s) { snprintf(j->nome, sizeof j->nome, "%s", s); XFree(s); } }
            if (nm) XFree(nm);
            snprintf(j->classe, sizeof j->classe, "%s", ch.res_name ? ch.res_name : "");
            if (!j->nome[0]) snprintf(j->nome, sizeof j->nome, "%s", j->classe);
            j->ico = icone_de(j->classe); nj++;
        }
        if (ch.res_name) XFree(ch.res_name);
        if (ch.res_class) XFree(ch.res_class);
    }
    if (l) XFree(l);
}
static void msg_raiz(Window w, Atom a, long d0, long d1) {
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = w; e.xclient.message_type = a;
    e.xclient.format = 32; e.xclient.data.l[0] = d0; e.xclient.data.l[1] = d1;
    XSendEvent(d, raiz, False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(d);
}
static void fecha(Window w) { msg_raiz(w, A_FECHA, CurrentTime, 2); }
/* ---- toque direto do /dev/input (quando um jogo segura o ponteiro no X) ---- */
static int t_min[2] = {0, 0}, t_max[2] = {1, 1}; static double cal[6] = {1, 0, 0, 0, 1, 0};
static int abre_touch(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128]; int fd = -1;
    if (!dir) return -1;
    while ((e = readdir(dir)) && fd < 0) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        int ok = fgets(nome, sizeof nome, f) && strstr(nome, "silead"); fclose(f);
        if (ok) { snprintf(p, sizeof p, "/dev/input/%s", e->d_name); fd = open(p, O_RDONLY | O_NONBLOCK); }
    }
    closedir(dir);
    if (fd < 0) return -1;
    struct input_absinfo a;   /* faixa crua dos eixos */
    if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &a) && a.maximum > a.minimum) { t_min[0] = a.minimum; t_max[0] = a.maximum; }
    else if (!ioctl(fd, EVIOCGABS(ABS_X), &a) && a.maximum > a.minimum) { t_min[0] = a.minimum; t_max[0] = a.maximum; }
    if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &a) && a.maximum > a.minimum) { t_min[1] = a.minimum; t_max[1] = a.maximum; }
    else if (!ioctl(fd, EVIOCGABS(ABS_Y), &a) && a.maximum > a.minimum) { t_min[1] = a.minimum; t_max[1] = a.maximum; }
    /* mesma matriz de calibração do X (libinput: aplicada às coordenadas normalizadas 0..1) */
    FILE *f = fopen("/etc/X11/xorg.conf.d/99-calibracao-toque.conf", "r"); char l[256];
    while (f && fgets(l, sizeof l, f)) {
        char *m = strstr(l, "CalibrationMatrix\" \""); if (!m) continue;
        sscanf(m + 20, "%lf %lf %lf %lf %lf %lf", &cal[0], &cal[1], &cal[2], &cal[3], &cal[4], &cal[5]);
    }
    if (f) fclose(f);
    return fd;
}
static void tela_de_touch(int rx, int ry, int *x, int *y) {
    double nx = (double)(rx - t_min[0]) / (t_max[0] - t_min[0]), ny = (double)(ry - t_min[1]) / (t_max[1] - t_min[1]);
    double cx = cal[0] * nx + cal[1] * ny + cal[2], cy = cal[3] * nx + cal[4] * ny + cal[5];
    *x = (int)(cx * W); *y = (int)(cy * H);
}
/* a janela ainda está na lista do gerenciador? */
static int existe(Window w) {
    unsigned long n = 0; Window *l = (Window *)prop(raiz, A_LISTA, XA_WINDOW, &n); int r = 0;
    for (unsigned long i = 0; l && i < n; i++) if (l[i] == w) r = 1;
    if (l) XFree(l);
    return r;
}
/* espera as janelas saírem da lista do gerenciador por até 'ds' décimos de segundo */
static int espera_sair(Window *ws, int n, int ds) {
    for (int t = 0; t < ds; t++) {
        usleep(100000); int resta = 0;
        for (int i = 0; i < n; i++) if (ws[i] && existe(ws[i])) resta = 1; else ws[i] = 0;
        if (!resta) return 0;
    }
    return 1;
}
/* fecha "por bem" (✕ do gerenciador); se o app não sair em ~1 s (travado, jogo em tela cheia, ou
   perguntando "sair?"), manda SIGTERM ao processo (_NET_WM_PID) e espera até 5 s; só então à força.
   20/12: matar um app GL de uma vez (XKillClient) deixa a GPU lima com trabalho órfão e o PRÓXIMO
   cliente GL (ou o próprio X) trava a GPU (docs/30). */
static void fecha_garantido(Window *ws, int n) {
    for (int i = 0; i < n; i++) fecha(ws[i]);
    if (!espera_sair(ws, n, 10)) return;
    Atom a_pid = XInternAtom(d, "_NET_WM_PID", False);
    for (int i = 0; i < n; i++) if (ws[i]) {
        unsigned long np = 0; unsigned char *p = prop(ws[i], a_pid, XA_CARDINAL, &np);
        if (p && np) { pid_t pid = (pid_t)*(unsigned long *)p; if (pid > 1) kill(pid, SIGTERM); }
        if (p) XFree(p);
    }
    if (!espera_sair(ws, n, 50)) return;
    for (int i = 0; i < n; i++) if (ws[i]) XKillClient(d, ws[i]);
    XSync(d, False);
}
#define COLS 3
static void cartao_pos(int i, double *x, double *y, double *w, double *h) {
    double m = 14; *w = (W - m * (COLS + 1)) / COLS; *h = 150;
    *x = m + (i % COLS) * (*w + m); *y = TOPO + 14 + (i / COLS) * (*h + m);
}
static void desenha(void) {
    cairo_push_group(cr); zonas_limpa();
    est_fundo(cr, W, H);
    if (!nj) { est_cor(cr, T.texto2, 1); est_texto(cr, "Nenhum app aberto.", W / 2.0, H / 2.0 - 10, 18, 0, 1, 0); }
    for (int i = 0; i < nj && i < 9; i++) {
        double x, y, w, h; cartao_pos(i, &x, &y, &w, &h);
        est_cartao(cr, x, y, w, h, 0); zona(x, y, w - 56, h, 100 + i);
        est_desenha_icone(cr, jan[i].ico, x + (w - 56) / 2, y + 16, 56);
        est_cor(cr, T.texto, 1); est_texto(cr, jan[i].nome, x + w / 2, y + 100, 15, 1, 1, w - 20);
        est_cor(cr, T.texto2, 1); est_texto(cr, jan[i].classe, x + w / 2, y + 124, 12, 0, 1, w - 20);
        /* ✕ no canto (alvo de 48x48) */
        est_cor(cr, T.perigo, 1); est_ret(cr, x + w - 50, y + 6, 44, 40, 10); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        double cx = x + w - 28, cy = y + 26;
        cairo_move_to(cr, cx - 7, cy - 7); cairo_line_to(cr, cx + 7, cy + 7); cairo_move_to(cr, cx + 7, cy - 7); cairo_line_to(cr, cx - 7, cy + 7); cairo_stroke(cr);
        zona(x + w - 54, y, 54, 54, 200 + i);
    }
    char t[64]; snprintf(t, sizeof t, nj == 1 ? _("1 app aberto") : _("%d apps abertos"), nj);
    est_cabecalho(cr, W, t, TOPO); zona(W - 72, 0, 72, TOPO, 1);
    /* rodapé */
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, H - RODAPE, W, RODAPE); cairo_fill(cr);
    est_botao(cr, 14, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, _("Tela inicial"), T.destaque, 16); zona(14, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, 2);
    if (nj) { est_botao(cr, W / 2.0 + 7, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, _("Fechar todos"), T.perigo, 16); zona(W / 2.0 + 7, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, 3); }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); XFlush(d);
}
int main(void) {
    /* só um alternador: se já existe, este pedido fecha o outro */
    int lk = open("/tmp/alternador.lock", O_CREAT | O_RDWR, 0644);
    if (lk >= 0 && flock(lk, LOCK_EX | LOCK_NB) < 0) { FILE *p = popen("pidof alternador", "r"); char b[128] = "";
        if (p) { if (!fgets(b, sizeof b, p)) b[0] = 0; pclose(p); }
        for (char *s = strtok(b, " \n"); s; s = strtok(NULL, " \n")) if (atoi(s) != getpid()) kill(atoi(s), SIGTERM);
        return 0; }
    if (!(d = XOpenDisplay(NULL))) return 1;
    scr = DefaultScreen(d); raiz = RootWindow(d, scr); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    tema_carrega(); idioma_inicia("alternador");
    A_LISTA = XInternAtom(d, "_NET_CLIENT_LIST", False); A_ATIVA = XInternAtom(d, "_NET_ACTIVE_WINDOW", False);
    A_FECHA = XInternAtom(d, "_NET_CLOSE_WINDOW", False); A_DESK = XInternAtom(d, "_NET_SHOWING_DESKTOP", False);
    A_TIPO = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False); A_DOCK = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False);
    A_DESKTOP = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DESKTOP", False); A_NOME = XInternAtom(d, "_NET_WM_NAME", False);
    A_UTF8 = XInternAtom(d, "UTF8_STRING", False);
    /* "supremo": janela override-redirect (o gerenciador não controla) sempre por cima de tudo,
       inclusive de jogos e vídeos em tela cheia; pega o toque com grab */
    XSetWindowAttributes at; at.override_redirect = True; at.background_pixel = BlackPixel(d, scr);
    win = XCreateWindow(d, raiz, 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel, &at);
    XStoreName(d, win, _("Apps abertos"));
    XClassHint ch = {"alternador", "Alternador"}; XSetClassHint(d, win, &ch);
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    le_janelas();
    XMapRaised(d, win); XSync(d, False);
    int pegou = 0;
    for (int i = 0; i < 20 && !pegou; i++) {   /* toques só para o alternador enquanto ele estiver aberto */
        if (XGrabPointer(d, win, True, ButtonPressMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime) == GrabSuccess) pegou = 1;
        else usleep(50000);
    }
    XGrabKeyboard(d, win, True, GrabModeAsync, GrabModeAsync, CurrentTime);
    /* um jogo em tela cheia (SDL) pode estar "segurando" o toque no X: aí lemos o touch direto do
       /dev/input (com a mesma calibração do X) — 27/11 */
    int tfd = pegou ? -1 : abre_touch();
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int alvo = -1, tx = 0, ty = 0; XEvent e;
    for (;;) {
        int bx = -1, by = -1, tipo = 0;   /* tipo 1 = apertou, 2 = soltou */
        if (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
            if (tfd >= 0) { FD_SET(tfd, &fs); if (tfd > mx) mx = tfd; }
            select(mx + 1, &fs, NULL, NULL, NULL);
            if (tfd >= 0 && FD_ISSET(tfd, &fs)) {
                struct input_event ev;
                while (read(tfd, &ev, sizeof ev) == sizeof ev) {
                    if (ev.type == EV_ABS && (ev.code == ABS_X || ev.code == ABS_MT_POSITION_X)) tx = ev.value;
                    if (ev.type == EV_ABS && (ev.code == ABS_Y || ev.code == ABS_MT_POSITION_Y)) ty = ev.value;
                    if (ev.type == EV_KEY && ev.code == BTN_TOUCH) tipo = ev.value ? 1 : 2;
                    if (ev.type == EV_SYN && tipo) { tela_de_touch(tx, ty, &bx, &by); break; }
                }
            }
            if (tipo == 0 || bx < 0) continue;
        } else {
            XNextEvent(d, &e);
            if (e.type == Expose && e.xexpose.count == 0) { desenha(); continue; }
            if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
                W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha(); continue;
            }
            if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) break;
            if (e.type == ButtonPress && e.xbutton.button == 1) { tipo = 1; bx = e.xbutton.x; by = e.xbutton.y; }
            else if (e.type == ButtonRelease && e.xbutton.button == 1) { tipo = 2; bx = e.xbutton.x; by = e.xbutton.y; }
            else continue;
        }
        if (tipo == 1) { alvo = zona_em(bx, by); est_realca(cr, sup, bx, by); XFlush(d); continue; }
        int z = zona_em(bx, by); if (z != alvo || z < 0) { desenha(); continue; }
        if (z == 1) break;
        if (z == 2) { msg_raiz(None, A_DESK, 1, 0); break; }
        if (z == 3) { Window ws[MAXJ]; for (int i = 0; i < nj; i++) ws[i] = jan[i].w; fecha_garantido(ws, nj); est_executa("inicio"); break; }
        if (z >= 200) { Window w1 = jan[z - 200].w; fecha_garantido(&w1, 1); le_janelas(); desenha(); continue; }
        if (z >= 100) { msg_raiz(jan[z - 100].w, A_ATIVA, 2, CurrentTime); break; }
    }
    XDestroyWindow(d, win); XCloseDisplay(d); return 0;
}
