/*
 * avisos-teste — teste automático do Brisa Avisos (C14, 21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando a tela:   DISPLAY=:0 avisos-teste
 * (no PC: num Xvfb com o matchbox; TOQUE=xtest força o ponteiro em vez do uinput).
 * Usa uma pasta só do teste (/tmp/avisos-teste/dados; nada em /root/.estacao): comando "aviso" (gravar, sanear,
 * não lidos, teto de 300), app (lista, novos, recarga ao vivo, abrir item, Limpar), balão, alvos ≥ 44 px, CPU em
 * repouso, instância única, SIGTERM, idioma en e retrato.
 * Variáveis: AVISOS_BIN (padrão "avisos"), AVISO_BIN (padrão "aviso"), RETRATO=0, ESTACAO_IDIOMAS.
 */
#include "teste-toque.h"

static char DADOS[300], ARQ[340], BIN[300], CMD[300];
static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static int roda_aviso(const char *args) {   /* roda o comando com a pasta do teste */
    char c[1200]; snprintf(c, sizeof c, "AVISOS_DIR='%s' AVISOS_BIN='%s' %s %s", DADOS, BIN, CMD, args);
    return tt_roda_limpo(c);
}
static int le_cmd_int(const char *args) {
    char c[1200]; snprintf(c, sizeof c, "AVISOS_DIR='%s' %s %s > %s/saida 2>/dev/null", DADOS, CMD, args, tt_dir);
    tt_roda_limpo(c); char p[400]; snprintf(p, sizeof p, "%s/saida", tt_dir);
    char *b = tt_le_arq(p); int v = b ? atoi(b) : -1; free(b); return v;
}
static void recolhe(void) { tt_est_le(); int a = tt_est_int("aberto"); if (a >= 0) toca(100 + a); }   /* tocar de novo recolhe */
static int linhas(void) { char *b = tt_le_arq(ARQ); int n = 0; for (char *p = b; p && *p; p++) n += *p == '\n'; free(b); return n; }
static pid_t abre(const char *idioma) {
    char e1[400], e2[400], e3[64] = "ESTACAO_IDIOMA=pt", e4[400];
    snprintf(e1, sizeof e1, "AVISOS_DIR=%s", DADOS); snprintf(e2, sizeof e2, "AVISOS_ESTADO=%s", tt_estado);
    snprintf(e4, sizeof e4, "AVISOS_BIN=%s", BIN);
    if (idioma) snprintf(e3, sizeof e3, "ESTACAO_IDIOMA=%s", idioma);
    char *env[] = {e1, e2, e3, e4, NULL}; char *argv[] = {BIN, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "avisos";
    if (tt_espera("tela", "lista", 8000)) tt_ms(700);
    return p;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        if (id == 90) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_W + 2 || cy + h / 2 > tt_H + 2;
        int corte = id >= 100 && h >= 16;   /* item cortado na borda da lista */
        if ((w < 44 || (h < 44 && !corte) || fora)) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}
static int balao_visivel(int ms) {
    Window w[4]; double fim = tt_agora() + ms / 1000.0;
    do { if (tt_janelas_classe("avisos-balao", w, 4)) return 1; tt_ms(100); } while (tt_agora() < fim);
    return 0;
}
static void roda(void) {
    char det[400];
    /* A1 comando grava */
    roda_aviso("-q -o bateria -a 'Bateria em 5%: ligue o carregador'");
    roda_aviso("-q -o backup 'Backup no NAS concluído'");
    roda_aviso("-q -o alarme 'Alarme 07:00\tcom tab\ne quebra'");
    char *b = tt_le_arq(ARQ);
    int ok1 = b && linhas() == 3 && strstr(b, "\tbateria\talerta\tBateria em 5%: ligue o carregador\n") && strstr(b, "\tbackup\tinfo\tBackup no NAS concluído\n")
              && strstr(b, "\talarme\tinfo\tAlarme 07:00 com tab e quebra\n") && !strncmp(b, "1\t", 2);
    tt_passo("A1", "comando aviso grava 3 linhas (origem, nível, tab/quebra viram espaço)", ok1, "linhas=%d", linhas());
    free(b);
    tt_passo("A2", "aviso --nao-lidos conta 3", le_cmd_int("--nao-lidos") == 3, "nao-lidos=%d", le_cmd_int("--nao-lidos"));
    /* A3 app abre com os 3, o mais novo no alto, todos novos; abrir = ler */
    app = abre(NULL); tt_est_le();
    int ok3 = tt_est_int("avisos") == 3 && tt_est_int("novos") == 3 && strstr(tt_est_buf, "item 100 3 alarme 1 ") != NULL;
    tt_passo("A3", "app lista os 3 (mais novo no alto) realçados como novos", ok3, "avisos=%s novos=%s", tt_est("avisos"), tt_est("novos"));
    tt_png("lista");
    tt_calibra(tt_W / 2, tt_H - 40);   /* área vazia da lista: o toque não faz nada lá */
    tt_passo("A4", "abrir o app marca como lidos (contador do comando zera)", le_cmd_int("--nao-lidos") == 0, "nao-lidos=%d", le_cmd_int("--nao-lidos"));
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("A5", "alvos de toque ≥ 44 px e dentro da tela", r == 0, "%s", det);
    /* A6 aviso novo com o app aberto: recarrega sozinho (SIGUSR1) */
    double t0 = tt_agora(); roda_aviso("-q -o loja 'Nova versão do Relógio instalada'");
    int ok6 = 0; for (int i = 0; i < 40 && !ok6; i++) { tt_est_le_bruto(); ok6 = tt_est_int("avisos") == 4; if (!ok6) tt_ms(100); }
    tt_est_le();
    tt_passo("A6", "aviso novo aparece sozinho no app aberto, no alto", ok6 && strstr(tt_est_buf, "item 100 4 loja 1 ") != NULL, "em %.1f s; avisos=%s", tt_agora() - t0, tt_est("avisos"));
    /* A7 tocar abre o texto inteiro; tocar de novo fecha */
    toca(101); tt_ms(200); tt_est_le(); int ab = tt_est_int("aberto");
    toca(101); tt_ms(200); tt_est_le();
    tt_passo("A7", "tocar num aviso mostra o texto inteiro; tocar de novo recolhe", ab == 1 && tt_est_int("aberto") == -1, "aberto=%d depois=%s", ab, tt_est("aberto"));
    tt_passo_fantasma("A7b", "um aviso", 100, 400, "aberto", "-1", recolhe, 1);   /* 23/12 (NO6): est_toque_eh_clique */
    /* A8 balão */
    roda_aviso("-o monitor 'Servidor SRV fora do ar'");
    int vis = balao_visivel(4000); tt_png("balao");
    double tb = tt_agora(); int some = 0; Window w[4];
    while (tt_agora() - tb < 8) { if (!tt_janelas_classe("avisos-balao", w, 4)) { some = 1; break; } tt_ms(200); }
    tt_passo("A8", "aviso com tela: balão aparece e some sozinho em ~5 s", vis && some, "visível=%d sumiu em %.1f s", vis, tt_agora() - tb);
    /* A9 Limpar → confirma → vazio */
    toca(1); tt_ms(200); tt_est_le(); int dl = tt_est_int("dialogo"); tt_png("limpar");
    toca(2); tt_ms(300); tt_est_le();
    tt_passo("A9", "Limpar pede confirmação e apaga todos", dl == 1 && tt_est_int("avisos") == 0 && linhas() == 0, "dialogo=%d avisos=%s linhas=%d", dl, tt_est("avisos"), linhas());
    /* A10 repouso */
    tt_ms(1500);
    long c1 = tt_cpu_ticks(app), f1 = tt_forks(); tt_ms(10000); long c2 = tt_cpu_ticks(app), f2 = tt_forks();
    long rss = tt_rss_kb(app);
    tt_passo("A10", "repouso: CPU ~0 em 10 s, RAM baixa", c1 >= 0 && c2 - c1 <= 2 && rss > 0 && rss < 16000, "CPU %ld tiques, forks do sistema +%ld, RSS %ld KB", c2 - c1, f2 - f1, rss);
    /* A11 instância única */
    Window ws[8]; int nw0 = tt_janelas_classe("avisos", ws, 8);
    char e1[400]; snprintf(e1, sizeof e1, "AVISOS_DIR=%s", DADOS);
    char *env[] = {e1, NULL}; char *argv[] = {BIN, NULL};
    pid_t p2 = tt_lanca(argv, env); int saiu = 0;
    for (int i = 0; i < 60 && !saiu; i++) { if (waitpid(p2, NULL, WNOHANG) == p2) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p2);
    tt_ms(300); int nw1 = tt_janelas_classe("avisos", ws, 8);
    tt_passo("A11", "abrir de novo não cria 2ª janela", saiu && nw0 == 1 && nw1 == 1, "saiu=%d janelas %d → %d", saiu, nw0, nw1);
    /* A12 SIGTERM */
    int ms = tt_encerra(app); app = 0;
    tt_passo("A12", "SIGTERM: sai rápido", ms >= 0 && ms < 1000, "saiu em %d ms", ms);
    /* A13 teto */
    char c[1200]; snprintf(c, sizeof c, "i=0; while [ $i -lt 305 ]; do AVISOS_DIR='%s' %s -q \"aviso $i\"; i=$((i+1)); done", DADOS, CMD);
    tt_roda_limpo(c);
    tt_passo("A13", "com mais de 300 avisos o arquivo fica com os 200 mais novos", linhas() <= 300 && linhas() >= 200, "linhas=%d", linhas());
    /* A14 idioma en + lista longa rola */
    app = abre("en"); tt_ms(300); tt_est_le();
    Window wn[4]; char *nome = NULL;
    if (tt_janelas_classe("avisos", wn, 4)) XFetchName(tt_d, wn[0], &nome);
    tt_passo("A14", "idioma en: título da janela \"Notifications\"", nome && !strcmp(nome, "Notifications"), "título=«%s»", nome ? nome : "");
    if (nome) XFree(nome);
    int x, y; tt_zona(90, &x, &y);
    tt_arrasta(x, y + 60, x, y - 120, 400); tt_est_le();
    tt_passo("A15", "arrastar o dedo rola a lista", tt_est_int("rol") > 0, "rol=%s", tt_est("rol"));
    tt_png("ingles");
    tt_encerra(app); app = 0;
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    if (tt_W < tt_H) { tt_pula("R1", "retrato (giro)", "a tela já está em retrato"); return; }
    if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela"); return; }
    char antes[32] = "normal"; { tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null"); FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); } }
    tt_roda_limpo("gira-tela direita >/dev/null 2>&1"); tt_ms(4000);
    { XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height; }
    tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    roda_aviso("-q -o backup 'Backup no NAS concluído com um texto longo para quebrar a linha em retrato'");
    app = abre(NULL); tt_est_le(); char det[400];
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem (≥ 44 px)", tt_W < tt_H && r == 0 && tt_est_int("W") < tt_est_int("H"), "tela %dx%d janela %sx%s%s", tt_W, tt_H, tt_est("W"), tt_est("H"), det);
    toca(100); tt_ms(200); tt_est_le();
    tt_passo("R2", "retrato: tocar abre o aviso", tt_est_int("aberto") == 0, "aberto=%s", tt_est("aberto"));
    tt_png("retrato");
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("avisos")) return 1;
    snprintf(DADOS, sizeof DADOS, "%s/dados", tt_dir); mkdir(DADOS, 0755);
    snprintf(ARQ, sizeof ARQ, "%s/avisos.txt", DADOS);
    snprintf(BIN, sizeof BIN, "%s", getenv("AVISOS_BIN") ? getenv("AVISOS_BIN") : "avisos");
    snprintf(CMD, sizeof CMD, "%s", getenv("AVISO_BIN") ? getenv("AVISO_BIN") : "aviso");
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("avisos", ja, 4)) { tt_anota("ERRO: o Avisos já está aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    retrato();
    return tt_resumo();
}
