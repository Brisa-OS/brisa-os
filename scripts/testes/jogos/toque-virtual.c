/*
 * toque-virtual (20/12/2026) — dedo virtual para testes automatizados do Brisa OS.
 * Cria um touchscreen pelo uinput com as mesmas faixas do silead, espera o X adotá-lo e converte coordenadas de
 * tela em cruas com as matrizes do próprio dispositivo (calibração + rotação). Comandos pela entrada padrão, um
 * por linha (sai no fim da entrada):
 *   t X Y              toque curto
 *   s X Y MS           segura MS milissegundos
 *   a X0 Y0 X1 Y1 MS   arrasta em MS milissegundos
 *   p MS               pausa
 *   D S X Y / M S X Y / U S   dedo no slot S (0–9): encosta / move / solta (dedo-fantasma = D sem U)
 *   F x0 y0 x1 y1 X0 Y0 X1 Y1 MS   dois dedos (pinça/arrasto) em MS milissegundos
 * Base: brisa-texto-teste (o mesmo código do dispositivo virtual). Uso: echo "t 400 240" | toque-virtual
 */
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define NOME_DEV "brisa-teste-toque"
static Display *d; static int W, H;
static int ui = -1, ax0, ax1 = 4095, ay0, ay1 = 4095, tid = 100;
static double Ci[6];

static void ms(int m) { struct timespec t = { m / 1000, (m % 1000) * 1000000L }; nanosleep(&t, NULL); }

static void le_faixas_silead(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128];
    if (!dir) return;
    while ((e = readdir(dir))) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        int eh = fgets(nome, sizeof nome, f) && strstr(nome, "silead"); fclose(f);
        if (!eh) continue;
        snprintf(p, sizeof p, "/dev/input/%s", e->d_name);
        int fd = open(p, O_RDONLY); if (fd < 0) break;
        struct input_absinfo ai;
        if (!ioctl(fd, EVIOCGABS(ABS_X), &ai) && ai.maximum > ai.minimum) { ax0 = ai.minimum; ax1 = ai.maximum; }
        if (!ioctl(fd, EVIOCGABS(ABS_Y), &ai) && ai.maximum > ai.minimum) { ay0 = ai.minimum; ay1 = ai.maximum; }
        close(fd); break;
    }
    closedir(dir);
}
static void abs_setup(int code, int mn, int mx) {
    struct uinput_abs_setup s; memset(&s, 0, sizeof s); s.code = code; s.absinfo.minimum = mn; s.absinfo.maximum = mx;
    ioctl(ui, UI_SET_ABSBIT, code); ioctl(ui, UI_ABS_SETUP, &s);
}
static int cria(void) {
    le_faixas_silead();
    ui = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (ui < 0) { fprintf(stderr, "toque-virtual: /dev/uinput: %s\n", strerror(errno)); return 0; }
    ioctl(ui, UI_SET_EVBIT, EV_KEY); ioctl(ui, UI_SET_KEYBIT, BTN_TOUCH);
    ioctl(ui, UI_SET_EVBIT, EV_ABS); ioctl(ui, UI_SET_PROPBIT, INPUT_PROP_DIRECT);
    abs_setup(ABS_X, ax0, ax1); abs_setup(ABS_Y, ay0, ay1);
    abs_setup(ABS_MT_SLOT, 0, 9); abs_setup(ABS_MT_POSITION_X, ax0, ax1); abs_setup(ABS_MT_POSITION_Y, ay0, ay1);
    abs_setup(ABS_MT_TRACKING_ID, 0, 65535);
    struct uinput_setup us; memset(&us, 0, sizeof us);
    us.id.bustype = BUS_VIRTUAL; us.id.vendor = 0x1209; us.id.product = 0xb7e5; us.id.version = 1;
    snprintf(us.name, sizeof us.name, NOME_DEV);
    if (ioctl(ui, UI_DEV_SETUP, &us) < 0 || ioctl(ui, UI_DEV_CREATE) < 0) { fprintf(stderr, "toque-virtual: UI_DEV_CREATE: %s\n", strerror(errno)); return 0; }
    return 1;
}
static int le_prop9(int dev, const char *nome, double *m) {
    Atom a = XInternAtom(d, nome, True); if (a == None) return 0;
    Atom tipo; int fmt; unsigned long n, resto; unsigned char *v = NULL;
    if (XIGetProperty(d, dev, a, 0, 9, False, AnyPropertyType, &tipo, &fmt, &n, &resto, &v) != Success || !v) return 0;
    int ok = fmt == 32 && n == 9; if (ok) for (int i = 0; i < 9; i++) m[i] = ((float *)v)[i];
    XFree(v); return ok;
}
static int espera_x(void) {
    double CAL[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, CTM[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; int achou = 0;
    for (int t = 0; t < 80 && !achou; t++) {
        int n; XIDeviceInfo *di = XIQueryDevice(d, XIAllDevices, &n);
        for (int i = 0; di && i < n; i++)
            if (!strcmp(di[i].name, NOME_DEV) && di[i].use != XIMasterPointer) {
                le_prop9(di[i].deviceid, "libinput Calibration Matrix", CAL);
                le_prop9(di[i].deviceid, "Coordinate Transformation Matrix", CTM); achou = 1; break;
            }
        if (di) XIFreeDeviceInfo(di);
        if (!achou) ms(100);
    }
    if (!achou) { fprintf(stderr, "toque-virtual: o X não adotou o dispositivo em 8 s\n"); return 0; }
    double M[6], C[6];
    M[0] = CTM[0] * CAL[0] + CTM[1] * CAL[3]; M[1] = CTM[0] * CAL[1] + CTM[1] * CAL[4]; M[2] = CTM[0] * CAL[2] + CTM[1] * CAL[5] + CTM[2];
    M[3] = CTM[3] * CAL[0] + CTM[4] * CAL[3]; M[4] = CTM[3] * CAL[1] + CTM[4] * CAL[4]; M[5] = CTM[3] * CAL[2] + CTM[4] * CAL[5] + CTM[5];
    C[0] = M[0] * W; C[1] = M[1] * W; C[2] = M[2] * W; C[3] = M[3] * H; C[4] = M[4] * H; C[5] = M[5] * H;
    double det = C[0] * C[4] - C[1] * C[3];
    if (fabs(det) < 1e-9) return 0;
    Ci[0] = C[4] / det; Ci[1] = -C[1] / det; Ci[3] = -C[3] / det; Ci[4] = C[0] / det;
    Ci[2] = -(Ci[0] * C[2] + Ci[1] * C[5]); Ci[5] = -(Ci[3] * C[2] + Ci[4] * C[5]);
    return 1;
}
static void bruto(int sx, int sy, int *rx, int *ry) {
    double nx = Ci[0] * sx + Ci[1] * sy + Ci[2], ny = Ci[3] * sx + Ci[4] * sy + Ci[5];
    *rx = ax0 + (int)lround(nx * (ax1 - ax0)); *ry = ay0 + (int)lround(ny * (ay1 - ay0));
    if (*rx < ax0) *rx = ax0;
    if (*rx > ax1) *rx = ax1;
    if (*ry < ay0) *ry = ay0;
    if (*ry > ay1) *ry = ay1;
}
static void emite(int t, int c, int v) { struct input_event e; memset(&e, 0, sizeof e); e.type = t; e.code = c; e.value = v; if (write(ui, &e, sizeof e) < 0) {} }
static void syn(void) { emite(EV_SYN, SYN_REPORT, 0); }
static void baixa(int x, int y) {
    int rx, ry; bruto(x, y, &rx, &ry);
    emite(EV_ABS, ABS_MT_SLOT, 0); emite(EV_ABS, ABS_MT_TRACKING_ID, ++tid);
    emite(EV_ABS, ABS_MT_POSITION_X, rx); emite(EV_ABS, ABS_MT_POSITION_Y, ry);
    emite(EV_KEY, BTN_TOUCH, 1); emite(EV_ABS, ABS_X, rx); emite(EV_ABS, ABS_Y, ry); syn();
}
static void move(int x, int y) {
    int rx, ry; bruto(x, y, &rx, &ry);
    emite(EV_ABS, ABS_MT_POSITION_X, rx); emite(EV_ABS, ABS_MT_POSITION_Y, ry); emite(EV_ABS, ABS_X, rx); emite(EV_ABS, ABS_Y, ry); syn();
}
static void sobe(void) { emite(EV_ABS, ABS_MT_SLOT, 0); emite(EV_ABS, ABS_MT_TRACKING_ID, -1); emite(EV_KEY, BTN_TOUCH, 0); syn(); }
/* vários dedos (slots do multitoque): D slot x y / M slot x y / U slot; BTN_TOUCH acompanha "algum dedo na tela" */
static int ativos[10];
static int n_ativos(void) { int n = 0; for (int i = 0; i < 10; i++) n += ativos[i]; return n; }
static void dedo_baixa(int s, int x, int y) {
    int rx, ry; bruto(x, y, &rx, &ry); int primeiro = n_ativos() == 0;
    emite(EV_ABS, ABS_MT_SLOT, s); emite(EV_ABS, ABS_MT_TRACKING_ID, ++tid);
    emite(EV_ABS, ABS_MT_POSITION_X, rx); emite(EV_ABS, ABS_MT_POSITION_Y, ry); ativos[s] = 1;
    if (primeiro) { emite(EV_KEY, BTN_TOUCH, 1); emite(EV_ABS, ABS_X, rx); emite(EV_ABS, ABS_Y, ry); }
    syn();
}
static void dedo_move(int s, int x, int y) {
    int rx, ry; bruto(x, y, &rx, &ry);
    emite(EV_ABS, ABS_MT_SLOT, s); emite(EV_ABS, ABS_MT_POSITION_X, rx); emite(EV_ABS, ABS_MT_POSITION_Y, ry); syn();
}
static void dedo_sobe(int s) {
    emite(EV_ABS, ABS_MT_SLOT, s); emite(EV_ABS, ABS_MT_TRACKING_ID, -1); ativos[s] = 0;
    if (n_ativos() == 0) emite(EV_KEY, BTN_TOUCH, 0);
    syn();
}
/* encosta o dedo e confere onde o ponteiro do X foi parar: o udev aplica a calibração ao dispositivo novo um pouco
 * depois de o X adotá-lo; se o ponteiro caiu longe, solta, relê as matrizes e encosta de novo (até 3 vezes) */
static void baixa_conferida(int x, int y) {
    for (int t = 0; t < 3; t++) {
        baixa(x, y); ms(40);
        Window r, f; int rx, ry, wx, wy; unsigned m;
        if (!XQueryPointer(d, DefaultRootWindow(d), &r, &f, &rx, &ry, &wx, &wy, &m)) return;
        if (abs(rx - x) <= 12 && abs(ry - y) <= 12) return;
        fprintf(stderr, "toque-virtual: ponteiro em %d,%d (alvo %d,%d): relendo a calibração\n", rx, ry, x, y);
        sobe(); ms(600); espera_x();
    }
}

int main(void) {
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "toque-virtual: sem DISPLAY\n"); return 1; }
    W = DisplayWidth(d, DefaultScreen(d)); H = DisplayHeight(d, DefaultScreen(d));
    int xi_op, ev, er; if (!XQueryExtension(d, "XInputExtension", &xi_op, &ev, &er)) return 1;
    if (!cria() || !espera_x()) { if (ui >= 0) ioctl(ui, UI_DEV_DESTROY); return 1; }
    ms(1000); espera_x();   /* relê depois que o udev calibrou */
    char l[200];
    while (fgets(l, sizeof l, stdin)) {
        int a, b, c, e, t;
        if (sscanf(l, "t %d %d", &a, &b) == 2) { baixa_conferida(a, b); ms(90); sobe(); ms(300); }
        else if (sscanf(l, "s %d %d %d", &a, &b, &t) == 3) { baixa_conferida(a, b); ms(t); sobe(); ms(300); }
        else if (sscanf(l, "a %d %d %d %d %d", &a, &b, &c, &e, &t) == 5) {
            int n = t / 16; if (n < 2) n = 2;
            baixa_conferida(a, b); ms(120);
            for (int i = 1; i <= n; i++) { move(a + (c - a) * i / n, b + (e - b) * i / n); ms(16); }
            ms(120); sobe(); ms(300);
        } else if (sscanf(l, "p %d", &t) == 1) ms(t);
        else if (sscanf(l, "D %d %d %d", &a, &b, &c) == 3 && a >= 0 && a < 10) dedo_baixa(a, b, c);
        else if (sscanf(l, "M %d %d %d", &a, &b, &c) == 3 && a >= 0 && a < 10) dedo_move(a, b, c);
        else if (sscanf(l, "U %d", &a) == 1 && a >= 0 && a < 10) dedo_sobe(a);
        else {   /* F x0 y0 x1 y1  X0 Y0 X1 Y1  MS: dois dedos (slots 1 e 2) de (x0,y0)/(x1,y1) até (X0,Y0)/(X1,Y1) */
            int v[9];
            if (sscanf(l, "F %d %d %d %d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8]) == 9) {
                int n = v[8] / 16; if (n < 2) n = 2;
                dedo_baixa(1, v[0], v[1]); ms(30); dedo_baixa(2, v[2], v[3]); ms(120);
                for (int i = 1; i <= n; i++) {
                    dedo_move(1, v[0] + (v[4] - v[0]) * i / n, v[1] + (v[5] - v[1]) * i / n);
                    dedo_move(2, v[2] + (v[6] - v[2]) * i / n, v[3] + (v[7] - v[3]) * i / n); ms(16);
                }
                ms(80); dedo_sobe(2); ms(20); dedo_sobe(1); ms(300);
            }
        }
        printf("ok\n"); fflush(stdout);
    }
    ms(200); ioctl(ui, UI_DEV_DESTROY); close(ui); XCloseDisplay(d);
    return 0;
}
