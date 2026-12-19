/*
 * sobre 2.0: "Sobre o tablet" — informações do hardware ao vivo (estilo CPU-Z), para toque.
 * 2.0 (19/12, item A6 do docs/28): abas Resumo · CPU · GPU · Memória · Tela · Energia · Armazenamento · Rede · Sistema.
 *      O Resumo é a tela de antes (6 cartões); cada aba tem a lista completa daquele assunto. Tudo de /proc e /sys,
 *      sem fork (exceção nenhuma); só a aba aberta é coletada a cada segundo. Prévia: SOBRE_PNG=x.png [SOBRE_ABA=n].
 * 1.2 (15/12): números decimais com vírgula no português (idioma_dec, decisão D5).
 * 1.1 (15/12): textos traduzíveis (idioma.h, catálogo em ../idiomas/); prévia sem X: SOBRE_PNG=saida.png
 *      [ESTACAO_IDIOMA=en ESTACAO_IDIOMAS=../idiomas-teste].
 * Seis cartões, atualizados a cada segundo: Processador, Memória, Bateria, Wi-Fi, Gráficos/Tela,
 * Sistema/Armazenamento. Tudo lido de /proc e /sys (procura bateria, temperatura e GPU pelo tipo,
 * sem caminhos fixos). Leve: só lê arquivos pequenos; nada roda em segundo plano.
 */
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <sys/select.h>
#include <sys/time.h>
#include <mntent.h>
#include <X11/Xutil.h>
#include "estacao.h"
#include "idioma.h"

static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;

static int le(const char *arq, char *o, size_t n) {
    FILE *f = fopen(arq, "r"); if (!f) { o[0] = 0; return 0; }
    size_t r = fread(o, 1, n - 1, f); fclose(f); o[r] = 0;
    while (r && (o[r - 1] == '\n' || o[r - 1] == ' ')) o[--r] = 0;
    return r > 0;
}
static long le_num(const char *arq, long padrao) { char b[64]; return le(arq, b, sizeof b) ? atol(b) : padrao; }
static long meminfo(const char *k) {
    FILE *f = fopen("/proc/meminfo", "r"); char l[128]; long v = -1; size_t n = strlen(k);
    if (!f) return -1;
    while (fgets(l, sizeof l, f)) if (!strncmp(l, k, n) && l[n] == ':') { v = atol(l + n + 1); break; }
    fclose(f); return v;
}
/* ---- coleta ---- */
typedef struct { char rot[8][24], val[8][96]; int n; double barra; const char *cor_barra; } Cartao;
static Cartao C[6];
static __attribute__((format(printf, 3, 4))) void lin(Cartao *c, const char *r, const char *fmt, ...) {
    if (c->n >= 8) return;
    snprintf(c->rot[c->n], sizeof c->rot[0], "%s", r);
    va_list a; va_start(a, fmt); vsnprintf(c->val[c->n], sizeof c->val[0], fmt, a); va_end(a); c->n++;
}
static unsigned long long cpu_tot0, cpu_ocio0;
static double carga_cpu(void) {
    FILE *f = fopen("/proc/stat", "r"); unsigned long long u, n, s, i, w, q, sq, st = 0;
    if (!f) return 0;
    int k = fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &u, &n, &s, &i, &w, &q, &sq, &st); fclose(f);
    if (k < 7) return 0;
    unsigned long long tot = u + n + s + i + w + q + sq + st, ocio = i + w;
    double r = tot > cpu_tot0 ? 1.0 - (double)(ocio - cpu_ocio0) / (tot - cpu_tot0) : 0;
    cpu_tot0 = tot; cpu_ocio0 = ocio; return r < 0 ? 0 : r > 1 ? 1 : r;
}
/* primeira temperatura disponível (thermal_zone ou hwmon), em °C; -999 se não houver */
static double temperatura(char *fonte, size_t n) {
    char p[160], b[64]; DIR *dd;
    if ((dd = opendir("/sys/class/thermal"))) {
        struct dirent *e;
        while ((e = readdir(dd))) if (!strncmp(e->d_name, "thermal_zone", 12)) {
            snprintf(p, sizeof p, "/sys/class/thermal/%s/temp", e->d_name); long t = le_num(p, -999999);
            if (t > -999999) { snprintf(p, sizeof p, "/sys/class/thermal/%s/type", e->d_name); le(p, fonte, n); closedir(dd); return t / 1000.0; }
        }
        closedir(dd);
    }
    if ((dd = opendir("/sys/class/hwmon"))) {
        struct dirent *e;
        while ((e = readdir(dd))) if (e->d_name[0] != '.') {
            snprintf(p, sizeof p, "/sys/class/hwmon/%s/temp1_input", e->d_name); long t = le_num(p, -999999);
            if (t > -999999) { snprintf(p, sizeof p, "/sys/class/hwmon/%s/name", e->d_name); le(p, b, sizeof b); snprintf(fonte, n, "%s", b); closedir(dd); return t / 1000.0; }
        }
        closedir(dd);
    }
    return -999;
}
static void coleta(void) {
    char b[256], p[200];
    memset(C, 0, sizeof C);
    /* Processador */
    Cartao *c = &C[0]; double cg = carga_cpu();
    char modelo[96] = "ARM Cortex-A8";
    FILE *f = fopen("/proc/cpuinfo", "r"); char l[200];
    if (f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "Hardware", 8)) { char *v = strchr(l, ':'); if (v) { v += 2; v[strcspn(v, "\n")] = 0; snprintf(modelo, sizeof modelo, "Cortex-A8 · %s", v); } } fclose(f); }
    lin(c, _("Modelo"), "Allwinner A13 (%s)", modelo);
    long cur = le_num("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", 0), mn = le_num("/sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq", 0),
         mx = le_num("/sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq", 0);
    le("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", b, sizeof b);
    if (cur) lin(c, _("Frequência"), "%ld MHz  (%ld–%ld, %s)", cur / 1000, mn / 1000, mx / 1000, b);
    lin(c, _("Uso"), "%.0f %%", cg * 100); c->barra = cg; c->cor_barra = cg > 0.85 ? T.perigo : T.destaque;
    char fonte[64] = ""; double t = temperatura(fonte, sizeof fonte);
    if (t > -999) lin(c, _("Temperatura"), "%s °C  (%s)", idioma_dec(t, 1), fonte);
    double la[3] = {0}; f = fopen("/proc/loadavg", "r"); if (f) { if (fscanf(f, "%lf %lf %lf", &la[0], &la[1], &la[2]) != 3) la[0] = 0; fclose(f); }
    lin(c, _("Carga média"), "%s  %s  %s", idioma_dec(la[0], 2), idioma_dec(la[1], 2), idioma_dec(la[2], 2));
    /* Memória */
    c = &C[1];
    long mt = meminfo("MemTotal"), ma = meminfo("MemAvailable"), st = meminfo("SwapTotal"), sf = meminfo("SwapFree"), ct = meminfo("CmaTotal"), cf = meminfo("CmaFree");
    if (mt > 0) { lin(c, "RAM", _("%ld MB usados de %ld MB"), (mt - ma) / 1024, mt / 1024); c->barra = (double)(mt - ma) / mt; c->cor_barra = c->barra > 0.85 ? T.perigo : T.destaque; }
    lin(c, _("Livre"), "%ld MB", ma / 1024);
    if (st > 0) lin(c, _("Swap (SD)"), _("%ld MB usados de %ld MB"), (st - sf) / 1024, st / 1024); else lin(c, "Swap", "%s", _("desligado"));
    if (ct > 0) lin(c, _("CMA (vídeo)"), _("%ld MB livres de %ld MB"), cf / 1024, ct / 1024);
    lin(c, "DRAM", "DDR3 384 MHz (512 MB)");
    /* Bateria / energia */
    c = &C[2]; DIR *dd = opendir("/sys/class/power_supply"); int achou = 0; char rede[80] = "";
    if (dd) {
        struct dirent *e;
        while ((e = readdir(dd))) if (e->d_name[0] != '.') {
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/type", e->d_name); le(p, b, sizeof b);
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/online", e->d_name);
            if ((!strcmp(b, "Mains") || !strcmp(b, "USB")) && le_num(p, 0) == 1) snprintf(rede, sizeof rede, "%s", !strcmp(b, "USB") ? "USB" : _("carregador"));
            if (strcmp(b, "Battery") || achou) continue;
            achou = 1;
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/capacity", e->d_name); long cap = le_num(p, -1); if (cap >= 0) cap = est_bateria_real((int)cap);   /* % real (15/12) */
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/status", e->d_name); char stt[40]; le(p, stt, sizeof stt);
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/voltage_now", e->d_name); long v = le_num(p, -1);
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/current_now", e->d_name); long a = le_num(p, -1);
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/health", e->d_name); char hl[40]; le(p, hl, sizeof hl);
            const char *pt = !strcmp(stt, "Charging") ? _("carregando") : !strcmp(stt, "Discharging") ? _("descarregando") : !strcmp(stt, "Full") ? _("cheia") : stt;
            if (cap >= 0) { lin(c, _("Carga"), "%ld %%  (%s)", cap, pt); c->barra = cap / 100.0; c->cor_barra = cap < 20 ? T.perigo : T.ok; }
            if (v > 0) lin(c, _("Tensão"), "%s V", idioma_dec(v / 1e6, 2));
            if (a >= 0) lin(c, _("Corrente"), "%ld mA", a / 1000);
            if (hl[0]) lin(c, _("Saúde"), "%s", !strcmp(hl, "Good") ? _("boa") : hl);
        }
        closedir(dd);
    }
    if (!achou) lin(c, _("Bateria"), "%s", _("não encontrada"));
    lin(c, _("Alimentação"), "%s", rede[0] ? rede : _("bateria"));
    /* Wi-Fi */
    c = &C[3]; char ssid[64] = "", mac[32] = "", ip[40] = "";
    le("/sys/class/net/wlan0/address", mac, sizeof mac);
    /* SSID, sinal, velocidade e IP publicados pelo vigia-wifi em /tmp/wifi-estado (07/12: antes, "iw dev wlan0
       link" e getifaddrs aqui — com o módulo travado ficavam presos no kernel e o Sobre não abria) */
    int nivel = 0, vel = 0; double qual = -1; char wt[24];
    est_wifi("ssid", ssid, sizeof ssid); est_wifi("ip", ip, sizeof ip);
    if (est_wifi("sinal", wt, sizeof wt)) { nivel = atoi(wt); qual = (nivel + 90) / 60.0; if (qual < 0) qual = 0; }
    if (est_wifi("vel", wt, sizeof wt)) vel = atoi(wt);
    if (!est_wifi_livre()) snprintf(ssid, sizeof ssid, "%s", _("reiniciando o módulo..."));
    lin(c, _("Rede"), "%s", ssid[0] ? ssid : _("desconectado"));
    if (qual >= 0 && nivel) { lin(c, _("Sinal"), vel ? "%d dBm  ·  %d Mbit/s" : "%d dBm", nivel, vel); c->barra = qual > 1 ? 1 : qual; c->cor_barra = qual < 0.35 ? T.perigo : T.ok; }
    lin(c, "IP", "%s", ip[0] ? ip : "—");
    lin(c, "MAC", "%s", mac);
    lin(c, _("Potência"), "%s", _("10 dBm (economia)"));
    /* Gráficos / tela */
    c = &C[4];
    lin(c, "GPU", "Mali-400 MP1 (%s)", access("/sys/module/lima", F_OK) == 0 ? _("lima, ativa") : _("sem driver"));
    if ((dd = opendir("/sys/class/devfreq"))) {
        struct dirent *e;
        while ((e = readdir(dd))) if (e->d_name[0] != '.') { snprintf(p, sizeof p, "/sys/class/devfreq/%s/cur_freq", e->d_name); long fq = le_num(p, 0); if (fq) { lin(c, _("Freq. GPU"), "%ld MHz", fq / 1000000); break; } }
        closedir(dd);
    }
    lin(c, "VPU", "%s", access("/dev/video0", F_OK) == 0 ? "cedrus (H.264, VP8, MPEG-2)" : _("ausente"));
    if (d) lin(c, _("Tela"), _("%d×%d, %d bits, toque GSL1680"), DisplayWidth(d, scr), DisplayHeight(d, scr), DefaultDepth(d, scr));
    else lin(c, _("Tela"), _("%d×%d, %d bits, toque GSL1680"), W, H, 16);   /* prévia PNG */
    long br = le_num("/sys/class/backlight/backlight/brightness", -1), bm = le_num("/sys/class/backlight/backlight/max_brightness", -1);
    if (br >= 0 && bm > 0) lin(c, _("Brilho"), _("%ld de %ld"), br, bm);
    /* Sistema / armazenamento */
    c = &C[5]; struct utsname u; uname(&u);
    lin(c, "Kernel", "Linux %s", u.release);
    double up = 0; f = fopen("/proc/uptime", "r"); if (f) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
    lin(c, _("Ligado há"), "%dh %02dmin", (int)up / 3600, ((int)up % 3600) / 60);
    struct statvfs sv;
    if (!statvfs("/mnt/sd", &sv) && sv.f_blocks) {
        double tot = (double)sv.f_blocks * sv.f_frsize / 1e9, liv = (double)sv.f_bavail * sv.f_frsize / 1e9;
        lin(c, _("Cartão SD"), _("%s GB livres de %s GB"), idioma_dec(liv, 1), idioma_dec(tot, 1)); c->barra = 1 - liv / tot; c->cor_barra = c->barra > 0.9 ? T.perigo : T.destaque;
    } else lin(c, _("Cartão SD"), "%s", _("não montado"));
    if (!statvfs("/", &sv) && sv.f_blocks) lin(c, _("Sistema"), _("%.0f MB usados (memória interna)"), (double)(sv.f_blocks - sv.f_bfree) * sv.f_frsize / 1e6);
    if (le("/etc/estacao-versao", b, sizeof b)) lin(c, _("Versão"), "%s", b);
}

/* ---- abas de detalhe (2.0) ---- */
#define NLIN 26
static char LR[NLIN][32], LV[NLIN][112]; static int nl;
static __attribute__((format(printf, 2, 3))) void det(const char *r, const char *fmt, ...) {
    if (nl >= NLIN) return;
    snprintf(LR[nl], sizeof LR[0], "%s", r);
    va_list a; va_start(a, fmt); vsnprintf(LV[nl], sizeof LV[0], fmt, a); va_end(a); nl++;
}
static void det_sec(const char *t) { if (nl < NLIN) { snprintf(LR[nl], sizeof LR[0], "#%s", t); LV[nl][0] = 0; nl++; } }
static int aba;   /* 0 = Resumo */
static const char *ABAS[] = {N_("Resumo"), "CPU", "GPU", N_("Memória"), N_("Tela"), N_("Energia"), N_("Armazen."), N_("Rede"), N_("Sistema")};
#define NABAS 9
/* contadores do /proc/stat para taxas por segundo (trocas de contexto, interrupções, processos criados) */
static unsigned long long st_ctxt0, st_intr0, st_proc0; static double st_t0;
static double agora_s(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec / 1e6; }
static void taxas(double *ctxt, double *intr, double *forks, unsigned long long *forks_tot) {
    FILE *f = fopen("/proc/stat", "r"); char l[4096]; unsigned long long c = 0, in = 0, pr = 0;
    if (f) { while (fgets(l, sizeof l, f)) {
        if (!strncmp(l, "ctxt ", 5)) c = strtoull(l + 5, NULL, 10);
        else if (!strncmp(l, "intr ", 5)) in = strtoull(l + 5, NULL, 10);
        else if (!strncmp(l, "processes ", 10)) pr = strtoull(l + 10, NULL, 10);
    } fclose(f); }
    double t = agora_s(), dt = t - st_t0;
    *ctxt = *intr = *forks = -1;
    if (st_t0 > 0 && dt > 0.2) { *ctxt = (c - st_ctxt0) / dt; *intr = (in - st_intr0) / dt; *forks = (pr - st_proc0) / dt; }
    st_ctxt0 = c; st_intr0 = in; st_proc0 = pr; st_t0 = t; *forks_tot = pr;
}
/* regulador pelo nome (ex.: "vdd-cpu"), em volts; -1 se não houver */
static double regulador(const char *parte) {
    DIR *dd = opendir("/sys/class/regulator"); struct dirent *e; char p[200], n[64]; double v = -1;
    if (!dd) return -1;
    while ((e = readdir(dd))) if (e->d_name[0] != '.') {
        snprintf(p, sizeof p, "/sys/class/regulator/%s/name", e->d_name); if (!le(p, n, sizeof n) || !strstr(n, parte)) continue;
        snprintf(p, sizeof p, "/sys/class/regulator/%s/microvolts", e->d_name); long uv = le_num(p, -1); if (uv > 0) { v = uv / 1e6; break; }
    }
    closedir(dd); return v;
}
static void fmt_bytes(char *o, size_t n, double b) {
    if (b >= 1e9) snprintf(o, n, "%s GB", idioma_dec(b / 1e9, 2));
    else if (b >= 1e6) snprintf(o, n, "%s MB", idioma_dec(b / 1e6, 1));
    else snprintf(o, n, "%.0f kB", b / 1e3);
}
static void det_cpu(void) {
    char b[512], p[200];
    for (int k = 0; k < C[0].n; k++) det(C[0].rot[k], "%s", C[0].val[k]);
    double v = regulador("cpu"); if (v > 0) det(_("Tensão"), "%s V", idioma_dec(v, 3));
    if (le("/sys/devices/system/cpu/cpu0/cpufreq/scaling_available_frequencies", b, sizeof b)) {
        char o[200] = ""; size_t k = 0; for (char *t = strtok(b, " "); t && k < sizeof o - 8; t = strtok(NULL, " ")) k += snprintf(o + k, sizeof o - k, "%s%ld", k ? " · " : "", atol(t) / 1000);
        det(_("Degraus (MHz)"), "%s", o);
    }
    FILE *f = fopen("/sys/devices/system/cpu/cpu0/cpufreq/stats/time_in_state", "r");
    if (f) {   /* % do tempo em cada frequência */
        long fr[16], tt[16]; int n = 0; long tot = 0;
        while (n < 16 && fscanf(f, "%ld %ld", &fr[n], &tt[n]) == 2) tot += tt[n++];
        fclose(f);
        if (tot > 0) { char o[200] = ""; size_t k = 0; for (int i = n - 1; i >= 0; i--) if (tt[i] * 100 / tot >= 1) k += snprintf(o + k, sizeof o - k, "%s%ld: %ld%%", k ? " · " : "", fr[i] / 1000, tt[i] * 100 / tot); det(_("Tempo por freq."), "%s", o); }
    }
    double cx, in, fk; unsigned long long ft; taxas(&cx, &in, &fk, &ft);
    if (cx >= 0) { det(_("Trocas/s"), "%.0f", cx); det(_("Interrupções/s"), "%.0f", in); det(_("Processos/s"), "%s  (%llu %s)", idioma_dec(fk, 1), ft, _("desde o boot")); }
    snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu0/cpufreq/scaling_driver"); if (le(p, b, sizeof b)) det(_("Driver"), "%s", b);
    det(_("Núcleos"), "1 (Cortex-A8, NEON, VFPv3)");
}
static void det_gpu(void) {
    char b[256], p[200];
    for (int k = 0; k < C[4].n; k++) if (strcmp(C[4].rot[k], _("Tela")) && strcmp(C[4].rot[k], _("Brilho"))) det(C[4].rot[k], "%s", C[4].val[k]);
    DIR *dd = opendir("/sys/class/devfreq"); struct dirent *e;
    if (dd) { while ((e = readdir(dd))) if (e->d_name[0] != '.') {
        det_sec(e->d_name);
        snprintf(p, sizeof p, "/sys/class/devfreq/%s/governor", e->d_name); if (le(p, b, sizeof b)) det(_("Governador"), "%s", b);
        snprintf(p, sizeof p, "/sys/class/devfreq/%s/min_freq", e->d_name); long mn = le_num(p, 0);
        snprintf(p, sizeof p, "/sys/class/devfreq/%s/max_freq", e->d_name); long mx = le_num(p, 0);
        if (mx) det(_("Faixa"), "%ld–%ld MHz", mn / 1000000, mx / 1000000);
        snprintf(p, sizeof p, "/sys/class/devfreq/%s/trans_stat", e->d_name);
        FILE *f = fopen(p, "r"); if (f) { char l[256]; while (fgets(l, sizeof l, f)) if (strstr(l, "Total transition")) { det(_("Trocas de freq."), "%ld", atol(strchr(l, ':') + 1)); } fclose(f); }
    } closedir(dd); }
    det_sec(_("Vídeo"));
    if (le("/sys/class/video4linux/video0/name", b, sizeof b)) det("VPU", "%s (/dev/video0)", b);
    det(_("Render"), "%s", access("/dev/dri/renderD128", F_OK) == 0 ? "/dev/dri/renderD128 (lima)" : _("ausente"));
    long ct = meminfo("CmaTotal"), cf = meminfo("CmaFree"); if (ct > 0) det("CMA", _("%ld MB livres de %ld MB"), cf / 1024, ct / 1024);
    FILE *f = fopen("/var/log/Xorg.0.log", "r"); int gl = -1;
    if (f) { char l[256]; gl = 0; while (fgets(l, sizeof l, f)) if (strstr(l, "glamor initialized") || strstr(l, "Glamor initialized")) gl = 1; fclose(f); }
    if (gl >= 0) det("Glamor (X)", "%s", gl ? _("ligado (GPU)") : _("desligado"));
}
static void det_memoria(void) {
    static const char *K[] = {"MemTotal", "MemFree", "MemAvailable", "Buffers", "Cached", "Shmem", "Slab", "SwapTotal", "SwapFree", "SwapCached", "CmaTotal", "CmaFree", "Dirty", "Mapped", "PageTables"};
    char o[32];
    for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) { long v = meminfo(K[i]); if (v >= 0) { fmt_bytes(o, sizeof o, v * 1024.0); det(K[i], "%s", o); } }
    FILE *f = fopen("/proc/swaps", "r"); char l[200];
    if (f) { det_sec(_("Áreas de troca")); if (fgets(l, sizeof l, f)) while (fgets(l, sizeof l, f)) { char dev[80]; long sz, us; if (sscanf(l, "%79s %*s %ld %ld", dev, &sz, &us) == 3) det(dev, _("%ld MB usados de %ld MB"), us / 1024, sz / 1024); } fclose(f); }
    char b[200]; if (le("/sys/block/zram0/mm_stat", b, sizeof b)) { double orig, comp; if (sscanf(b, "%lf %lf", &orig, &comp) == 2 && comp > 0) det("zram", "%s MB → %s MB (%s×)", idioma_dec(orig / 1e6, 1), idioma_dec(comp / 1e6, 1), idioma_dec(orig / comp, 1)); }
}
static void det_tela(void) {
    char b[256], p[200];
    if (d) { int wmm = DisplayWidthMM(d, scr); det(_("Resolução"), "%d×%d, %d bits", DisplayWidth(d, scr), DisplayHeight(d, scr), DefaultDepth(d, scr));
             if (wmm > 0) det("DPI", "%.0f (%d×%d mm)", DisplayWidth(d, scr) * 25.4 / wmm, wmm, DisplayHeightMM(d, scr)); }
    else det(_("Resolução"), "800×480, 16 bits");
    det(_("Painel"), "%s", _("LCD RGB 7\" (simple-panel; liga pelo GPIO0 do AXP209)"));
    DIR *dd = opendir("/sys/class/drm"); struct dirent *e;
    if (dd) { while ((e = readdir(dd))) if (strchr(e->d_name, '-')) {
        snprintf(p, sizeof p, "/sys/class/drm/%s/status", e->d_name); char st[32]; if (!le(p, st, sizeof st)) continue;
        snprintf(p, sizeof p, "/sys/class/drm/%s/dpms", e->d_name); le(p, b, sizeof b);
        det(e->d_name, "%s · DPMS %s", st, b);
        snprintf(p, sizeof p, "/sys/class/drm/%s/modes", e->d_name); if (le(p, b, sizeof b)) { b[strcspn(b, "\n")] = 0; det(_("Modo"), "%s", b); }
    } closedir(dd); }
    long br = le_num("/sys/class/backlight/backlight/brightness", -1), bm = le_num("/sys/class/backlight/backlight/max_brightness", -1), bp = le_num("/sys/class/backlight/backlight/bl_power", -1);
    if (br >= 0) det(_("Brilho"), _("%ld de %ld"), br, bm);
    if (bp >= 0) det(_("Luz de fundo"), "%s", bp == 0 ? _("acesa") : _("apagada"));
    FILE *f = fopen("/proc/bus/input/devices", "r");
    if (f) { char l[256]; while (fgets(l, sizeof l, f)) if (!strncmp(l, "N: Name=", 8) && (strcasestr(l, "silead") || strcasestr(l, "gsl"))) { l[strcspn(l, "\n")] = 0; det(_("Toque"), "%s", l + 8); } fclose(f); }
    if (access("/mnt/sd/calibracao-toque", F_OK) == 0 || access("/mnt/sd/pointercal", F_OK) == 0) det(_("Calibração"), "%s", _("salva no cartão"));
}
static void det_energia(void) {
    char p[200], b[96]; DIR *dd = opendir("/sys/class/power_supply"); struct dirent *e;
    static const char *P[][2] = {{"status", N_("Estado")}, {"capacity", N_("Carga (AXP)")}, {"voltage_now", N_("Tensão")}, {"current_now", N_("Corrente")},
                                 {"health", N_("Saúde")}, {"online", N_("Ligado")}, {"present", N_("Presente")}, {"voltage_min_design", N_("Tensão mín.")},
                                 {"voltage_max_design", N_("Tensão máx.")}, {"constant_charge_current", N_("Corrente de carga")}, {"current_max", N_("Corrente máx.")}};
    if (!dd) return;
    while ((e = readdir(dd))) if (e->d_name[0] != '.') {
        det_sec(e->d_name);
        for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) {
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/%s", e->d_name, P[i][0]); if (!le(p, b, sizeof b)) continue;
            long v = atol(b);
            if (strstr(P[i][0], "voltage")) det(_(P[i][1]), "%s V", idioma_dec(v / 1e6, 3));
            else if (strstr(P[i][0], "current")) det(_(P[i][1]), "%ld mA", v / 1000);
            else if (!strcmp(P[i][0], "capacity")) det(_(P[i][1]), "%ld %%  (%s %d %%)", v, _("real"), est_bateria_real((int)v));
            else det(_(P[i][1]), "%s", b);
        }
    }
    closedir(dd);
    FILE *f = fopen("/root/.estacao/bateria.csv", "r"); if (f) { char l[160]; int n = 0; while (fgets(l, sizeof l, f)) n++; fclose(f); det_sec(_("Registro")); det("bateria.csv", _("%d linhas"), n); }
}
static void det_armazenamento(void) {
    FILE *f = setmntent("/proc/mounts", "r"); struct mntent *m; char a[32], b[32];
    if (f) { det_sec(_("Montados"));
        while ((m = getmntent(f))) {
            if (strcmp(m->mnt_type, "ubifs") && strcmp(m->mnt_type, "ext4") && strcmp(m->mnt_type, "vfat") && strcmp(m->mnt_type, "exfat") &&
                strcmp(m->mnt_type, "ntfs3") && strcmp(m->mnt_type, "cifs") && strcmp(m->mnt_type, "tmpfs")) continue;
            if (!strcmp(m->mnt_type, "tmpfs") && strcmp(m->mnt_dir, "/tmp")) continue;
            struct statvfs sv; if (statvfs(m->mnt_dir, &sv) || !sv.f_blocks) continue;
            fmt_bytes(a, sizeof a, (double)sv.f_bavail * sv.f_frsize); fmt_bytes(b, sizeof b, (double)sv.f_blocks * sv.f_frsize);
            char r[32]; snprintf(r, sizeof r, "%s", m->mnt_dir);
            det(r, _("%s livres de %s (%s, %s)"), a, b, m->mnt_type, m->mnt_fsname);
        }
        endmntent(f); }
    char p[200], n[64], v[64]; DIR *dd = opendir("/sys/class/ubi"); struct dirent *e;
    if (dd) { det_sec(_("Volumes UBI (NAND)"));
        while ((e = readdir(dd))) if (strchr(e->d_name, '_')) {
            snprintf(p, sizeof p, "/sys/class/ubi/%s/name", e->d_name); if (!le(p, n, sizeof n)) continue;
            snprintf(p, sizeof p, "/sys/class/ubi/%s/data_bytes", e->d_name); long long db = le_num(p, 0); fmt_bytes(v, sizeof v, (double)db);
            det(n, "%s (%s)", v, e->d_name);
        }
        closedir(dd); }
    f = fopen("/proc/mtd", "r");
    if (f) { char l[160]; int k = 0; det_sec(_("Partições da NAND")); if (fgets(l, sizeof l, f)) while (fgets(l, sizeof l, f) && k < 6) { char dev[16], nm[48]; unsigned long sz; if (sscanf(l, "%15[^:]: %lx %*x \"%47[^\"]\"", dev, &sz, nm) == 3) { fmt_bytes(v, sizeof v, (double)sz); det(dev, "%s · %s", nm, v); k++; } } fclose(f); }
}
static unsigned long long rx0, tx0; static double rt0;
static void det_rede(void) {
    for (int k = 0; k < C[3].n; k++) det(C[3].rot[k], "%s", C[3].val[k]);
    char b[200], l[256];
    if (readlink("/sys/class/net/wlan0/device/driver", b, sizeof b - 1) > 0) { b[sizeof b - 1] = 0; char *s = strrchr(b, '/'); det(_("Driver"), "%s", s ? s + 1 : b); }
    FILE *f = fopen("/proc/net/dev", "r");
    if (f) { while (fgets(l, sizeof l, f)) { char *c = strstr(l, "wlan0:"); if (!c) continue;
        unsigned long long rx, tx, d1; if (sscanf(c + 6, "%llu %llu %llu %llu %llu %llu %llu %llu %llu", &rx, &d1, &d1, &d1, &d1, &d1, &d1, &d1, &tx) == 9) {
            char a[32], t[32]; fmt_bytes(a, sizeof a, rx); fmt_bytes(t, sizeof t, tx); det(_("Recebido / enviado"), "%s / %s", a, t);
            double now = agora_s(); if (rt0 > 0 && now - rt0 > 0.2) det(_("Agora"), "↓ %s kB/s · ↑ %s kB/s", idioma_dec((rx - rx0) / (now - rt0) / 1e3, 1), idioma_dec((tx - tx0) / (now - rt0) / 1e3, 1));
            rx0 = rx; tx0 = tx; rt0 = now; } }
        fclose(f); }
    f = fopen("/proc/net/route", "r");
    if (f) { while (fgets(l, sizeof l, f)) { char ifc[16]; unsigned dst, gw; if (sscanf(l, "%15s %x %x", ifc, &dst, &gw) == 3 && dst == 0 && gw) { struct in_addr a = {gw}; det(_("Roteador"), "%s (%s)", inet_ntoa(a), ifc); } } fclose(f); }
    f = fopen("/etc/resolv.conf", "r");
    if (f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "nameserver", 10)) { l[strcspn(l, "\n")] = 0; det("DNS", "%s", l + 11); } fclose(f); }
    if (le("/proc/sys/kernel/hostname", b, sizeof b)) det(_("Nome"), "%s", b);
}
static void det_sistema(void) {
    char b[300]; struct utsname u; uname(&u);
    det("Kernel", "Linux %s", u.release); det(_("Compilado"), "%s", u.version);
    if (le("/etc/estacao-versao", b, sizeof b)) det(_("Versão"), "%s", b);
    double up = 0; FILE *f = fopen("/proc/uptime", "r"); if (f) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
    det(_("Ligado há"), "%dd %dh %02dmin", (int)up / 86400, ((int)up % 86400) / 3600, ((int)up % 3600) / 60);
    FILE *m = setmntent("/proc/mounts", "r"); struct mntent *e;
    if (m) { while ((e = getmntent(m))) if (!strcmp(e->mnt_dir, "/")) { det(_("Raiz"), "%s (%s)", e->mnt_fsname, e->mnt_type); break; } endmntent(m); }
    int np = 0; DIR *dd = opendir("/proc"); struct dirent *de; if (dd) { while ((de = readdir(dd))) if (de->d_name[0] >= '1' && de->d_name[0] <= '9') np++; closedir(dd); }
    det(_("Processos"), "%d", np);
    double cx, in, fk; unsigned long long ft; taxas(&cx, &in, &fk, &ft);
    det(_("Criados desde o boot"), "%llu", ft);
    if (le("/proc/cmdline", b, sizeof b)) det("cmdline", "%s", b);
    det(_("Idioma"), "%s", conf_le("idioma", "pt"));
    det(_("Tema"), "%s", conf_le("tema", "claro"));
}
static void coleta_aba(void) {
    nl = 0;
    switch (aba) { case 1: det_cpu(); break; case 2: det_gpu(); break; case 3: det_memoria(); break; case 4: det_tela(); break;
                   case 5: det_energia(); break; case 6: det_armazenamento(); break; case 7: det_rede(); break; case 8: det_sistema(); break; }
}
/* ---- desenho ---- */
static const char *TIT[6] = {N_("Processador"), N_("Memória"), N_("Bateria"), "Wi-Fi", N_("Gráficos e tela"), N_("Sistema")};
#define ABA_H 50
static void desenha_abas(void) {
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, ABA_H); cairo_fill(cr);
    double aw = (double)W / NABAS;
    for (int i = 0; i < NABAS; i++) {
        double x = i * aw;
        if (i == aba) { est_cor(cr, T.destaque, 1); est_ret(cr, x + 3, 5, aw - 6, ABA_H - 10, 10); cairo_fill(cr); }
        est_cor(cr, i == aba ? "#ffffff" : T.barra_txt, 1); est_texto(cr, _(ABAS[i]), x + aw / 2, ABA_H / 2.0 + 5, 13, i == aba, 1, aw - 8);
        zona(x, 0, aw, ABA_H, i);
    }
}
static void desenha_lista(void) {
    /* duas colunas quando não cabe numa; "#título" = subtítulo de seção */
    double y0 = ABA_H + 10, lh = 26; int cabe = (int)((H - y0 - 6) / lh), cols = nl > cabe ? 2 : 1;
    double cw = (W - 16 - (cols - 1) * 8) / cols;
    for (int col = 0; col < cols; col++) est_cartao(cr, 8 + col * (cw + 8), y0 - 4, cw, H - y0 - 2, 0);
    for (int i = 0; i < nl; i++) {
        int col = cols == 2 && i >= (nl + 1) / 2, k = col ? i - (nl + 1) / 2 : i;
        double x = 8 + col * (cw + 8), y = y0 + 18 + k * lh; if (y > H - 6) break;
        if (LR[i][0] == '#') { est_cor(cr, T.destaque, 1); est_texto(cr, LR[i] + 1, x + 14, y, 13, 1, 0, cw - 28); continue; }
        double rw = cols == 2 ? 118 : 170;
        est_cor(cr, T.texto2, 1); est_texto(cr, LR[i], x + 14, y, 12, 0, 0, rw - 8);
        est_cor(cr, T.texto, 1); est_texto(cr, LV[i], x + 14 + rw, y, 12.5, 1, 0, cw - rw - 26);
    }
}
static void desenha(void) {
    cairo_push_group(cr); tema_carrega(); est_fundo(cr, W, H); zonas_limpa();
    desenha_abas();
    if (aba) { desenha_lista(); cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d); return; }
    double m = 8, top = ABA_H + m, cw = (W - 3 * m) / 2, ch = (H - top - 3 * m) / 3;
    for (int i = 0; i < 6; i++) {
        double x = m + (i % 2) * (cw + m), y = top + (i / 2) * (ch + m); Cartao *c = &C[i];
        est_cartao(cr, x, y, cw, ch, 0);
        est_cor(cr, T.destaque, 1); est_texto(cr, _(TIT[i]), x + 12, y + 21, 14, 1, 0, cw * 0.5);
        if (c->cor_barra) {   /* barra de uso ao lado do título */
            double bx = x + cw * 0.52, bw = cw * 0.48 - 12;
            est_cor(cr, T.texto2, 0.2); est_ret(cr, bx, y + 11, bw, 9, 4.5); cairo_fill(cr);
            est_cor(cr, c->cor_barra, 1); est_ret(cr, bx, y + 11, bw * c->barra, 9, 4.5); cairo_fill(cr);
        }
        double ly = y + 38, lh = (ch - 44) / (c->n > 5 ? c->n : 5);
        for (int k = 0; k < c->n; k++) {
            est_cor(cr, T.texto2, 1); est_texto(cr, c->rot[k], x + 12, ly + k * lh, 11.5, 0, 0, 92);
            est_cor(cr, T.texto, 1); est_texto(cr, c->val[k], x + 108, ly + k * lh, 12, 1, 0, cw - 118);
        }
        static const int ABA_DO_CARTAO[6] = {1, 3, 5, 7, 2, 8};
        zona(x, y, cw, ch, 100 + ABA_DO_CARTAO[i]);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
int main(void) {
    if (getenv("SOBRE_PNG")) {   /* prévia sem X (notebook): os dados vêm do /proc da máquina que roda */
        tema_carrega(); idioma_inicia("sobre");
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        if (getenv("SOBRE_ABA")) aba = atoi(getenv("SOBRE_ABA"));
        carga_cpu(); double x1, x2, x3; unsigned long long x4; taxas(&x1, &x2, &x3, &x4); usleep(300000); coleta(); coleta_aba(); desenha(); cairo_surface_write_to_png(sup, getenv("SOBRE_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega(); idioma_inicia("sobre");
    if (est_ja_aberto(d, "sobre")) return 0;
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Sobre o tablet"), "sobre");
    XSelectInput(d, win, ExposureMask | StructureNotifyMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carga_cpu(); coleta();
    XEvent e; int alvo = -1;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {1, 0};
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0) {
                tema_carrega();
                if (idioma_confere()) est_janela_app(d, win, _("Sobre o tablet"), "sobre");   /* trocou o idioma: título novo */
                coleta(); coleta_aba(); desenha();
            }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) { if (aba) { aba = 0; desenha(); } else break; }
        else if (e.type == ButtonPress && e.xbutton.button == 1) { alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        else if (e.type == ButtonRelease && e.xbutton.button == 1) {   /* vale ao soltar, na mesma zona */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z >= 0 && z == alvo) { aba = z >= 100 ? z - 100 : z; coleta(); coleta_aba(); }
            alvo = -1; desenha();
        }
    }
    return 0;
}
