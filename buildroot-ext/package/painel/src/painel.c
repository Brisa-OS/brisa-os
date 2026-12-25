/*
 * painel 1.1: painel de comandos touch da Brisa.
 *   painel ARQUIVO.painel
 * Formato do arquivo (UTF-8, uma entrada por linha):
 *   TITULO=Ferramentas de rede        título da janela
 *   AVISO=Use só em redes suas.       faixa de aviso no topo (opcional)
 *   =Descobrir                        cabeçalho de grupo
 *   Rótulo|Descrição curta|comando    botão; o comando roda num terminal (painel-roda)
 *   Rótulo|Descrição|!comando         com "!": roda direto, sem terminal (lançador de jogos, 02/12)
 *   # comentário
 * Nos comandos: $(pergunta "Texto" [padrão]) abre o teclado e pede um dado; $(rede-local) dá a rede
 * da Wi-Fi. Botões grandes em 2 colunas; arrastar rola a lista.
 * 1.1 (15/12): idioma (idioma.h; docs/19-idiomas.md). TITULO, AVISO, grupos, rótulos e descrições passam pelo
 * catálogo "painel-<nome>" (/usr/share/estacao/idiomas/<código>/painel-<nome>.txt, que vem junto com o .painel na
 * receita); os comandos não mudam. A variável PAINEL_CATALOGO=painel-<nome> vai para os comandos: o "pergunta"
 * traduz o texto da pergunta pelo mesmo catálogo.
 */
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"

#define MAXI 64
typedef struct { char rot[80], desc[160], cmd[512]; int grupo; } Item;   /* grupo: 1 = cabeçalho */
static Item it[MAXI]; static int ni;
static char titulo[80] = N_("Painel"), aviso[200];
static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rol, rol_max;

static void apara(char *s) { size_t n = strlen(s); while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ')) s[--n] = 0; }
static void carrega(const char *arq) {
    FILE *f = fopen(arq, "r"); char l[900];
    if (!f) { snprintf(aviso, sizeof aviso, _("Não achei %s"), arq); return; }
    while (fgets(l, sizeof l, f) && ni < MAXI) {
        apara(l); if (!l[0] || l[0] == '#') continue;
        if (!strncmp(l, "TITULO=", 7)) { snprintf(titulo, sizeof titulo, "%s", l + 7); continue; }
        if (!strncmp(l, "AVISO=", 6)) { snprintf(aviso, sizeof aviso, "%s", l + 6); continue; }
        Item *x = &it[ni]; memset(x, 0, sizeof *x);
        if (l[0] == '=') { x->grupo = 1; snprintf(x->rot, sizeof x->rot, "%s", l + 1); ni++; continue; }
        char *a = strchr(l, '|'); if (!a) continue; *a++ = 0;
        char *b = strchr(a, '|'); if (!b) continue; *b++ = 0;
        snprintf(x->rot, sizeof x->rot, "%s", l); snprintf(x->desc, sizeof x->desc, "%s", a); snprintf(x->cmd, sizeof x->cmd, "%s", b);
        ni++;
    }
    fclose(f);
}
/* texto em até 2 linhas, quebrando nas palavras (F6, 24/12: medido no tamanho real, com EST_FONTE; o que sobra da 2ª
   linha vira "…"; entrelinha cresce com o texto acima de 100%. Com a fonte padrão sai igual) */
static void texto2(const char *s, double x, double y, double tam, double maxw) {
    char l[2][160]; int n = est_quebra(cr, s, maxw, tam, 0, l, 2);
    for (int i = 0; i < n; i++) est_texto(cr, l[i], x, y + i * (tam * (EST_FONTE > 1 ? EST_FONTE : 1) + 4), tam, 0, 0, maxw);
}
#define KF (EST_FONTE > 1 ? EST_FONTE : 1)   /* F6: cartões e grupos crescem com o texto acima de 100% */
#define CARD_H (76 * KF)
#define GRUPO_H (34 * KF)
static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _(titulo), est_id.app);   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    est_fundo(cr, W, H);
    double y0 = 0;
    if (aviso[0]) {
        est_cor(cr, T.escuro ? "#4a3b12" : "#fff3cd", 1); cairo_rectangle(cr, 0, 0, W, 34); cairo_fill(cr);
        est_cor(cr, T.escuro ? "#ffe08a" : "#7a5a00", 1); est_texto(cr, _(aviso), 14, 23, 13, 1, 0, W - 28);
        y0 = 34;
    }
    cairo_save(cr); cairo_rectangle(cr, 0, y0, W, H - y0); cairo_clip(cr);
    double m = 10, cw = (W - 3 * m) / 2, y = y0 + 8 - rol; int col = 0;
    for (int i = 0; i < ni; i++) {
        Item *x = &it[i];
        if (x->grupo) {
            if (col) { y += CARD_H + m; col = 0; }
            est_cor(cr, T.texto2, 1); est_texto(cr, _(x->rot), m + 4, y + 24 * KF, 15, 1, 0, W - 2 * m);
            y += GRUPO_H; continue;
        }
        double cx = m + col * (cw + m);
        if (y + CARD_H > y0 && y < H) {
            est_cartao(cr, cx, y, cw, CARD_H, 0);
            est_cor(cr, T.texto, 1); est_texto(cr, _(x->rot), cx + 14, y + 26 * KF, 16, 1, 0, cw - 28);
            est_cor(cr, T.texto2, 1); texto2(_(x->desc), cx + 14, y + 47 * KF, 11.5, cw - 28);
            if (y + CARD_H > y0 + 4) zona(cx, y < y0 ? y0 : y, cw, (y < y0 ? y + CARD_H - y0 : CARD_H), i);
        }
        if (++col == 2) { col = 0; y += CARD_H + m; }
    }
    if (col) y += CARD_H + m;
    cairo_restore(cr);
    rol_max = (int)(y + rol - H + 8); if (rol_max < 0) rol_max = 0;
    if (rol_max > 0) {   /* indicador de rolagem */
        double vis = H - y0, tot = vis + rol_max, bh = vis * vis / tot, by = y0 + (vis - bh) * rol / rol_max;
        est_cor(cr, T.texto2, 0.45); est_ret(cr, W - 6, by, 4, bh, 2); cairo_fill(cr);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static void roda(Item *x) {
    char c[1400], *o = c; const char *p;
    if (x->cmd[0] == '!') { est_executa(x->cmd + 1); return; }   /* sem terminal */
    o += sprintf(o, "painel-roda '");
    for (p = _(x->rot); *p && o < c + 200; p++) { if (*p == '\'') o += sprintf(o, "'\\''"); else *o++ = *p; }
    o += sprintf(o, "' '");
    for (p = x->cmd; *p && o < c + sizeof c - 8; p++) { if (*p == '\'') o += sprintf(o, "'\\''"); else *o++ = *p; }
    sprintf(o, "'");
    est_executa(c);
}
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite → curta/piso/"…" */
    if (argc < 2) { fprintf(stderr, "uso: painel ARQUIVO.painel\n"); return 1; }
    carrega(argv[1]);
    char classe[96]; const char *b = strrchr(argv[1], '/'); snprintf(classe, sizeof classe, "painel-%s", b ? b + 1 : argv[1]);
    char *pt = strstr(classe, ".painel"); if (pt) *pt = 0;
    if (getenv("PAINEL_PNG")) {   /* F6 (24/12): prévia sem X; PAINEL_W/_H */
        tema_carrega(); idioma_inicia(classe);
        if (getenv("PAINEL_W")) W = atoi(getenv("PAINEL_W"));
        if (getenv("PAINEL_H")) H = atoi(getenv("PAINEL_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        desenha(); cairo_surface_write_to_png(sup, getenv("PAINEL_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    if (est_ja_aberto(d, classe)) return 0;
    char cat[32]; snprintf(cat, sizeof cat, "%.31s", classe);   /* catálogo painel-<nome> */
    tema_carrega(); idioma_inicia(cat); setenv("PAINEL_CATALOGO", cat, 1);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _(titulo), classe);
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int alvo = -1, py = 0, rol0 = 0, arrastou = 0, apertado = 0; XEvent e;
    for (;;) {
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XK_Escape) break;
            if (k == XK_Down || k == XK_Next) { rol += 120; if (rol > rol_max) rol = rol_max; desenha(); }
            if (k == XK_Up || k == XK_Prior) { rol -= 120; if (rol < 0) rol = 0; desenha(); }
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            apertado = 1; arrastou = 0; py = e.xbutton.y; rol0 = rol;
            alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d);
        } else if (e.type == MotionNotify && apertado) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (abs(dy) > 12 && rol_max > 0) arrastou = 1;
            if (arrastou) { rol = rol0 - dy; if (rol < 0) rol = 0; if (rol > rol_max) rol = rol_max; desenha(); }
        } else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {
            rol += e.xbutton.button == 5 ? 80 : -80; if (rol < 0) rol = 0; if (rol > rol_max) rol = rol_max; desenha();
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            apertado = 0;
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (!arrastou && z >= 0 && z == alvo && z < ni && !it[z].grupo) roda(&it[z]);
            desenha();
        }
    }
    return 0;
}
