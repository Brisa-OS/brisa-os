/*
 * backup-nas (Brisa Backup 3.0, 23/12): app "Backup no NAS", tela touch nativa.
 * 3.0 (23/12, "Backup repaginado", docs/28): visual da Loja 4.0/Monitor 2.0 (cabeçalho escuro, cartões, pílulas):
 *   - cartão de ESTADO: em dia / antigo / falhou / cancelado / nenhum, último backup (data, "há X", tamanho) e destino;
 *   - botão grande "Fazer backup agora"; durante o backup, PROGRESSO real (arquivos do tar -v ÷ TOTAL) + Cancelar;
 *   - "O que entra": 9 itens com o tamanho de cada um (backup-nas-motor tamanhos, em segundo plano, cache 10 min);
 *   - AGENDA desligado/diário/semanal (chave AGENDA no backup.conf): o "backup-nas --agenda" (serviço, este mesmo
 *     binário) faz o backup sozinho quando vence, com Wi-Fi e bateria ≥ 30% (ou na tomada); avisa na central (aviso);
 *   - restaurar com confirmação; destino (NAS do Arquivos | SMB | SFTP | WebDAV) com 🔑 Senhas e olho, como na 2.x.
 * O trabalho é do backup-nas-motor. enviar/restaurar rodam DESTACADOS (setsid, saída em $RUN/backup-nas.log, PID em
 * $RUN/backup-nas.pid): fechar o app não para o backup, e reabrir mostra o progresso (também o da agenda).
 * A senha nunca é lida de volta para a tela: campo vazio ao salvar = mantém a guardada (/mnt/sd/backup.conf, 600).
 * Teste: BACKUP_SD, BACKUP_CONF, BACKUP_TESTE_DIR, BACKUP_TMP (= $RUN), BACKUP_AVISO, BACKUP_MOTOR, BACKUP_ESTADO (estado
 * e zonas para o backup-nas-teste). Prévia no PC: BACKUP_PNG=saida.png BACKUP_TELA=0..5 (3 = backup em andamento).
 * 2.1 (15/12): textos traduzíveis (idioma.h + idioma.sh no motor, catálogo backup-nas; docs/19-idiomas.md).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

static const char *MOTOR = "backup-nas-motor";
static char SD[200] = "/mnt/sd", RUN[200] = "/tmp";
static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static void flush(void) { cairo_surface_flush(sup); if (d) XFlush(d); }
static char *caminho(const char *base, const char *nome) { static char p[4][300]; static int k; k = (k + 1) % 4; snprintf(p[k], sizeof p[0], "%s/%s", base, nome); return p[k]; }

/* ---- o que copiar ---- */
#define NI 9
static const char *ITEM_ID[NI]  = {"config", "wifi", "apps", "documentos", "imagens", "musica", "videos", "jogos", "pessoal"};
static const char *ITEM_ROT[NI] = {N_("Configurações"), N_("Wi-Fi"), N_("Lista de apps"), N_("Documentos"), N_("Imagens"), N_("Música"), N_("Vídeos"), N_("Jogos e ROMs"), N_("Outros pessoais")};
static const char *ITEM_GLIFO[NI] = {"engrenagem", "wifi", "sacola", "documento", "imagem", "som", "play", "controle", "pasta"};
static int item_on[NI]; static long item_kb[NI] = {-1, -1, -1, -1, -1, -1, -1, -1, -1}; static int item_n[NI];
static int tam_pendente; static time_t tam_desde;

/* ---- destino ---- */
enum { TP_ARQ, TP_SMB, TP_SFTP, TP_DAV, NTP };
static const char *TP_ID[NTP]  = {"arquivos", "smb", "sftp", "webdav"};
static const char *TP_ROT[NTP] = {N_("NAS do Arquivos"), N_("SMB (Windows)"), N_("SFTP (SSH)"), N_("WebDAV")};
enum { F_SERV, F_PASTA, F_USU, F_SENHA, F_DOM, F_CHAVE, F_URL, NF };
static const char *F_CHAVE_CONF[NF] = {"SERVIDOR", "PASTA", "USUARIO", "SENHA", "DOMINIO", "CHAVE", "URL"};
static const char *F_ROT[NF] = {N_("Servidor"), N_("Pasta"), N_("Usuário"), N_("Senha"), N_("Domínio"), N_("Chave"), N_("Endereço")};
static const int CAMPOS[NTP][6] = {   /* campos de cada tipo (-1 = fim) */
    {F_PASTA, -1}, {F_SERV, F_PASTA, F_USU, F_SENHA, F_DOM, -1},
    {F_SERV, F_PASTA, F_USU, F_SENHA, F_CHAVE, -1}, {F_URL, F_USU, F_SENHA, -1}};
static int tipo, tipo_ed;               /* salvo / em edição */
static char campo_v[NF][200];
static int tem_senha;                   /* há senha guardada (não é lida de volta) */
static int foco = -1;                   /* campo em edição */
static char pastas_nas[160];
#define NPN 4
static char pn[NPN][40]; static int npn;

/* ---- agenda ---- */
enum { AG_DESL, AG_DIA, AG_SEM, NAG };
static const char *AG_ID[NAG] = {"desligado", "diario", "semanal"};
static const char *AG_ROT[NAG] = {N_("Desligado"), N_("Diário"), N_("Semanal")};
static int agenda;

/* ---- estado ---- */
enum { T_PRINC, T_DEST, T_LISTA };
static int tela = T_PRINC;
static char msg[220]; static int msg_erro;
static char ult_nome[64], ult_data[40]; static double ult_bytes; static time_t ult_quando;   /* último backup que deu certo */
static char est_res[16], est_msg[200]; static time_t est_quando;                              /* última tentativa */
#define NB 12
static char bk_nome[NB][40]; static double bk_tam[NB]; static int nbk, bk_conf = -1;

/* ---- tarefas curtas (testar, listar): filho com pipe ---- */
enum { A_NADA, A_TESTAR, A_LISTAR };
static int acao; static pid_t filho; static int fd_filho = -1;
static char saida[4096]; static int nsai;
/* ---- tarefas longas (enviar, restaurar): destacadas, acompanhadas pelo PID/log/prog ---- */
static pid_t bg_pid; static char bg_tipo[16]; static long bg_total, bg_feitos; static off_t bg_off;
static char bg_linha[200], bg_arq[200]; static int bg_cancelando; static ino_t bg_ino;

/* lê "CHAVE='valor'" do backup.conf direto (sem processo; a senha não é lida) */
static const char *conf_arq(void) { static char p[300]; const char *c = getenv("BACKUP_CONF"); snprintf(p, sizeof p, "%s", c && *c ? c : caminho(SD, "backup.conf")); return p; }
static int conf_campo(const char *k, char *o, size_t n) {
    o[0] = 0; FILE *f = fopen(conf_arq(), "r"); if (!f) return 0;
    char l[400]; size_t kl = strlen(k); int achou = 0;
    while (fgets(l, sizeof l, f)) {
        if (strncmp(l, k, kl) || l[kl] != '=') continue;
        char *v = l + kl + 1; v[strcspn(v, "\n")] = 0;
        size_t vl = strlen(v); if (vl >= 2 && (v[0] == '\'' || v[0] == '"') && v[vl - 1] == v[0]) { v[vl - 1] = 0; v++; }
        /* '\'' do salvar → ' */
        char *s = v, *dd = o; size_t r = 0;
        while (*s && r + 1 < n) { if (!strncmp(s, "'\\''", 4)) { *dd++ = '\''; s += 4; } else *dd++ = *s++; r++; }
        *dd = 0; achou = 1;
    }
    fclose(f); return achou;
}
static void le_ultimo(void) {
    ult_nome[0] = ult_data[0] = 0; ult_bytes = 0; ult_quando = 0;
    FILE *f = fopen(caminho(SD, "backup.ultimo"), "r");
    if (f) { char n[64], dt[16], hr[8]; double b;
        if (fscanf(f, "%63s %lf %15s %7s", n, &b, dt, hr) == 4) {
            snprintf(ult_nome, sizeof ult_nome, "%s", n); ult_bytes = b; snprintf(ult_data, sizeof ult_data, "%s %s", dt, hr);
            struct tm tm; memset(&tm, 0, sizeof tm); tm.tm_isdst = -1;
            if (sscanf(dt, "%d/%d/%d", &tm.tm_mday, &tm.tm_mon, &tm.tm_year) == 3 && sscanf(hr, "%d:%d", &tm.tm_hour, &tm.tm_min) == 2) {
                tm.tm_mon--; tm.tm_year -= 1900; ult_quando = mktime(&tm); }
        }
        fclose(f); }
    est_res[0] = est_msg[0] = 0; est_quando = 0;
    f = fopen(caminho(SD, "backup.estado"), "r");
    if (f) { char l[300];
        while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0;
            if (!strncmp(l, "resultado=", 10)) snprintf(est_res, sizeof est_res, "%s", l + 10);
            else if (!strncmp(l, "quando=", 7)) est_quando = atol(l + 7);
            else if (!strncmp(l, "msg=", 4)) snprintf(est_msg, sizeof est_msg, "%s", l + 4); }
        fclose(f); }
}
static void carrega(void) {
    char t[32], it[200], a[24];
    conf_campo("TIPO", t, sizeof t); tipo = -1;
    for (int i = 0; i < NTP; i++) if (!strcmp(t, TP_ID[i])) tipo = i;
    for (int f = 0; f < NF; f++) if (f != F_SENHA) conf_campo(F_CHAVE_CONF[f], campo_v[f], sizeof campo_v[f]);
    if (tipo < 0) tipo = campo_v[F_URL][0] ? TP_DAV : TP_ARQ;
    char s[200]; tem_senha = conf_campo("SENHA", s, sizeof s) && s[0]; memset(s, 0, sizeof s);
    if (!conf_campo("ITENS", it, sizeof it)) snprintf(it, sizeof it, "config wifi apps documentos pessoal");
    for (int i = 0; i < NI; i++) { char b[48]; snprintf(b, sizeof b, " %s ", ITEM_ID[i]); char e[220]; snprintf(e, sizeof e, " %s ", it); item_on[i] = strstr(e, b) != NULL; }
    agenda = AG_DESL; if (conf_campo("AGENDA", a, sizeof a)) for (int i = 0; i < NAG; i++) if (!strcmp(a, AG_ID[i])) agenda = i;
    le_ultimo();
}
static int destino_ok(void) {
    switch (tipo) { case TP_ARQ: return campo_v[F_PASTA][0] != 0; case TP_DAV: return campo_v[F_URL][0] != 0;
                    default: return campo_v[F_SERV][0] && campo_v[F_USU][0]; }
}
static void le_pastas_nas(void) {
    pastas_nas[0] = 0; npn = 0; DIR *dd = opendir("/mnt/nas"); struct dirent *e;
    while (dd && (e = readdir(dd))) { if (e->d_name[0] == '.') continue;
        if (npn < NPN) snprintf(pn[npn++], sizeof pn[0], "%.39s", e->d_name);
        size_t l = strlen(pastas_nas); snprintf(pastas_nas + l, sizeof pastas_nas - l, "%s%s", l ? ", " : "", e->d_name); }
    if (dd) closedir(dd);
}
static int teclado_aberto;
static void teclado(const char *a) { char c[64]; snprintf(c, sizeof c, "teclado %s", a); est_executa(c); teclado_aberto = !strcmp(a, "mostrar"); }
static void foca(int f) {
    if (f != F_SENHA) est_ver_senha = 0;
    foco = f; if (f >= 0 && d) est_foca(d, win);
    if (d) teclado(f >= 0 ? "mostrar" : "esconder");
}
static void grava(const char *texto) {   /* configuração pelo motor (stdin KEY=valor) */
    char c[300]; snprintf(c, sizeof c, "%s salvar >/dev/null 2>&1", MOTOR);
    FILE *p = popen(c, "w"); if (!p) return;
    fputs(texto, p); pclose(p);
}
static void grava_itens(void) {
    char t[240] = "ITENS="; for (int i = 0; i < NI; i++) if (item_on[i]) { strcat(t, ITEM_ID[i]); strcat(t, " "); }
    strcat(t, "\n"); grava(t);
}
static void inicia_agenda(void) {   /* serviço da agenda (sai na hora se já roda ou se a agenda está desligada) */
    char c[300]; snprintf(c, sizeof c, "%s --agenda", getenv("BACKUP_BIN") ? getenv("BACKUP_BIN") : "backup-nas"); est_executa(c);
}
static void grava_agenda(int a) {
    char t[64]; snprintf(t, sizeof t, "AGENDA=%s\n", AG_ID[a]); grava(t); agenda = a;
    if (a != AG_DESL) inicia_agenda();
}
/* ---- tarefas curtas ---- */
static void roda(int a, const char *args) {
    if (filho) return;
    int po[2]; if (pipe(po)) return;
    filho = fork();
    if (filho == 0) {
        dup2(po[1], 1); dup2(po[1], 2); int nul = open("/dev/null", O_RDONLY); if (nul >= 0) dup2(nul, 0);
        for (int f = 3; f < 1024; f++) close(f);
        setsid(); char c[400]; snprintf(c, sizeof c, "%s %s", MOTOR, args);
        execlp("sh", "sh", "-c", c, (char *)NULL); _exit(127);
    }
    close(po[1]); fd_filho = po[0]; fcntl(fd_filho, F_SETFL, O_NONBLOCK);
    acao = a; nsai = 0; saida[0] = 0; msg[0] = 0; msg_erro = 0;
}
static const char *ultima_linha_de(char *buf, int n) {
    static char l[200]; buf[n] = 0; char *e = buf + n;
    while (e > buf && (e[-1] == '\n' || e[-1] == '\r')) e--;
    char *b = e; while (b > buf && b[-1] != '\n') b--;
    size_t k = e - b; if (k >= sizeof l) k = sizeof l - 1; memcpy(l, b, k); l[k] = 0; return l;
}
static void fim_filho(void) {
    close(fd_filho); fd_filho = -1; int st; waitpid(filho, &st, 0); filho = 0;
    const char *u = ultima_linha_de(saida, nsai); int ok = !strncmp(u, "OK", 2);
    int a = acao; acao = A_NADA;
    if (a == A_LISTAR) {
        nbk = 0; char *s = saida, *nl;
        for (; *s && nbk < NB; s = nl + 1) {
            nl = strchr(s, '\n'); if (!nl) nl = s + strlen(s);
            char n[64]; double t; char ln[200]; size_t k = nl - s < 199 ? (size_t)(nl - s) : 199; memcpy(ln, s, k); ln[k] = 0;
            if (sscanf(ln, "%63s %lf", n, &t) == 2 && !strncmp(n, "backup-", 7)) { snprintf(bk_nome[nbk], sizeof bk_nome[0], "%s", n); bk_tam[nbk++] = t; }
            else if (!strncmp(ln, "ERRO", 4)) { snprintf(msg, sizeof msg, "%s", ln + 6); msg_erro = 1; }
            if (!*nl) break;
        }
        if (!nbk && !msg[0]) snprintf(msg, sizeof msg, "%s", _("Nenhum backup neste destino ainda."));
        return;
    }
    snprintf(msg, sizeof msg, "%s", !strncmp(u, "OK: ", 4) ? u + 4 : !strncmp(u, "ERRO: ", 6) ? u + 6 : (u[0] ? u : _("Terminou sem resposta.")));
    msg_erro = !ok;
    if (a == A_TESTAR && ok) { tela = T_PRINC; carrega(); snprintf(msg, sizeof msg, _("Destino salvo: %s"), u + 4); }
}
static void le_filho(void) {
    int k = read(fd_filho, saida + nsai, sizeof saida - 1 - nsai);
    if (k > 0) { nsai += k; saida[nsai] = 0; if (nsai > (int)sizeof saida - 200) { memmove(saida, saida + 1024, nsai - 1024); nsai -= 1024; } }
    else if (k == 0 || (k < 0 && errno != EAGAIN)) fim_filho();
}
/* ---- tarefas longas: lançar destacado (o próprio motor confere/ocupa o PID) ---- */
static pid_t lanca_motor(const char *tipo_t, const char *args, const char *origem) {
    int pp[2]; if (pipe(pp)) return 0;
    pid_t p = fork();
    if (p == 0) {   /* intermediário: 2º fork (o motor vira filho do init: sem zumbi) */
        close(pp[0]);
        pid_t q = fork();
        if (q == 0) {
            setsid();   /* grupo próprio com o PID do motor: o Cancelar manda kill(-pid) e leva tar e gzip junto */
            char lg[300]; snprintf(lg, sizeof lg, "%s/backup-nas.log", RUN);
            int fd = open(lg, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); }
            int nul = open("/dev/null", O_RDONLY); if (nul >= 0) dup2(nul, 0);
            char pf[300]; snprintf(pf, sizeof pf, "%s/backup-nas.pid", RUN);
            /* PID e tipo antes do exec (mesmo PID no motor): o app já acompanha; o motor recusa se outro roda */
            struct stat st; int livre = 1;
            FILE *f = fopen(pf, "r"); if (f) { int op = 0; if (fscanf(f, "%d", &op) == 1 && op > 0 && kill(op, 0) == 0) livre = 0; fclose(f); }
            if (livre && stat(RUN, &st) == 0) { f = fopen(pf, "w"); if (f) { fprintf(f, "%d %s\n", (int)getpid(), tipo_t); fclose(f); } }
            for (int k = 3; k < 1024; k++) if (k != pp[1]) close(k);
            int me = getpid(); if (write(pp[1], &me, sizeof me) < 0) {} close(pp[1]);
            if (origem) setenv("BACKUP_ORIGEM", origem, 1);
            if (nice(10) < 0) {}
            char c[400]; snprintf(c, sizeof c, "exec %s %s", MOTOR, args);
            execlp("sh", "sh", "-c", c, (char *)NULL); _exit(127);
        }
        _exit(0);
    }
    close(pp[1]); int got = 0; if (read(pp[0], &got, sizeof got) != sizeof got) got = 0; close(pp[0]);
    waitpid(p, NULL, 0); return got;
}
/* acompanha o backup em andamento (do app ou da agenda); devolve 1 se mudou algo */
static int vivo(pid_t p) { return p > 0 && (kill(p, 0) == 0 || errno == EPERM); }
static void bg_le_log(void) {
    char lg[300]; snprintf(lg, sizeof lg, "%s/backup-nas.log", RUN);
    FILE *f = fopen(lg, "r"); bg_linha[0] = 0; if (!f) return;
    char l[300], ult[300] = ""; long tot = -1;
    while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; if (!strncmp(l, "TOTAL ", 6)) tot = atol(l + 6); else if (l[0]) snprintf(ult, sizeof ult, "%s", l); }
    fclose(f); if (tot >= 0) bg_total = tot; snprintf(bg_linha, sizeof bg_linha, "%s", ult);
}
static void bg_le_prog(void) {   /* conta as linhas novas do tar -v (só as completas) e guarda a última */
    char pg[300]; snprintf(pg, sizeof pg, "%s/backup-nas.prog", RUN);
    struct stat st; if (stat(pg, &st)) return;
    if (st.st_ino != bg_ino || st.st_size < bg_off) { bg_ino = st.st_ino; bg_off = 0; bg_feitos = 0; }
    int fd = st.st_size > bg_off ? open(pg, O_RDONLY) : -1;
    if (fd >= 0) {
        static char b[16384]; ssize_t r;
        while (lseek(fd, bg_off, SEEK_SET) == bg_off && (r = read(fd, b, sizeof b)) > 0) {
            ssize_t fim = r; while (fim > 0 && b[fim - 1] != '\n') fim--;
            if (fim == 0) break;   /* linha ainda incompleta: lê depois */
            for (ssize_t i = 0; i < fim; i++) if (b[i] == '\n') bg_feitos++;
            ssize_t s0 = fim - 1; while (s0 > 0 && b[s0 - 1] != '\n') s0--;
            size_t k = (size_t)(fim - 1 - s0); if (k >= sizeof bg_arq) k = sizeof bg_arq - 1; memcpy(bg_arq, b + s0, k); bg_arq[k] = 0;
            bg_off += fim;
        }
        close(fd);
    }
    if (!strcmp(bg_tipo, "restaurar") && bg_total <= 0) {   /* no restauro o total vem dentro do backup (1º arquivo) */
        long t = 0; FILE *f = fopen(caminho(SD, ".backup-meta/total"), "r"); if (f) { if (fscanf(f, "%ld", &t) != 1) t = 0; fclose(f); }
        if (t > 0) bg_total = t;
    }
}
static int bg_confere(void) {
    char pf[300]; snprintf(pf, sizeof pf, "%s/backup-nas.pid", RUN);
    int p = 0; char t[16] = "";
    FILE *f = fopen(pf, "r"); if (f) { if (fscanf(f, "%d %15s", &p, t) < 1) p = 0; fclose(f); }
    if (p > 0 && vivo(p)) {
        if (bg_pid != p) { bg_pid = p; snprintf(bg_tipo, sizeof bg_tipo, "%s", t[0] ? t : "enviar"); bg_total = 0; bg_feitos = 0; bg_off = 0; bg_ino = 0; bg_arq[0] = 0; bg_cancelando = 0; msg[0] = 0; }
        bg_le_log(); bg_le_prog(); return 1;
    }
    if (bg_pid) {   /* terminou */
        bg_le_log(); bg_pid = 0;
        const char *u = bg_linha; int ok = !strncmp(u, "OK", 2);
        snprintf(msg, sizeof msg, "%s", !strncmp(u, "OK: ", 4) ? u + 4 : !strncmp(u, "ERRO: ", 6) ? u + 6 : u);
        msg_erro = !ok; int era_rest = !strcmp(bg_tipo, "restaurar");
        bg_tipo[0] = 0; carrega(); if (era_rest && ok) { tela = T_PRINC; tam_desde = 0; }
        return 1;
    }
    return 0;
}
static void pede_tamanhos(int forca) {
    char tf[300]; snprintf(tf, sizeof tf, "%s/backup-nas.tam", RUN); struct stat st;
    if (!forca && !stat(tf, &st) && time(NULL) - st.st_mtime < 600) { tam_pendente = 1; tam_desde = time(NULL); return; }   /* cache recente: só ler */
    char c[700]; snprintf(c, sizeof c, "%s tamanhos > '%s.n' 2>/dev/null && mv '%s.n' '%s'", MOTOR, tf, tf, tf);
    unlink(tf); est_executa(c); tam_pendente = 1; tam_desde = time(NULL);
}
static int le_tamanhos(void) {
    char tf[300]; snprintf(tf, sizeof tf, "%s/backup-nas.tam", RUN);
    FILE *f = fopen(tf, "r"); if (!f) { if (time(NULL) - tam_desde > 120) tam_pendente = 0; return 0; }
    char id[32]; long kb; char l[120];
    while (fgets(l, sizeof l, f)) { int n = 0; if (sscanf(l, "%31s %ld %d", id, &kb, &n) >= 2) for (int i = 0; i < NI; i++) if (!strcmp(id, ITEM_ID[i])) { item_kb[i] = kb; item_n[i] = n; } }
    fclose(f); tam_pendente = 0; return 1;
}
static void sh_linha(char *o, size_t n, const char *k, const char *v) {   /* "K=v\n" (sem quebras dentro) */
    size_t l = strlen(o); snprintf(o + l, n - l, "%s=", k); l = strlen(o);
    for (; *v && l < n - 2; v++) if (*v != '\n' && *v != '\r') o[l++] = *v;
    o[l++] = '\n'; o[l] = 0;
}
static void salva_destino(void) {
    const int *cs = CAMPOS[tipo_ed];
    for (int k = 0; cs[k] >= 0; k++) { int f = cs[k];
        if (f == F_SENHA || f == F_DOM || f == F_CHAVE) continue;
        if (!campo_v[f][0]) { snprintf(msg, sizeof msg, _("Preencha: %s."), _(F_ROT[f])); msg_erro = 1; return; } }
    char t[1400] = ""; sh_linha(t, sizeof t, "TIPO", TP_ID[tipo_ed]);
    for (int k = 0; cs[k] >= 0; k++) { int f = cs[k];
        if (f == F_SENHA && !campo_v[f][0]) continue;   /* vazio = mantém a senha guardada */
        sh_linha(t, sizeof t, F_CHAVE_CONF[f], campo_v[f]); }
    grava(t); memset(t, 0, sizeof t); memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]); tem_senha = 1;
    tipo = tipo_ed; foca(-1); roda(A_TESTAR, "testar");
}
static void data_do_nome(const char *n, char *o, size_t k) {   /* backup-AAAAMMDD-HHMM.tar.gz → dd/mm/aaaa hh:mm */
    int a, me, di, h, mi;
    if (sscanf(n, "backup-%4d%2d%2d-%2d%2d", &a, &me, &di, &h, &mi) == 5) snprintf(o, k, "%02d/%02d/%04d  %02d:%02d", di, me, a, h, mi);
    else snprintf(o, k, "%s", n);
}
static void tempo_txt(long s, char *o, size_t n) {   /* "agora", "12 min", "3 h", "5 dias" */
    if (s < 60) snprintf(o, n, "%s", _("agora há pouco"));
    else if (s < 3600) snprintf(o, n, _("há %ld min"), s / 60);
    else if (s < 86400) snprintf(o, n, _("há %ld h"), s / 3600);
    else snprintf(o, n, _n("há %ld dia", "há %ld dias", s / 86400), s / 86400);
}
static void fmt_kb(char *o, size_t n, double kb) {
    if (kb >= 1048576) snprintf(o, n, "%s GB", idioma_dec(kb / 1048576.0, 1));
    else if (kb >= 1024) snprintf(o, n, "%s MB", idioma_dec(kb / 1024.0, kb >= 102400 ? 0 : 1));
    else snprintf(o, n, "%.0f KB", kb);
}

/* ---- desenho (visual da Loja 4.0 / Monitor 2.0) ---- */
#define TOPO 60
#define AMARELO "#d9a21b"
#define CINZA "#8a9aab"
static double larg(const char *s, double tam, int neg) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, neg ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(cr, s, &te); return te.x_advance;
}
static void resumo_destino(char *o, size_t n) {
    switch (tipo) {
    case TP_ARQ: snprintf(o, n, campo_v[F_PASTA][0] ? _("NAS do Arquivos  ·  %s") : _("NAS do Arquivos  ·  escolha a pasta"), campo_v[F_PASTA]); break;
    case TP_DAV: snprintf(o, n, campo_v[F_URL][0] ? _("WebDAV  ·  %s") : _("Não configurado"), campo_v[F_URL]); break;
    default: snprintf(o, n, campo_v[F_SERV][0] ? "%s  ·  %s  ·  %s" : _("Não configurado"), tipo == TP_SMB ? "SMB" : "SFTP", campo_v[F_SERV], campo_v[F_PASTA]);
    }
}
static void cabecalho(const char *titulo, const char *sub, int voltar) {
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    double tx;
    if (voltar) { double vw = W < 600 ? 112 : 126; est_pilula(cr, 12, 8, vw, 44, _("‹ Backup"), "#ffffff", 1, 14); zona(12, 8, vw, 44, 32); tx = 12 + vw + 14; }
    else { est_cor(cr, "#2d6cdf", 1); est_ret(cr, 12, 10, 40, 40, 11); cairo_fill(cr); est_glifo(cr, "nuvem", 32, 30, 24, "#ffffff", 1); tx = 62; }
    double dw = 0;
    if (!voltar) {   /* ⚙ Destino */
        dw = W < 600 ? 52 : 132; double dx = W - 12 - dw;
        est_cor(cr, "#ffffff", 0.12); est_ret(cr, dx, 8, dw, 44, 12); cairo_fill(cr);
        est_glifo(cr, "engrenagem", dx + (W < 600 ? dw / 2 : 24), 30, 20, "#ffffff", 1);
        if (W >= 600) { est_cor(cr, "#ffffff", 1); est_rotulo(cr, _("Destino"), dx + 44, 35, dw - 50, 14, 1, 0); }
        if (!bg_pid && !acao) zona(dx, 8, dw, 44, 1);
        /* Restaurar… no cabeçalho (23/12: embaixo não cabia na janela do tablet, 418 px de altura em paisagem) */
        if (!bg_pid) { double rw = W < 600 ? 118 : 140, rx = dx - 8 - rw;
            est_cor(cr, "#ffffff", 0.12); est_ret(cr, rx, 8, rw, 44, 12); cairo_fill(cr);
            est_glifo(cr, "setas", rx + 22, 30, 18, "#ffffff", 1);
            est_cor(cr, "#ffffff", 1); est_rotulo(cr, _("Restaurar"), rx + 40, 35, rw - 46, 14, 1, 0);
            if (!acao) zona(rx, 8, rw, 44, 3);
            dw += rw + 8; }
    }
    est_cor(cr, T.barra_txt, 1); est_rotulo(cr, titulo, tx, sub ? 27 : 36, W - tx - dw - 24, sub ? 17 : 16, 1, 0);
    if (sub) { est_cor(cr, "#b9d0e8", 1); est_rotulo(cr, sub, tx, 45, W - tx - dw - 24, 11.5, 0, 0); }
}
static void icone_estado(const char *k, double cx, double cy, double r, const char *cor) {
    est_cor(cr, cor, 1); cairo_arc(cr, cx, cy, r, 0, 2 * M_PI); cairo_fill(cr);
    if (!strcmp(k, "x")) {
        est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, r * 0.16); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        double q = r * 0.36; cairo_move_to(cr, cx - q, cy - q); cairo_line_to(cr, cx + q, cy + q); cairo_move_to(cr, cx + q, cy - q); cairo_line_to(cr, cx - q, cy + q); cairo_stroke(cr);
    } else if (!strcmp(k, "!")) { est_cor(cr, "#ffffff", 1); est_texto(cr, "!", cx, cy + r * 0.42, r * 1.25, 1, 1, 0); }
    else est_glifo(cr, k, cx, cy, r * 1.15, "#ffffff", 1);
}
static const char *chave_estado(void) {   /* "andamento", "ok", "antigo", "falha", "cancelado", "nenhum" */
    if (bg_pid) return "andamento";
    long lim = agenda == AG_SEM ? 8 * 86400L : 3 * 86400L;
    if (est_res[0] && strcmp(est_res, "ok") && est_quando >= ult_quando) return !strcmp(est_res, "cancelado") ? "cancelado" : "falha";
    if (!ult_quando) return "nenhum";
    return time(NULL) - ult_quando > lim ? "antigo" : "ok";
}
static void proximo_txt(char *o, size_t n) {   /* quando a agenda faz o próximo */
    if (agenda == AG_DESL) { snprintf(o, n, "%s", _("Só quando você tocar em \"Fazer backup agora\".")); return; }
    long iv = agenda == AG_DIA ? 86400 - 3600 : 7 * 86400 - 3600;
    time_t prox = ult_quando ? ult_quando + iv : 0, ag = time(NULL);
    if (!prox || prox <= ag) snprintf(o, n, "%s", _("Próximo: assim que houver Wi-Fi e bateria (≥ 30% ou na tomada)."));
    else { struct tm a, b; localtime_r(&prox, &b); localtime_r(&ag, &a); char hh[16]; strftime(hh, sizeof hh, "%H:%M", &b);
        if (b.tm_yday == a.tm_yday && b.tm_year == a.tm_year) snprintf(o, n, _("Próximo: hoje, a partir das %s (com Wi-Fi e bateria)."), hh);
        else if ((b.tm_yday == a.tm_yday + 1 && b.tm_year == a.tm_year) || (b.tm_yday == 0 && a.tm_mon == 11 && a.tm_mday == 31)) snprintf(o, n, _("Próximo: amanhã, a partir das %s (com Wi-Fi e bateria)."), hh);
        else { char dd[16]; strftime(dd, sizeof dd, "%d/%m", &b); snprintf(o, n, _("Próximo: %s, a partir das %s (com Wi-Fi e bateria)."), dd, hh); } }
}
static double pct_bg(void) { if (bg_total <= 0) return -1; double p = (double)bg_feitos / bg_total; return p > 0.99 ? 0.99 : p; }
static double cartao_estado(double x, double y, double w) {
    double h = 118; est_cartao(cr, x, y, w, h, 0);
    const char *k = chave_estado(); const char *cor, *gl, *tit; char l2[200] = "", l3[260] = "", q[48];
    if (!strcmp(k, "andamento")) { cor = T.destaque; gl = "setas"; tit = !strcmp(bg_tipo, "restaurar") ? _("Restaurando…") : _("Fazendo o backup…"); }
    else if (!strcmp(k, "ok")) { cor = T.ok; gl = "check"; tit = _("Backup em dia"); }
    else if (!strcmp(k, "antigo")) { cor = AMARELO; gl = "!"; tit = _("Backup antigo"); }
    else if (!strcmp(k, "falha")) { cor = T.perigo; gl = "x"; tit = _("O último backup falhou"); }
    else if (!strcmp(k, "cancelado")) { cor = CINZA; gl = "!"; tit = _("Último backup cancelado"); }
    else { cor = CINZA; gl = "nuvem"; tit = _("Nenhum backup ainda"); }
    icone_estado(gl, x + 40, y + 44, 26, cor);
    est_cor(cr, cor, 1); est_rotulo(cr, tit, x + 80, y + 36, w - 92, 16.5, 1, 0);
    if (ult_quando) { char tm[24]; fmt_kb(tm, sizeof tm, ult_bytes / 1024.0); tempo_txt(time(NULL) - ult_quando, q, sizeof q);
        snprintf(l2, sizeof l2, _("Último: %s (%s) · %s"), ult_data, q, tm); }
    else snprintf(l2, sizeof l2, "%s", _("Toque em \"Fazer backup agora\" para o primeiro."));
    est_cor(cr, T.texto2, 1); est_rotulo(cr, l2, x + 80, y + 58, w - 92, 12.5, 0, 0);
    const char *cor3 = T.texto2;
    if (bg_pid) snprintf(l3, sizeof l3, "%s", bg_cancelando ? _("Cancelando…") : bg_linha);
    else if (msg[0]) { snprintf(l3, sizeof l3, "%s", msg); cor3 = msg_erro ? T.perigo : T.ok; }
    else if (!strcmp(k, "falha") || !strcmp(k, "cancelado")) { char e[60]; tempo_txt(time(NULL) - est_quando, e, sizeof e); snprintf(l3, sizeof l3, "%s (%s)", est_msg, e); cor3 = !strcmp(k, "falha") ? T.perigo : T.texto2; }
    else if (!destino_ok()) { snprintf(l3, sizeof l3, "%s", _("Primeiro, toque em \"Destino\" e escolha onde guardar.")); cor3 = T.perigo; }
    else { char r[220]; resumo_destino(r, sizeof r); snprintf(l3, sizeof l3, _("Guardando em: %s"), r); }
    est_cor(cr, cor3, 1); est_rotulo(cr, l3, x + 16, y + 96, w - 32, 12.5, 0, 0);
    return h;
}
static double bloco_acao(double x, double y, double w) {
    if (bg_pid) {   /* progresso + Cancelar */
        double h = 96; est_cartao(cr, x, y, w, h, 0);
        double p = pct_bg(); char t[80];
        if (p >= 0) snprintf(t, sizeof t, "%.0f%%", p * 100); else snprintf(t, sizeof t, "%s", "…");
        int pode_cancelar = !strcmp(bg_tipo, "enviar") && !bg_cancelando;
        double cw = pode_cancelar ? 120 : 0, bw = w - 32 - (cw ? cw + 12 : 0);
        est_cor(cr, T.texto, 1); est_rotulo(cr, t, x + 16, y + 30, 90, 18, 1, 0);
        if (bg_total > 0) { char c2[80]; snprintf(c2, sizeof c2, _("%ld de %ld arquivos"), bg_feitos < bg_total ? bg_feitos : bg_total, bg_total);
            est_cor(cr, T.texto2, 1); est_rotulo(cr, c2, x + 16 + bw, y + 28, bw - 80, 12, 0, 2); }
        est_cor(cr, T.texto2, T.escuro ? 0.2 : 0.15); est_ret(cr, x + 16, y + 42, bw, 12, 6); cairo_fill(cr);
        if (p > 0) { est_cor(cr, T.destaque, 1); est_ret(cr, x + 16, y + 42, bw * p < 12 ? 12 : bw * p, 12, 6); cairo_fill(cr); }
        else { /* sem total ainda: faixa que anda */
            struct timeval tv0; gettimeofday(&tv0, NULL); double ph = fmod((tv0.tv_sec % 1000 + tv0.tv_usec / 1e6) * 0.6, 1.0); est_cor(cr, T.destaque, 0.8); est_ret(cr, x + 16 + (bw - bw * 0.25) * ph, y + 42, bw * 0.25, 12, 6); cairo_fill(cr); }
        est_cor(cr, T.texto2, 1); est_rotulo(cr, bg_arq[0] ? bg_arq : " ", x + 16, y + 78, bw, 11.5, 0, 0);
        if (cw) { double cx = x + w - 16 - cw, cy = y + (h - 46) / 2; est_pilula(cr, cx, cy, cw, 46, _("Cancelar"), T.perigo, 1, 14); zona(cx, cy, cw, 46, 4); }
        return h;
    }
    double h = 60;
    if (acao) { est_botao(cr, x, y, w, h, _("Aguarde…"), T.texto2, 18); return h; }
    est_cor(cr, T.ok, 1); est_ret(cr, x, y, w, h, h / 2); cairo_fill(cr);
    double tw = larg(_("Fazer backup agora"), 18, 1), gx = x + w / 2 - tw / 2 - 18;
    est_glifo(cr, "nuvem", gx, y + h / 2, 22, "#ffffff", 1);
    est_cor(cr, "#ffffff", 1); est_rotulo(cr, _("Fazer backup agora"), gx + 18, y + h / 2 + 6.5, w - 70, 18, 1, 0);
    zona(x, y, w, h, 2);
    return h;
}
static double cartao_agenda(double x, double y, double w) {
    double h = 112; est_cartao(cr, x, y, w, h, 0);
    est_glifo(cr, "calendario", x + 26, y + 24, 18, T.destaque, 1);
    est_cor(cr, T.texto, 1); est_rotulo(cr, _("Backup automático"), x + 44, y + 29, w - 60, 14, 1, 0);
    double pw = (w - 32 - 2 * 8) / 3;
    for (int i = 0; i < NAG; i++) { double px = x + 16 + i * (pw + 8); est_pilula(cr, px, y + 42, pw, 44, _(AG_ROT[i]), T.destaque, agenda != i, 14); if (!bg_pid) zona(px, y + 42, pw, 44, 5 + i); }
    char p[200]; proximo_txt(p, sizeof p); est_cor(cr, T.texto2, 1); est_rotulo(cr, p, x + 16, y + 104, w - 32, 11.5, 0, 0);
    return h;
}
static double cartao_itens(double x, double y, double w) {
    double rh = 44, gap = 6, h = 40 + 5 * (rh + gap) + 4; est_cartao(cr, x, y, w, h, 0);
    est_cor(cr, T.texto, 1); est_rotulo(cr, _("O que entra"), x + 16, y + 27, w * 0.5, 14, 1, 0);
    double tot = 0; int tem = 0; for (int i = 0; i < NI; i++) if (item_on[i] && item_kb[i] >= 0) { tot += item_kb[i]; tem = 1; }
    char t[80], tk[24];
    if (tem) { fmt_kb(tk, sizeof tk, tot); snprintf(t, sizeof t, _("cerca de %s"), tk); } else snprintf(t, sizeof t, "%s", tam_pendente ? _("medindo…") : "");
    est_cor(cr, T.texto2, 1); est_rotulo(cr, t, x + w - 16, y + 27, w * 0.45, 12, 0, 2);
    double cw = (w - 32 - gap) / 2;
    for (int i = 0; i < NI; i++) {
        double cx = x + 16 + (i % 2) * (cw + gap), cy = y + 40 + (i / 2) * (rh + gap); int on = item_on[i];
        est_cor(cr, on ? T.destaque : T.texto2, on ? (T.escuro ? 0.22 : 0.10) : (T.escuro ? 0.10 : 0.05)); est_ret(cr, cx, cy, cw, rh, 12); cairo_fill(cr);
        if (on) { est_cor(cr, T.destaque, 0.9); cairo_set_line_width(cr, 1.4); est_ret(cr, cx + 0.7, cy + 0.7, cw - 1.4, rh - 1.4, 11.3); cairo_stroke(cr); }
        /* caixinha */
        double bx = cx + 10, by = cy + rh / 2 - 10;
        est_ret(cr, bx, by, 20, 20, 5);
        if (on) { est_cor(cr, T.destaque, 1); cairo_fill(cr); est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 2.6); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                  cairo_move_to(cr, bx + 5, by + 10); cairo_line_to(cr, bx + 9, by + 14.5); cairo_line_to(cr, bx + 15.5, by + 6); cairo_stroke(cr); }
        else { est_cor(cr, T.texto2, 0.6); cairo_set_line_width(cr, 1.8); cairo_stroke(cr); }
        int gl = cw >= 200; double tx = cx + (gl ? 60 : 38);   /* coluna estreita (paisagem): sem o glifo */
        if (gl) est_glifo(cr, ITEM_GLIFO[i], cx + 46, cy + rh / 2, 16, on ? T.destaque : T.texto2, on ? 1 : 0.7);
        char sz[32] = "";
        if (item_kb[i] >= 0) { if (i == 2) snprintf(sz, sizeof sz, _n("%d app", "%d apps", item_n[i]), item_n[i]); else fmt_kb(sz, sizeof sz, item_kb[i]); }
        double sw = sz[0] ? larg(sz, 11, 0) + 12 : 0;
        est_cor(cr, T.texto, on ? 1 : 0.75); est_rotulo(cr, _(ITEM_ROT[i]), tx, cy + rh / 2 + 5, cx + cw - tx - sw - 4, 13, 0, 0);
        if (sz[0]) { est_cor(cr, T.texto2, 1); est_texto(cr, sz, cx + cw - 8, cy + rh / 2 + 4.5, 11, 0, 2, 0); }
        if (!bg_pid) zona(cx, cy, cw, rh, 10 + i);
    }
    /* 10ª célula: o aviso das senhas */
    double cx = x + 16 + cw + gap, cy = y + 40 + 4 * (rh + gap);
    est_glifo(cr, "escudo", cx + 16, cy + rh / 2, 16, T.texto2, 0.8);
    est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Senhas ficam fora"), cx + 30, cy + rh / 2 + 4.5, cw - 34, 11.5, 0, 0);
    return h;
}
static void desenha_principal(void) {
    char sub[260], r[220]; resumo_destino(r, sizeof r); snprintf(sub, sizeof sub, "%s", destino_ok() ? r : _("destino não configurado"));
    cabecalho(_("Backup"), sub, 0);
    double m = 12, y0 = TOPO + 10; int duas = W >= 640;
    double colw = duas ? (W - 3 * m) / 2 : W - 2 * m, x1 = m, x2 = duas ? 2 * m + colw : m;
    double y = y0;
    y += cartao_estado(x1, y, colw) + 10;
    y += bloco_acao(x1, y, colw) + 10;
    double y2 = duas ? y0 : y;
    if (duas) y += cartao_agenda(x1, y, colw) + 10;
    y2 += cartao_itens(x2, y2, colw) + 10;
    if (!duas) y2 += cartao_agenda(x2, y2, colw) + 10;
    (void)y; (void)y2;
}
static void caixa(double x, double y, double w, double h, int f) {
    est_cartao(cr, x, y, w, h, 0);
    if (foco == f) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 3); est_ret(cr, x + 1.5, y + 1.5, w - 3, h - 3, 13); cairo_stroke(cr); }
    char mostra[240];
    if (f == F_SENHA && !est_ver_senha) { size_t n = strlen(campo_v[f]); mostra[0] = 0; for (size_t k = 0; k < n && k < 40; k++) strcat(mostra, "•"); }
    else snprintf(mostra, sizeof mostra, "%s", campo_v[f]);
    if (!mostra[0] && foco != f) {
        const char *ph = "";
        switch (f) {
        case F_SERV: ph = tipo_ed == TP_SFTP ? _("ex.: 192.168.0.10 ou servidor:2222") : _("ex.: 192.168.0.10 ou \\\\servidor"); break;
        case F_PASTA: ph = tipo_ed == TP_ARQ ? _("ex.: Dados/Backups/tablet") : tipo_ed == TP_SMB ? _("compartilhamento/caminho, ex.: Dados/Backups/tablet") : _("ex.: Backups/tablet ou /srv/backups"); break;
        case F_USU: ph = _("usuário no NAS"); break;
        case F_SENHA: ph = tem_senha ? _("(guardada; deixe vazio para manter)") : (tipo_ed == TP_SFTP ? _("senha ou frase da chave") : _("senha")); break;
        case F_DOM: ph = _("opcional (rede com AD)"); break;
        case F_CHAVE: ph = _("opcional: arquivo da chave (ex.: /mnt/sd/.ssh/id_ed25519)"); break;
        case F_URL: ph = _("ex.: http://192.168.0.10:8088/backup/tablet"); break;
        }
        est_cor(cr, T.texto2, 0.7); est_rotulo(cr, ph, x + 14, y + h / 2 + 6, w - 28 - (f == F_SENHA ? 2 * h : 0), 14, 0, 0);
    } else {
        if (foco == f) est_mt_campo(cr, mostra, NULL, x + 14, y + h / 2 + 6, 16, f == F_SENHA ? w - 2 * h - 14 : w - 40, y + 10, h - 20);
        est_cor(cr, T.texto, 1); EST_TEXTO_RESPONSIVO = 0; double lw = est_texto(cr, mostra, x + 14, y + h / 2 + 6, 16, 0, 0, f == F_SENHA ? w - 2 * h - 14 : w - 40); EST_TEXTO_RESPONSIVO = 1;   /* campo em edição: encolhe, sem "…" */
        if (foco == f) { est_cor(cr, T.destaque, 1); cairo_rectangle(cr, x + 16 + lw, y + 12, 2, h - 24); cairo_fill(cr); }
    }
    zona(x, y, w, h, 20 + f);
    if (f == F_SENHA) { cairo_new_path(cr); est_olho(cr, x + w - h, y + 4, h - 8); zona(x + w - h, y, h, h, 50); }
    if (f == F_SENHA && est_tem_senhas()) { cairo_new_path(cr); est_chave(cr, x + w - 2 * h, y + 4, h - 8); zona(x + w - 2 * h, y, h, h, 51); }   /* 🔑 do Senhas */
}
static void linha_msg(double y) {
    if (!msg[0] || acao) return;
    est_cor(cr, msg_erro ? T.perigo : T.texto2, 1); est_rotulo(cr, msg, 18, y, W - 36, 13.5, msg_erro, 0);
}
static void desenha_destino(void) {
    double m = 14;
    if (foco >= 0) {   /* editando: só o campo, no alto (o teclado cobre a metade de baixo) */
        est_cor(cr, T.texto2, 1); est_rotulo(cr, _(F_ROT[foco]), m, 26, W, 14, 1, 0);
        caixa(m, 36, W - 2 * m, 58, foco);
        const int *cs = CAMPOS[tipo_ed]; int ult = 0; for (int k = 0; cs[k] >= 0; k++) ult = cs[k];
        double bw = (W - 3 * m) / 2;
        est_pilula(cr, m, 106, bw, 52, foco == ult ? _("Pronto") : _("Próximo"), T.destaque, 0, 16); zona(m, 106, bw, 52, 30);
        est_pilula(cr, 2 * m + bw, 106, bw, 52, _("Testar e salvar"), T.ok, 0, 16); zona(2 * m + bw, 106, bw, 52, 31);
        est_mt_desenha(cr, W, H); return;
    }
    cabecalho(_("Onde guardar os backups"), NULL, 1);
    double y = TOPO + 12;
    double pw = W < 600 ? (W - 2 * m - 8) / 2.0 : (W - 2 * m - 3 * 8) / 4.0;
    for (int i = 0; i < NTP; i++) {
        double x = m + (W < 600 ? (i % 2) : i) * (pw + 8), yy = y + (W < 600 ? (i / 2) * 52 : 0);
        est_pilula(cr, x, yy, pw, 44, _(TP_ROT[i]), T.destaque, tipo_ed != i, 14); zona(x, yy, pw, 44, 40 + i);
    }
    y += W < 600 ? 108 : 56;
    if (tipo_ed == TP_ARQ) {
        est_cor(cr, T.texto2, 1);
        char dica[260]; snprintf(dica, sizeof dica, pastas_nas[0] ? _("Usa o NAS configurado no app Arquivos. Pastas conectadas: %s") :
                                 _("Usa o NAS configurado no app Arquivos (Arquivos → NAS). Nenhuma pasta conectada agora."), pastas_nas);
        est_rotulo(cr, dica, m + 4, y + 12, W - 2 * m, 12.5, 0, 0); y += 24;
        if (npn) {
            double x = m;
            for (int i = 0; i < npn; i++) { double bw = 150; if (x + bw > W - m) break; est_pilula(cr, x, y, bw, 44, pn[i], T.ok, 1, 14); zona(x, y, bw, 44, 80 + i); x += bw + 10; }
            y += 54;
        }
    }
    const int *cs = CAMPOS[tipo_ed]; double lw = W < 600 ? 0 : 104;
    for (int k = 0; cs[k] >= 0; k++) {
        if (lw) { est_cor(cr, T.texto2, 1); est_rotulo(cr, _(F_ROT[cs[k]]), m + 4, y + 27, lw - 8, 14, 1, 0); caixa(m + lw, y, W - 2 * m - lw, 44, cs[k]); y += 50; }
        else { est_cor(cr, T.texto2, 1); est_rotulo(cr, _(F_ROT[cs[k]]), m + 4, y + 14, W, 12.5, 1, 0); caixa(m, y + 20, W - 2 * m, 48, cs[k]); y += 74; }
    }
    double bh = 52, by = H - bh - 30;
    if (by < y + 4) by = y + 4;
    if (acao) est_pilula(cr, m, by, W - 2 * m, bh, _("Testando a conexão…"), T.texto2, 0, 17);
    else { est_pilula(cr, m, by, W - 2 * m, bh, _("Testar e salvar"), T.ok, 0, 18); zona(m, by, W - 2 * m, bh, 31); }
    linha_msg(by + bh + 22);
    est_mt_desenha(cr, W, H);
}
static void desenha_lista(void) {
    cabecalho(_("Restaurar um backup"), _("Mais novo primeiro. Tocar escolhe; você confirma antes."), 1);
    double m = 12, y = TOPO + 12;
    if (acao == A_LISTAR) { est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Procurando backups no destino…"), m + 4, y + 30, W, 15, 0, 0); }
    int cabe = (int)((H - y - 30) / 64); if (cabe > nbk) cabe = nbk;
    for (int i = 0; i < cabe; i++) {
        est_cartao(cr, m, y, W - 2 * m, 56, bk_conf == i);
        icone_estado("nuvem", m + 30, y + 28, 17, i == 0 ? T.ok : CINZA);
        char dt[40]; data_do_nome(bk_nome[i], dt, sizeof dt);
        est_cor(cr, T.texto, 1); double tw = est_rotulo(cr, dt, m + 58, y + 34, W * 0.5, 15.5, 1, 0);
        char t[40]; if (bk_tam[i] >= 1048576) snprintf(t, sizeof t, "%s MB", idioma_dec(bk_tam[i] / 1048576.0, 1)); else snprintf(t, sizeof t, "%.0f KB", bk_tam[i] / 1024.0);
        est_cor(cr, T.texto2, 1); est_rotulo(cr, t, W - m - 36, y + 34, 140, 13, 0, 2);
        if (i == 0) { const char *mr = _("MAIS RECENTE"); double ew = larg(mr, 10, 1) + 14, ex = m + 58 + tw + 10;
            if (ex + ew < W - m - 130) { est_cor(cr, T.ok, T.escuro ? 0.28 : 0.15); est_ret(cr, ex, y + 20, ew, 19, 9.5); cairo_fill(cr); est_cor(cr, T.ok, 1); est_texto(cr, mr, ex + 7, y + 33.5, 10, 1, 0, 0); } }
        est_cor(cr, T.texto2, 0.7); cairo_set_line_width(cr, 2.4); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(cr, W - m - 22, y + 21); cairo_line_to(cr, W - m - 15, y + 28); cairo_line_to(cr, W - m - 22, y + 35); cairo_stroke(cr);
        zona(m, y, W - 2 * m, 56, 60 + i); y += 64;
    }
    linha_msg(H - 14);
    if (bk_conf >= 0 && !acao) {   /* confirmação */
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.55); cairo_fill(cr);
        double cw = W < 600 ? W - 24 : 560, ch = 250, cx = (W - cw) / 2, cy = (H - ch) / 2;
        est_cartao(cr, cx, cy, cw, ch, 0);
        icone_estado("!", cx + 40, cy + 44, 22, AMARELO);
        char dt[40], q[120]; data_do_nome(bk_nome[bk_conf], dt, sizeof dt); snprintf(q, sizeof q, _("Restaurar o backup de %s?"), dt);
        est_cor(cr, T.texto, 1); est_rotulo(cr, q, cx + 74, cy + 50, cw - 90, 17, 1, 0);
        est_cor(cr, T.texto2, 1);
        est_rotulo(cr, _("Os arquivos e ajustes do backup substituem os atuais."), cx + 22, cy + 96, cw - 44, 13.5, 0, 0);
        est_rotulo(cr, _("Apps da lista que faltarem são reinstalados pela Loja."), cx + 22, cy + 120, cw - 44, 13.5, 0, 0);
        double bw = (cw - 3 * 18) / 2, yb = cy + ch - 76;
        est_pilula(cr, cx + 18, yb, bw, 56, _("Restaurar"), T.perigo, 0, 16); zona(cx + 18, yb, bw, 56, 70);
        est_pilula(cr, cx + 36 + bw, yb, bw, 56, _("Cancelar"), T.texto2, 1, 16); zona(cx + 36 + bw, yb, bw, 56, 71);
    }
}
static void publica(void) {   /* estado para o backup-nas-teste (só com BACKUP_ESTADO) */
    if (!tu_estado_abre("BACKUP_ESTADO")) return;
    FILE *f = tu_est_f; int ox = 0, oy = 0;
    if (d) { Window filho_w; XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &filho_w); }
    fprintf(f, "tela=%s\nW=%d\nH=%d\norigem=%d %d\nestado=%s\nagenda=%s\nfoco=%d\nteclado=%d\nacao=%d\nbg=%d\nbg_tipo=%s\nbg_total=%ld\nbg_feitos=%ld\n",
            tela == T_PRINC ? "principal" : tela == T_DEST ? "destino" : "lista", W, H, ox, oy, chave_estado(), AG_ID[agenda], foco, teclado_aberto, acao,
            (int)bg_pid, bg_tipo, bg_total, bg_feitos);
    fprintf(f, "tipo_ed=%s\nnbk=%d\nbk_conf=%d\nmsg=%s\nmsg_erro=%d\ntam_pendente=%d\n", TP_ID[tipo_ed], nbk, bk_conf, msg, msg_erro, tam_pendente);
    char it[200] = ""; for (int i = 0; i < NI; i++) if (item_on[i]) { strcat(it, ITEM_ID[i]); strcat(it, " "); }
    fprintf(f, "itens=%s\n", it);
    for (int i = 0; i < NI; i++) fprintf(f, "kb_%s=%ld\n", ITEM_ID[i], item_kb[i]);
    tu_estado_fecha();
}
static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Backup no NAS"), "backup-nas");   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    if (tela == T_DEST) desenha_destino(); else if (tela == T_LISTA) desenha_lista(); else desenha_principal();
    cairo_pop_group_to_source(cr); cairo_paint(cr); flush();
    publica();
}
static void abre_destino(void) { tela = T_DEST; tipo_ed = tipo; msg[0] = 0; le_pastas_nas(); memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]); }
static void cancela(void) {
    if (!bg_pid || bg_cancelando) return;
    bg_cancelando = 1; kill(-bg_pid, SIGTERM);   /* o grupo inteiro (motor, tar, gzip); o motor grava "cancelado" */
}
static void toque(int z) {
    if (est_mt.aberto) { if (foco >= 0) est_mt_toque(z, d, win, campo_v[foco], sizeof campo_v[0]); else est_mt.aberto = 0; return; }
    if (tela == T_LISTA && bk_conf >= 0) {
        if (z == 70) { char c[120]; snprintf(c, sizeof c, "restaurar '%s'", bk_nome[bk_conf]); bk_conf = -1;
                       if (lanca_motor("restaurar", c, "app") > 0) { tela = T_PRINC; msg[0] = 0; bg_confere(); } }
        else if (z == 71) bk_conf = -1;
        return;
    }
    if (z == 50) { est_ver_senha = !est_ver_senha; return; }
    if (z == 51) { if (est_senha_do_cofre(d, win, campo_v[F_SENHA], sizeof campo_v[F_SENHA])) est_mt.tudo = 0; return; }
    if (z >= 20 && z < 20 + NF) { if (foco != z - 20) est_mt.tudo = 0; foca(z - 20); return; }
    if (z >= 10 && z < 10 + NI && !bg_pid) { item_on[z - 10] = !item_on[z - 10]; grava_itens(); msg[0] = 0; return; }
    if (z >= 5 && z < 5 + NAG && !bg_pid) { grava_agenda(z - 5); return; }
    if (z >= 40 && z < 40 + NTP) { tipo_ed = z - 40; foca(-1); msg[0] = 0; if (tipo_ed == TP_ARQ) le_pastas_nas(); return; }
    if (z >= 60 && z < 60 + NB && !acao) { bk_conf = z - 60; return; }
    if (z >= 80 && z < 80 + npn) { char h[64] = "tablet"; gethostname(h, sizeof h); h[sizeof h - 1] = 0;
        snprintf(campo_v[F_PASTA], sizeof campo_v[F_PASTA], "%s/Backups/%s", pn[z - 80], h); return; }
    switch (z) {
    case 1: if (!acao && !bg_pid) abre_destino(); break;
    case 2: if (!acao && !bg_pid) {
                int algum = 0; for (int i = 0; i < NI; i++) algum |= item_on[i];
                if (!algum) { snprintf(msg, sizeof msg, "%s", _("Marque ao menos um item em \"O que entra\".")); msg_erro = 1; break; }
                if (!destino_ok()) { abre_destino(); snprintf(msg, sizeof msg, "%s", _("Primeiro, escolha onde guardar os backups.")); msg_erro = 1; break; }
                msg[0] = 0; if (lanca_motor("enviar", "enviar", "app") > 0) bg_confere(); }
            break;
    case 3: if (!acao && !bg_pid) { tela = T_LISTA; nbk = 0; bk_conf = -1; roda(A_LISTAR, "listar"); } break;
    case 4: cancela(); break;
    case 30: { const int *cs = CAMPOS[tipo_ed]; int k = 0; while (cs[k] >= 0 && cs[k] != foco) k++;
               foca(cs[k] >= 0 && cs[k + 1] >= 0 ? cs[k + 1] : -1); break; }
    case 31: if (!acao) salva_destino(); break;
    case 32: if (!acao) { foca(-1); tela = T_PRINC; msg[0] = 0; memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]); carrega(); } break;
    default: if (foco >= 0) foca(-1);
    }
}

/* ======== agenda: "backup-nas --agenda [--uma-vez]" (serviço; instância única) ======== */
static int bateria_ok(char *por, size_t n) {   /* ≥ 30% (real) ou carregando; sem bateria = ok */
    DIR *dd = opendir("/sys/class/power_supply"); struct dirent *e; int ok = 1; por[0] = 0;
    while (dd && (e = readdir(dd))) {
        if (e->d_name[0] == '.') continue;
        char p[300], b[64]; snprintf(p, sizeof p, "/sys/class/power_supply/%s/type", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue; int eh = fgets(b, sizeof b, f) && !strncmp(b, "Battery", 7); fclose(f); if (!eh) continue;
        snprintf(p, sizeof p, "/sys/class/power_supply/%s/status", e->d_name); f = fopen(p, "r"); b[0] = 0; if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
        if (!strncmp(b, "Charging", 8) || !strncmp(b, "Full", 4)) break;
        snprintf(p, sizeof p, "/sys/class/power_supply/%s/capacity", e->d_name); f = fopen(p, "r"); int c = 100; if (f) { if (fscanf(f, "%d", &c) != 1) c = 100; fclose(f); }
        int r = est_bateria_real(c); if (r < 30) { ok = 0; snprintf(por, n, "bateria %d%%", r); }
        break;
    }
    if (dd) closedir(dd);
    if (getenv("BACKUP_BATERIA")) { int c = atoi(getenv("BACKUP_BATERIA")); ok = c >= 30; snprintf(por, n, "bateria %d%% (teste)", c); }
    return ok;
}
static int rede_ok(void) {   /* vigia-wifi: só com "conectado"; sem o arquivo (PC) = segue */
    if (getenv("BACKUP_TESTE_DIR")) return 1;
    char e[24]; FILE *f = fopen("/tmp/wifi-estado", "r"); if (!f) return 1; fclose(f);
    est_wifi("estado", e, sizeof e); return !strcmp(e, "conectado");
}
/* decide: 1 = fazer agora; 0 = esperar (motivo em por) */
static int vence(char *por, size_t n) {
    carrega();
    if (agenda == AG_DESL) { snprintf(por, n, "agenda desligada"); return -1; }
    if (!destino_ok()) { snprintf(por, n, "destino não configurado"); return 0; }
    time_t ag = time(NULL); long iv = agenda == AG_DIA ? 86400 - 3600 : 7 * 86400 - 3600;
    if (ult_quando && ag - ult_quando < iv) { snprintf(por, n, "em dia (último há %ld min)", (long)(ag - ult_quando) / 60); return 0; }
    if (est_res[0] && strcmp(est_res, "ok") && est_quando > ult_quando && ag - est_quando < 3 * 3600) { snprintf(por, n, "última tentativa %s há %ld min: espera 3 h", est_res, (long)(ag - est_quando) / 60); return 0; }
    char pf[300]; snprintf(pf, sizeof pf, "%s/backup-nas.pid", RUN); FILE *f = fopen(pf, "r"); int p = 0;
    if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); }
    if (p > 0 && vivo(p)) { snprintf(por, n, "backup em andamento"); return 0; }
    if (!rede_ok()) { snprintf(por, n, "sem Wi-Fi"); return 0; }
    if (!bateria_ok(por, n)) return 0;
    snprintf(por, n, "vencido"); return 1;
}
static int agenda_main(int uma_vez) {
    if (access(caminho(SD, "."), F_OK)) return 0;
    char lk[300]; snprintf(lk, sizeof lk, "%s/backup-nas-agenda.lock", RUN);
    if (!uma_vez) {   /* serviço: vai para o fundo, sem herdar fds (regra do docs/30: nada segura a trava do teste) */
        pid_t p = fork(); if (p < 0) return 1; if (p > 0) return 0;
        setsid(); int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); }
        for (int k = 3; k < 1024; k++) if (k != nul) close(k);
        if (nul > 2) close(nul);
    }
    int fd = open(lk, O_RDWR | O_CREAT | O_CLOEXEC, 0644); if (fd < 0) return 1;
    if (flock(fd, LOCK_EX | LOCK_NB)) return 0;   /* já roda */
    char pidl[32]; int pl = snprintf(pidl, sizeof pidl, "%d\n", (int)getpid()); if (ftruncate(fd, 0) == 0 && write(fd, pidl, pl) < 0) {}
    signal(SIGCHLD, SIG_DFL);
    long espera1 = getenv("BACKUP_AGENDA_ESPERA") ? atol(getenv("BACKUP_AGENDA_ESPERA")) : 300, passo = getenv("BACKUP_AGENDA_PASSO") ? atol(getenv("BACKUP_AGENDA_PASSO")) : 900;
    if (!uma_vez) sleep(espera1);
    for (;;) {
        if (access(MOTOR[0] == '/' ? MOTOR : "/usr/bin/backup-nas-motor", X_OK) && !getenv("BACKUP_MOTOR")) return 0;   /* app removido */
        char por[160]; int v = vence(por, sizeof por);
        time_t ag = time(NULL); char hh[32]; strftime(hh, sizeof hh, "%d/%m %H:%M", localtime(&ag));
        if (uma_vez) printf("%s agenda=%s: %s\n", hh, AG_ID[agenda], por);
        if (v < 0) return 0;   /* desligada: o serviço sai */
        if (v > 0) {
            pid_t p = lanca_motor("enviar", "enviar", "agenda");
            while (p > 0 && vivo(p)) sleep(uma_vez ? 1 : 10);
            if (uma_vez) { carrega(); printf("resultado=%s\n", est_res); }
        }
        if (uma_vez) return 0;
        sleep(passo);
    }
}

int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (docs/36 §18): est_texto/est_botao/est_pilula com limite → curta, piso 0,85×, "…" */
    if (getenv("BACKUP_MOTOR")) MOTOR = getenv("BACKUP_MOTOR");
    if (getenv("BACKUP_SD")) snprintf(SD, sizeof SD, "%s", getenv("BACKUP_SD"));
    if (getenv("BACKUP_TMP")) snprintf(RUN, sizeof RUN, "%s", getenv("BACKUP_TMP"));
    if (argc > 1 && !strcmp(argv[1], "--agenda")) { idioma_inicia("backup-nas"); return agenda_main(argc > 2 && !strcmp(argv[2], "--uma-vez")); }
    const char *png = getenv("BACKUP_PNG");   /* prévia no PC */
    if (png) {
        tema_carrega(); idioma_inicia("backup-nas");
        W = getenv("BACKUP_W") ? atoi(getenv("BACKUP_W")) : 800; H = getenv("BACKUP_H") ? atoi(getenv("BACKUP_H")) : 451;
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        int t = getenv("BACKUP_TELA") ? atoi(getenv("BACKUP_TELA")) : 0;
        tipo = TP_SMB; snprintf(campo_v[F_SERV], 200, "nas.local"); snprintf(campo_v[F_PASTA], 200, "Dados/Backups/meu-tablet");
        snprintf(campo_v[F_USU], 200, "brisa"); tem_senha = 1; snprintf(pastas_nas, sizeof pastas_nas, "Dados, Fotos"); npn = 2; snprintf(pn[0], 40, "Dados"); snprintf(pn[1], 40, "Fotos");
        for (int i = 0; i < NI; i++) { item_on[i] = i < 4 || i == 8; item_kb[i] = (long[]){24, 2, 18, 51200, 840000, 3200000, 0, 120000, 4100}[i]; }
        item_n[2] = 23; agenda = AG_DIA;
        ult_quando = time(NULL) - 5 * 3600; snprintf(ult_data, sizeof ult_data, "22/12/2026 14:57"); ult_bytes = 13002342;
        if (t == 1) { tela = T_DEST; tipo_ed = TP_SMB; }
        if (t == 2) { tela = T_LISTA; nbk = 3; snprintf(bk_nome[0], 40, "backup-20261222-1457.tar.gz"); bk_tam[0] = 13002342;
                      snprintf(bk_nome[1], 40, "backup-20261215-0930.tar.gz"); bk_tam[1] = 11800000; snprintf(bk_nome[2], 40, "backup-20261208-1712.tar.gz"); bk_tam[2] = 812000;
                      if (getenv("BACKUP_CONF_PNG")) bk_conf = 1; }
        if (t == 3) { bg_pid = 1; snprintf(bg_tipo, sizeof bg_tipo, "enviar"); bg_total = 1840; bg_feitos = 702; snprintf(bg_linha, sizeof bg_linha, "Compactando e enviando...");
                      snprintf(bg_arq, sizeof bg_arq, "root/Documentos/Relatórios/2026/dezembro.pdf"); }
        if (t == 4) { snprintf(est_res, sizeof est_res, "falha"); est_quando = time(NULL) - 600; snprintf(est_msg, sizeof est_msg, "NAS inacessível (rede ou firewall: porta 445 liberada?)"); }
        if (t == 5) { ult_quando = 0; agenda = AG_DESL; tipo = TP_ARQ; campo_v[F_PASTA][0] = 0; for (int i = 0; i < NI; i++) item_kb[i] = -1; tam_pendente = 1; }
        desenha(); cairo_surface_write_to_png(sup, png); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    if (est_ja_aberto(d, "backup-nas")) return 0;
    idioma_inicia("backup-nas");
    signal(SIGPIPE, SIG_IGN);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Backup no NAS"), "backup-nas");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega(); bg_confere(); pede_tamanhos(0);
    if (agenda != AG_DESL) inicia_agenda();
    if (getenv("EST_CHAVE_ESTADO")) { abre_destino(); tipo_ed = TP_SMB; }   /* teste da chave (chave-teste): direto no campo de senha */
    int alvo = -1; XEvent e;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
            if (fd_filho >= 0) { FD_SET(fd_filho, &fs); if (fd_filho > mx) mx = fd_filho; }
            /* em andamento: 0,4 s (progresso); medindo os tamanhos: 1 s; parado: 5 s (só confere o PID da agenda, sem processo) */
            struct timeval tv = {bg_pid ? 0 : tam_pendente ? 1 : 5, bg_pid ? 400000 : 0};
            int r = select(mx + 1, &fs, NULL, NULL, &tv);
            if (fd_filho >= 0 && r > 0 && FD_ISSET(fd_filho, &fs)) { le_filho(); desenha(); }
            if (r == 0) {
                int mudou = bg_confere();
                if (tam_pendente && le_tamanhos()) mudou = 1;
                static time_t ult_min; time_t ag = time(NULL); if (ag / 60 != ult_min) { ult_min = ag / 60; mudou = 1; }   /* "há X min" */
                if (mudou || bg_pid) desenha();
            }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == ConfigureNotify) publica();   /* moveu: origem nova para o teste */
        else if (e.type == KeyPress) {
            char b[16] = ""; KeySym k; int n = est_lookup(&e.xkey, b, sizeof b - 1, &k);
            if (k == XK_Escape) { if (foco >= 0) foca(-1); else if (tela == T_LISTA && bk_conf >= 0) bk_conf = -1; else if (tela != T_PRINC) toque(32); }
            else if (foco >= 0) {
                char *v = campo_v[foco]; size_t l = strlen(v);
                if (est_tecla_colar(&e.xkey)) est_mt_cola(d, win, v, sizeof campo_v[0]);
                else if (k == XK_BackSpace && est_mt_substitui(v)) { }
                else if (k == XK_BackSpace) { while (l && (v[l - 1] & 0xC0) == 0x80) v[--l] = 0; if (l) v[--l] = 0; }
                else if (k == XK_Return || k == XK_KP_Enter || k == XK_Tab) toque(30);
                else if (n > 0 && (unsigned char)b[0] >= 32 && l + n < sizeof campo_v[0] - 1) { if (est_mt_substitui(v)) l = strlen(v); memcpy(v + l, b, n); v[l + n] = 0; }
            }
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar num campo: Copiar/Colar/Selecionar tudo */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (!est_mt.aberto && z >= 20 && z < 20 + NF) { if (foco != z - 20) { est_mt.tudo = 0; foca(z - 20); desenha(); }
                est_mt_abre(e.xbutton.x, e.xbutton.y, foco == F_SENHA); desenha(); alvo = -2; }
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            if (est_mt_aperta(e.xbutton.x, e.xbutton.y)) { alvo = -2; continue; }   /* arrastou uma alça da seleção */
            alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d);
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo == -2) { alvo = -1; continue; }
            if (z == alvo || (est_mt.aberto && alvo != z)) toque(z);
            desenha();
        }
    }
    memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]);
    if (foco >= 0) teclado("esconder");
    /* backup em andamento: continua sozinho (destacado); a próxima abertura mostra o progresso */
    return 0;
}
