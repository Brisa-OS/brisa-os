/* fundo-cache.h — papel de parede já recortado no tamanho da tela (F0 do docs/34-interfaces.md, 22/12/2026).
 * Medido em 22/12: carregar o /root/.fundo (JPEG/PNG grande) e recortar ("cover") com o imlib2 era ~80% do tempo
 * de abertura do lançador no tablet. Na 1ª vez o recorte é gravado cru (RGB24 do cairo) num cache por tamanho de
 * tela; nas outras é só ler o arquivo. O cache vale enquanto o /root/.fundo tiver o mesmo mtime e tamanho
 * (definir-fundo troca o arquivo → cache novo sozinho). Usado pelo lançador (Completa) e pela brisa-classica.
 *   cairo_surface_t *fc_fundo(const char *origem, int W, int H);   NULL = sem fundo (o app desenha o padrão)
 * Cache: /mnt/sd/.fundo-<W>x<H> (cartão com ext4) ou /tmp/.fundo-<W>x<H>. Precisa de <Imlib2.h> antes.
 * O cabeçalho guarda mtime+tamanho da origem usada: trocar de imagem (ou da versão retrato para a de paisagem) refaz. */
#ifndef FUNDO_CACHE_H
#define FUNDO_CACHE_H
#include <cairo/cairo.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/stat.h>

typedef struct { char magia[8]; int64_t mtime, tam; int32_t w, h, stride, rsv; } fc_cab;

static __attribute__((unused)) void fc_arquivo(char *o, size_t n, int W, int H) {
    struct stat s;
    snprintf(o, n, "%s/.fundo-%dx%d", stat("/mnt/sd/lost+found", &s) == 0 ? "/mnt/sd" : "/tmp", W, H);
}

/* 23/12 (planos de fundo, docs/34 §10): versão retrato opcional ao lado da imagem. Para "<nome>.jpg" é
   "<nome>-retrato.jpg" (pacote Planos de fundo); para o resto (/root/.fundo) é "<origem>.retrato". Com a tela em retrato
   (H > W) e a versão existindo, ela é a origem; sem ela, vale o recorte central da imagem de paisagem. */
static __attribute__((unused)) void fc_retrato(const char *origem, char *o, size_t n) {
    size_t l = strlen(origem);
    if (l > 4 && !strcmp(origem + l - 4, ".jpg")) snprintf(o, n, "%.*s-retrato.jpg", (int)(l - 4), origem);
    else snprintf(o, n, "%s.retrato", origem);
}
/* 24/12 (F2b, docs/36 §12.2): papel de parede por interface. "<origem>@<interface>" (ex.: /root/.fundo@classica) vale
   por cima da origem; arquivo VAZIO = "sem imagem" nessa interface. A interface vem do estacao.h (est_interface()). */
static __attribute__((unused)) const char *fc_itf(const char *origem0, char *o, size_t n, int *nenhum) {
    *nenhum = 0;
#ifdef ESTACAO_H
    struct stat s; const char *itf = est_interface();
    if (itf && *itf) { snprintf(o, n, "%s@%s", origem0, itf);
        if (stat(o, &s) == 0) { if (s.st_size == 0) *nenhum = 1; return o; } }
#else
    (void)o; (void)n;
#endif
    return origem0;
}
static __attribute__((unused)) cairo_surface_t *fc_fundo(const char *origem00, int W, int H) {
    char oi[320]; int nenhum; const char *origem0 = fc_itf(origem00, oi, sizeof oi, &nenhum);
    if (nenhum) return NULL;
    char ret[320]; const char *origem = origem0; struct stat so;
    if (H > W) { fc_retrato(origem0, ret, sizeof ret); if (stat(ret, &so) == 0) origem = ret; }
    if (W <= 0 || H <= 0 || stat(origem, &so) != 0) return NULL;
    char arq[96]; fc_arquivo(arq, sizeof arq, W, H);
    if (origem0 != origem00) { const char *a = strrchr(origem0, '@'); size_t k = strlen(arq); if (a) snprintf(arq + k, sizeof arq - k, "%s", a); }
    cairo_surface_t *f = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
    if (cairo_surface_status(f) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(f); return NULL; }
    int st = cairo_image_surface_get_stride(f);
    /* 1) cache */
    FILE *e = fopen(arq, "rb");
    if (e) {
        fc_cab c; int ok = fread(&c, sizeof c, 1, e) == 1 && !memcmp(c.magia, "BRFUNDO1", 8) && c.mtime == (int64_t)so.st_mtime &&
                            c.tam == (int64_t)so.st_size && c.w == W && c.h == H && c.stride == st;
        if (ok) { cairo_surface_flush(f); ok = fread(cairo_image_surface_get_data(f), (size_t)st * H, 1, e) == 1; }
        fclose(e);
        if (ok) { cairo_surface_mark_dirty(f); return f; }
    }
    /* 2) recorta com o imlib2 (cover, centrado) e grava o cache */
    Imlib_Image im = imlib_load_image(origem); if (!im) { cairo_surface_destroy(f); return NULL; }
    imlib_context_set_image(im);
    int iw = imlib_image_get_width(), ih = imlib_image_get_height();
    double esc = (double)W / iw > (double)H / ih ? (double)W / iw : (double)H / ih;
    int sw = (int)(W / esc), sh = (int)(H / esc);
    Imlib_Image es = imlib_create_cropped_scaled_image((iw - sw) / 2, (ih - sh) / 2, sw, sh, W, H);
    imlib_free_image();
    if (!es) { cairo_surface_destroy(f); return NULL; }
    imlib_context_set_image(es);
    cairo_surface_flush(f);
    unsigned char *dst = cairo_image_surface_get_data(f);
    DATA32 *src = imlib_image_get_data_for_reading_only();
    for (int y = 0; y < H; y++) memcpy(dst + y * st, src + y * W, W * 4);
    cairo_surface_mark_dirty(f);
    imlib_free_image();
    char tmp[110]; snprintf(tmp, sizeof tmp, "%s.%d", arq, (int)getpid());
    FILE *s = fopen(tmp, "wb");
    if (s) {
        fc_cab c; memset(&c, 0, sizeof c); memcpy(c.magia, "BRFUNDO1", 8);
        c.mtime = so.st_mtime; c.tam = so.st_size; c.w = W; c.h = H; c.stride = st;
        int ok = fwrite(&c, sizeof c, 1, s) == 1 && fwrite(dst, (size_t)st * H, 1, s) == 1;
        if (fclose(s) != 0) ok = 0;
        if (ok) rename(tmp, arq); else unlink(tmp);
    }
    return f;
}
#endif
