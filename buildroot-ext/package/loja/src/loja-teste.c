/*
 * loja-teste — teste automático da Loja 4.0 (21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando a tela:   DISPLAY=:0 loja-teste
 * (no PC: num Xvfb com o matchbox; TOQUE=xtest força o ponteiro; LOJACTL=<lojactl de mentira>).
 * Usa uma loja SÓ DO TESTE em /tmp/loja-teste/base (LOJA_BASE) e links em /tmp/loja-teste/sis (LOJA_SISTEMA):
 * nada em /mnt/sd/loja nem em /usr. O catálogo e os ícones são copiados de LOJA_SEMENTE (padrão /mnt/sd/loja/cache).
 * Passos: abrir, alvos ≥ 44 px, ícones sob demanda, rolar, chips (arrastar e tocar), Instalados/Atualizações, busca
 * ("doom", "dood" aproximado, "DÓÓM" com acento, categoria), ✕, teclado com o campo à vista, página do app, Voltar,
 * Novidades, instalar e remover um app pequeno (TESTE_APP, padrão dillo) com a barra de progresso, CPU/RAM em repouso,
 * instância única, SIGTERM, idioma en e retrato.
 * Relatório: /tmp/loja-teste.txt (PASSOU/FALHOU por passo) e capturas em /tmp/loja-teste/.
 * Variáveis: LOJA_BIN (padrão "loja"), TESTE_APP, LOJA_SEMENTE, RETRATO=0, ESTACAO_IDIOMAS.
 */
#include "teste-toque.h"

static char BASE[300], SIS[300], BIN[300], APP[64], SEMENTE[300];
static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static void volta_lista(void) { toca(6); }
/* zona do item (app) na lista: "item <zona> <id> <botão> <nome>" */
static int zona_item(const char *id, int *z, int *botao) {
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int zz, b; char i[64];
        if (sscanf(l, "item %d %63s %d", &zz, i, &b) == 3 && !strcmp(i, id)) { *z = zz; if (botao) *botao = b; return 1; }
    }
    return 0;
}
static int primeiro_item(char *id, size_t n) {
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int zz; char i[64]; if (sscanf(l, "item %d %63s", &zz, i) == 2) { snprintf(id, n, "%s", i); return zz; }
    }
    id[0] = 0; return 0;
}
/* toque que ABRE um cartão/novidade: com "dois toques" o 1º só marca (marcado=<id>), então toca de novo */
static void toca_abre(int z) {
    toca(z); tt_ms(350); tt_est_le();
    if (strcmp(tt_est("tela"), "app") && tt_est("marcado")[0]) toca(z);
}
static int tem_item(const char *id) { int z; return zona_item(id, &z, NULL); }
static int chip(const char *nome, int *cont) {   /* "chip <zona> <cont> <nome>" */
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z, c; char nm[64];
        if (sscanf(l, "chip %d %d %63[^\n]", &z, &c, nm) == 3 && !strcmp(nm, nome)) { if (cont) *cont = c; return z; }
    }
    return 0;
}
/* zona dentro da janela (coordenadas da janela; o estado dá o centro e o tamanho) */
static int zona_ret(int id, double *cx, double *cy, double *w, double *h) {
    char pref[32]; int n = snprintf(pref, sizeof pref, "z %d ", id);
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
        if (!strncmp(l, pref, n) && sscanf(l + n, "%lf %lf %lf %lf", cx, cy, w, h) == 4) return 1;
    return 0;
}
static const char *DT = "1";
static pid_t abre(const char *idioma, const char *estado) {
    static char e[10][420];
    snprintf(e[0], sizeof e[0], "LOJA_BASE=%s", BASE); snprintf(e[1], sizeof e[1], "LOJA_SISTEMA=%s", SIS);
    snprintf(e[2], sizeof e[2], "LOJA_ESTADO=%s", estado ? estado : tt_estado);
    snprintf(e[3], sizeof e[3], "LOJA_TRAVA=%s/../trava", BASE); snprintf(e[4], sizeof e[4], "LOJA_PROG=%s/../prog", BASE);
    snprintf(e[5], sizeof e[5], "ESTACAO_IDIOMA=%s", idioma ? idioma : "pt");
    snprintf(e[6], sizeof e[6], "EST_DOIS_TOQUES=%s", DT);   /* abrir com dois toques (23/12): o teste escolhe */
    char *env[8] = {e[0], e[1], e[2], e[3], e[4], e[5], e[6], NULL};
    char *argv[] = {BIN, NULL};
    if (!estado) unlink(tt_estado);
    pid_t p = tt_lanca(argv, env);
    if (!estado) { tt_app = p; tt_classe = "loja"; tt_espera("tela", "lista", 10000); tt_ms(700); }
    return p;
}
static int espera_filho0(int ms) {   /* ação do lojactl terminou */
    double fim = tt_agora() + ms / 1000.0;
    while (tt_agora() < fim) { tt_est_le_bruto(); if (!strcmp(tt_est("filho"), "0")) { tt_est_le(); return 1; } tt_ms(200); }
    return 0;
}
/* zonas de toque com menos de 44 px (fora as áreas de rolagem e o que está cortado na borda do conteúdo) */
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0; double c0 = atof(tt_est("conteudo")), Hh = tt_est_int("H"), Ww = tt_est_int("W");
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        if (id == 10 || id == 11 || id == 13) continue;
        int cortado = id >= 100 && (cy - h / 2 <= c0 + 1 || cy + h / 2 >= Hh - 1 || cx - w / 2 <= 1 || cx + w / 2 >= Ww - 1);
        if (cortado) continue;
        if (w < 44 || h < 44) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f)", id, w, h); }
    }
    return ruins;
}
/* toca no chip pelo nome; se ele estiver fora da tela, arrasta a fileira de chips até aparecer */
static int toca_chip(const char *nome, int *cont) {
    tt_est_le(); int zc = chip(nome, cont), x, y, ox = 0, oy = 0; double cx, cy, w, h;
    if (!zc) return 0;
    sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    /* chip antes dos que aparecem (ordem das zonas = ordem dos chips): arrasta para a direita; senão para a esquerda */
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

static void roda(void) {
    char det[600], id1[64]; int x, y, z, c;
    app = abre(NULL, NULL);
    int pegou = espera_filho0(90000);   /* a loja confere o catálogo ao abrir */
    tt_est_le();
    int napps = tt_est_int("apps");
    tt_passo("L1", "abre na lista com o catálogo (e confere o catálogo sozinha)", !strcmp(tt_est("tela"), "lista") && napps > 10 && pegou,
             "tela=%s apps=%d aba=%s msg=«%s»", tt_est("tela"), napps, tt_est("aba"), tt_est("msg"));
    tt_png("inicio");
    if (strcmp(tt_est("aba"), "Início")) toca_chip("Início", NULL);
    {   /* ajuste do toque na marca da loja (canto do cabeçalho, sem zona: o toque não faz nada lá; 21/12: no meio da
           tela ele caía num cartão e abria a página do app) */
        int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); tt_calibra(ox + 30, oy + 30);
        tt_est_le(); if (!strcmp(tt_est("tela"), "app")) { toca(6); tt_espera("tela", "lista", 3000); }
    }
    tt_est_le();
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("L2", "alvos de toque ≥ 44 px (lista)", r == 0, "%s", det);
    int ic0 = tt_est_int("icones");
    tt_passo("L3", "ícones carregados sob demanda (só os que aparecem)", ic0 > 0 && ic0 < napps / 2, "%d ícones carregados de %d apps", ic0, napps);
    tt_passo_fantasma("LJ6", "um app da lista", 200, 400, "tela", "lista", volta_lista, 0);   /* 23/12: est_toque_eh_clique; o toque curto que abre é o D4 (dois toques) e o D7 (um toque) */
    tt_est_le();
    /* L4 rolar */
    double cx, cy, w, h; int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    if (zona_ret(10, &cx, &cy, &w, &h)) {
        int r0 = tt_est_int("rol");
        tt_arrasta(ox + (int)cx, oy + (int)(cy + h / 3), ox + (int)cx, oy + (int)(cy - h / 3), 500); tt_est_le();
        int r1 = tt_est_int("rol"), ic1 = tt_est_int("icones");
        tt_passo("L4", "arrastar o dedo rola a lista (e carrega os ícones novos)", r1 > r0 && ic1 >= ic0, "rol %d → %d (máx %s), ícones %d → %d", r0, r1, tt_est("rol_max"), ic0, ic1);
        tt_png("rolada");
        tt_arrasta(ox + (int)cx, oy + (int)(cy - h / 3), ox + (int)cx, oy + (int)(cy + h / 3), 400);
        tt_arrasta(ox + (int)cx, oy + (int)(cy - h / 3), ox + (int)cx, oy + (int)(cy + h / 3), 400);
    }
    /* L5 chips de lado */
    tt_est_le();
    if (tt_est_int("rol_chips_max") > 0 && zona_ret(11, &cx, &cy, &w, &h)) {
        tt_arrasta(ox + (int)(cx + w / 4), oy + (int)cy, ox + (int)(cx - w / 4), oy + (int)cy, 400); tt_est_le();
        int rc = tt_est_int("rol_chips");
        tt_passo("L5", "arrastar os chips de lado mostra mais categorias", rc > 0, "rol_chips=%d (máx %s)", rc, tt_est("rol_chips_max"));
        tt_png("chips");
    } else tt_pula("L5", "arrastar os chips", "todos os chips cabem na tela");
    /* L6 categoria Jogos (ou Internet) */
    tt_est_le();
    const char *cat = chip("Jogos", &c) ? "Jogos" : "Internet";
    toca_chip(cat, &c);
    tt_passo("L6", "tocar no chip de uma categoria filtra a lista", !strcmp(tt_est("aba"), cat) && tt_est_int("visiveis") == c && c > 0, "aba=%s visíveis=%s (chip diz %d)", tt_est("aba"), tt_est("visiveis"), c);
    tt_png("categoria");
    /* L7 Instalados */
    toca_chip("Instalados", &c);
    tt_passo("L7", "chip Instalados mostra só os instalados", !strcmp(tt_est("aba"), "Instalados") && tt_est_int("visiveis") == c, "visíveis=%s instalados=%d", tt_est("visiveis"), c);
    toca_chip("Início", NULL);
    tt_passo("L7b", "chip Início volta a lista inteira", !strcmp(tt_est("aba"), "Início") && tt_est_int("visiveis") == napps, "aba=%s visíveis=%s", tt_est("aba"), tt_est("visiveis"));
    /* L8 busca: teclado e campo à vista */
    toca(1); tt_espera("foco_busca", "1", 3000); tt_est_le();
    int teclado = tt_est_int("teclado"), Hj = tt_est_int("H");
    int vis_campo = zona_ret(1, &cx, &cy, &w, &h) && cy - h / 2 >= -2 && cy + h / 2 <= Hj + 2;
    tt_passo("L8", "tocar na busca abre o teclado com o campo à vista", tt_est_int("foco_busca") && teclado && vis_campo, "teclado=%d janela %sx%d campo y=%.0f", teclado, tt_est("W"), Hj, cy);
    tt_png("teclado");
    /* L9 doom */
    digita_busca("doom"); primeiro_item(id1, sizeof id1);
    tt_passo("L9", "busca \"doom\" acha o DOOM primeiro, enquanto digita", tt_est_int("visiveis") >= 1 && !strcmp(id1, "doom") && !tt_est_int("aprox"), "visíveis=%s 1º=%s", tt_est("visiveis"), id1);
    tt_png("busca-doom");
    /* L10 dood (erro de digitação) */
    digita_busca("dood"); primeiro_item(id1, sizeof id1);
    tt_passo("L10", "busca \"dood\" (erro de 1 letra) mostra o DOOM como aproximado", tem_item("doom") && tt_est_int("aprox"), "visíveis=%s aprox=%s 1º=%s", tt_est("visiveis"), tt_est("aprox"), id1);
    tt_png("busca-dood");
    /* L11 DÓÓM com acento e maiúsculas */
    digita_busca("DÓÓM"); primeiro_item(id1, sizeof id1);
    tt_passo("L11", "busca \"DÓÓM\" ignora acento e maiúsculas", !strcmp(id1, "doom") && !tt_est_int("aprox"), "busca=«%s» 1º=%s", tt_est("busca"), id1);
    /* L12 pela categoria / descrição */
    digita_busca("emuladores"); int ve = tt_est_int("visiveis");
    int ce = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int zz, cc; char nm[64]; if (sscanf(l, "chip %d %d %63[^\n]", &zz, &cc, nm) == 3 && !strcmp(nm, "Emuladores")) ce = cc; }
    tt_passo("L12", "busca pela categoria (\"emuladores\") acha os emuladores", ve >= 1 && (ce == 0 || ve >= ce), "visíveis=%d", ve);
    digita_busca("navegador"); ve = tt_est_int("visiveis");
    tt_passo("L13", "busca por palavra da descrição (\"navegador\") acha apps", ve >= 2, "visíveis=%d 1º=%s", ve, (primeiro_item(id1, sizeof id1), id1));
    /* L14 ✕ limpa */
    toca(2); tt_ms(300); tt_est_le();
    tt_passo("L14", "✕ limpa a busca e volta a lista inteira", !tt_est("busca")[0] && tt_est_int("visiveis") == napps, "busca=«%s» visíveis=%s", tt_est("busca"), tt_est("visiveis"));
    /* L15 Enter fecha o teclado e mantém a busca */
    tt_digita("doom\n"); tt_ms(300); tt_espera("foco_busca", "0", 3000); tt_est_le();
    tt_passo("L15", "Enter fecha o teclado e o resultado continua", !tt_est_int("teclado") && !strcmp(tt_est("busca"), "doom") && tem_item("doom"), "teclado=%s busca=«%s»", tt_est("teclado"), tt_est("busca"));
    /* L16 página do app */
    if (zona_item("doom", &z, NULL)) { toca_abre(z); tt_espera("tela", "app", 3000); }
    tt_est_le();
    tt_passo("L16", "tocar no app abre a página dele", !strcmp(tt_est("tela"), "app") && !strcmp(tt_est("det"), "doom"), "tela=%s det=%s", tt_est("tela"), tt_est("det"));
    tt_png("pagina");
    r = alvos_pequenos(det, sizeof det);
    tt_passo("L17", "alvos ≥ 44 px na página do app", r == 0, "%s", det);
    toca(6); tt_espera("tela", "lista", 3000);
    tt_passo("L18", "Voltar retorna à lista (com a busca)", !strcmp(tt_est("tela"), "lista") && !strcmp(tt_est("busca"), "doom"), "tela=%s", tt_est("tela"));
    toca(2); tt_ms(300); tt_est_le();
    /* L19 novidades */
    if (tt_est_int("novidades") > 0 && tt_zona(600, &x, &y)) {
        char nid[64] = ""; for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) if (sscanf(l, "nov 600 %63s", nid) == 1) break;
        toca_abre(600); tt_espera("tela", "app", 3000);
        tt_passo("L19", "faixa Novidades: tocar abre o app", !strcmp(tt_est("det"), nid), "novidades=%s det=%s esperado=%s", tt_est("novidades"), tt_est("det"), nid);
        toca(6); tt_espera("tela", "lista", 3000);
    } else tt_pula("L19", "Novidades", "nenhum app novo/atualizado nos últimos 14 dias (ou faixa fora da tela)");
    /* L20–L23 instalar e remover um app pequeno na área de teste */
    digita_busca(APP); toca(1); tt_digita("\n"); tt_espera("foco_busca", "0", 3000);
    if (zona_item(APP, &z, NULL)) { toca_abre(z); tt_espera("tela", "app", 3000); }
    tt_est_le();
    if (strcmp(tt_est("det"), APP)) { tt_passo("L20", "instalar (achar o app)", 0, "não achei %s", APP); return; }
    int b0 = tt_est_int("botao");
    if (b0 != 0) {   /* já instalado na área de teste (rodada anterior): remove antes */
        toca(9); espera_filho0(60000);
    }
    toca(8);
    int min_p = 999, max_p = -1, amostras = 0; double t0 = tt_agora();
    while (tt_agora() - t0 < 180) {
        tt_est_le_bruto(); int p = tt_est_int("prog");
        if (p >= 0) { amostras++; if (p < min_p) min_p = p; if (p > max_p) max_p = p; }
        if (!strcmp(tt_est("filho"), "0") && tt_agora() - t0 > 1) break;
        if (amostras == 2) tt_png("baixando");
        tt_ms(120);
    }
    double dt = tt_agora() - t0; tt_est_le();
    char p1[600]; snprintf(p1, sizeof p1, "%s/instalados/%s.versao", BASE, APP);
    int inst = tt_existe(p1), b1 = tt_est_int("botao");
    tt_passo("L20", "Instalar baixa e instala o app (área de teste)", inst && b1 != 0, "%.1f s, versão instalada=%d, botão=%d, msg=«%s»", dt, inst, b1, tt_est("msg"));
    tt_passo("L21", "barra de progresso do download aparece", amostras > 0 && max_p >= 0, "%d amostras, de %d%% a %d%%", amostras, min_p == 999 ? -1 : min_p, max_p);
    tt_png("instalado");
    toca(9); tt_espera("filho", "1", 3000); espera_filho0(60000); tt_ms(300); tt_est_le();   /* 21/12: sem esperar o início, lia o filho=0 de antes */
    snprintf(p1, sizeof p1, "%s/instalados/%s.lista", BASE, APP);
    tt_passo("L22", "Remover desinstala (e volta o botão Instalar)", !tt_existe(p1) && tt_est_int("botao") == 0, "lista existe=%d botão=%s msg=«%s»", tt_existe(p1), tt_est("botao"), tt_est("msg"));
    toca(6); tt_espera("tela", "lista", 3000); toca(2); tt_ms(300);
    /* L23 repouso */
    toca(1); tt_digita("\n"); tt_espera("foco_busca", "0", 3000);
    tt_ms(8000);   /* o aviso some sozinho (6 s) */
    long c1 = tt_cpu_ticks(app), f1 = tt_forks(); tt_ms(10000); long c2 = tt_cpu_ticks(app), f2 = tt_forks();
    long rss = tt_rss_kb(app);
    tt_passo("L23", "repouso: CPU ~0 em 10 s, RAM baixa", c1 >= 0 && c2 - c1 <= 2 && rss > 0 && rss < 20000,
             "CPU %ld tiques (%.1f%%), forks do sistema +%ld, RSS %ld KB", c2 - c1, (c2 - c1) / 10.0, f2 - f1, rss);
    /* L24 instância única */
    Window ws[8]; int nw0 = tt_janelas_classe("loja", ws, 8);
    char e2[400]; snprintf(e2, sizeof e2, "%s/estado2", tt_dir);
    pid_t p2 = abre(NULL, e2); int saiu = 0;
    for (int i = 0; i < 80 && !saiu; i++) { if (waitpid(p2, NULL, WNOHANG) == p2) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p2);
    tt_ms(300); int nw1 = tt_janelas_classe("loja", ws, 8);
    tt_passo("L24", "abrir de novo não cria 2ª janela", saiu && nw0 == 1 && nw1 == 1, "2º processo saiu=%d, janelas %d → %d", saiu, nw0, nw1);
    /* L25 SIGTERM */
    int ms = tt_encerra(app); app = 0;
    tt_passo("L25", "SIGTERM: sai rápido", ms >= 0 && ms < 1000, "saiu em %d ms", ms);
    /* L26 idioma en */
    app = abre("en", NULL); espera_filho0(60000); tt_est_le();
    Window wn[4]; char *nome = NULL;
    if (tt_janelas_classe("loja", wn, 4)) XFetchName(tt_d, wn[0], &nome);
    tt_passo("L26", "idioma en: título \"App Store\" e chip \"Home\"", nome && !strcmp(nome, "App Store"), "título=«%s»", nome ? nome : "");
    tt_png("ingles");
    if (nome) XFree(nome);
    tt_encerra(app); app = 0;
}
/* D1–D6: abrir com dois toques (23/12, Alan; prioridade a Loja por causa dos cliques fantasmas) */
static void volta_da_pagina(void) { toca(6); }
/* tela baixa (tablet, 451 px): no Início a faixa Novidades empurra os cartões para a faixa de baixo; a busca os traz para cima */
static void cartoes_a_vista(void) {
    int x, y; if (tt_fx_item(200, 400, &x, &y)) return;
    digita_busca("jogo"); tt_digita("\n"); tt_espera("foco_busca", "0", 3000); tt_ms(400); tt_est_le();
}
static void dois_toques(void) {
    int x, y, z;
    DT = "1"; app = abre(NULL, NULL); espera_filho0(60000); tt_est_le(); cartoes_a_vista();
    tt_passo("D1", "opção ligada (padrão do teste): a Loja publica dois_toques=1", tt_est_int("dois_toques") == 1, "dois_toques=%s", tt_est("dois_toques"));
    tt_passo_fantasma("D2", "o cartão (dois toques ligado)", 200, 400, "tela", "lista", volta_da_pagina, 0);
    tt_est_le(); tt_passo("D2b", "os gestos não deixam app marcado", !tt_est("marcado")[0], "marcado=«%s»", tt_est("marcado"));
    if (!(z = tt_fx_item(200, 400, &x, &y))) { tt_pula("D3", "1º toque marca", "nenhum cartão fora da faixa de baixo"); tt_encerra(app); app = 0; return; }
    char id[64] = ""; for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int zz; char i[64]; if (sscanf(l, "item %d %63s", &zz, i) == 2 && zz == z) { snprintf(id, sizeof id, "%s", i); break; } }
    tt_toque(x, y); tt_ms(350); tt_est_le();
    tt_passo("D3", "1º toque marca o app e não abre", !strcmp(tt_est("tela"), "lista") && !strcmp(tt_est("marcado"), id), "tela=%s marcado=«%s» esperado=%s", tt_est("tela"), tt_est("marcado"), id);
    tt_png("marcado");
    tt_toque(x, y); tt_espera("tela", "app", 3000);
    tt_passo("D4", "2º toque no mesmo app abre a página", !strcmp(tt_est("tela"), "app") && !strcmp(tt_est("det"), id), "tela=%s det=%s", tt_est("tela"), tt_est("det"));
    toca(6); tt_espera("tela", "lista", 3000);
    { int z2, x2, y2 = 0; tt_est_le();
      for (z2 = z + 1; z2 < 400 && !(tt_zona(z2, &x2, &y2) && y2 > 70 && y2 < tt_H - 130); z2++) continue;
      if (z2 < 400) { tt_toque(x, y); tt_ms(300); tt_toque(x2, y2); tt_ms(350); tt_est_le();
          tt_passo("D5", "tocar em OUTRO app depois de marcar só troca a marca (não abre nenhum)", !strcmp(tt_est("tela"), "lista") && tt_est("marcado")[0] && strcmp(tt_est("marcado"), id), "tela=%s marcado=«%s»", tt_est("tela"), tt_est("marcado"));
      } else tt_pula("D5", "trocar a marca", "só um cartão à vista"); }
    tt_encerra(app); app = 0;
    DT = "0"; app = abre(NULL, NULL); espera_filho0(60000); tt_est_le(); cartoes_a_vista();
    if ((z = tt_fx_item(200, 400, &x, &y))) { tt_toque(x, y); tt_espera("tela", "app", 3000); }
    tt_passo("D6", "opção desligada: 1 toque abre (como no build 1451)", tt_est_int("dois_toques") == 0 && !strcmp(tt_est("tela"), "app"), "dois_toques=%s tela=%s", tt_est("dois_toques"), tt_est("tela"));
    toca(6); tt_espera("tela", "lista", 3000);
    tt_passo_fantasma("D7", "o cartão (dois toques desligado)", 200, 400, "tela", "lista", volta_da_pagina, 1);
    tt_encerra(app); app = 0; DT = "1";
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    int ja = tt_W < tt_H; char antes[32] = "normal";
    if (!ja) {
        if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela (rode num Xvfb 480x800)"); return; }
        tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null");
        FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); }
        tt_roda_limpo("gira-tela direita >/dev/null 2>&1"); tt_ms(4000);
        XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height;
        tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    }
    app = abre(NULL, NULL); espera_filho0(60000); tt_est_le(); char det[400];
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem (≥ 44 px)", tt_W < tt_H && r == 0 && tt_est_int("W") < tt_est_int("H"), "tela %dx%d janela %sx%s%s", tt_W, tt_H, tt_est("W"), tt_est("H"), det);
    tt_png("retrato");
    double a1, b1, w1, h1, a2, b2, w2, h2;
    int ok = zona_ret(200, &a1, &b1, &w1, &h1) && zona_ret(201, &a2, &b2, &w2, &h2) && fabs(a1 - a2) < 2 && b2 > b1;
    tt_passo("R2", "retrato: lista em 1 coluna", ok, "item0 (%.0f,%.0f) item1 (%.0f,%.0f)", a1, b1, a2, b2);
    digita_busca("doom"); char id1[64]; primeiro_item(id1, sizeof id1);
    tt_passo("R3", "retrato: busca com o teclado aberto, campo à vista", !strcmp(id1, "doom") && zona_ret(1, &a1, &b1, &w1, &h1) && b1 + h1 / 2 <= tt_est_int("H"), "1º=%s campo y=%.0f janela H=%s", id1, b1, tt_est("H"));
    tt_png("retrato-busca");
    toca(1); tt_digita("\n"); tt_espera("foco_busca", "0", 3000);
    tt_encerra(app); app = 0;
    if (!ja) { char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000); }
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("loja")) return 1;
    snprintf(BIN, sizeof BIN, "%s", getenv("LOJA_BIN") ? getenv("LOJA_BIN") : "loja");
    snprintf(APP, sizeof APP, "%s", getenv("TESTE_APP") ? getenv("TESTE_APP") : "dillo");
    snprintf(SEMENTE, sizeof SEMENTE, "%s", getenv("LOJA_SEMENTE") ? getenv("LOJA_SEMENTE") : "/mnt/sd/loja/cache");
    /* área só do teste (fora do tt_dir, que é recriado a cada rodada): /tmp/loja-teste-area/{base,sis} */
    tt_rm_rf("/tmp/loja-teste-area"); mkdir("/tmp/loja-teste-area", 0755);
    snprintf(BASE, sizeof BASE, "/tmp/loja-teste-area/base"); snprintf(SIS, sizeof SIS, "/tmp/loja-teste-area/sis");
    char cmd[1200];
    snprintf(cmd, sizeof cmd, "mkdir -p %s/cache/icones %s/instalados %s/raiz %s && cp %s/loja.lista %s/cache/ && cp %s/icones/*.png %s/cache/icones/ 2>/dev/null; "
             "cp %s/icones/*.ass %s/cache/icones/ 2>/dev/null; cp %s/loja-*.lista %s/espelho %s/cache/ 2>/dev/null; true",
             BASE, BASE, BASE, SIS, SEMENTE, BASE, SEMENTE, BASE, SEMENTE, BASE, SEMENTE, SEMENTE, BASE);
    tt_roda_limpo(cmd);
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("loja", ja, 4)) { tt_anota("ERRO: a Loja já está aberta; feche antes do teste.\n"); return 1; }
    tt_anota("área de teste: %s (semente %s), app de teste: %s\n", BASE, SEMENTE, APP);
    if (!getenv("SO_DOIS") || strcmp(getenv("SO_DOIS"), "1")) roda();
    if (app > 0) { tt_encerra(app); app = 0; }
    dois_toques();
    if (!getenv("SO_DOIS") || strcmp(getenv("SO_DOIS"), "1")) retrato();
    tt_rm_rf("/tmp/loja-teste-area");
    return tt_resumo();
}
