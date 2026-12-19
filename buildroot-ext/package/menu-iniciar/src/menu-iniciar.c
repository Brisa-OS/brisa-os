/*
 * menu-iniciar 1.0: "menu iniciar" em tela cheia (Xlib + cairo, touch).
 * Esquerda: categorias. Direita: grade de apps (ícone + nome). Toque no app = abre e fecha o menu.
 * Apps: /usr/share/applications/*.desktop (inclui os da Loja, que entram por link simbólico).
 * Categoria: chave X-Categoria (pt) ou, sem ela, mapeada das Categories do freedesktop.
 * Ícone: /usr/share/estacao/icones/<nome-do-desktop>.png (senão padrao.png).
 * 2.0 (08/12): visual da Loja 3.0 — cabeçalho com marca, contagem e atalho para a Loja; coluna lateral com ícones
 * e contadores em pílula; cartões com sombra e estrela discreta.
 * 2.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md): categorias pelo catálogo comum (a chave X-Categoria
 * continua em português) e nome do app por Name[<idioma>] do .desktop, se houver.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/select.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"

#ifndef RAIZ
#define RAIZ ""   /* -DRAIZ=... só na pré-visualização no notebook */
#endif
#define ICONES RAIZ "/usr/share/estacao/icones"
#define MAX 96
#define TOPO 58      /* cabeçalho: marca, título, contagem e botão Loja */
#define ESQ (W < 600 ? 72 : 192)      /* largura da coluna de categorias; retrato (19/12): só ícones */
#define CAT_H (W < 600 ? 60 : 46)     /* a coluna rola quando não cabe; retrato: mais espaço entre ícones */
#define CEL_W (W < 600 ? 126 : 136)   /* retrato: 3 colunas (antes 1 coluna de cartões "em pé") */
#define CEL_H (W < 600 ? 122 : 118)
#define ICO (W < 600 ? 58 : 54)
#define LOJA_BW 112  /* botão "Loja" no cabeçalho */
/* 0 = Favoritos (★ no cartão ou segurar o dedo; chave "favoritos" do estacao.conf), 1 = Todos */
/* 29/11: + Emuladores, Desenvolvimento e Segurança (os apps de Segurança caíam em "Outros") */
/* N_: chaves em português (iguais ao X-Categoria das receitas); traduzidas só no desenho, com _() */
static const char *CATS[] = {N_("Favoritos"), N_("Todos"), N_("Internet"), N_("Escritório"), N_("Multimídia"), N_("Jogos"), N_("Emuladores"), N_("Utilitários"),
                             N_("Desenvolvimento"), N_("Diagnóstico"), N_("Segurança"), N_("Sistema"), N_("Outros")};
#define NCATS 13
static const char *CAT_ICO[] = {"estrela", "grade", "globo", "documento", "play", "controle", "joystick", "chave",
                                "codigo", "pulso", "escudo", "engrenagem", "pontos"};
static const char *CAT_COR[] = {"#e0a32e", "#2d6cdf", "#3aa0d8", "#2f7fd0", "#d94f8a", "#8b5cf6", "#e07a2e", "#16a394",
                                "#6b7bd6", "#b5523b", "#4f9a2f", "#5b7894", "#8a9bb0"};
typedef struct { char nome[64], cmd[1024], base[64]; int cat, fav; cairo_surface_t *ico; } App;   /* cmd: 03/12, 256 cortava o Exec */
static App apps[MAX]; static int napps, ncat_apps[NCATS], cat_sel;
static int vis[MAX], nvis;   /* índices dos apps da categoria escolhida */
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rolagem, rol_max, rol_cat;   /* rol_cat: rolagem da coluna de categorias */
static int cats_vis[16], ncats_vis;
static void limita_cat(void) { int m = ncats_vis * CAT_H + 16 - (H - TOPO); if (m < 0) m = 0; if (rol_cat > m) rol_cat = m; if (rol_cat < 0) rol_cat = 0; }

static void hex(const char *s, double a) {
    unsigned v = strtoul(s + 1, NULL, 16);
    cairo_set_source_rgba(cr, ((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a);
}
static void ret_arred(double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}
/* texto centrado em até 2 linhas, quebrando em espaço; reduz a fonte se ainda não couber */
static void nome_app(const char *s, double cx, double y, double maxw) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD);
    double tam = 13; cairo_set_font_size(cr, tam);
    cairo_text_extents_t te; cairo_text_extents(cr, s, &te);
    if (te.x_advance <= maxw) { cairo_move_to(cr, cx - te.x_advance / 2, y); cairo_show_text(cr, s); return; }
    char a[64], b[64]; const char *esp = NULL;
    for (const char *p = s; *p; p++) if (*p == ' ') { char t[64]; snprintf(t, sizeof t, "%.*s", (int)(p - s), s);
        cairo_text_extents(cr, t, &te); if (te.x_advance <= maxw) esp = p; }
    if (!esp) esp = strchr(s, ' ');
    if (esp) { snprintf(a, sizeof a, "%.*s", (int)(esp - s), s); snprintf(b, sizeof b, "%s", esp + 1); }
    else { snprintf(a, sizeof a, "%s", s); b[0] = 0; }
    for (int i = 0; i < 2; i++) {
        const char *l = i ? b : a; if (!*l) break;
        tam = 13; cairo_set_font_size(cr, tam); cairo_text_extents(cr, l, &te);
        while (te.x_advance > maxw && tam > 9) { tam -= 0.5; cairo_set_font_size(cr, tam); cairo_text_extents(cr, l, &te); }
        cairo_move_to(cr, cx - te.x_advance / 2, y + i * 15); cairo_show_text(cr, l);
    }
}
static char *chave(char *l, const char *k) {
    size_t n = strlen(k);
    if (!strncmp(l, k, n) && l[n] == '=') { char *v = l + n + 1; v[strcspn(v, "\r\n")] = 0; return v; }
    return NULL;
}
static int categoria(const char *xcat, const char *fd) {
    for (int i = 2; i < NCATS; i++) if (xcat[0] && !strcmp(xcat, CATS[i])) return i;
    if (strstr(fd, "Game")) return 5;
    if (strstr(fd, "AudioVideo") || strstr(fd, "Audio") || strstr(fd, "Video") || strstr(fd, "Graphics")) return 4;
    if (strstr(fd, "Network")) return 2;
    if (strstr(fd, "Office")) return 3;
    if (strstr(fd, "Monitor")) return 7;
    if (strstr(fd, "Settings") || strstr(fd, "System")) return 8;
    if (strstr(fd, "Utility")) return 6;
    return 9;
}
/* favoritos: "favoritos=netsurf,arquivos,..." (nomes dos .desktop) */
static int e_favorito(const char *base) {
    char l[1024]; snprintf(l, sizeof l, ",%s,", conf_le("favoritos", ""));
    char k[80]; snprintf(k, sizeof k, ",%s,", base); return strstr(l, k) != NULL;
}
static void conta(void) {
    memset(ncat_apps, 0, sizeof ncat_apps);
    for (int i = 0; i < napps; i++) { ncat_apps[1]++; ncat_apps[apps[i].cat]++; if (apps[i].fav) ncat_apps[0]++; }
}
static void alterna_favorito(App *a) {
    /* trava de 0,6 s por app: toque duplo do touch (ou toque + segurar) não desfaz na hora */
    static App *ult; static struct timespec t_ult; struct timespec agora; clock_gettime(CLOCK_MONOTONIC, &agora);
    long ms = (agora.tv_sec - t_ult.tv_sec) * 1000 + (agora.tv_nsec - t_ult.tv_nsec) / 1000000;
    if (a == ult && ms < 600) return;
    ult = a; t_ult = agora;
    char novo[1024] = "", velho[1024]; a->fav = !a->fav;
    /* favoritos de apps que não estão instalados agora ficam guardados (voltam se o app for reinstalado) */
    snprintf(velho, sizeof velho, "%s", conf_le("favoritos", ""));
    for (char *t = strtok(velho, ","); t; t = strtok(NULL, ",")) {
        int existe = 0; for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, t)) existe = 1;
        if (!existe) { if (novo[0]) strcat(novo, ","); strncat(novo, t, sizeof novo - strlen(novo) - 2); }
    }
    for (int i = 0; i < napps; i++) if (apps[i].fav) { if (novo[0]) strcat(novo, ","); strncat(novo, apps[i].base, sizeof novo - strlen(novo) - 2); }
    conf_grava("favoritos", novo); conta();
}
/* SIGHUP (a loja instalou/removeu um app): relê a lista de apps */
static volatile sig_atomic_t reler_apps;
static void sig_hup(int s) { (void)s; reler_apps = 1; }
/* estrela de 5 pontas */
static void estrela(double cx, double cy, double r, int cheia) {
    cairo_new_path(cr);
    for (int i = 0; i < 10; i++) {
        double ang = -M_PI / 2 + i * M_PI / 5, rr = i % 2 ? r * 0.45 : r;
        if (i) cairo_line_to(cr, cx + rr * cos(ang), cy + rr * sin(ang)); else cairo_move_to(cr, cx + rr * cos(ang), cy + rr * sin(ang));
    }
    cairo_close_path(cr);
    if (cheia) { hex("#f5b301", 1); cairo_fill(cr); }
    else { hex(T.texto2, 0.6); cairo_set_line_width(cr, 1.6); cairo_stroke(cr); }
}
static int cmp(const void *x, const void *y) { return strcasecmp(((App *)x)->nome, ((App *)y)->nome); }
static void le_apps(void) {
    DIR *dir = opendir(RAIZ "/usr/share/applications"); struct dirent *e; char p[512], l[2048];
    if (!dir) return;
    while ((e = readdir(dir)) && napps < MAX) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext || ext[8]) continue;
        snprintf(p, sizeof p, RAIZ "/usr/share/applications/%s", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        App a = {0}; char xcat[32] = "", fd[160] = "", nome_tr[64] = ""; int esconder = 0, secao = 0; char *v;
        char kn[16] = ""; if (strcmp(idioma_atual(), "pt")) snprintf(kn, sizeof kn, "Name[%s]", idioma_atual());   /* Name[en] */
        while (fgets(l, sizeof l, f)) {
            if (l[0] == '[') { secao = !strncmp(l, "[Desktop Entry]", 15); continue; }
            if (!secao) continue;
            if ((v = chave(l, "Name"))) snprintf(a.nome, sizeof a.nome, "%s", v);
            else if (kn[0] && (v = chave(l, kn))) snprintf(nome_tr, sizeof nome_tr, "%s", v);
            else if ((v = chave(l, "Exec"))) { snprintf(a.cmd, sizeof a.cmd, "%s", v); char *pc = strchr(a.cmd, '%'); if (pc) *pc = 0; }
            else if ((v = chave(l, "X-Categoria"))) snprintf(xcat, sizeof xcat, "%s", v);
            else if ((v = chave(l, "Categories"))) snprintf(fd, sizeof fd, "%s", v);
            else if ((v = chave(l, "NoDisplay")) && !strcmp(v, "true")) esconder = 1;
        }
        fclose(f);
        if (nome_tr[0]) snprintf(a.nome, sizeof a.nome, "%s", nome_tr);
        if (esconder || !a.nome[0] || !a.cmd[0]) continue;
        a.cat = categoria(xcat, fd);
        snprintf(a.base, sizeof a.base, "%.*s", (int)(ext - e->d_name), e->d_name);
        a.fav = e_favorito(a.base);
        char ip[512]; snprintf(ip, sizeof ip, ICONES "/%.*s.png", (int)(ext - e->d_name), e->d_name);
        cairo_surface_t *s = cairo_image_surface_create_from_png(ip);
        if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(s); s = cairo_image_surface_create_from_png(ICONES "/padrao.png"); }
        if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) a.ico = s; else cairo_surface_destroy(s);
        apps[napps++] = a;
    }
    closedir(dir);
    qsort(apps, napps, sizeof(App), cmp);
    conta();
}
static int colunas(void) { int c = (W - ESQ - 12) / CEL_W; return c < 1 ? 1 : c; }
static void filtra(void) {
    nvis = 0;
    for (int i = 0; i < napps; i++)
        if (cat_sel == 1 || (cat_sel == 0 && apps[i].fav) || apps[i].cat == cat_sel) vis[nvis++] = i;
    int linhas = (nvis + colunas() - 1) / colunas();
    rol_max = TOPO + 12 + linhas * CEL_H - H; if (rol_max < 0) rol_max = 0;
    if (rolagem > rol_max) rolagem = rol_max;
    if (rolagem < 0) rolagem = 0;
}
/* categorias que aparecem (só as que têm apps) */
static void lista_cats(void) { ncats_vis = 0; for (int i = 0; i < NCATS; i++) if (i == 0 || ncat_apps[i]) cats_vis[ncats_vis++] = i; }
static void cel(int k, double *x, double *y) {
    int c = colunas(); double larg = (W - ESQ - 12.0) / c;
    *x = ESQ + 6 + (k % c) * larg + (larg - CEL_W) / 2; *y = TOPO + 12 + (k / c) * CEL_H - rolagem;
}
static void recarrega(void);
static void desenha(int apertado) {
    if (idioma_confere()) {   /* idioma trocado (aplicar-idioma): nomes dos apps (Name[xx]) e título da janela */
        recarrega(); apertado = -1;
        if (d) est_janela_app(d, win, _("Aplicativos"), "menu-iniciar");
    }
    cairo_push_group(cr); tema_carrega();
    est_fundo(cr, W, H);
    /* grade de apps */
    for (int k = 0; k < nvis; k++) {
        App *a = &apps[vis[k]]; double x, y; cel(k, &x, &y);
        if (y > H || y + CEL_H < TOPO) continue;
        est_cartao(cr, x + 4, y, CEL_W - 8, CEL_H - 10, k == apertado);
        if (a->ico) {
            int iw = cairo_image_surface_get_width(a->ico); double esc = (double)ICO / iw;
            cairo_save(cr); cairo_translate(cr, x + (CEL_W - ICO) / 2.0, y + 10); cairo_scale(cr, esc, esc);
            cairo_set_source_surface(cr, a->ico, 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);   /* 19/12: redução mais nítida (72 → 54/58) */
            cairo_paint(cr); cairo_restore(cr);
        }
        hex(T.texto, 1); nome_app(a->nome, x + CEL_W / 2.0, y + ICO + 28, CEL_W - 20);
        estrela(x + CEL_W - 22, y + 15, 7.5, a->fav);   /* toque na ★ (área 44x40) = favorito */
    }
    if (!nvis) {   /* vazio: ícone grande + texto */
        double cx = ESQ + (W - ESQ) / 2.0, cy = TOPO + (H - TOPO) / 2.0 - 24;
        est_cor(cr, T.texto2, 0.18); cairo_arc(cr, cx, cy, 34, 0, 2 * M_PI); cairo_fill(cr);
        est_glifo(cr, cat_sel == 0 ? "estrela" : "grade", cx, cy, 30, T.texto2, 0.9);
        est_cor(cr, T.texto, 1);
        est_texto(cr, cat_sel == 0 ? _("Nenhum favorito ainda.") : _("Nada nesta categoria."), cx, cy + 62, 14, 1, 1, W - ESQ - 40);
        if (cat_sel == 0) { est_cor(cr, T.texto2, 1); est_texto(cr, _("Em \"Todos\", toque na estrela de um app (ou segure o dedo nele)."), cx, cy + 84, 12, 0, 1, W - ESQ - 40); }
    }
    /* coluna de categorias */
    hex(T.lateral, 1); cairo_rectangle(cr, 0, TOPO, ESQ, H - TOPO); cairo_fill(cr);
    hex("#000000", T.escuro ? 0.3 : 0.06); cairo_rectangle(cr, ESQ, TOPO, 3, H - TOPO); cairo_fill(cr);
    for (int i = 0; i < ncats_vis; i++) {
        int c = cats_vis[i]; double y = TOPO + 8 + i * CAT_H - rol_cat;
        if (y + CAT_H < TOPO || y > H) continue;
        if (W >= 600) est_item_lateral(cr, 8, y, ESQ - 16, CAT_H - 6, c == cat_sel, CAT_ICO[c], CAT_COR[c], _(CATS[c]), ncat_apps[c], 0);
        else {   /* retrato: ícone centrado (maior) e a contagem num selo discreto */
            double cx = ESQ / 2.0, cy = y + (CAT_H - 6) / 2.0;
            if (c == cat_sel) { est_cor(cr, T.destaque, 1); est_ret(cr, 8, y, ESQ - 16, CAT_H - 6, 12); cairo_fill(cr); }
            est_cor(cr, c == cat_sel ? "#ffffff" : CAT_COR[c], c == cat_sel ? 0.22 : 1); est_ret(cr, cx - 16, cy - 16, 32, 32, 9); cairo_fill(cr);
            est_glifo(cr, CAT_ICO[c], cx, cy, 20, "#ffffff", 1);
            if (c != 0 && ncat_apps[c]) { char n[8]; snprintf(n, sizeof n, "%d", ncat_apps[c]);
                est_cor(cr, c == cat_sel ? "#ffffff" : T.texto2, c == cat_sel ? 0.9 : 0.75); est_texto(cr, n, cx + 20, cy + 19, 9.5, 1, 1, 0); }
        }
    }
    /* cabeçalho: marca, título, contagem e Loja */
    hex(T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    est_cor(cr, T.destaque, 1); est_ret(cr, 14, 11, 36, 36, 10); cairo_fill(cr);
    est_glifo(cr, "grade", 32, 29, 20, "#ffffff", 1);
    est_cor(cr, T.barra_txt, 1); est_texto(cr, _("Aplicativos"), 62, 25, 16, 1, 0, W - 62 - LOJA_BW - 30);
    char sub[128]; snprintf(sub, sizeof sub, _("%d apps · segure um app para favoritar"), napps);
    hex("#b9d0e8", 1); est_texto(cr, sub, 62, 45, 12, 0, 0, W - 62 - LOJA_BW - 30);
    double bx = W - LOJA_BW - 12;
    est_cor(cr, "#ffffff", 0.12); est_ret(cr, bx, 9, LOJA_BW, 40, 20); cairo_fill(cr);
    est_glifo(cr, "sacola", bx + 26, 29, 18, "#ffffff", 1);
    est_cor(cr, "#ffffff", 1); est_texto(cr, _("Loja"), bx + 44, 34, 14, 1, 0, LOJA_BW - 50);
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    cairo_surface_flush(sup); if (d) XFlush(d);
}
static int app_em(int x, int y) {
    if (x < ESQ || y < TOPO) return -1;
    for (int k = 0; k < nvis; k++) { double cx, cy; cel(k, &cx, &cy);
        if (x >= cx && x < cx + CEL_W && y >= cy && y < cy + CEL_H) return k; }
    return -1;
}
static void abre(const char *cmd) {
    if (fork() == 0) { setsid(); execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
}
static void recarrega(void) {
    for (int i = 0; i < napps; i++) if (apps[i].ico) cairo_surface_destroy(apps[i].ico);
    napps = 0; le_apps(); lista_cats();
    if (cat_sel >= NCATS || (cat_sel > 1 && !ncat_apps[cat_sel])) cat_sel = 1;
    filtra();
}
int main(void) {
    signal(SIGCHLD, SIG_IGN); signal(SIGHUP, sig_hup);
    if (getenv("MENU_PNG")) {   /* pré-visualização sem X: MENU_PNG=saida.png [MENU_CAT=n] */
        W = getenv("MENU_W") ? atoi(getenv("MENU_W")) : 800; H = getenv("MENU_H") ? atoi(getenv("MENU_H")) : 414;   /* retrato: 480x734 */
        tema_carrega(); idioma_inicia("menu-iniciar"); le_apps(); lista_cats();
        cat_sel = getenv("MENU_CAT") ? atoi(getenv("MENU_CAT")) : (ncat_apps[0] ? 0 : 1); filtra();
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); desenha(-1);
        cairo_surface_write_to_png(sup, getenv("MENU_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    tema_carrega(); idioma_inicia("menu-iniciar");   /* antes de qualquer desenho (lição de 08/12) */
    if (est_ja_aberto(d, "menu-iniciar")) return 0;   /* já aberto: traz para a frente */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    tema_carrega(); le_apps(); lista_cats();
    cat_sel = ncat_apps[0] ? 0 : 1;   /* abre em Favoritos; sem favoritos, em Todos */
    filtra();
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, WhitePixel(d, scr));
    est_janela_app(d, win, _("Aplicativos"), "menu-iniciar");   /* maximizada abaixo da barra de status */
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int px = 0, py = 0, rol0 = 0, arrastou = 0, apertado = -1, segurando = 0; XEvent e;
    for (;;) {
        while (!XPending(d)) {   /* espera eventos e atende o SIGHUP da loja */
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {1, 0};
            select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv);
            if (reler_apps) { reler_apps = 0; recarrega(); desenha(-1); }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) return 0;
        if (e.type == Expose && e.xexpose.count == 0) desenha(-1);
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); filtra(); desenha(-1);
        } else if (e.type == KeyPress) {
            if (XLookupKeysym(&e.xkey, 0) == XK_Escape) return 0;
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar o dedo (toque-longo) = favorito */
            int k = app_em(e.xbutton.x, e.xbutton.y);
            if (k >= 0) { alterna_favorito(&apps[vis[k]]); segurando = 0; apertado = -1; lista_cats(); filtra(); desenha(-1); }
        } else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {
            rolagem += e.xbutton.button == 4 ? -CEL_H : CEL_H; filtra(); desenha(-1);
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            px = e.xbutton.x; py = e.xbutton.y; rol0 = px < ESQ ? rol_cat : rolagem; arrastou = 0; segurando = 1;
            apertado = app_em(px, py); if (apertado >= 0) desenha(apertado);
        } else if (e.type == MotionNotify && segurando) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (abs(dy) > 12) arrastou = 1;
            if (arrastou && py < TOPO) { }
            else if (arrastou && px >= ESQ) { rolagem = rol0 - dy; filtra(); desenha(-1); }
            else if (arrastou) { rol_cat = rol0 - dy; limita_cat(); desenha(-1); }   /* rola as categorias */
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && segurando) {
            segurando = 0;
            if (arrastou) { apertado = -1; continue; }
            if (py < TOPO) {                                            /* cabeçalho: Loja */
                if (px >= W - LOJA_BW - 20) { abre("loja"); return 0; }
                continue;
            }
            if (px < ESQ && py >= TOPO) {                               /* categoria */
                int i = (py - TOPO - 8 + rol_cat) / CAT_H;
                if (i >= 0 && i < ncats_vis) { cat_sel = cats_vis[i]; rolagem = 0; filtra(); }
                desenha(-1); continue;
            }
            if (apertado >= 0 && apertado == app_em(e.xbutton.x, e.xbutton.y)) {
                double cx, cy; cel(apertado, &cx, &cy);
                if (px > cx + CEL_W - 48 && py < cy + 40) {   /* tocou na ★ */
                    alterna_favorito(&apps[vis[apertado]]); apertado = -1; lista_cats(); filtra(); desenha(-1); continue;
                }
                abre(apps[vis[apertado]].cmd); return 0;
            }
            apertado = -1; desenha(-1);
        }
    }
}
