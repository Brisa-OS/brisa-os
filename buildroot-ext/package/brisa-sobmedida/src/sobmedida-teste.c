/*
 * sobmedida-teste — teste automático da Brisa Sob Medida (23/12/2026, F4–F6 do docs/34; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH com a Sob Medida no ar (DISPLAY=:0 sobmedida-teste; o interface-teste chama sozinho) ou no PC
 * (Xvfb + matchbox; SOBMEDIDA_BIN = casca a lançar se nenhuma estiver no ar). Toque pelo uinput (dois dedos só com ele).
 * Relatório: /tmp/sobmedida-teste.txt. Variáveis: RETRATO=0 (pula o giro), REPOUSO=<s> (padrão 10).
 * Durante o teste: /tmp/sobmedida-teste.on (a casca publica /tmp/sobmedida-estado) e /tmp/sobmedida-seco (tocar num
 * app só anota, não abre). O sobmedida.conf do usuário é guardado e devolvido no fim.
 *   F4  S1 janelas e bibliotecas · S2 abrir < 200 ms · S3 PSS < 4 MB · S4 repouso 0 forks/≤ 2 tiques · S5 toque em
 *       todos os cartões · S6 ⊞ abre a gaveta · S7 gaveta: categoria, rolar, abrir app · S8 retrato · S9 captura × quadro
 *   F5  S10 segurar o fundo = editor · S11 desligar/mover/tamanho/cor + Salvar · S12 persiste ao reabrir · S13 Padrão ·
 *       S14 conf corrompida → padrão · S15 fixar app na dock pela gaveta
 *   F6  S16 gesto de baixo = gaveta (≥ 30 q/s) · S17 fechar arrastando · S18 borda esquerda = alternador · S19 dois
 *       dedos = cortina · S20 puxar a barra = cortina (≥ 30 q/s) · S21 repouso depois das animações · S22 SIGTERM < 1 s
 *   0.2 S23 hora/data da barra → Relógio/Calendário · S24 busca da gaveta: foco, filtra ao digitar, ⌫ e limpar ·
 *       S25 a gaveta reabre sem a busca (e o S5 inclui a data do relógio grande → Calendário)
 *   24/12 S26 ⌨ da barra segue o teclado de verdade (abre pelo ⌨ → teclado=1; fechado por fora, "teclado fechar"
 *       como o ✕ do svkbd → teclado=0 sozinho, sem toque) · S27 "Abrir com dois toques" na gaveta (1º toque marca e não
 *       abre, 2º abre; com dois_toques=0 abre no 1º) · o S7 toca duas vezes quando a opção está ligada
 *   F3 (0.3, 24/12, docs/36 §19; só com SOBMEDIDA_BIN = casca do teste, tudo isolado em /tmp/sobmedida-teste-iso):
 *       S28 dock com 1 toque (dois_toques=1) · S29 dock@sobmedida vence o sobmedida.conf (e no máximo 6) · S30 barra com
 *       itens ocultos (sem zona, sem desenho; o toque ali não abre teclado/Relógio) · S31 cortina personalizada (lista,
 *       só o volume, programas X-Cortina; o que não existe some) · S32 cortina.bin refeito pelo sobmedida-prep · S33
 *       botões, ✎ e ⚙ (só anotados no CORTINA_ACAO_LOG), segurar = ajustes, sem abrir o editor · S34 cortina desligada ·
 *       S35 gaveta na menu_aba (⊞ e gesto) · S36–S38 segurar um app: Pôr na dock (dock@), Pôr nos atalhos, Favoritar,
 *       Ver na Loja e Desinstalar com 2º toque (pasta falsa da Loja em MENU_LOJA_INST: nada é removido) · S39 retrato
 *       (dock, cortina, opções e repouso) · S40 repouso e RAM ≤ os da 0.2 (REF_T60/NOVO_T60/REF_PSS/NOVO_PSS do script) ·
 *       S41 cortina aberta · S43 (0.4) segurar na dock: Mover/Tirar · S44 (0.5) barra na ordem/zonas gravadas · S42 estacao.conf real intacto. O S8 gira por xrandr (o gira-tela gravaria no conf real).
 */
#include "teste-toque.h"
#include <sys/types.h>
#include <ctype.h>
#include "sm-comum.h"

static const char *EST = "/tmp/sobmedida-estado";
static char conf_arq[300], conf_guarda[320]; static int tinha_conf;
static pid_t casca; static int lancei;

static pid_t acha_casca(void) {
    DIR *d = opendir("/proc"); struct dirent *e; pid_t r = 0; char p[64], c[32];
    while (d && (e = readdir(d))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(c, sizeof c, f) && !strncmp(c, "brisa-sobmedida", 15)) {
            /* zumbi não conta (25/12: casca morta com o laço do brisa-sessao parado fica Z e o teste esperava por ela) */
            char st[300] = ""; snprintf(p, sizeof p, "/proc/%s/stat", e->d_name); FILE *g = fopen(p, "r");
            if (g) { if (!fgets(st, sizeof st, g)) st[0] = 0; fclose(g); }
            char *q = strrchr(st, ')'); if (!(q && q[1] == ' ' && q[2] == 'Z')) r = atoi(e->d_name); }
        fclose(f);
    }
    if (d) closedir(d);
    return r;
}
static long pss_kb(pid_t p) {
    char a[64], l[160]; snprintf(a, sizeof a, "/proc/%d/smaps_rollup", (int)p); FILE *f = fopen(a, "r"); long v = -1;
    while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "Pss:", 4)) v = atol(l + 4);
    if (f) fclose(f);
    return v;
}
static int filhos_de(pid_t p) {
    DIR *d = opendir("/proc"); struct dirent *e; int n = 0; char a[64], b[512];
    while (d && (e = readdir(d))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        snprintf(a, sizeof a, "/proc/%s/stat", e->d_name); FILE *f = fopen(a, "r"); if (!f) continue;
        if (fgets(b, sizeof b, f)) { char *s = strrchr(b, ')'); int pp = 0; if (s && sscanf(s + 2, "%*c %d", &pp) == 1 && pp == p) n++; }
        fclose(f);
    }
    if (d) closedir(d);
    return n;
}
static int mapas_com(pid_t p, const char *lib) {
    char a[64], l[512]; snprintf(a, sizeof a, "/proc/%d/maps", (int)p); FILE *f = fopen(a, "r"); int r = 0;
    while (f && fgets(l, sizeof l, f)) if (strstr(l, lib)) r = 1;
    if (f) fclose(f);
    return r;
}
/* zona publicada "pre=nome x y w h" (canto + tamanho) → centro */
static int zona(const char *pre, const char *nome, int *x, int *y, int *w, int *h) {
    char k[96]; int n = snprintf(k, sizeof k, "%s=%s ", pre, nome);
    for (const char *l = tt_est_buf; l && *l; ) {
        if (!strncmp(l, k, n)) { int a, b, c, d; if (sscanf(l + n, "%d %d %d %d", &a, &b, &c, &d) == 4) { *x = a + c / 2; *y = b + d / 2; if (w) *w = c; if (h) *h = d; return 1; } }
        l = strchr(l, '\n'); if (l) l++;
    }
    return 0;
}
static int toca_zona(const char *pre, const char *nome) { int x, y; tt_est_le_bruto(); if (!zona(pre, nome, &x, &y, NULL, NULL)) return 0; tt_toque(x, y); return 1; }
static int espera(const char *k, const char *v, int ms) { return tt_espera(k, v, ms); }
static int le_int(const char *k) { tt_est_le_bruto(); return atoi(tt_est(k)); }
/* (re)inicia a casca: na sessão, o laço do brisa-sessao sobe outra na hora com /tmp/.casca-troca; sem sessão, lança */
static double reinicia(void) {
    pid_t velho = acha_casca(); unlink(EST);
    double t0 = tt_agora();
    if (velho > 0 && !lancei) { FILE *f = fopen("/tmp/.casca-troca", "w"); if (f) fclose(f); kill(velho, SIGTERM); }
    else {
        if (velho > 0) { kill(velho, SIGTERM); waitpid(velho, NULL, 0); }
        const char *bin = getenv("SOBMEDIDA_BIN"); if (!bin || !*bin) bin = "brisa-sobmedida";
        pid_t p = fork(); if (p == 0) { setsid(); execlp(bin, bin, (char *)NULL); _exit(127); }
        lancei = 1;
    }
    for (int i = 0; i < 100; i++) { tt_ms(100); casca = acha_casca(); if (casca > 0 && casca != velho && access(EST, F_OK) == 0) break; }
    tt_app = casca;
    return tt_agora() - t0;
}
static void devolve_conf(void) {
    if (tinha_conf) rename(conf_guarda, conf_arq); else unlink(conf_arq);
}
static void grava(const char *arq, const char *txt) { FILE *f = fopen(arq, "w"); if (f) { fputs(txt, f); fclose(f); } }
static int arq_tem(const char *arq, const char *s) {
    FILE *f = fopen(arq, "r"); char b[4096]; size_t n = 0; if (f) { n = fread(b, 1, sizeof b - 1, f); fclose(f); } b[n] = 0; return strstr(b, s) != NULL;
}
static int cpu_repouso(int seg, long *forks) {
    /* 24/12: janela sem a virada do minuto (a casca redesenha relógio e barra nela; medir com ou sem ela era sorte) */
    { time_t t = time(NULL); struct tm a; localtime_r(&t, &a); if (a.tm_sec + seg + 2 >= 60) tt_ms((61 - a.tm_sec) * 1000 + 500); }
    long t0 = tt_cpu_ticks(casca), f0 = tt_forks(); tt_ms(seg * 1000); *forks = tt_forks() - f0; return (int)(tt_cpu_ticks(casca) - t0);
}
/* dois dedos pelo uinput (slots 0 e 1) */
static void dois_dedos(int x0, int y0, int x1, int y1) {
    int a, b, c, d; tt_bruto(x0, y0, &a, &b); tt_bruto(x1, y1, &c, &d);
    tt_emite(EV_ABS, ABS_MT_SLOT, 0); tt_emite(EV_ABS, ABS_MT_TRACKING_ID, ++tt_tid); tt_emite(EV_ABS, ABS_MT_POSITION_X, a); tt_emite(EV_ABS, ABS_MT_POSITION_Y, b);
    tt_emite(EV_KEY, BTN_TOUCH, 1); tt_emite(EV_ABS, ABS_X, a); tt_emite(EV_ABS, ABS_Y, b); tt_syn(); tt_ms(40);
    tt_emite(EV_ABS, ABS_MT_SLOT, 1); tt_emite(EV_ABS, ABS_MT_TRACKING_ID, ++tt_tid); tt_emite(EV_ABS, ABS_MT_POSITION_X, c); tt_emite(EV_ABS, ABS_MT_POSITION_Y, d); tt_syn();
    tt_ms(150);
    tt_emite(EV_ABS, ABS_MT_SLOT, 1); tt_emite(EV_ABS, ABS_MT_TRACKING_ID, -1); tt_syn(); tt_ms(30);
    tt_emite(EV_ABS, ABS_MT_SLOT, 0); tt_emite(EV_ABS, ABS_MT_TRACKING_ID, -1); tt_emite(EV_KEY, BTN_TOUCH, 0); tt_syn();
    tt_ms(500);
}
static void longo(int x, int y) { tt_baixa(x, y); tt_ms(1100); tt_sobe(); tt_ms(400); }
static int cmd_linha(const char *c, char *o, int n) { FILE *f = popen(c, "r"); o[0] = 0; if (!f) return 0; if (!fgets(o, n, f)) o[0] = 0; pclose(f); o[strcspn(o, "\n")] = 0; return 1; }
/* ---- F3 (24/12): isolamento. Com SOBMEDIDA_BIN o teste sobe a casca dele (no tablet o laço do brisa-sessao fica parado,
   docs/30) e tudo vai para ISO: estacao.conf (cópia sem as chaves da tela inicial, interface=sobmedida), sobmedida.conf,
   registro da cortina (nada executa), pasta falsa da Loja; o estacao.conf real é conferido byte a byte no fim (S42). */
#define ISO "/tmp/sobmedida-teste-iso"
static int isolado; static char *real_antes, real_arq[300];
static const char *conf_teste(void) { const char *e = getenv("EST_CONF"); return e && *e ? e : real_arq; }
static void copia(const char *de, const char *para) {
    FILE *a = fopen(de, "rb"), *b = a ? fopen(para, "wb") : NULL; char buf[4096]; size_t n;
    while (a && b && (n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b);
    if (a) fclose(a);
    if (b) fclose(b);
}
static void isola(void) {
    snprintf(real_arq, sizeof real_arq, "%s", access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf");
    const char *bin = getenv("SOBMEDIDA_BIN"); if (!bin || !*bin) return;
    isolado = 1; real_antes = tt_le_arq(real_arq);
    tt_rm_rf(ISO); mkdir(ISO, 0755); mkdir(ISO "/loja-inst", 0755); mkdir(ISO "/apps", 0755); mkdir(ISO "/cortina-ico", 0755);
    const char *src = getenv("EST_CONF"); char *orig = tt_le_arq(src && *src ? src : real_arq);
    static const char *K[] = {"dock", "dock_pos", "dock_alinha", "dock_cel", "barra_esq", "barra_centro", "barra_dir", "grade", "grade_nomes",
                              "cortina", "cortina_controles", "cortina_ligada", "menu_aba", "menu_aba_ultima", "interface", NULL};
    FILE *o = fopen(ISO "/estacao.conf", "w");
    for (char *l = orig, *nx; l && *l; l = nx) {
        nx = strchr(l, '\n'); if (nx) *nx++ = 0;
        size_t n = strcspn(l, "@="); int fora = 0;
        for (int i = 0; K[i]; i++) if (strlen(K[i]) == n && !strncmp(l, K[i], n) && (l[n] == '@' || l[n] == '=')) fora = 1;
        if (!fora && o && *l) fprintf(o, "%s\n", l);
    }
    if (o) { fprintf(o, "interface=sobmedida\n"); fclose(o); }
    free(orig);
    setenv("EST_CONF", ISO "/estacao.conf", 1); setenv("EST_INTERFACE", "sobmedida", 1);
    setenv("SOBMEDIDA_CONF", ISO "/sobmedida.conf", 1); setenv("EST_SEM_AVISO_CASCA", "1", 1);
    setenv("CORTINA_ACAO_LOG", ISO "/cortina.log", 1); setenv("CORTINA_SEM_SYSFS", "1", 1);
    setenv("MENU_LOJA_INST", ISO "/loja-inst", 1);
    setenv("CORTINA_APPS", ISO "/apps:/usr/share/applications:/mnt/sd/loja/raiz/usr/share/applications", 1);
    setenv("CORTINA_ICONES", ISO "/cortina-ico:/usr/share/estacao/cortina:/mnt/sd/loja/raiz/usr/share/estacao/cortina", 1);
    FILE *g = fopen(ISO "/apps/teste-ct.desktop", "w");
    if (g) { fputs("[Desktop Entry]\nName=Teste da cortina\nExec=abre-teste-ct\nX-Cortina=1\nX-Cortina-Nome=TesteCT\nType=Application\n", g); fclose(g); }
    copia("/usr/share/estacao/cortina/xterm.png", ISO "/cortina-ico/teste-ct.png");
}
/* troca chave=valor no estacao.conf (valor NULL = tira a linha); devolve o valor antigo ("" = não havia) */
static const char *conf_troca(const char *k, const char *v) {
    static char velho[128]; char arq[300], tmp[320], l[400]; size_t n = strlen(k); velho[0] = 0;
    snprintf(arq, sizeof arq, "%s", conf_teste());
    snprintf(tmp, sizeof tmp, "%s.teste", arq); FILE *f = fopen(arq, "r"), *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return velho; }
    if (f) { while (fgets(l, sizeof l, f)) { if (!strncmp(l, k, n) && l[n] == '=') { snprintf(velho, sizeof velho, "%s", l + n + 1); velho[strcspn(velho, "\n")] = 0; } else fputs(l, o); } fclose(f); }
    if (v) fprintf(o, "%s=%s\n", k, v);
    fclose(o); rename(tmp, arq); return velho;
}

/* ---- F3: retrato sem o gira-tela no modo isolado (ele grava tela_rotacao no conf real e mexe na sessão) ---- */
static int pode_girar(void) { return !(getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) && (isolado || !access("/usr/bin/gira-tela", X_OK)); }
static int gira(const char *o) {
    int dir = strcmp(o, "normal") != 0; char c[300];
    if (isolado) snprintf(c, sizeof c, "xrandr -o %s && xinput set-prop silead_ts 'Coordinate Transformation Matrix' %s", dir ? "right" : "normal",
                          dir ? "0 1 0 -1 0 1 0 0 1" : "1 0 0 0 1 0 0 0 1");
    else snprintf(c, sizeof c, "gira-tela %s > /dev/null 2>&1", o);
    tt_roda_limpo(c); tt_ms(3500); tt_est_le();
    int w = le_int("W"), h = le_int("H"); if (w > 0 && h > 0) { tt_W = w; tt_H = h; }
    tt_remapeia(); return tt_W < tt_H;
}
static void f3_hup(void) { kill(casca, SIGHUP); tt_ms(900); tt_est_le(); }
/* apps da dock (zonas app= dentro do bloco=dock), sem o "apps" */
static int dock_apps(char nm[][64], int max, int *xs, int *ys) {
    tt_est_le_bruto(); int cx, cy, w, h, n = 0; if (!zona("bloco", "dock", &cx, &cy, &w, &h)) return 0;
    int x0 = cx - w / 2, y0 = cy - h / 2;
    for (const char *l = tt_est_buf; l && *l && n < max; ) {
        char nome[64]; int a, b, c, d;
        if (sscanf(l, "app=%63s %d %d %d %d", nome, &a, &b, &c, &d) == 5 && a + c / 2 >= x0 && a + c / 2 < x0 + w && b + d / 2 >= y0 && b + d / 2 < y0 + h && strcmp(nome, "apps")) {
            snprintf(nm[n], 64, "%s", nome); xs[n] = a + c / 2; ys[n] = b + d / 2; n++; }
        l = strchr(l, '\n'); if (l) l++;
    }
    return n;
}
/* zona da cortina "ct <id> cx cy w h on" */
static int ct_zona(const char *id, int *x, int *y, int *w, int *h) {
    char k[64]; int n = snprintf(k, sizeof k, "ct %s ", id);
    for (const char *l = tt_est_buf; l && *l; ) {
        if (!strncmp(l, k, n)) { int a, b, c, d; if (sscanf(l + n, "%d %d %d %d", &a, &b, &c, &d) == 4) { *x = a; *y = b; if (w) *w = c; if (h) *h = d; return 1; } }
        l = strchr(l, '\n'); if (l) l++;
    }
    return 0;
}
static int puxa_cortina(void) { tt_arrasta(tt_W / 2, 15, tt_W / 2, 200, 300); return espera("cortina", "1", 2500); }
static int toca_ct(const char *id) { int x, y; tt_est_le_bruto(); if (!ct_zona(id, &x, &y, NULL, NULL)) return 0; tt_toque(x, y); tt_ms(300); return 1; }
static int log_tem(const char *s) { char *b = tt_le_arq(ISO "/cortina.log"); int r = b && strstr(b, s); free(b); return r; }
/* quadro da casca (SIGUSR2): quantos pixels do retângulo diferem do 1º (0 = de uma cor só; -1 = sem quadro) */
static int quadro_dif(int x0, int y0, int x1, int y1) {
    unlink("/tmp/sobmedida-quadro.raw"); kill(casca, SIGUSR2);
    for (int i = 0; i < 40 && access("/tmp/sobmedida-quadro.raw", F_OK); i++) tt_ms(100);
    FILE *f = fopen("/tmp/sobmedida-quadro.raw", "rb"); if (!f) return -1;
    int W = le_int("W"), dif = 0; uint32_t ref = 0, *l = malloc((size_t)W * 4); if (!l) { fclose(f); return -1; }
    for (int y = y0; y < y1; y++) {
        if (fseek(f, ((long)y * W) * 4, SEEK_SET) || fread(l, 4, W, f) != (size_t)W) { dif = -1; break; }
        for (int x = x0; x < x1; x++) { uint32_t p = l[x] & 0xffffff; if (y == y0 && x == x0) ref = p; else if (p != ref) dif++; }
    }
    free(l); fclose(f); return dif;
}
/* cortina.bin: magia, nº de ícones, programas presentes e pixels do ícone do programa de teste */
static int cortina_bin(const char *arq, int *n, int *tem_ct, int *tem_calc, int *pix_ct) {
    *n = *tem_ct = *tem_calc = *pix_ct = 0; FILE *f = fopen(arq, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long t = ftell(f); fseek(f, 0, SEEK_SET); unsigned char *b = malloc(t > 0 ? t : 1);
    int ok = b && fread(b, 1, t, f) == (size_t)t && t >= (long)sizeof(sm_ctcab); fclose(f);
    if (ok) { sm_ctcab *c = (sm_ctcab *)b; ok = !memcmp(c->magia, SM_CT_MAGIA, 8) && c->tam == SM_CTI; *n = c->n;
        sm_ctent *e = (sm_ctent *)(b + sizeof(sm_ctcab));
        for (int i = 0; ok && i < c->n && (long)(sizeof(sm_ctcab) + (i + 1) * sizeof(sm_ctent)) <= t; i++) {
            if (!strcmp(e[i].id, "app:calculadora")) *tem_calc = 1;
            if (!strcmp(e[i].id, "app:teste-ct")) { *tem_ct = 1; if (e[i].off + SM_CTI * SM_CTI <= (uint32_t)t) for (int k = 0; k < SM_CTI * SM_CTI; k++) if (b[e[i].off + k] > 32) (*pix_ct)++; }
        } }
    free(b); return ok;
}
/* um ponto do fundo da tela inicial (sem zona) */
static void ponto_livre(int *px, int *py) {
    tt_est_le(); int xx, yy, ww, hh; *px = tt_W / 2; *py = tt_H / 2 + 30;
    for (int t = 0; t < 40; t++) {
        int cx = 30 + (t % 8) * (tt_W - 60) / 7, cy = 60 + (t / 8) * (tt_H - 120) / 4, livre = 1;
        for (const char *l = tt_est_buf; l && *l; ) { char pre[8], nome[64]; if (sscanf(l, "%7[a-z]=%63s %d %d %d %d", pre, nome, &xx, &yy, &ww, &hh) == 6 && (!strcmp(pre, "app") || !strcmp(pre, "z") || !strcmp(pre, "bloco")) && cx >= xx - 10 && cx < xx + ww + 10 && cy >= yy - 10 && cy < yy + hh + 10) livre = 0; l = strchr(l, '\n'); if (l) l++; }
        if (livre) { *px = cx; *py = cy; return; }
    }
}
/* mapp visíveis por inteiro (abaixo dos chips e acima da faixa de baixo) */
static int mapps(char nm[][64], int max, int *xs, int *ys) {
    tt_est_le(); int n = 0;
    for (const char *l = tt_est_buf; l && *l && n < max; ) {
        char nome[64]; int a, b, c, d;
        if (sscanf(l, "mapp=%63s %d %d %d %d", nome, &a, &b, &c, &d) == 5 && d > 60 && b > 120 && b + d < tt_H - 40) { snprintf(nm[n], 64, "%s", nome); xs[n] = a + c / 2; ys[n] = b + d / 2; n++; }
        l = strchr(l, '\n'); if (l) l++;
    }
    return n;
}
static int conf_tem_linha(const char *arq, const char *linha) {   /* linha inteira (k=v) no arquivo */
    char *b = tt_le_arq(arq); if (!b) return 0; int r = 0; size_t n = strlen(linha);
    for (char *l = b; l && *l; ) { if (!strncmp(l, linha, n) && (l[n] == '\n' || !l[n])) r = 1; l = strchr(l, '\n'); if (l) l++; }
    free(b); return r;
}
static int lista_tem(const char *lista, const char *item) { char a[1200], k[100]; snprintf(a, sizeof a, ",%s,", lista); snprintf(k, sizeof k, ",%s,", item); return strstr(a, k) != NULL; }
static const char *conf_val(const char *arq, const char *k) {   /* valor da chave k no arquivo ("" se não há) */
    static char v[1100]; v[0] = 0; char *b = tt_le_arq(arq); size_t n = strlen(k);
    for (char *l = b; l && *l; ) { if (!strncmp(l, k, n) && l[n] == '=') { size_t m = strcspn(l + n + 1, "\n"); snprintf(v, sizeof v, "%.*s", (int)m, l + n + 1); } l = strchr(l, '\n'); if (l) l++; }
    free(b); return v;
}
static double ref_env(const char *k) { const char *e = getenv(k); return e && *e ? atof(e) : -1; }
static void fecha_tudo(void) {   /* volta à tela inicial: sem gaveta, editor ou cortina */
    tt_est_le_bruto();
    if (!strcmp(tt_est("cortina"), "1")) { tt_toque(tt_W / 2, tt_H - 6); espera("cortina", "0", 2000); }
    if (!strcmp(tt_est("modo"), "editor")) { toca_zona("z", "cancelar"); espera("modo", "inicio", 2000); }
    if (!strcmp(tt_est("modo"), "menu")) { if (!strcmp(tt_est("popup"), "-1")) toca_zona("z", "fechar"); else { tt_toque(10, tt_H - 10); tt_ms(300); toca_zona("z", "fechar"); } espera("modo", "inicio", 2000); }
}
int main(void) {
    signal(SIGPIPE, SIG_IGN);
    grava("/tmp/sobmedida-teste.on", "1"); grava("/tmp/sobmedida-seco", "1");
    isola();   /* F3: EST_CONF e cia. ANTES de qualquer leitura de conf (e antes de subir a casca) */
    if (!tt_inicia("sobmedida")) return 1;
    tt_anota("modo: %s\n", isolado ? "isolado (" ISO ")" : "sessão (conf real; F3 pulada)");
    if (isolado && !access("/usr/bin/teclado", X_OK)) { tt_roda_limpo("teclado fechar > /dev/null 2>&1"); tt_ms(800); }   /* começa sem teclado na tela */
    snprintf(tt_estado, sizeof tt_estado, "%s", EST);
    int REP = getenv("REPOUSO") ? atoi(getenv("REPOUSO")) : 10; if (REP < 4) REP = 4;
    /* conf do usuário guardada */
    { const char *e = getenv("SOBMEDIDA_CONF"); if (e && *e) snprintf(conf_arq, sizeof conf_arq, "%s", e);
      else snprintf(conf_arq, sizeof conf_arq, "%s", access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/sobmedida.conf" : "/tmp/sobmedida.conf");
      snprintf(conf_guarda, sizeof conf_guarda, "%s.teste-guarda", conf_arq); tinha_conf = rename(conf_arq, conf_guarda) == 0; }

    /* ------------------------------------------------ F4 núcleo */
    double ts[3]; int pr[3];
    for (int i = 0; i < 3; i++) { ts[i] = reinicia(); tt_ms(600); pr[i] = le_int("pronto_ms"); }
    int pm = pr[0] < pr[1] ? (pr[1] < pr[2] ? pr[1] : (pr[0] < pr[2] ? pr[2] : pr[0])) : (pr[0] < pr[2] ? pr[0] : (pr[1] < pr[2] ? pr[2] : pr[1]));
    tt_est_le();
    int jw = 0; Window wv[4]; jw = tt_janelas_classe("brisa-sobmedida", wv, 4);
    int leve = casca > 0 && !mapas_com(casca, "libcairo") && !mapas_com(casca, "libX11.so") && !mapas_com(casca, "libfontconfig") && !mapas_com(casca, "libpng");
    tt_passo("S1", "casca no ar: área de trabalho + barra, só libxcb (sem cairo/Xlib/fontconfig/libpng)", casca > 0 && jw >= 2 && leve,
             "pid %d, %d janelas, versão %s, fonte %s, %s ícones", (int)casca, jw, tt_est("versao"), tt_est("fonte"), tt_est("icones"));
    tt_passo("S2", "abrir < 200 ms (mediana de 3 partidas; até o 1º quadro no X)", pm > 0 && pm < 200,
             "pronto %d / %d / %d ms; processo novo em %.0f / %.0f / %.0f ms; prep %s ms", pr[0], pr[1], pr[2], ts[0] * 1000, ts[1] * 1000, ts[2] * 1000, tt_est("prep_ms"));
    tt_ms(1500); long pss = pss_kb(casca);
    tt_passo("S3", "RAM (PSS) < 4 MB", pss > 0 && pss < 4096, "PSS %ld KB, RSS %ld KB", pss, tt_rss_kb(casca));
    long fk; int tq = cpu_repouso(REP, &fk); int fi = filhos_de(casca);
    tt_passo("S4", "repouso: casca sem processos filhos e ≤ 2 tiques", tq <= 2 && fi == 0, "%d tiques em %d s, %d filhos, forks do sistema %ld", tq, REP, fi, fk);
    /* S5 toque em todos os cartões (modo seco) */
    tt_est_le(); int nc = 0, ok5 = 0; char ruins[300] = "";
    for (const char *l = tt_est_buf; l && *l; ) {
        char pre[8] = "", nome[64] = ""; int x, y, w, h;
        if (sscanf(l, "%7[a-z]=%63s %d %d %d %d", pre, nome, &x, &y, &w, &h) == 6 && (!strcmp(pre, "app") || (!strcmp(pre, "z") && (strstr(nome, "bateria") || strstr(nome, "wifi") || strstr(nome, "alarme") || strstr(nome, "memoria") || !strcmp(nome, "relogio") || !strcmp(nome, "calendario"))))) {
            if (strcmp(nome, "apps")) {
                nc++; int t0 = le_int("toques"); tt_toque(x + w / 2, y + h / 2); tt_ms(200); tt_est_le_bruto();
                const char *u = tt_est("ultimo_app"); int ok = le_int("toques") > t0 && (strstr(u, nome) != NULL);
                ok5 += ok; if (!ok && strlen(ruins) < 250) { strcat(ruins, " "); strcat(ruins, nome); }
                tt_est_le_bruto();
            }
        }
        l = strchr(l, '\n'); if (l) l++;
    }
    tt_passo("S5", "toque em todos os cartões (dock, atalhos, widgets, relógio) chega ao app certo", nc > 0 && ok5 == nc, "%d de %d%s%s", ok5, nc, ruins[0] ? "; falharam:" : "", ruins);
    /* S6 ⊞ abre a gaveta */
    tt_toque(30, 20); int m6 = espera("modo", "menu", 3000);
    tt_passo("S6", "⊞ da barra abre a gaveta de apps (animação ≥ 30 q/s)", m6 && atof(tt_est("anim_fps")) >= 30, "modo=%s, %s q/s, %s apps", tt_est("modo"), tt_est("anim_fps"), tt_est("menu_apps"));
    tt_png("gaveta");
    /* S7 categoria, rolar, abrir */
    int ok7 = 0; char det7[200] = "";
    if (m6) {
        tt_est_le(); int x, y; const char *cat = NULL; static char c2[64];
        for (const char *l = tt_est_buf; l && *l; ) { char nome[64]; int a, b, c, d; if (sscanf(l, "cat=%63s %d %d %d %d", nome, &a, &b, &c, &d) == 5 && strcmp(nome, "Todos")) { snprintf(c2, sizeof c2, "%s", nome); cat = c2; break; } l = strchr(l, '\n'); if (l) l++; }
        int okc = 0, oks = 0, oka = 0;
        if (cat && toca_zona("cat", cat)) okc = espera("categoria", cat, 2000);
        toca_zona("cat", "Todos"); espera("categoria", "Todos", 2000);
        int s0 = le_int("scroll"); tt_arrasta(tt_W / 2, tt_H - 30, tt_W / 2, tt_H - 200, 300); tt_ms(300); oks = le_int("scroll") > s0 || le_int("menu_apps") <= 12;
        tt_est_le(); char app[64] = ""; for (const char *l = tt_est_buf; l && *l; ) { int a, b, c, d; if (sscanf(l, "mapp=%63s %d %d %d %d", app, &a, &b, &c, &d) == 5 && d > 60) break; app[0] = 0; l = strchr(l, '\n'); if (l) l++; }
        if (app[0] && zona("mapp", app, &x, &y, NULL, NULL)) { tt_toque(x, y);
            if (le_int("dois_toques")) { espera("marcado", app, 1500); tt_ms(250); tt_toque(x, y); }   /* 24/12: 1º toque marca, 2º abre */
            oka = espera("modo", "inicio", 2000) && !strcmp(tt_est("ultimo_app"), app); }
        ok7 = okc && oks && oka; snprintf(det7, sizeof det7, "categoria %s=%d, rolou=%d (scroll %d), abriu «%s»=%d", cat ? cat : "?", okc, oks, le_int("scroll"), app, oka);
    }
    tt_passo("S7", "gaveta: trocar categoria, rolar e abrir um app (fecha a gaveta)", ok7, "%s", det7);
    fecha_tudo();
    /* S8 retrato */
    if (!pode_girar()) tt_pula("S8", "retrato", "RETRATO=0 ou sem gira-tela");
    else {
        gira("direita");
        int W = le_int("W"), H = le_int("H"), ok = W < H, n = 0, x, y, w, h;
        for (const char *l = tt_est_buf; l && *l; ) { char pre[8], nome[64]; if (sscanf(l, "%7[a-z]=%63s %d %d %d %d", pre, nome, &x, &y, &w, &h) == 6 && (!strcmp(pre, "app") || !strcmp(pre, "z"))) { n++; if (x < 0 || y < 0 || x + w > W || y + h > H || w < 44 || h < 44) ok = 0; } l = strchr(l, '\n'); if (l) l++; }
        tt_png("retrato");
        tt_passo("S8", "retrato: casca na largura nova, alvos ≥ 44 px dentro da tela", ok && n > 0, "tela %dx%d, %d alvos", W, H, n);
        gira("normal");
    }
    /* S9 captura × quadro da casca */
    {
        tt_est_le(); kill(casca, SIGUSR2); tt_ms(800);
        char c[300], r[64] = ""; tt_png("captura");
        snprintf(c, sizeof c, "sobmedida-prep png /tmp/sobmedida-quadro.raw %d %d %s/quadro.png > /dev/null 2>&1 && sobmedida-prep compara %s/quadro.png %s/%02d-captura.png", tt_W, tt_H, tt_dir, tt_dir, tt_dir, tt_n);
        cmd_linha(c, r, sizeof r); double dif = r[0] ? atof(r) : 100;
        tt_passo("S9", "captura da tela igual ao quadro da casca (< 3% dos pixels)", r[0] && dif < 3, "%.2f%% diferentes", dif);
    }
    /* ------------------------------------------------ F5 personalização */
    tt_est_le(); int bx = tt_W / 2, by = tt_H / 2 + 30, xx, yy, ww, hh;
    /* um ponto de fundo: entre os blocos (sem zona) */
    for (int t = 0; t < 40; t++) {
        int cx = 30 + (t % 8) * (tt_W - 60) / 7, cy = 60 + (t / 8) * (tt_H - 120) / 4, livre = 1;
        for (const char *l = tt_est_buf; l && *l; ) { char pre[8], nome[64]; if (sscanf(l, "%7[a-z]=%63s %d %d %d %d", pre, nome, &xx, &yy, &ww, &hh) == 6 && (!strcmp(pre, "app") || !strcmp(pre, "z")) && cx >= xx - 10 && cx < xx + ww + 10 && cy >= yy - 10 && cy < yy + hh + 10) livre = 0; l = strchr(l, '\n'); if (l) l++; }
        if (livre) { bx = cx; by = cy; break; }
    }
    longo(bx, by); int ed = espera("modo", "editor", 3000);
    tt_passo("S10", "segurar o fundo abre o editor", ed, "toque longo em %d,%d; modo=%s", bx, by, tt_est("modo"));
    tt_png("editor");
    int ok11 = 0; char det11[300] = "";
    if (ed) {
        toca_zona("z", "liga-widgets"); toca_zona("z", "sobe-dock"); toca_zona("z", "relogio-G"); toca_zona("z", "cor-verde"); toca_zona("z", "fundo-degrade");
        toca_zona("z", "salvar"); int vi = espera("modo", "inicio", 3000); tt_est_le();
        const char *b = tt_est("blocos");
        int pos_dock = strstr(b, "dock") ? (int)(strstr(b, "dock") - b) : -1, pos_at = strstr(b, "atalhos") ? (int)(strstr(b, "atalhos") - b) : -1;
        ok11 = vi && strstr(b, "widgets:0") && pos_dock >= 0 && pos_dock < pos_at && !strcmp(tt_est("relogio"), "G") && !strcmp(tt_est("cor"), "verde") &&
               !strcmp(tt_est("fundo"), "degrade") && !strstr(tt_est_buf, "bloco=widgets") && arq_tem(conf_arq, "widgets:0") && arq_tem(conf_arq, "cor=verde");
        snprintf(det11, sizeof det11, "blocos=%s relógio=%s cor=%s fundo=%s; conf gravada=%d", b, tt_est("relogio"), tt_est("cor"), tt_est("fundo"), arq_tem(conf_arq, "cor=verde"));
    }
    tt_passo("S11", "editor: desligar widgets, subir a dock, relógio G, cor verde, fundo degradê e Salvar", ok11, "%s", det11);
    tt_png("personalizada");
    reinicia(); tt_ms(500); tt_est_le();
    tt_passo("S12", "a personalização continua depois de reabrir a casca", !strcmp(tt_est("cor"), "verde") && strstr(tt_est("blocos"), "widgets:0") && !strcmp(tt_est("conf"), "ok"),
             "conf=%s cor=%s blocos=%s", tt_est("conf"), tt_est("cor"), tt_est("blocos"));
    longo(bx, by); int ok13 = 0;
    if (espera("modo", "editor", 3000)) { toca_zona("z", "padrao"); toca_zona("z", "salvar"); espera("modo", "inicio", 3000); tt_est_le();
        ok13 = !strcmp(tt_est("cor"), "azul") && strstr(tt_est("blocos"), "widgets:1") && !strcmp(tt_est("relogio"), "M"); }
    tt_passo("S13", "Padrão + Salvar volta ao desenho de fábrica", ok13, "cor=%s blocos=%s relógio=%s", tt_est("cor"), tt_est("blocos"), tt_est("relogio"));
    grava(conf_arq, "\x01\x02 lixo\nblocos=@@@\nqualquer coisa\n=\n"); char r14[64] = ""; cmd_linha("brisa-sobmedida --conf 2>/dev/null", r14, sizeof r14);
    reinicia(); tt_ms(500); tt_est_le();
    tt_passo("S14", "sobmedida.conf corrompido: casca sobe com o padrão (sem apagar o arquivo)", casca > 0 && !strcmp(tt_est("conf"), "corrompida") && strstr(tt_est("blocos"), "relogio:1") && access(conf_arq, F_OK) == 0,
             "--conf=%s; estado conf=%s blocos=%s", r14, tt_est("conf"), tt_est("blocos"));
    unlink(conf_arq); reinicia(); tt_ms(500);
    /* S15 fixar app na dock pela gaveta (segurar o app) */
    {
        tt_est_le(); char *ini = strdup(tt_est_buf ? tt_est_buf : "");   /* a dock de agora (na gaveta o estado só tem a gaveta) */
        tt_toque(30, 20); int ok = 0; char app[64] = "", det[200] = "";
        if (espera("modo", "menu", 3000)) {
            tt_est_le(); int x, y;
            /* um app que ainda não está na dock */
            for (const char *l = tt_est_buf; l && *l; ) { int a, b, c, d; char n2[64]; if (sscanf(l, "mapp=%63s %d %d %d %d", n2, &a, &b, &c, &d) == 5 && d > 60) { char k[80]; snprintf(k, sizeof k, "\napp=%s ", n2); if (!strstr(ini, k)) { snprintf(app, sizeof app, "%s", n2); break; } } l = strchr(l, '\n'); if (l) l++; }
            if (app[0] && zona("mapp", app, &x, &y, NULL, NULL)) {
                longo(x, y); tt_ms(300); tt_est_le(); int pp = strcmp(tt_est("popup"), "-1") != 0;
                toca_zona("z", "dock"); tt_ms(300);
                int na = arq_tem(conf_arq, app);
                toca_zona("z", "fechar"); espera("modo", "inicio", 2000); tt_est_le(); char k2[80]; snprintf(k2, sizeof k2, "\napp=%s ", app);
                ok = pp && na && strstr(tt_est_buf, k2) != NULL;
                snprintf(det, sizeof det, "app %s: popup=%d, no conf=%d, na dock=%d", app, pp, na, strstr(tt_est_buf, k2) != NULL);
            } else snprintf(det, sizeof det, "nenhum app fora da dock na gaveta");
        }
        free(ini);
        tt_passo("S15", "segurar um app na gaveta e pôr na dock", ok, "%s", det);
        unlink(conf_arq); reinicia(); tt_ms(500); fecha_tudo();
    }
    /* ------------------------------------------------ 0.2: hora/data da barra e busca da gaveta */
    {   /* S23: na tela inicial (relógio grande ligado) a barra só tem a hora; na gaveta, hora e data (W ≥ 600) */
        int t0 = le_int("toques"), okh = 0, okd = 1; char det[200] = "";
        if (toca_zona("zona", "hora")) { tt_ms(300); tt_est_le_bruto(); okh = le_int("toques") > t0 && !strcmp(tt_est("ultimo_app"), "relogio"); }
        tt_toque(30, 20); espera("modo", "menu", 3000); tt_ms(200); tt_est_le_bruto(); int x, y;
        if (zona("zona", "data", &x, &y, NULL, NULL)) { t0 = le_int("toques"); tt_toque(x, y); tt_ms(300); tt_est_le_bruto();
            okd = le_int("toques") > t0 && !strcmp(tt_est("ultimo_app"), "calendario"); snprintf(det, sizeof det, "hora → %s; data → %s", okh ? "relogio" : "?", tt_est("ultimo_app")); }
        else snprintf(det, sizeof det, "hora → %s; data fora da barra (tela estreita)", okh ? "relogio" : "?");
        tt_passo("S23", "tocar na hora da barra abre o Relógio e na data o Calendário", okh && okd, "%s", det);
    }
    {   /* S24: busca (a gaveta está aberta do S23) */
        int ok = 0; char det[300] = ""; tt_est_le_bruto();
        if (strcmp(tt_est("modo"), "menu")) { tt_toque(30, 20); espera("modo", "menu", 3000); }
        tt_est_le_bruto(); int n0 = le_int("menu_apps"), x, y, foco = 0, nfil = -1, primeiro_ok = 0, nback = -1, nlimpa = -1;
        if (toca_zona("z", "busca")) {
            foco = espera("busca_foco", "1", 2000);
            tt_ms(900);   /* o "teclado mostrar" devolve o foco à janela ativa em 0,5 s; a casca retoma em 0,8 s */
            const char *txt = "config";
            for (const char *c = txt; *c; c++) { KeyCode kc = XKeysymToKeycode(tt_d, (KeySym)*c); XTestFakeKeyEvent(tt_d, kc, True, 0); XTestFakeKeyEvent(tt_d, kc, False, 0); XFlush(tt_d); tt_ms(120); }
            tt_ms(300); tt_est_le_bruto(); nfil = le_int("menu_apps");
            char p1[64] = ""; for (const char *l = tt_est_buf; l && *l; ) { int a, b, c2, d; if (sscanf(l, "mapp=%63s %d %d %d %d", p1, &a, &b, &c2, &d) == 5) break; p1[0] = 0; l = strchr(l, '\n'); if (l) l++; }
            primeiro_ok = strstr(p1, "configuracoes") != NULL;
            KeyCode bs = XKeysymToKeycode(tt_d, XK_BackSpace); for (int i = 0; i < 6; i++) { XTestFakeKeyEvent(tt_d, bs, True, 0); XTestFakeKeyEvent(tt_d, bs, False, 0); XFlush(tt_d); tt_ms(80); }
            tt_ms(300); nback = le_int("menu_apps");
            for (const char *c = "zzqx"; *c; c++) { KeyCode kc = XKeysymToKeycode(tt_d, (KeySym)*c); XTestFakeKeyEvent(tt_d, kc, True, 0); XTestFakeKeyEvent(tt_d, kc, False, 0); XFlush(tt_d); tt_ms(80); }
            tt_ms(300); int nzz = le_int("menu_apps"); tt_png("busca");
            if (zona("z", "busca-limpa", &x, &y, NULL, NULL)) { tt_toque(x, y); tt_ms(300); nlimpa = le_int("menu_apps"); }
            ok = foco && nfil > 0 && nfil < n0 && primeiro_ok && nback == n0 && nzz == 0 && nlimpa == n0;
            snprintf(det, sizeof det, "foco=%d; «config» → %d de %d apps (1º %s); ⌫ → %d; «zzqx» → %d; limpar → %d; busca=«%s»", foco, nfil, n0, p1, nback, nzz, nlimpa, tt_est("busca"));
        } else snprintf(det, sizeof det, "zona da busca não publicada");
        tt_passo("S24", "busca da gaveta: toque no campo dá foco, filtra enquanto digita, ⌫ e limpar voltam a lista", ok, "%s", det);
    }
    {   /* S25: digitar, fechar pelo ✕ e reabrir: sem busca, lista inteira, sem foco */
        tt_est_le_bruto(); int n0 = le_int("menu_apps");
        KeyCode kc = XKeysymToKeycode(tt_d, XK_n); XTestFakeKeyEvent(tt_d, kc, True, 0); XTestFakeKeyEvent(tt_d, kc, False, 0); XFlush(tt_d); tt_ms(300);
        tt_est_le_bruto(); char b1[96]; snprintf(b1, sizeof b1, "%s", tt_est("busca"));
        toca_zona("z", "fechar"); espera("modo", "inicio", 2000); tt_toque(30, 20); espera("modo", "menu", 3000); tt_ms(200); tt_est_le_bruto();
        int ok = !strcmp(b1, "n") && !tt_est("busca")[0] && le_int("busca_foco") == 0;
        tt_passo("S25", "fechar a gaveta com busca e reabrir: lista inteira, sem foco", ok, "antes «%s» (%d apps); depois «%s», foco=%s, %s apps", b1, n0, tt_est("busca"), tt_est("busca_foco"), tt_est("menu_apps"));
        fecha_tudo();
    }
    /* ------------------------------------------------ 24/12: ⌨ segue o teclado; dois toques na gaveta */
    {   /* S26 */
        system("teclado fechar 2>/dev/null"); tt_ms(1500); tt_est_le_bruto(); int t0 = le_int("teclado"), ab = 0, fe = 0; double ms = -1;
        if (toca_zona("zona", "teclado")) ab = espera("teclado", "1", 4000);
        tt_png("teclado-aberto");
        if (ab) { tt_ms(800); double t1 = tt_agora(); system("teclado fechar 2>/dev/null"); fe = espera("teclado", "0", 3000); ms = (tt_agora() - t1) * 1000; }
        tt_png("teclado-fechado");
        tt_passo("S26", "⌨ da barra segue o teclado: verde ao abrir, volta sozinho quando o teclado é fechado por fora", ab && fe && t0 == 0,
                 "antes=%d, abriu=%d, fechado por fora → 0 em %.0f ms (%d)", t0, ab, ms, fe);
        system("teclado fechar 2>/dev/null"); tt_ms(500);
    }
    {   /* S27 */
        char velho[128]; snprintf(velho, sizeof velho, "%s", conf_troca("dois_toques", "1")); kill(casca, SIGHUP); tt_ms(700);
        fecha_tudo(); tt_toque(30, 20); espera("modo", "menu", 3000); tt_ms(300); tt_est_le();
        char app[64] = ""; int x = 0, y = 0, m1 = 0, a1 = 0, a2 = 0, a3 = 0, t0;
        for (const char *l = tt_est_buf; l && *l; ) { int a, b, c, d; if (sscanf(l, "mapp=%63s %d %d %d %d", app, &a, &b, &c, &d) == 5 && d > 60 && b > 120) break; app[0] = 0; l = strchr(l, '\n'); if (l) l++; }
        if (app[0] && zona("mapp", app, &x, &y, NULL, NULL)) {
            t0 = le_int("toques"); tt_toque(x, y); m1 = espera("marcado", app, 1500); tt_ms(300); tt_est_le_bruto();
            a1 = !strcmp(tt_est("modo"), "menu") && le_int("toques") == t0;   /* não abriu */
            tt_png("dois-toques-marcado");
            tt_toque(x, y); a2 = espera("modo", "inicio", 2000) && !strcmp(tt_est("ultimo_app"), app);
            conf_troca("dois_toques", "0"); kill(casca, SIGHUP); tt_ms(700);
            tt_toque(30, 20); espera("modo", "menu", 3000); tt_ms(300); tt_est_le_bruto();
            if (zona("mapp", app, &x, &y, NULL, NULL)) { tt_toque(x, y); a3 = espera("modo", "inicio", 2000) && !strcmp(tt_est("ultimo_app"), app); }
        }
        conf_troca("dois_toques", velho[0] ? velho : NULL); kill(casca, SIGHUP); tt_ms(500); fecha_tudo();
        tt_passo("S27", "dois toques na gaveta: 1º toque marca (não abre), 2º abre; com a opção desligada abre no 1º", m1 && a1 && a2 && a3,
                 "app %s: marcou=%d, não abriu=%d, 2º abriu=%d, desligada abriu=%d", app, m1, a1, a2, a3);
    }
    /* ------------------------------------------------ F6 gestos e animações */
    int gm = le_int("gesto_menu"), na = le_int("animacoes");
    tt_arrasta(tt_W / 2, tt_H - 6, tt_W / 2, tt_H / 4, 350); int m16 = espera("modo", "menu", 3000);
    tt_passo("S16", "arrastar de baixo para cima abre a gaveta seguindo o dedo (≥ 30 q/s)", m16 && le_int("gesto_menu") > gm && atof(tt_est("anim_fps")) >= 30 && le_int("animacoes") > na,
             "modo=%s, %s q/s", tt_est("modo"), tt_est("anim_fps"));
    tt_arrasta(tt_W / 2, 40 + 20, tt_W / 2, tt_H - 40, 300); int m17 = espera("modo", "inicio", 3000);
    tt_passo("S17", "arrastar o cabeçalho da gaveta para baixo fecha", m17, "modo=%s", tt_est("modo"));
    fecha_tudo();
    int ga = le_int("gesto_alternador"); tt_arrasta(3, tt_H / 2, 200, tt_H / 2, 300); tt_ms(300);
    tt_passo("S18", "arrastar da borda esquerda chama o alternador", le_int("gesto_alternador") > ga, "gesto_alternador %d → %d", ga, le_int("gesto_alternador"));
    if (tt_xtest) tt_pula("S19", "dois dedos = cortina", "sem uinput (toque pelo XTest)");
    else {
        int gc = le_int("gesto_cortina"); tt_ms(800);   /* a casca acha o toque virtual pelo inotify em /dev/input */
        dois_dedos(tt_W / 2 - 60, tt_H / 2 + 40, tt_W / 2 + 60, tt_H / 2 + 40); int c19 = espera("cortina", "1", 3000);
        tt_passo("S19", "toque com dois dedos abre a cortina", c19 && le_int("gesto_cortina") > gc, "cortina=%s, gesto_cortina %d → %d", tt_est("cortina"), gc, le_int("gesto_cortina"));
        fecha_tudo();
    }
    tt_arrasta(tt_W / 2, 15, tt_W / 2, 200, 300); int c20 = espera("cortina", "1", 3000); double f20 = atof(tt_est("anim_fps"));
    tt_png("cortina");
    int tq20 = le_int("toques"); tt_toque(tt_W / 2, tt_H - 8); int c20b = espera("cortina", "0", 2000); tt_ms(500); c20b = c20b && le_int("toques") == tq20;   /* e não abre o app de baixo */
    tt_passo("S20", "puxar a barra abre a cortina (≥ 30 q/s) e tocar fora (na dock) só fecha", c20 && c20b && f20 >= 30, "abriu=%d (%.0f q/s), fechou=%d", c20, f20, c20b);
    fecha_tudo(); tt_ms(1500);
    tq = cpu_repouso(REP, &fk); fi = filhos_de(casca);
    tt_passo("S21", "repouso depois das animações: ≤ 2 tiques, sem filhos", tq <= 2 && fi == 0, "%d tiques em %d s, %d filhos, forks do sistema %ld", tq, REP, fi, fk);
    /* ------------------------------------------------ F3 (0.3, 24/12, docs/36 §19) */
    if (!isolado) tt_pula("S28", "F3: dock, barra, cortina, gaveta e segurar (S28–S42)", "só com SOBMEDIDA_BIN: casca do teste e conf isolado (scripts/testes/f3/f3-sobmedida-tablet.sh)");
    else {
        char dt_velho[64]; snprintf(dt_velho, sizeof dt_velho, "%s", conf_troca("dois_toques", "1"));
        fecha_tudo(); unlink(conf_arq); f3_hup();
        {   /* S28 */
            char nm[8][64]; int xs[8], ys[8], n = dock_apps(nm, 8, xs, ys), ok = n >= 2; char det[300] = "";
            for (int i = 0; i < 2 && i < n; i++) {
                int t0 = le_int("toques"); tt_toque(xs[i], ys[i]); tt_ms(300); tt_est_le_bruto();
                int a = le_int("toques") == t0 + 1 && !strcmp(tt_est("ultimo_app"), nm[i]) && !strcmp(tt_est("modo"), "inicio");
                ok = ok && a; size_t k = strlen(det); snprintf(det + k, sizeof det - k, "%s%s → %s (%d)", i ? "; " : "", nm[i], tt_est("ultimo_app"), a);
            }
            char sem[200]; snprintf(sem, sizeof sem, "%s", tt_est("dock_sem_app"));
            tt_passo("S28", "dock: 1 toque abre o app, com «Abrir com dois toques» ligado; todo item da dock padrão tem app (até o «navegador», NoDisplay)", ok && !sem[0],
                     "%d apps na dock; %s; sem app: «%s»", n, det, sem);
        }
        {   /* S29 */
            grava(conf_arq, "versao=1\nblocos=relogio:1,widgets:1,atalhos:0,dock:1\ndock=configuracoes,arquivos\n");
            conf_troca("dock@sobmedida", "loja,navegador,configuracoes"); f3_hup(); char d1[300]; snprintf(d1, sizeof d1, "%s", tt_est("dock"));
            char nm[8][64]; int xs[8], ys[8], n = dock_apps(nm, 8, xs, ys);
            conf_troca("dock@sobmedida", "a1,a2,a3,a4,a5,a6,a7"); f3_hup(); char d7[300]; snprintf(d7, sizeof d7, "%s", tt_est("dock"));
            conf_troca("dock@sobmedida", NULL); f3_hup(); char d2[300]; snprintf(d2, sizeof d2, "%s", tt_est("dock"));
            unlink(conf_arq); f3_hup();
            tt_passo("S29", "dock das Configurações (dock@sobmedida) vence a do sobmedida.conf; sem ela, vale a do sobmedida.conf; no máximo 6",
                     !strcmp(d1, "loja,navegador,configuracoes") && n == 3 && !strcmp(nm[0], "loja") && !strcmp(d2, "configuracoes,arquivos") && !strcmp(d7, "a1,a2,a3,a4,a5,a6"),
                     "com dock@: «%s» (%d na tela, 1º %s); 7 itens: «%s»; sem: «%s»", d1, n, n ? nm[0] : "-", d7, d2);
        }
        {   /* S30 */
            /* 0.5: a zona direita encosta na borda, então a bateria sozinha na direita ocuparia o lugar do ⌨: vai para o centro */
            conf_troca("barra_esq@sobmedida", "menu"); conf_troca("barra_centro@sobmedida", "bateria"); conf_troca("barra_dir@sobmedida", ""); f3_hup();
            char it[200]; snprintf(it, sizeof it, "%s", tt_est("barra_itens"));
            int sem_zt = !strstr(tt_est_buf, "zona=teclado "), sem_zh = !strstr(tt_est_buf, "zona=hora ");
            int dt = quadro_dif(tt_W - 60, 6, tt_W - 8, 34), dh = quadro_dif(70, 8, 130, 32);
            tt_png("barra-oculta");
            int t0 = le_int("toques"); tt_toque(tt_W - 33, 20); tt_ms(600); tt_est_le_bruto(); int tec = le_int("teclado"), c1 = le_int("cortina"), q1 = le_int("toques") - t0;
            char u1[64]; snprintf(u1, sizeof u1, "%s", tt_est("ultimo_app")); fecha_tudo(); int q2 = le_int("toques") - t0;
            tt_toque(92, 20); tt_ms(600); tt_est_le_bruto(); int tq = le_int("toques") - t0, c2 = le_int("cortina"); char u2[64]; snprintf(u2, sizeof u2, "%s", tt_est("ultimo_app")); fecha_tudo();
            conf_troca("barra_esq@sobmedida", NULL); conf_troca("barra_centro@sobmedida", NULL); conf_troca("barra_dir@sobmedida", NULL); f3_hup();
            int volta = strstr(tt_est("barra_itens"), "teclado") && strstr(tt_est_buf, "zona=teclado ") && strstr(tt_est_buf, "zona=hora ");
            int dt2 = quadro_dif(tt_W - 60, 6, tt_W - 8, 34);
            tt_passo("S30", "barra com itens ocultos: sem desenho e sem zona (o toque ali não abre teclado nem Relógio); de volta ao padrão",
                     !strcmp(it, "menu,bateria") && sem_zt && sem_zh && dt == 0 && dh == 0 && tec == 0 && tq == 0 && volta && dt2 > 0,
                     "itens «%s»; zonas teclado/hora ausentes=%d/%d; pixels diferentes onde ficavam teclado=%d hora=%d; toque no lugar do ⌨: teclado=%d cortina=%d aberturas=%d «%s», depois de fechar=%d; no lugar da hora: cortina=%d aberturas=%d «%s»; padrão de volta=%d (teclado desenhado: %d px)",
                     it, sem_zt, sem_zh, dt, dh, tec, c1, q1, u1, q2, c2, tq, u2, volta, dt2);
        }
        {   /* S44 (0.5, docs/36 §24): a barra segue a ordem e as zonas gravadas (as Configurações arrastam) */
            conf_troca("barra_esq@sobmedida", "data"); conf_troca("barra_centro@sobmedida", "relogio"); conf_troca("barra_dir@sobmedida", "teclado,wifi"); f3_hup();
            char bo[200]; snprintf(bo, sizeof bo, "%s", tt_est("barra_ordem")); static const char *ID4[4] = {"data", "relogio", "teclado", "wifi"}; int x0[4] = {-1, -1, -1, -1}, x1[4] = {-1, -1, -1, -1};
            for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { char nm[24]; int a0, a1;
                if (!strncmp(l, "barra_x ", 8) && sscanf(l + 8, "%23s %d %d", nm, &a0, &a1) == 3) { for (int k = 0; k < 4; k++) if (!strcmp(nm, ID4[k])) { x0[k] = a0; x1[k] = a1; } } }
            int dlado = x0[0] < 0 || (x0[0] >= 64 && x1[0] < tt_W / 2);   /* a data some no retrato (< 600 px) */
            int meio = x0[1] >= 0 && abs((x0[1] + x1[1]) / 2 - tt_W / 2) < 80;
            int dir = x0[2] > tt_W / 2 && x0[3] > tt_W / 2 && x0[2] < x0[3];
            tt_png("barra-ordem-zonas");
            int t0 = le_int("toques"); tt_toque((x0[1] + x1[1]) / 2, 20); tt_ms(600); tt_est_le_bruto(); char u[64]; snprintf(u, sizeof u, "%s", tt_est("ultimo_app")); int q = le_int("toques") - t0; fecha_tudo();
            conf_troca("barra_esq@sobmedida", NULL); conf_troca("barra_centro@sobmedida", NULL); conf_troca("barra_dir@sobmedida", NULL); f3_hup();
            tt_passo("S44", "barra na ordem e nas zonas gravadas: data | relógio (centro) | teclado, Wi-Fi; o toque na hora do centro abre o Relógio",
                     !strcmp(bo, "data|relogio|teclado,wifi") && dlado && meio && dir && q == 1 && (!strcmp(u, "relogio") || !strcmp(u, "calendario")),
                     "ordem «%s»; data %d-%d, relógio %d-%d (meio %d), teclado %d, Wi-Fi %d; toque: %d «%s»", bo, x0[0], x1[0], x0[1], x1[1], tt_W / 2, x0[2], x0[3], q, u);
        }
        char cache[300]; { const char *e = getenv("SOBMEDIDA_CACHE"); snprintf(cache, sizeof cache, "%s/cortina.bin", e && *e ? e : access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/.sobmedida" : "/tmp/.sobmedida"); }
        {   /* S31 + S32 */
            unlink(cache); unlink(ISO "/cortina.log");
            conf_troca("cortina@sobmedida", "wifi,escuro,captura,app:calculadora,app:teste-ct,app:nao-existe"); conf_troca("cortina_controles@sobmedida", "volume");
            f3_hup();   /* o SIGHUP relê os ícones: sem cortina.bin, o sobmedida-prep refaz */
            for (int i = 0; i < 150 && access(cache, F_OK); i++) tt_ms(100);
            tt_ms(300);
            int nb, tct, tcalc, pix; int bin = cortina_bin(cache, &nb, &tct, &tcalc, &pix);
            int ab = puxa_cortina(); char lista[300]; snprintf(lista, sizeof lista, "%s", tt_est("cortina_lista"));
            int vol = le_int("cortina_volume"), bri = le_int("cortina_brilho"), x, y, sl1 = ct_zona("sl1", &x, &y, NULL, NULL), sl0 = ct_zona("sl0", &x, &y, NULL, NULL), nico = le_int("cortina_icones");
            tt_png("cortina-nova");
            fecha_tudo();
            tt_passo("S31", "cortina personalizada: lista na ordem (largos, redondos, programas X-Cortina; o que não existe some), só o volume",
                     ab && !strcmp(lista, "wifi,escuro,captura,app:calculadora,app:teste-ct") && vol >= 0 && bri == -1 && sl1 && !sl0,
                     "abriu=%d lista «%s» volume=%d brilho=%d deslizantes sl0=%d sl1=%d", ab, lista, vol, bri, sl0, sl1);
            tt_passo("S32", "cortina.bin refeito pelo sobmedida-prep: ícones do sistema e dos programas (o de teste vem do CORTINA_ICONES)",
                     bin && nb >= 21 + 2 && tct && tcalc && pix > 20 && nico == nb, "arquivo ok=%d, %d ícones (casca: %d), calculadora=%d, teste-ct=%d com %d px acesos", bin, nb, nico, tcalc, tct, pix);
        }
        {   /* S33 */
            int px_, py_; ponto_livre(&px_, &py_); tt_toque(px_, py_); tt_ms(400);   /* o toque curto no fundo deixava o t_press velho (0.3-1: editor fantasma) */
            unlink(ISO "/cortina.log"); int ok = 1; char det[400] = "";
            static const char *ID[] = {"captura", "teste-ct", "calculadora", "editar", "ajustes"};
            static const char *ESP[] = {"toque captura captura 2", "toque teste-ct abre-teste-ct", "toque calculadora ", "toque editar configuracoes inicio#editar_cortina", "toque ajustes configuracoes"};
            for (int i = 0; i < 5; i++) {
                int ab = puxa_cortina(), t = ab && toca_ct(ID[i]); int fechou = espera("cortina", "0", 2000), lg = log_tem(ESP[i]); tt_est_le_bruto();
                int a = ab && t && fechou && lg && !strcmp(tt_est("modo"), "inicio"); ok = ok && a;
                size_t k = strlen(det); snprintf(det + k, sizeof det - k, "%s%s=%d", i ? " " : "", ID[i], a);
                if (!fechou) fecha_tudo();
            }
            int ab = puxa_cortina(), x, y, lg = 0;
            if (ab && ct_zona("escuro", &x, &y, NULL, NULL)) { tt_baixa(x, y); tt_ms(750); tt_sobe(); tt_ms(500); lg = log_tem("longo escuro configuracoes aparencia"); }
            espera("cortina", "0", 2000); fecha_tudo(); tt_est_le_bruto(); int ed = !strcmp(tt_est("modo"), "editor");
            if (ed) fecha_tudo();
            char *L = tt_le_arq(ISO "/cortina.log"); for (char *q = L; q && *q; q++) if (*q == '\n') *q = '|';
            tt_passo("S33", "cortina: botões, programas, ✎ e ⚙ agem com 1 toque (só anotados) e fecham; segurar = ajustes; nunca abre o editor",
                     ok && lg && !ed, "%s; segurar escuro=%d; editor aberto=%d; registro «%s»", det, lg, ed, L ? L : "");
            free(L);
        }
        {   /* S34 */
            conf_troca("cortina_ligada@sobmedida", "0"); f3_hup();
            int a1 = puxa_cortina(); if (a1) fecha_tudo();
            tt_toque(tt_W / 2, 20); tt_ms(600); tt_est_le_bruto(); int a2 = !strcmp(tt_est("cortina"), "1"); if (a2) fecha_tudo();
            int a3 = 0; if (!tt_xtest) { dois_dedos(tt_W / 2 - 60, tt_H / 2 + 40, tt_W / 2 + 60, tt_H / 2 + 40); tt_ms(500); tt_est_le_bruto(); a3 = !strcmp(tt_est("cortina"), "1"); if (a3) fecha_tudo(); }
            conf_troca("cortina_ligada@sobmedida", NULL); conf_troca("cortina@sobmedida", NULL); conf_troca("cortina_controles@sobmedida", NULL); f3_hup();
            int b = puxa_cortina(); char lista[300]; snprintf(lista, sizeof lista, "%s", tt_est("cortina_lista")); fecha_tudo();
            tt_passo("S34", "cortina desligada: puxar, tocar na barra e dois dedos não abrem; religada abre (lista padrão)", !a1 && !a2 && !a3 && b && strstr(lista, "personalizar"),
                     "desligada: puxar=%d toque=%d dois dedos=%d%s; religada=%d «%s»", a1, a2, a3, tt_xtest ? " (sem uinput)" : "", b, lista);
        }
        {   /* S35 */
            tt_toque(30, 20); espera("modo", "menu", 3000); tt_est_le(); char cat[64] = "";
            for (const char *l = tt_est_buf; l && *l; ) { char nome[64]; int a, b, c, d; if (sscanf(l, "cat=%63s %d %d %d %d", nome, &a, &b, &c, &d) == 5 && strcmp(nome, "Todos")) snprintf(cat, sizeof cat, "%s", nome); l = strchr(l, '\n'); if (l) l++; }
            fecha_tudo();
            char v[80]; snprintf(v, sizeof v, "cat:%s", cat); conf_troca("menu_aba@sobmedida", v); f3_hup();
            tt_toque(30, 20); espera("modo", "menu", 3000); char c1[64]; snprintf(c1, sizeof c1, "%s", tt_est("categoria")); tt_png("gaveta-menu-aba"); fecha_tudo();
            tt_arrasta(tt_W / 2, tt_H - 6, tt_W / 2, tt_H / 4, 350); espera("modo", "menu", 3000); char c2[64]; snprintf(c2, sizeof c2, "%s", tt_est("categoria")); fecha_tudo();
            conf_troca("menu_aba@sobmedida", "favoritos"); f3_hup();
            tt_toque(30, 20); espera("modo", "menu", 3000); char c3[64]; snprintf(c3, sizeof c3, "%s", tt_est("categoria")); fecha_tudo();
            conf_troca("menu_aba@sobmedida", NULL); f3_hup();
            tt_passo("S35", "gaveta abre na categoria de menu_aba (pelo ⊞ e pelo gesto de baixo); aba sem par na gaveta = Todos",
                     cat[0] && !strcmp(c1, cat) && !strcmp(c2, cat) && !strcmp(c3, "Todos"), "menu_aba=%s: ⊞ → %s, gesto → %s; favoritos → %s", v, c1, c2, c3);
        }
        {   /* S36–S38: segurar um app da gaveta */
            conf_troca("dock@sobmedida", "configuracoes,arquivos"); unlink(conf_arq); f3_hup();
            tt_toque(30, 20); espera("modo", "menu", 3000);
            char nm[40][64]; int xs[40], ys[40], n = mapps(nm, 40, xs, ys), ia = -1, ib = -1;
            for (int i = 0; i < n; i++) { if (!strcmp(nm[i], "configuracoes") || !strcmp(nm[i], "arquivos") || !strcmp(nm[i], "apps") || lista_tem(conf_val(conf_teste(), "favoritos"), nm[i])) continue; if (ia < 0) ia = i; else if (ib < 0) { ib = i; break; } }
            if (ia < 0 || ib < 0) { tt_passo("S36", "segurar um app da gaveta", 0, "faltam apps visíveis na gaveta (%d)", n); }
            else {
                const char *A = nm[ia], *B = nm[ib]; char li[200]; snprintf(li, sizeof li, "usr/share/applications/%s.desktop\n", A);
                grava(ISO "/loja-inst/teste-falso.lista", li); grava(ISO "/loja-inst/teste-falso.versao", "1\n");
                /* S36 abrir as opções + Pôr na dock */
                longo(xs[ia], ys[ia]); tt_est_le(); int pp = !strcmp(tt_est("pop_app"), A), pl = !strcmp(tt_est("pop_loja"), "teste-falso"), x, y;
                int cinco = zona("z", "dock", &x, &y, NULL, NULL) && zona("z", "atalhos", &x, &y, NULL, NULL) && zona("z", "favorito", &x, &y, NULL, NULL) && zona("z", "loja", &x, &y, NULL, NULL) && zona("z", "desinstalar", &x, &y, NULL, NULL);
                tt_png("segurar-opcoes");
                toca_zona("z", "dock"); tt_ms(400); tt_est_le(); char esp[200]; snprintf(esp, sizeof esp, "dock@sobmedida=configuracoes,arquivos,%s", A);
                int fechou = le_int("popup") == -1, nconf = conf_tem_linha(conf_teste(), esp), nest = lista_tem(tt_est("dock"), A);
                tt_passo("S36", "segurar um app da gaveta: 5 opções (app da Loja) e «Pôr na dock» grava na dock das Configurações (dock@sobmedida)",
                         pp && pl && cinco && fechou && nconf && nest, "app %s: opções=%d (pop_app=%d, Loja=%d); fechou=%d; conf «%s»=%d; dock da casca «%s»", A, cinco, pp, pl, fechou, esp, nconf, tt_est("dock"));
                /* S37 Pôr nos atalhos + Favoritar (e desfavoritar) */
                longo(xs[ia], ys[ia]); toca_zona("z", "atalhos"); tt_ms(400); tt_est_le();
                int at = lista_tem(conf_val(conf_arq, "atalhos"), A) && lista_tem(tt_est("atalhos"), A);
                char fav0[1100]; snprintf(fav0, sizeof fav0, "%s", conf_val(conf_teste(), "favoritos"));
                longo(xs[ia], ys[ia]); toca_zona("z", "favorito"); tt_ms(400); int f1 = lista_tem(conf_val(conf_teste(), "favoritos"), A);
                longo(xs[ia], ys[ia]); toca_zona("z", "favorito"); tt_ms(400); int f2 = lista_tem(conf_val(conf_teste(), "favoritos"), A);
                tt_passo("S37", "«Pôr nos atalhos» (sobmedida.conf) e «Favoritar» (favoritos=, o mesmo do Menu) — o 2º Favoritar desfaz",
                         at && f1 && !f2, "atalhos=%d; favoritos antes «%.60s», com=%d, depois do 2º=%d", at, fav0, f1, f2);
                /* S38 Ver na Loja; Desinstalar com 2º toque; app sem Loja = 3 opções */
                longo(xs[ia], ys[ia]); toca_zona("z", "loja"); tt_ms(400); tt_est_le(); char u1[96]; snprintf(u1, sizeof u1, "%s", tt_est("ultimo_app"));
                longo(xs[ia], ys[ia]); toca_zona("z", "desinstalar"); tt_ms(400); tt_est_le();
                char u2[96]; snprintf(u2, sizeof u2, "%s", tt_est("ultimo_app")); int d1 = le_int("pop_desinst") == 1 && !strcmp(tt_est("pop_app"), A);
                tt_png("desinstalar-confirma");
                toca_zona("z", "desinstalar"); tt_ms(400); tt_est_le(); char u3[96]; snprintf(u3, sizeof u3, "%s", tt_est("ultimo_app")); int fechou3 = le_int("popup") == -1;
                int lista_ok = access(ISO "/loja-inst/teste-falso.lista", F_OK) == 0;
                longo(xs[ib], ys[ib]); tt_est_le(); int tres = !strcmp(tt_est("pop_app"), B) && !tt_est("pop_loja")[0] && !zona("z", "loja", &x, &y, NULL, NULL) && !zona("z", "desinstalar", &x, &y, NULL, NULL) && zona("z", "favorito", &x, &y, NULL, NULL);
                toca_zona("z", "fora"); tt_ms(400); tt_est_le(); int fora = le_int("popup") == -1;
                tt_passo("S38", "«Ver na Loja» e «Desinstalar» (só no 2º toque; teste só anota, nada removido); app da imagem: só 3 opções",
                         !strcmp(u1, "loja --app teste-falso") && strcmp(u2, "lojactl remover teste-falso") && d1 && !strcmp(u3, "lojactl remover teste-falso") && fechou3 && lista_ok && tres && fora,
                         "Loja → «%s»; 1º Desinstalar → «%s», confirma=%d; 2º → «%s», fechou=%d; .lista falsa intacta=%d; %s: 3 opções=%d, fora fecha=%d", u1, u2, d1, u3, fechou3, lista_ok, B, tres, fora);
            }
            fecha_tudo(); conf_troca("dock@sobmedida", NULL); unlink(conf_arq); f3_hup();
        }
        /* repouso e RAM em paisagem (antes do giro) */
        fecha_tudo(); tt_ms(2000); long pss_p = pss_kb(casca); long fkp; int tqp = cpu_repouso(20, &fkp), fip = filhos_de(casca);
        {   /* S39 retrato */
            if (!pode_girar()) tt_pula("S39", "retrato (F3)", "RETRATO=0");
            else {
                int r = gira("direita"); char nm[8][64]; int xs[8], ys[8], n = dock_apps(nm, 8, xs, ys), d = 0;
                if (n) { int t0 = le_int("toques"); tt_toque(xs[0], ys[0]); tt_ms(300); tt_est_le_bruto(); d = le_int("toques") == t0 + 1 && !strcmp(tt_est("ultimo_app"), nm[0]); }
                int ab = puxa_cortina(), dentro_ = ab, nb = 0; tt_png("retrato-cortina");
                for (const char *l = tt_est_buf; ab && l && *l; ) { char id[64]; int a, b, c, e; if (sscanf(l, "ct %63s %d %d %d %d", id, &a, &b, &c, &e) == 5) { nb++; if (a - c / 2 < 0 || a + c / 2 > tt_W || b + e / 2 > tt_H || c < 44 || e < 44) dentro_ = 0; } l = strchr(l, '\n'); if (l) l++; }
                int lg = 0; unlink(ISO "/cortina.log"); if (ab) { toca_ct("captura"); lg = log_tem("toque captura captura 2"); }
                espera("cortina", "0", 2000); fecha_tudo();
                tt_toque(30, 20); espera("modo", "menu", 3000); char mn[40][64]; int mx[40], my[40], m = mapps(mn, 40, mx, my), pd = 0;
                if (m) { longo(mx[0], my[0]); tt_est_le(); pd = strcmp(tt_est("popup"), "-1") != 0;
                    for (const char *l = tt_est_buf; pd && l && *l; ) { char nome[64]; int a, b, c, e; if (sscanf(l, "z=%63s %d %d %d %d", nome, &a, &b, &c, &e) == 5 && strcmp(nome, "fora") && (a < 0 || b < 0 || a + c > tt_W || b + e > tt_H || e < 44)) pd = 0; l = strchr(l, '\n'); if (l) l++; }
                    tt_png("retrato-opcoes"); toca_zona("z", "fora"); }
                fecha_tudo(); tt_ms(2000); long pss_r = pss_kb(casca), fkr; int tqr = cpu_repouso(20, &fkr), fir = filhos_de(casca);
                double rt = ref_env("REF_T60R"), nt = ref_env("NOVO_T60R"); int rok = tqr <= 2 && (rt < 0 || nt <= rt + 1), gw = tt_W, gh = tt_H;
                gira("normal");
                tt_passo("S39", "retrato: dock com 1 toque, cortina dentro da tela (alvos ≥ 44) e agindo, opções do segurar dentro da tela, repouso ≤ 0.2",
                         r && d && ab && dentro_ && nb > 0 && lg && pd && rok && fir == 0,
                         "%dx%d; dock=%d; cortina %d botões dentro=%d, captura=%d; opções=%d; repouso %d tiques/20 s (sozinhas, 60 s: 0.3 %.0f × 0.2 %.0f), forks %ld, %d filhos, PSS %ld KB",
                         gw, gh, d, nb, dentro_, lg, pd, tqr, nt, rt, fkr, fir, pss_r);
            }
        }
        {   /* S40 */
            /* tiques: 20 s fora da virada do minuto (≤ 2, como o S4) e, do script, 60 s de cada versão sozinha (com uma virada);
               RAM: o PSS das duas recém-abertas (o daqui, depois da gaveta, conta as páginas do icones.bin já lidas: só < 4 MB) */
            double rt = ref_env("REF_T60"), nt = ref_env("NOVO_T60"), rp = ref_env("REF_PSS"), np_ = ref_env("NOVO_PSS");
            int ok = fip == 0 && tqp <= 2 && pss_p < 4096 && (rt < 0 || nt <= rt + 1) && (rp < 0 || np_ <= rp * 1.05 + 32);
            tt_passo("S40", "repouso e RAM da 0.3 ≤ os da 0.2 da imagem (paisagem)", ok,
                     "aqui, depois de todo o F3: %d tiques/20 s, forks do sistema %ld, %d filhos, PSS %ld KB; sozinhas, 60 s: 0.3 %.0f tiques e %.0f KB × 0.2 %.0f tiques e %.0f KB",
                     tqp, fkp, fip, pss_p, nt, np_, rt, rp);
        }
        {   /* S41 */
            int ab = puxa_cortina(); tt_ms(1500); long fk; int tq = ab ? cpu_repouso(20, &fk) : -1; fecha_tudo();
            tt_passo("S41", "cortina aberta parada: ≤ 12 tiques em 20 s (estado relido a cada 5 s, redesenho só se mudou)", ab && tq >= 0 && tq <= 12, "%d tiques, forks %ld", tq, ab ? fk : -1L);
        }
        {   /* S43 (0.4, docs/36 §23): segurar um app da dock → janelinha Mover ◀ / Tirar da dock / Mover ▶ */
            fecha_tudo(); grava(conf_arq, "versao=1\nblocos=relogio:1,widgets:1,atalhos:0,dock:1\ndock=configuracoes,arquivos,loja\n"); conf_troca("dock@sobmedida", NULL); f3_hup();
            char nm[8][64]; int xs[8], ys[8], n = dock_apps(nm, 8, xs, ys); char p1[64] = "", d1[200] = "", d2[200] = "", p3[64] = "?", c1[200] = ""; int z3 = 0, x, y;
            if (n >= 3) { longo(xs[0], ys[0]); tt_est_le(); snprintf(p1, sizeof p1, "%s", tt_est("dock_pop"));
                z3 = zona("z", "dock-tira", &x, &y, NULL, NULL) + zona("z", "dock-dir", &x, &y, NULL, NULL) + !zona("z", "dock-esq", &x, &y, NULL, NULL);
                tt_png("dock-janelinha");
                if (toca_zona("z", "dock-dir")) { tt_ms(500); tt_est_le(); snprintf(d1, sizeof d1, "%s", tt_est("dock")); }
                if (toca_zona("z", "dock-tira")) { tt_ms(500); tt_est_le(); snprintf(d2, sizeof d2, "%s", tt_est("dock")); snprintf(p3, sizeof p3, "%s", tt_est("dock_pop")); } }
            /* com a dock das Configurações (dock@sobmedida): grava lá */
            conf_troca("dock@sobmedida", "loja,arquivos"); f3_hup(); n = dock_apps(nm, 8, xs, ys);
            if (n >= 2) { longo(xs[0], ys[0]); tt_ms(300); toca_zona("z", "dock-dir"); tt_ms(600); snprintf(c1, sizeof c1, "%s", conf_val(conf_teste(), "dock@sobmedida")); toca_zona("z", "dock-fora"); tt_ms(400); }
            conf_troca("dock@sobmedida", NULL); unlink(conf_arq); f3_hup();
            tt_passo("S43", "segurar um app da dock: janelinha Mover ▶ / Tirar (sem ◀ no 1º); move e tira no sobmedida.conf e na dock das Configurações",
                     !strcmp(p1, "configuracoes") && z3 == 3 && !strcmp(d1, "arquivos,configuracoes,loja") && !strcmp(d2, "arquivos,loja") && !p3[0] && !strcmp(c1, "arquivos,loja"),
                     "janelinha «%s» zonas %d/3; ▶ «%s»; tirar «%s» (fechou=%d); dock@sobmedida loja,arquivos → «%s»", p1, z3, d1, d2, !p3[0], c1);
        }
        conf_troca("dois_toques", dt_velho[0] ? dt_velho : NULL); f3_hup();
        {   /* S42 */
            char *agora_ = tt_le_arq(real_arq); int igual = (!real_antes && !agora_) || (real_antes && agora_ && !strcmp(real_antes, agora_));
            tt_passo("S42", "estacao.conf real intacto (tudo no conf isolado)", igual, "%s", igual ? "igual byte a byte" : "MUDOU");
            free(agora_);
        }
    }
    /* S22 SIGTERM < 1 s (o laço da sessão sobe outra) */
    { pid_t p = casca; double t0 = tt_agora(); if (!lancei) grava("/tmp/.casca-troca", "");
      kill(p, SIGTERM); int saiu = 0; while (tt_agora() - t0 < 3) { char a[32]; snprintf(a, sizeof a, "/proc/%d", (int)p); if (lancei) waitpid(p, NULL, WNOHANG); if (access(a, F_OK)) { saiu = 1; break; } tt_ms(20); }
      double ms = (tt_agora() - t0) * 1000;
      tt_passo("S22", "SIGTERM: a casca sai limpa em < 1 s", saiu && ms < 1000, "%.0f ms", ms);
      if (lancei) { lancei = 0; } else { for (int i = 0; i < 60 && acha_casca() <= 0; i++) tt_ms(100); } }
    /* fim */
    devolve_conf(); unlink("/tmp/sobmedida-seco"); unlink("/tmp/sobmedida-teste.on");
    if (getenv("SOBMEDIDA_BIN") && acha_casca() > 0 && !getenv("SOBMEDIDA_FICA")) { pid_t p = acha_casca(); kill(p, SIGTERM); }
    else if (acha_casca() > 0) kill(acha_casca(), SIGHUP);   /* relê a conf devolvida */
    return tt_resumo();
}
