/*
 * config-teste — teste automático das Configurações 3.0 (docs/36 §6.3 e §12.5, 24/12/2026; DIRETRIZ BÁSICA de 20/12).
 * No tablet, por SSH:  DISPLAY=:0 config-teste      (no PC: Xvfb + matchbox, TOQUE=xtest, CONF_BIN=...)
 * O estacao.conf inteiro é guardado no começo e devolto no fim (C10); cada ajuste tocado volta ao valor de antes.
 * Nada que reinicia, desliga, troca a interface, mexe no Wi-Fi/USB/PIN ou abre outro app é tocado.
 *   C1  as 10 seções abrem pelo nome (secz_<id>), no topo e no fim da rolagem, com as zonas ≥ 36 px e ≥ 56 px na faixa
 *       física de baixo (a coluna lateral é medida à parte: C1L)
 *   C2  cada link cai na seção e na âncora certas (ancora_<n> dentro da janela, realce = âncora)
 *   C3  cada ajuste movido grava a mesma chave de antes (casa nova → toca → confere o estacao.conf → desfaz)
 *   C4  migração (conf3): classica_hora_barra=0 e o dock do sobmedida.conf; conf corrompido abre no padrão
 *   C5  "Ajustando": a Completa grava tema@completa; o Padrão grava tema; a Clássica não vê o @completa
 *   C6  "Replicar para…": a origem não muda, o destino fica igual, a outra interface não é tocada
 *   C7  "Mais opções ▾" abre e fecha; fecha ao trocar de seção
 *   C8  linha de comando: configuracoes energia#desligar, toque#calibrar, loja (abre o campo) e o alias antigo "usb"
 *   C9  repouso: ≤ 6 tiques em 30 s parado em cada seção (e os redesenhos do ciclo)
 *   C10 estacao.conf como antes; RSS na abertura
 *   C12 (F3) Tela inicial: âncoras barra, dock, grade, cortina e menu pela linha de comando (inicio#<âncora>)
 *   C14 (F5) busca: 🔍 abre, digitar "brilho" acha Energia#brilho, tocar cai na âncora realçada; digitar numa seção já
 *       busca ("volume" + Enter → Som); aproximado ("brilio"); Esc fecha; nada achado ("xyzqw")
 *   C15 (F5) estilos: sem o pacote Temas (EST_TEMAS_DIR vazio) a Aparência tem "Mais estilos na Loja ›" e o − / + gira
 *       auto→brisa→retro; estilo=anos90 sem o pacote cai no Brisa; com o pacote (anos90.tema do sistema, da Loja ou de
 *       CONF_TEMAS_TESTE=<pasta>) o + chega no anos90 (relevo), o − volta ao auto, e o link some
 *   C16 (F5) toda entrada da tabela da busca cai numa âncora que existe (CONF_BUSCA_VERIFICA, sem X)
 * F3 (24/12): o teste roda SEMPRE num EST_CONF próprio (/tmp/config-teste.conf, cópia do real) e confere o real (bytes) no
 * fim: se mudou (algum comando do sistema que grava direto no cartão, como o usb-modo), devolve o original e FALHA (C13).
 * Relatório: /tmp/config-teste.txt e capturas em /tmp/config-teste/.
 */
#pragma GCC diagnostic ignored "-Wunused-function"
#include "teste-toque.h"
#include "estacao.h"

static char BIN[300];
static pid_t app;
static const char *SECS[] = {"wifi", "energia", "tela", "aparencia", "inicio", "som", "toque", "seguranca", "apps", "sistema"};
static const char *NOMES[] = {"Wi-Fi e rede", "Energia e bateria", "Tela", "Aparência", "Tela inicial", "Som", "Toque e teclado", "Segurança", "Apps", "Sistema"};
#define NSECS 10
static char *conf_antes; static size_t conf_antes_n;

static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); tt_quieto(1500); return 1; }
static int tem_zona(int id) { int x, y; tt_est_le(); return tt_zona(id, &x, &y); }
static int sz(const char *id) { char k[40]; snprintf(k, sizeof k, "secz_%s", id); tt_est_le_bruto(); return tt_est_int(k); }
static int vai(const char *id) {   /* abre a seção pelo nome e espera o estado dizer que chegou */
    int z = sz(id); if (!z) return 0; toca(z);
    for (int k = 0; k < 30; k++) { tt_est_le_bruto(); if (!strcmp(tt_est("sec_id"), id)) { tt_est_le(); return 1; } tt_ms(100); }
    return 0;
}
/* rola até a zona ficar na tela (mesma lógica do energia-teste) */
static int ve(int id) {
    for (int k = 0; k < 8; k++) {
        int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0;
        int oy = 0, ox = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
        int H = tt_est_int("H"), W = tt_est_int("W"), topo = oy + 50, base = oy + H - 60;
        if (y >= topo && y <= base) return 1;
        int rol = tt_est_int("rol"), rm = tt_est_int("rol_max");
        if (y >= oy + 22 && y <= oy + H - 22 && ((y > base && rol >= rm) || (y < topo && rol <= 0))) return 1;
        int dx = ox + W - 40, meio = oy + H / 2, d = y > base ? -(y - meio) : meio - y;
        if (d > H / 2 - 40) d = d > 0 ? H / 2 - 40 : -(H / 2 - 40);
        tt_arrasta(dx, meio - d / 2, dx, meio + d / 2, 400); tt_quieto(1500);
    }
    return 0;
}
static void rola_fim(void) {
    for (int k = 0; k < 10; k++) {
        tt_est_le(); int rol = tt_est_int("rol"), rm = tt_est_int("rol_max"); if (rol >= rm) return;
        int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); int W = tt_est_int("W"), H = tt_est_int("H");
        tt_arrasta(ox + W - 40, oy + H - 70, ox + W - 40, oy + 70, 500); tt_quieto(1500);
    }
}
/* zonas da tela atual: ≥ 36 px; ≥ 56 px (na direção física do dedo) na faixa de baixo. Lateral (1000–1009) à parte. */
static int zonas_ruins(char *det, size_t n, int lateral, int *nlat_faixa, double *pior_lat) {
    int ruins = 0, ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); int H = tt_est_int("H");
    const char *rot = conf_le("tela_rotacao", "normal"); int lado = !strcmp(rot, "direita") || !strcmp(rot, "esquerda");
    if (pior_lat) *pior_lat = 999;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        if (cy < 0 || cy > H) continue;   /* fora da janela (rolagem) */
        int lat = id >= 1000 && id < 1000 + NSECS; if (lat != lateral) continue;
        int faixa = est_faixa_baixo((int)(ox + cx), (int)(oy + cy)), ruim = 0; double fis = lado ? w : h;
        if (w < EST_ALVO_MIN || h < EST_ALVO_MIN) ruim = 1;
        if (faixa && fis < EST_ALVO_BAIXO) ruim = 1;
        if (lat && faixa) { if (nlat_faixa) (*nlat_faixa)++; if (pior_lat && fis < *pior_lat) *pior_lat = fis; }
        if (ruim) { ruins++; size_t k = strlen(det); if (k < n - 40) snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, faixa ? " faixa" : ""); }
    }
    return ruins;
}
/* zona do 1º link publicado para <alvo> ("energia#desligar" ou "energia#"); 0 se não há */
static int link_z(const char *alvo, char *dest, size_t nd) {
    tt_est_le_bruto();
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z; if (sscanf(l, "link_%d", &z) != 1) continue;
        const char *e = strchr(l, '='); if (!e || e[1] == '!') continue;
        if (alvo && strncmp(e + 1, alvo, strlen(alvo))) continue;
        if (dest) { snprintf(dest, nd, "%.*s", (int)strcspn(e + 1, "\n"), e + 1); }
        return z;
    }
    return 0;
}
static void ao_sair(int s) {
    (void)s; if (app > 0) tt_encerra(app);
    if (conf_antes) { FILE *f = fopen(est_conf_arq(), "w"); if (f) { fwrite(conf_antes, 1, conf_antes_n, f); fclose(f); } }
    tt_fim_toque(); _exit(2);
}
static pid_t lanca(const char *arg) {
    static char e1[400]; snprintf(e1, sizeof e1, "CONF_ESTADO=%s", tt_estado);
    char *env[] = {e1, NULL}; char *argv[] = {BIN, (char *)arg, NULL};
    if (!arg) argv[1] = NULL;
    unlink(tt_estado); pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "configuracoes";
    tt_ms(800); for (int k = 0; k < 80 && !tt_existe(tt_estado); k++) tt_ms(100);
    tt_quieto(2000); tt_est_le(); return p;
}
/* ---- C3: ajustes movidos (casa nova, zona, chave, padrão; ida e volta) ---- */
static const struct { const char *sec, *chave, *pad; int ida, volta; const char *pre; } AJ[] = {
    {"tela", "luz_forca", "50", 147, 146, NULL},
    {"tela", "luz_modo", "0", 141, 140, NULL},
    {"som", "relogio_volume_toque", "100", 200, 201, NULL},
    {"toque", "dois_toques", "1", 43, 43, NULL},
    {"toque", "clique_longo", "1", 42, 42, NULL},
    {"seguranca", "tela_entrada", "0", 152, 152, NULL},
    {"apps", "loja_auto", "1", 62, 62, NULL},
    {"sistema", "usb_avisar", "1", 184, 184, NULL},
    {"energia", "bateria_aviso", "10", 171, 170, NULL},
    {"energia", "economia", "0", 63, 63, NULL},
    {"aparencia", "tema", "claro", 14, 14, "padrao"},
    {"aparencia", "fonte", "100", 18, 17, "padrao"},
    {"aparencia", "estilo", "auto", 191, 190, "padrao"},
    {"inicio", "dock_cel@completa", "112", 2023, 2022, "completa"},
    {"inicio", "grade@completa", "4x7", 2031, 2030, "completa"},
    {"inicio", "cortina_ligada@completa", "1", 2040, 2040, "completa"},
};
static int ajusta_para(const char *itf) {   /* toca o seletor "Ajustando" até chegar em itf */
    for (int k = 0; k < 5; k++) { tt_est_le(); if (!strcmp(tt_est("ajustando"), itf)) return 1; if (!ve(197)) return 0; toca(197); }
    tt_est_le(); return !strcmp(tt_est("ajustando"), itf);
}
static void roda(void) {
    char det[1600]; int ok;
    Window ja[4]; if (tt_janelas_classe("configuracoes", ja, 4)) { tt_anota("ERRO: as Configurações já estão abertas; feche antes do teste.\n"); return; }
    app = lanca(NULL);
    tt_passo("C0", "abre (versão 3.0, estado publicado)", !strcmp(tt_est("versao"), "3.0"), "versao=%s sec=%s", tt_est("versao"), tt_est("sec_id"));
    /* C1 / C1L */
    {   int abriu = 0, ruins = 0, nlf = 0; double pior = 999; det[0] = 0; char lat[300] = "";
        for (int i = 0; i < NSECS; i++) {
            if (!vai(SECS[i])) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s:não abriu", SECS[i]); continue; }
            abriu += !strcmp(tt_est("sec"), NOMES[i]);
            char d1[300] = ""; int r = zonas_ruins(d1, sizeof d1, 0, NULL, NULL);
            rola_fim(); tt_est_le(); r += zonas_ruins(d1 + strlen(d1), sizeof d1 - strlen(d1), 0, NULL, NULL);
            if (r) { ruins += r; size_t k = strlen(det); if (k < 1200) snprintf(det + k, sizeof det - k, " %s:%s", SECS[i], d1); }
            char png[40]; snprintf(png, sizeof png, "secao-%s", SECS[i]); tt_png(png);
            if (i == 0) { double p; int nl = 0; zonas_ruins(lat, sizeof lat, 1, &nl, &p); nlf = nl; pior = p; }
        }
        tt_passo("C1", "as 10 seções abrem pelo nome; zonas ≥ 36 px e ≥ 56 px na faixa de baixo (topo e fim da rolagem)", abriu == NSECS && ruins == 0,
                 "%d/10 abriram; %d zonas ruins:%s", abriu, ruins, det);
        tt_passo("C1L", "coluna lateral: ≥ 36 px; ≥ 56 px na faixa (conhecido: em paisagem 3 itens a ~53 px)", lat[0] == 0,
                 "%d itens na faixa, menor %.0f px;%s", nlf, nlf ? pior : 0, lat[0] ? lat : " ok");
    }
    /* C2: links */
    {   int n = 0, bons = 0; det[0] = 0;
        for (int i = 0; i < NSECS; i++) {
            for (int j = 0; j < 8; j++) {
                if (!vai(SECS[i])) break;
                if (j) { tt_est_le_bruto(); }
                /* o j-ésimo link (secional) desta seção */
                int zl = 0, cnt = 0; char dest[64] = "";
                for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
                    int z; if (sscanf(l, "link_%d", &z) != 1) continue; const char *e = strchr(l, '='); if (!e || e[1] == '!') continue;
                    if (cnt++ == j) { zl = z; snprintf(dest, sizeof dest, "%.*s", (int)strcspn(e + 1, "\n"), e + 1); break; }
                }
                if (!zl) break;
                n++; char s2[32], an[32]; snprintf(s2, sizeof s2, "%.*s", (int)strcspn(dest, "#"), dest); snprintf(an, sizeof an, "%s", strchr(dest, '#') ? strchr(dest, '#') + 1 : "");
                if (!ve(zl)) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s→%s:não vi", SECS[i], dest); continue; }
                toca(zl); tt_ms(300); tt_est_le_bruto();
                char ak[48]; snprintf(ak, sizeof ak, "ancora_%s", an);
                int H = tt_est_int("H"), ay = an[0] ? tt_est_int(ak) : 0, temak = !an[0] || tt_est(ak)[0];
                int certo = !strcmp(tt_est("sec_id"), s2) && temak && ay >= -2 && ay <= H - 30 && (!an[0] || !strcmp(tt_est("realce"), an));
                bons += certo;
                if (!certo) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s→%s: sec=%s y=%d realce=%s", SECS[i], dest, tt_est("sec_id"), ay, tt_est("realce")); }
            }
        }
        tt_passo("C2", "cada link cai na seção e na âncora certas (âncora na janela e realçada)", n > 0 && bons == n, "%d/%d links certos%s", bons, n, det);
    }
    /* C3: ajustes movidos */
    {   int n = 0, bons = 0; det[0] = 0;
        for (size_t i = 0; i < sizeof AJ / sizeof AJ[0]; i++) {
            if (!vai(AJ[i].sec)) continue;
            if (AJ[i].pre && !ajusta_para(AJ[i].pre)) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s:seletor", AJ[i].chave); n++; continue; }
            tt_est_le(); if (!tem_zona(AJ[i].ida)) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s:sem zona %d", AJ[i].chave, AJ[i].ida); n++; continue; }
            char v0[64]; snprintf(v0, sizeof v0, "%s", conf_le(AJ[i].chave, AJ[i].pad));
            ve(AJ[i].ida); toca(AJ[i].ida); char v1[64]; snprintf(v1, sizeof v1, "%s", conf_le(AJ[i].chave, AJ[i].pad));
            ve(AJ[i].volta); toca(AJ[i].volta); char v2[64]; snprintf(v2, sizeof v2, "%s", conf_le(AJ[i].chave, AJ[i].pad));
            int certo = strcmp(v0, v1) && !strcmp(v0, v2); n++; bons += certo;
            if (!certo) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s %s→%s→%s", AJ[i].chave, v0, v1, v2); }
            if (strcmp(conf_le(AJ[i].chave, AJ[i].pad), v0)) conf_grava(AJ[i].chave, v0);
        }
        tt_passo("C3", "cada ajuste movido grava a mesma chave de antes (e volta)", n > 0 && bons == n, "%d/%d%s", bons, n, det);
    }
    /* C5: "Ajustando" por interface */
    {   vai("aparencia"); int a1 = ajusta_para("completa");
        char t0[16]; snprintf(t0, sizeof t0, "%s", conf_le_itf_de("tema", "completa", "claro"));
        ve(14); toca(14); char t1[16]; snprintf(t1, sizeof t1, "%s", conf_le("tema@completa", "-"));
        char base[16]; snprintf(base, sizeof base, "%s", conf_le("tema", "claro"));
        const char *cl = conf_le_itf_de("tema", "classica", "claro"); char tc[16]; snprintf(tc, sizeof tc, "%s", cl);
        int ok5 = a1 && strcmp(t1, "-") && strcmp(t1, t0) && strcmp(tc, t1) && !strcmp(tc, base);
        tt_png("aparencia-completa");
        ve(14); toca(14); conf_apaga("tema@completa");
        tt_passo("C5", "Ajustando: a Completa grava tema@completa; a Clássica continua com o padrão", ok5, "ajustando=%d tema@completa %s→%s, padrão=%s, clássica vê %s", a1, t0, t1, base, tc);
    }
    /* C6: Replicar */
    {   vai("aparencia"); ajusta_para("completa");
        conf_grava("fonte@completa", "120"); tt_ms(200); vai("tela"); vai("aparencia"); ajusta_para("completa");
        char sm0[16], cl0[16]; snprintf(sm0, sizeof sm0, "%s", conf_le("fonte@sobmedida", "-")); snprintf(cl0, sizeof cl0, "%s", conf_le("fonte@classica", "-"));
        ok = ve(198); toca(198); tt_est_le(); int abriu = tem_zona(1302);
        toca(1302); toca(1310);
        char sm1[16], cl1[16], co1[16]; snprintf(sm1, sizeof sm1, "%s", conf_le("fonte@sobmedida", "-")); snprintf(cl1, sizeof cl1, "%s", conf_le("fonte@classica", "-"));
        snprintf(co1, sizeof co1, "%s", conf_le("fonte@completa", "-"));
        tt_passo("C6", "Replicar para…: destino igual à origem, origem e a outra interface intactas", ok && abriu && !strcmp(sm1, "120") && !strcmp(cl1, cl0) && !strcmp(co1, "120"),
                 "abriu=%d sobmedida %s→%s, clássica %s→%s, completa %s; aviso «%s»", abriu, sm0, sm1, cl0, cl1, co1, tt_est("aviso"));
        const char *k3[] = {"fonte@completa", "fonte@sobmedida"}, *nl[] = {NULL, NULL}; conf_grava_n(2, k3, nl);
        if (strcmp(sm0, "-")) conf_grava("fonte@sobmedida", sm0);
    }
    /* C7: Mais opções */
    {   vai("sistema"); int z0 = tem_zona(1090); ve(1090); toca(1090); tt_est_le(); int ab = tt_est_int("mais");
        vai("tela"); int fechou = !tt_est_int("mais");
        tt_passo("C7", "Mais opções ▾ abre e fecha sozinho ao trocar de seção", z0 && ab && fechou, "zona=%d aberto=%d fechou=%d", z0, ab, fechou);
    }
    /* C9: repouso */
    {   char d2[700] = ""; int ruins = 0, medidas = 0; long pior = 0;
        for (int i = 0; i < NSECS; i++) {
            if (!vai(SECS[i])) continue;
            tt_quieto(3000); tt_ms(3000); tt_est_le_bruto(); int r0 = tt_est_int("redesenhos_ciclo");
            long a0 = tt_cpu_ticks(app); tt_ms(30000); long a1 = tt_cpu_ticks(app); tt_est_le_bruto(); int r1 = tt_est_int("redesenhos_ciclo");
            long t = a1 - a0; medidas++; if (t > pior) pior = t; if (t > 6) ruins++;
            size_t k = strlen(d2); snprintf(d2 + k, sizeof d2 - k, "%s%s %ld(%d)", k ? ", " : "", SECS[i], t, r1 - r0);
        }
        tt_passo("C9", "repouso em cada seção: ≤ 6 tiques em 30 s", medidas == NSECS && ruins == 0, "pior %ld: %s", pior, d2);
    }
    long rss = tt_rss_kb(app);
    int ms = tt_encerra(app); app = 0;
    tt_passo("C11", "SIGTERM: sai rápido", ms >= 0 && ms < 1500, "%d ms; RSS antes de sair %ld KB", ms, rss);
    /* C8: linha de comando */
    {   static const struct { const char *arg, *sec, *anc; } LC[] = {{"energia#desligar", "energia", "desligar"}, {"toque#calibrar", "toque", "calibrar"},
                                                                    {"usb", "sistema", "usb"}, {"bateria", "energia", ""}, {"Sistema", "sistema", ""}};
        int bons = 0; det[0] = 0;
        for (int i = 0; i < 5; i++) {
            app = lanca(LC[i].arg); char ak[48]; snprintf(ak, sizeof ak, "ancora_%s", LC[i].anc);
            int H = tt_est_int("H"), ay = LC[i].anc[0] ? tt_est_int(ak) : 0;
            int certo = !strcmp(tt_est("sec_id"), LC[i].sec) && (!LC[i].anc[0] || (tt_est(ak)[0] && ay >= -2 && ay <= H - 30));
            bons += certo; if (!certo) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s: sec=%s y=%d", LC[i].arg, tt_est("sec_id"), ay); }
            tt_encerra(app); app = 0; tt_ms(300);
        }
        app = lanca("loja"); int campo = tem_zona(86) && !strcmp(tt_est("sec_id"), "apps"); toca(80); tt_encerra(app); app = 0;
        tt_passo("C8", "linha de comando: <seção>#<âncora>, aliases antigos e \"loja\" (abre o campo)", bons == 5 && campo, "%d/5%s; loja campo=%d", bons, det, campo);
    }
    /* C12 (F3): âncoras novas da Tela inicial (na Completa) */
    {   static const char *AN[] = {"barra", "dock", "grade", "cortina", "menu"}; int bons = 0; det[0] = 0;
        for (int i = 0; i < 5; i++) {
            char a[40]; snprintf(a, sizeof a, "inicio#%s", AN[i]); app = lanca(a); char ak[48]; snprintf(ak, sizeof ak, "ancora_%s", AN[i]);
            int H = tt_est_int("H"), ay = tt_est_int(ak), certo = !strcmp(tt_est("sec_id"), "inicio") && tt_est(ak)[0] && ay >= -2 && ay <= H - 30;
            bons += certo; if (!certo) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s: sec=%s y=%d", AN[i], tt_est("sec_id"), ay); }
            if (i == 0) tt_png("inicio-barra");
            tt_encerra(app); app = 0; tt_ms(300);
        }
        tt_passo("C12", "Tela inicial: âncoras barra, dock, grade, cortina e menu", bons == 5, "%d/5%s", bons, det);
    }
    /* C4: migração e conf corrompido (conf próprio pelo EST_CONF; nada do sistema) */
    {   char c1[300], c2[300], png[300], cmd[1400]; snprintf(c1, sizeof c1, "%s/migra.conf", tt_dir); snprintf(c2, sizeof c2, "%s/sobmedida.conf", tt_dir); snprintf(png, sizeof png, "%s/migra.png", tt_dir);
        FILE *f = fopen(c1, "w"); if (f) { fprintf(f, "interface=classica\nclassica_hora_barra=0\ntema=escuro\n"); fclose(f); }
        f = fopen(c2, "w"); if (f) { fprintf(f, "versao=1\nblocos=relogio\ndock=navegador,arquivos,relogio\n"); fclose(f); }
        snprintf(cmd, sizeof cmd, "EST_CONF=%s SOBMEDIDA_CONF=%s CONF_MIGRA=1 CONF_PNG=%s CONF_SEC=inicio timeout 20 %s", c1, c2, png, BIN); int r = tt_roda_limpo(cmd);
        char *t = tt_le_arq(c1);
        int ok4 = r == 0 && t && strstr(t, "barra_esq@classica=menu,data,teclado\n") && strstr(t, "dock@sobmedida=navegador,arquivos,relogio\n") && strstr(t, "conf3=1\n") && strstr(t, "classica_hora_barra=0\n") && strstr(t, "tema=escuro\n");
        /* 2ª vez não migra de novo (marca) */
        f = fopen(c2, "w"); if (f) { fprintf(f, "dock=loja\n"); fclose(f); } tt_roda_limpo(cmd); char *t2 = tt_le_arq(c1); int uma = t2 && !strstr(t2, "dock@sobmedida=loja");
        f = fopen(c1, "w"); if (f) { for (int i = 0; i < 3000; i++) fputc((i * 7919 + 13) & 255, f); fputs("\n=\n@@\ntema@=x\nfonte@zz=999\n", f); fclose(f); }
        char e2[400]; snprintf(e2, sizeof e2, "%s/corrompido-estado", tt_dir);
        snprintf(cmd, sizeof cmd, "EST_CONF=%s CONF_ESTADO=%s CONF_PNG=%s/corrompido.png CONF_SEC=aparencia timeout 20 %s", c1, e2, tt_dir, BIN); int rc = tt_roda_limpo(cmd);
        char *e = tt_le_arq(e2); int corr = rc == 0 && e && strstr(e, "sec_id=aparencia");
        tt_passo("C4", "migração: hora fora da barra da Clássica e dock da Sob Medida (uma vez só); conf corrompido abre", ok4 && uma && corr,
                 "migrou=%d uma_vez=%d corrompido=%d (saída %d/%d)", !!ok4, uma, corr, r, rc);
        free(t); free(t2); free(e);
    }
}

/* ---- F5: busca (C14), estilos do pacote Temas (C15) e âncoras da tabela (C16) ---- */
static int espera_est(const char *k, const char *v, int ms) {
    for (int t = 0; t < ms; t += 100) { tt_est_le_bruto(); if (!strcmp(tt_est(k), v)) { tt_est_le(); return 1; } tt_ms(100); }
    tt_est_le(); return 0;
}
static void roda_f5(void) {
    char det[900];
    /* C14 */
    {   app = lanca(NULL); int ok1 = 0, ok2 = 0, ok3 = 0, ok4 = 0, ok5 = 0, ok6 = 0; det[0] = 0;
        vai("tela"); tt_est_le(); int z = tem_zona(1400);
        if (z) { toca(1400); ok1 = espera_est("buscando", "1", 3000); }
        tt_quieto(2500); tt_ms(1500);   /* o teclado da tela sobe (A13: ~1 s) e a janela encolhe antes de digitar */
        tt_digita("brilho"); espera_est("busca", "brilho", 3000);
        ok2 = !strcmp(tt_est("busca_1410"), "energia#brilho");
        tt_png("busca-brilho");
        {   int x, y; char rl[24] = ""; tt_est_le(); if (tt_zona(1410, &x, &y)) tt_toque(x, y);   /* o realce dura 1,2 s: lê já */
            for (int t = 0; t < 1500 && !rl[0]; t += 50) { tt_est_le_bruto(); if (!strcmp(tt_est("sec_id"), "energia")) snprintf(rl, sizeof rl, "%s", tt_est("realce")); tt_ms(50); }
            tt_quieto(1500); tt_est_le();
            int H = tt_est_int("H"), ay = tt_est_int("ancora_brilho");
            ok3 = !strcmp(tt_est("sec_id"), "energia") && tt_est_int("buscando") == 0 && tt_est("ancora_brilho")[0] && ay >= -2 && ay <= H - 30 && !strcmp(rl, "brilho");
            snprintf(det, sizeof det, "zona🔍=%d abriu=%d brilho=%d; caiu sec=%s realce=%s", z, ok1, ok2, tt_est("sec_id"), rl); }
        tt_ms(1500); vai("aparencia"); tt_digita("volume"); espera_est("busca", "volume", 3000);
        int abriu_tecla = tt_est_int("buscando"); char r1[64]; snprintf(r1, sizeof r1, "%s", tt_est("busca_1410"));
        tt_digita("\n"); espera_est("sec_id", "som", 3000); ok4 = abriu_tecla && !strcmp(r1, "som#volume") && !strcmp(tt_est("sec_id"), "som");
        { size_t k = strlen(det); snprintf(det + k, sizeof det - k, "; digitar «volume»+Enter: abriu=%d %s → %s", abriu_tecla, r1, tt_est("sec_id")); }
        tt_quieto(2500); toca(1400); espera_est("buscando", "1", 3000); tt_quieto(2500); tt_ms(1500); tt_digita("brilio"); espera_est("busca", "brilio", 3000);
        ok5 = tt_est_int("busca_aprox") == 1 && !strcmp(tt_est("busca_1410"), "energia#brilho"); char bq[64]; snprintf(bq, sizeof bq, "%s", tt_est("busca"));
        tt_tecla_ks(XK_BackSpace, 0); tt_tecla_ks(XK_BackSpace, 0); tt_tecla_ks(XK_BackSpace, 0); tt_tecla_ks(XK_BackSpace, 0); tt_tecla_ks(XK_BackSpace, 0); tt_tecla_ks(XK_BackSpace, 0);
        tt_digita("xyzqw"); espera_est("busca", "xyzqw", 3000); int nada = tt_est_int("busca_n") == 0;
        tt_tecla_ks(XK_Escape, 0); espera_est("buscando", "0", 3000); ok6 = nada && tt_est_int("buscando") == 0;
        { size_t k = strlen(det); snprintf(det + k, sizeof det - k, "; «%s» aproximado=%d; nada=%d; Esc fechou=%d; entradas=%d", bq, ok5, nada, ok6, tt_est_int("busca_total")); }
        tt_passo("C14", "busca: 🔍, digitar, tocar no resultado cai na âncora realçada; digitar numa seção já busca; aproximado; Esc",
                 ok1 && ok2 && ok3 && ok4 && ok5 && ok6, "%s", det);
        tt_encerra(app); app = 0; tt_ms(300);
        tt_roda_limpo("teclado esconder >/dev/null 2>&1"); tt_ms(1500);   /* o teclado da tela não fica para o C15 */
    }
    /* C15 */
    {   char vazio[300], com[300], cmd[900]; snprintf(vazio, sizeof vazio, "%s/temas-vazio", tt_dir); mkdir(vazio, 0755);
        const char *ct = getenv("CONF_TEMAS_TESTE"); com[0] = 0;
        if (ct && *ct) snprintf(com, sizeof com, "%s", ct);
        else if (!access("/usr/share/estacao/temas/anos90.tema", R_OK)) snprintf(com, sizeof com, "/usr/share/estacao/temas");
        else if (!access("/mnt/sd/loja/raiz/usr/share/estacao/temas/anos90.tema", R_OK)) snprintf(com, sizeof com, "/mnt/sd/loja/raiz/usr/share/estacao/temas");
        char e0[64], e0i[64], ki[48]; snprintf(e0, sizeof e0, "%s", conf_le("estilo", "-"));
        snprintf(ki, sizeof ki, "estilo@%s", est_interface()); snprintf(e0i, sizeof e0i, "%s", conf_le(ki, "-"));
#define EK() (strcmp(tt_est("ajustando"), "padrao") ? ki : "estilo")   /* a chave que o "Ajustando" grava */
        /* sem o pacote */
        setenv("EST_TEMAS_DIR", vazio, 1); conf_apaga("estilo"); conf_apaga(ki); app = lanca("aparencia#estilo");
        int link = tt_est_buf && strstr(tt_est_buf, "=!loja --app temas") != NULL;
        char ests[80]; snprintf(ests, sizeof ests, "%s", tt_est("estilos")); char seq[120] = "";
        for (int i = 0; i < 3; i++) { ve(191); toca(191); size_t k = strlen(seq); snprintf(seq + k, sizeof seq - k, "%s%s", i ? "→" : "", conf_le(EK(), "-")); }
        int giro = !strcmp(seq, "brisa→retro→auto");
        conf_grava(EK(), "anos90"); vai("tela");   /* migração: anos90 no conf sem o pacote */ vai("aparencia"); tt_est_le_bruto(); char semnm[16]; snprintf(semnm, sizeof semnm, "%s", tt_est("estilo_nome"));
        tt_png("estilo-sem-pacote");
        tt_encerra(app); app = 0; tt_ms(300);
        int ok_sem = link && !strcmp(ests, "auto,brisa,retro") && giro && !strcmp(semnm, "brisa");
        snprintf(det, sizeof det, "sem: estilos=%s link=%d giro=%s anos90→%s", ests, link, seq, semnm);
        int ok_com = 1;
        if (com[0]) {
            setenv("EST_TEMAS_DIR", com, 1); conf_apaga("estilo"); conf_apaga(ki); app = lanca("aparencia#estilo");
            snprintf(ests, sizeof ests, "%s", tt_est("estilos")); int link2 = tt_est_buf && strstr(tt_est_buf, "=!loja --app temas") != NULL;
            ve(191); toca(191); ve(191); toca(191); char e2[16]; snprintf(e2, sizeof e2, "%s", conf_le(EK(), "-"));
            vai("tela"); vai("aparencia"); tt_est_le_bruto(); char nm2[16]; snprintf(nm2, sizeof nm2, "%s", tt_est("estilo_nome"));
            tt_png("estilo-anos90");
            ve(190); toca(190); ve(190); toca(190); char e3[16]; snprintf(e3, sizeof e3, "%s", conf_le(EK(), "-"));
            tt_encerra(app); app = 0; tt_ms(300);
            ok_com = !strcmp(ests, "auto,brisa,anos90,retro") && !link2 && !strcmp(e2, "anos90") && !strcmp(nm2, "anos90") && !strcmp(e3, "auto");
            size_t k = strlen(det); snprintf(det + k, sizeof det - k, "; com (%s): estilos=%s link=%d +,+→%s (%s) −,−→%s", com, ests, link2, e2, nm2, e3);
        } else { size_t k = strlen(det); snprintf(det + k, sizeof det - k, "; com: anos90.tema não achado (só a parte sem o pacote)"); }
        unsetenv("EST_TEMAS_DIR");
        if (strcmp(e0, "-")) conf_grava("estilo", e0); else conf_apaga("estilo");
        if (strcmp(e0i, "-")) conf_grava(ki, e0i); else conf_apaga(ki);
#undef EK
        tt_passo("C15", "estilos: sem o pacote Temas = «Mais estilos na Loja ›» e anos90 cai no Brisa; com o pacote chega no Anos 90 e volta",
                 ok_sem && ok_com, "%s", det);
        snprintf(cmd, sizeof cmd, "rmdir '%s' 2>/dev/null", vazio); tt_roda_limpo(cmd);
    }
    /* C16 */
    {   char cmd[600], out[300]; snprintf(out, sizeof out, "%s/busca-verifica.txt", tt_dir);
        snprintf(cmd, sizeof cmd, "CONF_PNG=/dev/null CONF_BUSCA_VERIFICA=1 timeout 60 %s > %s 2>&1", BIN, out); int r = tt_roda_limpo(cmd);
        char *t = tt_le_arq(out); char ln[200] = ""; if (t) { char *q = strstr(t, "busca:"); if (q) snprintf(ln, sizeof ln, "%.*s", (int)strcspn(q, "\n"), q); }
        tt_passo("C16", "toda entrada da busca (~80) cai numa âncora que existe", r == 0 && ln[0], "%s%s%s", ln[0] ? ln : "sem saída", r ? "; " : "", r && t ? t : "");
        free(t);
    }
}
int main(void) {
    /* F3: conf próprio (cópia do real); o real só é lido para conferir no fim */
    static char real[300]; snprintf(real, sizeof real, "%s", access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf");   /* o real (sem chamar est_conf_arq: ele guarda o EST_CONF da 1ª chamada) */ char *real_antes = tt_le_arq(real);
    if (!getenv("CONF_TESTE_CONF_REAL")) {
        FILE *g = fopen("/tmp/config-teste.conf", "w"); if (g) { if (real_antes) fputs(real_antes, g); fclose(g); }
        setenv("EST_CONF", "/tmp/config-teste.conf", 1);
        
    }
    if (!tt_inicia("config")) return 1;
    tema_carrega();   /* EST_ROTACAO (tela_rotacao): a faixa física de baixo do est_faixa_baixo segue a tela girada */
    snprintf(BIN, sizeof BIN, "%s", getenv("CONF_BIN") ? getenv("CONF_BIN") : "configuracoes");
    conf_antes = tt_le_arq(est_conf_arq()); conf_antes_n = conf_antes ? strlen(conf_antes) : 0;
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    if (getenv("CONF_TESTE_SO_F5")) roda_f5(); else { roda(); roda_f5(); }
    if (app > 0) { tt_encerra(app); app = 0; }
    char *agora = tt_le_arq(est_conf_arq());
    /* devolve o arquivo inteiro e confere (o ajuste por interface pode ter deixado chaves @) */
    if (conf_antes) { FILE *f = fopen(est_conf_arq(), "w"); if (f) { fwrite(conf_antes, 1, conf_antes_n, f); fclose(f); } }
    else unlink(est_conf_arq());
    char *depois = tt_le_arq(est_conf_arq());
    int ok = (!conf_antes && !depois) || (conf_antes && depois && !strcmp(conf_antes, depois));
    /* o que mudou durante o teste (só para o relatório; o conf3=1 da migração é esperado) */
    char dif[600] = "";
    for (const char *l = agora; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        size_t n = strcspn(l, "\n"); char ln[160]; snprintf(ln, sizeof ln, "%.*s", (int)(n < 159 ? n : 159), l);
        char busca[170]; snprintf(busca, sizeof busca, "%s\n", ln);
        if (!conf_antes || !strstr(conf_antes, busca)) { size_t k = strlen(dif); if (k < 500) snprintf(dif + k, sizeof dif - k, " +%s", ln); }
    }
    tt_passo("C10", "estacao.conf devolvido como estava", ok, "linhas novas durante o teste:%s", dif[0] ? dif : " nenhuma");
    {   char *real_depois = tt_le_arq(real); int igual = (!real_antes && !real_depois) || (real_antes && real_depois && !strcmp(real_antes, real_depois));
        if (!igual && real_antes) { FILE *f = fopen(real, "w"); if (f) { fputs(real_antes, f); fclose(f); } }
        tt_passo("C13", "o estacao.conf real não foi tocado (o teste usa o seu)", igual, "%s%s", real, igual ? " intacto" : " MUDOU: original devolvido");
        free(real_depois); free(real_antes); }
    if (tt_existe("/usr/bin/aplicar-tema")) tt_roda_limpo("aplicar-tema >/dev/null 2>&1");
    free(agora); free(depois); free(conf_antes);
    return tt_resumo();
}
