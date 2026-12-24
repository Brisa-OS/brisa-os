/*
 * luz-noturna — Brisa Luz noturna (C8 do docs/28, 21/12/2026, alpha 0.1): tons quentes e brilho por horário.
 *
 * Por que não xrandr --gamma: o driver de vídeo do A13 (sun4i-drm, kernel 6.12) não tem tabela de gamma (nenhum
 * gamma_set/GAMMA_LUT no sun4i); o xrandr aceita o comando e nada muda. Alternativa leve: a "correção de cor de saída"
 * do display backend do A13 (DE_BE0 @ 0x01e60000, registros OCCTL 0x9c0 e OCR/OCG/OCBCOEF 0x9d0–0x9fc: matriz 3×4 em
 * ponto fixo, 0x400 = 1,0). O driver só usa essa matriz na saída de TV; no LCD ela fica livre. Escrevemos pelo
 * /dev/mem (CONFIG_DEVMEM=y, sem STRICT_DEVMEM) e pedimos a carga dos registros (REGBUFFCTL 0x870, como o driver).
 * Sem processo nenhum: só escrita em memória; a captura de tela (X) não mostra o tom (ele é aplicado depois, no vídeo).
 *
 * Configuração (Configurações → Tela → Luz noturna; chaves no estacao.conf):
 *   luz_modo   0 desligada, 1 ligada agora, 2 pelo horário          luz_forca   10..100 (%, padrão 50)
 *   luz_inicio minutos desde 0:00 (padrão 1200 = 20:00)           luz_fim     padrão 360 = 06:00
 *   luz_brilho brilho à noite em % (0 = não mexe no brilho)
 * Uso:
 *   luz-noturna            serviço (S90luz-noturna): aplica, dorme até a próxima virada (no máximo 10 min, para
 *                          reaplicar se o vídeo foi reiniciado) e relê a configuração no SIGHUP
 *   luz-noturna aplica     avisa o serviço (SIGHUP; sobe um se não houver) — usado pelas Configurações
 *   luz-noturna estado     mostra modo, noite/dia, força e os registros
 *   luz-noturna calcula HH:MM   noite ou dia nesse horário (teste)
 *   luz-noturna desliga    tira o tom já (sem mudar a configuração)
 * Teste: LUZ_CONF=<arquivo> (no lugar do estacao.conf), LUZ_MEM=<arquivo de 4 KB> (no lugar do /dev/mem),
 *        LUZ_BL=<pasta com brightness e max_brightness> (no lugar do backlight), LUZ_PID=<arquivo>.
 */
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define BE_BASE 0x01e60000UL
#define R_REGBUFF 0x870
#define R_OCCTL 0x9c0
#define R_OCR 0x9d0
#define R_OCG 0x9e0
#define R_OCB 0x9f0

static const char *conf_arq(void) {
    const char *e = getenv("LUZ_CONF"); if (e && *e) return e;
    return access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf";
}
static int conf_int(const char *k, int padrao) {
    char l[320]; size_t n = strlen(k); int v = padrao;
    FILE *f = fopen(conf_arq(), "r"); if (!f) return padrao;
    while (fgets(l, sizeof l, f)) if (!strncmp(l, k, n) && l[n] == '=') v = atoi(l + n + 1);
    fclose(f); return v;
}
static const char *pid_arq(void) { const char *e = getenv("LUZ_PID"); return e && *e ? e : "/tmp/luz-noturna.pid"; }

/* ---------------------------------------------------------------- registros */
static volatile uint32_t *be;
static int mapeia(void) {
    if (be) return 1;
    const char *m = getenv("LUZ_MEM"); int fd = open(m && *m ? m : "/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) return 0;
    void *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, m && *m ? 0 : BE_BASE);
    close(fd);
    if (p == MAP_FAILED) return 0;
    be = p; return 1;
}
static uint32_t le(int off) { return be[off / 4]; }
static void escreve(int off, uint32_t v) { be[off / 4] = v; }
static uint32_t fx(double v) { int i = (int)(v * 1024 + 0.5); return (uint32_t)i & 0x3fff; }   /* 0x400 = 1,0 */
/* f = 0 tira o tom; 0 < f ≤ 1 aquece (verde e azul descem; vermelho fica) */
static void tom(double f) {
    if (!mapeia()) return;
    if (f <= 0.001) { escreve(R_OCCTL, le(R_OCCTL) & ~1u); }
    else {
        double g = 1 - 0.30 * f, b = 1 - 0.68 * f;
        const double M[3][3] = {{1, 0, 0}, {0, g, 0}, {0, 0, b}};
        int base[3] = {R_OCR, R_OCG, R_OCB};
        for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) escreve(base[r] + 4 * c, fx(M[r][c])); escreve(base[r] + 12, 0); }
        escreve(R_OCCTL, le(R_OCCTL) | 1u);
    }
    escreve(R_REGBUFF, 0x3);   /* AUTOLOAD_DIS | LOADCTL: carrega no próximo quadro (como o sun4i_backend_commit) */
}
static double tom_atual(void) {   /* força aplicada (pelo coeficiente do azul); 0 = desligado */
    if (!mapeia() || !(le(R_OCCTL) & 1)) return 0;
    double b = (le(R_OCB + 8) & 0x3fff) / 1024.0; return (1 - b) / 0.68;
}

/* ---------------------------------------------------------------- brilho */
static char bl_dir[256];
static int bl_acha(void) {
    if (bl_dir[0]) return 1;
    const char *e = getenv("LUZ_BL"); if (e && *e) { snprintf(bl_dir, sizeof bl_dir, "%s", e); return 1; }
    glob_t g; if (glob("/sys/class/backlight/*/brightness", 0, NULL, &g)) return 0;
    snprintf(bl_dir, sizeof bl_dir, "%.*s", (int)(strrchr(g.gl_pathv[0], '/') - g.gl_pathv[0]), g.gl_pathv[0]); globfree(&g); return 1;
}
static int bl_le(const char *n) { char p[300]; snprintf(p, sizeof p, "%s/%s", bl_dir, n); FILE *f = fopen(p, "r"); int v = -1; if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); } return v; }
static void bl_grava(int v) { char p[300]; snprintf(p, sizeof p, "%s/brightness", bl_dir); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%d", v); fclose(f); } }

/* ---------------------------------------------------------------- horário */
static int min_agora(void) { time_t t = time(NULL); struct tm a; localtime_r(&t, &a); return a.tm_hour * 60 + a.tm_min; }
/* noite no minuto m? (início > fim: atravessa a meia-noite) */
static int noite_em(int m, int ini, int fim) {
    if (ini == fim) return 0;
    return ini < fim ? (m >= ini && m < fim) : (m >= ini || m < fim);
}
/* segundos até o próximo minuto de virada (início ou fim) */
static int ate_virada(int ini, int fim) {
    time_t t = time(NULL); struct tm a; localtime_r(&t, &a);
    int s = a.tm_hour * 3600 + a.tm_min * 60 + a.tm_sec, melhor = 86400;
    int alvos[2] = {ini * 60, fim * 60};
    for (int i = 0; i < 2; i++) { int d = alvos[i] - s; if (d <= 0) d += 86400; if (d < melhor) melhor = d; }
    return melhor;
}

/* ---------------------------------------------------------------- serviço */
static volatile sig_atomic_t reler, sair;
static void ao_hup(int s) { (void)s; reler = 1; }
static void ao_term(int s) { (void)s; sair = 1; }
static int brilho_dia = -1;   /* brilho de antes da noite (para devolver de manhã) */
static int noite_ativa, pbr_ativo;
static const char *DIA_ARQ = "/tmp/luz-noturna.brilho-dia";
static void aplica(int verbose) {
    int modo = conf_int("luz_modo", 0), forca = conf_int("luz_forca", 50), ini = conf_int("luz_inicio", 1200), fim = conf_int("luz_fim", 360);
    int pbr = conf_int("luz_brilho", 0);
    if (forca < 10) forca = 10;
    if (forca > 100) forca = 100;
    int noite = modo == 1 || (modo == 2 && noite_em(min_agora(), ini, fim));
    double alvo = noite ? forca / 100.0 : 0, antes = tom_atual();
    /* transição suave (5 passos em ~2 s) só ao virar; reaplicação periódica vai direto */
    if ((alvo > 0.001) != (antes > 0.001) || (alvo - antes > 0.05 || antes - alvo > 0.05)) {
        for (int k = 1; k <= 5; k++) { tom(antes + (alvo - antes) * k / 5.0); if (k < 5) usleep(400000); }
    } else if (alvo > 0.001 || antes > 0.001) tom(alvo);   /* desligada e já sem tom: não toca no hardware */
    /* brilho à noite: ao entrar na noite guarda o brilho do dia (em /tmp, sobrevive a reinício do serviço) e põe o da
       noite; de manhã devolve. Ajuste manual durante a noite é respeitado (só regrava se a configuração mudar). */
    if (bl_acha()) {
        int mx = bl_le("max_brightness"), quer = noite && pbr > 0 && mx > 0, v = mx > 0 ? (pbr * mx + 50) / 100 : 0;
        if (v < 1) v = 1;
        if (quer && (!noite_ativa || pbr != pbr_ativo)) {
            if (!noite_ativa) { brilho_dia = bl_le("brightness"); FILE *f = fopen(DIA_ARQ, "w"); if (f) { fprintf(f, "%d\n", brilho_dia); fclose(f); } }
            bl_grava(v);
        } else if (!quer && noite_ativa) {
            if (brilho_dia < 0) { FILE *f = fopen(DIA_ARQ, "r"); if (f) { if (fscanf(f, "%d", &brilho_dia) != 1) brilho_dia = -1; fclose(f); } }
            if (brilho_dia > 0) bl_grava(brilho_dia);
            brilho_dia = -1; unlink(DIA_ARQ);
        }
        noite_ativa = quer; pbr_ativo = pbr;
    }
    if (verbose) { printf("luz-noturna: modo=%d %s força=%d%%\n", modo, noite ? "NOITE" : "dia", noite ? forca : 0); fflush(stdout); }
}
static int servico(void) {
    FILE *pf = fopen(pid_arq(), "w"); if (pf) { fprintf(pf, "%d\n", (int)getpid()); fclose(pf); }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = ao_hup; sigaction(SIGHUP, &sa, NULL);   /* sem SA_RESTART */
    sa.sa_handler = ao_term; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    sigset_t bloq, livre; sigemptyset(&bloq); sigaddset(&bloq, SIGHUP); sigaddset(&bloq, SIGTERM); sigaddset(&bloq, SIGINT);
    sigprocmask(SIG_BLOCK, &bloq, &livre);   /* fora da espera os sinais ficam pendentes (não se perdem no meio do aplica) */
    if (!mapeia()) fprintf(stderr, "luz-noturna: sem acesso aos registros do vídeo (%s)\n", strerror(errno));
    aplica(1);
    while (!sair) {
        int modo = conf_int("luz_modo", 0);
        int s = 600;   /* reaplica a cada 10 min (vídeo reiniciado, relógio acertado pela internet) */
        if (modo == 2) { int v = ate_virada(conf_int("luz_inicio", 1200), conf_int("luz_fim", 360)); if (v < s) s = v; }
        struct timespec ts = {s, 0};
        if (!reler) pselect(0, NULL, NULL, NULL, &ts, &livre);   /* SIGHUP/SIGTERM só entram aqui (sem corrida) */
        if (sair) break;
        reler = 0;
        aplica(1);
    }
    unlink(pid_arq());
    return 0;
}
static int pid_servico(void) {
    FILE *f = fopen(pid_arq(), "r"); int p = 0; if (!f) return 0;
    if (fscanf(f, "%d", &p) != 1) p = 0;
    fclose(f);
    return p > 1 && kill(p, 0) == 0 ? p : 0;
}
int main(int argc, char **argv) {
    const char *c = argc > 1 ? argv[1] : "";
    if (!*c || !strcmp(c, "servico")) return servico();
    if (!strcmp(c, "aplica")) {
        int p = pid_servico();
        if (p) { kill(p, SIGHUP); return 0; }
        if (fork() == 0) { setsid(); int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); }
                           for (int f = 3; f < 256; f++) close(f);
                           execlp(argv[0], argv[0], "servico", (char *)NULL); _exit(127); }
        return 0;
    }
    if (!strcmp(c, "desliga")) { tom(0); return 0; }
    if (!strcmp(c, "estado")) {
        int modo = conf_int("luz_modo", 0), ini = conf_int("luz_inicio", 1200), fim = conf_int("luz_fim", 360);
        printf("modo=%d\ninicio=%02d:%02d\nfim=%02d:%02d\nforca=%d\nbrilho_noite=%d\nnoite=%d\nservico=%d\n", modo, ini / 60, ini % 60, fim / 60, fim % 60,
               conf_int("luz_forca", 50), conf_int("luz_brilho", 0), modo == 1 || (modo == 2 && noite_em(min_agora(), ini, fim)), pid_servico());
        if (mapeia()) printf("occtl=%08x\nr=%08x %08x %08x\ng=%08x %08x %08x\nb=%08x %08x %08x\ntom=%.2f\n", le(R_OCCTL),
                             le(R_OCR), le(R_OCR + 4), le(R_OCR + 8), le(R_OCG), le(R_OCG + 4), le(R_OCG + 8), le(R_OCB), le(R_OCB + 4), le(R_OCB + 8), tom_atual());
        else printf("registros=sem acesso\n");
        return 0;
    }
    if (!strcmp(c, "calcula") && argc > 2) {
        int h, m; if (sscanf(argv[2], "%d:%d", &h, &m) != 2) return 1;
        int ini = argc > 3 ? atoi(argv[3]) : conf_int("luz_inicio", 1200), fim = argc > 4 ? atoi(argv[4]) : conf_int("luz_fim", 360);
        printf("%s\n", noite_em(h * 60 + m, ini, fim) ? "noite" : "dia"); return 0;
    }
    fprintf(stderr, "uso: luz-noturna [servico|aplica|estado|desliga|calcula HH:MM [inicio fim]]\n");
    return 1;
}
