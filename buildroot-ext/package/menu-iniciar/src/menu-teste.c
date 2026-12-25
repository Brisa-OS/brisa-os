/*
 * menu-teste — teste automático do Menu iniciar 3.0 (22/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando a tela:   DISPLAY=:0 menu-teste
 * (no PC: num Xvfb com o matchbox; TOQUE=xtest força o ponteiro).
 * Usa uma área SÓ DO TESTE em /tmp/menu-teste-area: cópia dos .desktop (MENU_SEMENTE, padrão /usr/share/applications)
 * + um "DOOM" de mentira se não houver, recentes próprios e MENU_ABRE_LOG (o menu anota o comando em vez de abrir o app).
 * Nada em /usr nem nos recentes de verdade. Os favoritos (estacao.conf) são alternados e DESFEITOS no mesmo passo.
 * Passos: tempo de abrir (MENU_ANTIGO = binário de antes, para comparar), abrir, alvos ≥ 44 px, ícones sob demanda,
 * rolar, chips (arrastar e tocar), favorito por toque longo e pela ★, busca ("navegador", "doom", "dood", "DÓÓM",
 * "musica", categoria), ✕, teclado com o campo à vista, Enter abre o 1º, Recentes, abrir pela grade e pelos atalhos
 * (Configurações, Energia, Loja), CPU/RAM em repouso, instância única, SIGTERM, inglês, abrir um app de verdade
 * (MENU_REAL=1: a Calculadora) e retrato.
 * Relatório: /tmp/menu-teste.txt (PASSOU/FALHOU por passo) e capturas em /tmp/menu-teste/.
 * Variáveis: MENU_BIN (padrão "menu-iniciar"), MENU_ANTIGO, MENU_SEMENTE, MENU_ICONES, MENU_REAL, RETRATO=0, ESTACAO_IDIOMAS.
 * 3.1 (24/12, F4 "Menu clean"): o teste usa um estacao.conf SÓ DELE (EST_CONF=área/estacao.conf, cópia do de verdade sem
 * menu_aba/dock; EST_INTERFACE=completa) e uma pasta de .lista da Loja de mentira (MENU_LOJA_INST). Passos novos: alvos
 * ≥ 36 px (premissa de 24/12), nenhuma ★ vazia nem zona de estrela, segurar = folha (Favoritar, Fixar no dock, Ver na Loja,
 * Desinstalar com 2º toque), ⋯ (Loja, Configurações, Abrir sempre em…, Opções do menu), chip Todos, Início sem a lista
 * inteira, aba inicial (MA1–MA8: folha, favoritos, categoria, busca, recentes, última, segurar chip, sufixo @interface).
 */
#include "teste-toque.h"

#define AREA "/tmp/menu-teste-area"
static char BIN[300], ANTIGO[300], APPS[300], REC[300], LOGA[300], ICONES[300], CONF[300], INST[300], TINI[300];
/* estacao.conf do teste: grava/apaga uma chave (v NULL = apaga) e lê */
static void conf_poe(const char *k, const char *v) {
    char *b = tt_le_arq(CONF), tmp[320]; size_t n = strlen(k); snprintf(tmp, sizeof tmp, "%s.novo", CONF);
    FILE *o = fopen(tmp, "w"); if (!o) { free(b); return; }
    for (char *l = b, *nx; l && *l; l = nx) { nx = strchr(l, '\n'); if (nx) *nx++ = 0; else nx = l + strlen(l);
        if (!(strncmp(l, k, n) == 0 && l[n] == '=')) fprintf(o, "%s\n", l); }
    if (v) fprintf(o, "%s=%s\n", k, v);
    fclose(o); rename(tmp, CONF); free(b);
}
static const char *conf_val(const char *k) {
    static char r[700]; char *b = tt_le_arq(CONF); size_t n = strlen(k); r[0] = 0;
    for (char *l = b; l && *l; ) { char *nx = strchr(l, '\n'); if (nx) *nx = 0;
        if (!strncmp(l, k, n) && l[n] == '=') snprintf(r, sizeof r, "%s", l + n + 1);
        if (!nx) break;
        l = nx + 1; }
    free(b); return r;
}
static void limpa_aba(void) { conf_poe("menu_aba", NULL); conf_poe("menu_aba@completa", NULL); conf_poe("menu_aba@classica", NULL); conf_poe("menu_aba_ultima@completa", NULL); }
static pid_t app;
/* teste geral 25/12 (o menu-teste DESLIGOU o tablet em 24/12): todo toque/arrasto/toque longo só acontece se o menu DO
   TESTE (pid app, lançado com MENU_ABRE_LOG) está vivo; senão o toque cairia na casca de verdade embaixo (barra → menu real
   → ⏻ → menu-energia). E nunca com uma janela do menu-energia na tela: fecha e não toca. */
static int app_vivo(pid_t p) {
    char f[64], st[256]; snprintf(f, sizeof f, "/proc/%d/stat", (int)p); FILE *g = fopen(f, "r"); if (!g) return 0;
    int ok = fgets(st, sizeof st, g) != NULL; fclose(g); char *r = ok ? strrchr(st, ')') : NULL;
    return r && r[1] == ' ' && r[2] != 'Z';
}
static int mt_bloqueios;
static int pode_tocar(void) {
    Window w[4];
    if (tt_janelas_classe("menu-energia", w, 4)) { tt_roda_limpo("killall -q -TERM menu-energia"); mt_bloqueios++; fprintf(stderr, "menu-teste: menu-energia na tela: fechei e não toquei\n"); return 0; }
    if (!app || !app_vivo(app)) { mt_bloqueios++; fprintf(stderr, "menu-teste: o menu do teste não está no ar: não toquei\n"); return 0; }
    return 1;
}
#define tt_toque(x, y) do { if (pode_tocar()) (tt_toque)(x, y); } while (0)
#define tt_arrasta(a, b, c, d, t) do { if (pode_tocar()) (tt_arrasta)(a, b, c, d, t); } while (0)
#define tt_longo(a, b, c, d) do { if (pode_tocar()) (tt_longo)(a, b, c, d); } while (0)
static char doom_base[64], doom_cmd[256];

static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
/* k-ésimo item da seção (0 = qualquer): "item <zona> <id> <seção> <fav> <nome>" */
static int item(int k, char sec, char *base, char *nome, int *fav) {
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z, f; char b[64], s, nm[64] = "";
        if (sscanf(l, "item %d %63s %c %d %63[^\n]", &z, b, &s, &f, nm) >= 4 && (!sec || s == sec) && k-- == 0) {
            if (base) snprintf(base, 64, "%s", b);
            if (nome) snprintf(nome, 64, "%s", nm);
            if (fav) *fav = f;
            return z;
        }
    }
    if (base) base[0] = 0;
    if (nome) nome[0] = 0;
    return 0;
}
static int tem_item(const char *base) {
    for (int k = 0; ; k++) { char b[64]; if (!item(k, 0, b, NULL, NULL)) return 0; if (!strcmp(b, base)) return 1; }
}
static int conta_itens(char sec) { int n = 0; while (item(n, sec, NULL, NULL, NULL)) n++; return n; }
static void minus(const char *s, char *a, size_t n) { size_t i = 0; for (; s[i] && i < n - 1; i++) a[i] = (char)((s[i] >= 'A' && s[i] <= 'Z') ? s[i] + 32 : s[i]); a[i] = 0; }
static int comeca(const char *nome, const char *pref) { char a[128]; minus(nome, a, sizeof a); return !strncmp(a, pref, strlen(pref)); }
static int chip(const char *nome, int *cont) {   /* "chip <zona> <cont> <nome>" */
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z, c; char nm[64];
        if (sscanf(l, "chip %d %d %63[^\n]", &z, &c, nm) == 3 && !strcmp(nm, nome)) { if (cont) *cont = c; return z; }
    }
    return 0;
}
static int zona_ret(int id, double *cx, double *cy, double *w, double *h) {
    char pref[32]; int n = snprintf(pref, sizeof pref, "z %d ", id);
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
        if (!strncmp(l, pref, n) && sscanf(l + n, "%lf %lf %lf %lf", cx, cy, w, h) == 4) return 1;
    return 0;
}
static void espera_sem_janela(int ms) {
    Window w[4]; double fim = tt_agora() + ms / 1000.0;
    while (tt_janelas_classe("menu-iniciar", w, 4) && tt_agora() < fim) tt_ms(50);
    tt_ms(250);
}
static const char *DT = "1";   /* abrir com dois toques (23/12): o teste escolhe pelo EST_DOIS_TOQUES */
static pid_t lanca(const char *bin, const char *idioma, const char *estado, int com_log, int area) {
    static char e[14][420]; int k = 0; char *env[15];
    snprintf(e[k], 420, "EST_CONF=%s", CONF); env[k] = e[k]; k++;
    snprintf(e[k], 420, "EST_INTERFACE=completa"); env[k] = e[k]; k++;
    snprintf(e[k], 420, "MENU_LOJA_INST=%s", INST); env[k] = e[k]; k++;
    if (TINI[0]) { snprintf(e[k], 420, "MENU_TELA_INICIAL=%s", TINI); env[k] = e[k]; k++; }
    snprintf(e[k], 420, "EST_DOIS_TOQUES=%s", DT); env[k] = e[k]; k++;
    snprintf(e[k], 420, "MENU_ESTADO=%s", estado ? estado : tt_estado); env[k] = e[k]; k++;
    snprintf(e[k], 420, "MENU_RECENTES=%s", REC); env[k] = e[k]; k++;
    snprintf(e[k], 420, "ESTACAO_IDIOMA=%s", idioma ? idioma : "pt"); env[k] = e[k]; k++;
    if (area) { snprintf(e[k], 420, "MENU_APPS=%s", APPS); env[k] = e[k]; k++; }
    if (ICONES[0]) { snprintf(e[k], 420, "MENU_ICONES=%s", ICONES); env[k] = e[k]; k++; }
    if (com_log) { snprintf(e[k], 420, "MENU_ABRE_LOG=%s", LOGA); env[k] = e[k]; k++; }
    env[k] = NULL;
    char *argv[] = {(char *)bin, NULL};
    espera_sem_janela(4000);
    return tt_lanca(argv, env);
}
static pid_t abre(const char *idioma) {
    unlink(tt_estado);
    pid_t p = lanca(BIN, idioma, NULL, 1, 1);
    tt_app = p; tt_classe = "menu-iniciar"; tt_espera("tela", "menu", 10000); tt_ms(500); tt_est_le();
    return p;
}
static int espera_sair(pid_t p, int ms) {
    double fim = tt_agora() + ms / 1000.0;
    while (tt_agora() < fim) { if (waitpid(p, NULL, WNOHANG) == p) return 1; tt_ms(50); }
    return 0;
}
static int linhas_log(char *ult, size_t n) {
    FILE *f = fopen(LOGA, "r"); char l[1100]; int k = 0; if (ult) ult[0] = 0;
    while (f && fgets(l, sizeof l, f)) { k++; l[strcspn(l, "\n")] = 0; if (ult) snprintf(ult, n, "%s", l); }
    if (f) fclose(f);
    return k;
}
/* toca na zona e espera o menu sair (ele fecha depois de abrir algo); devolve o comando anotado */
static int toca_e_sai(int z, char *cmd, size_t n) {
    int antes = linhas_log(NULL, 0); toca(z);
    if (z >= 1000 && z < 2000) {   /* ícone com "dois toques": o 1º só marca */
        tt_ms(350); tt_est_le(); if (app && waitpid(app, NULL, WNOHANG) != app && tt_est("marcado")[0]) toca(z);
    }
    int saiu = espera_sair(app, 5000); if (saiu) app = 0;
    int depois = linhas_log(cmd, n);
    if (!saiu) { tt_encerra(app); app = 0; }
    return saiu && depois == antes + 1;
}
/* 23/12 (est_toque_eh_clique): o gesto abriu um app? (o menu anota no log e sai); se saiu, abre o menu de novo */
#define Z_TILE_T 1000   /* Z_TILE do menu-iniciar.c */
static int lin_fx;
static pid_t abre(const char *idioma);
static int menu_abriu(void) {
    tt_ms(500); int saiu = app && waitpid(app, NULL, WNOHANG) == app, l = linhas_log(NULL, 0);
    if (!saiu && l == lin_fx) return 0;
    lin_fx = l; if (saiu) app = 0; else { tt_encerra(app); app = 0; }
    app = abre(NULL); return 1;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0; double c0 = atof(tt_est("conteudo")), Hh = tt_est_int("H"), Ww = tt_est_int("W");
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        if (id == 10 || id == 11) continue;
        int cortado = id >= 100 && (cy - h / 2 <= c0 + 1 || cy + h / 2 >= Hh - 1 || cx - w / 2 <= 1 || cx + w / 2 >= Ww - 1);
        if (cortado) continue;
        if (w < 36 || h < 36) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f)", id, w, h); }
    }
    return ruins;
}
static int toca_chip(const char *nome, int *cont) {
    tt_est_le(); int zc = chip(nome, cont), x, y, ox = 0, oy = 0; double cx, cy, w, h;
    if (!zc) return 0;
    sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    int menor = 99999; for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int id; if (sscanf(l, "z %d", &id) == 1 && id >= 100 && id < 200 && id < menor) menor = id; }
    int dir0 = zc < menor ? 1 : 0;
    for (int dd = 0; dd < 2 && !tt_zona(zc, &x, &y); dd++)
        for (int i = 0; i < 12 && !tt_zona(zc, &x, &y) && zona_ret(11, &cx, &cy, &w, &h); i++) {
            int dir = dd ? !dir0 : dir0;
            int a = ox + (int)(cx + (dir ? -w * 0.3 : w * 0.3)), b = ox + (int)(cx + (dir ? w * 0.3 : -w * 0.3));
            tt_arrasta(a, oy + (int)cy, b, oy + (int)cy, 300); tt_est_le();
        }
    if (!tt_zona(zc, &x, &y)) return 0;
    tt_toque(x, y); tt_ms(300); tt_est_le(); return 1;
}
static void digita_busca(const char *s) {
    tt_est_le();
    if (!tt_est_int("foco_busca")) { toca(1); tt_espera("foco_busca", "1", 3000); }
    if (tt_est("busca")[0]) { toca(2); tt_ms(300); tt_est_le(); }
    tt_digita(s); tt_ms(400); tt_est_le();
}
/* tempo de abrir: do lançamento até a janela aparecer (e, no 3.0, até o 1º desenho publicar o estado) */
/* tempo de abrir: do lançamento até a janela aparecer e até o 1º desenho (a janela nasce branca; nos dois menus o alto
   da janela é o cabeçalho escuro depois de desenhar) */
static int mede_abrir(const char *bin, int novo, int *ms_desenho) {
    char est[300]; snprintf(est, sizeof est, "%s/estado-tempo", tt_dir); unlink(est);
    pid_t p = lanca(bin, NULL, est, 1, novo); double t0 = tt_agora();
    int ms = -1; *ms_desenho = -1; Window w[4];
    while (tt_agora() - t0 < 15) {
        if (ms < 0 && tt_janelas_classe("menu-iniciar", w, 4)) ms = (int)((tt_agora() - t0) * 1000);
        if (ms >= 0) {
            XWindowAttributes a; int x = 0, y = 0; Window ch;
            if (XGetWindowAttributes(tt_d, w[0], &a) && XTranslateCoordinates(tt_d, w[0], tt_raiz, 0, 0, &x, &y, &ch)) {
                XImage *im = XGetImage(tt_d, tt_raiz, x + a.width / 2, y + 4, 1, 1, AllPlanes, ZPixmap);
                if (im) {
                    unsigned long px = XGetPixel(im, 0, 0), branco = im->bits_per_pixel == 16 ? 0xffff : 0xffffff; XDestroyImage(im);
                    if ((px & branco) != branco) { *ms_desenho = (int)((tt_agora() - t0) * 1000); break; }
                }
            }
        }
        tt_ms(10);
    }
    tt_ms(800); tt_encerra(p); espera_sem_janela(4000);
    return ms;
}
static void tempos(void) {
    int n_ant = 0, s_ant = 0, d_ant = 0, n_nov = 0, s_nov = 0, s_des = 0, d;
    for (int i = 0; i < 3; i++) {
        if (ANTIGO[0] && !access(ANTIGO, X_OK)) { int m = mede_abrir(ANTIGO, 0, &d); if (m >= 0) { s_ant += m; d_ant += d > 0 ? d : m; n_ant++; } }
        int m = mede_abrir(BIN, 1, &d); if (m >= 0) { s_nov += m; s_des += d > 0 ? d : m; n_nov++; }
    }
    int ant = n_ant ? s_ant / n_ant : -1, dant = n_ant ? d_ant / n_ant : -1, nov = n_nov ? s_nov / n_nov : -1, des = n_nov ? s_des / n_nov : -1;
    tt_anota("TEMPO de abrir (média de 3): antes (%s) janela %d ms, desenhado %d ms; novo janela %d ms, desenhado %d ms\n", ANTIGO[0] ? ANTIGO : "—", ant, dant, nov, des);
    tt_passo("M0", "abre rápido (desenhado ≤ o menu de antes, ou < 1,5 s)", des >= 0 && (des < 1500 || (dant > 0 && des <= dant)), "antes %d/%d ms, novo %d/%d ms (janela/desenhado)", ant, dant, nov, des);
}

static void roda(void) {
    char det[600], b1[64], n1[64]; int c, f0, f1, fv0, fv1, z;
    limpa_aba(); app = abre(NULL); tt_est_le();
    int napps = tt_est_int("apps");
    tt_passo("M1", "abre no Início com os apps", !strcmp(tt_est("tela"), "menu") && !strcmp(tt_est("chip"), "Início") && napps >= 10, "chip=%s apps=%d", tt_est("chip"), napps);
    tt_png("inicio");
    { int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); tt_calibra(ox + 30, oy + 30); }
    /* 3.1: em (30,30) agora fica a busca (o ⊞ saiu): o toque de ajuste a foca; Esc solta e espera o teclado sair
       (o "teclado esconder" é ignorado nos 3 s depois de abrir) */
    tt_est_le(); if (tt_est_int("foco_busca")) { tt_tecla_ks(XK_Escape, 0); tt_ms(3500); tt_espera("teclado", "0", 3000); tt_ms(800); tt_est_le(); }
    if (!app || !tt_vivo(app)) { app = abre(NULL); }
    tt_est_le();
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("M2", "alvos de toque ≥ 36 px (premissa de 24/12)", r == 0, "%s", det);
    { int estr = 0, mais = 0, loja = 0, conf = 0; for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int id;
          if (sscanf(l, "z %d", &id) == 1) { if (id >= 2000) estr++; if (id == 6) mais = 1; if (id == 3) loja = 1; if (id == 4) conf = 1; } }
      tt_passo("M2b", "clean: nenhuma zona de ★ nos apps; cabeçalho só com busca, ⏻ e ⋯", estr == 0 && mais && !loja && !conf && tt_zona(5, &(int){0}, &(int){0}),
               "zonas de estrela %d, ⋯ %d, Loja/Config no cabeçalho %d/%d", estr, mais, loja, conf); }
    toca_chip("Todos", NULL);   /* 3.1: o Início só tem Recentes/Favoritos; a grade longa é o chip Todos */
    int ic0 = tt_est_int("icones");
    tt_passo("M3", "ícones lidos sob demanda (só os que aparecem)", ic0 > 0 && ic0 < napps, "%d ícones lidos de %d apps", ic0, napps);
    { int x, y, z = 0; tt_est_le();   /* M3b (23/12): arrastar/segurar num app nunca o abre */
      for (int id = Z_TILE_T; id < Z_TILE_T + 200 && !z; id++) if (tt_zona(id, &x, &y) && y > 70 && y < tt_H - 130) z = id;
      if (z) { char d6[400]; lin_fx = linhas_log(NULL, 0); int n6 = tt_gestos_fantasma(x, y, menu_abriu, d6, sizeof d6);
               tt_passo("M3b", "rolar/segurar num app nunca o abre (o toque curto é o M8+)", n6 == 0, "zona %d em (%d,%d): %s", z, x, y, d6); }
      else tt_pula("M3b", "rolar/segurar nunca abre", "sem app fora da faixa de baixo");
      tt_est_le(); }
    double cx, cy, w, h; int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    if (zona_ret(10, &cx, &cy, &w, &h)) {
        int r0 = tt_est_int("rol");
        tt_arrasta(ox + (int)cx, oy + (int)(cy + h / 3), ox + (int)cx, oy + (int)(cy - h / 3), 500); tt_est_le();
        int r1 = tt_est_int("rol"), ic1 = tt_est_int("icones");
        tt_passo("M4", "arrastar o dedo rola a grade (e lê os ícones novos)", r1 > r0 && ic1 >= ic0, "rol %d → %d (máx %s), ícones %d → %d", r0, r1, tt_est("rol_max"), ic0, ic1);
        tt_png("rolada");
        tt_arrasta(ox + (int)cx, oy + (int)(cy - h / 3), ox + (int)cx, oy + (int)(cy + h / 3), 400);
        tt_arrasta(ox + (int)cx, oy + (int)(cy - h / 3), ox + (int)cx, oy + (int)(cy + h / 3), 400);
    }
    tt_est_le();
    if (tt_est_int("rol_chips_max") > 0 && zona_ret(11, &cx, &cy, &w, &h)) {
        tt_arrasta(ox + (int)(cx + w / 4), oy + (int)cy, ox + (int)(cx - w / 4), oy + (int)cy, 400); tt_est_le();
        int rc = tt_est_int("rol_chips");
        tt_passo("M5", "arrastar os chips de lado mostra mais categorias", rc > 0, "rol_chips=%d (máx %s)", rc, tt_est("rol_chips_max"));
        tt_png("chips");
    } else tt_pula("M5", "arrastar os chips", "todos os chips cabem na tela");
    /* M6 categoria */
    tt_est_le();
    const char *cat = chip("Jogos", &c) ? "Jogos" : "Internet";
    toca_chip(cat, &c);
    tt_passo("M6", "tocar no chip de uma categoria filtra a grade", !strcmp(tt_est("chip"), cat) && tt_est_int("visiveis") == c && c > 0, "chip=%s visíveis=%s (chip diz %d)", tt_est("chip"), tt_est("visiveis"), c);
    tt_png("categoria");
    /* M7 segurar = folha do app; Favoritar (e de novo Desfavoritar) */
    f0 = tt_est_int("favoritos"); z = item(0, 'c', b1, n1, &fv0);
    if (z && tt_zona(z, &ox, &oy)) {
        int x = ox, y = oy; tt_longo(x, y, 0, 0); tt_est_le();
        int folha_ok = !strcmp(tt_est("folha"), "app") && !strcmp(tt_est("folha_app"), b1);
        int zf = tt_zona(21, &x, &y), zd = tt_zona(22, &x, &y);
        tt_passo("M7a", "segurar um app abre a folha (Favoritar, Fixar no dock)", folha_ok && zf && zd, "folha=%s app=%s zonas fav %d dock %d", tt_est("folha"), tt_est("folha_app"), zf, zd);
        tt_png("folha-app");
        toca(21); tt_est_le(); f1 = tt_est_int("favoritos"); item(0, 'c', NULL, NULL, &fv1);
        int ok1 = f1 == f0 + (fv0 ? -1 : 1) && fv1 == !fv0 && !tt_est("folha")[0]; char m1[200]; snprintf(m1, sizeof m1, "%s", tt_est("msg"));
        tt_ms(800); tt_est_le(); if (tt_zona(z, &x, &y)) tt_longo(x, y, 0, 0);
        toca(21); tt_est_le(); int f2 = tt_est_int("favoritos"), fv2; item(0, 'c', NULL, NULL, &fv2);
        tt_passo("M7", "folha → Favoritar alterna o favorito (e de novo desfaz)", ok1 && f2 == f0 && fv2 == fv0, "%s: favoritos %d → %d → %d, aviso «%s»", n1, f0, f1, f2, m1);
    } else tt_passo("M7", "favorito pela folha", 0, "sem item na categoria");
    /* M8 Fixar no dock (dock@completa) e Remover */
    tt_ms(800); tt_est_le(); z = item(0, 'c', b1, n1, NULL);
    if (z && tt_zona(z, &ox, &oy)) {
        char d0[700], d1[700], d2[700], k1[80]; snprintf(d0, sizeof d0, "%s", tt_est("dock")); snprintf(k1, sizeof k1, ",%s,", b1);
        int x = ox, y = oy; tt_longo(x, y, 0, 0); toca(22); tt_ms(300); tt_est_le();
        snprintf(d1, sizeof d1, ",%s,", tt_est("dock")); char cv1[700]; snprintf(cv1, sizeof cv1, "%s", conf_val("dock@completa"));
        tt_ms(800); tt_est_le(); if (tt_zona(z, &x, &y)) tt_longo(x, y, 0, 0);
        tt_est_le(); int diz_remover = tt_est_int("folha_dock");
        toca(22); tt_ms(300); tt_est_le(); snprintf(d2, sizeof d2, "%s", tt_est("dock"));
        tt_passo("M8", "folha → Fixar no dock grava dock@completa; de novo, Remover do dock", strstr(d1, k1) && strstr(cv1, b1) && diz_remover && !strcmp(d2, d0),
                 "%s: dock «%s» → «%s» → «%s» (conf dock@completa=«%s»)", n1, d0, d1, d2, cv1);
        conf_poe("dock@completa", NULL);
    } else tt_passo("M8", "Fixar no dock", 0, "sem item na categoria");
    /* MF1 toque fora fecha a folha sem fazer nada */
    tt_est_le(); z = item(0, 'c', b1, n1, NULL);
    if (z && tt_zona(z, &ox, &oy)) {
        int ff = tt_est_int("favoritos"), x0 = 0, y0 = 0; tt_longo(ox, oy, 0, 0); tt_est_le(); int aberta = !strcmp(tt_est("folha"), "app");
        sscanf(tt_est("origem"), "%d %d", &x0, &y0); tt_toque(x0 + 12, y0 + 12); tt_est_le();
        tt_passo("MF1", "toque fora da folha fecha sem mudar nada (e sem fechar o menu)", aberta && !tt_est("folha")[0] && tt_est_int("favoritos") == ff && tt_vivo(app), "aberta=%d folha agora=«%s»", aberta, tt_est("folha"));
    }
    /* M9 Favoritos */
    toca_chip("Favoritos", &c);
    tt_passo("M9", "chip Favoritos mostra só os favoritos", !strcmp(tt_est("chip"), "Favoritos") && tt_est_int("visiveis") == tt_est_int("favoritos"), "visíveis=%s favoritos=%s", tt_est("visiveis"), tt_est("favoritos"));
    toca_chip("Todos", &c);
    tt_passo("M10b", "chip Todos mostra todos os apps (com o título \"Todos os apps · N\")", !strcmp(tt_est("chip"), "Todos") && tt_est_int("visiveis") == napps && conta_itens('t') > 0, "chip=%s visíveis=%s de %d", tt_est("chip"), tt_est("visiveis"), napps);
    toca_chip("Início", NULL);
    tt_passo("M10", "chip Início só com Recentes + Favoritos (sem repetir a lista inteira)", !strcmp(tt_est("chip"), "Início") && conta_itens('t') == 0 && conta_itens('c') == 0, "chip=%s itens 't' %d, recentes %s, favoritos %s", tt_est("chip"), conta_itens('t'), tt_est("recentes"), tt_est("favoritos"));
    /* M11 busca: teclado e campo à vista */
    toca(1); tt_espera("foco_busca", "1", 3000); tt_est_le();
    int Hj = tt_est_int("H");
    int vis_campo = zona_ret(1, &cx, &cy, &w, &h) && cy - h / 2 >= -2 && cy + h / 2 <= Hj + 2;
    tt_passo("M11", "tocar na busca abre o teclado com o campo à vista", tt_est_int("foco_busca") && tt_est_int("teclado") && vis_campo, "teclado=%s janela %sx%d campo y=%.0f", tt_est("teclado"), tt_est("W"), Hj, cy);
    tt_png("teclado");
    digita_busca("navegador"); item(0, 0, b1, n1, NULL);
    { char ns[400]; snprintf(ns, sizeof ns, "%s/netsurf.desktop", APPS); int tem_ns = tt_existe(ns);
      tt_passo("M12", "busca \"navegador\" acha apps pela descrição (e o NetSurf, se instalado)", tt_est_int("visiveis") >= 2 && (!tem_ns || tem_item("netsurf")),
               "visíveis=%s 1º=%s, NetSurf %s", tt_est("visiveis"), n1, !tem_ns ? "não instalado" : tem_item("netsurf") ? "achado" : "NÃO achado"); }
    tt_png("busca-navegador");
    digita_busca("doom"); item(0, 0, doom_base, n1, NULL);
    tt_passo("M13", "busca \"doom\" acha o DOOM primeiro, enquanto digita", comeca(n1, "doom") && !tt_est_int("aprox"), "visíveis=%s 1º=%s", tt_est("visiveis"), n1);
    digita_busca("dood"); item(0, 0, b1, n1, NULL);
    tt_passo("M14", "busca \"dood\" (1 letra errada) mostra o DOOM como aproximado", tem_item(doom_base) && tt_est_int("aprox"), "visíveis=%s aprox=%s 1º=%s", tt_est("visiveis"), tt_est("aprox"), n1);
    tt_png("busca-dood");
    digita_busca("DÓÓM"); item(0, 0, b1, n1, NULL);
    tt_passo("M15", "busca \"DÓÓM\" ignora acento e maiúsculas", !strcmp(b1, doom_base) && !tt_est_int("aprox"), "busca=«%s» 1º=%s", tt_est("busca"), n1);
    digita_busca("musica"); int achou = 0;
    for (int k = 0; item(k, 0, b1, n1, NULL); k++) { char dn[64]; minus(n1, dn, sizeof dn); if (strstr(dn, "musica") || strstr(dn, "música")) achou = 1; }
    tt_passo("M16", "busca \"musica\" (sem acento) acha o app com \"música\" no nome", achou, "visíveis=%s", tt_est("visiveis"));
    digita_busca("jogos"); int vj = tt_est_int("visiveis"), cj = 0; chip("Jogos", &cj);
    tt_passo("M17", "busca pela categoria (\"jogos\") acha os jogos", vj >= 1 && vj >= cj, "visíveis=%d (Jogos tem %d)", vj, cj);
    toca(2); tt_ms(300); tt_est_le();
    tt_passo("M18", "✕ limpa a busca", !tt_est("busca")[0], "busca=«%s» visíveis=%s", tt_est("busca"), tt_est("visiveis"));
    /* M19 Enter abre o 1º resultado */
    { int antes = linhas_log(NULL, 0); char ult[600];
      tt_digita("doom\n"); int saiu = espera_sair(app, 5000); if (saiu) app = 0; else { tt_encerra(app); app = 0; }
      int depois = linhas_log(ult, sizeof ult); snprintf(doom_cmd, sizeof doom_cmd, "%s", ult);
      char *rc = tt_le_arq(REC); int rec_ok = rc && !strncmp(rc, doom_base, strlen(doom_base)) && rc[strlen(doom_base)] == '\t';
      tt_passo("M19", "Enter abre o 1º resultado (e o menu fecha)", saiu && depois == antes + 1 && strstr(ult, "doom") && rec_ok, "saiu=%d comando=«%s» recentes=«%.40s»", saiu, ult, rc ? rc : "");
      free(rc); }
    /* M20 Recentes */
    app = abre(NULL); item(0, 'r', b1, n1, NULL);
    tt_passo("M20", "reaberto: \"Recentes\" no topo com o DOOM", tt_est_int("recentes") >= 1 && !strcmp(b1, doom_base), "recentes=%s 1º=%s", tt_est("recentes"), b1);
    tt_png("recentes");
    { char cmd[600]; z = item(0, 'r', NULL, NULL, NULL);
      int ok = z && toca_e_sai(z, cmd, sizeof cmd);
      tt_passo("M21", "tocar num recente abre o app", ok && !strcmp(cmd, doom_cmd), "comando=«%s»", cmd); }
    /* M22 abrir pela grade de uma categoria */
    app = abre(NULL); toca_chip("Internet", NULL); z = item(0, 'c', b1, n1, NULL);
    { char cmd[600]; int ok = z && toca_e_sai(z, cmd, sizeof cmd);
      tt_passo("M22", "tocar num app da grade abre o app", ok && cmd[0], "%s → «%s»", n1, cmd); }
    /* M23–M25: Energia no cabeçalho; Configurações, Loja e Opções do menu no ⋯ */
    { app = abre(NULL); char cmd[600]; int ok = toca_e_sai(5, cmd, sizeof cmd);
      tt_passo("M24", "⏻ no cabeçalho abre o menu do Power", ok && !strcmp(cmd, "menu-energia"), "comando=«%s»", cmd); }
    const char *at[3][3] = {{"M23", "configuracoes", "⋯ → Configurações"}, {"M25", "loja", "⋯ → Loja"}, {"M25b", "configuracoes tela-inicial#menu", "⋯ → Opções do menu"}};
    int zat[3] = {4, 3, 26};
    for (int i = 0; i < 3; i++) {
        app = abre(NULL); toca(6); tt_ms(300); tt_est_le(); int aberta = !strcmp(tt_est("folha"), "mais");
        if (i == 0) tt_png("folha-mais");
        char cmd[600]; int ok = aberta && toca_e_sai(zat[i], cmd, sizeof cmd);
        tt_passo(at[i][0], at[i][2], ok && !strcmp(cmd, at[i][1]), "folha=%d comando=«%s»", aberta, cmd);
        if (app) { tt_encerra(app); app = 0; }
    }
    /* MU1–MU3: apps da Loja na folha (Ver na Loja, Desinstalar com 2º toque); app da imagem não tem esses itens */
    app = abre(NULL);
    { int x, y, zd = 0; digita_busca("doom"); tt_ms(3300); tt_est_le(); zd = item(0, 0, NULL, NULL, NULL);   /* teclado: "esconder" só vale 3 s depois de abrir */
      if (zd && tt_zona(zd, &x, &y)) {
          tt_longo(x, y, 0, 0); tt_espera("teclado", "0", 3000); tt_ms(1200); tt_est_le(); char lj[64]; snprintf(lj, sizeof lj, "%s", tt_est("folha_loja"));
          int tem = tt_zona(23, &x, &y) && tt_zona(24, &x, &y);
          tt_passo("MU1", "app da Loja: a folha tem Ver na Loja e Desinstalar", !strcmp(lj, "pacote-doom") && tem, "folha_loja=«%s» zonas %d", lj, tem);
          int l0 = linhas_log(NULL, 0); toca(24); tt_est_le(); int armou = tt_est_int("desinst") && linhas_log(NULL, 0) == l0;
          tt_png("folha-desinstalar");
          toca(24); tt_est_le(); char ult[600]; int l1 = linhas_log(ult, sizeof ult);
          tt_passo("MU2", "Desinstalar: 1º toque só arma, o 2º roda \"lojactl remover\" (menu continua aberto)", armou && l1 == l0 + 1 && !strcmp(ult, "lojactl remover pacote-doom") && tt_vivo(app), "armou=%d comando=«%s»", armou, ult);
          tt_est_le(); zd = item(0, 0, NULL, NULL, NULL);
          if (zd && tt_zona(zd, &x, &y)) { tt_longo(x, y, 0, 0); char cmd[600]; int ok = toca_e_sai(23, cmd, sizeof cmd);
              tt_passo("MU3", "Ver na Loja abre \"loja --app <id>\"", ok && !strcmp(cmd, "loja --app pacote-doom"), "comando=«%s»", cmd); }
      } else tt_passo("MU1", "app da Loja na folha", 0, "DOOM não achado");
      if (app) { tt_encerra(app); app = 0; } }
    app = abre(NULL); toca_chip("Todos", NULL);
    { int x, y, zi = 0; char bb[64]; for (int k = 0; (zi = item(k, 't', bb, NULL, NULL)); k++) if (strcmp(bb, "doom") && tt_zona(zi, &x, &y) && y < tt_H - 130) break;
      if (zi && tt_zona(zi, &x, &y)) { tt_longo(x, y, 0, 0); tt_est_le();
          tt_passo("MU4", "app da imagem: a folha não oferece Loja nem Desinstalar", !strcmp(tt_est("folha"), "app") && !tt_est("folha_loja")[0] && !tt_zona(23, &x, &y) && !tt_zona(24, &x, &y), "app=%s folha_loja=«%s»", bb, tt_est("folha_loja")); }
      tt_encerra(app); app = 0; }
    /* MA1–MA8: aba inicial (menu_aba) */
    limpa_aba();
    app = abre(NULL); toca(6); tt_ms(300); toca(25); tt_ms(300); tt_est_le();
    { int ab = !strcmp(tt_est("folha"), "aba"), zt = 0; tt_png("folha-aba");
      for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int id; char v[64]; if (sscanf(l, "abaop %d %63s", &id, v) == 2 && !strcmp(v, "todos")) zt = id; }
      if (zt) toca(zt);
      tt_ms(300); tt_est_le(); char cv[100]; snprintf(cv, sizeof cv, "%s", conf_val("menu_aba@completa"));
      tt_encerra(app); app = abre(NULL);
      tt_passo("MA1", "⋯ → Abrir sempre em… → Todos grava menu_aba@completa e o menu reabre em Todos", ab && zt && !strcmp(cv, "todos") && !strcmp(tt_est("chip"), "Todos"), "folha aba=%d conf=«%s» chip=%s", ab, cv, tt_est("chip"));
      tt_encerra(app); app = 0; }
    conf_poe("menu_aba@completa", "favoritos"); app = abre(NULL);
    tt_passo("MA2", "menu_aba=favoritos abre em Favoritos", !strcmp(tt_est("chip"), "Favoritos") && !strcmp(tt_est("aba"), "favoritos"), "chip=%s aba=%s", tt_est("chip"), tt_est("aba"));
    tt_encerra(app);
    { const char *cat = chip("Jogos", NULL) ? "Jogos" : "Internet"; char v[64]; snprintf(v, sizeof v, "cat:%s", cat);
      conf_poe("menu_aba@completa", v); app = abre(NULL);
      tt_passo("MA3", "menu_aba=cat:<categoria> abre na categoria", !strcmp(tt_est("chip"), cat), "pedido %s, chip=%s", v, tt_est("chip")); tt_encerra(app); }
    conf_poe("menu_aba@completa", "busca"); app = abre(NULL);
    tt_passo("MA4", "menu_aba=busca abre com o campo focado e o teclado", tt_est_int("foco_busca") && tt_est_int("teclado"), "foco=%s teclado=%s", tt_est("foco_busca"), tt_est("teclado"));
    tt_png("aba-busca"); tt_encerra(app);
    conf_poe("menu_aba@completa", "recentes"); app = abre(NULL);
    tt_passo("MA5", "menu_aba=recentes abre no Início com todos os recentes", !strcmp(tt_est("aba"), "recentes") && conta_itens('r') == tt_est_int("recentes"), "aba=%s itens r %d de %s", tt_est("aba"), conta_itens('r'), tt_est("recentes"));
    tt_encerra(app);
    conf_poe("menu_aba@completa", "ultima"); conf_poe("menu_aba_ultima@completa", NULL); app = abre(NULL);
    { int c0 = !strcmp(tt_est("chip"), "Início"); toca_chip("Internet", NULL); tt_encerra(app); char cv[100]; snprintf(cv, sizeof cv, "%s", conf_val("menu_aba_ultima@completa"));
      app = abre(NULL);
      tt_passo("MA6", "menu_aba=ultima: reabre na última aba (guardada em menu_aba_ultima@completa)", c0 && !strcmp(cv, "cat:Internet") && !strcmp(tt_est("chip"), "Internet"), "1ª=%d conf=«%s» chip=%s", c0, cv, tt_est("chip"));
      tt_encerra(app); }
    conf_poe("menu_aba@completa", NULL); conf_poe("menu_aba_ultima@completa", NULL); app = abre(NULL);
    { int zc = chip("Favoritos", NULL), x, y; if (zc && tt_zona(zc, &x, &y)) tt_longo(x, y, 0, 0); tt_est_le();
      tt_passo("MA7", "segurar um chip = abrir sempre aqui (menu_aba@completa=favoritos)", !strcmp(conf_val("menu_aba@completa"), "favoritos") && tt_est("msg")[0], "conf=«%s» aviso «%s»", conf_val("menu_aba@completa"), tt_est("msg"));
      tt_encerra(app); }
    limpa_aba(); conf_poe("menu_aba", "favoritos"); conf_poe("menu_aba@classica", "todos"); app = abre(NULL);
    tt_passo("MA8", "sufixo por interface: sem menu_aba@completa vale menu_aba; o @classica não vaza", !strcmp(tt_est("chip"), "Favoritos") && !strcmp(tt_est("interface"), "completa"), "chip=%s interface=%s", tt_est("chip"), tt_est("interface"));
    tt_encerra(app); app = 0; limpa_aba();
    /* M26 repouso */
    app = abre(NULL); tt_ms(3000);
    long c1 = tt_cpu_ticks(app), fk1 = tt_forks(); tt_ms(10000); long c2 = tt_cpu_ticks(app), fk2 = tt_forks();
    long rss = tt_rss_kb(app);
    tt_passo("M26", "repouso: CPU ~0 em 10 s, RAM baixa", c1 >= 0 && c2 - c1 <= 2 && rss > 0 && rss < 16000,
             "CPU %ld tiques (%.1f%%), forks do sistema +%ld, RSS %ld KB", c2 - c1, (c2 - c1) / 10.0, fk2 - fk1, rss);
    /* M27 instância única */
    Window ws[8]; int nw0 = tt_janelas_classe("menu-iniciar", ws, 8);
    char e2[400]; snprintf(e2, sizeof e2, "%s/estado2", tt_dir);
    { char *argv[] = {BIN, NULL}; char a1[420], a2[420]; snprintf(a1, sizeof a1, "MENU_ESTADO=%s", e2); snprintf(a2, sizeof a2, "MENU_ABRE_LOG=%s", LOGA);
      char *env[] = {a1, a2, NULL}; pid_t p2 = tt_lanca(argv, env); int saiu = espera_sair(p2, 4000);
      if (!saiu) tt_encerra(p2);
      tt_ms(300); int nw1 = tt_janelas_classe("menu-iniciar", ws, 8);
      tt_passo("M27", "abrir de novo não cria 2ª janela", saiu && nw0 == 1 && nw1 == 1, "2º processo saiu=%d, janelas %d → %d", saiu, nw0, nw1); }
    int ms = tt_encerra(app); app = 0;
    tt_passo("M28", "SIGTERM: sai rápido", ms >= 0 && ms < 1000, "saiu em %d ms", ms);
    /* M29 inglês */
    app = abre("en"); Window wn[4]; char *nome = NULL;
    if (tt_janelas_classe("menu-iniciar", wn, 4)) XFetchName(tt_d, wn[0], &nome);
    tt_passo("M29", "idioma en: título \"Apps\"", nome && !strcmp(nome, "Apps"), "título=«%s»", nome ? nome : "");
    tt_png("ingles");
    if (nome) XFree(nome);
    tt_encerra(app); app = 0;
    /* M30 abrir um app de verdade (só no tablet) */
    if (getenv("MENU_REAL") && !strcmp(getenv("MENU_REAL"), "1")) {
        Window wc[4];
        if (tt_janelas_classe("calculadora", wc, 4)) tt_pula("M30", "abrir a Calculadora de verdade", "ela já estava aberta");
        else {
            unlink(tt_estado); app = lanca(BIN, NULL, NULL, 0, 0); tt_app = app; tt_espera("tela", "menu", 10000); tt_ms(500);
            digita_busca("calculadora"); item(0, 0, b1, n1, NULL);
            double t0 = tt_agora(); tt_digita("\n"); int saiu = espera_sair(app, 5000); if (saiu) app = 0;
            int ok = 0; while (tt_agora() - t0 < 12 && !(ok = tt_janelas_classe("calculadora", wc, 4))) tt_ms(50);
            double dt = tt_agora() - t0; tt_ms(800); tt_png("calculadora");
            tt_passo("M30", "Enter na busca abre a Calculadora de verdade", saiu && ok, "1º=%s, janela em %.1f s", n1, dt);
            if (ok) {   /* fecha pelo ✕ (WM_DELETE_WINDOW) */
                XEvent ev; memset(&ev, 0, sizeof ev); ev.xclient.type = ClientMessage; ev.xclient.window = wc[0];
                ev.xclient.message_type = XInternAtom(tt_d, "WM_PROTOCOLS", False); ev.xclient.format = 32;
                ev.xclient.data.l[0] = XInternAtom(tt_d, "WM_DELETE_WINDOW", False); ev.xclient.data.l[1] = CurrentTime;
                XSendEvent(tt_d, wc[0], False, NoEventMask, &ev); XSync(tt_d, False);
                for (int i = 0; i < 60 && tt_janelas_classe("calculadora", wc, 4); i++) tt_ms(50);
            }
            if (app) { tt_encerra(app); app = 0; }
        }
    } else tt_pula("M30", "abrir um app de verdade", "MENU_REAL=1 só no tablet");
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    int ja = tt_W < tt_H; char antes[32] = "normal";
    if (!ja) {
        if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela (rode num Xvfb 480x800)"); return; }
        tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null");
        FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); }
        /* 25/12: girar só o X e o toque (o gira-tela grava tela_rotacao no estacao.conf DE VERDADE) */
        tt_roda_limpo("xrandr -o right && xinput set-prop silead_ts 'Coordinate Transformation Matrix' 0 1 0 -1 0 1 0 0 1 2>/dev/null"); tt_ms(4000);
        XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height;
        tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    }
    app = abre(NULL); char det[400];
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem (≥ 36 px)", tt_W < tt_H && r == 0 && tt_est_int("W") < tt_est_int("H"), "tela %dx%d janela %sx%s%s", tt_W, tt_H, tt_est("W"), tt_est("H"), det);
    tt_png("retrato");
    /* colunas: itens da 1ª fileira (mesmo y) da maior categoria (o Início pode ter Recentes/Favoritos ocupando a tela) */
    { int melhor = 0; char nm[64] = "";
      for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int zz, cc; char n2[64];
          if (sscanf(l, "chip %d %d %63[^\n]", &zz, &cc, n2) == 3 && strcmp(n2, "Início") && strcmp(n2, "Favoritos") && strcmp(n2, "Todos") && cc > melhor) { melhor = cc; snprintf(nm, sizeof nm, "%s", n2); } }
      if (nm[0]) toca_chip(nm, NULL); }
    int cols = 0; double y0 = -1;
    for (int k = 0; ; k++) { int z = item(k, 'c', NULL, NULL, NULL); double a, b, w, h; if (!z) break; if (!zona_ret(z, &a, &b, &w, &h)) continue;
        if (y0 < 0) y0 = b;
        if (fabs(b - y0) < 2) cols++; else break; }
    tt_passo("R2", "retrato: grade com 3 a 5 colunas", cols >= 3 && cols <= 5, "%d colunas", cols);
    digita_busca("doom"); char b1[64], n1[64]; item(0, 0, b1, n1, NULL); double a1, bb, w1, h1;
    tt_passo("R3", "retrato: busca com o teclado aberto, campo à vista", comeca(n1, "doom") && zona_ret(1, &a1, &bb, &w1, &h1) && bb + h1 / 2 <= tt_est_int("H"), "1º=%s campo y=%.0f janela H=%s", n1, bb, tt_est("H"));
    tt_png("retrato-busca");
    tt_encerra(app); app = 0;   /* ao sair, o menu esconde o teclado */
    if (!ja) {
        if (!strcmp(antes, "normal")) tt_roda_limpo("xrandr -o normal && xinput set-prop silead_ts 'Coordinate Transformation Matrix' 1 0 0 0 1 0 0 0 1 2>/dev/null");
        else { char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); }
        tt_ms(3000);
    }
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
/* MD1–MD4: abrir com dois toques (23/12) */
static void dois_toques(void) {
    int x = 0, y = 0, z = 0; char cmd[1100];
    DT = "1"; app = abre(NULL); toca_chip("Todos", NULL); tt_est_le();
    for (int id = Z_TILE_T; id < Z_TILE_T + 200 && !z; id++) if (tt_zona(id, &x, &y) && y > 70 && y < tt_H - 130) z = id;
    if (!z) { tt_pula("MD1", "dois toques", "sem app fora da faixa de baixo"); tt_encerra(app); app = 0; return; }
    tt_passo("MD1", "opção ligada: o menu publica dois_toques=1", tt_est_int("dois_toques") == 1, "dois_toques=%s", tt_est("dois_toques"));
    int l0 = linhas_log(NULL, 0); tt_toque(x, y); tt_ms(400); tt_est_le();
    int vivo = app && waitpid(app, NULL, WNOHANG) != app;
    tt_passo("MD2", "1º toque num app só marca (o menu continua aberto)", vivo && tt_est("marcado")[0] && linhas_log(NULL, 0) == l0, "vivo=%d marcado=«%s» log %d → %d", vivo, tt_est("marcado"), l0, linhas_log(NULL, 0));
    tt_png("marcado");
    if (vivo) { tt_toque(x, y); int saiu = espera_sair(app, 5000); if (saiu) app = 0; int l1 = linhas_log(cmd, sizeof cmd);
        tt_passo("MD3", "2º toque no mesmo app abre", saiu && l1 == l0 + 1, "saiu=%d log %d → %d (%s)", saiu, l0, l1, cmd); }
    if (app) { tt_encerra(app); app = 0; }
    DT = "0"; app = abre(NULL); toca_chip("Todos", NULL); tt_est_le();
    l0 = linhas_log(NULL, 0);
    if (tt_zona(z, &x, &y)) tt_toque(x, y);
    int saiu = espera_sair(app, 5000); if (saiu) app = 0;
    tt_passo("MD4", "opção desligada: 1 toque abre (como no build 1451)", saiu && linhas_log(NULL, 0) == l0 + 1, "saiu=%d log %d → %d", saiu, l0, linhas_log(NULL, 0));
    if (app) { tt_encerra(app); app = 0; }
    DT = "1";
}
int main(void) {
    if (!tt_inicia("menu")) return 1;
    snprintf(BIN, sizeof BIN, "%s", getenv("MENU_BIN") ? getenv("MENU_BIN") : "menu-iniciar");
    snprintf(ANTIGO, sizeof ANTIGO, "%s", getenv("MENU_ANTIGO") ? getenv("MENU_ANTIGO") : "");
    snprintf(ICONES, sizeof ICONES, "%s", getenv("MENU_ICONES") ? getenv("MENU_ICONES") : "");
    const char *sem = getenv("MENU_SEMENTE") ? getenv("MENU_SEMENTE") : "/usr/share/applications";
    tt_rm_rf(AREA); mkdir(AREA, 0755);
    snprintf(APPS, sizeof APPS, AREA "/apps"); snprintf(REC, sizeof REC, AREA "/recentes"); snprintf(LOGA, sizeof LOGA, AREA "/abriu.log");
    char cmd[1200];
    snprintf(cmd, sizeof cmd, "mkdir -p %s && cp -L %s/*.desktop %s/ 2>/dev/null; "
             "grep -qil '^Name=DOOM' %s/*.desktop || printf '[Desktop Entry]\\nType=Application\\nName=DOOM\\nComment=Jogo de tiro clássico (teste do menu)\\nExec=doom\\nX-Categoria=Jogos\\n' > %s/doom.desktop; true",
             APPS, sem, APPS, APPS, APPS);
    tt_roda_limpo(cmd);
    /* 3.1: conf e Loja só do teste. O DOOM (de mentira ou não) passa por app da Loja ("pacote-doom") */
    snprintf(CONF, sizeof CONF, AREA "/estacao.conf"); snprintf(INST, sizeof INST, AREA "/instalados"); TINI[0] = 0;
    snprintf(cmd, sizeof cmd, "C=/mnt/sd/estacao.conf; [ -f $C ] || C=/tmp/estacao.conf; grep -v -e '^menu_aba' -e '^dock' $C > %s 2>/dev/null; "
             "mkdir -p %s; D=$(grep -il '^Name=DOOM' %s/*.desktop | head -1); echo \"usr/share/applications/$(basename $D)\" > %s/pacote-doom.lista; true", CONF, INST, APPS, INST);
    tt_roda_limpo(cmd);
    if (access("/usr/share/estacao/tela-inicial", R_OK)) { snprintf(TINI, sizeof TINI, AREA "/tela-inicial"); FILE *ti = fopen(TINI, "w"); if (ti) { fputs("navegador\narquivos\nloja\nconfiguracoes\napps\n", ti); fclose(ti); } }
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("menu-iniciar", ja, 4)) { tt_anota("ERRO: o menu iniciar já está aberto; feche antes do teste.\n"); return 1; }
    tt_anota("área de teste: %s (semente %s), binário %s\n", AREA, sem, BIN);
    int so = getenv("SO_DOIS") && !strcmp(getenv("SO_DOIS"), "1");
    if (!so) { tempos(); roda(); }
    if (app > 0) { tt_encerra(app); app = 0; }
    dois_toques();
    if (!so) retrato();
    tt_rm_rf(AREA);
    { struct stat sb; int vazio = stat("/tmp/menu-energia-teste.log", &sb) != 0 || sb.st_size == 0;
      tt_passo("MZ", "nenhuma ação de energia de verdade pedida (menu-energia-teste.log vazio)", vazio, "log %s; toques barrados pela guarda: %d", vazio ? "vazio" : "COM LINHAS", mt_bloqueios); }
    return tt_resumo();
}
