/*
 * gravador-teste — teste automático do Brisa Gravador (C6, 21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, sem ninguém tocar:   DISPLAY=:0 gravador-teste
 * Pasta só do teste (/tmp/gravador-teste/dados). Por padrão grava de um tom de 440 Hz gerado pelo teste
 * (GRAVADOR_ENTRADA) e toca sem placa de som (GRAVADOR_SAIDA=null): roda igual no PC e no tablet, sem barulho.
 * GRAVADOR_REAL=1 (tablet): grava também 3 s do microfone de verdade e toca pela placa com o volume em 25%.
 * Passos: gravar/parar, tempo e nível, OGG válido com a duração certa, ouvir/pausar/continuar/fim, renomear, apagar,
 * SIGTERM gravando salva o arquivo, CPU parado, instância única, alvos ≥ 44 px, idioma en, retrato.
 * 0.2 (22/12): G14 ganho −/+ (lembrado em .ganho; gravando, o nível sobe com o ganho, tom baixo de −36 dBFS);
 * G15 (GRAVADOR_REAL=1): microfone de verdade com o tom no alto-falante a 25%: ganho 7 mede mais que o ganho 1.
 * Variáveis: GRAVADOR_BIN (padrão "gravador"), RETRATO=0.
 */
#include "teste-toque.h"
#include <math.h>
#include <dirent.h>

static char DADOS[300], BIN[300], TOM[400], TOM_BAIXO[400]; static const char *ENTRADA;
static pid_t app;
static int real;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
/* gravando ou tocando o app redesenha a cada 250 ms e o tt_est_le (que espera o app "quieto") levaria 4 s por leitura:
   nessas horas lê o estado na hora */
static char SEL0[16];   /* G6b: seleção antes dos gestos */
static void desfaz_sel(void) { toca(100); tt_espera("sel", SEL0, 2000); }   /* tocar de novo troca a seleção de volta */
static int sel_mudou(void) { tt_ms(350); tt_est_le(); if (!strcmp(tt_est("sel"), SEL0)) return 0; desfaz_sel(); tt_ms(300); return 1; }
static int toca_ja(int id) { int x, y; tt_est_le_bruto(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static int espera_ja(const char *k, const char *v, int t) {
    double fim = tt_agora() + t / 1000.0;
    do { tt_est_le_bruto(); if (!strcmp(tt_est(k), v)) return 1; tt_ms(60); } while (tt_agora() < fim);
    return 0;
}
static double dur_item(int i, char *nome, size_t n) {   /* "item <z> <dur> <nome>" */
    tt_est_le(); char pre[32]; snprintf(pre, sizeof pre, "item %d ", 100 + i);
    const char *l = strstr(tt_est_buf, pre); if (!l) return -1;
    double dd = -1; char nm[300] = ""; sscanf(l + strlen(pre), "%lf %299[^\n]", &dd, nm);
    if (nome) snprintf(nome, n, "%s", nm);
    return dd;
}
static pid_t abre(const char *idioma, int mic_real) {
    char e1[400], e2[400], e3[64] = "ESTACAO_IDIOMA=pt", e4[460], e5[64] = "GRAVADOR_SAIDA=null";
    snprintf(e1, sizeof e1, "GRAVADOR_DIR=%s", DADOS); snprintf(e2, sizeof e2, "GRAVADOR_ESTADO=%s", tt_estado);
    snprintf(e4, sizeof e4, "GRAVADOR_ENTRADA=%s", mic_real ? "" : ENTRADA ? ENTRADA : TOM);
    if (mic_real) snprintf(e5, sizeof e5, "GRAVADOR_SAIDA=alsa");
    if (idioma) snprintf(e3, sizeof e3, "ESTACAO_IDIOMA=%s", idioma);
    char *env[] = {e1, e2, e3, e4, e5, NULL}; char *argv[] = {BIN, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "gravador";
    if (tt_espera("tela", "principal", 8000)) tt_ms(700);
    return p;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5 || id == 90) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_W + 2 || cy + h / 2 > tt_H + 2;
        if (w < 44 || (h < 44 && !(id >= 100 && h >= 16)) || fora) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}
static int parciais(void) {
    DIR *dd = opendir(DADOS); struct dirent *e; int n = 0;
    while (dd && (e = readdir(dd))) if (strstr(e->d_name, ".parcial")) n++;
    if (dd) closedir(dd);
    return n;
}
static void roda(void) {
    char det[400], nome[300];
    app = abre(NULL, 0); tt_est_le();
    tt_passo("G1", "abre parado e sem gravações", !strcmp(tt_est("op"), "parado") && tt_est_int("gravacoes") == 0, "op=%s gravacoes=%s", tt_est("op"), tt_est("gravacoes"));
    tt_calibra(tt_W / 2, tt_H - 60);
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("G2", "alvos ≥ 44 px", r == 0, "%s", det);
    /* G3 gravar 3 s */
    toca(1); espera_ja("op", "gravando", 2000); tt_ms(1500); tt_est_le_bruto();
    double nv = atof(tt_est("nivel")), t1 = atof(tt_est("tempo"));
    tt_png("gravando");
    tt_ms(1700); tt_est_le_bruto(); double t2 = atof(tt_est("tempo"));
    tt_passo("G3", "Gravar: tempo correndo e medidor de nível mexendo", !strcmp(tt_est("op"), "gravando") && nv > 0.2 && t2 > t1 + 1, "nível=%.2f tempo %.1f → %.1f s", nv, t1, t2);
    long c1 = tt_cpu_ticks(app); tt_ms(3000); long c2 = tt_cpu_ticks(app);
    tt_anota("      (CPU do app durante a gravação: %ld tiques em 3 s; o codificador fica no processo filho)\n", c2 - c1);
    toca_ja(1); espera_ja("op", "parado", 6000); tt_ms(300);
    double du = dur_item(0, nome, sizeof nome);
    tt_passo("G4", "Parar salva um OGG com a duração certa (~6–9 s), sem .parcial", tt_est_int("gravacoes") == 1 && du > 5 && du < 10 && !parciais() && tt_est_int("sel") == 0,
             "gravacoes=%s duração=%.1f s nome=«%s» sel=%s", tt_est("gravacoes"), du, nome, tt_est("sel"));
    tt_png("salvo");
    /* G5 repouso */
    tt_ms(1000);
    c1 = tt_cpu_ticks(app); long f1 = tt_forks(); tt_ms(10000); c2 = tt_cpu_ticks(app); long f2 = tt_forks(); long rss = tt_rss_kb(app);
    tt_passo("G5", "parado: CPU ~0 em 10 s, RAM baixa", c2 - c1 <= 2 && rss > 0 && rss < 20000, "CPU %ld tiques, forks do sistema +%ld, RSS %ld KB", c2 - c1, f2 - f1, rss);
    /* G6 ouvir, pausar, continuar, fim */
    toca(2); espera_ja("op", "tocando", 2000); tt_ms(1500); tt_est_le_bruto();
    double p1 = atof(tt_est("pos")); int ok_t = !strcmp(tt_est("op"), "tocando");
    toca_ja(2); espera_ja("op", "pausado", 2000); tt_ms(300); tt_est_le(); double p2 = atof(tt_est("pos")); tt_ms(1200); tt_est_le(); double p3 = atof(tt_est("pos"));
    int ok_p = !strcmp(tt_est("op"), "pausado") && fabs(p3 - p2) < 0.05;
    toca(2); espera_ja("op", "tocando", 2000);
    int fim = espera_ja("op", "parado", 12000);
    tt_passo("G6", "Ouvir avança, Pausar congela, Continuar segue até o fim", ok_t && p1 > 0.5 && ok_p && fim, "pos=%.1f; pausado %.1f→%.1f; fim=%d", p1, p2, p3, fim);
    /* G6b (23/12, NO6): rolar/segurar não (des)seleciona a gravação; toque curto troca a seleção */
    tt_est_le(); snprintf(SEL0, sizeof SEL0, "%s", tt_est("sel"));
    /* o tt_passo_fantasma só aceita item com y > 70 (cabeçalho): em paisagem a lista começa no alto da coluna (y ~50) */
    { int x, y; char det[400];
      if (tt_zona(100, &x, &y) && y < tt_H - 95) {
          int n = tt_gestos_fantasma(x, y, sel_mudou, det, sizeof det);
          int c = toca(100) ? (tt_ms(350), tt_est_le(), strcmp(tt_est("sel"), SEL0) != 0) : 0;
          if (c) desfaz_sel();
          tt_passo("G6b", "rolar/segurar nunca (des)seleciona a gravação; toque curto troca a seleção", n == 0 && c, "item 100 em (%d,%d), sel=%s: %s; toque curto: %s", x, y, SEL0, det, c ? "trocou" : "NÃO trocou");
      } else tt_pula("G6b", "rolar/segurar nunca (des)seleciona a gravação", "item fora da tela ou na faixa de baixo");
    }
    /* G7 renomear */
    tt_est_le(); if (tt_est_int("sel") != 0) toca(100);
    toca(3); tt_espera("renomeando", "1", 2000); tt_est_le();
    int tec = tt_est_int("teclado");
    for (int i = 0; i < 40; i++) tt_tecla_ks(XK_BackSpace, 0);
    tt_digita("Reunião de segunda"); tt_est_le(); char digitado[256]; snprintf(digitado, sizeof digitado, "%s", tt_est("nome_novo"));
    toca(32); tt_espera("renomeando", "0", 2000); tt_ms(300);
    char ren[400]; snprintf(ren, sizeof ren, "%s/Reunião de segunda.ogg", DADOS);
    tt_passo("G7", "Renomear (com teclado) troca o nome do arquivo", tec == 1 && tt_existe(ren) && tt_est_int("gravacoes") == 1, "teclado=%d existe=%d digitado=«%s»", tec, tt_existe(ren), digitado);
    /* G8 apagar */
    tt_est_le(); if (tt_est_int("sel") != 0) toca(100);
    toca(4); tt_ms(300); tt_est_le(); int dl = tt_est_int("dialogo");
    toca(30); tt_ms(500); tt_est_le();
    tt_passo("G8", "Apagar pede confirmação e apaga", dl == 1 && tt_est_int("gravacoes") == 0 && !tt_existe(ren), "dialogo=%d gravacoes=%s", dl, tt_est("gravacoes"));
    /* G9 instância única */
    Window ws[8]; int nw0 = tt_janelas_classe("gravador", ws, 8);
    char e1[400]; snprintf(e1, sizeof e1, "GRAVADOR_DIR=%s", DADOS); char *env[] = {e1, NULL}; char *argv[] = {BIN, NULL};
    pid_t p2_ = tt_lanca(argv, env); int saiu = 0;
    for (int i = 0; i < 60 && !saiu; i++) { if (waitpid(p2_, NULL, WNOHANG) == p2_) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p2_);
    tt_passo("G9", "abrir de novo não cria 2ª janela", saiu && nw0 == 1 && tt_janelas_classe("gravador", ws, 8) == 1, "saiu=%d", saiu);
    /* G10 SIGTERM gravando: fecha o arquivo direito */
    toca(1); espera_ja("op", "gravando", 2000); tt_ms(2500);
    int ms = tt_encerra(app); app = 0;
    app = abre(NULL, 0); double d2 = dur_item(0, NULL, 0);
    tt_passo("G10", "fechar o app gravando salva o que já foi gravado (OGG válido)", ms >= 0 && ms < 3000 && d2 > 1.5 && !parciais(), "saiu em %d ms; duração=%.1f s", ms, d2);
    tt_encerra(app); app = 0;
    /* G11 microfone de verdade (só no tablet) */
    if (real) {
        tt_roda_limpo("amixer -q sset 'Power Amplifier' 25% 2>/dev/null");
        app = abre(NULL, 1); tt_est_le(); int n0 = tt_est_int("gravacoes");
        toca(1); espera_ja("op", "gravando", 2000); tt_ms(3500); tt_est_le_bruto(); double nr = atof(tt_est("nivel")), tr = atof(tt_est("tempo"));
        toca_ja(1); espera_ja("op", "parado", 6000); tt_ms(300); tt_est_le();
        double dr = dur_item(0, NULL, 0);
        tt_passo("G11", "microfone do tablet: grava 3 s (OGG pela placa)", tt_est_int("gravacoes") == n0 + 1 && dr > 2 && tr > 2.5, "duração=%.1f s, nível no fim=%.2f, aviso=«%s»", dr, nr, tt_est("aviso"));
        toca(2); int tc = espera_ja("op", "tocando", 2000); int fm = espera_ja("op", "parado", 12000);
        tt_passo("G12", "toca pela placa de som (volume 25%)", tc && fm, "tocou=%d acabou=%d", tc, fm);
        tt_encerra(app); app = 0;
    } else { tt_pula("G11", "microfone do tablet", "GRAVADOR_REAL≠1"); tt_pula("G12", "tocar pela placa", "GRAVADOR_REAL≠1"); }
    /* G14 ganho do microfone (0.2): −/+ lembrado; gravando, o nível sobe com o ganho */
    {
        char ga[400]; snprintf(ga, sizeof ga, "%s/.ganho", DADOS); unlink(ga);
        ENTRADA = TOM_BAIXO; app = abre(NULL, 0); tt_est_le(); int g0 = tt_est_int("ganho");
        toca(40); tt_est_le(); int g1 = tt_est_int("ganho"); char *gf = tt_le_arq(ga); int gs = gf ? atoi(gf) : -1; free(gf);
        toca(1); espera_ja("op", "gravando", 2000); tt_ms(1800); tt_est_le_bruto(); double n1 = atof(tt_est("nivel"));
        for (int k = 0; k < 4; k++) toca_ja(41);
        tt_ms(1800); tt_est_le_bruto(); double n2 = atof(tt_est("nivel")); int g2 = tt_est_int("ganho");
        tt_png("ganho");
        toca_ja(1); espera_ja("op", "parado", 6000); tt_encerra(app); app = 0;
        app = abre(NULL, 0); tt_est_le(); int g3 = tt_est_int("ganho"); tt_encerra(app); app = 0; ENTRADA = NULL;
        tt_passo("G14", "ganho −/+: padrão 4, lembrado; gravando, o nível sobe com o ganho", g0 == 4 && g1 == 3 && gs == 3 && g2 == 7 && g3 == 7 && n2 > n1 + 0.15,
                 "ganho %d → %d (arquivo %d) → %d, reaberto %d; nível %.2f → %.2f", g0, g1, gs, g2, g3, n1, n2);
        unlink(ga);
    }
    if (real) {   /* G15: microfone de verdade, tom baixo pelo alto-falante (25%): o ganho 7 capta mais que o 1 */
        tt_roda_limpo("amixer -q sset 'Power Amplifier' 25% 2>/dev/null");
        char ga[400]; snprintf(ga, sizeof ga, "%s/.ganho", DADOS); FILE *f = fopen(ga, "w"); if (f) { fputs("1\n", f); fclose(f); }
        char c[600]; snprintf(c, sizeof c, "aplay -q -t raw -f S16_LE -r 16000 -c 1 %s %s %s %s %s %s %s %s 2>/dev/null &", TOM, TOM, TOM, TOM, TOM, TOM, TOM, TOM);
        app = abre(NULL, 1); tt_est_le();
        toca(1); espera_ja("op", "gravando", 2000); tt_roda_limpo(c); tt_ms(2500); tt_est_le_bruto(); double a = atof(tt_est("nivel"));
        for (int k = 0; k < 6; k++) toca_ja(41);
        tt_ms(2500); tt_est_le_bruto(); double b = atof(tt_est("nivel")); int g = tt_est_int("ganho");
        toca_ja(1); espera_ja("op", "parado", 6000); tt_roda_limpo("killall aplay 2>/dev/null; true");
        tt_passo("G15", "microfone do tablet: ganho 7 capta mais que o ganho 1 (tom no alto-falante a 25%)", g == 7 && b > a + 0.1, "nível ganho 1 = %.2f (%.0f dBFS), ganho 7 = %.2f (%.0f dBFS)", a, a * 60 - 60, b, b * 60 - 60);
        tt_encerra(app); app = 0; unlink(ga);
    } else tt_pula("G15", "ganho no microfone do tablet", "GRAVADOR_REAL≠1");
    app = abre("en", 0); tt_ms(300);
    Window wn[4]; char *nm = NULL; if (tt_janelas_classe("gravador", wn, 4)) XFetchName(tt_d, wn[0], &nm);
    tt_passo("G13", "idioma en: título \"Voice Recorder\"", nm && !strcmp(nm, "Voice Recorder"), "título=«%s»", nm ? nm : "");
    if (nm) XFree(nm);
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
    app = abre(NULL, 0); tt_est_le(); char det[400]; int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem", tt_W < tt_H && r == 0, "%s", det);
    toca(1); espera_ja("op", "gravando", 2000); tt_ms(2000); toca_ja(1); espera_ja("op", "parado", 6000); tt_est_le();
    tt_passo("R2", "retrato: grava", tt_est_int("gravacoes") >= 1, "gravacoes=%s", tt_est("gravacoes"));
    tt_png("retrato");
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("gravador")) return 1;
    snprintf(DADOS, sizeof DADOS, "%s/dados", tt_dir); mkdir(DADOS, 0755);
    snprintf(BIN, sizeof BIN, "%s", getenv("GRAVADOR_BIN") ? getenv("GRAVADOR_BIN") : "gravador");
    real = getenv("GRAVADOR_REAL") && !strcmp(getenv("GRAVADOR_REAL"), "1");
    snprintf(TOM, sizeof TOM, "%s/tom.raw", tt_dir);
    { FILE *f = fopen(TOM, "wb"); for (int i = 0; i < 16000; i++) { short v = (short)(20000 * sin(2 * M_PI * 440 * i / 16000.0)); fwrite(&v, 2, 1, f); } fclose(f); }
    snprintf(TOM_BAIXO, sizeof TOM_BAIXO, "%s/tom-baixo.raw", tt_dir);   /* −36 dBFS: voz baixa/longe */
    { FILE *f = fopen(TOM_BAIXO, "wb"); for (int i = 0; i < 16000; i++) { short v = (short)(520 * sin(2 * M_PI * 440 * i / 16000.0)); fwrite(&v, 2, 1, f); } fclose(f); }
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("gravador", ja, 4)) { tt_anota("ERRO: o Gravador já está aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    retrato();
    return tt_resumo();
}
