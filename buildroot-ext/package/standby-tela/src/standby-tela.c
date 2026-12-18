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
 */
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
    int ligada = 1; double ultimo = agora();
    double apertou = 0;   /* instante em que o Power foi apertado (0 = solto ou já tratado como longo) */
    const double LONGO = 1.5;
    struct input_event ev;
    for (;;) {
        if (atividade) { atividade = 0; if (ligada) { ultimo = agora(); esmaece(0); } }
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
        if (ligada && espera <= 0) { tela(0, ft); ligada = 0; continue; }
        if (ligada && seg > 10) {   /* 5 s antes: escurece */
            if (espera <= 5000) esmaece(1); else espera -= 5000;
        }
        if (poll(p, n, espera) < 0) continue;   /* EINTR (SIGUSR1): trata a atividade no topo */
        if (p[0].revents & POLLIN)
            while (read(fp, &ev, sizeof ev) == sizeof ev)
                if (ev.type == EV_KEY && ev.code == KEY_POWER) {
                    if (ev.value == 1) apertou = agora();
                    else if (ev.value == 0 && apertou) {   /* soltou antes de 1,5 s: toque curto */
                        apertou = 0; ligada = !ligada; tela(ligada, ft); ultimo = agora();
                    }
                }
        if (n > 1 && (p[1].revents & POLLIN))
            while (read(ft, &ev, sizeof ev) == sizeof ev)
                if (ligada) { ultimo = agora(); esmaece(0); }   /* apagada: toques engolidos pelo grab */
    }
}
