/*
 * hospital-dados 1.0 (19/12/2026): tela do Theme Hospital (CorsixTH) quando faltam os arquivos do jogo original.
 * O CorsixTH é livre, mas gráficos, sons e fases são do jogo de 1997 (não vêm na Loja). Em vez do diálogo de mouse
 * do CorsixTH ("Browse..."), esta tela diz onde copiar e o quê, com botões grandes:
 *   Procurar de novo  → "jogo-hospital --procura" (a busca fica num lugar só, o lançador); achou → abre o jogo
 *   Abrir o Arquivos  → a pasta criada para os arquivos (Jogos/ThemeHospital no cartão, ou no Início)
 *   Fechar
 * Uso: hospital-dados PASTA   (PASTA = onde copiar, criada pelo lançador). Prévia sem X: HOSPITAL_PNG=saida.png
 * [HOSPITAL_W/H] [HOSPITAL_AVISO=1].
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include "estacao.h"
#include "idioma.h"

static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static const char *pasta = "/mnt/cartao/Jogos/ThemeHospital";
static int aviso;   /* 1 = procurou de novo e não achou */

/* parágrafo com quebra de linha por palavras; devolve o y da próxima linha */
static double paragrafo(const char *s, double x, double y, double maxw, double tam, int negrito, double entre) {
    char linha[512] = "", tenta[512]; const char *p = s;
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam * EST_FONTE);
    while (*p) {
        const char *q = p; while (*q && *q != ' ') q++;
        snprintf(tenta, sizeof tenta, "%s%s%.*s", linha, linha[0] ? " " : "", (int)(q - p), p);
        cairo_text_extents_t te; cairo_text_extents(cr, tenta, &te);
        if (te.x_advance > maxw && linha[0]) { est_texto(cr, linha, x, y, tam, negrito, 0, maxw); y += entre;
            snprintf(linha, sizeof linha, "%.*s", (int)(q - p), p); }
        else snprintf(linha, sizeof linha, "%s", tenta);
        p = *q ? q + 1 : q;
    }
    if (linha[0]) { est_texto(cr, linha, x, y, tam, negrito, 0, maxw); y += entre; }
    return y;
}

/* "Cartão microSD › Jogos › ThemeHospital" em vez do caminho cru, como o Arquivos mostra */
static void pasta_legivel(char *b, size_t n) {
    const char *resto = pasta, *raiz = NULL;
    if (!strncmp(pasta, "/mnt/cartao/", 12)) { raiz = _("Cartão microSD"); resto = pasta + 12; }
    else if (!strncmp(pasta, "/root/", 6)) { raiz = _("Início"); resto = pasta + 6; }
    size_t j = 0; b[0] = 0;
    if (raiz) j = (size_t)snprintf(b, n, "%s › ", raiz);
    for (const char *c = resto; *c && j + 6 < n; c++) {
        if (*c == '/') { memcpy(b + j, " › ", 5); j += 5; } else b[j++] = *c;   /* "›" = 3 bytes em UTF-8 */
    }
    b[j < n ? j : n - 1] = 0;
}

static void desenha(void) {
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    est_fundo(cr, W, H);
    int retrato = W < H; double m = retrato ? 14 : 22, cw = W - 2 * m, y = m;
    /* cartão com a explicação */
    double bh = 56, gap = 12, botoes = retrato ? 3 * bh + 2 * gap : bh;
    double ch = H - 2 * m - botoes - 14;
    est_cartao(cr, m, y, cw, ch, 0);
    double x = m + 20, tw = cw - 40, ty = y + 36;
    est_glifo(cr, "controle", x + 16, ty - 8, 30, T.destaque, 1);
    est_cor(cr, T.texto, 1); est_texto(cr, _("Faltam os arquivos do jogo"), x + 44, ty, retrato ? 19 : 22, 1, 0, tw - 44);
    ty += retrato ? 30 : 34;
    est_cor(cr, T.texto2, 1);
    ty = paragrafo(_("O Theme Hospital roda pelo CorsixTH, um motor livre. Os gráficos, os sons e as fases são do jogo "
                     "original de 1997 e não vêm na Loja: copie os seus arquivos para o tablet."), x, ty, tw, 14.5, 0, 22);
    ty += 8;
    est_cor(cr, T.texto, 1); est_texto(cr, _("Onde copiar"), x, ty, 15, 1, 0, tw); ty += 24;
    char pl[300]; pasta_legivel(pl, sizeof pl);
    est_cor(cr, T.destaque, 1); ty = paragrafo(pl, x + 14, ty, tw - 14, 15, 1, 22); ty += 6;
    est_cor(cr, T.texto, 1); est_texto(cr, _("O que copiar"), x, ty, 15, 1, 0, tw); ty += 24;
    est_cor(cr, T.texto2, 1);
    ty = paragrafo(_("A pasta inteira do jogo (versão GOG ou CD original): a que tem as pastas DATA, LEVELS e QDATA. "
                     "Uma imagem .iso do CD também serve."), x + 14, ty, tw - 14, 14, 0, 21);
    if (aviso) {
        ty += 4; est_cor(cr, T.perigo, 1);
        paragrafo(_("Ainda não encontrei. Confira se DATA, LEVELS e QDATA estão direto dentro da pasta (ou uma pasta abaixo)."),
                  x, ty, tw, 14, 1, 21);
    }
    /* botões: paisagem lado a lado; retrato um embaixo do outro */
    double by = H - m - botoes;
    const char *rot[3] = {_("Procurar de novo"), _("Abrir o Arquivos"), _("Fechar")};
    const char *cor[3] = {T.ok, T.destaque, T.escuro ? "#4a5a6a" : "#8a99a8"};
    for (int i = 0; i < 3; i++) {
        double bw = retrato ? cw : (cw - 2 * gap) / 3, bx = retrato ? m : m + i * (bw + gap), yy = retrato ? by + i * (bh + gap) : by;
        est_botao(cr, bx, yy, bw, bh, rot[i], cor[i], 17); zona(bx, yy, bw, bh, i);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}

/* 1 = achou e mandou abrir o jogo */
static int procura(void) {
    char out[512]; est_le_cmd("jogo-hospital --procura", out, sizeof out, 10);
    if (out[0] == '/') { est_executa("jogo-hospital"); return 1; }
    aviso = 1; return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && argv[1][0]) pasta = argv[1];
    if (getenv("HOSPITAL_PNG")) {   /* prévia sem X */
        if (getenv("HOSPITAL_W")) W = atoi(getenv("HOSPITAL_W"));
        if (getenv("HOSPITAL_H")) H = atoi(getenv("HOSPITAL_H"));
        aviso = getenv("HOSPITAL_AVISO") != NULL;
        tema_carrega(); idioma_inicia("hospital");
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        desenha(); cairo_surface_write_to_png(sup, getenv("HOSPITAL_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    if (est_ja_aberto(d, "corsix-th")) return 0;   /* tela ou jogo já abertos: traz para a frente */
    tema_carrega(); idioma_inicia("hospital");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, "Theme Hospital", "corsix-th");   /* mesma classe do jogo: o "unico" da Loja acha os dois */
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
        } else if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0); if (k == XK_Escape) break;
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d);
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y); if (z < 0 || z != alvo) { desenha(); continue; }
            if (z == 0) { if (procura()) break; desenha(); }
            else if (z == 1) { char c[600]; snprintf(c, sizeof c, "arquivos '%s'", pasta); est_executa(c); }
            else break;
        }
    }
    return 0;
}
