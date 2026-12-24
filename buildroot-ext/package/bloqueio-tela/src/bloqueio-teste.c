/*
 * bloqueio-teste — teste automático do Bloqueio com PIN (C7, 21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando a tela:   DISPLAY=:0 bloqueio-teste
 * (no PC: num Xvfb com o matchbox; TOQUE=xtest força o ponteiro em vez do uinput).
 * Usa uma pasta só do teste (/tmp/bloqueio-teste/dados; o PIN de verdade em /root/.estacao não é tocado) e faz os
 * gestos de verdade no teclado numérico: definir (curto, não confere, certo), travar (cobre tudo, prende toque e
 * teclado, Esc não sai), errar, apagar dígito, 5 erros → espera de 30 s (persiste se matar o app), acertar (tempo
 * para destravar), trocar PIN (pede o atual), remover, recuperação por SSH (--desliga), sem PIN não trava, CPU em
 * repouso travado, retrato.
 * Variáveis: BLOQUEIO_BIN (padrão "bloqueio-tela"), RETRATO=0, ESTACAO_IDIOMAS.
 */
#include "teste-toque.h"

static char DADOS[300], PIN[340], FALHAS[340], BIN[300], PIDF[340];
static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static void digita_pin(const char *p) { for (; *p; p++) toca(100 + (*p - '0')); }
static void envs(char *e1, char *e2, char *e3, size_t n) {
    snprintf(e1, n, "BLOQUEIO_DIR=%s", DADOS); snprintf(e2, n, "BLOQUEIO_ESTADO=%s", tt_estado); snprintf(e3, n, "BLOQUEIO_PID=%s", PIDF);
}
static pid_t lanca(const char *arg, const char *classe) {
    char e1[400], e2[400], e3[400]; envs(e1, e2, e3, sizeof e1);
    char e4[] = "ESTACAO_IDIOMA=pt";
    char *env[] = {e1, e2, e3, e4, NULL}; char *argv[] = {BIN, (char *)arg, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = classe;
    double fim = tt_agora() + 8; while (tt_agora() < fim) { tt_est_le_bruto(); if (tt_est("tela")[0]) break; if (!tt_vivo(p)) break; tt_ms(60); }
    tt_ms(500); tt_est_le();
    return p;
}
static int roda_cmd(const char *arg) {
    char c[900]; snprintf(c, sizeof c, "BLOQUEIO_DIR='%s' BLOQUEIO_PID='%s' %s %s > %s/saida 2>&1", DADOS, PIDF, BIN, arg, tt_dir);
    return tt_roda_limpo(c);
}
static int espera_sair(pid_t p, int ms) { double fim = tt_agora() + ms / 1000.0; while (tt_agora() < fim) { if (!tt_vivo(p)) return 1; tt_ms(30); } return 0; }
/* a janela de bloqueio está no topo da pilha da raiz e cobre a tela inteira? */
static int cobre_tudo(char *det, size_t n) {
    Window r, pai, *f = NULL; unsigned nf; Window w[4]; int k = tt_janelas_classe("bloqueio-tela", w, 4);
    if (k != 1) { snprintf(det, n, "janelas=%d", k); return 0; }
    XWindowAttributes a; XGetWindowAttributes(tt_d, w[0], &a);
    int topo = 0;
    if (XQueryTree(tt_d, tt_raiz, &r, &pai, &f, &nf)) {
        for (int i = (int)nf - 1; i >= 0; i--) { XWindowAttributes b; if (XGetWindowAttributes(tt_d, f[i], &b) && b.map_state == IsViewable) { topo = f[i] == w[0]; break; } }
        if (f) XFree(f);
    }
    snprintf(det, n, "%dx%d+%d+%d override=%d topo=%d", a.width, a.height, a.x, a.y, a.override_redirect, topo);
    return a.x == 0 && a.y == 0 && a.width == tt_W && a.height == tt_H && a.override_redirect && topo;
}
static int ponteiro_preso(void) {   /* outro cliente (nós) não consegue pegar o ponteiro = está preso pelo bloqueio */
    int g = XGrabPointer(tt_d, tt_raiz, False, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    if (g == GrabSuccess) { XUngrabPointer(tt_d, CurrentTime); XSync(tt_d, False); return 0; }
    return 1;
}
static int teclado_preso(void) {
    int g = XGrabKeyboard(tt_d, tt_raiz, False, GrabModeAsync, GrabModeAsync, CurrentTime);
    if (g == GrabSuccess) { XUngrabKeyboard(tt_d, CurrentTime); XSync(tt_d, False); return 0; }
    return 1;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5 || id == 90) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_est_int("W") + 2 || cy + h / 2 > tt_est_int("H") + 2;
        if (w < 44 || h < 44 || fora) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}

/* 23/12 (caderno IF, Alan): risco do fim do texto do PIN até a 1ª bolinha. Lê a tela entre o título e as bolinhas
   (faixa y+7 … by-r-4: o contorno de 2 px das bolinhas começa em by-r-1, x da 1ª bolinha ao fim do título) e conta pixels que fogem da cor da própria linha (o fundo
   é um degradê vertical: a referência é o pixel da mesma linha 40 px à esquerda da faixa). Sem risco = 0. */
static int canal(unsigned long px, unsigned long m) { if (!m) return 0; int s = 0; while (!(m & 1)) { m >>= 1; s++; } return (int)(((px >> s) & m) * 255 / m); }
static int risco_pin(char *det, size_t n) {
    tt_est_le(); double g[7] = {0}; int ox = 0, oy = 0;
    if (sscanf(tt_est("pin_geo"), "%lf %lf %lf %lf %lf %lf %lf", &g[0], &g[1], &g[2], &g[3], &g[4], &g[5], &g[6]) != 7 || g[6] < 1) { snprintf(det, n, "sem pin_geo"); return -1; }
    sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    int x0 = (int)(g[3] - g[5]) + ox, x1 = (int)g[1] + ox, y0 = (int)g[2] + 7 + oy, y1 = (int)(g[4] - g[5] - 4) + oy, xr = x0 - 40;
    if (x1 <= x0) x1 = x0 + 20;
    if (xr < 0 || y1 <= y0 || x1 >= tt_W || y1 >= tt_H) { snprintf(det, n, "faixa fora da tela"); return -1; }
    XSync(tt_d, False); tt_ms(150);
    XImage *im = XGetImage(tt_d, tt_raiz, 0, 0, tt_W, tt_H, AllPlanes, ZPixmap); if (!im) { snprintf(det, n, "sem XGetImage"); return -1; }
    int ruins = 0;
    for (int y = y0; y <= y1; y++) {
        unsigned long r0 = XGetPixel(im, xr, y);
        int R = canal(r0, im->red_mask), G = canal(r0, im->green_mask), B = canal(r0, im->blue_mask);
        for (int x = x0; x <= x1; x++) {
            unsigned long p = XGetPixel(im, x, y);
            int dif = abs(canal(p, im->red_mask) - R) + abs(canal(p, im->green_mask) - G) + abs(canal(p, im->blue_mask) - B);
            if (dif > 45) ruins++;
        }
    }
    XDestroyImage(im);
    snprintf(det, n, "faixa x %d–%d, y %d–%d: %d pixels fora do fundo", x0, x1, y0, y1, ruins);
    return ruins;
}
static void roda(void) {
    char det[400];
    /* B1 sem PIN: --ao-apagar não trava */
    double t0 = tt_agora(); int rc = roda_cmd("--ao-apagar"); Window w[4];
    tt_passo("B1", "sem PIN configurado: --ao-apagar não trava (padrão desligado)", rc == 0 && !tt_janelas_classe("bloqueio-tela", w, 4) && tt_agora() - t0 < 2, "rc=%d", rc);
    /* B2 definir: curto */
    app = lanca("--definir", "bloqueio-tela-conf");
    int ok2 = !strcmp(tt_est("tela"), "definir") && !strcmp(tt_est("passo"), "novo");
    tt_png("definir");
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("B2", "--definir abre pedindo o PIN novo; teclas ≥ 44 px", ok2 && r == 0, "passo=%s%s", tt_est("passo"), det);
    { char dr[200]; int rr = risco_pin(dr, sizeof dr);
      tt_passo("B2r", "configuração do PIN: sem risco entre o texto e a 1ª bolinha", rr == 0, "%s", dr); }
    digita_pin("12"); toca(111); tt_est_le();
    tt_passo("B3", "PIN curto (2 números) é recusado", !strcmp(tt_est("passo"), "novo") && tt_est_int("erro") == 1 && !tt_existe(PIN), "msg=«%s»", tt_est("msg"));
    /* B4 não confere */
    digita_pin("1234"); toca(111); tt_est_le(); int conf = !strcmp(tt_est("passo"), "confirma");
    digita_pin("1235"); toca(111); tt_est_le();
    tt_passo("B4", "repetir diferente: \"não conferem\" e volta ao início", conf && !strcmp(tt_est("passo"), "novo") && tt_est_int("erro") == 1 && !tt_existe(PIN), "msg=«%s»", tt_est("msg"));
    /* B5 apagar dígito + definir certo */
    digita_pin("129"); toca(110); tt_est_le(); int nd = tt_est_int("digitos");
    digita_pin("34"); toca(111); digita_pin("1234"); toca(111); tt_est_le();
    int feito = !strcmp(tt_est("passo"), "feito"); int saiu = espera_sair(app, 4000);
    struct stat st; int modo_ok = stat(PIN, &st) == 0 && (st.st_mode & 0777) == 0600;
    char *b = tt_le_arq(PIN); int fmt = b && !strncmp(b, "v1 50000 ", 9) && !strstr(b, "1234") && strlen(b) == 9 + 33 + 65; free(b);
    tt_passo("B5", "⌫ apaga um número; PIN 1234 guardado só como hash (v1, sal, 600) e a janela fecha", nd == 2 && feito && saiu && modo_ok && fmt, "⌫→%d feito=%d saiu=%d modo600=%d formato=%d", nd, feito, saiu, modo_ok, fmt);
    if (!saiu) tt_encerra(app);
    app = 0;
    /* B6 travar: cobre tudo, prende toque e teclado */
    app = lanca("--ao-apagar", "bloqueio-tela"); tt_ms(600);
    int cobre = cobre_tudo(det, sizeof det), pp = ponteiro_preso(), tp = teclado_preso();
    tt_png("travada");
    tt_passo("B6", "ao apagar a tela: bloqueio em tela cheia, no topo, com toque e teclado presos", cobre && pp && tp && tt_est_int("presos") == 3, "%s ponteiro=%d teclado=%d", det, pp, tp);
    r = alvos_pequenos(det, sizeof det);
    tt_passo("B7", "teclas do bloqueio ≥ 44 px e dentro da tela", r == 0, "%s", det);
    { char dr[200]; int rr = risco_pin(dr, sizeof dr);
      tt_passo("B7r", "tela de entrada do PIN: sem risco entre o texto e a 1ª bolinha", rr == 0, "%s", dr); }
    /* B8 segunda chamada não abre outra */
    roda_cmd("--ao-apagar"); tt_ms(500);
    tt_passo("B8", "apagar de novo com o bloqueio aberto não cria outro", tt_janelas_classe("bloqueio-tela", w, 4) == 1, "janelas=%d", tt_janelas_classe("bloqueio-tela", w, 4));
    /* B9 Esc e toque fora não saem */
    tt_tecla_ks(XK_Escape, 0); tt_ms(300);
    { int x, y; tt_zona(90, &x, &y); tt_toque(10, 10); }
    tt_ms(300);
    tt_passo("B9", "Esc e toque fora do teclado não destravam", tt_vivo(app) && tt_janelas_classe("bloqueio-tela", w, 4) == 1, "vivo=%d", tt_vivo(app));
    /* B10 errar */
    digita_pin("9999"); toca(111); tt_est_le();
    tt_passo("B10", "PIN errado: continua travado e avisa", tt_vivo(app) && tt_est_int("falhas") == 1 && tt_est_int("erro") == 1, "falhas=%s msg=«%s»", tt_est("falhas"), tt_est("msg"));
    tt_png("errado");
    /* B11 repouso travado */
    tt_ms(1500);
    long c1 = tt_cpu_ticks(app), f1 = tt_forks(); tt_ms(10000); long c2 = tt_cpu_ticks(app), f2 = tt_forks(); long rss = tt_rss_kb(app);
    tt_passo("B11", "travado em repouso: CPU ~0 em 10 s, RAM baixa", c2 - c1 <= 2 && rss > 0 && rss < 16000, "CPU %ld tiques, forks do sistema +%ld, RSS %ld KB", c2 - c1, f2 - f1, rss);
    /* B12 mais 4 erros: espera */
    for (int i = 0; i < 4; i++) { digita_pin("0000"); toca(111); }
    tt_est_le(); int esp = tt_est_int("espera");
    digita_pin("1"); tt_est_le(); int nd2 = tt_est_int("digitos");
    tt_png("espera");
    tt_passo("B12", "5 erros: espera de 30 s e o teclado não aceita números", esp >= 25 && esp <= 30 && nd2 == 0 && tt_est_int("falhas") == 5, "espera=%d s, dígitos=%d, falhas=%s", esp, nd2, tt_est("falhas"));
    /* B13 matar e reabrir: a espera continua */
    tt_encerra(app); app = lanca("--trava", "bloqueio-tela"); tt_ms(300); tt_est_le();
    int esp2 = tt_est_int("espera");
    tt_passo("B13", "fechar o app (ou reiniciar) não zera a espera", esp2 > 0 && esp2 <= esp, "espera depois=%d s", esp2);
    /* B14 depois da espera: PIN certo destrava */
    double fim = tt_agora() + 40; while (tt_agora() < fim) { tt_est_le_bruto(); if (tt_est_int("espera") == 0 && tt_est("tela")[0]) break; tt_ms(500); }
    tt_ms(1200); tt_est_le();
    digita_pin("1234"); t0 = tt_agora(); toca(111); int sai = espera_sair(app, 5000); double dt = tt_agora() - t0 - 0.47;   /* tt_toque espera 470 ms */
    int livre = sai && !ponteiro_preso() && !teclado_preso();
    tt_passo("B14", "depois da espera, o PIN certo destrava e solta toque e teclado", livre && !tt_existe(FALHAS), "saiu=%d em %.2f s; falhas zeradas=%d", sai, dt, !tt_existe(FALHAS));
    tt_passo("B15", "destravar leva menos de 1,5 s (hash com 50 000 voltas)", sai && dt < 1.5, "%.2f s", dt);
    if (!sai) tt_encerra(app);
    app = 0;
    /* B16 trocar PIN: pede o atual; errado recusa */
    app = lanca("--definir", "bloqueio-tela-conf");
    int pede = !strcmp(tt_est("passo"), "atual");
    digita_pin("1111"); toca(111); tt_est_le(); int recusa = !strcmp(tt_est("passo"), "atual") && tt_est_int("erro");
    digita_pin("1234"); toca(111); tt_est_le(); int novo = !strcmp(tt_est("passo"), "novo");
    digita_pin("246810"); toca(111); digita_pin("246810"); toca(111);
    int s16 = espera_sair(app, 4000);
    tt_passo("B16", "trocar PIN pede o atual (errado recusa) e guarda o novo de 6 números", pede && recusa && novo && s16, "pede=%d recusa=%d novo=%d saiu=%d", pede, recusa, novo, s16);
    if (!s16) tt_encerra(app);
    app = 0;
    /* B17 o PIN novo vale, o antigo não */
    app = lanca("--trava", "bloqueio-tela");
    digita_pin("1234"); toca(111); tt_est_le(); int velho = tt_vivo(app);
    digita_pin("246810"); toca(111); int s17 = espera_sair(app, 4000);
    tt_passo("B17", "depois da troca: o PIN antigo não abre, o novo abre", velho && s17, "antigo travado=%d novo abriu=%d", velho, s17);
    if (!s17) tt_encerra(app);
    app = 0;
    /* B18 recuperação por SSH com o bloqueio aberto */
    app = lanca("--trava", "bloqueio-tela"); tt_ms(300);
    rc = roda_cmd("--desliga"); int s18 = espera_sair(app, 3000);
    tt_passo("B18", "recuperação por SSH (bloqueio-tela --desliga): fecha o bloqueio e apaga o PIN", rc == 0 && s18 && !tt_existe(PIN) && !ponteiro_preso(), "saiu=%d pin=%d", s18, tt_existe(PIN));
    if (!s18) tt_encerra(app);
    app = 0;
    /* B19 remover pelas Configurações (pede o PIN) */
    { FILE *f = fopen(PIN, "w"); fclose(f); unlink(PIN); }
    app = lanca("--definir", "bloqueio-tela-conf"); digita_pin("4321"); toca(111); digita_pin("4321"); toca(111); espera_sair(app, 4000); app = 0;
    app = lanca("--remover", "bloqueio-tela-conf");
    digita_pin("0000"); toca(111); tt_est_le(); int fica = tt_existe(PIN);
    digita_pin("4321"); toca(111); int s19 = espera_sair(app, 4000);
    char *o = NULL; roda_cmd("--estado"); { char p[400]; snprintf(p, sizeof p, "%s/saida", tt_dir); o = tt_le_arq(p); }
    tt_passo("B19", "--remover: PIN errado não remove; o certo desliga (estado \"desligado\")", fica && s19 && !tt_existe(PIN) && o && !strncmp(o, "desligado", 9), "estado=%s", o ? o : "");
    free(o);
    if (!s19) tt_encerra(app);
    app = 0;
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    if (tt_W < tt_H) { tt_pula("R1", "retrato (giro)", "a tela já está em retrato"); return; }
    if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela"); return; }
    char antes[32] = "normal"; { tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null"); FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); } }
    tt_roda_limpo("gira-tela direita >/dev/null 2>&1"); tt_ms(4000);
    { XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height; }
    tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    app = lanca("--definir", "bloqueio-tela-conf"); digita_pin("5678"); toca(111); digita_pin("5678"); toca(111); espera_sair(app, 4000); app = 0;
    app = lanca("--trava", "bloqueio-tela"); tt_ms(500); char det[300];
    int cobre = cobre_tudo(det, sizeof det); int r = alvos_pequenos(det + strlen(det), sizeof det - strlen(det));
    tt_png("retrato");
    tt_passo("R1", "retrato: bloqueio cobre a tela e as teclas cabem", tt_W < tt_H && cobre && r == 0, "%s", det);
    digita_pin("5678"); toca(111); int s = espera_sair(app, 4000);
    tt_passo("R2", "retrato: PIN certo destrava", s, "saiu=%d", s);
    if (!s) tt_encerra(app);
    app = 0; roda_cmd("--desliga");
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); roda_cmd("--desliga"); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("bloqueio")) return 1;
    snprintf(DADOS, sizeof DADOS, "%s/dados", tt_dir); mkdir(DADOS, 0700);
    snprintf(PIN, sizeof PIN, "%s/pin", DADOS); snprintf(FALHAS, sizeof FALHAS, "%s/pin-falhas", DADOS);
    snprintf(PIDF, sizeof PIDF, "%s/bloqueio.pid", tt_dir);
    snprintf(BIN, sizeof BIN, "%s", getenv("BLOQUEIO_BIN") ? getenv("BLOQUEIO_BIN") : "bloqueio-tela");
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("bloqueio-tela", ja, 4)) { tt_anota("ERRO: há um bloqueio aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    retrato();
    return tt_resumo();
}
