/*
 * sm-comum.h — formatos dos caches da Brisa Sob Medida (23/12/2026, F4 do docs/34-interfaces.md).
 * A casca (brisa-sobmedida) só usa libxcb: texto e ícones chegam prontos em arquivos gerados pelo sobmedida-prep
 * (cairo/Imlib2), uma vez, e guardados no cartão:
 *   <cache>/fonte-<escala>.bin   atlas de glifos A8 (DejaVu Sans), faces fixas × escala da fonte global (fonte=)
 *   <cache>/icones.bin           ícones dos .desktop em 64×64 ARGB pré-multiplicado (o cairo já guarda assim)
 *   /mnt/sd/.fundo-<W>x<H>       papel de parede recortado (o mesmo cache do lançador e da Clássica: fundo-cache.h)
 * <cache> = $SOBMEDIDA_CACHE, ou /mnt/sd/.sobmedida (cartão ext4), ou /tmp/.sobmedida.
 */
#ifndef SM_COMUM_H
#define SM_COMUM_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#define SM_FONTE_MAGIA "BSMFNT02"
#define SM_ICO_MAGIA "BSMICO01"
#define SM_ICO 64

/* faces: tamanho lógico (px), negrito, só dígitos (relógio grande) */
enum { F_P, F_M, F_MB, F_G, F_T, F_R0, F_R1, F_R2, SM_NFACES };
static const struct { int px, bold, digitos; } SM_FACES[SM_NFACES] = {
    {12, 0, 0}, {14, 0, 0}, {14, 1, 0}, {18, 1, 0}, {26, 1, 0}, {52, 1, 1}, {76, 1, 1}, {104, 1, 1}};

typedef struct { char magia[8]; int32_t escala, nfaces, tam, rsv; } sm_fcab;
typedef struct { int32_t px, bold, asc, alt, ng, off; } sm_fface;               /* off: tabela de glifos */
typedef struct { uint32_t cp; int16_t adv64, bx, by; uint16_t w, h; uint32_t off; } sm_glifo;   /* bx/by: canto do bitmap em relação à origem (linha de base) */
typedef struct { char magia[8]; int64_t mtime; int32_t n, tam, rsv, rsv2; } sm_icab;
typedef struct { char base[60]; uint32_t off; } sm_ient;
/* F3 (24/12): <cache>/cortina.bin — ícones da cortina (cortina.h) em A8 SM_CTI×SM_CTI: os glifos do sistema desenhados
   pelo mesmo ct_glifo da Completa/Clássica, os PNG brancos com alfa dos programas (X-Cortina) e dos sistemas novos */
#define SM_CT_MAGIA "BSMCTN01"
#define SM_CTI 28   /* múltiplo de 4: o stride do A8 no cairo */
typedef struct { char magia[8]; int64_t mtime; int32_t n, tam, rsv, rsv2; } sm_ctcab;
typedef struct { char id[48]; uint32_t off; } sm_ctent;

static __attribute__((unused)) void sm_cache_dir(char *o, size_t n) {
    const char *e = getenv("SOBMEDIDA_CACHE"); struct stat s;
    if (e && *e) snprintf(o, n, "%s", e);
    else snprintf(o, n, "%s", stat("/mnt/sd/lost+found", &s) == 0 ? "/mnt/sd/.sobmedida" : "/tmp/.sobmedida");
}
static __attribute__((unused)) const char *sm_apps_dir(void) {
    const char *e = getenv("SOBMEDIDA_APPS"); return e && *e ? e : "/usr/share/applications";
}
static __attribute__((unused)) const char *sm_icones_dir(void) {
    const char *e = getenv("SOBMEDIDA_ICONES"); return e && *e ? e : "/usr/share/estacao/icones";
}
/* glifos de cada face: ASCII, Latin-1 e alguns sinais (… • ✓ ✕ ▲ ▼ ← ↑ → ↓ – — “ ” ‘ ’ €); no relógio, "0123456789:" */
static __attribute__((unused)) int sm_cps(int digitos, uint32_t *o) {
    int n = 0;
    if (digitos) { for (const char *s = "0123456789:"; *s; s++) o[n++] = (unsigned char)*s; return n; }
    for (uint32_t c = 32; c < 127; c++) o[n++] = c;
    for (uint32_t c = 160; c < 256; c++) o[n++] = c;
    static const uint32_t extra[] = {0x2026, 0x2022, 0x2713, 0x2715, 0x25B2, 0x25BC, 0x2190, 0x2191, 0x2192, 0x2193,
                                     0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x20AC};
    for (unsigned i = 0; i < sizeof extra / sizeof *extra; i++) o[n++] = extra[i];
    return n;
}
#endif
