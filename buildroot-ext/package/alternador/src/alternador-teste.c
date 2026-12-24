/*
 * alternador-teste — teste automático do fechamento pelo alternador (✕ do cartão; 22/12/2026, docs/08 "Alternador").
 * Roda no tablet por SSH (DISPLAY=:0 alternador-teste) ou no PC (Xvfb + matchbox). Cria janelas de mentira, cada uma
 * com um jeito de sair, e chama "alternador --fecha <janela>" (o mesmo caminho do ✕), medindo como e quando fechou:
 *   A1 obedece ao ✕ (WM_DELETE)                          → "fechou" em < 1,5 s
 *   A2 ignora o ✕, sai no SIGTERM                         → "sigterm" em ~1 s
 *   A3 ignora o ✕; no SIGTERM fica 8 s com CPU (saindo)  → "sigterm" (sem XKillClient), 8–11 s   [novo, 22/12]
 *   A4 ignora o ✕ e o SIGTERM, parado (travado)           → "xkill" em ≤ 7,5 s (prazo curto mantido)
 *   A5 ignora tudo e gira a CPU sem parar                 → "xkill" em ≤ 14 s (teto)
 * Relatório: /tmp/alternador-teste.txt. ALTERNADOR_BIN = binário do alternador (padrão "alternador").
 *
 * "alternador-teste nomes" (23/12, alternador 1.3): nome e ícone dos cartões pelo .desktop (Freeciv "<unnamed>").
 * Janelas de mentira com classe/título/ambiente/linha de comando escolhidos e atalhos de mentira (ALTERNADOR_APPS):
 *   N1 título vazio → Name do .desktop pela JANELA do "unico";  N2 título "<unnamed>" → idem;
 *   N3 dois atalhos com a mesma classe (RetroArch) + BRISA_APP_CMD → o atalho exato;  N4 sem o ambiente: pela linha
 *   de comando do processo;  N5 título útil (arquivo) → Name do app e o título na 2ª linha;  N6 sem .desktop → classe;
 *   N7 sem _NET_WM_PID → pela classe;  N8 Name[en] com idioma=en;  R* cada atalho "unico" INSTALADO (loja) casa com a
 *   classe + BRISA_APP_CMD (inclui Freeciv, RetroArch, DOSBox, ScummVM, DOOM quando instalados).
 * Relatório: /tmp/alternador-nomes-teste.txt.
 */
#include "teste-toque.h"

static volatile sig_atomic_t pediu_term;
static void ao_term(int s) { (void)s; pediu_term = 1; }
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void gira(double seg) { double fim = agora() + seg; volatile unsigned long x = 0; while (agora() < fim) for (int i = 0; i < 20000; i++) x += i; }

/* filho: uma janela com o comportamento pedido; escreve o id da janela no pipe */
static void janela(int modo, int fd) {
    Display *d = XOpenDisplay(NULL); if (!d) _exit(2);
    int scr = DefaultScreen(d);
    Window w = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, 300, 200, 0, 0, WhitePixel(d, scr));
    Atom del = XInternAtom(d, "WM_DELETE_WINDOW", False), prot = XInternAtom(d, "WM_PROTOCOLS", False);
    XSetWMProtocols(d, w, &del, 1);
    long pid = getpid(); XChangeProperty(d, w, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1);
    char nome[32]; snprintf(nome, sizeof nome, "alternador-teste-%d", modo); XStoreName(d, w, nome);
    XClassHint ch = {nome, "AlternadorTeste"}; XSetClassHint(d, w, &ch);
    struct sigaction sa = {0}; sa.sa_handler = modo == 1 ? SIG_DFL : modo >= 4 ? SIG_IGN : ao_term; sigaction(SIGTERM, &sa, NULL);
    XSelectInput(d, w, StructureNotifyMask); XMapWindow(d, w); XSync(d, False);
    char b[32]; int n = snprintf(b, sizeof b, "%lu\n", (unsigned long)w); if (write(fd, b, n) != n) _exit(3);
    close(fd);
    for (;;) {
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (e.type == ClientMessage && e.xclient.message_type == prot && (Atom)e.xclient.data.l[0] == del && modo == 0) { XCloseDisplay(d); _exit(0); }
        }
        if (pediu_term) {
            if (modo == 3) gira(8);          /* "saindo": desmontando, gravando... com CPU */
            XCloseDisplay(d); _exit(0);
        }
        if (modo == 5) { gira(0.2); continue; }
        fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {0, 100000};
        select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv);
    }
}
static pid_t cria(int modo, Window *w) {
    int pp[2]; if (pipe(pp)) return -1;
    pid_t p = fork();
    if (p == 0) { close(pp[0]); setsid(); for (int f = 3; f < 1024; f++) if (f != pp[1]) close(f); janela(modo, pp[1]); _exit(0); }
    close(pp[1]); char b[32] = ""; ssize_t n = read(pp[0], b, sizeof b - 1); close(pp[0]); if (n > 0) b[n] = 0;
    *w = (Window)strtoul(b, NULL, 10);
    tt_ms(1200);   /* o matchbox põe na _NET_CLIENT_LIST */
    return p;
}
static void caso(const char *id, const char *desc, int modo, const char *quer, int ms_min, int ms_max) {
    Window w = 0; pid_t p = cria(modo, &w);
    char cmd[400], r[64] = ""; const char *bin = getenv("ALTERNADOR_BIN");
    snprintf(cmd, sizeof cmd, "%s --fecha %lu", bin && *bin ? bin : "alternador", (unsigned long)w);
    FILE *f = popen(cmd, "r"); if (f) { if (!fgets(r, sizeof r, f)) r[0] = 0; pclose(f); }
    char como[16] = ""; long ms = -1; sscanf(r, "%15s %ld", como, &ms);
    tt_ms(300);
    int vivo = p > 0 && waitpid(p, NULL, WNOHANG) == 0;
    if (p > 0) { kill(p, SIGKILL); waitpid(p, NULL, 0); }
    tt_passo(id, desc, !strcmp(como, quer) && ms >= ms_min && ms <= ms_max,
             "resultado=%s em %ld ms (esperado %s, %d–%d ms); processo %s no fim", como[0] ? como : "?", ms, quer, ms_min, ms_max, vivo ? "vivo (morto pelo teste)" : "saiu");
}
/* ---------------- nomes (23/12) ---------------- */
static const char *alt_bin(void) { const char *b = getenv("ALTERNADOR_BIN"); return b && *b ? b : "alternador"; }
/* filho: janela com classe/título dados, até SIGTERM (exec de si mesmo para o ambiente aparecer no /proc/<pid>/environ) */
static int janela_nomeada(const char *classe, const char *titulo, int com_pid) {
    Display *d = XOpenDisplay(NULL); if (!d) return 2;
    int scr = DefaultScreen(d);
    Window w = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, 200, 150, 0, 0, WhitePixel(d, scr));
    if (com_pid) { long pid = getpid(); XChangeProperty(d, w, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    if (titulo[0]) {
        XStoreName(d, w, titulo);
        XChangeProperty(d, w, XInternAtom(d, "_NET_WM_NAME", False), XInternAtom(d, "UTF8_STRING", False), 8, PropModeReplace, (const unsigned char *)titulo, strlen(titulo));
    }
    XClassHint ch = {(char *)classe, (char *)classe}; XSetClassHint(d, w, &ch);
    XMapWindow(d, w); XSync(d, False);
    printf("%lu\n", (unsigned long)w); fflush(stdout);
    signal(SIGTERM, SIG_DFL);
    for (;;) pause();
}
typedef struct { pid_t p; Window w; } Jn;
/* abre "alternador-teste --janela CLASSE TITULO PID [extra...]" com o ambiente dado (NULL = nenhum extra) */
static Jn abre_jn(const char *classe, const char *titulo, int com_pid, const char *env1, const char *extra) {
    Jn r = {0, 0}; int pp[2]; if (pipe(pp)) return r;
    r.p = fork();
    if (r.p == 0) {
        dup2(pp[1], 1); close(pp[0]); close(pp[1]); setsid();
        char *ev[8]; int ne = 0; static char e_d[256], e_h[128];
        snprintf(e_d, sizeof e_d, "DISPLAY=%s", getenv("DISPLAY") ? getenv("DISPLAY") : ":0"); ev[ne++] = e_d;
        snprintf(e_h, sizeof e_h, "HOME=%s", getenv("HOME") ? getenv("HOME") : "/root"); ev[ne++] = e_h;
        if (env1) ev[ne++] = (char *)env1;
        ev[ne] = NULL;
        char *av[] = {"alternador-teste", "--janela", (char *)classe, (char *)titulo, com_pid ? "1" : "0", (char *)extra, NULL};
        execve("/proc/self/exe", av, ev); _exit(9);
    }
    close(pp[1]); char b[32] = ""; ssize_t n = read(pp[0], b, sizeof b - 1); close(pp[0]); if (n > 0) b[n] = 0;
    r.w = (Window)strtoul(b, NULL, 10);
    return r;
}
static void fecha_jn(Jn j) { if (j.p > 0) { kill(j.p, SIGTERM); waitpid(j.p, NULL, 0); } }
static int cmd_linha(const char *cmd, char *o, int n) {
    FILE *f = popen(cmd, "r"); o[0] = 0; if (!f) return 0;
    if (!fgets(o, n, f)) o[0] = 0;
    pclose(f); o[strcspn(o, "\n")] = 0; return o[0] != 0;
}
/* linha do "alternador --lista" para a janela w → nome|2ª|base em o */
static int lista_de(Window w, char *o, int n) {
    char cmd[300], l[400], id[32]; snprintf(cmd, sizeof cmd, "%s --lista", alt_bin()); snprintf(id, sizeof id, "0x%lx|", (unsigned long)w);
    o[0] = 0; FILE *f = popen(cmd, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) if (!strncmp(l, id, strlen(id))) { l[strcspn(l, "\n")] = 0; snprintf(o, n, "%s", l + strlen(id)); }
    pclose(f); return o[0] != 0;
}
static void caso_nome(const char *id, const char *desc, const char *classe, const char *titulo, int com_pid, const char *env1, const char *extra,
                      const char *quer_nome, const char *quer_2, const char *quer_base) {
    Jn j = abre_jn(classe, titulo, com_pid, env1, extra);
    char r[400] = ""; int ok = 0;
    for (int t = 0; t < 15 && !ok; t++) {   /* o matchbox põe na _NET_CLIENT_LIST */
        tt_ms(200);
        if (!lista_de(j.w, r, sizeof r)) continue;
        char nome[128] = "", seg[128] = "", base[128] = ""; char *a = r, *b = strchr(a, '|'), *c = b ? strchr(b + 1, '|') : NULL;
        if (b && c) { snprintf(nome, sizeof nome, "%.*s", (int)(b - a), a); snprintf(seg, sizeof seg, "%.*s", (int)(c - b - 1), b + 1); snprintf(base, sizeof base, "%s", c + 1); }
        ok = !strcmp(nome, quer_nome) && (!quer_2 || !strcmp(seg, quer_2)) && (!quer_base || !strcmp(base, quer_base));
    }
    fecha_jn(j);
    tt_passo(id, desc, ok, "cartão «%s» (esperado %s%s%s%s%s)", r[0] ? r : "janela fora da lista", quer_nome, quer_2 ? " | " : "", quer_2 ? quer_2 : "",
             quer_base ? " | " : "", quer_base ? quer_base : "");
}
static void escreve(const char *dir, const char *nome, const char *txt) {
    char p[400]; snprintf(p, sizeof p, "%s/%s", dir, nome); FILE *f = fopen(p, "w"); if (f) { fputs(txt, f); fclose(f); }
}
static int nomes(void) {
    setenv("TOQUE", "xtest", 1);
    if (!tt_inicia("alternador-nomes")) return 1;
    const char *dir = "/tmp/alternador-teste-apps"; mkdir(dir, 0755);
    escreve(dir, "jogo-x.desktop", "[Desktop Entry]\nType=Application\nName=Jogo X\nName[en]=Game X\nExec=unico 'jogox' jogo-x\n");
    escreve(dir, "r1.desktop", "[Desktop Entry]\nType=Application\nName=Retro Um\nExec=unico 'retroteste' jogo-r1\n");
    escreve(dir, "r2.desktop", "[Desktop Entry]\nType=Application\nName=Retro Dois\nExec=unico 'retroteste' jogo-r2 --nivel 2\n");
    escreve(dir, "leitor.desktop", "[Desktop Entry]\nType=Application\nName=Leitor\nExec=leitor-teste %f\n");
    setenv("ALTERNADOR_APPS", dir, 1);
    caso_nome("N1", "título vazio: nome do .desktop pela JANELA do unico", "jogox", "", 1, NULL, NULL, "Jogo X", "jogox", "jogo-x");
    caso_nome("N2", "título \"<unnamed>\": nome do .desktop", "jogox", "<unnamed>", 1, NULL, NULL, "Jogo X", NULL, "jogo-x");
    caso_nome("N3", "mesma classe em 2 atalhos + BRISA_APP_CMD: o atalho exato", "retroteste", "RetroArch", 1, "BRISA_APP_CMD=jogo-r2 --nivel 2", NULL, "Retro Dois", "RetroArch", "r2");
    caso_nome("N4", "mesma classe sem o ambiente: pela linha de comando do processo", "retroteste", "", 1, NULL, "jogo-r1", "Retro Um", NULL, "r1");
    caso_nome("N5", "título útil (arquivo): nome do app e o título na 2ª linha", "leitor-teste", "relatorio.pdf", 1, NULL, NULL, "Leitor", "relatorio.pdf", "leitor");
    caso_nome("N6", "sem .desktop e sem título: a classe", "semdesktop", "", 1, NULL, NULL, "semdesktop", NULL, NULL);
    caso_nome("N7", "sem _NET_WM_PID: pela classe", "jogox", "", 0, NULL, NULL, "Jogo X", NULL, "jogo-x");
    setenv("ESTACAO_IDIOMA", "en", 1);
    caso_nome("N8", "idioma inglês: Name[en]", "jogox", "", 1, NULL, NULL, "Game X", NULL, "jogo-x");
    unsetenv("ESTACAO_IDIOMA");
    /* R: atalhos instalados com "unico" → classe + BRISA_APP_CMD casa com o próprio atalho (sem janela: --casa) */
    unsetenv("ALTERNADOR_APPS");
    DIR *dd = opendir("/usr/share/applications"); struct dirent *e; int nr = 0, okr = 0; char ruins[600] = "";
    while (dd && (e = readdir(dd))) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext || ext[8]) continue;
        char p[400], l[600], exec[600] = "", nome[128] = ""; snprintf(p, sizeof p, "/usr/share/applications/%s", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (!strncmp(l, "Exec=", 5)) snprintf(exec, sizeof exec, "%s", l + 5); else if (!strncmp(l, "Name=", 5)) snprintf(nome, sizeof nome, "%s", l + 5); }
        fclose(f);
        char j[96]; int k = 0;
        if (strncmp(exec, "unico '", 7) || sscanf(exec + 7, "%95[^']%n", j, &k) != 1) continue;
        const char *resto = exec + 7 + k + 1; while (*resto == ' ') resto++;
        char env1[700]; snprintf(env1, sizeof env1, "BRISA_APP_CMD=%s", resto);
        char *ev[] = {env1, NULL}; pid_t c = fork();
        if (c == 0) { char *av[] = {"sleep", "5", NULL}; execve("/bin/sleep", av, ev); _exit(9); }
        tt_ms(30);
        char cmd[900], r[400], base[128]; snprintf(base, sizeof base, "%.*s", (int)(ext - e->d_name), e->d_name);
        snprintf(cmd, sizeof cmd, "%s --casa '%s' '%s' %d ''", alt_bin(), j, j, (int)c);
        cmd_linha(cmd, r, sizeof r); kill(c, SIGKILL); waitpid(c, NULL, 0);
        char *u = strrchr(r, '|'); int ok = u && !strcmp(u + 1, base) && !strncmp(r, nome, strlen(nome));
        nr++; okr += ok;
        if (!ok && strlen(ruins) < 400) { strcat(ruins, " "); strcat(ruins, base); strcat(ruins, "→"); strncat(ruins, r, 60); }
    }
    if (dd) closedir(dd);
    if (nr) tt_passo("R1", "atalhos instalados com unico casam pela classe + comando", okr == nr, "%d de %d%s%s", okr, nr, ruins[0] ? "; errados:" : "", ruins);
    else tt_pula("R1", "atalhos instalados com unico", "nenhum atalho da loja instalado");
    char r[400];
    if (access("/usr/share/applications/loja-freeciv.desktop", F_OK) == 0) {
        char cmd[300]; snprintf(cmd, sizeof cmd, "%s --casa freeciv freeciv 0 ''", alt_bin()); cmd_linha(cmd, r, sizeof r);
        tt_passo("R2", "Freeciv sem título e sem pid: \"Freeciv\" com o ícone da loja", !strncmp(r, "Freeciv|", 8) && strstr(r, "|loja-freeciv"), "%s", r);
    } else tt_pula("R2", "Freeciv", "não instalado");
    return tt_resumo();
}
int main(int argc, char **argv) {
    if (argc >= 5 && !strcmp(argv[1], "--janela")) return janela_nomeada(argv[2], argv[3], atoi(argv[4]));
    if (argc >= 2 && !strcmp(argv[1], "nomes")) return nomes();
    setenv("TOQUE", "xtest", 1);   /* não precisa de toque: sem uinput */
    signal(SIGPIPE, SIG_IGN);
    if (!tt_inicia("alternador")) return 1;
    caso("A1", "app que obedece ao ✕ fecha sem sinal", 0, "fechou", 0, 1500);
    caso("A2", "app que ignora o ✕ sai no SIGTERM", 1, "sigterm", 800, 2500);
    caso("A3", "app ainda SAINDO com CPU (8 s) não leva XKillClient", 3, "sigterm", 7000, 11500);
    caso("A4", "app parado (ignora tudo) leva XKillClient no prazo curto", 4, "xkill", 5500, 7500);
    caso("A5", "app girando a CPU sem sair leva XKillClient no teto (~12 s)", 5, "xkill", 10500, 14500);
    return tt_resumo();
}
