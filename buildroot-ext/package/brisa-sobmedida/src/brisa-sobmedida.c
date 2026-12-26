/*
 * 0.5 (25/12/2026 noite, docs/36 §24): a barra segue a ordem e as zonas gravadas (barra_esq/centro/dir@sobmedida, as
 *     Configurações arrastam): hora, data, teclado, bateria e Wi-Fi à esquerda, no centro ou à direita, na ordem; o menu
 *     fica sempre na ponta esquerda. Zonas de toque por item (estado: barra_ordem= e barra_x <id> x0 x1).
 * 0.4 (25/12/2026, docs/36 §23): segurar um app da dock abre a janelinha Mover ◀ / Mover ▶ / Tirar da dock (dock_pop= e
 *     zonas dock-esq/dock-tira/dock-dir no estado); a dock das Configurações (dock@sobmedida) ou a do sobmedida.conf.
 * 0.3 (24/12/2026, F3 do docs/36 §19): cortina do cortina.h (ícones A8 do cortina.bin), dock@sobmedida, itens da barra,
 *     gaveta em menu_aba, segurar um app: dock/atalhos/favorito/Loja/Desinstalar.
 *     0.3-2 (24/12, teste no tablet S28–S39): tocar num botão da cortina às vezes abria o editor e o toque sumia (o segurar
 *     da área de trabalho corria com o t_press velho); o gesto de baixo abre a gaveta na menu_aba; Loja/Desinstalar só
 *     anotam no teste (seco) e aceitam MENU_LOJA_INST; dock@ não passa de 6; hora/teclado ocultos sem zona; estado com
 *     barra_itens, dock, atalhos, pop_* e cortina_icones; tocar fora da cortina não abre mais o app de baixo (o X
 *     reentregava o toque); apps NoDisplay (o "navegador" da dock padrão) ficam fora da gaveta mas abrem pela dock.
 * brisa-sobmedida — interface "Brisa Sob Medida" (23/12/2026, F4–F6 do docs/34-interfaces.md).
 * A casca leve e personalizável do Brisa: um processo, C99 + libxcb, sem Xlib/cairo/fontconfig/libpng no caminho.
 *   F4 núcleo: quadro desenhado em tiras de 48 linhas (memória ~150 KB em vez de 1,5 MB) e enviado ao X só na região
 *      que mudou; texto por atlas de glifos e ícones em cache bruto (sobmedida-prep, sm-comum.h); papel de parede lido
 *      do cache do lançador (pread por linha, sem guardar na RAM); barra (DOCK com strut), relógio, widgets, atalhos,
 *      dock, gaveta de apps; repouso: acorda na virada do minuto ou por evento (inotify), zero processos.
 *   F5 personalização: blocos (relógio P/M/G, widgets, atalhos, dock) ligados/desligados e em qualquer ordem, cor de
 *      destaque, fundo (foto/degradê/cor), apps fixados na dock/atalhos (segurar o app na gaveta); editor por toque
 *      (segurar o fundo da tela inicial); /mnt/sd/sobmedida.conf (corrompido → padrão, sem apagar o arquivo).
 *   F6 gestos e animações: arrastar de baixo = gaveta (segue o dedo), da borda esquerda = alternador, dois dedos =
 *      cortina (toque lido do /dev/input só para contar dedos), puxar a barra = cortina; animações por CopyArea no X
 *      (pixmaps), sem redesenhar por quadro.
 * 0.2 (23/12, retorno do Alan): busca na gaveta (campo entre "Apps" e o ✕, filtra enquanto digita como o Menu 3.0, com
 *      o teclado; busca.h); tocar na hora abre o Relógio e na data o Calendário (relógio grande e barra).
 * Janelas com os nomes do lançador ("Lancador" = área de trabalho, "Barra" = DOCK), como a Clássica.
 * Teste: estado em /tmp/sobmedida-estado (SOBMEDIDA_ESTADO=<arq> ou /tmp/interface-teste.on); /tmp/sobmedida-seco =
 * tocar num app só anota (ultimo_app=) em vez de abrir; SIGUSR2 grava o quadro em /tmp/sobmedida-quadro.raw.
 */
#define _GNU_SOURCE
#include <sys/file.h>
#include <xcb/xcb.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"
#include "sm-comum.h"
#include "texto-util.h"
#include "busca.h"
#include "cortina.h"

#define VERSAO "0.4"
#define BAR 40
#define TIRA 48
#define EDGE 26
#define MAXAPPS 300
#define MAXCAT 24

/* ================================================================== utilidades */
static double t_ini;
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static uint32_t hexcor(const char *s) { return (s && s[0] == '#') ? (uint32_t)strtoul(s + 1, NULL, 16) & 0xffffff : 0x808080; }
static uint32_t mistura(uint32_t a, uint32_t b, int t) {   /* t 0..256: 0 = a */
    uint32_t rb = ((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8, g = ((a & 0xff00) * (256 - t) + (b & 0xff00) * t) >> 8;
    return (rb & 0xff00ff) | (g & 0xff00);
}
static int le_int(const char *p, int padrao) { FILE *f = fopen(p, "r"); int v = padrao; if (f) { if (fscanf(f, "%d", &v) != 1) v = padrao; fclose(f); } return v; }
static int tem_cmd(const char *c) { char p[96]; snprintf(p, sizeof p, "/usr/bin/%s", c); return access(p, X_OK) == 0; }

/* ================================================================== superfície (tira) */
static uint32_t *tira; static int tira_cap;
static struct { uint32_t *p; int w, oy, cx0, cy0, cx1, cy1; } S;   /* p = linha oy; válido cy0..cy1 */
static inline uint32_t *lin(int y) { return S.p + (size_t)(y - S.oy) * S.w; }
static inline void px(uint32_t *d, uint32_t c, int a) {
    if (a >= 255) { *d = c; return; }
    if (a <= 0) return;
    uint32_t s = *d, rb = ((c & 0xff00ff) * a + (s & 0xff00ff) * (255 - a)) >> 8, g = ((c & 0xff00) * a + (s & 0xff00) * (255 - a)) >> 8;
    *d = (rb & 0xff00ff) | (g & 0xff00);
}
static inline int div255(int x) { return (x + 1 + (x >> 8)) >> 8; }   /* x/255 sem divisão (o A8 não divide inteiro em hardware) */
static int corta(int *x0, int *y0, int *x1, int *y1) {
    if (*x0 < S.cx0) *x0 = S.cx0;
    if (*y0 < S.cy0) *y0 = S.cy0;
    if (*x1 > S.cx1) *x1 = S.cx1;
    if (*y1 > S.cy1) *y1 = S.cy1;
    return *x0 < *x1 && *y0 < *y1;
}
static void ret(int x, int y, int w, int h, uint32_t c, int a) {
    int x0 = x, y0 = y, x1 = x + w, y1 = y + h; if (!corta(&x0, &y0, &x1, &y1)) return;
    for (int j = y0; j < y1; j++) { uint32_t *l = lin(j); for (int i = x0; i < x1; i++) px(l + i, c, a); }
}
/* retângulo arredondado com cantos suavizados */
static void rret(int x, int y, int w, int h, int r, uint32_t c, int a) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    int x0 = x, y0 = y, x1 = x + w, y1 = y + h; if (!corta(&x0, &y0, &x1, &y1)) return;
    for (int j = y0; j < y1; j++) {
        uint32_t *l = lin(j); float cy = j + 0.5f; int canto = 0; float dy = 0;
        if (cy < y + r) { canto = 1; dy = cy - (y + r); } else if (cy > y + h - r) { canto = 1; dy = cy - (y + h - r); }
        if (!canto) { if (a >= 255) for (int i = x0; i < x1; i++) l[i] = c; else for (int i = x0; i < x1; i++) px(l + i, c, a); continue; }
        int xa = x + r, xb = x + w - r;   /* entre xa e xb a linha é cheia */
        for (int i = x0; i < x1; i++) {
            int aa = a;
            if (i < xa || i >= xb) {
                float dx = i + 0.5f - (i < xa ? xa : xb), cov = r - sqrtf(dx * dx + dy * dy) + 0.5f;
                if (cov <= 0) continue; if (cov < 1) aa = (int)(a * cov);
            }
            px(l + i, c, aa);
        }
    }
}
static void sombra(int x, int y, int w, int h, int r, int a) { for (int k = 4; k >= 1; k--) rret(x - k + 1, y - k + 3, w + 2 * k - 2, h + 2 * k - 2, r + k, 0, a / (k + 1)); }
static void disco(double cx, double cy, double r, uint32_t c, int a) {
    int x0 = (int)floor(cx - r - 1), y0 = (int)floor(cy - r - 1), x1 = (int)ceil(cx + r + 1), y1 = (int)ceil(cy + r + 1);
    if (!corta(&x0, &y0, &x1, &y1)) return;
    for (int j = y0; j < y1; j++) { uint32_t *l = lin(j);
        float fy = j + 0.5f - (float)cy; fy *= fy;
        for (int i = x0; i < x1; i++) { float fx = i + 0.5f - (float)cx, cov = (float)r - sqrtf(fx * fx + fy) + 0.5f; if (cov > 0) px(l + i, c, cov >= 1 ? a : (int)(a * cov)); } }
}
/* anel (circunferência de espessura e), opcionalmente só entre os ângulos a0..a1 (radianos, y para baixo) */
static void anel(double cx, double cy, double r, double e, double a0, double a1, uint32_t c, int a) {
    int x0 = (int)floor(cx - r - e), y0 = (int)floor(cy - r - e), x1 = (int)ceil(cx + r + e), y1 = (int)ceil(cy + r + e);
    if (!corta(&x0, &y0, &x1, &y1)) return;
    int arco = a1 > a0; float u0x = cosf(a0), u0y = sinf(a0), u1x = cosf(a1), u1y = sinf(a1), fr = r, fe = e / 2 + 0.5f;
    for (int j = y0; j < y1; j++) { uint32_t *l = lin(j); float dy = j + 0.5f - (float)cy;
        for (int i = x0; i < x1; i++) {
            float dx = i + 0.5f - (float)cx, cov = fe - fabsf(sqrtf(dx * dx + dy * dy) - fr);
            if (cov <= 0) continue;
            if (arco && (u0x * dy - u0y * dx < 0 || dx * u1y - dy * u1x < 0)) continue;   /* fora do setor a0..a1 (< 180°) */
            px(l + i, c, cov >= 1 ? a : (int)(a * cov));
        } }
}
static void linha(double ax, double ay, double bx, double by, double e, uint32_t c, int a) {
    int x0 = (int)floor(fmin(ax, bx) - e), y0 = (int)floor(fmin(ay, by) - e), x1 = (int)ceil(fmax(ax, bx) + e), y1 = (int)ceil(fmax(ay, by) + e);
    if (!corta(&x0, &y0, &x1, &y1)) return;
    float vx = bx - ax, vy = by - ay, L = vx * vx + vy * vy, iL = L > 0 ? 1.0f / L : 0, fe = e / 2 + 0.5f;
    for (int j = y0; j < y1; j++) { uint32_t *l = lin(j); float py_ = j + 0.5f - (float)ay;
        for (int i = x0; i < x1; i++) {
            float px_ = i + 0.5f - (float)ax, t = (px_ * vx + py_ * vy) * iL; if (t < 0) t = 0; if (t > 1) t = 1;
            float qx = px_ - t * vx, qy = py_ - t * vy, cov = fe - sqrtf(qx * qx + qy * qy);
            if (cov > 0) px(l + i, c, cov >= 1 ? a : (int)(a * cov));
        } }
}

/* ================================================================== fonte (atlas) */
static unsigned char *fmap; static size_t fmap_n; static int f_escala;
static sm_fface *FF;
static int u8(const char **s) {   /* próximo ponto de código UTF-8 */
    const unsigned char *p = (const unsigned char *)*s; int c = *p;
    if (c < 0x80) { *s += 1; return c; }
    if ((c & 0xE0) == 0xC0 && p[1]) { *s += 2; return ((c & 31) << 6) | (p[1] & 63); }
    if ((c & 0xF0) == 0xE0 && p[1] && p[2]) { *s += 3; return ((c & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63); }
    if ((c & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { *s += 4; return '?'; }
    *s += 1; return '?';
}
static const sm_glifo *glifo(int f, int cp) {
    if (!fmap) return NULL;
    const sm_glifo *g = (const sm_glifo *)(fmap + FF[f].off); int n = FF[f].ng;
    if (cp >= 32 && cp < 127 && !SM_FACES[f].digitos) return &g[cp - 32];
    if (cp >= 160 && cp < 256 && !SM_FACES[f].digitos) return &g[95 + cp - 160];
    for (int i = 0; i < n; i++) if ((int)g[i].cp == cp) return &g[i];
    if (cp != '?') return glifo(f, '?');
    return NULL;
}
static int larg_txt(int f, const char *s) {
    int w = 0; while (*s) { const sm_glifo *g = glifo(f, u8(&s)); if (g) w += g->adv64; } return (w + 32) >> 6;
}
static int fonte_asc(int f) { return fmap ? FF[f].asc : SM_FACES[f].px; }
/* texto na linha de base y; alin 0 esquerda, 1 centro, 2 direita; maxw > 0 corta com "…". Devolve a largura. */
static int texto(int f, const char *s, int x, int y, int alin, int maxw, uint32_t c, int a) {
    if (!fmap || !s) return 0;
    char buf[256]; int w = larg_txt(f, s);
    if (maxw > 0 && w > maxw) {   /* corta por pontos de código e põe reticências */
        int wr = larg_txt(f, "…"); const char *p = s, *ult = s; int acc = 0;
        while (*p) { const char *q = p; const sm_glifo *g = glifo(f, u8(&q)); int ad = g ? g->adv64 : 0; if (((acc + ad + 32) >> 6) + wr > maxw) break; acc += ad; p = q; ult = p; }
        size_t n = ult - s; if (n > sizeof buf - 4) n = sizeof buf - 4;
        memcpy(buf, s, n); strcpy(buf + n, "…"); s = buf; w = larg_txt(f, s);
    }
    int x0 = alin == 1 ? x - w / 2 : alin == 2 ? x - w : x;
    if (y - fonte_asc(f) - 4 >= S.cy1 || y + FF[f].alt < S.cy0) return w;   /* fora da tira */
    int pen = x0 << 6;
    while (*s) {
        const sm_glifo *g = glifo(f, u8(&s)); if (!g) continue;
        int gx = (pen >> 6) + g->bx, gy = y + g->by; pen += g->adv64;
        if (!g->w) continue;
        int i0 = gx, j0 = gy, i1 = gx + g->w, j1 = gy + g->h; if (!corta(&i0, &j0, &i1, &j1)) continue;
        const unsigned char *bm = fmap + g->off;
        for (int j = j0; j < j1; j++) { uint32_t *l = lin(j); const unsigned char *r = bm + (size_t)(j - gy) * g->w - gx;
            for (int i = i0; i < i1; i++) { int al = r[i]; if (al) px(l + i, c, a >= 255 ? al : div255(al * a)); } }
    }
    return w;
}
static int texto_sombra(int f, const char *s, int x, int y, int alin, int maxw, uint32_t c, int foto) {
    if (foto) texto(f, s, x + 1, y + 2, alin, maxw, 0, 110);
    return texto(f, s, x, y, alin, maxw, c, 255);
}

/* ================================================================== ícones (cache) */
static unsigned char *imap; static size_t imap_n; static int i_n;
static int icone_idx(const char *base) {
    if (!imap) return -1;
    sm_ient *e = (sm_ient *)(imap + sizeof(sm_icab)); int pad = -1;
    for (int i = 0; i < i_n; i++) { if (!strcmp(e[i].base, base)) return i; if (!strcmp(e[i].base, "padrao")) pad = i; }
    return pad;
}
/* desenha o ícone idx em (x,y) com lado t (bilinear a partir de 64×64 ARGB pré-multiplicado) */
static void icone(int idx, int x, int y, int t, int a) {
    if (!imap || idx < 0 || t <= 0) return;
    sm_ient *e = (sm_ient *)(imap + sizeof(sm_icab)); const uint32_t *src = (const uint32_t *)(imap + e[idx].off);
    int x0 = x, y0 = y, x1 = x + t, y1 = y + t; if (!corta(&x0, &y0, &x1, &y1)) return;
    /* bilinear em ponto fixo (16.16 nas coordenadas, 8 bits nos pesos), tabela por coluna; sem double nem divisão */
    int esc = (SM_ICO << 16) / t, cx0[256], cx1[256], cfx[256]; if (x1 - x0 > 256) x1 = x0 + 256;
    for (int i = x0; i < x1; i++) { int sx = (i - x) * esc + esc / 2 - 32768, ix = sx >> 16; int k = i - x0;
        cfx[k] = (sx >> 8) & 255; cx0[k] = ix < 0 ? 0 : ix > SM_ICO - 1 ? SM_ICO - 1 : ix; cx1[k] = ix + 1 < 0 ? 0 : ix + 1 > SM_ICO - 1 ? SM_ICO - 1 : ix + 1; }
    for (int j = y0; j < y1; j++) {
        uint32_t *l = lin(j); int sy = (j - y) * esc + esc / 2 - 32768, iy = sy >> 16, fy = (sy >> 8) & 255;
        int iy0 = iy < 0 ? 0 : iy > SM_ICO - 1 ? SM_ICO - 1 : iy, iy1 = iy + 1 < 0 ? 0 : iy + 1 > SM_ICO - 1 ? SM_ICO - 1 : iy + 1;
        const uint32_t *r0 = src + iy0 * SM_ICO, *r1 = src + iy1 * SM_ICO;
        for (int i = x0; i < x1; i++) {
            int k = i - x0, fx = cfx[k];
            uint32_t p00 = r0[cx0[k]], p01 = r0[cx1[k]], p10 = r1[cx0[k]], p11 = r1[cx1[k]];
            if (!((p00 | p01 | p10 | p11) >> 24)) continue;   /* tudo transparente */
            int w00 = (256 - fx) * (256 - fy) >> 8, w01 = fx * (256 - fy) >> 8, w10 = (256 - fx) * fy >> 8, w11 = 256 - w00 - w01 - w10;
            /* canais aos pares (R|B e A|G), pré-multiplicados */
            uint32_t rb = (((p00 & 0xff00ff) * w00 + (p01 & 0xff00ff) * w01 + (p10 & 0xff00ff) * w10 + (p11 & 0xff00ff) * w11) >> 8) & 0xff00ff;
            uint32_t ag = ((((p00 >> 8) & 0xff00ff) * w00 + ((p01 >> 8) & 0xff00ff) * w01 + ((p10 >> 8) & 0xff00ff) * w10 + ((p11 >> 8) & 0xff00ff) * w11) >> 8) & 0xff00ff;
            if (a < 255) { rb = ((rb * a) >> 8) & 0xff00ff; ag = ((ag * a) >> 8) & 0xff00ff; }
            int al = ag >> 16; if (!al) continue;
            uint32_t d = l[i]; int inv = 256 - al - (al >> 7);
            uint32_t drb = (((d & 0xff00ff) * inv) >> 8) & 0xff00ff, dg = (((d & 0xff00) * inv) >> 8) & 0xff00;
            uint32_t orb = drb + rb, og = dg + ((ag & 0xff) << 8);
            if (orb & 0x100) orb |= 0xff; if (orb & 0x1000000) orb = (orb & 0xff) | 0xff0000;
            if (og & 0x10000) og = 0xff00;
            l[i] = (orb & 0xff00ff) | (og & 0xff00);
        }
    }
}

/* ================================================================== configuração (F5) */
enum { B_RELOGIO, B_WIDGETS, B_ATALHOS, B_DOCK, NB };
static const char *B_ID[NB] = {"relogio", "widgets", "atalhos", "dock"};
static const char *B_NOME[NB] = {N_("Relógio e data"), N_("Widgets"), N_("Atalhos"), N_("Dock")};
enum { W_BATERIA, W_WIFI, W_ALARME, W_MEMORIA, NW };
static const char *W_ID[NW] = {"bateria", "wifi", "alarme", "memoria"};
#define NCOR 6
static const char *COR_ID[NCOR] = {"azul", "verde", "laranja", "roxo", "rosa", "grafite"};
static const uint32_t COR_V[NCOR] = {0, 0x2e9e5b, 0xe07b1f, 0x7b4fd6, 0xd6457a, 0x4a5560};   /* azul = destaque do tema */
static const char *FUNDO_ID[3] = {"foto", "degrade", "cor"};
typedef struct {
    int ord[NB], on[NB], relogio /* 0 P 1 M 2 G */, wid[NW], cor, fundo;
    char dock[8][48]; int ndock; char atalhos[12][48]; int nat;
} Conf;
static Conf cf, cf_ed;   /* atual e a do editor */
static char cf_estado[24] = "padrao";
static void conf_padrao(Conf *c) {
    memset(c, 0, sizeof *c);
    for (int i = 0; i < NB; i++) c->ord[i] = i;
    c->on[B_RELOGIO] = c->on[B_WIDGETS] = c->on[B_DOCK] = 1; c->relogio = 1;
    c->wid[W_BATERIA] = c->wid[W_WIFI] = c->wid[W_ALARME] = 1;
    FILE *f = fopen("/usr/share/estacao/tela-inicial", "r"); char l[128];
    while (f && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n #")] = 0; if (!l[0]) continue;
        if (c->ndock < 6) snprintf(c->dock[c->ndock++], 48, "%s", l);
        if (strcmp(l, "apps") && c->nat < 12) snprintf(c->atalhos[c->nat++], 48, "%s", l);
    }
    if (f) fclose(f);
    if (!c->ndock) { const char *p[] = {"navegador", "arquivos", "loja", "configuracoes", "apps"}; for (int i = 0; i < 5; i++) snprintf(c->dock[c->ndock++], 48, "%s", p[i]); }
}
static void conf_arq(char *o, size_t n) {
    const char *e = getenv("SOBMEDIDA_CONF"); if (e && *e) { snprintf(o, n, "%s", e); return; }
    char d[256]; snprintf(d, sizeof d, "%s", est_conf_arq()); char *b = strrchr(d, '/'); if (b) *b = 0; else strcpy(d, "/tmp");
    snprintf(o, n, "%s/sobmedida.conf", d);
}
static int lista(const char *v, char out[][48], int max) {   /* "a,b,c" → itens (só [a-z0-9._-]) */
    int n = 0; char tmp[600]; snprintf(tmp, sizeof tmp, "%s", v);
    for (char *t = strtok(tmp, ","); t && n < max; t = strtok(NULL, ",")) {
        int ok = t[0] != 0; for (char *q = t; *q; q++) if (!(isalnum((unsigned char)*q) || *q == '-' || *q == '_' || *q == '.')) ok = 0;
        if (ok) snprintf(out[n++], 48, "%s", t);
    }
    return n;
}
/* F3 (24/12): a lista do dock das Configurações → Tela inicial (dock@sobmedida → dock) vence a do sobmedida.conf */
static void sm_dock_conf(Conf *c) {
    if (!conf_le_itf("dock", NULL)) return;
    char v[800]; est_dock_le(v, sizeof v); c->ndock = lista(v, c->dock, 6); if (c->ndock) c->on[B_DOCK] = 1;
}
/* lê o sobmedida.conf; arquivo com lixo (sem "versao=1" ou com linhas inválidas) → padrão e estado "corrompida" */
static void sm_conf_le(Conf *c) {
    conf_padrao(c);
    char arq[300]; conf_arq(arq, sizeof arq); FILE *f = fopen(arq, "r");
    if (!f) { snprintf(cf_estado, sizeof cf_estado, "padrao"); sm_dock_conf(c); return; }
    Conf n = *c; char l[700]; int versao = 0, ruins = 0, linhas = 0;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; if (!l[0] || l[0] == '#') continue;
        linhas++; char *v = strchr(l, '='); if (!v) { ruins++; continue; } *v++ = 0;
        if (!strcmp(l, "versao")) versao = atoi(v);
        else if (!strcmp(l, "blocos")) {   /* relogio:1,widgets:0,... na ordem */
            int k = 0, visto[NB] = {0}; char tmp[200]; snprintf(tmp, sizeof tmp, "%s", v);
            for (char *t = strtok(tmp, ","); t; t = strtok(NULL, ",")) {
                char *p = strchr(t, ':'); int on = p ? atoi(p + 1) != 0 : 1; if (p) *p = 0; int b = -1;
                for (int i = 0; i < NB; i++) if (!strcmp(t, B_ID[i])) b = i;
                if (b < 0 || visto[b] || k >= NB) { ruins++; continue; }
                visto[b] = 1; n.ord[k++] = b; n.on[b] = on;
            }
            for (int i = 0; i < NB; i++) if (!visto[i] && k < NB) { n.ord[k++] = i; n.on[i] = 0; }
        } else if (!strcmp(l, "relogio")) { if (!strcmp(v, "P")) n.relogio = 0; else if (!strcmp(v, "M")) n.relogio = 1; else if (!strcmp(v, "G")) n.relogio = 2; else ruins++; }
        else if (!strcmp(l, "widgets")) { char it[NW][48]; int m = lista(v, it, NW); memset(n.wid, 0, sizeof n.wid); for (int i = 0; i < m; i++) for (int w = 0; w < NW; w++) if (!strcmp(it[i], W_ID[w])) n.wid[w] = 1; }
        else if (!strcmp(l, "cor")) { int ok = 0; for (int i = 0; i < NCOR; i++) if (!strcmp(v, COR_ID[i])) { n.cor = i; ok = 1; } if (!ok) ruins++; }
        else if (!strcmp(l, "fundo")) { int ok = 0; for (int i = 0; i < 3; i++) if (!strcmp(v, FUNDO_ID[i])) { n.fundo = i; ok = 1; } if (!ok) ruins++; }
        else if (!strcmp(l, "dock")) n.ndock = lista(v, n.dock, 6);
        else if (!strcmp(l, "atalhos")) n.nat = lista(v, n.atalhos, 12);
        else ruins++;
    }
    fclose(f);
    if (versao != 1 || ruins * 2 > linhas) { snprintf(cf_estado, sizeof cf_estado, "corrompida"); sm_dock_conf(c); return; }   /* fica o padrão */
    *c = n; snprintf(cf_estado, sizeof cf_estado, ruins ? "ok-com-avisos" : "ok"); sm_dock_conf(c);
}
static int sm_conf_grava(const Conf *c) {
    char arq[300], tmp[320]; conf_arq(arq, sizeof arq); snprintf(tmp, sizeof tmp, "%s.novo", arq);
    FILE *f = fopen(tmp, "w"); if (!f) return 0;
    fprintf(f, "# Brisa Sob Medida (editor: segure o fundo da tela inicial)\nversao=1\nblocos=");
    for (int i = 0; i < NB; i++) fprintf(f, "%s%s:%d", i ? "," : "", B_ID[c->ord[i]], c->on[c->ord[i]]);
    fprintf(f, "\nrelogio=%c\nwidgets=", "PMG"[c->relogio]);
    int pr = 1; for (int w = 0; w < NW; w++) if (c->wid[w]) { fprintf(f, "%s%s", pr ? "" : ",", W_ID[w]); pr = 0; }
    fprintf(f, "\ncor=%s\nfundo=%s\ndock=", COR_ID[c->cor], FUNDO_ID[c->fundo]);
    for (int i = 0; i < c->ndock; i++) fprintf(f, "%s%s", i ? "," : "", c->dock[i]);
    fprintf(f, "\natalhos=");
    for (int i = 0; i < c->nat; i++) fprintf(f, "%s%s", i ? "," : "", c->atalhos[i]);
    fprintf(f, "\n");
    int ok = fclose(f) == 0 && rename(tmp, arq) == 0;
    return ok;
}

/* ================================================================== tema */
static struct { uint32_t fundo1, fundo2, cartao, texto, texto2, barra, destaque, perigo, ok; int escuro; } C;
static void tema(void) {
    tema_carrega();   /* estacao.h: tema=, fonte= e interface= (a Sob Medida usa o tema de sempre + a cor dela) */
    C.fundo1 = hexcor(T.fundo1); C.fundo2 = hexcor(T.fundo2); C.cartao = hexcor(T.cartao); C.texto = hexcor(T.texto);
    C.texto2 = hexcor(T.texto2); C.barra = hexcor(T.barra); C.destaque = hexcor(T.destaque); C.perigo = hexcor(T.perigo);
    C.ok = hexcor(T.ok); C.escuro = T.escuro;
    if (cf.cor > 0 && cf.cor < NCOR) C.destaque = COR_V[cf.cor];
}

/* ================================================================== apps (.desktop) */
typedef struct { char base[48], nome[64], cmd[200], cat[40]; int ico, oculto; } App;   /* oculto: NoDisplay (fora da gaveta, mas a dock/atalhos acham: ex. "navegador") */
static App *apps; static int napps;
static char cats[MAXCAT][40]; static int ncats;
static int cmp_app(const void *a, const void *b) { return strcasecmp(((const App *)a)->nome, ((const App *)b)->nome); }
static void le_apps(void) {
    if (!apps) apps = calloc(MAXAPPS, sizeof(App));
    napps = 0; ncats = 0; if (!apps) return;
    DIR *d = opendir(sm_apps_dir()); struct dirent *e; char p[600], l[700];
    char kn[24] = ""; if (strcmp(idioma_atual(), "pt")) snprintf(kn, sizeof kn, "Name[%s]=", idioma_atual());
    while (d && (e = readdir(d)) && napps < MAXAPPS) {
        char *x = strstr(e->d_name, ".desktop"); if (!x || x[8]) continue;
        snprintf(p, sizeof p, "%s/%s", sm_apps_dir(), e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        App a; memset(&a, 0, sizeof a); char tr[64] = ""; int esc = 0, sec = 0;
        while (fgets(l, sizeof l, f)) {
            l[strcspn(l, "\r\n")] = 0;
            if (l[0] == '[') { sec = !strcmp(l, "[Desktop Entry]"); continue; }
            if (!sec) continue;
            if (!strncmp(l, "Name=", 5)) snprintf(a.nome, sizeof a.nome, "%s", l + 5);
            else if (kn[0] && !strncmp(l, kn, strlen(kn))) snprintf(tr, sizeof tr, "%s", l + strlen(kn));
            else if (!strncmp(l, "Exec=", 5)) { snprintf(a.cmd, sizeof a.cmd, "%s", l + 5); char *pc = strchr(a.cmd, '%'); if (pc) *pc = 0; }
            else if (!strncmp(l, "X-Categoria=", 12)) snprintf(a.cat, sizeof a.cat, "%s", l + 12);
            else if (!strcmp(l, "NoDisplay=true")) esc = 1;
        }
        fclose(f);
        if (tr[0]) snprintf(a.nome, sizeof a.nome, "%s", tr);
        snprintf(a.base, sizeof a.base, "%.*s", (int)(x - e->d_name), e->d_name);
        if (!a.nome[0] || !a.cmd[0]) continue;
        a.oculto = esc;   /* 0.3-2: antes ficava de fora e o "navegador" da dock padrão (NoDisplay, abre o navegador padrão) não abria nada */
        if (!a.cat[0]) snprintf(a.cat, sizeof a.cat, "Utilitários");
        a.ico = icone_idx(a.base);
        apps[napps++] = a;
    }
    if (d) closedir(d);
    qsort(apps, napps, sizeof(App), cmp_app);
    for (int i = 0; i < napps; i++) {
        if (!strcmp(apps[i].base, "apps") || apps[i].oculto) continue;
        int k = -1; for (int j = 0; j < ncats; j++) if (!strcmp(cats[j], apps[i].cat)) k = j;
        if (k < 0 && ncats < MAXCAT) snprintf(cats[ncats++], 40, "%s", apps[i].cat);
    }
    for (int i = 0; i < ncats; i++) for (int j = i + 1; j < ncats; j++) if (strcasecmp(cats[i], cats[j]) > 0) { char t[40]; memcpy(t, cats[i], 40); memcpy(cats[i], cats[j], 40); memcpy(cats[j], t, 40); }
}
static App *app_de(const char *base) { for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, base)) return &apps[i]; return NULL; }
static int n_atalhos_ok(void) { int n = 0; for (int i = 0; i < cf.nat; i++) if (app_de(cf.atalhos[i])) n++; return n; }

/* ================================================================== caches (sobmedida-prep) */
static char cache_dir[300]; static double prep_ms;
static int roda_prep(const char *a1, const char *a2, const char *a3, const char *a4) {
    double t = agora(); pid_t p = fork();
    if (p == 0) {
        int fd = open("/dev/null", O_RDWR); if (fd >= 0) { dup2(fd, 0); dup2(fd, 1); }
        const char *bin = getenv("SOBMEDIDA_PREP"); if (!bin || !*bin) bin = "sobmedida-prep";
        execlp(bin, bin, a1, a2, a3, a4, (char *)NULL); _exit(127);
    }
    int st = 0; if (p > 0) while (waitpid(p, &st, 0) < 0 && errno == EINTR) ;
    prep_ms += (agora() - t) * 1000;
    return p > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 0;
}
static void *mapeia(const char *arq, size_t *n) {
    int fd = open(arq, O_RDONLY | O_CLOEXEC); if (fd < 0) return NULL;
    struct stat st; void *m = NULL;
    if (fstat(fd, &st) == 0 && st.st_size > 16) { m = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); if (m == MAP_FAILED) m = NULL; else *n = st.st_size; }
    close(fd); return m;
}
static int fonte_ok(void) {
    if (!fmap || fmap_n < sizeof(sm_fcab)) return 0;
    sm_fcab *c = (sm_fcab *)fmap;
    return !memcmp(c->magia, SM_FONTE_MAGIA, 8) && c->nfaces == SM_NFACES && (size_t)c->tam == fmap_n;
}
static void carrega_fonte(void) {
    int esc = (int)lround(EST_FONTE * 100);
    if (fmap && esc == f_escala) return;
    if (fmap) { munmap(fmap, fmap_n); fmap = NULL; }
    char arq[400]; snprintf(arq, sizeof arq, "%s/fonte-%d.bin", cache_dir, esc);
    for (int t = 0; t < 2; t++) {
        fmap = mapeia(arq, &fmap_n);
        if (fonte_ok()) break;
        if (fmap) { munmap(fmap, fmap_n); fmap = NULL; }
        if (t == 0) { char e[16]; snprintf(e, sizeof e, "%d", esc); roda_prep("fonte", e, NULL, NULL); }
    }
    f_escala = esc; FF = fmap ? (sm_fface *)(fmap + sizeof(sm_fcab)) : NULL;
}
static int icones_ok(void) {
    if (!imap || imap_n < sizeof(sm_icab)) return 0;
    sm_icab *c = (sm_icab *)imap; struct stat st;
    int64_t mt = stat(sm_apps_dir(), &st) == 0 ? (int64_t)st.st_mtime : 0;
    return !memcmp(c->magia, SM_ICO_MAGIA, 8) && c->tam == SM_ICO && c->mtime == mt &&
           imap_n >= sizeof(sm_icab) + (size_t)c->n * (sizeof(sm_ient) + SM_ICO * SM_ICO * 4);
}
static void carrega_icones(int forca) {
    if (imap && !forca && icones_ok()) return;
    if (imap) { munmap(imap, imap_n); imap = NULL; }
    char arq[400]; snprintf(arq, sizeof arq, "%s/icones.bin", cache_dir);
    for (int t = 0; t < 2; t++) {
        imap = mapeia(arq, &imap_n);
        if (icones_ok()) break;
        if (imap) { munmap(imap, imap_n); imap = NULL; }
        if (t == 0) roda_prep("icones", NULL, NULL, NULL);
    }
    i_n = imap ? ((sm_icab *)imap)->n : 0;
}

/* papel de parede: cache do fundo-cache.h (cabeçalho BRFUNDO1 + linhas xRGB), lido por linha (pread) */
typedef struct { char magia[8]; int64_t mtime, tam; int32_t w, h, stride, rsv; } fc_cab_sm;
static int fundo_fd = -1, W = 800, H = 480;
static char fundo_origem[300];
static const char *origem_fundo(void) {
    struct stat s; const char *e = getenv("SOBMEDIDA_FUNDO");   /* prévias e testes */
    if (e && *e) return stat(e, &s) == 0 ? e : NULL;
    if (stat("/root/.fundo@sobmedida", &s) == 0) return s.st_size ? "/root/.fundo@sobmedida" : NULL;   /* 24/12: por interface (docs/36 §12.2) */
    if (stat("/root/.fundo", &s) == 0) return "/root/.fundo";
    if (stat("/usr/share/brisa-fundos/padrao.jpg", &s) == 0) return "/usr/share/brisa-fundos/padrao.jpg";
    return NULL;
}
static int fundo_valido(int fd, const char *origem) {
    fc_cab_sm c; struct stat so; char ret[320]; const char *o = origem;
    if (H > W) { size_t l = strlen(origem); if (l > 4 && !strcmp(origem + l - 4, ".jpg")) snprintf(ret, sizeof ret, "%.*s-retrato.jpg", (int)(l - 4), origem); else snprintf(ret, sizeof ret, "%s.retrato", origem); if (stat(ret, &so) == 0) o = ret; }
    if (stat(o, &so) != 0) return 0;
    return pread(fd, &c, sizeof c, 0) == (ssize_t)sizeof c && !memcmp(c.magia, "BRFUNDO1", 8) && c.mtime == (int64_t)so.st_mtime &&
           c.tam == (int64_t)so.st_size && c.w == W && c.h == H && c.stride == W * 4;
}
static void carrega_fundo(void) {
    if (fundo_fd >= 0) { close(fundo_fd); fundo_fd = -1; }
    fundo_origem[0] = 0;
    if (cf.fundo != 0) return;
    const char *o = origem_fundo(); if (!o) return;
    char arq[96]; struct stat s; snprintf(arq, sizeof arq, "%s/.fundo-%dx%d", stat("/mnt/sd/lost+found", &s) == 0 ? "/mnt/sd" : "/tmp", W, H);
    for (int t = 0; t < 2; t++) {
        int fd = open(arq, O_RDONLY | O_CLOEXEC);
        if (fd >= 0 && fundo_valido(fd, o)) { fundo_fd = fd; snprintf(fundo_origem, sizeof fundo_origem, "%s", o); return; }
        if (fd >= 0) close(fd);
        if (t == 0) { char w[16], h[16]; snprintf(w, sizeof w, "%d", W); snprintf(h, sizeof h, "%d", H); roda_prep("fundo", w, h, o); }
    }
}
/* fundo da tira atual (linhas cy0..cy1, colunas cx0..cx1) */
static void pinta_fundo(void) {
    if (fundo_fd >= 0 && S.cx0 == 0 && S.cx1 == W) {
        ssize_t n = pread(fundo_fd, lin(S.cy0), (size_t)(S.cy1 - S.cy0) * W * 4, sizeof(fc_cab_sm) + (off_t)S.cy0 * W * 4);
        if (n == (ssize_t)((S.cy1 - S.cy0) * W * 4)) return;
    }
    if (cf.fundo == 2) { ret(S.cx0, S.cy0, S.cx1 - S.cx0, S.cy1 - S.cy0, mistura(C.destaque, 0, C.escuro ? 170 : 120), 255); return; }
    for (int j = S.cy0; j < S.cy1; j++) { uint32_t c = mistura(C.fundo1, C.fundo2, H > 1 ? j * 256 / (H - 1) : 0), *l = lin(j); for (int i = S.cx0; i < S.cx1; i++) l[i] = c; }
}
static int com_foto(void) { return fundo_fd >= 0; }

/* ================================================================== X */
static xcb_connection_t *xc; static xcb_screen_t *scr; static xcb_window_t root, win, barw, corw;
static xcb_gcontext_t gc; static int depth; static uint32_t req_max;
enum { A_TIPO, A_DESKTOP, A_DOCK, A_STRUT, A_STRUTP, A_PID, A_NOME, A_UTF8, A_SHOWDESK, A_CLIENTES, NATOM };
static const char *ANOME[NATOM] = {"_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DESKTOP", "_NET_WM_WINDOW_TYPE_DOCK", "_NET_WM_STRUT",
                                   "_NET_WM_STRUT_PARTIAL", "_NET_WM_PID", "_NET_WM_NAME", "UTF8_STRING", "_NET_SHOWING_DESKTOP", "_NET_CLIENT_LIST"};
static xcb_atom_t AT[NATOM];
static uint16_t *t16;
/* envia linhas y..y+h (largura w) da tira ao drawable, em pedidos que cabem no limite do X */
static int sem_envio;   /* SOBMEDIDA_PERFIL=sem-envio: mede só o desenho (sem o X) */
static void envia(xcb_drawable_t d, int w, int y, int h) {
    if (sem_envio) return;
    int por = (int)((req_max * 4 - 64) / ((size_t)w * (depth == 16 ? 2 : 4))); if (por < 1) por = 1;
    for (int k = 0; k < h; k += por) {
        int hh = h - k < por ? h - k : por; const uint32_t *src = tira + (size_t)k * w;
        if (depth == 16) {
            for (int i = 0; i < hh * w; i++) { uint32_t p = src[i]; t16[i] = ((p >> 8) & 0xf800) | ((p >> 5) & 0x7e0) | ((p >> 3) & 0x1f); }
            xcb_put_image(xc, XCB_IMAGE_FORMAT_Z_PIXMAP, d, gc, w, hh, 0, y + k, 0, depth, hh * w * 2, (const uint8_t *)t16);
        } else xcb_put_image(xc, XCB_IMAGE_FORMAT_Z_PIXMAP, d, gc, w, hh, 0, y + k, 0, depth, hh * w * 4, (const uint8_t *)src);
    }
}
typedef void (*Desenho)(void);
/* desenha as linhas y0..y1 de um drawable (largura w) em tiras de TIRA linhas */
static void pinta(xcb_drawable_t d, int w, int y0, int y1, Desenho f) {
    if (w > tira_cap) { free(tira); free(t16); tira = malloc((size_t)w * TIRA * 4); t16 = malloc((size_t)w * TIRA * 2); tira_cap = w; }
    for (int y = y0; y < y1; y += TIRA) {
        int h = y1 - y < TIRA ? y1 - y : TIRA;
        S.p = tira; S.w = w; S.oy = y; S.cx0 = 0; S.cx1 = w; S.cy0 = y; S.cy1 = y + h;
        f(); envia(d, w, y, h);
    }
}
static void sincroniza(void) { free(xcb_get_input_focus_reply(xc, xcb_get_input_focus(xc), NULL)); }
static void prop32(xcb_window_t w, xcb_atom_t a, xcb_atom_t tipo, const void *v, int n) { xcb_change_property(xc, XCB_PROP_MODE_REPLACE, w, a, tipo, 32, n, v); }
static void nomeia(xcb_window_t w, const char *nome, const char *classe2) {
    xcb_change_property(xc, XCB_PROP_MODE_REPLACE, w, XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8, strlen(nome), nome);
    xcb_change_property(xc, XCB_PROP_MODE_REPLACE, w, AT[A_NOME], AT[A_UTF8], 8, strlen(nome), nome);
    char cl[96]; int n = snprintf(cl, sizeof cl, "brisa-sobmedida%c%s", 0, classe2) + 1;
    xcb_change_property(xc, XCB_PROP_MODE_REPLACE, w, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 8, n, cl);
    uint32_t pid = getpid(); prop32(w, AT[A_PID], XCB_ATOM_CARDINAL, &pid, 1);
}
static void strut_barra(void) {
    uint32_t s[12] = {0, 0, BAR, 0, 0, 0, 0, 0, 0, (uint32_t)W - 1, 0, 0};
    prop32(barw, AT[A_STRUTP], XCB_ATOM_CARDINAL, s, 12); prop32(barw, AT[A_STRUT], XCB_ATOM_CARDINAL, s, 4);
}
/* apps abertos redesenham com o tema desta interface (como est_redesenha_todas: Expose em cada cliente) */
static void redesenha_clientes(void) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(xc, xcb_get_property(xc, 0, root, AT[A_CLIENTES], XCB_ATOM_WINDOW, 0, 1024), NULL);
    if (!r) return;
    xcb_window_t *v = xcb_get_property_value(r); int n = xcb_get_property_value_length(r) / 4;
    for (int i = 0; i < n; i++) if (v[i] != win && v[i] != barw) xcb_clear_area(xc, 1, v[i], 0, 0, 0, 0);
    free(r);
}
static void mostra_area(void) {   /* _NET_SHOWING_DESKTOP = 1 (a gaveta abre por cima dos apps) */
    xcb_client_message_event_t e; memset(&e, 0, sizeof e); e.response_type = XCB_CLIENT_MESSAGE; e.format = 32; e.window = root;
    e.type = AT[A_SHOWDESK]; e.data.data32[0] = 1;
    xcb_send_event(xc, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY, (const char *)&e);
}

/* ================================================================== estado da tela */
enum { M_INICIO, M_MENU, M_EDITOR };
static int modo = M_INICIO, cortina, cort_h = 300;
static int seco;   /* teste: tocar num app só anota */
static char ultimo_app[64]; static int toques, g_menu, g_alt, g_cort, n_anim; static double anim_fps, pronto_ms;
static int vol_osd = -1; static double vol_ate, engole_ate;
typedef struct { int x, y, w, h; } Rc;
static int dentro(Rc r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
/* zonas tocáveis do modo atual */
typedef struct { Rc r; int id; char nome[48]; } Zona;
static Zona zs[400]; static int nz;
static void zn(int x, int y, int w, int h, int id, const char *nome) { if (nz < 400) { zs[nz].r = (Rc){x, y, w, h}; zs[nz].id = id; snprintf(zs[nz].nome, 48, "%s", nome ? nome : ""); nz++; } }
static int zn_em(int x, int y) { for (int i = nz - 1; i >= 0; i--) if (dentro(zs[i].r, x, y)) return i; return -1; }
enum { Z_APP_DOCK = 1000, Z_APP_AT = 2000, Z_MAPP = 3000, Z_CAT = 4000, Z_WID = 5000, Z_RELOGIO = 5100, Z_DATA = 5101, Z_MENU_FECHA = 5200,
       Z_BUSCA = 5210, Z_BUSCA_LIMPA = 5211,
       Z_ED = 6000, Z_POP = 7000, Z_DPOP = 7100 };
static int aperto = -1;   /* zona apertada (realce) */
static int dpop = -1;     /* 0.4: app da dock segurado (índice em cf.dock): janelinha Mover/Tirar */

/* ------------------------------------------------------------------ layout da tela inicial */
static Rc bl[NB]; static int dock_cel, at_cel, at_cols;
static int alt_relogio(int t) { return (t == 0 ? 52 : t == 1 ? 76 : 104) + 46; }
static void layout_inicio(void) {
    memset(bl, 0, sizeof bl);
    int topo = BAR + 10, fundo = H - 10, nd = cf.ndock;
    if (cf.on[B_DOCK] && nd) {
        dock_cel = (W - 32) / nd; if (dock_cel > 112) dock_cel = 112;
        int dw = dock_cel * nd + 16, dh = 100; bl[B_DOCK] = (Rc){(W - dw) / 2, H - dh - (W > H ? 12 : 24), dw, dh}; fundo = bl[B_DOCK].y - 8;
    }
    int alt[NB] = {0}, tot = 0, n = 0, rel = cf.relogio;
    at_cols = (W - 32) / 108; if (at_cols < 3) at_cols = 3; at_cel = (W - 32) / at_cols; if (at_cel > 120) at_cel = 120;
    for (int k = 0; k < NB; k++) {
        int b = cf.ord[k]; if (!cf.on[b] || b == B_DOCK) continue;
        if (b == B_RELOGIO) alt[b] = alt_relogio(rel);
        if (b == B_WIDGETS) { int m = 0; for (int w = 0; w < NW; w++) m += cf.wid[w]; alt[b] = m ? 70 : 0; }
        if (b == B_ATALHOS) { int linhas = (n_atalhos_ok() + at_cols - 1) / at_cols; alt[b] = linhas * 100; }
        if (alt[b]) { tot += alt[b]; n++; }
    }
    int livre = fundo - topo;
    while (tot > livre && cf.on[B_ATALHOS] && alt[B_ATALHOS] > 100) { alt[B_ATALHOS] -= 100; tot -= 100; }
    while (tot > livre && cf.on[B_RELOGIO] && rel > 0) { tot -= alt[B_RELOGIO]; rel--; alt[B_RELOGIO] = alt_relogio(rel); tot += alt[B_RELOGIO]; }
    int gap = n ? (livre - tot) / (n + 1) : 0; if (gap < 4) gap = 4; if (gap > 60 && W > H) gap = 60;
    int y = topo + (livre - tot - gap * (n - 1)) / 2; if (y < topo) y = topo;
    for (int k = 0; k < NB; k++) {
        int b = cf.ord[k]; if (!alt[b]) continue;
        bl[b] = (Rc){16, y, W - 32, alt[b]}; y += alt[b] + gap;
    }
}
static int relogio_tam_efetivo(void) { int r = bl[B_RELOGIO].h - 46; return r <= 52 ? F_R0 : r <= 76 ? F_R1 : F_R2; }

/* ------------------------------------------------------------------ dados dos widgets */
static struct { int bat, carr, wifi; char ssid[64], alarme[48]; long mem; } D;
static int le_dados(void) {   /* devolve 1 se algo mudou */
    char ass[200]; snprintf(ass, sizeof ass, "%d %d %d %s %s %ld", D.bat, D.carr, D.wifi, D.ssid, D.alarme, D.mem / 10240);
    int axp = le_int("/sys/class/power_supply/axp20x-battery/capacity", -1); D.bat = axp < 0 ? -1 : est_bateria_real(axp);
    D.carr = 0; FILE *f = fopen("/sys/class/power_supply/axp20x-battery/status", "r");
    if (f) { char s[32] = ""; if (fgets(s, sizeof s, f) && !strncmp(s, "Charging", 8)) D.carr = 1; fclose(f); }
    char e[24] = "", s[16] = ""; est_wifi("estado", e, sizeof e); D.wifi = -1; D.ssid[0] = 0;
    if (!strcmp(e, "conectado") && est_wifi("sinal", s, sizeof s)) { int dbm = atoi(s); D.wifi = dbm > -55 ? 4 : dbm > -65 ? 3 : dbm > -75 ? 2 : 1; est_wifi("ssid", D.ssid, sizeof D.ssid); }
    D.alarme[0] = 0; f = fopen("/tmp/proximo-alarme", "r");
    if (f) { char l[160] = ""; if (fgets(l, sizeof l, f)) { char *t = strchr(l, '\t'); if (t) { char *u = strchr(t + 1, '\t'); if (u) *u = 0; snprintf(D.alarme, sizeof D.alarme, "%s", t + 1); } } fclose(f); }
    D.mem = 0; f = fopen("/proc/meminfo", "r"); char l[128];
    while (f && fgets(l, sizeof l, f)) sscanf(l, "MemAvailable: %ld", &D.mem);
    if (f) fclose(f);
    char ass2[200]; snprintf(ass2, sizeof ass2, "%d %d %d %s %s %ld", D.bat, D.carr, D.wifi, D.ssid, D.alarme, D.mem / 10240);
    return strcmp(ass, ass2) != 0;
}
static int teclado_aberto(void) {
    DIR *dp = opendir("/proc"); struct dirent *e; int achou = 0; char p[64], c[32];
    while (dp && !achou && (e = readdir(dp))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(c, sizeof c, f) && (!strncmp(c, "svkbd-mobile-in", 15) || !strncmp(c, "brisa-teclado", 13))) achou = 1;
        fclose(f);
    }
    if (dp) closedir(dp);
    return achou;
}
static int tecl;
/* 24/12 (bug do Alan: o ⌨ ficava verde depois de o teclado sumir): o estado segue o teclado de verdade. A casca vê
   no root (SubstructureNotify) toda janela que aparece/some/é destruída; a cada uma, reconfere o processo do teclado
   (o mesmo sinal da Clássica) em 0,15 / 0,5 / 1,2 s (o killall do "teclado esconder" leva um instante para sumir com
   o processo) e só redesenha a barra se mudou. Em repouso: nenhum evento, nenhum trabalho. */
static double t_tecl; static int tecl_rep;
static void tecl_agenda(void) { t_tecl = agora() + 0.15; tecl_rep = 3; }

/* ------------------------------------------------------------------ ícones desenhados */
static void ico_wifi(double cx, double cy, double s, int nivel, uint32_t c) {
    for (int i = 1; i <= 3; i++) anel(cx, cy + s * 0.35, s * 0.22 * i, s * 0.1, -M_PI * 0.78, -M_PI * 0.22, c, nivel >= 0 && i < nivel ? 255 : 90);
    disco(cx, cy + s * 0.35, s * 0.08, c, nivel >= 0 ? 255 : 90);
    if (nivel < 0) { linha(cx + s * 0.15, cy - s * 0.25, cx + s * 0.45, cy + s * 0.05, s * 0.08, 0xff6b6b, 255); linha(cx + s * 0.45, cy - s * 0.25, cx + s * 0.15, cy + s * 0.05, s * 0.08, 0xff6b6b, 255); }
}
static void ico_bateria(int x, int y, int w, int h, int pct, int carr, uint32_t c) {
    rret(x, y, w, h, 3, c, 255); rret(x + 2, y + 2, w - 4, h - 4, 2, 0x000000, 140);
    int f = (w - 6) * (pct < 0 ? 0 : pct) / 100; rret(x + 3, y + 3, f < 2 ? 2 : f, h - 6, 1, carr ? 0x7ee081 : pct < 20 ? 0xff6b6b : c, 255);
    ret(x + w, y + h / 3, 3, h / 3, c, 255);
}
static void ico_grade(int x, int y, int s, uint32_t c) { int q = s / 4; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) rret(x + j * (q + q / 3) , y + i * (q + q / 3), q, q, 2, c, 255); }
/* 24/12 (retorno do Alan: "não parece um teclado"): corpo com contorno, 2 fileiras de teclas (a 2ª deslocada, como num
   teclado de verdade) e a 3ª com duas teclas e a barra de espaço; tudo em pixels inteiros, legível de 24 a 32 px */
static void ico_teclado(int x, int y, int w, int h, uint32_t c) {
    rret(x, y, w, h, 3, c, 255); rret(x + 2, y + 2, w - 4, h - 4, 2, 0, 170);
    int g = 1, kw = (w - 6 - 5 * g) / 6, rh = (h - 6 - 2 * g) / 3; if (kw < 2) kw = 2; if (rh < 2) rh = 2;
    int lx = x + (w - (6 * kw + 5 * g)) / 2, y0 = y + (h - (3 * rh + 2 * g)) / 2;
    for (int i = 0; i < 6; i++) ret(lx + i * (kw + g), y0, kw, rh, c, 255);                      /* Q W E R T Y */
    for (int i = 0; i < 5; i++) ret(lx + kw / 2 + 1 + i * (kw + g), y0 + rh + g, kw, rh, c, 255);  /* A S D F G (deslocada) */
    int y2 = y0 + 2 * (rh + g);
    ret(lx, y2, kw, rh, c, 255); ret(lx + 5 * (kw + g), y2, kw, rh, c, 255);                     /* teclas das pontas */
    ret(lx + kw + g + 1, y2, 4 * (kw + g) - g - 2, rh, c, 255);                                   /* barra de espaço */
}
/* ------------------------------------------------------------------ tela inicial */
static const char *DIAS[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"), N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
static const char *MESES[] = {N_("janeiro"), N_("fevereiro"), N_("março"), N_("abril"), N_("maio"), N_("junho"), N_("julho"), N_("agosto"), N_("setembro"), N_("outubro"), N_("novembro"), N_("dezembro")};
static int ult_min = -1;
static void desenha_app_celula(App *a, const char *base, int x, int y, int w, int t, int apertado, int foto, int sobre_barra) {
    if (apertado) rret(x + 3, y, w - 6, t + 34, 12, 0xffffff, 60);
    icone(a ? a->ico : icone_idx(base), x + (w - t) / 2, y + 6, t, 255);
    const char *nome = a ? a->nome : base;
    uint32_t c = (foto || sobre_barra) ? 0xffffff : C.texto;
    texto_sombra(F_P, nome, x + w / 2, y + t + 24, 1, w - 6, c, foto && !sobre_barra);
}
static double PT[6];
static void desenha_inicio(void) {
    double t0 = agora();
    pinta_fundo(); PT[0] += agora() - t0; t0 = agora();
    int foto = com_foto(); uint32_t ct = foto ? 0xffffff : C.texto, ct2 = foto ? 0xeef3f8 : C.texto2;
    if (cf.on[B_RELOGIO] && bl[B_RELOGIO].h) {
        Rc r = bl[B_RELOGIO]; time_t t = time(NULL); struct tm a; localtime_r(&t, &a); char hm[16], dt[96];
        ult_min = a.tm_hour * 60 + a.tm_min; strftime(hm, sizeof hm, "%H:%M", &a);
        snprintf(dt, sizeof dt, _("%1$s, %2$d de %3$s"), _(DIAS[a.tm_wday]), a.tm_mday, _(MESES[a.tm_mon]));
        int f = relogio_tam_efetivo(), base = r.y + fonte_asc(f) - (f == F_R2 ? 14 : f == F_R1 ? 10 : 6);
        if (aperto >= 0 && (zs[aperto].id == Z_RELOGIO || zs[aperto].id == Z_DATA)) { Rc z = zs[aperto].r; rret(z.x + 10, z.y, z.w - 20, z.h, 16, 0xffffff, 40); }
        texto_sombra(f, hm, W / 2, base, 1, 0, ct, foto);
        texto_sombra(F_G, dt, W / 2, base + 34, 1, r.w, ct2, foto);
    }
    PT[1] += agora() - t0; t0 = agora();
    if (cf.on[B_WIDGETS] && bl[B_WIDGETS].h) {
        Rc r = bl[B_WIDGETS]; int m = 0; for (int w = 0; w < NW; w++) m += cf.wid[w];
        int cw = (r.w - (m - 1) * 10) / (m ? m : 1); if (cw > 190) cw = 190; int x = (W - (cw * m + (m - 1) * 10)) / 2, k = 0;
        for (int w = 0; w < NW; w++) {
            if (!cf.wid[w]) continue;
            int cx = x + k * (cw + 10), ap = aperto >= 0 && zs[aperto].id == Z_WID + w; k++;
            uint32_t fc = foto ? 0x000000 : C.cartao; int fa = foto ? (ap ? 130 : 95) : 255;
            if (!foto) sombra(cx, r.y, cw, 62, 14, 40);
            rret(cx, r.y, cw, 62, 14, ap && !foto ? mistura(C.cartao, C.destaque, 50) : fc, fa);
            uint32_t ic = foto ? 0xffffff : C.destaque; char v[64] = ""; const char *tit = "";
            if (w == W_BATERIA) { tit = _("Bateria"); ico_bateria(cx + 12, r.y + 23, 26, 15, D.bat, D.carr, ic);
                if (D.bat >= 0) snprintf(v, sizeof v, D.carr ? _("%d%% · carregando") : "%d%%", D.bat); else snprintf(v, sizeof v, "—"); }
            if (w == W_WIFI) { tit = "Wi-Fi"; ico_wifi(cx + 25, r.y + 28, 26, D.wifi, ic); snprintf(v, sizeof v, "%s", D.wifi >= 0 ? D.ssid : _("sem rede")); }
            if (w == W_ALARME) { tit = _("Alarme"); anel(cx + 25, r.y + 32, 10, 2.6, 0, 0, ic, 255); linha(cx + 25, r.y + 32, cx + 25, r.y + 26, 2.2, ic, 255); linha(cx + 25, r.y + 32, cx + 30, r.y + 34, 2.2, ic, 255);
                snprintf(v, sizeof v, "%s", D.alarme[0] ? D.alarme : _("nenhum")); }
            if (w == W_MEMORIA) { tit = _("Memória"); for (int i = 0; i < 3; i++) rret(cx + 14 + i * 8, r.y + 22, 6, 20, 2, ic, 255); snprintf(v, sizeof v, _("%ld MB livres"), D.mem / 1024); }
            texto(F_P, tit, cx + 46, r.y + 25, 0, cw - 52, foto ? 0xdfe8f1 : C.texto2, 255);
            texto(F_MB, v, cx + 46, r.y + 45, 0, cw - 52, foto ? 0xffffff : C.texto, 255);
        }
    }
    PT[2] += agora() - t0; t0 = agora();
    if (cf.on[B_ATALHOS] && bl[B_ATALHOS].h) {
        Rc r = bl[B_ATALHOS]; int cols = at_cols, linhas = r.h / 100, nv = n_atalhos_ok(), uso = nv < cols ? nv : cols, x0 = (W - uso * at_cel) / 2, k = -1;
        for (int i = 0; i < cf.nat; i++) {
            App *a = app_de(cf.atalhos[i]); if (!a) continue;
            if (++k >= cols * linhas) break;
            int x = x0 + (k % cols) * at_cel, y = r.y + (k / cols) * 100;
            if (!foto) { sombra(x + 6, y, at_cel - 12, 94, 14, 30); rret(x + 6, y, at_cel - 12, 94, 14, C.cartao, 255); }
            desenha_app_celula(a, cf.atalhos[i], x + 6, y + 4, at_cel - 12, 52, aperto >= 0 && zs[aperto].id == Z_APP_AT + i, foto, 0);
        }
    }
    if (cf.on[B_DOCK] && bl[B_DOCK].h) {
        Rc r = bl[B_DOCK];
        rret(r.x, r.y, r.w, r.h, 18, C.barra, 220);
        for (int i = 0; i < cf.ndock; i++) {
            App *a = app_de(cf.dock[i]); int x = r.x + 8 + i * dock_cel;
            desenha_app_celula(a, cf.dock[i], x, r.y + 6, dock_cel, 54, aperto >= 0 && zs[aperto].id == Z_APP_DOCK + i, 0, 1);
        }
    }
    PT[3] += agora() - t0;
    if (!cf.on[B_DOCK] && !cf.on[B_ATALHOS]) texto_sombra(F_M, _("Arraste de baixo para cima para ver os apps"), W / 2, H - 22, 1, W - 20, ct2, foto);
    if (dpop >= 0 && dpop < cf.ndock) {   /* 0.4: segurar um app da dock — Mover ◀ / Mover ▶ / Tirar da dock (o estilo do segurar na gaveta) */
        App *a = app_de(cf.dock[dpop]); int npo = 0, op[3]; if (dpop > 0) op[npo++] = 0; op[npo++] = 1; if (dpop < cf.ndock - 1) op[npo++] = 2;
        static const char *RT[3] = {N_("◀ Mover para a esquerda"), N_("Tirar da dock"), N_("Mover para a direita ▶")};
        int pw = 300, ph = 76 + npo * 54, px_ = (W - pw) / 2, py = (H - ph) / 2 - 20;
        ret(0, BAR, W, H - BAR, 0, 120);
        sombra(px_, py, pw, ph, 16, 60); rret(px_, py, pw, ph, 16, C.cartao, 255);
        if (a) { icone(a->ico, px_ + 16, py + 14, 40, 255); texto(F_G, a->nome, px_ + 66, py + 41, 0, pw - 80, C.texto, 255); }
        for (int i = 0; i < npo; i++) { int by = py + 66 + i * 54, apb = aperto >= 0 && zs[aperto].id == Z_DPOP + op[i];
            rret(px_ + 14, by, pw - 28, 46, 12, apb ? C.destaque : op[i] == 1 ? mistura(C.cartao, 0xd64545, 40) : mistura(C.cartao, C.destaque, 24), 255);
            texto(F_MB, _(RT[op[i]]), px_ + pw / 2, by + 29, 1, pw - 40, apb ? 0xffffff : C.texto, 255); }
    }
}
static void zonas_inicio(void) {
    nz = 0;
    if (cf.on[B_RELOGIO] && bl[B_RELOGIO].h) {   /* 0.2: hora (em cima) → Relógio, data (a linha de baixo) → Calendário */
        Rc r = bl[B_RELOGIO]; int f = relogio_tam_efetivo(), base = r.y + fonte_asc(f) - (f == F_R2 ? 14 : f == F_R1 ? 10 : 6), corte = base + 10;
        zn(W / 2 - 170, r.y - 4, 340, corte - (r.y - 4), Z_RELOGIO, "relogio");
        zn(W / 2 - 170, corte, 340, r.y + r.h - corte, Z_DATA, "calendario");
    }
    if (cf.on[B_WIDGETS] && bl[B_WIDGETS].h) {
        Rc r = bl[B_WIDGETS]; int m = 0; for (int w = 0; w < NW; w++) m += cf.wid[w];
        int cw = (r.w - (m - 1) * 10) / (m ? m : 1); if (cw > 190) cw = 190; int x = (W - (cw * m + (m - 1) * 10)) / 2, k = 0;
        for (int w = 0; w < NW; w++) if (cf.wid[w]) { zn(x + k * (cw + 10), r.y, cw, 62, Z_WID + w, W_ID[w]); k++; }
    }
    if (cf.on[B_ATALHOS] && bl[B_ATALHOS].h) {
        Rc r = bl[B_ATALHOS]; int cols = at_cols, linhas = r.h / 100, nv = n_atalhos_ok(), uso = nv < cols ? nv : cols, x0 = (W - uso * at_cel) / 2, k = -1;
        for (int i = 0; i < cf.nat; i++) { if (!app_de(cf.atalhos[i])) continue; if (++k >= cols * linhas) break;
            zn(x0 + (k % cols) * at_cel + 6, r.y + (k / cols) * 100, at_cel - 12, 94, Z_APP_AT + i, cf.atalhos[i]); }
    }
    if (cf.on[B_DOCK] && bl[B_DOCK].h) for (int i = 0; i < cf.ndock; i++) zn(bl[B_DOCK].x + 8 + i * dock_cel, bl[B_DOCK].y, dock_cel, bl[B_DOCK].h, Z_APP_DOCK + i, cf.dock[i]);
    if (dpop >= 0 && dpop < cf.ndock) {   /* 0.4: com a janelinha aberta, só ela (e o "fora", que fecha) */
        int npo = 0, op[3]; if (dpop > 0) op[npo++] = 0; op[npo++] = 1; if (dpop < cf.ndock - 1) op[npo++] = 2;
        static const char *ZN[3] = {"dock-esq", "dock-tira", "dock-dir"};
        int pw = 300, ph = 76 + npo * 54, px_ = (W - pw) / 2, py = (H - ph) / 2 - 20; nz = 0;
        zn(0, BAR, W, H - BAR, Z_DPOP + 9, "dock-fora");
        for (int i = 0; i < npo; i++) zn(px_ + 14, py + 66 + i * 54, pw - 28, 46, Z_DPOP + op[i], ZN[op[i]]);
    } else dpop = -1;
}
/* 0.4: ação da janelinha da dock (0 ◀, 1 tirar, 2 ▶); a dock das Configurações (dock@sobmedida) ou a do sobmedida.conf */
static void dpop_acao(int op) {
    if (dpop < 0 || dpop >= cf.ndock || op < 0 || op > 2) { dpop = -1; return; }
    char b[48]; snprintf(b, sizeof b, "%s", cf.dock[dpop]); int fechar = op == 1;
    if (conf_le_itf("dock", NULL)) { int f2; setenv("EST_SEM_AVISO_CASCA", "1", 1); est_dock_menu_acao(b, op == 0 ? EST_DM_ESQ : op == 1 ? EST_DM_TIRA : EST_DM_DIR, &f2); sm_dock_conf(&cf); }
    else {   /* lista do sobmedida.conf (sem a chave das Configurações) */
        int k = dpop, q = op == 0 ? k - 1 : k + 1;
        if (op == 1) { for (int j = k; j < cf.ndock - 1; j++) memcpy(cf.dock[j], cf.dock[j + 1], 48); cf.ndock--; }
        else if (q >= 0 && q < cf.ndock) { char t[48]; memcpy(t, cf.dock[k], 48); memcpy(cf.dock[k], cf.dock[q], 48); memcpy(cf.dock[q], t, 48); }
        const char *lg = getenv("EST_DOCK_MENU_LOG"); if (lg && *lg) { FILE *f = fopen(lg, "a"); if (f) { fprintf(f, "%s %s 1\n", op == 1 ? "tira" : op ? "move+1" : "move-1", b); fclose(f); } }
        sm_conf_grava(&cf); snprintf(cf_estado, sizeof cf_estado, "ok");
    }
    dpop = -1; if (!fechar) for (int j = 0; j < cf.ndock; j++) if (!strcmp(cf.dock[j], b)) dpop = j;
    layout_inicio();
}

/* ------------------------------------------------------------------ gaveta de apps (menu) */
static int cat_sel = -1, g_scroll, c_scroll, g_cols, g_cel, g_y0, pop = -1;   /* cat_sel -1 = Todos */
static int lista_menu[MAXAPPS], nlm;
#define MENU_CAB 52
#define MENU_CHIPS 48
#define CEL_H 104
static char g_busca[96]; static int busca_foco; static double t_foco;   /* 0.2: busca da gaveta */
static int pont_menu[MAXAPPS];
static int cmp_pont_menu(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return pont_menu[x] != pont_menu[y] ? pont_menu[y] - pont_menu[x] : strcasecmp(apps[x].nome, apps[y].nome);
}
/* 24/12: "Abrir com dois toques" (opção global do estacao.h, chave dois_toques): na gaveta, o 1º toque num app o marca
   (realce forte), o 2º no mesmo app abre, como na Loja e no Menu 3.0. Chave = índice em apps[] (estável na rolagem);
   trocar a lista (categoria, busca, abrir/fechar a gaveta) desmarca. */
static EstMarca g_marca = EST_MARCA_VAZIA;
static void filtra_menu(void) {
    nlm = 0; est_marca_limpa(&g_marca);
    if (g_busca[0]) {   /* busca do Menu 3.0 (busca.h): em todos os apps, por relevância; sem nada exato, aproximada */
        char pal[BU_MAXPAL][64]; int np = bu_palavras(g_busca, pal, BU_MAXPAL);
        for (int pass = 0; pass < 2 && !nlm && np; pass++)
            for (int i = 0; i < napps; i++) {
                if (!strcmp(apps[i].base, "apps") || apps[i].oculto) continue;
                char dn[128], dc[96], rs[300], t[300];
                tu_dobra(apps[i].nome, dn, sizeof dn);
                snprintf(t, sizeof t, "%s %s", apps[i].cat, _(apps[i].cat)); tu_dobra(t, dc, sizeof dc);
                snprintf(t, sizeof t, "%s %s", apps[i].base, apps[i].cmd); tu_dobra(t, rs, sizeof rs);
                if ((pont_menu[i] = bu_pontua(dn, dc, rs, pal, np, pass))) lista_menu[nlm++] = i;
            }
        qsort(lista_menu, nlm, sizeof(int), cmp_pont_menu);
        return;
    }
    for (int i = 0; i < napps; i++) if (strcmp(apps[i].base, "apps") && !apps[i].oculto && (cat_sel < 0 || !strcmp(apps[i].cat, cats[cat_sel]))) lista_menu[nlm++] = i;
}
/* campo de busca: entre o "Apps NN" e o ✕ */
static int busca_x0(void) { return 18 + larg_txt(F_T, _("Apps")) + 12 + 44; }
static int busca_x1(void) { return W - 74; }
static void layout_menu(void) {
    g_cols = W >= 700 ? 6 : W >= 560 ? 5 : 4; g_cel = (W - 16) / g_cols; g_y0 = BAR + MENU_CAB + MENU_CHIPS;
    int max = ((nlm + g_cols - 1) / g_cols) * CEL_H - (H - (busca_foco ? 230 : 0) - g_y0) + 16; if (max < 0) max = 0;   /* teclado aberto: 230 px */
    if (g_scroll > max) g_scroll = max;
    if (g_scroll < 0) g_scroll = 0;
}
static int larg_chip(const char *s) { return larg_txt(F_MB, s) + 32; }
/* ---- F3: opções do segurar na gaveta (como no Menu 3.1): 0 dock, 1 atalhos, 2 favorito, 3 Ver na Loja, 4 Desinstalar ---- */
static char pop_loja[64]; static int pop_desinst;
static const char *loja_inst_dir(void) {   /* testes: SOBMEDIDA_LOJA_INST ou MENU_LOJA_INST (o mesmo do Menu 3.1) */
    const char *e = getenv("SOBMEDIDA_LOJA_INST"); if (!e || !*e) e = getenv("MENU_LOJA_INST"); return e && *e ? e : "/mnt/sd/loja/instalados";
}
static int sm_loja_id(const char *base, char *id, size_t n) {   /* pacote da Loja que trouxe o .desktop ("" = app da imagem) */
    DIR *dd = opendir(loja_inst_dir()); struct dirent *e; char alvo[120], p[600], l[400]; id[0] = 0; if (!dd) return 0;
    snprintf(alvo, sizeof alvo, "usr/share/applications/%s.desktop", base);
    while (!id[0] && (e = readdir(dd))) {
        size_t k = strlen(e->d_name); if (k < 7 || strcmp(e->d_name + k - 6, ".lista")) continue;
        snprintf(p, sizeof p, "%s/%s", loja_inst_dir(), e->d_name); FILE *f = fopen(p, "r");
        while (f && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; const char *q = l[0] == '/' ? l + 1 : l; if (!strcmp(q, alvo)) { snprintf(id, n, "%.*s", (int)(k - 6), e->d_name); break; } }
        if (f) fclose(f);
    }
    closedir(dd); return id[0] != 0;
}
static int e_fav(const char *base) { char l[1100], k[80]; snprintf(l, sizeof l, ",%s,", conf_le("favoritos", "")); snprintf(k, sizeof k, ",%s,", base); return strstr(l, k) != NULL; }
static int pop_n(void) { return pop_loja[0] ? 5 : 3; }
static int pop_op(int i) { return i; }
static int pop_marcado(App *a, int op) {
    if (op == 0) { for (int i = 0; i < cf.ndock; i++) if (!strcmp(cf.dock[i], a->base)) return 1; return 0; }
    if (op == 1) { for (int i = 0; i < cf.nat; i++) if (!strcmp(cf.atalhos[i], a->base)) return 1; return 0; }
    if (op == 2) return e_fav(a->base);
    return 0;
}
static const char *pop_rotulo(App *a, int op) {
    int m = pop_marcado(a, op);
    switch (op) {
    case 0: return m ? _("✓ Na dock") : _("Pôr na dock");
    case 1: return m ? _("✓ Nos atalhos") : _("Pôr nos atalhos");
    case 2: return m ? _("✓ Favorito") : _("Favoritar");
    case 3: return _("Ver na Loja");
    default: return pop_desinst ? _("Toque de novo para desinstalar") : _("Desinstalar");
    }
}
static void desenha_menu(void) {
    uint32_t bg = C.escuro ? 0x111a24 : 0xf1f5f9;
    for (int j = S.cy0; j < S.cy1; j++) { uint32_t c = mistura(bg, C.fundo2, j * 128 / H), *l = lin(j); for (int i = S.cx0; i < S.cx1; i++) l[i] = c; }
    /* grade (rolada), por baixo do cabeçalho */
    int x0 = (W - g_cols * g_cel) / 2;
    for (int k = 0; k < nlm; k++) {
        int y = g_y0 + 8 + (k / g_cols) * CEL_H - g_scroll; if (y + CEL_H < g_y0 || y > H) continue;
        App *a = &apps[lista_menu[k]]; int x = x0 + (k % g_cols) * g_cel;
        int ap = aperto >= 0 && zs[aperto].id == Z_MAPP + k;
        if (est_marcado(&g_marca, lista_menu[k])) { rret(x + 3, y - 1, g_cel - 6, CEL_H - 4, 15, C.destaque, 255); rret(x + 6, y + 2, g_cel - 12, CEL_H - 10, 12, C.destaque, 120); }
        else if (ap || pop == k) rret(x + 4, y, g_cel - 8, CEL_H - 6, 14, C.destaque, 50);
        int sy0 = S.cy0; if (S.cy0 < g_y0) S.cy0 = g_y0 < S.cy1 ? g_y0 : S.cy1;   /* nada da grade por cima dos chips */
        icone(a->ico, x + (g_cel - 56) / 2, y + 8, 56, 255);
        texto(F_P, a->nome, x + g_cel / 2, y + 84, 1, g_cel - 8, C.texto, 255);
        S.cy0 = sy0;
    }
    /* cabeçalho e chips (por cima) */
    ret(0, BAR, W, MENU_CAB + MENU_CHIPS, bg, 255);
    texto(F_T, _("Apps"), 18, BAR + 36, 0, W - 140, C.texto, 255);
    char n[32]; snprintf(n, sizeof n, "%d", nlm); texto(F_M, n, 30 + larg_txt(F_T, _("Apps")), BAR + 36, 0, 40, C.texto2, 255);
    {   /* 0.2: campo de busca, no estilo do ✕ (pílula clara); com foco, borda no destaque e cursor */
        int fx0 = busca_x0(), fx1 = busca_x1(), fw = fx1 - fx0;
        if (fw > 80) {
            int ab = aperto >= 0 && zs[aperto].id == Z_BUSCA;
            if (busca_foco) rret(fx0 - 2, BAR + 4, fw + 4, 46, 14, C.destaque, 255);
            rret(fx0, BAR + 6, fw, 42, 12, busca_foco ? (C.escuro ? 0x1b2633 : 0xffffff) : mistura(bg, C.texto, ab ? 50 : 30), 255);
            uint32_t ci = busca_foco ? C.destaque : C.texto2;
            anel(fx0 + 20, BAR + 25, 7, 2.4, 0, 0, ci, 255); linha(fx0 + 25, BAR + 30, fx0 + 31, BAR + 36, 2.6, ci, 255);
            int tx = fx0 + 40, tmax = fw - 40 - (g_busca[0] ? 40 : 10);
            if (g_busca[0]) {
                const char *v = g_busca; while (*v && larg_txt(F_M, v) > tmax) { v++; while ((*v & 0xC0) == 0x80) v++; }   /* mostra o fim */
                int tw = texto(F_M, v, tx, BAR + 32, 0, 0, C.texto, 255);
                if (busca_foco) ret(tx + tw + 2, BAR + 14, 2, 24, C.destaque, 255);
                int lx = fx1 - 22, al = aperto >= 0 && zs[aperto].id == Z_BUSCA_LIMPA;   /* limpar */
                disco(lx, BAR + 27, 11, al ? C.destaque : mistura(bg, C.texto, 90), 255);
                linha(lx - 4, BAR + 23, lx + 4, BAR + 31, 2.2, 0xffffff, 255); linha(lx + 4, BAR + 23, lx - 4, BAR + 31, 2.2, 0xffffff, 255);
            } else {
                if (busca_foco) ret(tx, BAR + 14, 2, 24, C.destaque, 255);
                texto(F_M, _("Buscar apps"), tx + (busca_foco ? 6 : 0), BAR + 32, 0, tmax, C.texto2, 255);
            }
        }
    }
    if (g_busca[0] && !nlm) texto(F_M, _("Nenhum app encontrado"), W / 2, g_y0 + 60, 1, W - 40, C.texto2, 255);
    int fa = aperto >= 0 && zs[aperto].id == Z_MENU_FECHA;
    rret(W - 62, BAR + 6, 50, 42, 12, fa ? C.destaque : mistura(bg, C.texto, 30), 255);
    linha(W - 45, BAR + 19, W - 29, BAR + 35, 3, fa ? 0xffffff : C.texto, 255); linha(W - 29, BAR + 19, W - 45, BAR + 35, 3, fa ? 0xffffff : C.texto, 255);
    int x = 14 - c_scroll, cy = BAR + MENU_CAB + 4;
    for (int i = -1; i < ncats; i++) {
        const char *nome = i < 0 ? _("Todos") : _(cats[i]); int w = larg_chip(nome), sel = i == cat_sel;
        rret(x, cy, w, 38, 19, sel ? C.destaque : mistura(bg, C.texto, 26), 255);
        texto(F_MB, nome, x + w / 2, cy + 25, 1, 0, sel ? 0xffffff : C.texto, 255);
        x += w + 8;
    }
    ret(0, g_y0 - 1, W, 1, mistura(bg, C.texto, 40), 255);
    if (pop >= 0 && pop < nlm) {   /* segurar o app (F3): dock, atalhos, favorito, Loja, desinstalar */
        App *a = &apps[lista_menu[pop]]; int npo = pop_n(), pw = 300, ph = 76 + npo * 54, px_ = (W - pw) / 2, py = (H - ph) / 2 + 10;
        ret(0, BAR, W, H - BAR, 0, 120);
        sombra(px_, py, pw, ph, 16, 60); rret(px_, py, pw, ph, 16, C.cartao, 255);
        icone(a->ico, px_ + 16, py + 14, 40, 255); texto(F_G, a->nome, px_ + 66, py + 41, 0, pw - 80, C.texto, 255);
        for (int i = 0; i < npo; i++) { int op = pop_op(i), by = py + 66 + i * 54, apb = aperto >= 0 && zs[aperto].id == Z_POP + op, marcado = pop_marcado(a, op);
            uint32_t f = op == 4 ? (pop_desinst ? 0xd64545 : mistura(C.cartao, 0xd64545, 40)) : mistura(C.cartao, C.destaque, marcado ? 70 : 24);
            rret(px_ + 14, by, pw - 28, 46, 12, apb ? C.destaque : f, 255);
            texto(F_MB, pop_rotulo(a, op), px_ + pw / 2, by + 29, 1, pw - 40, apb || (op == 4 && pop_desinst) ? 0xffffff : C.texto, 255); }
    }
}
static void zonas_menu(void) {
    nz = 0; int x0 = (W - g_cols * g_cel) / 2;
    for (int k = 0; k < nlm; k++) {
        int y = g_y0 + 8 + (k / g_cols) * CEL_H - g_scroll; if (y + CEL_H - 6 <= g_y0 || y >= H) continue;
        int y0 = y < g_y0 ? g_y0 : y, y1 = y + CEL_H - 6 > H ? H : y + CEL_H - 6;
        zn(x0 + (k % g_cols) * g_cel + 4, y0, g_cel - 8, y1 - y0, Z_MAPP + k, apps[lista_menu[k]].base);
    }
    int x = 14 - c_scroll;
    for (int i = -1; i < ncats; i++) { const char *nome = i < 0 ? _("Todos") : _(cats[i]); int w = larg_chip(nome);
        if (x + w > 0 && x < W) zn(x < 0 ? 0 : x, BAR + MENU_CAB, w, MENU_CHIPS, Z_CAT + i + 1, i < 0 ? "Todos" : cats[i]); x += w + 8; }
    zn(W - 66, BAR, 66, MENU_CAB, Z_MENU_FECHA, "fechar");
    if (busca_x1() - busca_x0() > 80) {
        zn(busca_x0(), BAR, busca_x1() - busca_x0(), MENU_CAB, Z_BUSCA, "busca");
        if (g_busca[0]) zn(busca_x1() - 44, BAR, 46, MENU_CAB, Z_BUSCA_LIMPA, "busca-limpa");
    }
    if (pop >= 0) { int npo = pop_n(), pw = 300, ph = 76 + npo * 54, px_ = (W - pw) / 2, py = (H - ph) / 2 + 10; nz = 0;
        static const char *PN[] = {"dock", "atalhos", "favorito", "loja", "desinstalar"};
        zn(0, BAR, W, H - BAR, Z_POP + 9, "fora"); for (int i = 0; i < npo; i++) zn(px_ + 14, py + 66 + i * 54, pw - 28, 46, Z_POP + pop_op(i), PN[pop_op(i)]); }
}

/* ------------------------------------------------------------------ editor (F5) */
enum { E_SALVAR = 1, E_CANCELAR, E_PADRAO, E_LIGA = 10, E_SOBE = 20, E_DESCE = 30, E_REL = 40, E_COR = 50, E_FUNDO = 60, E_WID = 70 };
static int ed_y0, ed_lh;
static void desenha_editor(void) {
    pinta_fundo(); ret(S.cx0, S.cy0, S.cx1 - S.cx0, S.cy1 - S.cy0, 0, 90);
    int x = W > H ? 40 : 10, w = W - 2 * x, y = BAR + 8, h = H - y - 8;
    sombra(x, y, w, h, 18, 60); rret(x, y, w, h, 18, C.cartao, 255);
    texto(F_G, _("Personalizar a tela inicial"), x + 18, y + 32, 0, w - 330, C.texto, 255);
    const char *bt[3] = {_("Padrão"), _("Cancelar"), _("Salvar")}; int bx = x + w - 12;
    for (int i = 2; i >= 0; i--) { int bw = larg_txt(F_MB, bt[i]) + 30, id = i == 0 ? E_PADRAO : i == 1 ? E_CANCELAR : E_SALVAR, ap = aperto >= 0 && zs[aperto].id == Z_ED + id;
        bx -= bw; rret(bx, y + 8, bw, 40, 12, i == 2 ? C.destaque : ap ? C.destaque : mistura(C.cartao, C.texto, 26), 255);
        texto(F_MB, bt[i], bx + bw / 2, y + 34, 1, 0, i == 2 || ap ? 0xffffff : C.texto, 255); bx -= 8; }
    int ly = ed_y0;
    for (int k = 0; k < NB; k++) {
        int b = cf_ed.ord[k], on = cf_ed.on[b]; int ry = ly + k * ed_lh;
        ret(x + 14, ry, w - 28, 1, mistura(C.cartao, C.texto, 30), 255);
        int cx = x + 22, cyy = ry + ed_lh / 2;   /* chave liga/desliga */
        rret(cx, cyy - 14, 52, 28, 14, on ? C.ok : mistura(C.cartao, C.texto, 60), 255); disco(on ? cx + 38 : cx + 14, cyy, 11, 0xffffff, 255);
        texto(F_MB, _(B_NOME[b]), cx + 66, cyy + 6, 0, w - 330, on ? C.texto : C.texto2, 255);
        int ax = x + w - 18 - 2 * 52;
        for (int s = 0; s < 2; s++) { int bx2 = ax + s * 54, ap = aperto >= 0 && zs[aperto].id == Z_ED + (s ? E_DESCE : E_SOBE) + k;
            int pode = s ? k < NB - 1 : k > 0;
            rret(bx2, cyy - 20, 48, 40, 10, ap ? C.destaque : mistura(C.cartao, C.texto, pode ? 26 : 10), 255);
            uint32_t sc = ap ? 0xffffff : pode ? C.texto : C.texto2; double m = bx2 + 24;
            if (!s) { linha(m - 8, cyy + 4, m, cyy - 5, 3, sc, 255); linha(m, cyy - 5, m + 8, cyy + 4, 3, sc, 255); }
            else { linha(m - 8, cyy - 4, m, cyy + 5, 3, sc, 255); linha(m, cyy + 5, m + 8, cyy - 4, 3, sc, 255); } }
        if (b == B_RELOGIO && W >= 460) { int rx = ax - 8 - 3 * 42; for (int t = 0; t < 3; t++) { int sel = cf_ed.relogio == t;
            rret(rx + t * 42, cyy - 18, 38, 36, 9, sel ? C.destaque : mistura(C.cartao, C.texto, 22), 255);
            char s2[2] = {"PMG"[t], 0}; texto(F_MB, s2, rx + t * 42 + 19, cyy + 6, 1, 0, sel ? 0xffffff : C.texto, 255); } }
        if (b == B_WIDGETS && W >= 600) { int rx = ax - 8 - NW * 44; static const char *WL[NW] = {"Bat", "Wi-Fi", N_("Alar"), "RAM"};
            for (int t = 0; t < NW; t++) { int sel = cf_ed.wid[t];
                rret(rx + t * 44, cyy - 18, 40, 36, 9, sel ? C.destaque : mistura(C.cartao, C.texto, 22), 255);
                texto(F_P, _(WL[t]), rx + t * 44 + 20, cyy + 5, 1, 38, sel ? 0xffffff : C.texto, 255); } }
    }
    int ry = ly + NB * ed_lh; ret(x + 14, ry, w - 28, 1, mistura(C.cartao, C.texto, 30), 255);
    int cyy = ry + ed_lh / 2; texto(F_MB, _("Cor"), x + 22, cyy + 6, 0, 120, C.texto, 255);
    for (int i = 0; i < NCOR; i++) { uint32_t cc = i ? COR_V[i] : hexcor(T.destaque); int cx = x + 120 + i * 50;
        if (cf_ed.cor == i) anel(cx + 20, cyy, 19, 3, 0, 0, C.texto, 255); disco(cx + 20, cyy, 15, cc, 255); }
    ry += ed_lh; ret(x + 14, ry, w - 28, 1, mistura(C.cartao, C.texto, 30), 255); cyy = ry + ed_lh / 2;
    texto(F_MB, _("Fundo"), x + 22, cyy + 6, 0, 120, C.texto, 255);
    static const char *FN[3] = {N_("Foto"), N_("Degradê"), N_("Cor")};
    for (int i = 0; i < 3; i++) { int sel = cf_ed.fundo == i, bx2 = x + 120 + i * 104;
        rret(bx2, cyy - 19, 96, 38, 10, sel ? C.destaque : mistura(C.cartao, C.texto, 22), 255);
        texto(F_MB, _(FN[i]), bx2 + 48, cyy + 6, 1, 90, sel ? 0xffffff : C.texto, 255); }
}
static void zonas_editor(void) {
    nz = 0; int x = W > H ? 40 : 10, w = W - 2 * x, y = BAR + 8;
    ed_y0 = y + 58; ed_lh = (H - 8 - ed_y0) / (NB + 2); if (ed_lh > 58) ed_lh = 58; if (ed_lh < 46) ed_lh = 46;
    const char *bt[3] = {_("Padrão"), _("Cancelar"), _("Salvar")}; int bx = x + w - 12;
    for (int i = 2; i >= 0; i--) { int bw = larg_txt(F_MB, bt[i]) + 30; bx -= bw; zn(bx, y + 4, bw, 48, Z_ED + (i == 0 ? E_PADRAO : i == 1 ? E_CANCELAR : E_SALVAR), i == 0 ? "padrao" : i == 1 ? "cancelar" : "salvar"); bx -= 8; }
    for (int k = 0; k < NB; k++) {
        int b = cf_ed.ord[k], ry = ed_y0 + k * ed_lh, cyy = ry + ed_lh / 2; char n[48];
        snprintf(n, sizeof n, "liga-%s", B_ID[b]); zn(x + 14, ry + 2, 260, ed_lh - 4, Z_ED + E_LIGA + k, n);
        int ax = x + w - 18 - 2 * 52;
        snprintf(n, sizeof n, "sobe-%s", B_ID[b]); zn(ax - 2, cyy - 22, 52, 44, Z_ED + E_SOBE + k, n);
        snprintf(n, sizeof n, "desce-%s", B_ID[b]); zn(ax + 52, cyy - 22, 52, 44, Z_ED + E_DESCE + k, n);
        if (b == B_RELOGIO && W >= 460) { int rx = ax - 8 - 3 * 42; for (int t = 0; t < 3; t++) { snprintf(n, sizeof n, "relogio-%c", "PMG"[t]); zn(rx + t * 42, cyy - 22, 40, 44, Z_ED + E_REL + t, n); } }
        if (b == B_WIDGETS && W >= 600) { int rx = ax - 8 - NW * 44; for (int t = 0; t < NW; t++) { snprintf(n, sizeof n, "widget-%s", W_ID[t]); zn(rx + t * 44, cyy - 22, 44, 44, Z_ED + E_WID + t, n); } }
    }
    int cyy = ed_y0 + NB * ed_lh + ed_lh / 2;
    for (int i = 0; i < NCOR; i++) { char n[48]; snprintf(n, sizeof n, "cor-%s", COR_ID[i]); zn(x + 116 + i * 50, cyy - 22, 48, 44, Z_ED + E_COR + i, n); }
    cyy += ed_lh;
    for (int i = 0; i < 3; i++) { char n[48]; snprintf(n, sizeof n, "fundo-%s", FUNDO_ID[i]); zn(x + 120 + i * 104, cyy - 22, 96, 44, Z_ED + E_FUNDO + i, n); }
}

/* ------------------------------------------------------------------ barra */
static int bar_zona_menu(void) { return 64; }
static int bz_x0[EB_N], bz_x1[EB_N];   /* 0.5: zona de toque de cada item desenhado (x1 = 0: não está na barra) */
static EstBarra bar;   /* F3: itens da barra (barra_esq/centro/dir@sobmedida); 0.5: na ordem e na zona gravadas */
static int bar_txt(int k, char *t, size_t n) {   /* largura do item agora (0 = não aparece) e o texto dele */
    time_t tt = time(NULL); struct tm a; localtime_r(&tt, &a); t[0] = 0;
    switch (k) {
    case EB_RELOGIO: strftime(t, n, "%H:%M", &a); return larg_txt(F_MB, t);
    case EB_DATA: { if (W < 600 || (cf.on[B_RELOGIO] && modo == M_INICIO)) return 0;
        static const char *DA[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
        snprintf(t, n, "%s, %d", _(DA[a.tm_wday]), a.tm_mday); int w = larg_txt(F_M, t); return w > 160 ? 160 : w; }
    case EB_TECLADO: return 52;
    case EB_BATERIA: if (D.bat < 0) return 0; snprintf(t, n, "%d%%", D.bat); return 32 + larg_txt(F_MB, t);
    case EB_WIFI: return 24;
    default: return 0;   /* o resto a Sob Medida não mostra (o menu é fixo na ponta) */
    }
}
static void bar_item(int k, int x, const char *t) {
    switch (k) {
    case EB_RELOGIO: texto(F_MB, t, x, 26, 0, 0, 0xffffff, 255); break;
    case EB_DATA: texto(F_M, t, x, 26, 0, 160, 0xb9d0e8, 255); break;
    case EB_TECLADO: rret(x, 5, 52, BAR - 10, 9, tecl ? C.ok : mistura(C.barra, 0xffffff, 40), 255); ico_teclado(x + 10, 10, 32, 20, 0xffffff); break;
    case EB_BATERIA: ico_bateria(x, 13, 24, 13, D.bat, D.carr, 0xffffff); texto(F_MB, t, x + 32, 26, 0, 0, 0xffffff, 255); break;
    case EB_WIFI: ico_wifi(x + 12, 19, 24, D.wifi, 0xffffff); break;
    }
}
static int bar_toca(int k, int x0, int x1) { return bz_x1[k] > bz_x0[k] && x0 >= bz_x0[k] && x0 < bz_x1[k] && x1 >= bz_x0[k] && x1 < bz_x1[k]; }
static void desenha_barra(void) {
    ret(0, 0, W, BAR, C.barra, 255);
    rret(6, 5, 52, BAR - 10, 9, C.destaque, 255); ico_grade(21, 10, 24, 0xffffff);
    char t[EB_N][48]; int w[EB_N], n[3], tot[3]; const int G = 12, X0 = 70, XD = W - 6;
    for (int k = 0; k < EB_N; k++) { w[k] = bar.tem[k] ? bar_txt(k, t[k], sizeof t[k]) : 0; bz_x0[k] = bz_x1[k] = 0; }
    for (int z = 0; z < 3; z++) n[z] = bar.nzona[z];
    for (int volta = 0; volta < 40; volta++) {   /* o que não couber sai do fim da zona (o centro primeiro) */
        for (int z = 0; z < 3; z++) { tot[z] = 0; int vis = 0;
            for (int i = 0; i < n[z]; i++) { int k = bar.zona[z][z == 2 ? bar.nzona[2] - n[2] + i : i]; if (w[k] > 0) { tot[z] += w[k] + (vis ? G : 0); vis++; } } }
        int e1 = X0 + tot[0], c0 = (W - tot[1]) / 2, c1 = c0 + tot[1], d0 = XD - tot[2];
        if (tot[1] > 0 ? (e1 + G <= c0 && c1 + G <= d0) : (e1 + G <= d0)) break;
        if (n[1] > 0 && tot[1] > 0 && (e1 + G > c0 || c1 + G > d0)) n[1]--; else if (n[2] > 0 && n[2] >= n[0]) n[2]--; else if (n[0] > 0) n[0]--; else break;
    }
    int ini_dir = XD - tot[2];
    for (int z = 0; z < 3; z++) {
        int x = z == 0 ? X0 : z == 1 ? (W - tot[1]) / 2 : ini_dir;
        for (int i = 0; i < n[z]; i++) {
            int k = bar.zona[z][z == 2 ? bar.nzona[2] - n[2] + i : i]; if (w[k] <= 0) continue;
            bar_item(k, x, t[k]);
            int a0 = x - G / 2, a1 = x + w[k] + G / 2; if (a1 - a0 < 44) { int m = (a0 + a1) / 2; a0 = m - 22; a1 = m + 22; }
            if (a0 < 64) a0 = 64;
            if (a1 > W) a1 = W;
            bz_x0[k] = a0; bz_x1[k] = a1; x += w[k] + G;
        }
    }
    for (int i = 0; i < EB_N; i++) for (int j = 0; j < EB_N; j++)   /* zonas vizinhas não se sobrepõem: corta no meio */
        if (i != j && bz_x1[i] > bz_x0[i] && bz_x1[j] > bz_x0[j] && bz_x0[i] < bz_x0[j] && bz_x1[i] > bz_x0[j]) { int m = (bz_x1[i] + bz_x0[j]) / 2; bz_x1[i] = m; bz_x0[j] = m; }
    if (vol_osd >= 0 && agora() < vol_ate) { char v[24]; snprintf(v, sizeof v, "Vol %d%%", vol_osd); texto(F_MB, v, ini_dir - G, 26, 2, 0, 0xffe08a, 255); }
}

/* ------------------------------------------------------------------ cortina (F3: cortina.h; ícones A8 do cortina.bin) */
static struct { int brilho, volume, bmax; } K = {-1, -1, -1};   /* (o volume da barra/OSD continua aqui) */
static unsigned char *ctmap; static size_t ctmap_n; static int ct_n_ico;
static int ct_cache_ok(void) {
    if (!ctmap || ctmap_n < sizeof(sm_ctcab)) return 0;
    sm_ctcab *c = (sm_ctcab *)ctmap; struct stat st; int64_t mt = stat(sm_apps_dir(), &st) == 0 ? (int64_t)st.st_mtime : 0;
    return !memcmp(c->magia, SM_CT_MAGIA, 8) && c->tam == SM_CTI && c->mtime == mt && ctmap_n >= sizeof(sm_ctcab) + (size_t)c->n * (sizeof(sm_ctent) + SM_CTI * SM_CTI);
}
static void ct_carrega_icones(int forca) {
    if (ctmap && !forca && ct_cache_ok()) return;
    if (ctmap) { munmap(ctmap, ctmap_n); ctmap = NULL; }
    char arq[400]; snprintf(arq, sizeof arq, "%s/cortina.bin", cache_dir);
    for (int t = 0; t < 2; t++) {
        ctmap = mapeia(arq, &ctmap_n); if (ct_cache_ok()) break;
        if (ctmap) { munmap(ctmap, ctmap_n); ctmap = NULL; }
        if (t == 0) roda_prep("cortina", NULL, NULL, NULL);
    }
    ct_n_ico = ctmap ? ((sm_ctcab *)ctmap)->n : 0;
}
/* ícone A8 (SM_CTI) centrado em (cx,cy), na cor c */
static void ct_ico(const char *id, int cx, int cy, uint32_t c, int a) {
    if (!ctmap) return;
    sm_ctent *e = (sm_ctent *)(ctmap + sizeof(sm_ctcab)); int k = -1;
    for (int i = 0; i < ct_n_ico; i++) if (!strcmp(e[i].id, id)) { k = i; break; }
    if (k < 0) return;
    const unsigned char *src = ctmap + e[k].off; int x = cx - SM_CTI / 2, y = cy - SM_CTI / 2;
    int x0 = x, y0 = y, x1 = x + SM_CTI, y1 = y + SM_CTI; if (!corta(&x0, &y0, &x1, &y1)) return;
    for (int j = y0; j < y1; j++) { uint32_t *l = lin(j); const unsigned char *r = src + (j - y) * SM_CTI;
        for (int i = x0; i < x1; i++) { int al = r[i - x] * a / 255; if (al) px(l + i, c, al); } }
}
static void ct_ico_b(const CtBotao *b, int cx, int cy, uint32_t c, int a) {
    char id[60]; if (b->sis < 0) snprintf(id, sizeof id, "app:%s", b->id); else snprintf(id, sizeof id, "%s", b->id);
    ct_ico(id, cx, cy, c, a);
}
static void cort_prepara(void) { ct_carrega("sobmedida"); ct_estado(); ct_layout(W, H - BAR); }
static int cort_altura(void) { if (ct.H <= 0) cort_prepara(); return ct.H; }
static int cort_ap = CT_Z_NADA;
static void desenha_cortina(void) {
    ret(S.cx0, S.cy0, S.cx1 - S.cx0, S.cy1 - S.cy0, C.barra, 255);
    uint32_t bra = 0xffffff, cl = mistura(C.barra, 0xffffff, 36);
    time_t t = time(NULL); struct tm a; localtime_r(&t, &a); char hs[16], ds[64]; strftime(hs, sizeof hs, "%H:%M", &a);
    static const char *DA[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
    static const char *ME[] = {N_("jan"), N_("fev"), N_("mar"), N_("abr"), N_("mai"), N_("jun"), N_("jul"), N_("ago"), N_("set"), N_("out"), N_("nov"), N_("dez")};
    snprintf(ds, sizeof ds, "%s, %d %s", _(DA[a.tm_wday]), a.tm_mday, _(ME[a.tm_mon]));
    int hx = 14 + texto(F_G, hs, 14, 32, 0, 0, bra, 255); texto(F_P, ds, hx + 10, 31, 0, ct.ed_x - 120 - hx, 0xc9d6e4, 255);
    if (ct.bateria >= 0) { char b[16]; snprintf(b, sizeof b, "%d%%", ct.bateria); int bx = ct.ed_x - 70; int w = texto(F_MB, b, bx, 30, 0, 0, bra, 255);
        rret(bx + w + 6, 19, 20, 12, 2, bra, 255); rret(bx + w + 8, 21, 16, 8, 1, C.barra, 255);
        ret(bx + w + 26, 22, 3, 6, bra, 255); ret(bx + w + 9, 22, 14 * ct.bateria / 100, 6, ct.carregando ? 0x7ee081 : ct.bateria < 20 ? 0xff6b6b : bra, 255); }
    for (int k = 0; k < 2; k++) { int x = k ? ct.at_x : ct.ed_x, zz = k ? CT_Z_AJUSTES : CT_Z_EDITAR;
        disco(x + 22, 24, 20, bra, cort_ap == zz ? 76 : 36); ct_ico(k ? "ajustes" : "editar", x + 22, 24, bra, 255); }
    for (int i = 0; i < ct.n; i++) {
        CtBotao *b = &ct.b[i]; int on = b->on, ap = cort_ap == i, al = on == -2 ? 115 : 255;
        if (b->largo) {
            int x = b->x + 4, y = b->y + 6, w = b->w - 8, h = b->h - 14;
            if (on == 1) rret(x, y, w, h, 14, C.destaque, 255); else rret(x, y, w, h, 14, bra, ap ? 66 : 36);
            ct_ico_b(b, x + 26, y + h / 2, bra, al);
            texto(F_MB, CT_TR(b->nome), x + 48, y + h / 2 - 3, 0, w - 80, bra, al);
            texto(F_P, b->sub, x + 48, y + h / 2 + 15, 0, w - 80, bra, al * 85 / 100);
            linha(x + w - 20, y + h / 2 - 7, x + w - 13, y + h / 2, 2.2, bra, 190); linha(x + w - 13, y + h / 2, x + w - 20, y + h / 2 + 7, 2.2, bra, 190);
        } else {
            if (on == 1) disco(b->cx, b->cy, b->r, C.destaque, 255); else disco(b->cx, b->cy, b->r, bra, ap ? 72 : on == -2 ? 18 : 36);
            ct_ico_b(b, b->cx, b->cy, bra, al);
            if (b->sis >= 0 && !strcmp(CT_SIS[b->sis].id, "avisos") && ct.avisos > 0) { char n[8]; snprintf(n, sizeof n, "%d", ct.avisos > 99 ? 99 : ct.avisos);
                int ax = b->cx + b->r * 72 / 100, ay = b->cy - b->r * 72 / 100; disco(ax, ay, 10, 0xd64545, 255); texto(F_P, n, ax, ay + 5, 1, 18, bra, 255); }
            texto(F_P, CT_TR(b->nome), b->cx, b->y + b->h - 6, 1, b->w - 6, bra, al);
        }
    }
    (void)cl;
    for (int k = 0; k < 2; k++) {
        if (!(k ? ct.volume_on : ct.brilho_on)) continue;
        int y = ct.sl_y[k], x0 = ct.sl_x0, x1 = ct.sl_x1, v = k ? ct.volume : ct.brilho; if (v < 0) v = 0;
        rret(x0, y, x1 - x0, 44, 22, bra, 41); int fw = 44 + (x1 - x0 - 44) * v / 100; rret(x0, y, fw, 44, 22, C.destaque, 255);
        disco(x0 + fw - 22, y + 22, 15, bra, 255);
        ct_ico(k ? (ct.volume == 0 ? "mudo" : "volume") : "brilho", x0 + 22, y + 22, bra, 255);
        char n[16]; snprintf(n, sizeof n, "%d%%", v); texto(F_MB, n, W - 40, y + 28, 1, 66, bra, 255);
    }
    if (ct.prog_y >= 0) texto(F_P, CT_TR("PROGRAMAS"), 16, ct.prog_y + 16, 0, W - 32, 0xc9d6e4, 255);
    rret(W / 2 - 30, ct.H - 12, 60, 6, 3, bra, 128);
}

/* ================================================================== redesenho */
static void layout(void) { layout_inicio(); filtra_menu(); layout_menu(); }
static void desenha_area_trabalho(void) { if (modo == M_MENU) desenha_menu(); else if (modo == M_EDITOR) desenha_editor(); else desenha_inicio(); }
static void zonas(void) { if (modo == M_MENU) zonas_menu(); else if (modo == M_EDITOR) zonas_editor(); else zonas_inicio(); }
static void publica_estado(void);
static void redesenha(int y0, int y1) { zonas(); pinta(win, W, y0 < 0 ? 0 : y0, y1 > H ? H : y1, desenha_area_trabalho); xcb_flush(xc); }
static void redesenha_tudo(void) { redesenha(0, H); publica_estado(); }
static const char *estado_arq(void);
static void redesenha_barra(void) { pinta(barw, W, 0, BAR, desenha_barra); xcb_flush(xc); if (estado_arq()) publica_estado(); }   /* 0.2: zonas hora/data da barra */
static void redesenha_cortina(void) { if (cortina) { pinta(corw, W, 0, cort_h, desenha_cortina); xcb_flush(xc); } }
static void redesenha_rc(Rc r) { redesenha(r.y - 4, r.y + r.h + 6); }

/* ================================================================== estado (testes) */
static const char *estado_arq(void) {
    const char *a = getenv("SOBMEDIDA_ESTADO");
    if (a && *a) return a;
    return access("/tmp/interface-teste.on", F_OK) == 0 || access("/tmp/sobmedida-teste.on", F_OK) == 0 ? "/tmp/sobmedida-estado" : NULL;
}
static void publica_estado(void) {
    const char *arq = estado_arq(); if (!arq) return;
    char tmp[300]; snprintf(tmp, sizeof tmp, "%s.novo", arq); FILE *f = fopen(tmp, "w"); if (!f) return;
    static const char *MN[] = {"inicio", "menu", "editor"};
    fprintf(f, "versao=%s\nW=%d\nH=%d\nbarra=%d\nmodo=%s\ncortina=%d\nconf=%s\nblocos=", VERSAO, W, H, BAR, MN[modo], cortina, cf_estado);
    for (int k = 0; k < NB; k++) fprintf(f, "%s%s:%d", k ? "," : "", B_ID[cf.ord[k]], cf.on[cf.ord[k]]);
    fprintf(f, "\nrelogio=%c\ncor=%s\nfundo=%s\nfoto=%d\napps=%d\nmenu_apps=%d\ncategoria=%s\nscroll=%d\npopup=%d\n", "PMG"[cf.relogio], COR_ID[cf.cor], FUNDO_ID[cf.fundo],
            com_foto(), napps, nlm, cat_sel < 0 ? "Todos" : cats[cat_sel], g_scroll, pop);
    fprintf(f, "pronto_ms=%.0f\nprep_ms=%.0f\nanim_fps=%.1f\nanimacoes=%d\ntoques=%d\nultimo_app=%s\ngesto_menu=%d\ngesto_alternador=%d\ngesto_cortina=%d\nfonte=%d\nicones=%d\n",
            pronto_ms, prep_ms, anim_fps, n_anim, toques, ultimo_app, g_menu, g_alt, g_cort, fmap ? f_escala : 0, i_n);
    fprintf(f, "busca=%s\nbusca_foco=%d\nteclado=%d\ndois_toques=%d\nmarcado=%s\n", g_busca, busca_foco, tecl, est_dois_toques(),
            g_marca.item >= 0 && g_marca.item < napps ? apps[g_marca.item].base : "");
    fprintf(f, "barra_itens=");   /* F3: itens da barra que aparecem (barra_*@sobmedida) */
    for (int i = 0, p = 0; i < EB_N; i++) if (bar.tem[i]) { fprintf(f, "%s%s", p ? "," : "", EB_ID[i]); p = 1; }
    fprintf(f, "\ndock=");
    for (int i = 0; i < cf.ndock; i++) fprintf(f, "%s%s", i ? "," : "", cf.dock[i]);
    fprintf(f, "\natalhos=");
    for (int i = 0; i < cf.nat; i++) fprintf(f, "%s%s", i ? "," : "", cf.atalhos[i]);
    fprintf(f, "\ndock_sem_app=");   /* itens da dock sem .desktop (não abririam nada) */
    for (int i = 0, p = 0; i < cf.ndock; i++) if (!app_de(cf.dock[i])) { fprintf(f, "%s%s", p ? "," : "", cf.dock[i]); p = 1; }
    fprintf(f, "\ndock_pop=%s", dpop >= 0 && dpop < cf.ndock ? cf.dock[dpop] : "");   /* 0.4 */
    fprintf(f, "\npop_app=%s\npop_loja=%s\npop_desinst=%d\ncortina_icones=%d\n", pop >= 0 && pop < nlm ? apps[lista_menu[pop]].base : "", pop_loja, pop_desinst, ct_n_ico);
    fprintf(f, "zona=menu 0 0 64 %d\nzona=cortina 120 0 %d %d\n", BAR, W - 300 > 60 ? W - 300 : 60, BAR);
    if (bz_x1[EB_TECLADO] > bz_x0[EB_TECLADO]) fprintf(f, "zona=teclado %d 0 %d %d\n", bz_x0[EB_TECLADO], bz_x1[EB_TECLADO] - bz_x0[EB_TECLADO], BAR);
    if (bz_x1[EB_RELOGIO] > bz_x0[EB_RELOGIO]) fprintf(f, "zona=hora %d 0 %d %d\n", bz_x0[EB_RELOGIO], bz_x1[EB_RELOGIO] - bz_x0[EB_RELOGIO], BAR);
    if (bz_x1[EB_DATA] > bz_x0[EB_DATA]) fprintf(f, "zona=data %d 0 %d %d\n", bz_x0[EB_DATA], bz_x1[EB_DATA] - bz_x0[EB_DATA], BAR);
    fprintf(f, "barra_ordem=");   /* 0.5: a ordem gravada, zonas separadas por | */
    for (int z = 0; z < 3; z++) { for (int k = 0; k < bar.nzona[z]; k++) fprintf(f, "%s%s", k ? "," : "", EB_ID[bar.zona[z][k]]); fprintf(f, z < 2 ? "|" : "\n"); }
    for (int k = 0; k < EB_N; k++) if (bz_x1[k] > bz_x0[k]) fprintf(f, "barra_x %s %d %d\n", EB_ID[k], bz_x0[k], bz_x1[k]);
    if (cortina) { fprintf(f, "cort_h=%d\n", cort_h); ct_publica(f, BAR); }
    for (int k = 0; k < NB; k++) { int b = cf.ord[k]; if (cf.on[b] && bl[b].h) fprintf(f, "bloco=%s %d %d %d %d\n", B_ID[b], bl[b].x, bl[b].y, bl[b].w, bl[b].h); }
    for (int i = 0; i < nz; i++) {
        Zona *z = &zs[i];
        const char *pre = (z->id >= Z_APP_DOCK && z->id < Z_MAPP) ? "app" : (z->id >= Z_MAPP && z->id < Z_CAT) ? "mapp" : (z->id >= Z_CAT && z->id < Z_WID) ? "cat" : "z";
        fprintf(f, "%s=%s %d %d %d %d\n", pre, z->nome, z->r.x, z->r.y, z->r.w, z->r.h);
    }
    fclose(f); rename(tmp, arq);
}

/* ================================================================== ações */
static void abre_app(App *a, const char *base);
static void anima_menu(int abrir, int y_ini);
static void abre_cortina(void);
static void fecha_cortina(void);
static void entra_modo(int m) { modo = m; aperto = -1; pop = -1; if (m == M_MENU) { filtra_menu(); layout_menu(); } redesenha_tudo(); redesenha_barra(); }
static void executa(const char *cmd) { est_executa(cmd); }
/* ---- busca da gaveta (0.2) ---- */
static void solta_pixmaps(void);
static void busca_sai(void) {   /* gaveta fechando / app abrindo: limpa e devolve o teclado */
    if (busca_foco) executa("teclado esconder");
    busca_foco = 0; g_busca[0] = 0; t_foco = 0;
}
static void busca_foca(void) {   /* toque no campo: foco do X nesta janela + teclado (o "teclado mostrar" devolve o foco à
                                    janela ativa em 0,5 s; aqui ele é retomado em 0,8 s: t_foco) */
    busca_foco = 1; xcb_set_input_focus(xc, XCB_INPUT_FOCUS_POINTER_ROOT, win, XCB_CURRENT_TIME);
    executa("teclado mostrar");   /* também no teste (seco): o teclado de verdade é parte do que se mede */
    t_foco = agora() + 0.8; layout_menu(); redesenha_tudo();
}
static void busca_muda(void) { solta_pixmaps(); g_scroll = 0; filtra_menu(); layout_menu(); redesenha_tudo(); }
/* tecla com a busca em foco: keysym → UTF-8 (Latin-1 e Unicode 0x01xxxxxx), ⌫, Enter (fecha o teclado, mantém o filtro), Esc (limpa) */
static void busca_tecla(uint32_t ks) {
    size_t l = strlen(g_busca);
    if (ks == 0xff08) { while (l && (g_busca[l - 1] & 0xC0) == 0x80) l--; if (l) g_busca[l - 1] = 0; busca_muda(); return; }
    if (ks == 0xff1b) { busca_sai(); busca_muda(); return; }
    if (ks == 0xff0d || ks == 0xff8d) { executa("teclado esconder"); busca_foco = 0; layout_menu(); redesenha_tudo(); return; }
    uint32_t cp = (ks >= 0x20 && ks <= 0x7e) || (ks >= 0xa0 && ks <= 0xff) ? ks : (ks & 0xff000000) == 0x01000000 ? ks & 0xffffff : 0;
    if (!cp) return;
    char u[5]; int n = cp < 0x80 ? (u[0] = cp, 1) : cp < 0x800 ? (u[0] = 0xC0 | cp >> 6, u[1] = 0x80 | (cp & 63), 2) :
              (u[0] = 0xE0 | cp >> 12, u[1] = 0x80 | ((cp >> 6) & 63), u[2] = 0x80 | (cp & 63), 3);
    if (l + n >= sizeof g_busca) return;
    memcpy(g_busca + l, u, n); g_busca[l + n] = 0; busca_muda();
}
static void abre_app(App *a, const char *base) {
    toques++;
    if (a && (!strcmp(a->base, "apps") || !strncmp(a->cmd, "menu-iniciar", 12))) { anima_menu(1, H); return; }
    snprintf(ultimo_app, sizeof ultimo_app, "%s", a ? a->base : base);
    if (seco || access("/tmp/sobmedida-seco", F_OK) == 0) { publica_estado(); return; }
    if (a) executa(a->cmd);
}
static void acao_widget(int w) {
    toques++; snprintf(ultimo_app, sizeof ultimo_app, "widget-%s", W_ID[w]);
    if (access("/tmp/sobmedida-seco", F_OK) == 0) { publica_estado(); return; }
    if (w == W_WIFI) executa("configuracoes wifi");
    else if (w == W_ALARME && tem_cmd("relogio")) executa("relogio");
    else if (w == W_MEMORIA && tem_cmd("monitor")) executa("monitor");
    else executa("configuracoes");
}
/* hora → Relógio, data → Calendário (0.2, Alan 23/12: em todas as interfaces); com só um dos dois, ele vale para os dois */
static void abre_hora_data(int data) {
    int rel = tem_cmd("relogio"), cal = tem_cmd("calendario");
    const char *c = data ? (cal ? "calendario" : rel ? "relogio" : "calendario") : (rel ? "relogio" : cal ? "calendario" : "relogio");
    toques++; snprintf(ultimo_app, sizeof ultimo_app, "%s", c);
    if (access("/tmp/sobmedida-seco", F_OK) != 0 && !seco && (rel || cal)) executa(c);
    publica_estado();
}
static void volume_tecla(int mais) {
    FILE *f = popen(mais ? "VOLUME_SEM_AVISO=1 volume +5 2>/dev/null" : "VOLUME_SEM_AVISO=1 volume -5 2>/dev/null", "r");
    int v = -1; if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; pclose(f); }
    if (v >= 0) { vol_osd = v; K.volume = v; } vol_ate = agora() + 3; redesenha_barra(); redesenha_cortina();
}

/* ------------------------------------------------------------------ animações (F6): CopyArea de pixmaps no X */
static xcb_pixmap_t pm_home, pm_menu;
static void cria_pixmaps(void) {
    if (!pm_home) { pm_home = xcb_generate_id(xc); xcb_create_pixmap(xc, depth, pm_home, win, W, H); }
    if (!pm_menu) { pm_menu = xcb_generate_id(xc); xcb_create_pixmap(xc, depth, pm_menu, win, W, H); }
    int m0 = modo; Zona zsalvo[1]; (void)zsalvo;
    modo = M_INICIO; zonas_inicio(); pinta(pm_home, W, 0, H, desenha_inicio);
    modo = M_MENU; filtra_menu(); layout_menu(); zonas_menu(); pinta(pm_menu, W, 0, H, desenha_menu);
    modo = m0;
}
static void solta_pixmaps(void) { if (pm_home) xcb_free_pixmap(xc, pm_home); if (pm_menu) xcb_free_pixmap(xc, pm_menu); pm_home = pm_menu = 0; }
/* quadro da gaveta com o topo em y (BAR = aberta, H = fechada) */
static void quadro_menu(int y, int y_ant) {
    if (y < BAR) y = BAR;
    if (y > H) y = H;
    if (y > y_ant) xcb_copy_area(xc, pm_home, win, gc, 0, y_ant, 0, y_ant, W, y - y_ant);   /* descobriu a tela inicial */
    if (y < H) xcb_copy_area(xc, pm_menu, win, gc, 0, BAR, 0, y, W, H - y);
}
static double ease(double t) { return 1 - pow(1 - t, 3); }
/* F3: aba de abertura da gaveta (menu_aba@sobmedida → menu_aba, a mesma chave do Menu 3.1): uma categoria abre nela; o resto, Todos */
static int menu_aba_cat(void) {
    const char *a = conf_le_itf("menu_aba", "todos"); char d[64], c[64];
    if (!strncmp(a, "cat:", 4)) a += 4;
    tu_dobra(a, d, sizeof d);
    for (int i = 0; i < ncats; i++) { tu_dobra(cats[i], c, sizeof c); if (!strcmp(c, d)) return i; }
    return -1;
}
static void anima_menu(int abrir, int y_ini) {
    if (abrir && modo != M_MENU) { mostra_area(); cat_sel = menu_aba_cat(); g_scroll = 0; c_scroll = 0; }
    if (!pm_home || !pm_menu) cria_pixmaps();
    double dur = 0.22, t0 = agora(); int y_ant = y_ini, alvo = abrir ? BAR : H, quadros = 0;
    for (;;) {
        double t = (agora() - t0) / dur; if (t > 1) t = 1;
        int y = (int)(y_ini + (alvo - y_ini) * ease(t));
        quadro_menu(y, y_ant); y_ant = y; sincroniza(); quadros++;
        if (t >= 1) break;
        usleep(4000);
    }
    double el = agora() - t0; if (el > 0.02 && quadros > 2) { anim_fps = quadros / el; n_anim++; }
    solta_pixmaps();
    modo = abrir ? M_MENU : M_INICIO; aperto = -1; pop = -1;
    if (!abrir && (g_busca[0] || busca_foco)) { busca_sai(); filtra_menu(); }   /* 0.2: reabre sem busca */
    if (abrir) { g_menu++; filtra_menu(); layout_menu(); }
    redesenha_tudo(); redesenha_barra();
}
static void abre_cortina(void) {
    if (cortina || !ct_ligada()) return;
    cortina = 1; ct_carrega_icones(0); le_dados(); tecl = teclado_aberto(); cort_prepara(); cort_h = ct.H; aperto = -1; cort_ap = CT_Z_NADA;
    uint32_t v[4] = {0, (uint32_t)(BAR - cort_h), (uint32_t)W, (uint32_t)cort_h};
    xcb_configure_window(xc, corw, XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, v);
    xcb_map_window(xc, corw); uint32_t topo = XCB_STACK_MODE_ABOVE; xcb_configure_window(xc, corw, XCB_CONFIG_WINDOW_STACK_MODE, &topo);
    pinta(corw, W, 0, cort_h, desenha_cortina);
    double dur = 0.18, t0 = agora(); int q = 0;
    for (;;) { double t = (agora() - t0) / dur; if (t > 1) t = 1; int32_t y = (int32_t)(BAR - cort_h + cort_h * ease(t));
        xcb_configure_window(xc, corw, XCB_CONFIG_WINDOW_Y, &y); sincroniza(); q++; if (t >= 1) break; usleep(4000); }
    double el = agora() - t0; if (el > 0.02 && q > 2) { anim_fps = q / el; n_anim++; }
    xcb_grab_pointer(xc, 1, corw, XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_BUTTON_MOTION,
                     XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC, XCB_NONE, XCB_NONE, XCB_CURRENT_TIME);
    g_cort++; publica_estado(); xcb_flush(xc);
}
static void fecha_cortina(void) {
    if (!cortina) return;
    xcb_ungrab_pointer(xc, XCB_CURRENT_TIME);
    double dur = 0.14, t0 = agora();
    for (;;) { double t = (agora() - t0) / dur; if (t > 1) t = 1; int32_t y = (int32_t)(BAR - cort_h * ease(t));
        xcb_configure_window(xc, corw, XCB_CONFIG_WINDOW_Y, &y); sincroniza(); if (t >= 1) break; usleep(4000); }
    xcb_unmap_window(xc, corw); cortina = 0; aperto = -1; xcb_flush(xc); publica_estado();
}
static void acao_tile(int z, int longo) {
    int r = ct_toque(z, longo);
    if (z >= 0 && z < ct.n && ct.b[z].sis >= 0 && (r & CT_R_CASCA)) {
        const char *id = CT_SIS[ct.b[z].sis].id;
        if (!strcmp(id, "personalizar")) { fecha_cortina(); if (modo == M_MENU) entra_modo(M_INICIO); mostra_area(); cf_ed = cf; entra_modo(M_EDITOR); return; }
        if (!strcmp(id, "teclado")) { usleep(400000); tecl = teclado_aberto(); ct_estado(); redesenha_barra(); }
        if (!strcmp(id, "escuro")) { usleep(300000); tema(); redesenha_barra(); redesenha_tudo(); }
    }
    if (r & CT_R_FECHA) { fecha_cortina(); return; }
    if (r & CT_R_REDESENHA) redesenha_cortina();
}
static void slider(int k, int x, int final) { ct_slider(k, x, final); if (k == 1) K.volume = ct.volume; redesenha_cortina(); }

/* ------------------------------------------------------------------ editor: ações */
static void ed_acao(int id) {
    if (id == E_SALVAR) { cf = cf_ed; sm_conf_grava(&cf); snprintf(cf_estado, sizeof cf_estado, "ok"); tema(); carrega_fundo(); layout(); entra_modo(M_INICIO); return; }
    if (id == E_CANCELAR) { entra_modo(M_INICIO); return; }
    if (id == E_PADRAO) { conf_padrao(&cf_ed); }
    else if (id >= E_WID && id < E_WID + NW) cf_ed.wid[id - E_WID] = !cf_ed.wid[id - E_WID];
    else if (id >= E_FUNDO && id < E_FUNDO + 3) cf_ed.fundo = id - E_FUNDO;
    else if (id >= E_COR && id < E_COR + NCOR) cf_ed.cor = id - E_COR;
    else if (id >= E_REL && id < E_REL + 3) cf_ed.relogio = id - E_REL;
    else if (id >= E_DESCE && id < E_DESCE + NB) { int k = id - E_DESCE; if (k < NB - 1) { int t = cf_ed.ord[k]; cf_ed.ord[k] = cf_ed.ord[k + 1]; cf_ed.ord[k + 1] = t; } }
    else if (id >= E_SOBE && id < E_SOBE + NB) { int k = id - E_SOBE; if (k > 0) { int t = cf_ed.ord[k]; cf_ed.ord[k] = cf_ed.ord[k - 1]; cf_ed.ord[k - 1] = t; } }
    else if (id >= E_LIGA && id < E_LIGA + NB) { int b = cf_ed.ord[id - E_LIGA]; cf_ed.on[b] = !cf_ed.on[b]; }
    redesenha_tudo();
}
static void pop_abre(int i) {   /* segurar um app da gaveta: abre as opções */
    pop = i; pop_desinst = 0; pop_loja[0] = 0;
    if (pop >= 0 && pop < nlm) sm_loja_id(apps[lista_menu[pop]].base, pop_loja, sizeof pop_loja);
}
/* teste (seco): Ver na Loja e Desinstalar só anotam (ultimo_app=<comando>), nunca removem nada de verdade */
/* 25/12: com a trava /tmp/tablet-teste.lock presa (teste automático), Desinstalar não roda de verdade: só anota */
static int teste_trava_presa(void) {
    int fd = open("/tmp/tablet-teste.lock", O_RDONLY | O_CLOEXEC), preso = 0;
    if (fd >= 0) { preso = flock(fd, LOCK_SH | LOCK_NB) < 0; close(fd); }
    if (preso) { FILE *f = fopen("/tmp/desinstalar-teste.log", "a"); if (f) { fputs("lojactl remover recusado: teste em andamento\n", f); fclose(f); } }
    return preso;
}
static void executa_ou_anota(const char *c) {
    toques++; snprintf(ultimo_app, sizeof ultimo_app, "%s", c);
    if (seco || access("/tmp/sobmedida-seco", F_OK) == 0) { publica_estado(); return; }
    executa(c);
}
static void pop_acao(int i) {
    if (pop < 0 || pop >= nlm) return;
    App *a = &apps[lista_menu[pop]]; char c[160];
    if (i == 0) {   /* F3: a dock é a mesma lista das Configurações → Tela inicial (dock@sobmedida) */
        if (conf_le_itf("dock", NULL)) { if (pop_marcado(a, 0) || cf.ndock < 6) { setenv("EST_SEM_AVISO_CASCA", "1", 1); est_dock_alterna(a->base); sm_dock_conf(&cf); } }
        else { int k = -1; for (int j = 0; j < cf.ndock; j++) if (!strcmp(cf.dock[j], a->base)) k = j;
            if (k >= 0) { for (int j = k; j < cf.ndock - 1; j++) memcpy(cf.dock[j], cf.dock[j + 1], 48); cf.ndock--; }
            else if (cf.ndock < 6) snprintf(cf.dock[cf.ndock++], 48, "%s", a->base); }
        cf.on[B_DOCK] = cf.ndock > 0 || cf.on[B_DOCK]; }
    else if (i == 1) { int k = -1; for (int j = 0; j < cf.nat; j++) if (!strcmp(cf.atalhos[j], a->base)) k = j;
        if (k >= 0) { for (int j = k; j < cf.nat - 1; j++) memcpy(cf.atalhos[j], cf.atalhos[j + 1], 48); cf.nat--; }
        else if (cf.nat < 12) { snprintf(cf.atalhos[cf.nat++], 48, "%s", a->base); cf.on[B_ATALHOS] = 1; } }
    else if (i == 2) {   /* favoritos= (o mesmo do menu) */
        char velho[1100], novo[1100] = ""; int tinha = 0; snprintf(velho, sizeof velho, "%s", conf_le("favoritos", ""));
        for (char *sv = NULL, *t = strtok_r(velho, ",", &sv); t; t = strtok_r(NULL, ",", &sv)) { if (!strcmp(t, a->base)) { tinha = 1; continue; } size_t k = strlen(novo); snprintf(novo + k, sizeof novo - k, "%s%s", k ? "," : "", t); }
        if (!tinha) { size_t k = strlen(novo); snprintf(novo + k, sizeof novo - k, "%s%s", k ? "," : "", a->base); }
        conf_grava("favoritos", novo);
    }
    else if (i == 3 && pop_loja[0]) { snprintf(c, sizeof c, "loja --app %s", pop_loja); pop = -1; redesenha_tudo(); executa_ou_anota(c); return; }
    else if (i == 4 && pop_loja[0]) {
        if (!pop_desinst) { pop_desinst = 1; redesenha_tudo(); return; }   /* 2º toque confirma */
        snprintf(c, sizeof c, "lojactl remover %s", pop_loja); if (!teste_trava_presa()) executa_ou_anota(c); else { toques++; snprintf(ultimo_app, sizeof ultimo_app, "%s", c); publica_estado(); }   /* trava presa: só anota (o S38 confere o comando) */
    }
    if (i <= 1) { sm_conf_grava(&cf); snprintf(cf_estado, sizeof cf_estado, "ok"); layout_inicio(); }
    pop = -1; pop_desinst = 0; redesenha_tudo();
}

/* ================================================================== toque direto (dois dedos, F6) */
static int tfd[6], ntfd; static int dedos, dedos_max, dois_dedos_seq, dedos_cancela;
static xcb_generic_event_t *pend;
static void abre_toques(void) {
    for (int i = 0; i < ntfd; i++) close(tfd[i]);
    ntfd = 0; DIR *d = opendir("/dev/input"); struct dirent *e;
    while (d && (e = readdir(d)) && ntfd < 6) {
        if (strncmp(e->d_name, "event", 5)) continue;
        char p[300]; snprintf(p, sizeof p, "/dev/input/%s", e->d_name);
        int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC); if (fd < 0) continue;
        unsigned long abs[(ABS_MAX + 1 + 8 * sizeof(long) - 1) / (8 * sizeof(long))] = {0};
        unsigned long props[2] = {0};
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs); ioctl(fd, EVIOCGPROP(sizeof props), props);
        int mt = (abs[ABS_MT_SLOT / (8 * sizeof(long))] >> (ABS_MT_SLOT % (8 * sizeof(long)))) & 1, direto = props[0] & (1UL << INPUT_PROP_DIRECT);
        if (mt && direto) tfd[ntfd++] = fd; else close(fd);
    }
    if (d) closedir(d);
}
static int slot_id[16]; static int slot_atual;
static void le_toque(int fd) {
    struct input_event ev[64]; ssize_t n;
    while ((n = read(fd, ev, sizeof ev)) > 0) {
        for (int i = 0; i < (int)(n / sizeof *ev); i++) {
            if (ev[i].type != EV_ABS) continue;
            if (ev[i].code == ABS_MT_SLOT) slot_atual = ev[i].value & 15;
            else if (ev[i].code == ABS_MT_TRACKING_ID) {
                int antes = slot_id[slot_atual] >= 0 && slot_id[slot_atual] != 0x7fffffff;
                slot_id[slot_atual] = ev[i].value;
                int agora_ = ev[i].value >= 0;
                if (agora_ && !antes) dedos++;
                else if (!agora_ && antes && dedos > 0) dedos--;
                if (dedos > dedos_max) dedos_max = dedos;
                if (dedos >= 2) { if (!dois_dedos_seq) dedos_cancela = 1; dois_dedos_seq = 1; }
            }
        }
    }
    if (dedos == 0 && dois_dedos_seq) {   /* todos os dedos fora depois de um toque com dois: cortina */
        dois_dedos_seq = 0; dedos_max = 0;
        if (!cortina && modo != M_EDITOR) { aperto = -1; redesenha_tudo(); abre_cortina(); }
    }
}

/* ================================================================== sinais e principal */
static volatile sig_atomic_t sair, recarregar, sig_vol, sig_quadro;
static void ao_term(int s) { (void)s; sair = 1; }
static void ao_hup(int s) { (void)s; recarregar = 1; }
static void ao_usr1(int s) { (void)s; sig_vol = 1; }
static void ao_usr2(int s) { (void)s; sig_quadro = 1; }
static int ino = -1, w_conf = -1, w_apps = -1, w_root = -1, w_dev = -1;
static void vigia(void) {
    ino = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); if (ino < 0) return;
    char d[300]; snprintf(d, sizeof d, "%s", est_conf_arq()); char *b = strrchr(d, '/'); if (b) *b = 0;
    w_conf = inotify_add_watch(ino, d, IN_CLOSE_WRITE | IN_MOVED_TO);
    w_apps = inotify_add_watch(ino, sm_apps_dir(), IN_CREATE | IN_DELETE | IN_MOVED_TO | IN_MOVED_FROM | IN_CLOSE_WRITE);
    w_root = inotify_add_watch(ino, "/root", IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE);
    w_dev = inotify_add_watch(ino, "/dev/input", IN_CREATE);
}
static double t_apps = 0, t_dev = 0;
static int le_vigia(void) {   /* 1 = tema/conf mudou */
    char buf[4096] __attribute__((aligned(8))); ssize_t n; int conf = 0; char arqconf[300]; conf_arq(arqconf, sizeof arqconf);
    const char *nc = strrchr(arqconf, '/'); nc = nc ? nc + 1 : arqconf; const char *ne = strrchr(est_conf_arq(), '/'); ne = ne ? ne + 1 : est_conf_arq();
    while ((n = read(ino, buf, sizeof buf)) > 0) {
        for (char *p = buf; p < buf + n;) {
            struct inotify_event *e = (struct inotify_event *)p; p += sizeof *e + e->len;
            const char *nome = e->len ? e->name : "";
            if (e->wd == w_conf && (!strcmp(nome, ne) || !strcmp(nome, nc))) conf = 1;
            if (e->wd == w_apps) t_apps = agora() + 1.0;   /* a loja instala vários arquivos: espera 1 s de calma */
            if (e->wd == w_root && !strncmp(nome, ".fundo", 6)) conf = 2;   /* 24/12: também .fundo@sobmedida */
            if (e->wd == w_dev) t_dev = agora() + 0.4;
        }
    }
    return conf;
}
static void aplica_conf(void) {
    int f0 = cf.fundo; char o0[300]; snprintf(o0, sizeof o0, "%s", fundo_origem);
    double fonte0 = EST_FONTE; sm_conf_le(&cf); est_barra_le(&bar, "sobmedida"); tema(); idioma_confere(); est_dois_toques_rele(); est_marca_limpa(&g_marca);
    if (EST_FONTE != fonte0) carrega_fonte();
    if (cf.fundo != f0 || cf.fundo == 0) carrega_fundo();
    (void)o0; le_apps(); layout();
    if (cortina) { cort_prepara(); }
    redesenha_tudo(); redesenha_barra(); redesenha_cortina(); redesenha_clientes();
}
/* quadro inteiro (área de trabalho + barra + cortina aberta) num buffer: prévias e o teste (SIGUSR2) */
static uint32_t *quadro_inteiro(int com_cortina) {
    uint32_t *q = malloc((size_t)W * H * 4); if (!q) return NULL;
    S.p = q; S.w = W; S.oy = 0; S.cx0 = 0; S.cx1 = W; S.cy0 = 0; S.cy1 = H; desenha_area_trabalho();
    S.cy1 = BAR; desenha_barra();
    if (com_cortina) { cort_h = cort_altura(); if (cort_h > H - BAR) cort_h = H - BAR; S.p = q + (size_t)BAR * W; S.oy = 0; S.cy0 = 0; S.cy1 = cort_h < H - BAR ? cort_h : H - BAR; desenha_cortina(); }
    return q;
}
static void grava_quadro(void) {
    uint32_t *q = quadro_inteiro(cortina); if (!q) return;
    FILE *f = fopen("/tmp/sobmedida-quadro.raw.novo", "wb");
    if (f) { fwrite(q, 4, (size_t)W * H, f); fclose(f); rename("/tmp/sobmedida-quadro.raw.novo", "/tmp/sobmedida-quadro.raw"); }
    free(q);
    FILE *g = fopen("/tmp/sobmedida-quadro.txt", "w"); if (g) { fprintf(g, "%d %d\n", W, H); fclose(g); }
}
static void giro(int nw, int nh) {
    if (nw == W && nh == H) return;
    if (cortina) fecha_cortina();
    W = nw; H = nh;
    uint32_t v[2] = {(uint32_t)W, (uint32_t)H}; xcb_configure_window(xc, win, XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, v);
    uint32_t vb[2] = {(uint32_t)W, BAR}; xcb_configure_window(xc, barw, XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, vb); strut_barra();
    carrega_fundo(); layout(); redesenha_tudo(); redesenha_barra();
}
/* prévia sem X: SOBMEDIDA_PNG=<arquivo cru> (W×H xRGB; vira PNG pelo sobmedida-prep png). SOBMEDIDA_MODO=menu|editor|popup|cortina */
static int previa(const char *arq) {
    W = getenv("SOBMEDIDA_W") ? atoi(getenv("SOBMEDIDA_W")) : 800; H = getenv("SOBMEDIDA_H") ? atoi(getenv("SOBMEDIDA_H")) : 480;
    const char *m = getenv("SOBMEDIDA_MODO"); if (!m) m = "";
    carrega_fonte(); carrega_icones(0); ct_carrega_icones(0); le_apps(); carrega_fundo(); le_dados(); layout();
    if (!strcmp(m, "cortina")) { cort_prepara(); ct.brilho = 60; ct.volume = 40; }
    if (!strcmp(m, "menu") || !strcmp(m, "popup")) { modo = M_MENU; filtra_menu(); layout_menu(); if (!strcmp(m, "popup")) pop_abre(0); }
    if (!strcmp(m, "editor")) { modo = M_EDITOR; cf_ed = cf; }
    zonas();
    uint32_t *q = quadro_inteiro(!strcmp(m, "cortina")); if (!q) return 1;
    FILE *f = fopen(arq, "wb"); if (!f) return 1;
    fwrite(q, 4, (size_t)W * H, f); fclose(f); free(q); return 0;
}
int main(int argc, char **argv) {
    t_ini = agora();
    for (int fd = 3; fd < 256; fd++) close(fd);   /* nada herdado (ex.: trava de teste) passa para os apps que a casca abre */
    signal(SIGTERM, ao_term); signal(SIGINT, ao_term); signal(SIGHUP, ao_hup); signal(SIGUSR1, ao_usr1); signal(SIGUSR2, ao_usr2); signal(SIGPIPE, SIG_IGN);
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--seco")) seco = 1;
    for (int i = 0; i < 16; i++) slot_id[i] = -1;
    sm_cache_dir(cache_dir, sizeof cache_dir); mkdir(cache_dir, 0755);
    sm_conf_le(&cf); est_barra_le(&bar, "sobmedida"); tema(); idioma_inicia("sobmedida");
    if (argc > 1 && !strcmp(argv[1], "--conf")) { printf("%s\n", cf_estado); return 0; }   /* teste: lê e diz como está o sobmedida.conf */
    const char *pv = getenv("SOBMEDIDA_PNG"); if (pv && *pv) return previa(pv);
    int sn; xc = xcb_connect(NULL, &sn);
    if (xcb_connection_has_error(xc)) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    const xcb_setup_t *su = xcb_get_setup(xc); xcb_screen_iterator_t it = xcb_setup_roots_iterator(su);
    for (int i = 0; i < sn; i++) xcb_screen_next(&it);
    scr = it.data; root = scr->root; W = scr->width_in_pixels; H = scr->height_in_pixels; depth = scr->root_depth;
    req_max = xcb_get_maximum_request_length(xc); if (req_max > 65535) req_max = 65535;   /* pedidos ≤ 256 KB */
    xcb_intern_atom_cookie_t ck[NATOM]; for (int i = 0; i < NATOM; i++) ck[i] = xcb_intern_atom(xc, 0, strlen(ANOME[i]), ANOME[i]);
    for (int i = 0; i < NATOM; i++) { xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(xc, ck[i], NULL); AT[i] = r ? r->atom : 0; free(r); }
    int perfil = getenv("SOBMEDIDA_PERFIL") != NULL; sem_envio = perfil && !strcmp(getenv("SOBMEDIDA_PERFIL"), "sem-envio");   /* tempos da partida em stderr; sai depois do 1º quadro */
#define PERF(x) do { if (perfil) fprintf(stderr, "%-10s %6.1f ms\n", x, (agora() - t_ini) * 1000); } while (0)
    PERF("conexao");
    carrega_fonte(); PERF("fonte"); carrega_icones(0); PERF("icones"); le_apps(); PERF("apps"); carrega_fundo(); PERF("fundo");
    le_dados(); tecl = teclado_aberto(); layout(); PERF("layout");
    /* área de trabalho */
    win = xcb_generate_id(xc);
    uint32_t mv[2] = {scr->black_pixel, XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_BUTTON_MOTION | XCB_EVENT_MASK_STRUCTURE_NOTIFY |
                      XCB_EVENT_MASK_KEY_PRESS};   /* 0.2: teclas da busca da gaveta */
    xcb_create_window(xc, XCB_COPY_FROM_PARENT, win, root, 0, 0, W, H, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual, XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK, mv);
    prop32(win, AT[A_TIPO], XCB_ATOM_ATOM, &AT[A_DESKTOP], 1); nomeia(win, "Lancador", "Lancador");
    /* barra (DOCK com strut no alto) */
    barw = xcb_generate_id(xc);
    uint32_t mb[2] = {scr->black_pixel, XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_BUTTON_MOTION};
    xcb_create_window(xc, XCB_COPY_FROM_PARENT, barw, root, 0, 0, W, BAR, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual, XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK, mb);
    prop32(barw, AT[A_TIPO], XCB_ATOM_ATOM, &AT[A_DOCK], 1); strut_barra(); nomeia(barw, "Barra", "Barra");
    /* cortina (por cima de tudo, sem o gerenciador) */
    corw = xcb_generate_id(xc);
    uint32_t mc[3] = {scr->black_pixel, 1, XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_BUTTON_MOTION};
    xcb_create_window(xc, XCB_COPY_FROM_PARENT, corw, root, 0, BAR, W, 300, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual, XCB_CW_BACK_PIXEL | XCB_CW_OVERRIDE_REDIRECT | XCB_CW_EVENT_MASK, mc);
    nomeia(corw, "Cortina", "Cortina");
    uint32_t rm = XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY; xcb_change_window_attributes(xc, root, XCB_CW_EVENT_MASK, &rm);
    gc = xcb_generate_id(xc); uint32_t gv = 0; xcb_create_gc(xc, gc, win, XCB_GC_GRAPHICS_EXPOSURES, &gv);
    /* teclas de volume (o lançador da Completa e a Clássica também pegam) */
    {
        xcb_get_keyboard_mapping_reply_t *km = xcb_get_keyboard_mapping_reply(xc, xcb_get_keyboard_mapping(xc, su->min_keycode, su->max_keycode - su->min_keycode + 1), NULL);
        if (km) {
            xcb_keysym_t *ks = xcb_get_keyboard_mapping_keysyms(km); int per = km->keysyms_per_keycode;
            for (int k = 0; k <= su->max_keycode - su->min_keycode; k++) for (int j = 0; j < per; j++)
                if (ks[k * per + j] == 0x1008FF13 || ks[k * per + j] == 0x1008FF11) {
                    uint16_t mods[4] = {0, XCB_MOD_MASK_2, XCB_MOD_MASK_LOCK, XCB_MOD_MASK_2 | XCB_MOD_MASK_LOCK};
                    for (int m = 0; m < 4; m++) xcb_grab_key(xc, 1, root, mods[m], su->min_keycode + k, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC);
                }
            free(km);
        }
    }
    xcb_map_window(xc, win); xcb_map_window(xc, barw);
    PERF("janelas"); redesenha(0, H); PERF("desenho");
    if (perfil) fprintf(stderr, "  fundo %.1f relogio %.1f widgets %.1f atalhos+dock %.1f ms\n", PT[0]*1000, PT[1]*1000, PT[2]*1000, PT[3]*1000); redesenha_barra(); sincroniza(); PERF("quadro");
    pronto_ms = (agora() - t_ini) * 1000;
    if (perfil && strcmp(getenv("SOBMEDIDA_PERFIL"), "fica")) return 0;
    publica_estado(); redesenha_clientes(); xcb_flush(xc);
    vigia(); abre_toques();
    /* laço: X, inotify, toque direto; prazo = virada do minuto (ou o que vier antes) */
    int bx = 0, by = 0, bxr = 0, byr = 0, preso = 0, arrasto = 0, gesto = 0, alvo = -1, barra_ap = 0, sl = -1; double t_press = 0; int long_feito = 0, g_y_ant = H, scroll0 = 0, cscroll0 = 0;
    while (!sair) {
        xcb_flush(xc);
        struct pollfd pf[9]; int np = 0;
        pf[np].fd = xcb_get_file_descriptor(xc); pf[np++].events = POLLIN;
        if (ino >= 0) { pf[np].fd = ino; pf[np++].events = POLLIN; }
        int base_t = np; for (int i = 0; i < ntfd; i++) { pf[np].fd = tfd[i]; pf[np++].events = POLLIN; }
        time_t tt = time(NULL); struct tm a; localtime_r(&tt, &a);
        double prazo = (60 - a.tm_sec) + 0.05;
        if (preso && !long_feito && !arrasto && !cortina) { double r = t_press + 0.65 - agora(); if (r < prazo) prazo = r < 0 ? 0 : r; }
        if (t_apps > 0) { double r = t_apps - agora(); if (r < prazo) prazo = r < 0 ? 0 : r; }
        if (t_dev > 0) { double r = t_dev - agora(); if (r < prazo) prazo = r < 0 ? 0 : r; }
        if (t_foco > 0) { double r = t_foco - agora(); if (r < prazo) prazo = r < 0 ? 0 : r; }
        if (t_tecl > 0) { double r = t_tecl - agora(); if (r < prazo) prazo = r < 0 ? 0 : r; }
        if (vol_osd >= 0 && vol_ate > 0) { double r = vol_ate - agora() + 0.05; if (r < prazo) prazo = r < 0 ? 0 : r; }
        static double t_ct; if (cortina) { double r = t_ct + 5 - agora(); if (r < prazo) prazo = r < 0 ? 0 : r; }   /* F3: estado da cortina a cada 5 s, só aberta */
        xcb_generic_event_t *ev = pend ? pend : xcb_poll_for_queued_event(xc); pend = NULL;
        if (!ev) {
            int r = poll(pf, np, (int)(prazo * 1000));
            if (r < 0 && errno != EINTR) break;
            if (r > 0) {
                if (ino >= 0 && pf[1].revents) { int m = le_vigia(); if (m == 1) aplica_conf(); else if (m == 2) { carrega_fundo(); redesenha_tudo(); } }
                int erro_t = 0;
                for (int i = base_t; i < np; i++) { if (pf[i].revents & (POLLERR | POLLHUP | POLLNVAL)) erro_t = 1; else if (pf[i].revents) le_toque(pf[i].fd); }
                if (erro_t) abre_toques();   /* dispositivo sumiu (toque virtual do teste): sem laço apertado */
            }
            if (sig_vol) { sig_vol = 0; vol_osd = le_int("/root/.estacao/volume", vol_osd); vol_ate = agora() + 3; redesenha_barra(); }
            if (sig_quadro) { sig_quadro = 0; grava_quadro(); }
            if (recarregar) { recarregar = 0; carrega_icones(1); ct_carrega_icones(1); aplica_conf(); }
            if (t_apps > 0 && agora() >= t_apps) { t_apps = 0; carrega_icones(1); le_apps(); layout(); if (modo != M_EDITOR) redesenha_tudo(); }
            if (t_dev > 0 && agora() >= t_dev) { t_dev = 0; abre_toques(); }
            if (t_tecl > 0 && agora() >= t_tecl) {
                int n = teclado_aberto(); t_tecl = --tecl_rep > 0 ? agora() + (tecl_rep == 2 ? 0.35 : 0.7) : 0;
                if (n != tecl) { tecl = n; redesenha_barra(); if (cortina) redesenha_cortina(); publica_estado(); }
            }
            if (t_foco > 0 && agora() >= t_foco) { t_foco = 0; if (busca_foco && modo == M_MENU) { xcb_set_input_focus(xc, XCB_INPUT_FOCUS_POINTER_ROOT, win, XCB_CURRENT_TIME); xcb_flush(xc); } }
            if (vol_osd >= 0 && vol_ate > 0 && agora() >= vol_ate) { vol_ate = 0; redesenha_barra(); }
            if (cortina && !preso && agora() >= t_ct + 5) { static Cortina ant; static int min_ant = -1; int mi = (int)(time(NULL) / 60); t_ct = agora();
                memcpy(&ant, &ct, sizeof ct); ct_estado(); if (memcmp(&ant, &ct, sizeof ct) || mi != min_ant) { min_ant = mi; redesenha_cortina(); } }   /* só se mudou */
            /* segurar: no fundo da tela inicial = editor; num app da gaveta = fixar */
            if (preso && !long_feito && !arrasto && !cortina && agora() - t_press >= 0.65) {   /* (a cortina mede o segurar no soltar: sem isso o t_press velho abria o editor e engolia o toque no botão) */
                long_feito = 1; int z = zn_em(bx, by);
                if (modo == M_INICIO && z < 0 && by > BAR) { cf_ed = cf; entra_modo(M_EDITOR); preso = 0; }
                else if (modo == M_INICIO && dpop < 0 && z >= 0 && zs[z].id >= Z_APP_DOCK && zs[z].id < Z_APP_AT) { dpop = zs[z].id - Z_APP_DOCK; aperto = -1; redesenha_tudo(); preso = 0; }
                else if (modo == M_MENU && z >= 0 && zs[z].id >= Z_MAPP && zs[z].id < Z_CAT) { pop_abre(zs[z].id - Z_MAPP); aperto = -1; redesenha_tudo(); preso = 0; }
            }
            /* virada do minuto: relógio, barra e widgets (só a área que mudou) */
            int mn = a.tm_hour * 60 + a.tm_min; time_t t2 = time(NULL); struct tm b2; localtime_r(&t2, &b2);
            if (b2.tm_hour * 60 + b2.tm_min != ult_min && modo == M_INICIO && !preso) {
                int mudou = le_dados(); ult_min = b2.tm_hour * 60 + b2.tm_min;
                if (cf.on[B_RELOGIO]) redesenha_rc(bl[B_RELOGIO]);
                if (mudou && cf.on[B_WIDGETS]) redesenha_rc(bl[B_WIDGETS]);
                tecl = teclado_aberto(); redesenha_barra();
            } else if (b2.tm_hour * 60 + b2.tm_min != mn) { le_dados(); redesenha_barra(); }
            if (r <= 0 || !(pf[0].revents & POLLIN)) continue;
            ev = xcb_poll_for_event(xc);
            if (!ev) { if (xcb_connection_has_error(xc)) break; continue; }
        }
        int tipo = ev->response_type & 0x7f;
        if (tipo == XCB_EXPOSE) {
            xcb_expose_event_t *e = (xcb_expose_event_t *)ev;
            if (e->window == barw) { if (!e->count) redesenha_barra(); }
            else if (e->window == corw) { if (!e->count) redesenha_cortina(); }
            else redesenha(e->y, e->y + e->height);
        } else if (tipo == XCB_MAP_NOTIFY || tipo == XCB_UNMAP_NOTIFY || tipo == XCB_DESTROY_NOTIFY) {
            /* janelas de outros (do root): o teclado pode ter aberto ou fechado. As nossas (barra, cortina) não contam. */
            xcb_window_t jw = tipo == XCB_MAP_NOTIFY ? ((xcb_map_notify_event_t *)ev)->window : tipo == XCB_UNMAP_NOTIFY ? ((xcb_unmap_notify_event_t *)ev)->window
                                                    : ((xcb_destroy_notify_event_t *)ev)->window;
            if (jw != win && jw != barw && jw != corw) tecl_agenda();
        } else if (tipo == XCB_CONFIGURE_NOTIFY) {
            xcb_configure_notify_event_t *e = (xcb_configure_notify_event_t *)ev;
            if (e->window == root) giro(e->width, e->height);
        } else if (tipo == XCB_KEY_PRESS) {
            xcb_key_press_event_t *e = (xcb_key_press_event_t *)ev;
            xcb_get_keyboard_mapping_reply_t *km = xcb_get_keyboard_mapping_reply(xc, xcb_get_keyboard_mapping(xc, e->detail, 1), NULL);
            if (km) {
                xcb_keysym_t *kk = xcb_get_keyboard_mapping_keysyms(km), s = kk[0];
                if (s == 0x1008FF13) volume_tecla(1); else if (s == 0x1008FF11) volume_tecla(0);
                else if (modo == M_MENU && busca_foco) {   /* 0.2: Shift (svkbd aperta Shift_L pelo XTest) → 2º keysym */
                    xcb_keysym_t s2 = (e->state & XCB_MOD_MASK_SHIFT) && km->keysyms_per_keycode > 1 && kk[1] ? kk[1] : s;
                    if ((e->state & XCB_MOD_MASK_LOCK) && s2 >= 'a' && s2 <= 'z') s2 -= 32;
                    busca_tecla(s2);
                }
                free(km);
            }
        } else if (tipo == XCB_BUTTON_PRESS || tipo == XCB_BUTTON_RELEASE || tipo == XCB_MOTION_NOTIFY) {
            int x, y, xr, yr; xcb_window_t w; int botao = 1;
            if (tipo == XCB_MOTION_NOTIFY) { xcb_motion_notify_event_t *e = (xcb_motion_notify_event_t *)ev; x = e->event_x; y = e->event_y; xr = e->root_x; yr = e->root_y; w = e->event;
                xcb_generic_event_t *n2;   /* junta os movimentos em fila; o 1º evento que não é movimento fica pendente */
                while ((n2 = xcb_poll_for_queued_event(xc))) {
                    if ((n2->response_type & 0x7f) != XCB_MOTION_NOTIFY) { pend = n2; break; }
                    xcb_motion_notify_event_t *m2 = (xcb_motion_notify_event_t *)n2; x = m2->event_x; y = m2->event_y; xr = m2->root_x; yr = m2->root_y; free(n2);
                } }
            else { xcb_button_press_event_t *e = (xcb_button_press_event_t *)ev; x = e->event_x; y = e->event_y; xr = e->root_x; yr = e->root_y; w = e->event; botao = e->detail;
                if (tipo == XCB_BUTTON_RELEASE) for (int i = 0; i < ntfd; i++) le_toque(tfd[i]); }   /* dois dedos? conta antes de agir */
            if (dedos_cancela) { dedos_cancela = 0; if (preso) { preso = 0; if (aperto >= 0) { Rc r = zs[aperto].r; aperto = -1; redesenha_rc(r); } } if (!cortina) { free(ev); continue; } }
            if (botao == 3 && tipo == XCB_BUTTON_PRESS) { if (preso && !arrasto && !long_feito) t_press = agora() - 1; free(ev); continue; }   /* segurar do brisa-texto */
            if (botao != 1) { free(ev); continue; }
            /* 0.3-2: tocar fora da cortina fecha e só fecha. Ao soltar a captura no meio do toque, o X entrega o mesmo toque
               (press + release) à janela de baixo: sem isto, fechar a cortina tocando na dock abria o app. */
            if (!cortina && engole_ate > 0) {
                if (agora() < engole_ate) { if (tipo == XCB_BUTTON_RELEASE) engole_ate = 0; free(ev); continue; }
                engole_ate = 0;
            }
            /* ---- cortina (ponteiro preso nela) ---- */
            if (cortina) {
                int cx = xr, cy = yr - BAR; static double t_cort;
                if (tipo == XCB_BUTTON_PRESS) {
                    if (cy < 0 || cy >= cort_h) { fecha_cortina(); engole_ate = agora() + 0.8; free(ev); continue; }   /* o toque que fecha não abre o que está embaixo */
                    preso = 1; bxr = cx; byr = cy; arrasto = 0; alvo = -1000; sl = -1; t_cort = agora();
                    int z = ct_em(cx, cy);
                    if (z == CT_Z_SL0 || z == CT_Z_SL1) { sl = z == CT_Z_SL0 ? 0 : 1; slider(sl, cx, 0); }
                    else if (z != CT_Z_NADA) { alvo = z; cort_ap = z; redesenha_cortina(); }
                } else if (tipo == XCB_MOTION_NOTIFY && preso) {
                    if (sl >= 0) slider(sl, cx, 0);
                    else if (byr - cy > 40) { preso = 0; cort_ap = CT_Z_NADA; fecha_cortina(); }
                } else if (tipo == XCB_BUTTON_RELEASE && preso) {
                    preso = 0; aperto = -1; cort_ap = CT_Z_NADA;
                    if (sl >= 0) slider(sl, cx, 1);
                    else if (alvo != -1000 && ct_em(cx, cy) == alvo) { redesenha_cortina(); acao_tile(alvo, agora() - t_cort >= 0.45); }
                    else redesenha_cortina();
                    publica_estado();
                }
                free(ev); continue;
            }
            /* ---- barra ---- */
            if (w == barw) {
                if (tipo == XCB_BUTTON_PRESS) { barra_ap = 1; bx = x; by = yr; }
                else if (tipo == XCB_MOTION_NOTIFY && barra_ap && yr - by > 30) { barra_ap = 0; abre_cortina(); }
                else if (tipo == XCB_BUTTON_RELEASE && barra_ap) {
                    barra_ap = 0;
                    if (yr - by > 30) abre_cortina();
                    else if (bx < bar_zona_menu() && x < bar_zona_menu()) { if (modo == M_MENU) anima_menu(0, BAR); else { if (modo == M_EDITOR) entra_modo(M_INICIO); anima_menu(1, H); } }
                    else if (bar_toca(EB_TECLADO, bx, x)) { executa("teclado"); usleep(300000); tecl = teclado_aberto(); redesenha_barra(); }
                    else if (bar_toca(EB_RELOGIO, bx, x)) abre_hora_data(0);   /* 0.2; 0.5: zona do item onde estiver */
                    else if (bar_toca(EB_DATA, bx, x)) abre_hora_data(1);
                    else abre_cortina();
                }
                free(ev); continue;
            }
            /* ---- área de trabalho ---- */
            if (tipo == XCB_BUTTON_PRESS) {
                preso = 1; arrasto = 0; gesto = 0; long_feito = 0; bx = x; by = y; t_press = agora(); scroll0 = g_scroll; cscroll0 = c_scroll;
                alvo = zn_em(x, y);
                if (modo == M_INICIO && y >= H - EDGE && !(alvo >= 0 && zs[alvo].id >= Z_APP_DOCK && zs[alvo].id < Z_APP_AT && y < H - 4)) gesto = 1;   /* de baixo */
                if (modo == M_INICIO && x <= EDGE) gesto = 2;   /* da esquerda */
                if (alvo >= 0 && !gesto) { aperto = alvo; redesenha_rc(zs[alvo].r); }
            } else if (tipo == XCB_MOTION_NOTIFY && preso) {
                int dx = x - bx, dy = y - by;
                if (!arrasto && (abs(dx) > 14 || abs(dy) > 14)) { arrasto = 1; if (aperto >= 0) { Rc r = zs[aperto].r; aperto = -1; redesenha_rc(r); } }
                if (!arrasto) { free(ev); continue; }
                if (modo == M_INICIO) {
                    if (gesto == 0 && dy < -60 && abs(dy) > abs(dx)) gesto = 1;   /* arrastar para cima em qualquer lugar também abre */
                    if (gesto == 1) {
                        if (!pm_home) { mostra_area(); cat_sel = menu_aba_cat(); g_scroll = 0; c_scroll = 0; cria_pixmaps(); g_y_ant = H; }   /* F3: também na menu_aba */
                        int yy = H + dy; quadro_menu(yy, g_y_ant); g_y_ant = yy < BAR ? BAR : yy; xcb_flush(xc);
                    } else if (gesto == 2 && dx > 80) { gesto = 3; g_alt++; toques++; snprintf(ultimo_app, sizeof ultimo_app, "alternador"); publica_estado();
                        if (access("/tmp/sobmedida-seco", F_OK) != 0) executa("alternador"); }
                } else if (modo == M_MENU) {
                    if (by >= BAR + MENU_CAB && by < g_y0 && abs(dx) > abs(dy)) { c_scroll = cscroll0 - dx; if (c_scroll < 0) c_scroll = 0; redesenha(BAR + MENU_CAB, g_y0); }
                    else if (by < BAR + MENU_CAB && dy > 50) { preso = 0; anima_menu(0, BAR + dy); }
                    else if (by >= g_y0) { g_scroll = scroll0 - dy; if (g_scroll < 0 && dy > 90 && scroll0 == 0) { preso = 0; g_scroll = 0; anima_menu(0, BAR + dy - 40); } else { layout_menu(); redesenha(g_y0, H); } }
                }
            } else if (tipo == XCB_BUTTON_RELEASE && preso) {
                preso = 0; int z = zn_em(x, y), era = aperto;
                if (aperto >= 0) { Rc r = zs[aperto].r; aperto = -1; redesenha_rc(r); }
                if (modo == M_INICIO && gesto == 1 && pm_home) {
                    int dy = y - by; if (-dy > H / 5) anima_menu(1, g_y_ant < H ? g_y_ant : H); else { anima_menu(0, g_y_ant); }
                } else if (long_feito) { /* já tratado */ }
                else if (!arrasto && z >= 0 && z == alvo && era == alvo) {
                    int id = zs[z].id;
                    if (modo == M_INICIO) {
                        if (id >= Z_DPOP && id < Z_DPOP + 10) { dpop_acao(id == Z_DPOP + 9 ? -1 : id - Z_DPOP); redesenha_tudo(); }
                        else if (id >= Z_APP_DOCK && id < Z_APP_AT) abre_app(app_de(cf.dock[id - Z_APP_DOCK]), cf.dock[id - Z_APP_DOCK]);
                        else if (id >= Z_APP_AT && id < Z_MAPP) abre_app(app_de(cf.atalhos[id - Z_APP_AT]), cf.atalhos[id - Z_APP_AT]);
                        else if (id >= Z_WID && id < Z_WID + NW) acao_widget(id - Z_WID);
                        else if (id == Z_RELOGIO || id == Z_DATA) abre_hora_data(id == Z_DATA);
                    } else if (modo == M_MENU) {
                        if (id >= Z_POP && id < Z_POP + 10) pop_acao(id - Z_POP);
                        else if (id >= Z_MAPP && id < Z_CAT && !est_toque_abre(&g_marca, lista_menu[id - Z_MAPP])) { redesenha_tudo(); }   /* só marcou */
                        else if (id >= Z_MAPP && id < Z_CAT) { App *ap = &apps[lista_menu[id - Z_MAPP]]; busca_sai(); modo = M_INICIO; aperto = -1; filtra_menu(); redesenha_tudo(); redesenha_barra(); abre_app(ap, ap->base); }
                        else if (id >= Z_CAT && id < Z_WID) { if (g_busca[0] || busca_foco) busca_sai(); cat_sel = id - Z_CAT - 1; g_scroll = 0; filtra_menu(); layout_menu(); redesenha_tudo(); }
                        else if (id == Z_BUSCA_LIMPA) { g_busca[0] = 0; busca_muda(); if (!busca_foco) busca_foca(); }
                        else if (id == Z_BUSCA) { if (!busca_foco) busca_foca(); }
                        else if (id == Z_MENU_FECHA) anima_menu(0, BAR);
                    } else if (modo == M_EDITOR) { if (id >= Z_ED && id < Z_POP) ed_acao(id - Z_ED); }
                } else if (modo == M_MENU && pop >= 0 && !arrasto && z >= 0 && zs[z].id == Z_POP + 9) pop_acao(9);
                if (modo == M_MENU && arrasto) publica_estado();
                if (pm_home && modo != M_MENU) solta_pixmaps();
                gesto = 0;
            }
        } else if (tipo == 0) {   /* erro do X: janela que sumiu etc. — segue */
        }
        free(ev);
    }
    /* SIGTERM (troca de interface): sai limpo */
    if (cortina) xcb_ungrab_pointer(xc, XCB_CURRENT_TIME);
    solta_pixmaps(); xcb_disconnect(xc);
    return 0;
}
