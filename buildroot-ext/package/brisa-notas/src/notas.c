/*
 * notas — Brisa Notas (C1 do docs/28, 21/12/2026): notas rápidas para o tablet.
 *   - lista de notas (mais recente primeiro) com busca (sem acento e sem maiúsculas: "acucar" acha "Açúcar");
 *   - criar, editar e apagar (vai para a lixeira, com Desfazer; a Lixeira restaura ou apaga de vez);
 *   - salva sozinho (1,5 s depois de parar de digitar, ao voltar, ao fechar e no SIGTERM);
 *   - cada nota é um .txt em /root/Notas (a 1ª linha é o título e dá o nome do arquivo): abre em qualquer editor e
 *     vai para o NAS pelo backup ("Documentos"/"Outros pessoais"). Lixeira: /root/Notas/.lixeira/.
 * Toque: arrastar rola; tocar põe o cursor; segurar seleciona a palavra (arrastar estende) e abre a barra
 * Copiar/Recortar/Colar/Apagar/Selecionar tudo, com alças. Teclado virtual: abre ao tocar no texto; a janela encolhe
 * e o cursor fica sempre à vista.
 * Leveza: nenhum temporizador parado (o select só tem prazo enquanto há texto por salvar); desenho em buffer duplo;
 * quebra de linhas recalculada só quando o texto ou a largura mudam.
 * Uso: notas [--nova | arquivo.txt]
 * Teste: NOTAS_DIR=<pasta> (no lugar de /root/Notas) e NOTAS_ESTADO=<arquivo> (estado + zonas a cada desenho;
 * usado pelo notas-teste). Prévia no PC: NOTAS_PNG=saida.png NOTAS_TELA=0|1|2.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <sys/select.h>
#include <time.h>
#include <utime.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char DIRN[400], LIXO[420];
static volatile sig_atomic_t sair;

/* ---- zonas ---- */
enum { Z_BUSCA = 1, Z_NOVA, Z_LIXEIRA, Z_LIMPA_BUSCA, Z_VOLTAR = 10, Z_APAGAR, Z_CORPO, Z_TECLADO, Z_DESFAZ = 20,
       Z_ESVAZIAR = 30, Z_D_REST = 40, Z_D_APAGA, Z_D_CANCELA, Z_D_ESV_SIM, Z_D_ESV_NAO, Z_LISTA = 90, Z_ITEM = 100,
       Z_COPIAR = 9101, Z_RECORTAR, Z_COLAR, Z_APAGA_SEL, Z_TUDO, Z_ALCA0 = 9110, Z_ALCA1 = 9111 };

/* ---- notas ---- */
typedef struct { char arq[256]; char tit[128]; char pre[160]; time_t mt; } Nota;
static Nota *nt; static int nn, ncap;
static int *vis; static int nvis;
static char busca[128]; static int foco_busca;
enum { T_LISTA, T_EDITA, T_LIXEIRA };
static int tela = T_LISTA;
static double rol_lista;
static char aviso[200]; static char desfaz_de[600], desfaz_para[600];   /* última nota mandada para a lixeira */
static int dlg = -1;              /* lixeira: nota escolhida (diálogo) */
static int dlg_esvaziar;

/* ---- editor ---- */
static char *tx; static int tl, tcap;
static int cur, sa = -1, sb = -1;   /* cursor e seleção [sa, sb) */
static char arq_atual[600];
static int sujo; static double t_edicao;
static int foco_corpo, teclado_vis;
static double rol;                   /* rolagem do corpo (px) */
static int barra;                    /* barra Copiar/Colar aberta */
static int seguir_cursor;            /* no próximo desenho, rola até o cursor */

static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void teclado(int sim) {
    if (sim == teclado_vis) return;
    teclado_vis = sim;
    if (d) { if (sim) est_foca(d, win); est_executa(sim ? "teclado mostrar" : "teclado esconder"); }
}

/* ---------------------------------------------------------------- arquivos */
static int cmp_nota(const void *a, const void *b) {
    const Nota *x = a, *y = b; return x->mt < y->mt ? 1 : x->mt > y->mt ? -1 : strcmp(x->tit, y->tit);
}
static void titulo_previa(const char *b, char *tit, size_t nt_, char *pre, size_t np) {
    const char *s = b; while (*s == '\n' || *s == ' ' || *s == '\t' || *s == '\r') s++;
    size_t k = strcspn(s, "\n"); snprintf(tit, nt_, "%.*s", (int)(k < nt_ - 1 ? k : nt_ - 1), s);
    s += k; size_t j = 0; pre[0] = 0;
    for (; *s && j + 2 < np; s++) {   /* prévia: o resto numa linha só */
        if (*s == '\n' || *s == '\t' || *s == '\r') { if (j && pre[j - 1] != ' ') pre[j++] = ' '; continue; }
        if (*s == ' ' && (!j || pre[j - 1] == ' ')) continue;
        pre[j++] = *s;
    }
    while (j && ((unsigned char)pre[j - 1] & 0xC0) == 0x80) j--;
    if (j && ((unsigned char)pre[j - 1] & 0xC0) == 0xC0) j--;
    pre[j] = 0;
}
static void filtra(void) {
    free(vis); vis = malloc(sizeof *vis * (nn + 1)); nvis = 0;
    for (int i = 0; i < nn; i++) {
        if (busca[0] && tela == T_LISTA) {
            if (!tu_contem(nt[i].tit, busca)) {   /* o título não tem: procura no texto inteiro */
                char *b = tu_le(nt[i].arq, NULL); int ok = b && tu_contem(b, busca); free(b);
                if (!ok) continue;
            }
        }
        vis[nvis++] = i;
    }
}
static void carrega_lista(void) {
    const char *pasta = tela == T_LIXEIRA ? LIXO : DIRN;
    nn = 0; DIR *dd = opendir(pasta); struct dirent *e;
    while (dd && (e = readdir(dd))) {
        size_t l = strlen(e->d_name);
        if (e->d_name[0] == '.' || l < 5 || strcmp(e->d_name + l - 4, ".txt")) continue;
        if (nn == ncap) { ncap = ncap ? ncap * 2 : 64; nt = realloc(nt, sizeof *nt * ncap); }
        Nota *n = &nt[nn]; snprintf(n->arq, sizeof n->arq, "%s/%s", pasta, e->d_name);
        struct stat st; if (stat(n->arq, &st) || !S_ISREG(st.st_mode)) continue;
        n->mt = st.st_mtime;
        char b[1200] = ""; FILE *f = fopen(n->arq, "r");
        if (f) { size_t r = fread(b, 1, sizeof b - 1, f); b[r] = 0; fclose(f); }
        titulo_previa(b, n->tit, sizeof n->tit, n->pre, sizeof n->pre);
        if (!n->tit[0]) snprintf(n->tit, sizeof n->tit, "%.*s", (int)(l - 4), e->d_name);
        nn++;
    }
    if (dd) closedir(dd);
    qsort(nt, nn, sizeof *nt, cmp_nota);
    filtra();
}
/* nome livre na pasta: "Base.txt", "Base (2).txt"... (o arquivo da própria nota conta como livre) */
static void nome_livre(const char *pasta, const char *base, const char *meu, char *o, size_t n) {
    for (int k = 1; k < 1000; k++) {
        if (k == 1) snprintf(o, n, "%s/%s.txt", pasta, base); else snprintf(o, n, "%s/%s (%d).txt", pasta, base, k);
        if ((meu && !strcmp(o, meu)) || !tu_existe(o)) return;
    }
}
/* o arquivo atual já tem o nome certo para esse título? ("Base.txt" ou "Base (k).txt") */
static int nome_casa(const char *arq, const char *base) {
    const char *b = strrchr(arq, '/'); b = b ? b + 1 : arq;
    size_t lb = strlen(base);
    if (strncmp(b, base, lb)) return 0;
    if (!strcmp(b + lb, ".txt")) return 1;
    int k; char fim[8]; return sscanf(b + lb, " (%d)%7s", &k, fim) == 2 && !strcmp(fim, ".txt");
}
static void salva(void) {
    if (!sujo) return;
    sujo = 0;
    int vazio = 1; for (int i = 0; i < tl; i++) if (tx[i] != ' ' && tx[i] != '\n' && tx[i] != '\t') { vazio = 0; break; }
    if (vazio) {   /* nota vazia não fica guardada */
        if (arq_atual[0]) { unlink(arq_atual); arq_atual[0] = 0; }
        return;
    }
    char base[96], novo[600]; tu_nome_arquivo(tx, base, sizeof base, _("Nota"));
    if (arq_atual[0] && nome_casa(arq_atual, base)) snprintf(novo, sizeof novo, "%s", arq_atual);
    else nome_livre(DIRN, base, arq_atual[0] ? arq_atual : NULL, novo, sizeof novo);
    tu_mkdir_p(DIRN);
    int tem_nl = tl && tx[tl - 1] == '\n';
    if (!tem_nl) { tx[tl] = '\n'; }   /* arquivo de texto termina com \n (há folga no buffer) */
    if (tu_grava(novo, tx, tl + !tem_nl)) { sujo = 1; snprintf(aviso, sizeof aviso, _("Não consegui salvar: %s"), strerror(errno)); }
    else if (arq_atual[0] && strcmp(arq_atual, novo)) unlink(arq_atual);
    tx[tl] = 0;
    if (!sujo) snprintf(arq_atual, sizeof arq_atual, "%s", novo);
}
static void marca_sujo(void) { sujo = 1; t_edicao = agora(); }

/* ---------------------------------------------------------------- texto do editor */
static void garante(int extra) {
    if (tl + extra + 2 <= tcap) return;
    while (tl + extra + 2 > tcap) tcap = tcap ? tcap * 2 : 4096;
    tx = realloc(tx, tcap);
}
static int lay_ok;
static void sel_limpa(void) { sa = sb = -1; }
static int tem_sel(void) { return sa >= 0 && sb > sa; }
static void apaga_faixa(int a, int b) {
    if (b <= a) return;
    memmove(tx + a, tx + b, tl - b + 1); tl -= b - a;
    if (cur > b) cur -= b - a; else if (cur > a) cur = a;
    lay_ok = 0; marca_sujo(); seguir_cursor = 1;
}
static void insere(const char *s, int n) {
    if (tem_sel()) { int a = sa; apaga_faixa(sa, sb); cur = a; sel_limpa(); }
    if (tl + n > (4 << 20) - 16) return;
    garante(n); memmove(tx + cur + n, tx + cur, tl - cur + 1); memcpy(tx + cur, s, n); tl += n; cur += n;
    lay_ok = 0; marca_sujo(); seguir_cursor = 1;
}
static int abre_arquivo(const char *arq) {
    int n = 0; char *b = tu_le(arq, &n); if (!b) return 0;
    free(tx); tx = b; tl = n; tcap = n + 1;
    for (int i = 0; i < tl; i++) if (!tx[i]) { tl = i; break; }   /* binário: até o 1º zero */
    garante(16); tx[tl] = 0;
    snprintf(arq_atual, sizeof arq_atual, "%s", arq);
    cur = tl; while (cur > 0 && tx[cur - 1] == '\n') cur--;   /* cursor no fim do texto */
    sel_limpa(); sujo = 0; rol = 0; lay_ok = 0; barra = 0; seguir_cursor = 1;
    return 1;
}
static void abre_nota(int i) {
    if (i < 0 || i >= nn) return;
    if (!abre_arquivo(nt[i].arq)) { snprintf(aviso, sizeof aviso, _("Não consegui abrir a nota.")); return; }
    tela = T_EDITA; foco_corpo = 0; teclado(0); foco_busca = 0; aviso[0] = 0;
}
static void nova_nota(void) {
    free(tx); tx = NULL; tl = tcap = 0; garante(16); tx[0] = 0;
    arq_atual[0] = 0; cur = 0; sel_limpa(); sujo = 0; rol = 0; lay_ok = 0; barra = 0;
    tela = T_EDITA; foco_corpo = 1; foco_busca = 0; aviso[0] = 0; teclado(1);
}
static void volta_lista(void) {
    salva(); teclado(0); foco_corpo = 0; barra = 0; tela = T_LISTA; carrega_lista();
}
/* manda o arquivo para a lixeira (nome livre lá); guarda para o Desfazer */
static int para_lixeira(const char *arq) {
    tu_mkdir_p(LIXO);
    const char *b = strrchr(arq, '/'); b = b ? b + 1 : arq;
    char base[300]; snprintf(base, sizeof base, "%.*s", (int)strlen(b) - 4, b);
    char dest[600]; nome_livre(LIXO, base, NULL, dest, sizeof dest);
    if (rename(arq, dest)) return 0;
    snprintf(desfaz_de, sizeof desfaz_de, "%s", dest); snprintf(desfaz_para, sizeof desfaz_para, "%s", arq);
    return 1;
}
static void apaga_nota(void) {
    salva();
    if (arq_atual[0] && para_lixeira(arq_atual)) snprintf(aviso, sizeof aviso, _("Nota movida para a lixeira."));
    arq_atual[0] = 0; sujo = 0; teclado(0); foco_corpo = 0; barra = 0; tela = T_LISTA; carrega_lista();
}
static void restaura(const char *de, const char *para_sugerido) {
    const char *b = strrchr(para_sugerido, '/'); b = b ? b + 1 : para_sugerido;
    char base[300], dest[600]; snprintf(base, sizeof base, "%.*s", (int)strlen(b) - 4, b);
    nome_livre(DIRN, base, NULL, dest, sizeof dest); tu_mkdir_p(DIRN);
    if (rename(de, dest) == 0) {
        utime(dest, NULL);   /* volta para o alto da lista */
        snprintf(aviso, sizeof aviso, _("Nota restaurada."));
    }
}

/* ---------------------------------------------------------------- quebra de linhas */
typedef struct { int a, b; } Lin;   /* [a, b) sem o \n */
static Lin *ln; static int nl, lcap;
static double lay_w, lay_tam, adv[128], adv_tam;
static double TAM = 17, LH = 26;   /* fonte do corpo e altura da linha (com o EST_FONTE) */
static cairo_t *mcr;               /* só para medir */
static double mede(const char *s, int n) {
    double w = 0;
    if (adv_tam != TAM) { adv_tam = TAM; for (int i = 0; i < 128; i++) adv[i] = -1; }
    for (int i = 0; i < n; ) {
        unsigned char c = (unsigned char)s[i];
        if (c < 128) {
            if (adv[c] < 0) { char t[2] = {c >= 32 ? (char)c : ' ', 0}; cairo_text_extents_t te; cairo_text_extents(mcr, t, &te); adv[c] = te.x_advance; }
            w += adv[c]; i++;
        } else {
            int j = tu_prox(s, i, n); char t[8]; int k = j - i < 7 ? j - i : 7; memcpy(t, s + i, k); t[k] = 0;
            cairo_text_extents_t te; cairo_text_extents(mcr, t, &te); w += te.x_advance; i = j;
        }
    }
    return w;
}
static void poe_lin(int a, int b) {
    if (nl == lcap) { lcap = lcap ? lcap * 2 : 256; ln = realloc(ln, sizeof *ln * lcap); }
    ln[nl].a = a; ln[nl].b = b; nl++;
}
static void layout(double larg) {
    if (lay_ok && lay_w == larg && lay_tam == TAM) return;
    if (!mcr) { cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1); mcr = cairo_create(s); cairo_surface_destroy(s); }
    cairo_select_font_face(mcr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(mcr, TAM);
    nl = 0; int p = 0;
    for (;;) {
        int fimp = p; while (fimp < tl && tx[fimp] != '\n') fimp++;
        int a = p;
        if (a == fimp) poe_lin(a, a);
        while (a < fimp) {
            double w = 0; int i = a, esp = -1;
            while (i < fimp) {
                int j = tu_prox(tx, i, fimp); double cw = mede(tx + i, j - i);
                if (w + cw > larg && i > a) break;
                w += cw; if (tx[i] == ' ') esp = j; i = j;
            }
            if (i < fimp && esp > a) i = esp;   /* quebra depois do último espaço */
            poe_lin(a, i); a = i;
        }
        if (fimp >= tl) break;
        p = fimp + 1;
    }
    lay_ok = 1; lay_w = larg; lay_tam = TAM;
}
static int lin_de(int idx) {   /* linha do índice (na quebra automática: a de baixo) */
    int lo = 0, hi = nl - 1;
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (ln[m].a <= idx) lo = m; else hi = m - 1; }
    return lo;
}
static double x_em(int l, int idx) { if (idx > ln[l].b) idx = ln[l].b; return mede(tx + ln[l].a, idx - ln[l].a); }
static int idx_em(int l, double x) {
    int i = ln[l].a, melhor = i; double w = 0, dm = fabs(x);
    while (i < ln[l].b) {
        int j = tu_prox(tx, i, ln[l].b); w += mede(tx + i, j - i);
        if (fabs(w - x) < dm) { dm = fabs(w - x); melhor = j; }
        i = j;
    }
    /* linha quebrada automaticamente: o fim dela é o começo da próxima (fica na de baixo); fica antes do espaço */
    if (melhor == ln[l].b && l + 1 < nl && ln[l + 1].a == ln[l].b && melhor > ln[l].a) melhor = tu_ant(tx, melhor);
    return melhor;
}
/* geometria do corpo (calculada no desenho) */
static double cx0, cy0, cw0, ch0, PAD = 14;
static int idx_xy(double x, double y) {
    if (!nl) return 0;
    int l = (int)floor((y - cy0 - PAD + rol) / LH); if (l < 0) l = 0;
    if (l >= nl) l = nl - 1;
    return idx_em(l, x - cx0 - PAD);
}
static void xy_idx(int idx, double *x, double *y) {   /* canto de cima do caractere idx */
    int l = lin_de(idx); *x = cx0 + PAD + x_em(l, idx); *y = cy0 + PAD + l * LH - rol;
}
static int sep(unsigned char c) { return c == ' ' || c == '\n' || c == '\t' || (c && strchr(".,;:!?()[]{}<>\"'/\\|", c)); }
static void palavra(int i, int *a, int *b) {
    if (!tl) { *a = *b = 0; return; }
    if (i >= tl) i = tu_ant(tx, tl);
    if (sep((unsigned char)tx[i]) && i > 0 && !sep((unsigned char)tx[i - 1])) i = tu_ant(tx, i);
    int x = i, y = i;
    while (x > 0 && !sep((unsigned char)tx[x - 1])) x--;
    while (y < tl && !sep((unsigned char)tx[y])) y++;
    if (x == y) y = tu_prox(tx, x, tl);
    *a = x; *b = y;
}

/* ---------------------------------------------------------------- desenho */
static void icone_lixeira(double cx, double cy, double s, const char *c) {
    cairo_save(cr); est_cor(cr, c, 1); cairo_set_line_width(cr, 2.2); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    double k = s / 24;
    cairo_move_to(cr, cx - 9 * k, cy - 6 * k); cairo_line_to(cr, cx + 9 * k, cy - 6 * k);
    cairo_move_to(cr, cx - 3 * k, cy - 6 * k); cairo_line_to(cr, cx - 3 * k, cy - 9 * k); cairo_line_to(cr, cx + 3 * k, cy - 9 * k); cairo_line_to(cr, cx + 3 * k, cy - 6 * k);
    cairo_move_to(cr, cx - 7 * k, cy - 6 * k); cairo_line_to(cr, cx - 6 * k, cy + 9 * k); cairo_line_to(cr, cx + 6 * k, cy + 9 * k); cairo_line_to(cr, cx + 7 * k, cy - 6 * k);
    cairo_move_to(cr, cx - 2 * k, cy - 2 * k); cairo_line_to(cr, cx - 2 * k, cy + 5 * k); cairo_move_to(cr, cx + 2 * k, cy - 2 * k); cairo_line_to(cr, cx + 2 * k, cy + 5 * k);
    cairo_stroke(cr); cairo_restore(cr);
}
static void data_curta(time_t t, char *o, size_t n) {
    time_t h = time(NULL); struct tm a, b; localtime_r(&t, &a); localtime_r(&h, &b);
    if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday) strftime(o, n, "%H:%M", &a);
    else if (a.tm_year == b.tm_year) snprintf(o, n, "%02d/%02d", a.tm_mday, a.tm_mon + 1);
    else snprintf(o, n, "%02d/%02d/%02d", a.tm_mday, a.tm_mon + 1, a.tm_year % 100);
}
static double topo_lista;
/* zona de item da lista recortada à área visível (21/12): o cartão meio coberto pelo teclado/rodapé registrava a zona
   inteira (o toque na parte coberta caía em outro lugar) */
static double zc0 = -1e9, zc1 = 1e9;
static void zona_l(double x, double y, double w, double h, int id) {
    double a = y > zc0 ? y : zc0, b = y + h < zc1 ? y + h : zc1;
    if (b - a >= 16) zona(x, a, w, b - a, id);
}
static void desenha_lista(void) {
    int lix = tela == T_LIXEIRA;
    double m = 10, bh = 52, y = 8;
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, bh + 16); cairo_fill(cr);
    if (lix) {
        est_pilula(cr, m, y, 132, bh, _("‹ Notas"), "#ffffff", 1, 16); zona(m, y, 132, bh, Z_VOLTAR);
        est_cor(cr, T.barra_txt, 1); est_rotulo(cr, _("Lixeira"), m + 148, y + bh / 2 + 7, W - 330, 19, 1, 0);
        if (nn) { est_pilula(cr, W - m - 150, y, 150, bh, _("Esvaziar"), T.perigo, 0, 15); zona(W - m - 150, y, 150, bh, Z_ESVAZIAR); }
    } else {
        double bw = 60, fx = m, fw = W - 2 * m - 2 * (bw + 8);
        est_campo(cr, fx, y, fw, bh, 0, NULL);   /* C98: branco afundado na Clássica */
        if (foco_busca) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2.5); est_ret(cr, fx + 1.5, y + 1.5, fw - 3, bh - 3, 13); cairo_stroke(cr); }
        cairo_save(cr); cairo_translate(cr, fx + 24, y + bh / 2); est_cor(cr, T.texto2, 1); cairo_set_line_width(cr, 2.2);
        cairo_arc(cr, -2, -2, 7, 0, 2 * M_PI); cairo_stroke(cr); cairo_move_to(cr, 3, 3); cairo_line_to(cr, 8, 8); cairo_stroke(cr); cairo_restore(cr);
        double tx0 = fx + 44, tw = fw - 44 - (busca[0] ? 48 : 14);
        if (!busca[0] && !foco_busca) { est_cor(cr, T.texto2, 0.8); est_rotulo(cr, _("Buscar nas notas"), tx0, y + bh / 2 + 6, tw, 16, 0, 0); }
        else {
            if (foco_busca) est_mt_campo(cr, busca, NULL, tx0, y + bh / 2 + 6, 16, tw, y + 10, bh - 20);
            est_cor(cr, T.texto, 1); EST_TEXTO_RESPONSIVO = 0; double lw = est_texto(cr, busca, tx0, y + bh / 2 + 6, 16, 0, 0, tw); EST_TEXTO_RESPONSIVO = 1;   /* campo em edição: encolhe, sem "…" */
            if (foco_busca && !est_mt.tudo) { est_cor(cr, T.destaque, 1); cairo_rectangle(cr, tx0 + lw + 2, y + 12, 2, bh - 24); cairo_fill(cr); }
        }
        zona(fx, y, fw - (busca[0] ? 48 : 0), bh, Z_BUSCA);
        if (busca[0]) {   /* ✕ limpa a busca */
            double cx = fx + fw - 26, cy = y + bh / 2; est_cor(cr, T.texto2, 1); cairo_set_line_width(cr, 2.4);
            cairo_move_to(cr, cx - 7, cy - 7); cairo_line_to(cr, cx + 7, cy + 7); cairo_move_to(cr, cx + 7, cy - 7); cairo_line_to(cr, cx - 7, cy + 7); cairo_stroke(cr);
            zona(fx + fw - 48, y, 48, bh, Z_LIMPA_BUSCA);
        }
        double x2 = fx + fw + 8;
        est_ret(cr, x2, y, bw, bh, 14); est_cor(cr, T.lateral, 1); cairo_fill(cr); icone_lixeira(x2 + bw / 2, y + bh / 2, 26, T.texto2);
        zona(x2, y, bw, bh, Z_LIXEIRA);
        x2 += bw + 8;
        est_ret(cr, x2, y, bw, bh, 14); est_cor(cr, T.destaque, 1); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3.2); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(cr, x2 + bw / 2 - 11, y + bh / 2); cairo_line_to(cr, x2 + bw / 2 + 11, y + bh / 2);
        cairo_move_to(cr, x2 + bw / 2, y + bh / 2 - 11); cairo_line_to(cr, x2 + bw / 2, y + bh / 2 + 11); cairo_stroke(cr);
        zona(x2, y, bw, bh, Z_NOVA);
    }
    y = bh + 16 + 8; topo_lista = y;
    double pe = aviso[0] ? 58 : 0, area = H - y - pe, ih = 74;
    double maxrol = nvis * ih - area + 8; if (maxrol < 0) maxrol = 0;
    if (rol_lista > maxrol) rol_lista = maxrol;
    if (rol_lista < 0) rol_lista = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y, W, area); cairo_clip(cr);
    zona(0, y, W, area, Z_LISTA); zc0 = y; zc1 = y + area;
    if (!nvis) {
        est_cor(cr, T.texto2, 1);
        const char *t = lix ? _("A lixeira está vazia.") : busca[0] ? _("Nenhuma nota com esse texto.") : _("Nenhuma nota ainda. Toque em + para criar.");
        est_rotulo(cr, t, W / 2.0, y + 60, W - 40, 16, 0, 1);
    }
    for (int k = 0; k < nvis; k++) {
        double iy = y + k * ih - rol_lista;
        if (iy + ih < y || iy > y + area) continue;
        Nota *n = &nt[vis[k]];
        est_cartao(cr, m, iy, W - 2 * m, ih - 8, 0);
        char dt[24]; data_curta(n->mt, dt, sizeof dt);
        est_cor(cr, T.texto2, 1); double dw = est_rotulo(cr, dt, W - m - 14, iy + 26, 120, 12.5, 0, 2);
        est_cor(cr, T.texto, 1); est_rotulo(cr, n->tit[0] ? n->tit : _("(sem título)"), m + 16, iy + 27, W - 2 * m - 44 - dw, 16.5, 1, 0);
        if (n->pre[0]) { est_cor(cr, T.texto2, 1); est_rotulo(cr, n->pre, m + 16, iy + 51, W - 2 * m - 32, 13.5, 0, 0); }
        zona_l(m, iy, W - 2 * m, ih - 8, Z_ITEM + k);
    }
    cairo_restore(cr);
    if (aviso[0]) {
        double ay = H - pe + 4;
        est_cartao(cr, m, ay, W - 2 * m, pe - 12, 0);
        int com_desfaz = !lix && desfaz_de[0] && tu_existe(desfaz_de);
        est_cor(cr, T.texto, 1); est_rotulo(cr, aviso, m + 16, ay + (pe - 12) / 2 + 6, W - 2 * m - (com_desfaz ? 170 : 32), 14.5, 0, 0);
        if (com_desfaz) { est_pilula(cr, W - m - 150, ay + 3, 140, pe - 18, _("Desfazer"), T.destaque, 1, 15); zona(W - m - 150, ay, 140, pe - 12, Z_DESFAZ); }
    }
    if (lix && dlg >= 0 && dlg < nvis) {
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.5); cairo_fill(cr);
        zonas_limpa();
        double cw = W - 40 < 520 ? W - 40 : 520, chh = 200, cx = (W - cw) / 2, cy = (H - chh) / 2;
        est_cartao(cr, cx, cy, cw, chh, 0);
        est_cor(cr, T.texto, 1); est_rotulo(cr, nt[vis[dlg]].tit, cx + 20, cy + 40, cw - 40, 17, 1, 0);
        double bw = (cw - 4 * 14) / 3, yb = cy + chh - 76;
        est_botao(cr, cx + 14, yb, bw, 58, _("Restaurar"), T.ok, 15); zona(cx + 14, yb, bw, 58, Z_D_REST);
        est_botao(cr, cx + 28 + bw, yb, bw, 58, _("Apagar de vez"), T.perigo, 15); zona(cx + 28 + bw, yb, bw, 58, Z_D_APAGA);
        est_botao(cr, cx + 42 + 2 * bw, yb, bw, 58, _("Cancelar"), T.texto2, 15); zona(cx + 42 + 2 * bw, yb, bw, 58, Z_D_CANCELA);
    }
    if (lix && dlg_esvaziar) {
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.5); cairo_fill(cr);
        zonas_limpa();
        double cw = W - 40 < 520 ? W - 40 : 520, chh = 190, cx = (W - cw) / 2, cy = (H - chh) / 2;
        est_cartao(cr, cx, cy, cw, chh, 0);
        char q[120]; snprintf(q, sizeof q, _n("Apagar de vez %d nota?", "Apagar de vez %d notas?", nn), nn);
        est_cor(cr, T.texto, 1); est_rotulo(cr, q, cx + 20, cy + 42, cw - 40, 18, 1, 0);
        est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Não dá para desfazer."), cx + 20, cy + 70, cw - 40, 14, 0, 0);
        double bw = (cw - 3 * 16) / 2, yb = cy + chh - 76;
        est_botao(cr, cx + 16, yb, bw, 58, _("Apagar"), T.perigo, 16); zona(cx + 16, yb, bw, 58, Z_D_ESV_SIM);
        est_botao(cr, cx + 32 + bw, yb, bw, 58, _("Cancelar"), T.texto2, 16); zona(cx + 32 + bw, yb, bw, 58, Z_D_ESV_NAO);
    }
    est_mt_desenha(cr, W, H);
}
static void desenha_editor(void) {
    double m = 10, bh = 52, y = 8;
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, bh + 16); cairo_fill(cr);
    double vw = W < 600 ? 118 : 132;
    est_pilula(cr, m, y, vw, bh, _("‹ Notas"), "#ffffff", 1, 16); zona(m, y, vw, bh, Z_VOLTAR);
    double aw = W < 600 ? 60 : 124, kw = 60;
    if (W < 600) { est_ret(cr, W - m - aw, y, aw, bh, 14); est_cor(cr, T.perigo, 1); cairo_fill(cr); icone_lixeira(W - m - aw / 2, y + bh / 2, 26, "#ffffff"); }
    else { est_pilula(cr, W - m - aw, y, aw, bh, _("Apagar"), T.perigo, 0, 15); }
    zona(W - m - aw, y, aw, bh, Z_APAGAR);
    double kx = W - m - aw - 8 - kw;
    est_ret(cr, kx, y, kw, bh, 14); est_cor(cr, teclado_vis ? T.destaque : T.lateral, 1); cairo_fill(cr);
    est_glifo(cr, "teclado", kx + kw / 2, y + bh / 2, 28, teclado_vis ? "#ffffff" : T.texto2, 1); zona(kx, y, kw, bh, Z_TECLADO);
    est_cor(cr, T.barra_txt, 0.75);
    est_rotulo(cr, sujo ? _("editando…") : arq_atual[0] ? _("salvo") : "", m + vw + 14, y + bh / 2 + 6, kx - m - vw - 24, 13, 0, 0);
    /* corpo */
    cx0 = m; cy0 = bh + 16 + 8; cw0 = W - 2 * m; ch0 = H - cy0 - 8;
    TAM = 17 * EST_FONTE; LH = floor(TAM * 1.5);
    layout(cw0 - 2 * PAD);
    double tot = nl * LH + 2 * PAD, maxrol = tot - ch0; if (maxrol < 0) maxrol = 0;
    if (seguir_cursor) {
        int l = lin_de(cur); double ly = l * LH;
        if (ly < rol) rol = ly;
        if (ly + LH + 2 * PAD > rol + ch0) rol = ly + LH + 2 * PAD - ch0;
        seguir_cursor = 0;
    }
    if (rol > maxrol) rol = maxrol;
    if (rol < 0) rol = 0;
    est_campo(cr, cx0, cy0, cw0, ch0, 0, NULL);   /* C98: o texto da nota num campo branco na Clássica */
    zona(cx0, cy0, cw0, ch0, Z_CORPO);
    cairo_save(cr); cairo_rectangle(cr, cx0, cy0 + 2, cw0, ch0 - 4); cairo_clip(cr);
    cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(cr, TAM);
    int l0 = (int)(rol / LH) - 1; if (l0 < 0) l0 = 0;
    int fim_tit = 0; while (fim_tit < tl && tx[fim_tit] != '\n') fim_tit++;
    if (!tl && !foco_corpo) { est_cor(cr, T.texto2, 0.7); est_rotulo(cr, _("Escreva aqui. A primeira linha vira o título."), cx0 + PAD, cy0 + PAD + TAM, cw0 - 2 * PAD, 16, 0, 0); }
    else if (!tl) { est_cor(cr, T.texto2, 0.5); est_rotulo(cr, _("Título"), cx0 + PAD + 4, cy0 + PAD + TAM * 1.1, cw0 - 2 * PAD, 17, 0, 0); }
    char buf[4096];
    for (int l = l0; l < nl; l++) {
        double ly = cy0 + PAD + l * LH - rol; if (ly > cy0 + ch0) break;
        if (tem_sel() && sb > ln[l].a && sa <= ln[l].b) {
            int a = sa > ln[l].a ? sa : ln[l].a, b = sb < ln[l].b ? sb : ln[l].b;
            double x0 = cx0 + PAD + x_em(l, a), x1 = cx0 + PAD + x_em(l, b) + (sb > ln[l].b ? 6 : 0);
            est_cor(cr, T.destaque, 0.35); cairo_rectangle(cr, x0, ly + 1, x1 - x0, LH - 2); cairo_fill(cr);
        }
        int n = ln[l].b - ln[l].a; if (n > (int)sizeof buf - 1) n = sizeof buf - 1;
        memcpy(buf, tx + ln[l].a, n); buf[n] = 0;
        for (int i = 0; i < n; i++) if (buf[i] == '\t') buf[i] = ' ';
        est_cor(cr, ln[l].a < fim_tit || (ln[l].a == 0 && fim_tit == 0) ? T.destaque : T.texto, 1);
        cairo_move_to(cr, cx0 + PAD, ly + TAM * 1.1); cairo_show_text(cr, buf);
    }
    if (foco_corpo && !tem_sel()) {
        double x, yy; xy_idx(cur, &x, &yy);
        est_cor(cr, T.destaque, 1); cairo_rectangle(cr, x - 1, yy + 3, 2.2, LH - 5); cairo_fill(cr);
    }
    cairo_restore(cr);
    if (aviso[0]) { est_cor(cr, T.perigo, 1); est_rotulo(cr, aviso, cx0 + PAD, H - 14, cw0 - 2 * PAD, 13, 1, 0); }
    /* seleção: alças e barra */
    if (barra) {
        if (tem_sel()) {
            double x0, y0, x1, y1; xy_idx(sa, &x0, &y0); xy_idx(sb, &x1, &y1);
            if (y0 + LH > cy0 && y0 + LH < cy0 + ch0) { est_alca(cr, x0, y0 + LH - 2, T.destaque); zona(x0 - 24, y0 + LH - 8, 48, 48, Z_ALCA0); }
            if (y1 + LH > cy0 && y1 + LH < cy0 + ch0) { est_alca(cr, x1, y1 + LH - 2, T.destaque); zona(x1 - 24, y1 + LH - 8, 48, 48, Z_ALCA1); }
        }
        const char *rot[5], *cor[5]; int id[5], n = 0;
        if (tem_sel()) { rot[n] = _("Recortar"); cor[n] = T.destaque; id[n++] = Z_RECORTAR; rot[n] = _("Copiar"); cor[n] = T.destaque; id[n++] = Z_COPIAR; }
        rot[n] = _("Colar"); cor[n] = T.ok; id[n++] = Z_COLAR;
        if (tem_sel()) { rot[n] = _("Apagar"); cor[n] = T.perigo; id[n++] = Z_APAGA_SEL; }
        if (!(sa == 0 && sb >= tl)) { rot[n] = _("Selecionar tudo"); cor[n] = "#5b7894"; id[n++] = Z_TUDO; }
        double mw, mh; est_barra(NULL, cr, 0, 0, W - 8, n, rot, cor, id, -1, &mw, &mh);
        double ax, ay; xy_idx(tem_sel() ? sa : cur, &ax, &ay);
        if (tem_sel()) { double bx, by; xy_idx(sb, &bx, &by); if (by == ay) ax = (ax + bx) / 2; }
        double mx = ax - mw / 2, my = ay - mh - 10;
        if (my < cy0 - 4) { double bx, by; xy_idx(tem_sel() ? sb : cur, &bx, &by); my = by + LH + 30; }   /* sem espaço no corpo: abaixo das alças */
        if (mx < 4) mx = 4;
        if (mx + mw > W - 4) mx = W - 4 - mw;
        if (my + mh > H - 4) my = H - 4 - mh;
        est_barra(cr, cr, mx, my, W - 8, n, rot, cor, id, -1, NULL, NULL);   /* 25/12: a pílula tem fundo e sombra próprios */
    }
}
static void publica(void) {
    if (!tu_estado_abre("NOTAS_ESTADO")) return;
    FILE *f = tu_est_f;
    { int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch); fprintf(f, "origem=%d %d\n", ox, oy); }   /* o WM põe a janela abaixo da barra */
    fprintf(f, "tela=%s\nW=%d\nH=%d\nnotas=%d\nvisiveis=%d\nbusca=%s\nfoco_busca=%d\nfoco_corpo=%d\nteclado=%d\n",
            tela == T_EDITA ? "edita" : tela == T_LIXEIRA ? "lixeira" : "lista", W, H, nn, nvis, busca, foco_busca, foco_corpo, teclado_vis);
    fprintf(f, "arquivo=%s\nsujo=%d\ncursor=%d\nsel=%d %d\nbarra=%d\nbusca_sel=%d\naviso=%s\nrol=%.0f\nrol_lista=%.0f\nlinhas=%d\n",
            arq_atual, sujo, cur, sa, sb, barra, est_mt.aberto, aviso, rol, rol_lista, tela == T_EDITA ? nl : 0);
    if (tela == T_EDITA) { double x, y; xy_idx(cur, &x, &y); fprintf(f, "tam=%.2f\nlh=%.0f\ncorpo=%.0f %.0f %.0f %.0f\ncursor_xy=%.0f %.0f\n", TAM, LH, cx0, cy0, cw0, ch0, x, y + LH / 2);
        for (int l = 0; l < nl && l < 400; l++) { double ly = cy0 + PAD + l * LH - rol; if (ly + LH < cy0 || ly > cy0 + ch0) continue;
            fprintf(f, "lin %d %d %d %.0f %.0f\n", l, ln[l].a, ln[l].b, cx0 + PAD, ly + LH / 2); } }
    else for (int k = 0; k < nvis; k++) fprintf(f, "item %d %s\n", Z_ITEM + k, nt[vis[k]].tit);
    tu_estado_fecha();
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere() && d) est_janela_app(d, win, _("Notas"), "notas");
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    if (tela == T_EDITA) desenha_editor(); else desenha_lista();
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    publica();
}

/* ---------------------------------------------------------------- seleção no corpo */
static void copia_sel(void) {
    if (!tem_sel()) return;
    char *t = strndup(tx + sa, sb - sa); if (t) { est_copia_dp(d, t); free(t); }
}
static void cola(void) {
    char *b = malloc(65536); if (!b) return;
    int n = tu_cola_bruto(d, win, b, 65536);
    if (n > 0) insere(b, n);
    free(b);
}
/* arrasto com o dedo na tela (depois do toque longo ou numa alça): segue até soltar o botão 1 */
static void arrasto_sel(int modo, int a_ini, int a_fim, double off_y) {
    Window r, f; int rx, ry, wx, wy; unsigned mm;
    if (!d || !XQueryPointer(d, win, &r, &f, &rx, &ry, &wx, &wy, &mm) || !(mm & Button1Mask)) return;
    const long MASC = ButtonMotionMask | PointerMotionMask | ButtonReleaseMask;
    int g = XGrabPointer(d, win, False, MASC, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    for (;;) {
        XEvent e;
        if (!XCheckMaskEvent(d, MASC | ExposureMask, &e)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {3, 0};
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0 &&
                (!XQueryPointer(d, win, &r, &f, &rx, &ry, &wx, &wy, &mm) || !(mm & Button1Mask))) break;
            continue;
        }
        if (e.type == Expose) { desenha(); continue; }
        if (e.type == ButtonRelease) { if (e.xbutton.button == 1) break; continue; }
        if (e.type == MotionNotify) {
            while (XCheckMaskEvent(d, ButtonMotionMask | PointerMotionMask, &e)) ;
            int i = idx_xy(e.xmotion.x, e.xmotion.y - off_y);
            if (modo == 3) { if (i < a_ini) { sa = i; sb = a_fim; } else if (i > a_fim) { sa = a_ini; sb = i; } else { sa = a_ini; sb = a_fim; } }
            else if (modo == 1) { sa = i < sb ? i : tu_ant(tx, sb); }
            else if (modo == 2) { sb = i > sa ? i : tu_prox(tx, sa, tl); }
            desenha();
        }
    }
    if (g == GrabSuccess) XUngrabPointer(d, CurrentTime);
    cur = sb > 0 ? sb : cur;
}
static void toque_longo_corpo(int x, int y) {
    foco_corpo = 1; teclado(1);
    if (!tl) { sel_limpa(); barra = 1; return; }
    int i = idx_xy(x, y), l = lin_de(i);
    if (x - cx0 - PAD > x_em(l, ln[l].b) + 24) { cur = ln[l].b; sel_limpa(); barra = 1; return; }   /* depois do fim da linha */
    int a, b; palavra(i, &a, &b); sa = a; sb = b; cur = b; barra = 1;
    desenha();
    arrasto_sel(3, a, b, 0);
}

/* ---------------------------------------------------------------- toques */
static void foca_busca(int sim) {
    foco_busca = sim; if (!sim) est_mt.tudo = 0;
    teclado(sim);
}
static void toque(int z, int x, int y) {
    if (est_mt.aberto) { est_mt_toque(z, d, win, busca, sizeof busca); filtra(); return; }
    if (barra && tela == T_EDITA) {
        barra = 0;
        switch (z) {
        case Z_COPIAR: copia_sel(); sel_limpa(); return;
        case Z_RECORTAR: copia_sel(); { int a = sa; apaga_faixa(sa, sb); cur = a; } sel_limpa(); return;
        case Z_COLAR: cola(); return;
        case Z_APAGA_SEL: { int a = sa; apaga_faixa(sa, sb); cur = a; } sel_limpa(); return;
        case Z_TUDO: sa = 0; sb = tl; barra = tl > 0; return;
        case Z_ALCA0: case Z_ALCA1: barra = 1; return;
        }
        sel_limpa();
        if (z != Z_CORPO) return;   /* toque fora: só fecha a barra */
    }
    if (tela == T_LIXEIRA && dlg >= 0) {
        if (z == Z_D_REST && dlg < nvis) restaura(nt[vis[dlg]].arq, nt[vis[dlg]].arq);
        else if (z == Z_D_APAGA && dlg < nvis) { unlink(nt[vis[dlg]].arq); snprintf(aviso, sizeof aviso, _("Nota apagada de vez.")); }
        dlg = -1; carrega_lista(); return;
    }
    if (tela == T_LIXEIRA && dlg_esvaziar) {
        if (z == Z_D_ESV_SIM) { for (int i = 0; i < nn; i++) unlink(nt[i].arq); snprintf(aviso, sizeof aviso, _("Lixeira esvaziada.")); }
        dlg_esvaziar = 0; carrega_lista(); return;
    }
    if (z != Z_DESFAZ && z != Z_BUSCA && tela != T_EDITA) aviso[0] = 0;
    if (z >= Z_ITEM && z < Z_ITEM + nvis) {
        if (tela == T_LIXEIRA) dlg = z - Z_ITEM;
        else { foca_busca(0); abre_nota(vis[z - Z_ITEM]); }
        return;
    }
    switch (z) {
    case Z_BUSCA: if (!foco_busca) foca_busca(1); break;
    case Z_LIMPA_BUSCA: busca[0] = 0; est_mt.tudo = 0; filtra(); break;
    case Z_NOVA: foca_busca(0); nova_nota(); break;
    case Z_LIXEIRA: foca_busca(0); tela = T_LIXEIRA; rol_lista = 0; dlg = -1; carrega_lista(); break;
    case Z_ESVAZIAR: dlg_esvaziar = 1; break;
    case Z_DESFAZ: if (desfaz_de[0] && tu_existe(desfaz_de)) { restaura(desfaz_de, desfaz_para); desfaz_de[0] = 0; carrega_lista(); } break;
    case Z_VOLTAR:
        if (tela == T_EDITA) volta_lista();
        else { tela = T_LISTA; rol_lista = 0; aviso[0] = 0; carrega_lista(); }
        break;
    case Z_APAGAR: apaga_nota(); break;
    case Z_TECLADO: if (teclado_vis) { teclado(0); } else { foco_corpo = 1; teclado(1); seguir_cursor = 1; } break;
    case Z_CORPO:
        foco_corpo = 1; teclado(1);
        if (nl) { cur = idx_xy(x, y); seguir_cursor = 0; }
        break;
    default: if (foco_busca) foca_busca(0);
    }
}
static void tecla_corpo(XKeyEvent *k) {
    char b[16]; KeySym ks; XLookupString(k, b, sizeof b, &ks, NULL);
    int ctrl = k->state & ControlMask;
    barra = 0;
    if (est_tecla_colar(k)) { cola(); return; }
    if (ctrl && (ks == XK_a || ks == XK_A)) { sa = 0; sb = tl; barra = tl > 0; return; }
    if (ctrl && (ks == XK_c || ks == XK_C)) { copia_sel(); return; }
    if (ctrl && (ks == XK_x || ks == XK_X)) { copia_sel(); if (tem_sel()) { int a = sa; apaga_faixa(sa, sb); cur = a; sel_limpa(); } return; }
    if (ctrl && (ks == XK_s || ks == XK_S)) { salva(); return; }
    seguir_cursor = 1;
    int l;
    switch (ks) {
    case XK_BackSpace:
        if (tem_sel()) { int a = sa; apaga_faixa(sa, sb); cur = a; sel_limpa(); }
        else if (cur > 0) { int a = tu_ant(tx, cur); apaga_faixa(a, cur); }
        return;
    case XK_Delete: case XK_KP_Delete:
        if (tem_sel()) { int a = sa; apaga_faixa(sa, sb); cur = a; sel_limpa(); }
        else if (cur < tl) apaga_faixa(cur, tu_prox(tx, cur, tl));
        return;
    case XK_Return: case XK_KP_Enter: insere("\n", 1); return;
    case XK_Tab: insere("    ", 4); return;
    case XK_Left: case XK_KP_Left: if (tem_sel()) { cur = sa; sel_limpa(); } else cur = tu_ant(tx, cur); return;
    case XK_Right: case XK_KP_Right: if (tem_sel()) { cur = sb; sel_limpa(); } else cur = tu_prox(tx, cur, tl); return;
    case XK_Up: case XK_KP_Up: sel_limpa(); if (!nl) return; l = lin_de(cur); if (l > 0) cur = idx_em(l - 1, x_em(l, cur)); else cur = 0; return;
    case XK_Down: case XK_KP_Down: sel_limpa(); if (!nl) return; l = lin_de(cur); if (l + 1 < nl) cur = idx_em(l + 1, x_em(l, cur)); else cur = tl; return;
    case XK_Home: case XK_KP_Home: sel_limpa(); if (nl) cur = ln[lin_de(cur)].a; return;
    case XK_End: case XK_KP_End: sel_limpa(); if (nl) cur = ln[lin_de(cur)].b; return;
    case XK_Escape: volta_lista(); return;
    }
    if (ctrl) return;
    char u[8]; int n = tu_utf8_de_keysym(ks, u);
    if (n > 0) insere(u, n);
}
static void tecla_busca(XKeyEvent *k) {
    char b[16]; KeySym ks; XLookupString(k, b, sizeof b, &ks, NULL);
    size_t l = strlen(busca);
    if (est_tecla_colar(k)) est_mt_cola(d, win, busca, sizeof busca);
    else if (ks == XK_BackSpace) { if (!est_mt_substitui(busca)) { l = tu_ant(busca, (int)l); busca[l] = 0; } }
    else if (ks == XK_Escape || ks == XK_Return || ks == XK_KP_Enter) foca_busca(0);
    else if (!(k->state & ControlMask)) {
        char u[8]; int n = tu_utf8_de_keysym(ks, u);
        if (n > 0) { if (est_mt_substitui(busca)) l = strlen(busca); if (l + n < sizeof busca - 1) { memcpy(busca + l, u, n); busca[l + n] = 0; } }
    }
    rol_lista = 0; filtra();
}

/* ---------------------------------------------------------------- principal */
static void ao_sinal(int s) { (void)s; sair = 1; }
static void prepara_pastas(void) {
    const char *e = getenv("NOTAS_DIR");
    snprintf(DIRN, sizeof DIRN, "%s", e && *e ? e : "/root/Notas");
    snprintf(LIXO, sizeof LIXO, "%s/.lixeira", DIRN);
    tu_mkdir_p(DIRN);
}
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (docs/36 §18): est_texto/est_botao/est_pilula com limite → curta, piso 0,85×, "…" */
    prepara_pastas();
    const char *png = getenv("NOTAS_PNG");   /* prévia no PC (sem X) */
    if (png) {
        tema_carrega(); idioma_inicia("notas");
        if (getenv("NOTAS_W")) W = atoi(getenv("NOTAS_W"));
        if (getenv("NOTAS_H")) H = atoi(getenv("NOTAS_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        int t = getenv("NOTAS_TELA") ? atoi(getenv("NOTAS_TELA")) : 0;
        carrega_lista();
        if (t == 1 && nn) { abre_nota(0); foco_corpo = 1; }
        if (t == 2) { tela = T_LIXEIRA; carrega_lista(); }
        desenha(); cairo_surface_write_to_png(sup, png); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "notas: sem DISPLAY\n"); return 1; }
    tema_carrega();
    if (est_ja_aberto(d, "notas")) return 0;
    idioma_inicia("notas");
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    signal(SIGCHLD, SIG_IGN);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Notas"), "notas");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega_lista();
    if (argc > 1 && !strcmp(argv[1], "--nova")) nova_nota();
    else if (argc > 1 && argv[1][0] != '-') { if (abre_arquivo(argv[1])) tela = T_EDITA; }
    int alvo = -1, px0 = 0, py0 = 0, arrastou = 0; double rol0 = 0; XEvent e; EstGesto gst = {0};
    while (!sair) {
        while (!XPending(d) && !sair) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            struct timeval tv, *ptv = NULL;
            if (sujo) {   /* só há prazo com texto por salvar */
                double falta = t_edicao + 1.5 - agora();
                if (falta <= 0) { salva(); desenha(); continue; }
                tv.tv_sec = (long)falta; tv.tv_usec = (long)((falta - tv.tv_sec) * 1e6); ptv = &tv;
            }
            select(ConnectionNumber(d) + 1, &fs, NULL, NULL, ptv);
        }
        if (sair) break;
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H);
            if (tela == T_EDITA) seguir_cursor = 1;   /* o teclado encolheu a janela: o cursor continua à vista */
            desenha();
        } else if (e.type == KeyPress) {
            if (tela == T_EDITA) { if (!foco_corpo) { foco_corpo = 1; teclado(1); } tecla_corpo(&e.xkey); }
            else if (foco_busca) tecla_busca(&e.xkey);
            else { KeySym ks = XLookupKeysym(&e.xkey, 0);
                   if (ks == XK_Escape) { if (tela == T_LIXEIRA) { tela = T_LISTA; carrega_lista(); } else break; }
                   else { char u[8]; char b[8]; KeySym k2; XLookupString(&e.xkey, b, sizeof b, &k2, NULL);
                          if (tela == T_LISTA && tu_utf8_de_keysym(k2, u) > 0) { foca_busca(1); tecla_busca(&e.xkey); } } }
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar: seleção */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (tela == T_EDITA && z == Z_CORPO && !barra) { alvo = -2; toque_longo_corpo(e.xbutton.x, e.xbutton.y); desenha(); }
            else if (tela == T_LISTA && z == Z_BUSCA && !est_mt.aberto) {
                if (!foco_busca) { foca_busca(1); desenha(); }
                est_mt_abre(e.xbutton.x, e.xbutton.y, 0); alvo = -2; desenha();
            }
        } else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {   /* roda do mouse (PC) */
            double dv = e.xbutton.button == 4 ? -3 * LH : 3 * LH;
            if (tela == T_EDITA) rol += dv; else rol_lista += dv;
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            est_gesto_aperta(&gst, &e.xbutton);   /* 23/12 (NO6): toque × rolagem */
            if (tela == T_LISTA && est_mt_aperta(e.xbutton.x, e.xbutton.y)) { alvo = -2; continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (tela == T_EDITA && barra && (z == Z_ALCA0 || z == Z_ALCA1)) {   /* arrastar uma alça */
                double ax, ay; xy_idx(z == Z_ALCA0 ? sa : sb, &ax, &ay);
                alvo = -2; arrasto_sel(z == Z_ALCA0 ? 1 : 2, sa, sb, e.xbutton.y - (ay + LH / 2)); desenha(); continue;
            }
            alvo = z; px0 = e.xbutton.x; py0 = e.xbutton.y; arrastou = 0; rol0 = tela == T_EDITA ? rol : rol_lista;
            if (z != Z_CORPO && z != Z_LISTA) { est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        } else if (e.type == MotionNotify && alvo >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            est_gesto_move(&gst, e.xmotion.x, e.xmotion.y);
            int dy = e.xmotion.y - py0;
            int rolavel = alvo == Z_CORPO || alvo == Z_LISTA || (alvo >= Z_ITEM && alvo < Z_ITEM + nvis);
            if (rolavel && !barra && (arrastou || abs(dy) > 14)) {
                arrastou = 1;
                if (tela == T_EDITA) rol = rol0 - dy; else rol_lista = rol0 - dy;
                desenha();
            }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            if (alvo == -2) { alvo = -1; desenha(); continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            int gclique = est_gesto_clique(&gst, &e.xbutton);
            if (!arrastou && alvo != -1) {
                if (barra || est_mt.aberto) toque(z, e.xbutton.x, e.xbutton.y);   /* barra aberta: toque fora fecha */
                else if (alvo >= Z_ITEM && alvo < Z_COPIAR) { if (gclique) toque(alvo, px0, py0); }   /* 23/12 (NO6): nota da lista só com toque curto e parado */
                else if (z == alvo) toque(z, e.xbutton.x, e.xbutton.y);
            }
            alvo = -1; arrastou = 0; desenha();
        }
    }
    salva();
    if (teclado_vis) est_executa("teclado esconder");
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
