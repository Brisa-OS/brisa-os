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
 */
#include "teste-toque.h"
#include <sys/types.h>
#include <ctype.h>

static const char *EST = "/tmp/sobmedida-estado";
static char conf_arq[300], conf_guarda[320]; static int tinha_conf;
static pid_t casca; static int lancei;

static pid_t acha_casca(void) {
    DIR *d = opendir("/proc"); struct dirent *e; pid_t r = 0; char p[64], c[32];
    while (d && (e = readdir(d))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(c, sizeof c, f) && !strncmp(c, "brisa-sobmedida", 15)) r = atoi(e->d_name);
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
/* troca chave=valor no estacao.conf (valor NULL = tira a linha); devolve o valor antigo ("" = não havia) */
static const char *conf_troca(const char *k, const char *v) {
    static char velho[128]; char arq[300], tmp[320], l[400]; size_t n = strlen(k); velho[0] = 0;
    snprintf(arq, sizeof arq, "%s", access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf");
    snprintf(tmp, sizeof tmp, "%s.teste", arq); FILE *f = fopen(arq, "r"), *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return velho; }
    if (f) { while (fgets(l, sizeof l, f)) { if (!strncmp(l, k, n) && l[n] == '=') { snprintf(velho, sizeof velho, "%s", l + n + 1); velho[strcspn(velho, "\n")] = 0; } else fputs(l, o); } fclose(f); }
    if (v) fprintf(o, "%s=%s\n", k, v);
    fclose(o); rename(tmp, arq); return velho;
}
static void fecha_tudo(void) {   /* volta à tela inicial: sem gaveta, editor ou cortina */
    tt_est_le_bruto();
    if (!strcmp(tt_est("cortina"), "1")) { tt_toque(tt_W / 2, tt_H - 6); espera("cortina", "0", 2000); }
    if (!strcmp(tt_est("modo"), "editor")) { toca_zona("z", "cancelar"); espera("modo", "inicio", 2000); }
    if (!strcmp(tt_est("modo"), "menu")) { if (!strcmp(tt_est("popup"), "-1")) toca_zona("z", "fechar"); else { tt_toque(10, tt_H - 10); tt_ms(300); toca_zona("z", "fechar"); } espera("modo", "inicio", 2000); }
}
int main(void) {
    signal(SIGPIPE, SIG_IGN);
    grava("/tmp/sobmedida-teste.on", "1"); grava("/tmp/sobmedida-seco", "1");
    if (!tt_inicia("sobmedida")) return 1;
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
    if ((getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) || access("/usr/bin/gira-tela", X_OK)) tt_pula("S8", "retrato", "RETRATO=0 ou sem gira-tela");
    else {
        system("gira-tela direita > /dev/null 2>&1"); tt_ms(3500); tt_est_le();
        int W = le_int("W"), H = le_int("H"), ok = W < H, n = 0, x, y, w, h;
        for (const char *l = tt_est_buf; l && *l; ) { char pre[8], nome[64]; if (sscanf(l, "%7[a-z]=%63s %d %d %d %d", pre, nome, &x, &y, &w, &h) == 6 && (!strcmp(pre, "app") || !strcmp(pre, "z"))) { n++; if (x < 0 || y < 0 || x + w > W || y + h > H || w < 44 || h < 44) ok = 0; } l = strchr(l, '\n'); if (l) l++; }
        tt_png("retrato");
        tt_passo("S8", "retrato: casca na largura nova, alvos ≥ 44 px dentro da tela", ok && n > 0, "tela %dx%d, %d alvos", W, H, n);
        system("gira-tela normal > /dev/null 2>&1"); tt_ms(3500);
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
    tt_toque(tt_W / 2, tt_H - 8); int c20b = espera("cortina", "0", 2000);
    tt_passo("S20", "puxar a barra abre a cortina (≥ 30 q/s) e tocar fora fecha", c20 && c20b && f20 >= 30, "abriu=%d (%.0f q/s), fechou=%d", c20, f20, c20b);
    fecha_tudo(); tt_ms(1500);
    tq = cpu_repouso(REP, &fk); fi = filhos_de(casca);
    tt_passo("S21", "repouso depois das animações: ≤ 2 tiques, sem filhos", tq <= 2 && fi == 0, "%d tiques em %d s, %d filhos, forks do sistema %ld", tq, REP, fi, fk);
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
