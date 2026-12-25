/*
 * menu-classico — menu de apps da interface "Brisa Clássica" (22/12/2026, F1 do docs/34-interfaces.md).
 * É o menu-iniciar 1.0 da BETA 0.6 (coluna de categorias à esquerda, grade de apps à direita, ★ = favorito), trazido
 * para o estacao.h, os idiomas e o tema atuais. Toque no app = abre e fecha o menu.
 * Apps: /usr/share/applications/<id>.desktop (os da Loja entram por link). Categoria: X-Categoria ou Categories.
 *
 * Também gera o menu Iniciar da interface Retrô (IceWM), com os mesmos atalhos, categorias e traduções:
 *   menu-classico --icewm                 menu principal (Programas ▸, Loja, Arquivos, Configurações, Interface ▸, Desligar)
 *   menu-classico --icewm-cat <Categoria> apps da categoria (chamado pelo IceWM só quando a pasta é aberta)
 *   menu-classico --icewm-interface       as quatro interfaces (brisa-interface trocar <id>)
 * Teste/prévia: MENU_CLASSICO_ESTADO=<arq> publica as zonas; MENU_CLASSICO_PNG=<arq> desenha num PNG sem X.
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
#define RAIZ ""
#endif
#define APPS_DIR RAIZ "/usr/share/applications"
#define ICONES RAIZ "/usr/share/estacao/icones"
#define MAX 128
#define TOPO 0
#define ESQ 180
#define CAT_H 46
#define CEL_W 136
#define CEL_H 112
static const char *CATS[] = {N_("Favoritos"), N_("Todos"), N_("Internet"), N_("Escritório"), N_("Multimídia"), N_("Jogos"), N_("Emuladores"), N_("Utilitários"),
                             N_("Desenvolvimento"), N_("Diagnóstico"), N_("Segurança"), N_("Sistema"), N_("Outros")};
enum { C_FAV, C_TODOS, C_INTERNET, C_ESCRITORIO, C_MULTIMIDIA, C_JOGOS, C_EMULADORES, C_UTIL, C_DESENV, C_DIAG, C_SEGURANCA, C_SISTEMA, C_OUTROS, NCATS };
typedef struct { char nome[64], cmd[1024], base[64]; int cat, fav; cairo_surface_t *ico; } App;
static App apps[MAX]; static int napps, ncat_apps[NCATS], cat_sel;
static int vis[MAX], nvis;
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rolagem, rol_max, rol_cat;
static int cats_vis[16], ncats_vis;
static int carregar_icones = 1;
static void limita_cat(void) { int m = ncats_vis * CAT_H + 16 - (H - TOPO); if (m < 0) m = 0; if (rol_cat > m) rol_cat = m; if (rol_cat < 0) rol_cat = 0; }
static void hex(const char *s, double a) { est_cor(cr, s, a); }
static void ret_arred(double x, double y, double w, double h, double r) { est_ret(cr, x, y, w, h, r); }
static void nome_app(const char *s, double cx, double y, double maxw) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD);
    double tam = 13 * EST_FONTE; cairo_set_font_size(cr, tam);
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
        tam = 13 * EST_FONTE; cairo_set_font_size(cr, tam); cairo_text_extents(cr, l, &te);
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
    for (int i = C_INTERNET; i < NCATS; i++) if (xcat[0] && !strcmp(xcat, CATS[i])) return i;
    if (strstr(fd, "Game")) return C_JOGOS;
    if (strstr(fd, "AudioVideo") || strstr(fd, "Audio") || strstr(fd, "Video") || strstr(fd, "Graphics")) return C_MULTIMIDIA;
    if (strstr(fd, "Network")) return C_INTERNET;
    if (strstr(fd, "Office")) return C_ESCRITORIO;
    if (strstr(fd, "Development")) return C_DESENV;
    if (strstr(fd, "Security")) return C_SEGURANCA;
    if (strstr(fd, "Monitor")) return C_DIAG;
    if (strstr(fd, "Settings") || strstr(fd, "System")) return C_SISTEMA;
    if (strstr(fd, "Utility")) return C_UTIL;
    return C_OUTROS;
}
static int e_favorito(const char *base) {
    char l[1100]; snprintf(l, sizeof l, ",%s,", conf_le("favoritos", ""));
    char k[80]; snprintf(k, sizeof k, ",%s,", base); return strstr(l, k) != NULL;
}
static void conta(void) {
    memset(ncat_apps, 0, sizeof ncat_apps);
    for (int i = 0; i < napps; i++) { ncat_apps[C_TODOS]++; ncat_apps[apps[i].cat]++; if (apps[i].fav) ncat_apps[C_FAV]++; }
}
static void alterna_favorito(App *a) {
    static App *ult; static struct timespec t_ult; struct timespec agora; clock_gettime(CLOCK_MONOTONIC, &agora);
    long ms = (agora.tv_sec - t_ult.tv_sec) * 1000 + (agora.tv_nsec - t_ult.tv_nsec) / 1000000;
    if (a == ult && ms < 600) return;
    ult = a; t_ult = agora;
    char novo[1024] = "", velho[1024]; a->fav = !a->fav;
    snprintf(velho, sizeof velho, "%s", conf_le("favoritos", ""));
    for (char *t = strtok(velho, ","); t; t = strtok(NULL, ",")) {
        int existe = 0; for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, t)) existe = 1;
        if (!existe) { if (novo[0]) strcat(novo, ","); strncat(novo, t, sizeof novo - strlen(novo) - 2); }
    }
    for (int i = 0; i < napps; i++) if (apps[i].fav) { if (novo[0]) strcat(novo, ","); strncat(novo, apps[i].base, sizeof novo - strlen(novo) - 2); }
    conf_grava("favoritos", novo); conta();
}
static volatile sig_atomic_t reler_apps;
static void sig_hup(int s) { (void)s; reler_apps = 1; }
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
static int cmp(const void *x, const void *y) { return strcasecmp(((const App *)x)->nome, ((const App *)y)->nome); }
static void le_apps(void) {
    DIR *dir = opendir(APPS_DIR); struct dirent *e; char p[600], l[2048];
    if (!dir) return;
    char kn[16] = ""; if (strcmp(idioma_atual(), "pt")) snprintf(kn, sizeof kn, "Name[%s]", idioma_atual());
    while ((e = readdir(dir)) && napps < MAX) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext || ext[8]) continue;
        snprintf(p, sizeof p, APPS_DIR "/%s", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        App a; memset(&a, 0, sizeof a); char xcat[32] = "", fd[160] = "", nome_tr[64] = ""; int esconder = 0, secao = 0; char *v;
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
        if (carregar_icones) {
            char ip[600]; snprintf(ip, sizeof ip, ICONES "/%s.png", a.base);
            cairo_surface_t *s = cairo_image_surface_create_from_png(ip);
            if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(s); s = cairo_image_surface_create_from_png(ICONES "/padrao.png"); }
            if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) a.ico = s; else cairo_surface_destroy(s);
        }
        apps[napps++] = a;
    }
    closedir(dir);
    qsort(apps, napps, sizeof(App), cmp);
    conta();
}

/* ---------------------------------------------------------------- menu do IceWM (interface Retrô) */
static void ice_txt(const char *s) {   /* entre aspas, sem quebrar a sintaxe do IceWM */
    putchar('"'); for (; *s; s++) { if (*s == '"' || *s == '\\') putchar('\\'); putchar(*s); } putchar('"');
}
static void ice_ico(const char *base) {
    char p[600]; snprintf(p, sizeof p, ICONES "/%s.png", base);
    if (access(p, R_OK) == 0) { fputs(p, stdout); return; }
    snprintf(p, sizeof p, RAIZ "/usr/share/icewm/icons/%s.png", base);
    if (access(p, R_OK) == 0) fputs(p, stdout); else if (access(ICONES "/padrao.png", R_OK) == 0) fputs(ICONES "/padrao.png", stdout); else putchar('-');
}
static void ice_prog(const char *nome, const char *ico, const char *cmd) {
    fputs("prog ", stdout); ice_txt(nome); putchar(' '); ice_ico(ico); printf(" sh -c "); ice_txt(cmd); putchar('\n');
}
/* 24/12 (retorno do Alan): ícone da categoria = o da Loja 3.0/Menu 3.0 (est_categoria: glifo + cor), em PNG de 32 px
   gerado por scripts/gera-icones-categorias.sh (/usr/share/icewm/icons/cat-<glifo>.png). Antes era o ícone do 1º app
   da categoria (Jogos = Brisa Impérios, Internet = VNC, Favoritos = padrão: "não tem nada a ver"). */
static const char *pasta_ico(int c) {
    static char b[48]; const char *g, *cor; est_categoria(CATS[c], &g, &cor); snprintf(b, sizeof b, "cat-%s", g); return b;
}
static int icewm(int argc, char **argv) {
    carregar_icones = 0; tema_carrega(); idioma_inicia("menu-classico"); le_apps();
    const char *modo = argv[1];
    if (!strcmp(modo, "--icewm-cat") && argc > 2) {
        for (int i = 0; i < napps; i++) {
            int c = apps[i].cat;
            if (!strcmp(argv[2], CATS[c]) || (!strcmp(argv[2], CATS[C_FAV]) && apps[i].fav)) ice_prog(apps[i].nome, apps[i].base, apps[i].cmd);
        }
        return 0;
    }
    if (!strcmp(modo, "--icewm-interface")) {
        static const char *ID[] = {"classica", "completa", "sobmedida", "retro"};
        static const char *NOME[] = {N_("Clássica"), N_("Completa"), N_("Sob Medida"), N_("Retrô")};
        const char *atual = conf_le("interface", "completa");
        for (int i = 0; i < 4; i++) {
            char rot[96]; snprintf(rot, sizeof rot, "%s%s", _(NOME[i]), !strcmp(atual, ID[i]) ? " ✓" : "");
            if (i == 2 && access("/usr/bin/brisa-sobmedida", X_OK)) { snprintf(rot, sizeof rot, "%s (%s)", _(NOME[i]), _("em breve")); fputs("prog ", stdout); ice_txt(rot); puts(" - true"); continue; }
            char c[96]; snprintf(c, sizeof c, "brisa-interface trocar %s", ID[i]);
            fputs("prog ", stdout); ice_txt(rot); printf(" - sh -c "); ice_txt(c); putchar('\n');
        }
        return 0;
    }
    /* menu principal: Programas ▸ (categorias ▸ apps), atalhos fixos, Interface ▸ e Desligar */
    fputs("menu ", stdout); ice_txt(_("Programas")); putchar(' '); ice_ico("cat-grade"); puts(" {");
    for (int c = C_FAV; c < NCATS; c++) {
        if (c == C_TODOS || !ncat_apps[c]) continue;
        fputs("  menuprog ", stdout); ice_txt(_(CATS[c])); putchar(' '); ice_ico(pasta_ico(c));
        printf(" menu-classico --icewm-cat "); ice_txt(CATS[c]); putchar('\n');
    }
    puts("}");
    puts("separator");
    static const char *FIX[][2] = {{"navegador", "navegador"}, {"arquivos", "arquivos"}, {"loja", "loja"}, {"configuracoes", "configuracoes"}};
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, FIX[k][0])) { ice_prog(apps[i].nome, apps[i].base, apps[i].cmd); break; }
    puts("separator");
    fputs("menuprog ", stdout); ice_txt(_("Interface")); putchar(' '); ice_ico("configuracoes"); puts(" menu-classico --icewm-interface");
    ice_prog(_("Desligar..."), "menu-energia", "menu-energia");
    return 0;
}

/* ---------------------------------------------------------------- janela */
static int colunas(void) { int c = (W - ESQ - 12) / CEL_W; return c < 1 ? 1 : c; }
static void filtra(void) {
    nvis = 0;
    for (int i = 0; i < napps; i++)
        if (cat_sel == C_TODOS || (cat_sel == C_FAV && apps[i].fav) || apps[i].cat == cat_sel) vis[nvis++] = i;
    int linhas = (nvis + colunas() - 1) / colunas();
    rol_max = TOPO + 10 + linhas * CEL_H - H; if (rol_max < 0) rol_max = 0;
    if (rolagem > rol_max) rolagem = rol_max;
    if (rolagem < 0) rolagem = 0;
}
static void lista_cats(void) { ncats_vis = 0; for (int i = 0; i < NCATS; i++) if (i == C_FAV || ncat_apps[i]) cats_vis[ncats_vis++] = i; }
static void cel(int k, double *x, double *y) {
    int c = colunas(); double larg = (W - ESQ - 12.0) / c;
    *x = ESQ + 6 + (k % c) * larg + (larg - CEL_W) / 2; *y = TOPO + 10 + (k / c) * CEL_H - rolagem;
}
static void publica_estado(void) {
    const char *arq = getenv("MENU_CLASSICO_ESTADO");
    /* interface-teste: as cascas sobem pelo brisa-sessao (sem a variável); com a marca do teste, publicam mesmo assim */
    if ((!arq || !*arq) && access("/tmp/interface-teste.on", F_OK) == 0) arq = "/tmp/menu-classico-estado";
    if (!arq || !*arq) return;
    char tmp[300]; snprintf(tmp, sizeof tmp, "%s.novo", arq); FILE *f = fopen(tmp, "w"); if (!f) return;
    fprintf(f, "W=%d\nH=%d\ncategoria=%s\nvisiveis=%d\n", W, H, CATS[cat_sel], nvis);
    for (int i = 0; i < ncats_vis; i++) fprintf(f, "cat=%s %d %d %d %d\n", CATS[cats_vis[i]], 8, TOPO + 8 + i * CAT_H - rol_cat, ESQ - 16, CAT_H - 6);
    for (int k = 0; k < nvis; k++) { double x, y; cel(k, &x, &y); if (y >= TOPO && y + CEL_H <= H) fprintf(f, "app=%s %d %d %d %d\n", apps[vis[k]].base, (int)x + 4, (int)y, CEL_W - 8, CEL_H - 8); }
    fclose(f); rename(tmp, arq);
}
static void desenha(int apertado) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Aplicativos"), "menu-classico");
    cairo_push_group(cr);
    tema_carrega(); hex(T.fundo1, 1); cairo_paint(cr);
    for (int k = 0; k < nvis; k++) {
        App *a = &apps[vis[k]]; double x, y; cel(k, &x, &y);
        if (y > H || y + CEL_H < TOPO) continue;
        est_placa(cr, x + 4, y, CEL_W - 8, CEL_H - 8, 14, k == apertado, 0.08, 0.3);   /* C98: placa em relevo na Clássica */
        if (a->ico) est_desenha_icone(cr, a->ico, x + (CEL_W - 52) / 2.0, y + 8, 52);
        hex(T.texto, 1); nome_app(a->nome, x + CEL_W / 2.0, y + 78, CEL_W - 18);
        estrela(x + CEL_W - 22, y + 16, 9, a->fav);
    }
    if (cat_sel == C_FAV && !nvis) {
        hex(T.texto2, 1);
        est_texto(cr, _("Nenhum favorito ainda."), ESQ + (W - ESQ) / 2.0, H / 2.0 - 12, 14, 0, 1, W - ESQ - 20);
        est_texto(cr, _("Em \"Todos\", toque na estrela de um app (ou segure o dedo nele)."), ESQ + (W - ESQ) / 2.0, H / 2.0 + 12, 12, 0, 1, W - ESQ - 20);
    }
    est_lateral(cr, 0, TOPO, ESQ, H - TOPO, 0);   /* C98: lista branca afundada na Clássica */
    for (int i = 0; i < ncats_vis; i++) {
        int c = cats_vis[i]; double y = TOPO + 8 + i * CAT_H - rol_cat;
        if (y + CAT_H < TOPO || y > H) continue;
        if (c == cat_sel) { hex(T.destaque, 1); ret_arred(8, y, ESQ - 16, CAT_H - 6, 12); cairo_fill(cr); }
        hex(c == cat_sel ? "#ffffff" : T.texto, 1);
        est_texto(cr, _(CATS[c]), 20, y + 28, 15, 1, 0, ESQ - 60);
        char n[8]; snprintf(n, sizeof n, "%d", ncat_apps[c]);
        hex(c == cat_sel ? "#d6e4ff" : T.texto2, 1); est_texto(cr, n, ESQ - 22, y + 28, 12, 0, 2, 0);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    cairo_surface_flush(sup); if (d) XFlush(d);
    publica_estado();
}
static int app_em(int x, int y) {
    if (x < ESQ || y < TOPO) return -1;
    for (int k = 0; k < nvis; k++) { double cx, cy; cel(k, &cx, &cy);
        if (x >= cx && x < cx + CEL_W && y >= cy && y < cy + CEL_H) return k; }
    return -1;
}
static void recarrega(void) {
    for (int i = 0; i < napps; i++) if (apps[i].ico) cairo_surface_destroy(apps[i].ico);
    napps = 0; le_apps(); lista_cats();
    if (cat_sel >= NCATS || (cat_sel > C_TODOS && !ncat_apps[cat_sel])) cat_sel = C_TODOS;
    filtra();
}
/* 24/12 (F4, docs/36 §3.5): aba inicial pela chave menu_aba (menu_aba@classica → menu_aba), a mesma do menu-iniciar.
   Aqui não há Início/Recentes/Busca: favoritos → Favoritos, cat:<X> → a categoria (se tiver apps), o resto → o padrão de antes. */
static int cat_inicial(void) {
    const char *v = conf_le_itf("menu_aba", "inicio");
    if (!strcmp(v, "ultima")) v = conf_le_itf("menu_aba_ultima", "inicio");
    if (!strcmp(v, "favoritos")) return C_FAV;
    if (!strcmp(v, "todos")) return C_TODOS;
    if (!strncmp(v, "cat:", 4)) for (int c = C_INTERNET; c < NCATS; c++) if (!strcmp(v + 4, CATS[c]) && ncat_apps[c]) return c;
    return ncat_apps[C_FAV] ? C_FAV : C_TODOS;
}
int main(int argc, char **argv) {
    if (argc > 1 && !strncmp(argv[1], "--icewm", 7)) return icewm(argc, argv);
    signal(SIGCHLD, SIG_IGN); signal(SIGHUP, sig_hup);
    if (getenv("MENU_CLASSICO_PNG")) {
        W = getenv("MENU_CLASSICO_W") ? atoi(getenv("MENU_CLASSICO_W")) : 800; H = getenv("MENU_CLASSICO_H") ? atoi(getenv("MENU_CLASSICO_H")) : 451;
        tema_carrega(); idioma_inicia("menu-classico"); le_apps(); lista_cats(); cat_sel = C_TODOS; filtra();
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); desenha(-1);
        cairo_surface_write_to_png(sup, getenv("MENU_CLASSICO_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    tema_carrega(); idioma_inicia("menu-classico");
    if (est_ja_aberto(d, "menu-classico")) return 0;
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    le_apps(); lista_cats();
    cat_sel = cat_inicial();
    filtra();
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, WhitePixel(d, scr));
    est_janela_app(d, win, _("Aplicativos"), "menu-classico");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int px = 0, py = 0, rol0 = 0, arrastou = 0, apertado = -1, segurando = 0; XEvent e;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {5, 0};
            select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv);
            if (reler_apps) { reler_apps = 0; recarrega(); desenha(-1); }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha(-1);
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); filtra(); limita_cat(); desenha(-1);
        } else if (e.type == KeyPress) {
            if (XLookupKeysym(&e.xkey, 0) == XK_Escape) break;
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {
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
            if (arrastou && px >= ESQ) { rolagem = rol0 - dy; filtra(); desenha(-1); }
            else if (arrastou) { rol_cat = rol0 - dy; limita_cat(); desenha(-1); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && segurando) {
            segurando = 0;
            if (arrastou) { apertado = -1; continue; }
            if (px < ESQ && py >= TOPO) {
                int i = (py - TOPO - 8 + rol_cat) / CAT_H;
                if (i >= 0 && i < ncats_vis) { cat_sel = cats_vis[i]; rolagem = 0; filtra(); }
                desenha(-1); continue;
            }
            if (apertado >= 0 && apertado == app_em(e.xbutton.x, e.xbutton.y)) {
                double cx, cy; cel(apertado, &cx, &cy);
                if (px > cx + CEL_W - 44 && py < cy + 38) {
                    alterna_favorito(&apps[vis[apertado]]); apertado = -1; lista_cats(); filtra(); desenha(-1); continue;
                }
                est_executa(apps[vis[apertado]].cmd); break;
            }
            apertado = -1; desenha(-1);
        }
    }
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
