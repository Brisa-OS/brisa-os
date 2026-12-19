/*
 * brisa-texto 1.0 (19/12/2026) — Copiar/Colar/Selecionar do Brisa OS: UM daemon para o sistema todo.
 * Substitui o area-transf (área de transferência) e o toque-longo (menu de toque longo).
 *
 * Área de transferência única
 *  - PRIMARY (o que se seleciona arrastando) e CLIPBOARD (Copiar) ficam iguais: selecionou → já dá para colar.
 *  - Guarda o texto: colar funciona depois que o app de onde se copiou fechou.
 *  - Os nossos apps copiam sem criar processo: gravam _ESTACAO_AREA_TRANSF na raiz e mandam a ClientMessage
 *    _BRISA_TEXTO_COPIA ao dono da seleção _BRISA_TEXTO (este daemon). Ver est_copia_dp no estacao.h.
 *  - Aviso "Copiado" (1,2 s) quando alguém copia (CLIPBOARD muda de dono) ou pelo Copiar da barra.
 * Gesto de toque longo (chave clique_longo do estacao.conf; SIGHUP relê)
 *  - Segurar o dedo parado 0,7 s → anel em volta do dedo ("pode soltar"); arrastar depois disso seleciona
 *    texto pelo próprio app (o X continua recebendo o toque); soltar → barra com as ações válidas:
 *      apps comuns (GTK, NetSurf, leafpad…): Selecionar palavra · Selecionar tudo · Copiar · Recortar · Colar · Mais…
 *      terminais: Copiar (a seleção já está copiada; só avisa) · Colar · Mais…
 *      nossos apps (lista NATIVOS): botão 3 ao soltar → o app abre a barra dele (estacao.h, mesmo visual)
 *  - Teclas: Copiar Ctrl+C, Recortar Ctrl+X, Selecionar tudo Ctrl+A, Colar Shift+Insert (vale no xterm e no GTK;
 *    é a mesma tecla "Colar" dos teclados virtuais), Selecionar palavra = toque duplo no ponto, Mais… = botão 3.
 * Custo: dorme em poll() sem prazo; só acorda com toque na tela, evento do X ou durante o aviso/espera do toque
 * longo. Nenhum processo filho, nenhum timer em repouso.
 *   brisa-texto            daemon (.xinitrc)
 *   brisa-texto --mostra   escreve o texto guardado no stdout
 *   brisa-texto --copia    copia o stdin (compatível com o antigo "area-transf --copia")
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/XTest.h>
#include <X11/extensions/shape.h>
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
#define TOLERANCIA 40          /* movimento em unidades cruas do touch que cancela o toque longo (~meio dedo) */
#define AVISO_MS 1200
#define MAXTEXTO (256 * 1024)

static Display *d; static int scr; static Window w, raiz;
static Atom CLIPBOARD, UTF8, TARGETS, PROP, TEXTO_ATOM, GERENTE, COPIA_MSG;
static unsigned char *texto; static unsigned long ntexto;
static volatile sig_atomic_t reler = 1;
static void hup(int s) { (void)s; reler = 1; }
static long agora_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000; }
static void tela(int *W, int *H) { Window r; int x, y; unsigned ww, hh, b, dd; XGetGeometry(d, raiz, &r, &x, &y, &ww, &hh, &b, &dd); *W = ww; *H = hh; }

/* ---------------- área de transferência ---------------- */
static void guarda(const unsigned char *t, unsigned long n) {
    free(texto); texto = malloc(n + 1); memcpy(texto, t, n); texto[n] = 0; ntexto = n;
    XChangeProperty(d, raiz, TEXTO_ATOM, UTF8, 8, PropModeReplace, texto, ntexto);
}
static int busca(Atom sel) {   /* pede o texto ao dono atual da seleção (até ~1 s) */
    XConvertSelection(d, sel, UTF8, PROP, w, CurrentTime); XFlush(d);
    XEvent e;
    for (int i = 0; i < 100; i++) {
        if (XCheckTypedWindowEvent(d, w, SelectionNotify, &e)) {
            if (e.xselection.property == None) return 0;
            Atom tipo; int fmt; unsigned long n, resto; unsigned char *dados = NULL;
            if (XGetWindowProperty(d, w, PROP, 0, MAXTEXTO / 4, True, AnyPropertyType, &tipo, &fmt, &n, &resto, &dados) != Success || !dados) return 0;
            int ok = fmt == 8 && n > 0; if (ok) guarda(dados, n);
            XFree(dados); return ok;
        }
        usleep(10000);
    }
    return 0;
}
static void atende(XSelectionRequestEvent *r) {
    XSelectionEvent s = {0};
    s.type = SelectionNotify; s.requestor = r->requestor; s.selection = r->selection;
    s.target = r->target; s.time = r->time; s.property = None;
    Atom prop = r->property != None ? r->property : r->target;
    if (r->target == TARGETS) {
        Atom alvos[3] = {TARGETS, UTF8, XA_STRING};
        XChangeProperty(d, r->requestor, prop, XA_ATOM, 32, PropModeReplace, (unsigned char *)alvos, 3); s.property = prop;
    } else if ((r->target == UTF8 || r->target == XA_STRING) && texto) {
        XChangeProperty(d, r->requestor, prop, r->target, 8, PropModeReplace, texto, ntexto); s.property = prop;
    }
    XSendEvent(d, r->requestor, False, 0, (XEvent *)&s);
}
static void assume(void) { XSetSelectionOwner(d, CLIPBOARD, w, CurrentTime); XSetSelectionOwner(d, XA_PRIMARY, w, CurrentTime); }

/* ---------------- janelinhas: anel, barra, aviso ---------------- */
static Window nova_janela(int x, int y, int ww, int hh) {
    XSetWindowAttributes a = {0}; a.override_redirect = True; a.save_under = True;
    Window j = XCreateWindow(d, raiz, x, y, ww, hh, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWSaveUnder, &a);
    return j;
}
/* anel "pode soltar" (recortado em forma de anel: só ele cobre a tela) */
static Window anel; static int anel_vis;
#define AN 64
static void mostra_anel(int x, int y) {
    if (!anel) {
        anel = nova_janela(0, 0, AN, AN);
        Pixmap m = XCreatePixmap(d, anel, AN, AN, 1); GC g = XCreateGC(d, m, 0, NULL);
        XSetForeground(d, g, 0); XFillRectangle(d, m, g, 0, 0, AN, AN);
        XSetForeground(d, g, 1); XFillArc(d, m, g, 0, 0, AN, AN, 0, 360 * 64);
        XSetForeground(d, g, 0); XFillArc(d, m, g, 7, 7, AN - 14, AN - 14, 0, 360 * 64);
        XShapeCombineMask(d, anel, ShapeBounding, 0, 0, m, ShapeSet);
        XShapeCombineRectangles(d, anel, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);   /* não pega toque */
        XFreeGC(d, g); XFreePixmap(d, m);
        XSelectInput(d, anel, ExposureMask);
    }
    XMoveWindow(d, anel, x - AN / 2, y - AN / 2); XMapRaised(d, anel); anel_vis = 1;
    cairo_surface_t *s = cairo_xlib_surface_create(d, anel, DefaultVisual(d, scr), AN, AN); cairo_t *c = cairo_create(s);
    tema_carrega(); est_cor(c, T.destaque, 1); cairo_paint(c); cairo_destroy(c); cairo_surface_destroy(s); XFlush(d);
}
static void esconde_anel(void) { if (anel_vis) { XUnmapWindow(d, anel); anel_vis = 0; XFlush(d); } }

/* aviso curto ("Copiado") */
static Window aviso; static long aviso_ate;
static void mostra_aviso(const char *msg) {
    int W, H; tela(&W, &H);
    cairo_surface_t *ms = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1); cairo_t *mc = cairo_create(ms);
    cairo_select_font_face(mc, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(mc, 15 * EST_FONTE);
    cairo_text_extents_t te; cairo_text_extents(mc, msg, &te); cairo_destroy(mc); cairo_surface_destroy(ms);
    int aw = (int)te.x_advance + 48, ah = 44, ax = (W - aw) / 2, ay = H - ah - 96;
    if (aviso) XDestroyWindow(d, aviso);
    aviso = nova_janela(ax, ay, aw, ah);
    XShapeCombineRectangles(d, aviso, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);   /* toque passa direto */
    XMapRaised(d, aviso);
    cairo_surface_t *s = cairo_xlib_surface_create(d, aviso, DefaultVisual(d, scr), aw, ah); cairo_t *c = cairo_create(s);
    tema_carrega(); est_cor(c, "#1f2a36", 1); cairo_paint(c);
    est_cor(c, T.ok, 1); cairo_arc(c, 22, ah / 2.0, 6, 0, 2 * M_PI); cairo_fill(c);
    est_cor(c, "#ffffff", 1); est_texto(c, msg, 36, ah / 2.0 + 5.5, 15, 1, 0, 0);
    cairo_destroy(c); cairo_surface_destroy(s); XFlush(d);
    aviso_ate = agora_ms() + AVISO_MS;
}
static void fecha_aviso(void) { if (aviso) { XDestroyWindow(d, aviso); aviso = 0; XFlush(d); } aviso_ate = 0; }

/* ---------------- a barra ---------------- */
enum { A_PALAVRA, A_TUDO, A_COPIAR, A_RECORTAR, A_COLAR, A_MAIS };
static const char *ROT[] = {N_("Selecionar palavra"), N_("Selecionar tudo"), N_("Copiar"), N_("Recortar"), N_("Colar"), N_("Mais…")};
static Window barra; static cairo_surface_t *bsup; static cairo_t *bcr;
static int aberta, pegou, terminal, nb, acoes[6], bx, by, bw, bh, ox, oy;
static const char *brot[6], *bcor[6];
static void desenha_barra(int apertado) {
    tema_carrega();
    cairo_set_operator(bcr, CAIRO_OPERATOR_SOURCE); est_cor(bcr, T.lateral, 1); cairo_paint(bcr); cairo_set_operator(bcr, CAIRO_OPERATOR_OVER);
    est_cor(bcr, T.destaque, 1); cairo_set_line_width(bcr, 2); cairo_rectangle(bcr, 1, 1, bw - 2, bh - 2); cairo_stroke(bcr);
    zonas_limpa();
    int ids[6]; for (int i = 0; i < nb; i++) ids[i] = i;
    est_barra(bcr, bcr, 0, 0, bw + 1, nb, brot, bcor, ids, apertado, NULL, NULL);
    cairo_surface_flush(bsup); XFlush(d);
}
static void abre_barra(int x, int y, int term) {
    terminal = term; nb = 0;
    if (!term) { acoes[nb++] = A_PALAVRA; acoes[nb++] = A_TUDO; }
    acoes[nb++] = A_COPIAR;
    if (!term) acoes[nb++] = A_RECORTAR;
    acoes[nb++] = A_COLAR; acoes[nb++] = A_MAIS;
    for (int i = 0; i < nb; i++) {
        brot[i] = _(ROT[acoes[i]]);
        bcor[i] = acoes[i] == A_COLAR ? T.ok : acoes[i] == A_MAIS || acoes[i] == A_PALAVRA || acoes[i] == A_TUDO ? "#5b7894" : T.destaque;
    }
    int W, H; tela(&W, &H);
    cairo_surface_t *ms = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1); cairo_t *mc = cairo_create(ms);
    double fw, fh; est_barra(NULL, mc, 0, 0, W - 8, nb, brot, bcor, NULL, -1, &fw, &fh); cairo_destroy(mc); cairo_surface_destroy(ms);
    bw = (int)fw; bh = (int)fh;
    bx = x - bw / 2; by = y - bh - 44;                  /* acima do dedo */
    if (by < 2) by = y + 44;
    if (bx < 4) bx = 4;
    if (bx + bw > W - 4) bx = W - 4 - bw;
    if (by + bh > H - 4) by = H - 4 - bh;
    ox = x; oy = y;
    barra = nova_janela(bx, by, bw, bh);
    XSelectInput(d, barra, ExposureMask | ButtonPressMask | ButtonReleaseMask);
    XMapRaised(d, barra);
    bsup = cairo_xlib_surface_create(d, barra, DefaultVisual(d, scr), bw, bh); bcr = cairo_create(bsup);
    desenha_barra(-1); aberta = 1; pegou = 0;
}
static void fecha_barra(void) {
    if (!aberta) return;
    XUngrabPointer(d, CurrentTime); cairo_destroy(bcr); cairo_surface_destroy(bsup); XDestroyWindow(d, barra); XFlush(d);
    aberta = pegou = 0;
}
static void tecla(KeySym mod, KeySym k) {
    KeyCode cm = mod ? XKeysymToKeycode(d, mod) : 0, ck = XKeysymToKeycode(d, k);
    if (!ck) return;
    if (cm) XTestFakeKeyEvent(d, cm, True, 0);
    XTestFakeKeyEvent(d, ck, True, 0); XTestFakeKeyEvent(d, ck, False, 0);
    if (cm) XTestFakeKeyEvent(d, cm, False, 0);
    XFlush(d);
}
static void clique(int b, int x, int y, int vezes) {
    XTestFakeMotionEvent(d, scr, x, y, 0);
    for (int i = 0; i < vezes; i++) { XTestFakeButtonEvent(d, b, True, 0); XTestFakeButtonEvent(d, b, False, 0); }
    XFlush(d);
}
static void executa(int acao) {
    fecha_barra(); usleep(60000);   /* o foco volta ao app antes das teclas */
    switch (acao) {
    case A_PALAVRA: clique(1, ox, oy, 2); break;
    case A_TUDO: tecla(XK_Control_L, XK_a); break;
    case A_COPIAR:
        if (terminal) { if (XGetSelectionOwner(d, XA_PRIMARY) != None) mostra_aviso(_("Copiado")); }   /* já está copiado */
        else tecla(XK_Control_L, XK_c);   /* o aviso sai quando a CLIPBOARD mudar de dono */
        break;
    case A_RECORTAR: tecla(XK_Control_L, XK_x); break;
    case A_COLAR: tecla(XK_Shift_L, XK_Insert); break;
    case A_MAIS: clique(3, ox, oy, 1); break;
    }
}

/* ---------------- toque ---------------- */
static int abre_touch(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128];
    if (!dir) return -1;
    while ((e = readdir(dir))) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(nome, sizeof nome, f) && strstr(nome, "silead")) { fclose(f); snprintf(p, sizeof p, "/dev/input/%s", e->d_name); closedir(dir); return open(p, O_RDONLY | O_CLOEXEC); }
        fclose(f);
    }
    closedir(dir); return -1;
}
/* nossos apps (têm a barra própria do estacao.h, ou não têm texto): botão 3 ao soltar */
static const char *NATIVOS[] = {"lancador", "menu-iniciar", "alternador", "configuracoes", "arquivos", "vpn-fortinet",
    "armazenamento", "sobre", "loja", "calculadora", "captura", "calibra-toque", "botoes-tela", "standby-tela",
    "svkbd", "brisa-teclado", "teclas", "galeria", "tocador", "videos", "controle", "teste-toque", "monitor",
    "brisa-monitor", "relogio", "calendario", "ponte", "backup-nas", "tela", "vnc", "vnc-servidor", "yt",
    "lbreakout2", "ltris", "mpv", "feh", "mupdf", "mupdf-x11", "imagens",
    "prboom", "chocolate-doom", "opentyrian", "stella", "scummvm", "dosbox", "retroarch", NULL};
static const char *TERMINAIS[] = {"xterm", "uxterm", "urxvt", "st", "st-256color", "painel", NULL};
static int na_lista(const char *s, const char **l) { for (int i = 0; l[i]; i++) if (!strcasecmp(s, l[i])) return 1; return 0; }
static void classe_sob_ponteiro(char *nome, size_t n, int *px, int *py) {
    Window r, filho, j = raiz; int rx, ry, wx, wy; unsigned m;
    nome[0] = 0; *px = *py = 0;
    if (!XQueryPointer(d, raiz, &r, &filho, &rx, &ry, &wx, &wy, &m)) return;
    *px = rx; *py = ry;
    for (int i = 0; i < 8 && filho; i++) {
        j = filho; XClassHint ch = {0};
        if (XGetClassHint(d, j, &ch)) {
            if (ch.res_name) snprintf(nome, n, "%s", ch.res_name);
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
            if (nome[0]) return;
        }
        if (!XQueryPointer(d, j, &r, &filho, &rx, &ry, &wx, &wy, &m)) return;
    }
}

/* ---------------- modos de linha de comando (compatíveis com o area-transf) ---------------- */
static int modo_mostra(void) {
    Atom tipo; int fmt; unsigned long n, resto; unsigned char *dados = NULL;
    if (XGetWindowProperty(d, raiz, TEXTO_ATOM, 0, MAXTEXTO / 4, False, AnyPropertyType, &tipo, &fmt, &n, &resto, &dados) == Success && dados) { fwrite(dados, 1, n, stdout); XFree(dados); }
    return 0;
}
static int modo_copia(void) {
    size_t cap = 4096, n = 0; unsigned char *t = malloc(cap); int ch;
    while ((ch = getchar()) != EOF && n < MAXTEXTO) { if (n + 1 >= cap) t = realloc(t, cap *= 2); t[n++] = ch; }
    while (n && t[n - 1] == '\n') n--;
    XChangeProperty(d, raiz, TEXTO_ATOM, UTF8, 8, PropModeReplace, t, n);
    Window dono = XGetSelectionOwner(d, GERENTE);
    if (dono != None) {   /* o daemon assume (sem precisar deste processo ficar vivo) */
        XEvent e; memset(&e, 0, sizeof e); e.xclient.type = ClientMessage; e.xclient.window = dono; e.xclient.format = 32; e.xclient.message_type = COPIA_MSG;
        XSendEvent(d, dono, False, NoEventMask, &e); XFlush(d); return 0;
    }
    /* sem daemon: segura a seleção por até 5 s (como o antigo) */
    texto = t; ntexto = n; w = XCreateSimpleWindow(d, raiz, -10, -10, 1, 1, 0, 0, 0); assume(); XFlush(d);
    long ini = agora_ms(); XEvent e;
    while (agora_ms() - ini < 5000) {
        while (XPending(d)) { XNextEvent(d, &e); if (e.type == SelectionRequest) atende(&e.xselectionrequest); }
        usleep(20000);
    }
    return 0;
}

int main(int argc, char **argv) {
    if (!(d = XOpenDisplay(NULL))) return 1;
    scr = DefaultScreen(d); raiz = RootWindow(d, scr);
    CLIPBOARD = XInternAtom(d, "CLIPBOARD", False); UTF8 = XInternAtom(d, "UTF8_STRING", False);
    TARGETS = XInternAtom(d, "TARGETS", False); PROP = XInternAtom(d, "_AREA_TRANSF", False);
    TEXTO_ATOM = XInternAtom(d, "_ESTACAO_AREA_TRANSF", False); GERENTE = XInternAtom(d, "_BRISA_TEXTO", False);
    COPIA_MSG = XInternAtom(d, "_BRISA_TEXTO_COPIA", False);
    if (argc > 1 && !strcmp(argv[1], "--mostra")) return modo_mostra();
    if (argc > 1 && !strcmp(argv[1], "--copia")) return modo_copia();
    if (XGetSelectionOwner(d, GERENTE) != None) { fprintf(stderr, "brisa-texto: já está rodando\n"); return 0; }
    int fx, fe; if (!XFixesQueryExtension(d, &fx, &fe)) { fprintf(stderr, "brisa-texto: sem XFixes\n"); return 1; }
    int tx, te_, tma, tmi; int tem_xtest = XTestQueryExtension(d, &tx, &te_, &tma, &tmi);
    w = XCreateSimpleWindow(d, raiz, -10, -10, 1, 1, 0, 0, 0);
    XSetSelectionOwner(d, GERENTE, w, CurrentTime);
    XFixesSelectSelectionInput(d, raiz, XA_PRIMARY, XFixesSetSelectionOwnerNotifyMask | XFixesSelectionClientCloseNotifyMask | XFixesSelectionWindowDestroyNotifyMask);
    XFixesSelectSelectionInput(d, raiz, CLIPBOARD, XFixesSetSelectionOwnerNotifyMask | XFixesSelectionClientCloseNotifyMask | XFixesSelectionWindowDestroyNotifyMask);
    signal(SIGHUP, hup); signal(SIGPIPE, SIG_IGN);
    idioma_inicia("brisa-texto");
    int fd = -1, ligado = 1, tocando = 0, disparou = 0, cancelado = 0, primeiro = 0, x0 = 0, y0 = 0, x = 0, y = 0, aperto = -1;
    int px = 0, py = 0, nativo = 0, term = 0; long t0 = 0;
    for (;;) {
        if (reler) { reler = 0; ligado = conf_le_int("clique_longo", 1); }
        if (fd < 0 && tem_xtest) fd = abre_touch();
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (e.type == fx + XFixesSelectionNotify) {
                XFixesSelectionNotifyEvent *n = (XFixesSelectionNotifyEvent *)&e;
                if (n->owner == w) continue;
                if (n->owner == None) { if (texto) XSetSelectionOwner(d, n->selection, w, CurrentTime); continue; }   /* dono fechou */
                if (busca(n->selection)) {
                    XSetSelectionOwner(d, n->selection == XA_PRIMARY ? CLIPBOARD : XA_PRIMARY, w, CurrentTime);
                    if (n->selection == CLIPBOARD) mostra_aviso(_("Copiado"));   /* Copiar/Recortar de qualquer app */
                }
            } else if (e.type == SelectionRequest) atende(&e.xselectionrequest);
            else if (e.type == ClientMessage && e.xclient.message_type == COPIA_MSG) {   /* est_copia_dp / --copia */
                Atom tipo; int fmt; unsigned long n, resto; unsigned char *dados = NULL;
                if (XGetWindowProperty(d, raiz, TEXTO_ATOM, 0, MAXTEXTO / 4, False, AnyPropertyType, &tipo, &fmt, &n, &resto, &dados) == Success && dados) {
                    if (n) { free(texto); texto = malloc(n + 1); memcpy(texto, dados, n); texto[n] = 0; ntexto = n; assume(); mostra_aviso(_("Copiado")); }
                    XFree(dados);
                }
            } else if (aberta && e.xany.window == barra) {
                if (e.type == Expose) desenha_barra(-1);
                else if (e.type == ButtonPress) { aperto = zona_em(e.xbutton.x, e.xbutton.y); desenha_barra(aperto); }
                else if (e.type == ButtonRelease) {
                    int b = zona_em(e.xbutton.x, e.xbutton.y);
                    if (b >= 0 && b == aperto) executa(acoes[b]); else fecha_barra();   /* toque fora: fecha */
                    aperto = -1;
                }
            } else if (aberta && e.type == ButtonRelease) fecha_barra();   /* toque fora (ponteiro preso na barra) */
        }
        /* depois que o dedo sobe a barra pega o ponteiro (toque fora = fecha) */
        if (aberta && !pegou && !tocando)
            pegou = XGrabPointer(d, barra, False, ButtonPressMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime) == GrabSuccess;
        /* prazo do poll: nenhum em repouso */
        int espera = -1; long t = agora_ms();
        if (tocando && !disparou && !cancelado && ligado && !aberta) { long r = ESPERA_MS - (t - t0); espera = r > 0 ? (int)r : 0; }
        if (aviso_ate) { long r = aviso_ate - t; if (r <= 0) { fecha_aviso(); } else if (espera < 0 || r < espera) espera = (int)r; }
        XFlush(d);
        struct pollfd pf[2] = {{ConnectionNumber(d), POLLIN, 0}, {fd, POLLIN, 0}};
        int n = poll(pf, fd >= 0 ? 2 : 1, espera);
        if (reler) continue;
        if (n == 0 && tocando && !disparou && !cancelado && ligado && !aberta && agora_ms() - t0 >= ESPERA_MS) {   /* segurou parado: anel */
            disparou = 1;
            char cl[64]; classe_sob_ponteiro(cl, sizeof cl, &px, &py);
            nativo = !cl[0] || na_lista(cl, NATIVOS); term = na_lista(cl, TERMINAIS);
            if (!nativo) mostra_anel(px, py);
            else { XTestFakeButtonEvent(d, 3, True, 0); XTestFakeButtonEvent(d, 3, False, 0); XFlush(d); }   /* nossos apps: na hora (como antes) */
            continue;
        }
        if (fd < 0 || n <= 0 || !(pf[1].revents & (POLLIN | POLLERR | POLLHUP))) continue;
        if (pf[1].revents & (POLLERR | POLLHUP)) { close(fd); fd = -1; continue; }
        struct input_event ev[16];
        ssize_t r = read(fd, ev, sizeof ev);
        if (r <= 0) { if (r == 0) { close(fd); fd = -1; } continue; }
        for (int k = 0; k < (int)(r / sizeof ev[0]); k++) {
            struct input_event *v = &ev[k];
            if (v->type == EV_ABS && (v->code == ABS_X || v->code == ABS_MT_POSITION_X)) x = v->value;
            if (v->type == EV_ABS && (v->code == ABS_Y || v->code == ABS_MT_POSITION_Y)) y = v->value;
            if (v->type == EV_KEY && v->code == BTN_TOUCH) {
                if (v->value) { tocando = 1; disparou = cancelado = 0; primeiro = 1; t0 = agora_ms(); }
                else {
                    tocando = 0;
                    if (disparou && !nativo && ligado) {   /* soltou depois do toque longo: barra */
                        esconde_anel(); int qx, qy; char cl[64]; classe_sob_ponteiro(cl, sizeof cl, &qx, &qy);
                        abre_barra(qx, qy, term);
                    }
                    disparou = 0;
                }
            }
            if (v->type == EV_SYN && tocando) {
                if (primeiro) { x0 = x; y0 = y; primeiro = 0; }
                else if (!disparou && !cancelado && (abs(x - x0) > TOLERANCIA || abs(y - y0) > TOLERANCIA)) cancelado = 1;   /* arrastou antes: não é toque longo */
            }
        }
    }
}
