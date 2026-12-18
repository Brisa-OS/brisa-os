/*
 * login (Brisa Entrada): tela de entrada no boot (15/12, PROTÓTIPO; estudo em docs/21-login-e-vertentes.md).
 *
 * Escolhe a INTERFACE (Leve = Xorg + Matchbox; Mobile = Weston) e o IDIOMA (Português / English) e entra.
 * Roda ANTES de qualquer servidor gráfico, desenhando direto no /dev/fb0 (como o modo-carga) e lendo o toque
 * direto do evdev (silead_ts), com a mesma calibração do X (99-calibracao-toque.conf). Assim não custa um X a
 * mais e trocar de interface não exige derrubar um X: o login sai e o S99estacao sobe a sessão escolhida.
 *
 * Comportamento:
 *   - começa com a última escolha (chaves "sessao" e "idioma" do estacao.conf) e entra sozinho em N segundos
 *     (chave "login_espera", padrão 5; 0 = nem mostra a tela). Qualquer toque para a contagem; 60 s sem toque
 *     com a contagem parada = recomeça (o tablet nunca fica preso na entrada).
 *   - "Mobile" só aparece habilitada se o Weston existir na imagem (/usr/bin/weston).
 *   - ao entrar grava sessao= e idioma= e imprime a sessão no stdout ("leve" ou "mobile"). Qualquer falha
 *     (sem fb, sem toque, sinal) → imprime a última escolha válida ou "leve". Quem chama confere o texto.
 *   - botão Home (LRADC) = Entrar; volume +/− = troca a interface.
 *   - sem senha (PIN: opção futura, teclado numérico desenhado aqui mesmo, sem svkbd).
 *
 * Prévia no PC (sem fb): LOGIN_PNG=saida.png [ESTACAO_IDIOMA=en] [LOGIN_SEL=leve|mobile] [LOGIN_CONTA=3]
 *                        [LOGIN_MOBILE=0|1] [ESTACAO_IDIOMAS=<pasta dos catálogos>]
 */
#include <cairo/cairo.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"

#define LARG 800
#define ALT  480
#define FOLGA 10          /* área de toque maior que o desenho (bordas do touch são imprecisas) */
#define OCIOSO_SEG 60     /* contagem parada e sem toque: recomeça */

static cairo_surface_t *sup; static cairo_t *cr; static int W = LARG, H = ALT;
static int sel_mobile, mobile_ok, idioma_en, espera = 5, parado, apertado = -1;
static double conta_fim;  /* instante (monotônico) em que entra sozinho */

static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

/* ---------- zonas de toque ---------- */
enum { Z_LEVE, Z_MOBILE, Z_PT, Z_EN, Z_ENTRAR, NZ };
static const double Z[NZ][4] = {
    {40, 150, 350, 132},   /* cartão Leve */
    {410, 150, 350, 132},  /* cartão Mobile */
    {40, 334, 160, 56},    /* Português */
    {214, 334, 160, 56},   /* English */
    {540, 326, 220, 72},   /* Entrar */
};
static int login_zona(double x, double y) {
    for (int i = 0; i < NZ; i++)
        if (x >= Z[i][0] - FOLGA && x < Z[i][0] + Z[i][2] + FOLGA && y >= Z[i][1] - FOLGA && y < Z[i][1] + Z[i][3] + FOLGA) return i;
    return -1;
}

/* ---------- desenho ---------- */
static const char *DIAS[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"),
                             N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
static const char *MESES[] = {N_("janeiro"), N_("fevereiro"), N_("março"), N_("abril"), N_("maio"), N_("junho"),
                              N_("julho"), N_("agosto"), N_("setembro"), N_("outubro"), N_("novembro"), N_("dezembro")};

static void cartao_interface(int i, int sel, int ok) {
    double x = Z[i][0], y = Z[i][1], w = Z[i][2], h = Z[i][3];
    est_cartao(cr, x, y, w, h, apertado == i);
    if (sel) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 3); est_ret(cr, x + 1.5, y + 1.5, w - 3, h - 3, 13); cairo_stroke(cr); }
    double a = ok ? 1 : 0.4;
    const char *cor = i == Z_LEVE ? "#2d6cdf" : "#8b5cf6";
    est_cor(cr, cor, a); est_ret(cr, x + 18, y + 20, 56, 56, 14); cairo_fill(cr);
    est_glifo(cr, i == Z_LEVE ? "grade" : "mao", x + 46, y + 48, 30, "#ffffff", 1);
    est_cor(cr, T.texto, a); est_texto(cr, i == Z_LEVE ? _("Leve") : _("Mobile"), x + 90, y + 42, 21, 1, 0, w - 140);
    est_cor(cr, T.texto2, a);
    if (i == Z_LEVE) {
        est_texto(cr, _("A mais rápida e econômica"), x + 90, y + 66, 13, 0, 0, w - 104);
        est_texto(cr, _("Xorg + Matchbox · recomendada"), x + 90, y + 86, 12, 0, 0, w - 104);
    } else if (ok) {
        est_texto(cr, _("Gestos e animações (experimental)"), x + 90, y + 66, 13, 0, 0, w - 104);
        est_texto(cr, _("Weston · usa mais memória"), x + 90, y + 86, 12, 0, 0, w - 104);
    } else {
        est_texto(cr, _("Não instalada nesta imagem"), x + 90, y + 66, 13, 0, 0, w - 104);
        est_texto(cr, _("Weston · chega numa versão futura"), x + 90, y + 86, 12, 0, 0, w - 104);
    }
    if (sel) {   /* selo de seleção */
        est_cor(cr, T.destaque, 1); cairo_arc(cr, x + w - 26, y + 26, 14, 0, 2 * M_PI); cairo_fill(cr);
        est_glifo(cr, "check", x + w - 26, y + 26, 16, "#ffffff", 1);
    }
    if (i == Z_MOBILE && !ok) { est_pilula(cr, x + 90, y + h - 32, 150, 22, _("indisponível"), T.texto2, 1, 11); }
}

static void desenha(void) {
    tema_carrega();
    est_fundo(cr, W, H);
    /* topo: marca + hora e data (mesma linguagem da tela inicial 3.0) */
    est_cor(cr, T.destaque, 1); est_ret(cr, 40, 26, 40, 40, 12); cairo_fill(cr);
    est_glifo(cr, "casa", 60, 46, 24, "#ffffff", 1);
    est_cor(cr, T.texto, 1); est_texto(cr, "Brisa", 92, 54, 26, 1, 0, 0);
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); char b[96];
    snprintf(b, sizeof b, "%02d:%02d", tm.tm_hour, tm.tm_min);
    est_cor(cr, T.texto, 1); est_texto(cr, b, W - 40, 52, 34, 1, 2, 0);
    if (idioma_en) snprintf(b, sizeof b, "%s, %s %d", _(DIAS[tm.tm_wday]), _(MESES[tm.tm_mon]), tm.tm_mday);
    else snprintf(b, sizeof b, "%s, %d de %s", _(DIAS[tm.tm_wday]), tm.tm_mday, _(MESES[tm.tm_mon]));
    est_cor(cr, T.texto2, 1); est_texto(cr, b, W - 40, 74, 13, 0, 2, 0);

    est_cor(cr, T.texto, 1); est_texto(cr, _("Como você quer usar o tablet?"), 40, 112, 19, 1, 0, W - 80);
    est_cor(cr, T.texto2, 1); est_texto(cr, _("INTERFACE"), 40, 138, 11.5, 1, 0, 0);
    cartao_interface(Z_LEVE, !sel_mobile, 1);
    cartao_interface(Z_MOBILE, sel_mobile, mobile_ok);

    /* idioma: rótulo sempre nos dois idiomas, nome de cada idioma na própria língua */
    est_cor(cr, T.texto2, 1); est_texto(cr, "IDIOMA · LANGUAGE", 40, 322, 11.5, 1, 0, 0);
    est_pilula(cr, Z[Z_PT][0], Z[Z_PT][1], Z[Z_PT][2], Z[Z_PT][3], "Português", T.destaque, idioma_en, 16);
    est_pilula(cr, Z[Z_EN][0], Z[Z_EN][1], Z[Z_EN][2], Z[Z_EN][3], "English", T.destaque, !idioma_en, 16);

    /* Entrar, com anel da contagem */
    double x = Z[Z_ENTRAR][0], y = Z[Z_ENTRAR][1], w = Z[Z_ENTRAR][2], h = Z[Z_ENTRAR][3];
    est_cor(cr, T.ok, apertado == Z_ENTRAR ? 0.8 : 1); est_ret(cr, x, y, w, h, h / 2); cairo_fill(cr);
    double rest = conta_fim - agora(); if (rest < 0) rest = 0;
    if (getenv("LOGIN_CONTA")) rest = atof(getenv("LOGIN_CONTA"));
    double cx = x + h / 2 + 4, cy = y + h / 2;
    if (!parado && espera > 0) {
        est_cor(cr, "#ffffff", 0.3); cairo_set_line_width(cr, 4); cairo_arc(cr, cx, cy, 20, 0, 2 * M_PI); cairo_stroke(cr);
        est_cor(cr, "#ffffff", 1); cairo_arc(cr, cx, cy, 20, -M_PI / 2, -M_PI / 2 + 2 * M_PI * rest / espera); cairo_stroke(cr);
        snprintf(b, sizeof b, "%d", (int)ceil(rest)); est_texto(cr, b, cx, cy + 6.5, 17, 1, 1, 0);
    } else est_glifo(cr, "energia", cx, cy, 24, "#ffffff", 1);
    est_cor(cr, "#ffffff", 1); est_texto(cr, _("Entrar"), x + h + 10, y + h / 2 + 8, 22, 1, 0, w - h - 20);

    est_cor(cr, T.texto2, 1);
    est_texto(cr, parado || espera <= 0 ? _("Escolha e toque em Entrar · a escolha fica guardada")
                                        : _("Entra sozinho com a última escolha · toque para mudar"),
              W / 2.0, H - 30, 12.5, 0, 1, W - 80);
}

/* ---------- framebuffer (mesmo esquema do modo-carga) ---------- */
static int fb_fd = -1, bpp, linha; static unsigned char *fb; static size_t fb_tam;
static int fb_abre(void) {
    fb_fd = open("/dev/fb0", O_RDWR); if (fb_fd < 0) return -1;
    struct fb_var_screeninfo v; struct fb_fix_screeninfo f;
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &v) || ioctl(fb_fd, FBIOGET_FSCREENINFO, &f)) return -1;
    W = v.xres; H = v.yres; bpp = v.bits_per_pixel; linha = f.line_length;
    if (bpp != 16 && bpp != 32) return -1;
    fb_tam = (size_t)linha * H;
    fb = mmap(NULL, fb_tam, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (fb == MAP_FAILED) { fb = NULL; return -1; }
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

/* ---------- entrada: toque (evdev + calibração do X) e teclas ---------- */
static int abre_por_nome(const char *parte) {
    DIR *d = opendir("/sys/class/input"); struct dirent *e; char p[300], n[128]; int fd = -1;
    if (!d) return -1;
    while (fd < 0 && (e = readdir(d))) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        int ok = fgets(n, sizeof n, f) && strstr(n, parte); fclose(f);
        if (ok) { snprintf(p, sizeof p, "/dev/input/%s", e->d_name); fd = open(p, O_RDONLY | O_NONBLOCK); }
    }
    closedir(d); return fd;
}
static double M[6] = {1, 0, 0, 0, 1, 0};   /* matriz do libinput (coordenadas normalizadas 0..1) */
static void le_calibracao(void) {
    FILE *f = fopen("/etc/X11/xorg.conf.d/99-calibracao-toque.conf", "r"); char l[256];
    if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char *p = strstr(l, "\"CalibrationMatrix\""); double m[6];
        if (p && sscanf(p + 19, " \"%lf %lf %lf %lf %lf %lf", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) == 6) memcpy(M, m, sizeof M);
    }
    fclose(f);
}
static int toque_fd = -1, tecla_fd = -1; static struct input_absinfo ax, ay; static int usa_mt;
static void abre_entrada(void) {
    toque_fd = abre_por_nome("silead"); if (toque_fd < 0) toque_fd = abre_por_nome("ts");
    tecla_fd = abre_por_nome("lradc");
    if (toque_fd >= 0) {
        usa_mt = ioctl(toque_fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) == 0 && ax.maximum > ax.minimum &&
                 ioctl(toque_fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) == 0 && ay.maximum > ay.minimum;
        if (!usa_mt && (ioctl(toque_fd, EVIOCGABS(ABS_X), &ax) || ioctl(toque_fd, EVIOCGABS(ABS_Y), &ay) || ax.maximum <= ax.minimum)) {
            close(toque_fd); toque_fd = -1;
        }
    }
    le_calibracao();
}
static void para_tela(int rx, int ry, double *x, double *y) {
    double nx = (double)(rx - ax.minimum) / (ax.maximum - ax.minimum), ny = (double)(ry - ay.minimum) / (ay.maximum - ay.minimum);
    *x = (M[0] * nx + M[1] * ny + M[2]) * W; *y = (M[3] * nx + M[4] * ny + M[5]) * H;
}

/* ---------- escolha ---------- */
static void para_contagem(void) { parado = 1; }
static void escolhe(int z) {
    para_contagem();
    if (z == Z_LEVE) sel_mobile = 0;
    else if (z == Z_MOBILE && mobile_ok) sel_mobile = 1;
    else if (z == Z_PT || z == Z_EN) {
        idioma_en = z == Z_EN;
        setenv("ESTACAO_IDIOMA", idioma_en ? "en" : "pt", 1); est_id_carrega();   /* troca ao vivo, sem gravar ainda */
    }
}
static int entra(void) {
    const char *s = sel_mobile && mobile_ok ? "mobile" : "leve";
    if (strcmp(conf_le("sessao", ""), s)) conf_grava("sessao", s);
    if (strcmp(conf_le("idioma", "pt"), idioma_en ? "en" : "pt")) conf_grava("idioma", idioma_en ? "en" : "pt");
    printf("%s\n", s); fflush(stdout);
    return 0;
}

static int tty_fd = -1;
static void restaura(void) { if (tty_fd >= 0) { ioctl(tty_fd, KDSETMODE, KD_TEXT); close(tty_fd); tty_fd = -1; } }
static void sai_sinal(int s) { (void)s; restaura(); printf("%s\n", sel_mobile && mobile_ok ? "mobile" : "leve"); _exit(0); }

int main(void) {
    const char *png = getenv("LOGIN_PNG");
    const char *lm = getenv("LOGIN_MOBILE");
    mobile_ok = lm ? atoi(lm) : access("/usr/bin/weston", X_OK) == 0;
    sel_mobile = mobile_ok && !strcmp(conf_le("sessao", "leve"), "mobile");
    if (getenv("LOGIN_SEL")) sel_mobile = !strcmp(getenv("LOGIN_SEL"), "mobile");
    espera = conf_le_int("login_espera", 5); if (espera < 0 || espera > 60) espera = 5;
    tema_carrega(); idioma_inicia("login");
    idioma_en = !strcmp(idioma_atual(), "en");

    if (png) {   /* prévia no PC */
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        conta_fim = agora() + espera; if (getenv("LOGIN_PARADO")) parado = 1;
        desenha(); cairo_surface_write_to_png(sup, png); return 0;
    }
    if (espera == 0) return entra();          /* tela desligada nas Configurações: boot direto */
    if (fb_abre() < 0) { fprintf(stderr, "login: sem /dev/fb0, entrando com a última escolha\n"); return entra(); }
    signal(SIGTERM, sai_sinal); signal(SIGINT, sai_sinal);
    tty_fd = open("/dev/tty1", O_RDWR); if (tty_fd >= 0) ioctl(tty_fd, KDSETMODE, KD_GRAPHICS);   /* sem o console por cima */
    sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
    abre_entrada();
    if (toque_fd < 0) fprintf(stderr, "login: sem toque; só a contagem e as teclas\n");

    conta_fim = agora() + espera;
    double ultimo_toque = agora(); int rx = 0, ry = 0, dedo = 0, novo = 0, z_aperto = -1;
    for (;;) {
        double t = agora();
        if (!parado && t >= conta_fim) break;
        if (parado && t - ultimo_toque > OCIOSO_SEG) { parado = 0; conta_fim = t + espera; }
        desenha(); fb_envia();
        struct pollfd p[2] = {{toque_fd, POLLIN, 0}, {tecla_fd, POLLIN, 0}};
        if (poll(p, 2, parado ? 1000 : 200) <= 0) continue;
        struct input_event ev;
        while (toque_fd >= 0 && read(toque_fd, &ev, sizeof ev) == sizeof ev) {
            if (ev.type == EV_ABS) {
                if (ev.code == (usa_mt ? ABS_MT_POSITION_X : ABS_X)) rx = ev.value;
                else if (ev.code == (usa_mt ? ABS_MT_POSITION_Y : ABS_Y)) ry = ev.value;
            } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
                dedo = ev.value; novo = ev.value; ultimo_toque = agora();
                if (!dedo) {   /* soltou: vale a zona do APERTO (a faixa de baixo deriva ao soltar) */
                    int z = z_aperto; z_aperto = apertado = -1;
                    if (z == Z_ENTRAR) goto entrar;
                    if (z >= 0) escolhe(z); else para_contagem();
                }
            } else if (ev.type == EV_SYN && novo) {   /* 1º quadro do toque: posição do aperto */
                double x, y; para_tela(rx, ry, &x, &y); z_aperto = apertado = login_zona(x, y); novo = 0; para_contagem();
            }
        }
        while (tecla_fd >= 0 && read(tecla_fd, &ev, sizeof ev) == sizeof ev) {
            if (ev.type != EV_KEY || ev.value != 1) continue;
            ultimo_toque = agora();
            if (ev.code == KEY_HOMEPAGE || ev.code == KEY_HOME || ev.code == KEY_ENTER) goto entrar;
            if (ev.code == KEY_VOLUMEUP || ev.code == KEY_VOLUMEDOWN) escolhe(sel_mobile || !mobile_ok ? Z_LEVE : Z_MOBILE);
        }
    }
entrar:
    restaura();
    return entra();
}
