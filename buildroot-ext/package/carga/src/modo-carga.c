/*
 * modo-carga: tela "Carregando" quando o tablet é ligado pelo carregador (06/12, pedido do autor).
 *
 * O AXP209 liga a placa sozinho quando o carregador é conectado. No boot (S03carga, antes do X e da rede)
 * este programa lê a origem do boot no AXP209 e:
 *   - ligado pelo botão Power (ou reinício)  → sai na hora (boot normal);
 *   - ligado pelo carregador                  → mostra só a bateria (percentual + animação), CPU no mínimo:
 *       tela apaga em 20 s; Power curto acende; Power segurado (1,5 s) → segue o boot normal;
 *       carregador removido → desliga.
 *
 * Origem do boot: AXP209 REG 0x00 bit 0 (1 = ligado por ACIN/VBUS). Esse bit só muda num boot "a frio", então
 * um reinício (reboot) depois de um boot pelo carregador o manteria em 1. Por isso há uma marca no "data buffer"
 * do AXP209 (REG 0x04, preservado enquanto houver bateria): o boot normal grava MARCA; o desligamento pelo
 * sistema (comando "desligar") apaga. Marca presente = reinício → boot normal.
 *
 * Desenho direto no /dev/fb0 (fbdev do sun4i-drm), que só é seguro porque o X ainda não subiu.
 *
 * Uso: modo-carga            (decide e, se for o caso, entra no modo carga)
 *      modo-carga --desmarca (antes de desligar: o próximo boot pelo carregador mostra a tela de carga)
 *      modo-carga --marca    (boot normal)
 *      modo-carga --estado   (diagnóstico: registradores e decisão)
 *      modo-carga --forca    (teste: entra no modo carga mesmo ligado pelo Power; precisa de carregador)
 */
#include <cairo/cairo.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/fb.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <linux/reboot.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/reboot.h>
#include <time.h>
#include <unistd.h>

#define AXP_ADDR 0x34
#define MARCA    0xA5   /* REG 0x04: boot normal em andamento */
#define TELA_SEG 20     /* tela acesa ao entrar e a cada Power curto */
#define SEGURA_MS 1500  /* Power segurado: liga o sistema */

static int axp_fd = -1;
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

/* ---- AXP209 pelo i2c-dev (o driver do kernel já está ligado: I2C_SLAVE_FORCE) ---- */
static int axp_abre(void) {
    glob_t g; char dev[32];
    if (glob("/sys/bus/i2c/devices/*-0034", 0, NULL, &g) || !g.gl_pathc) return -1;
    int bus = atoi(strrchr(g.gl_pathv[0], '/') + 1); globfree(&g);
    snprintf(dev, sizeof dev, "/dev/i2c-%d", bus);
    int fd = open(dev, O_RDWR); if (fd < 0) return -1;
    if (ioctl(fd, I2C_SLAVE_FORCE, AXP_ADDR) < 0) { close(fd); return -1; }
    return fd;
}
static int axp_le(int reg) {
    union i2c_smbus_data d; struct i2c_smbus_ioctl_data a = {I2C_SMBUS_READ, (unsigned char)reg, I2C_SMBUS_BYTE_DATA, &d};
    if (axp_fd < 0 || ioctl(axp_fd, I2C_SMBUS, &a) < 0) return -1;
    return d.byte;
}
static int axp_escreve(int reg, int v) {
    union i2c_smbus_data d; d.byte = (unsigned char)v;
    struct i2c_smbus_ioctl_data a = {I2C_SMBUS_WRITE, (unsigned char)reg, I2C_SMBUS_BYTE_DATA, &d};
    return axp_fd < 0 ? -1 : ioctl(axp_fd, I2C_SMBUS, &a);
}
static int tomada(void) { int r = axp_le(0x00); return r < 0 ? 1 : (r & 0xA0) != 0; }   /* ACIN ou VBUS presente */

/* ---- bateria (sysfs; reserva: medidor do AXP, REG 0xB9) ---- */
static long le_num(const char *p, long padrao) { FILE *f = fopen(p, "r"); long v = padrao; if (f) { if (fscanf(f, "%ld", &v) != 1) v = padrao; fclose(f); } return v; }
static void le_txt(const char *p, char *b, size_t n) { FILE *f = fopen(p, "r"); b[0] = 0; if (f) { if (fgets(b, n, f)) b[strcspn(b, "\n")] = 0; fclose(f); } }
#define BAT "/sys/class/power_supply/axp20x-battery/"
static int capacidade(void) {
    long c = le_num(BAT "capacity", -1);
    if (c < 0) { int r = axp_le(0xB9); c = r >= 0 ? (r & 0x7F) : 0; }
    c = c * 100 / 97; return c > 100 ? 100 : c < 0 ? 0 : (int)c;   /* este AXP para em ~97% (igual à barra) */
}

/* ---- framebuffer ---- */
static int fb_fd = -1, W, H, bpp, linha; static unsigned char *fb; static size_t fb_tam;
static cairo_surface_t *sup; static cairo_t *cr;
static int fb_abre(void) {
    for (int i = 0; i < 100 && fb_fd < 0; i++) { fb_fd = open("/dev/fb0", O_RDWR); if (fb_fd < 0) usleep(100000); }
    if (fb_fd < 0) return -1;
    struct fb_var_screeninfo v; struct fb_fix_screeninfo f;
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &v) || ioctl(fb_fd, FBIOGET_FSCREENINFO, &f)) return -1;
    W = v.xres; H = v.yres; bpp = v.bits_per_pixel; linha = f.line_length;
    if (bpp != 16 && bpp != 32) return -1;
    fb_tam = (size_t)linha * H;
    fb = mmap(NULL, fb_tam, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (fb == MAP_FAILED) { fb = NULL; return -1; }
    sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
    return 0;
}
static void fb_envia(void) {
    if (!fb) return;
    cairo_surface_flush(sup);
    unsigned char *s = cairo_image_surface_get_data(sup); int st = cairo_image_surface_get_stride(sup);
    for (int y = 0; y < H; y++) {
        unsigned *o = (unsigned *)(s + y * st);
        if (bpp == 32) memcpy(fb + y * linha, o, W * 4);
        else { unsigned short *d = (unsigned short *)(fb + y * linha);
               for (int x = 0; x < W; x++) { unsigned p = o[x]; d[x] = ((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F); } }
    }
}
/* backlight: bl_power 0 = acesa, 4 = apagada */
static void luz(int acesa) {
    glob_t g;
    if (!glob("/sys/class/backlight/*/bl_power", 0, NULL, &g)) {
        for (size_t i = 0; i < g.gl_pathc; i++) { FILE *f = fopen(g.gl_pathv[i], "w"); if (f) { fputs(acesa ? "0" : "4", f); fclose(f); } }
        globfree(&g);
    }
}
static void cor(unsigned v, double a) { cairo_set_source_rgba(cr, ((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a); }
static void ret(double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}
static void texto(const char *s, double y, double tam, int negrito, unsigned c) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam); cairo_text_extents_t te; cairo_text_extents(cr, s, &te);
    cor(c, 1); cairo_move_to(cr, (W - te.x_advance) / 2, y); cairo_show_text(cr, s);
}
/* fase: 0..1 da animação (enchendo do nível atual até o topo) */
static void desenha(const char *msg, double fase) {
    if (!fb) return;
    int cap = capacidade(); char st[32], s[96]; le_txt(BAT "status", st, sizeof st);
    int carregando = !strcmp(st, "Charging"), cheia = !strcmp(st, "Full") || cap >= 100;
    cor(0x0e151d, 1); cairo_paint(cr);
    double bw = 260, bh = 120, bx = (W - bw) / 2 - 8, by = H * 0.30;
    cairo_set_line_width(cr, 6); cor(0xe6eef6, 1); ret(bx, by, bw, bh, 14); cairo_stroke(cr);
    ret(bx + bw + 4, by + bh * 0.32, 14, bh * 0.36, 4); cairo_fill(cr);
    double nivel = cap / 100.0;
    if (carregando && !cheia && !msg) nivel += (1 - nivel) * fase;
    unsigned c = cheia || carregando ? 0x34b36b : cap < 15 ? 0xd9534f : 0xe8c547;
    if (nivel > 0.01) { cor(c, 1); ret(bx + 10, by + 10, (bw - 20) * nivel, bh - 20, 7); cairo_fill(cr); }
    if (cap < 100 && carregando) {   /* raio */
        double cx = bx + bw / 2, cy = by + bh / 2;
        cor(0x0e151d, 0.85); cairo_move_to(cr, cx + 8, cy - 46); cairo_line_to(cr, cx - 22, cy + 6); cairo_line_to(cr, cx - 2, cy + 6);
        cairo_line_to(cr, cx - 10, cy + 46); cairo_line_to(cr, cx + 22, cy - 8); cairo_line_to(cr, cx + 2, cy - 8); cairo_close_path(cr); cairo_fill(cr);
        cor(0xffd84a, 1); cairo_move_to(cr, cx + 6, cy - 40); cairo_line_to(cr, cx - 17, cy + 3); cairo_line_to(cr, cx + 1, cy + 3);
        cairo_line_to(cr, cx - 6, cy + 40); cairo_line_to(cr, cx + 17, cy - 5); cairo_line_to(cr, cx - 1, cy - 5); cairo_close_path(cr); cairo_fill(cr);
    }
    if (msg) texto(msg, by + bh + 70, 26, 1, 0xe6eef6);
    else {
        snprintf(s, sizeof s, cheia ? "Bateria carregada · %d%%" : carregando ? "Carregando · %d%%" : "Conectado, sem carregar · %d%%", cap);
        texto(s, by + bh + 64, 28, 1, 0xe6eef6);
        long uv = le_num(BAT "voltage_now", -1), ua = le_num(BAT "current_now", -1);
        if (uv > 0) { snprintf(s, sizeof s, "%.2f V%s", uv / 1e6, ""); if (ua > 0) snprintf(s + strlen(s), sizeof s - strlen(s), " · %ld mA", ua / 1000); texto(s, by + bh + 98, 16, 0, 0x9fb3c8); }
        texto("Segure o botão Power para ligar o tablet", H - 34, 17, 0, 0x9fb3c8);
    }
    fb_envia();
}

/* ---- botão Power (axp20x-pek) ---- */
static int abre_por_nome(const char *nome) {
    glob_t g; char n[128]; int fd = -1;
    if (glob("/sys/class/input/event*/device/name", 0, NULL, &g)) return -1;
    for (size_t i = 0; i < g.gl_pathc && fd < 0; i++) {
        FILE *f = fopen(g.gl_pathv[i], "r"); if (!f) continue;
        if (fgets(n, sizeof n, f) && !strncmp(n, nome, strlen(nome))) {
            char dev[64]; const char *e = strstr(g.gl_pathv[i], "event");
            snprintf(dev, sizeof dev, "/dev/input/%.*s", (int)strcspn(e, "/"), e);
            fd = open(dev, O_RDONLY | O_NONBLOCK);
        }
        fclose(f);
    }
    globfree(&g); return fd;
}

/* ---- console e CPU ---- */
static int tty_fd = -1; static char printk_antes[64], gov_antes[32];
#define GOV "/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"
static void escreve(const char *p, const char *v) { FILE *f = fopen(p, "w"); if (f) { fputs(v, f); fclose(f); } }
static void prepara(void) {
    le_txt("/proc/sys/kernel/printk", printk_antes, sizeof printk_antes); escreve("/proc/sys/kernel/printk", "1");
    tty_fd = open("/dev/tty1", O_RDWR); if (tty_fd >= 0) ioctl(tty_fd, KDSETMODE, KD_GRAPHICS);   /* sem o console por cima */
    le_txt(GOV, gov_antes, sizeof gov_antes); escreve(GOV, "powersave");
}
static void restaura(void) {
    if (gov_antes[0]) escreve(GOV, gov_antes);
    if (tty_fd >= 0) { ioctl(tty_fd, KDSETMODE, KD_TEXT); close(tty_fd); }
    if (printk_antes[0]) { char p[16]; snprintf(p, sizeof p, "%d", atoi(printk_antes)); escreve("/proc/sys/kernel/printk", p); }
    luz(1);
}
/* o boot do modo carga não foi uma falha do sistema novo: desconta a tentativa que o seletor A/B contou */
static void desconta_seletor(void) {
    long n = le_num("/mnt/seletor/pendente", -1);
    if (n > 0) { char v[16]; snprintf(v, sizeof v, "%ld\n", n - 1); escreve("/mnt/seletor/pendente", v); }
}
static void desliga(void) {
    desconta_seletor(); sync(); usleep(300000);
    int r = axp_le(0x32); if (r >= 0) axp_escreve(0x32, r | 0x80);   /* AXP209: desliga já (o mesmo que o driver faz) */
    sleep(2); reboot(LINUX_REBOOT_CMD_POWER_OFF);
}

int main(int argc, char **argv) {
    const char *op = argc > 1 ? argv[1] : "";
    axp_fd = axp_abre();
    int r00 = axp_le(0x00), r04 = axp_le(0x04);
    if (!strcmp(op, "--desmarca")) return axp_escreve(0x04, 0) < 0;
    if (!strcmp(op, "--marca")) return axp_escreve(0x04, MARCA) < 0;
    int pelo_carregador = r00 >= 0 && (r00 & 1) && r04 != MARCA;
    if (!strcmp(op, "--estado")) {
        printf("AXP REG00=0x%02x (ACIN %d, VBUS %d, boot pelo carregador %d) REG04=0x%02x → %s\n", r00 & 0xff,
               !!(r00 & 0x80), !!(r00 & 0x20), r00 & 1, r04 & 0xff, pelo_carregador ? "modo carga" : "boot normal");
        return 0;
    }
    int forca = !strcmp(op, "--forca");
    FILE *cmd = fopen("/proc/cmdline", "r"); char cl[1024] = "";
    if (cmd) { if (!fgets(cl, sizeof cl, cmd)) cl[0] = 0; fclose(cmd); }
    if ((!pelo_carregador && !forca) || !tomada() || strstr(cl, "semcarga")) { axp_escreve(0x04, MARCA); return 0; }

    fprintf(stderr, "modo-carga: ligado pelo carregador (REG00=0x%02x): tela de carga\n", r00);
    prepara();
    if (fb_abre() < 0) fprintf(stderr, "modo-carga: sem /dev/fb0 (segue sem desenho)\n");
    int pek = -1;
    for (int i = 0; i < 50 && pek < 0; i++) { pek = abre_por_nome("axp20x-pek"); if (pek < 0) usleep(100000); }
    double acesa_ate = agora() + TELA_SEG, apertou = 0, sem_tomada = 0; int acesa = 1;
    luz(1);
    for (;;) {
        double t = agora();
        if (acesa) desenha(NULL, fmod(t, 2.0) / 2.0);
        if (acesa && t > acesa_ate) { luz(0); acesa = 0; }
        if (apertou > 0 && (t - apertou) * 1000 >= SEGURA_MS) {   /* Power segurado: liga o sistema */
            luz(1); desenha("Ligando…", 0); restaura(); axp_escreve(0x04, MARCA);
            fprintf(stderr, "modo-carga: Power segurado, boot normal\n");
            return 0;
        }
        if (!tomada()) { if (!sem_tomada) sem_tomada = t; }
        else sem_tomada = 0;
        if (sem_tomada && t - sem_tomada > 3) {
            luz(1); desenha("Carregador desconectado: desligando", 0); sleep(2);
            fprintf(stderr, "modo-carga: carregador removido, desligando\n");
            desliga();
        }
        struct pollfd p = {pek, POLLIN, 0};
        int espera = apertou > 0 ? 100 : acesa ? 250 : 2000;
        if (pek >= 0 && poll(&p, 1, espera) > 0) {
            struct input_event ev;
            while (read(pek, &ev, sizeof ev) == sizeof ev) {
                if (ev.type != EV_KEY || ev.code != KEY_POWER) continue;
                if (ev.value == 1) { apertou = agora(); if (!acesa) { luz(1); acesa = 1; } acesa_ate = agora() + TELA_SEG; }
                else if (ev.value == 0) apertou = 0;
            }
        } else if (pek < 0) usleep(espera * 1000);
    }
}
