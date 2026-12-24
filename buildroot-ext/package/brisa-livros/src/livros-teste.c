/*
 * livros-teste — teste automático do Brisa Livros (C5, 21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando:   DISPLAY=:0 livros-teste
 * Cria os livros do teste (ZIP feito aqui mesmo): um EPUB de 3 capítulos com bastante texto e um CBZ de 3 páginas
 * coloridas (vermelho, verde, azul), numa pasta só do teste (nada em /root/Livros); posições em arquivo próprio.
 * Passos: estante, abrir em tela cheia, virar pela borda e pelo arrasto, passar de capítulo, página desenhada (texto
 * na tela, páginas diferentes), A+ repagina e fica no mesmo trecho, voltar e o % aparece, reabrir no mesmo lugar,
 * CBZ com as cores certas, arquivo estragado, CPU/RAM em repouso, instância única, abrir pelo argumento, SIGTERM
 * grava, idioma en, retrato. Relatório: /tmp/livros-teste.txt. Variáveis: LIVROS_BIN, RETRATO=0, ESTACAO_IDIOMAS.
 */
#include "teste-toque.h"

static char BIN[300], DADOS[300], POSF[300], EPUB[400], CBZ[400]; static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static void volta_estante(void) {   /* leitor → barra (toque no meio) → ‹ */
    tt_ms(800); tt_est_le(); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    if (tt_est_int("barra") != 1) { tt_toque(ox + tt_est_int("W") / 2, oy + tt_est_int("H") / 2); tt_espera("barra", "1", 2000); }
    toca(10);
}

/* ---------------- ZIP sem compressão ---------------- */
static unsigned crc_t[256];
static unsigned crc32b(const unsigned char *p, size_t n) {
    if (!crc_t[1]) for (unsigned i = 0; i < 256; i++) { unsigned c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_t[i] = c; }
    unsigned c = 0xFFFFFFFFu; for (size_t i = 0; i < n; i++) c = crc_t[(c ^ p[i]) & 255] ^ (c >> 8); return c ^ 0xFFFFFFFFu;
}
typedef struct { char nome[128]; unsigned crc, tam, off; } ZEnt;
static FILE *zf; static ZEnt ze[16]; static int nze;
static void w16(unsigned v) { fputc(v & 255, zf); fputc(v >> 8 & 255, zf); }
static void w32(unsigned v) { w16(v & 0xffff); w16(v >> 16); }
static void z_abre(const char *arq) { zf = fopen(arq, "wb"); nze = 0; }
static void z_poe(const char *nome, const void *dados, size_t n) {
    ZEnt *e = &ze[nze++]; snprintf(e->nome, sizeof e->nome, "%s", nome); e->crc = crc32b(dados, n); e->tam = n; e->off = ftell(zf);
    w32(0x04034b50); w16(20); w16(0); w16(0); w16(0); w16(0); w32(e->crc); w32(n); w32(n); w16(strlen(nome)); w16(0);
    fwrite(nome, 1, strlen(nome), zf); fwrite(dados, 1, n, zf);
}
static void z_fecha(void) {
    unsigned ini = ftell(zf);
    for (int i = 0; i < nze; i++) { ZEnt *e = &ze[i];
        w32(0x02014b50); w16(20); w16(20); w16(0); w16(0); w16(0); w16(0); w32(e->crc); w32(e->tam); w32(e->tam); w16(strlen(e->nome)); w16(0); w16(0); w16(0); w16(0); w32(0); w32(e->off);
        fwrite(e->nome, 1, strlen(e->nome), zf); }
    unsigned fim = ftell(zf);
    w32(0x06054b50); w16(0); w16(0); w16(nze); w16(nze); w32(fim - ini); w32(ini); w16(0); fclose(zf);
}
static void z_texto(const char *n, const char *t) { z_poe(n, t, strlen(t)); }
static const char *PAL[] = {"brisa", "vento", "mar", "areia", "tablet", "livro", "página", "leitura", "noite", "estrela", "café", "ação"};
static void cria_epub(void) {
    z_abre(EPUB);
    z_texto("mimetype", "application/epub+zip");
    z_texto("META-INF/container.xml", "<?xml version=\"1.0\"?><container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\"><rootfiles><rootfile full-path=\"OEBPS/content.opf\" media-type=\"application/oebps-package+xml\"/></rootfiles></container>");
    z_texto("OEBPS/content.opf", "<?xml version=\"1.0\"?><package xmlns=\"http://www.idpf.org/2007/opf\" version=\"2.0\" unique-identifier=\"id\"><metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>Livro de Teste da Brisa</dc:title><dc:identifier id=\"id\">brisa-teste</dc:identifier><dc:language>pt</dc:language></metadata>"
            "<manifest><item id=\"ncx\" href=\"toc.ncx\" media-type=\"application/x-dtbncx+xml\"/><item id=\"c1\" href=\"c1.xhtml\" media-type=\"application/xhtml+xml\"/><item id=\"c2\" href=\"c2.xhtml\" media-type=\"application/xhtml+xml\"/><item id=\"c3\" href=\"c3.xhtml\" media-type=\"application/xhtml+xml\"/></manifest>"
            "<spine toc=\"ncx\"><itemref idref=\"c1\"/><itemref idref=\"c2\"/><itemref idref=\"c3\"/></spine></package>");
    /* índice (NCX) para o ☰ Sumário (0.2) */
    z_texto("OEBPS/toc.ncx", "<?xml version=\"1.0\" encoding=\"utf-8\"?><ncx xmlns=\"http://www.daisy.org/z3986/2005/ncx/\" version=\"2005-1\"><head/><docTitle><text>Livro de Teste da Brisa</text></docTitle><navMap>"
            "<navPoint id=\"n1\" playOrder=\"1\"><navLabel><text>Primeiro: A brisa</text></navLabel><content src=\"c1.xhtml\"/></navPoint>"
            "<navPoint id=\"n2\" playOrder=\"2\"><navLabel><text>Segundo: O vento</text></navLabel><content src=\"c2.xhtml\"/></navPoint>"
            "<navPoint id=\"n3\" playOrder=\"3\"><navLabel><text>Terceiro: O mar</text></navLabel><content src=\"c3.xhtml\"/></navPoint></navMap></ncx>");
    for (int c = 1; c <= 3; c++) {
        size_t cap = 40000; char *b = malloc(cap); size_t n = 0; unsigned x = c * 7;
        n += snprintf(b + n, cap - n, "<?xml version=\"1.0\" encoding=\"utf-8\"?><html xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>C%d</title></head><body><h1>Capítulo %d</h1>", c, c);
        for (int p = 0; p < 14; p++) {
            n += snprintf(b + n, cap - n, "<p>Parágrafo %d.%d: ", c, p + 1);
            if ((c == 2 && p == 6) || (c == 3 && (p == 1 || p == 9))) n += snprintf(b + n, cap - n, "o zeppelin passou ");   /* a busca (0.2) acha 3 */
            for (int w = 0; w < 60; w++) { x = x * 1103515245 + 12345; n += snprintf(b + n, cap - n, "%s ", PAL[(x >> 16) % 12]); }
            n += snprintf(b + n, cap - n, "fim.</p>");
        }
        n += snprintf(b + n, cap - n, "</body></html>");
        char nm[32]; snprintf(nm, sizeof nm, "OEBPS/c%d.xhtml", c); z_poe(nm, b, n); free(b);
    }
    z_fecha();
}
typedef struct { unsigned char *b; size_t n; } Buf;
static cairo_status_t png_mem(void *u, const unsigned char *d, unsigned int n) { Buf *b = u; b->b = realloc(b->b, b->n + n); memcpy(b->b + b->n, d, n); b->n += n; return CAIRO_STATUS_SUCCESS; }
static void cria_cbz(void) {
    z_abre(CBZ);
    double cor[3][3] = {{0.85, 0.1, 0.1}, {0.1, 0.7, 0.2}, {0.1, 0.2, 0.85}};
    for (int i = 0; i < 3; i++) {
        cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 600, 900); cairo_t *c = cairo_create(s);
        cairo_set_source_rgb(c, cor[i][0], cor[i][1], cor[i][2]); cairo_paint(c);
        cairo_set_source_rgb(c, 1, 1, 1); cairo_select_font_face(c, "DejaVu Sans", 0, 1); cairo_set_font_size(c, 120);
        char t[8]; snprintf(t, sizeof t, "%d", i + 1); cairo_move_to(c, 250, 200); cairo_show_text(c, t);
        Buf b = {0}; cairo_surface_write_to_png_stream(s, png_mem, &b); cairo_destroy(c); cairo_surface_destroy(s);
        char nm[32]; snprintf(nm, sizeof nm, "pagina%02d.png", i + 1); z_poe(nm, b.b, b.n); free(b.b);
    }
    z_fecha();
}

static pid_t abre(const char *idioma, const char *arg) {
    char e1[400], e2[400], e3[400], e4[64] = "ESTACAO_IDIOMA=pt";
    snprintf(e1, sizeof e1, "LIVROS_ESTADO=%s", tt_estado); snprintf(e2, sizeof e2, "LIVROS_DIR=%s", DADOS); snprintf(e3, sizeof e3, "LIVROS_POS=%s", POSF);
    if (idioma) snprintf(e4, sizeof e4, "ESTACAO_IDIOMA=%s", idioma);
    char *env[] = {e1, e2, e3, e4, NULL}; char *argv[] = {BIN, (char *)arg, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "livros";
    for (int i = 0; i < 150 && !tt_existe(tt_estado); i++) tt_ms(80);
    tt_ms(900); tt_est_le();
    return p;
}
static int item_de(const char *tit) {
    tt_est_le();
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int z; char t[300]; if (sscanf(l, "item %d %299[^\t]", &z, t) == 2 && !strcmp(t, tit)) return z; }
    return -1;
}
static double pct_de(const char *tit) {
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) { int z; char t[300]; double p; if (sscanf(l, "item %d %299[^\t]\t%lf", &z, t, &p) == 3 && !strcmp(t, tit)) return p; }
    return -1;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_W + 2 || cy + h / 2 > tt_H + 2;
        if (id == 90) continue;
        if (w < 44 || h < 44 || fora) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}
/* tela: pixels escuros (texto) e um "hash" grosso para comparar páginas */
static void tela_info(int *escuros, unsigned long *h, unsigned *centro) {
    XImage *im = XGetImage(tt_d, tt_raiz, 0, 0, tt_W, tt_H, AllPlanes, ZPixmap); *escuros = 0; *h = 5381; *centro = 0; if (!im) return;
    for (int y = 0; y < tt_H; y += 2) for (int x = 0; x < tt_W; x += 2) {
        unsigned long p = XGetPixel(im, x, y); int r = im->bits_per_pixel == 16 ? ((p >> 11) & 31) * 8 : (p >> 16) & 255;
        if (r < 100) { (*escuros)++; *h = *h * 33 + (unsigned long)(x * 7 + y); }
    }
    unsigned long c = XGetPixel(im, tt_W / 2, tt_H * 2 / 3);
    if (im->bits_per_pixel == 16) *centro = (((c >> 11) & 31) * 8) << 16 | (((c >> 5) & 63) * 4) << 8 | (c & 31) * 8; else *centro = c & 0xffffff;
    XDestroyImage(im);
}
static int toca_borda(int dir) {   /* borda direita (próxima) ou esquerda */
    tt_est_le(); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
    int w = tt_est_int("W"), h = tt_est_int("H");
    tt_toque(ox + (dir > 0 ? w - 40 : 40), oy + h / 2); tt_ms(300); return 1;
}
static int pos_cap_pag(int *c, int *p) { tt_est_le(); *c = tt_est_int("cap"); *p = tt_est_int("pag"); return 1; }

static void roda(void) {
    char det[600]; int c, p, esc; unsigned long h1, h2; unsigned cen;
    app = abre(NULL, NULL);
    tt_passo("L1", "estante mostra os 2 livros da pasta", tt_est_int("livros") == 3 && item_de("Livro de teste") >= 0 && item_de("Quadrinho") >= 0, "livros=%s", tt_est("livros"));
    tt_calibra(tt_W / 2, tt_H - 20);
    tt_est_le(); int r = alvos_pequenos(det, sizeof det);
    tt_passo("L2", "alvos ≥ 44 px na estante", r == 0, "%s", det);
    tt_png("estante");
    tt_passo_fantasma("L2b", "um livro da estante", 100, 200, "tela", "estante", volta_estante, 0);   /* 23/12: est_toque_eh_clique (o toque curto é o L3) */
    /* abrir o EPUB */
    double t0 = tt_agora(); toca(item_de("Livro de teste")); int abriu = tt_espera("tela", "leitor", 15000); double dt = tt_agora() - t0;
    tt_ms(600); tt_est_le();
    Window wj[2]; XWindowAttributes wa; int cheia = tt_janelas_classe("livros", wj, 2) == 1 && XGetWindowAttributes(tt_d, wj[0], &wa) && wa.width == tt_W && wa.height == tt_H;
    tt_passo("L3", "abre o EPUB em tela cheia, no começo, com várias páginas", abriu && cheia && tt_est_int("cap") == 0 && tt_est_int("pag") == 0 && tt_est_int("pags") >= 2 && tt_est_int("caps") == 3,
             "%.1f s; janela %dx%d; cap %s/%s pág %s/%s", dt, wa.width, wa.height, tt_est("cap"), tt_est("caps"), tt_est("pag"), tt_est("pags"));
    tela_info(&esc, &h1, &cen);
    tt_png("pagina1");
    tt_passo("L4", "página desenhada: texto na tela", esc > 300, "%d pontos escuros", esc);
    toca_borda(1); pos_cap_pag(&c, &p); tela_info(&esc, &h2, &cen);
    tt_passo("L5", "tocar na borda direita vira para a próxima (e a tela muda)", c == 0 && p == 1 && h1 != h2, "cap %d pág %d", c, p);
    toca_borda(-1); pos_cap_pag(&c, &p);
    tt_passo("L6", "borda esquerda volta", c == 0 && p == 0, "cap %d pág %d", c, p);
    { tt_est_le(); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); int w = tt_est_int("W"), hh = tt_est_int("H");
      tt_arrasta(ox + w * 2 / 3, oy + hh / 2, ox + w / 4, oy + hh / 2 + 10, 300); pos_cap_pag(&c, &p); int a1 = p;
      tt_arrasta(ox + w / 4, oy + hh / 2, ox + w * 2 / 3, oy + hh / 2 - 10, 300); pos_cap_pag(&c, &p);
      tt_passo("L7", "arrastar para a esquerda vira; para a direita volta", a1 == 1 && p == 0, "depois do 1º arrasto pág %d, do 2º pág %d", a1, p); }
    /* até o capítulo 2 */
    int pags = tt_est_int("pags"); for (int i = 0; i < pags; i++) toca_borda(1);
    pos_cap_pag(&c, &p);
    tt_passo("L8", "depois da última página do capítulo vem o capítulo 2", c == 1 && p == 0, "cap %d pág %d (cap. 1 tinha %d págs.)", c, p, pags);
    toca_borda(-1); pos_cap_pag(&c, &p);
    tt_passo("L9", "voltar do começo do cap. 2 cai na última do cap. 1", c == 0 && p == pags - 1, "cap %d pág %d", c, p);
    toca_borda(1); toca_borda(1); toca_borda(1); pos_cap_pag(&c, &p); long marca = atol(tt_est("marca")); int pags2 = tt_est_int("pags");
    /* barra e letra */
    { tt_est_le(); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); tt_toque(ox + tt_est_int("W") / 2, oy + tt_est_int("H") / 2); }
    tt_espera("barra", "1", 2000); tt_png("barra");
    r = alvos_pequenos(det, sizeof det);
    tt_passo("L10", "tocar no meio abre a barra (alvos ≥ 44 px)", tt_est_int("barra") == 1 && r == 0, "barra=%s%s", tt_est("barra"), det);
    int letra0 = tt_est_int("letra");
    toca(12); tt_ms(800); tt_est_le();
    int c2 = tt_est_int("cap"), p2 = tt_est_int("pag"), pags3 = tt_est_int("pags");
    tt_passo("L11", "A+ aumenta a letra, repagina (mais páginas) e fica no mesmo capítulo", tt_est_int("letra") > letra0 && pags3 > pags2 && c2 == c && p2 >= p, "letra %d → %s; págs. %d → %d; cap %d pág %d → cap %d pág %d", letra0, tt_est("letra"), pags2, pags3, c, p, c2, p2);
    tt_png("letra-maior");
    toca(11); tt_ms(800); tt_est_le();
    tt_passo("L12", "A− volta à letra e à mesma página (marcador)", tt_est_int("letra") == letra0 && tt_est_int("pag") == p && atol(tt_est("marca")) == marca, "letra %s pág %s (era %d)", tt_est("letra"), tt_est("pag"), p);
    /* voltar à estante */
    toca(10); tt_espera("tela", "estante", 3000); tt_ms(300); tt_est_le();
    double pc = pct_de("Livro de teste");
    tt_passo("L13", "‹ Estante volta; o livro mostra o % lido e fica em cima", pc > 0.3 && pc < 0.7 && strstr(tt_est_buf, "item 100 Livro de teste") != NULL && !tt_est_int("tela_cheia"), "%.0f%% lido", pc * 100);
    char *pf = tt_le_arq(POSF);
    tt_passo("L14", "posição gravada no arquivo de posições", pf && strstr(pf, "Livro_de_teste.epub"), "%s", pf ? "gravado" : "sem arquivo");
    free(pf);
    /* reabrir no mesmo lugar */
    tt_encerra(app); app = abre(NULL, NULL);
    toca(item_de("Livro de teste")); tt_espera("tela", "leitor", 15000); pos_cap_pag(&c2, &p2);
    tt_passo("L15", "fechar e abrir de novo: continua de onde parou", c2 == c && p2 == p, "cap %d pág %d (era cap %d pág %d)", c2, p2, c, p);
    /* repouso no leitor */
    tt_ms(16000);   /* passa o prazo de gravar a posição */
    long c1 = tt_cpu_ticks(app), f1 = tt_forks(); tt_ms(10000); long cc2 = tt_cpu_ticks(app), f2 = tt_forks(), rss = tt_rss_kb(app);
    tt_passo("L16", "repouso lendo: CPU ~0 em 10 s, RAM moderada", cc2 - c1 <= 2 && rss > 0 && rss < 40000, "CPU %ld tiques, RSS %ld KB, forks +%ld", cc2 - c1, rss, f2 - f1);
    /* 0.2: ☰ Sumário e 🔍 Buscar */
    {
        tt_est_le(); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); tt_toque(ox + tt_est_int("W") / 2, oy + tt_est_int("H") / 2);
        tt_espera("barra", "1", 2000); pos_cap_pag(&c, &p);
        toca(15); tt_espera("painel", "sumario", 3000); tt_ms(300); tt_est_le();
        char t1[80] = ""; const char *l = strstr(tt_est_buf, "\nsum 1000 "); if (l) sscanf(l + 10, "%*d %*d %*d %79[^\n]", t1);
        r = alvos_pequenos(det, sizeof det);
        tt_passo("L23", "☰ Sumário mostra o índice do livro (NCX) e marca o capítulo atual", !strcmp(tt_est("painel"), "sumario") && tt_est_int("sumario") == 3 && !tt_est_int("sum_caps") && !strcmp(t1, "Primeiro: A brisa") && tt_est_int("sum_atual") == c && r == 0,
                 "itens=%s 1º=«%s» atual=%s (cap %d)%s", tt_est("sumario"), t1, tt_est("sum_atual"), c, det);
        tt_png("sumario");
        toca(1002); tt_espera("painel", "nenhum", 3000); tt_ms(300); pos_cap_pag(&c2, &p2);
        tt_passo("L24", "tocar num item do sumário vai ao capítulo", c2 == 2 && p2 == 0 && !tt_est_int("barra"), "cap %d pág %d barra=%s", c2, p2, tt_est("barra"));
        tt_est_le(); tt_toque(ox + tt_est_int("W") / 2, oy + tt_est_int("H") / 2); tt_espera("barra", "1", 2000);
        toca(16); tt_espera("painel", "busca", 3000); toca(31); tt_ms(300); tt_digita("Zeppelin"); tt_ms(300); toca(32);
        double fim = tt_agora() + 40; do { tt_ms(300); tt_est_le_bruto(); } while ((tt_est_int("buscando") || strcmp(tt_est("termo"), "Zeppelin")) && tt_agora() < fim);
        tt_est_le(); r = alvos_pequenos(det, sizeof det);
        const char *r1 = strstr(tt_est_buf, "\nres 3000 "); int rc = -1; char lin[200] = ""; if (r1) sscanf(r1 + 10, "%d %*d %*d %199[^\n]", &rc, lin);
        tt_passo("L25", "🔍 busca no livro todo (sem diferença de maiúsculas): 3 ocorrências, com o trecho da linha", tt_est_int("ocorrencias") == 3 && tt_est_int("resultados") >= 2 && rc == 1 && strstr(lin, "zeppelin") && r == 0,
                 "ocorrências=%s resultados=%s 1º: cap %d «%.60s»%s", tt_est("ocorrencias"), tt_est("resultados"), rc + 1, lin, det);
        tt_png("busca");
        toca(3000); tt_espera("painel", "nenhum", 3000); tt_ms(500); tt_est_le();
        tt_passo("L26", "tocar no resultado abre a página com a palavra realçada", tt_est_int("cap") == 1 && tt_est_int("realces") >= 1, "cap %s pág %s realces=%s", tt_est("cap"), tt_est("pag"), tt_est("realces"));
        tt_png("realce");
        pos_cap_pag(&c, &p);   /* o lugar guardado agora é este (L20 confere) */
    }
    /* CBZ */
    { tt_est_le(); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); tt_toque(ox + tt_est_int("W") / 2, oy + tt_est_int("H") / 2); }
    tt_espera("barra", "1", 2000); toca(10); tt_espera("tela", "estante", 3000);
    toca(item_de("Quadrinho")); tt_espera("tela", "leitor", 10000); tt_ms(500);
    tela_info(&esc, &h1, &cen); unsigned c_1 = cen;
    toca_borda(1); tela_info(&esc, &h1, &cen); unsigned c_2 = cen; tt_png("cbz-2");
    toca_borda(1); tela_info(&esc, &h1, &cen); unsigned c_3 = cen; tt_est_le();
    int vermelho = (c_1 >> 16 & 255) > 150 && (c_1 >> 8 & 255) < 80, verde = (c_2 >> 8 & 255) > 120 && (c_2 >> 16 & 255) < 80, azul = (c_3 & 255) > 150 && (c_3 >> 16 & 255) < 80;
    tt_passo("L17", "CBZ: 3 páginas com as cores certas (vermelha, verde, azul), sem A−/A+", vermelho && verde && azul && tt_est_int("pags") == 3 && tt_est_int("reflui") == 0, "cores %06x %06x %06x págs %s", c_1, c_2, c_3, tt_est("pags"));
    /* arquivo estragado */
    { tt_est_le(); int ox = 0, oy = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy); tt_toque(ox + tt_est_int("W") / 2, oy + tt_est_int("H") / 2); }
    tt_espera("barra", "1", 2000); toca(10); tt_espera("tela", "estante", 3000);
    toca(item_de("Estragado")); tt_ms(1500); tt_est_le();
    tt_passo("L18", "arquivo estragado: avisa e continua na estante (sem travar)", !strcmp(tt_est("tela"), "estante") && tt_est("aviso")[0] && tt_vivo(app), "aviso=«%s»", tt_est("aviso"));
    /* instância única e argumento */
    Window ws[8]; int nw0 = tt_janelas_classe("livros", ws, 8);
    char *argv[] = {BIN, NULL}; pid_t p3 = tt_lanca(argv, NULL); int saiu = 0;
    for (int i = 0; i < 60 && !saiu; i++) { if (waitpid(p3, NULL, WNOHANG) == p3) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p3);
    int nw1 = tt_janelas_classe("livros", ws, 8);
    tt_passo("L19", "abrir de novo (sem arquivo) não cria 2ª janela", saiu && nw0 == 1 && nw1 == 1, "saiu=%d janelas %d → %d", saiu, nw0, nw1);
    tt_encerra(app);
    app = abre(NULL, EPUB); tt_espera("tela", "leitor", 15000); pos_cap_pag(&c2, &p2);
    tt_passo("L20", "livros <arquivo> abre direto no livro, no lugar guardado", !strcmp(tt_est("tela"), "leitor") && c2 == c && p2 == p, "tela=%s cap %d pág %d", tt_est("tela"), c2, p2);
    toca_borda(1); toca_borda(1); pos_cap_pag(&c2, &p2);
    int ms = tt_encerra(app); app = 0;
    char *pf2 = tt_le_arq(POSF); char quer[64]; snprintf(quer, sizeof quer, "\t%d\t%d\t", c2, p2);
    tt_passo("L21", "SIGTERM grava a posição e sai rápido", ms >= 0 && ms < 1500 && pf2 && strstr(pf2, quer), "%d ms; quer «cap %d pág %d»", ms, c2, p2);
    free(pf2);
    app = abre("en", NULL);
    Window wn[4]; char *nome = NULL;
    if (tt_janelas_classe("livros", wn, 4)) XFetchName(tt_d, wn[0], &nome);
    tt_passo("L22", "idioma en: título \"Books\"", nome && !strcmp(nome, "Books"), "título=«%s»", nome ? nome : "");
    if (nome) XFree(nome);
    tt_encerra(app); app = 0;
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    if (tt_W < tt_H) { tt_pula("R1", "retrato (giro)", "a tela já está em retrato: a rodada inteira acima já foi em retrato"); return; }
    if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela"); return; }
    char antes[32] = "normal"; { tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null"); FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); } }
    tt_roda_limpo("gira-tela direita >/dev/null 2>&1"); tt_ms(4000);
    { XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height; }
    tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    app = abre(NULL, EPUB); tt_espera("tela", "leitor", 15000); tt_ms(500); tt_est_le();
    int esc; unsigned long h; unsigned cen; tela_info(&esc, &h, &cen);
    tt_passo("R1", "retrato: o livro repagina na tela em pé e mostra texto", tt_W < tt_H && tt_est_int("W") < tt_est_int("H") && esc > 300, "tela %dx%d, %d pontos escuros", tt_W, tt_H, esc);
    tt_png("retrato");
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
static char letra_antes[16];
static void restaura_letra(void) {   /* o teste mexe no livros_letra do estacao.conf: volta como estava */
    char c[200];
    if (letra_antes[0]) snprintf(c, sizeof c, "f=/mnt/sd/estacao.conf; [ -f $f ] || f=/tmp/estacao.conf; sed -i 's/^livros_letra=.*/livros_letra=%s/' $f", letra_antes);
    else snprintf(c, sizeof c, "for f in /mnt/sd/estacao.conf /tmp/estacao.conf; do [ -f $f ] && sed -i '/^livros_letra=/d' $f; done; true");
    tt_roda_limpo(c);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); restaura_letra(); _exit(2); }
int main(void) {
    if (!tt_inicia("livros")) return 1;
    snprintf(BIN, sizeof BIN, "%s", getenv("LIVROS_BIN") ? getenv("LIVROS_BIN") : "livros");
    snprintf(DADOS, sizeof DADOS, "%s/Livros", tt_dir); mkdir(DADOS, 0755); snprintf(POSF, sizeof POSF, "%s/posicoes", tt_dir);
    snprintf(EPUB, sizeof EPUB, "%s/Livro_de_teste.epub", DADOS); snprintf(CBZ, sizeof CBZ, "%s/Quadrinho.cbz", DADOS);
    cria_epub(); cria_cbz();
    { char e[400]; snprintf(e, sizeof e, "%s/Estragado.epub", DADOS); FILE *f = fopen(e, "w"); if (f) { fputs("isto não é um zip", f); fclose(f); } }
    { FILE *f = fopen("/mnt/sd/estacao.conf", "r"); if (!f) f = fopen("/tmp/estacao.conf", "r"); char l[200];
      while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "livros_letra=", 13)) snprintf(letra_antes, sizeof letra_antes, "%.*s", (int)strcspn(l + 13, "\n"), l + 13);
      if (f) fclose(f); }
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("livros", ja, 4)) { tt_anota("ERRO: o Livros já está aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    retrato();
    restaura_letra();
    return tt_resumo();
}
