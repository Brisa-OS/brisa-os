/*
 * teclas: botões físicos do tablet (LRADC: volume −/+ e Home) lidos DIRETO do /dev/input, com
 * exclusividade (EVIOCGRAB): nenhum app/jogo em tela cheia "segura" os botões.
 *   Home      → alternador (apps abertos; Home de novo fecha o alternador)
 *   Volume ±  → comando "volume ±5" (grava o volume escolhido e avisa a casca com SIGUSR1 para mostrar na barra)
 *   Home segurado ~1 s → captura de tela (o alternador só abre num toque rápido no Home)
 *   (Home + Volume − não funciona: o LRADC é uma escada de resistores num único ADC — dois botões
 *    juntos viram outra tensão, não dois eventos. 28/11)
 * Vale para qualquer sessão (Matchbox ou Weston). Iniciado pelo .xinitrc.
 */
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <poll.h>
#include <time.h>

static int abre_lradc(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128];
    if (!dir) return -1;
    while ((e = readdir(dir))) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        int ok = fgets(nome, sizeof nome, f) && strstr(nome, "lradc"); fclose(f);
        if (ok) { snprintf(p, sizeof p, "/dev/input/%s", e->d_name); closedir(dir); return open(p, O_RDONLY); }
    }
    closedir(dir); return -1;
}
static void roda(const char *cmd) {
    if (fork() == 0) { setsid(); execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
}
int main(void) {
    signal(SIGCHLD, SIG_IGN);
    if (!getenv("DISPLAY")) setenv("DISPLAY", ":0", 1);
    int fd = -1;
    for (int i = 0; i < 30 && (fd = abre_lradc()) < 0; i++) sleep(1);
    if (fd < 0) { fprintf(stderr, "teclas: LRADC não encontrado\n"); return 1; }
    if (ioctl(fd, EVIOCGRAB, 1)) perror("teclas: EVIOCGRAB");   /* só nós recebemos os botões */
    struct input_event ev; int home = 0, capturou = 0; struct timespec t0 = {0, 0};
    for (;;) {
        /* com o Home apertado, acorda a cada 50 ms para ver se já passou 1 s */
        struct pollfd p = {fd, POLLIN, 0};
        int r = poll(&p, 1, home && !capturou ? 50 : -1);
        if (r == 0) {
            struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
            if ((t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000 >= 1000) { capturou = 1; roda("captura"); }
            continue;
        }
        if (r < 0 || read(fd, &ev, sizeof ev) != sizeof ev) break;
        if (ev.type != EV_KEY) continue;
        int eh_home = ev.code == KEY_HOMEPAGE || ev.code == KEY_HOME || ev.code == KEY_BACK;
        if (eh_home) {   /* toque rápido = alternador (ao soltar); segurado 1 s = captura */
            if (ev.value == 1) { home = 1; capturou = 0; clock_gettime(CLOCK_MONOTONIC, &t0); }
            else if (ev.value == 0) {
                /* 23/12: durante a calibração do toque o Home CANCELA (o calibrador restaura a matriz anterior no
                   SIGTERM); /tmp/calibrando órfão (ninguém para matar) é apagado e o Home volta a abrir o alternador */
                if (home && !capturou) roda(access("/tmp/calibrando", F_OK) == 0
                    ? "killall -TERM calibra-toque teste-toque 2>/dev/null || { rm -f /tmp/calibrando; alternador; }" : "alternador");
                home = 0;
            }
            continue;
        }
        if (ev.value == 0) continue;   /* aperto (1) e repetição (2) */
        switch (ev.code) {
        /* 23/12: "volume" = ponto único (grava o volume escolhido e avisa a casca: lançador ou brisa-classica, em
           qualquer interface; antes era amixer + "killall lancador", e na Clássica/Retrô nada gravava o arquivo) */
        case KEY_VOLUMEUP:   roda("volume +5 >/dev/null"); break;
        case KEY_VOLUMEDOWN: roda("volume -5 >/dev/null"); break;
        }
    }
    return 0;
}
