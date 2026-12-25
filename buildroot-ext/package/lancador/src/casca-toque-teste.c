/*
 * casca-toque-teste — "Abrir com dois toques" e toque × rolagem (NO6) na tela inicial das cascas (24/12/2026; DIRETRIZ
 * BÁSICA de 20/12): lançador da Completa (3.5) e Brisa Clássica (1.3, dock; --retro = área de trabalho da Retrô).
 *   CASCA=lancador|classica|retro   CASCA_BIN=<binário> (padrão: lancador ou brisa-classica)
 * Sobe a casca com 3 atalhos de mentira (/tmp/casca-toque-teste/apps + lista da tela inicial) e o registro de aberturas
 * (LANCADOR_ABRE_LOG / CLASSICA_ABRE_LOG): nenhum app de verdade abre. No tablet, a casca da imagem tem de estar PARADA
 * (scripts/teste-casca-toque-tablet.sh). O passo X8 troca dois_toques no estacao.conf e devolve o valor de antes.
 * Relatório: /tmp/casca-toque-teste.txt (passos com o prefixo L, K ou R).
 * F3 (24/12): o dock abre com 1 toque. Na Completa e na Clássica (L/K): X3 1 toque abre; X4 outro app abre; X5 dock nas 4
 * posições (vidro na tela, alvos ≥ 36 e ≥ 56 na faixa de baixo, toque abre); X6 fixar, reordenar e remover (est_dock_*);
 * X7 barra com itens ocultos e zonas (≥ 36, sem sobrepor); X8 grade 3×5, 4×7 e 10×16 (célula do dock); X11 cortina
 * personalizada (puxar a barra; lista e ações só anotadas pelo CORTINA_ACAO_LOG); X12 cortina desligada; X9 repouso.
 * A Retrô (R) continua com os dois toques (X3–X8 de antes). TUDO num EST_CONF próprio (D/estacao.conf, cópia do real sem
 * as chaves da tela inicial); o real é conferido byte a byte no fim (X13) e devolvido se mudou.
 */
#include "teste-toque.h"
#include "estacao.h"

#define D "/tmp/casca-toque-teste"
static pid_t casca; static char P[4];
static int aberturas(void); static int marcado(void);
static const char *modo = "lancador";
static char conf_antes[32]; static int conf_tinha;
static void escreve(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (f) { fputs(t, f); fclose(f); } }
static void id(char *o, int n) { snprintf(o, 8, "%s%d", P, n); }
/* centro da parte de CIMA da célula do app i (fora da faixa de baixo de 90 px, onde o limiar do toque é 24 px) */
static int ponto_app(int i, int *x, int *y) {
    char pref[16]; int n = snprintf(pref, sizeof pref, "z %d ", 100 + i);
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
        if (!strncmp(l, pref, n)) { int cx, cy, w, h; if (sscanf(l + n, "%d %d %d %d", &cx, &cy, &w, &h) == 4) { *x = cx; *y = cy - h / 2 + 16; return 1; } }
    return 0;
}
static int aberturas(void) { tt_est_le_bruto(); return tt_est_int("aberturas"); }
static int marcado(void) { tt_est_le_bruto(); return tt_est_int("marcado"); }
static int fantasma_abriu(void) { tt_ms(300); return aberturas() > 0; }
static void ao_sair(int s) {
    (void)s; if (casca > 0) tt_encerra(casca);
    if (conf_tinha >= 0) conf_grava("dois_toques", conf_antes);
    unlink("/tmp/classica-seco"); tt_fim_toque(); _exit(2);
}
static pid_t sobe(void) {
    static char e[6][400]; int cl = strcmp(modo, "lancador") != 0;
    snprintf(e[0], 400, "%s_ESTADO=%s", cl ? "CLASSICA" : "LANCADOR", tt_estado);
    snprintf(e[1], 400, "%s_ABRE_LOG=%s/abriu.log", cl ? "CLASSICA" : "LANCADOR", D);
    snprintf(e[2], 400, "%s_APPS=%s/apps", cl ? "CLASSICA" : "LANCADOR", D);
    snprintf(e[3], 400, "%s_INICIO=%s/tela-inicial", cl ? "CLASSICA" : "LANCADOR", D);
    char *env[] = {e[0], e[1], e[2], e[3], NULL};
    const char *bin = getenv("CASCA_BIN"); static char b[300]; snprintf(b, sizeof b, "%s", bin && *bin ? bin : cl ? "brisa-classica" : "lancador");
    char *argv[] = {b, !strcmp(modo, "retro") ? "--retro" : NULL, NULL};
    unlink(tt_estado); pid_t p = tt_lanca(argv, env); tt_app = p;
    for (int i = 0; i < 80 && !tt_existe(tt_estado); i++) tt_ms(150);
    tt_ms(1500); tt_est_le();
    return p;
}

/* ================================================================== F3 */
static void recarrega(void) { kill(casca, SIGHUP); tt_ms(1800); tt_est_le(); }
static int celula(int i, int *cx, int *cy, int *w, int *h) {
    char pref[16]; int n = snprintf(pref, sizeof pref, "z %d ", 100 + i);
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
        if (!strncmp(l, pref, n) && sscanf(l + n, "%d %d %d %d", cx, cy, w, h) == 4) return 1;
    return 0;
}
static int n_celulas(void) { int k = 0, a, b, c, d; while (k < 24 && celula(k, &a, &b, &c, &d)) k++; return k; }
/* confere o dock atual: vidro dentro da tela, abaixo da barra; células dentro do vidro, ≥ 36 e ≥ 56 na faixa de baixo */
static int dock_ok(char *det, size_t dn) {
    int vx, vy, vw, vh; if (sscanf(tt_est("dock_vidro"), "%d %d %d %d", &vx, &vy, &vw, &vh) != 4) { snprintf(det, dn, "sem dock_vidro"); return 0; }
    int bar = tt_est_int("barra"); if (bar <= 0) bar = 30;
    int ok = vx >= 0 && vy >= bar - 1 && vx + vw <= tt_W && vy + vh <= tt_H && vw > 0 && vh > 0, nc = n_celulas();
    for (int i = 0; i < nc; i++) { int cx, cy, w, h; celula(i, &cx, &cy, &w, &h);
        int baixo = cy + h / 2 > tt_H - 90, min = baixo ? 56 : 36;
        if (cx - w / 2 < vx - 1 || cx + w / 2 > vx + vw + 1 || cy - h / 2 < vy - 1 || cy + h / 2 > vy + vh + 1 || w < 36 || h < min) ok = 0; }
    snprintf(det, dn, "vidro %d,%d %dx%d, %d células, cel=%s", vx, vy, vw, vh, nc, tt_est("dock_cel"));
    return ok;
}
static int abre_celula(int i, const char *cmd) {   /* 1 toque na célula i abre o app (log) */
    int cx, cy, w, h; if (!celula(i, &cx, &cy, &w, &h)) return 0;
    int a0 = aberturas(); tt_toque(cx, cy - h / 2 + (h > 40 ? 16 : h / 2)); tt_ms(500); int a1 = aberturas();
    char *lg = tt_le_arq(D "/abriu.log"); int ok = a1 == a0 + 1 && lg && strstr(lg, cmd); free(lg); return ok;
}
static int puxa_cortina(void) {   /* arrasta da barra para baixo (no meio, longe do menu e do teclado) */
    int bar = tt_est_int("barra"); if (bar <= 0) bar = 30;
    tt_arrasta(tt_W / 2 + 40, bar / 2, tt_W / 2 + 40, bar + 160, 350); tt_ms(900); tt_est_le_bruto(); return tt_est_int("painel");
}
static void fecha_cortina(void) {   /* toque abaixo dela; se ela ocupa a tela, arrasta para cima dentro dela (fecha nas duas cascas) */
    tt_est_le_bruto(); int bar = tt_est_int("barra"); if (bar <= 0) bar = 30; int ch = tt_est_int("cortina_h");
    if (ch > 0 && bar + ch + 30 < tt_H) tt_toque(tt_W / 2, bar + ch + 20);
    else tt_arrasta(tt_W / 2, bar + 140, tt_W / 2, bar + 20, 300);
    tt_ms(700); tt_est_le_bruto();
}
static void f3_passos(int *x, int *y, int *x1, int *y1) {
    char n[8], det[600];
    /* X3: 1 toque no dock abre */
    { tt_toque(*x, *y); tt_ms(500); int ab = aberturas(), mk = marcado(); char *lg = tt_le_arq(D "/abriu.log");
      id(n, 3); tt_passo(n, "dock: 1 toque abre (sem marcar)", ab == 1 && mk == -1 && lg && strstr(lg, "abre-teste-0"), "aberturas=%d marcado=%d log=«%s»", ab, mk, lg ? lg : ""); free(lg); }
    /* X4: outro app, 1 toque */
    { tt_toque(*x1, *y1); tt_ms(500); int ab = aberturas(); char *lg = tt_le_arq(D "/abriu.log");
      id(n, 4); tt_passo(n, "outro app do dock: 1 toque abre", ab == 2 && lg && strstr(lg, "abre-teste-1"), "aberturas=%d", ab); free(lg); }
    /* X5: as 4 posições */
    { static const char *PO[] = {"cima", "esquerda", "direita", "baixo"}; int bons = 0; char d2[900] = "";
      for (int i = 0; i < 4; i++) {
          conf_grava("dock_pos", PO[i]); recarrega(); int okp = !strcmp(tt_est("dock_pos"), PO[i]), okd = dock_ok(det, sizeof det), oka = abre_celula(2, "abre-teste-2");
          char pn[24]; snprintf(pn, sizeof pn, "dock-%s", PO[i]); tt_png(pn);
          bons += okp && okd && oka; size_t k = strlen(d2); snprintf(d2 + k, sizeof d2 - k, " %s:%d%d%d(%s)", PO[i], okp, okd, oka, det);
      }
      conf_grava("dock_alinha", "esticado"); recarrega(); int oke = !strcmp(tt_est("dock_alinha"), "esticado") && dock_ok(det, sizeof det); conf_apaga("dock_alinha"); conf_apaga("dock_pos");
      id(n, 5); tt_passo(n, "dock em cima, à esquerda, à direita e embaixo (e esticado): na tela, alvos certos, 1 toque abre", bons == 4 && oke, "%d/4 esticado=%d;%s", bons, oke, d2); }
    /* X6: fixar, reordenar e remover */
    { recarrega(); char l0[200]; snprintf(l0, sizeof l0, "%s", tt_est("dock_lista"));
      est_dock_alterna("teste-3"); recarrega(); char l1[200]; snprintf(l1, sizeof l1, "%s", tt_est("dock_lista")); int c1 = n_celulas();
      est_dock_move("teste-3", -1); recarrega(); char l2[200]; snprintf(l2, sizeof l2, "%s", tt_est("dock_lista"));
      int okab = abre_celula(2, "abre-teste-3");
      est_dock_alterna("teste-0"); recarrega(); char l3[200]; snprintf(l3, sizeof l3, "%s", tt_est("dock_lista")); int c3 = n_celulas();
      int ok = !strcmp(l1, "teste-0,teste-1,teste-2,teste-3") && c1 == 4 && !strcmp(l2, "teste-0,teste-1,teste-3,teste-2") && okab && !strcmp(l3, "teste-1,teste-3,teste-2") && c3 == 3;
      id(n, 6); tt_passo(n, "fixar, reordenar e remover no dock (est_dock_alterna/est_dock_move; o dock segue)", ok, "%s → %s (%d) → %s (abre=%d) → %s (%d)", l0, l1, c1, l2, okab, l3, c3);
      conf_apaga(!strcmp(modo, "lancador") ? "dock@completa" : "dock@classica"); recarrega(); }
    /* X7: barra com itens ocultos e zonas */
    { conf_grava("barra_esq", "menu,relogio"); conf_grava("barra_centro", "data"); conf_grava("barra_dir", "bateria"); recarrega(); tt_png("barra-minima");
      int nz = 0, ok = !strcmp(tt_est("barra_itens"), "menu,relogio|data|bateria"), x0a[16], x1a[16]; char ids[16][24]; det[0] = 0;
      for (const char *l = tt_est_buf; l && *l && nz < 16; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
          if (!strncmp(l, "zb ", 3) && sscanf(l + 3, "%23s %d %d", ids[nz], &x0a[nz], &x1a[nz]) == 3) nz++;
      for (int i = 0; i < nz; i++) { if (x1a[i] - x0a[i] < 36) ok = 0; for (int j = 0; j < i; j++) if (x0a[i] < x1a[j] && x0a[j] < x1a[i]) ok = 0;
          if (strstr("wifi vpn memoria avisos teclado volume", ids[i])) ok = 0;
          size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s %d-%d", ids[i], x0a[i], x1a[i]); }
      int okn = nz >= 3;   /* menu, relógio, data e bateria (a bateria some sem sensor) */
      conf_apaga("barra_esq"); conf_apaga("barra_centro"); conf_apaga("barra_dir"); recarrega();
      id(n, 7); tt_passo(n, "barra só com menu, relógio | data | bateria: o resto oculto, zonas ≥ 36 px sem sobrepor", ok && okn, "itens «%s»:%s", "menu,relogio|data|bateria", det); }
    /* X8: grade */
    { static const char *G[] = {"3x5", "4x7", "10x16"}; int bons = 0; char d2[600] = "";
      for (int i = 0; i < 3; i++) { conf_grava("grade", G[i]); recarrega(); int okd = dock_ok(det, sizeof det); bons += okd; size_t k = strlen(d2); snprintf(d2 + k, sizeof d2 - k, " %s:%d(%s)", G[i], okd, det); }
      conf_apaga("grade"); recarrega();
      id(n, 8); tt_passo(n, "grade 3×5, 4×7 e 10×16: o dock segue a célula e continua tocável", bons == 3, "%d/3;%s", bons, d2); }
    /* X11: cortina personalizada */
    { unlink(D "/cortina.log"); conf_grava("cortina", "wifi,escuro,captura,desligar"); conf_grava("cortina_controles", "brilho"); recarrega();
      int ab = puxa_cortina(); char lista[200]; snprintf(lista, sizeof lista, "%s", tt_est("cortina_lista")); int vol = tt_est_int("cortina_volume"); tt_png("cortina-personalizada");
      int okt = 0; { int cx = 0, cy = 0, w = 0, h = 0, on; for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
          if (!strncmp(l, "ct captura ", 11) && sscanf(l + 11, "%d %d %d %d %d", &cx, &cy, &w, &h, &on) == 5) { tt_toque(cx, cy); tt_ms(700); }
        char *lg = tt_le_arq(D "/cortina.log"); okt = lg && strstr(lg, "toque captura captura 2"); free(lg); }
      tt_est_le_bruto(); if (tt_est_int("painel")) fecha_cortina();
      id(n, 11); tt_passo(n, "cortina personalizada (4 botões, só o brilho): lista certa e o toque age", ab && !strcmp(lista, "wifi,escuro,captura,desligar") && vol == -1 && okt,
                       "abriu=%d lista=«%s» volume=%d ação=%d", ab, lista, vol, okt); }
    /* X12: cortina desligada */
    { conf_grava("cortina_ligada", "0"); recarrega(); int ab = puxa_cortina(); if (ab) fecha_cortina();
      conf_apaga("cortina_ligada"); conf_apaga("cortina"); conf_apaga("cortina_controles"); recarrega();
      int ab2 = puxa_cortina(); if (ab2) fecha_cortina();
      id(n, 12); tt_passo(n, "cortina desligada não abre; religada abre", !ab && ab2, "desligada=%d religada=%d", ab, ab2); }
    /* X9: repouso (com a cortina fechada; o lançador já custava 5–8 tiques em 30 s pela barra: limite 6 em 20 s) */
    { int lim = strcmp(modo, "lancador") ? 4 : 6; tt_est_le_bruto(); int pa = tt_est_int("painel"); if (pa) fecha_cortina();
      tt_ms(8000); tt_est_le_bruto(); int pb = tt_est_int("painel"); long c0 = tt_cpu_ticks(casca); tt_ms(20000); long c1 = tt_cpu_ticks(casca);
      id(n, 9); tt_passo(n, "repouso: CPU baixa em 20 s (Clássica ≤ 4 tiques, lançador ≤ 6; como antes da F3)", c0 >= 0 && c1 - c0 <= lim && !pb,
                       "%ld tiques (limite %d); cortina aberta antes=%d durante=%d", c1 - c0, lim, pa, pb); }
}
int main(void) {
    signal(SIGPIPE, SIG_IGN);
    const char *m = getenv("CASCA"); if (m && *m) modo = m;
    snprintf(P, sizeof P, "%s", !strcmp(modo, "lancador") ? "L" : !strcmp(modo, "retro") ? "R" : "K");
    static char real[300]; snprintf(real, sizeof real, "%s", access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf");   /* o real (sem chamar est_conf_arq: ele guarda o EST_CONF da 1ª chamada) */ char *real_antes = tt_le_arq(real);
    tt_rm_rf(D); mkdir(D, 0755);
    { FILE *g = fopen(D "/estacao.conf", "w"); if (g) { if (real_antes) fputs(real_antes, g); fclose(g); } }
    setenv("EST_CONF", D "/estacao.conf", 1); setenv("EST_INTERFACE", !strcmp(modo, "lancador") ? "completa" : "classica", 1);
    setenv("EST_TELA_INICIAL", D "/tela-inicial", 1); setenv("EST_SEM_AVISO_CASCA", "1", 1);
    setenv("CORTINA_ACAO_LOG", D "/cortina.log", 1); setenv("CORTINA_SEM_SYSFS", "1", 1);
    { static const char *K[] = {"dock", "dock_pos", "dock_alinha", "dock_cel", "barra_esq", "barra_centro", "barra_dir", "grade", "grade_nomes", "cortina", "cortina_controles", "cortina_ligada"};
      static const char *I[] = {"", "@completa", "@classica", "@sobmedida"}; static char kb[48][64]; const char *kk[48], *nv[48]; int n = 0;
      for (int i = 0; i < 12; i++) for (int j = 0; j < 4; j++) { snprintf(kb[n], 64, "%s%s", K[i], I[j]); kk[n] = kb[n]; nv[n] = NULL; n++; }
      conf_grava_n(n, kk, nv); }
    if (!tt_inicia("casca-toque")) return 1;
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    tt_anota("casca: %s\n", modo);
    mkdir(D "/apps", 0755);
    const char *nomes[] = {"Alfa", "Beta", "Gama", "Delta"};
    for (int i = 0; i < 4; i++) {
        char p[200], c[300]; snprintf(p, sizeof p, D "/apps/teste-%d.desktop", i);
        snprintf(c, sizeof c, "[Desktop Entry]\nName=%s\nExec=abre-teste-%d\nType=Application\n", nomes[i], i); escreve(p, c);
    }
    escreve(D "/tela-inicial", "teste-0\nteste-1\nteste-2\n");
    if (strcmp(modo, "lancador")) escreve("/tmp/classica-seco", "");   /* hora/data só anotam (não abrem o Relógio) */
    conf_tinha = -1; { const char *v = conf_le("dois_toques", ""); conf_tinha = v[0] != 0; snprintf(conf_antes, sizeof conf_antes, "%s", v[0] ? v : "1"); }
    if (!conf_le_int("dois_toques", 1)) { conf_grava("dois_toques", "1"); }   /* o teste começa com a opção ligada (padrão) */
    char n[8]; int x, y, x1, y1;

    casca = sobe();
    int ok = ponto_app(0, &x, &y) && ponto_app(1, &x1, &y1);
    id(n, 1); tt_png("inicio");
    tt_passo(n, "abre com os 3 atalhos de teste e a opção ligada", ok && tt_est_int("dois_toques") == 1 && tt_est_int("marcado") == -1,
             "dois_toques=%s marcado=%s app0=(%d,%d)", tt_est("dois_toques"), tt_est("marcado"), x, y);
    if (!ok) { tt_encerra(casca); casca = 0; goto fim; }

    /* X2 gestos de rolagem/segurar (NO6): nada abre e nada fica marcado */
    { char det[400]; int ab = tt_gestos_fantasma(x, y, fantasma_abriu, det, sizeof det); tt_ms(300); int mk = marcado();
      id(n, 2); tt_passo(n, "arrastar de lado/diagonal, segurar e rolagem com soluço: nada abre, nada marca", ab == 0 && aberturas() == 0 && mk == -1, "%s; marcado=%d", det, mk); }
    if (strcmp(modo, "retro")) { f3_passos(&x, &y, &x1, &y1); goto sai; }
    /* X3 1º toque marca */
    { tt_toque(x, y); tt_ms(400); int mk = marcado(), ab = aberturas(); tt_png("marcado");
      id(n, 3); tt_passo(n, "1º toque: realça (marcado) e não abre", mk == 0 && ab == 0, "marcado=%d aberturas=%d", mk, ab); }
    /* X4 2º toque no mesmo abre */
    { tt_toque(x, y); tt_ms(500); int mk = marcado(), ab = aberturas(); char *lg = tt_le_arq(D "/abriu.log");
      id(n, 4); tt_passo(n, "2º toque no mesmo app: abre (e desmarca)", ab == 1 && mk == -1 && lg && strstr(lg, "abre-teste-0"), "aberturas=%d marcado=%d log=«%s»", ab, mk, lg ? lg : "");
      free(lg); }
    /* X5 outro app troca a marca */
    { tt_toque(x, y); tt_ms(300); tt_toque(x1, y1); tt_ms(400); int mk = marcado(), ab = aberturas();
      id(n, 5); tt_passo(n, "toque num app e depois em outro: a marca troca, nada abre", mk == 1 && ab == 1, "marcado=%d aberturas=%d", mk, ab); }
    /* X6 toque fora desmarca (área vazia acima da dock, à esquerda) */
    { int fy = y - 70, fx = 30; if (!strcmp(modo, "retro")) { fx = tt_W - 40; fy = tt_H / 2; }
      tt_toque(fx, fy); tt_ms(400); int mk = marcado(), ab = aberturas(); tt_est_le_bruto();
      id(n, 6); tt_passo(n, "toque fora dos apps: desmarca, nada abre", mk == -1 && ab == 1, "em (%d,%d): marcado=%d aberturas=%d toque_relogio=«%s»", fx, fy, mk, ab, tt_est("toque_relogio")); }
    /* X7 marca esquecida some sozinha (ciclo de 10 s, ≥ 8 s parada) */
    { tt_toque(x, y); tt_ms(300); int m0 = marcado(); double t0 = tt_agora(); int mk = m0;
      while (tt_agora() - t0 < 24 && mk != -1) { tt_ms(500); mk = marcado(); }
      id(n, 7); tt_passo(n, "marca esquecida some sozinha (≤ 22 s, sem timer novo)", m0 == 0 && mk == -1 && aberturas() == 1, "marcado %d → %d em %.0f s", m0, mk, tt_agora() - t0); }
    /* X9 repouso (antes do X8: com a opção ligada, como no uso) */
    /* lançador: a barra da Completa (RAM/CPU, Wi-Fi) já custava 5–8 tiques em 30 s antes (L12 do lancador-teste): limite 6 */
    { int lim = strcmp(modo, "lancador") ? 4 : 6; tt_ms(2000); long c0 = tt_cpu_ticks(casca); tt_ms(20000); long c1 = tt_cpu_ticks(casca);
      id(n, 9); tt_passo(n, "repouso: CPU baixa em 20 s (Clássica ≤ 4 tiques, lançador ≤ 6)", c0 >= 0 && c1 - c0 <= lim, "%ld tiques (limite %d)", c1 - c0, lim); }
    /* X8 opção desligada (Configurações → Toque e teclado): um toque abre */
    { conf_grava("dois_toques", "0");
      if (!strcmp(modo, "lancador")) kill(casca, SIGHUP);   /* o lançador relê no SIGHUP (Configurações manda); a Clássica pelo mtime */
      int ok8 = tt_espera("dois_toques", "0", 14000); tt_ms(600); tt_est_le_bruto(); ponto_app(2, &x, &y);
      int a0 = aberturas(); tt_toque(x, y); tt_ms(500); int a1 = aberturas(), mk = marcado(); char *lg = tt_le_arq(D "/abriu.log");
      id(n, 8); tt_passo(n, "opção desligada: um toque abre, sem marca", ok8 && a1 == a0 + 1 && mk == -1 && lg && strstr(lg, "abre-teste-2"), "relida=%d aberturas %d → %d marcado=%d", ok8, a0, a1, mk);
      free(lg); conf_grava("dois_toques", conf_antes); }
sai:
    { int ms = tt_encerra(casca); casca = 0; id(n, 10); tt_passo(n, "SIGTERM: sai rápido", ms >= 0 && ms < 2000, "%d ms", ms); }
fim:
    unlink("/tmp/classica-seco");
    { char *real_depois = tt_le_arq(real); int igual = (!real_antes && !real_depois) || (real_antes && real_depois && !strcmp(real_antes, real_depois));
      if (!igual && real_antes) { FILE *f = fopen(real, "w"); if (f) { fputs(real_antes, f); fclose(f); } }
      id(n, 13); tt_passo(n, "o estacao.conf real não foi tocado (o teste usa o seu)", igual, "%s%s", real, igual ? " intacto" : " MUDOU: original devolvido"); }
    return tt_resumo();
}
