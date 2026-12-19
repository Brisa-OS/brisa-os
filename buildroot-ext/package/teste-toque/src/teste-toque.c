/*
 * teste-toque.c — Teste de toque 1.1 (Brisa, 19/12/2026; A13 do docs/28). App da loja, categoria Diagnóstico.
 *  - Medir bordas: 35 alvos (grade 7x5 que inclui cantos e bordas); para cada um registra onde o dedo APERTOU e
 *    onde SOLTOU (lidos direto do evdev do silead_ts), grava /mnt/sd/toque-mapa.csv e calcula a tabela de
 *    correção (deslocamento por nó, unidades do evdev). "Aplicar" grava /mnt/sd/toque-correcao.conf e chama
 *    "toque-correcao aplicar" (parâmetro do driver, patch linux/0004: vale no toque seguinte e no boot).
 *    Medir de novo com a correção ligada refina a tabela (a nova = a atual + o erro que sobrou).
 *  - Desenhar: desenho livre com até 5 dedos (cada dedo uma cor), para ver precisão e multitoque.
 *  - Desligar correção: volta ao comportamento original do driver.
 * Tela cheia (override-redirect, como o calibra-toque). 1.1 (19/12): vale em qualquer orientação (gira-tela): o toque é
 * convertido sensor → calibração (libinput) → rotação (Coordinate Transformation Matrix do gira-tela) → tela, e a
 * tabela continua no espaço do sensor (a medição em retrato é convertida de volta antes de somar).
 *  - Trava do aperto (patch linux/0005): raio por região em que o driver segura o toque no ponto do aperto (o GSL1680
 *    escorrega até ~36 px na faixa de baixo). A medição desliga a trava e mede o escorregamento (aperto → soltar) em
 *    cada nó; "Aplicar trava" grava /mnt/sd/toque-trava.conf (p90 da vizinhança + 4 px, até 40); a tela "Trava do
 *    aperto" mostra o mapa (na orientação atual) e ajusta à mão por fileira do sensor (− +).
 * Prévia sem X: TOQUE_PNG=saida.png [TOQUE_TELA=menu|medir|resultado|desenho|trava] [TOQUE_ROT=normal|direita|esquerda|invertida]
 */
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <cairo/cairo-xlib.h>
#include <linux/input.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <time.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include "estacao.h"
#include "idioma.h"

#define NX 7
#define NY 5
#define NA (NX * NY)
#define PARAM "/sys/module/silead/parameters/correcao"
#define CONF "/mnt/sd/toque-correcao.conf"
#define MAPA "/mnt/sd/toque-mapa.csv"
#define PTRAVA "/sys/module/silead/parameters/trava"
#define CTRAVA "/mnt/sd/toque-trava.conf"
/* mesmo padrão do toque-correcao (grade 7x5 do sensor, de cima para baixo em paisagem) */
static const int TRAVA_PADRAO[NA] = {14, 14, 14, 14, 14, 14, 14,  14, 0, 0, 0, 0, 0, 14,  14, 0, 0, 0, 0, 0, 14,
                                     26, 24, 24, 24, 24, 24, 26,  30, 28, 28, 28, 28, 28, 30};

static Display *d; static Window win; static int W = 800, H = 480;
static cairo_surface_t *sup; static cairo_t *cr;
static enum { MENU, MEDIR, RESULTADO, DESENHO, TRAVA } tela = MENU;
static char aviso[160];

/* ---- calibração afim do X (libinput): tela_norm = M * sensor_norm ---- */
static double M[6] = {1, 0, 0, 0, 1, 0};
static int ev = -1, ax_min = 0, ax_max = 799, ay_min = 0, ay_max = 479;
static void le_matriz(void) {
    /* a do SD é a mais nova (o calibra-toque grava lá na hora; o /etc só é copiado no boot) */
    FILE *f = fopen("/mnt/sd/calibracao-toque.conf", "r"); char l[256];
    if (!f) f = fopen("/etc/X11/xorg.conf.d/99-calibracao-toque.conf", "r");
    if (!f) return;
    while (fgets(l, sizeof l, f)) { char *p = strstr(l, "CalibrationMatrix\" \"");
        if (p) sscanf(p + 20, "%lf %lf %lf %lf %lf %lf", &M[0], &M[1], &M[2], &M[3], &M[4], &M[5]); }
    fclose(f);
}
/* ---- orientação (gira-tela, estacao.conf tela_rotacao): mesma matriz que ele põe na "Coordinate Transformation
 * Matrix" do X, aplicada DEPOIS da calibração (libinput), em coordenadas normalizadas 0..1 ---- */
static int rot;   /* 0 normal, 1 direita, 2 esquerda, 3 invertida */
static void le_rotacao(void) {
    const char *r = getenv("TOQUE_ROT"); if (!r) r = conf_le("tela_rotacao", "normal");
    rot = !strcmp(r, "direita") ? 1 : !strcmp(r, "esquerda") ? 2 : !strcmp(r, "invertida") ? 3 : 0;
}
static void gira(double u, double v, double *x, double *y) {   /* painel (paisagem) → tela girada */
    switch (rot) { case 1: *x = v; *y = 1 - u; break; case 2: *x = 1 - v; *y = u; break;
                   case 3: *x = 1 - u; *y = 1 - v; break; default: *x = u; *y = v; }
}
static void desgira(double x, double y, double *u, double *v) {   /* inversa */
    switch (rot) { case 1: *u = 1 - y; *v = x; break; case 2: *u = y; *v = 1 - x; break;
                   case 3: *u = 1 - x; *v = 1 - y; break; default: *u = x; *v = y; }
}
static void sensor_p_tela(double sx, double sy, double *x, double *y) {
    double nx = (sx - ax_min) / (ax_max - ax_min), ny = (sy - ay_min) / (ay_max - ay_min), gx, gy;
    gira(M[0] * nx + M[1] * ny + M[2], M[3] * nx + M[4] * ny + M[5], &gx, &gy);
    *x = gx * W; *y = gy * H;
}
static void tela_p_sensor(double x, double y, double *sx, double *sy) {
    double pu, pv; desgira(x / W, y / H, &pu, &pv);
    double u = pu - M[2], v = pv - M[5], det = M[0] * M[4] - M[1] * M[3];
    if (fabs(det) < 1e-6) det = 1;
    double nx = (M[4] * u - M[1] * v) / det, ny = (-M[3] * u + M[0] * v) / det;
    *sx = ax_min + nx * (ax_max - ax_min); *sy = ay_min + ny * (ay_max - ay_min);
}
/* acha o /dev/input/eventN do silead_ts */
static void abre_evdev(void) {
    char p[64], nome[80];
    for (int i = 0; i < 16 && ev < 0; i++) {
        snprintf(p, sizeof p, "/dev/input/event%d", i);
        int fd = open(p, O_RDONLY | O_NONBLOCK); if (fd < 0) continue;
        if (ioctl(fd, EVIOCGNAME(sizeof nome), nome) > 0 && strstr(nome, "silead")) {
            struct input_absinfo a;
            if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &a)) { ax_min = a.minimum; ax_max = a.maximum; }
            if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &a)) { ay_min = a.minimum; ay_max = a.maximum; }
            ev = fd;
        } else close(fd);
    }
}

/* ---- tabela de correção (grade NX x NY, nó i,j = i/(NX-1), j/(NY-1) da faixa do sensor) ---- */
static int tab[NA][2], tab_ok;   /* tab_ok: a do driver é uma grade NX x NY válida */
static int correcao_ligada(int *nx, int *ny) {
    FILE *f = fopen(PARAM, "r"); char b[2048]; int a = 0, c = 0;
    if (!f) return -1;   /* driver sem o patch */
    if (!fgets(b, sizeof b, f)) b[0] = 0;
    fclose(f);
    if (sscanf(b, "%d,%d", &a, &c) != 2 || a < 2 || c < 2) return 0;
    if (nx) *nx = a;
    if (ny) *ny = c;
    return 1;
}
static void le_tabela(void) {
    FILE *f = fopen(PARAM, "r"); char b[2048]; memset(tab, 0, sizeof tab); tab_ok = 0;
    if (!f) return;
    if (fgets(b, sizeof b, f)) {
        int v[2 + 2 * NA], n = 0; char *p = b;
        while (n < 2 + 2 * NA && *p) { v[n++] = strtol(p, &p, 10); if (*p == ',') p++; else break; }
        if (n == 2 + 2 * NA && v[0] == NX && v[1] == NY) { for (int i = 0; i < NA; i++) { tab[i][0] = v[2 + 2 * i]; tab[i][1] = v[3 + 2 * i]; } tab_ok = 1; }
    }
    fclose(f);
}

/* ---- trava do aperto ---- */
static int trv[NA], trv_mexeu;   /* grade em edição (px do sensor) */
static char trava_antes[400];   /* parâmetro do driver antes da medição (ela mede sem trava) */
static int trava_disp(void) { return access(PTRAVA, W_OK) == 0; }
/* estado: -1 indisponível, 0 desligada, 1 ligada; lê a grade (do driver; se não for 7x5, do padrão) */
static int le_trava(void) {
    int est = -1; memcpy(trv, TRAVA_PADRAO, sizeof trv);
    FILE *f = fopen(PTRAVA, "r"); char b[400];
    if (!f) return -1;
    if (fgets(b, sizeof b, f)) {
        int v[2 + NA], n = 0; char *p = b;
        while (n < 2 + NA && *p) { v[n++] = strtol(p, &p, 10); if (*p == ',') p++; else break; }
        if (n == 2 + NA && v[0] == NX && v[1] == NY) { memcpy(trv, v + 2, sizeof trv); est = 1; }
        else est = 0;
    }
    fclose(f); return est;
}
static void trava_suspende(void) {   /* antes de medir: guarda e desliga */
    trava_antes[0] = 0; FILE *f = fopen(PTRAVA, "r");
    if (!f) return;
    if (!fgets(trava_antes, sizeof trava_antes, f)) trava_antes[0] = 0;
    fclose(f); trava_antes[strcspn(trava_antes, "\n")] = 0;
    if ((f = fopen(PTRAVA, "w"))) { fputs("0\n", f); fclose(f); }
}
static void trava_restaura(void) {
    if (!trava_antes[0]) return;
    FILE *f = fopen(PTRAVA, "w"); if (f) { fprintf(f, "%s\n", trava_antes); fclose(f); }
    trava_antes[0] = 0;
}
static int trava_grava(const int *g) {
    FILE *f = fopen(CTRAVA, "w"); if (!f) return -1;
    fprintf(f, "%d,%d", NX, NY); for (int k = 0; k < NA; k++) fprintf(f, ",%d", g[k]);
    fprintf(f, "\n"); fclose(f);
    return est_sistema("toque-correcao trava-aplicar");
}
static void trava_resumo(const int *g, int j, char *o, size_t n) {   /* "0–14 px" de uma fileira */
    int mn = 999, mx = 0; for (int i = 0; i < NX; i++) { int v = g[j * NX + i]; if (v < mn) mn = v; if (v > mx) mx = v; }
    if (mx == 0) snprintf(o, n, "%s", _("sem trava"));
    else if (mn == mx) snprintf(o, n, "%d px", mx);
    else snprintf(o, n, "%d–%d px", mn, mx);
}

/* ---- medição ---- */
typedef struct { double tx, ty, px, py, rx, ry; int feito; } Alvo;   /* tela: alvo, aperto, soltura */
static Alvo al[NA]; static int atual, fora;
static int novo[NA][2], prop[NA];   /* prop: trava proposta (px do sensor) */
static double esc[NA];               /* escorregamento aperto → soltar de cada nó (px do sensor) */
static double err_med, err_max, der_med, der_max;
static void prepara_alvos(void) {
    for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
        Alvo *a = &al[j * NX + i]; memset(a, 0, sizeof *a);
        double sx = ax_min + (double)i / (NX - 1) * (ax_max - ax_min), sy = ay_min + (double)j / (NY - 1) * (ay_max - ay_min);
        sensor_p_tela(sx, sy, &a->tx, &a->ty);
        if (a->tx < 18) a->tx = 18;
        if (a->tx > W - 18) a->tx = W - 18;
        if (a->ty < 18) a->ty = 18;
        if (a->ty > H - 18) a->ty = H - 18;
    }
    atual = 0; fora = 0;
}
static void calcula(void) {
    err_med = err_max = der_med = der_max = 0;
    for (int k = 0; k < NA; k++) {
        Alvo *a = &al[k];
        double e = hypot(a->px - a->tx, a->py - a->ty), dr = hypot(a->rx - a->px, a->ry - a->py);
        err_med += e / NA; der_med += dr / NA; if (e > err_max) err_max = e;
        if (dr > der_max) der_max = dr;
        double tsx, tsy, psx, psy; tela_p_sensor(a->tx, a->ty, &tsx, &tsy); tela_p_sensor(a->px, a->py, &psx, &psy);
        int dx = (int)lround(tsx - psx), dy = (int)lround(tsy - psy);
        int base0 = tab_ok ? tab[k][0] : 0, base1 = tab_ok ? tab[k][1] : 0;
        novo[k][0] = base0 + dx; novo[k][1] = base1 + dy;
        for (int c = 0; c < 2; c++) { if (novo[k][c] > 60) novo[k][c] = 60; if (novo[k][c] < -60) novo[k][c] = -60; }
    }
    /* trava: escorregamento no espaço do sensor (vale em qualquer orientação); por nó, p90 dele e dos vizinhos + 4 */
    for (int k = 0; k < NA; k++) {
        double psx, psy, rsx, rsy; tela_p_sensor(al[k].px, al[k].py, &psx, &psy); tela_p_sensor(al[k].rx, al[k].ry, &rsx, &rsy);
        esc[k] = hypot(rsx - psx, rsy - psy);
    }
    for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
        double v[9]; int n = 0;
        for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) {
            int ii = i + a, jj = j + b; if (ii < 0 || jj < 0 || ii >= NX || jj >= NY) continue;
            double x = esc[jj * NX + ii]; int q = n++; while (q > 0 && v[q - 1] > x) { v[q] = v[q - 1]; q--; } v[q] = x; }
        double p90 = v[(int)ceil(0.9 * n) - 1];
        prop[j * NX + i] = p90 < 3 ? 0 : (int)fmin(40, ceil(p90) + 4);
    }
    FILE *f = fopen(MAPA, "w");
    if (f) {
        time_t t = time(NULL); char q[32]; strftime(q, sizeof q, "%d/%m/%Y %H:%M", localtime(&t));
        fprintf(f, "# Teste de toque %s; correção antes: %s; px da tela\nalvo_x,alvo_y,aperto_x,aperto_y,solta_x,solta_y,erro_px,deriva_px\n", q, tab_ok ? "ligada" : "desligada");
        for (int k = 0; k < NA; k++) { Alvo *a = &al[k];
            fprintf(f, "%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.1f,%.1f\n", a->tx, a->ty, a->px, a->py, a->rx, a->ry,
                    hypot(a->px - a->tx, a->py - a->ty), hypot(a->rx - a->px, a->ry - a->py)); }
        fclose(f);
    }
}
static void aplica(void) {
    FILE *f = fopen(CONF, "w");
    if (!f) { snprintf(aviso, sizeof aviso, "%s", _("Não consegui gravar no cartão (/mnt/sd).")); return; }
    fprintf(f, "%d,%d", NX, NY);
    for (int k = 0; k < NA; k++) fprintf(f, ",%d,%d", novo[k][0], novo[k][1]);
    fprintf(f, "\n"); fclose(f);
    if (est_sistema("toque-correcao aplicar") == 0) snprintf(aviso, sizeof aviso, "%s", _("Correção aplicada e salva. Meça de novo para conferir."));
    else snprintf(aviso, sizeof aviso, "%s", _("Salva no cartão, mas o driver não aceitou (kernel sem o patch?)."));
}

static void aplica_trava(void) {
    if (!trava_disp()) { snprintf(aviso, sizeof aviso, "%s", _("O driver não tem a trava (kernel sem o patch 0005).")); return; }
    char a[24], b[24]; trava_resumo(prop, 0, a, sizeof a); trava_resumo(prop, NY - 1, b, sizeof b);
    if (trava_grava(prop) == 0) snprintf(aviso, sizeof aviso, _("Trava aplicada e salva (fileira de cima: %s; de baixo: %s)."), a, b);
    else snprintf(aviso, sizeof aviso, "%s", _("Não consegui aplicar a trava."));
}

/* ---- dedos (evdev, protocolo B) ---- */
#define NS 10
static struct { int id, x, y, tem, novo, x0, y0; } dedo[NS]; static int slot;
static double ult[NS][2]; static int ult_ok[NS];
static cairo_surface_t *tinta;   /* desenho livre */
static const char *COR[NS] = {"#e53935", "#1e88e5", "#43a047", "#fb8c00", "#8e24aa", "#00897b", "#6d4c41", "#3949ab", "#c0ca33", "#d81b60"};
static void desenha(void);
static void ao_apertar(int s), ao_soltar(int s), ao_mover(int s);
static void le_evdev(void) {
    struct input_event e[64]; ssize_t n;
    while ((n = read(ev, e, sizeof e)) > 0) {
        for (int i = 0; i < n / (ssize_t)sizeof e[0]; i++) {
            if (e[i].type == EV_ABS) {
                if (e[i].code == ABS_MT_SLOT) slot = e[i].value >= 0 && e[i].value < NS ? e[i].value : 0;
                else if (e[i].code == ABS_MT_TRACKING_ID) {
                    if (e[i].value < 0) { if (dedo[slot].tem) { dedo[slot].tem = 0; ao_soltar(slot); } }
                    else { dedo[slot].id = e[i].value; dedo[slot].tem = 1; dedo[slot].novo = 1; }
                } else if (e[i].code == ABS_MT_POSITION_X) dedo[slot].x = e[i].value;
                else if (e[i].code == ABS_MT_POSITION_Y) dedo[slot].y = e[i].value;
            } else if (e[i].type == EV_SYN && e[i].code == SYN_REPORT) {
                for (int s = 0; s < NS; s++) if (dedo[s].tem) {
                    if (dedo[s].novo) { dedo[s].novo = 0; dedo[s].x0 = dedo[s].x; dedo[s].y0 = dedo[s].y; ao_apertar(s); }
                    else ao_mover(s);
                }
            }
        }
    }
}
static struct timespec t_aperto;
static double ms_desde(struct timespec *a) { struct timespec b; clock_gettime(CLOCK_MONOTONIC, &b); return (b.tv_sec - a->tv_sec) * 1e3 + (b.tv_nsec - a->tv_nsec) / 1e6; }
static void ao_apertar(int s) {
    clock_gettime(CLOCK_MONOTONIC, &t_aperto);
    if (tela == DESENHO) { sensor_p_tela(dedo[s].x, dedo[s].y, &ult[s][0], &ult[s][1]); ult_ok[s] = 1; desenha(); }
}
static void ao_mover(int s) {
    if (tela != DESENHO || !ult_ok[s]) return;
    double x, y; sensor_p_tela(dedo[s].x, dedo[s].y, &x, &y);
    cairo_t *c = cairo_create(tinta); est_cor(c, COR[s], 1); cairo_set_line_width(c, 5); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(c, ult[s][0], ult[s][1]); cairo_line_to(c, x, y); cairo_stroke(c); cairo_destroy(c);
    ult[s][0] = x; ult[s][1] = y; desenha();
}
static void ao_soltar(int s) {
    ult_ok[s] = 0;
    if (tela == MEDIR && atual < NA) {
        if (ms_desde(&t_aperto) > 3000) { trava_restaura(); tela = MENU; snprintf(aviso, sizeof aviso, "%s", _("Medição cancelada.")); desenha(); return; }
        Alvo *a = &al[atual];
        sensor_p_tela(dedo[s].x0, dedo[s].y0, &a->px, &a->py);
        sensor_p_tela(dedo[s].x, dedo[s].y, &a->rx, &a->ry);
        if (hypot(a->px - a->tx, a->py - a->ty) > 70) { fora = 1; desenha(); return; }   /* errou o alvo: de novo */
        a->feito = 1; fora = 0;
        if (++atual == NA) { trava_restaura(); calcula(); tela = RESULTADO; }
        desenha();
    } else if (tela == DESENHO) desenha();
}

/* ---- desenho ---- */
static void cabecalho(const char *t, const char *sub) {
    est_cor(cr, T.texto, 1); est_texto(cr, t, W / 2, 54, 24, 1, 1, W - 40);
    if (sub) { est_cor(cr, T.texto2, 1); est_texto(cr, sub, W / 2, 84, 14, 0, 1, W - 40); }
}
static void desenha(void) {
    cairo_push_group(cr); zonas_limpa();
    est_cor(cr, T.fundo1, 1); cairo_paint(cr);
    if (tela == MENU) {
        int nx = 0, ny = 0, c = correcao_ligada(&nx, &ny); char sub[120];
        if (c < 0) snprintf(sub, sizeof sub, "%s", _("Correção das bordas: indisponível (kernel sem o patch)"));
        else if (c) snprintf(sub, sizeof sub, _("Correção das bordas: ligada (grade %d×%d)"), nx, ny);
        else snprintf(sub, sizeof sub, "%s", _("Correção das bordas: desligada"));
        cabecalho(_("Teste de toque"), sub);
        {   int tv = le_trava(); char t2[120];
            snprintf(t2, sizeof t2, "%s", tv < 0 ? _("Trava do aperto: indisponível (kernel sem o patch)") : tv ? _("Trava do aperto: ligada") : _("Trava do aperto: desligada"));
            est_cor(cr, T.texto2, 1); est_texto(cr, t2, W / 2, 104, 13, 0, 1, W - 40); }
        double bw = W < 400 ? W - 40 : 340, bx = W / 2 - bw / 2, y = W < H ? 150 : 122;
        est_botao(cr, bx, y, bw, 54, _("Medir e calibrar as bordas"), T.destaque, 16); zona(bx, y, bw, 54, 1); y += 64;
        est_botao(cr, bx, y, bw, 54, _("Trava do aperto"), "#3d7bd9", 16); zona(bx, y, bw, 54, 40); y += 64;
        est_botao(cr, bx, y, bw, 54, _("Desenhar (vários dedos)"), "#5b7894", 16); zona(bx, y, bw, 54, 2); y += 64;
        if (c > 0) { est_botao(cr, bx, y, bw, 54, _("Desligar a correção"), T.perigo, 16); zona(bx, y, bw, 54, 3); }
        y += 64;
        est_botao(cr, bx, y, bw, 50, _("Sair"), "#8a9bb0", 16); zona(bx, y, bw, 50, 9);
        if (aviso[0]) { est_cor(cr, T.destaque, 1); est_texto(cr, aviso, W / 2, H - 14, 13, 1, 1, W - 20); }
    } else if (tela == MEDIR) {
        char t[64]; snprintf(t, sizeof t, _("Toque no centro do alvo  (%d de %d)"), atual + 1, NA);
        est_cor(cr, T.texto, 1); est_texto(cr, t, W / 2, H / 2 - 40, 18, 1, 1, W < H ? W - 90 : W - 200);
        est_cor(cr, fora ? T.perigo : T.texto2, 1);
        est_texto(cr, fora ? _("Longe do alvo: toque de novo") : _("Para cancelar: segure o dedo 3 s"), W / 2, H / 2 + 46, 13, fora, 1, W < H ? W - 90 : W - 200);
        for (int k = 0; k < atual; k++) { est_cor(cr, T.ok, 0.6); cairo_arc(cr, al[k].tx, al[k].ty, 4, 0, 2 * M_PI); cairo_fill(cr); }
        if (atual < NA) { Alvo *a = &al[atual];
            est_cor(cr, T.perigo, 1); cairo_set_line_width(cr, 2);
            cairo_arc(cr, a->tx, a->ty, 14, 0, 2 * M_PI); cairo_stroke(cr);
            cairo_move_to(cr, a->tx - 22, a->ty); cairo_line_to(cr, a->tx + 22, a->ty);
            cairo_move_to(cr, a->tx, a->ty - 22); cairo_line_to(cr, a->tx, a->ty + 22); cairo_stroke(cr);
            cairo_arc(cr, a->tx, a->ty, 3, 0, 2 * M_PI); cairo_fill(cr); }
    } else if (tela == RESULTADO) {
        /* setas: do aperto ao alvo (vermelho = erro); azul = deriva até soltar */
        for (int k = 0; k < NA; k++) { Alvo *a = &al[k];
            est_cor(cr, T.texto2, 0.7); cairo_arc(cr, a->tx, a->ty, 4, 0, 2 * M_PI); cairo_fill(cr);
            cairo_set_line_width(cr, 2);
            /* setas 3× maiores que o erro real, para enxergar */
            double ex = a->tx + 3 * (a->px - a->tx), ey = a->ty + 3 * (a->py - a->ty);
            est_cor(cr, "#e53935", 1); cairo_move_to(cr, a->tx, a->ty); cairo_line_to(cr, ex, ey); cairo_stroke(cr);
            est_cor(cr, "#1e88e5", 1); cairo_move_to(cr, ex, ey); cairo_line_to(cr, ex + 3 * (a->rx - a->px), ey + 3 * (a->ry - a->py)); cairo_stroke(cr); }
        char l1[160], l2[160];
        snprintf(l1, sizeof l1, _("Erro no aperto: médio %s px, máximo %s px"), idioma_dec(err_med, 1), idioma_dec(err_max, 0));
        snprintf(l2, sizeof l2, _("Deriva até soltar: média %s px, máxima %s px (a correção não muda a deriva)"), idioma_dec(der_med, 1), idioma_dec(der_max, 0));
        int ret = W < H;   /* retrato: painel mais estreito, botões um por linha */
        double pw = ret ? W - 24 : 560, ph = ret ? 380 : 244, py = H / 2 - ph / 2, px = W / 2 - pw / 2;
        est_cor(cr, T.cartao, 0.94); est_ret(cr, px, py, pw, ph, 14); cairo_fill(cr);
        est_cor(cr, T.texto, 1); est_texto(cr, _("Resultado"), W / 2, py + 30, 18, 1, 1, pw - 20);
        est_texto(cr, l1, W / 2, py + 58, 13, 0, 1, pw - 20); est_cor(cr, T.texto2, 1); est_texto(cr, l2, W / 2, py + 80, 11.5, 0, 1, pw - 20);
        est_texto(cr, _("Setas 3× maiores: vermelho = erro no aperto, azul = deriva. Mapa em /mnt/sd/toque-mapa.csv"), W / 2, py + 100, 11, 0, 1, pw - 20);
        {   char a[24], b[24], l3[160]; trava_resumo(prop, 0, a, sizeof a); trava_resumo(prop, NY - 1, b, sizeof b);
            snprintf(l3, sizeof l3, _("Trava sugerida: fileira de cima %s, de baixo %s"), a, b);
            est_cor(cr, T.texto, 1); est_texto(cr, l3, W / 2, py + 122, 12.5, 0, 1, pw - 20); }
        if (ret) {   /* Aplicar no alto (o mais usado), longe da borda de baixo */
            double bw = pw - 40, bx = px + 20;
            est_botao(cr, bx, py + 140, bw, 50, _("Aplicar correção"), T.ok, 15); zona(bx, py + 140, bw, 50, 21);
            est_botao(cr, bx, py + 200, bw, 50, _("Aplicar trava"), "#3d7bd9", 15); zona(bx, py + 200, bw, 50, 22);
            est_botao(cr, bx, py + 260, bw, 50, _("Medir de novo"), "#5b7894", 14); zona(bx, py + 260, bw, 50, 1);
            est_botao(cr, bx, py + 320, bw, 50, _("Descartar"), "#8a9bb0", 14); zona(bx, py + 320, bw, 50, 20);
        } else {
            double bw = (pw - 52) / 2;
            est_botao(cr, px + 16, py + 138, bw, 46, _("Aplicar correção"), T.ok, 15); zona(px + 16, py + 138, bw, 46, 21);
            est_botao(cr, px + pw - 16 - bw, py + 138, bw, 46, _("Aplicar trava"), "#3d7bd9", 15); zona(px + pw - 16 - bw, py + 138, bw, 46, 22);
            est_botao(cr, px + 16, py + 190, bw, 42, _("Descartar"), "#8a9bb0", 14); zona(px + 16, py + 190, bw, 42, 20);
            est_botao(cr, px + pw - 16 - bw, py + 190, bw, 42, _("Medir de novo"), "#5b7894", 14); zona(px + pw - 16 - bw, py + 190, bw, 42, 1);
        }
    } else if (tela == TRAVA) {
        int ret = W < H;
        cabecalho(_("Trava do aperto"), _("Raio em que o toque fica preso no ponto do aperto"));
        /* mapa da tela na orientação atual: um ponto por nó do sensor, tamanho = raio */
        double mw = ret ? 180 : 300, mh = ret ? 300 : 180, mx0 = ret ? W / 2 - mw / 2 : 24, my0 = 108, pad = 24;
        est_cor(cr, T.cartao, 1); est_ret(cr, mx0, my0, mw, mh, 10); cairo_fill(cr);
        for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
            double sx = ax_min + (double)i / (NX - 1) * (ax_max - ax_min), sy = ay_min + (double)j / (NY - 1) * (ay_max - ay_min), x, y;
            sensor_p_tela(sx, sy, &x, &y); x = mx0 + pad + x / W * (mw - 2 * pad); y = my0 + pad + y / H * (mh - 2 * pad);
            int v = trv[j * NX + i];
            est_cor(cr, v ? T.destaque : T.texto2, v ? 0.35 + 0.6 * fmin(1, v / 40.0) : 0.5);
            cairo_arc(cr, x, y, 3 + v * 0.35, 0, 2 * M_PI); cairo_fill(cr);
            /* número da fileira do lado de fora do mapa, junto ao nó i=0 (o lado muda com a orientação) */
            if (i == 0) { char n[8]; snprintf(n, sizeof n, "%d", j + 1); est_cor(cr, T.texto, 1);
                double ox = rot == 0 ? -17 : rot == 3 ? 17 : 0, oy = rot == 1 ? 21 : rot == 2 ? -14 : 4;
                est_texto(cr, n, x + ox, y + oy, 11, 1, 1, 30); }
        }
        /* fileiras do sensor (numeradas no mapa) com − valor + */
        static const char *NOME[NY] = {N_("1 · borda de cima"), N_("2 · alto"), N_("3 · meio"), N_("4 · baixo"), N_("5 · borda de baixo")};
        double rx0 = ret ? 16 : 348, rw = ret ? W - 32 : W - 348 - 20, ry0 = ret ? my0 + mh + 14 : 104, rh = ret ? 52 : 56;
        for (int j = 0; j < NY; j++) {
            double y = ry0 + j * rh; char v[24]; trava_resumo(trv, j, v, sizeof v);
            est_cor(cr, T.texto, 1); est_texto(cr, _(NOME[j]), rx0, y + rh / 2 - 2, 13.5, 1, 0, rw - 190);
            est_cor(cr, T.texto2, 1); est_texto(cr, v, rx0, y + rh / 2 + 14, 11.5, 0, 0, rw - 190);
            est_botao(cr, rx0 + rw - 176, y + 4, 60, rh - 8, "−", "#5b7894", 20); zona(rx0 + rw - 184, y, 76, rh, 41 + j);
            est_botao(cr, rx0 + rw - 60, y + 4, 60, rh - 8, "+", "#5b7894", 20); zona(rx0 + rw - 68, y, 76, rh, 51 + j);
        }
        est_cor(cr, T.texto2, 1);
        est_texto(cr, _("Fileiras do sensor (números no mapa; nomes como em paisagem). Cada toque em − + muda 2 px."), W / 2, H - 82, 11.5, 0, 1, W - 30);
        double bw = (W - 50) / 4, by = H - 66;
        est_botao(cr, 10, by, bw, 50, _("Salvar"), T.ok, 14); zona(10, by, bw, 50, 60);
        est_botao(cr, 20 + bw, by, bw, 50, _("Padrão"), "#5b7894", 14); zona(20 + bw, by, bw, 50, 61);
        est_botao(cr, 30 + 2 * bw, by, bw, 50, _("Desligar"), T.perigo, 14); zona(30 + 2 * bw, by, bw, 50, 62);
        est_botao(cr, 40 + 3 * bw, by, bw, 50, _("Voltar"), "#8a9bb0", 14); zona(40 + 3 * bw, by, bw, 50, 63);
        if (aviso[0]) { est_cor(cr, T.destaque, 1); est_texto(cr, aviso, W / 2, H - 100, 12, 1, 1, W - 20); }
    } else {   /* DESENHO */
        cairo_set_source_surface(cr, tinta, 0, 0); cairo_paint(cr);
        int n = 0; for (int s = 0; s < NS; s++) if (dedo[s].tem) { n++;
            double x, y; sensor_p_tela(dedo[s].x, dedo[s].y, &x, &y); est_cor(cr, COR[s], 0.35); cairo_arc(cr, x, y, 26, 0, 2 * M_PI); cairo_fill(cr); }
        char t[48]; snprintf(t, sizeof t, _n("%d dedo", "%d dedos", n), n);
        est_cor(cr, T.texto2, 1); est_texto(cr, t, W / 2, 30, 14, 1, 1, 200);
        double bw = W < 400 ? (W - 50) / 2 : 160;   /* longe da faixa de baixo do sensor (a que mais erra) */
        est_botao(cr, W / 2 - bw - 10, H - 66, bw, 50, _("Limpar"), "#5b7894", 14); zona(W / 2 - bw - 10, H - 66, bw, 50, 30);
        est_botao(cr, W / 2 + 10, H - 66, bw, 50, _("Voltar"), "#8a9bb0", 14); zona(W / 2 + 10, H - 66, bw, 50, 31);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static void ao_sinal(int sg) { (void)sg; trava_restaura(); unlink("/tmp/calibrando"); _exit(0); }   /* morto no meio da medição */
static void limpa_tinta(void) { cairo_t *c = cairo_create(tinta); est_cor(c, T.fundo1, 1); cairo_paint(c); cairo_destroy(c); }

static void toque(int z) {
    switch (z) {
    case 1: aviso[0] = 0; le_tabela(); trava_suspende(); prepara_alvos(); tela = MEDIR; break;
    case 2: aviso[0] = 0; limpa_tinta(); tela = DESENHO; break;
    case 3: est_sistema("toque-correcao desligar"); snprintf(aviso, sizeof aviso, "%s", _("Correção desligada (também no próximo boot).")); break;
    case 9: trava_restaura(); unlink("/tmp/calibrando"); exit(0);
    case 20: tela = MENU; snprintf(aviso, sizeof aviso, "%s", _("Medição descartada (o mapa ficou no cartão).")); break;
    case 21: aplica(); tela = MENU; break;
    case 22: aplica_trava(); tela = MENU; break;
    case 40: aviso[0] = 0; if (le_trava() < 0) { snprintf(aviso, sizeof aviso, "%s", _("O driver não tem a trava (kernel sem o patch 0005).")); break; } trv_mexeu = 0; tela = TRAVA; break;
    case 41: case 42: case 43: case 44: case 45: case 51: case 52: case 53: case 54: case 55: {
        int j = (z % 10) - 1, dlt = z < 50 ? -2 : 2;
        for (int i = 0; i < NX; i++) { int *v = &trv[j * NX + i]; *v += dlt; if (*v < 0) *v = 0; if (*v > 40) *v = 40; }
        trv_mexeu = 1; aviso[0] = 0; break; }
    case 60: snprintf(aviso, sizeof aviso, "%s", trava_grava(trv) == 0 ? _("Trava salva e aplicada.") : _("Não consegui salvar a trava.")); trv_mexeu = 0; break;
    case 61: est_sistema("toque-correcao trava-padrao"); le_trava(); trv_mexeu = 0; snprintf(aviso, sizeof aviso, "%s", _("Trava de volta ao padrão.")); break;
    case 62: est_sistema("toque-correcao trava-desligar"); memset(trv, 0, sizeof trv); trv_mexeu = 0; snprintf(aviso, sizeof aviso, "%s", _("Trava desligada (também no próximo boot).")); break;
    case 63: tela = MENU; if (trv_mexeu) snprintf(aviso, sizeof aviso, "%s", _("Mudanças da trava não salvas.")); else aviso[0] = 0; break;
    case 30: limpa_tinta(); break;
    case 31: tela = MENU; break;
    }
    desenha();
}

int main(void) {
    if (getenv("TOQUE_PNG")) {   /* prévia */
        tema_carrega(); idioma_inicia("teste-toque"); le_rotacao();
        if (rot == 1 || rot == 2) { W = 480; H = 800; }
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); tinta = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
        const char *t = getenv("TOQUE_TELA"); prepara_alvos();
        if (t && !strcmp(t, "medir")) { tela = MEDIR; atual = 12; }
        else if (t && !strcmp(t, "resultado")) {
            for (int k = 0; k < NA; k++) { int b = al[k].ty > H - 80; al[k].px = al[k].tx + (b ? 6 : 2); al[k].py = al[k].ty + (b ? -18 : 3); al[k].rx = al[k].px; al[k].ry = al[k].py + (b ? 14 : 1); }
            tela = RESULTADO; err_med = 7.2; err_max = 19; der_med = 4.1; der_max = 14;
            for (int k = 0; k < NA; k++) prop[k] = k >= 4 * NX ? 30 : k >= 3 * NX ? 22 : (k % NX == 0 || k % NX == NX - 1 || k < NX) ? 12 : 0; }
        else if (t && !strcmp(t, "desenho")) { tela = DESENHO; limpa_tinta(); }
        else if (t && !strcmp(t, "trava")) { tela = TRAVA; memcpy(trv, TRAVA_PADRAO, sizeof trv); }
        desenha(); cairo_surface_write_to_png(sup, getenv("TOQUE_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    if (est_ja_aberto(d, "teste-toque")) return 0;
    tema_carrega(); idioma_inicia("teste-toque");
    int s = DefaultScreen(d); W = DisplayWidth(d, s); H = DisplayHeight(d, s);
    le_matriz(); abre_evdev(); le_rotacao();
    signal(SIGTERM, ao_sinal); signal(SIGINT, ao_sinal); signal(SIGHUP, ao_sinal);
    XSetWindowAttributes a = {0}; a.override_redirect = True;
    win = XCreateWindow(d, RootWindow(d, s), 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect, &a);
    est_janela_app(d, win, _("Teste de toque"), "teste-toque");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask);
    { FILE *fc = fopen("/tmp/calibrando", "w"); if (fc) fclose(fc); }   /* esconde os botões flutuantes */
    XMapRaised(d, win);
    XGrabPointer(d, win, False, ButtonPressMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, s), W, H); cr = cairo_create(sup);
    tinta = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); limpa_tinta();
    if (ev < 0) snprintf(aviso, sizeof aviso, "%s", _("Não achei o toque (silead_ts) em /dev/input."));
    int xf = ConnectionNumber(d), alvo = -1;
    for (;;) {
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (e.type == Expose && !e.xexpose.count) desenha();
            /* botões pelo X (zona no aperto e na soltura: igual ao resto do sistema). Na medição, só o evdev conta. */
            else if (e.type == ButtonPress && tela != MEDIR) alvo = zona_em(e.xbutton.x, e.xbutton.y);
            else if (e.type == ButtonRelease && tela != MEDIR) {
                int z = zona_em(e.xbutton.x, e.xbutton.y);
                if (z >= 0 && z == alvo && !(z == 1 && ev < 0)) toque(z);
                alvo = -1;
            }
        }
        fd_set fs; FD_ZERO(&fs); FD_SET(xf, &fs); if (ev >= 0) FD_SET(ev, &fs);
        if (select((ev > xf ? ev : xf) + 1, &fs, NULL, NULL, NULL) > 0 && ev >= 0 && FD_ISSET(ev, &fs)) le_evdev();
    }
}
