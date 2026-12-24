/* mede-abre.c (22/12/2026, docs/34-interfaces.md): mede quanto um programa X leva para abrir no tablet.
 * Inicia o comando, espera o 1º MapNotify de janela nova na raiz (o Matchbox mapeia a moldura) = "mapeou";
 * depois acompanha a CPU do processo (/proc/PID/stat) até ela parar de subir por 300 ms = "pronto".
 * Imprime: mapeou_ms pronto_ms cpu_ms rss_kb pss_kb. Com -k fecha o programa (SIGTERM, espera 3 s).
 * Uso: mede-abre [-k] [-p SEG_PAUSA_ANTES_DE_FECHAR] comando [args...]
 * Compilar: arm-linux-gcc -O2 -o mede-abre mede-abre.c -lX11 */
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <poll.h>
#include <sys/wait.h>

static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

static long cpu_ticks(pid_t p) {
    char c[64], b[1024]; snprintf(c, sizeof c, "/proc/%d/stat", p);
    FILE *f = fopen(c, "r"); if (!f) return -1;
    size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    char *s = strrchr(b, ')'); if (!s) return -1;
    long ut = 0, st = 0; int campo = 2;   /* depois do ')' vem o campo 3 (estado) */
    for (char *t = strtok(s + 1, " "); t; t = strtok(NULL, " ")) {
        campo++;
        if (campo == 14) ut = atol(t);
        if (campo == 15) { st = atol(t); break; }
    }
    return ut + st;
}

static long le_kb(pid_t p, const char *arq, const char *chave) {
    char c[64], l[256]; snprintf(c, sizeof c, "/proc/%d/%s", p, arq);
    FILE *f = fopen(c, "r"); if (!f) return -1; long v = -1; size_t n = strlen(chave);
    while (fgets(l, sizeof l, f)) if (!strncmp(l, chave, n)) { v = atol(l + n); break; }
    fclose(f); return v;
}

int main(int argc, char **argv) {
    int fecha = 0, pausa = 0, i = 1;
    for (; i < argc && argv[i][0] == '-'; i++) {
        if (!strcmp(argv[i], "-k")) fecha = 1;
        else if (!strcmp(argv[i], "-p") && i + 1 < argc) pausa = atoi(argv[++i]);
    }
    if (i >= argc) { fprintf(stderr, "uso: mede-abre [-k] [-p s] cmd...\n"); return 2; }
    Display *d = XOpenDisplay(NULL); if (!d) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    XSelectInput(d, DefaultRootWindow(d), SubstructureNotifyMask); XSync(d, True);
    long hz = sysconf(_SC_CLK_TCK);
    double t0 = agora();
    pid_t p = fork();
    if (p == 0) { execvp(argv[i], argv + i); _exit(127); }
    double tmap = -1, tpronto = -1; int fd = ConnectionNumber(d);
    while (tmap < 0 && agora() - t0 < 15000) {
        while (XPending(d)) { XEvent e; XNextEvent(d, &e); if (e.type == MapNotify && tmap < 0) tmap = agora() - t0; }
        if (tmap >= 0) break;
        struct pollfd pf = { fd, POLLIN, 0 }; poll(&pf, 1, 20);
        if (waitpid(p, NULL, WNOHANG) == p) { fprintf(stderr, "o programa saiu antes de mapear\n"); return 3; }
    }
    long ult = cpu_ticks(p); double desde = agora();
    while (agora() - t0 < 20000) {
        usleep(20000); long c = cpu_ticks(p); if (c < 0) break;
        if (c != ult) { ult = c; desde = agora(); }
        else if (agora() - desde >= 300) { tpronto = desde - t0; break; }
    }
    long rss = le_kb(p, "status", "VmRSS:"), pss = le_kb(p, "smaps_rollup", "Pss:");
    printf("mapeou_ms=%.0f pronto_ms=%.0f cpu_ms=%ld rss_kb=%ld pss_kb=%ld\n", tmap, tpronto, ult * 1000 / hz, rss, pss);
    fflush(stdout);
    if (fecha) {
        if (pausa) sleep(pausa);
        kill(p, SIGTERM);
        for (int k = 0; k < 150 && waitpid(p, NULL, WNOHANG) != p; k++) usleep(20000);
        if (waitpid(p, NULL, WNOHANG) == 0) { kill(p, SIGKILL); waitpid(p, NULL, 0); }
    }
    XCloseDisplay(d); return 0;
}
