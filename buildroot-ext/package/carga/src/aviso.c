/*
 * aviso-janela: mensagem do sistema na tela (06/12; primeiro uso: bateria baixa). Instalado como /usr/bin/aviso-janela
 * desde 22/12 (antes "aviso", que colidia com o comando da central Brisa Avisos; o "aviso" novo ainda aceita a forma
 * antiga com 3 argumentos e chama este).
 *   aviso-janela "Título" "Texto" [segundos]     fecha no OK, no ✕ ou sozinho depois de N s (padrão 30; 0 = só no OK)
 * Instância única (classe "aviso"): um aviso novo com outro já aberto só traz o antigo para a frente.
 * 15/12: botão OK no idioma escolhido (idioma.h, catálogo comum); título e texto já vêm traduzidos de quem chama.
 */
#include <X11/Xlib.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"

static Display *d; static Window win; static int W = 800, H = 451;
static cairo_surface_t *sup; static cairo_t *cr;
static const char *titulo, *msg;

/* texto em várias linhas, quebrando nas palavras (F6, 24/12: est_quebra; entrelinha cresce com o texto acima de 100%;
   linhas só até ymax, a última com "…"). Com a fonte padrão sai igual ao parágrafo de antes. */
static double paragrafo(const char *s, double x, double y, double tam, double maxw, double ymax) {
    double k = EST_FONTE > 1 ? EST_FONTE : 1, lh = tam * 1.45 * k;
    int maxl = (int)((ymax - y) / lh) + 1; if (maxl < 1) maxl = 1; if (maxl > 12) maxl = 12;
    char l[12][160]; int n = est_quebra(cr, s, maxw, tam, 0, l, maxl);
    for (int i = 0; i < n; i++) { est_texto(cr, l[i], x, y, tam, 0, 1, 0); y += lh; }
    return y;
}
static void desenha(void) {
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    double cw = W - 80, ch = H - 60, cx = 40, cy = 30;
    est_cartao(cr, cx, cy, cw, ch, 0);
    double bw = 200, bh = 56, bx = (W - bw) / 2, by = cy + ch - bh - 24;
    est_cor(cr, T.perigo, 1); est_rotulo(cr, titulo, W / 2.0, cy + 58, cw - 40, 26, 1, 1);
    est_cor(cr, T.texto, 1); paragrafo(msg, W / 2.0, cy + 110, 18, cw - 60, by - 14 - 18 * 0.3 * EST_FONTE);
    est_botao(cr, bx, by, bw, bh, _("OK"), T.destaque, 20); zona(bx - 10, by - 10, bw + 20, bh + 20, 1);
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite → curta/piso/"…" */
    if (getenv("AVISO_JANELA_PNG")) {   /* F6 (24/12): prévia sem X; AVISO_JANELA_W/_H */
        titulo = argc > 1 ? argv[1] : "Bateria fraca";
        msg = argc > 2 ? argv[2] : "A bateria está em 5%. Ligue o carregador agora: com 3% o tablet desliga sozinho para proteger os seus arquivos e as configurações.";
        tema_carrega(); idioma_inicia("aviso");
        if (getenv("AVISO_JANELA_W")) W = atoi(getenv("AVISO_JANELA_W"));
        if (getenv("AVISO_JANELA_H")) H = atoi(getenv("AVISO_JANELA_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        desenha(); cairo_surface_write_to_png(sup, getenv("AVISO_JANELA_PNG")); return 0;
    }
    if (argc < 3) { fprintf(stderr, "uso: aviso-janela \"Título\" \"Texto\" [segundos]\n"); return 1; }
    titulo = argv[1]; msg = argv[2]; int seg = argc > 3 ? atoi(argv[3]) : 30;
    if (!(d = XOpenDisplay(NULL))) return 1;
    if (est_ja_aberto(d, "aviso")) return 0;
    tema_carrega(); idioma_inicia("aviso");
    int scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, titulo, "aviso");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    time_t fim = seg > 0 ? time(NULL) + seg : 0; int alvo = -1;
    for (;;) {
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (est_pediu_fechar(&e) || e.type == KeyPress) return 0;
            if (e.type == Expose && e.xexpose.count == 0) desenha();
            else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
                W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
            } else if (e.type == ButtonPress && e.xbutton.button == 1) {
                alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d);
            } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
                if (alvo == 1 && zona_em(e.xbutton.x, e.xbutton.y) == 1) return 0;
                alvo = -1; desenha();
            }
        }
        if (fim && time(NULL) >= fim) return 0;
        struct pollfd p = {ConnectionNumber(d), POLLIN, 0}; poll(&p, 1, 1000);
    }
}
