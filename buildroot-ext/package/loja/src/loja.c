/*
 * loja 4.0 (21/12/2026): Loja de aplicativos da Brisa (Xlib + cairo, toque, maximizada abaixo da barra).
 * Novidades da 4.0 (pedido do Alan, docs/07 "Loja 4.0"):
 *   - busca no topo (nome, descrição e categoria; sem acento e sem maiúsculas; resultado enquanto digita; com erro de
 *     uma letra, "dood" → DOOM, vira "resultados aproximados"); o teclado abre com o campo à vista (fica no alto);
 *   - categorias em "chips" no alto (roláveis de lado): Início, Novidades, Atualizações, Instalados e as do catálogo;
 *   - cartões menores (ícone 48 px, era 60) em 2 colunas na paisagem: ~8 apps por tela (eram 4);
 *   - Início com a faixa "Novidades" (apps novos OU atualizados nos últimos 14 dias: max(adicionado, empacotado));
 *   - botão "Abrir" para o app instalado em dia (remover fica na página do app);
 *   - barra de progresso de verdade no download (tamanho do arquivo em cache/ ÷ bytes do catálogo, bibliotecas somadas);
 *   - leveza: ícones carregados só quando aparecem (e guardados já no tamanho do cartão); sem temporizador em repouso
 *     (select sem prazo; só há prazo com ação rodando ou aviso na tela).
 * Catálogo: <BASE>/cache/loja.lista (TSV, baixado pelo "lojactl atualizar"), o mesmo das versões anteriores:
 *   1 id 2 versão 3 nome 4 categoria 5 bytes 6 kb 7 sha256 8 arquivo 9 descrição 10 adicionado 11 depende 12 assinatura
 *   13 licença 14 site 15 desenvolvedor 16 compilado 17 empacotado   (categoria "Bibliotecas" não aparece)
 * Instalados: <BASE>/instalados/<id>.versao ("*" no fim = conteúdo novo no catálogo). Ícones: <BASE>/cache/icones/<id>.png.
 * Teste e prévia (sem tocar o sistema): LOJA_BASE (padrão /mnt/sd/loja; o lojactl também o usa), LOJACTL (caminho do
 * lojactl), LOJA_ESTADO=<arquivo> (estado + zonas para o loja-teste), LOJA_PNG=<arquivo> (prévia sem X).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <ctype.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"
#include "busca.h"

#define SD_MARCA "/mnt/sd/lost+found"
static char BASE[200] = "/mnt/sd/loja", LOGA[240] = "/tmp/loja-acao.log";
static const char *LOJACTL = "lojactl";
#define MAX 256
#define NOV_DIAS 14
#define NOV_MAX 12
#define CARD_H 76      /* cartão do app (era 92 com ícone 60) */
#define GAP 8
#define ICO 48         /* ícone na lista (era 60) */
#define BW 100         /* botão do cartão */
#define BH 44
#define TILE_W 94
#define TILE_H 104
#define BAN_H 76
#define TOPO (W < 600 ? 112 : 60)   /* cabeçalho; retrato: 2 fileiras (marca + busca) */
enum { Z_BUSCA = 1, Z_LIMPA, Z_ATUALIZA, Z_CONF, Z_TUDO, Z_VOLTAR, Z_ABRIR, Z_ACAO, Z_REMOVER, Z_LISTA, Z_CHIPS, Z_VER_NOV,
       Z_DET, Z_CHIP = 100, Z_CARD = 200, Z_BTN = 400, Z_NOV = 600 };
enum { A_INICIO, A_NOV, A_ATUAL, A_INST, A_FIXAS };

typedef struct {
    char id[48], ver[64], nome[64], cat[32], desc[400], inst[64], dep[200], lic[96], site[128], dev[64], arq[128], ass[72];
    long bytes, kb; time_t adic, comp, emp;
    cairo_surface_t *ico; int ico_tent;          /* ícone sob demanda, já em ICO px */
    int exec_ok; char exec[220];                 /* -1 = não conferido; comando do "Abrir" */
    char dnome[64], dcat[64], *dobra;            /* dobrados (sem acento/minúsculas) para a busca */
    int pont;
} Item;
static Item it[MAX]; static int n;
/* Abrir com dois toques (23/12, estacao.h): o 1º toque no cartão/novidade/botão marca o app, o 2º no mesmo app abre (chave = índice em it[]) */
static EstMarca mc = EST_MARCA_VAZIA;
#define MAXB 96
static struct { char id[48], arq[128], ass[72]; long bytes, kb; } bib[MAXB]; static int nbib;
static int vis[MAX], nvis, nov[NOV_MAX], nnov, aprox;
static char abas[40][32]; static int nabas, aba, ncont[40];
static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rolagem, rol_max, rol_chips, rol_chips_max, det = -1, rol_det, rol_det_max;
static cairo_surface_t *det_ico; static char det_ico_id[48];
static char busca[128]; static int foco_busca, teclado_vis;
static pid_t filho; static char acao_id[48], acao_verbo[24], msg[200], ao_vivo[200];
static double msg_ate;                            /* aviso some sozinho (prazo único, não é temporizador) */
static int todos_i, todos_t; static char todos_nome[64];
static unsigned fase;
static double prog = -1; static long prog_feito, prog_total;   /* download: 0..1; -1 = sem medida */
static int prog_cur;
#define MAXFILA 32
static char fila_verbo[MAXFILA][12], fila_id[MAXFILA][48]; static int nfila;
static int na_fila(const char *id) { for (int i = 0; i < nfila; i++) if (!strcmp(fila_id[i], id)) return i; return -1; }
static int tem_sd, cat_fixa; static char aviso_fixo[200];
static volatile sig_atomic_t sair;
/* avisos que chegam por "loja --aviso" (de scripts): em português, traduzidos aqui pelo catálogo da loja */
static const char *AVISOS_DE_FORA[] __attribute__((unused)) = {N_("Nenhum navegador instalado: escolha um e toque em Instalar.")};

static double agora(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec / 1e6; }
static void aviso(const char *s) { snprintf(msg, sizeof msg, "%s", s); msg_ate = agora() + 6; }

/* ---------- desenho: utilidades ---------- */
static void hex(const char *s, double a) { est_cor(cr, s, a); }
static void ret(double x, double y, double w, double h, double r) { est_ret(cr, x, y, w, h, r); }
/* texto cortado com "…" se passar de maxw; alinh 0 esq, 1 centro, 2 dir; devolve a largura */
/* F6 (24/12): antes do "…", tenta a abreviação do idioma (est_curto, como o est_rotulo); não encolhe (a 100% sai igual
   ao de sempre) e anota a caixa no EST_TEXTO_LOG (texto-apps) */
static double texto(const char *s, double x, double y, double tam, int negrito, double maxw, int alinh) {
    char base[256], b[260]; snprintf(base, sizeof base, "%s", s); snprintf(b, sizeof b, "%s", base);
    tam *= EST_FONTE;
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam);
    cairo_text_extents_t te; cairo_text_extents(cr, b, &te);
    int abr = 0, cortou = 0;
    if (maxw > 0 && te.x_advance > maxw)
        for (int n = 1; n <= 2; n++) { const char *k = est_curto(s, n); if (!k) break;
            snprintf(base, sizeof base, "%s", k); snprintf(b, sizeof b, "%s", k); cairo_text_extents(cr, b, &te); abr = 1;
            if (te.x_advance <= maxw) break; }
    size_t l = strlen(base);
    while (maxw > 0 && te.x_advance > maxw && l > 1) {
        do l--; while (l > 0 && (base[l] & 0xC0) == 0x80);
        base[l] = 0; snprintf(b, sizeof b, "%s…", base); cairo_text_extents(cr, b, &te); cortou = 1;
    }
    double x0 = alinh == 1 ? x - te.x_advance / 2 : alinh == 2 ? x - te.x_advance : x;
    cairo_move_to(cr, x0, y); cairo_show_text(cr, b); cairo_new_path(cr);
    if (est_tlog_ok) est_tlog(cr, b, x0, y, te.x_advance, tam, cortou, abr, est_piso(tam)); else if (cortou) EST_TEXTO_CORTES++;
    return te.x_advance;
}
static double larg(const char *s, double tam, int negrito) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(cr, s, &te); return te.x_advance;
}
static const char *cor_de(const char *s) { const char *g, *c; if (est_categoria(s, &g, &c)) return c; return est_cor_de(s); }
/* etiqueta (pílula pequena): fundo translúcido da cor + texto na cor; devolve a largura */
static double etiqueta(const char *txt, double x, double y, const char *cor) {
    double w = larg(txt, 10, 1) + 12;
    hex(cor, T.escuro ? 0.28 : 0.14); ret(x, y, w, 17, 8.5); cairo_fill(cr);
    hex(cor, 1); texto(txt, x + 6, y + 12.5, 10, 1, 0, 0);
    return w;
}
/* kb < 1 (22/12: pacote com poucos bytes instalados saía "0 KB"): usa os bytes do download, arredondados para cima */
static void tamanho_b(long kb, long bytes, char *s, size_t n_) {
    if (kb < 1 && bytes > 0) kb = (bytes + 1023) / 1024;
    if (kb >= 1024) snprintf(s, n_, "%.1f MB", kb / 1024.0); else snprintf(s, n_, "%ld KB", kb);
    if (strcmp(idioma_atual(), "en")) for (char *p = s; *p; p++) if (*p == '.') *p = ',';
}
static void tamanho(long kb, char *s, size_t n_) { tamanho_b(kb, 0, s, n_); }
static void lupa(double cx, double cy, const char *cor) {
    hex(cor, 1); cairo_set_line_width(cr, 2.2); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_new_path(cr); cairo_arc(cr, cx - 2, cy - 2, 7, 0, 2 * M_PI); cairo_stroke(cr);
    cairo_move_to(cr, cx + 3, cy + 3); cairo_line_to(cr, cx + 8, cy + 8); cairo_stroke(cr);
}
static void xis(double cx, double cy, double r, const char *cor) {
    hex(cor, 1); cairo_set_line_width(cr, 2.4); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, cx - r, cy - r); cairo_line_to(cr, cx + r, cy + r); cairo_move_to(cr, cx + r, cy - r); cairo_line_to(cr, cx - r, cy + r); cairo_stroke(cr);
}
/* zona recortada à faixa visível do conteúdo (cartão meio coberto pelo cabeçalho não pega toque fora dele) */
static double zc0 = 0, zc1 = 1e9;
static void zona_c(double x, double y, double w, double h, int id) {
    double a = y > zc0 ? y : zc0, b = y + h < zc1 ? y + h : zc1;
    if (b - a >= 16) zona(x, a, w, b - a, id);
}

/* ---------- catálogo ---------- */
static void le_versao_inst(Item *a) {
    char p[300]; snprintf(p, sizeof p, "%s/instalados/%s.versao", BASE, a->id);
    a->inst[0] = 0; FILE *f = fopen(p, "r");
    if (f) { if (fgets(a->inst, sizeof a->inst, f)) a->inst[strcspn(a->inst, "\r\n")] = 0; fclose(f); }
}
static int pendente(const Item *a) { return a->inst[0] && strcmp(a->inst, a->ver); }
static time_t data_nov(const Item *a) { return a->emp > a->adic ? a->emp : a->adic; }
static int eh_nov(const Item *a) { time_t t = data_nov(a); return t && time(NULL) - t <= NOV_DIAS * 86400L; }
static int eh_novo(const Item *a) { return a->adic && time(NULL) - a->adic <= NOV_DIAS * 86400L; }   /* entrou há pouco */
static int na_aba(const Item *a, int c) {
    return c == A_INICIO || (c == A_INST && a->inst[0]) || (c == A_ATUAL && pendente(a)) || (c == A_NOV && eh_nov(a))
        || (c >= A_FIXAS && !strcmp(a->cat, abas[c]));
}
static int n_pend(void) { return ncont[A_ATUAL]; }
static int cmp_nome(const void *x, const void *y) { return strcmp(it[*(const int *)x].dnome, it[*(const int *)y].dnome); }
static int cmp_nov(const void *x, const void *y) {
    time_t a = data_nov(&it[*(const int *)x]), b = data_nov(&it[*(const int *)y]); return (b > a) - (b < a);
}
static int cmp_pont(const void *x, const void *y) {
    const Item *a = &it[*(const int *)x], *b = &it[*(const int *)y];
    return a->pont != b->pont ? b->pont - a->pont : strcmp(a->dnome, b->dnome);
}
/* busca (22/12): as regras ficaram em package/comum/busca.h, que o Menu iniciar 3.0 também usa */
static int pontua(const Item *a, char pal[][64], int np, int aproximado) { return bu_pontua(a->dnome, a->dcat, a->dobra, pal, np, aproximado); }
static void filtra(void) {
    for (int c = 0; c < nabas; c++) ncont[c] = 0;
    for (int i = 0; i < n; i++) for (int c = 0; c < nabas; c++) if (na_aba(&it[i], c)) ncont[c]++;
    if (ncont[A_NOV] > NOV_MAX) ncont[A_NOV] = NOV_MAX;
    nvis = 0; aprox = 0; nnov = 0;
    if (busca[0]) {   /* busca: em todos os apps, por relevância */
        char pal[BU_MAXPAL][64]; int np = bu_palavras(busca, pal, BU_MAXPAL);
        for (int pass = 0; pass < 2 && !nvis && np; pass++) {
            for (int i = 0; i < n; i++) if ((it[i].pont = pontua(&it[i], pal, np, pass))) vis[nvis++] = i;
            if (pass && nvis) aprox = 1;
        }
        qsort(vis, nvis, sizeof(int), cmp_pont);
    } else {
        for (int i = 0; i < n; i++) if (na_aba(&it[i], aba)) vis[nvis++] = i;
        if (aba == A_NOV) { qsort(vis, nvis, sizeof(int), cmp_nov); if (nvis > NOV_MAX) nvis = NOV_MAX; }
        else qsort(vis, nvis, sizeof(int), cmp_nome);
        if (aba == A_INICIO) {
            int t[MAX], k = 0; for (int i = 0; i < n; i++) if (eh_nov(&it[i])) t[k++] = i;
            qsort(t, k, sizeof(int), cmp_nov); nnov = k > NOV_MAX ? NOV_MAX : k; memcpy(nov, t, sizeof(int) * nnov);
        }
    }
}
/* nome e descrição no idioma atual (loja-<código>.lista: id<TAB>nome<TAB>descrição), se houver */
static void traduz_catalogo(void) {
    if (!strcmp(idioma_atual(), "pt")) return;
    char p[300], l[1024]; snprintf(p, sizeof p, "%s/cache/loja-%s.lista", BASE, idioma_atual());
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; char *nm = strchr(l, '\t'); if (!nm) continue; *nm++ = 0;
        char *ds = strchr(nm, '\t'); if (ds) *ds++ = 0;
        for (int i = 0; i < n; i++) if (!strcmp(it[i].id, l)) {
            if (*nm) snprintf(it[i].nome, sizeof it[i].nome, "%s", nm);
            if (ds && *ds) snprintf(it[i].desc, sizeof it[i].desc, "%s", ds);
            break;
        }
    }
    fclose(f);
}
static void dobra_item(Item *a) {
    tu_dobra(a->nome, a->dnome, sizeof a->dnome);
    char c[128]; snprintf(c, sizeof c, "%s %s", a->cat, _(a->cat)); tu_dobra(c, a->dcat, sizeof a->dcat);
    size_t l = strlen(a->nome) + strlen(a->desc) + strlen(a->id) + 8; char *t = malloc(l);
    free(a->dobra); a->dobra = NULL;
    if (t) { snprintf(t, l, "%s %s %s", a->nome, a->desc, a->id); a->dobra = malloc(l); if (a->dobra) tu_dobra(t, a->dobra, l); free(t); }
}
static void carrega(void) {
    est_marca_limpa(&mc);   /* o catálogo novo pode mudar os índices */
    /* os ícones já carregados continuam (mesmo id e mesma assinatura): recarregar o catálogo não relê PNGs */
    static struct { char id[48], ass[72]; cairo_surface_t *ico; } velho[MAX]; int nv = 0;
    for (int i = 0; i < n; i++) {
        if (it[i].ico) { snprintf(velho[nv].id, 48, "%s", it[i].id); snprintf(velho[nv].ass, 72, "%s", it[i].ass); velho[nv++].ico = it[i].ico; }
        free(it[i].dobra); it[i].dobra = NULL;
    }
    n = 0; nbib = 0;
    tem_sd = getenv("LOJA_BASE") ? access(BASE, F_OK) == 0 : access(SD_MARCA, F_OK) == 0;
    snprintf(abas[A_INICIO], 32, N_("Início")); snprintf(abas[A_NOV], 32, N_("Novidades"));   /* chaves em pt; tela: _(abas[i]) */
    snprintf(abas[A_ATUAL], 32, N_("Atualizações")); snprintf(abas[A_INST], 32, N_("Instalados")); nabas = A_FIXAS;
    char p[300]; snprintf(p, sizeof p, "%s/cache/loja.lista", BASE);
    FILE *f = fopen(p, "r"); char l[2048];
    if (f) {
        while (n < MAX && fgets(l, sizeof l, f)) {
            l[strcspn(l, "\r\n")] = 0; char *c[20] = {0}; int k = 0; char *q = l;
            while (k < 20) { c[k++] = q; char *t = strchr(q, '\t'); if (!t) break; *t = 0; q = t + 1; }
            if (k < 9) continue;
            if (!strcmp(c[3], "Bibliotecas")) {
                if (nbib < MAXB) { snprintf(bib[nbib].id, sizeof bib[0].id, "%s", c[0]); bib[nbib].bytes = atol(c[4]); bib[nbib].kb = atol(c[5]);
                                   snprintf(bib[nbib].arq, sizeof bib[0].arq, "%s", c[7]); snprintf(bib[nbib].ass, sizeof bib[0].ass, "%s", k >= 12 ? c[11] : ""); nbib++; }
                continue;
            }
            Item *a = &it[n]; memset(a, 0, sizeof *a); a->exec_ok = -1;
            snprintf(a->id, sizeof a->id, "%s", c[0]); snprintf(a->ver, sizeof a->ver, "%s", c[1]);
            snprintf(a->nome, sizeof a->nome, "%s", c[2]); snprintf(a->cat, sizeof a->cat, "%s", c[3]);
            a->bytes = atol(c[4]); a->kb = atol(c[5]); snprintf(a->arq, sizeof a->arq, "%s", c[7]); snprintf(a->desc, sizeof a->desc, "%s", c[8]);
            a->adic = k >= 10 ? atol(c[9]) : 0;
            if (k >= 11 && strcmp(c[10], "-")) { snprintf(a->dep, sizeof a->dep, "%s", c[10]); for (char *z = a->dep; *z; z++) if (*z == ',') *z = ' '; }
            if (k >= 12) snprintf(a->ass, sizeof a->ass, "%s", c[11]);
            if (k >= 13 && strcmp(c[12], "-")) snprintf(a->lic, sizeof a->lic, "%s", c[12]);
            if (k >= 14 && strcmp(c[13], "-")) snprintf(a->site, sizeof a->site, "%s", c[13]);
            if (k >= 15 && strcmp(c[14], "-")) snprintf(a->dev, sizeof a->dev, "%s", c[14]);
            if (k >= 16) a->comp = atol(c[15]);
            if (k >= 17) a->emp = atol(c[16]);
            for (int j = 0; j < nv; j++) if (velho[j].ico && !strcmp(velho[j].id, a->id) && !strcmp(velho[j].ass, a->ass)) { a->ico = velho[j].ico; velho[j].ico = NULL; a->ico_tent = 1; }
            le_versao_inst(a);
            int existe = 0; for (int j = A_FIXAS; j < nabas; j++) if (!strcmp(abas[j], a->cat)) existe = 1;
            if (!existe && nabas < 40) snprintf(abas[nabas++], 32, "%s", a->cat);
            n++;
        }
        fclose(f);
    }
    for (int j = 0; j < nv; j++) if (velho[j].ico) cairo_surface_destroy(velho[j].ico);
    traduz_catalogo();
    for (int i = 0; i < n; i++) dobra_item(&it[i]);
    /* categorias na ordem alfabética (no idioma da tela) */
    for (int i = A_FIXAS; i < nabas; i++) for (int j = i + 1; j < nabas; j++) {
        char x1[64], x2[64]; tu_dobra(_(abas[i]), x1, sizeof x1); tu_dobra(_(abas[j]), x2, sizeof x2);
        if (strcmp(x2, x1) < 0) { char t[32]; memcpy(t, abas[i], 32); memcpy(abas[i], abas[j], 32); memcpy(abas[j], t, 32); }
    }
    if (aba >= nabas) aba = A_INICIO;
    if (det >= n) det = -1;
    filtra();
}
/* ícone sob demanda, já no tamanho do cartão (o PNG original é solto na hora: ~9 KB por ícone em vez de ~20 KB) */
static cairo_surface_t *ico_de(Item *a) {
    if (a->ico || a->ico_tent) return a->ico;
    a->ico_tent = 1;
    char p[300]; snprintf(p, sizeof p, "%s/cache/icones/%s.png", BASE, a->id);
    cairo_surface_t *s = cairo_image_surface_create_from_png(p);
    if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(s); return NULL; }
    int iw = cairo_image_surface_get_width(s);
    cairo_surface_t *r = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, ICO, ICO); cairo_t *c = cairo_create(r);
    cairo_scale(c, (double)ICO / iw, (double)ICO / iw); cairo_set_source_surface(c, s, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_GOOD); cairo_paint(c);
    cairo_destroy(c); cairo_surface_destroy(s); a->ico = r; return r;
}
static void desenha_icone(Item *a, double x, double y, double tam, cairo_surface_t *orig) {
    cairo_surface_t *s = orig ? orig : ico_de(a);
    if (s) {
        double esc = tam / cairo_image_surface_get_width(s);
        cairo_save(cr); ret(x, y, tam, tam, tam * 0.22); cairo_clip(cr);
        cairo_translate(cr, x, y); cairo_scale(cr, esc, esc); cairo_set_source_surface(cr, s, 0, 0); cairo_paint(cr); cairo_restore(cr);
    } else {   /* sem ícone: caixa da categoria com a inicial */
        hex(cor_de(a->cat), 1); ret(x, y, tam, tam, tam * 0.22); cairo_fill(cr);
        char ini[8]; int k = 1; while (a->nome[k] && (a->nome[k] & 0xC0) == 0x80) k++;
        snprintf(ini, sizeof ini, "%.*s", k, a->nome); hex("#ffffff", 1); texto(ini, x + tam / 2, y + tam / 2 + tam * 0.16, tam * 0.42, 1, 0, 1);
    }
}
/* comando do atalho do app instalado (para "Abrir"): Exec= do .desktop que veio no pacote (guardado por item) */
static int exec_do_app(Item *a) {
    if (a->exec_ok >= 0) return a->exec_ok;
    char p[400], l[512]; a->exec[0] = 0; a->exec_ok = 0;
    snprintf(p, sizeof p, "%s/raiz/usr/share/applications/loja-%s.desktop", BASE, a->id);
    FILE *f = fopen(p, "r");
    if (!f) {   /* receitas SEM_DESKTOP: o .desktop vem pronto no pacote; procura na lista de arquivos instalados */
        snprintf(p, sizeof p, "%s/instalados/%s.lista", BASE, a->id); FILE *g = fopen(p, "r"); if (!g) return 0;
        while (!f && fgets(l, sizeof l, g)) {
            l[strcspn(l, "\r\n")] = 0; char *q = l; while (*q == '.' || *q == '/') q++;
            if (strstr(q, "usr/share/applications/") && strstr(q, ".desktop")) { snprintf(p, sizeof p, "%s/raiz/%s", BASE, q); f = fopen(p, "r"); }
        }
        fclose(g); if (!f) return 0;
    }
    while (fgets(l, sizeof l, f)) if (!strncmp(l, "Exec=", 5)) {
        l[strcspn(l, "\r\n")] = 0; snprintf(a->exec, sizeof a->exec, "%s", l + 5);
        char *pc = strchr(a->exec, '%'); if (pc) *pc = 0;
        break;
    }
    fclose(f); a->exec_ok = a->exec[0] != 0; return a->exec_ok;
}

/* ---------- estado das ações ---------- */
static int rodando_todos(void) { return filho && !strcmp(acao_verbo, "atualizar-todos"); }
static int atual_do_todos(const Item *a) { return rodando_todos() && todos_nome[0] && !strcmp(a->nome, todos_nome); }
typedef enum { B_INSTALAR, B_ATUALIZAR, B_ABRIR, B_REMOVER, B_RODANDO, B_FILA } TipoBotao;
static TipoBotao tipo_botao(Item *a, const char **rot, int lista) {
    if ((filho && !strcmp(acao_id, a->id)) || atual_do_todos(a)) {
        *rot = !strcmp(acao_verbo, "remover") ? _("Removendo") : rodando_todos() || pendente(a) ? _("Atualizando") : _("Instalando");
        return B_RODANDO;
    }
    if (na_fila(a->id) >= 0 || (rodando_todos() && pendente(a))) { *rot = _("Na fila"); return B_FILA; }
    if (!a->inst[0]) { *rot = _("Instalar"); return B_INSTALAR; }
    if (pendente(a)) { *rot = _("Atualizar"); return B_ATUALIZAR; }
    if (lista && exec_do_app(a)) { *rot = _("Abrir"); return B_ABRIR; }
    *rot = _("Remover"); return B_REMOVER;
}
/* progresso do download do app da ação: a lista do que vai ser baixado (bibliotecas que faltam + o app) é tirada
   uma vez, ao começar; depois só se mede o tamanho do arquivo em cache/ (o lojactl baixa um por vez, nessa ordem) */
static const char *prog_arq[24]; static long prog_tam[24]; static int prog_k;
static void prepara_progresso(const char *id) {
    prog_k = 0; prog = -1; prog_cur = -1;
    Item *a = NULL; for (int i = 0; i < n; i++) if (!strcmp(it[i].id, id)) a = &it[i];
    if (!a) return;
    char dp[200]; snprintf(dp, sizeof dp, "%s", a->dep);
    for (char *t = strtok(dp, " "); t && prog_k < 23; t = strtok(NULL, " "))
        for (int b = 0; b < nbib; b++) if (!strcmp(bib[b].id, t)) {
            char p[300], v[80] = ""; snprintf(p, sizeof p, "%s/instalados/%s.assinatura", BASE, t);   /* biblioteca em dia não baixa */
            FILE *f = fopen(p, "r"); if (f) { if (fgets(v, sizeof v, f)) v[strcspn(v, "\n")] = 0; fclose(f); }
            if (!bib[b].ass[0] || strcmp(v, bib[b].ass)) { prog_arq[prog_k] = bib[b].arq; prog_tam[prog_k++] = bib[b].bytes; }
        }
    prog_arq[prog_k] = a->arq; prog_tam[prog_k++] = a->bytes;
}
static void mede_progresso(void) {
    if (!filho || strcmp(acao_verbo, "instalar") || !prog_k) { prog = -1; return; }
    long tot = 0, feito = 0; for (int i = 0; i < prog_k; i++) tot += prog_tam[i];
    int cur = -1; long parcial = 0;
    for (int i = 0; i < prog_k; i++) {
        char p[400]; struct stat st; snprintf(p, sizeof p, "%s/cache/%s", BASE, prog_arq[i]);
        if (!stat(p, &st)) { cur = i; parcial = st.st_size; }
    }
    if (cur > prog_cur) prog_cur = cur;
    for (int i = 0; i < prog_cur && i < prog_k; i++) feito += prog_tam[i];
    if (cur >= 0 && cur == prog_cur) feito += parcial > prog_tam[cur] ? prog_tam[cur] : parcial;
    else if (prog_cur >= 0) feito += prog_tam[prog_cur];   /* o arquivo já saiu do cache: instalado */
    if (tot <= 0) { prog = -1; return; }
    prog_feito = feito; prog_total = tot; prog = (double)feito / tot; if (prog > 1) prog = 1;
}
/* botão em pílula; rodando = barra de progresso (determinada no download) ou listras animadas */
static void desenha_botao(double x, double y, double w, double h, TipoBotao t, const char *rot) {
    const char *cor = t == B_INSTALAR || t == B_ABRIR ? T.destaque : t == B_ATUALIZAR ? T.ok : t == B_REMOVER ? T.perigo : "#6c8098";
    if (t == B_REMOVER || t == B_FILA || t == B_ABRIR) { est_pilula(cr, x, y, w, h, rot, cor, 1, 14); return; }
    if (t == B_RODANDO) {
        int remove = !strcmp(acao_verbo, "remover");
        hex(remove ? T.perigo : T.destaque, 0.22); ret(x, y, w, h, h / 2); cairo_fill(cr);
        cairo_save(cr); ret(x, y, w, h, h / 2); cairo_clip(cr);
        if (prog >= 0 && !rodando_todos()) { hex(T.destaque, 1); cairo_rectangle(cr, x, y, w * prog, h); cairo_fill(cr); }
        else {
            hex(remove ? T.perigo : T.destaque, 0.55); cairo_set_line_width(cr, 9);
            double off = (fase % 6) * 4.0;
            for (double sx = x - h + off - 24; sx < x + w + h; sx += 24) { cairo_move_to(cr, sx, y + h); cairo_line_to(cr, sx + h, y); cairo_stroke(cr); }
        }
        cairo_restore(cr);
        char r[48];
        if (prog >= 0 && !rodando_todos()) snprintf(r, sizeof r, "%d%%", (int)(prog * 100 + 0.5));
        else snprintf(r, sizeof r, "%s%.*s", rot, (int)(fase / 2 % 4), "...");
        hex(T.escuro ? "#ffffff" : T.texto, 1); texto(r, x + w / 2, y + h / 2 + 5, 13.5, 1, w - 12, 1); return;
    }
    est_pilula(cr, x, y, w, h, rot, cor, 0, 14.5);
}

/* ---------- página do app ---------- */
static double quebra(const char *s, double x, double y, double tam, int negrito, double maxw, double lh, int desenhar) {
    char linha[512] = "", tent[600]; const char *p = s;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *fim = p; while (*fim && *fim != ' ') fim++;
        char pal[400]; int lp = fim - p; if (lp > 399) lp = 399; memcpy(pal, p, lp); pal[lp] = 0;
        snprintf(tent, sizeof tent, "%s%s%s", linha, linha[0] ? " " : "", pal);
        if (larg(tent, tam, negrito) <= maxw) { snprintf(linha, sizeof linha, "%s", tent); p = fim; continue; }
        if (linha[0]) { if (desenhar) texto(linha, x, y, tam, negrito, maxw, 0); y += lh; linha[0] = 0; continue; }
        int k = 0, ult = 0; char peca[400];
        while (pal[k]) { int t = 1; while (pal[k + t] && (pal[k + t] & 0xC0) == 0x80) t++;
            memcpy(peca, pal, k + t); peca[k + t] = 0; if (larg(peca, tam, negrito) > maxw && ult) break; k += t; ult = k; }
        memcpy(peca, pal, ult); peca[ult] = 0;
        if (desenhar) texto(peca, x, y, tam, negrito, maxw, 0);
        y += lh; p += ult;
    }
    if (linha[0]) { if (desenhar) texto(linha, x, y, tam, negrito, maxw, 0); y += lh; }
    return y;
}
static void data_txt(time_t t, char *s, size_t n_) {
    if (t <= 0) { snprintf(s, n_, "—"); return; }
    struct tm tm; localtime_r(&t, &tm); strftime(s, n_, "%d/%m/%Y", &tm);
}
static double info_linha(const char *rot, const char *val, double x, double y, double w, int desenhar) {
    if (!val || !*val) return y;
    int estreito = W < 600; double col = estreito ? 0 : 170;
    if (desenhar) { hex(T.texto2, 1); texto(rot, x, y, 12.5, 0, estreito ? w : col - 10, 0); }
    double yv = estreito ? y + 20 : y;
    if (desenhar) hex(T.texto, 1);
    return quebra(val, x + col, yv, 14, 0, w - col, 20, desenhar) + 8;
}
static void abre_det(int i) {
    det = i; rol_det = 0; rol_det_max = 0;
    if (det_ico && strcmp(det_ico_id, it[i].id)) { cairo_surface_destroy(det_ico); det_ico = NULL; }
    if (!det_ico) {   /* o PNG original só enquanto a página está aberta */
        char p[300]; snprintf(p, sizeof p, "%s/cache/icones/%s.png", BASE, it[i].id);
        cairo_surface_t *s = cairo_image_surface_create_from_png(p);
        if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) { det_ico = s; snprintf(det_ico_id, sizeof det_ico_id, "%s", it[i].id); } else cairo_surface_destroy(s);
    }
}
static void fecha_det(void) { det = -1; if (det_ico) { cairo_surface_destroy(det_ico); det_ico = NULL; } filtra(); }
static void desenha_det(void) {
    Item *a = &it[det];
    int estreito = W < 600; double m = estreito ? 14 : 24, cw = W - 2 * m, y = 60 + 16 - rol_det;
    char t[200], t2[64];
    zona(0, 60, W, H - 60, Z_DET);
    /* cabeçalho do app: ícone, nome, versão, etiquetas */
    double ic = estreito ? 72 : 88;
    est_cartao(cr, m, y, cw, ic + 28, 0);
    desenha_icone(a, m + 14, y + 14, ic, det_ico);
    double tx = m + 14 + ic + 16, tw = cw - (tx - m) - 14;
    hex(T.texto, 1); double yn = quebra(a->nome, tx, y + 34, estreito ? 19 : 22, 1, tw, estreito ? 24 : 28, 1);
    { char tm[32]; tamanho_b(a->kb, a->bytes, tm, sizeof tm); snprintf(t, sizeof t, _("versão %s · %s"), a->ver, tm); }
    hex(T.texto2, 1); texto(t, tx, yn + 2, 13, 0, tw, 0);
    double ex = tx, ey = yn + 12;
    est_icone_categoria(cr, a->cat, ex + 10, ey + 9, 20, 0); ex += 26;
    ex += etiqueta(_(a->cat), ex, ey + 1, cor_de(a->cat)) + 6;
    if (pendente(a)) ex += etiqueta(_("atualização disponível"), ex, ey + 1, T.ok) + 6;
    else if (a->inst[0]) ex += etiqueta(_("instalado"), ex, ey + 1, T.ok) + 6;
    if (eh_nov(a) && ex - tx < tw - 60) etiqueta(eh_novo(a) ? _("NOVO") : _("ATUALIZADO"), ex, ey + 1, "#e07a2e");
    y += ic + 28 + 14;
    /* botões grandes: Abrir / Instalar ou Atualizar / Remover */
    const char *rot; TipoBotao tb = tipo_botao(a, &rot, 0);
    int pode_abrir = a->inst[0] && tb != B_RODANDO && exec_do_app(a);
    int nb = 0, ids[3]; const char *rots[3]; TipoBotao tps[3];
    if (pode_abrir) { ids[nb] = Z_ABRIR; rots[nb] = _("Abrir"); tps[nb++] = B_INSTALAR; }
    if (!a->inst[0] || tb == B_ATUALIZAR || tb == B_RODANDO || tb == B_FILA) { ids[nb] = Z_ACAO; rots[nb] = rot; tps[nb++] = tb; }
    if (a->inst[0] && tb != B_RODANDO && tb != B_FILA) { ids[nb] = Z_REMOVER; rots[nb] = _("Remover"); tps[nb++] = B_REMOVER; }
    double gap = 14, bw = (cw - gap * (nb - 1)) / nb; if (bw > 240) bw = 240;
    double bx = m + (cw - (bw * nb + gap * (nb - 1))) / 2;
    for (int i = 0; i < nb; i++) {
        double x = bx + i * (bw + gap);
        if (tps[i] == B_REMOVER) est_pilula(cr, x, y, bw, 50, rots[i], T.perigo, 1, 16);
        else if (tps[i] == B_RODANDO) desenha_botao(x, y, bw, 50, tps[i], rots[i]);
        else desenha_botao(x, y, bw, 50, tps[i], rots[i]);
        zona(x, y, bw, 50, ids[i]);
    }
    y += 50 + 14;
    if (tb == B_RODANDO) {   /* linha de andamento sob os botões */
        char a1[32], a2[32];
        if (prog >= 0 && !rodando_todos()) { tamanho(prog_feito / 1024, a1, sizeof a1); tamanho(prog_total / 1024, a2, sizeof a2);
            snprintf(t, sizeof t, prog >= 1 ? _("Instalando... (%s)") : _("Baixando %s de %s"), prog >= 1 ? a2 : a1, a2); }
        else snprintf(t, sizeof t, "%s", ao_vivo[0] ? ao_vivo : msg);
        hex(T.texto2, 1); texto(t, m + cw / 2, y + 6, 12.5, 0, cw, 1); y += 22;
    }
    y += 8;
    hex(T.texto, 1); texto(_("Sobre este app"), m + 4, y, 16, 1, cw, 0); y += 12;
    double hdesc = quebra(a->desc, 0, 0, 14.5, 0, cw - 32, 22, 0);
    est_cartao(cr, m, y, cw, hdesc + 24, 0);
    hex(T.texto, 1); quebra(a->desc, m + 16, y + 28, 14.5, 0, cw - 32, 22, 1);
    y += hdesc + 24 + 26;
    hex(T.texto, 1); texto(_("Informações"), m + 4, y, 16, 1, cw, 0); y += 12;
    double iy0 = y, ix = m + 16, iw = cw - 32;
    for (int passo = 0; passo < 2; passo++) {   /* 1ª passada mede, 2ª desenha por cima do cartão */
        double yy = iy0 + 30;
        if (passo) est_cartao(cr, m, iy0, cw, y - iy0, 0);
        yy = info_linha(_("Desenvolvedor"), a->dev[0] ? a->dev : "—", ix, yy, iw, passo);
        yy = info_linha(_("Licença"), a->lic[0] ? a->lic : "—", ix, yy, iw, passo);
        yy = info_linha(_("Site"), a->site[0] ? a->site : "—", ix, yy, iw, passo);
        yy = info_linha(_("Versão"), a->ver, ix, yy, iw, passo);
        if (a->inst[0]) { snprintf(t, sizeof t, "%s", a->inst); t[strcspn(t, "*")] = 0; yy = info_linha(_("Versão instalada"), t, ix, yy, iw, passo); }
        data_txt(a->emp, t, sizeof t); yy = info_linha(_("Atualizado em"), t, ix, yy, iw, passo);
        data_txt(a->adic, t, sizeof t); yy = info_linha(_("Na loja desde"), t, ix, yy, iw, passo);
        {
            long bb = 0, bk = 0; char dp[200]; snprintf(dp, sizeof dp, "%s", a->dep);
            for (char *tk = strtok(dp, " "); tk; tk = strtok(NULL, " "))
                for (int b = 0; b < nbib; b++) if (!strcmp(bib[b].id, tk)) { bb += bib[b].bytes; bk += bib[b].kb; }
            char t3[64];
            tamanho_b(0, a->bytes, t2, sizeof t2);
            if (bb) { tamanho_b(0, bb, t3, sizeof t3); snprintf(t, sizeof t, _("%s + %s em bibliotecas"), t2, t3); } else snprintf(t, sizeof t, "%s", t2);
            yy = info_linha(_("Download"), t, ix, yy, iw, passo);
            tamanho_b(a->kb, a->bytes, t2, sizeof t2);
            if (bk) { tamanho(bk, t3, sizeof t3); snprintf(t, sizeof t, _("%s + %s em bibliotecas"), t2, t3); } else snprintf(t, sizeof t, "%s", t2);
            yy = info_linha(_("Espaço ocupado"), t, ix, yy, iw, passo);
        }
        yy = info_linha(_("Bibliotecas"), a->dep[0] ? a->dep : _("nenhuma"), ix, yy, iw, passo);
        yy = info_linha(_("Identificador"), a->id, ix, yy, iw, passo);
        if (!passo) y = yy + 6;
    }
    rol_det_max = (int)(y + rol_det + 20 - H); if (rol_det_max < 0) rol_det_max = 0;
    /* cabeçalho fixo: Voltar grande + nome */
    est_faixa(cr, W, NULL, 60);
    hex("#ffffff", 0.14); ret(8, 8, 118, 44, 22); cairo_fill(cr);
    hex("#ffffff", 1); cairo_set_line_width(cr, 2.8); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, 32, 21); cairo_line_to(cr, 24, 30); cairo_line_to(cr, 32, 39); cairo_stroke(cr);
    texto(_("Voltar"), 42, 36, 15, 1, 80, 0);
    zona(8, 8, 118, 44, Z_VOLTAR);
    hex(T.barra_txt, 1); texto(a->nome, 140, 36, 15, 1, W - 150, 0);
    if (filho) { hex(T.ok, 1); double p = (fase % 20) / 20.0; cairo_rectangle(cr, W * p - 120, 57, 240, 3); cairo_fill(cr); }
}

/* ---------- lista ---------- */
static void chip_icone(int i, double cx, double cy, int sel) {
    if (i >= A_FIXAS) { est_icone_categoria(cr, abas[i], cx, cy, 22, sel); return; }
    const char *g = i == A_INICIO ? "casa" : i == A_NOV ? "estrela" : i == A_ATUAL ? "setas" : "check";
    const char *c = sel ? "#ffffff" : i == A_ATUAL ? T.ok : i == A_NOV ? "#e0a32e" : T.destaque;
    est_glifo(cr, g, cx, cy, 18, c, 1);
}
static double chip_larg(int i) {
    double w = 12 + 22 + 7 + larg(_(abas[i]), 13.5, 1) + 14;
    if (i == A_ATUAL && ncont[i]) { char c[8]; snprintf(c, sizeof c, "%d", ncont[i]); w += larg(c, 11, 1) + 18; }
    return w;
}
static void desenha_chips(double y) {
    zona(0, y, W, 44, Z_CHIPS);
    double tot = 12; for (int i = 0; i < nabas; i++) tot += chip_larg(i) + 8;
    rol_chips_max = (int)(tot + 4 - W); if (rol_chips_max < 0) rol_chips_max = 0;
    if (rol_chips > rol_chips_max) rol_chips = rol_chips_max;
    double x = 12 - rol_chips;
    for (int i = 0; i < nabas; i++) {
        double w = chip_larg(i); int sel = i == aba && !busca[0];
        if (x + w > 0 && x < W) {
            if (sel) { hex(T.destaque, 1); ret(x, y, w, 44, 22); cairo_fill(cr); }
            else { hex(T.cartao, 1); ret(x, y, w, 44, 22); cairo_fill(cr); hex(T.texto2, 0.25); cairo_set_line_width(cr, 1); ret(x + 0.5, y + 0.5, w - 1, 43, 21.5); cairo_stroke(cr); }
            chip_icone(i, x + 12 + 11, y + 22, sel);
            hex(sel ? "#ffffff" : T.texto, 1); double tw = texto(_(abas[i]), x + 12 + 22 + 7, y + 27, 13.5, 1, 0, 0);
            if (i == A_ATUAL && ncont[i]) {
                char c[8]; snprintf(c, sizeof c, "%d", ncont[i]); double cw = larg(c, 11, 1) + 12, cx = x + 12 + 22 + 7 + tw + 6;
                hex(sel ? "#ffffff" : T.ok, sel ? 0.3 : 1); ret(cx, y + 12, cw, 20, 10); cairo_fill(cr);
                hex("#ffffff", 1); texto(c, cx + cw / 2, y + 26.5, 11, 1, 0, 1);
            }
            double zx = x < 0 ? 0 : x, zw = (x + w > W ? W : x + w) - zx;
            if (zw >= 30) zona(zx, y, zw, 44, Z_CHIP + i);
        }
        x += w + 8;
    }
    if (rol_chips < rol_chips_max) {   /* esmaecido à direita: há mais categorias */
        unsigned a = strtoul(T.fundo1 + 1, NULL, 16);
        cairo_pattern_t *g = cairo_pattern_create_linear(W - 40, 0, W, 0);
        cairo_pattern_add_color_stop_rgba(g, 0, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0, 0);
        cairo_pattern_add_color_stop_rgba(g, 1, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0, 1);
        cairo_rectangle(cr, W - 40, y, 40, 44); cairo_set_source(cr, g); cairo_fill(cr); cairo_pattern_destroy(g);
    }
}
static void desenha_marca(double x, double y, double w, double h) {
    hex(T.destaque, 0.12); ret(x, y, w, h, 12); cairo_fill(cr);
    hex(T.destaque, 1); cairo_set_line_width(cr, 2.5); ret(x + 1.25, y + 1.25, w - 2.5, h - 2.5, 11); cairo_stroke(cr);
}
static void desenha_cartao(Item *a, int k, double x, double y, double w) {
    double h = CARD_H; int marc = est_marcado(&mc, (int)(a - it));
    est_cartao(cr, x, y, w, h, 0);
    if (marc) desenha_marca(x, y, w, h);
    zona_c(x, y, w, h, Z_CARD + k);
    if (pendente(a)) { hex(T.ok, 1); ret(x, y + 14, 4, h - 28, 2); cairo_fill(cr); }
    desenha_icone(a, x + 12, y + (h - ICO) / 2, ICO, NULL);
    double tx = x + 12 + ICO + 12, bx = x + w - 12 - BW, maxw = bx - tx - 10;
    hex(T.texto, 1); texto(a->nome, tx, y + 25, 15, 1, maxw, 0);
    if (marc) { hex(T.destaque, 1); texto(_("toque de novo para abrir"), tx, y + 43, 11.5, 1, maxw, 0); }
    else { hex(T.texto2, 1); texto(a->desc, tx, y + 43, 11.5, 0, maxw, 0); }
    double ex = tx, ey = y + 51; char t[64];
    if (pendente(a)) {
        char iv[64]; snprintf(iv, sizeof iv, "%s", a->inst); iv[strcspn(iv, "*")] = 0;
        if (strcmp(iv, a->ver)) snprintf(t, sizeof t, "%s → %s", iv, a->ver); else snprintf(t, sizeof t, _("nova revisão %s"), a->ver);
        ex += etiqueta(t, ex, ey, T.ok) + 5;
    } else if (eh_nov(a)) ex += etiqueta(eh_novo(a) ? _("NOVO") : _("ATUALIZADO"), ex, ey, "#e07a2e") + 5;
    if (ex - tx < maxw - 70 && (busca[0] || aba < A_FIXAS)) ex += etiqueta(_(a->cat), ex, ey, cor_de(a->cat)) + 5;
    tamanho_b(a->kb, a->bytes, t, sizeof t);
    if (ex - tx < maxw - 40) { hex(T.texto2, 1); texto(t, ex + 2, ey + 12.5, 10.5, 0, maxw - (ex - tx) - 2, 0); }
    const char *rot; TipoBotao tb = tipo_botao(a, &rot, 1);
    double by = y + (h - BH) / 2.0;
    desenha_botao(bx, by, BW, BH, tb, rot);
    zona_c(bx, by, BW, BH, Z_BTN + k);
}
static void desenha_tile(Item *a, int j, double x, double y) {
    int marc = est_marcado(&mc, (int)(a - it));
    est_cartao(cr, x, y, TILE_W, TILE_H, 0);
    if (marc) desenha_marca(x, y, TILE_W, TILE_H);
    zona_c(x, y, TILE_W, TILE_H, Z_NOV + j);
    desenha_icone(a, x + (TILE_W - ICO) / 2, y + 12, ICO, NULL);
    hex(T.texto, 1); texto(a->nome, x + TILE_W / 2, y + 78, 12, 1, TILE_W - 10, 1);
    const char *e = a->inst[0] && pendente(a) ? _("atualizar") : eh_novo(a) ? _("novo") : _("atualizado");
    if (marc) e = _("toque de novo");
    hex(marc ? T.destaque : pendente(a) ? T.ok : "#e07a2e", 1); texto(e, x + TILE_W / 2, y + 95, 10, 1, TILE_W - 10, 1);
}
static void secao(const char *tit, double y, double x, double w, const char *link, int zlink) {
    hex(T.texto, 1); texto(tit, x + 2, y + 21, 15, 1, w - 120, 0);
    if (link) {
        double lw = larg(link, 12.5, 1); hex(T.destaque, 1); texto(link, x + w - 2, y + 21, 12.5, 1, 0, 2);
        zona_c(x + w - lw - 20, y - 4, lw + 22, 44, zlink);
    }
}
static void desenha_cabecalho(void) {
    int ret_ = W < 600;
    est_faixa(cr, W, NULL, TOPO);   /* C98: degradê na Clássica */
    /* marca + subtítulo */
    hex(T.destaque, 1); ret(12, 10, 40, 40, 11); cairo_fill(cr);
    est_glifo(cr, "sacola", 32, 30, 24, "#ffffff", 1);
    double bx_conf = W - 12 - 48 - 8 - 48, brw = ret_ ? bx_conf - 70 : 150;
    hex(T.barra_txt, 1); texto(_("Loja"), 62, 27, 17, 1, brw, 0);
    char st[96]; int np = n_pend();
    if (!tem_sd) snprintf(st, sizeof st, "%s", _("sem a área de dados"));
    else if (np) snprintf(st, sizeof st, np == 1 ? _("1 atualização") : _("%d atualizações"), np);
    else snprintf(st, sizeof st, n == 1 ? _("1 app") : _("%d apps"), n);
    hex("#b9d0e8", 1); texto(st, 62, 45, 11.5, 0, brw, 0);
    /* ⚙ endereço da loja e ↻ catálogo */
    hex("#ffffff", 0.12); ret(bx_conf, 8, 48, 44, 12); cairo_fill(cr);
    est_glifo(cr, "engrenagem", bx_conf + 24, 30, 22, "#ffffff", 1); zona(bx_conf, 8, 48, 44, Z_CONF);
    double rx = W - 12 - 48;
    hex("#ffffff", 0.12); ret(rx, 8, 48, 44, 12); cairo_fill(cr);
    cairo_save(cr); cairo_translate(cr, rx + 24, 30);
    if (filho && !strcmp(acao_verbo, "atualizar")) cairo_rotate(cr, fase * 0.6);
    est_glifo(cr, "setas", 0, 0, 22, "#ffffff", 1); cairo_restore(cr); zona(rx, 8, 48, 44, Z_ATUALIZA);
    /* campo de busca */
    double fx = ret_ ? 12 : 62 + 150 + 10, fy = ret_ ? 60 : 8, fw = ret_ ? W - 24 : bx_conf - 10 - fx, fh = 44;
    est_campo(cr, fx, fy, fw, fh, fh / 2, T.cartao);   /* C98: branco afundado na Clássica */
    if (foco_busca) { hex(T.destaque, 1); cairo_set_line_width(cr, 2.5); ret(fx + 1.25, fy + 1.25, fw - 2.5, fh - 2.5, fh / 2 - 1); cairo_stroke(cr); }
    lupa(fx + 24, fy + fh / 2, T.texto2);
    double tx0 = fx + 42, tw = fw - 42 - (busca[0] ? 48 : 16);
    if (!busca[0] && !foco_busca) { hex(T.texto2, 0.85); texto(_("Buscar apps"), tx0, fy + fh / 2 + 5.5, 15, 0, tw, 0); }
    else {
        if (foco_busca) est_mt_campo(cr, busca, NULL, tx0, fy + fh / 2 + 5.5, 15, tw, fy + 9, fh - 18);
        hex(T.texto, 1); double lw = busca[0] ? est_texto(cr, busca, tx0, fy + fh / 2 + 5.5, 15, 0, 0, tw) : 0;
        if (foco_busca && !est_mt.tudo) { hex(T.destaque, 1); cairo_rectangle(cr, tx0 + lw + 2, fy + 11, 2, fh - 22); cairo_fill(cr); }
    }
    zona(fx, fy, fw - (busca[0] ? 48 : 0), fh, Z_BUSCA);
    if (busca[0]) { xis(fx + fw - 24, fy + fh / 2, 6.5, T.texto2); zona(fx + fw - 48, fy, 48, fh, Z_LIMPA); }
    /* progresso geral: determinado no download e no "Atualizar tudo"; indeterminado no resto */
    if (filho) {
        hex("#ffffff", 0.12); cairo_rectangle(cr, 0, TOPO - 3, W, 3); cairo_fill(cr); hex(T.ok, 1);
        if (rodando_todos() && todos_t) cairo_rectangle(cr, 0, TOPO - 3, W * (todos_i - 0.5) / todos_t, 3);
        else if (prog >= 0) cairo_rectangle(cr, 0, TOPO - 3, W * prog, 3);
        else { double p = (fase % 20) / 20.0; cairo_rectangle(cr, W * p - 120, TOPO - 3, 240, 3); }
        cairo_fill(cr);
    }
}
static const char *texto_aviso(void) {
    if (ao_vivo[0] && filho) return ao_vivo;
    if (msg[0] && (filho || agora() < msg_ate || (aviso_fixo[0] && !strcmp(msg, aviso_fixo)))) return msg;
    return NULL;
}
static void desenha_lista(void) {
    int chips = !busca[0] && !foco_busca;
    double y0 = TOPO + (chips ? 60 : 6), m = 12, lw = W - 2 * m;
    int cols = lw >= 640 ? 2 : 1; double cw = (lw - GAP * (cols - 1)) / cols;
    const char *av = texto_aviso(); double pe = av ? 52 : 0;
    zona(0, y0, W, H - y0, Z_LISTA); zc0 = y0; zc1 = H;
    cairo_save(cr); cairo_rectangle(cr, 0, y0, W, H - y0); cairo_clip(cr);
    double y = y0 + 8 - rolagem; char t[160];
    if (busca[0]) {
        if (nvis) snprintf(t, sizeof t, aprox ? (nvis == 1 ? _("1 resultado aproximado") : _("%d resultados aproximados"))
                                              : (nvis == 1 ? _("1 resultado") : _("%d resultados")), nvis);
        else snprintf(t, sizeof t, "%s", _("Nenhum app encontrado"));
        secao(t, y, m, lw, NULL, 0); y += 34;
    } else if (aba == A_ATUAL && n_pend()) {   /* faixa "N atualizações" */
        double h = BAN_H - 8;
        cairo_pattern_t *g = cairo_pattern_create_linear(m, 0, m + lw, 0);
        unsigned a = strtoul(T.ok + 1, NULL, 16);
        cairo_pattern_add_color_stop_rgb(g, 0, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.09, 0.45, 0.55);
        ret(m, y, lw, h, 16); cairo_set_source(cr, g); cairo_fill(cr); cairo_pattern_destroy(g);
        est_glifo(cr, "setas", m + 34, y + h / 2, 26, "#ffffff", 0.9);
        snprintf(t, sizeof t, n_pend() == 1 ? _("1 atualização disponível") : _("%d atualizações disponíveis"), n_pend());
        double bw = W < 600 ? 130 : 170, bx = m + lw - bw - 12, by = y + (h - BH) / 2;
        hex("#ffffff", 1); texto(t, m + 62, y + 30, 16, 1, bx - m - 70, 0);
        hex("#ffffff", 0.85); texto(rodando_todos() ? (todos_t ? _("atualizando um por vez, pode continuar usando o tablet") : _("conferindo o catálogo..."))
                                 : _("os apps ficam guardados; seus dados não são tocados"), m + 62, y + 51, 11, 0, bx - m - 70, 0);
        hex("#ffffff", rodando_todos() ? 0.55 : 1); ret(bx, by, bw, BH, BH / 2); cairo_fill(cr);
        hex(T.ok, 1); texto(rodando_todos() ? _("Atualizando...") : _("Atualizar tudo"), bx + bw / 2, by + 28, 14.5, 1, bw - 16, 1);
        if (!rodando_todos() && !filho) zona_c(bx, by, bw, BH, Z_TUDO);
        y += BAN_H + 4;
    } else if (aba == A_INICIO && nnov) {   /* Início: faixa Novidades + todos os apps */
        secao(_("Novidades"), y, m, lw, _("Ver todas ›"), Z_VER_NOV); y += 34;
        int cabe = (int)((lw + GAP) / (TILE_W + GAP)); if (cabe > nnov) cabe = nnov;
        double esp = cabe > 1 ? (lw - cabe * TILE_W) / (cabe - 1) : 0; if (esp > 24) esp = 24;
        for (int j = 0; j < cabe; j++) if (y + TILE_H > y0 && y < H) desenha_tile(&it[nov[j]], j, m + j * (TILE_W + esp), y);
        y += TILE_H + 16;
        snprintf(t, sizeof t, _("Todos os apps · %d"), nvis); secao(t, y, m, lw, NULL, 0); y += 34;
    }
    for (int k = 0; k < nvis; k++) {
        double cy = y + (k / cols) * (CARD_H + GAP), cx = m + (k % cols) * (cw + GAP);
        if (cy + CARD_H < y0 || cy > H) continue;
        desenha_cartao(&it[vis[k]], k, cx, cy, cw);
    }
    y += ((nvis + cols - 1) / cols) * (CARD_H + GAP);
    if (!nvis) {   /* vazio: ícone grande + texto */
        double cx = W / 2.0, cy = y + 70;
        hex(T.texto2, 0.18); cairo_arc(cr, cx, cy, 34, 0, 2 * M_PI); cairo_fill(cr);
        est_glifo(cr, busca[0] ? "pontos" : aba == A_ATUAL || aba == A_INST ? "check" : aba == A_NOV ? "estrela" : "grade", cx, cy, 30, T.texto2, 0.9);
        const char *mm = !tem_sd ? _("Sem a área de dados: os apps não podem ser instalados.") :
            filho && !strcmp(acao_verbo, "atualizar") && !n ? _("Baixando o catálogo...") : !n ? _("Catálogo vazio ou sem conexão. Toque em ↻ para tentar de novo.") :
            busca[0] ? _("Tente outra palavra (nome, função ou categoria).") :
            aba == A_NOV ? _("Nada novo nos últimos 14 dias.") : aba == A_ATUAL ? _("Tudo em dia: nenhum app precisa de atualização.") :
            aba == A_INST ? _("Nenhum app instalado ainda.") : _("Nada nesta categoria.");
        hex(T.texto, 1); texto(mm, cx, cy + 60, 14, 1, W - 40, 1);
        y += 160;
    }
    cairo_restore(cr);
    rol_max = (int)(y + rolagem + 12 + pe - H); if (rol_max < 0) rol_max = 0;
    if (chips) desenha_chips(TOPO + 8);
    if (av) {   /* aviso flutuante embaixo (só informa; não pega toque) */
        double aw = larg(av, 13, 0) + 40; if (aw > W - 24) aw = W - 24;
        double ax = (W - aw) / 2, ay = H - 48;
        hex("#000000", 0.25); ret(ax + 1, ay + 3, aw, 38, 19); cairo_fill(cr);
        hex(T.escuro ? "#31475e" : "#1f3b57", 0.96); ret(ax, ay, aw, 38, 19); cairo_fill(cr);
        hex("#ffffff", 1); texto(av, W / 2.0, ay + 24, 13, 0, aw - 30, 1);
    }
}
static void publica(void) {
    if (!tu_estado_abre("LOJA_ESTADO")) return;
    FILE *f = tu_est_f;
    { int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch); fprintf(f, "origem=%d %d\n", ox, oy); }
    fprintf(f, "tela=%s\nW=%d\nH=%d\naba=%s\nbusca=%s\nfoco_busca=%d\nteclado=%d\napps=%d\nvisiveis=%d\naprox=%d\nnovidades=%d\n",
            det >= 0 ? "app" : "lista", W, H, abas[aba], busca, foco_busca, teclado_vis, n, nvis, aprox, nnov);
    fprintf(f, "rol=%d\nrol_max=%d\nrol_chips=%d\nrol_chips_max=%d\ndet=%s\nfilho=%d\nacao=%s %s\nprog=%d\nfila=%d\npendentes=%d\ninstalados=%d\nmsg=%s\nsd=%d\n",
            det >= 0 ? rol_det : rolagem, det >= 0 ? rol_det_max : rol_max, rol_chips, rol_chips_max, det >= 0 ? it[det].id : "",
            filho > 0, acao_verbo, acao_id, prog >= 0 ? (int)(prog * 100) : -1, nfila, n_pend(), ncont[A_INST], msg, tem_sd);
    int ic = 0; for (int i = 0; i < n; i++) if (it[i].ico) ic++;
    fprintf(f, "icones=%d\nconteudo=%.0f\n", ic, det >= 0 ? 60.0 : zc0);
    fprintf(f, "dois_toques=%d\nmarcado=%s\n", est_dois_toques(), mc.item >= 0 && mc.item < n ? it[mc.item].id : "");
    if (det >= 0) { const char *r; fprintf(f, "botao=%d\n", (int)tipo_botao(&it[det], &r, 0)); }
    else {
        for (int k = 0; k < nvis; k++) { const char *r; fprintf(f, "item %d %s %d %s\n", Z_CARD + k, it[vis[k]].id, (int)tipo_botao(&it[vis[k]], &r, 1), it[vis[k]].nome); }
        for (int j = 0; j < nnov; j++) fprintf(f, "nov %d %s\n", Z_NOV + j, it[nov[j]].id);
        for (int i = 0; i < nabas; i++) fprintf(f, "chip %d %d %s\n", Z_CHIP + i, ncont[i], abas[i]);
    }
    tu_estado_fecha();
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere()) { carrega(); if (d) est_janela_app(d, win, _("Loja de aplicativos"), "loja"); }
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    if (det >= 0 && det < n) {
        if (rol_det > rol_det_max) rol_det = rol_det_max;
        if (rol_det < 0) rol_det = 0;
        desenha_det();
    } else {
        det = -1;
        if (rolagem > rol_max) rolagem = rol_max;
        if (rolagem < 0) rolagem = 0;
        desenha_lista();
        desenha_cabecalho();
        est_mt_desenha(cr, W, H);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    publica();
}

/* ---------- ações ---------- */
static void executa(const char *verbo, const char *id) {
    if (filho) {   /* uma por vez: apps entram na fila (catálogo e "tudo" não enfileiram) */
        if (id && nfila < MAXFILA && na_fila(id) < 0 && strcmp(acao_id, id)) {
            snprintf(fila_verbo[nfila], 12, "%s", verbo); snprintf(fila_id[nfila], 48, "%s", id); nfila++;
            char t[64]; snprintf(t, sizeof t, _("%d na fila"), nfila); aviso(t);
        }
        return;
    }
    snprintf(acao_id, sizeof acao_id, "%s", id ? id : ""); snprintf(acao_verbo, sizeof acao_verbo, "%s", verbo);
    todos_i = todos_t = 0; todos_nome[0] = 0; ao_vivo[0] = 0; prog = -1; prog_cur = -1; prog_k = 0;
    if (!strcmp(verbo, "instalar") && id) prepara_progresso(id);
    aviso(!strcmp(verbo, "atualizar") ? _("Conferindo o catálogo...") : !strcmp(verbo, "remover") ? _("Removendo...") :
          !strcmp(verbo, "atualizar-todos") ? _("Atualizando todos os apps...") : _("Baixando e instalando..."));
    unlink(LOGA);
    pid_t p = fork();
    if (p == 0) {
        for (int f = 3; f < 1024; f++) close(f);   /* nada de herdar a conexão do X nem travas */
        FILE *o = freopen(LOGA, "w", stdout); (void)o; dup2(1, 2);
        execlp(LOJACTL, "lojactl", verbo, id, (char *)NULL); _exit(127);
    }
    if (p > 0) filho = p;
}
static void ultima_linha(char *out, size_t sz) {
    out[0] = 0; FILE *f = fopen(LOGA, "r"); char l[200];
    if (f) { while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; if (l[0]) snprintf(out, sz, "%s", l); } fclose(f); }
}
static void acompanha(void) {
    char l[200]; ultima_linha(l, sizeof l);
    if (l[0] && strcmp(l, ao_vivo)) {
        int i, t, c = 0;
        if (sscanf(l, "[%d/%d] %n", &i, &t, &c) == 2 && c > 0) {
            int mudou = i != todos_i; todos_i = i; todos_t = t; snprintf(todos_nome, sizeof todos_nome, "%s", l + c);
            snprintf(ao_vivo, sizeof ao_vivo, _("Atualizando %d de %d: %s"), i, t, todos_nome);
            if (mudou && i > 1) carrega();
        } else if (!strncmp(l, "baixando ", 9)) snprintf(ao_vivo, sizeof ao_vivo, _("Baixando %s"), l + 9);
        else snprintf(ao_vivo, sizeof ao_vivo, "%s", l);
        if (ao_vivo[0] >= 'a' && ao_vivo[0] <= 'z') ao_vivo[0] -= 32;
    }
    mede_progresso();
}
static void fim_acao(void) {
    int era_catalogo = !strcmp(acao_verbo, "atualizar");
    filho = 0; acao_id[0] = 0; acao_verbo[0] = 0; ao_vivo[0] = 0; todos_nome[0] = 0; todos_i = todos_t = 0; prog = -1;
    char m[200]; ultima_linha(m, sizeof m);
    if (!strncmp(m, "OK: ", 4)) memmove(m, m + 4, strlen(m + 4) + 1);
    else if (!strncmp(m, "ERRO: ", 6)) memmove(m, m + 6, strlen(m + 6) + 1);
    if (m[0] >= 'a' && m[0] <= 'z') m[0] -= 32;
    aviso(m);
    carrega();
    if (era_catalogo && !cat_fixa && aba == A_NOV && !nvis) { aba = A_INICIO; filtra(); }
    if (era_catalogo && aviso_fixo[0]) snprintf(msg, sizeof msg, "%s", aviso_fixo);
    if (nfila) {
        char v[12], id[48]; snprintf(v, sizeof v, "%s", fila_verbo[0]); snprintf(id, sizeof id, "%s", fila_id[0]);
        memmove(fila_verbo, fila_verbo + 1, sizeof fila_verbo[0] * (nfila - 1)); memmove(fila_id, fila_id + 1, sizeof fila_id[0] * (nfila - 1)); nfila--;
        char ult[200]; snprintf(ult, sizeof ult, "%s", msg);
        executa(v, id);
        if (ult[0]) { char t[200]; snprintf(t, sizeof t, "%s · %s", ult, nfila ? _("seguindo a fila") : _("último da fila")); aviso(t); }
    }
}
static void atualizar_tudo(void) {
    if (filho || !n_pend()) return;
    nfila = 0;
    executa("atualizar-todos", NULL);
}
static void acao_app(Item *a, const char *verbo) {
    if ((filho && !strcmp(acao_id, a->id)) || rodando_todos()) return;
    int f = na_fila(a->id);
    if (f >= 0) {
        memmove(fila_verbo + f, fila_verbo + f + 1, sizeof fila_verbo[0] * (nfila - f - 1));
        memmove(fila_id + f, fila_id + f + 1, sizeof fila_id[0] * (nfila - f - 1)); nfila--;
        char t[200]; snprintf(t, sizeof t, _("Removido da fila: %s"), a->nome); aviso(t); return;
    }
    executa(verbo, a->id);
}
static void teclado(int sim) {
    if (sim == teclado_vis) return;
    teclado_vis = sim;
    if (d) { if (sim) est_foca(d, win); est_executa(sim ? "teclado mostrar" : "teclado esconder"); }
}
static void foca_busca(int sim) { foco_busca = sim; if (!sim) { est_mt.tudo = 0; est_mt.aberto = 0; } teclado(sim); }
static void toque(int z) {
    if (est_mt.aberto) { est_mt_toque(z, d, win, busca, sizeof busca); rolagem = 0; filtra(); return; }
    if (aviso_fixo[0] && !strcmp(msg, aviso_fixo)) msg[0] = 0;
    if (det >= 0) {
        Item *a = &it[det];
        if (z == Z_VOLTAR) fecha_det();
        else if (z == Z_ACAO) acao_app(a, "instalar");   /* instalar e atualizar são o mesmo verbo no lojactl */
        else if (z == Z_ABRIR) { if (exec_do_app(a)) est_executa(a->exec); }
        else if (z == Z_REMOVER) acao_app(a, "remover");
        return;
    }
    /* dois toques (23/12): cartão, novidade e o botão do cartão só agem no 2º toque no mesmo app; o resto desmarca */
    int am = z >= Z_CARD && z < Z_CARD + nvis ? vis[z - Z_CARD] : z >= Z_NOV && z < Z_NOV + nnov ? nov[z - Z_NOV]
           : z >= Z_BTN && z < Z_BTN + nvis ? vis[z - Z_BTN] : -1;
    if (am < 0) est_marca_limpa(&mc);
    else if (!est_toque_abre(&mc, am)) { if (foco_busca) foca_busca(0); return; }
    if (z >= Z_CHIP && z < Z_CHIP + nabas) { aba = z - Z_CHIP; rolagem = 0; filtra(); return; }
    if (z >= Z_CARD && z < Z_CARD + nvis) { int i = vis[z - Z_CARD]; if (foco_busca) foca_busca(0); abre_det(i); return; }
    if (z >= Z_NOV && z < Z_NOV + nnov) { if (foco_busca) foca_busca(0); abre_det(nov[z - Z_NOV]); return; }
    if (z >= Z_BTN && z < Z_BTN + nvis) {
        Item *a = &it[vis[z - Z_BTN]]; const char *r; TipoBotao t = tipo_botao(a, &r, 1);
        if (t == B_ABRIR) est_executa(a->exec);
        else if (t == B_INSTALAR || t == B_ATUALIZAR) acao_app(a, "instalar");
        else if (t == B_REMOVER) acao_app(a, "remover");
        else if (t == B_FILA) acao_app(a, "instalar");   /* tira da fila */
        return;
    }
    switch (z) {
    case Z_BUSCA: if (!foco_busca) foca_busca(1); break;
    case Z_LIMPA: busca[0] = 0; est_mt.tudo = 0; rolagem = 0; filtra(); break;
    case Z_ATUALIZA: if (!filho) executa("atualizar", NULL); break;
    case Z_CONF: est_executa("configuracoes loja"); break;
    case Z_TUDO: atualizar_tudo(); break;
    case Z_VER_NOV: aba = A_NOV; rolagem = 0; filtra(); break;
    default: if (foco_busca) foca_busca(0);   /* toque fora do campo: fecha o teclado (a busca continua) */
    }
}
static void tecla_busca(XKeyEvent *k) {
    char b[16]; KeySym ks; XLookupString(k, b, sizeof b, &ks, NULL);
    size_t l = strlen(busca);
    if (est_tecla_colar(k)) est_mt_cola(d, win, busca, sizeof busca);
    else if (ks == XK_BackSpace) { if (!est_mt_substitui(busca)) { l = tu_ant(busca, (int)l); busca[l] = 0; } }
    else if (ks == XK_Escape || ks == XK_Return || ks == XK_KP_Enter) foca_busca(0);
    else if (!(k->state & ControlMask)) {
        char u[8]; int nn = tu_utf8_de_keysym(ks, u);
        if (nn > 0) { if (est_mt_substitui(busca)) l = strlen(busca); if (l + nn < sizeof busca - 1) { memcpy(busca + l, u, nn); busca[l + nn] = 0; } }
    }
    rolagem = 0; filtra();
}
static void ao_sinal(int s) { (void)s; sair = 1; }
/* erro do X (ex.: foco numa janela que o WM ainda não mostrou): anota e segue, em vez de fechar a loja */
static int erro_x(Display *dp, XErrorEvent *e) { (void)dp; fprintf(stderr, "loja: erro do X %d (pedido %d)\n", e->error_code, e->request_code); return 0; }

int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite abreviam/"…" em vez de encolher (docs/36 §18) */
    const char *cat_pedida = NULL, *aviso_arg = NULL, *app_pedido = NULL;
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], "--categoria")) cat_pedida = argv[++i];
        else if (!strcmp(argv[i], "--app")) app_pedido = argv[++i];   /* 24/12 (menu 3.1: segurar → Ver na Loja): abre a página do app */
        else if (!strcmp(argv[i], "--aviso")) aviso_arg = argv[++i];
    }
    if (getenv("LOJA_BASE") && *getenv("LOJA_BASE")) { snprintf(BASE, sizeof BASE, "%s", getenv("LOJA_BASE")); snprintf(LOGA, sizeof LOGA, "%s/acao.log", BASE); }
    if (getenv("LOJACTL") && *getenv("LOJACTL")) LOJACTL = getenv("LOJACTL");
    /* prévia sem X: LOJA_PNG=saida.png [LOJA_W/LOJA_H] [LOJA_ABA=n] [LOJA_BUSCA=texto] [LOJA_FOCO=1] [LOJA_DET=id]
       [LOJA_ROL=px] [LOJA_SIMULA="i/t Nome"] [LOJA_PROG="id pct"] */
    if (getenv("LOJA_PNG")) {
        W = getenv("LOJA_W") ? atoi(getenv("LOJA_W")) : 800; H = getenv("LOJA_H") ? atoi(getenv("LOJA_H")) : 451;
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        tema_carrega(); idioma_inicia("loja"); carrega();
        aba = getenv("LOJA_ABA") ? atoi(getenv("LOJA_ABA")) : n_pend() ? A_ATUAL : A_INICIO;
        if (aba >= nabas) aba = A_INICIO;
        if (getenv("LOJA_BUSCA")) snprintf(busca, sizeof busca, "%s", getenv("LOJA_BUSCA"));
        if (getenv("LOJA_FOCO")) foco_busca = teclado_vis = 1;
        filtra();
        const char *sim = getenv("LOJA_SIMULA");
        if (sim && sscanf(sim, "%d/%d %63[^\n]", &todos_i, &todos_t, todos_nome) == 3) {
            filho = 1; snprintf(acao_verbo, sizeof acao_verbo, "atualizar-todos"); fase = 3;
            snprintf(ao_vivo, sizeof ao_vivo, _("Atualizando %d de %d: %s"), todos_i, todos_t, todos_nome);
        }
        int pct; char pid_[48];
        if (getenv("LOJA_PROG") && sscanf(getenv("LOJA_PROG"), "%47s %d", pid_, &pct) == 2) {
            filho = 1; snprintf(acao_verbo, sizeof acao_verbo, "instalar"); snprintf(acao_id, sizeof acao_id, "%s", pid_);
            prog = pct / 100.0; prog_total = 1800000; prog_feito = (long)(prog_total * prog);
            snprintf(ao_vivo, sizeof ao_vivo, _("Baixando %s"), pid_);
        }
        if (getenv("LOJA_DET")) for (int i = 0; i < n; i++) if (!strcmp(it[i].id, getenv("LOJA_DET"))) abre_det(i);
        if (getenv("LOJA_ROL")) { desenha(); if (det >= 0) rol_det = atoi(getenv("LOJA_ROL")); else rolagem = atoi(getenv("LOJA_ROL")); }
        desenha(); cairo_surface_write_to_png(sup, getenv("LOJA_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    tema_carrega(); idioma_inicia("loja");   /* antes de qualquer desenho (lição de 08/12) */
    if (est_ja_aberto(d, "loja")) return 0;
    XSetErrorHandler(erro_x);
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Loja de aplicativos"), "loja");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega();
    aba = n_pend() ? A_ATUAL : A_INICIO; filtra();
    if (cat_pedida) for (int i = 0; i < nabas; i++) if (!strcasecmp(abas[i], cat_pedida)) { aba = i; cat_fixa = 1; filtra(); }
    if (app_pedido) for (int i = 0; i < n; i++) if (!strcmp(it[i].id, app_pedido)) { abre_det(i); break; }
    if (aviso_arg) { snprintf(aviso_fixo, sizeof aviso_fixo, "%s", _(aviso_arg)); snprintf(msg, sizeof msg, "%s", aviso_fixo); }
    if (tem_sd) executa("atualizar", NULL);
    int px = 0, py = 0, rol0 = 0, arrastou = 0, alvo = -1, horiz = 0; XEvent e; EstGesto gst = {0};
    while (!sair) {
        while (!XPending(d) && !sair) {
            fd_set fsd; FD_ZERO(&fsd); FD_SET(ConnectionNumber(d), &fsd);
            struct timeval tv, *ptv = NULL;
            /* prazo só com ação rodando (andamento) ou aviso para sumir; em repouso, dorme até o próximo evento */
            if (filho) { tv.tv_sec = 0; tv.tv_usec = 250000; ptv = &tv; }
            else if (msg_ate > 0) {
                double falta = msg_ate - agora();
                if (falta <= 0) { msg_ate = 0; if (alvo < 0) desenha(); continue; }
                tv.tv_sec = (long)falta; tv.tv_usec = (long)((falta - tv.tv_sec) * 1e6); ptv = &tv;
            }
            if (select(ConnectionNumber(d) + 1, &fsd, NULL, NULL, ptv) < 0) continue;
            if (filho) {
                if (waitpid(filho, NULL, WNOHANG) == filho) fim_acao();
                else { acompanha(); fase++; }
                if (alvo < 0) desenha();   /* não redesenha no meio de um arraste */
            }
        }
        if (sair) break;
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress) {
            KeySym ks0 = XLookupKeysym(&e.xkey, 0);
            if (foco_busca && det < 0) tecla_busca(&e.xkey);
            else if (ks0 == XK_Escape) { if (det >= 0) fecha_det(); else break; }
            else if (det < 0) {
                char u[8], b[8]; KeySym k2; XLookupString(&e.xkey, b, sizeof b, &k2, NULL);
                if (tu_utf8_de_keysym(k2, u) > 0 || est_tecla_colar(&e.xkey)) { foca_busca(1); tecla_busca(&e.xkey); }
            }
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar (brisa-texto): seleção no campo */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (det < 0 && z == Z_BUSCA && !est_mt.aberto) {
                if (!foco_busca) { foca_busca(1); desenha(); }
                est_mt_abre(e.xbutton.x, e.xbutton.y, 0); alvo = -2; desenha();
            }
        } else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {
            int dv = e.xbutton.button == 4 ? -(CARD_H + GAP) : CARD_H + GAP;
            if (det >= 0) rol_det += dv; else rolagem += dv;
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            if (det < 0 && est_mt_aperta(e.xbutton.x, e.xbutton.y)) { alvo = -2; continue; }
            px = e.xbutton.x; py = e.xbutton.y; arrastou = 0;
            est_gesto_aperta(&gst, &e.xbutton);   /* 23/12 (NO6): toque × rolagem */
            alvo = zona_em(px, py); if (alvo < 0) alvo = 0;
            horiz = alvo == Z_CHIPS || (alvo >= Z_CHIP && alvo < Z_CHIP + nabas);
            rol0 = horiz ? rol_chips : det >= 0 ? rol_det : rolagem;
            if (alvo != Z_LISTA && alvo != Z_DET && alvo != Z_CHIPS) { est_realca(cr, sup, px, py); XFlush(d); }
        } else if (e.type == MotionNotify && alvo >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            est_gesto_move(&gst, e.xmotion.x, e.xmotion.y);
            int dx = e.xmotion.x - px, dy = e.xmotion.y - py;
            int rola = alvo == Z_LISTA || alvo == Z_DET || (alvo >= Z_CARD && alvo < Z_NOV + NOV_MAX) || alvo == Z_TUDO || alvo == Z_VER_NOV;
            if (horiz && (arrastou || abs(dx) > 12)) {
                arrastou = 1; rol_chips = rol0 - dx; if (rol_chips > rol_chips_max) rol_chips = rol_chips_max;
                if (rol_chips < 0) rol_chips = 0;
                desenha();
            } else if (rola && (arrastou || abs(dy) > 12)) {
                arrastou = 1;
                if (det >= 0) rol_det = rol0 - dy; else rolagem = rol0 - dy;
                desenha();
            }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            if (alvo == -2) { alvo = -1; desenha(); continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            /* 23/12 (NO6): cartão, chip e "ver tudo" ficam em listas roláveis: só abrem com toque curto e parado (antes o
               "dedo escorregou" aceitava 30/40 px e o deslize de lado abria o cartão) */
            int gclique = est_gesto_clique(&gst, &e.xbutton);
            int de_lista = alvo >= Z_CHIP || alvo == Z_TUDO || alvo == Z_VER_NOV;
            if (!arrastou && alvo >= 0) {
                if (est_mt.aberto) toque(z);
                else if (de_lista ? gclique : z == alvo) toque(alvo);
            }
            alvo = -1; arrastou = 0; desenha();
        }
    }
    if (teclado_vis) est_executa("teclado esconder");
    for (int i = 0; i < n; i++) { if (it[i].ico) cairo_surface_destroy(it[i].ico); free(it[i].dobra); }
    if (det_ico) cairo_surface_destroy(det_ico);
    cairo_destroy(cr); cairo_surface_destroy(sup);
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
