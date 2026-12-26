/*
 * standby-tela: apaga o backlight após N s sem toque; o botão Power (axp20x-pek) acende/apaga.
 * Com a tela apagada o touch é "grabado" (EVIOCGRAB) para os toques não chegarem aos apps.
 * 5 s antes de apagar a tela escurece (um toque devolve o brilho). Ao apagar/acender roda
 * "energia apagada|acesa" (CPU limitada com a tela apagada; ver /usr/bin/energia).
 * Uso: standby-tela [segundos]   (padrão 30; também STANDBY_SEGUNDOS)
 * Atividade vinda de fora (02/12): quem prende o touch (controle virtual dos jogos) não deixa os toques
 * chegarem aqui; ele avisa com SIGUSR1 (pid em /tmp/standby-tela.pid) e o tempo recomeça.
 * Acender de fora (08/12): SIGUSR2 acende a tela apagada e solta o touch (alarme do app Relógio tocando).
 * Quem manda deve conferir /tmp/standby-tela.acende antes: o standby-tela antigo não trata o SIGUSR2 e morreria.
 * Segurar o Power (16/12): toque curto (< 1,5 s) apaga/acende como antes, agora ao SOLTAR; segurado 1,5 s abre o
 * menu-energia (Desligar / Reiniciar / Cancelar), acendendo a tela se estiver apagada. O AXP209 ainda corta a
 * energia à força com ~6 s apertado (saída de emergência no hardware).
 * Inibição (21/12, pedido do Alan: "jogo em tela cheia não pode apagar"): antes de escurecer/apagar por tempo, confere
 *   1. /tmp/inibe-tela/<pid>: arquivo criado por um app nosso (est_inibe_tela no estacao.h, ou "inibe-tela" no shell);
 *      vale enquanto o processo <pid> existir (arquivo de quem morreu é apagado aqui);
 *   2. a janela ativa do X com _NET_WM_STATE_FULLSCREEN (jogos SDL, vídeos, câmera). A consulta ao X roda num
 *      processo filho com prazo de 2 s: X fora do ar, reiniciando ou travado não derruba nem prende o standby.
 *   Inibido: o tempo recomeça (nova conferência a cada ciclo, ~1 fork por ciclo só com a tela acesa).
 *   O Power continua apagando na hora (é o usuário pedindo); a guarda da bateria (3%) desliga de qualquer jeito.
 * Toque acelera (26/12, "o menu está lento"): com o schedutil a CPU fica em 240–432 MHz parada e leva 50–100 ms para subir
 *   (rate_limit 50 ms); o 1º quadro depois de um toque saía 2,3× mais lento (Configurações: 148 ms em vez de 63). No 1º evento
 *   do touch com a tela acesa, scaling_min_freq = scaling_max_freq (respeita o modo econômico e a tela apagada); 1 s sem
 *   toque, volta ao mínimo de antes. Duas escritas por gesto, nenhum processo. TOQUE_ACELERA=0 desliga.
 */
#include <errno.h>
#include <sys/wait.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <dirent.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>

#define CPUF "/sys/devices/system/cpu/cpu0/cpufreq/"
static int acel_on = -1; static char acel_min[16]; static double acel_ult;
static int le_s(const char *a, char *o, size_t n) { int f = open(a, O_RDONLY); if (f < 0) return 0; int k = read(f, o, n - 1); close(f); if (k <= 0) return 0; o[k] = 0; o[strcspn(o, "\n")] = 0; return 1; }
static void escreve_s(const char *a, const char *v) { int f = open(a, O_WRONLY); if (f < 0) return; if (write(f, v, strlen(v)) < 0) {} close(f); }
static void acelera(int sim, double t) {
    if (acel_on < 0) { const char *e = getenv("TOQUE_ACELERA"); acel_on = !(e && *e == '0') && access(CPUF "scaling_min_freq", W_OK) == 0 ? 0 : 2; }
    if (acel_on == 2) return;
    if (sim) { acel_ult = t; if (acel_on) return; char mx[16];
        if (!le_s(CPUF "scaling_min_freq", acel_min, sizeof acel_min) || !le_s(CPUF "scaling_max_freq", mx, sizeof mx)) return;
        escreve_s(CPUF "scaling_min_freq", mx); acel_on = 1; }
    else if (acel_on == 1) { escreve_s(CPUF "scaling_min_freq", acel_min); acel_on = 0; }
}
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
static void energia(const char *modo) {
    if (fork() == 0) { execlp("energia", "energia", modo, (char *)NULL); _exit(127); }
}
/* brilho: lê/escreve o primeiro backlight */
static int brilho(int novo) {
    glob_t g; int v = -1;
    if (glob("/sys/class/backlight/*/brightness", 0, NULL, &g)) return -1;
    FILE *f = fopen(g.gl_pathv[0], novo >= 0 ? "w" : "r");
    if (f) { if (novo >= 0) { fprintf(f, "%d", novo); v = novo; } else if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); }
    globfree(&g); return v;
}
static int esmaecida, brilho_antes = -1;
static void esmaece(int sim) {
    if (sim && !esmaecida) { brilho_antes = brilho(-1); if (brilho_antes > 1) brilho(brilho_antes > 3 ? brilho_antes / 3 : 1); esmaecida = 1; }
    else if (!sim && esmaecida) { if (brilho_antes > 0) brilho(brilho_antes); esmaecida = 0; }
}
static void tela(int ligar, int fd_touch) {
    esmaece(0);   /* devolve o brilho antes de apagar/acender (o apagado é pelo bl_power) */
    glob_t g;
    if (!glob("/sys/class/backlight/*/bl_power", 0, NULL, &g)) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            FILE *f = fopen(g.gl_pathv[i], "w"); if (f) { fputs(ligar ? "0" : "4", f); fclose(f); }
        }
        globfree(&g);
    }
    if (fd_touch >= 0) ioctl(fd_touch, EVIOCGRAB, ligar ? 0 : 1);
    energia(ligar ? "acesa" : "apagada");
    printf("tela %s\n", ligar ? "LIGADA" : "apagada"); fflush(stdout);
}
static volatile sig_atomic_t atividade;
static void ao_usr1(int s) { (void)s; atividade = 1; }
static volatile sig_atomic_t acender;
static void ao_usr2(int s) { (void)s; acender = 1; }
static void menu_energia(void) {
    if (fork() == 0) { setenv("DISPLAY", getenv("DISPLAY") ? getenv("DISPLAY") : ":0", 1);
        execlp("menu-energia", "menu-energia", (char *)NULL); _exit(127); }
}
/* 1 = algum app vivo pediu a tela acesa (/tmp/inibe-tela/<pid>) */
static int inibe_arquivo(void) {
    DIR *d = opendir("/tmp/inibe-tela"); struct dirent *e; int sim = 0;
    if (!d) return 0;
    while ((e = readdir(d))) {
        char *fim; long pid = strtol(e->d_name, &fim, 10);
        if (e->d_name[0] == '.' || *fim || pid <= 1) continue;
        if (kill((pid_t)pid, 0) == 0 || errno == EPERM) { sim = 1; continue; }
        char p[300]; snprintf(p, sizeof p, "/tmp/inibe-tela/%s", e->d_name); unlink(p);   /* dono morreu */
    }
    closedir(d); return sim;
}
/* no filho: sai 0 se a janela ativa está em tela cheia (_NET_WM_STATE_FULLSCREEN) */
static int filho_tela_cheia(void) {
    if (!getenv("DISPLAY")) setenv("DISPLAY", ":0", 1);
    /* iniciado pelo init: HOME=/ e sem XAUTHORITY; o X do startx aceita o cookie do /root/.Xauthority
       (sem isto: "Authorization required" e a tela cheia nunca inibia; achado no teste de 21/12) */
    if (!getenv("XAUTHORITY") && access("/root/.Xauthority", R_OK) == 0) setenv("XAUTHORITY", "/root/.Xauthority", 1);
    Display *d = XOpenDisplay(NULL); if (!d) return 1;
    Window r = DefaultRootWindow(d), w = 0; int achou = 0;
    Atom at, a_ativa = XInternAtom(d, "_NET_ACTIVE_WINDOW", False), a_est = XInternAtom(d, "_NET_WM_STATE", False),
         a_cheia = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
    int fmt; unsigned long n, resto; unsigned char *p = NULL;
    if (XGetWindowProperty(d, r, a_ativa, 0, 1, False, XA_WINDOW, &at, &fmt, &n, &resto, &p) == Success && p && n)
        w = *(Window *)p;
    if (p) { XFree(p); p = NULL; }
    if (w && XGetWindowProperty(d, w, a_est, 0, 32, False, XA_ATOM, &at, &fmt, &n, &resto, &p) == Success && p) {
        for (unsigned long i = 0; i < n; i++) if (((Atom *)p)[i] == a_cheia) achou = 1;
        XFree(p);
    }
    XCloseDisplay(d); return achou ? 0 : 1;
}
static double agora(void);
static int inibe_tela_cheia(void) {
    signal(SIGCHLD, SIG_DFL);   /* para o waitpid (o normal aqui é SIG_IGN, sem zumbis) */
    pid_t f = fork(); int r = 0;
    if (f == 0) _exit(filho_tela_cheia());
    if (f > 0) {
        double t0 = agora(); int st = 0; pid_t w;
        while ((w = waitpid(f, &st, WNOHANG)) == 0 && agora() - t0 < 2.0) usleep(20000);
        if (w == f) r = WIFEXITED(st) && WEXITSTATUS(st) == 0;
        else { kill(f, SIGKILL); waitpid(f, NULL, 0); }   /* X travado: não inibe, não prende */
    }
    signal(SIGCHLD, SIG_IGN);
    return r;
}
static int inibido(void) { return inibe_arquivo() || inibe_tela_cheia(); }
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(int argc, char **argv) {
    int seg = argc > 1 ? atoi(argv[1]) : (getenv("STANDBY_SEGUNDOS") ? atoi(getenv("STANDBY_SEGUNDOS")) : 30);
    int ft = -1, fp = -1;
    for (int i = 0; i < 30 && (ft < 0 || fp < 0); i++) {   /* drivers podem subir depois */
        if (ft < 0) ft = abre_por_nome("silead_ts");
        if (fp < 0) fp = abre_por_nome("axp20x-pek");
        if (ft < 0 || fp < 0) sleep(1);
    }
    if (fp < 0) { fprintf(stderr, "botão power (axp20x-pek) não encontrado\n"); return 1; }
    signal(SIGCHLD, SIG_IGN);
    struct sigaction sa = {0}; sa.sa_handler = ao_usr1; sigaction(SIGUSR1, &sa, NULL);   /* sem SA_RESTART: acorda o poll */
    sa.sa_handler = ao_usr2; sigaction(SIGUSR2, &sa, NULL);
    FILE *pf = fopen("/tmp/standby-tela.pid", "w"); if (pf) { fprintf(pf, "%d\n", (int)getpid()); fclose(pf); }
    pf = fopen("/tmp/standby-tela.acende", "w"); if (pf) fclose(pf);   /* anuncia que entende o SIGUSR2 (o antigo morreria) */
    int ligada = 1, avisou = 0; double ultimo = agora();
    double apertou = 0;   /* instante em que o Power foi apertado (0 = solto ou já tratado como longo) */
    const double LONGO = 1.5;
    struct input_event ev;
    for (;;) {
        if (atividade) { atividade = 0; if (ligada) { ultimo = agora(); esmaece(0); acelera(1, ultimo); } }
        if (acender) { acender = 0; if (!ligada) { ligada = 1; tela(1, ft); } ultimo = agora(); esmaece(0); }
        struct pollfd p[2] = {{fp, POLLIN, 0}, {ft, POLLIN, 0}};
        int n = ft >= 0 ? 2 : 1;
        if (apertou && agora() - apertou >= LONGO) {   /* segurou: menu de energia */
            apertou = 0;
            if (!ligada) { ligada = 1; tela(1, ft); }
            ultimo = agora(); esmaece(0); menu_energia(); continue;
        }
        int espera = ligada ? (int)((ultimo + seg - agora()) * 1000) : -1;
        if (apertou) { int e2 = (int)((apertou + LONGO - agora()) * 1000) + 1; if (espera < 0 || e2 < espera) espera = e2; }
        /* hora de escurecer (ou de apagar, com tempo curto): um app pediu tela acesa ou há tela cheia na frente? */
        if (ligada && !esmaecida && espera <= (seg > 10 ? 5000 : 0) && inibido()) {
            ultimo = agora(); if (!avisou) { printf("inibido: tela acesa\n"); fflush(stdout); avisou = 1; } continue;
        }
        if (ligada && !esmaecida && espera <= (seg > 10 ? 5000 : 0)) avisou = 0;   /* sem inibição: volta a avisar */
        if (ligada && espera <= 0) {
            if (inibido()) { esmaece(0); ultimo = agora(); continue; }   /* pediu durante o escurecido */
            acelera(0, 0); tela(0, ft); ligada = 0; continue;
        }
        if (ligada && seg > 10) {   /* 5 s antes: escurece */
            if (espera <= 5000) esmaece(1); else espera -= 5000;
        }
        if (acel_on == 1) { int e3 = (int)((acel_ult + 1.0 - agora()) * 1000) + 1; if (e3 <= 0) { acelera(0, 0); } else if (espera < 0 || e3 < espera) espera = e3; }
        if (poll(p, n, espera) < 0) continue;   /* EINTR (SIGUSR1): trata a atividade no topo */
        if (p[0].revents & POLLIN)
            while (read(fp, &ev, sizeof ev) == sizeof ev)
                if (ev.type == EV_KEY && ev.code == KEY_POWER) {
                    if (ev.value == 1) apertou = agora();
                    else if (ev.value == 0 && apertou) {   /* soltou antes de 1,5 s: toque curto */
                        apertou = 0; ligada = !ligada; if (!ligada) acelera(0, 0); tela(ligada, ft); ultimo = agora();
                    }
                }
        if (n > 1 && (p[1].revents & POLLIN))
            while (read(ft, &ev, sizeof ev) == sizeof ev)
                if (ligada) { ultimo = agora(); esmaece(0); acelera(1, ultimo); }   /* apagada: toques engolidos pelo grab */
    }
}
