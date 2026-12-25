/*
 * galeria 1.0 (comando "imagens"): visualizador de fotos touch da Estação A13 (cairo + imlib2).
 *   imagens [PASTA | ARQUIVO]     (padrão: /root/Imagens)
 * - Galeria: miniaturas da pasta; tocar abre a foto.
 * - Foto: ajustada à tela; deslizar o dedo para o lado = anterior/próxima; com zoom, arrastar move.
 *   Barra de baixo: ◀  ▶  Girar  −  +  Definir fundo  Galeria.
 * - "Definir fundo" copia a foto para /root/.fundo e avisa o lançador (SIGHUP).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <Imlib2.h>
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <sys/stat.h>
#include "estacao.h"
#include "idioma.h"

#define MAXF 512
#define BARRA_B barra_b()   /* barra de botões da foto: 64 px; F6: 120 (duas fileiras) quando os rótulos não cabem */
static int barra_b(void);
#define CEL_W 190
#define CEL_H 150
static char pasta[PATH_MAX] = "/root/Imagens", arq[MAXF][256]; static int nf, atual = -1;
static cairo_surface_t *mini[MAXF];          /* miniaturas (feitas sob demanda) */
static cairo_surface_t *foto; static int giro; static double zoom = 1, px_off, py_off;
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rolagem, rol_max; static char msg[160];

static int e_imagem(const char *n) {
    const char *p = strrchr(n, '.'); if (!p) return 0;
    char e[8]; snprintf(e, sizeof e, "%s", p + 1); for (char *c = e; *c; c++) *c = tolower((unsigned char)*c);
    return !strcmp(e, "jpg") || !strcmp(e, "jpeg") || !strcmp(e, "png") || !strcmp(e, "gif") || !strcmp(e, "bmp") ||
           !strcmp(e, "webp") || !strcmp(e, "tif") || !strcmp(e, "tiff") || !strcmp(e, "ppm");
}
static int cmp(const void *a, const void *b) { return strcasecmp(a, b); }
static void le_pasta(void) {
    for (int i = 0; i < nf; i++) if (mini[i]) { cairo_surface_destroy(mini[i]); mini[i] = NULL; }
    nf = 0; DIR *dp = opendir(pasta); struct dirent *e;
    if (dp) { while ((e = readdir(dp)) && nf < MAXF) if (e->d_name[0] != '.' && e_imagem(e->d_name)) snprintf(arq[nf++], 256, "%s", e->d_name); closedir(dp); }
    qsort(arq, nf, sizeof arq[0], cmp);
}
/* imlib2 -> superfície cairo, cabendo em (mw x mh) e girada giro*90° */
static cairo_surface_t *carrega(const char *nome, int mw, int mh, int rot) {
    char p[PATH_MAX + 260]; snprintf(p, sizeof p, "%s/%s", pasta, nome);
    Imlib_Image im = imlib_load_image(p); if (!im) return NULL;
    imlib_context_set_image(im);
    if (rot) imlib_image_orientate(rot);
    int iw = imlib_image_get_width(), ih = imlib_image_get_height();
    double esc = (double)mw / iw < (double)mh / ih ? (double)mw / iw : (double)mh / ih;
    if (esc > 2) esc = 2;
    int sw = iw * esc < 1 ? 1 : (int)(iw * esc), sh = ih * esc < 1 ? 1 : (int)(ih * esc);
    Imlib_Image es = imlib_create_cropped_scaled_image(0, 0, iw, ih, sw, sh);
    imlib_free_image(); if (!es) return NULL;
    imlib_context_set_image(es);
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, sw, sh); cairo_surface_flush(s);
    unsigned char *dst = cairo_image_surface_get_data(s); int st = cairo_image_surface_get_stride(s);
    DATA32 *src = imlib_image_get_data_for_reading_only();
    for (int y = 0; y < sh; y++) {
        DATA32 *l = (DATA32 *)(dst + y * st);
        for (int x = 0; x < sw; x++) l[x] = src[y * sw + x] | 0xff000000;   /* opaca */
    }
    cairo_surface_mark_dirty(s); imlib_free_image();
    return s;
}
static int colunas(void) { int c = (W - 10) / CEL_W; return c < 1 ? 1 : c; }
static void limites(void) {
    rol_max = ((nf + colunas() - 1) / colunas()) * CEL_H + 50 - H; if (rol_max < 0) rol_max = 0;
    if (rolagem > rol_max) rolagem = rol_max;
    if (rolagem < 0) rolagem = 0;
}
static void abre_foto(int i) {
    if (foto) { cairo_surface_destroy(foto); foto = NULL; }
    atual = i; zoom = 1; px_off = py_off = 0;
    if (i < 0) return;
    foto = carrega(arq[i], W * 2, (H - BARRA_B) * 2, giro);   /* até 2x a tela: zoom com detalhe */
    if (!foto) snprintf(msg, sizeof msg, _("Não consegui abrir %s"), arq[i]); else msg[0] = 0;
}
static int linhas_bot(void);
static int barra_b(void) { return linhas_bot() == 2 ? 120 : 64; }
static const char *BOTOES[] = {"◀", "▶", N_("Girar"), "−", "+", N_("Definir fundo"), N_("Galeria")};
#define NBOT 7
/* F6: duas fileiras (4 + 3) quando algum rótulo, mesmo abreviado e no piso (0,85×), não cabe numa fileira só */
static int linhas_bot(void) {
    if (!cr || EST_98) return 1;
    double bw = (W - 8.0 * (NBOT + 1)) / NBOT;
    for (int k = 2; k < NBOT; k++) {
        const char *l = _(BOTOES[k]), *c = est_curto(l, 1); double w = est_mede(cr, l, 13, 1);
        if (c) { double wc = est_mede(cr, c, 13, 1); if (wc < w) w = wc; }
        if (w * 0.85 > bw - 10) return 2;
    }
    return 1;
}
static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Imagens"), "imagens");   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    if (atual < 0) {   /* galeria */
        est_fundo(cr, W, H);
        est_faixa(cr, W, "", 40); est_cor(cr, T.barra_txt, 1); est_rotulo(cr, pasta, 14, 26, W - 28, 14, 1, 0);   /* F6: caminho longo abrevia */
        int c = colunas(); double larg = (double)(W - 10) / c;
        for (int i = 0; i < nf; i++) {
            double x = 5 + (i % c) * larg + (larg - CEL_W + 10) / 2, y = 46 + (i / c) * CEL_H - rolagem;
            if (y > H || y + CEL_H < 40) continue;
            est_cartao(cr, x, y, CEL_W - 10, CEL_H - 10, 0);
            if (!mini[i]) mini[i] = carrega(arq[i], CEL_W - 22, CEL_H - 40, 0);
            if (mini[i]) {
                int mw = cairo_image_surface_get_width(mini[i]), mh = cairo_image_surface_get_height(mini[i]);
                cairo_set_source_surface(cr, mini[i], x + (CEL_W - 10 - mw) / 2.0, y + 6 + (CEL_H - 40 - mh) / 2.0); cairo_paint(cr);
            }
            est_cor(cr, T.texto, 1); est_rotulo(cr, arq[i], x + (CEL_W - 10) / 2.0, y + CEL_H - 18, CEL_W - 24, 11, 0, 1);
            if (y >= 40) zona(x, y, CEL_W - 10, CEL_H - 10, 100 + i);
        }
        if (!nf) { const char *v = _("Nenhuma imagem nesta pasta."); est_cor(cr, T.texto2, 1);
            if (est_mede(cr, v, 15, 0) <= W - 30) est_rotulo(cr, v, W / 2.0, H / 2.0, W - 30, 15, 0, 1);
            else est_texto_caixa(cr, v, 15, H / 2.0 - est_entrelinha(15), W - 30, 15, 0, 3, 1); }
    } else {           /* foto */
        cairo_set_source_rgb(cr, 0, 0, 0); cairo_paint(cr);
        if (foto) {
            int fw = cairo_image_surface_get_width(foto), fh = cairo_image_surface_get_height(foto);
            double base = (double)W / fw < (double)(H - BARRA_B) / fh ? (double)W / fw : (double)(H - BARRA_B) / fh;
            double e = base * zoom, dw = fw * e, dh = fh * e;
            cairo_save(cr); cairo_rectangle(cr, 0, 0, W, H - BARRA_B); cairo_clip(cr);
            cairo_translate(cr, (W - dw) / 2 + px_off, (H - BARRA_B - dh) / 2 + py_off); cairo_scale(cr, e, e);
            cairo_set_source_surface(cr, foto, 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD); cairo_paint(cr); cairo_restore(cr);
        }
        char t[300]; snprintf(t, sizeof t, "%d / %d  ·  %s", atual + 1, nf, arq[atual]);
        double k = EST_FONTE > 1 ? EST_FONTE : 1;   /* F6: a faixa do nome cresce com o texto */
        est_cor(cr, "#000000", 0.5); cairo_rectangle(cr, 0, 0, W, 26 * k); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_rotulo(cr, msg[0] ? msg : t, 10, 18 * k, W - 20, 12, 0, 0);
        int BB = BARRA_B, nl = BB > 64 ? 2 : 1;
        est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, H - BB, W, BB); cairo_fill(cr);
        for (int k = 0; k < NBOT; k++) {
            int fil = nl == 2 && k >= 4, nb = nl == 1 ? NBOT : fil ? NBOT - 4 : 4, col = fil ? k - 4 : k;
            double bw = (W - 8.0 * (nb + 1)) / nb, bx = 8 + col * (bw + 8), zh = nl == 1 ? BB : 56, zy = H - BB + (nl == 2 ? 4 + fil * 56 : 0);
            const char *cor = k == 5 ? T.ok : k == 6 ? "#5b7894" : T.destaque; double tam = k < 2 ? 22 : 13, by = zy + (nl == 1 ? 8 : 4), bh = nl == 1 ? BB - 16 : 48;
            if (EST_98) est_botao(cr, bx, by, bw, bh, _(BOTOES[k]), cor, tam);
            else {   /* F6: rótulo com abreviação (retrato: 7 botões de ~59 px) */
                est_botao(cr, bx, by, bw, bh, "", cor, tam);
                est_cor(cr, "#ffffff", 1); est_rotulo(cr, _(BOTOES[k]), bx + bw / 2, by + bh / 2 + tam * 0.36, bw - 10, tam, 1, 1);
            }
            zona(bx, zy, bw, zh, 10 + k);   /* faixa de baixo: zona da altura da fileira (≥ 56 px) */
        }
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static void define_fundo(void) {
    char cmd[PATH_MAX + 400], q[PATH_MAX + 300]; size_t k = 0; char p[PATH_MAX + 260];
    snprintf(p, sizeof p, "%s/%s", pasta, arq[atual]);
    q[k++] = '\''; for (const char *c = p; *c && k < sizeof q - 6; c++) { if (*c == '\'') { memcpy(q + k, "'\\''", 4); k += 4; } else q[k++] = *c; } q[k++] = '\''; q[k] = 0;
    snprintf(cmd, sizeof cmd, "cp %s /root/.fundo && killall -HUP lancador", q);
    snprintf(msg, sizeof msg, "%s", est_sistema(cmd) == 0 ? _("Papel de parede definido.") : _("Não consegui definir o papel de parede."));
}
static void toque(int z) {
    if (z >= 100) { giro = 0; abre_foto(z - 100); return; }
    switch (z) {
    case 10: if (atual > 0) abre_foto(atual - 1); break;
    case 11: if (atual < nf - 1) abre_foto(atual + 1); break;
    case 12: giro = (giro + 1) % 4; abre_foto(atual); break;
    case 13: zoom /= 1.5; if (zoom < 1) { zoom = 1; px_off = py_off = 0; } break;
    case 14: zoom *= 1.5; if (zoom > 6) zoom = 6; break;
    case 15: define_fundo(); break;
    case 16: abre_foto(-1); limites(); break;
    }
}
int main(int argc, char **argv) {
    const char *alvo = argc > 1 ? argv[1] : NULL; char inicial[256] = "";
    if (alvo) {
        struct stat st;
        if (stat(alvo, &st) == 0 && S_ISDIR(st.st_mode)) snprintf(pasta, sizeof pasta, "%s", alvo);
        else { snprintf(pasta, sizeof pasta, "%s", alvo); char *b = strrchr(pasta, '/');
               if (b) { snprintf(inicial, sizeof inicial, "%s", b + 1); if (b == pasta) b[1] = 0; else *b = 0; }
               else { snprintf(inicial, sizeof inicial, "%s", alvo); snprintf(pasta, sizeof pasta, "."); } }
    }
    EST_TEXTO_RESPONSIVO = 1;   /* F6: est_texto com limite abrevia em vez de encolher até 8 px */
    if (getenv("GALERIA_PNG")) {   /* F6 (24/12): prévia sem X. GALERIA_DIR (pasta), GALERIA_TELA=1 (1ª foto aberta), _W/_H */
        tema_carrega(); idioma_inicia("imagens");
        if (getenv("GALERIA_W")) W = atoi(getenv("GALERIA_W"));
        if (getenv("GALERIA_H")) H = atoi(getenv("GALERIA_H"));
        if (getenv("GALERIA_DIR")) snprintf(pasta, sizeof pasta, "%s", getenv("GALERIA_DIR"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        le_pasta(); limites();
        if (getenv("GALERIA_TELA") && atoi(getenv("GALERIA_TELA")) == 1 && nf) abre_foto(0);
        desenha(); cairo_surface_write_to_png(sup, getenv("GALERIA_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();   /* antes de qualquer desenho (lição de 08/12) */
    if (est_unico(d, "imagens", argc > 1)) return 0;   /* instância única (28/11): com arquivo, troca pelo novo */
    idioma_inicia("imagens");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    imlib_context_set_display(d); imlib_context_set_visual(DefaultVisual(d, scr));
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Imagens"), "imagens");   /* maximizada abaixo da barra de status */
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    le_pasta(); limites();
    if (inicial[0]) for (int i = 0; i < nf; i++) if (!strcmp(arq[i], inicial)) { abre_foto(i); break; }
    int px = 0, py = 0, rol0 = 0, arrastou = 0, apertado = 0, alvo_z = -1; double ox0 = 0, oy0 = 0; XEvent e;
    for (;;) {
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H);
            if (atual >= 0) abre_foto(atual); limites(); desenha();
        } else if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XK_Escape) { if (atual >= 0) toque(16); else break; }
            else if (atual >= 0 && (k == XK_Left || k == XK_Right)) toque(k == XK_Left ? 10 : 11);
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            px = e.xbutton.x; py = e.xbutton.y; rol0 = rolagem; ox0 = px_off; oy0 = py_off; arrastou = 0; apertado = 1;
            alvo_z = zona_em(px, py); est_realca(cr, sup, px, py); XFlush(d);
        } else if (e.type == MotionNotify && apertado) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dx = e.xmotion.x - px, dy = e.xmotion.y - py;
            if (abs(dx) > 14 || abs(dy) > 14) arrastou = 1;
            if (!arrastou) continue;
            if (atual < 0) { rolagem = rol0 - dy; limites(); desenha(); }
            else if (zoom > 1 && py < H - BARRA_B) { px_off = ox0 + dx; py_off = oy0 + dy; desenha(); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && apertado) {
            apertado = 0;
            int dx = e.xbutton.x - px;
            if (arrastou) {   /* deslizar para o lado = anterior/próxima (sem zoom) */
                if (atual >= 0 && zoom <= 1 && abs(dx) > 80 && py < H - BARRA_B) { toque(dx > 0 ? 10 : 11); desenha(); }
                continue;
            }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z >= 0 && z == alvo_z) toque(z);
            desenha();   /* tira o realce do toque */
        }
    }
    return 0;
}
