/*
 * avisos — Brisa Avisos (C14 do docs/28, 21/12/2026, alpha 0.1): a central de avisos do tablet.
 *   - quem quer avisar roda o comando "aviso [-o origem] [-a] texto" (alarmes, bateria, backup, Monitor, loja...);
 *     ele grava uma linha em /root/.estacao/avisos.txt (seq, hora, origem, nível, texto);
 *   - este app lista os avisos (mais novo no alto), com os NÃO LIDOS realçados (bolinha + negrito); ao abrir, todos
 *     passam a lidos (o realce continua até fechar); tocar num aviso mostra o texto inteiro; "Limpar" apaga tudo;
 *   - aberto, recarrega sozinho quando chega aviso novo (o comando manda SIGUSR1): nada de temporizador;
 *   - "avisos --balao texto [alerta]": balão no alto da tela por 5 s (o comando chama); tocar abre a lista.
 * Leveza: sem temporizador parado (select sem prazo; só o balão tem prazo); desenho em buffer duplo.
 * Teste: AVISOS_DIR=<pasta> (no lugar de /root/.estacao) e AVISOS_ESTADO=<arquivo> (estado + zonas a cada desenho).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <errno.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char DIRA[300], ARQ[340], LIDO[340];
static volatile sig_atomic_t sair, recarregar;

enum { Z_LIMPAR = 1, Z_D_SIM, Z_D_NAO, Z_LISTA = 90, Z_ITEM = 100 };
typedef struct { long seq; time_t t; char origem[32]; int alerta; char txt[404]; int novo; } Aviso;
#define MAXA 300
static Aviso av[MAXA]; static int na;
static long lido0 = -1;            /* "lido até" quando o app abriu: o que vier depois fica realçado nesta sessão */
static int aberto_item = -1;       /* aviso com o texto inteiro à mostra */
static int dlg_limpar;
static double rol;

static long le_lido(void) { long v = 0; FILE *f = fopen(LIDO, "r"); if (f) { if (fscanf(f, "%ld", &v) != 1) v = 0; fclose(f); } return v; }
static void grava_lido(long v) {
    char tmp[360]; snprintf(tmp, sizeof tmp, "%s.novo", LIDO);
    FILE *f = fopen(tmp, "w"); if (!f) return; fprintf(f, "%ld\n", v); fclose(f); rename(tmp, LIDO);
}
static void carrega(void) {
    na = 0; FILE *f = fopen(ARQ, "r"); char l[600];
    if (lido0 < 0) lido0 = le_lido();
    long maxseq = 0;
    Aviso tmp[MAXA]; int n = 0;   /* lê na ordem do arquivo (antigo → novo); guarda os MAXA mais novos */
    while (f && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        char *c[5]; int k = 0; char *p = l;
        while (k < 5) { c[k++] = p; char *t = strchr(p, '\t'); if (!t || k == 5) break; *t = 0; p = t + 1; }
        if (k < 5) continue;
        Aviso *a = &tmp[n % MAXA];
        a->seq = atol(c[0]); a->t = (time_t)atol(c[1]);
        snprintf(a->origem, sizeof a->origem, "%s", c[2]); a->alerta = !strcmp(c[3], "alerta");
        snprintf(a->txt, sizeof a->txt, "%s", c[4]);
        a->novo = a->seq > lido0;
        if (a->seq > maxseq) maxseq = a->seq;
        n++;
    }
    if (f) fclose(f);
    int tot = n < MAXA ? n : MAXA;
    for (int i = 0; i < tot; i++) av[i] = tmp[(n - 1 - i) % MAXA];   /* mais novo primeiro */
    na = tot;
    if (maxseq > le_lido()) grava_lido(maxseq);   /* abrir = ler */
    if (aberto_item >= na) aberto_item = -1;
}

/* ---------------------------------------------------------------- desenho */
static const char *glifo_de(const char *o) {
    if (!strcmp(o, "alarme") || !strcmp(o, "relogio") || !strcmp(o, "calendario")) return "relogio";
    if (!strcmp(o, "bateria") || !strcmp(o, "energia")) return "energia";
    if (!strcmp(o, "backup")) return "nuvem";
    if (!strcmp(o, "monitor")) return "pulso";
    if (!strcmp(o, "loja")) return "sacola";
    if (!strcmp(o, "wifi")) return "wifi";
    return "sino";
}
static void quando(time_t t, char *o, size_t n) {
    time_t h = time(NULL); struct tm a, b; localtime_r(&t, &a); localtime_r(&h, &b);
    if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday) strftime(o, n, "%H:%M", &a);
    else if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday - 1) snprintf(o, n, _("ontem %02d:%02d"), a.tm_hour, a.tm_min);
    else snprintf(o, n, "%02d/%02d %02d:%02d", a.tm_mday, a.tm_mon + 1, a.tm_hour, a.tm_min);
}
/* quebra o texto em até maxl linhas na largura (devolve o nº de linhas) */
static int quebra(const char *s, double maxw, double tam, int negrito, char out[][200], int maxl) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam * EST_FONTE);
    int nl = 0; const char *p = s;
    while (*p && nl < maxl) {
        while (*p == ' ') p++;
        int ult = -1, i = 0; char b[200];
        for (; p[i] && i < 198; ) {
            int j = tu_prox(p, i, (int)strlen(p)); memcpy(b, p, j); b[j] = 0;
            cairo_text_extents_t te; cairo_text_extents(cr, b, &te);
            if (te.x_advance > maxw && i > 0) break;
            if (p[i] == ' ') ult = i;
            i = j;
        }
        if (p[i] && ult > 0) i = ult;
        if (nl == maxl - 1 && p[i]) {   /* última linha: "…" */
            int k = i; while (k > 0) { snprintf(b, sizeof b, "%.*s…", k, p); cairo_text_extents_t te; cairo_text_extents(cr, b, &te); if (te.x_advance <= maxw) break; k = tu_ant(p, k); }
            snprintf(out[nl++], 200, "%s", b); break;
        }
        snprintf(out[nl++], 200, "%.*s", i, p); p += i;
    }
    return nl;
}
static int nao_lidos(void) { int n = 0; for (int i = 0; i < na; i++) n += av[i].novo; return n; }
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere() && d) est_janela_app(d, win, _("Avisos"), "avisos");
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    double m = 10, bh = 52, y = 8;
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, bh + 16); cairo_fill(cr);
    est_glifo(cr, "sino", m + 24, y + bh / 2, 28, T.barra_txt, 1);
    char t[120]; int nn = nao_lidos();
    if (!na) snprintf(t, sizeof t, "%s", _("Nenhum aviso"));
    else if (nn) snprintf(t, sizeof t, _n("%d novo", "%d novos", nn), nn);
    else snprintf(t, sizeof t, _n("%d aviso", "%d avisos", na), na);
    est_cor(cr, T.barra_txt, 1); est_rotulo(cr, t, m + 52, y + bh / 2 + 7, W - 2 * m - 52 - 150, 18, 1, 0);
    if (na) { est_pilula(cr, W - m - 130, y + 4, 130, bh - 8, _("Limpar"), T.perigo, 1, 15); zona(W - m - 130, y, 130, bh, Z_LIMPAR); }
    y = bh + 16 + 8;
    double area = H - y;
    /* alturas: item fechado 76; aberto cresce com o texto (até 8 linhas) */
    char lin[8][200]; double tam = 15, lh = 20 * EST_FONTE, tw = W - 2 * m - 70 - 16;
    double hs[MAXA], tot = 0;
    for (int i = 0; i < na; i++) {
        int nl = quebra(av[i].txt, tw, tam, av[i].novo, lin, i == aberto_item ? 8 : 2);
        hs[i] = 36 + nl * lh + 14; if (hs[i] < 76) hs[i] = 76; tot += hs[i] + 8;
    }
    double maxrol = tot - area + 8; if (maxrol < 0) maxrol = 0;
    if (rol > maxrol) rol = maxrol;
    if (rol < 0) rol = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y, W, area); cairo_clip(cr);
    zona(0, y, W, area, Z_LISTA);
    if (!na) {
        est_glifo(cr, "sino", W / 2.0, y + 80, 56, T.texto2, 0.5);
        est_cor(cr, T.texto2, 1); est_texto_caixa(cr, _("Os avisos de alarmes, bateria, backup, Monitor e loja aparecem aqui."), 20, y + 140 - 15 * EST_FONTE * 0.95, W - 40, 15, 0, 3, 1);   /* F6: quebra (1 linha = igual) */
    }
    double iy = y - rol;
    for (int i = 0; i < na; i++) {
        double ih = hs[i];
        if (iy + ih >= y && iy <= y + area) {
            Aviso *a = &av[i];
            est_cartao(cr, m, iy, W - 2 * m, ih, i == aberto_item);
            const char *cor = a->alerta ? T.perigo : est_cor_de(a->origem);
            est_cor(cr, cor, 1); est_ret(cr, m + 12, iy + 14, 44, 44, 12); cairo_fill(cr);
            est_glifo(cr, glifo_de(a->origem), m + 34, iy + 36, 26, "#ffffff", 1);
            char q[40]; quando(a->t, q, sizeof q);
            est_cor(cr, T.texto2, 1); double qw = est_rotulo(cr, q, W - m - 14, iy + 24, 140, 12.5, 0, 2);
            est_cor(cr, a->alerta ? T.perigo : T.texto2, 1); est_rotulo(cr, a->origem, m + 70, iy + 24, W - 2 * m - 100 - qw, 12.5, 1, 0);
            if (a->novo) { est_cor(cr, T.destaque, 1); cairo_arc(cr, W - m - 22 - qw, iy + 20, 5, 0, 2 * M_PI); cairo_fill(cr); }
            int nl = quebra(a->txt, tw, tam, a->novo, lin, i == aberto_item ? 8 : 2);
            est_cor(cr, T.texto, 1);
            for (int k = 0; k < nl; k++) est_texto(cr, lin[k], m + 70, iy + 36 + 14 + k * lh, tam, a->novo, 0, 0);
            double a0 = iy > y ? iy : y, a1 = iy + ih < y + area ? iy + ih : y + area;
            if (a1 - a0 >= 16) zona(m, a0, W - 2 * m, a1 - a0, Z_ITEM + i);
        }
        iy += ih + 8;
    }
    cairo_restore(cr);
    if (dlg_limpar) {
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.5); cairo_fill(cr);
        zonas_limpa();
        double cw = W - 40 < 480 ? W - 40 : 480, chh = 180, cx = (W - cw) / 2, cy = (H - chh) / 2;
        est_cartao(cr, cx, cy, cw, chh, 0);
        char q[120]; snprintf(q, sizeof q, _n("Apagar %d aviso?", "Apagar %d avisos?", na), na);
        est_cor(cr, T.texto, 1); est_rotulo(cr, q, cx + 20, cy + 44, cw - 40, 18, 1, 0);
        double bw = (cw - 3 * 16) / 2, yb = cy + chh - 76;
        est_botao(cr, cx + 16, yb, bw, 58, _("Apagar"), T.perigo, 16); zona(cx + 16, yb, bw, 58, Z_D_SIM);
        est_botao(cr, cx + 32 + bw, yb, bw, 58, _("Cancelar"), T.texto2, 16); zona(cx + 32 + bw, yb, bw, 58, Z_D_NAO);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    /* estado para o teste */
    if (tu_estado_abre("AVISOS_ESTADO")) {
        int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch);
        fprintf(tu_est_f, "origem=%d %d\nW=%d\nH=%d\ntela=lista\navisos=%d\nnovos=%d\naberto=%d\ndialogo=%d\nrol=%.0f\n", ox, oy, W, H, na, nn, aberto_item, dlg_limpar, rol);
        for (int i = 0; i < na; i++) fprintf(tu_est_f, "item %d %ld %s %d %s\n", Z_ITEM + i, av[i].seq, av[i].origem, av[i].novo, av[i].txt);
        tu_estado_fecha();
    }
}
static void toque(int z) {
    if (dlg_limpar) {
        if (z == Z_D_SIM) { FILE *f = fopen(ARQ, "w"); if (f) fclose(f); na = 0; aberto_item = -1; rol = 0; }
        dlg_limpar = 0; return;
    }
    if (z == Z_LIMPAR) { dlg_limpar = 1; return; }
    if (z >= Z_ITEM && z < Z_ITEM + na) { int i = z - Z_ITEM; aberto_item = aberto_item == i ? -1 : i; }
}

/* ---------------------------------------------------------------- balão (avisos --balao texto [alerta]) */
static int balao(const char *txt, int alerta) {
    /* um balão por vez: o novo fecha o anterior */
    FILE *pf = fopen("/tmp/avisos-balao.pid", "r"); int velho = 0;
    if (pf) { if (fscanf(pf, "%d", &velho) == 1 && velho > 1 && velho != getpid()) kill(velho, SIGTERM); fclose(pf); }
    pf = fopen("/tmp/avisos-balao.pid", "w"); if (pf) { fprintf(pf, "%d\n", (int)getpid()); fclose(pf); }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega(); idioma_inicia("avisos");
    scr = DefaultScreen(d); int SW = DisplayWidth(d, scr);
    W = SW - 16 < 640 ? SW - 16 : 640; H = 72;
    XSetWindowAttributes at; at.override_redirect = True;
    win = XCreateWindow(d, RootWindow(d, scr), (SW - W) / 2, 6, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect, &at);
    XClassHint chh = {"avisos-balao", "avisos-balao"}; XSetClassHint(d, win, &chh); XStoreName(d, win, "avisos-balao");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
    int tocou = 0;
    while (!sair) {
        while (!XPending(d) && !sair) {
            struct timespec t1; clock_gettime(CLOCK_MONOTONIC, &t1);
            double falta = 5.0 - ((t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9);
            if (falta <= 0) { sair = 1; break; }
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            struct timeval tv = {(long)falta, (long)((falta - (long)falta) * 1e6)};
            select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv);
        }
        if (sair) break;
        XEvent e; XNextEvent(d, &e);
        if (e.type == Expose && e.xexpose.count == 0) {
            cairo_push_group(cr);
            est_cor(cr, "#0b1219", 0.92); cairo_paint(cr);
            est_cor(cr, alerta ? T.perigo : T.destaque, 1); est_ret(cr, 12, 12, 48, 48, 12); cairo_fill(cr);
            est_glifo(cr, "sino", 36, 36, 28, "#ffffff", 1);
            char lin[2][200]; int nl = quebra(txt, W - 90, 15, 1, lin, 2);
            est_cor(cr, "#ffffff", 1);
            for (int k = 0; k < nl; k++) est_texto(cr, lin[k], 74, nl == 1 ? 42 : 31 + k * 22, 15, 1, 0, 0);
            cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); XFlush(d);
            XRaiseWindow(d, win);
        } else if (e.type == ButtonRelease) { tocou = 1; break; }
    }
    XDestroyWindow(d, win); XCloseDisplay(d);
    pf = fopen("/tmp/avisos-balao.pid", "r"); int dono = 0;
    if (pf) { if (fscanf(pf, "%d", &dono) != 1) dono = 0; fclose(pf); if (dono == getpid()) unlink("/tmp/avisos-balao.pid"); }
    if (tocou) { const char *b = getenv("AVISOS_BIN"); char c[300]; snprintf(c, sizeof c, "%s", b && *b ? b : "avisos"); execlp(c, c, (char *)NULL); }
    return 0;
}

/* ---------------------------------------------------------------- principal */
static void ao_sinal(int s) { (void)s; sair = 1; }
static void ao_usr1(int s) { (void)s; recarregar = 1; }
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (docs/36 §18): est_texto/est_botao/est_pilula com limite → curta, piso 0,85×, "…" */
    const char *e = getenv("AVISOS_DIR");
    snprintf(DIRA, sizeof DIRA, "%s", e && *e ? e : "/root/.estacao");
    snprintf(ARQ, sizeof ARQ, "%s/avisos.txt", DIRA); snprintf(LIDO, sizeof LIDO, "%s/avisos.lido", DIRA);
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal;
    sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    if (argc > 2 && !strcmp(argv[1], "--balao")) return balao(argv[2], argc > 3 && !strcmp(argv[3], "alerta"));
    sg.sa_handler = ao_usr1; sigaction(SIGUSR1, &sg, NULL);   /* sem SA_RESTART: acorda o select */
    const char *png = getenv("AVISOS_PNG");   /* prévia no PC (sem X) */
    if (png) {
        tema_carrega(); idioma_inicia("avisos");
        if (getenv("AVISOS_W")) W = atoi(getenv("AVISOS_W"));
        if (getenv("AVISOS_H")) H = atoi(getenv("AVISOS_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        lido0 = 0; carrega(); desenha(); cairo_surface_write_to_png(sup, png); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "avisos: sem DISPLAY\n"); return 1; }
    tema_carrega();
    if (est_ja_aberto(d, "avisos")) return 0;
    idioma_inicia("avisos");
    signal(SIGCHLD, SIG_IGN);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Avisos"), "avisos");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega();
    int alvo = -1, py0 = 0, arrastou = 0; double rol0 = 0; XEvent ev; EstGesto gst = {0};
    while (!sair) {
        while (!XPending(d) && !sair && !recarregar) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            select(ConnectionNumber(d) + 1, &fs, NULL, NULL, NULL);
        }
        if (sair) break;
        if (recarregar) { recarregar = 0; carrega(); desenha(); continue; }
        XNextEvent(d, &ev);
        if (est_pediu_fechar(&ev)) break;
        if (ev.type == Expose && ev.xexpose.count == 0) desenha();
        else if (ev.type == ConfigureNotify && (ev.xconfigure.width != W || ev.xconfigure.height != H)) {
            W = ev.xconfigure.width; H = ev.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (ev.type == KeyPress) {
            KeySym ks = XLookupKeysym(&ev.xkey, 0);
            if (ks == XK_Escape) { if (dlg_limpar) { dlg_limpar = 0; desenha(); } else break; }
        } else if (ev.type == ButtonPress && (ev.xbutton.button == 4 || ev.xbutton.button == 5)) {
            rol += ev.xbutton.button == 4 ? -60 : 60; desenha();
        } else if (ev.type == ButtonPress && ev.xbutton.button == 1) {
            alvo = zona_em(ev.xbutton.x, ev.xbutton.y); py0 = ev.xbutton.y; arrastou = 0; rol0 = rol;
            est_gesto_aperta(&gst, &ev.xbutton);   /* 23/12 (NO6): toque × rolagem */
            if (alvo != Z_LISTA && !(alvo >= Z_ITEM)) { est_realca(cr, sup, ev.xbutton.x, ev.xbutton.y); XFlush(d); }
        } else if (ev.type == MotionNotify && alvo >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &ev)) ;
            est_gesto_move(&gst, ev.xmotion.x, ev.xmotion.y);
            int dy = ev.xmotion.y - py0;
            if ((alvo == Z_LISTA || alvo >= Z_ITEM) && !dlg_limpar && (arrastou || abs(dy) > 14)) { arrastou = 1; rol = rol0 - dy; desenha(); }
        } else if (ev.type == ButtonRelease && ev.xbutton.button == 1) {
            int z = zona_em(ev.xbutton.x, ev.xbutton.y);
            int gclique = est_gesto_clique(&gst, &ev.xbutton);   /* 23/12 (NO6): item da lista só com toque curto e parado */
            if (!arrastou && alvo >= 0 && (alvo >= Z_ITEM ? gclique : z == alvo)) toque(alvo);
            alvo = -1; arrastou = 0; desenha();
        }
    }
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
