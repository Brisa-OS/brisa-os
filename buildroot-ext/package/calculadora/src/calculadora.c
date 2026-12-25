/*
 * calculadora 1.0: calculadora touch com botões grandes (substitui o xcalc).
 * Operações + − × ÷, %, ±, vírgula decimal, ⌫ e C. Encadeia: 2 + 3 × 4 = 20 (como as de bolso).
 * 1.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <ctype.h>
#include "estacao.h"
#include "idioma.h"

#define TOPO 0   /* sem cabeçalho próprio: título e ✕ na barra do Matchbox */
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char visor[40] = "0", conta[80] = "";
static double acum; static char op; static int novo = 1, erro;
static const char *TECLAS[5][4] = {{"C", "±", "%", "÷"}, {"7", "8", "9", "×"}, {"4", "5", "6", "−"}, {"1", "2", "3", "+"}, {"0", ",", "⌫", "="}};

static double valor(void) { char b[40]; snprintf(b, sizeof b, "%s", visor); for (char *p = b; *p; p++) if (*p == ',') *p = '.'; return atof(b); }
static void mostra(double v) {
    if (!isfinite(v)) { snprintf(visor, sizeof visor, _("Erro")); erro = 1; return; }
    snprintf(visor, sizeof visor, "%.10g", v);
    for (char *p = visor; *p; p++) if (*p == '.') *p = ',';
}
static double calcula(double a, char o, double b) {
    switch (o) { case '+': return a + b; case '-': return a - b; case '*': return a * b; case '/': return b == 0 ? NAN : a / b; }
    return b;
}
static void tecla(const char *t) {
    if (erro && strcmp(t, "C")) return;
    if (!strcmp(t, "C")) { snprintf(visor, sizeof visor, "0"); conta[0] = 0; acum = 0; op = 0; novo = 1; erro = 0; return; }
    if (isdigit((unsigned char)t[0])) {
        if (novo || !strcmp(visor, "0")) { snprintf(visor, sizeof visor, "%s", t); novo = 0; }
        else if (strlen(visor) < 15) strcat(visor, t);
        return;
    }
    if (!strcmp(t, ",")) { if (novo) { snprintf(visor, sizeof visor, "0,"); novo = 0; } else if (!strchr(visor, ',')) strcat(visor, ","); return; }
    if (!strcmp(t, "⌫")) { if (!novo) { size_t n = strlen(visor); if (n > 1) visor[n - 1] = 0; else snprintf(visor, sizeof visor, "0"); } return; }
    if (!strcmp(t, "±")) { if (strcmp(visor, "0")) { if (visor[0] == '-') memmove(visor, visor + 1, strlen(visor)); else { memmove(visor + 1, visor, strlen(visor) + 1); visor[0] = '-'; } } return; }
    if (!strcmp(t, "%")) { mostra(op ? acum * valor() / 100 : valor() / 100); novo = 1; return; }
    char o = !strcmp(t, "+") ? '+' : !strcmp(t, "−") ? '-' : !strcmp(t, "×") ? '*' : !strcmp(t, "÷") ? '/' : '=';
    double v = valor();
    if (op && !novo) { acum = calcula(acum, op, v); mostra(acum); } else if (!op) acum = v;
    if (o == '=') { conta[0] = 0; op = 0; }
    else { op = o; char a[40]; snprintf(a, sizeof a, "%s", visor); snprintf(conta, sizeof conta, "%s %s", a, t); }
    novo = 1;
}
/* F6: tamanho que faz um NÚMERO caber (número não leva "…"): mesmos passos de 0,5 px do est_texto (a 100% sai igual) */
static double cabe(const char *s, double tam, int neg, double maxw) {
    double px = tam * EST_FONTE; while (px > 8 && est_mede_px(cr, s, px, neg) > maxw) px -= 0.5;
    return px / EST_FONTE;
}
static void desenha(void) {
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    double k = EST_FONTE > 1 ? EST_FONTE : 1;   /* F6: o visor cresce com o texto */
    est_fundo(cr, W, H);
    /* visor */
    double vx = 12, vy = TOPO + 10, vw = W - 24, vh = 92 * k;
    est_cartao(cr, vx, vy, vw, vh, 0);
    est_cor(cr, T.texto2, 1); est_texto(cr, conta, vx + vw - 16, vy + 28 * k, cabe(conta, 16, 0, vw - 30), 0, 2, vw - 30);
    est_cor(cr, T.texto, 1); est_texto(cr, visor, vx + vw - 16, vy + 76 * k, cabe(visor, 44, 1, vw - 30), 1, 2, vw - 30);
    /* teclado 4x5 */
    double gy = vy + vh + 10, m = 8, bw = (W - 24 - m * 3) / 4.0, bh = (H - gy - 10 - m * 4) / 5.0;
    for (int l = 0; l < 5; l++) for (int c = 0; c < 4; c++) {
        double x = 12 + c * (bw + m), y = gy + l * (bh + m); const char *t = TECLAS[l][c];
        const char *cor = c == 3 ? T.destaque : l == 0 ? (T.escuro ? "#3a4d61" : "#9db4cc") : NULL;
        if (!strcmp(t, "=")) cor = T.ok;
        if (cor) est_botao(cr, x, y, bw, bh, t, cor, 26);
        else { est_cartao(cr, x, y, bw, bh, 0); est_cor(cr, T.texto, 1); est_texto(cr, t, x + bw / 2, y + bh / 2 + 10, 28, 1, 1, 0); }
        zona(x, y, bw, bh, l * 4 + c);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
int main(void) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite abreviam / "…" em vez de encolher sem fim */
    if (getenv("CALCULADORA_PNG")) {   /* prévia sem X (F6, 24/12): uma conta no meio */
        tema_carrega(); idioma_inicia("calculadora");
        if (getenv("CALCULADORA_W")) W = atoi(getenv("CALCULADORA_W"));
        if (getenv("CALCULADORA_H")) H = atoi(getenv("CALCULADORA_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        const char *k[] = {"1", "2", "3", "4", ",", "5", "×", "6", "7", "8", "9"};
        for (unsigned i = 0; i < sizeof k / sizeof *k; i++) tecla(k[i]);
        desenha(); cairo_surface_write_to_png(sup, getenv("CALCULADORA_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    if (est_ja_aberto(d, "calculadora")) return 0;   /* já aberto: traz para a frente */
    tema_carrega(); idioma_inicia("calculadora");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Calculadora"), "calculadora");   /* maximizada abaixo da barra de status */
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int alvo = -1; XEvent e;
    for (;;) {
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress) {   /* teclado físico/virtual também funciona */
            char b[8] = ""; KeySym k; XLookupString(&e.xkey, b, sizeof b, &k, NULL);
            if (k == XK_Escape) break;
            const char *t = NULL;
            if (b[0] >= '0' && b[0] <= '9') { b[1] = 0; t = b; }
            else if (b[0] == '+') t = "+"; else if (b[0] == '-') t = "−"; else if (b[0] == '*') t = "×"; else if (b[0] == '/') t = "÷";
            else if (b[0] == ',' || b[0] == '.') t = ","; else if (k == XK_Return || b[0] == '=') t = "="; else if (k == XK_BackSpace) t = "⌫";
            if (t) { tecla(t); desenha(); }
        } else if (e.type == ButtonPress && e.xbutton.button == 1) { alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y); if (z < 0 || z != alvo) { desenha(); continue; }
            if (z == 100) break;
            tecla(TECLAS[z / 4][z % 4]); desenha();
        }
    }
    return 0;
}
