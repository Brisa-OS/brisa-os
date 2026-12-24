/*
 * casca-toque-teste — "Abrir com dois toques" e toque × rolagem (NO6) na tela inicial das cascas (24/12/2026; DIRETRIZ
 * BÁSICA de 20/12): lançador da Completa (3.5) e Brisa Clássica (1.3, dock; --retro = área de trabalho da Retrô).
 *   CASCA=lancador|classica|retro   CASCA_BIN=<binário> (padrão: lancador ou brisa-classica)
 * Sobe a casca com 3 atalhos de mentira (/tmp/casca-toque-teste/apps + lista da tela inicial) e o registro de aberturas
 * (LANCADOR_ABRE_LOG / CLASSICA_ABRE_LOG): nenhum app de verdade abre. No tablet, a casca da imagem tem de estar PARADA
 * (scripts/teste-casca-toque-tablet.sh). O passo X8 troca dois_toques no estacao.conf e devolve o valor de antes.
 * Relatório: /tmp/casca-toque-teste.txt (passos com o prefixo L, K ou R).
 */
#include "teste-toque.h"
#include "estacao.h"

#define D "/tmp/casca-toque-teste"
static pid_t casca; static char P[4];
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
int main(void) {
    signal(SIGPIPE, SIG_IGN);
    const char *m = getenv("CASCA"); if (m && *m) modo = m;
    snprintf(P, sizeof P, "%s", !strcmp(modo, "lancador") ? "L" : !strcmp(modo, "retro") ? "R" : "K");
    if (!tt_inicia("casca-toque")) return 1;
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    tt_anota("casca: %s\n", modo);
    tt_rm_rf(D); mkdir(D, 0755); mkdir(D "/apps", 0755);
    const char *nomes[] = {"Alfa", "Beta", "Gama"};
    for (int i = 0; i < 3; i++) {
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
    { int ms = tt_encerra(casca); casca = 0; id(n, 10); tt_passo(n, "SIGTERM: sai rápido", ms >= 0 && ms < 2000, "%d ms", ms); }
fim:
    if (!conf_tinha) conf_grava("dois_toques", "1");   /* não havia a chave: o padrão é 1 (ligada) */
    unlink("/tmp/classica-seco");
    return tt_resumo();
}
