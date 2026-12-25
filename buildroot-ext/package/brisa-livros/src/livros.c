/*
 * livros — Brisa Livros (C5 do docs/28, 21/12/2026): leitor de e-books (EPUB, FB2) e quadrinhos (CBZ) em tela cheia,
 * que lembra onde parou. Usa a libmupdf (a mesma do app "Documentos PDF" da loja; vira biblioteca compartilhada).
 *   - Estante: livros de /root/Livros e /root/Documentos (os lidos por último em cima, com o % lido);
 *   - Leitura em TELA CHEIA: tocar na borda direita (ou arrastar para a esquerda) = próxima página; borda esquerda
 *     (ou arrastar para a direita) = anterior; tocar no meio = barra (‹ Estante, título, A− A+, capítulo « »);
 *   - Tamanho da letra no EPUB/FB2 (A− A+, guardado em livros_letra no estacao.conf): repagina e fica no mesmo trecho;
 *   - Posição por livro em /root/.estacao/livros-posicoes (capítulo, página e páginas do capítulo: com outra letra ou
 *     tela, a página é reescalonada; dentro da sessão, o marcador da libmupdf mantém o trecho ao repaginar — ele é um
 *     ponteiro do layout e NÃO vale depois de reabrir); gravada 15 s depois da última virada, ao voltar à estante, ao sair e no SIGTERM.
 *   - 0.2 (22/12): ☰ Sumário (índice do livro pela libmupdf; sem índice, a lista dos capítulos) e 🔍 Buscar no texto
 *     (busca aos poucos, uma página por vez no laço ocioso: a tela não congela; resultados com o trecho da linha;
 *     tocar leva à página com as ocorrências realçadas).
 * Leveza: navegação por capítulo (só o capítulo aberto é paginado; abrir um livro grande não pagina o livro todo);
 * a página atual fica pronta numa imagem e a próxima é preparada logo depois de mostrar (vira na hora); sem
 * temporizador parado; cache da libmupdf limitado a 12 MB.
 * Uso: livros [arquivo]   ·   Teste: LIVROS_DIR (pasta no lugar das duas), LIVROS_POS (arquivo de posições),
 * LIVROS_ESTADO (estado + zonas). Ver livros-teste.c.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <mupdf/fitz.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <sys/select.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static volatile sig_atomic_t sair;
static char POS[400], DIRS[2][400]; static int ndirs;

enum { Z_LISTA = 90, Z_ITEM = 100, Z_PASTA = 1, Z_ESTANTE = 10, Z_MENOS, Z_MAIS, Z_CAP_ANT, Z_CAP_PROX, Z_SUMARIO, Z_BUSCA, Z_PAGINA = 20,
       Z_P_VOLTAR = 30, Z_P_CAMPO, Z_P_BUSCAR, Z_P_LISTA = 89, Z_S_ITEM = 1000, Z_R_ITEM = 3000 };
enum { P_NADA, P_SUMARIO, P_BUSCA };
static int painel; static double rol_p;
enum { T_ESTANTE, T_LEITOR };
static int tela = T_ESTANTE, barra, tela_cheia;
static char aviso[300];

/* ---------------------------------------------------------------- posições */
typedef struct { char arq[400]; long npag; int cap, pag; double pct; long quando; } Pos;   /* npag: páginas do capítulo quando gravou */
static Pos *pos; static int npos;
static void le_posicoes(void) {
    npos = 0; FILE *f = fopen(POS, "r"); char l[700];
    while (f && fgets(l, sizeof l, f)) {
        Pos p; memset(&p, 0, sizeof p); char *t = strchr(l, '\t'); if (!t) continue;
        snprintf(p.arq, sizeof p.arq, "%.*s", (int)(t - l), l);
        if (sscanf(t + 1, "%ld\t%d\t%d\t%lf\t%ld", &p.npag, &p.cap, &p.pag, &p.pct, &p.quando) < 4) continue;
        pos = realloc(pos, (npos + 1) * sizeof *pos); pos[npos++] = p;
    }
    if (f) fclose(f);
}
static Pos *acha_pos(const char *arq) { for (int i = 0; i < npos; i++) if (!strcmp(pos[i].arq, arq)) return &pos[i]; return NULL; }
static void grava_posicoes(void) {
    char tmp[420]; snprintf(tmp, sizeof tmp, "%s.novo", POS);
    char dir[400]; snprintf(dir, sizeof dir, "%s", POS); char *b = strrchr(dir, '/'); if (b) { *b = 0; tu_mkdir_p(dir); }
    FILE *f = fopen(tmp, "w"); if (!f) return;
    for (int i = 0; i < npos; i++) if (access(pos[i].arq, F_OK) == 0) fprintf(f, "%s\t%ld\t%d\t%d\t%.4f\t%ld\n", pos[i].arq, pos[i].npag, pos[i].cap, pos[i].pag, pos[i].pct, pos[i].quando);
    fclose(f); rename(tmp, POS);
}

/* ---------------------------------------------------------------- estante */
typedef struct { char arq[400]; char tit[200]; char tipo[8]; double pct; long quando; } Livro;
static Livro *liv; static int nliv;
static double rol;
static int eh_livro(const char *n, char *tipo) {
    const char *p = strrchr(n, '.'); if (!p) return 0;
    static const char *ext[] = {"epub", "cbz", "fb2", "xhtml", "zip", NULL};
    for (int i = 0; ext[i]; i++) if (!strcasecmp(p + 1, ext[i])) { snprintf(tipo, 8, "%s", ext[i]); for (char *c = tipo; *c; c++) *c = toupper((unsigned char)*c); return 1; }
    return 0;
}
static int cmp_liv(const void *a, const void *b) {
    const Livro *x = a, *y = b;
    if (x->quando != y->quando) return x->quando < y->quando ? 1 : -1;
    return strcasecmp(x->tit, y->tit);
}
static void carrega_estante(void) {
    le_posicoes(); nliv = 0;
    for (int k = 0; k < ndirs; k++) {
        DIR *dd = opendir(DIRS[k]); struct dirent *e;
        while (dd && (e = readdir(dd))) {
            char tipo[8]; if (e->d_name[0] == '.' || !eh_livro(e->d_name, tipo)) continue;
            Livro l; memset(&l, 0, sizeof l);
            snprintf(l.arq, sizeof l.arq, "%s/%s", DIRS[k], e->d_name); snprintf(l.tipo, sizeof l.tipo, "%s", tipo);
            snprintf(l.tit, sizeof l.tit, "%.*s", (int)(strrchr(e->d_name, '.') - e->d_name), e->d_name);
            for (char *c = l.tit; *c; c++) if (*c == '_') *c = ' ';
            Pos *p = acha_pos(l.arq); if (p) { l.pct = p->pct; l.quando = p->quando; }
            liv = realloc(liv, (nliv + 1) * sizeof *liv); liv[nliv++] = l;
        }
        if (dd) closedir(dd);
    }
    qsort(liv, nliv, sizeof *liv, cmp_liv);
}

/* ---------------------------------------------------------------- documento */
static fz_context *ctx; static fz_document *doc;
static char arq_aberto[400], titulo[200];
static int reflui, ncap, cap, pag, npag;   /* capítulo atual, página no capítulo, páginas do capítulo */
static float em = 20; static int lay_w, lay_h;   /* layout atual */
static long marca;   /* posição (bookmark) */
static int sujo_pos; static double t_virada;
static int geracao;   /* muda a cada layout: invalida as imagens prontas */
#define RODAPE 26
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int conta_pag(int c) { int n = 0; fz_try(ctx) n = fz_count_chapter_pages(ctx, doc, c); fz_catch(ctx) n = 0; return n; }
static void pagina(int c, int p) { cap = c; npag = conta_pag(c); pag = p < 0 ? npag - 1 : p >= npag ? npag - 1 : p; if (pag < 0) pag = 0; }
static double percentual(void) {
    if (ncap <= 0) return 0;
    double fr = npag > 1 ? (double)pag / (npag - 1) : 1.0;
    if (ncap == 1) return npag > 1 ? (double)pag / (npag - 1) : 1.0;
    return (cap + fr) / ncap;
}
static void guarda_marca(void) {
    fz_try(ctx) marca = (long)fz_make_bookmark(ctx, doc, fz_make_location(cap, pag)); fz_catch(ctx) marca = 0;
}
static void salva_pos(void) {
    if (!doc || !arq_aberto[0]) return;
    le_posicoes(); Pos *p = acha_pos(arq_aberto);
    if (!p) { pos = realloc(pos, (npos + 1) * sizeof *pos); p = &pos[npos++]; memset(p, 0, sizeof *p); snprintf(p->arq, sizeof p->arq, "%s", arq_aberto); }
    p->npag = npag; p->cap = cap; p->pag = pag; p->pct = percentual(); p->quando = (long)time(NULL);
    grava_posicoes(); sujo_pos = 0;
}
/* layout para a tela atual (EPUB/FB2) e volta ao mesmo trecho pelo marcador */
static void layout(void) {
    if (!doc || !reflui) return;
    int w = W, h = H - RODAPE;
    if (w == lay_w && h == lay_h && fabsf((float)conf_le_int("livros_letra", 20) - em) < 0.1f) return;
    em = conf_le_int("livros_letra", 20); if (em < 10) em = 10; if (em > 40) em = 40;
    fz_try(ctx) {
        fz_layout_document(ctx, doc, w, h, em);
        ncap = fz_count_chapters(ctx, doc);
        fz_location l = marca ? fz_lookup_bookmark(ctx, doc, (fz_bookmark)marca) : fz_make_location(cap, pag);
        if (l.chapter < 0) l = fz_make_location(0, 0);
        pagina(l.chapter, l.page);
    } fz_catch(ctx) { snprintf(aviso, sizeof aviso, _("Não consegui paginar o livro.")); }
    lay_w = w; lay_h = h; geracao++;
}
static void fecha_livro(void) {
    if (doc) { salva_pos(); fz_drop_document(ctx, doc); doc = NULL; }
    arq_aberto[0] = 0; geracao++;
}
static void desenha(void);
static void poe_tela_cheia(int sim);
static int abre_livro(const char *arq) {
    fecha_livro(); aviso[0] = 0;
    /* o leitor é sempre em tela cheia: pagina já no tamanho da tela (senão, com o WM lento, paginava na janela comum,
       e a posição gravada era reescalonada errado; achado no tablet 21/12) */
    { int sw = DisplayWidth(d, scr), sh = DisplayHeight(d, scr); if (sw != W || sh != H) { W = sw; H = sh; cairo_xlib_surface_set_size(sup, W, H); } }
    /* aviso "Abrindo…" já na tela (livro grande leva alguns segundos no A13) */
    snprintf(aviso, sizeof aviso, "%s", _("Abrindo…")); desenha(); XSync(d, False); aviso[0] = 0;
    fz_try(ctx) {
        doc = fz_open_document(ctx, arq);
        reflui = fz_is_document_reflowable(ctx, doc);
        if (reflui) {
            em = conf_le_int("livros_letra", 20);
            fz_layout_document(ctx, doc, W, H - RODAPE, em); lay_w = W; lay_h = H - RODAPE;
        }
        ncap = fz_count_chapters(ctx, doc);
        if (fz_lookup_metadata(ctx, doc, FZ_META_INFO_TITLE, titulo, sizeof titulo) <= 0) titulo[0] = 0;
    } fz_catch(ctx) {
        if (doc) fz_drop_document(ctx, doc);
        doc = NULL; snprintf(aviso, sizeof aviso, _("Não consegui abrir: %s"), fz_caught_message(ctx)); return 0;
    }
    if (!titulo[0]) { const char *b = strrchr(arq, '/'); b = b ? b + 1 : arq; snprintf(titulo, sizeof titulo, "%.*s", (int)(strrchr(b, '.') ? strrchr(b, '.') - b : (long)strlen(b)), b); }
    snprintf(arq_aberto, sizeof arq_aberto, "%s", arq);
    le_posicoes(); Pos *p = acha_pos(arq); marca = 0; cap = pag = 0;
    if (p && p->cap >= 0 && p->cap < ncap) {
        int c = p->cap, n = conta_pag(c), pg = p->pag;
        if (p->npag > 0 && n > 0 && n != p->npag) pg = (int)((double)p->pag * n / p->npag + 0.5);   /* outra letra/tela */
        pagina(c, pg);
    } else pagina(0, 0);
    if (npag <= 0) { fz_drop_document(ctx, doc); doc = NULL; arq_aberto[0] = 0; snprintf(aviso, sizeof aviso, _("O livro não tem páginas.")); return 0; }
    guarda_marca(); geracao++;
    tela = T_LEITOR; barra = 0; poe_tela_cheia(1);
    return 1;
}
static void vira(int dir) {
    if (!doc) return;
    if (dir > 0) { if (pag + 1 < npag) pag++; else if (cap + 1 < ncap) pagina(cap + 1, 0); else return; }
    else { if (pag > 0) pag--; else if (cap > 0) pagina(cap - 1, -1); else return; }
    guarda_marca(); sujo_pos = 1; t_virada = agora();
}
static void pula_capitulo(int dir) {
    if (!doc) return;
    int c = cap + dir; if (c < 0 || c >= ncap) return;
    pagina(c, 0); guarda_marca(); sujo_pos = 1; t_virada = agora();
}

/* ---------------------------------------------------------------- sumário */
#define MAX_SUM 400
typedef struct { char tit[160]; int nivel, cap, pag; } Sum;
static Sum sum[MAX_SUM]; static int nsum, sum_de_caps;
static void sum_junta(fz_outline *o, int nivel) {
    for (; o && nsum < MAX_SUM; o = o->next) {
        Sum *x = &sum[nsum]; fz_location l = o->page;
        if (o->uri) { fz_try(ctx) l = fz_resolve_link(ctx, doc, o->uri, NULL, NULL); fz_catch(ctx) l = o->page; }   /* vale para o layout atual */
        if (o->title && o->title[0] && l.chapter >= 0) {
            snprintf(x->tit, sizeof x->tit, "%s", o->title); for (char *c = x->tit; *c; c++) if (*c == '\n' || *c == '\t') *c = ' ';
            x->nivel = nivel > 3 ? 3 : nivel; x->cap = l.chapter; x->pag = l.page < 0 ? 0 : l.page; nsum++;
        }
        if (o->down) sum_junta(o->down, nivel + 1);
    }
}
static int sum_ger = -1;
static void carrega_sumario(void) {   /* uma vez por layout (resolver os links pagina capítulos: caro no A13) */
    if (sum_ger == geracao && doc) return;
    sum_ger = geracao;
    nsum = 0; sum_de_caps = 0; if (!doc) return;
    fz_outline *o = NULL; fz_var(o);
    fz_try(ctx) { o = fz_load_outline(ctx, doc); sum_junta(o, 0); } fz_always(ctx) fz_drop_outline(ctx, o); fz_catch(ctx) nsum = 0;
    if (!nsum) {   /* livro sem índice: um item por capítulo */
        sum_de_caps = 1;
        for (int c = 0; c < ncap && nsum < MAX_SUM; c++) { snprintf(sum[nsum].tit, sizeof sum[nsum].tit, _("Capítulo %d"), c + 1); sum[nsum].nivel = 0; sum[nsum].cap = c; sum[nsum].pag = 0; nsum++; }
    }
}
static int sum_atual(void) {   /* último item do sumário que começa antes da página atual */
    int a = -1;
    for (int i = 0; i < nsum; i++) if (sum[i].cap < cap || (sum[i].cap == cap && sum[i].pag <= pag)) a = i;
    return a;
}

/* ---------------------------------------------------------------- busca no texto */
#define MAX_RES 200
typedef struct { int cap, pag, n; char linha[140]; } Res;
static Res res[MAX_RES]; static int nres;
static char termo[80], termo_feito[80];
static int buscando, b_cap, b_pag, b_npag, b_paginas, b_total;   /* a busca anda uma página por vez no laço ocioso */
static fz_quad hl[32]; static int nhl, hl_cap = -1, hl_pag = -1, hl_ger = -1;
static void linha_de(fz_stext_page *st, fz_quad q, char *o, size_t n) {
    o[0] = 0; char *t = NULL;
    float y0 = fminf(q.ul.y, q.ur.y), y1 = fmaxf(q.ll.y, q.lr.y);
    fz_try(ctx) t = fz_copy_rectangle(ctx, st, fz_make_rect(-1e5f, y0 + 1, 1e5f, y1 - 1), 0); fz_catch(ctx) t = NULL;
    if (!t) return;
    size_t k = 0; int esp = 1;
    for (char *c = t; *c && k + 4 < n; c++) { int e = *c == '\n' || *c == '\r' || *c == '\t' || *c == ' '; if (e && esp) continue; o[k++] = e ? ' ' : *c; esp = e; }
    while (k > 0 && (unsigned char)o[k - 1] >= 0x80 && ((unsigned char)o[k - 1] & 0xC0) != 0xC0) k--;   /* não corta letra UTF-8 ao meio */
    if (k > 0 && ((unsigned char)o[k - 1] & 0xC0) == 0xC0) k--;
    o[k] = 0; fz_free(ctx, t);
}
static void busca_comeca(void) {
    nres = 0; b_total = 0; b_paginas = 0; rol_p = 0; buscando = 0;
    snprintf(termo_feito, sizeof termo_feito, "%s", termo);
    if (!doc || strlen(termo) < 2) return;
    buscando = 1; b_cap = 0; b_pag = 0; b_npag = conta_pag(0);
}
static int busca_passo(void) {   /* uma página; 1 = mudou algo para redesenhar */
    if (!buscando || !doc) return 0;
    while (b_pag >= b_npag) { if (++b_cap >= ncap) { buscando = 0; return 1; } b_pag = 0; b_npag = conta_pag(b_cap); }
    fz_stext_page *st = NULL; fz_quad q[16]; int mark[16], n = 0; fz_var(st);
    fz_try(ctx) {
        st = fz_new_stext_page_from_chapter_page_number(ctx, doc, b_cap, b_pag, NULL);
        n = fz_search_stext_page(ctx, st, termo_feito, mark, q, 16);
        if (n > 0) { b_total += n; if (nres < MAX_RES) { Res *r = &res[nres++]; r->cap = b_cap; r->pag = b_pag; r->n = n; linha_de(st, q[0], r->linha, sizeof r->linha); } }
    } fz_always(ctx) fz_drop_stext_page(ctx, st); fz_catch(ctx) n = 0;
    b_pag++; b_paginas++;
    return n > 0;
}
static void realces(void) {   /* ocorrências do termo na página mostrada */
    if (hl_cap == cap && hl_pag == pag && hl_ger == geracao) return;
    hl_cap = cap; hl_pag = pag; hl_ger = geracao; nhl = 0;
    if (!termo_feito[0] || !doc || !reflui) return;
    int mark[32]; fz_try(ctx) nhl = fz_search_chapter_page_number(ctx, doc, cap, pag, termo_feito, mark, hl, 32); fz_catch(ctx) nhl = 0;
}

/* ---------------------------------------------------------------- imagens das páginas */
typedef struct { cairo_surface_t *s; int cap, pag, ger, w, h; } Img;
static Img img[2];   /* [0] atual, [1] preparada */
static void solta(Img *i) { if (i->s) cairo_surface_destroy(i->s); memset(i, 0, sizeof *i); }
static cairo_surface_t *renderiza(int c, int p) {
    int w = W, h = reflui ? H - RODAPE : H - RODAPE;
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(s)) return NULL;
    unsigned char *dados = cairo_image_surface_get_data(s); int stride = cairo_image_surface_get_stride(s);
    fz_page *pg = NULL; fz_pixmap *pix = NULL; fz_device *dev = NULL; int ok = 1;
    fz_var(pg); fz_var(pix); fz_var(dev);
    fz_try(ctx) {
        pg = fz_load_chapter_page(ctx, doc, c, p);
        fz_rect b = fz_bound_page(ctx, pg);
        float bw = b.x1 - b.x0, bh = b.y1 - b.y0, esc = 1, ox = 0, oy = 0;
        if (!reflui && bw > 0 && bh > 0) { esc = fminf(w / bw, h / bh); ox = (w - bw * esc) / 2; oy = (h - bh * esc) / 2; }
        fz_matrix m = fz_concat(fz_translate(-b.x0, -b.y0), fz_scale(esc, esc)); m = fz_concat(m, fz_translate(ox, oy));
        pix = fz_new_pixmap_with_data(ctx, fz_device_bgr(ctx), w, h, NULL, 1, stride, dados);
        fz_clear_pixmap_with_value(ctx, pix, reflui ? 0xff : 0x20);
        if (!reflui) {   /* quadrinho: fundo escuro em volta da página, página em branco por baixo */
            fz_irect r = fz_round_rect(fz_transform_rect(b, m));
            fz_clear_pixmap_rect_with_value(ctx, pix, 0xff, r);
        }
        dev = fz_new_draw_device(ctx, m, pix);
        fz_run_page(ctx, pg, dev, fz_identity, NULL);
        fz_close_device(ctx, dev);
    } fz_always(ctx) { fz_drop_device(ctx, dev); fz_drop_pixmap(ctx, pix); fz_drop_page(ctx, pg); }
    fz_catch(ctx) { ok = 0; }
    cairo_surface_mark_dirty(s);
    if (!ok) { cairo_surface_destroy(s); return NULL; }
    return s;
}
static cairo_surface_t *imagem(int c, int p) {   /* atual (usa a preparada se for ela) */
    for (int k = 0; k < 2; k++) if (img[k].s && img[k].cap == c && img[k].pag == p && img[k].ger == geracao && img[k].w == W && img[k].h == H) {
        if (k == 1) { Img t = img[0]; img[0] = img[1]; img[1] = t; }
        return img[0].s;
    }
    solta(&img[0]);
    img[0].s = renderiza(c, p); img[0].cap = c; img[0].pag = p; img[0].ger = geracao; img[0].w = W; img[0].h = H;
    return img[0].s;
}
static void prepara_proxima(void) {   /* depois de mostrar: deixa a próxima pronta */
    if (!doc || tela != T_LEITOR) return;
    int c = cap, p = pag + 1;
    if (p >= npag) { if (cap + 1 >= ncap) return; c = cap + 1; p = 0; }
    if (img[1].s && img[1].cap == c && img[1].pag == p && img[1].ger == geracao && img[1].w == W && img[1].h == H) return;
    solta(&img[1]);
    img[1].s = renderiza(c, p); img[1].cap = c; img[1].pag = p; img[1].ger = geracao; img[1].w = W; img[1].h = H;
}

/* ---------------------------------------------------------------- desenho */
static double zc0 = -1e9, zc1 = 1e9;
static void zona_l(double x, double y, double w, double h, int id) {
    double a = y > zc0 ? y : zc0, b = y + h < zc1 ? y + h : zc1;
    if (b - a >= 16) zona(x, a, w, b - a, id);
}
static void icone_livro(double x, double y, double w, double h, const char *tipo) {
    int hq = !strcmp(tipo, "CBZ");
    est_cor(cr, hq ? "#e07a2e" : "#2f7fd0", 1); est_ret(cr, x, y, w, h, 6); cairo_fill(cr);
    est_cor(cr, "#ffffff", 0.9); cairo_rectangle(cr, x + 6, y + 4, 3, h - 8); cairo_fill(cr);
    est_cor(cr, "#ffffff", 1); est_texto(cr, tipo, x + w / 2 + 3, y + h / 2 + 4, 10, 1, 1, w - 10);
}
static void desenha_estante(void) {
    double m = 10, bh = 52, y = 8;
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, bh + 16); cairo_fill(cr);
    est_cor(cr, T.barra_txt, 1); est_texto(cr, _("Estante"), m + 8, y + bh / 2 + 7, 20, 1, 0, W - 260);
    double pw = W < 600 ? 150 : 190;
    est_pilula(cr, W - m - pw, y, pw, bh, _("Abrir a pasta"), "#ffffff", 1, 15); zona(W - m - pw, y, pw, bh, Z_PASTA);
    y = bh + 16 + 8;
    double kf = EST_FONTE > 1 ? EST_FONTE : 1, la = 0;   /* F6: aviso em até 3 linhas (sobe a lista), cartão cresce com o texto */
    if (aviso[0]) { char L[3][160]; la = (est_quebra(cr, aviso, W - 2 * m - 12, 14, 1, L, 3) - 1) * est_entrelinha(14); }
    double area = H - y - (aviso[0] ? 50 + la : 0), ih = 84 * kf;
    double maxrol = nliv * ih - area + 8; if (maxrol < 0) maxrol = 0;
    if (rol > maxrol) rol = maxrol;
    if (rol < 0) rol = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y, W, area); cairo_clip(cr);
    zona(0, y, W, area, Z_LISTA); zc0 = y; zc1 = y + area;
    if (!nliv) {
        est_cor(cr, T.texto2, 1);
        double e = 0, p1 = 14.5 * EST_FONTE * 0.95;   /* F6: cada frase quebra em até 2 linhas e empurra a de baixo */
        est_texto(cr, _("Nenhum livro ainda."), W / 2.0, y + 50 * kf, 18, 1, 1, W - 40);
        e = est_texto_caixa(cr, _("Ponha arquivos EPUB, FB2 ou CBZ na pasta Livros"), 20, y + 82 * kf - p1, W - 40, 14.5, 0, 2, 1) - est_entrelinha(14.5);
        est_texto_caixa(cr, _("(pelo Compartilhar dá para mandar do celular)."), 20, y + 82 * kf + 22 * kf + e - p1, W - 40, 14.5, 0, 2, 1);
    }
    for (int k = 0; k < nliv; k++) {
        double iy = y + k * ih - rol; if (iy + ih < y || iy > y + area) continue;
        Livro *l = &liv[k];
        est_cartao(cr, m, iy, W - 2 * m, ih - 8, 0);
        icone_livro(m + 12, iy + 10, 44, ih - 28, l->tipo);
        est_cor(cr, T.texto, 1); est_texto(cr, l->tit, m + 70, iy + 32 * kf, 16.5, 1, 0, W - 2 * m - 90);
        char s[120];
        if (l->quando) snprintf(s, sizeof s, _("%d%% lido"), (int)(l->pct * 100 + 0.5)); else snprintf(s, sizeof s, "%s", _("não começado"));
        est_cor(cr, T.texto2, 1); est_texto(cr, s, m + 70, iy + 56 * kf, 13, 0, 0, 160);
        if (l->quando) {   /* barrinha do progresso */
            double bx = m + 70 + 130, bw = W - 2 * m - 70 - 130 - 24; if (bw > 40) {
                est_cor(cr, T.lateral, 1); est_ret(cr, bx, iy + 49 * kf, bw, 8, 4); cairo_fill(cr);
                est_cor(cr, T.ok, 1); est_ret(cr, bx, iy + 49 * kf, fmax(8, bw * l->pct), 8, 4); cairo_fill(cr);
            }
        }
        zona_l(m, iy, W - 2 * m, ih - 8, Z_ITEM + k);
    }
    cairo_restore(cr);
    if (aviso[0]) { est_cor(cr, T.perigo, 1); est_texto_caixa(cr, aviso, m + 6, H - 18 - la - 14 * EST_FONTE * 0.95, W - 2 * m - 12, 14, 1, 3, 0); }
}
static void desenha_leitor(void) {
    cairo_set_source_rgb(cr, reflui ? 1 : 0.125, reflui ? 1 : 0.125, reflui ? 1 : 0.125); cairo_paint(cr);
    cairo_surface_t *s = imagem(cap, pag);
    if (s) {
        cairo_set_source_surface(cr, s, 0, 0); cairo_paint(cr);
        realces();
        if (nhl) { cairo_set_source_rgba(cr, 1.0, 0.85, 0.1, 0.42); for (int i = 0; i < nhl; i++) { fz_rect r = fz_rect_from_quad(hl[i]); cairo_rectangle(cr, r.x0 - 1, r.y0, r.x1 - r.x0 + 2, r.y1 - r.y0); } cairo_fill(cr); }
    }
    else { est_cor(cr, T.perigo, 1); est_texto(cr, _("Não consegui mostrar esta página."), W / 2.0, H / 2.0, 16, 1, 1, W - 40); }
    /* rodapé: capítulo e página, discreto */
    char r[160];
    if (ncap > 1) snprintf(r, sizeof r, _("cap. %d de %d · pág. %d de %d · %d%%"), cap + 1, ncap, pag + 1, npag, (int)(percentual() * 100 + 0.5));
    else snprintf(r, sizeof r, _("pág. %d de %d · %d%%"), pag + 1, npag, (int)(percentual() * 100 + 0.5));
    cairo_set_source_rgb(cr, reflui ? 0.45 : 0.7, reflui ? 0.45 : 0.7, reflui ? 0.45 : 0.7);
    est_texto(cr, r, W / 2.0, H - 8, 11.5, 0, 1, W - 20);
    /* zonas de virar: terço esquerdo, terço direito, meio (barra) */
    zona(0, 0, W * 0.3, H, Z_PAGINA); zona(W * 0.7, 0, W * 0.3, H, Z_PAGINA + 2); zona(W * 0.3, 0, W * 0.4, H, Z_PAGINA + 1);
    if (barra) {
        zonas_limpa();
        double bh = 64;
        est_cor(cr, T.barra, 0.96); cairo_rectangle(cr, 0, 0, W, bh); cairo_fill(cr);
        est_pilula(cr, 8, 8, 130, bh - 16, _("‹ Estante"), "#ffffff", 1, 16); zona(8, 8, 130, bh - 16, Z_ESTANTE);
        double sb = 64, sx = W - 8 - 2 * sb - 8;
        est_cor(cr, T.barra_txt, 1); est_texto(cr, titulo, 152, bh / 2 + 6, 16, 1, 0, sx - 160);
        est_pilula(cr, sx, 8, sb, bh - 16, "☰", "#ffffff", 1, 20); zona(sx, 8, sb, bh - 16, Z_SUMARIO);
        est_pilula(cr, sx + sb + 8, 8, sb, bh - 16, "", "#ffffff", 1, 16); zona(sx + sb + 8, 8, sb, bh - 16, Z_BUSCA);
        {   /* lupa desenhada (o emoji 🔍 não existe na fonte do tablet) */
            double lx = sx + sb + 8 + sb / 2 - 2, ly = 8 + (bh - 16) / 2 - 2;
            est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 2.6); cairo_new_path(cr);
            cairo_arc(cr, lx, ly, 8, 0, 2 * M_PI); cairo_stroke(cr); cairo_move_to(cr, lx + 6, ly + 6); cairo_line_to(cr, lx + 12, ly + 12); cairo_stroke(cr);
        }
        double by = H - bh - RODAPE;
        est_cor(cr, T.barra, 0.96); cairo_rectangle(cr, 0, by, W, bh + RODAPE); cairo_fill(cr);
        double bw = 64, x = 10;
        if (ncap > 1) {
            est_pilula(cr, x, by + 8, bw, bh - 16, "«", "#ffffff", 1, 20); zona(x, by + 8, bw, bh - 16, Z_CAP_ANT); x += bw + 8;
            est_pilula(cr, x, by + 8, bw, bh - 16, "»", "#ffffff", 1, 20); zona(x, by + 8, bw, bh - 16, Z_CAP_PROX); x += bw + 8;
        }
        if (reflui) {
            double ax = W - 10 - 2 * bw - 8;
            est_pilula(cr, ax, by + 8, bw, bh - 16, "A−", "#ffffff", 1, 16); zona(ax, by + 8, bw, bh - 16, Z_MENOS);
            est_pilula(cr, ax + bw + 8, by + 8, bw, bh - 16, "A+", "#ffffff", 1, 20); zona(ax + bw + 8, by + 8, bw, bh - 16, Z_MAIS);
            char lt[32]; snprintf(lt, sizeof lt, _("letra %d"), (int)em);
            est_cor(cr, T.barra_txt, 0.8); est_texto(cr, lt, ax - 10, by + bh / 2 + 5, 13, 0, 2, 100);
        }
        est_cor(cr, T.barra_txt, 0.9); est_texto(cr, r, x + 6, by + bh / 2 + 5, 13, 0, 0, W - x - (reflui ? 250 : 20));
        zona(0, bh, W, by - bh, Z_PAGINA + 1);   /* toque fora da barra: esconde */
    }
}
static void painel_topo(const char *tit) {
    double bh = 64;
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, bh); cairo_fill(cr);
    est_pilula(cr, 8, 8, 110, bh - 16, _("‹ Voltar"), "#ffffff", 1, 16); zona(8, 8, 110, bh - 16, Z_P_VOLTAR);
    if (tit) { est_cor(cr, T.barra_txt, 1); est_texto(cr, tit, 132, bh / 2 + 7, 18, 1, 0, W - 140); }
}
static double lista_area(double y, double n, double ih) {   /* limita a rolagem; devolve a altura visível */
    double area = H - y; double maxr = n * ih + 16 - area; if (maxr < 0) maxr = 0;
    if (rol_p > maxr) rol_p = maxr;
    if (rol_p < 0) rol_p = 0;
    return area;
}
static void desenha_sumario(void) {
    est_fundo(cr, W, H); painel_topo(sum_de_caps ? _("Capítulos") : _("Sumário"));
    double y = 72, ih = 58, m = 10, area = lista_area(y, nsum, ih); int at = sum_atual();
    cairo_save(cr); cairo_rectangle(cr, 0, y, W, area); cairo_clip(cr);
    zona(0, y, W, area, Z_P_LISTA); zc0 = y; zc1 = y + area;
    for (int i = 0; i < nsum; i++) {
        double iy = y + i * ih - rol_p; if (iy + ih < y || iy > H) continue;
        double ind = sum[i].nivel * 22;
        est_cartao(cr, m + ind, iy, W - 2 * m - ind, ih - 6, i == at);
        est_cor(cr, i == at ? T.destaque : T.texto, 1); est_texto(cr, sum[i].tit, m + ind + 16, iy + (ih - 6) / 2 + 6, sum[i].nivel ? 15 : 16, !sum[i].nivel, 0, W - 2 * m - ind - 32);
        zona_l(m + ind, iy, W - 2 * m - ind, ih - 6, Z_S_ITEM + i);
    }
    cairo_restore(cr);
}
static int u8_letras(const char *a, const char *b) { int n = 0; for (; a < b; a++) if (((unsigned char)*a & 0xC0) != 0x80) n++; return n; }
static const char *u8_volta(const char *ini, const char *p, int n) { while (p > ini && n > 0) { p--; if (((unsigned char)*p & 0xC0) != 0x80) n--; } return p; }
static void trecho(const char *l, char *o, size_t n, int maxc) {   /* o trecho em volta da palavra, até maxc letras (sem encolher a fonte) */
    const char *h = strcasestr(l, termo_feito), *ini = l;
    if (h && u8_letras(l, h) > maxc / 3) ini = u8_volta(l, h, maxc / 3);
    size_t k = 0; if (ini > l) k += snprintf(o, n, "…");
    int c = 0; const char *p = ini;
    for (; *p && k + 5 < n; p++) { if (((unsigned char)*p & 0xC0) != 0x80 && ++c > maxc) break; o[k++] = *p; }
    if (*p) k += snprintf(o + k, n - k, "…");
    o[k < n ? k : n - 1] = 0;
}
static void desenha_busca(void) {
    est_fundo(cr, W, H); painel_topo(NULL);
    double bh = 64, bw = 110, fx = 126, fw = W - fx - bw - 16;
    est_cartao(cr, fx, 8, fw, bh - 16, 0);
    est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2.5); est_ret(cr, fx + 1.5, 9.5, fw - 3, bh - 19, 12); cairo_stroke(cr);
    est_cor(cr, termo[0] ? T.texto : T.texto2, termo[0] ? 1 : 0.8);
    EST_TEXTO_RESPONSIVO = !termo[0];   /* campo com texto: encolhe como antes */
    double lw = est_texto(cr, termo[0] ? termo : _("Palavra ou trecho"), fx + 14, bh / 2 + 6, 16, 0, 0, fw - 28); EST_TEXTO_RESPONSIVO = 1;
    est_cor(cr, T.destaque, 1); cairo_rectangle(cr, fx + 14 + (termo[0] ? lw : 0) + 2, 18, 2, bh - 36); cairo_fill(cr);
    zona(fx, 8, fw, bh - 16, Z_P_CAMPO);
    est_pilula(cr, W - bw - 8, 8, bw, bh - 16, _("Buscar"), "#ffffff", 1, 16); zona(W - bw - 8, 8, bw, bh - 16, Z_P_BUSCAR);
    double y = 72, m = 10;
    char st[160];
    if (buscando) snprintf(st, sizeof st, _("Buscando… capítulo %d de %d · %d encontradas"), b_cap + 1, ncap, b_total);
    else if (termo_feito[0]) snprintf(st, sizeof st, nres ? _("%d ocorrências em %d páginas") : _("Nada encontrado."), b_total, nres);
    else snprintf(st, sizeof st, "%s", _("Digite e toque em Buscar."));
    est_cor(cr, T.texto2, 1); est_texto(cr, st, m + 6, y + 18, 14, 0, 0, W - 2 * m);
    y += 30;
    double ih = 74, area = lista_area(y, nres, ih);
    cairo_save(cr); cairo_rectangle(cr, 0, y, W, area); cairo_clip(cr);
    zona(0, y, W, area, Z_P_LISTA); zc0 = y; zc1 = y + area;
    for (int i = 0; i < nres; i++) {
        double iy = y + i * ih - rol_p; if (iy + ih < y || iy > H) continue;
        est_cartao(cr, m, iy, W - 2 * m, ih - 6, 0);
        char t[120];
        if (ncap > 1) snprintf(t, sizeof t, _("cap. %d · pág. %d"), res[i].cap + 1, res[i].pag + 1); else snprintf(t, sizeof t, _("pág. %d"), res[i].pag + 1);
        if (res[i].n > 1) { size_t k = strlen(t); snprintf(t + k, sizeof t - k, _(" · %d vezes"), res[i].n); }
        est_cor(cr, T.destaque, 1); est_texto(cr, t, m + 16, iy + 24, 13.5, 1, 0, W - 2 * m - 32);
        char tr[200]; trecho(res[i].linha, tr, sizeof tr, (int)((W - 2 * m - 32) / (8.6 * EST_FONTE)));
        est_cor(cr, T.texto, 1); est_texto(cr, tr, m + 16, iy + 50, 15, 0, 0, W - 2 * m - 32);
        zona_l(m, iy, W - 2 * m, ih - 6, Z_R_ITEM + i);
    }
    cairo_restore(cr);
}
static void publica(void) {
    if (!tu_estado_abre("LIVROS_ESTADO")) return;
    FILE *f = tu_est_f;
    { int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch); fprintf(f, "origem=%d %d\n", ox, oy); }
    fprintf(f, "W=%d\nH=%d\ntela=%s\nlivros=%d\naberto=%s\nreflui=%d\ncap=%d\ncaps=%d\npag=%d\npags=%d\nletra=%.0f\nmarca=%ld\npct=%.3f\nbarra=%d\naviso=%s\nrol=%.0f\nteclado=0\ntela_cheia=%d\n",
            W, H, tela == T_LEITOR ? "leitor" : "estante", nliv, arq_aberto, reflui, cap, ncap, pag, npag, em, marca, doc ? percentual() : 0, barra, aviso, rol, tela_cheia);
    static const char *pn[] = {"nenhum", "sumario", "busca"};
    fprintf(f, "painel=%s\nsumario=%d\nsum_caps=%d\nsum_atual=%d\ntermo=%s\nbuscando=%d\nresultados=%d\nocorrencias=%d\nrealces=%d\nrol_p=%.0f\n",
            pn[painel], nsum, sum_de_caps, painel == P_SUMARIO ? sum_atual() : -1, termo_feito, buscando, nres, b_total, tela == T_LEITOR ? nhl : 0, rol_p);
    if (painel == P_SUMARIO) for (int i = 0; i < nsum && i < 80; i++) fprintf(f, "sum %d %d %d %d %s\n", Z_S_ITEM + i, sum[i].nivel, sum[i].cap, sum[i].pag, sum[i].tit);
    if (painel == P_BUSCA) for (int i = 0; i < nres && i < 80; i++) fprintf(f, "res %d %d %d %d %s\n", Z_R_ITEM + i, res[i].cap, res[i].pag, res[i].n, res[i].linha);
    if (tela == T_ESTANTE) for (int k = 0; k < nliv; k++) fprintf(f, "item %d %s\t%.3f\n", Z_ITEM + k, liv[k].tit, liv[k].pct);
    tu_estado_fecha();
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere() && d) est_janela_app(d, win, _("Livros"), "livros");
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    if (tela == T_LEITOR && doc && painel == P_SUMARIO) desenha_sumario();
    else if (tela == T_LEITOR && doc && painel == P_BUSCA) desenha_busca();
    else if (tela == T_LEITOR && doc) desenha_leitor();
    else {
        desenha_estante();
        if (aviso[0] && !strcmp(aviso, _("Abrindo…"))) { cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.4); cairo_fill(cr); est_cor(cr, "#ffffff", 1); est_texto(cr, aviso, W / 2.0, H / 2.0, 22, 1, 1, W - 40); }
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    publica();
}
static void poe_tela_cheia(int sim) {
    if (sim == tela_cheia) return;
    tela_cheia = sim;
    XEvent e; memset(&e, 0, sizeof e); e.xclient.type = ClientMessage; e.xclient.window = win;
    e.xclient.message_type = XInternAtom(d, "_NET_WM_STATE", False); e.xclient.format = 32;
    e.xclient.data.l[0] = sim ? 1 : 0; e.xclient.data.l[1] = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
    XSendEvent(d, DefaultRootWindow(d), False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(d);
}
static int teclado_vis;
static void teclado(int sim) {
    if (sim == teclado_vis) return;
    teclado_vis = sim;
    if (sim) est_foca(d, win);
    est_executa(sim ? "teclado mostrar" : "teclado esconder");
}
static void fecha_painel(void) { painel = P_NADA; buscando = 0; teclado(0); rol_p = 0; }
static void volta_estante(void) { fecha_painel(); termo[0] = termo_feito[0] = 0; nres = 0; b_total = 0; hl_cap = -1; fecha_livro(); tela = T_ESTANTE; barra = 0; poe_tela_cheia(0); carrega_estante(); rol = 0; }
static void letra(int dir) {
    static const int L[] = {12, 14, 16, 18, 20, 22, 24, 28, 32, 36};
    int i = 0, n = sizeof L / sizeof L[0]; while (i < n - 1 && L[i] < (int)em) i++;
    i += dir; if (i < 0) i = 0; if (i >= n) i = n - 1;
    char v[8]; snprintf(v, sizeof v, "%d", L[i]); conf_grava("livros_letra", v);
    lay_w = 0; layout(); sujo_pos = 1; t_virada = agora();
}
static void toque(int z) {
    if (tela == T_ESTANTE) {
        if (z >= Z_ITEM && z < Z_ITEM + nliv) { if (!abre_livro(liv[z - Z_ITEM].arq)) carrega_estante(); }
        else if (z == Z_PASTA) { const char *p = DIRS[0]; tu_mkdir_p(p); char c[500]; snprintf(c, sizeof c, "arquivos '%s'", p); est_executa(c); }
        return;
    }
    if (painel) {
        if (z == Z_P_VOLTAR) { fecha_painel(); return; }
        if (painel == P_SUMARIO && z >= Z_S_ITEM && z < Z_S_ITEM + nsum) {
            Sum *x = &sum[z - Z_S_ITEM]; if (x->cap < ncap) { pagina(x->cap, x->pag); guarda_marca(); sujo_pos = 1; t_virada = agora(); }
            fecha_painel(); barra = 0; return;
        }
        if (painel == P_BUSCA) {
            if (z == Z_P_CAMPO) teclado(1);
            else if (z == Z_P_BUSCAR) { teclado(0); busca_comeca(); }
            else if (z >= Z_R_ITEM && z < Z_R_ITEM + nres) {
                Res *r = &res[z - Z_R_ITEM]; pagina(r->cap, r->pag); guarda_marca(); sujo_pos = 1; t_virada = agora();
                hl_cap = -1; painel = P_NADA; teclado(0); barra = 0;   /* a busca continua guardada: 🔍 volta aos resultados */
            }
        }
        return;
    }
    switch (z) {
    case Z_SUMARIO: carrega_sumario(); painel = P_SUMARIO; rol_p = 0; { int a = sum_atual(); if (a > 2) rol_p = (a - 2) * 58.0; } break;
    case Z_BUSCA: painel = P_BUSCA; rol_p = 0; if (!termo_feito[0]) teclado(1); break;
    case Z_PAGINA: if (barra) barra = 0; else vira(-1); break;
    case Z_PAGINA + 2: if (barra) barra = 0; else vira(1); break;
    case Z_PAGINA + 1: barra = !barra; break;
    case Z_ESTANTE: volta_estante(); break;
    case Z_MENOS: letra(-1); break;
    case Z_MAIS: letra(1); break;
    case Z_CAP_ANT: pula_capitulo(-1); break;
    case Z_CAP_PROX: pula_capitulo(1); break;
    }
}

static void ao_sinal(int s) { (void)s; sair = 1; }
static void sem_aviso(void *u, const char *m) { (void)u; (void)m; }   /* avisos da libmupdf (fontes, CSS) só poluíam o log */
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite abreviam / "…" em vez de encolher sem fim */
    const char *e = getenv("LIVROS_DIR");
    if (e && *e) { snprintf(DIRS[0], sizeof DIRS[0], "%s", e); ndirs = 1; }
    else { snprintf(DIRS[0], sizeof DIRS[0], "/root/Livros"); snprintf(DIRS[1], sizeof DIRS[1], "/root/Documentos"); ndirs = 2; tu_mkdir_p(DIRS[0]); }
    e = getenv("LIVROS_POS"); snprintf(POS, sizeof POS, "%s", e && *e ? e : "/root/.estacao/livros-posicoes");
    if (getenv("LIVROS_PNG")) {   /* prévia sem X (F6, 24/12): LIVROS_TELA=0 estante | 1 estante vazia (com aviso) */
        tema_carrega(); idioma_inicia("livros");
        if (getenv("LIVROS_W")) W = atoi(getenv("LIVROS_W"));
        if (getenv("LIVROS_H")) H = atoi(getenv("LIVROS_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        if (!(getenv("LIVROS_TELA") && atoi(getenv("LIVROS_TELA")) == 1)) {
            static const char *tt[] = {"Dom Casmurro", "Memórias Póstumas de Brás Cubas — edição comentada e anotada", "Turma da Mônica 1"}, *tp[] = {"EPUB", "EPUB", "CBZ"};
            liv = calloc(3, sizeof *liv); nliv = 3;
            for (int i = 0; i < 3; i++) { snprintf(liv[i].tit, sizeof liv[i].tit, "%s", tt[i]); snprintf(liv[i].tipo, sizeof liv[i].tipo, "%s", tp[i]); liv[i].quando = i < 2 ? 1 : 0; liv[i].pct = i ? 0.07 : 0.62; }
        } else snprintf(aviso, sizeof aviso, "%s", _("Não consegui abrir este arquivo (formato desconhecido ou danificado)."));
        desenha(); cairo_surface_write_to_png(sup, getenv("LIVROS_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "livros: sem DISPLAY\n"); return 1; }
    tema_carrega();
    if (est_unico(d, "livros", argc > 1)) return 0;
    idioma_inicia("livros");
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    signal(SIGCHLD, SIG_IGN);
    ctx = fz_new_context(NULL, NULL, 12 << 20);
    if (!ctx) { fprintf(stderr, "livros: sem memória para a libmupdf\n"); return 1; }
    fz_register_document_handlers(ctx);
    fz_set_user_css(ctx, "@page{margin:0.9em 1.1em 0.4em 1.1em} body{text-align:justify}");
    fz_set_warning_callback(ctx, sem_aviso, NULL);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, WhitePixel(d, scr));
    est_janela_app(d, win, _("Livros"), "livros");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega_estante();
    if (argc > 1 && argv[1][0] != '-') { XSync(d, False); abre_livro(argv[1]); }
    int alvo = -1, px0 = 0, py0 = 0, arrastou = 0, preparar = 0; double rol0 = 0; XEvent ev; EstGesto gst = {0};
    while (!sair) {
        while (!XPending(d) && !sair) {
            if (buscando) {   /* busca aos poucos: até ~60 ms de páginas por volta, e redesenha */
                double t0 = agora(); while (buscando && agora() - t0 < 0.06) busca_passo();
                desenha(); continue;
            }
            if (preparar) { preparar = 0; prepara_proxima(); continue; }
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            struct timeval tv, *ptv = NULL;
            if (sujo_pos) {   /* só há prazo com a posição por gravar */
                double falta = t_virada + 15 - agora();
                if (falta <= 0) { salva_pos(); continue; }
                tv.tv_sec = (long)falta; tv.tv_usec = (long)((falta - tv.tv_sec) * 1e6); ptv = &tv;
            }
            select(ConnectionNumber(d) + 1, &fs, NULL, NULL, ptv);
        }
        if (sair) break;
        XNextEvent(d, &ev);
        if (est_pediu_fechar(&ev)) break;
        if (ev.type == Expose && ev.xexpose.count == 0) { desenha(); preparar = 1; }
        else if (ev.type == ConfigureNotify && (ev.xconfigure.width != W || ev.xconfigure.height != H)) {
            W = ev.xconfigure.width; H = ev.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H);
            if (doc) { if (reflui) layout(); else geracao++; }
            desenha(); preparar = 1;
        } else if (ev.type == KeyPress) {
            KeySym ks = XLookupKeysym(&ev.xkey, 0);
            if (tela == T_LEITOR && painel == P_BUSCA) {
                char b[16]; KeySym k2; XLookupString(&ev.xkey, b, sizeof b, &k2, NULL); size_t l = strlen(termo);
                if (est_tecla_colar(&ev.xkey)) est_cola(d, win, termo + l, sizeof termo - l);
                else if (k2 == XK_Escape) fecha_painel();
                else if (k2 == XK_BackSpace) { if (l) termo[tu_ant(termo, (int)l)] = 0; }
                else if (k2 == XK_Return || k2 == XK_KP_Enter) { teclado(0); busca_comeca(); }
                else if (!(ev.xkey.state & ControlMask)) { char u[8]; int n = tu_utf8_de_keysym(k2, u); if (n > 0 && l + n < sizeof termo - 1) { memcpy(termo + l, u, n); termo[l + n] = 0; } }
            } else if (tela == T_LEITOR && painel) { if (ks == XK_Escape) fecha_painel(); }
            else if (tela == T_LEITOR) {
                if (ks == XK_Right || ks == XK_Next || ks == XK_space || ks == XK_Down) vira(1);
                else if (ks == XK_Left || ks == XK_Prior || ks == XK_BackSpace || ks == XK_Up) vira(-1);
                else if (ks == XK_Escape) { if (barra) barra = 0; else volta_estante(); }
                else if (ks == XK_plus || ks == XK_equal || ks == XK_KP_Add) letra(1);
                else if (ks == XK_minus || ks == XK_KP_Subtract) letra(-1);
            } else if (ks == XK_Escape) break;
            desenha(); preparar = 1;
        } else if (ev.type == ButtonPress && (ev.xbutton.button == 4 || ev.xbutton.button == 5)) {
            if (tela == T_LEITOR && painel) rol_p += ev.xbutton.button == 4 ? -60 : 60;
            else if (tela == T_LEITOR) vira(ev.xbutton.button == 5 ? 1 : -1); else rol += ev.xbutton.button == 4 ? -60 : 60;
            desenha(); preparar = 1;
        } else if (ev.type == ButtonPress && ev.xbutton.button == 1) {
            alvo = zona_em(ev.xbutton.x, ev.xbutton.y); px0 = ev.xbutton.x; py0 = ev.xbutton.y; arrastou = 0; rol0 = painel ? rol_p : rol;
            est_gesto_aperta(&gst, &ev.xbutton);   /* 23/12 (NO6): toque × rolagem */
            if (tela == T_LEITOR && painel && alvo >= 0 && alvo != Z_P_LISTA) { est_realca(cr, sup, ev.xbutton.x, ev.xbutton.y); XFlush(d); }
            if (tela == T_ESTANTE && alvo >= 0 && alvo != Z_LISTA) { est_realca(cr, sup, ev.xbutton.x, ev.xbutton.y); XFlush(d); }
            if (tela == T_LEITOR && barra && alvo >= Z_ESTANTE && alvo < Z_PAGINA) { est_realca(cr, sup, ev.xbutton.x, ev.xbutton.y); XFlush(d); }
        } else if (ev.type == MotionNotify && alvo >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &ev)) ;
            est_gesto_move(&gst, ev.xmotion.x, ev.xmotion.y);
            int dx = ev.xmotion.x - px0, dy = ev.xmotion.y - py0;
            if (tela == T_LEITOR && painel) { if (arrastou || abs(dy) > 14) { arrastou = 1; rol_p = rol0 - dy; desenha(); } }
            else if (tela == T_ESTANTE && (arrastou || abs(dy) > 14)) { arrastou = 1; rol = rol0 - dy; desenha(); }
            else if (tela == T_LEITOR && (abs(dx) > 30 || abs(dy) > 30)) arrastou = 1;
        } else if (ev.type == ButtonRelease && ev.xbutton.button == 1) {
            int z = zona_em(ev.xbutton.x, ev.xbutton.y), dx = ev.xbutton.x - px0, dy = ev.xbutton.y - py0;
            int gclique = est_gesto_clique(&gst, &ev.xbutton);   /* 23/12 (NO6): item de lista só com toque curto e parado */
            if (tela == T_LEITOR && painel) { if (!arrastou && alvo != -1 && z == alvo && (alvo < Z_S_ITEM || gclique)) toque(z); }
            else if (tela == T_LEITOR && arrastou && !barra) {   /* arrastar na horizontal vira a página */
                if (abs(dx) > 50 && abs(dx) > abs(dy)) vira(dx < 0 ? 1 : -1);
            } else if (!arrastou && alvo != -1 && (z == alvo || (tela == T_LEITOR && alvo >= Z_PAGINA && z >= Z_PAGINA)) && (tela != T_ESTANTE || alvo < Z_ITEM || gclique)) toque(z);
            alvo = -1; arrastou = 0; desenha(); preparar = 1;
        }
    }
    teclado(0);
    fecha_livro();
    solta(&img[0]); solta(&img[1]);
    fz_drop_context(ctx);
    cairo_destroy(cr); cairo_surface_destroy(sup);
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
