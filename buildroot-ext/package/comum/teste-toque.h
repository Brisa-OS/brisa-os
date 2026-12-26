/*
 * teste-toque.h — base dos testes automáticos dos apps (Brisa Notas/Tarefas, 21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Só cabeçalho, para programas de teste (<app>-teste) que rodam NO TABLET por SSH (DISPLAY=:0) ou no PC num Xvfb.
 *   - toque: touchscreen virtual pelo uinput (mesmas faixas do silead, mapa pelas matrizes do X, como o brisa-texto-teste);
 *     sem /dev/uinput (PC, Xvfb) ou com TOQUE=xtest: XTest (ponteiro). tt_toque, tt_arrasta;
 *   - toque longo: tt_longo segura o botão 1 e manda o botão 3 (é o que o brisa-texto faz nos apps NATIVOS);
 *   - teclas: tt_digita("texto com acentos\n") pelo XTest (letra sem tecla no mapa ganha um keycode livre);
 *   - estado do app: o app grava <APP>_ESTADO (chave=valor + "z id cx cy w h"); tt_est, tt_zona, tt_espera;
 *   - relatório: tt_passo(id, desc, ok, detalhe) → PASSOU/FALHOU em /tmp/<app>-teste.txt; tt_pula para o que não dá
 *     para medir ali (não conta); capturas PNG em /tmp/<app>-teste/;
 *   - custo: tt_cpu_ticks(pid) (utime+stime), tt_rss_kb(pid), tt_forks() (processes de /proc/stat).
 */
#ifndef TESTE_TOQUE_H
#define TESTE_TOQUE_H
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <X11/XKBlib.h>
#include <cairo/cairo.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static Display *tt_d; static Window tt_raiz; static int tt_W, tt_H;
static FILE *tt_rel; static int tt_ok, tt_falha, tt_pulos, tt_n;
static char tt_dir[256], tt_estado[300];

static void tt_ms(int t) { usleep(t * 1000); }
static double tt_agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static __attribute__((format(printf, 1, 2))) void tt_anota(const char *fmt, ...) {
    va_list a; va_start(a, fmt); if (tt_rel) { vfprintf(tt_rel, fmt, a); fflush(tt_rel); } va_end(a);
    va_start(a, fmt); vfprintf(stdout, fmt, a); va_end(a); fflush(stdout);
}
static int tt_erro_x(Display *dp, XErrorEvent *e) { (void)dp; (void)e; return 0; }
static void tt_png(const char *nome) {
    XImage *im = XGetImage(tt_d, tt_raiz, 0, 0, tt_W, tt_H, AllPlanes, ZPixmap); if (!im) return;
    cairo_format_t f = im->bits_per_pixel == 16 ? CAIRO_FORMAT_RGB16_565 : CAIRO_FORMAT_RGB24;
    cairo_surface_t *s = cairo_image_surface_create_for_data((unsigned char *)im->data, f, tt_W, tt_H, im->bytes_per_line);
    char p[400]; snprintf(p, sizeof p, "%s/%02d-%s.png", tt_dir, tt_n, nome);
    cairo_surface_write_to_png(s, p); cairo_surface_destroy(s); XDestroyImage(im);
}
static __attribute__((format(printf, 4, 5))) int tt_passo(const char *id, const char *desc, int ok, const char *fmt, ...) {
    char det[600] = ""; va_list a; va_start(a, fmt); vsnprintf(det, sizeof det, fmt, a); va_end(a);
    tt_n++; if (ok) tt_ok++; else tt_falha++;
    tt_anota("%-5s %-7s %s%s%s\n", id, ok ? "PASSOU" : "FALHOU", desc, det[0] ? " — " : "", det);
    if (!ok) { char n[64]; snprintf(n, sizeof n, "falha-%s", id); tt_png(n); }
    return ok;
}
static void tt_pula(const char *id, const char *desc, const char *motivo) { tt_pulos++; tt_anota("%-5s %-7s %s — %s\n", id, "PULADO", desc, motivo); }

/* ---------------- estado do app ---------------- */
static char *tt_est_buf;
static pid_t tt_app;   /* app sob teste (o teste põe depois de lançar): o tt_est_le espera ele ficar quieto */
static long tt_cpu_ticks(pid_t p);
static void tt_est_le_bruto(void) { free(tt_est_buf); tt_est_buf = NULL; FILE *f = fopen(tt_estado, "r"); if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); tt_est_buf = malloc(n + 1);
    size_t r = fread(tt_est_buf, 1, n, f); tt_est_buf[r] = 0; fclose(f); }
/* espera o app terminar de processar o que mandamos (no A13 os eventos atrasam): estado sem mudar e CPU do app parada
   por 400 ms seguidos (até maxms) */
static void tt_quieto(int maxms) {
    double fim = tt_agora() + maxms / 1000.0, desde = tt_agora(); struct stat st; long long assin = -1; long cpu = -1;
    while (tt_agora() < fim) {
        long long a = stat(tt_estado, &st) == 0 ? (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec + st.st_size : 0;
        long c = tt_app > 0 ? tt_cpu_ticks(tt_app) : 0;
        if (a != assin || c != cpu) { assin = a; cpu = c; desde = tt_agora(); }
        else if (tt_agora() - desde >= 0.4) return;
        tt_ms(50);
    }
}
/* coerência com o X (21/12, A13): o teclado abre/fecha depois (o "teclado esconder" espera 0,7 s) e o Matchbox
   encolhe/estica a janela do app depois disso; sem esperar, o teste tocava nas zonas do tamanho velho.
   Coerente = teclado (svkbd/brisa-teclado) visível conforme o "teclado=" publicado e janela do app (tt_classe)
   do tamanho W×H publicado */
static const char *tt_classe;
static int tt_janelas_classe(const char *classe, Window *out, int max);
static int tt_coerente(void) {
    if (!tt_classe || !tt_est_buf) return 1;
    Window w[4]; int n = tt_janelas_classe(tt_classe, w, 4);
    if (n == 1) { XWindowAttributes a; int W = 0, H = 0; const char *l;
        if ((l = strstr(tt_est_buf, "\nW="))) W = atoi(l + 3);
        if ((l = strstr(tt_est_buf, "\nH="))) H = atoi(l + 3);
        if (W > 0 && H > 0 && XGetWindowAttributes(tt_d, w[0], &a) && (a.width != W || a.height != H)) return 0; }
    const char *t = strstr(tt_est_buf, "\nteclado=");
    if (t && !access("/usr/bin/teclado", X_OK)) { int quer = t[9] == '1'; Window k[2];
        int tem = tt_janelas_classe("svkbd", k, 2) + tt_janelas_classe("brisa-teclado", k, 2) > 0;
        if (quer != tem) return 0; }
    return 1;
}
static void tt_est_le(void) {
    XSync(tt_d, False); tt_quieto(4000); tt_est_le_bruto();
    double fim = tt_agora() + 4;   /* teclado/janela ainda mudando: espera assentar (até 4 s) */
    while (!tt_coerente() && tt_agora() < fim) { tt_ms(100); XSync(tt_d, False); tt_quieto(2000); tt_est_le_bruto(); }
}
/* valor da chave (no buffer lido por último; "" se não há) */
static const char *tt_est(const char *k) {
    static char v[16][512]; static int r; char *o = v[r++ & 15]; o[0] = 0;
    size_t n = strlen(k);
    for (const char *l = tt_est_buf; l && *l; ) {
        const char *fim = strchr(l, '\n'); size_t ln = fim ? (size_t)(fim - l) : strlen(l);
        if (ln > n && !strncmp(l, k, n) && l[n] == '=') { size_t m = ln - n - 1; if (m > 511) m = 511; memcpy(o, l + n + 1, m); o[m] = 0; break; }
        l = fim ? fim + 1 : NULL;
    }
    return o;
}
static int tt_est_int(const char *k) { return atoi(tt_est(k)); }
static int tt_zona(int id, int *x, int *y) {   /* centro da zona NA TELA (soma a origem da janela); 0 se não existe */
    char pref[32]; int n = snprintf(pref, sizeof pref, "z %d ", id); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    for (const char *l = tt_est_buf; l && *l; ) {
        if (!strncmp(l, pref, n)) { double cx, cy; if (sscanf(l + n, "%lf %lf", &cx, &cy) == 2) { *x = (int)cx + ox; *y = (int)cy + oy; return 1; } }
        l = strchr(l, '\n'); if (l) l++;
    }
    return 0;
}
/* espera chave == valor (relendo o estado) até t ms */
static int tt_espera(const char *k, const char *v, int t) {
    double fim = tt_agora() + t / 1000.0;
    do { tt_est_le_bruto(); if (!strcmp(tt_est(k), v)) { tt_est_le(); return 1; } tt_ms(60); } while (tt_agora() < fim);
    return 0;
}

/* ---------------- toque virtual (uinput) ou XTest ---------------- */
#define TT_DEV "brisa-teste-toque"
static int tt_ui = -1, tt_ax0, tt_ax1 = 4095, tt_ay0, tt_ay1 = 4095, tt_tid = 300;
static double tt_Ci[6]; static int tt_cx, tt_cy;
static int tt_xtest = 1;
static void tt_emite(int t, int c, int v) { struct input_event e; memset(&e, 0, sizeof e); e.type = t; e.code = c; e.value = v; if (write(tt_ui, &e, sizeof e) < 0) {} }
static void tt_syn(void) { tt_emite(EV_SYN, SYN_REPORT, 0); }
static void tt_abs(int code, int mn, int mx) {
    struct uinput_abs_setup s; memset(&s, 0, sizeof s); s.code = code; s.absinfo.minimum = mn; s.absinfo.maximum = mx;
    ioctl(tt_ui, UI_SET_ABSBIT, code); ioctl(tt_ui, UI_ABS_SETUP, &s);
}
#include <X11/extensions/XInput2.h>
static int tt_prop9(int dev, const char *nome, double *m) {
    Atom a = XInternAtom(tt_d, nome, True); if (a == None) return 0;
    Atom tipo; int fmt; unsigned long n, resto; unsigned char *v = NULL;
    if (XIGetProperty(tt_d, dev, a, 0, 9, False, AnyPropertyType, &tipo, &fmt, &n, &resto, &v) != Success || !v) return 0;
    int ok = fmt == 32 && n == 9; if (ok) for (int i = 0; i < 9; i++) m[i] = ((float *)v)[i];
    XFree(v); return ok;
}
static void tt_bruto(int sx, int sy, int *rx, int *ry) {
    double x = sx - tt_cx, y = sy - tt_cy;
    double nx = tt_Ci[0] * x + tt_Ci[1] * y + tt_Ci[2], ny = tt_Ci[3] * x + tt_Ci[4] * y + tt_Ci[5];
    *rx = tt_ax0 + (int)lround(nx * (tt_ax1 - tt_ax0)); *ry = tt_ay0 + (int)lround(ny * (tt_ay1 - tt_ay0));
    if (*rx < tt_ax0) *rx = tt_ax0;
    if (*rx > tt_ax1) *rx = tt_ax1;
    if (*ry < tt_ay0) *ry = tt_ay0;
    if (*ry > tt_ay1) *ry = tt_ay1;
}
/* 26/12: o toque virtual não passa pelo silead_ts que o standby-tela lê; avisa-o como faz o controle virtual dos jogos
   (SIGUSR1 = atividade: recomeça o tempo da tela e acelera a CPU como num toque de verdade) */
static void tt_avisa_standby(void) {
    static pid_t sp = -1; if (sp < 0) { sp = 0; FILE *f = fopen("/tmp/standby-tela.pid", "r"); if (f) { int v; if (fscanf(f, "%d", &v) == 1) sp = v; fclose(f); } }
    if (sp > 0 && kill(sp, SIGUSR1) < 0) sp = 0;
}
static void tt_baixa(int x, int y) {
    tt_avisa_standby();
    if (tt_xtest) { XTestFakeMotionEvent(tt_d, -1, x, y, 0); XTestFakeButtonEvent(tt_d, 1, True, 0); XSync(tt_d, False); return; }
    int rx, ry; tt_bruto(x, y, &rx, &ry);
    tt_emite(EV_ABS, ABS_MT_SLOT, 0); tt_emite(EV_ABS, ABS_MT_TRACKING_ID, ++tt_tid);
    tt_emite(EV_ABS, ABS_MT_POSITION_X, rx); tt_emite(EV_ABS, ABS_MT_POSITION_Y, ry);
    tt_emite(EV_KEY, BTN_TOUCH, 1); tt_emite(EV_ABS, ABS_X, rx); tt_emite(EV_ABS, ABS_Y, ry); tt_syn();
}
static void tt_move(int x, int y) {
    if (tt_xtest) { XTestFakeMotionEvent(tt_d, -1, x, y, 0); XSync(tt_d, False); return; }
    int rx, ry; tt_bruto(x, y, &rx, &ry);
    tt_emite(EV_ABS, ABS_MT_POSITION_X, rx); tt_emite(EV_ABS, ABS_MT_POSITION_Y, ry); tt_emite(EV_ABS, ABS_X, rx); tt_emite(EV_ABS, ABS_Y, ry); tt_syn();
}
static void tt_sobe(void) {
    if (tt_xtest) { XTestFakeButtonEvent(tt_d, 1, False, 0); XSync(tt_d, False); return; }
    tt_emite(EV_ABS, ABS_MT_TRACKING_ID, -1); tt_emite(EV_KEY, BTN_TOUCH, 0); tt_syn();
}
static void tt_toque(int x, int y) { tt_baixa(x, y); tt_ms(90); tt_sobe(); tt_ms(380); }
static void tt_arrasta(int x0, int y0, int x1, int y1, int t) {
    tt_baixa(x0, y0); tt_ms(120);
    int n = t / 20; if (n < 1) n = 1;
    for (int i = 1; i <= n; i++) { tt_move(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n); tt_ms(20); }
    tt_ms(150); tt_sobe(); tt_ms(400);
}
/* 23/12 (NO6, toque × rolagem): deslize em ms (passos de 20 ms, solta logo no fim) e segurar parado */
static __attribute__((unused)) void tt_desliza(int x, int y, int dx, int dy, int ms) {
    tt_baixa(x, y); tt_ms(40);
    int n = ms / 20; if (n < 1) n = 1;
    for (int i = 1; i <= n; i++) { tt_move(x + dx * i / n, y + dy * i / n); tt_ms(20); }
    tt_sobe(); tt_ms(450);
}
static __attribute__((unused)) void tt_segura(int x, int y, int ms) { tt_baixa(x, y); tt_ms(ms); tt_sobe(); tt_ms(450); }
/* gestos de rolagem que NUNCA podem abrir o item sob (x, y) — todos abriam com a regra antiga ("dedo escorregou" até
   30–40 px, só o eixo da rolagem contava): deslize de lado 60 px, diagonal 10+10 px (14 px), segurar parado 600 ms
   (o brisa-texto só dispara aos 700) e a rolagem com "soluço" do touch. abriu() diz se o item abriu e, se abriu, volta à
   lista. Devolve quantos abriram. */
static __attribute__((unused)) int tt_gestos_fantasma(int x, int y, int (*abriu)(void), char *det, size_t n) {
    static const char *nome[] = {"lado 60 px", "diagonal 14 px", "segurar 600 ms", "rolagem com soluço"};
    int abriram = 0; det[0] = 0;
    for (int k = 0; k < 4; k++) {
        if (k == 0) tt_desliza(x - 30, y, 60, 0, 200);
        else if (k == 1) tt_desliza(x, y, 10, 10, 160);
        else if (k == 2) tt_segura(x, y, 600);
        else {   /* o touch "solta" e "aperta" de novo no fim de uma rolagem (Arquivos, 16/12): o pedaço novo é curto e parado */
            tt_baixa(x, y + 40); tt_ms(40);
            for (int i = 1; i <= 8; i++) { tt_move(x, y + 40 - 10 * i); tt_ms(20); }
            tt_sobe(); tt_ms(60); tt_baixa(x, y - 40); tt_ms(80); tt_sobe(); tt_ms(450);
        }
        int a = abriu(); abriram += a;
        size_t l = strlen(det); snprintf(det + l, n - l, "%s%s: %s", l ? "; " : "", nome[k], a ? "ABRIU" : "não abriu");
    }
    return abriram;
}
/* passo "nada abre sem querer" genérico (23/12, est_toque_eh_clique): acha um item da lista (zonas id0..id1-1) fora da
   faixa de baixo, faz os 4 gestos de rolagem e confere que a chave de estado k continua v; se mudou, conta e chama volta().
   curto=1: no fim, um toque curto e parado TEM de abrir (k muda). */
static const char *tt_fx_k, *tt_fx_v; static void (*tt_fx_volta)(void);
static __attribute__((unused)) int tt_fx_abriu(void) {
    tt_ms(350); tt_est_le();
    if (!strcmp(tt_est(tt_fx_k), tt_fx_v)) return 0;
    if (tt_fx_volta) tt_fx_volta();
    tt_espera(tt_fx_k, tt_fx_v, 4000); tt_ms(300); return 1;
}
static __attribute__((unused)) int tt_fx_item(int id0, int id1, int *x, int *y) {
    tt_est_le();
    for (int id = id0; id < id1; id++) if (tt_zona(id, x, y) && *y > 70 && *y < tt_H - 130) return id;
    for (int id = id0; id < id1; id++) if (tt_zona(id, x, y) && *y > 70 && *y < tt_H - 95) return id;   /* ainda fora da faixa de 90 px */
    return 0;
}
static __attribute__((unused)) void tt_passo_fantasma(const char *pid, const char *oque, int id0, int id1, const char *k, const char *v, void (*volta)(void), int curto) {
    char det[400], desc[200]; int x, y, id;
    tt_fx_k = k; tt_fx_v = v; tt_fx_volta = volta;
    snprintf(desc, sizeof desc, "rolar/segurar nunca abre %s%s", oque, curto ? "; toque curto abre" : "");
    if (!(id = tt_fx_item(id0, id1, &x, &y))) { tt_pula(pid, desc, "nenhum item fora da faixa de baixo"); return; }
    int n = tt_gestos_fantasma(x, y, tt_fx_abriu, det, sizeof det), c = -1;
    if (curto) { int x2, y2; c = tt_fx_item(id0, id1, &x2, &y2) ? (tt_toque(x2, y2), tt_fx_abriu()) : 0; }
    tt_passo(pid, desc, n == 0 && c != 0, "item %d em (%d,%d): %s%s", id, x, y, det, c < 0 ? "" : c ? "; toque curto: abriu" : "; toque curto: NÃO abriu");
}
/* toque longo como o brisa-texto entrega aos apps NATIVOS: dedo (botão 1) na tela + botão 3; arrastar (dx) antes de soltar */
static void tt_longo(int x, int y, int dx, int dy) {
    tt_baixa(x, y); tt_ms(150);
    XTestFakeMotionEvent(tt_d, -1, x, y, 0); XTestFakeButtonEvent(tt_d, 3, True, 0); XTestFakeButtonEvent(tt_d, 3, False, 0); XSync(tt_d, False);
    tt_ms(300);
    if (dx || dy) for (int i = 1; i <= 10; i++) { tt_move(x + dx * i / 10, y + dy * i / 10); tt_ms(30); }
    tt_ms(200); tt_sobe(); tt_ms(450);
}
/* (re)monta o mapa tela → bruto com as matrizes ATUAIS do dispositivo virtual (calibração e rotação); 0 se não achou.
   23/12 (calibra-teste): o app sob teste pode trocar a matriz do dispositivo no meio do teste; chame de novo depois. */
static int tt_remapeia(void) {
    double CAL[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, CTM[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; int achou = 0;
    int n; XIDeviceInfo *di = XIQueryDevice(tt_d, XIAllDevices, &n);
    for (int i = 0; di && i < n; i++)
        if (!strcmp(di[i].name, TT_DEV) && di[i].use != XIMasterPointer) {
            tt_prop9(di[i].deviceid, "libinput Calibration Matrix", CAL); tt_prop9(di[i].deviceid, "Coordinate Transformation Matrix", CTM); achou = 1; break;
        }
    if (di) XIFreeDeviceInfo(di);
    if (!achou) return 0;
    double M[6], C[6];
    M[0] = CTM[0] * CAL[0] + CTM[1] * CAL[3]; M[1] = CTM[0] * CAL[1] + CTM[1] * CAL[4]; M[2] = CTM[0] * CAL[2] + CTM[1] * CAL[5] + CTM[2];
    M[3] = CTM[3] * CAL[0] + CTM[4] * CAL[3]; M[4] = CTM[3] * CAL[1] + CTM[4] * CAL[4]; M[5] = CTM[3] * CAL[2] + CTM[4] * CAL[5] + CTM[5];
    C[0] = M[0] * tt_W; C[1] = M[1] * tt_W; C[2] = M[2] * tt_W; C[3] = M[3] * tt_H; C[4] = M[4] * tt_H; C[5] = M[5] * tt_H;
    double det = C[0] * C[4] - C[1] * C[3];
    if (fabs(det) < 1e-9) return 0;
    tt_Ci[0] = C[4] / det; tt_Ci[1] = -C[1] / det; tt_Ci[3] = -C[3] / det; tt_Ci[4] = C[0] / det;
    tt_Ci[2] = -(tt_Ci[0] * C[2] + tt_Ci[1] * C[5]); tt_Ci[5] = -(tt_Ci[3] * C[2] + tt_Ci[4] * C[5]);
    return 1;
}
static int tt_cria_uinput(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128];
    while (dir && (e = readdir(dir))) {   /* faixas do silead */
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        int eh = fgets(nome, sizeof nome, f) && strstr(nome, "silead"); fclose(f);
        if (!eh) continue;
        snprintf(p, sizeof p, "/dev/input/%s", e->d_name);
        int fd = open(p, O_RDONLY); if (fd < 0) break;
        struct input_absinfo ai;
        if (!ioctl(fd, EVIOCGABS(ABS_X), &ai) && ai.maximum > ai.minimum) { tt_ax0 = ai.minimum; tt_ax1 = ai.maximum; }
        if (!ioctl(fd, EVIOCGABS(ABS_Y), &ai) && ai.maximum > ai.minimum) { tt_ay0 = ai.minimum; tt_ay1 = ai.maximum; }
        close(fd); break;
    }
    if (dir) closedir(dir);
    tt_ui = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (tt_ui < 0) return 0;
    ioctl(tt_ui, UI_SET_EVBIT, EV_KEY); ioctl(tt_ui, UI_SET_KEYBIT, BTN_TOUCH);
    ioctl(tt_ui, UI_SET_EVBIT, EV_ABS); ioctl(tt_ui, UI_SET_PROPBIT, INPUT_PROP_DIRECT);
    tt_abs(ABS_X, tt_ax0, tt_ax1); tt_abs(ABS_Y, tt_ay0, tt_ay1);
    tt_abs(ABS_MT_SLOT, 0, 9); tt_abs(ABS_MT_POSITION_X, tt_ax0, tt_ax1); tt_abs(ABS_MT_POSITION_Y, tt_ay0, tt_ay1);
    tt_abs(ABS_MT_TRACKING_ID, 0, 65535);
    struct uinput_setup us; memset(&us, 0, sizeof us);
    us.id.bustype = BUS_VIRTUAL; us.id.vendor = 0x1209; us.id.product = 0xb7e5; us.id.version = 1;
    snprintf(us.name, sizeof us.name, TT_DEV);
    if (ioctl(tt_ui, UI_DEV_SETUP, &us) < 0 || ioctl(tt_ui, UI_DEV_CREATE) < 0) { close(tt_ui); tt_ui = -1; return 0; }
    /* espera o X adotar e monta o mapa tela → bruto com as matrizes do dispositivo (calibração e rotação) */
    int achou = 0;
    for (int t = 0; t < 80 && !(achou = tt_remapeia()); t++) tt_ms(100);
    if (!achou) { ioctl(tt_ui, UI_DEV_DESTROY); close(tt_ui); tt_ui = -1; return 0; }
    tt_xtest = 0;
    return 1;
}
/* ajuste fino: toca (x, y) e compara com o ponteiro do X */
static void tt_calibra(int x, int y) {
    if (tt_xtest) return;
    tt_toque(x, y);
    Window r, f; int px, py, wx, wy; unsigned m;
    if (XQueryPointer(tt_d, tt_raiz, &r, &f, &px, &py, &wx, &wy, &m) && abs(px - x) < 40 && abs(py - y) < 40) { tt_cx += px - x; tt_cy += py - y; }
    tt_anota("ajuste do toque: pedi %d,%d, o X pôs em %d,%d\n", x, y, px, py);
}
static void tt_fim_toque(void) { if (tt_ui >= 0) { ioctl(tt_ui, UI_DEV_DESTROY); close(tt_ui); tt_ui = -1; } }

/* ---------------- teclas ---------------- */
static KeyCode tt_kc_livre;
static void tt_tecla_ks(KeySym ks, int shift) {
    KeyCode kc = XKeysymToKeycode(tt_d, ks); int sh = 0;
    if (kc) {   /* precisa de Shift? (o keysym está na 2ª coluna) */
        if (XkbKeycodeToKeysym(tt_d, kc, 0, 0) != ks && XkbKeycodeToKeysym(tt_d, kc, 0, 1) == ks) sh = 1;
    } else {    /* letra sem tecla: põe num keycode livre */
        if (!tt_kc_livre) {
            int mn, mx; XDisplayKeycodes(tt_d, &mn, &mx);
            for (int k = mx; k >= mn && !tt_kc_livre; k--) { int n; KeySym *v = XGetKeyboardMapping(tt_d, k, 1, &n); int vazio = 1; for (int i = 0; i < n; i++) if (v[i]) vazio = 0; XFree(v); if (vazio) tt_kc_livre = k; }
        }
        if (!tt_kc_livre) return;
        /* 21/12: no A13 o app ainda nem leu a tecla anterior; trocar o mapa agora fazia "Pão" virar "Púo" (o app traduz
           o keycode com o mapa novo). Espera o app ficar quieto antes de remapear. */
        tt_quieto(3000);
        KeySym v[2] = {ks, ks}; XChangeKeyboardMapping(tt_d, tt_kc_livre, 2, v, 1); XSync(tt_d, False); tt_ms(60); kc = tt_kc_livre;
    }
    KeyCode ksh = XKeysymToKeycode(tt_d, XK_Shift_L);
    if (sh || shift) XTestFakeKeyEvent(tt_d, ksh, True, 0);
    XTestFakeKeyEvent(tt_d, kc, True, 0); XTestFakeKeyEvent(tt_d, kc, False, 0);
    if (sh || shift) XTestFakeKeyEvent(tt_d, ksh, False, 0);
    XSync(tt_d, False); tt_ms(25);
}
static __attribute__((unused)) void tt_ctrl(KeySym ks) {
    KeyCode c = XKeysymToKeycode(tt_d, XK_Control_L), k = XKeysymToKeycode(tt_d, ks);
    XTestFakeKeyEvent(tt_d, c, True, 0); XTestFakeKeyEvent(tt_d, k, True, 0); XTestFakeKeyEvent(tt_d, k, False, 0); XTestFakeKeyEvent(tt_d, c, False, 0);
    XSync(tt_d, False); tt_ms(60);
}
/* digita UTF-8 (\n = Return) */
static void tt_digita(const char *s) {
    while (*s) {
        unsigned c = (unsigned char)*s, cp; int n = 1;
        if (c < 0x80) cp = c; else if ((c & 0xE0) == 0xC0) { cp = ((c & 31) << 6) | (s[1] & 63); n = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = ((c & 15) << 12) | ((s[1] & 63) << 6) | (s[2] & 63); n = 3; } else { s++; continue; }
        KeySym ks = cp == '\n' ? XK_Return : cp == ' ' ? XK_space : cp < 0x100 ? (KeySym)cp : (KeySym)(0x1000000 | cp);
        tt_tecla_ks(ks, 0); s += n;
    }
    tt_ms(150);
}

/* ---------------- área de transferência ---------------- */
static Window tt_jan; static char tt_clip[4096];
/* o teste vira dono do CLIPBOARD com o texto t (para o Colar do app) e atende pedidos por até ms */
static void tt_serve_clip(const char *t, int ms) {
    snprintf(tt_clip, sizeof tt_clip, "%s", t);
    Atom clip = XInternAtom(tt_d, "CLIPBOARD", False);
    XSetSelectionOwner(tt_d, clip, tt_jan, CurrentTime); XSync(tt_d, False);
    double fim = tt_agora() + ms / 1000.0;
    while (tt_agora() < fim) {
        while (XPending(tt_d)) {
            XEvent e; XNextEvent(tt_d, &e);
            if (e.type != SelectionRequest) continue;
            XSelectionRequestEvent *r = &e.xselectionrequest; XEvent s; memset(&s, 0, sizeof s);
            s.xselection.type = SelectionNotify; s.xselection.requestor = r->requestor; s.xselection.selection = r->selection;
            s.xselection.target = r->target; s.xselection.time = r->time; s.xselection.property = r->property ? r->property : r->target;
            XChangeProperty(tt_d, r->requestor, s.xselection.property, XInternAtom(tt_d, "UTF8_STRING", False), 8, PropModeReplace, (unsigned char *)tt_clip, strlen(tt_clip));
            XSendEvent(tt_d, r->requestor, False, 0, &s); XFlush(tt_d);
        }
        tt_ms(20);
    }
}
/* o mesmo num processo filho (o teste segue tocando enquanto ele atende o Colar do app) */
static pid_t tt_serve_clip_bg(const char *t, int ms) {
    XSync(tt_d, False);
    pid_t p = fork();
    if (p == 0) {
        /* 22/12: o filho herdava o tratador de SIGTERM do teste (ao_sair → tt_encerra(app)): matar o filho matava o app */
        signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_DFL); signal(SIGHUP, SIG_DFL); tt_app = 0;
        tt_d = XOpenDisplay(NULL); if (!tt_d) _exit(1);
        tt_raiz = DefaultRootWindow(tt_d); tt_jan = XCreateSimpleWindow(tt_d, tt_raiz, -10, -10, 1, 1, 0, 0, 0);
        tt_serve_clip(t, ms); XCloseDisplay(tt_d); _exit(0);
    }
    tt_ms(250); return p;
}
/* lê o CLIPBOARD (do brisa-texto); 0 = vazio/sem dono */
static __attribute__((unused)) int tt_le_clip(char *o, int n) {
    o[0] = 0; Atom clip = XInternAtom(tt_d, "CLIPBOARD", False), p = XInternAtom(tt_d, "_TT_LE", False);
    if (XGetSelectionOwner(tt_d, clip) == None) return 0;
    XConvertSelection(tt_d, clip, XInternAtom(tt_d, "UTF8_STRING", False), p, tt_jan, CurrentTime); XFlush(tt_d);
    for (int i = 0; i < 100; i++) {
        XEvent e;
        if (XCheckTypedWindowEvent(tt_d, tt_jan, SelectionNotify, &e)) {
            if (e.xselection.property == None) return 0;
            Atom t; int f; unsigned long nn, r; unsigned char *v = NULL;
            if (XGetWindowProperty(tt_d, tt_jan, p, 0, 16384, True, AnyPropertyType, &t, &f, &nn, &r, &v) != Success || !v) return 0;
            int k = (int)nn < n - 1 ? (int)nn : n - 1; memcpy(o, v, k); o[k] = 0; XFree(v); return 1;
        }
        tt_ms(10);
    }
    return 0;
}

/* ---------------- janelas e processos ---------------- */
static int tt_janelas_classe(const char *classe, Window *out, int max) {   /* janelas visíveis da classe (2 níveis) */
    int k = 0; Window r, p, *f = NULL; unsigned nf;
    if (!XQueryTree(tt_d, tt_raiz, &r, &p, &f, &nf)) return 0;
    for (unsigned i = 0; i < nf; i++) {
        Window cand[16]; int nc = 0; cand[nc++] = f[i];
        Window r2, p2, *f2 = NULL; unsigned nf2;
        if (XQueryTree(tt_d, f[i], &r2, &p2, &f2, &nf2)) { for (unsigned j = 0; j < nf2 && nc < 16; j++) cand[nc++] = f2[j]; if (f2) XFree(f2); }
        for (int j = 0; j < nc; j++) {
            XWindowAttributes a; if (!XGetWindowAttributes(tt_d, cand[j], &a) || a.map_state != IsViewable) continue;
            XClassHint ch = {0}; int eh = 0;
            if (XGetClassHint(tt_d, cand[j], &ch)) { eh = ch.res_name && !strcmp(ch.res_name, classe); if (ch.res_name) XFree(ch.res_name); if (ch.res_class) XFree(ch.res_class); }
            if (eh && k < max) out[k++] = cand[j];
        }
    }
    if (f) XFree(f);
    return k;
}
static pid_t tt_lanca(char *const argv[], char *const env[]) {
    pid_t p = fork();
    if (p == 0) {
        setsid(); int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); }
        for (int f = 3; f < 1024; f++) close(f);   /* não herda a trava do flock */
        for (int i = 0; env && env[i]; i++) putenv(env[i]);
        execvp(argv[0], argv); _exit(127);
    }
    return p;
}
/* roda um comando de sistema e espera, SEM herdar nossos fds (a trava /tmp/tablet-teste.lock vem do flock): fecha os fds
   >= 3 e abre sessão própria. Quem o comando deixar rodando (ex.: o brisa-texto religado pelo gira-tela) não prende a trava. */
static __attribute__((unused)) int tt_roda_limpo(const char *cmd) {
    pid_t p = fork();
    if (p == 0) { for (int f = 3; f < 1024; f++) close(f); setsid(); execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
    int st = 0; if (p > 0) waitpid(p, &st, 0);
    return p > 0 && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static __attribute__((unused)) int tt_vivo(pid_t p) { return p > 0 && waitpid(p, NULL, WNOHANG) == 0; }
/* SIGTERM e espera sair (devolve ms; -1 se precisou do SIGKILL) */
static int tt_encerra(pid_t p) {
    if (p <= 0) return 0;
    if (p == tt_app) tt_quieto(4000);
    double t0 = tt_agora(); kill(p, SIGTERM);
    for (int i = 0; i < 50; i++) { if (waitpid(p, NULL, WNOHANG) == p) return (int)((tt_agora() - t0) * 1000); tt_ms(40); }
    kill(p, SIGKILL); waitpid(p, NULL, 0); return -1;
}
static long tt_cpu_ticks(pid_t p) {
    char a[64], b[1024]; snprintf(a, sizeof a, "/proc/%d/stat", (int)p);
    FILE *f = fopen(a, "r"); if (!f) return -1;
    size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    char *s = strrchr(b, ')'); if (!s) return -1;
    long ut = 0, st = 0; int k = 0; for (char *t = strtok(s + 2, " "); t; t = strtok(NULL, " ")) { k++; if (k == 12) ut = atol(t); if (k == 13) { st = atol(t); break; } }
    return ut + st;
}
static long tt_rss_kb(pid_t p) {
    char a[64], l[256]; snprintf(a, sizeof a, "/proc/%d/status", (int)p); long v = -1;
    FILE *f = fopen(a, "r"); while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "VmRSS:", 6)) v = atol(l + 6);
    if (f) fclose(f);
    return v;
}
static long tt_forks(void) {
    FILE *f = fopen("/proc/stat", "r"); char l[256]; long v = -1;
    while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "processes ", 10)) v = atol(l + 10);
    if (f) fclose(f);
    return v;
}
static int tt_existe(const char *p) { struct stat st; return stat(p, &st) == 0; }
static int tt_conta_arquivos(const char *pasta, const char *sufixo) {
    int n = 0; DIR *dd = opendir(pasta); struct dirent *e; size_t ls = strlen(sufixo);
    while (dd && (e = readdir(dd))) { size_t l = strlen(e->d_name); if (e->d_name[0] != '.' && l > ls && !strcmp(e->d_name + l - ls, sufixo)) n++; }
    if (dd) closedir(dd);
    return n;
}
static char *tt_le_arq(const char *p) {
    FILE *f = fopen(p, "r"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); char *b = malloc(n + 1);
    size_t r = fread(b, 1, n, f); b[r] = 0; fclose(f); return b;
}
static void tt_rm_rf(const char *p) {   /* só dentro do /tmp */
    if (strncmp(p, "/tmp/", 5) || strstr(p, "..")) return;
    DIR *dd = opendir(p); struct dirent *e;
    while (dd && (e = readdir(dd))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char q[600]; snprintf(q, sizeof q, "%s/%s", p, e->d_name); struct stat st;
        if (!lstat(q, &st) && S_ISDIR(st.st_mode)) tt_rm_rf(q); else unlink(q);
    }
    if (dd) closedir(dd);
    rmdir(p);
}
/* abre o display, a janela invisível e o relatório; toque por uinput se der (TOQUE=xtest força o XTest) */
static int tt_inicia(const char *app) {
    if (!(tt_d = XOpenDisplay(NULL))) { fprintf(stderr, "%s-teste: sem DISPLAY (use DISPLAY=:0)\n", app); return 0; }
    XSetErrorHandler(tt_erro_x);
    int scr = DefaultScreen(tt_d); tt_raiz = RootWindow(tt_d, scr); tt_W = DisplayWidth(tt_d, scr); tt_H = DisplayHeight(tt_d, scr);
    snprintf(tt_dir, sizeof tt_dir, "/tmp/%s-teste", app); tt_rm_rf(tt_dir); mkdir(tt_dir, 0755);
    snprintf(tt_estado, sizeof tt_estado, "%s/estado", tt_dir);
    char r[300]; snprintf(r, sizeof r, "/tmp/%s-teste.txt", app); tt_rel = fopen(r, "w");
    tt_jan = XCreateSimpleWindow(tt_d, tt_raiz, -10, -10, 1, 1, 0, 0, 0);
    time_t t = time(NULL); char hora[64]; strftime(hora, sizeof hora, "%d/%m/%Y %H:%M:%S", localtime(&t));
    const char *tq = getenv("TOQUE");
    if (!(tq && !strcmp(tq, "xtest")) && tt_cria_uinput()) tt_xtest = 0;
    tt_anota("%s-teste — %s — tela %dx%d — toque %s\n", app, hora, tt_W, tt_H, tt_xtest ? "XTest (ponteiro)" : "uinput (" TT_DEV ")");
    return 1;
}
static int tt_resumo(void) {
    int tot = tt_ok + tt_falha;
    tt_anota("\nRESUMO: %d de %d passaram (%.0f%%), %d falharam, %d pulados. Capturas em %s/\n", tt_ok, tot, tot ? 100.0 * tt_ok / tot : 0, tt_falha, tt_pulos, tt_dir);
    if (tt_rel) fclose(tt_rel);
    tt_fim_toque();
    return tt_falha ? 3 : 0;
}
#endif
