/*
 * compartilhar — Brisa Compartilhar (C4 do docs/28, 21/12/2026): celular ↔ tablet sem cabo, pelo navegador.
 *   App: Ligar/Desligar; ligado mostra o endereço (http://<ip>:8080), um CÓDIGO de 6 dígitos e um QR code que já leva
 *   o código (o celular abre a página e entra sem digitar). Lista o que chegou e abre a pasta /root/Compartilhado.
 *   Servidor ("compartilhar --servidor"): HTTP mínimo em C, um processo filho por conexão; página para o celular
 *   enviar (vários arquivos de uma vez) e baixar os arquivos da pasta.
 * Segurança: só aceita endereços de rede local (10/8, 172.16/12, 192.168/16, 169.254/16, 127/8); sem o código
 * nada é listado nem baixado; 5 códigos errados → bloqueio de 60 s; nomes de arquivo limpos (sem pasta, sem "."
 * no começo); arquivo chega como .parte e só é renomeado no fim; reserva de 100 MB de espaço livre.
 * O código e o segredo da sessão ficam só na memória do servidor e em /tmp/compartilhar/estado (RAM, 0600).
 * Desliga sozinho depois de 15 min sem nenhum acesso (nem com envio em andamento) e com o botão Desligar.
 * Leveza: o app dorme no select (inotify na pasta de estado: acorda quando o servidor muda algo); o servidor dorme
 * no poll do socket com prazo = fim da ociosidade. Fechar o app não desliga o compartilhamento.
 * Variáveis (teste): COMPARTILHAR_DIR, COMPARTILHAR_PORTA, COMPARTILHAR_TEMPO (s), COMPARTILHAR_BLOQUEIO (s),
 * COMPARTILHAR_RUN (pasta de estado), COMPARTILHAR_IP (no lugar do IP do Wi-Fi), COMPARTILHAR_ESTADO (estado do app).
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <qrencode.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <sys/inotify.h>
#include <sys/select.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

static char DIRC[400], RUN[300], EST[340], EVT[340];
static int PORTA = 8080, TEMPO = 900, BLOQ = 60;
static void config(void) {
    const char *e;
    snprintf(DIRC, sizeof DIRC, "%s", (e = getenv("COMPARTILHAR_DIR")) && *e ? e : "/root/Compartilhado");
    snprintf(RUN, sizeof RUN, "%s", (e = getenv("COMPARTILHAR_RUN")) && *e ? e : "/tmp/compartilhar");
    if ((e = getenv("COMPARTILHAR_PORTA")) && atoi(e) > 0) PORTA = atoi(e);
    if ((e = getenv("COMPARTILHAR_TEMPO")) && atoi(e) > 0) TEMPO = atoi(e);
    if ((e = getenv("COMPARTILHAR_BLOQUEIO")) && atoi(e) > 0) BLOQ = atoi(e);
    snprintf(EST, sizeof EST, "%s/estado", RUN); snprintf(EVT, sizeof EVT, "%s/eventos", RUN);
}

/* =================================================================== servidor */
static char codigo[8], segredo[40];
static volatile sig_atomic_t srv_sair;
static long ultimo_acesso;
static long agora_s(void) { return (long)time(NULL); }
static void srv_estado(const char *fim) {
    char tmp[360]; snprintf(tmp, sizeof tmp, "%s.novo", EST);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (fd < 0) return;
    FILE *f = fdopen(fd, "w");
    if (fim) fprintf(f, "parado=%s\n", fim);
    else fprintf(f, "pid=%d\nporta=%d\ncodigo=%s\nultimo=%ld\ntempo=%d\n", (int)getpid(), PORTA, codigo, ultimo_acesso, TEMPO);
    fclose(f); rename(tmp, EST);
}
static void evento(const char *tipo, const char *nome, long long bytes) {
    int fd = open(EVT, O_WRONLY | O_CREAT | O_APPEND, 0600); if (fd < 0) return;
    char l[700]; int n = snprintf(l, sizeof l, "%ld\t%s\t%lld\t%s\n", agora_s(), tipo, bytes, nome);
    if (write(fd, l, n) < 0) {} close(fd);
}
static int ip_local(struct sockaddr_in *a) {
    uint32_t ip = ntohl(a->sin_addr.s_addr);
    return (ip >> 24) == 10 || (ip >> 24) == 127 || (ip >> 20) == (172 << 4 | 1) || (ip >> 16) == (192 << 8 | 168) || (ip >> 16) == (169 << 8 | 254);
}
/* ---- conexão (no processo filho) ---- */
static int cli;
static char req[16384]; static int nreq, ini_corpo;
static int envia(const void *b, size_t n) { const char *p = b; while (n) { ssize_t r = write(cli, p, n); if (r <= 0) { if (r < 0 && errno == EINTR) continue; return -1; } p += r; n -= r; } return 0; }
static void envia_txt(const char *s) { envia(s, strlen(s)); }
static const char *cab(const char *nome) {   /* valor do cabeçalho (até o fim da linha), em buffer próprio */
    static char v[4][1024]; static int k; char *o = v[k++ & 3]; o[0] = 0;
    size_t n = strlen(nome);
    for (const char *l = strstr(req, "\r\n"); l && l < req + ini_corpo; l = strstr(l + 2, "\r\n")) {
        const char *s = l + 2;
        if (!strncasecmp(s, nome, n) && s[n] == ':') { s += n + 1; while (*s == ' ') s++; size_t m = strcspn(s, "\r\n"); if (m > 1023) m = 1023; memcpy(o, s, m); o[m] = 0; break; }
    }
    return o;
}
static void url_decodifica(const char *s, char *o, size_t n) {
    size_t j = 0;
    for (; *s && j + 1 < n; s++) {
        if (*s == '%' && isxdigit((unsigned char)s[1]) && isxdigit((unsigned char)s[2])) { unsigned v; sscanf(s + 1, "%2x", &v); o[j++] = (char)v; s += 2; }
        else if (*s == '+') o[j++] = ' ';
        else o[j++] = *s;
    }
    o[j] = 0;
}
static void url_codifica(const char *s, char *o, size_t n) {
    size_t j = 0;
    for (; *s && j + 4 < n; s++) {
        unsigned char c = *s;
        if (isalnum(c) || strchr("-_.~", c)) o[j++] = c; else j += snprintf(o + j, n - j, "%%%02X", c);
    }
    o[j] = 0;
}
static void html_esc(const char *s, char *o, size_t n) {
    size_t j = 0;
    for (; *s && j + 7 < n; s++) {
        switch (*s) { case '<': j += snprintf(o + j, n - j, "&lt;"); break; case '>': j += snprintf(o + j, n - j, "&gt;"); break;
        case '&': j += snprintf(o + j, n - j, "&amp;"); break; case '"': j += snprintf(o + j, n - j, "&quot;"); break; default: o[j++] = *s; }
    }
    o[j] = 0;
}
/* nome de arquivo seguro: só o último pedaço, sem controle, sem "." no começo */
static void limpa_nome(const char *s, char *o, size_t n) {
    const char *b = s; for (const char *p = s; *p; p++) if (*p == '/' || *p == '\\') b = p + 1;
    size_t j = 0;
    for (; *b && j + 1 < n; b++) { unsigned char c = *b; if (c < 32 || c == 127 || c == '"' || c == ':' || c == '*' || c == '?' || c == '<' || c == '>' || c == '|') c = '_'; o[j++] = c; }
    o[j] = 0;
    while (o[0] == '.' || o[0] == ' ') memmove(o, o + 1, strlen(o));
    if (!o[0]) snprintf(o, n, "arquivo");
}
static void nome_livre(const char *nome, char *o, size_t n) {
    snprintf(o, n, "%s/%s", DIRC, nome);
    if (access(o, F_OK)) return;
    const char *pt = strrchr(nome, '.'); int base = pt && pt != nome ? (int)(pt - nome) : (int)strlen(nome);
    for (int k = 2; k < 1000; k++) { snprintf(o, n, "%s/%.*s (%d)%s", DIRC, base, nome, k, pt && pt != nome ? pt : ""); if (access(o, F_OK)) return; }
}
static int autenticado(void) {
    const char *c = cab("Cookie"); char quer[64]; snprintf(quer, sizeof quer, "brisa=%s", segredo);
    const char *p = strstr(c, quer); return p && (p[strlen(quer)] == 0 || p[strlen(quer)] == ';');
}
static const char *CSS =
    "<meta name=viewport content='width=device-width,initial-scale=1'><meta charset=utf-8>"
    "<style>body{font-family:sans-serif;margin:0;background:#e1edf7;color:#1d3550}header{background:#1f3b57;color:#fff;padding:14px 16px;font-size:20px;font-weight:bold}"
    "main{padding:12px;max-width:640px;margin:auto}.c{background:#fff;border-radius:14px;padding:14px;margin:12px 0;box-shadow:0 2px 4px #0002}"
    "input[type=submit],button,.b{background:#2d6cdf;color:#fff;border:0;border-radius:24px;padding:14px 22px;font-size:18px;text-decoration:none;display:inline-block}"
    "input[type=text],input[type=number]{font-size:28px;letter-spacing:6px;width:9em;padding:8px;border-radius:10px;border:2px solid #9fb3c8;text-align:center}"
    "input[type=file]{font-size:16px;margin:10px 0;width:100%}a.f{display:flex;justify-content:space-between;padding:14px 4px;border-bottom:1px solid #d5e2ef;color:#1d3550;text-decoration:none}"
    "a.f span{color:#4a6178;font-size:14px;margin-left:8px;white-space:nowrap}.e{color:#c0504d;font-weight:bold}.ok{color:#2e9e5b;font-weight:bold}</style>";
static void resposta(int cod, const char *tipo, const char *extra, const char *corpo) {
    char h[1024]; int n = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-store\r\n%s\r\n",
                                   cod, cod == 200 ? "OK" : cod == 303 ? "See Other" : cod == 403 ? "Forbidden" : cod == 404 ? "Not Found" : cod == 413 ? "Too Large" : cod == 429 ? "Too Many" : "Erro",
                                   tipo, corpo ? strlen(corpo) : 0, extra ? extra : "");
    envia(h, n); if (corpo) envia_txt(corpo);
}
static void vai_para(const char *onde, const char *extra) {
    char h[600]; snprintf(h, sizeof h, "Location: %s\r\n%s", onde, extra ? extra : ""); resposta(303, "text/html", h, "");
}
static void pagina_entrar(const char *erro) {
    char b[4096];
    snprintf(b, sizeof b, "<!doctype html><title>Brisa</title>%s<header>%s</header><main><div class=c><p>%s</p>%s"
             "<form method=post action=/entrar><input type=text name=c inputmode=numeric autocomplete=off maxlength=6 autofocus> "
             "<input type=submit value='%s'></form></div></main>", CSS, _("Brisa Compartilhar"), _("Digite o código de 6 dígitos que aparece na tela do tablet."),
             erro ? erro : "", _("Entrar"));
    resposta(erro ? 403 : 200, "text/html; charset=utf-8", NULL, b);
}
typedef struct { char nome[256]; long long tam; time_t mt; } Arq;
static int cmp_arq(const void *a, const void *b) { const Arq *x = a, *y = b; return x->mt < y->mt ? 1 : x->mt > y->mt ? -1 : strcmp(x->nome, y->nome); }
static void tamanho_h(long long v, char *o, size_t n) {
    if (v < 1024) snprintf(o, n, "%lld B", v); else if (v < 1048576) snprintf(o, n, "%.0f KB", v / 1024.0);
    else if (v < 1073741824LL) snprintf(o, n, "%.1f MB", v / 1048576.0); else snprintf(o, n, "%.2f GB", v / 1073741824.0);
}
static void pagina_principal(const char *msg) {
    Arq *v = NULL; int nv = 0, cap = 0; DIR *dd = opendir(DIRC); struct dirent *e;
    while (dd && (e = readdir(dd))) {
        if (e->d_name[0] == '.') continue;
        char p[700]; snprintf(p, sizeof p, "%s/%s", DIRC, e->d_name); struct stat st;
        if (stat(p, &st) || !S_ISREG(st.st_mode)) continue;
        if (nv == cap) { cap = cap ? cap * 2 : 32; v = realloc(v, cap * sizeof *v); }
        snprintf(v[nv].nome, sizeof v[nv].nome, "%s", e->d_name); v[nv].tam = st.st_size; v[nv].mt = st.st_mtime; nv++;
    }
    if (dd) closedir(dd);
    qsort(v, nv, sizeof *v, cmp_arq);
    size_t cap_b = 8192 + nv * 1200; char *b = malloc(cap_b); size_t n = 0;
    n += snprintf(b + n, cap_b - n, "<!doctype html><title>Brisa</title>%s<header>%s</header><main>%s"
                  "<div class=c><form method=post action=/enviar enctype=multipart/form-data><b>%s</b><br>"
                  "<input type=file name=f multiple><br><input type=submit value='%s'></form></div><div class=c><b>%s</b>",
                  CSS, _("Brisa Compartilhar"), msg ? msg : "", _("Mandar para o tablet"), _("Enviar"), _("Baixar do tablet"));
    if (!nv) n += snprintf(b + n, cap_b - n, "<p>%s</p>", _("A pasta Compartilhado está vazia."));
    for (int i = 0; i < nv; i++) {
        char u[800], h[800], t[32]; url_codifica(v[i].nome, u, sizeof u); html_esc(v[i].nome, h, sizeof h); tamanho_h(v[i].tam, t, sizeof t);
        n += snprintf(b + n, cap_b - n, "<a class=f href='/baixar/%s'>%s<span>%s</span></a>", u, h, t);
    }
    n += snprintf(b + n, cap_b - n, "</div></main>");
    resposta(200, "text/html; charset=utf-8", NULL, b);
    free(b); free(v);
}
/* bloqueio por códigos errados: arquivo RUN/falhas com um "x" por erro; RUN/bloqueio com o fim */
static long bloqueado_ate(void) { char p[360]; snprintf(p, sizeof p, "%s/bloqueio", RUN); FILE *f = fopen(p, "r"); long v = 0; if (f) { if (fscanf(f, "%ld", &v) != 1) v = 0; fclose(f); } return v; }
static void conta_falha(void) {
    char p[360], q[360]; snprintf(p, sizeof p, "%s/falhas", RUN); snprintf(q, sizeof q, "%s/bloqueio", RUN);
    int fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0600); if (fd >= 0) { if (write(fd, "x", 1) < 0) {} close(fd); }
    struct stat st; if (!stat(p, &st) && st.st_size >= 5) {
        FILE *f = fopen(q, "w"); if (f) { fprintf(f, "%ld\n", agora_s() + BLOQ); fclose(f); } unlink(p);
    }
}
static int confere_codigo(const char *c) {
    if (bloqueado_ate() > agora_s()) return -1;
    if (strlen(c) == 6 && !strcmp(c, codigo)) { char p[360]; snprintf(p, sizeof p, "%s/falhas", RUN); unlink(p); return 1; }
    conta_falha(); return 0;
}
static void entra(const char *c) {
    int r = confere_codigo(c);
    if (r == 1) { char ck[200]; snprintf(ck, sizeof ck, "Set-Cookie: brisa=%s; Path=/; HttpOnly; SameSite=Strict\r\n", segredo); vai_para("/", ck); evento("entrou", "", 0); }
    else if (r < 0) { char e[200]; snprintf(e, sizeof e, "<p class=e>%s</p>", _("Muitos códigos errados. Espere um minuto.")); pagina_entrar(e); }
    else { char e[200]; snprintf(e, sizeof e, "<p class=e>%s</p>", _("Código errado.")); pagina_entrar(e); }
}
/* ---- leitura do corpo ---- */
static char cb[65536]; static int ncb; static long long resta;
static int enche(void) {   /* lê mais do corpo para cb; 0 = acabou */
    if (resta <= 0 || ncb >= (int)sizeof cb) return 0;
    long long quer = (long long)sizeof cb - ncb; if (quer > resta) quer = resta;
    ssize_t r = read(cli, cb + ncb, quer); if (r <= 0) return 0;
    ncb += r; resta -= r; return 1;
}
static void consome(int k) { memmove(cb, cb + k, ncb - k); ncb -= k; }
static void *acha(const void *h, size_t nh, const void *a, size_t na) { return na <= nh ? memmem(h, nh, a, na) : NULL; }
static void recebe(void) {
    const char *ct = cab("Content-Type"); const char *bd = strstr(ct, "boundary=");
    resta = atoll(cab("Content-Length"));
    if (!bd || resta <= 0) { resposta(400, "text/plain", NULL, "sem multipart\n"); return; }
    char delim[300]; bd += 9; if (*bd == '"') bd++;
    snprintf(delim, sizeof delim, "\r\n--%.*s", (int)strcspn(bd, "\";\r\n"), bd);
    int dl = (int)strlen(delim);
    struct statvfs sv; if (!statvfs(DIRC, &sv) && (long long)sv.f_bavail * sv.f_frsize < resta + 100LL * 1048576) {
        char m[2048]; snprintf(m, sizeof m, "<!doctype html><title>Brisa</title>%s<main><div class=c><p class=e>%s</p><a class=b href=/>OK</a></div></main>", CSS, _("Não há espaço livre no tablet para esse envio."));
        resposta(413, "text/html; charset=utf-8", NULL, m); return;
    }
    /* o corpo começa com "--boundary": tratamos como se viesse depois de um \r\n */
    ncb = nreq - ini_corpo; if (ncb > (int)sizeof cb - 2) ncb = sizeof cb - 2;
    memmove(cb + 2, req + ini_corpo, ncb); cb[0] = '\r'; cb[1] = '\n'; ncb += 2;
    int ok = 0, falhou = 0;
    for (;;) {
        /* procura o delimitador */
        char *p;
        while (!(p = acha(cb, ncb, delim, dl))) { if (!enche()) { falhou = 1; break; } }
        if (falhou) break;
        consome((int)(p - cb) + dl);
        while (ncb < 2 && enche()) ;
        if (ncb >= 2 && cb[0] == '-' && cb[1] == '-') break;   /* fim */
        /* cabeçalhos da parte */
        char *fimh;
        while (!(fimh = acha(cb, ncb, "\r\n\r\n", 4))) { if (!enche()) { falhou = 1; break; } }
        if (falhou) break;
        *fimh = 0;
        char nome[300] = ""; const char *fn = strstr(cb, "filename=\"");
        if (fn) { fn += 10; const char *f2 = strchr(fn, '"'); if (f2) snprintf(nome, sizeof nome, "%.*s", (int)(f2 - fn), fn); }
        consome((int)(fimh - cb) + 4);
        if (!fn || !nome[0]) continue;   /* campo sem arquivo (ou "nenhum arquivo"): pula até o próximo delimitador */
        char limpo[300], dest[800], parte[820]; limpa_nome(nome, limpo, sizeof limpo);
        tu_mkdir_p(DIRC); nome_livre(limpo, dest, sizeof dest);
        const char *bn = strrchr(dest, '/') + 1;
        snprintf(parte, sizeof parte, "%s/.%s.parte", DIRC, bn);
        int fd = open(parte, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd < 0) { falhou = 1; break; }
        long long tot = 0;
        for (;;) {
            char *q = acha(cb, ncb, delim, dl);
            int k = q ? (int)(q - cb) : ncb - dl + 1;
            if (k > 0) { if (write(fd, cb, k) != k) { falhou = 1; break; } tot += k; consome(k); }
            if (q) break;
            if (!enche()) { falhou = 1; break; }
        }
        close(fd);
        if (falhou) { unlink(parte); break; }
        rename(parte, dest); ok++; evento("recebido", bn, tot);
    }
    if (falhou && !ok) { resposta(400, "text/plain", NULL, "envio interrompido\n"); return; }
    char onde[64]; snprintf(onde, sizeof onde, "/?ok=%d", ok); vai_para(onde, NULL);
}
static void baixa(const char *caminho) {
    char nome[600]; url_decodifica(caminho, nome, sizeof nome);
    if (!nome[0] || strchr(nome, '/') || nome[0] == '.') { resposta(404, "text/plain", NULL, "não encontrado\n"); return; }
    char p[1100]; snprintf(p, sizeof p, "%s/%s", DIRC, nome);
    int fd = open(p, O_RDONLY); struct stat st;
    if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode)) { if (fd >= 0) close(fd); resposta(404, "text/plain", NULL, "não encontrado\n"); return; }
    char u[1800], h[2400]; url_codifica(nome, u, sizeof u);
    int n = snprintf(h, sizeof h, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %lld\r\n"
                     "Content-Disposition: attachment; filename*=UTF-8''%s\r\nConnection: close\r\n\r\n", (long long)st.st_size, u);
    envia(h, n);
    off_t off = 0; long long falta = st.st_size;
    while (falta > 0) { ssize_t r = sendfile(cli, fd, &off, falta > 1048576 ? 1048576 : falta); if (r <= 0) break; falta -= r; }
    close(fd);
    if (!falta) evento("baixado", nome, st.st_size);
}
static void atende_cliente(void) {
    nreq = 0; ini_corpo = -1;
    while (nreq < (int)sizeof req - 1) {
        ssize_t r = read(cli, req + nreq, sizeof req - 1 - nreq); if (r <= 0) return;
        nreq += r; req[nreq] = 0;
        char *f = strstr(req, "\r\n\r\n"); if (f) { ini_corpo = (int)(f - req) + 4; break; }
    }
    if (ini_corpo < 0) return;
    char met[8], url[2048]; if (sscanf(req, "%7s %2047s", met, url) != 2) return;
    char *qs = strchr(url, '?'); if (qs) *qs++ = 0;
    if (!strcmp(met, "GET") && !strcmp(url, "/")) {
        if (qs && !strncmp(qs, "c=", 2)) { char c[16]; snprintf(c, sizeof c, "%.6s", qs + 2); entra(c); return; }
        if (!autenticado()) { pagina_entrar(NULL); return; }
        char m[400] = "";
        if (qs && !strncmp(qs, "ok=", 3)) {
            int k = atoi(qs + 3); char t[200]; snprintf(t, sizeof t, _n("%d arquivo recebido pelo tablet.", "%d arquivos recebidos pelo tablet.", k), k);
            snprintf(m, sizeof m, "<div class=c><p class=ok>%s</p></div>", k ? t : _("Nenhum arquivo escolhido."));
        }
        pagina_principal(m); return;
    }
    if (!strcmp(met, "POST") && !strcmp(url, "/entrar")) {
        int cl = atoi(cab("Content-Length")); if (cl > 256) cl = 256;
        while (nreq - ini_corpo < cl && nreq < (int)sizeof req - 1) { ssize_t r = read(cli, req + nreq, sizeof req - 1 - nreq); if (r <= 0) break; nreq += r; req[nreq] = 0; }
        const char *c = strstr(req + ini_corpo, "c="); char cod[16] = ""; if (c) snprintf(cod, sizeof cod, "%.6s", c + 2);
        entra(cod); return;
    }
    if (!autenticado()) { resposta(403, "text/plain; charset=utf-8", NULL, "código necessário\n"); return; }
    if (!strcmp(met, "POST") && !strcmp(url, "/enviar")) { recebe(); return; }
    if (!strcmp(met, "GET") && !strncmp(url, "/baixar/", 8)) { baixa(url + 8); return; }
    resposta(404, "text/plain", NULL, "não encontrado\n");
}
static void srv_sinal(int s) { (void)s; srv_sair = 1; }
static int servidor(void) {
    for (int fd = 3; fd < 256; fd++) close(fd);   /* nada herdado do app (conexão do X, travas) */
    tu_mkdir_p(RUN); chmod(RUN, 0700);
    { FILE *f = fopen(EST, "r"); char l[64]; int pid = 0; while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "pid=", 4)) pid = atoi(l + 4);
      if (f) fclose(f);
      if (pid > 0 && pid != getpid() && !kill(pid, 0)) { fprintf(stderr, "compartilhar: já ligado (pid %d)\n", pid); return 0; } }
    unsigned char r[24]; int fr = open("/dev/urandom", O_RDONLY);
    if (fr < 0 || read(fr, r, sizeof r) != (ssize_t)sizeof r) { fprintf(stderr, "compartilhar: sem /dev/urandom\n"); return 1; }
    close(fr);
    unsigned v = ((unsigned)r[0] << 24 | (unsigned)r[1] << 16 | (unsigned)r[2] << 8 | r[3]) % 1000000u; snprintf(codigo, sizeof codigo, "%06u", v);
    for (int i = 0; i < 16; i++) snprintf(segredo + 2 * i, 3, "%02x", r[4 + i]);
    memset(r, 0, sizeof r);
    char p[360]; snprintf(p, sizeof p, "%s/falhas", RUN); unlink(p); snprintf(p, sizeof p, "%s/bloqueio", RUN); unlink(p);
    unlink(EVT);
    int s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0); int um = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &um, sizeof um);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(PORTA); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 8)) {
        char m[64]; snprintf(m, sizeof m, "porta %d ocupada", PORTA); srv_estado(m); fprintf(stderr, "compartilhar: %s\n", m); return 1;
    }
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = srv_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    signal(SIGPIPE, SIG_IGN);
    ultimo_acesso = agora_s(); srv_estado(NULL);
    int filhos = 0; const char *motivo = "desligado";
    while (!srv_sair) {
        while (waitpid(-1, NULL, WNOHANG) > 0) filhos--;
        if (filhos < 0) filhos = 0;
        long falta = ultimo_acesso + TEMPO - agora_s();
        if (falta <= 0 && !filhos) { motivo = "ocioso"; break; }
        int prazo = filhos ? 1000 : (int)(falta > 3600 ? 3600000 : falta * 1000);
        struct pollfd pf = {s, POLLIN, 0};
        int n = poll(&pf, 1, prazo);
        if (n <= 0) continue;
        struct sockaddr_in pa; socklen_t pl = sizeof pa;
        int c = accept4(s, (struct sockaddr *)&pa, &pl, SOCK_CLOEXEC); if (c < 0) continue;
        if (!ip_local(&pa)) { close(c); continue; }   /* só rede local */
        ultimo_acesso = agora_s(); srv_estado(NULL);
        pid_t f = fork();
        if (f == 0) {
            close(s); cli = c;
            struct timeval tv = {30, 0}; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
            atende_cliente(); shutdown(c, SHUT_WR);
            { char lixo[512]; struct timeval t2 = {1, 0}; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &t2, sizeof t2); while (read(c, lixo, sizeof lixo) > 0) ; }
            close(c); _exit(0);
        }
        if (f > 0) filhos++;
        close(c);
    }
    close(s);
    memset(codigo, 0, sizeof codigo); memset(segredo, 0, sizeof segredo);
    srv_estado(motivo);
    return 0;
}

/* =================================================================== app */
static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static volatile sig_atomic_t sair;
enum { Z_LIGAR = 1, Z_DESLIGAR, Z_PASTA, Z_QR, Z_AMPLO };
static int ligado, srv_pid, porta, amplo; static char cod[8], ip[64], parado[64]; static long ultimo; static int tempo_srv;
typedef struct { char nome[200]; long long tam; long t; int tipo; } Ev;
static Ev evs[8]; static int nev, n_receb, n_baix;
static QRcode *q; static char q_txt[200];
static double qx, qy, qs;

static void le_estado(void) {
    ligado = 0; srv_pid = 0; cod[0] = 0; parado[0] = 0; ultimo = 0;
    FILE *f = fopen(EST, "r"); char l[200];
    while (f && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\n")] = 0;
        if (!strncmp(l, "pid=", 4)) srv_pid = atoi(l + 4);
        else if (!strncmp(l, "porta=", 6)) porta = atoi(l + 6);
        else if (!strncmp(l, "codigo=", 7)) snprintf(cod, sizeof cod, "%s", l + 7);
        else if (!strncmp(l, "ultimo=", 7)) ultimo = atol(l + 7);
        else if (!strncmp(l, "tempo=", 6)) tempo_srv = atoi(l + 6);
        else if (!strncmp(l, "parado=", 7)) snprintf(parado, sizeof parado, "%s", l + 7);
    }
    if (f) fclose(f);
    ligado = srv_pid > 0 && !kill(srv_pid, 0) && cod[0];
    if (!ligado) { memset(cod, 0, sizeof cod); }
    /* eventos */
    nev = n_receb = n_baix = 0;
    f = ligado ? fopen(EVT, "r") : NULL;
    while (f && fgets(l, sizeof l, f)) {
        Ev e; char tipo[16]; int k = 0;
        if (sscanf(l, "%ld\t%15[^\t]\t%lld\t%n", &e.t, tipo, &e.tam, &k) < 3) continue;
        snprintf(e.nome, sizeof e.nome, "%s", l + k); e.nome[strcspn(e.nome, "\n")] = 0;
        e.tipo = !strcmp(tipo, "recebido") ? 1 : !strcmp(tipo, "baixado") ? 2 : 0;
        if (e.tipo == 1) n_receb++; else if (e.tipo == 2) n_baix++; else continue;
        if (nev == 8) memmove(evs, evs + 1, 7 * sizeof *evs), nev = 7;
        evs[nev++] = e;
    }
    if (f) fclose(f);
    const char *e = getenv("COMPARTILHAR_IP"); if (e && *e) snprintf(ip, sizeof ip, "%s", e); else est_wifi("ip", ip, sizeof ip);
    char t[200] = "";
    if (ligado && ip[0]) snprintf(t, sizeof t, "http://%s:%d/?c=%s", ip, porta, cod);
    if (!q || strcmp(t, q_txt)) {
        if (q) { QRcode_free(q); q = NULL; }
        snprintf(q_txt, sizeof q_txt, "%s", t);
        if (t[0]) q = QRcode_encodeString(t, 0, QR_ECLEVEL_M, QR_MODE_8, 1);
    }
}
static void liga(void) {
    char cmd[120]; snprintf(cmd, sizeof cmd, "exec compartilhar --servidor");
    const char *bin = getenv("COMPARTILHAR_BIN_SRV");   /* teste: binário avulso */
    if (bin && *bin) snprintf(cmd, sizeof cmd, "exec %s --servidor", bin);
    tu_mkdir_p(DIRC); est_executa(cmd);
}
static void desliga(void) { if (srv_pid > 0) kill(srv_pid, SIGTERM); }
static void desenha_qr(double x, double y, double lado) {
    est_cor(cr, "#ffffff", 1); est_ret(cr, x, y, lado, lado, 10); cairo_fill(cr);
    if (!q) { qs = 0; return; }
    double m = floor(lado / (q->width + 8)); if (m < 1) m = 1;
    double ox = x + (lado - m * q->width) / 2, oy = y + (lado - m * q->width) / 2;
    cairo_set_source_rgb(cr, 0, 0, 0);
    for (int r = 0; r < q->width; r++) for (int c = 0; c < q->width; c++) if (q->data[r * q->width + c] & 1) cairo_rectangle(cr, ox + c * m, oy + r * m, m, m);
    cairo_fill(cr); qx = ox; qy = oy; qs = m * q->width;
}
static unsigned long hash_qr(void) {
    unsigned long h = 1469598103UL; if (!q) return 0;
    for (int i = 0; i < q->width * q->width; i++) { h ^= (q->data[i] & 1); h *= 16777619UL; h &= 0xffffffffUL; }
    return h;
}
static void publica(void) {
    if (!tu_estado_abre("COMPARTILHAR_ESTADO")) return;
    FILE *f = tu_est_f;
    { int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch); fprintf(f, "origem=%d %d\n", ox, oy); }
    fprintf(f, "W=%d\nH=%d\nligado=%d\npid=%d\ncodigo=%s\nip=%s\nporta=%d\nparado=%s\nrecebidos=%d\nbaixados=%d\namplo=%d\nteclado=0\nqr_texto=%s\nqr_hash=%lu\nqr_largura=%d\nqr_area=%.0f %.0f %.0f\n",
            W, H, ligado, srv_pid, cod, ip, porta, parado, n_receb, n_baix, amplo, q_txt, hash_qr(), q ? q->width : 0, qx, qy, qs);
    tu_estado_fecha();
}
/* F6 (24/12): número/endereço encolhe para caber (sem "…"; mesmos passos do est_texto, a 100% sai igual) */
static double cabe(const char *s, double tam, int neg, double maxw) {
    double px = tam * EST_FONTE; while (px > 8 && est_mede_px(cr, s, px, neg) > maxw) px -= 0.5;
    return px / EST_FONTE;
}
/* F6: rótulo de botão (negrito): o texto inteiro se couber até o piso de 0,85× (o est_texto do botão encolhe até lá);
   senão a abreviação do curtos.txt que couber (a 100% sai igual quando o texto já cabia) */
static const char *rot_cabe(const char *s, double tam, double maxw) {
    double px = tam * EST_FONTE; if (est_mede_px(cr, s, est_piso(px) + 0.5, 1) <= maxw) return s;
    const char *u = s;
    for (int n = 1; n <= 2; n++) { const char *c = est_curto(s, n); if (c) { u = c; if (est_mede_px(cr, c, est_piso(px) + 0.5, 1) <= maxw) break; } }
    return u;
}
/* F6: frase que quebra em até maxl linhas, com a linha de base da 1ª em "base" (como o est_texto); devolve a altura
   EXTRA (0 com uma linha só: o layout de antes fica igual). alinh 1 = centrada em x. */
static double frase(const char *s, double x, double base, double w, double tam, int neg, int maxl, int alinh) {
    double px = tam * EST_FONTE, x0 = alinh == 1 ? x - w / 2 : x;
    return est_texto_caixa(cr, s, x0, base - px * 0.95, w, tam, neg, maxl, alinh) - est_entrelinha(tam);
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere() && d) est_janela_app(d, win, _("Compartilhar"), "compartilhar");
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    double m = 12, k = EST_FONTE > 1 ? EST_FONTE : 1;   /* F6: espaçamento das linhas cresce com o texto */
    if (amplo && q) {
        est_cor(cr, "#ffffff", 1); cairo_paint(cr);
        double lado = (W < H ? W : H) - 16; desenha_qr((W - lado) / 2, (H - lado) / 2, lado); zona(0, 0, W, H, Z_AMPLO);
        cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d); publica(); return;
    }
    int pais = W > H * 1.15;
    if (!ligado) {
        double cw = W - 2 * m < 560 ? W - 2 * m : 560, y = pais ? 24 : 60;
        est_glifo(cr, "setas", W / 2.0, y + 44, 64, T.destaque, 1); y += 100;
        est_cor(cr, T.texto, 1); y += frase(_("Celular ↔ tablet, sem cabo"), W / 2.0, y, cw, 20, 1, 2, 1); y += 30 * k;
        est_cor(cr, T.texto2, 1); y += frase(_("Ligue e abra o endereço no navegador do celular,"), W / 2.0, y, cw, 14.5, 0, 2, 1); y += 22 * k;
        y += frase(_("na mesma rede Wi-Fi: mande e baixe arquivos."), W / 2.0, y, cw, 14.5, 0, 2, 1); y += 22 * k;
        if (parado[0] && !strcmp(parado, "ocioso")) { est_cor(cr, T.perigo, 1); y += frase(_("Desligou sozinho: 15 minutos sem uso."), W / 2.0, y + 4, cw, 14, 1, 2, 1); }
        else if (parado[0] && strncmp(parado, "desligado", 9)) { est_cor(cr, T.perigo, 1); y += frase(parado, W / 2.0, y + 4, cw, 14, 1, 2, 1); }
        y += 26 * k;
        double bw = cw < 420 ? cw : 420, bx = (W - bw) / 2;
        if (ip[0]) { est_botao(cr, bx, y, bw, 64, _("Ligar"), T.ok, 20); zona(bx, y, bw, 64, Z_LIGAR); }
        else { est_cor(cr, T.perigo, 1); y += frase(_("Sem Wi-Fi: conecte para compartilhar."), W / 2.0, y + 36, cw, 16, 1, 2, 1); }
        y += 76;
        est_pilula(cr, bx, y, bw, 56, rot_cabe(_("Abrir a pasta Compartilhado"), 16, bw - 16), T.destaque, 0, 16); zona(bx, y, bw, 56, Z_PASTA);
    } else {
        double lado = pais ? H - 2 * m : (W - 2 * m < H * 0.42 ? W - 2 * m : H * 0.42);
        double colx = pais ? m : m, colw = pais ? W - 3 * m - lado : W - 2 * m;
        double qx0 = pais ? W - m - lado : (W - lado) / 2, qy0 = m;
        desenha_qr(qx0, qy0, lado); if (q) zona(qx0, qy0, lado, lado, Z_QR);
        double y = pais ? m + 4 : qy0 + lado + 14;
        est_cor(cr, T.ok, 1); est_rotulo(cr, _("● Compartilhando"), colx, y + 18 * k, colw, 16, 1, 0); y += 34 * k;
        est_cor(cr, T.texto2, 1); y += frase(_("No celular, leia o código ou abra:"), colx, y + 12 * k, colw, 13.5, 0, 2, 0); y += 22 * k;
        char end[120]; snprintf(end, sizeof end, "http://%s:%d", ip, porta);
        est_cor(cr, T.texto, 1); est_texto(cr, end, colx, y + 22 * k, cabe(end, 22, 1, colw), 1, 0, colw); y += 38 * k;
        est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Código:"), colx, y + 12 * k, colw, 13.5, 0, 0); y += 16 * k;
        char c2[16]; snprintf(c2, sizeof c2, "%.3s %.3s", cod, cod + 3);
        est_cor(cr, T.destaque, 1); est_texto(cr, c2, colx, y + 40 * k, cabe(c2, 42, 1, colw), 1, 0, colw); y += 56 * k;
        char fim[160]; time_t t = ultimo + tempo_srv; struct tm tm; localtime_r(&t, &tm);
        snprintf(fim, sizeof fim, _("Sem uso, desliga sozinho às %02d:%02d."), tm.tm_hour, tm.tm_min);
        est_cor(cr, T.texto2, 1); y += frase(fim, colx, y + 10 * k, colw, 12.5, 0, 2, 0); y += 22 * k;
        if (n_receb || n_baix) {
            char r[120]; snprintf(r, sizeof r, _("Recebidos: %d · Baixados: %d"), n_receb, n_baix);
            est_cor(cr, T.texto, 1); est_rotulo(cr, r, colx, y + 10 * k, colw, 13.5, 1, 0); y += 20 * k;
            for (int i = nev - 1; i >= 0 && y < H - 140; i--) { char l[260]; snprintf(l, sizeof l, "%s %s", evs[i].tipo == 1 ? "↓" : "↑", evs[i].nome); est_cor(cr, T.texto2, 1); est_rotulo(cr, l, colx + 6, y + 10 * k, colw - 6, 12.5, 0, 0); y += 18 * k; }
        }
        double by = H - m - 58, bw = (colw - 10) / 2;
        if (!pais && by < y + 4) by = y + 4;
        est_botao(cr, colx, by, bw, 58, rot_cabe(_("Desligar"), 17, bw - 10), T.perigo, 17); zona(colx, by, bw, 58, Z_DESLIGAR);
        est_pilula(cr, colx + bw + 10, by, bw, 58, rot_cabe(_("Abrir a pasta"), 16, bw - 16), T.destaque, 0, 16); zona(colx + bw + 10, by, bw, 58, Z_PASTA);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    publica();
}
static void toque(int z) {
    if (amplo) { amplo = 0; return; }
    switch (z) {
    case Z_LIGAR: liga(); break;
    case Z_DESLIGAR: desliga(); break;
    case Z_QR: amplo = 1; break;
    case Z_PASTA: { tu_mkdir_p(DIRC); char c[500]; snprintf(c, sizeof c, "arquivos '%s'", DIRC); est_executa(c); } break;
    }
}
static void ao_sinal(int s) { (void)s; sair = 1; }
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite abreviam / "…" em vez de encolher sem fim */
    config();
    if (argc > 1 && !strcmp(argv[1], "--servidor")) { idioma_inicia("compartilhar"); return servidor(); }
    if (argc > 1 && !strcmp(argv[1], "--desligar")) { FILE *f = fopen(EST, "r"); char l[64]; while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "pid=", 4)) kill(atoi(l + 4), SIGTERM); if (f) fclose(f); return 0; }
    if (getenv("COMPARTILHAR_PNG")) {   /* prévia sem X (F6, 24/12): COMPARTILHAR_TELA=0 desligado | 1 ligado */
        tema_carrega(); idioma_inicia("compartilhar");
        if (getenv("COMPARTILHAR_W")) W = atoi(getenv("COMPARTILHAR_W"));
        if (getenv("COMPARTILHAR_H")) H = atoi(getenv("COMPARTILHAR_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        snprintf(ip, sizeof ip, "192.168.100.123");
        if (getenv("COMPARTILHAR_TELA") && atoi(getenv("COMPARTILHAR_TELA")) == 1) {
            ligado = 1; porta = 8080; snprintf(cod, sizeof cod, "482913"); ultimo = time(NULL); tempo_srv = 900; n_receb = 2; n_baix = 1; nev = 3;
            for (int i = 0; i < 3; i++) { evs[i].tipo = i == 1 ? 2 : 1; evs[i].t = ultimo; snprintf(evs[i].nome, sizeof evs[i].nome, "%s", i ? "foto-praia.jpg" : "relatorio-anual-da-associacao-de-moradores-2026.pdf"); }
            char t[200]; snprintf(t, sizeof t, "http://%s:%d/?c=%s", ip, porta, cod); snprintf(q_txt, sizeof q_txt, "%s", t);
            q = QRcode_encodeString(t, 0, QR_ECLEVEL_M, QR_MODE_8, 1);
        }
        desenha(); cairo_surface_write_to_png(sup, getenv("COMPARTILHAR_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "compartilhar: sem DISPLAY\n"); return 1; }
    tema_carrega();
    if (est_ja_aberto(d, "compartilhar")) return 0;
    idioma_inicia("compartilhar");
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    signal(SIGCHLD, SIG_IGN);
    tu_mkdir_p(RUN); chmod(RUN, 0700);
    int ino = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (ino >= 0) inotify_add_watch(ino, RUN, IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE);
    int ino_wifi = -1;   /* IP do Wi-Fi mudou (vigia-wifi regrava /tmp/wifi-estado) */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Compartilhar"), "compartilhar");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    le_estado();
    if (!ligado && argc > 1 && !strcmp(argv[1], "--ligar") && ip[0]) liga();
    (void)ino_wifi;
    int alvo = -1; XEvent e;
    while (!sair) {
        int mudou = 0;
        while (!XPending(d) && !sair) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
            if (ino >= 0) { FD_SET(ino, &fs); if (ino > mx) mx = ino; }
            struct timeval tv = {30, 0};   /* só para notar o servidor que morreu sem avisar (raro) e o IP novo */
            int n = select(mx + 1, &fs, NULL, NULL, ligado || !ip[0] ? &tv : NULL);
            if (ino >= 0 && n > 0 && FD_ISSET(ino, &fs)) { char b[4096]; while (read(ino, b, sizeof b) > 0) ; mudou = 1; break; }
            if (n == 0) { mudou = 1; break; }
        }
        if (sair) break;
        if (mudou) { int era = ligado; le_estado(); if (!ligado) amplo = 0; (void)era; desenha(); continue; }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress) { KeySym ks = XLookupKeysym(&e.xkey, 0); if (ks == XK_Escape) { if (amplo) { amplo = 0; desenha(); } else break; } }
        else if (e.type == ButtonPress && e.xbutton.button == 1) {
            alvo = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo >= 0 && alvo != Z_AMPLO) { est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo != -1 && z == alvo) toque(z);
            alvo = -1; le_estado(); desenha();
        }
    }
    if (q) QRcode_free(q);
    cairo_destroy(cr); cairo_surface_destroy(sup);
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
