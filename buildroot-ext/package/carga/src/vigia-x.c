/*
 * vigia-x — vigia da sessão gráfica (25/12/2026). O watchdog (S04watchdog) só cobre o kernel: em 25/12 18:43 o X ficou
 * preso (CPU 77%, rede e console mortos) e o watchdog do BusyBox seguiu alimentando; o Alan reiniciou na mão.
 *
 * O que faz, sem processo nenhum no laço (custo em repouso ≈ 0):
 *   - mantém UMA conexão xcb com o X e, a cada VX_INTERVALO s (10), manda um GetInputFocus e espera a resposta com poll();
 *     o X "sem resposta" = pedido pendente há mais de VX_PRAZO s (60). Não reconecta enquanto o X existir e responder;
 *   - lê o /dev/kmsg (só as linhas novas) atrás de erro fatal da GPU: "lima" + "page fault"/"mmu" (GPU travada: só
 *     reinício, docs/30 20/12), ou 3+ "lima" + "timeout"/"error" em 60 s;
 *   - X sem resposta por VX_PRAZO s, ou GPU fatal: salva dmesg, ps, o fim do boot-N.log e do Xorg.0.log em
 *     /mnt/sd/logs/travamentos/<data>.txt e reinicia (sync + reboot(RB_AUTOBOOT)). Se o reboot não andar em 30 s, mata o
 *     watchdog (SIGKILL, sem o "V" de saída): o hardware reinicia em ~16 s.
 * Não reinicia (só anota uma vez) se:
 *   - o X não existe (o S99estacao está subindo outro, ou parou de propósito: /tmp/.x-parar) — não é "preso";
 *   - o atualiza-sistema está rodando (processo com esse nome);
 *   - /tmp/vigia-x-so-anota existe ou VX_SO_ANOTA=1 (testes: o "reinício" vira uma linha no log).
 * Tela apagada (standby) não é problema: o X continua respondendo. A trava de testes (/tmp/tablet-teste.lock) não impede
 * o reinício: só um X que não responde por 60 s dispara, e isso não é teste legítimo.
 * Estado (para o teste): /tmp/vigia-x-estado (reescrito só quando muda). "semvigiax" no cmdline: não roda (S99vigia-x).
 * Teste: vigia-x-teste (kill -STOP no X com VX_SO_ANOTA=1).
 */
#define _GNU_SOURCE
#include <xcb/xcb.h>
#include <xcb/xcbext.h>   /* xcb_poll_for_reply */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <signal.h>
#include <dirent.h>
#include <errno.h>
#include <sched.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/reboot.h>

static int INTERVALO = 10, PRAZO = 60, SO_ANOTA_ENV, SO_ANOTA;
static const char *LOGDIR = "/mnt/sd/logs/travamentos", *ESTADO = "/tmp/vigia-x-estado";
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static void kmsg(const char *m) { int f = open("/dev/kmsg", O_WRONLY); if (f >= 0) { dprintf(f, "vigia-x: %s\n", m); close(f); } }

/* estado para o teste: só reescreve quando muda */
static char est_ult[300];
static void estado(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void estado(const char *fmt, ...) {
    char b[300]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if (!strcmp(b, est_ult)) return;
    snprintf(est_ult, sizeof est_ult, "%s", b);
    char tmp[64]; snprintf(tmp, sizeof tmp, "%s.n", ESTADO); FILE *f = fopen(tmp, "w"); if (!f) return;
    fprintf(f, "%s\n", b); fclose(f); rename(tmp, ESTADO);
}

/* processo por nome (comm), lendo o /proc: só quando é preciso decidir (nunca no laço de repouso) */
static int proc_de(const char *nome) {
    DIR *d = opendir("/proc"); if (!d) return 0; struct dirent *e; int pid = 0;
    while (!pid && (e = readdir(d))) {
        if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
        char p[64], c[32] = ""; snprintf(p, sizeof p, "/proc/%s/comm", e->d_name);
        int f = open(p, O_RDONLY); if (f < 0) continue; int n = read(f, c, sizeof c - 1); close(f);
        if (n > 0) { c[n] = 0; c[strcspn(c, "\n")] = 0; if (!strcmp(c, nome)) pid = atoi(e->d_name); }
    }
    closedir(d); return pid;
}
static int x_pid(void) { int p = proc_de("Xorg"); return p ? p : proc_de("X"); }
static int existe(const char *p) { return access(p, F_OK) == 0; }

/* roda um comando de shell com prazo (só na hora do travamento); o filho não herda nada nosso */
static void roda(const char *cmd, int prazo) {
    pid_t p = fork(); if (p < 0) return;
    if (!p) { for (int i = 3; i < 256; i++) close(i); setsid();   /* herda a prioridade (FIFO 10): num X que come a CPU, o log ainda sai */
              execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
    for (int t = 0; t < prazo * 10; t++) { if (waitpid(p, NULL, WNOHANG) == p) return; usleep(100000); }
    kill(-p, SIGKILL); kill(p, SIGKILL); waitpid(p, NULL, 0);
}

static void salva(const char *motivo, char *arq, size_t n) {
    time_t t = time(NULL); char dt[32]; strftime(dt, sizeof dt, "%Y%m%d-%H%M%S", localtime(&t));
    const char *dir = existe("/mnt/sd/logs") || strcmp(LOGDIR, "/mnt/sd/logs/travamentos") ? LOGDIR : "/tmp/travamentos";
    mkdir("/mnt/sd/logs", 0755); mkdir(dir, 0755);
    snprintf(arq, n, "%s/%s%s.txt", dir, dt, SO_ANOTA ? "-anotado" : "");
    char cmd[1200];
    snprintf(cmd, sizeof cmd,
             "{ echo '== vigia-x: %s (%s)'; cat /etc/estacao-build 2>/dev/null; uptime; echo '== ps'; ps; echo '== top'; top -b -n1 | head -25;"
             " echo '== meminfo'; head -20 /proc/meminfo; echo '== dmesg'; dmesg | tail -150;"
             " b=$(ls -t /mnt/sd/logs/boot-*.log 2>/dev/null | head -1); echo \"== fim do $b\"; [ -n \"$b\" ] && tail -60 \"$b\";"
             " echo '== Xorg.0.log'; tail -60 /var/log/Xorg.0.log; } > '%s' 2>&1",
             motivo, SO_ANOTA ? "só anota" : "reiniciando", arq);
    roda(cmd, 25);
}

static void reinicia(const char *motivo) {
    SO_ANOTA = SO_ANOTA_ENV || existe("/tmp/vigia-x-so-anota");   /* testes que param o X de propósito */
    char arq[300]; salva(motivo, arq, sizeof arq);
    if (SO_ANOTA) { estado("x=anotado motivo=%s arq=%s", motivo, arq); kmsg("só anota (teste): não reinicia"); return; }
    char m[300]; snprintf(m, sizeof m, "%s: reiniciando (log %s)", motivo, arq); kmsg(m);
    estado("x=reiniciando motivo=%s arq=%s", motivo, arq);
    pid_t g = fork();   /* guarda: se o reboot não andar em 30 s, para de alimentar o watchdog (SIGKILL: sem o "V") */
    if (g == 0) { sleep(30); kmsg("reboot não andou em 30 s: matando o watchdog (o hardware reinicia em ~16 s)");
                  int w; while ((w = proc_de("watchdog"))) { kill(w, SIGKILL); usleep(200000); } _exit(0); }
    pid_t s = fork(); if (s == 0) { sync(); _exit(0); }   /* sync com prazo (o cartão pode estar preso) */
    for (int t = 0; t < 100 && waitpid(s, NULL, WNOHANG) != s; t++) usleep(100000);
    reboot(RB_AUTOBOOT);
    for (;;) pause();   /* o reboot falhou: a guarda cuida */
}

/* GPU: lê só o que é novo no /dev/kmsg */
static int kfd = -1; static double gpu_t[8]; static int gpu_n;
static int gpu_fatal(char *det, size_t n) {
    if (kfd < 0) return 0;
    char b[8192]; ssize_t r;
    while ((r = read(kfd, b, sizeof b - 1)) != 0) {
        if (r < 0) { if (errno == EPIPE) continue; if (errno != EAGAIN) lseek(kfd, 0, SEEK_END); break; }   /* EPIPE: registro sobrescrito; EAGAIN: acabou */
        b[r] = 0; char *msg = strchr(b, ';'); msg = msg ? msg + 1 : b; msg[strcspn(msg, "\n")] = 0;
        if (!strstr(msg, "lima")) continue;
        if (strstr(msg, "page fault") || strstr(msg, "mmu")) { snprintf(det, n, "GPU: %.200s", msg); return 1; }
        if (strstr(msg, "timeout") || strstr(msg, "error")) {
            double t = agora(); gpu_t[gpu_n++ % 8] = t; int k = 0;
            for (int i = 0; i < 8 && i < gpu_n; i++) if (t - gpu_t[i] <= 60) k++;
            if (k >= 3) { snprintf(det, n, "GPU: %d erros em 60 s, último: %.160s", k, msg); return 1; }
        }
    }
    return 0;
}

static volatile sig_atomic_t alarme;
static void ao_alarme(int s) { (void)s; alarme = 1; }

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    const char *e;
    if ((e = getenv("VX_INTERVALO")) && atoi(e) > 0) INTERVALO = atoi(e);
    if ((e = getenv("VX_PRAZO")) && atoi(e) > 0) PRAZO = atoi(e);
    if ((e = getenv("VX_LOGDIR")) && *e) LOGDIR = e;
    if ((e = getenv("VX_ESTADO")) && *e) ESTADO = e;
    SO_ANOTA_ENV = (e = getenv("VX_SO_ANOTA")) && *e == '1';
    if (!getenv("DISPLAY")) setenv("DISPLAY", ":0", 1);
    if (!getenv("XAUTHORITY") && !getenv("HOME")) setenv("HOME", "/root", 1);
    signal(SIGPIPE, SIG_IGN);
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = ao_alarme; sigaction(SIGALRM, &sa, NULL);   /* sem SA_RESTART */
    if (!getenv("VX_SEM_PRIORIDADE")) {   /* acima do X (nice -10) e abaixo do watchdog (FIFO 50): nada de laço aqui */
        struct sched_param sp = {.sched_priority = 10}; sched_setscheduler(0, SCHED_FIFO, &sp);
        FILE *f = fopen("/proc/self/oom_score_adj", "w"); if (f) { fputs("-1000", f); fclose(f); }
    }
    kfd = open("/dev/kmsg", O_RDONLY | O_NONBLOCK); if (kfd >= 0) lseek(kfd, 0, SEEK_END);

    xcb_connection_t *c = NULL; int pend = 0; unsigned seq = 0; double t_pedido = 0, t_sem_x = 0, t_prox = 0; int anotado = 0;
    char det[300];
    for (;;) {
        double t = agora();
        if (c) { xcb_generic_event_t *ev; while ((ev = xcb_poll_for_event(c))) free(ev); }   /* MappingNotify etc.: o fd não fica "legível" à toa */
        if (gpu_fatal(det, sizeof det)) {
            if (proc_de("atualiza-sistem")) estado("x=gpu_erro_durante_atualizacao");
            else reinicia(det);
        }
        if (!c) {   /* conecta (com prazo: o X preso aceita o socket e não responde o handshake) */
            if (t < t_prox) goto dorme;
            alarme = 0; alarm(5); c = xcb_connect(NULL, NULL); alarm(0);
            if (xcb_connection_has_error(c)) {
                xcb_disconnect(c); c = NULL; t_prox = t + INTERVALO;
                if (!x_pid() || existe("/tmp/.x-parar")) { t_sem_x = 0; estado("x=ausente"); goto dorme; }   /* X subindo/parado: não é preso */
                if (!t_sem_x) t_sem_x = t;
                estado("x=sem_conexao ha=%.0f", t - t_sem_x);
                if (t - t_sem_x >= PRAZO) goto travou;
                goto dorme;
            }
            t_sem_x = 0; pend = 0; anotado = 0;
        }
        if (!pend) {
            if (t >= t_prox) { seq = xcb_get_input_focus(c).sequence; xcb_flush(c); pend = 1; t_pedido = t; t_prox = t + INTERVALO; }
        } else {
            void *rep = NULL; xcb_generic_error_t *err = NULL;
            if (xcb_poll_for_reply(c, seq, &rep, &err)) { free(rep); free(err); pend = 0; anotado = 0; estado("x=ok"); }
            else if (xcb_connection_has_error(c)) { xcb_disconnect(c); c = NULL; pend = 0; t_prox = t + 2; t_sem_x = t; continue; }
            else if (t - t_pedido >= PRAZO) { t_sem_x = t_pedido; goto travou; }
            else if (t - t_pedido >= INTERVALO) estado("x=sem_resposta ha=%.0f", t - t_pedido);
        }
        goto dorme;
    travou:
        if (proc_de("atualiza-sistem")) { estado("x=sem_resposta_durante_atualizacao ha=%.0f", t - t_sem_x); goto dorme; }
        if (!anotado) {
            snprintf(det, sizeof det, "X sem resposta há %.0f s", t - t_sem_x);
            reinicia(det); anotado = 1;   /* só anota: uma vez por travamento; reiniciando: não volta */
        }
    dorme:;
        /* próximo instante que interessa: o próximo pedido, ou (pedido pendente) o próximo múltiplo do intervalo e o prazo */
        int ms = INTERVALO * 1000; double alvo = 0, a = agora();
        if (pend) { double el = a - t_pedido, prox = t_pedido + ((int)(el / INTERVALO) + 1) * INTERVALO;
                    alvo = el < PRAZO && t_pedido + PRAZO < prox ? t_pedido + PRAZO : prox; }
        else if (c) alvo = t_prox;
        if (alvo) { double r = alvo - a; ms = r > 0 ? (int)(r * 1000) + 10 : 10; if (ms > INTERVALO * 1000) ms = INTERVALO * 1000; }
        struct pollfd pf[2]; int np = 0;
        if (c) { pf[np].fd = xcb_get_file_descriptor(c); pf[np].events = POLLIN; np++; }
        if (kfd >= 0) { pf[np].fd = kfd; pf[np].events = POLLIN; np++; }
        poll(pf, np, ms);
    }
}
