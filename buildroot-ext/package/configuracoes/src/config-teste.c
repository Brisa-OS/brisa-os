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
 *   C5  (3.2) sem o seletor "Ajustando": o ajuste grava tema@<interface em uso>; as outras interfaces não veem
 *   C6  (3.2) "Usar estes ajustes também em…": a origem não muda, o destino fica igual, a outra interface não é tocada
 *   C7  "Mais opções ▾" abre e fecha; fecha ao trocar de seção
 *   C8  linha de comando: configuracoes energia#desligar, toque#calibrar, loja (abre o campo) e o alias antigo "usb"
 *   C9  repouso: ≤ 6 tiques em 30 s parado em cada seção (e os redesenhos do ciclo)
 *   C10 estacao.conf como antes; RSS na abertura
 *   C12 (F3) Tela inicial: âncoras barra, dock, grade, cortina e menu pela linha de comando (inicio#<âncora>)
 *   C14 (F5) busca: 🔍 abre, digitar "brilho" acha Energia#brilho, tocar cai na âncora realçada; digitar numa seção já
 *       busca ("volume" + Enter → Som); aproximado ("brilio"); Esc fecha; nada achado ("xyzqw")
 *   C15 (3.2) estilos em cartões: sem o pacote Temas (EST_TEMAS_DIR vazio) há o cartão "Mais na Loja ›" e os cartões
 *       Brisa → Retrô → Automático gravam; estilo=anos90 sem o pacote cai no Brisa; com o pacote (anos90.tema do sistema,
 *       da Loja ou de CONF_TEMAS_TESTE=<pasta>) o cartão Anos 90 grava (relevo), Automático volta, e o link some
 *   C17 (3.2) prévia = mapa: tocar na barra, grade, dock e no resumo da cortina rola até a seção e a realça
 *   C18 (3.2) barra: a chave de um item tira e põe de volta (no lugar de sempre); persiste no estacao.conf
 *   C19 (3.2) dock: posição segmentada (Esquerda → Embaixo) e tamanho P/M/G (dock_cel 80 / padrão / 128)
 *   C20 (3.2) grade: a miniatura grava a grade; "Personalizar ›" abre e fecha o −C+/−L+
 *   C21 (3.2) cortina: chave liga/desliga ("Editar cortina ›" some desligada); a página Editar cortina abre e volta
 *   C16 (F5) toda entrada da tabela da busca cai numa âncora que existe (CONF_BUSCA_VERIFICA, sem X)
 *   C23 (3.3, §24) lista suspensa «Abrir o Menu em»: abre, alvos ≥ 36, escolher grava e fecha, tocar fora fecha, rola sem escolher
 *   C24 (3.3) arrastar chips da barra: Hora → zona vazia do centro, Data → ponta direita (barra_* gravadas; redesenho parcial)
 *   C25 (3.3) toque curto liga/desliga sem arrastar (lugar guardado); segurar parado e deslizar não mudam nada
 *   C26 (3.3) arrastar o 1º ícone do dock até o 3º grava o dock= na ordem nova
 *   (CONF_TESTE_SO_33=1: só C23–C26; CONF_TESTE_SO_32 roda C17–C21 e C23–C26)
 *   C22 (25/12, usb_padrao virou "carga" sozinho) cabo USB com um usb-modo FALSO no PATH (só anota; padrao/estado vão ao
 *       verdadeiro, que segue o EST_CONF do teste): rolar/segurar/deslizar sobre "Carregar" não troca nada; o toque curto
 *       troca só a conexão (sem "padrao"); "Usar o atual" grava o padrão no conf do teste; o real fica intacto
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
        int H = tt_est_int("H"), W = tt_est_int("W"), topo = oy + 50, base = oy + H - 60 - (tt_est_int("rs_barra") ? 80 : 0);   /* 26/12: acima da barra Desfazer/Aplicar */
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
    static char e1[400], e2[64]; snprintf(e1, sizeof e1, "CONF_ESTADO=%s", tt_estado); snprintf(e2, sizeof e2, "CONF_PERFIL_SYNC=%s", getenv("CONF_PERFIL_SYNC") ? getenv("CONF_PERFIL_SYNC") : "0");
    static char e3[200]; snprintf(e3, sizeof e3, "CONF_EVLOG=%s", getenv("CONF_EVLOG") ? getenv("CONF_EVLOG") : "");
    char *env[] = {e1, e2, e3, NULL}; char *argv[] = {BIN, (char *)arg, NULL};
    if (!arg) argv[1] = NULL;
    unlink(tt_estado); pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "configuracoes";
    tt_ms(800); for (int k = 0; k < 80 && !tt_existe(tt_estado); k++) tt_ms(100);
    tt_quieto(2000); tt_est_le(); return p;
}
/* ---- C22: cabo USB (25/12) ---- */
#define C22_LOG "/tmp/config-teste-usb.log"
static int c22_abriu(void) {   /* algum "usb-modo carga|arquivos|rede|hid" (troca ao vivo) desde a última olhada? */
    tt_ms(400); char *t = tt_le_arq(C22_LOG); int a = 0;
    for (const char *l = t; l && *l; ) { size_t n = strcspn(l, "\n"); if (n && strncmp(l, "padrao", 6) && strncmp(l, "estado", 6) && strncmp(l, "internet", 8)) a = 1; l += n; if (*l) l++; }
    free(t); unlink(C22_LOG); return a;
}
static void roda_usb(void) {
    char det[700], dir[] = "/tmp/config-teste-bin", fz[300], *real_um = NULL;
    FILE *w = popen("command -v usb-modo", "r"); char um[256] = "";
    if (w) { if (fgets(um, sizeof um, w)) um[strcspn(um, "\n")] = 0; pclose(w); }
    if (!um[0]) { tt_pula("C22", "cabo USB: rolar não troca; toque curto só esta conexão; «Usar o atual» grava", "sem usb-modo"); return; }
    real_um = um; mkdir(dir, 0755); snprintf(fz, sizeof fz, "%s/usb-modo", dir);
    FILE *f = fopen(fz, "w");
    if (f) { fprintf(f, "#!/bin/sh\necho \"$*\" >> %s\ncase \"$1\" in padrao|estado) USB_HIST=/tmp/config-teste-usb-hist.log exec %s \"$@\" ;; esac\nexit 0\n", C22_LOG, real_um); fclose(f); chmod(fz, 0755); }
    char p0[2048]; snprintf(p0, sizeof p0, "%s", getenv("PATH") ? getenv("PATH") : "/usr/bin:/bin");
    char p1[2400]; snprintf(p1, sizeof p1, "%s:%s", dir, p0); setenv("PATH", p1, 1);
    char pad0[24]; snprintf(pad0, sizeof pad0, "%s", conf_le("usb_padrao", "rede"));
    unlink(C22_LOG); app = lanca("sistema#usb"); setenv("PATH", p0, 1);
    int x, y; ve(180); tt_est_le(); int tem = tt_zona(180, &x, &y);
    if (tem && (y < 70 || y > tt_H - 130)) {   /* fora da faixa de baixo (lá o limite do gesto é 24 px) */
        int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); int lx = ox + tt_est_int("W") / 2 - 60;
        tt_arrasta(lx, oy + tt_est_int("H") / 2 + (y - tt_H / 2) / 2, lx, oy + tt_est_int("H") / 2 - (y - tt_H / 2) / 2, 400); tt_quieto(1500);
        tt_est_le(); tem = tt_zona(180, &x, &y);
    }
    int lim = tem && y >= 70 && y <= tt_H - 95; c22_abriu();
    int n = lim ? tt_gestos_fantasma(x, y, c22_abriu, det, sizeof det) : -1;
    tt_est_le_bruto(); int rec = tt_est_int("usb_recusados");
    /* toque curto: troca só a conexão */
    unlink(C22_LOG); tt_est_le(); tt_zona(180, &x, &y); tt_toque(x, y); tt_quieto(1500);
    char *lg = tt_le_arq(C22_LOG); int troca = lg && strstr(lg, "carga") && !strstr(lg, "padrao"); char lgc[120]; snprintf(lgc, sizeof lgc, "%s", lg ? lg : "(nada)"); for (char *q = lgc; *q; q++) if (*q == '\n') *q = '|'; free(lg);
    char pad1[24]; snprintf(pad1, sizeof pad1, "%s", conf_le("usb_padrao", "rede"));
    /* "Usar o atual": o modo atual de verdade (/tmp/usb-modo) vira o padrão no conf do teste */
    char at[24] = ""; { FILE *m = fopen("/tmp/usb-modo", "r"); if (m) { if (fgets(at, sizeof at, m)) at[strcspn(at, "\n")] = 0; fclose(m); } }
    const char *outro = strcmp(at, "carga") ? "carga" : "rede"; conf_grava("usb_padrao", outro);
    vai("energia"); vai("sistema"); ve(187); unlink(C22_LOG); int usou = toca(187);   /* ida e volta: redesenha com o padrão novo */
    char pad2[24]; snprintf(pad2, sizeof pad2, "%s", conf_le("usb_padrao", "rede"));
    int grava = usou && at[0] && !strcmp(pad2, at);
    tt_png("usb-sistema");
    tt_encerra(app); app = 0;
    conf_grava("usb_padrao", pad0);
    unlink(fz); rmdir(dir); unlink(C22_LOG);
    tt_passo("C22", "cabo USB: rolar/segurar sobre «Carregar» não troca; toque curto troca só a conexão; «Usar o atual» grava o padrão",
             lim && n == 0 && rec >= 3 && troca && !strcmp(pad1, pad0) && grava,
             "zona 180 em (%d,%d)%s; %s; recusados=%d; toque curto: «%s», padrão %s→%s; Usar o atual (%s): %s→%s",
             x, y, lim ? "" : " NA FAIXA/fora", det, rec, lgc, pad0, pad1, at, outro, pad2);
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
    {"aparencia", "tema@", "claro", 14, 14, NULL},
    {"aparencia", "fonte@", "100", 18, 17, NULL},
    {"aparencia", "estilo@", "auto", 2501, 2500, NULL},          /* 3.2: cartões Brisa / Automático */
    {"inicio", "dock_cel@", "112", 2427, 2426, NULL},            /* 3.2: G (128) / M (apaga = padrão) */
    {"inicio", "grade@", "4x7", 2410, 2411, NULL},               /* 3.2: miniaturas 4×5 / 4×7 */
    {"inicio", "cortina_ligada@", "1", 2040, 2040, NULL},
};
/* 3.2: sem o seletor, a chave "x@" vale para a interface em uso (a Retrô grava o padrão, sem @) */
static const char *em_uso(void) { tt_est_le_bruto(); const char *e = tt_est("ajustando"); return e[0] && strcmp(e, "padrao") ? e : ""; }
static const char *ch(const char *k) {
    static char b[4][80]; static int r; char *o = b[r++ & 3]; size_t n = strlen(k);
    if (n && k[n - 1] == '@') { const char *i = em_uso(); if (*i) snprintf(o, 80, "%s%s", k, i); else snprintf(o, 80, "%.*s", (int)(n - 1), k); } else snprintf(o, 80, "%s", k);
    return o;
}
/* ---- 3.2 (docs/36 §23): Tela inicial nova ---- */
static int realce_de(int z, const char *anc) {   /* toca z e espera o realce da âncora (dura 1,2 s) */
    if (!ve(z)) return 0; int x, y; tt_est_le(); if (!tt_zona(z, &x, &y)) return 0; tt_toque(x, y);
    for (int t = 0; t < 1500; t += 50) { tt_est_le_bruto(); if (!strcmp(tt_est("realce"), anc)) { tt_quieto(1500); return 1; } tt_ms(50); }
    tt_quieto(1500); return 0;
}
/* 26/12 (rascunho da Tela inicial): a mudança só vai para o estacao.conf no Aplicar (barra fixa embaixo, zona 2495) */
static int aplica_se(void) { tt_est_le_bruto(); if (tt_est_int("rascunho_n") <= 0) return 0; int x, y; tt_est_le(); if (!tt_zona(2495, &x, &y)) return 0; tt_toque(x, y); tt_quieto(1500); tt_est_le(); return 1; }
static int toca_ap(int id) { int r = toca(id); aplica_se(); return r; }
static int desfaz_se(void) { tt_est_le_bruto(); if (tt_est_int("rascunho_n") <= 0) return 0; int x, y; tt_est_le(); if (!tt_zona(2496, &x, &y)) return 0; tt_toque(x, y); tt_quieto(1500); tt_est_le(); return 1; }
static void roda_32(void) {
    char det[900];
    /* C17: prévia = mapa */
    {   static const struct { int z; const char *a; } PV[] = {{2430, "barra"}, {2431, "grade"}, {2432, "dock"}, {2433, "cortina"}}; int bons = 0; det[0] = 0;
        for (int i = 0; i < 4; i++) { vai("tela"); vai("inicio"); tt_est_le();
            int r = realce_de(PV[i].z, PV[i].a); tt_est_le(); char ak[40]; snprintf(ak, sizeof ak, "ancora_%s", PV[i].a); int ay = tt_est_int(ak), H = tt_est_int("H");
            int certo = r && ay >= -2 && ay <= H - 30; bons += certo;
            size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %d→%s:%s(y=%d)", PV[i].z, PV[i].a, certo ? "ok" : "FALHOU", ay); }
        vai("tela"); vai("inicio"); tt_png("inicio-previa");
        tt_passo("C17", "prévia = mapa: barra, grade, dock e cortina rolam até a seção realçada", bons == 4, "%d/4%s", bons, det);
    }
    /* C18: chave da barra */
    {   vai("inicio"); tt_est_le(); int it = -1; for (int k = EB_N - 1; k >= 0 && it < 0; k--) if (tem_zona(2000 + k)) it = k;
        static const char *BK[3] = {"barra_esq@", "barra_centro@", "barra_dir@"}; char casca[24]; snprintf(casca, sizeof casca, "%s", em_uso()[0] ? em_uso() : "completa");
        char v0[3][200], v1[3][200], v2[3][200];
        for (int z = 0; z < 3; z++) snprintf(v0[z], 200, "%s", conf_le(ch(BK[z]), est_barra_padrao(casca, z)));
        int ok = it >= 0; if (ok) { ve(2000 + it); toca_ap(2000 + it); }
        for (int z = 0; z < 3; z++) snprintf(v1[z], 200, "%s", conf_le(ch(BK[z]), est_barra_padrao(casca, z)));
        if (ok) { ve(2000 + it); toca_ap(2000 + it); }
        for (int z = 0; z < 3; z++) snprintf(v2[z], 200, "%s", conf_le(ch(BK[z]), est_barra_padrao(casca, z)));
        int mudou = 0, voltou = 1; for (int z = 0; z < 3; z++) { mudou |= strcmp(v0[z], v1[z]) != 0; voltou &= !strcmp(v0[z], v2[z]); }
        tt_png("inicio-barra-chips");
        for (int z = 0; z < 3; z++) conf_apaga(ch(BK[z]));
        conf_apaga(ch("barra_ordem@"));   /* 3.3 */
        tt_passo("C18", "barra: a chave tira e põe o item de volta no lugar de sempre (estacao.conf)", ok && mudou && voltou,
                 "item %s; esq «%s»→«%s»→«%s»; dir «%s»→«%s»→«%s»", it >= 0 ? EB_ID[it] : "-", v0[0], v1[0], v2[0], v0[2], v1[2], v2[2]);
    }
    /* C19: dock segmentado e tamanho (a Sob Medida não tem posição nem tamanho: dock fixo embaixo) */
    if (!strcmp(em_uso(), "sobmedida")) tt_pula("C19", "dock: posição segmentada e tamanho P/G/M", "a Sob Medida não tem (dock fixo embaixo, §23 decisão 4)");
    else {   vai("inicio"); char p0[16]; snprintf(p0, sizeof p0, "%s", conf_le(ch("dock_pos@"), "baixo"));
        int tem = tem_zona(2420) && tem_zona(2422) && tem_zona(2423);
        ve(2422); toca_ap(2422); char p1[16]; snprintf(p1, sizeof p1, "%s", conf_le(ch("dock_pos@"), "baixo")); tt_est_le(); int sel_esq = tem_zona(2422);
        tt_png("inicio-dock-esquerda");
        ve(2420); toca_ap(2420); char p2[16]; snprintf(p2, sizeof p2, "%s", conf_le(ch("dock_pos@"), "baixo"));
        ve(2425); toca_ap(2425); char t1[16]; snprintf(t1, sizeof t1, "%s", conf_le(ch("dock_cel@"), "-"));
        ve(2427); toca_ap(2427); char t2[16]; snprintf(t2, sizeof t2, "%s", conf_le(ch("dock_cel@"), "-"));
        ve(2426); toca_ap(2426); char t3[16]; snprintf(t3, sizeof t3, "%s", conf_le(ch("dock_cel@"), "-"));
        conf_apaga(ch("dock_pos@")); conf_apaga(ch("dock_cel@"));
        tt_passo("C19", "dock: posição segmentada (Esquerda → Embaixo) e tamanho P/G/M", tem && sel_esq && !strcmp(p1, "esquerda") && !strcmp(p2, "baixo") && !strcmp(t1, "80") && !strcmp(t2, "128") && !strcmp(t3, "-"),
                 "zonas=%d; pos %s→%s→%s; tamanho P=%s G=%s M=%s", tem, p0, p1, p2, t1, t2, t3);
    }
    /* C20: grade */
    {   vai("inicio"); int n = 0; for (int k = 0; k < 5; k++) n += tem_zona(2410 + k);
        ve(2412); toca_ap(2412); char g1[16]; snprintf(g1, sizeof g1, "%s", conf_le(ch("grade@"), "-"));
        tt_est_le(); int p0 = tt_est_int("pers"), z0 = tem_zona(2031); ve(2441); toca(2441); tt_est_le(); int p1 = tt_est_int("pers"), z1 = tem_zona(2031) || ve(2031);
        tt_png("inicio-grade-personalizar");
        ve(2441); toca(2441); tt_est_le(); int p2 = tt_est_int("pers");
        conf_apaga(ch("grade@"));
        tt_passo("C20", "grade: miniatura grava (5×6); Personalizar ›  abre e fecha o −C+/−L+", n >= 3 && !strcmp(g1, "5x6") && !p0 && !z0 && p1 && z1 && !p2,
                 "%d miniaturas; 5×6 → %s; personalizar %d→%d→%d (zona C+ %d→%d)", n, g1, p0, p1, p2, z0, z1);
    }
    /* C21: cortina */
    {   vai("inicio"); char c0[8]; snprintf(c0, sizeof c0, "%s", conf_le(ch("cortina_ligada@"), "1"));
        int ed0 = ve(2443); ve(2040); toca_ap(2040); char c1[8]; snprintf(c1, sizeof c1, "%s", conf_le(ch("cortina_ligada@"), "1")); tt_est_le(); int ed1 = tem_zona(2443);
        ve(2040); toca_ap(2040); char c2[8]; snprintf(c2, sizeof c2, "%s", conf_le(ch("cortina_ligada@"), "1"));
        int abre = 0, volta = 0, lista = 0;
        if (ve(2443)) { toca(2443); tt_est_le(); abre = tt_est_int("ed_cortina") == 1; lista = tem_zona(2041) && !tem_zona(2430); tt_png("inicio-editar-cortina");
            if (ve(2440)) { toca(2440); tt_est_le(); volta = tt_est_int("ed_cortina") == 0 && tem_zona(2040); } }
        conf_apaga(ch("cortina_ligada@"));
        tt_passo("C21", "cortina: chave liga/desliga («Editar cortina ›» some desligada); Editar cortina abre e volta", ed0 && strcmp(c0, c1) && !ed1 && !strcmp(c0, c2) && abre && lista && volta,
                 "ligada %s→%s→%s; editar visível %d/%d; página abriu=%d (brilho, sem prévia %d) voltou=%d", c0, c1, c2, ed0, ed1, abre, lista, volta);
    }
}
/* ---- 3.3 (docs/36 §24, 25/12 noite): lista suspensa do Menu, arrastar chips da barra e ícones do dock ---- */
static int ox_(void) { int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); return ox; }
static int oy_(void) { int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); return oy; }
/* centro (na tela) de uma ficha da caixa da barra ("bts <nome> cx cy w h"); w opcional */
static int bts(const char *nome, int *x, int *y, int *w) {
    tt_est_le_bruto(); char pre[40]; int n = snprintf(pre, sizeof pre, "bts %s ", nome);
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int cx, cy, ww, hh; if (!strncmp(l, pre, n) && sscanf(l + n, "%d %d %d %d", &cx, &cy, &ww, &hh) == 4) { *x = cx + ox_(); *y = cy + oy_(); if (w) *w = ww; return 1; } }
    return 0;
}
/* segura parado seg_ms, arrasta em passos de 30 ms até (x1, y1), espera e solta */
static void segura_arrasta(int x0, int y0, int x1, int y1, int seg_ms, int mov_ms) {
    tt_baixa(x0, y0); tt_ms(seg_ms);
    int n = mov_ms / 30; if (n < 1) n = 1;
    for (int i = 1; i <= n; i++) { tt_move(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n); tt_ms(30); }
    tt_ms(300); tt_sobe(); tt_quieto(2000); tt_est_le();
}
/* como a pessoa faz: segura, leva o chip até a ficha alvo e, se o alvo mudou de lugar no fluxo, vai atrás dele (até 3 vezes) */
/* posição de `nome` na sequência provisória publicada (linhas bts na ordem); -1 = ausente */
static int bts_pos(const char *nome) {
    tt_est_le_bruto(); int k = 0; char pre[40]; int n = snprintf(pre, sizeof pre, "bts %s ", nome);
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
        if (!strncmp(l, "bts ", 4)) { if (!strncmp(l, pre, n)) return k; k++; }
    return -1;
}
static void leva_(int *cx, int *cy, int tx, int ty) {
    for (int i = 1; i <= 12; i++) { tt_move(*cx + (tx - *cx) * i / 12, *cy + (ty - *cy) * i / 12); tt_ms(30); }
    *cx = tx; *cy = ty; tt_ms(400);
}
/* como a pessoa faz: segura, leva o chip até o alvo e olha onde ficou o buraco; se não está onde queria, corrige (até 4x).
   centro=1: quer a ficha entre |1 e |2 (mira o alvo tracejado ou o meio das divisórias);
   centro=0: quer a ficha depois de `alvo` (mira à direita dele). */
static void segura_arrasta_ficha(int x0, int y0, const char *ficha, const char *alvo, int centro) {
    tt_baixa(x0, y0); tt_ms(650); int cx = x0, cy = y0;
    for (int v = 0; v < 5; v++) {
        int tx, ty, w = 0, ok;
        if (centro) {
            int p = bts_pos(ficha), d1 = bts_pos("|1"), d2 = bts_pos("|2");
            ok = v > 0 && p > d1 && p < d2; if (ok) break;
            if (bts("vazio1", &tx, &ty, NULL)) ;
            else { int ax, ay, bx, by; if (!bts("|1", &ax, &ay, NULL) || !bts("|2", &bx, &by, NULL)) break;
                   if (ay == by) { tx = (ax + bx) / 2; ty = ay; } else { tx = bx - 30; ty = by; } }
        } else {
            int p = bts_pos(ficha), a = bts_pos(alvo);
            ok = v > 0 && p == a + 1; if (ok) break;
            if (!bts(alvo, &tx, &ty, &w)) break; tx += w / 2 + 24;
        }
        leva_(&cx, &cy, tx, ty);
    }
    tt_ms(300); tt_sobe(); tt_quieto(2000); tt_est_le();
}
static void barra_chaves(char v[4][300]) {
    static const char *BK[4] = {"barra_esq@", "barra_centro@", "barra_dir@", "barra_ordem@"};
    for (int z = 0; z < 4; z++) snprintf(v[z], 300, "%s", conf_le(ch(BK[z]), "(padrão)"));
}
static void barra_limpa(void) { static const char *BK[4] = {"barra_esq@", "barra_centro@", "barra_dir@", "barra_ordem@"}; for (int z = 0; z < 4; z++) conf_apaga(ch(BK[z])); }
static int lista_item(const char *val) {   /* índice do valor na lista aberta (-1 = não há) */
    tt_est_le_bruto(); int n = tt_est_int("lista_n");
    for (int i = 0; i < n; i++) { char k[24]; snprintf(k, sizeof k, "lista_%d", i); if (!strcmp(tt_est(k), val)) return i; }
    return -1;
}
static int lista_ve(int i) {   /* rola a lista (arrastando dentro dela) até o item i ter zona */
    for (int t = 0; t < 6; t++) {
        if (tem_zona(9510 + i)) return 1;
        int bx, by, bw, bh; tt_est_le_bruto(); if (sscanf(tt_est("lista_caixa"), "%d %d %d %d", &bx, &by, &bw, &bh) != 4) return 0;
        int cx = ox_() + bx + bw / 2, d = bh / 2 - 30; if (d < 40) d = 40;
        int sel = tt_est_int("lista_sel"); (void)sel;
        /* item abaixo do que se vê: arrasta para cima */
        tt_arrasta(cx, oy_() + by + bh / 2 + d / 2, cx, oy_() + by + bh / 2 - d / 2, 400); tt_quieto(1200);
    }
    return tem_zona(9510 + i);
}
static void roda_33(void) {
    char det[1200];
    /* C23: lista suspensa "Abrir o Menu em" */
    {   vai("tela"); vai("inicio"); char m0[64]; snprintf(m0, sizeof m0, "%s", conf_le(ch("menu_aba@"), "-"));
        int sm = !strcmp(em_uso(), "sobmedida");
        int z = ve(2050); if (z) toca(2050); tt_est_le(); int abriu = tt_est_int("lista_aberta") == 1, n = tt_est_int("lista_n"), r_alvos = 1;
        /* alvos ≥ 36 px */
        for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int id; double cx, cy, w, h;
            if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) == 5 && id >= 9510 && id < 9560 && (w < 36 || h < 36)) r_alvos = 0; }
        tt_png("lista-menu");
        const char *alvo = sm ? "cat:Jogos" : "favoritos"; int i = lista_item(alvo), esc = 0;
        if (i >= 0 && lista_ve(i)) { toca(9510 + i); aplica_se(); tt_est_le(); esc = !strcmp(conf_le(ch("menu_aba@"), "-"), alvo) && tt_est_int("lista_aberta") == 0; }
        /* abre e toca fora: fecha sem mudar */
        int fora = 0; char v1[64]; snprintf(v1, sizeof v1, "%s", conf_le(ch("menu_aba@"), "-"));
        if (ve(2050)) { toca(2050); tt_est_le(); int bx, by, bw, bh;
            if (tt_est_int("lista_aberta") && sscanf(tt_est("lista_caixa"), "%d %d %d %d", &bx, &by, &bw, &bh) == 4) {
                int fx = bx > 120 ? bx / 2 : bx + bw + (tt_est_int("W") - bx - bw) / 2, fy = by + bh / 2;
                tt_toque(ox_() + fx, oy_() + fy); tt_quieto(1500); tt_est_le();
                fora = tt_est_int("lista_aberta") == 0 && !strcmp(conf_le(ch("menu_aba@"), "-"), v1); } }
        /* rolagem dentro da lista (quando não cabe): arrastar não escolhe; o último item (Outros) é alcançável */
        int rolou = -1, ult = 0;
        if (ve(2050)) { toca(2050); tt_est_le(); int rm = tt_est_int("lista_rol_max"), r0 = tt_est_int("lista_rol");
            int k = lista_item("cat:Outros");
            if (rm > 0) { int bx, by, bw, bh; sscanf(tt_est("lista_caixa"), "%d %d %d %d", &bx, &by, &bw, &bh);
                int cx = ox_() + bx + bw / 2; tt_arrasta(cx, oy_() + by + bh * 3 / 4, cx, oy_() + by + bh / 4, 400); tt_quieto(1200); tt_est_le();
                rolou = tt_est_int("lista_rol") != r0 && tt_est_int("lista_aberta") == 1 && !strcmp(conf_le(ch("menu_aba@"), "-"), v1); }
            if (k >= 0 && lista_ve(k)) { toca(9510 + k); aplica_se(); ult = !strcmp(conf_le(ch("menu_aba@"), "-"), "cat:Outros"); } }
        if (strcmp(m0, "-")) conf_grava(ch("menu_aba@"), m0); else conf_apaga(ch("menu_aba@"));
        tt_est_le(); if (tt_est_int("lista_aberta")) toca(EST_LISTA_FORA);
        tt_passo("C23", "lista suspensa «Abrir o Menu em»: abre (alvos ≥ 36), escolher grava e fecha, tocar fora fecha sem mudar, rola sem escolher",
                 abriu && n >= 12 && r_alvos && esc && fora && rolou != 0 && ult,
                 "abriu=%d itens=%d alvos≥36=%d; %s → %s; fora fechou=%d; rolagem %s; Outros=%d", abriu, n, r_alvos, alvo, esc ? "gravou" : "FALHOU", fora,
                 rolou < 0 ? "(cabe inteira)" : rolou ? "ok" : "FALHOU", ult);
    }
    /* C24: arrastar chips: ordem e zona */
    {   barra_limpa(); vai("tela"); vai("inicio"); realce_de(2430, "barra"); tt_est_le();
        char c0[300]; snprintf(c0, sizeof c0, "%s", tt_est("barra_caixa")); int q0 = tt_est_int("arr_quadros");
        int ax, ay, tx, ty, ok1 = 0, ok2 = 0, w; char v1[4][300], v2[4][300]; det[0] = 0;
        /* 1) Hora → zona vazia do centro */
        if (bts("relogio", &ax, &ay, &w) && bts("vazio1", &tx, &ty, NULL)) { segura_arrasta_ficha(ax, ay, "relogio", NULL, 1); aplica_se(); barra_chaves(v1);
            ok1 = !strcmp(v1[1], "relogio") && !strstr(v1[0], "relogio"); }
        tt_png("arrasto-centro");
        char c1[300]; snprintf(c1, sizeof c1, "%s", tt_est("barra_caixa"));
        /* 2) Data → a última ficha (ponta direita) */
        tt_est_le_bruto(); char ult[24] = ""; { const char *bc = tt_est("barra_caixa"), *u = strrchr(bc, ','); snprintf(ult, sizeof ult, "%s", u ? u + 1 : bc); }
        const char *un = ult[0] == '-' ? ult + 1 : ult;
        int wu = 0; if (bts("data", &ax, &ay, &w) && bts(un, &tx, &ty, &wu)) { segura_arrasta_ficha(ax, ay, "data", un, 0); aplica_se(); barra_chaves(v2);
            size_t L = strlen(v2[2]); ok2 = L >= 4 && !strcmp(v2[2] + L - 4, "data") && !strstr(v2[0], "data"); }
        tt_est_le(); int q1 = tt_est_int("arr_quadros"); char c2[300]; snprintf(c2, sizeof c2, "%s", tt_est("barra_caixa"));
        tt_png("arrasto-direita");
        snprintf(det, sizeof det, "caixa «%s» → Hora ao centro: esq «%s» centro «%s» → Data à direita (após %s): esq «%s» dir «%s»; caixa final «%s»; %d quadros parciais",
                 c0, v1[0], v1[1], un, v2[0], v2[2], c2, q1 - q0);
        tt_passo("C24", "arrastar chips: Hora para a zona do centro e Data para a ponta direita (barra_esq/centro/dir gravadas, redesenho só da caixa)",
                 ok1 && ok2 && q1 - q0 >= 4, "%s", det);
        (void)c1;
    }
    /* C25: toque curto não arrasta; segurar sem mover e deslizar não mudam nada */
    {   barra_limpa(); vai("tela"); vai("inicio"); realce_de(2430, "barra"); tt_est_le();
        char k0[4][300], k1[4][300], k2[4][300], k3[4][300], k4[4][300]; barra_chaves(k0); int f0 = tt_est_int("arr_feitos"), ax, ay;
        char c0[300]; snprintf(c0, sizeof c0, "%s", tt_est("barra_caixa"));
        int tem = bts("data", &ax, &ay, NULL);
        if (tem) { tt_toque(ax, ay); tt_quieto(1500); } tt_est_le(); char c1[300]; snprintf(c1, sizeof c1, "%s", tt_est("barra_caixa")); aplica_se(); barra_chaves(k1);
        if (tem) { bts("data", &ax, &ay, NULL); tt_toque(ax, ay); tt_quieto(1500); } aplica_se(); barra_chaves(k2);
        if (tem) { bts("data", &ax, &ay, NULL); tt_segura(ax, ay, 650); tt_quieto(1500); } aplica_se(); barra_chaves(k3); tt_est_le(); int f1 = tt_est_int("arr_feitos");
        if (tem) { bts("data", &ax, &ay, NULL); tt_desliza(ax, ay, 70, 0, 160); tt_quieto(1500); } aplica_se(); barra_chaves(k4); tt_est_le(); int f2 = tt_est_int("arr_feitos");
        /* toque 1: a data some da barra (o chip continua no lugar, esmaecido); toque 2: volta igual */
        int sumiu = !strstr(k1[0], "data") && !strstr(k1[2], "data") && strstr(c1, "-data") != NULL;
        char a[300], b[300]; { int j = 0; for (const char *p = c0; *p; p++) if (*p != '-') a[j++] = *p; a[j] = 0; j = 0; for (const char *p = c1; *p; p++) if (*p != '-') b[j++] = *p; b[j] = 0; }
        int lugar = !strcmp(a, b);
        const char *cs = em_uso()[0] ? em_uso() : "completa";
        int voltou = !strcmp(k2[0], strcmp(k0[0], "(padrão)") ? k0[0] : est_barra_padrao(cs, 0)) && !strcmp(k2[2], strcmp(k0[2], "(padrão)") ? k0[2] : est_barra_padrao(cs, 2));
        int parado = !strcmp(k3[0], k2[0]) && !strcmp(k3[1], k2[1]) && !strcmp(k3[2], k2[2]) && f1 == f0;
        int desl = !strcmp(k4[0], k2[0]) && !strcmp(k4[1], k2[1]) && !strcmp(k4[2], k2[2]) && f2 == f0;
        tt_passo("C25", "toque curto liga/desliga sem arrastar (o chip guarda o lugar); segurar parado e deslizar não mudam nada",
                 tem && sumiu && lugar && voltou && parado && desl,
                 "toque: esq «%s» (caixa «%s», lugar igual=%d) → «%s»; segurar parado: «%s» (arrastos %d→%d); deslizar: «%s» (%d)", k1[0], c1, lugar, k2[0], k3[0], f0, f1, k4[0], f2);
        barra_limpa();
    }
    /* C26: arrastar ícone do dock */
    {   vai("tela"); vai("inicio"); realce_de(2432, "dock"); tt_est_le();
        char d0[400]; snprintf(d0, sizeof d0, "%s", tt_est("dock_caixa")); int n = tt_est_int("dock_nvis"); char kd0[400]; snprintf(kd0, sizeof kd0, "%s", conf_le(ch("dock@"), "-"));
        char it[24][64]; int ni = 0; { char t[400]; snprintf(t, sizeof t, "%s", d0); for (char *s = NULL, *p = strtok_r(t, ",", &s); p && ni < 24; p = strtok_r(NULL, ",", &s)) snprintf(it[ni++], 64, "%s", p); }
        char esp[400] = ""; if (ni >= 3) { snprintf(esp, sizeof esp, "%s,%s,%s", it[1], it[2], it[0]); for (int i = 3; i < ni; i++) { size_t k = strlen(esp); snprintf(esp + k, sizeof esp - k, ",%s", it[i]); } }
        int x0, y0, x2, y2, ok = 0; char d1[400] = "";
        if (n >= 3 && ve(2450) && tt_zona(2450, &x0, &y0) && tt_zona(2452, &x2, &y2)) { segura_arrasta(x0, y0, x2, y2, 650, 600); aplica_se();
            snprintf(d1, sizeof d1, "%s", conf_le(ch("dock@"), "-")); ok = !strcmp(d1, esp); }
        tt_png("arrasto-dock");
        if (strcmp(kd0, "-")) conf_grava(ch("dock@"), kd0); else conf_apaga(ch("dock@"));
        tt_passo("C26", "arrastar o 1º ícone do dock até o 3º: dock= grava a ordem nova", ok, "%d ícones; «%s» → «%s» (esperado «%s»)", n, d0, d1, esp);
    }
}
/* ---- C27–C30 (26/12, «menu lento, toques fantasmas»): fluidez medida no próprio app ----
 * q/s = quadros (desenhos/arr_quadros do estado) ÷ duração do gesto; X e app em tiques (/proc); "atraso" = do último
 * movimento/soltar até o app ficar quieto (estado e CPU parados 0,4 s); pf_ e lat_ = medição do app (Configurações 3.4+). */
/* ---- C31–C34 (26/12, pedido do Alan): rascunho da Tela inicial — nada grava nem avisa a casca até Aplicar ---- */
static char *conf_agora(void) { return tt_le_arq(est_conf_arq()); }
static int conf_igual(const char *a) { char *b = conf_agora(); int r = (!a && !b) || (a && b && !strcmp(a, b)); free(b); return r; }
static void roda_rascunho(void) {
    vai("tela"); vai("inicio"); desfaz_se(); barra_limpa(); tt_quieto(800);
    /* C31: tocar um chip e arrastar o dock: só o rascunho muda (conf igual, nenhum aviso à casca); barra Aplicar/Desfazer ≥ 44 px */
    {   realce_de(2430, "barra"); tt_est_le(); char *c0 = conf_agora(); int av0 = tt_est_int("rs_avisos"), ax, ay, ok_chip = 0, ok_dock = 0, alvos = 0;
        char b0[300]; snprintf(b0, sizeof b0, "%s", tt_est("barra_caixa"));
        if (bts("data", &ax, &ay, NULL)) { tt_toque(ax, ay); tt_quieto(1500); tt_est_le(); ok_chip = strcmp(tt_est("barra_caixa"), b0) != 0; }
        int x0, y0, x2, y2; char d0[400]; tt_est_le(); snprintf(d0, sizeof d0, "%s", tt_est("dock_caixa"));
        if (ve(2450) && tt_zona(2450, &x0, &y0) && tt_zona(2452, &x2, &y2)) { segura_arrasta(x0, y0, x2, y2, 650, 600); tt_est_le(); ok_dock = strcmp(tt_est("dock_caixa"), d0) != 0; }
        tt_est_le(); int rn = tt_est_int("rascunho_n"), barra = tt_est_int("rs_barra"), av1 = tt_est_int("rs_avisos");
        for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int id; double cx, cy, w, h;
            if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) == 5 && (id == 2495 || id == 2496) && w >= 44 && h >= 44) alvos++; }
        int igual = conf_igual(c0); tt_png("rascunho-barra");
        tt_passo("C31", "chip e dock mexem só no rascunho: estacao.conf igual, 0 aviso à casca, barra Desfazer/Aplicar (≥ 44 px)", ok_chip && ok_dock && igual && rn >= 2 && barra && av1 == av0 && alvos == 2,
                 "chip mudou=%d dock mudou=%d; conf igual=%d; rascunho %d chaves «%s»; barra=%d alvos≥44=%d; avisos %d→%d", ok_chip, ok_dock, igual, rn, tt_est("rascunho"), barra, alvos, av0, av1);
        /* C32: Desfazer volta tudo */
        int x, y, okd = 0; if (tt_zona(2496, &x, &y)) { tt_toque(x, y); tt_quieto(1500); tt_est_le();
            okd = tt_est_int("rascunho_n") == 0 && !strcmp(tt_est("barra_caixa"), b0) && !strcmp(tt_est("dock_caixa"), d0) && conf_igual(c0) && tt_est_int("rs_barra") == 0; }
        tt_passo("C32", "Desfazer: barra e dock voltam ao gravado, a barra do rascunho some, conf igual", okd, "barra «%s» dock «%s» rascunho=%d", tt_est("barra_caixa"), tt_est("dock_caixa"), tt_est_int("rascunho_n"));
        free(c0);
    }
    /* C33: Aplicar grava tudo numa vez e avisa a casca 1 vez */
    {   tt_est_le(); int av0 = tt_est_int("rs_avisos"), ap0 = tt_est_int("rs_aplicados"), ax, ay; char kd0[400]; snprintf(kd0, sizeof kd0, "%s", conf_le(ch("dock@"), "-"));
        char k0[4][300], k1[4][300]; barra_chaves(k0); char esp_dock[400]; tt_est_le(); snprintf(esp_dock, sizeof esp_dock, "%s", tt_est("dock_caixa"));
        realce_de(2430, "barra"); tt_est_le();
        if (bts("data", &ax, &ay, NULL)) { tt_toque(ax, ay); tt_quieto(1500); }
        if (bts("relogio", &ax, &ay, NULL)) { tt_toque(ax, ay); tt_quieto(1500); }
        int x0, y0, x2, y2; if (ve(2450) && tt_zona(2450, &x0, &y0) && tt_zona(2452, &x2, &y2)) segura_arrasta(x0, y0, x2, y2, 650, 600);
        tt_est_le(); snprintf(esp_dock, sizeof esp_dock, "%s", tt_est("dock_caixa")); char bc[300]; snprintf(bc, sizeof bc, "%s", tt_est("barra_caixa")); int rn = tt_est_int("rascunho_n");
        barra_chaves(k1); int antes_igual = !strcmp(k0[0], k1[0]) && !strcmp(k0[1], k1[1]) && !strcmp(k0[2], k1[2]);
        aplica_se(); tt_est_le(); barra_chaves(k1); const char *kd1 = conf_le(ch("dock@"), "-");
        int av1 = tt_est_int("rs_avisos"), ap1 = tt_est_int("rs_aplicados");
        int gravou = !strstr(k1[0], "data") && !strstr(k1[0], "relogio") && !strstr(k1[1], "relogio") && !strcmp(kd1, esp_dock);
        tt_passo("C33", "Aplicar: grava barra e dock juntos (antes de Aplicar o conf não muda) e avisa a casca 1 vez", antes_igual && rn >= 2 && gravou && av1 - av0 == 1 && ap1 - ap0 == 1 && tt_est_int("rascunho_n") == 0,
                 "rascunho %d; antes de Aplicar igual=%d; esq «%s» centro «%s»; dock «%s» (esperado «%s»); avisos +%d, aplicados +%d", rn, antes_igual, k1[0], k1[1], kd1, esp_dock, av1 - av0, ap1 - ap0);
        barra_limpa(); if (strcmp(kd0, "-")) conf_grava(ch("dock@"), kd0); else conf_apaga(ch("dock@")); tt_quieto(800);
    }
    /* C34: sair com pendência pergunta: Descartar (vai, conf igual), Aplicar (vai e grava), fora da pergunta fica; fechar (Esc) pergunta */
    {   vai("inicio"); realce_de(2430, "barra"); tt_est_le(); char *c0 = conf_agora(); int ax, ay, zs = sz("som"), x, y; int p1 = 0, fica = 0, desc = 0, apl = 0, esc = 0, saiu = 0;
        if (bts("data", &ax, &ay, NULL)) { tt_toque(ax, ay); tt_quieto(1500); }
        tt_est_le(); if (tt_zona(zs, &x, &y)) { tt_toque(x, y); tt_quieto(1500); tt_est_le(); p1 = tt_est_int("rs_perg") == 1 && !strcmp(tt_est("sec_id"), "inicio"); }
        tt_png("rascunho-pergunta");
        tt_toque(ox_() + 8, oy_() + 8); tt_quieto(1200); tt_est_le(); fica = tt_est_int("rs_perg") == 0 && !strcmp(tt_est("sec_id"), "inicio") && tt_est_int("rascunho_n") > 0;
        if (tt_zona(zs, &x, &y)) { tt_toque(x, y); tt_quieto(1200); } tt_est_le();
        if (tt_zona(2491, &x, &y)) { tt_toque(x, y); tt_quieto(1500); tt_est_le(); desc = !strcmp(tt_est("sec_id"), "som") && tt_est_int("rascunho_n") == 0 && conf_igual(c0); }
        vai("inicio"); realce_de(2430, "barra"); int av0 = tt_est_int("rs_avisos");
        if (bts("data", &ax, &ay, NULL)) { tt_toque(ax, ay); tt_quieto(1500); }
        tt_est_le(); if (tt_zona(zs, &x, &y)) { tt_toque(x, y); tt_quieto(1200); } tt_est_le();
        if (tt_zona(2490, &x, &y)) { tt_toque(x, y); tt_quieto(1500); tt_est_le(); apl = !strcmp(tt_est("sec_id"), "som") && tt_est_int("rascunho_n") == 0 && !conf_igual(c0) && tt_est_int("rs_avisos") - av0 == 1; }
        barra_limpa(); tt_quieto(800);
        vai("inicio"); realce_de(2430, "barra"); if (bts("data", &ax, &ay, NULL)) { tt_toque(ax, ay); tt_quieto(1500); }
        tt_tecla_ks(XK_Escape, 0); tt_quieto(1500); tt_est_le(); esc = tt_est_int("rs_perg") == 1 && tt_vivo(app);
        if (tt_zona(2491, &x, &y)) { tt_toque(x, y); for (int k = 0; k < 30 && tt_vivo(app); k++) tt_ms(100); saiu = !tt_vivo(app); }
        int igual = conf_igual(c0);
        tt_passo("C34", "sair com pendência pergunta: fora fica, Descartar vai sem gravar, Aplicar vai e grava (1 aviso), Esc pergunta e Descartar fecha",
                 p1 && fica && desc && apl && esc && saiu && igual, "pergunta=%d fora fica=%d descartar=%d aplicar=%d esc pergunta=%d fechou=%d conf final igual=%d", p1, fica, desc, apl, esc, saiu, igual);
        free(c0); if (!tt_vivo(app)) { waitpid(app, NULL, WNOHANG); app = lanca(NULL); }
    }
}
static int so(const char *id);
static pid_t pid_x(void) {
    DIR *dd = opendir("/proc"); struct dirent *de; pid_t r = 0; if (!dd) return 0;
    while ((de = readdir(dd))) { int p = atoi(de->d_name); if (p <= 0) continue; char f[64], c[32] = ""; snprintf(f, sizeof f, "/proc/%d/comm", p);
        FILE *g = fopen(f, "r"); if (g) { if (fgets(c, sizeof c, g)) c[strcspn(c, "\n")] = 0; fclose(g); } if (!strcmp(c, "Xorg") || !strcmp(c, "X")) { r = p; break; } }
    closedir(dd); return r;
}
typedef struct { double t; long x, a; int q, aq, pfn; double pc, pxs; } Amostra;
static void amostra(Amostra *m, pid_t px) { tt_est_le_bruto(); m->t = tt_agora(); m->x = px ? tt_cpu_ticks(px) : 0; m->a = tt_cpu_ticks(app); m->q = tt_est_int("desenhos") + tt_est_int("rol_quadros"); m->aq = tt_est_int("arr_quadros"); m->pfn = tt_est_int("pf_n"); m->pc = atof(tt_est("pf_cli_soma")); m->pxs = atof(tt_est("pf_x_soma")); }
static double atraso_ms(double t_fim) { tt_quieto(6000); return (tt_agora() - 0.4 - t_fim) * 1000; }
static double FL_QS_ROL = -1, FL_QS_ARR = -1, FL_LAT = -1;
/* espera o estado mudar sem roubar CPU do app (A13 tem 1 núcleo): só stat() a cada 4 ms; lê o arquivo quando ele muda.
   Devolve ms até `k` ficar diferente de v0 (diferente=1) ou igual a v0 (diferente=0); -1 = não aconteceu em max_s */
static double espera_estado(const char *k, const char *v0, int diferente, double max_s) {
    double t0 = tt_agora(); struct stat st; long long a0 = -1;
    while (tt_agora() - t0 < max_s) {
        long long a = stat(tt_estado, &st) == 0 ? (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec : 0;
        if (a != a0) { a0 = a; tt_est_le_bruto(); int ig = !strcmp(tt_est(k), v0); if (diferente ? !ig : ig) return (tt_agora() - t0) * 1000; }
        tt_ms(4);
    }
    return -1;
}
/* rolagem de `voltas` meias-idas de 1,2 s no conteúdo da seção atual; devolve q/s e preenche det */
static double mede_rolagem(pid_t px, int voltas, double *atr_o, char *det, size_t nd) {
    tt_est_le(); int ox = ox_(), oy = oy_(), W = tt_est_int("W"), H = tt_est_int("H"), esq = W < 600 ? 70 : 200;
    Amostra a, b; int x = ox + esq + (W - esq) / 2, y0 = oy + H - 60, y1 = oy + 70; if (y0 - y1 > 320) y1 = y0 - 320;
    tt_baixa(x, y0); tt_ms(60); amostra(&a, px);
    for (int v = 0; v < voltas; v++) for (int i = 1; i <= 60; i++) { int yy = v % 2 ? y1 + (y0 - y1) * i / 60 : y0 - (y0 - y1) * i / 60; tt_move(x, yy); tt_ms(20); }
    double tmov = tt_agora(); int rl = -1; double tult = tmov;
    for (double t0 = tt_agora(); tt_agora() - t0 < 3; ) { tt_est_le_bruto(); int r = tt_est_int("rol"); if (r != rl) { rl = r; tult = tt_agora(); } else if (tt_agora() - tult > 0.3) break; tt_ms(10); }
    double atr = (tult - tmov) * 1000;   /* até a tela parar (último quadro com a rolagem nova) */
    tt_sobe(); tt_quieto(3000); amostra(&b, px);
    double dur = tmov - a.t, qs = (b.q - a.q) / (dur + (atr > 0 ? atr : 0) / 1000); if (atr_o) *atr_o = atr;
    tt_est_le_bruto();
    snprintf(det, nd, "%d quadros em %.1f s (+%.0f ms de atraso no fim) = %.1f q/s; X %ld tiques (%.0f ms/quadro), app %ld; pf: cliente %.1f ms/quadro (máx %.1f), X %.1f ms (máx %.1f); lat ev méd %.0f máx %d ms; movimentos %d (+%d juntados)",
             b.q - a.q, dur, atr, qs, b.x - a.x, b.q > a.q ? (b.x - a.x) * 10.0 / (b.q - a.q) : 0, b.a - a.a,
             b.pfn > a.pfn ? (b.pc - a.pc) / (b.pfn - a.pfn) : 0, atof(tt_est("pf_cli_max")), b.pfn > a.pfn ? (b.pxs - a.pxs) / (b.pfn - a.pfn) : 0, atof(tt_est("pf_x_max")), atof(tt_est("lat_med")), tt_est_int("lat_max"), tt_est_int("mov_n"), tt_est_int("mov_junt"));
    return qs;
}
static void rola_topo(void) {
    for (int k = 0; k < 12; k++) { tt_est_le(); if (tt_est_int("rol") <= 0) break; int W = tt_est_int("W"), H = tt_est_int("H"), esq = W < 600 ? 70 : 200, cx = ox_() + esq + (W - esq) / 2;
        tt_arrasta(cx, oy_() + 80, cx, oy_() + H - 60, 400); tt_quieto(1200); }
}
static void roda_fluido(void) {
    pid_t px = pid_x(); char det[900];
    vai("tela"); vai("inicio"); tt_quieto(1500); tt_est_le();
    int ox = ox_(), oy = oy_(), W = tt_est_int("W"), H = tt_est_int("H"), esq = W < 600 ? 70 : 200;
    /* C27: rolagem — 3 idas e voltas de 1,2 s (passos de 20 ms) no conteúdo da Tela inicial; C27b: as outras seções (1 ida e volta) */
    if (so("C27")) {   double atr; double qs = mede_rolagem(px, 6, &atr, det, sizeof det); FL_QS_ROL = qs;
        tt_passo("C27", "rolagem da Tela inicial: ≥ 20 q/s e atraso no fim < 150 ms", qs >= 20 && atr < 150, "%s", det);
        rola_topo();
        char tudo[1600] = ""; int ruins = 0, nmed = 0;
        for (int k = 0; k < NSECS; k++) { if (!strcmp(SECS[k], "inicio")) continue; if (!vai(SECS[k])) continue; tt_quieto(1500); tt_est_le();
            if (tt_est_int("rol_max") < 200) continue;   /* rola pouco: os quadros só saem enquanto a rolagem muda */
            char dd[900]; double q = mede_rolagem(px, 2, &atr, dd, sizeof dd); nmed++; if (q < 20) ruins++;
            double xmq = 0; { const char *p = strstr(dd, "tiques ("); if (p) xmq = atof(p + 8); }
            size_t L = strlen(tudo); double cq = 0; { const char *p = strstr(dd, "cliente "); if (p) cq = atof(p + 8); }
            snprintf(tudo + L, sizeof tudo - L, "%s%s %.1f q/s (X %.0f ms/q, cli %.1f ms/q, +%.0f ms)", L ? "; " : "", SECS[k], q, xmq, cq, atr);
            rola_topo(); }
        tt_passo("C27b", "rolagem nas outras seções: ≥ 20 q/s", nmed > 0 && ruins == 0, "%d seções, %d abaixo: %s", nmed, ruins, tudo);
        vai("inicio"); tt_quieto(1500); tt_est_le();
    }
    /* C28: arrasto de chip — segura o Wi-Fi e leva de um lado para o outro (1,2 s × 3) e solta onde estava */
    if (so("C28")) {   barra_limpa(); realce_de(2430, "barra"); tt_est_le(); int ax, ay, w; Amostra a, b; char c0[300]; snprintf(c0, sizeof c0, "%s", tt_est("barra_caixa"));
        const char *ch_ = bts("wifi", &ax, &ay, &w) ? "wifi" : bts("relogio", &ax, &ay, &w) ? "relogio" : NULL;
        if (!ch_) tt_pula("C28", "arrasto de chip", "sem chip do Wi-Fi/Hora");
        else {
            tt_baixa(ax, ay); tt_ms(650); amostra(&a, px); int dx = W < 600 ? 150 : 260; double tmov;
            for (int v = 0; v < 6; v++) for (int i = 1; i <= 60; i++) { int xx = v % 2 ? ax - dx + dx * i / 60 : ax - dx * i / 60; tt_move(xx, ay + (i % 3)); tt_ms(20); }
            tmov = tt_agora(); tt_ms(200); tt_move(ax, ay); tt_ms(300); amostra(&b, px); tt_sobe(); double atr = atraso_ms(tmov + 0.5);
            double dur = b.t - a.t, qs = (b.aq - a.aq) / dur; FL_QS_ARR = qs; tt_est_le_bruto();
            snprintf(det, sizeof det, "chip %s: %d quadros parciais em %.1f s = %.1f q/s (+%.0f ms ao soltar); X %ld tiques (%.0f ms/quadro), app %ld; pf: cliente %.1f ms/quadro, X %.1f ms; lat ev máx %d ms; caixa «%s» → «%s»",
                     ch_, b.aq - a.aq, dur, qs, atr, b.x - a.x, b.aq > a.aq ? (b.x - a.x) * 10.0 / (b.aq - a.aq) : 0, b.a - a.a, b.pfn > a.pfn ? (b.pc - a.pc) / (b.pfn - a.pfn) : 0, b.pfn > a.pfn ? (b.pxs - a.pxs) / (b.pfn - a.pfn) : 0, tt_est_int("lat_max"), c0, tt_est("barra_caixa"));
            tt_passo("C28", "arrasto de chip: ≥ 20 q/s", qs >= 20, "%s", det);
        }
        desfaz_se(); barra_limpa();
    }
    /* C29: latência — do soltar até o estado mostrar o efeito (chip liga/desliga; seção pela lateral) */
    if (so("C29")) {   realce_de(2430, "barra"); tt_est_le(); int ax, ay; double l1 = -1, l2 = -1, l3 = -1;
        if (bts("data", &ax, &ay, NULL)) {
            for (int k = 0; k < 2; k++) { char c0[300]; tt_est_le_bruto(); snprintf(c0, sizeof c0, "%s", tt_est("barra_caixa"));
                bts("data", &ax, &ay, NULL); tt_baixa(ax, ay); tt_ms(80); tt_sobe(); double l = espera_estado("barra_caixa", c0, 1, 3);
                if (k == 0) l1 = l; else l2 = l; tt_quieto(1500); tt_est_le_bruto(); tt_anota("      C29 chip %d: soltar %s ms (toque() %s, quadro %s em %s passes, estouros %s, subida %s)\n", k, tt_est("ult_soltar_ms"), tt_est("ult_toque_ms"), tt_est("ult_quadro_cli"), tt_est("ult_quadro_passes"), tt_est("g_estourou"), tt_est("subida_ult")); }
        }
        desfaz_se(); int zs = sz("som"); if (zs) { int x, y; tt_est_le(); if (tt_zona(zs, &x, &y)) { tt_baixa(x, y); tt_ms(80); tt_sobe(); l3 = espera_estado("sec_id", "som", 0, 3); tt_quieto(1500); } }
        vai("inicio"); FL_LAT = l1 > l2 ? l1 : l2; if (l3 > FL_LAT) FL_LAT = l3;
        tt_est_le_bruto();
        tt_passo("C29", "resposta ao toque < 100 ms (chip liga, chip desliga, trocar de seção)", l1 >= 0 && l2 >= 0 && l3 >= 0 && FL_LAT < 100,
                 "chip: %.0f e %.0f ms; seção Som: %.0f ms (no app, o último soltar: idade %s ms, tratamento %s ms; aperto %s ms; subida da imagem: média %s ms, última %s ms; toque() %s ms, último quadro %s ms)", l1, l2, l3, tt_est("ult_soltar_idade"), tt_est("ult_soltar_ms"), tt_est("ult_aperto_ms"), tt_est("subida_med"), tt_est("subida_ult"), tt_est("ult_toque_ms"), tt_est("ult_quadro_cli"));
        desfaz_se(); barra_limpa();
    }
    /* C30: rajadas — (a) 6 toques rápidos em 6 chips diferentes (90 ms entre eles): cada um muda 1× e nenhum outro;
       (b) rolagem rápida e toque 60 ms depois sobre um chip (emenda): nada muda; (c) 4 toques rápidos no mesmo chip = volta igual */
    if (so("C30")) {   barra_limpa(); realce_de(2430, "barra"); tt_quieto(800); tt_est_le();
        const char *ids[] = {"relogio", "data", "wifi", "bateria", "volume", "avisos", "temperatura", "menu", "teclado"}; int xs[9], ys[9], n = 0; const char *us[9];
        for (int i = 0; i < 9 && n < 6; i++) { int x, y; if (bts(ids[i], &x, &y, NULL)) { xs[n] = x; ys[n] = y; us[n] = ids[i]; n++; } }
        char c0[300], c1[300]; snprintf(c0, sizeof c0, "%s", tt_est("barra_caixa")); int ta0 = tt_est_int("toques_n");
        for (int i = 0; i < n; i++) { tt_baixa(xs[i], ys[i]); tt_ms(50); tt_sobe(); tt_ms(90); }
        tt_quieto(3000); tt_est_le(); snprintf(c1, sizeof c1, "%s", tt_est("barra_caixa"));
        /* esperado: cada ficha tocada troca de sinal, as outras iguais */
        int okA = 1; char espe[300] = ""; { char t[300]; snprintf(t, sizeof t, "%s", c0); for (char *sv = NULL, *p = strtok_r(t, ",", &sv); p; p = strtok_r(NULL, ",", &sv)) {
            const char *nm = p[0] == '-' ? p + 1 : p; int toc = 0; for (int i = 0; i < n; i++) if (!strcmp(us[i], nm)) toc = 1;
            size_t k = strlen(espe); snprintf(espe + k, sizeof espe - k, "%s%s%s", k ? "," : "", toc ? (p[0] == '-' ? "" : "-") : (p[0] == '-' ? "-" : ""), nm); } }
        okA = !strcmp(espe, c1);
        int ta1 = tt_est_int("toques_n"), velhos = tt_est_int("toques_velhos");
        desfaz_se(); barra_limpa(); tt_quieto(1500); realce_de(2430, "barra"); tt_quieto(800); tt_est_le();
        /* (b) */
        int x, y, okB = 0; char b0[300], b1[300]; snprintf(b0, sizeof b0, "%s", tt_est("barra_caixa"));
        if (bts("data", &x, &y, NULL)) { int cx = ox + esq + (W - esq) / 2; tt_baixa(cx, oy + H - 80); for (int i = 1; i <= 10; i++) { tt_move(cx, oy + H - 80 - 12 * i); tt_ms(15); } tt_sobe();
            tt_ms(60); tt_est_le_bruto(); bts("data", &x, &y, NULL); tt_baixa(x, y); tt_ms(50); tt_sobe(); tt_quieto(3000); tt_est_le();
            snprintf(b1, sizeof b1, "%s", tt_est("barra_caixa")); char a_[300], b_[300]; int j = 0; for (const char *p = b0; *p; p++) a_[j++] = *p; a_[j] = 0; j = 0; for (const char *p = b1; *p; p++) b_[j++] = *p; b_[j] = 0;
            okB = !strcmp(a_, b_); }
        /* (c) */
        for (int k = 0; k < 10; k++) { tt_est_le(); if (tt_est_int("rol") <= 0) break; int cx = ox + esq + (W - esq) / 2; tt_arrasta(cx, oy + 80, cx, oy + H - 60, 400); tt_quieto(1200); }
        realce_de(2430, "barra"); tt_quieto(800); tt_est_le(); char d0[300], d1[300]; snprintf(d0, sizeof d0, "%s", tt_est("barra_caixa")); int okC = 0, tc0 = tt_est_int("toques_n");
        if (bts("data", &x, &y, NULL)) { for (int i = 0; i < 4; i++) { tt_baixa(x, y); tt_ms(50); tt_sobe(); tt_ms(110); } tt_quieto(3000); tt_est_le(); snprintf(d1, sizeof d1, "%s", tt_est("barra_caixa")); okC = !strcmp(d0, d1); }
        int tc1 = tt_est_int("toques_n"); desfaz_se();
        tt_passo("C30", "rajadas: 6 chips seguidos (cada um 1×, nenhum outro), toque logo após rolar (nada), 4× o mesmo chip (volta igual)", okA && okB && okC,
                 "(a) %d toques, %d ações, %d velhos: «%s» → «%s» (esperado «%s»); (b) «%s» → «%s»; (c) %d ações: «%s» → «%s»",
                 n, ta1 - ta0, velhos, c0, c1, espe, b0, okB ? "igual" : b1, tc1 - tc0, d0, d1);
        barra_limpa();
    }
}
/* CONF_TESTE_SO="C3 C5": só esses blocos de roda() (sondas curtas no tablet, 25/12); sem a variável, todos */
static int so(const char *id) { const char *e = getenv("CONF_TESTE_SO"); if (!e || !*e) return 1; size_t n = strlen(id);
    for (const char *p = strstr(e, id); p; p = strstr(p + 1, id)) if ((p == e || p[-1] == ' ' || p[-1] == ',') && (!p[n] || p[n] == ' ' || p[n] == ',')) return 1; return 0; }
static void roda(void) {
    char det[1600]; int ok;
    Window ja[4]; if (tt_janelas_classe("configuracoes", ja, 4)) { tt_anota("ERRO: as Configurações já estão abertas; feche antes do teste.\n"); return; }
    app = lanca(NULL);
    tt_passo("C0", "abre (versão 3.2, estado publicado)", !strcmp(tt_est("versao"), "3.0") && !strcmp(tt_est("versao_32"), "3.2"), "versao=%s/%s sec=%s", tt_est("versao"), tt_est("versao_32"), tt_est("sec_id"));
    /* C1 / C1L */
    if (so("C1")) {   int abriu = 0, ruins = 0, nlf = 0; double pior = 999; det[0] = 0; char lat[300] = "";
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
    if (so("C2")) {   int n = 0, bons = 0; det[0] = 0;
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
    if (so("C3")) {   int n = 0, bons = 0; det[0] = 0;
        for (size_t i = 0; i < sizeof AJ / sizeof AJ[0]; i++) {
            if (!vai(AJ[i].sec)) continue;
            char K[80]; snprintf(K, sizeof K, "%s", ch(AJ[i].chave));
            if (!ve(AJ[i].ida)) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s:sem zona %d", K, AJ[i].ida); n++; continue; }
            char v0[64]; snprintf(v0, sizeof v0, "%s", conf_le(K, AJ[i].pad));
            toca_ap(AJ[i].ida); char v1[64]; snprintf(v1, sizeof v1, "%s", conf_le(K, AJ[i].pad));
            ve(AJ[i].volta); toca_ap(AJ[i].volta); char v2[64]; snprintf(v2, sizeof v2, "%s", conf_le(K, AJ[i].pad));
            int certo = strcmp(v0, v1) && !strcmp(v0, v2); n++; bons += certo;
            if (!certo) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s %s→%s→%s", K, v0, v1, v2); }
            if (strcmp(conf_le(K, AJ[i].pad), v0)) conf_grava(K, v0);
        }
        tt_passo("C3", "cada ajuste movido grava a mesma chave de antes (e volta)", n > 0 && bons == n, "%d/%d%s", bons, n, det);
    }
    /* C5 (3.2): sem seletor; grava na interface em uso */
    if (so("C5")) {   vai("aparencia"); tt_est_le(); char eu[24]; snprintf(eu, sizeof eu, "%s", tt_est("em_uso")); int sem_sel = !tem_zona(196) && !tem_zona(197);
        int aj_ok = !strcmp(tt_est("ajustando"), strcmp(eu, "retro") ? eu : "padrao");
        const char *outra = strcmp(eu, "classica") ? "classica" : "completa";
        char t0[16]; snprintf(t0, sizeof t0, "%s", conf_le(ch("tema@"), conf_le("tema", "claro")));
        char tc0[16]; snprintf(tc0, sizeof tc0, "%s", conf_le_itf_de("tema", outra, "claro"));   /* 25/12: a outra não muda (antes: "≠ do novo", falhava com a Completa já escura) */
        ve(14); toca(14); char t1[16]; snprintf(t1, sizeof t1, "%s", conf_le(ch("tema@"), "-"));
        char tc[16]; snprintf(tc, sizeof tc, "%s", conf_le_itf_de("tema", outra, "claro"));
        int ok5 = sem_sel && aj_ok && strcmp(t1, "-") && strcmp(t1, t0) && (!strcmp(eu, "retro") || !strcmp(tc, tc0));
        tt_png("aparencia-em-uso");
        ve(14); toca(14); if (strcmp(eu, "retro")) conf_apaga(ch("tema@"));
        tt_passo("C5", "sem o seletor «Ajustando»: o modo escuro grava na interface em uso; a outra não vê", ok5,
                 "em uso %s, ajustando=%s, sem seletor=%d; %s %s→%s; %s vê %s→%s", eu, tt_est("ajustando"), sem_sel, ch("tema@"), t0, t1, outra, tc0, tc);
    }
    /* C6 (3.2): Usar estes ajustes também em… (zona 198) */
    if (so("C6")) {   vai("aparencia"); tt_est_le(); char eu[24]; snprintf(eu, sizeof eu, "%s", tt_est("em_uso"));
        static const char *IT[3] = {"classica", "completa", "sobmedida"}; int ie = 1; for (int q = 0; q < 3; q++) if (!strcmp(eu, IT[q])) ie = q;
        int idst = ie == 2 ? 0 : 2, iout = 3 - ie - idst; char kd[40], ko[40], ks[40];
        snprintf(ks, sizeof ks, "fonte@%s", IT[ie]); snprintf(kd, sizeof kd, "fonte@%s", IT[idst]); snprintf(ko, sizeof ko, "fonte@%s", IT[iout]);
        conf_grava(ks, "120"); tt_ms(200); vai("tela"); vai("aparencia");
        char d0[16], o0[16]; snprintf(d0, sizeof d0, "%s", conf_le(kd, "-")); snprintf(o0, sizeof o0, "%s", conf_le(ko, "-"));
        ok = ve(198); toca(198); tt_est_le(); int abriu = tem_zona(1300 + idst) && !tem_zona(1300 + ie);
        toca(1300 + idst); toca(1310);
        char d1[16], o1[16], s1[16]; snprintf(d1, sizeof d1, "%s", conf_le(kd, "-")); snprintf(o1, sizeof o1, "%s", conf_le(ko, "-")); snprintf(s1, sizeof s1, "%s", conf_le(ks, "-"));
        tt_passo("C6", "Usar estes ajustes também em…: destino igual à origem, origem e a outra interface intactas", ok && abriu && !strcmp(d1, "120") && !strcmp(o1, o0) && !strcmp(s1, "120"),
                 "origem %s; abriu=%d %s %s→%s, %s %s→%s; aviso «%s»", IT[ie], abriu, kd, d0, d1, ko, o0, o1, tt_est("aviso"));
        const char *k3[] = {ks, kd}, *nl[] = {NULL, NULL}; conf_grava_n(2, k3, nl);
        if (strcmp(d0, "-")) conf_grava(kd, d0);
    }
    if (so("C17")) roda_32();
    if (so("C23")) roda_33();
    if (so("C31")) roda_rascunho();
    /* C7: Mais opções */
    if (so("C7")) {   vai("sistema"); int z0 = tem_zona(1090); ve(1090); toca(1090); tt_est_le(); int ab = tt_est_int("mais");
        vai("tela"); int fechou = !tt_est_int("mais");
        tt_passo("C7", "Mais opções ▾ abre e fecha sozinho ao trocar de seção", z0 && ab && fechou, "zona=%d aberto=%d fechou=%d", z0, ab, fechou);
    }
    /* C9: repouso */
    if (so("C9")) {   char d2[700] = ""; int ruins = 0, medidas = 0; long pior = 0;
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
    if (so("C22")) roda_usb();
    /* C8: linha de comando */
    if (so("C8")) {   static const struct { const char *arg, *sec, *anc; } LC[] = {{"energia#desligar", "energia", "desligar"}, {"toque#calibrar", "toque", "calibrar"},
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
    /* C12 (F3): âncoras novas da Tela inicial (na Completa); 3.2: + editar_cortina, dock_tam, replicar */
    if (so("C12")) {   static const char *AN[] = {"barra", "dock", "grade", "cortina", "menu", "editar_cortina", "dock_tam", "replicar"}; int bons = 0; det[0] = 0;
        for (int i = 0; i < 8; i++) {
            char a[40]; snprintf(a, sizeof a, "inicio#%s", AN[i]); app = lanca(a); char ak[48]; snprintf(ak, sizeof ak, "ancora_%s", AN[i]);
            int H = tt_est_int("H"), ay = tt_est_int(ak), certo = !strcmp(tt_est("sec_id"), "inicio") && tt_est(ak)[0] && ay >= -2 && ay <= H - 30;
            bons += certo; if (!certo) { size_t k = strlen(det); snprintf(det + k, sizeof det - k, " %s: sec=%s y=%d", AN[i], tt_est("sec_id"), ay); }
            if (i == 0) tt_png("inicio-barra");
            tt_encerra(app); app = 0; tt_ms(300);
        }
        tt_passo("C12", "Tela inicial: âncoras barra, dock, grade, cortina, menu, editar_cortina, dock_tam e replicar", bons == 8, "%d/8%s", bons, det);
    }
    /* C4: migração e conf corrompido (conf próprio pelo EST_CONF; nada do sistema) */
    if (so("C4")) {   char c1[300], c2[300], png[300], cmd[1400]; snprintf(c1, sizeof c1, "%s/migra.conf", tt_dir); snprintf(c2, sizeof c2, "%s/sobmedida.conf", tt_dir); snprintf(png, sizeof png, "%s/migra.png", tt_dir);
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
#define EK() (strcmp(tt_est("ajustando"), "padrao") ? ki : "estilo")   /* a chave da interface em uso */
#define CARTAO(id) do { char kz[40]; snprintf(kz, sizeof kz, "estilo_z_%s", id); tt_est_le_bruto(); int zz = tt_est_int(kz); if (zz) { ve(zz); toca(zz); } } while (0)
        /* sem o pacote */
        setenv("EST_TEMAS_DIR", vazio, 1); conf_apaga("estilo"); conf_apaga(ki); app = lanca("aparencia#estilo");
        int link = tt_est_buf && strstr(tt_est_buf, "=!loja --app temas") != NULL;
        char ests[80]; snprintf(ests, sizeof ests, "%s", tt_est("estilos")); char seq[120] = "";
        { static const char *SQ[3] = {"brisa", "retro", "auto"}; for (int i = 0; i < 3; i++) { CARTAO(SQ[i]); size_t k = strlen(seq); snprintf(seq + k, sizeof seq - k, "%s%s", i ? "→" : "", conf_le(EK(), "-")); } }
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
            CARTAO("anos90"); char e2[16]; snprintf(e2, sizeof e2, "%s", conf_le(EK(), "-"));
            vai("tela"); vai("aparencia"); tt_est_le_bruto(); char nm2[16]; snprintf(nm2, sizeof nm2, "%s", tt_est("estilo_nome"));
            tt_png("estilo-anos90");
            CARTAO("auto"); char e3[16]; snprintf(e3, sizeof e3, "%s", conf_le(EK(), "-"));
            tt_encerra(app); app = 0; tt_ms(300);
            ok_com = !strcmp(ests, "auto,brisa,anos90,retro") && !link2 && !strcmp(e2, "anos90") && !strcmp(nm2, "anos90") && !strcmp(e3, "auto");
            size_t k = strlen(det); snprintf(det + k, sizeof det - k, "; com (%s): estilos=%s link=%d +,+→%s (%s) −,−→%s", com, ests, link2, e2, nm2, e3);
        } else { size_t k = strlen(det); snprintf(det + k, sizeof det - k, "; com: anos90.tema não achado (só a parte sem o pacote)"); }
        unsetenv("EST_TEMAS_DIR");
        if (strcmp(e0, "-")) conf_grava("estilo", e0); else conf_apaga("estilo");
        if (strcmp(e0i, "-")) conf_grava(ki, e0i); else conf_apaga(ki);
#undef EK
#undef CARTAO
        tt_passo("C15", "estilos em cartões: sem o pacote Temas = «Mais na Loja ›» e anos90 cai no Brisa; com o pacote o cartão Anos 90 grava e volta",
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
        FILE *g = fopen("/tmp/config-teste.conf", "w");
        const char *fz = getenv("CONF_TESTE_FONTE");   /* 3.2: rodadas com a fonte 80/140 (tira fonte= e fonte@… da cópia) */
        if (g && real_antes && fz && *fz) { for (const char *l = real_antes; *l; ) { size_t n = strcspn(l, "\n"); if (strncmp(l, "fonte=", 6) && strncmp(l, "fonte@", 6)) fprintf(g, "%.*s\n", (int)n, l); l += n; if (*l) l++; }
            fprintf(g, "fonte=%s\n", fz); }
        else if (g && real_antes) fputs(real_antes, g);
        if (g) fclose(g);
        setenv("EST_CONF", "/tmp/config-teste.conf", 1);
        
    }
    if (!tt_inicia("config")) return 1;
    tema_carrega();   /* EST_ROTACAO (tela_rotacao): a faixa física de baixo do est_faixa_baixo segue a tela girada */
    snprintf(BIN, sizeof BIN, "%s", getenv("CONF_BIN") ? getenv("CONF_BIN") : "configuracoes");
    conf_antes = tt_le_arq(est_conf_arq()); conf_antes_n = conf_antes ? strlen(conf_antes) : 0;
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    if (getenv("CONF_TESTE_SO_FLUIDO")) { app = lanca(NULL); roda_fluido(); if (so("C31")) roda_rascunho(); tt_encerra(app); app = 0; }   /* 26/12: só C27–C34 */
    else if (getenv("CONF_TESTE_SO_33")) { app = lanca(NULL); roda_33(); roda_rascunho(); tt_encerra(app); app = 0; }   /* 3.3: só C23–C26 */
    else if (getenv("CONF_TESTE_SO_32")) { app = lanca(NULL); roda_32(); roda_33(); tt_encerra(app); app = 0; }   /* 3.2: só C17–C21 (rodadas de fonte 80/140) */
    else if (getenv("CONF_TESTE_SO_F5")) roda_f5(); else { roda(); if (so("C14")) roda_f5(); }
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
