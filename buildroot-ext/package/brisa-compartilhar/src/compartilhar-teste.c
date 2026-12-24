/*
 * compartilhar-teste — teste automático do Brisa Compartilhar (C4, 21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando:   DISPLAY=:0 compartilhar-teste
 * Tudo isolado: porta 18080, pasta /tmp/compartilhar-teste/pasta, estado em /tmp/compartilhar-teste/run (nada em
 * /root/Compartilhado). Faz de "celular" com um cliente HTTP próprio (127.0.0.1): página sem código, código errado,
 * bloqueio, entrar pelo QR (?c=), enviar 2 arquivos (um com acento, outro binário de 3 MB) e conferir byte a byte,
 * baixar e conferir, nome repetido, caminho com "..", ociosidade (desliga sozinho), botão Desligar, CPU em repouso
 * (app e servidor), instância única, SIGTERM, idioma en, retrato. Confere também o QR (hash dos módulos).
 * Relatório: /tmp/compartilhar-teste.txt. Variáveis: COMPARTILHAR_BIN (padrão "compartilhar"), RETRATO=0, ESTACAO_IDIOMAS.
 */
#include "teste-toque.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#define PORTA 18080
static char BIN[300], PASTA[300], RUN[300]; static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }

/* ---- cliente HTTP mínimo ---- */
static char *resp; static size_t nresp;
static int http(const char *met, const char *path, const char *cookie, const char *ctype, const char *corpo, size_t nc) {
    free(resp); resp = NULL; nresp = 0;
    int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(PORTA); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    struct timeval tv = {20, 0}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    if (connect(s, (struct sockaddr *)&a, sizeof a)) { close(s); return -1; }
    char h[2048]; int n = snprintf(h, sizeof h, "%s %s HTTP/1.1\r\nHost: tablet\r\n%s%s%s%s", met, path, cookie ? "Cookie: " : "", cookie ? cookie : "", cookie ? "\r\n" : "", "");
    if (corpo) n += snprintf(h + n, sizeof h - n, "Content-Type: %s\r\nContent-Length: %zu\r\n", ctype, nc);
    n += snprintf(h + n, sizeof h - n, "\r\n");
    if (write(s, h, n) != n) { close(s); return -1; }
    size_t off = 0; while (corpo && off < nc) { ssize_t r = write(s, corpo + off, nc - off > 65536 ? 65536 : nc - off); if (r <= 0) break; off += r; }
    size_t cap = 65536; resp = malloc(cap);
    for (;;) { if (nresp + 65536 > cap) { cap *= 2; resp = realloc(resp, cap); } ssize_t r = read(s, resp + nresp, 65536); if (r <= 0) break; nresp += r; }
    resp[nresp] = 0; close(s);
    int cod = 0; sscanf(resp, "HTTP/1.1 %d", &cod); return cod;
}
static const char *corpo_resp(size_t *n) { char *p = resp ? strstr(resp, "\r\n\r\n") : NULL; if (!p) { *n = 0; return ""; } p += 4; *n = nresp - (p - resp); return p; }
static char cookie[200];
static void pega_cookie(void) {
    cookie[0] = 0; const char *p = resp ? strstr(resp, "Set-Cookie: ") : NULL;
    if (p) { p += 12; snprintf(cookie, sizeof cookie, "%.*s", (int)strcspn(p, ";\r\n"), p); }
}
/* multipart com n arquivos */
static char *mp; static size_t nmp;
static void mp_poe(const char *s, size_t n) { mp = realloc(mp, nmp + n + 1); memcpy(mp + nmp, s, n); nmp += n; mp[nmp] = 0; }
static void mp_arquivo(const char *nome, const char *dados, size_t n) {
    char h[600]; int k = snprintf(h, sizeof h, "--XyZbrisa123\r\nContent-Disposition: form-data; name=\"f\"; filename=\"%s\"\r\nContent-Type: application/octet-stream\r\n\r\n", nome);
    mp_poe(h, k); mp_poe(dados, n); mp_poe("\r\n", 2);
}
static int igual(const char *arq, const char *dados, size_t n) {
    FILE *f = fopen(arq, "rb"); if (!f) return 0;
    char *b = malloc(n + 1); size_t r = fread(b, 1, n + 1, f); fclose(f);
    int ok = r == n && !memcmp(b, dados, n); free(b); return ok;
}
static pid_t abre(const char *idioma, int tempo) {
    char e[8][400]; int k = 0;
    snprintf(e[k++], 400, "COMPARTILHAR_ESTADO=%s", tt_estado); snprintf(e[k++], 400, "COMPARTILHAR_DIR=%s", PASTA);
    snprintf(e[k++], 400, "COMPARTILHAR_RUN=%s", RUN); snprintf(e[k++], 400, "COMPARTILHAR_PORTA=%d", PORTA);
    snprintf(e[k++], 400, "COMPARTILHAR_TEMPO=%d", tempo); snprintf(e[k++], 400, "COMPARTILHAR_BLOQUEIO=3");
    snprintf(e[k++], 400, "COMPARTILHAR_BIN_SRV=%s", BIN); snprintf(e[k++], 400, "ESTACAO_IDIOMA=%s", idioma ? idioma : "pt");
    char ipv[80] = "COMPARTILHAR_IP=127.0.0.1";
    char *env[11]; for (int i = 0; i < k; i++) env[i] = e[i];
    if (access("/tmp/wifi-estado", R_OK)) env[k++] = ipv;   /* PC: sem Wi-Fi */
    env[k] = NULL;
    char *argv[] = {BIN, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "compartilhar";
    for (int i = 0; i < 100 && !tt_existe(tt_estado); i++) tt_ms(80);
    tt_ms(700); tt_est_le();
    return p;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_W + 2 || cy + h / 2 > tt_H + 2;
        if (w < 44 || h < 44 || fora) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}
static int espera_ligado(int v, int ms) { char s[4]; snprintf(s, sizeof s, "%d", v); return tt_espera("ligado", s, ms); }

static void roda(void) {
    char det[600]; size_t nb;
    app = abre(NULL, 40);
    tt_passo("S1", "abre desligado, com o botão Ligar", tt_est_int("ligado") == 0 && tt_zona(1, &(int){0}, &(int){0}), "ligado=%s ip=%s", tt_est("ligado"), tt_est("ip"));
    tt_calibra(tt_W / 2, 30);
    tt_est_le(); int r = alvos_pequenos(det, sizeof det);
    tt_passo("S2", "alvos ≥ 44 px (desligado)", r == 0, "%s", det);
    tt_png("desligado");
    toca(1); espera_ligado(1, 5000); tt_ms(300); tt_est_le();
    const char *cod = tt_est("codigo"); char codigo[8]; snprintf(codigo, sizeof codigo, "%s", cod);
    int pid = tt_est_int("pid");
    tt_passo("S3", "Ligar sobe o servidor e mostra um código de 6 dígitos", tt_est_int("ligado") == 1 && strlen(codigo) == 6 && pid > 0 && !kill(pid, 0), "ligado=%s pid=%d código=%s", tt_est("ligado"), pid, codigo);
    tt_png("ligado");
    r = alvos_pequenos(det, sizeof det);
    tt_passo("S4", "alvos ≥ 44 px (ligado)", r == 0, "%s", det);
    char qesp[200]; snprintf(qesp, sizeof qesp, "http://%s:%d/?c=%s", tt_est("ip"), PORTA, codigo);
    tt_passo("S5", "QR leva o endereço com o código", !strcmp(tt_est("qr_texto"), qesp) && tt_est_int("qr_largura") > 0, "qr=«%s»", tt_est("qr_texto"));
    /* sem código */
    int c = http("GET", "/", NULL, NULL, NULL, 0); const char *b = corpo_resp(&nb);
    tt_passo("S6", "sem código: só a página de entrar (nada listado)", c == 200 && strstr(b, "/entrar") && !strstr(b, "/baixar/"), "HTTP %d", c);
    { FILE *f = fopen("/tmp/compartilhar-teste/segredo.txt", "w"); if (f) { fputs("segredo", f); fclose(f); } }
    char seg[400]; snprintf(seg, sizeof seg, "%s/segredo.txt", PASTA); rename("/tmp/compartilhar-teste/segredo.txt", seg);
    c = http("GET", "/baixar/segredo.txt", NULL, NULL, NULL, 0);
    tt_passo("S7", "sem código: baixar é recusado (403)", c == 403, "HTTP %d", c);
    /* código errado e bloqueio */
    int errados = 0; for (int i = 0; i < 5; i++) { char cb2[32]; snprintf(cb2, sizeof cb2, "c=%06d", (atoi(codigo) + 1 + i) % 1000000); if (http("POST", "/entrar", NULL, "application/x-www-form-urlencoded", cb2, strlen(cb2)) == 403) errados++; }
    char cc[32]; snprintf(cc, sizeof cc, "c=%s", codigo);
    c = http("POST", "/entrar", NULL, "application/x-www-form-urlencoded", cc, strlen(cc)); b = corpo_resp(&nb);
    int bloqueou = c == 403 && strstr(b, "Espere") != NULL;
    tt_passo("S8", "código errado recusado; 5 erros bloqueiam (até o certo)", errados == 5 && bloqueou, "errados=%d, certo durante o bloqueio: HTTP %d", errados, c);
    tt_ms(3300);
    c = http("POST", "/entrar", NULL, "application/x-www-form-urlencoded", cc, strlen(cc)); pega_cookie();
    tt_passo("S9", "depois do bloqueio, o código certo entra (cookie de sessão)", c == 303 && cookie[0], "HTTP %d cookie=%s", c, cookie[0] ? "sim" : "não");
    char qurl[64]; snprintf(qurl, sizeof qurl, "/?c=%s", codigo);
    c = http("GET", qurl, NULL, NULL, NULL, 0); char ck2[200]; snprintf(ck2, sizeof ck2, "%s", cookie); pega_cookie();
    tt_passo("S10", "entrar pelo QR (?c=código) também dá a sessão", c == 303 && !strcmp(ck2, cookie), "HTTP %d", c);
    c = http("GET", "/", cookie, NULL, NULL, 0); b = corpo_resp(&nb);
    tt_passo("S11", "com a sessão: página com envio e a lista (segredo.txt)", c == 200 && strstr(b, "multipart/form-data") && strstr(b, "/baixar/segredo.txt"), "HTTP %d", c);
    /* enviar 2 arquivos */
    size_t nbin = 3 * 1048576 + 77; char *bin = malloc(nbin); unsigned x = 12345; for (size_t i = 0; i < nbin; i++) { x = x * 1103515245 + 12345; bin[i] = (char)(x >> 16); }
    memcpy(bin + 1000, "\r\n--XyZbris", 11);   /* quase o delimitador no meio dos dados */
    const char *txt = "Olá do celular!\nlinha 2\n";
    free(mp); mp = NULL; nmp = 0;
    mp_arquivo("Foto de férias.jpg", bin, nbin); mp_arquivo("nota.txt", txt, strlen(txt)); mp_poe("--XyZbrisa123--\r\n", 17);
    double t0 = tt_agora();
    c = http("POST", "/enviar", cookie, "multipart/form-data; boundary=XyZbrisa123", mp, nmp);
    double dt = tt_agora() - t0;
    char a1[500], a2[500]; snprintf(a1, sizeof a1, "%s/Foto de férias.jpg", PASTA); snprintf(a2, sizeof a2, "%s/nota.txt", PASTA);
    tt_passo("S12", "enviar 2 arquivos (3 MB binário + texto com acento): chegam iguais, byte a byte", c == 303 && igual(a1, bin, nbin) && igual(a2, txt, strlen(txt)),
             "HTTP %d em %.1f s (%.1f MB/s)", c, dt, nbin / 1048576.0 / (dt > 0 ? dt : 1));
    tt_ms(600); tt_est_le();
    tt_passo("S13", "o app mostra o que chegou", tt_est_int("recebidos") == 2, "recebidos=%s", tt_est("recebidos"));
    tt_png("recebidos");
    /* baixar */
    c = http("GET", "/baixar/Foto%20de%20f%C3%A9rias.jpg", cookie, NULL, NULL, 0); b = corpo_resp(&nb);
    tt_passo("S14", "baixar devolve o arquivo igual (com o nome no cabeçalho)", c == 200 && nb == nbin && !memcmp(b, bin, nbin) && strstr(resp, "filename*=UTF-8''Foto%20de%20f%C3%A9rias.jpg"), "HTTP %d, %zu bytes", c, nb);
    /* nome repetido e caminho com .. */
    free(mp); mp = NULL; nmp = 0;
    mp_arquivo("nota.txt", "v2", 2); mp_arquivo("../../../etc/fora.txt", "x", 1); mp_arquivo(".escondido", "y", 1); mp_poe("--XyZbrisa123--\r\n", 17);
    c = http("POST", "/enviar", cookie, "multipart/form-data; boundary=XyZbrisa123", mp, nmp);
    char a3[500], a4[500], a5[500]; snprintf(a3, sizeof a3, "%s/nota (2).txt", PASTA); snprintf(a4, sizeof a4, "%s/fora.txt", PASTA); snprintf(a5, sizeof a5, "%s/escondido", PASTA);
    tt_passo("S15", "nome repetido vira \"nota (2).txt\"; \"../\" e \".\" no começo ficam dentro da pasta", c == 303 && igual(a3, "v2", 2) && igual(a4, "x", 1) && igual(a5, "y", 1) && access("/tmp/compartilhar-teste/fora.txt", F_OK) && igual(a2, txt, strlen(txt)), "HTTP %d", c);
    int c1 = http("GET", "/baixar/..%2F..%2Fetc%2Fpasswd", cookie, NULL, NULL, 0), c2 = http("GET", "/baixar/.parte", cookie, NULL, NULL, 0);
    tt_passo("S16", "baixar fora da pasta é recusado", c1 == 404 && c2 == 404, "HTTP %d e %d", c1, c2);
    /* repouso */
    tt_ms(1500);
    long ca = tt_cpu_ticks(app), cs = tt_cpu_ticks(pid), f1 = tt_forks(); tt_ms(10000);
    long ca2 = tt_cpu_ticks(app), cs2 = tt_cpu_ticks(pid), f2 = tt_forks(), rss = tt_rss_kb(app), rs = tt_rss_kb(pid);
    tt_passo("S17", "repouso: app e servidor com CPU ~0 em 10 s, RAM baixa", ca2 - ca <= 2 && cs2 - cs <= 1 && rss > 0 && rss < 14000 && rs > 0 && rs < 6000,
             "app %ld tiques RSS %ld KB; servidor %ld tiques RSS %ld KB; forks +%ld", ca2 - ca, rss, cs2 - cs, rs, f2 - f1);
    /* ociosidade (40 s neste teste; 15 min de verdade) */
    double t1 = tt_agora(); int desligou = tt_espera("ligado", "0", 60000); double dto = tt_agora() - t1;
    tt_est_le();
    tt_passo("S18", "sem uso, desliga sozinho (prazo do teste: 40 s) e o app avisa", desligou && kill(pid, 0) && !strcmp(tt_est("parado"), "ocioso"), "desligou=%d depois de %.0f s parado=%s", desligou, dto + 12, tt_est("parado"));
    tt_png("ocioso");
    c = http("GET", "/", NULL, NULL, NULL, 0);
    tt_passo("S19", "desligado: a porta fecha", c < 0, "HTTP %d", c);
    /* Desligar pelo botão */
    toca(1); espera_ligado(1, 5000); tt_est_le(); pid = tt_est_int("pid"); char cod2[8]; snprintf(cod2, sizeof cod2, "%s", tt_est("codigo"));
    toca(2); int off = espera_ligado(0, 5000); tt_ms(300);
    tt_passo("S20", "Ligar de novo dá outro código; Desligar para o servidor", off && kill(pid, 0) && strcmp(cod2, codigo) && http("GET", "/", NULL, NULL, NULL, 0) < 0, "código novo=%d desligou=%d", strcmp(cod2, codigo) != 0, off);
    /* fechar o app não desliga */
    toca(1); espera_ligado(1, 5000); tt_est_le(); pid = tt_est_int("pid");
    int ms = tt_encerra(app); app = 0;
    int vivo = !kill(pid, 0) && http("GET", "/", NULL, NULL, NULL, 0) == 200;
    tt_passo("S21", "SIGTERM fecha o app na hora; o compartilhamento continua", ms >= 0 && ms < 1000 && vivo, "%d ms, servidor vivo=%d", ms, vivo);
    app = abre(NULL, 40); tt_est_le();
    tt_passo("S22", "abrir de novo mostra o compartilhamento ligado (mesmo código)", tt_est_int("ligado") == 1 && tt_est_int("pid") == pid, "ligado=%s pid=%s", tt_est("ligado"), tt_est("pid"));
    Window ws[8]; int nw0 = tt_janelas_classe("compartilhar", ws, 8);
    char *argv[] = {BIN, NULL}; pid_t p2 = tt_lanca(argv, NULL); int saiu = 0;
    for (int i = 0; i < 60 && !saiu; i++) { if (waitpid(p2, NULL, WNOHANG) == p2) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p2);
    int nw1 = tt_janelas_classe("compartilhar", ws, 8);
    tt_passo("S23", "abrir de novo não cria 2ª janela", saiu && nw0 == 1 && nw1 == 1, "saiu=%d janelas %d → %d", saiu, nw0, nw1);
    toca(2); espera_ligado(0, 5000);
    tt_encerra(app); app = 0;
    app = abre("en", 40);
    Window wn[4]; char *nome = NULL;
    if (tt_janelas_classe("compartilhar", wn, 4)) XFetchName(tt_d, wn[0], &nome);
    tt_passo("S24", "idioma en: título \"Share\"", nome && !strcmp(nome, "Share"), "título=«%s»", nome ? nome : "");
    if (nome) XFree(nome);
    tt_encerra(app); app = 0;
    free(bin);
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    if (tt_W < tt_H) { tt_pula("R1", "retrato (giro)", "a tela já está em retrato: a rodada inteira acima já foi em retrato"); return; }
    if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela"); return; }
    char antes[32] = "normal"; { tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null"); FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); } }
    tt_roda_limpo("gira-tela direita >/dev/null 2>&1"); tt_ms(4000);
    { XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height; }
    tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    app = abre(NULL, 40); char det[400];
    toca(1); espera_ligado(1, 5000); tt_est_le(); int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: ligado, os alvos cabem (≥ 44 px)", tt_W < tt_H && r == 0 && tt_est_int("ligado"), "tela %dx%d%s", tt_W, tt_H, det);
    tt_png("retrato");
    toca(2); espera_ligado(0, 5000);
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("compartilhar")) return 1;
    snprintf(BIN, sizeof BIN, "%s", getenv("COMPARTILHAR_BIN") ? getenv("COMPARTILHAR_BIN") : "compartilhar");
    snprintf(PASTA, sizeof PASTA, "%s/pasta", tt_dir); snprintf(RUN, sizeof RUN, "%s/run", tt_dir);
    mkdir(PASTA, 0755);
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair); signal(SIGPIPE, SIG_IGN);
    Window ja[4];
    if (tt_janelas_classe("compartilhar", ja, 4)) { tt_anota("ERRO: o Compartilhar já está aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    retrato();
    { char c[400]; snprintf(c, sizeof c, "COMPARTILHAR_RUN=%s %s --desligar", RUN, BIN); tt_roda_limpo(c); }
    return tt_resumo();
}
