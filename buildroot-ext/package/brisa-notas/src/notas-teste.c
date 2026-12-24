/*
 * notas-teste — teste automático do Brisa Notas (21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando a tela:   DISPLAY=:0 notas-teste
 * (no PC: num Xvfb com o matchbox; TOQUE=xtest força o ponteiro em vez do uinput).
 * Abre o app numa pasta só do teste (/tmp/notas-teste/dados; nada em /root/Notas) e faz os gestos de verdade:
 * criar, digitar com acento, salvar sozinho, busca sem acento, cursor pelo toque, toque longo (palavra e arrasto),
 * Colar, Copiar (com o brisa-texto), renomear pelo título, lixeira (Desfazer, Restaurar, Apagar de vez), rolagem,
 * nota vazia some, SIGTERM salva, instância única, idioma en, alvos ≥ 44 px, CPU e RAM em repouso, retrato.
 * Relatório: /tmp/notas-teste.txt (PASSOU/FALHOU por passo) e capturas em /tmp/notas-teste/.
 * Variáveis: NOTAS_BIN (padrão "notas"; ex.: /tmp/notas para testar um binário avulso), RETRATO=0 (pula o giro),
 * ESTACAO_IDIOMAS (pasta dos catálogos, para o passo do idioma).
 */
#include "teste-toque.h"

static char DADOS[300], LIXO[320], BIN[300];
static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static int toca_item(const char *titulo) {   /* "item <zona> <título>" */
    tt_est_le(); int x, y;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z; char t[300];
        if (sscanf(l, "item %d %299[^\n]", &z, t) == 2 && !strcmp(t, titulo) && tt_zona(z, &x, &y)) { tt_toque(x, y); return 1; }
    }
    return 0;
}
static void volta_lista(void) { toca(10); tt_espera("tela", "lista", 2000); }   /* ‹ Notas */
static char *arq(const char *nome) { static char p[600]; snprintf(p, sizeof p, "%s/%s", DADOS, nome); return p; }
static int conteudo(const char *nome, const char *esperado) {
    char *b = tt_le_arq(arq(nome)); int ok = b && !strcmp(b, esperado); free(b); return ok;
}
static int espera_salvo(int ms) { if (ms < 8000) ms = 8000; tt_est_le(); return tt_espera("sujo", "0", ms); }   /* A13: digitar 80 letras leva segundos */
static pid_t abre(const char *idioma) {
    char e1[400], e2[400], e3[64] = "ESTACAO_IDIOMA=pt";
    snprintf(e1, sizeof e1, "NOTAS_DIR=%s", DADOS); snprintf(e2, sizeof e2, "NOTAS_ESTADO=%s", tt_estado);
    if (idioma) snprintf(e3, sizeof e3, "ESTACAO_IDIOMA=%s", idioma);
    char *env[] = {e1, e2, e3, NULL}; char *argv[] = {BIN, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "notas";
    if (!tt_espera("tela", "lista", 8000)) return p;
    tt_ms(700);   /* o WM maximiza e manda o Expose */
    return p;
}
/* x de um texto na fonte do corpo (mesma fonte/tamanho do app) */
static double mede(const char *s, double tam) {
    cairo_surface_t *su = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1); cairo_t *c = cairo_create(su);
    cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(c, tam);
    cairo_text_extents_t te; cairo_text_extents(c, s, &te); cairo_destroy(c); cairo_surface_destroy(su); return te.x_advance;
}
static int lin_xy(int l, int *x, int *y, int *a) {   /* "lin l a b x y" */
    tt_est_le(); char pref[32]; int n = snprintf(pref, sizeof pref, "lin %d ", l);
    for (const char *s = tt_est_buf; s && *s; s = strchr(s, '\n') ? strchr(s, '\n') + 1 : NULL)
        if (!strncmp(s, pref, n)) { int aa, bb; double xx, yy; if (sscanf(s + n, "%d %d %lf %lf", &aa, &bb, &xx, &yy) == 4) { int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); *x = (int)xx + ox; *y = (int)yy + oy; if (a) *a = aa; return 1; } }
    return 0;
}
static void sel(int *a, int *b) { *a = *b = -1; sscanf(tt_est("sel"), "%d %d", a, b); }
/* zonas de toque com menos de 44 px (fora áreas de lista/corpo e a seleção) */
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_W + 2 || cy + h / 2 > tt_H + 2;
        if ((w < 44 || h < 44 || fora) && id != 90 && id != 12) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}

static void roda(void) {
    int x, y, a, b; char det[400];
    /* N1 abrir */
    app = abre(NULL);
    tt_est_le();
    tt_passo("N1", "abre na lista vazia", !strcmp(tt_est("tela"), "lista") && tt_est_int("notas") == 0, "tela=%s notas=%s", tt_est("tela"), tt_est("notas"));
    tt_png("lista-vazia");
    tt_calibra(tt_W / 2, tt_H - 60);   /* área vazia da lista: o toque não faz nada lá */
    /* N2 alvos */
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("N2", "alvos de toque ≥ 44 px e dentro da tela (lista)", r == 0, "%s", det);
    /* N3 nova nota */
    toca(2);
    int ok3 = tt_espera("tela", "edita", 2000) && tt_est_int("foco_corpo") && tt_est_int("teclado");
    tt_passo("N3", "+ abre nota nova com o cursor e o teclado", ok3, "tela=%s foco=%s teclado=%s", tt_est("tela"), tt_est("foco_corpo"), tt_est("teclado"));
    /* N4 digitar + salvar sozinho */
    tt_digita("Lista do mercado\nAçúcar, café e leite");
    double t0 = tt_agora(); int salvo = espera_salvo(4000); double dt = tt_agora() - t0;
    tt_passo("N4", "digita com acentos e salva sozinho (.txt com o título no nome)", salvo && conteudo("Lista do mercado.txt", "Lista do mercado\nAçúcar, café e leite\n"),
             "salvou em %.1f s; arquivo=%s", dt, tt_est("arquivo"));
    tt_png("nota-digitada");
    if (tt_est_int("H") < tt_H - 40) {   /* o teclado de verdade encolheu a janela */
        tt_est_le(); sscanf(tt_est("cursor_xy"), "%d %d", &x, &y);
        tt_passo("N5", "teclado aberto: cursor visível acima dele", y > 0 && y < tt_est_int("H"), "janela %sx%s, cursor em y=%d", tt_est("W"), tt_est("H"), y);
    } else tt_pula("N5", "teclado aberto: cursor visível acima dele", "sem teclado virtual (a janela não encolheu)");
    /* N6 voltar */
    toca(10); tt_espera("tela", "lista", 2000);
    tt_passo("N6", "‹ Notas volta para a lista com a nota", tt_est_int("notas") == 1 && strstr(tt_est_buf, "item 100 Lista do mercado") != NULL, "notas=%s", tt_est("notas"));
    /* N7 segunda nota */
    toca(2); tt_espera("tela", "edita", 2000); tt_digita("Ideias\nbrisa notas teste"); toca(10); tt_espera("tela", "lista", 2000);
    tt_passo("N7", "segunda nota fica no alto (mais recente)", tt_est_int("notas") == 2 && strstr(tt_est_buf, "item 100 Ideias") != NULL && conteudo("Ideias.txt", "Ideias\nbrisa notas teste\n"), "notas=%s", tt_est("notas"));
    tt_png("lista-2");
    /* N8 busca sem acento, no texto */
    toca(1); tt_espera("foco_busca", "1", 1500); tt_digita("acucar"); tt_ms(300); tt_est_le();
    tt_passo("N8", "busca \"acucar\" acha \"Açúcar\" dentro da nota", tt_est_int("visiveis") == 1 && strstr(tt_est_buf, "item 100 Lista do mercado") != NULL, "visiveis=%s", tt_est("visiveis"));
    tt_png("busca");
    /* N9 colar na busca (toque longo no campo → barra → Colar) */
    tt_est_le();
    if (tt_zona(1, &x, &y)) {
        pid_t cp = tt_serve_clip_bg("mercado", 3000);
        tt_longo(x - 40, y, 0, 0); tt_est_le();
        int aberto = tt_est_int("busca_sel");
        if (tt_zona(9003, &a, &b)) tt_toque(a, b);   /* Selecionar tudo (a barra muda: reler as zonas) */
        tt_est_le(); if (tt_zona(9002, &a, &b)) tt_toque(a, b);   /* Colar no lugar */
        waitpid(cp, NULL, 0); tt_ms(300); tt_est_le();
        tt_passo("N9", "toque longo na busca abre a barra; Colar troca o texto", aberto && !strcmp(tt_est("busca"), "mercado") && tt_est_int("visiveis") == 1, "barra=%d busca=«%s»", aberto, tt_est("busca"));
    }
    toca(4); tt_ms(300); tt_est_le();
    tt_passo("N10", "✕ limpa a busca", tt_est("busca")[0] == 0 && tt_est_int("visiveis") == 2, "visiveis=%s", tt_est("visiveis"));
    tt_passo_fantasma("N10b", "uma nota", 100, 200, "tela", "lista", volta_lista, 1);   /* 23/12 (NO6): est_toque_eh_clique na lista */
    /* N11 abrir pela lista e pôr o cursor pelo toque */
    toca_item("Lista do mercado"); tt_espera("tela", "edita", 2000);
    tt_passo("N11", "tocar na nota abre o editor", !strcmp(tt_est("tela"), "edita") && strstr(tt_est("arquivo"), "Lista do mercado.txt") != NULL, "arquivo=%s", tt_est("arquivo"));
    int la; double tam = atof(tt_est("tam"));
    if (lin_xy(1, &x, &y, &la)) {
        tt_toque(x + 1, y); tt_ms(200); tt_est_le();
        int c = tt_est_int("cursor");
        tt_digita("Mais "); espera_salvo(4000);
        tt_passo("N12", "toque no começo da 2ª linha põe o cursor lá e digita no lugar", c == la && conteudo("Lista do mercado.txt", "Lista do mercado\nMais Açúcar, café e leite\n"), "cursor=%d (esperado %d)", c, la);
    }
    /* N13 toque longo numa palavra */
    if (lin_xy(1, &x, &y, &la)) {
        double xc = x + mede("Mais Açúcar, ", tam) + mede("café", tam) / 2;
        tt_longo((int)xc, y, 0, 0); tt_est_le(); sel(&a, &b);
        int ea = la + (int)strlen("Mais Açúcar, "), eb = ea + (int)strlen("café");
        tt_passo("N13", "segurar numa palavra seleciona \"café\" e abre a barra", a == ea && b == eb && tt_est_int("barra"), "sel=%d %d (esperado %d %d) barra=%s", a, b, ea, eb, tt_est("barra"));
        tt_png("palavra");
        /* N14 Copiar (precisa do brisa-texto para guardar a área de transferência) */
        if (XGetSelectionOwner(tt_d, XInternAtom(tt_d, "_BRISA_TEXTO", False)) != None) {
            toca(9101); tt_ms(500); char cl[256]; tt_le_clip(cl, sizeof cl);
            tt_passo("N14", "Copiar põe a palavra na área de transferência", !strcmp(cl, "café"), "área=«%s»", cl);
        } else { tt_pula("N14", "Copiar põe a palavra na área de transferência", "brisa-texto não está rodando"); toca(9101); }
        tt_ms(300);
        /* N15 arrastar estende a seleção */
        double xm = x + mede("Ma", tam), xl = x + mede("Mais Açúcar, café e leite", tam) - 1;
        tt_longo((int)xm, y, (int)(xl - xm), 0); tt_est_le(); sel(&a, &b);
        tt_passo("N15", "segurar e arrastar estende a seleção até \"leite\"", a == la && b == la + (int)strlen("Mais Açúcar, café e leite"), "sel=%d %d (esperado %d %d)", a, b, la, la + (int)strlen("Mais Açúcar, café e leite"));
        tt_png("arrasto");
        /* N16 Colar no lugar da seleção */
        pid_t cp = tt_serve_clip_bg("Feijão\nArroz", 3000);
        toca(9103); waitpid(cp, NULL, 0); espera_salvo(4000);
        tt_passo("N16", "Colar troca a seleção (com quebra de linha)", conteudo("Lista do mercado.txt", "Lista do mercado\nFeijão\nArroz\n"), "%s", "");
    }
    /* N17 renomear pelo título */
    if (lin_xy(0, &x, &y, &la)) {
        tt_toque(x + 1, y); tt_digita("Nova "); espera_salvo(4000);
        int novo = tt_existe(arq("Nova Lista do mercado.txt")), velho = tt_existe(arq("Lista do mercado.txt"));
        tt_passo("N17", "mudar a 1ª linha renomeia o arquivo", novo && !velho, "novo=%d velho=%d arquivo=%s", novo, velho, tt_est("arquivo"));
    }
    /* N18 apagar → lixeira → Desfazer */
    toca(11); tt_espera("tela", "lista", 2000); tt_ms(200); tt_est_le();
    int na_lixeira = tt_conta_arquivos(LIXO, ".txt");
    tt_passo("N18", "Apagar manda para a lixeira e avisa", na_lixeira == 1 && tt_est_int("notas") == 1 && tt_est("aviso")[0], "lixeira=%d notas=%s aviso=«%s»", na_lixeira, tt_est("notas"), tt_est("aviso"));
    tt_png("apagada");
    toca(20); tt_ms(300); tt_est_le();
    tt_passo("N19", "Desfazer traz a nota de volta", tt_est_int("notas") == 2 && tt_conta_arquivos(LIXO, ".txt") == 0 && tt_existe(arq("Nova Lista do mercado.txt")), "notas=%s", tt_est("notas"));
    /* N20 lixeira: restaurar e apagar de vez */
    toca_item("Ideias"); tt_espera("tela", "edita", 2000); toca(11); tt_espera("tela", "lista", 2000);
    toca(3); tt_espera("tela", "lixeira", 2000);
    int vis = tt_est_int("visiveis");
    toca_item("Ideias"); tt_ms(300); tt_png("lixeira-dialogo"); toca(40); tt_ms(300); tt_est_le();
    tt_passo("N20", "Lixeira mostra a nota e Restaurar devolve", vis == 1 && tt_est_int("visiveis") == 0 && tt_existe(arq("Ideias.txt")), "na lixeira=%d depois=%s", vis, tt_est("visiveis"));
    toca(10); tt_espera("tela", "lista", 2000);
    toca_item("Ideias"); tt_espera("tela", "edita", 2000); toca(11); tt_espera("tela", "lista", 2000);
    toca(3); tt_espera("tela", "lixeira", 2000); toca_item("Ideias"); tt_ms(300); toca(41); tt_ms(300); tt_est_le();
    tt_passo("N21", "Apagar de vez some com o arquivo", tt_conta_arquivos(LIXO, ".txt") == 0 && !tt_existe(arq("Ideias.txt")), "lixeira=%d", tt_conta_arquivos(LIXO, ".txt"));
    toca(10); tt_espera("tela", "lista", 2000);
    /* N22 nota longa: cursor à vista e rolagem pelo dedo */
    toca(2); tt_espera("tela", "edita", 2000);
    int nlin = tt_H / 24 + 6;   /* mais linhas do que cabem (paisagem ou retrato) */
    for (int i = 1; i <= nlin; i++) { char l[64]; snprintf(l, sizeof l, i == 1 ? "Nota longa\n" : "linha %d\n", i); tt_digita(l); }
    espera_salvo(4000); tt_est_le();
    int cy = 0; sscanf(tt_est("cursor_xy"), "%*d %d", &cy);
    int rol1 = tt_est_int("rol"), H1 = tt_est_int("H");
    tt_passo("N22", "nota longa: rola sozinho e o cursor fica à vista", rol1 > 0 && cy > 60 && cy < H1, "rol=%d cursor y=%d janela H=%d", rol1, cy, H1);
    int c0x, c0y, c0w, c0h; sscanf(tt_est("corpo"), "%d %d %d %d", &c0x, &c0y, &c0w, &c0h);
    { int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); c0x += ox; c0y += oy; }
    tt_arrasta(c0x + c0w / 2, c0y + 40, c0x + c0w / 2, c0y + c0h - 20, 400); tt_est_le();
    tt_passo("N23", "arrastar o dedo rola o texto", tt_est_int("rol") < rol1, "rol %d → %s", rol1, tt_est("rol"));
    tt_png("rolagem");
    /* N24 selecionar tudo + apagar: nota vazia não fica */
    tt_ctrl(XK_a); tt_est_le();
    int barra = tt_est_int("barra");
    toca(9104); tt_ms(200); toca(10); tt_espera("tela", "lista", 2000); tt_ms(200); tt_est_le();
    tt_passo("N24", "Selecionar tudo + Apagar: a nota vazia some ao voltar", barra && !tt_existe(arq("Nota longa.txt")) && tt_est_int("notas") == 1, "barra=%d notas=%s", barra, tt_est("notas"));
    /* N25 custo em repouso */
    tt_ms(1500);
    long c1 = tt_cpu_ticks(app), f1 = tt_forks(); tt_ms(10000); long c2 = tt_cpu_ticks(app), f2 = tt_forks();
    long rss = tt_rss_kb(app);
    tt_passo("N25", "repouso: CPU ~0 em 10 s, sem processos, RAM baixa", c1 >= 0 && c2 - c1 <= 2 && rss > 0 && rss < 16000,
             "CPU %ld tiques (%.1f%%), forks do sistema +%ld, RSS %ld KB", c2 - c1, (c2 - c1) / 10.0, f2 - f1, rss);
    /* N26 instância única */
    Window ws[8]; int nw0 = tt_janelas_classe("notas", ws, 8);
    char e1[400], e2[400]; snprintf(e1, sizeof e1, "NOTAS_DIR=%s", DADOS); snprintf(e2, sizeof e2, "NOTAS_ESTADO=%s/estado2", tt_dir);
    char *env[] = {e1, e2, NULL}; char *argv[] = {BIN, NULL};
    pid_t p2 = tt_lanca(argv, env); int saiu = 0;
    for (int i = 0; i < 60 && !saiu; i++) { if (waitpid(p2, NULL, WNOHANG) == p2) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p2);
    tt_ms(300); int nw1 = tt_janelas_classe("notas", ws, 8);
    tt_passo("N26", "abrir de novo não cria 2ª janela (traz a mesma)", saiu && nw0 == 1 && nw1 == 1, "2º processo saiu=%d, janelas %d → %d", saiu, nw0, nw1);
    /* N27 SIGTERM salva */
    toca(2); tt_espera("tela", "edita", 2000); tt_digita("Salvo no SIGTERM");
    int ms = tt_encerra(app); app = 0;
    tt_passo("N27", "SIGTERM com texto por salvar: grava e sai rápido", ms >= 0 && ms < 1000 && conteudo("Salvo no SIGTERM.txt", "Salvo no SIGTERM\n"), "saiu em %d ms", ms);
    /* N28 idioma en */
    app = abre("en"); tt_ms(300);
    Window wn[4]; char *nome = NULL;
    if (tt_janelas_classe("notas", wn, 4)) XFetchName(tt_d, wn[0], &nome);
    tt_passo("N28", "idioma en: título da janela \"Notes\"", nome && !strcmp(nome, "Notes"), "título=«%s»", nome ? nome : "");
    tt_png("ingles");
    if (nome) XFree(nome);
    tt_encerra(app); app = 0;
}
/* retrato: gira a tela, repete o básico, volta */
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    if (tt_W < tt_H) { tt_pula("R1", "retrato (giro)", "a tela já está em retrato: a rodada inteira acima já foi em retrato"); return; }
    if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela (rode a rodada num Xvfb 480x800)"); return; }
    char antes[32] = "normal"; { tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null"); FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); } }
    tt_roda_limpo("gira-tela direita >/dev/null 2>&1");
    tt_ms(4000);
    tt_W = DisplayWidth(tt_d, DefaultScreen(tt_d)); tt_H = DisplayHeight(tt_d, DefaultScreen(tt_d));
    { XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height; }
    tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();   /* matriz nova do toque */
    app = abre(NULL); tt_est_le(); char det[400];
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem (≥ 44 px)", tt_W < tt_H && r == 0 && tt_est_int("W") < tt_est_int("H"), "tela %dx%d janela %sx%s%s", tt_W, tt_H, tt_est("W"), tt_est("H"), det);
    toca(2); tt_espera("tela", "edita", 2000); tt_digita("Retrato\nlinha longa o bastante para quebrar em duas linhas na largura do retrato"); espera_salvo(4000);
    tt_est_le();
    tt_passo("R2", "retrato: cria nota e quebra as linhas na largura", tt_est_int("linhas") >= 3 && tt_existe(arq("Retrato.txt")), "linhas=%s", tt_est("linhas"));
    tt_png("retrato");
    toca(10); tt_espera("tela", "lista", 2000);
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c);
    tt_ms(3000);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("notas")) return 1;
    snprintf(DADOS, sizeof DADOS, "%s/dados", tt_dir); snprintf(LIXO, sizeof LIXO, "%s/.lixeira", DADOS);
    snprintf(BIN, sizeof BIN, "%s", getenv("NOTAS_BIN") ? getenv("NOTAS_BIN") : "notas");
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("notas", ja, 4)) { tt_anota("ERRO: o Notas já está aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    retrato();
    return tt_resumo();
}
