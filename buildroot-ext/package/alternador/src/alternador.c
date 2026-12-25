/*
 * alternador 1.0: apps abertos em cartões (botão Home / "Apps abertos" do painel).
 * Tocar no cartão = traz o app para a frente; ✕ = fecha o app; "Fechar todos"; "Tela inicial".
 * Usa EWMH do Matchbox: _NET_CLIENT_LIST, _NET_ACTIVE_WINDOW, _NET_CLOSE_WINDOW, _NET_SHOWING_DESKTOP.
 * Rodando de novo (Home outra vez) fecha o alternador.
 * 1.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md).
 * 1.2 (22/12): app ainda SAINDO depois do SIGTERM (CPU ativa: desmontando o GL, gravando) ganha até ~12 s antes do
 *  XKillClient; parado/travado continua com o prazo curto. Teste: "alternador --fecha <id da janela>" fecha só aquela
 *  janela pelo mesmo caminho e escreve "fechou|sigterm|xkill <ms>" (alternador-teste).
 * 1.3 (23/12): nome e ícone pelo .desktop da loja quando o título é vazio/"<unnamed>" (Freeciv, jogos SDL); veja
 *  desk_da_janela. "alternador --lista" imprime "janela|nome|2ª linha|.desktop" (alternador-teste nomes).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <signal.h>
#include <sys/file.h>
#include "estacao.h"
#include "idioma.h"

#define TOPO 52
#define RODAPE 70
#define MAXJ 32
typedef struct { Window w; char nome[96], classe[96], base[96]; cairo_surface_t *ico; } Jan;
static Jan jan[MAXJ]; static int nj;
static Display *d; static Window win, raiz; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static Atom A_LISTA, A_ATIVA, A_FECHA, A_DESK, A_TIPO, A_DOCK, A_DESKTOP, A_NOME, A_UTF8;

static unsigned char *prop(Window w, Atom a, Atom tipo, unsigned long *n) {
    Atom t; int f; unsigned long resto; unsigned char *p = NULL;
    if (XGetWindowProperty(d, w, a, 0, 4096, False, tipo, &t, &f, n, &resto, &p) != Success) return NULL;
    return p;
}
/* ---- 1.3 (23/12): nome e ícone do app pela loja/.desktop ----
   Jogos SDL/tela cheia (Freeciv, RetroArch, DOSBox, ScummVM...) têm título vazio, "<unnamed>" ou técnico, e os atalhos
   da loja começam por "unico 'JANELA' ..." (o 1.2 comparava "unico" com a classe e nunca achava o ícone). Agora cada
   janela é casada com um .desktop, nesta ordem:
     1. BRISA_APP_CMD no ambiente do processo (o "unico" exporta o comando do atalho): casa o atalho exato
        (10 jogos do RetroArch com a mesma classe);
     2. JANELA do "unico" ou StartupWMClass = classe/nome da janela; vários → o que tem mais palavras do comando
        na linha de comando do processo e dos pais (jogar doom /usr/games/prboom...);
     3. programa do Exec = classe da janela ou nome do processo.
   Achou: nome = Name[idioma] do .desktop; o título útil (ex.: arquivo aberto) vai para a 2ª linha. */
#include <regex.h>
#define MAXD 400
typedef struct { char base[96], nome[96], janela[64], prog[64], cmd[256]; } Desk;
static Desk *dsk; static int nd;
/* separa em palavras como o sh (aspas simples/duplas, barra invertida); devolve quantas */
static int palavras(const char *s, char out[][128], int max) {
    int n = 0;
    while (*s && n < max) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s || *s == '\n' || *s == '\r') break;
        int k = 0; char q = 0;
        for (; *s && (q || (*s != ' ' && *s != '\t' && *s != '\n' && *s != '\r')); s++) {
            if (q) { if (*s == q) q = 0; else if (k < 127) out[n][k++] = *s; }
            else if (*s == '\'' || *s == '"') q = *s;
            else if (*s == '\\' && s[1]) { s++; if (k < 127) out[n][k++] = *s; }
            else if (k < 127) out[n][k++] = *s;
        }
        out[n++][k] = 0;
    }
    return n;
}
static const char *base_de(const char *c) { const char *b = strrchr(c, '/'); return b ? b + 1 : c; }
static void desk_carrega(void) {
    if (dsk) return;
    dsk = calloc(MAXD, sizeof *dsk); if (!dsk) return;
    const char *dirp = getenv("ALTERNADOR_APPS"); if (!dirp || !*dirp) dirp = "/usr/share/applications";
    const char *lg = idioma_codigo(); char chave_lg[24]; snprintf(chave_lg, sizeof chave_lg, "Name[%s]=", lg);
    DIR *dir = opendir(dirp); struct dirent *e; char p[512], l[600];
    while (dir && (e = readdir(dir)) && nd < MAXD) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext || ext[8]) continue;
        snprintf(p, sizeof p, "%s/%s", dirp, e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        Desk *k = &dsk[nd]; memset(k, 0, sizeof *k); char exec[400] = "", nome_lg[96] = "";
        snprintf(k->base, sizeof k->base, "%.*s", (int)(ext - e->d_name), e->d_name);
        int sec = 0;
        while (fgets(l, sizeof l, f)) {
            l[strcspn(l, "\r\n")] = 0;
            if (l[0] == '[') { sec = !strcmp(l, "[Desktop Entry]"); continue; }
            if (!sec) continue;
            if (!strncmp(l, "Exec=", 5)) snprintf(exec, sizeof exec, "%s", l + 5);
            else if (!strncmp(l, "Name=", 5)) snprintf(k->nome, sizeof k->nome, "%s", l + 5);
            else if (!strncmp(l, chave_lg, strlen(chave_lg))) snprintf(nome_lg, sizeof nome_lg, "%s", l + strlen(chave_lg));
            else if (!strncmp(l, "StartupWMClass=", 15)) snprintf(k->janela, sizeof k->janela, "%s", l + 15);
        }
        fclose(f);
        if (nome_lg[0]) snprintf(k->nome, sizeof k->nome, "%s", nome_lg);
        static char w[24][128]; int n = palavras(exec, w, 24), i = 0;
        if (i + 1 < n && !strcmp(base_de(w[i]), "unico")) { if (!k->janela[0]) snprintf(k->janela, sizeof k->janela, "%s", w[i + 1]); i += 2; }
        size_t c = 0; for (int j = i; j < n && c < sizeof k->cmd - 1; j++) c += snprintf(k->cmd + c, sizeof k->cmd - c, "%s%s", j > i ? " " : "", w[j]);
        /* o programa de verdade: pula VAR=x, env, com-teclado, navegador-padrao, "jogar PERFIL" */
        while (i < n && (strchr(w[i], '=') || !strcmp(w[i], "env") || !strcmp(w[i], "com-teclado") || !strcmp(w[i], "navegador-padrao"))) i++;
        if (i < n && !strcmp(w[i], "jogar")) i += 2;
        if (i < n) snprintf(k->prog, sizeof k->prog, "%s", base_de(w[i]));
        if (k->nome[0]) nd++;
    }
    if (dir) closedir(dir);
}
/* JANELA do unico é expressão regular (^J$, sem diferença de maiúsculas), como no xdotool */
static int casa_janela(const char *j, const char *s) {
    if (!j[0] || !s || !s[0]) return 0;
    if (!strcasecmp(j, s)) return 1;
    char re[96]; snprintf(re, sizeof re, "^(%s)$", j); regex_t r; int ok = 0;
    if (!regcomp(&r, re, REG_EXTENDED | REG_ICASE | REG_NOSUB)) { ok = !regexec(&r, s, 0, NULL, 0); regfree(&r); }
    return ok;
}
/* arquivo inteiro de /proc (cmdline/environ: separados por \0) */
static int le_proc(int pid, const char *q, char *b, int n) {
    char p[64]; snprintf(p, sizeof p, "/proc/%d/%s", pid, q); int fd = open(p, O_RDONLY); if (fd < 0) return 0;
    int t = 0, r; while (t < n - 1 && (r = read(fd, b + t, n - 1 - t)) > 0) t += r;
    close(fd); b[t] = 0; return t;
}
static int pai_de(int pid) {
    char b[512]; if (!le_proc(pid, "stat", b, sizeof b)) return 0;
    char *s = strrchr(b, ')'); int pp = 0; if (s) sscanf(s + 2, "%*c %d", &pp); return pp;
}
/* processo sem _NET_WM_PID (alguns apps não publicam): o único processo cujo nome é a classe */
static int pid_pelo_nome(const char *res) {
    if (!res || !res[0]) return 0;
    DIR *dp = opendir("/proc"); struct dirent *e; int achou = 0, n = 0; char b[64];
    while (dp && (e = readdir(dp))) {
        int p = atoi(e->d_name); if (p <= 1) continue;
        if (le_proc(p, "comm", b, sizeof b)) { b[strcspn(b, "\n")] = 0; if (!strcasecmp(b, res)) { achou = p; n++; } }
    }
    if (dp) closedir(dp);
    return n == 1 ? achou : 0;
}
static int titulo_util(const char *t, const char *res, const char *cls) {
    if (!t[0] || !strcmp(t, "<unnamed>") || !strcasecmp(t, "SDL App") || !strcasecmp(t, "Untitled")) return 0;
    if ((res && !strcasecmp(t, res)) || (cls && !strcasecmp(t, cls))) return 0;
    return 1;
}
/* casa a janela com um .desktop: devolve o índice ou -1; 'pid' = _NET_WM_PID (0 = não tem) */
static int desk_da_janela(int pid, const char *res, const char *cls, const char *titulo) {
    desk_carrega(); if (!dsk || !nd) return -1;
    if (pid <= 0) pid = pid_pelo_nome(res);
    static char env[8192], cad[4096]; char cmd_app[256] = "", comm[64] = "";
    if (pid > 0) {   /* 1. comando do atalho pelo ambiente */
        int n = le_proc(pid, "environ", env, sizeof env);
        for (int i = 0; i < n; i += strlen(env + i) + 1)
            if (!strncmp(env + i, "BRISA_APP_CMD=", 14)) { snprintf(cmd_app, sizeof cmd_app, "%s", env + i + 14); break; }
        if (le_proc(pid, "comm", comm, sizeof comm)) comm[strcspn(comm, "\n")] = 0;
    }
    /* o ambiente passa para os filhos (o painel de jogos de DOS abre o dosbox): só vale se a JANELA do atalho casar */
    if (cmd_app[0]) for (int i = 0; i < nd; i++)
        if (!strcmp(dsk[i].cmd, cmd_app) && (!dsk[i].janela[0] || casa_janela(dsk[i].janela, res) || casa_janela(dsk[i].janela, cls) || casa_janela(dsk[i].janela, titulo))) return i;
    /* linha de comando do processo e de até 6 pais (o script do jogo, o "jogar"...), mais o título */
    int c = snprintf(cad, sizeof cad, " %s ", titulo ? titulo : "");
    for (int p = pid, k = 0; p > 1 && k < 7 && c < (int)sizeof cad - 2; p = pai_de(p), k++) {
        char b[1024]; int n = le_proc(p, "cmdline", b, sizeof b);
        for (int i = 0; i < n; i++) if (!b[i]) b[i] = ' ';
        c += snprintf(cad + c, sizeof cad - c, "%s ", b);
    }
    int melhor = -1, pontos = -1;   /* 2. classe da janela = JANELA/StartupWMClass */
    for (int i = 0; i < nd; i++) {
        if (!casa_janela(dsk[i].janela, res) && !casa_janela(dsk[i].janela, cls) && !casa_janela(dsk[i].janela, titulo)) continue;
        static char w[24][128]; int n = palavras(dsk[i].cmd, w, 24), pt = 0;
        for (int j = 0; j < n; j++) {
            if (w[j][0] == '-' || strlen(w[j]) < 3) continue;
            if (strstr(cad, w[j]) || strstr(cad, base_de(w[j]))) pt += 2;
        }
        if (dsk[i].prog[0] && ((res && !strcasecmp(dsk[i].prog, res)) || !strcasecmp(dsk[i].prog, comm))) pt++;
        if (pt > pontos) { pontos = pt; melhor = i; }
    }
    if (melhor >= 0) return melhor;
    for (int i = 0; i < nd; i++)   /* 3. programa do Exec = classe ou processo */
        if (dsk[i].prog[0] && ((res && !strcasecmp(dsk[i].prog, res)) || (cls && !strcasecmp(dsk[i].prog, cls)) || (comm[0] && !strcmp(dsk[i].prog, comm))))
            return i;
    return -1;
}
/* preenche nome, 2ª linha e ícone do cartão */
static void identifica(Jan *j, int pid, const char *res, const char *cls, const char *titulo) {
    int util = titulo_util(titulo, res, cls), k = desk_da_janela(pid, res, cls, titulo);
    if (k >= 0) {
        snprintf(j->nome, sizeof j->nome, "%s", dsk[k].nome);
        snprintf(j->classe, sizeof j->classe, "%s", util && strcasecmp(titulo, dsk[k].nome) ? titulo : (res && res[0] ? res : ""));
        snprintf(j->base, sizeof j->base, "%s", dsk[k].base);
    } else {
        snprintf(j->nome, sizeof j->nome, "%s", util ? titulo : res && res[0] ? res : cls && cls[0] ? cls : _("App sem nome"));
        snprintf(j->classe, sizeof j->classe, "%s", res ? res : "");
        snprintf(j->base, sizeof j->base, "%s", res ? res : "");
    }
    j->ico = getenv("ALTERNADOR_SEM_ICONE") ? NULL : est_icone(j->base[0] ? j->base : "padrao");
}
static void le_janelas(void) {
    for (int i = 0; i < nj; i++) if (jan[i].ico) cairo_surface_destroy(jan[i].ico);
    nj = 0; unsigned long n = 0; Window *l = (Window *)prop(raiz, A_LISTA, XA_WINDOW, &n);
    Atom a_pid = XInternAtom(d, "_NET_WM_PID", False);
    for (unsigned long i = 0; l && i < n && nj < MAXJ; i++) {
        Window w = l[i]; if (w == win) continue;
        unsigned long nt = 0; Atom *tp = (Atom *)prop(w, A_TIPO, XA_ATOM, &nt); int pula = 0;
        for (unsigned long k = 0; tp && k < nt; k++) if (tp[k] == A_DOCK || tp[k] == A_DESKTOP) pula = 1;
        if (tp) XFree(tp);
        XClassHint ch = {0}; XGetClassHint(d, w, &ch);
        if (ch.res_name && (!strcmp(ch.res_name, "svkbd") || !strncmp(ch.res_name, "svkbd", 5) || !strcmp(ch.res_name, "brisa-teclado") || !strcmp(ch.res_name, "lancador"))) pula = 1;
        if (!pula) {
            Jan *j = &jan[nj]; memset(j, 0, sizeof *j); j->w = w;
            char titulo[96] = ""; unsigned long nn = 0; unsigned char *nm = prop(w, A_NOME, A_UTF8, &nn);
            if (nm && nn) snprintf(titulo, sizeof titulo, "%s", nm);
            else { char *s = NULL; if (XFetchName(d, w, &s) && s) { snprintf(titulo, sizeof titulo, "%s", s); XFree(s); } }
            if (nm) XFree(nm);
            unsigned long np = 0; unsigned char *pp = prop(w, a_pid, XA_CARDINAL, &np); int pid = 0;
            if (pp && np) pid = (int)*(unsigned long *)pp;
            if (pp) XFree(pp);
            identifica(j, pid, ch.res_name, ch.res_class, titulo); nj++;
        }
        if (ch.res_name) XFree(ch.res_name);
        if (ch.res_class) XFree(ch.res_class);
    }
    if (l) XFree(l);
}
static void msg_raiz(Window w, Atom a, long d0, long d1) {
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = w; e.xclient.message_type = a;
    e.xclient.format = 32; e.xclient.data.l[0] = d0; e.xclient.data.l[1] = d1;
    XSendEvent(d, raiz, False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(d);
}
static void fecha(Window w) { msg_raiz(w, A_FECHA, CurrentTime, 2); }
/* ---- toque direto do /dev/input (quando um jogo segura o ponteiro no X) ---- */
static int t_min[2] = {0, 0}, t_max[2] = {1, 1}; static double cal[6] = {1, 0, 0, 0, 1, 0};
static int abre_touch(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128]; int fd = -1;
    if (!dir) return -1;
    while ((e = readdir(dir)) && fd < 0) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        int ok = fgets(nome, sizeof nome, f) && strstr(nome, "silead"); fclose(f);
        if (ok) { snprintf(p, sizeof p, "/dev/input/%s", e->d_name); fd = open(p, O_RDONLY | O_NONBLOCK); }
    }
    closedir(dir);
    if (fd < 0) return -1;
    struct input_absinfo a;   /* faixa crua dos eixos */
    if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &a) && a.maximum > a.minimum) { t_min[0] = a.minimum; t_max[0] = a.maximum; }
    else if (!ioctl(fd, EVIOCGABS(ABS_X), &a) && a.maximum > a.minimum) { t_min[0] = a.minimum; t_max[0] = a.maximum; }
    if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &a) && a.maximum > a.minimum) { t_min[1] = a.minimum; t_max[1] = a.maximum; }
    else if (!ioctl(fd, EVIOCGABS(ABS_Y), &a) && a.maximum > a.minimum) { t_min[1] = a.minimum; t_max[1] = a.maximum; }
    /* mesma matriz de calibração do X (libinput: aplicada às coordenadas normalizadas 0..1) */
    FILE *f = fopen("/etc/X11/xorg.conf.d/99-calibracao-toque.conf", "r"); char l[256];
    while (f && fgets(l, sizeof l, f)) {
        char *m = strstr(l, "CalibrationMatrix\" \""); if (!m) continue;
        sscanf(m + 20, "%lf %lf %lf %lf %lf %lf", &cal[0], &cal[1], &cal[2], &cal[3], &cal[4], &cal[5]);
    }
    if (f) fclose(f);
    return fd;
}
static void tela_de_touch(int rx, int ry, int *x, int *y) {
    double nx = (double)(rx - t_min[0]) / (t_max[0] - t_min[0]), ny = (double)(ry - t_min[1]) / (t_max[1] - t_min[1]);
    double cx = cal[0] * nx + cal[1] * ny + cal[2], cy = cal[3] * nx + cal[4] * ny + cal[5];
    *x = (int)(cx * W); *y = (int)(cy * H);
}
/* a janela ainda está na lista do gerenciador? */
static int existe(Window w) {
    unsigned long n = 0; Window *l = (Window *)prop(raiz, A_LISTA, XA_WINDOW, &n); int r = 0;
    for (unsigned long i = 0; l && i < n; i++) if (l[i] == w) r = 1;
    if (l) XFree(l);
    return r;
}
/* espera as janelas saírem da lista do gerenciador por até 'ds' décimos de segundo */
static int espera_sair(Window *ws, int n, int ds) {
    for (int t = 0; t < ds; t++) {
        usleep(100000); int resta = 0;
        for (int i = 0; i < n; i++) if (ws[i] && existe(ws[i])) resta = 1; else ws[i] = 0;
        if (!resta) return 0;
    }
    return 1;
}
/* fecha "por bem" (✕ do gerenciador); se o app não sair em ~1 s (travado, jogo em tela cheia, ou
   perguntando "sair?"), manda SIGTERM ao processo (_NET_WM_PID) e espera até 5 s; só então à força.
   20/12: matar um app GL de uma vez (XKillClient) deixa a GPU lima com trabalho órfão e o PRÓXIMO
   cliente GL (ou o próprio X) trava a GPU (docs/30). */
/* tiques de CPU (utime + stime de todas as threads) do processo; -1 se ele não existe mais */
static long cpu_de(pid_t p) {
    char a[48], b[1024]; snprintf(a, sizeof a, "/proc/%d/stat", (int)p);
    FILE *f = fopen(a, "r"); if (!f) return -1;
    size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    char *s = strrchr(b, ')'); if (!s) return -1;
    long ut = 0, st = 0; int k = 0; for (char *t = strtok(s + 2, " "); t; t = strtok(NULL, " ")) { k++; if (k == 12) ut = atol(t); if (k == 13) { st = atol(t); break; } }
    return ut + st;
}
#define PRAZO_SAINDO 60   /* décimos de s a mais (1 s do ✕ + 5 s do SIGTERM + 6 = ~12 s), só enquanto o processo usa CPU */
static int fechou_como;   /* (teste) 0 = pelo ✕, 1 = depois do SIGTERM, 2 = XKillClient */
static void fecha_garantido(Window *ws, int n) {
    fechou_como = 0;
    for (int i = 0; i < n; i++) fecha(ws[i]);
    if (!espera_sair(ws, n, 10)) return;
    fechou_como = 1;
    Atom a_pid = XInternAtom(d, "_NET_WM_PID", False); pid_t pids[MAXJ] = {0};
    for (int i = 0; i < n && i < MAXJ; i++) if (ws[i]) {
        unsigned long np = 0; unsigned char *p = prop(ws[i], a_pid, XA_CARDINAL, &np);
        if (p && np) { pid_t pid = (pid_t)*(unsigned long *)p; if (pid > 1) { pids[i] = pid; kill(pid, SIGTERM); } }
        if (p) XFree(p);
    }
    if (!espera_sair(ws, n, 40)) return;
    /* 22/12: XKillClient num app GL que ainda está desmontando = GL sem desmontar = risco de travar a GPU lima no
       próximo app GL (docs/30). O último segundo dos 5 s mede a CPU de quem resta; enquanto algum processo gasta CPU
       (≥ 1 tique por segundo), espera mais, até ~12 s depois do ✕. Parado/travado: XKillClient aos ~6 s, como antes */
    long c0[MAXJ]; for (int i = 0; i < n && i < MAXJ; i++) c0[i] = ws[i] && pids[i] ? cpu_de(pids[i]) : -1;
    for (int t = 0; t <= PRAZO_SAINDO; t += 10) {
        if (!espera_sair(ws, n, 10)) return;
        int ativo = 0;
        for (int i = 0; i < n && i < MAXJ; i++) if (ws[i] && c0[i] >= 0) { long c1 = cpu_de(pids[i]); if (c1 < 0 || c1 > c0[i]) ativo = 1; c0[i] = c1; }
        if (!ativo) break;   /* parado/travado: não adianta esperar */
    }
    fechou_como = 2;
    for (int i = 0; i < n; i++) if (ws[i]) XKillClient(d, ws[i]);
    XSync(d, False);
}
#define COLS 3
static void cartao_pos(int i, double *x, double *y, double *w, double *h) {
    double m = 14; *w = (W - m * (COLS + 1)) / COLS; *h = 150;
    *x = m + (i % COLS) * (*w + m); *y = TOPO + 14 + (i / COLS) * (*h + m);
}
static void desenha(void) {
    cairo_push_group(cr); zonas_limpa();
    est_fundo(cr, W, H);
    if (!nj) { est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Nenhum app aberto."), W / 2.0, H / 2.0 - 10, W - 40, 18, 0, 1); }
    for (int i = 0; i < nj && i < 9; i++) {
        double x, y, w, h; cartao_pos(i, &x, &y, &w, &h);
        est_cartao(cr, x, y, w, h, 0); zona(x, y, w - 56, h, 100 + i);
        est_desenha_icone(cr, jan[i].ico, x + (w - 56) / 2, y + 16, 56);
        est_cor(cr, T.texto, 1); est_rotulo(cr, jan[i].nome, x + w / 2, y + 100, w - 20, 15, 1, 1);
        est_cor(cr, T.texto2, 1); est_rotulo(cr, jan[i].classe, x + w / 2, y + 124, w - 20, 12, 0, 1);
        /* ✕ no canto (alvo de 48x48) */
        est_cor(cr, T.perigo, 1); est_ret(cr, x + w - 50, y + 6, 44, 40, 10); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        double cx = x + w - 28, cy = y + 26;
        cairo_move_to(cr, cx - 7, cy - 7); cairo_line_to(cr, cx + 7, cy + 7); cairo_move_to(cr, cx + 7, cy - 7); cairo_line_to(cr, cx - 7, cy + 7); cairo_stroke(cr);
        zona(x + w - 54, y, 54, 54, 200 + i);
    }
    char t[64]; snprintf(t, sizeof t, nj == 1 ? _("1 app aberto") : _("%d apps abertos"), nj);
    est_cabecalho(cr, W, t, TOPO); zona(W - 72, 0, 72, TOPO, 1);
    /* rodapé */
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, H - RODAPE, W, RODAPE); cairo_fill(cr);
    est_botao(cr, 14, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, _("Tela inicial"), T.destaque, 16); zona(14, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, 2);
    if (nj) { est_botao(cr, W / 2.0 + 7, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, _("Fechar todos"), T.perigo, 16); zona(W / 2.0 + 7, H - RODAPE + 12, W / 2.0 - 21, RODAPE - 24, 3); }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite → curta/piso/"…" */
    if (argc == 3 && !strcmp(argv[1], "--fecha")) {   /* teste (22/12): fecha uma janela pelo caminho do ✕ e mede */
        if (!(d = XOpenDisplay(NULL))) return 1;
        raiz = DefaultRootWindow(d);
        A_LISTA = XInternAtom(d, "_NET_CLIENT_LIST", False); A_FECHA = XInternAtom(d, "_NET_CLOSE_WINDOW", False);
        Window w1 = (Window)strtoul(argv[2], NULL, 0);
        struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
        fecha_garantido(&w1, 1);
        clock_gettime(CLOCK_MONOTONIC, &b);
        printf("%s %ld\n", fechou_como == 0 ? "fechou" : fechou_como == 1 ? "sigterm" : "xkill",
               (long)((b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000));
        XCloseDisplay(d); return 0;
    }
    if (argc == 6 && !strcmp(argv[1], "--casa")) {   /* teste (23/12): --casa RES CLASSE PID TITULO → nome|2ª linha|.desktop */
        idioma_inicia("alternador"); setenv("ALTERNADOR_SEM_ICONE", "1", 1);
        Jan j; memset(&j, 0, sizeof j); identifica(&j, atoi(argv[4]), argv[2], argv[3], argv[5]);
        printf("%s|%s|%s\n", j.nome, j.classe, j.base); return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--lista")) {   /* teste (23/12): o que cada cartão mostraria */
        if (!(d = XOpenDisplay(NULL))) return 1;
        scr = DefaultScreen(d); raiz = RootWindow(d, scr); idioma_inicia("alternador");
        A_LISTA = XInternAtom(d, "_NET_CLIENT_LIST", False); A_TIPO = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False);
        A_DOCK = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False); A_DESKTOP = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
        A_NOME = XInternAtom(d, "_NET_WM_NAME", False); A_UTF8 = XInternAtom(d, "UTF8_STRING", False);
        setenv("ALTERNADOR_SEM_ICONE", "1", 1); le_janelas();
        for (int i = 0; i < nj; i++) printf("0x%lx|%s|%s|%s\n", (unsigned long)jan[i].w, jan[i].nome, jan[i].classe, jan[i].base);
        XCloseDisplay(d); return 0;
    }
    if (getenv("ALTERNADOR_PNG")) {   /* F6 (24/12): prévia sem X, com janelas de exemplo; ALTERNADOR_W/_H/_TELA (0 = 5 apps, 1 = nenhum) */
        tema_carrega(); idioma_inicia("alternador");
        if (getenv("ALTERNADOR_W")) W = atoi(getenv("ALTERNADOR_W"));
        if (getenv("ALTERNADOR_H")) H = atoi(getenv("ALTERNADOR_H"));
        static const char *EX[][2] = {{"Arquivos", "Documentos"}, {"Navegador Brisa", "Previsão do tempo para os próximos dias"}, {"Configurações", "configuracoes"},
                                      {"Calculadora", "calculadora"}, {"Música", "Uma canção com um nome bem comprido.mp3"}};
        nj = getenv("ALTERNADOR_TELA") && atoi(getenv("ALTERNADOR_TELA")) == 1 ? 0 : 5;
        for (int i = 0; i < nj; i++) { snprintf(jan[i].nome, sizeof jan[i].nome, "%s", EX[i][0]); snprintf(jan[i].classe, sizeof jan[i].classe, "%s", EX[i][1]); }
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        desenha(); cairo_surface_write_to_png(sup, getenv("ALTERNADOR_PNG")); return 0;
    }
    /* só um alternador: se já existe, este pedido fecha o outro */
    int lk = open("/tmp/alternador.lock", O_CREAT | O_RDWR, 0644);
    if (lk >= 0 && flock(lk, LOCK_EX | LOCK_NB) < 0) { FILE *p = popen("pidof alternador", "r"); char b[128] = "";
        if (p) { if (!fgets(b, sizeof b, p)) b[0] = 0; pclose(p); }
        for (char *s = strtok(b, " \n"); s; s = strtok(NULL, " \n")) if (atoi(s) != getpid()) kill(atoi(s), SIGTERM);
        return 0; }
    if (!(d = XOpenDisplay(NULL))) return 1;
    scr = DefaultScreen(d); raiz = RootWindow(d, scr); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    tema_carrega(); idioma_inicia("alternador");
    A_LISTA = XInternAtom(d, "_NET_CLIENT_LIST", False); A_ATIVA = XInternAtom(d, "_NET_ACTIVE_WINDOW", False);
    A_FECHA = XInternAtom(d, "_NET_CLOSE_WINDOW", False); A_DESK = XInternAtom(d, "_NET_SHOWING_DESKTOP", False);
    A_TIPO = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False); A_DOCK = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False);
    A_DESKTOP = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DESKTOP", False); A_NOME = XInternAtom(d, "_NET_WM_NAME", False);
    A_UTF8 = XInternAtom(d, "UTF8_STRING", False);
    /* "supremo": janela override-redirect (o gerenciador não controla) sempre por cima de tudo,
       inclusive de jogos e vídeos em tela cheia; pega o toque com grab */
    XSetWindowAttributes at; at.override_redirect = True; at.background_pixel = BlackPixel(d, scr);
    win = XCreateWindow(d, raiz, 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel, &at);
    XStoreName(d, win, _("Apps abertos"));
    XClassHint ch = {"alternador", "Alternador"}; XSetClassHint(d, win, &ch);
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    le_janelas();
    XMapRaised(d, win); XSync(d, False);
    int pegou = 0;
    for (int i = 0; i < 20 && !pegou; i++) {   /* toques só para o alternador enquanto ele estiver aberto */
        if (XGrabPointer(d, win, True, ButtonPressMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime) == GrabSuccess) pegou = 1;
        else usleep(50000);
    }
    XGrabKeyboard(d, win, True, GrabModeAsync, GrabModeAsync, CurrentTime);
    /* um jogo em tela cheia (SDL) pode estar "segurando" o toque no X: aí lemos o touch direto do
       /dev/input (com a mesma calibração do X) — 27/11 */
    int tfd = pegou ? -1 : abre_touch();
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int alvo = -1, tx = 0, ty = 0; XEvent e;
    for (;;) {
        int bx = -1, by = -1, tipo = 0;   /* tipo 1 = apertou, 2 = soltou */
        if (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
            if (tfd >= 0) { FD_SET(tfd, &fs); if (tfd > mx) mx = tfd; }
            select(mx + 1, &fs, NULL, NULL, NULL);
            if (tfd >= 0 && FD_ISSET(tfd, &fs)) {
                struct input_event ev;
                while (read(tfd, &ev, sizeof ev) == sizeof ev) {
                    if (ev.type == EV_ABS && (ev.code == ABS_X || ev.code == ABS_MT_POSITION_X)) tx = ev.value;
                    if (ev.type == EV_ABS && (ev.code == ABS_Y || ev.code == ABS_MT_POSITION_Y)) ty = ev.value;
                    if (ev.type == EV_KEY && ev.code == BTN_TOUCH) tipo = ev.value ? 1 : 2;
                    if (ev.type == EV_SYN && tipo) { tela_de_touch(tx, ty, &bx, &by); break; }
                }
            }
            if (tipo == 0 || bx < 0) continue;
        } else {
            XNextEvent(d, &e);
            if (e.type == Expose && e.xexpose.count == 0) { desenha(); continue; }
            if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
                W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha(); continue;
            }
            if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) break;
            if (e.type == ButtonPress && e.xbutton.button == 1) { tipo = 1; bx = e.xbutton.x; by = e.xbutton.y; }
            else if (e.type == ButtonRelease && e.xbutton.button == 1) { tipo = 2; bx = e.xbutton.x; by = e.xbutton.y; }
            else continue;
        }
        if (tipo == 1) { alvo = zona_em(bx, by); est_realca(cr, sup, bx, by); XFlush(d); continue; }
        int z = zona_em(bx, by); if (z != alvo || z < 0) { desenha(); continue; }
        if (z == 1) break;
        if (z == 2) { msg_raiz(None, A_DESK, 1, 0); break; }
        if (z == 3) { Window ws[MAXJ]; for (int i = 0; i < nj; i++) ws[i] = jan[i].w; fecha_garantido(ws, nj); est_executa("inicio"); break; }
        if (z >= 200) { Window w1 = jan[z - 200].w; fecha_garantido(&w1, 1); le_janelas(); desenha(); continue; }
        if (z >= 100) { msg_raiz(jan[z - 100].w, A_ATIVA, 2, CurrentTime); break; }
    }
    XDestroyWindow(d, win); XCloseDisplay(d); return 0;
}
