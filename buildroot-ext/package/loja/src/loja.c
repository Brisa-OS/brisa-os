/*
 * loja 3.0 (08/12): Loja de aplicativos da Estação A13 (Xlib + cairo, touch, tela cheia).
 * Novidades da 3.0: botão "Atualizar tudo" (lojactl atualizar-todos, com progresso), categoria "Atualizações",
 * visual repaginado (ícones nas categorias, cartões com etiquetas, botões em pílula, progresso animado).
 * Catálogo: /mnt/sd/loja/cache/loja.lista (TSV, baixado pelo "lojactl atualizar"):
 *   id  versão  nome  categoria  bytes  kb-instalado  sha256  arquivo  descrição  [adicionado(epoch)]
 *   [depende(ids,)]  [assinatura]   (categoria "Bibliotecas" = dependência, não aparece na loja)
 * Instalados: /mnt/sd/loja/instalados/<id>.versao ("*" no fim = conteúdo novo no catálogo). Ícones:
 * /mnt/sd/loja/cache/icones/<id>.png.
 * Categorias à esquerda: Novos (top 5 dos últimos 7 dias), Todos, Atualizações, Instalados e as do catálogo.
 * Instalar/remover/atualizar = "lojactl ..." em processo filho; a tela segue respondendo e mostra a última linha
 * do log do lojactl ao vivo. Rolagem: arrastar o dedo na lista. Toque curto = clique.
 * 3.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md). Em outro idioma, nome e descrição dos apps vêm
 * de /mnt/sd/loja/cache/loja-<código>.lista (id, nome, descrição; gerada pelo loja.py a partir de NOME_en/
 * DESCRICAO_en das receitas e baixada pelo lojactl); app sem tradução fica em português. As categorias continuam
 * em português no catálogo (são chaves) e são traduzidas na tela pelo catálogo comum.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"

#ifndef BASE
#define BASE "/mnt/sd/loja"   /* -DBASE=... só para pré-visualizar no notebook */
#endif
#ifndef SD_MARCA
#define SD_MARCA "/mnt/sd/lost+found"
#endif
#define LOG "/tmp/loja-acao.log"
#define MAX 128
#define TOPO 58      /* cabeçalho: título + status + botões */
#define ESQ (W < 600 ? 66 : 192)   /* coluna de categorias; retrato (480 px, 19/12): só ícones */
#define CAT_H 46
#define LINHA 92     /* altura de cada app (cartão + respiro) */
#define BW 128       /* botão de ação */
#define BH 46
#define BAN_H 86     /* faixa "N atualizações" na categoria Atualizações */
#define NOVOS_DIAS 7
#define NOVOS_MAX 5
enum { C_NOVOS, C_TODOS, C_ATUAL, C_INST, C_FIXAS };
typedef struct { char id[48], ver[64], nome[64], cat[32], desc[400], inst[64], dep[200], lic[96], site[128], dev[64];
                 long bytes, kb; time_t adic, comp, emp; cairo_surface_t *ico; } Item;   /* lic..emp: colunas 13–17 (19/12) */
static Item it[MAX]; static int n;
/* bibliotecas do catálogo (não aparecem na lista): tamanho, para a tela de detalhes somar ao app */
#define MAXB 96
static struct { char id[48]; long bytes, kb; } bib[MAXB]; static int nbib;
/* tela de detalhes (19/12): det = índice em it[] (-1 = lista); zonas de toque guardadas no desenho */
static int det = -1, rol_det, rol_det_max;
#define NZD 8
static struct { double x, y, w, h; int id; } zd[NZD]; static int nzd;
static void zona_det(double x, double y, double w, double h, int id) { if (nzd < NZD) { zd[nzd].x = x; zd[nzd].y = y; zd[nzd].w = w; zd[nzd].h = h; zd[nzd].id = id; nzd++; } }
static int vis[MAX], nvis;
static char cats[20][32]; static int ncats, cat_sel, ncat[20];
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rolagem, rol_max, rol_cat;
static pid_t filho; static char acao_id[48], acao_verbo[20], msg[200], ao_vivo[200];
static int todos_i, todos_t; static char todos_nome[64];   /* progresso do "Atualizar tudo" */
static unsigned fase;                                        /* animação enquanto há ação */
#define MAXFILA 32
static char fila_verbo[MAXFILA][12], fila_id[MAXFILA][48]; static int nfila;
static int na_fila(const char *id) { for (int i = 0; i < nfila; i++) if (!strcmp(fila_id[i], id)) return i; return -1; }
static int tem_sd;
static char aviso_fixo[200]; static int cat_fixa;
/* avisos que chegam por "loja --aviso" (de scripts): em português, traduzidos aqui pelo catálogo da loja */
static const char *AVISOS_DE_FORA[] __attribute__((unused)) = {N_("Nenhum navegador instalado: escolha um e toque em Instalar.")};

/* ---------- utilidades de desenho ---------- */
static void hex(const char *s, double a) { est_cor(cr, s, a); }
static void ret_arred(double x, double y, double w, double h, double r) { est_ret(cr, x, y, w, h, r); }
/* texto cortado com "…" se passar de maxw; alinh 0 esq, 1 centro, 2 dir; devolve a largura */
static double texto(const char *s, double x, double y, double tam, int negrito, double maxw, int alinh) {
    char base[256], b[260]; snprintf(base, sizeof base, "%s", s); snprintf(b, sizeof b, "%s", base);
    tam *= EST_FONTE;
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam);
    cairo_text_extents_t te; cairo_text_extents(cr, b, &te);
    size_t l = strlen(base);
    while (maxw > 0 && te.x_advance > maxw && l > 1) {
        do l--; while (l > 0 && (base[l] & 0xC0) == 0x80);
        base[l] = 0; snprintf(b, sizeof b, "%s…", base); cairo_text_extents(cr, b, &te);
    }
    cairo_move_to(cr, alinh == 1 ? x - te.x_advance / 2 : alinh == 2 ? x - te.x_advance : x, y); cairo_show_text(cr, b);
    return te.x_advance;
}
static double larg(const char *s, double tam, int negrito) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(cr, s, &te); return te.x_advance;
}
/* cor estável por nome (categorias): paleta agradável nos dois temas */
static const char *cor_de(const char *s) {
    { const char *g, *c; if (est_categoria(s, &g, &c)) return c; }   /* 19/12: categorias conhecidas = cor do menu iniciar */
    static const char *pal[] = {"#2d6cdf", "#8b5cf6", "#e07a2e", "#16a394", "#d94f8a", "#4f9a2f", "#c9a227", "#3aa0d8", "#b5523b", "#6b7bd6"};
    unsigned h = 5381; for (const char *p = s; *p; p++) h = h * 33 + (unsigned char)*p; return pal[h % 10];
}
/* etiqueta (pílula): fundo translúcido da cor + texto na cor; devolve a largura */
static double etiqueta(const char *txt, double x, double y, const char *cor) {
    double w = larg(txt, 10.5, 1) + 14;
    hex(cor, T.escuro ? 0.28 : 0.14); ret_arred(x, y, w, 18, 9); cairo_fill(cr);
    hex(cor, 1); texto(txt, x + 7, y + 13, 10.5, 1, 0, 0);
    return w;
}
static void tamanho(long kb, char *s, size_t n_) {
    if (kb >= 1024) snprintf(s, n_, "%.1f MB", kb / 1024.0); else snprintf(s, n_, "%ld KB", kb);
    if (strcmp(idioma_atual(), "en")) for (char *p = s; *p; p++) if (*p == '.') *p = ',';   /* D5: vírgula só fora do inglês */
}
/* ---------- ícones vetoriais das categorias fixas ---------- */
static void ic_estrela(double cx, double cy, double r) {
    for (int i = 0; i < 10; i++) {
        double a = -M_PI / 2 + i * M_PI / 5, rr = i % 2 ? r * 0.45 : r;
        if (!i) cairo_move_to(cr, cx + rr * cos(a), cy + rr * sin(a)); else cairo_line_to(cr, cx + rr * cos(a), cy + rr * sin(a));
    }
    cairo_close_path(cr); cairo_fill(cr);
}
static void ic_grade(double cx, double cy, double r) {
    double s = r * 0.8, g = r * 0.3;
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { ret_arred(cx - s - g / 2 + j * (s + g), cy - s - g / 2 + i * (s + g), s, s, 2); cairo_fill(cr); }
}
static void ic_setas(double cx, double cy, double r) {
    cairo_set_line_width(cr, 2.4); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_new_path(cr); cairo_arc(cr, cx, cy, r * 0.75, -M_PI * 0.15, M_PI * 1.25); cairo_stroke(cr);
    double a = -M_PI * 0.15, ex = cx + r * 0.75 * cos(a), ey = cy + r * 0.75 * sin(a);
    cairo_move_to(cr, ex - 5, ey - 2); cairo_line_to(cr, ex + 1, ey + 3); cairo_line_to(cr, ex + 4, ey - 4); cairo_stroke(cr);
}
static void ic_check(double cx, double cy, double r) {
    cairo_set_line_width(cr, 2.8); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, cx - r * 0.7, cy); cairo_line_to(cr, cx - r * 0.15, cy + r * 0.55); cairo_line_to(cr, cx + r * 0.75, cy - r * 0.55); cairo_stroke(cr);
}
/* caixa colorida da categoria com o glifo (19/12: o mesmo desenho e cores do menu iniciar, est_icone_categoria) */
static void caixa_cat(const char *c, double cx, double cy, double tam, int sel) { est_icone_categoria(cr, c, cx, cy, tam, sel); }
static void ic_categoria(int i, double cx, double cy, int sel) {
    if (i >= C_FIXAS) { caixa_cat(cats[i], cx, cy, 28, sel); return; }
    hex(sel ? "#ffffff" : i == C_ATUAL ? T.ok : i == C_NOVOS ? "#e0a32e" : T.destaque, 1);
    if (i == C_NOVOS) ic_estrela(cx, cy, 11); else if (i == C_TODOS) ic_grade(cx, cy, 10);
    else if (i == C_ATUAL) ic_setas(cx, cy, 11); else ic_check(cx, cy, 10);
}

/* ---------- catálogo ---------- */
static void le_versao_inst(Item *a) {
    char p[256]; snprintf(p, sizeof p, BASE "/instalados/%s.versao", a->id);
    a->inst[0] = 0; FILE *f = fopen(p, "r");
    if (f) { if (fgets(a->inst, sizeof a->inst, f)) a->inst[strcspn(a->inst, "\r\n")] = 0; fclose(f); }
}
static int pendente(const Item *a) { return a->inst[0] && strcmp(a->inst, a->ver); }
static int eh_novo(const Item *a) { return a->adic && time(NULL) - a->adic <= NOVOS_DIAS * 86400L; }
static int na_cat(const Item *a, int c) {
    return c == C_TODOS || (c == C_INST && a->inst[0]) || (c == C_ATUAL && pendente(a)) || (c == C_NOVOS && eh_novo(a))
        || (c >= C_FIXAS && !strcmp(a->cat, cats[c]));
}
static int n_pend(void) { return ncat[C_ATUAL]; }
static int cmp_adic(const void *x, const void *y) {
    const Item *a = &it[*(const int *)x], *b = &it[*(const int *)y];
    return (b->adic > a->adic) - (b->adic < a->adic);
}
static int faixa(void) { return cat_sel == C_ATUAL && n_pend() > 0 ? BAN_H : 0; }
static void filtra(void) {
    nvis = 0;
    for (int c = 0; c < ncats; c++) ncat[c] = 0;
    for (int i = 0; i < n; i++) {
        for (int c = 0; c < ncats; c++) if (na_cat(&it[i], c)) ncat[c]++;
        if (na_cat(&it[i], cat_sel)) vis[nvis++] = i;
    }
    if (ncat[C_NOVOS] > NOVOS_MAX) ncat[C_NOVOS] = NOVOS_MAX;
    if (cat_sel == C_NOVOS) { qsort(vis, nvis, sizeof(int), cmp_adic); if (nvis > NOVOS_MAX) nvis = NOVOS_MAX; }
    rol_max = TOPO + faixa() + nvis * LINHA + 14 - H; if (rol_max < 0) rol_max = 0;
    if (rolagem > rol_max) rolagem = rol_max;
    if (rolagem < 0) rolagem = 0;
}
/* nome e descrição no idioma atual (loja-<código>.lista: id<TAB>nome<TAB>descrição), se houver */
static void traduz_catalogo(void) {
    if (!strcmp(idioma_atual(), "pt")) return;
    char p[256], l[1024]; snprintf(p, sizeof p, BASE "/cache/loja-%s.lista", idioma_atual());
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
static void carrega(void) {
    for (int i = 0; i < n; i++) if (it[i].ico) cairo_surface_destroy(it[i].ico);
    n = 0; nbib = 0; tem_sd = access(SD_MARCA, F_OK) == 0;
    snprintf(cats[C_NOVOS], 32, N_("Novos")); snprintf(cats[C_TODOS], 32, N_("Todos"));   /* chaves em pt; tela: _(cats[i]) */
    snprintf(cats[C_ATUAL], 32, N_("Atualizações")); snprintf(cats[C_INST], 32, N_("Instalados")); ncats = C_FIXAS;
    FILE *f = fopen(BASE "/cache/loja.lista", "r"); char l[2048];
    if (f) {
        while (n < MAX && fgets(l, sizeof l, f)) {
            l[strcspn(l, "\r\n")] = 0; char *c[20] = {0}; int k = 0; char *p = l;
            while (k < 20) { c[k++] = p; char *t = strchr(p, '\t'); if (!t) break; *t = 0; p = t + 1; }
            if (k < 9) continue;
            if (!strcmp(c[3], "Bibliotecas")) {
                if (nbib < MAXB) { snprintf(bib[nbib].id, sizeof bib[0].id, "%s", c[0]); bib[nbib].bytes = atol(c[4]); bib[nbib].kb = atol(c[5]); nbib++; }
                continue;
            }
            Item *a = &it[n]; memset(a, 0, sizeof *a);
            snprintf(a->id, sizeof a->id, "%s", c[0]); snprintf(a->ver, sizeof a->ver, "%s", c[1]);
            snprintf(a->nome, sizeof a->nome, "%s", c[2]); snprintf(a->cat, sizeof a->cat, "%s", c[3]);
            a->bytes = atol(c[4]); a->kb = atol(c[5]); snprintf(a->desc, sizeof a->desc, "%s", c[8]);
            a->adic = k >= 10 ? atol(c[9]) : 0;
            /* 11 depende (bib-*), 13–17 (catálogo de 19/12): licença, site, desenvolvedor, compilado, empacotado */
            if (k >= 11 && strcmp(c[10], "-")) { snprintf(a->dep, sizeof a->dep, "%s", c[10]); for (char *q = a->dep; *q; q++) if (*q == ',') *q = ' '; }
            if (k >= 13 && strcmp(c[12], "-")) snprintf(a->lic, sizeof a->lic, "%s", c[12]);
            if (k >= 14 && strcmp(c[13], "-")) snprintf(a->site, sizeof a->site, "%s", c[13]);
            if (k >= 15 && strcmp(c[14], "-")) snprintf(a->dev, sizeof a->dev, "%s", c[14]);
            if (k >= 16) a->comp = atol(c[15]);
            if (k >= 17) a->emp = atol(c[16]);
            char ip[256]; snprintf(ip, sizeof ip, BASE "/cache/icones/%s.png", a->id);
            cairo_surface_t *s = cairo_image_surface_create_from_png(ip);
            if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) a->ico = s; else cairo_surface_destroy(s);
            le_versao_inst(a);
            int existe = 0; for (int j = C_FIXAS; j < ncats; j++) if (!strcmp(cats[j], a->cat)) existe = 1;
            if (!existe && ncats < 20) snprintf(cats[ncats++], 32, "%s", a->cat);
            n++;
        }
        fclose(f);
    }
    traduz_catalogo();
    if (cat_sel >= ncats) cat_sel = C_TODOS;
    filtra();
}

/* ---------- estado das ações ---------- */
static int rodando_todos(void) { return filho && !strcmp(acao_verbo, "atualizar-todos"); }
/* o item está sendo atualizado agora pelo "Atualizar tudo"? */
static int atual_do_todos(const Item *a) { return rodando_todos() && todos_nome[0] && !strcmp(a->nome, todos_nome); }
typedef enum { B_INSTALAR, B_ATUALIZAR, B_REMOVER, B_RODANDO, B_FILA } TipoBotao;
static TipoBotao tipo_botao(const Item *a, const char **rot) {
    if ((filho && !strcmp(acao_id, a->id)) || atual_do_todos(a)) {
        *rot = !strcmp(acao_verbo, "remover") ? _("Removendo") : rodando_todos() || pendente(a) ? _("Atualizando") : _("Instalando");
        return B_RODANDO;
    }
    if (na_fila(a->id) >= 0 || (rodando_todos() && pendente(a))) { *rot = _("Na fila"); return B_FILA; }
    if (!a->inst[0]) { *rot = _("Instalar"); return B_INSTALAR; }
    if (pendente(a)) { *rot = _("Atualizar"); return B_ATUALIZAR; }
    *rot = _("Remover"); return B_REMOVER;
}
/* botão em pílula; rodando = listras animadas */
static void desenha_botao(double x, double y, double w, double h, TipoBotao t, const char *rot) {
    const char *cor = t == B_INSTALAR ? T.destaque : t == B_ATUALIZAR ? T.ok : t == B_REMOVER ? T.perigo : "#6c8098";
    if (t == B_REMOVER || t == B_FILA) {   /* contorno: ação secundária */
        hex(cor, T.escuro ? 0.16 : 0.08); ret_arred(x, y, w, h, h / 2); cairo_fill(cr);
        hex(cor, 1); cairo_set_line_width(cr, 1.6); ret_arred(x + 0.8, y + 0.8, w - 1.6, h - 1.6, h / 2 - 1); cairo_stroke(cr);
        hex(cor, 1); texto(rot, x + w / 2, y + h / 2 + 5.5, 14.5, 1, w - 16, 1); return;
    }
    hex(cor, 1); ret_arred(x, y, w, h, h / 2); cairo_fill(cr);
    if (t == B_RODANDO) {
        cairo_save(cr); ret_arred(x, y, w, h, h / 2); cairo_clip(cr);
        hex("#ffffff", 0.16); cairo_set_line_width(cr, 9);
        double off = (fase % 6) * 4.0;
        for (double sx = x - h + off - 24; sx < x + w + h; sx += 24) { cairo_move_to(cr, sx, y + h); cairo_line_to(cr, sx + h, y); cairo_stroke(cr); }
        cairo_restore(cr);
        char r[48]; snprintf(r, sizeof r, "%s%.*s", rot, (int)(fase / 2 % 4), "...");
        hex("#ffffff", 1); texto(r, x + 14, y + h / 2 + 5.5, 14, 1, w - 20, 0); return;
    }
    hex("#ffffff", 1); texto(rot, x + w / 2, y + h / 2 + 5.5, 15, 1, w - 16, 1);
}
static void desenha_icone_app(const Item *a, double x, double y, double tam) {
    if (a->ico) {
        int iw = cairo_image_surface_get_width(a->ico); double esc = tam / iw;
        cairo_save(cr); ret_arred(x, y, tam, tam, tam * 0.22); cairo_clip(cr);
        cairo_translate(cr, x, y); cairo_scale(cr, esc, esc);
        cairo_set_source_surface(cr, a->ico, 0, 0); cairo_paint(cr); cairo_restore(cr);
    } else {
        hex(cor_de(a->cat), 1); ret_arred(x, y, tam, tam, tam * 0.22); cairo_fill(cr);
        char ini[8]; int k = 1; while (a->nome[k] && (a->nome[k] & 0xC0) == 0x80) k++;
        snprintf(ini, sizeof ini, "%.*s", k, a->nome); hex("#ffffff", 1); texto(ini, x + tam / 2, y + tam / 2 + 9, 26, 1, 0, 1);
    }
}


/* ---------- tela de detalhes do app (19/12) ---------- */
/* texto com quebra de linha por palavra (palavra maior que a linha, ex. URL, quebra por caractere); desenha se
   desenhar=1; devolve o y da linha seguinte */
static double quebra(const char *s, double x, double y, double tam, int negrito, double maxw, double lh, int desenhar) {
    char linha[512] = "", tent[600]; const char *p = s;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *fim = p; while (*fim && *fim != ' ') fim++;
        char pal[400]; int lp = fim - p; if (lp > 399) lp = 399; memcpy(pal, p, lp); pal[lp] = 0;
        snprintf(tent, sizeof tent, "%s%s%s", linha, linha[0] ? " " : "", pal);
        if (larg(tent, tam, negrito) <= maxw) { snprintf(linha, sizeof linha, "%s", tent); p = fim; continue; }
        if (linha[0]) {
            if (desenhar) texto(linha, x, y, tam, negrito, maxw, 0);
            y += lh; linha[0] = 0; continue;
        }
        /* palavra sozinha não cabe: corta no que couber (respeitando UTF-8) */
        int k = 0, ult = 0; char peca[400];
        while (pal[k]) { int t = 1; while (pal[k + t] && (pal[k + t] & 0xC0) == 0x80) t++;
            memcpy(peca, pal, k + t); peca[k + t] = 0; if (larg(peca, tam, negrito) > maxw && ult) break; k += t; ult = k; }
        memcpy(peca, pal, ult); peca[ult] = 0;
        if (desenhar) texto(peca, x, y, tam, negrito, maxw, 0);
        y += lh; p += ult;
    }
    if (linha[0]) {
        if (desenhar) texto(linha, x, y, tam, negrito, maxw, 0);
        y += lh;
    }
    return y;
}
static void data_txt(time_t t, char *s, size_t n_) {
    if (t <= 0) { snprintf(s, n_, "—"); return; }
    struct tm tm; localtime_r(&t, &tm); strftime(s, n_, "%d/%m/%Y %H:%M", &tm);
}
/* comando do atalho do app instalado (para "Abrir"): Exec= do .desktop que veio no pacote */
static int exec_do_app(const char *id, char *out, size_t n_) {
    char p[256], l[512]; out[0] = 0;
    snprintf(p, sizeof p, BASE "/raiz/usr/share/applications/loja-%s.desktop", id);
    FILE *f = fopen(p, "r");
    if (!f) {   /* receitas SEM_DESKTOP: o .desktop vem pronto no pacote; procura na lista de arquivos instalados */
        snprintf(p, sizeof p, BASE "/instalados/%s.lista", id); FILE *g = fopen(p, "r"); if (!g) return 0;
        while (!f && fgets(l, sizeof l, g)) {
            l[strcspn(l, "\r\n")] = 0; char *q = l; while (*q == '.' || *q == '/') q++;
            if (strstr(q, "usr/share/applications/") && strstr(q, ".desktop")) { snprintf(p, sizeof p, BASE "/raiz/%s", q); f = fopen(p, "r"); }
        }
        fclose(g); if (!f) return 0;
    }
    while (fgets(l, sizeof l, f)) if (!strncmp(l, "Exec=", 5)) {
        l[strcspn(l, "\r\n")] = 0; snprintf(out, n_, "%s", l + 5);
        char *pc = strchr(out, '%'); if (pc) *pc = 0;   /* %f, %U... */
        break;
    }
    fclose(f); return out[0] != 0;
}
/* linha "rótulo: valor" das informações; em retrato o valor vai na linha de baixo */
static double info_linha(const char *rot, const char *val, double x, double y, double w, int desenhar) {
    if (!val || !*val) return y;
    int estreito = W < 600; double col = estreito ? 0 : 170;
    if (desenhar) { hex(T.texto2, 1); texto(rot, x, y, 12.5, 0, estreito ? w : col - 10, 0); }
    double yv = estreito ? y + 20 : y;
    if (desenhar) hex(T.texto, 1);
    double fim = quebra(val, x + col, yv, 14, 0, w - col, 20, desenhar);
    return fim + 8;
}
static void desenha_det(void) {
    Item *a = &it[det]; nzd = 0;
    est_fundo(cr, W, H);
    int estreito = W < 600; double m = estreito ? 14 : 24, cw = W - 2 * m, y = TOPO + 16 - rol_det;
    char t[160], t2[64];
    /* cabeçalho do app: ícone, nome, versão, categoria e estado */
    double ic = estreito ? 72 : 96;
    est_cartao(cr, m, y, cw, ic + 28, 0);
    desenha_icone_app(a, m + 14, y + 14, ic);
    double tx = m + 14 + ic + 16, tw = cw - (tx - m) - 14;
    hex(T.texto, 1); double yn = quebra(a->nome, tx, y + 34, estreito ? 19 : 22, 1, tw, estreito ? 24 : 28, 1);
    snprintf(t, sizeof t, _("versão %s"), a->ver); hex(T.texto2, 1); texto(t, tx, yn + 2, 13, 0, tw, 0);
    double ex = tx, ey = yn + 12;
    caixa_cat(a->cat, ex + 10, ey + 10, 20, 0); ex += 26;
    ex += etiqueta(_(a->cat), ex, ey + 1, cor_de(a->cat)) + 6;
    if (pendente(a)) ex += etiqueta(_("atualização disponível"), ex, ey + 1, T.ok) + 6;
    else if (a->inst[0]) ex += etiqueta(_("instalado"), ex, ey + 1, T.ok) + 6;
    if (eh_novo(a) && ex - tx < tw - 60) etiqueta(_("NOVO"), ex, ey + 1, "#e07a2e");
    y += ic + 28 + 14;
    /* botões grandes: Abrir / Instalar ou Atualizar / Remover (folga nas bordas: o toque é impreciso perto delas) */
    const char *rot; TipoBotao tb = tipo_botao(a, &rot);
    char cmd[300]; int pode_abrir = a->inst[0] && tb != B_RODANDO && exec_do_app(a->id, cmd, sizeof cmd);
    int nb = 0; int ids[3]; const char *rots[3]; TipoBotao tps[3];
    if (pode_abrir) { ids[nb] = 3; rots[nb] = _("Abrir"); tps[nb++] = B_INSTALAR; }
    if (!a->inst[0] || tb == B_ATUALIZAR || tb == B_RODANDO || tb == B_FILA) { ids[nb] = 2; rots[nb] = rot; tps[nb++] = tb; }
    if (a->inst[0] && tb != B_RODANDO && tb != B_FILA) { ids[nb] = 4; rots[nb] = _("Remover"); tps[nb++] = B_REMOVER; }
    double gap = 14, bw = (cw - gap * (nb - 1)) / nb; if (bw > 260) bw = 260;
    double bx = m + (cw - (bw * nb + gap * (nb - 1))) / 2;
    for (int i = 0; i < nb; i++) {
        double x = bx + i * (bw + gap);
        if (ids[i] == 3) { hex(T.ok, 1); ret_arred(x, y, bw, 52, 26); cairo_fill(cr); hex("#ffffff", 1); texto(rots[i], x + bw / 2, y + 32, 16, 1, bw - 16, 1); }
        else desenha_botao(x, y, bw, 52, tps[i], rots[i]);
        zona_det(x - 6, y - 8, bw + 12, 52 + 16, ids[i]);
    }
    y += 52 + 22;
    /* sobre o app */
    hex(T.texto, 1); texto(_("Sobre este app"), m + 4, y, 16, 1, cw, 0); y += 12;
    double hdesc = quebra(a->desc, 0, 0, 14.5, 0, cw - 32, 22, 0);
    est_cartao(cr, m, y, cw, hdesc + 24, 0);
    hex(T.texto, 1); quebra(a->desc, m + 16, y + 28, 14.5, 0, cw - 32, 22, 1);
    y += hdesc + 24 + 26;
    /* informações */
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
        data_txt(a->comp, t, sizeof t); yy = info_linha(_("Compilado em"), t, ix, yy, iw, passo);
        data_txt(a->emp, t, sizeof t); yy = info_linha(_("Publicado na loja"), t, ix, yy, iw, passo);
        data_txt(a->adic, t, sizeof t); yy = info_linha(_("Na loja desde"), t, ix, yy, iw, passo);
        {   /* tamanho do app + bibliotecas que ele usa (as que ainda não estiverem instaladas também são baixadas) */
            long bb = 0, bk = 0; char dp[200]; snprintf(dp, sizeof dp, "%s", a->dep);
            for (char *tk = strtok(dp, " "); tk; tk = strtok(NULL, " "))
                for (int b = 0; b < nbib; b++) if (!strcmp(bib[b].id, tk)) { bb += bib[b].bytes; bk += bib[b].kb; }
            char t3[64];
            tamanho(a->bytes / 1024, t2, sizeof t2);
            if (bb) { tamanho(bb / 1024, t3, sizeof t3); snprintf(t, sizeof t, _("%s + %s em bibliotecas"), t2, t3); } else snprintf(t, sizeof t, "%s", t2);
            yy = info_linha(_("Download"), t, ix, yy, iw, passo);
            tamanho(a->kb, t2, sizeof t2);
            if (bk) { tamanho(bk, t3, sizeof t3); snprintf(t, sizeof t, _("%s + %s em bibliotecas"), t2, t3); } else snprintf(t, sizeof t, "%s", t2);
            yy = info_linha(_("Espaço ocupado"), t, ix, yy, iw, passo);
        }
        yy = info_linha(_("Bibliotecas"), a->dep[0] ? a->dep : _("nenhuma"), ix, yy, iw, passo);
        yy = info_linha(_("Identificador"), a->id, ix, yy, iw, passo);
        if (!passo) y = yy + 6;
    }
    rol_det_max = (int)(y + rol_det + 20 - H); if (rol_det_max < 0) rol_det_max = 0;
    /* cabeçalho fixo: Voltar grande + nome */
    hex(T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    hex("#ffffff", 0.14); ret_arred(8, 7, 118, 44, 22); cairo_fill(cr);
    hex("#ffffff", 1); cairo_set_line_width(cr, 2.8); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, 32, 20); cairo_line_to(cr, 24, 29); cairo_line_to(cr, 32, 38); cairo_stroke(cr);
    texto(_("Voltar"), 42, 35, 15, 1, 80, 0);
    zona_det(0, 0, 140, TOPO + 6, 1);
    hex(T.barra_txt, 1); texto(a->nome, 140, 35, 15, 1, W - 150, 0);
    if (filho) {   /* mesma barrinha de progresso da lista */
        hex(T.ok, 1); double p = (fase % 20) / 20.0; cairo_rectangle(cr, W * p - 120, TOPO - 3, 240, 3); cairo_fill(cr);
    }
}

/* ---------- tela ---------- */
#define BT_TUDO_W (W < 600 ? 120 : 214)
static double bt_tudo_x(void) { return W - 64 - 62 - 10 - BT_TUDO_W; }   /* à esquerda do ⚙ e do ↻ */
static void desenha(void) {
    if (idioma_confere()) { carrega(); if (d) est_janela_app(d, win, _("Loja de aplicativos"), "loja"); }   /* idioma trocado ao vivo */
    cairo_push_group(cr); tema_carrega();
    if (det >= 0 && det < n) {
        if (rol_det > rol_det_max && rol_det_max >= 0) rol_det = rol_det_max;
        desenha_det(); cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d); return;
    }
    det = -1;
    est_fundo(cr, W, H);
    double lx = ESQ + 10, lw = W - ESQ - 20;
    int ban = faixa();
    /* faixa de destaque: N atualizações */
    if (ban) {
        double y = TOPO + 10 - rolagem, h = BAN_H - 14;
        if (y + h > TOPO) {
            cairo_pattern_t *g = cairo_pattern_create_linear(lx, 0, lx + lw, 0);
            unsigned a = strtoul(T.ok + 1, NULL, 16);
            cairo_pattern_add_color_stop_rgb(g, 0, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0);
            cairo_pattern_add_color_stop_rgb(g, 1, 0.09, 0.45, 0.55);
            ret_arred(lx, y, lw, h, 16); cairo_set_source(cr, g); cairo_fill(cr); cairo_pattern_destroy(g);
            hex("#ffffff", 0.9); ic_setas(lx + 36, y + h / 2, 15);
            char t[96]; snprintf(t, sizeof t, n_pend() == 1 ? _("1 atualização disponível") : _("%d atualizações disponíveis"), n_pend());
            hex("#ffffff", 1); texto(t, lx + 66, y + 30, 17, 1, lw - 66 - 190, 0);
            hex("#ffffff", 0.85); texto(rodando_todos() ? (todos_t ? _("atualizando um por vez, pode continuar usando o tablet") : _("conferindo o catálogo..."))
                                     : _("os apps ficam guardados; seus dados não são tocados"), lx + 66, y + 52, 11.5, 0, lw - 66 - 190, 0);
            double bx = lx + lw - 176, by = y + (h - BH) / 2;
            hex("#ffffff", rodando_todos() ? 0.55 : 1); ret_arred(bx, by, 162, BH, BH / 2); cairo_fill(cr);
            hex(T.ok, 1); texto(rodando_todos() ? _("Atualizando...") : _("Atualizar tudo"), bx + 81, by + 29, 15, 1, 150, 1);
        }
    }
    /* cartões dos apps */
    for (int k = 0; k < nvis; k++) {
        Item *a = &it[vis[k]]; double y = TOPO + ban + k * LINHA - rolagem + 8, ch = LINHA - 10;
        if (y > H || y + ch < TOPO) continue;
        est_cartao(cr, lx, y, lw, ch, 0);
        if (pendente(a)) { hex(T.ok, 1); ret_arred(lx, y + 14, 4, ch - 28, 2); cairo_fill(cr); }   /* marca lateral */
        desenha_icone_app(a, lx + 14, y + (ch - 60) / 2, 60);
        double tx = lx + 90, maxw = lw - 90 - BW - 26;
        hex(T.texto, 1); texto(a->nome, tx, y + 26, 16.5, 1, maxw, 0);
        hex(T.texto2, 1); texto(a->desc, tx, y + 46, 12, 0, maxw, 0);
        /* etiquetas */
        double ex = tx, ey = y + 56; char t[64];
        if (eh_novo(a)) ex += etiqueta(_("NOVO"), ex, ey, "#e07a2e") + 6;
        if (pendente(a)) {
            char iv[64]; snprintf(iv, sizeof iv, "%s", a->inst); iv[strcspn(iv, "*")] = 0;
            if (strcmp(iv, a->ver)) snprintf(t, sizeof t, "%s → %s", iv, a->ver); else snprintf(t, sizeof t, _("nova revisão %s"), a->ver);
            ex += etiqueta(t, ex, ey, T.ok) + 6;
        } else if (a->inst[0]) ex += etiqueta(_("instalado"), ex, ey, T.ok) + 6;
        if (ex - tx < maxw - 90) ex += etiqueta(_(a->cat), ex, ey, cor_de(a->cat)) + 6;
        tamanho(a->kb, t, sizeof t);
        if (ex - tx < maxw - 50) { hex(T.texto2, 1); texto(t, ex + 2, ey + 13, 10.5, 0, maxw - (ex - tx), 0); }
        const char *rot; TipoBotao tb = tipo_botao(a, &rot);
        desenha_botao(lx + lw - BW - 14, y + (ch - BH) / 2.0, BW, BH, tb, rot);
    }
    if (!nvis) {   /* vazio: ícone grande + texto */
        double cx = ESQ + (W - ESQ) / 2.0, cy = TOPO + ban + (H - TOPO - ban) / 2.0 - 20;
        hex(T.texto2, 0.18); cairo_arc(cr, cx, cy, 34, 0, 2 * M_PI); cairo_fill(cr);
        hex(T.texto2, 0.9);
        if (cat_sel == C_ATUAL || cat_sel == C_INST) ic_check(cx, cy, 18); else if (cat_sel == C_NOVOS) ic_estrela(cx, cy, 18); else ic_grade(cx, cy, 16);
        const char *m = !tem_sd ? _("Sem a área de dados: os apps não podem ser instalados.") :
            filho && !strcmp(acao_verbo, "atualizar") && !n ? _("Baixando o catálogo...") : !n ? _("Catálogo vazio ou sem conexão. Toque em ↻ para tentar de novo.") :
            cat_sel == C_NOVOS ? _("Nada novo nos últimos 7 dias. Veja \"Todos\".") : cat_sel == C_ATUAL ? _("Tudo em dia: nenhum app precisa de atualização.") :
            cat_sel == C_INST ? _("Nenhum app instalado ainda.") : _("Nada nesta categoria.");
        hex(T.texto, 1); texto(m, cx, cy + 62, 14, 1, W - ESQ - 40, 1);
    }
    /* coluna de categorias */
    hex(T.lateral, 1); cairo_rectangle(cr, 0, TOPO, ESQ, H - TOPO); cairo_fill(cr);
    hex(T.sombra, T.escuro ? 0.3 : 0.06); cairo_rectangle(cr, ESQ, TOPO, 3, H - TOPO); cairo_fill(cr);
    for (int i = 0; i < ncats; i++) {
        double y = TOPO + 8 + i * CAT_H - rol_cat; if (y + CAT_H < TOPO || y > H) continue;
        int sel = i == cat_sel;
        if (sel) { hex(T.destaque, 1); ret_arred(8, y, ESQ - 16, CAT_H - 6, 12); cairo_fill(cr); }
        ic_categoria(i, 30, y + (CAT_H - 6) / 2.0, sel);
        if (ESQ < 100) {   /* retrato: só o ícone; atualizações pendentes viram um ponto verde */
            if (i == C_ATUAL && ncat[i] > 0) { hex(T.ok, 1); cairo_arc(cr, 44, y + 10, 6, 0, 2 * M_PI); cairo_fill(cr); }
            continue;
        }
        hex(sel ? "#ffffff" : T.texto, 1); texto(_(cats[i]), 50, y + 26, 13.5, sel, ESQ - 50 - 40, 0);
        if (ncat[i] || i == C_ATUAL) {
            char c[8]; snprintf(c, sizeof c, "%d", ncat[i]);
            double cw = larg(c, 11, 1) + 12; if (cw < 24) cw = 24; double cx = ESQ - 14 - cw, cy = y + (CAT_H - 6) / 2.0 - 10;
            int destaca = i == C_ATUAL && ncat[i] > 0;
            hex(destaca ? T.ok : sel ? "#ffffff" : T.texto2, destaca ? 1 : sel ? 0.25 : 0.15); ret_arred(cx, cy, cw, 20, 10); cairo_fill(cr);
            hex(destaca || sel ? "#ffffff" : T.texto2, 1); texto(c, cx + cw / 2, cy + 14.5, 11, 1, 0, 1);
        }
    }
    /* cabeçalho: título, status ao vivo, Atualizar tudo e ↻ */
    hex(T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    hex(T.destaque, 1); ret_arred(14, 11, 36, 36, 10); cairo_fill(cr);   /* marca: sacola */
    hex("#ffffff", 1); cairo_set_line_width(cr, 2.2);
    ret_arred(22, 23, 20, 16, 3); cairo_stroke(cr); cairo_new_path(cr); cairo_arc(cr, 32, 23, 5, M_PI, 2 * M_PI); cairo_stroke(cr);
    int np = n_pend(); double txtw = (np && !rodando_todos() ? bt_tudo_x() : W - 136) - 64 - 10;
    hex(T.barra_txt, 1); texto(_("Loja de aplicativos"), 62, 25, 16, 1, txtw, 0);
    char stb[80]; snprintf(stb, sizeof stb, np == 1 ? _("1 app com atualização") : np ? _("%d apps com atualização") : _("Seus apps estão em dia."), np);
    const char *st = ao_vivo[0] ? ao_vivo : msg[0] ? msg : stb;
    hex("#b9d0e8", 1); texto(st, 62, 45, 12, 0, txtw, 0);
    if (np && !rodando_todos()) {
        double bx = bt_tudo_x(); char r[48]; snprintf(r, sizeof r, W < 600 ? _("Atualizar (%d)") : _("Atualizar tudo (%d)"), np);
        hex(filho ? "#5b7894" : T.ok, 1); ret_arred(bx, 9, BT_TUDO_W, 40, 20); cairo_fill(cr);
        hex("#ffffff", 1); texto(r, bx + BT_TUDO_W / 2, 34, 14, 1, BT_TUDO_W - 16, 1);
    }
    /* ⚙ endereço da loja (09/12: abre Configurações → Sistema → Endereço da loja) */
    hex("#ffffff", 0.12); ret_arred(W - 126, 9, 54, 40, 12); cairo_fill(cr);
    est_glifo(cr, "engrenagem", W - 99, 29, 22, "#ffffff", 1);
    /* ↻ catálogo (gira enquanto baixa) */
    double rx = W - 64, cxr = rx + 27, cyr = 29;
    hex("#ffffff", 0.12); ret_arred(rx, 9, 54, 40, 12); cairo_fill(cr);
    cairo_save(cr); cairo_translate(cr, cxr, cyr);
    if (filho && !strcmp(acao_verbo, "atualizar")) cairo_rotate(cr, fase * 0.6);
    hex("#ffffff", 1); ic_setas(0, 0, 11); cairo_restore(cr);
    /* progresso: determinado no "Atualizar tudo", indeterminado nas outras ações */
    if (filho) {
        hex("#ffffff", 0.12); cairo_rectangle(cr, 0, TOPO - 3, W, 3); cairo_fill(cr);
        hex(T.ok, 1);
        if (rodando_todos() && todos_t) cairo_rectangle(cr, 0, TOPO - 3, W * (todos_i - 0.5) / todos_t, 3);
        else { double p = (fase % 20) / 20.0; cairo_rectangle(cr, W * p - 120, TOPO - 3, 240, 3); }
        cairo_fill(cr);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    cairo_surface_flush(sup); if (d) XFlush(d);
}

/* ---------- ações ---------- */
static void executa(const char *verbo, const char *id) {
    if (filho) {   /* uma por vez: apps entram na fila (catálogo e "tudo" não enfileiram) */
        if (id && nfila < MAXFILA && na_fila(id) < 0 && strcmp(acao_id, id)) {
            snprintf(fila_verbo[nfila], 12, "%s", verbo); snprintf(fila_id[nfila], 48, "%s", id); nfila++;
            snprintf(msg, sizeof msg, _("%d na fila"), nfila);
        }
        return;
    }
    snprintf(acao_id, sizeof acao_id, "%s", id ? id : ""); snprintf(acao_verbo, sizeof acao_verbo, "%s", verbo);
    todos_i = todos_t = 0; todos_nome[0] = 0; ao_vivo[0] = 0;
    snprintf(msg, sizeof msg, "%s", !strcmp(verbo, "atualizar") ? _("Conferindo o catálogo...") : !strcmp(verbo, "remover") ? _("Removendo...") :
             !strcmp(verbo, "atualizar-todos") ? _("Atualizando todos os apps...") : _("Baixando e instalando..."));
    unlink(LOG);
    pid_t p = fork();
    if (p == 0) {
        FILE *o = freopen(LOG, "w", stdout); (void)o; dup2(1, 2);
        execlp("lojactl", "lojactl", verbo, id, (char *)NULL); _exit(127);
    }
    if (p > 0) filho = p;
}
/* última linha não vazia do log do lojactl */
static void ultima_linha(char *out, size_t sz) {
    out[0] = 0; FILE *f = fopen(LOG, "r"); char l[200];
    if (f) { while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; if (l[0]) snprintf(out, sz, "%s", l); } fclose(f); }
}
/* enquanto roda: mostra o que o lojactl está fazendo; no "tudo", "[i/n] Nome" vira progresso */
static int acompanha(void) {
    char l[200]; ultima_linha(l, sizeof l); if (!l[0] || !strcmp(l, ao_vivo)) return 0;
    int i, t, c = 0;
    if (sscanf(l, "[%d/%d] %n", &i, &t, &c) == 2 && c > 0) {
        int mudou_item = i != todos_i; todos_i = i; todos_t = t; snprintf(todos_nome, sizeof todos_nome, "%s", l + c);
        snprintf(ao_vivo, sizeof ao_vivo, _("Atualizando %d de %d: %s"), i, t, todos_nome);
        if (mudou_item && i > 1) carrega();   /* o anterior terminou: some da lista de pendentes */
    } else if (!strncmp(l, "baixando ", 9)) snprintf(ao_vivo, sizeof ao_vivo, _("Baixando %s"), l + 9);
    else snprintf(ao_vivo, sizeof ao_vivo, "%s", l);
    ao_vivo[0] = ao_vivo[0] >= 'a' && ao_vivo[0] <= 'z' ? ao_vivo[0] - 32 : ao_vivo[0];
    return 1;
}
static void fim_acao(void) {
    int era_catalogo = !strcmp(acao_verbo, "atualizar");
    filho = 0; acao_id[0] = 0; acao_verbo[0] = 0; ao_vivo[0] = 0; todos_nome[0] = 0; todos_i = todos_t = 0;
    ultima_linha(msg, sizeof msg);
    if (!strncmp(msg, "OK: ", 4)) memmove(msg, msg + 4, strlen(msg + 4) + 1);
    else if (!strncmp(msg, "ERRO: ", 6)) memmove(msg, msg + 6, strlen(msg + 6) + 1);
    if (msg[0] >= 'a' && msg[0] <= 'z') msg[0] -= 32;
    carrega();
    if (era_catalogo && !cat_fixa && cat_sel == C_NOVOS && !nvis) { cat_sel = n_pend() ? C_ATUAL : C_TODOS; filtra(); }
    if (era_catalogo && aviso_fixo[0]) snprintf(msg, sizeof msg, "%s", aviso_fixo);
    if (nfila) {
        char v[12], id[48]; snprintf(v, sizeof v, "%s", fila_verbo[0]); snprintf(id, sizeof id, "%s", fila_id[0]);
        memmove(fila_verbo, fila_verbo + 1, sizeof fila_verbo[0] * (nfila - 1)); memmove(fila_id, fila_id + 1, sizeof fila_id[0] * (nfila - 1)); nfila--;
        char ult[200]; snprintf(ult, sizeof ult, "%s", msg);
        executa(v, id);
        if (ult[0]) snprintf(msg, sizeof msg, "%s · %s", ult, nfila ? _("seguindo a fila") : _("último da fila"));
    }
}
static void atualizar_tudo(void) {
    if (filho || !n_pend()) return;
    nfila = 0;   /* o "tudo" cobre a fila de atualizações */
    executa("atualizar-todos", NULL);
}
/* devolve 1 para sair */
static void acao_app(Item *a, const char *verbo) {
    if ((filho && !strcmp(acao_id, a->id)) || rodando_todos()) return;
    int f = na_fila(a->id);
    if (f >= 0) {
        memmove(fila_verbo + f, fila_verbo + f + 1, sizeof fila_verbo[0] * (nfila - f - 1));
        memmove(fila_id + f, fila_id + f + 1, sizeof fila_id[0] * (nfila - f - 1)); nfila--;
        snprintf(msg, sizeof msg, _("Removido da fila: %s"), a->nome); return;
    }
    executa(verbo, a->id);
}
static int toque_det(int x, int y) {
    Item *a = &it[det];
    for (int i = 0; i < nzd; i++) if (x >= zd[i].x && x <= zd[i].x + zd[i].w && y >= zd[i].y && y <= zd[i].y + zd[i].h) {
        char cmd[300];
        switch (zd[i].id) {
        case 1: det = -1; filtra(); return 0;
        case 2: acao_app(a, "instalar"); return 0;   /* instalar e atualizar são o mesmo verbo no lojactl */
        case 3: if (exec_do_app(a->id, cmd, sizeof cmd)) est_executa(cmd); return 0;
        case 4: acao_app(a, "remover"); return 0;
        }
    }
    return 0;
}
static int toque(int x, int y) {
    if (det >= 0) return toque_det(x, y);
    if (y < TOPO) {
        if (x >= W - 72) { if (!filho) executa("atualizar", NULL); }
        else if (x >= W - 134) est_executa("configuracoes loja");
        else if (n_pend() && !rodando_todos() && x >= bt_tudo_x() - 8 && x <= bt_tudo_x() + BT_TUDO_W + 8) atualizar_tudo();
        return 0;
    }
    if (x < ESQ) { int i = (y - TOPO - 8 + rol_cat) / CAT_H; if (i >= 0 && i < ncats) { cat_sel = i; rolagem = 0; filtra(); } return 0; }
    double lx = ESQ + 10, lw = W - ESQ - 20; int ban = faixa();
    if (ban) {   /* botão da faixa */
        double yb = TOPO + 10 - rolagem, h = BAN_H - 14, bx = lx + lw - 176, by = yb + (h - BH) / 2;
        if (x >= bx - 10 && x <= bx + 172 && y >= by - 10 && y <= by + BH + 10) { atualizar_tudo(); return 0; }
    }
    int k = (int)floor((y + rolagem - TOPO - ban - 8) / (double)LINHA); if (k < 0 || k >= nvis) return 0;
    double yy = TOPO + ban + k * LINHA - rolagem + 8, ch = LINHA - 10, bx = lx + lw - BW - 14, by = yy + (ch - BH) / 2.0;
    Item *a = &it[vis[k]];
    if (x < bx - 12 || x > bx + BW + 12 || y < by - 12 || y > by + BH + 12) {
        /* 19/12: tocar no cartão (fora do botão) abre a tela de detalhes */
        if (y >= yy && y <= yy + ch && x >= lx && x <= lx + lw) { det = vis[k]; rol_det = 0; rol_det_max = 0; }
        return 0;
    }
    acao_app(a, !a->inst[0] || pendente(a) ? "instalar" : "remover");
    return 0;
}
int main(int argc, char **argv) {
    /* loja --categoria NOME --aviso TEXTO  (ex.: "navegador" sem nenhum navegador instalado) */
    const char *cat_pedida = NULL, *aviso = NULL;
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], "--categoria")) cat_pedida = argv[++i];
        else if (!strcmp(argv[i], "--aviso")) aviso = argv[++i];
    }
    /* pré-visualização sem X (notebook): LOJA_PNG=saida.png [LOJA_CAT=n] [LOJA_SIMULA="i/t Nome"] */
    if (getenv("LOJA_PNG")) {
        W = getenv("LOJA_W") ? atoi(getenv("LOJA_W")) : 800; H = getenv("LOJA_H") ? atoi(getenv("LOJA_H")) : 451;   /* retrato: 480x771 */
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        tema_carrega(); idioma_inicia("loja"); carrega();
        cat_sel = getenv("LOJA_CAT") ? atoi(getenv("LOJA_CAT")) : n_pend() ? C_ATUAL : C_TODOS; filtra();
        const char *sim = getenv("LOJA_SIMULA");
        if (sim && sscanf(sim, "%d/%d %63[^\n]", &todos_i, &todos_t, todos_nome) == 3) {
            filho = 1; snprintf(acao_verbo, sizeof acao_verbo, "atualizar-todos"); fase = 3;
            snprintf(ao_vivo, sizeof ao_vivo, _("Atualizando %d de %d: %s"), todos_i, todos_t, todos_nome);
        }
        if (getenv("LOJA_DET")) for (int i = 0; i < n; i++) if (!strcmp(it[i].id, getenv("LOJA_DET"))) det = i;
        if (getenv("LOJA_ROL")) { desenha(); rol_det = atoi(getenv("LOJA_ROL")); }
        desenha(); cairo_surface_write_to_png(sup, getenv("LOJA_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    tema_carrega(); idioma_inicia("loja");   /* antes de qualquer desenho (lição de 08/12) */
    if (est_ja_aberto(d, "loja")) return 0;
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Loja de aplicativos"), "loja");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega();
    cat_sel = n_pend() ? C_ATUAL : C_NOVOS; filtra(); if (!nvis) { cat_sel = C_TODOS; filtra(); }
    if (cat_pedida) for (int i = 0; i < ncats; i++) if (!strcasecmp(cats[i], cat_pedida)) { cat_sel = i; cat_fixa = 1; filtra(); }
    if (aviso) { snprintf(aviso_fixo, sizeof aviso_fixo, "%s", _(aviso)); snprintf(msg, sizeof msg, "%s", aviso_fixo); }   /* traduzido pelo catálogo da loja */
    if (tem_sd) executa("atualizar", NULL);
    int px = 0, py = 0, rol0 = 0, arrastou = 0, apertado = 0; XEvent e;
    for (;;) {
        while (!XPending(d)) {
            fd_set fsd; FD_ZERO(&fsd); FD_SET(ConnectionNumber(d), &fsd);
            struct timeval tv = {0, 250000};
            select(ConnectionNumber(d) + 1, &fsd, NULL, NULL, &tv);
            if (filho) {
                if (waitpid(filho, NULL, WNOHANG) == filho) fim_acao();
                else { acompanha(); fase++; }
                if (!apertado) desenha();   /* animação/progresso (não redesenha no meio de um arraste) */
            }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); filtra(); desenha();
        } else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) { if (det >= 0) { det = -1; filtra(); desenha(); } else break; }
        else if (e.type == ButtonPress && e.xbutton.button == 1) {
            px = e.xbutton.x; py = e.xbutton.y; rol0 = det >= 0 ? rol_det : px < ESQ ? rol_cat : rolagem; arrastou = 0; apertado = 1;
            est_marca_toque(cr, sup, px, py); XFlush(d);
        } else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {
            if (det >= 0) { rol_det += e.xbutton.button == 4 ? -60 : 60; if (rol_det < 0) rol_det = 0; if (rol_det > rol_det_max) rol_det = rol_det_max; }
            else { rolagem += e.xbutton.button == 4 ? -LINHA : LINHA; filtra(); }
            desenha();
        } else if (e.type == MotionNotify && apertado) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (abs(dy) > 12 && py > TOPO) arrastou = 1;
            if (arrastou && det >= 0) { rol_det = rol0 - dy; if (rol_det > rol_det_max) rol_det = rol_det_max; if (rol_det < 0) rol_det = 0; desenha(); }
            else if (arrastou && px > ESQ) { rolagem = rol0 - dy; filtra(); desenha(); }
            else if (arrastou) {
                int m = ncats * CAT_H + 16 - (H - TOPO); if (m < 0) m = 0;
                rol_cat = rol0 - dy; if (rol_cat > m) rol_cat = m; if (rol_cat < 0) rol_cat = 0; desenha();
            }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && apertado) {
            apertado = 0;
            if (!arrastou) { if (toque(px, py)) break; }
            desenha();
        }
    }
    return 0;
}
