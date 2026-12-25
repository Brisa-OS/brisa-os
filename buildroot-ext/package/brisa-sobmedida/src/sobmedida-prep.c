/*
 * sobmedida-prep — prepara os caches da Brisa Sob Medida (23/12/2026, F4 do docs/34-interfaces.md).
 * A casca não carrega cairo, fontconfig, freetype, libpng nem Imlib2: este ajudante roda só quando um cache falta ou
 * ficou velho (1º início, fonte global trocada, app instalado/removido, papel de parede novo, giro da tela) e sai.
 *   sobmedida-prep fonte <escala%>          atlas de glifos (sm-comum.h) → <cache>/fonte-<escala>.bin
 *   sobmedida-prep icones                   ícones 64×64 dos .desktop → <cache>/icones.bin
 *   sobmedida-prep fundo <W> <H> <origem>   recorte do papel de parede (fundo-cache.h, o mesmo do lançador)
 *   sobmedida-prep cortina                  ícones da cortina (cortina.h) → <cache>/cortina.bin (o "icones" também refaz)
 *   sobmedida-prep tudo <escala%>           fonte + ícones
 *   sobmedida-prep png <raw> <W> <H> <png>  quadro cru da casca (xRGB) → PNG (prévias, teste)
 *   sobmedida-prep compara <a.png> <b.png>  % de pixels diferentes (canal com diferença > 40), para o teste
 */
#include <cairo/cairo.h>
#include <Imlib2.h>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "fundo-cache.h"
#include "sm-comum.h"
#include "estacao.h"
#include "cortina.h"

static int grava_atomico(const char *arq, const void *buf, size_t n) {
    char tmp[600]; snprintf(tmp, sizeof tmp, "%s.novo%d", arq, (int)getpid());
    FILE *f = fopen(tmp, "wb"); if (!f) return 0;
    int ok = fwrite(buf, 1, n, f) == n; ok = (fclose(f) == 0) && ok;
    if (ok) ok = rename(tmp, arq) == 0;
    if (!ok) unlink(tmp);
    return ok;
}
static int utf8(uint32_t c, char *o) {
    if (c < 0x80) { o[0] = c; o[1] = 0; return 1; }
    if (c < 0x800) { o[0] = 0xC0 | c >> 6; o[1] = 0x80 | (c & 63); o[2] = 0; return 2; }
    o[0] = 0xE0 | c >> 12; o[1] = 0x80 | ((c >> 6) & 63); o[2] = 0x80 | (c & 63); o[3] = 0; return 3;
}
/* ------------------------------------------------------------------ fonte */
static int fonte(int escala) {
    if (escala < 80 || escala > 140) escala = 100;
    char dir[300], arq[400]; sm_cache_dir(dir, sizeof dir); mkdir(dir, 0755);
    snprintf(arq, sizeof arq, "%s/fonte-%d.bin", dir, escala);
    size_t cap = 1 << 20, n = 0; unsigned char *buf = malloc(cap); if (!buf) return 1;
    size_t cab = sizeof(sm_fcab) + SM_NFACES * sizeof(sm_fface); memset(buf, 0, cab); n = cab;
    sm_fcab *fc = (sm_fcab *)buf; memcpy(fc->magia, SM_FONTE_MAGIA, 8); fc->escala = escala; fc->nfaces = SM_NFACES;
    cairo_surface_t *t0 = cairo_image_surface_create(CAIRO_FORMAT_A8, 4, 4); cairo_t *m = cairo_create(t0);
    cairo_font_options_t *fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY); cairo_font_options_set_hint_style(fo, CAIRO_HINT_STYLE_SLIGHT);
    cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_ON);
    for (int f = 0; f < SM_NFACES; f++) {
        double px = SM_FACES[f].digitos ? SM_FACES[f].px : SM_FACES[f].px * escala / 100.0;
        cairo_select_font_face(m, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, SM_FACES[f].bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(m, px); cairo_set_font_options(m, fo);
        cairo_font_extents_t fe; cairo_font_extents(m, &fe);
        uint32_t cps[300]; int ng = sm_cps(SM_FACES[f].digitos, cps);
        /* tabela primeiro (posições fixas), bitmaps depois */
        while (n + ng * sizeof(sm_glifo) + 4 > cap) { cap *= 2; buf = realloc(buf, cap); }
        fc = (sm_fcab *)buf; sm_fface *ff = (sm_fface *)(buf + sizeof(sm_fcab)) + f;
        ff->px = (int)lround(px); ff->bold = SM_FACES[f].bold; ff->asc = (int)lround(fe.ascent); ff->alt = (int)lround(fe.height); ff->ng = ng;
        n = (n + 3) & ~(size_t)3; ff->off = n; size_t tab = n; n += ng * sizeof(sm_glifo);
        for (int i = 0; i < ng; i++) {
            char s[8]; utf8(cps[i], s); cairo_text_extents_t te; cairo_text_extents(m, s, &te);
            int ox = (int)floor(te.x_bearing) - 1, oy = (int)floor(te.y_bearing) - 1;
            int w = te.width > 0 ? (int)ceil(te.x_bearing + te.width) - ox + 1 : 0, h = te.height > 0 ? (int)ceil(te.y_bearing + te.height) - oy + 1 : 0;
            sm_glifo g = {cps[i], (int16_t)lround(te.x_advance * 64), (int16_t)ox, (int16_t)oy, (uint16_t)w, (uint16_t)h, 0};
            if (w > 0 && h > 0) {
                cairo_surface_t *a = cairo_image_surface_create(CAIRO_FORMAT_A8, w, h); cairo_t *c = cairo_create(a);
                cairo_select_font_face(c, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, SM_FACES[f].bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
                cairo_set_font_size(c, px); cairo_set_font_options(c, fo);
                cairo_move_to(c, -ox, -oy); cairo_show_text(c, s); cairo_surface_flush(a);
                while (n + (size_t)w * h + 4 > cap) { cap *= 2; buf = realloc(buf, cap); }
                g.off = n; unsigned char *d = cairo_image_surface_get_data(a); int st = cairo_image_surface_get_stride(a);
                for (int y = 0; y < h; y++) memcpy(buf + n + (size_t)y * w, d + (size_t)y * st, w);
                n += (size_t)w * h;
                cairo_destroy(c); cairo_surface_destroy(a);
            }
            memcpy(buf + tab + i * sizeof(sm_glifo), &g, sizeof g);
        }
    }
    fc = (sm_fcab *)buf; fc->tam = (int32_t)n;
    cairo_font_options_destroy(fo); cairo_destroy(m); cairo_surface_destroy(t0);
    int ok = grava_atomico(arq, buf, n); free(buf);
    printf("fonte %s %zu bytes\n", arq, n);
    return ok ? 0 : 1;
}
/* ------------------------------------------------------------------ ícones */
static int icones(void) {
    char dir[300], arq[400]; sm_cache_dir(dir, sizeof dir); mkdir(dir, 0755);
    snprintf(arq, sizeof arq, "%s/icones.bin", dir);
    const char *ad = sm_apps_dir(); struct stat st; int64_t mt = stat(ad, &st) == 0 ? (int64_t)st.st_mtime : 0;
    char nomes[400][60]; int nn = 0;
    DIR *d = opendir(ad); struct dirent *e;
    while (d && (e = readdir(d)) && nn < 398) {
        char *x = strstr(e->d_name, ".desktop"); if (!x || x[8]) continue;
        snprintf(nomes[nn++], 60, "%.*s", (int)(x - e->d_name), e->d_name);
    }
    if (d) closedir(d);
    snprintf(nomes[nn++], 60, "padrao");
    size_t pix = (size_t)SM_ICO * SM_ICO * 4, n = sizeof(sm_icab) + nn * sizeof(sm_ient), tot = n + nn * pix;
    unsigned char *buf = calloc(1, tot); if (!buf) return 1;
    sm_icab *c = (sm_icab *)buf; memcpy(c->magia, SM_ICO_MAGIA, 8); c->mtime = mt; c->n = nn; c->tam = SM_ICO;
    sm_ient *ent = (sm_ient *)(buf + sizeof(sm_icab));
    for (int i = 0; i < nn; i++) {
        snprintf(ent[i].base, sizeof ent[i].base, "%s", nomes[i]); ent[i].off = n + i * pix;
        char p[600]; snprintf(p, sizeof p, "%s/%s.png", sm_icones_dir(), nomes[i]);
        cairo_surface_t *im = cairo_image_surface_create_from_png(p);
        if (cairo_surface_status(im) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(im); snprintf(p, sizeof p, "%s/padrao.png", sm_icones_dir()); im = cairo_image_surface_create_from_png(p);
        }
        if (cairo_surface_status(im) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(im); continue; }
        cairo_surface_t *dst = cairo_image_surface_create_for_data(buf + ent[i].off, CAIRO_FORMAT_ARGB32, SM_ICO, SM_ICO, SM_ICO * 4);
        cairo_t *cr = cairo_create(dst);
        int iw = cairo_image_surface_get_width(im), ih = cairo_image_surface_get_height(im);
        double esc = (double)SM_ICO / (iw > ih ? iw : ih);
        cairo_translate(cr, (SM_ICO - iw * esc) / 2, (SM_ICO - ih * esc) / 2); cairo_scale(cr, esc, esc);
        cairo_set_source_surface(cr, im, 0, 0); cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD); cairo_paint(cr);
        cairo_destroy(cr); cairo_surface_flush(dst); cairo_surface_destroy(dst); cairo_surface_destroy(im);
    }
    int ok = grava_atomico(arq, buf, tot); free(buf);
    printf("icones %s %d ícones %zu bytes\n", arq, nn, tot);
    return ok ? 0 : 1;
}
/* ------------------------------------------------------------------ cortina (F3) */
static char ct_ids[96][48]; static int ct_nids;
static void ct_junta(const char *id, const char *nome, void *u) { (void)nome; (void)u; if (ct_nids < 96) snprintf(ct_ids[ct_nids++], 48, "app:%s", id); }
static int cortina_cache(void) {
    char dir[300], arq[400]; sm_cache_dir(dir, sizeof dir); mkdir(dir, 0755);
    snprintf(arq, sizeof arq, "%s/cortina.bin", dir);
    const char *ad = sm_apps_dir(); struct stat st; int64_t mt = stat(ad, &st) == 0 ? (int64_t)st.st_mtime : 0;
    ct_nids = 0;
    for (int i = 0; i < CT_NSIS; i++) snprintf(ct_ids[ct_nids++], 48, "%s", CT_SIS[i].id);
    const char *extra[] = {"editar", "brilho", "volume"}; for (int i = 0; i < 3; i++) snprintf(ct_ids[ct_nids++], 48, "@%s", extra[i]);
    ct_programas(ct_junta, NULL);
    size_t pix = (size_t)SM_CTI * SM_CTI, n = sizeof(sm_ctcab) + ct_nids * sizeof(sm_ctent), tot = n + ct_nids * pix;
    unsigned char *buf = calloc(1, tot); if (!buf) return 1;
    sm_ctcab *c = (sm_ctcab *)buf; memcpy(c->magia, SM_CT_MAGIA, 8); c->mtime = mt; c->n = ct_nids; c->tam = SM_CTI;
    sm_ctent *ent = (sm_ctent *)(buf + sizeof(sm_ctcab));
    for (int i = 0; i < ct_nids; i++) {
        const char *id = ct_ids[i]; CtBotao b; memset(&b, 0, sizeof b); b.sis = -1;
        if (!strncmp(id, "app:", 4)) { snprintf(b.id, sizeof b.id, "%s", id + 4); ct_icone_(&b, ""); }
        else if (id[0] != '@') { snprintf(b.id, sizeof b.id, "%s", id); b.sis = ct_sis_idx(id); ct_icone_(&b, "sistema/"); }
        snprintf(ent[i].id, sizeof ent[i].id, "%s", id[0] == '@' ? id + 1 : !strncmp(id, "app:", 4) ? id : id); ent[i].off = n + i * pix;
        cairo_surface_t *a = cairo_image_surface_create_for_data(buf + ent[i].off, CAIRO_FORMAT_A8, SM_CTI, SM_CTI, SM_CTI);
        cairo_t *cr = cairo_create(a); cairo_set_source_rgba(cr, 1, 1, 1, 1);
        if (id[0] == '@') ct_glifo(cr, id + 1, SM_CTI / 2.0, SM_CTI / 2.0, SM_CTI - 4);
        else ct_icone_desenha(cr, &b, SM_CTI / 2.0, SM_CTI / 2.0, SM_CTI - 4);
        cairo_destroy(cr); cairo_surface_flush(a); cairo_surface_destroy(a);
    }
    int ok = grava_atomico(arq, buf, tot); free(buf);
    printf("cortina %s %d ícones %zu bytes\n", arq, ct_nids, tot);
    return ok ? 0 : 1;
}
/* ------------------------------------------------------------------ fundo, png, compara */
static int fundo(int W, int H, const char *origem) {
    cairo_surface_t *f = fc_fundo(origem, W, H); if (!f) { printf("sem fundo\n"); return 1; }
    char a[96]; fc_arquivo(a, sizeof a, W, H); printf("fundo %s\n", a); cairo_surface_destroy(f); return 0;
}
static int png(const char *raw, int W, int H, const char *out) {
    FILE *f = fopen(raw, "rb"); if (!f) return 1;
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cairo_surface_flush(s);
    unsigned char *d = cairo_image_surface_get_data(s); int st = cairo_image_surface_get_stride(s), ok = 1;
    for (int y = 0; y < H && ok; y++) ok = fread(d + (size_t)y * st, 4, W, f) == (size_t)W;
    fclose(f); cairo_surface_mark_dirty(s);
    if (ok) ok = cairo_surface_write_to_png(s, out) == CAIRO_STATUS_SUCCESS;
    cairo_surface_destroy(s); return ok ? 0 : 1;
}
static int compara(const char *a, const char *b) {
    cairo_surface_t *x = cairo_image_surface_create_from_png(a), *y = cairo_image_surface_create_from_png(b);
    if (cairo_surface_status(x) || cairo_surface_status(y)) { printf("erro ao ler\n"); return 2; }
    int w = cairo_image_surface_get_width(x), h = cairo_image_surface_get_height(x);
    if (w != cairo_image_surface_get_width(y) || h != cairo_image_surface_get_height(y)) { printf("tamanhos diferentes %dx%d\n", w, h); return 2; }
    /* os dois podem ser RGB16 (captura em 16 bits) ou RGB24: compara por canal de 8 bits */
    cairo_surface_t *xx = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h), *yy = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    cairo_t *c = cairo_create(xx); cairo_set_source_surface(c, x, 0, 0); cairo_paint(c); cairo_destroy(c);
    c = cairo_create(yy); cairo_set_source_surface(c, y, 0, 0); cairo_paint(c); cairo_destroy(c);
    cairo_surface_flush(xx); cairo_surface_flush(yy);
    unsigned char *p = cairo_image_surface_get_data(xx), *q = cairo_image_surface_get_data(yy); int st = cairo_image_surface_get_stride(xx);
    long dif = 0;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        unsigned char *u = p + (size_t)j * st + i * 4, *v = q + (size_t)j * st + i * 4;
        if (abs(u[0] - v[0]) > 40 || abs(u[1] - v[1]) > 40 || abs(u[2] - v[2]) > 40) dif++;
    }
    printf("%.2f\n", 100.0 * dif / ((double)w * h));
    return 0;
}
int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "fonte")) return fonte(atoi(argv[2]));
    if (argc >= 2 && !strcmp(argv[1], "icones")) { tema_carrega(); return icones() | cortina_cache(); }
    if (argc >= 2 && !strcmp(argv[1], "cortina")) { tema_carrega(); return cortina_cache(); }
    if (argc >= 3 && !strcmp(argv[1], "tudo")) { tema_carrega(); return fonte(atoi(argv[2])) | icones() | cortina_cache(); }
    if (argc >= 5 && !strcmp(argv[1], "fundo")) return fundo(atoi(argv[2]), atoi(argv[3]), argv[4]);
    if (argc >= 6 && !strcmp(argv[1], "png")) return png(argv[2], atoi(argv[3]), atoi(argv[4]), argv[5]);
    if (argc >= 4 && !strcmp(argv[1], "compara")) return compara(argv[2], argv[3]);
    fprintf(stderr, "uso: sobmedida-prep fonte <escala>|icones|tudo <escala>|fundo <W> <H> <origem>|png <raw> <W> <H> <png>|compara <a> <b>\n");
    return 2;
}
