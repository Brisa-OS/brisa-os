/*
 * menu-iniciar 3.1 (24/12/2026; 3.0 de 22/12): "menu iniciar" da Brisa (Xlib + cairo, toque), maximizado abaixo da barra.
 * Apps: /usr/share/applications/<id>.desktop (inclui os da Loja, por link simbólico). Categoria: chave X-Categoria (pt) ou,
 * sem ela, mapeada das Categories do freedesktop. Ícone: /usr/share/estacao/icones/<nome-do-desktop>.png (senão padrao.png).
 * Histórico: 1.0 (coluna de categorias + grade), 2.0 (08/12, visual da Loja 3.0), 2.1 (15/12, idiomas).
 * 3.0 (pedido do Alan, 22/12: "repagine o menu iniciar, mais moderno e com uma busca"), no padrão da Loja 4.0:
 *   - busca no topo: resultado enquanto digita, sem acento e sem maiúsculas, com aproximação ("dood" → DOOM); procura no
 *     nome (pt e traduzido), na descrição (Comment), nas palavras-chave, no id e na categoria (package/comum/busca.h, a
 *     mesma regra da Loja). Enter abre o 1º resultado. O campo fica no alto: continua à vista com o teclado aberto;
 *   - categorias em chips no alto (roláveis de lado): Início, Favoritos e as categorias que têm apps;
 *   - Início = "Recentes" (os últimos apps abertos pelo menu, em /root/.estacao/menu-recentes) + Favoritos + Todos;
 *   - grade limpa (ícone + nome, sem cartão; realce só no toque); 7 colunas na paisagem, 4 no retrato;
 *   - atalhos no cabeçalho: Loja, Configurações e Energia (o menu do Power: Desligar/Reiniciar);
 *   - mantém: segurar o dedo num app (ou tocar na ★) = favorito; SIGHUP (a Loja instalou/removeu) relê a lista;
 *     idioma ao vivo; instância única;
 *   - leveza: ícones lidos só quando aparecem (e guardados já em 52 px); em repouso dorme no pselect sem prazo (o 2.1
 *     acordava 1×/s); ao abrir não lê PNG nenhum além dos da 1ª tela.
 *   - corrigido: Categories do freedesktop sem X-Categoria caíam na categoria errada (índices de antes de 29/11).
 * 3.1 (24/12/2026, F4 "Menu clean", docs/36 §5): todas as funções mantidas, menos coisas na tela:
 *   - cabeçalho = busca larga + ⏻ + ⋯ (o ⊞ decorativo, o título e a contagem saíram; uma fileira só também no retrato);
 *   - ⋯ = folha com Loja, Configurações, "Abrir sempre em…" e Opções do menu (configuracoes tela-inicial#menu);
 *   - chips: Início · Favoritos · Todos · categorias; ícone só no chip selecionado; "Todos · N" com letras-índice;
 *   - Início só com Recentes (1 fileira) + Favoritos (sem repetir a lista inteira); vazio = dica + "Ver todos os apps";
 *   - sem a ★ vazia em cada app (e sem a zona dela): só uma ★ pequena, sem toque, nos favoritos;
 *   - segurar um app = folha com Favoritar/Desfavoritar, Fixar no dock/Remover do dock (chave dock@<interface>, docs/36
 *     §3.5/§12; sem a chave vale o /usr/share/estacao/tela-inicial), Ver na Loja e Desinstalar (só apps da Loja; o 2º toque
 *     confirma e roda "lojactl remover", que manda SIGHUP de volta);
 *   - aba inicial: menu_aba (conf_le_itf: menu_aba@<interface> → menu_aba) = inicio | favoritos | recentes | todos |
 *     cat:<Categoria> | busca | ultima (a última fica em menu_aba_ultima@<interface>); segurar um chip = "abrir sempre aqui".
 * Teste e prévia: MENU_APPS (pasta dos .desktop), MENU_ICONES, MENU_RECENTES (arquivo), MENU_ESTADO (estado + zonas para o
 * menu-teste), MENU_ABRE_LOG=<arquivo> (anota o comando em vez de abrir o app), MENU_PNG=<arquivo> (prévia sem X, com
 * MENU_W/MENU_H/MENU_CHIP=n/MENU_BUSCA/MENU_FOCO/MENU_FOLHA=mais|aba|app:<id>), MENU_LOJA_INST (pasta dos .lista da Loja),
 * MENU_TELA_INICIAL (dock padrão). Configuração de teste: EST_CONF (estacao.h) e EST_INTERFACE.
 */
#include <sys/file.h>
#include <fcntl.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"
#include "busca.h"

#ifndef RAIZ
#define RAIZ ""   /* -DRAIZ=... só na pré-visualização no notebook (o 2.1 usava; hoje: MENU_APPS/MENU_ICONES) */
#endif
static char APPS_DIR[300] = RAIZ "/usr/share/applications", ICONES[300] = RAIZ "/usr/share/estacao/icones";
static char REC_ARQ[300] = "/root/.estacao/menu-recentes";
static char LOJA_INST[300] = "/mnt/sd/loja/instalados", DOCK_PADRAO[300] = RAIZ "/usr/share/estacao/tela-inicial";
#define MAX 192
#define NREC 12          /* recentes guardados */
#define TOPO 60          /* cabeçalho: busca + ⏻ + ⋯ (3.1: uma fileira também no retrato) */
#define CHIPS_H 60       /* faixa dos chips (chip de 44 px + folga) */
#define TILE_MIN 104     /* largura mínima da célula da grade */
#define TILE_H 104
#define GAP 8
#define ICO 52
#define SEC_H 34
#define BTN 48           /* botões do cabeçalho (48×44) */
#define FL_LIN 56        /* linha da folha (⋯, segurar): 56 px, vale também na faixa de baixo (premissa de 24/12) */
enum { Z_BUSCA = 1, Z_LIMPA, Z_LOJA, Z_CONF, Z_ENERGIA, Z_MAIS, Z_LISTA = 10, Z_CHIPS = 11, Z_VER_TODOS = 12,
       Z_FORA = 20, Z_F_FAV, Z_F_DOCK, Z_F_LOJA_APP, Z_F_DESINST, Z_F_ABA, Z_F_OPCOES, Z_F_CARTAO,
       Z_CHIP = 100, Z_ABA_OP = 300, Z_TILE = 1000 };
enum { F_NADA, F_MAIS, F_APP, F_ABA };
#define MAXT (NREC + 2 * MAX)

/* N_: chaves em português (iguais ao X-Categoria das receitas); traduzidas só no desenho, com _() */
static const char *CATS[] = {N_("Favoritos"), N_("Todos"), N_("Internet"), N_("Escritório"), N_("Multimídia"), N_("Jogos"), N_("Emuladores"), N_("Utilitários"),
                             N_("Desenvolvimento"), N_("Diagnóstico"), N_("Segurança"), N_("Sistema"), N_("Outros")};
enum { C_FAV, C_TODOS, C_INTERNET, C_ESCRITORIO, C_MULTIMIDIA, C_JOGOS, C_EMULADORES, C_UTIL, C_DESENV, C_DIAG, C_SEGURANCA, C_SISTEMA, C_OUTROS, NCATS };
#define C_INICIO (-1)
typedef struct {
    char nome[64], cmd[1024], base[64]; int cat, fav;      /* cmd: 03/12, 256 cortava o Exec */
    char dnome[64], dcat[96], *dobra; int pont;            /* dobrados (sem acento/minúsculas) para a busca */
    cairo_surface_t *ico; int ico_tent;                    /* ícone sob demanda, já em ICO px */
} App;
static App apps[MAX]; static int napps, ncat[NCATS];
static int chips[NCATS + 1], nchips, chip_sel;            /* chips: C_INICIO, C_FAV e as categorias com apps */
static int vis[MAX], nvis, aprox, favv[MAX], nfav, recv_[NREC], nrecv;
static struct { char base[64]; long n, t; } rec[NREC]; static int nrec;
static EstMarca mc = EST_MARCA_VAZIA;                     /* abrir com dois toques (23/12, estacao.h): chave = índice em apps[] */
static int tile_app[MAXT], ntile;                         /* zona Z_TILE+t → app (refeito a cada desenho) */
static char tile_sec[MAXT];
static Display *d; static Window win; static int W = 800, H = 414, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rolagem, rol_max, rol_chips, rol_chips_max;
static char busca[128]; static int foco_busca, teclado_vis;
static char msg[160]; static double msg_ate;
static volatile sig_atomic_t reler_apps, sair;
static sigset_t mask_orig, mask_bloq;
static const char *ABRE_LOG;
/* 3.1: folhas (⋯, segurar um app, "Abrir sempre em…"), aba inicial e dock */
static int folha, folha_app = -1, folha_desinst, folha_no_dock; static char folha_loja[64];   /* id da Loja ("" = app da imagem) */
static int aba_recentes;                  /* aba "recentes": o Início mostra todos os recentes, não só 1 fileira */
static char aba_conf[96] = "inicio";      /* menu_aba como ficou configurado ao abrir (para o "ultima" e a folha) */
static char aba_ult_lida[96];             /* menu_aba_ultima ao abrir (só grava ao sair se mudou) */
static int nabas_op; static char aba_op[NCATS + 8][48];   /* valores da folha "Abrir sempre em…" */

static double agora(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec / 1e6; }
static void aviso(const char *s) { snprintf(msg, sizeof msg, "%s", s); msg_ate = agora() + 2.5; }

/* ---------- desenho: utilidades ---------- */
static void hex(const char *s, double a) { est_cor(cr, s, a); }
static void ret(double x, double y, double w, double h, double r) { est_ret(cr, x, y, w, h, r); }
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
/* nome do app centrado em até 2 linhas (quebra em espaço; a 2ª linha corta com "…") */
static void nome_app(const char *s, double cx, double y, double maxw) {
    double tam = 12;
    if (larg(s, tam, 0) <= maxw) { texto(s, cx, y, tam, 0, 0, 1); return; }
    char a[64] = "", t[64]; const char *esp = NULL;
    for (const char *p = s; *p; p++) if (*p == ' ') { snprintf(t, sizeof t, "%.*s", (int)(p - s), s); if (larg(t, tam, 0) <= maxw) esp = p; }
    if (!esp) { texto(s, cx, y, tam, 0, maxw, 1); return; }
    snprintf(a, sizeof a, "%.*s", (int)(esp - s), s);
    texto(a, cx, y, tam, 0, maxw, 1); texto(esp + 1, cx, y + 15 * EST_FONTE, tam, 0, maxw, 1);
}
static void lupa(double cx, double cy, const char *cor) {
    hex(cor, 1); cairo_set_line_width(cr, 2.2); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_new_path(cr); cairo_arc(cr, cx - 2, cy - 2, 7, 0, 2 * M_PI); cairo_stroke(cr);
    cairo_move_to(cr, cx + 3, cy + 3); cairo_line_to(cr, cx + 8, cy + 8); cairo_stroke(cr);
}
static void xis(double cx, double cy, double r, const char *cor) {
    hex(cor, 1); cairo_set_line_width(cr, 2.4); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, cx - r, cy - r); cairo_line_to(cr, cx + r, cy + r); cairo_move_to(cr, cx + r, cy - r); cairo_line_to(cr, cx - r, cy + r); cairo_stroke(cr);
}
static void estrela(double cx, double cy, double r, int cheia) {
    cairo_new_path(cr);
    for (int i = 0; i < 10; i++) {
        double ang = -M_PI / 2 + i * M_PI / 5, rr = i % 2 ? r * 0.45 : r;
        if (i) cairo_line_to(cr, cx + rr * cos(ang), cy + rr * sin(ang)); else cairo_move_to(cr, cx + rr * cos(ang), cy + rr * sin(ang));
    }
    cairo_close_path(cr);
    if (cheia) { hex("#f5b301", 1); cairo_fill(cr); }
    else { hex(T.texto2, 0.45); cairo_set_line_width(cr, 1.4); cairo_stroke(cr); }
}
/* zona recortada à faixa visível do conteúdo (célula meio coberta pelos chips não pega toque fora dela) */
static double zc0 = 0, zc1 = 1e9;
static void zona_c(double x, double y, double w, double h, int id) {
    double a = y > zc0 ? y : zc0, b = y + h < zc1 ? y + h : zc1;
    if (b - a >= 16) zona(x, a, w, b - a, id);
}

/* ---------- apps ---------- */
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
/* favoritos: "favoritos=netsurf,arquivos,..." (nomes dos .desktop) */
static int e_favorito(const char *lista, const char *base) {
    char k[80]; snprintf(k, sizeof k, ",%s,", base); return strstr(lista, k) != NULL;
}
/* palavras a mais para a busca, pelo programa do Exec (o .desktop da Loja nem sempre diz o que o app é: o do NetSurf só tem o
   nome). Receita nova: prefira pôr Keywords= no .desktop. */
static const char *SINONIMOS[][2] = {{"netsurf", "navegador browser web internet"}, {"firefox", "navegador browser web internet"},
    {"dillo", "navegador browser web internet"}, {"links", "navegador browser web internet"}, {"xterm", "terminal console comandos shell"},
    {"leafpad", "editor de texto"}};
static const char *sinonimos(const char *cmd) {
    for (unsigned i = 0; i < sizeof SINONIMOS / sizeof SINONIMOS[0]; i++) if (strstr(cmd, SINONIMOS[i][0])) return SINONIMOS[i][1];
    return "";
}
static int cmp_nome(const void *x, const void *y) { return strcmp(((const App *)x)->dnome, ((const App *)y)->dnome); }
static void le_apps(void) {
    DIR *dir = opendir(APPS_DIR); struct dirent *e; char p[600], l[2048];
    if (!dir) return;
    char favs[1100]; snprintf(favs, sizeof favs, ",%s,", conf_le("favoritos", ""));
    const char *id = idioma_atual(); int tr = strcmp(id, "pt") != 0;
    char kn[24], kc[24], kk[24]; snprintf(kn, sizeof kn, "Name[%s]", id); snprintf(kc, sizeof kc, "Comment[%s]", id); snprintf(kk, sizeof kk, "Keywords[%s]", id);
    while ((e = readdir(dir)) && napps < MAX) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext || ext[8]) continue;
        snprintf(p, sizeof p, "%s/%s", APPS_DIR, e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        App a; memset(&a, 0, sizeof a);
        char xcat[32] = "", fd[160] = "", nome_pt[64] = "", nome_tr[64] = "", com[400] = "", com_tr[400] = "", kw[200] = "", kw_tr[200] = "";
        int esconder = 0, secao = 0; char *v;
        while (fgets(l, sizeof l, f)) {
            if (l[0] == '[') { secao = !strncmp(l, "[Desktop Entry]", 15); continue; }
            if (!secao) continue;
            if ((v = chave(l, "Name"))) snprintf(nome_pt, sizeof nome_pt, "%s", v);
            else if (tr && (v = chave(l, kn))) snprintf(nome_tr, sizeof nome_tr, "%s", v);
            else if ((v = chave(l, "Comment"))) snprintf(com, sizeof com, "%s", v);
            else if (tr && (v = chave(l, kc))) snprintf(com_tr, sizeof com_tr, "%s", v);
            else if ((v = chave(l, "Keywords"))) snprintf(kw, sizeof kw, "%s", v);
            else if (tr && (v = chave(l, kk))) snprintf(kw_tr, sizeof kw_tr, "%s", v);
            else if ((v = chave(l, "Exec"))) { snprintf(a.cmd, sizeof a.cmd, "%s", v); char *pc = strchr(a.cmd, '%'); if (pc) *pc = 0; }
            else if ((v = chave(l, "X-Categoria"))) snprintf(xcat, sizeof xcat, "%s", v);
            else if ((v = chave(l, "Categories"))) snprintf(fd, sizeof fd, "%s", v);
            else if ((v = chave(l, "NoDisplay")) && !strcmp(v, "true")) esconder = 1;
        }
        fclose(f);
        snprintf(a.nome, sizeof a.nome, "%s", nome_tr[0] ? nome_tr : nome_pt);
        if (esconder || !a.nome[0] || !a.cmd[0]) continue;
        a.cat = categoria(xcat, fd);
        snprintf(a.base, sizeof a.base, "%.*s", (int)(ext - e->d_name), e->d_name);
        a.fav = e_favorito(favs, a.base);
        tu_dobra(a.nome, a.dnome, sizeof a.dnome);
        char c[128]; snprintf(c, sizeof c, "%s %s", CATS[a.cat], _(CATS[a.cat])); tu_dobra(c, a.dcat, sizeof a.dcat);
        const char *sin = sinonimos(a.cmd);
        size_t n = strlen(nome_pt) + strlen(com) + strlen(com_tr) + strlen(kw) + strlen(kw_tr) + strlen(a.base) + strlen(sin) + 8;
        char *t = malloc(n); a.dobra = malloc(n);
        if (t && a.dobra) { snprintf(t, n, "%s %s %s %s %s %s %s", nome_pt, com, com_tr, kw, kw_tr, a.base, sin); tu_dobra(t, a.dobra, n); }
        else { free(a.dobra); a.dobra = NULL; }
        free(t);
        apps[napps++] = a;
    }
    closedir(dir);
    qsort(apps, napps, sizeof(App), cmp_nome);
}
static void solta_apps(void) {
    for (int i = 0; i < napps; i++) { if (apps[i].ico) cairo_surface_destroy(apps[i].ico); free(apps[i].dobra); }
    napps = 0;
}
/* ícone sob demanda, já no tamanho da grade (o PNG original é solto na hora) */
static cairo_surface_t *ico_de(App *a) {
    if (a->ico || a->ico_tent) return a->ico;
    a->ico_tent = 1;
    char p[400]; snprintf(p, sizeof p, "%s/%s.png", ICONES, a->base);
    cairo_surface_t *s = cairo_image_surface_create_from_png(p);
    if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(s); snprintf(p, sizeof p, "%s/padrao.png", ICONES); s = cairo_image_surface_create_from_png(p);
        if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(s); return NULL; }
    }
    int iw = cairo_image_surface_get_width(s), ih = cairo_image_surface_get_height(s); if (iw < ih) iw = ih;
    cairo_surface_t *r = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, ICO, ICO); cairo_t *c = cairo_create(r);
    if (iw > 0) { cairo_scale(c, (double)ICO / iw, (double)ICO / iw); cairo_set_source_surface(c, s, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_GOOD); cairo_paint(c); }
    cairo_destroy(c); cairo_surface_destroy(s); a->ico = r; return r;
}

/* ---------- recentes (/root/.estacao/menu-recentes: "id<TAB>vezes<TAB>quando", do mais recente ao mais antigo) ---------- */
static void le_recentes(void) {
    nrec = 0; FILE *f = fopen(REC_ARQ, "r"); char l[200];
    while (f && nrec < NREC && fgets(l, sizeof l, f)) {
        char b[64]; long n = 0, t = 0;
        if (sscanf(l, "%63[^\t\n]\t%ld\t%ld", b, &n, &t) >= 1 && b[0]) { snprintf(rec[nrec].base, 64, "%s", b); rec[nrec].n = n; rec[nrec].t = t; nrec++; }
    }
    if (f) fclose(f);
}
static void grava_recente(const char *base) {
    le_recentes();
    long n = 0; int k = -1; for (int i = 0; i < nrec; i++) if (!strcmp(rec[i].base, base)) { k = i; n = rec[i].n; }
    if (k >= 0) { memmove(&rec[1], &rec[0], sizeof rec[0] * k); }
    else { if (nrec < NREC) nrec++; memmove(&rec[1], &rec[0], sizeof rec[0] * (nrec - 1)); }
    snprintf(rec[0].base, 64, "%s", base); rec[0].n = n + 1; rec[0].t = (long)time(NULL);
    char out[NREC * 100] = ""; size_t o = 0;
    for (int i = 0; i < nrec; i++) o += snprintf(out + o, sizeof out - o, "%s\t%ld\t%ld\n", rec[i].base, rec[i].n, rec[i].t);
    char dir[300]; snprintf(dir, sizeof dir, "%s", REC_ARQ); char *b = strrchr(dir, '/'); if (b) { *b = 0; tu_mkdir_p(dir); }
    tu_grava(REC_ARQ, out, o);
}

/* ---------- filtros ---------- */
static int cmp_pont(const void *x, const void *y) {
    const App *a = &apps[*(const int *)x], *b = &apps[*(const int *)y];
    return a->pont != b->pont ? b->pont - a->pont : strcmp(a->dnome, b->dnome);
}
static void filtra(void) {
    memset(ncat, 0, sizeof ncat); nfav = 0;
    for (int i = 0; i < napps; i++) { ncat[C_TODOS]++; ncat[apps[i].cat]++; if (apps[i].fav) { ncat[C_FAV]++; favv[nfav++] = i; } }
    int cur = chip_sel < nchips ? chips[chip_sel] : C_INICIO;
    nchips = 0; chips[nchips++] = C_INICIO; chips[nchips++] = C_FAV; chips[nchips++] = C_TODOS;   /* 3.1: "Todos" é chip */
    for (int c = C_INTERNET; c < NCATS; c++) if (ncat[c]) chips[nchips++] = c;
    chip_sel = 0; for (int i = 0; i < nchips; i++) if (chips[i] == cur) chip_sel = i;
    nrecv = 0;
    for (int r = 0; r < nrec && nrecv < NREC; r++) for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, rec[r].base)) { recv_[nrecv++] = i; break; }
    nvis = 0; aprox = 0;
    if (busca[0]) {   /* busca: em todos os apps, por relevância; sem nada exato, aproximada */
        char pal[BU_MAXPAL][64]; int np = bu_palavras(busca, pal, BU_MAXPAL);
        for (int pass = 0; pass < 2 && !nvis && np; pass++) {
            for (int i = 0; i < napps; i++) if ((apps[i].pont = bu_pontua(apps[i].dnome, apps[i].dcat, apps[i].dobra, pal, np, pass))) vis[nvis++] = i;
            if (pass && nvis) aprox = 1;
        }
        qsort(vis, nvis, sizeof(int), cmp_pont);
    } else {
        int c = chips[chip_sel];
        /* 3.1: o Início não repete a lista inteira (só Recentes + Favoritos, que têm listas próprias) */
        for (int i = 0; i < napps; i++) if (c == C_TODOS || (c == C_FAV && apps[i].fav) || apps[i].cat == c) vis[nvis++] = i;
    }
}
/* ---------- aba inicial (menu_aba, docs/36 §3.5 e §5.2) ---------- */
static const char *aba_de_chip(int i) {
    static char b[48]; int c = i >= 0 && i < nchips ? chips[i] : C_INICIO;
    if (c == C_INICIO) return aba_recentes ? "recentes" : "inicio";
    if (c == C_FAV) return "favoritos";
    if (c == C_TODOS) return "todos";
    snprintf(b, sizeof b, "cat:%s", CATS[c]); return b;
}
/* nome para mostrar (traduzido) de um valor de menu_aba */
static const char *aba_nome(const char *v) {
    if (!strcmp(v, "favoritos")) return _("Favoritos");
    if (!strcmp(v, "recentes")) return _("Recentes");
    if (!strcmp(v, "todos")) return _("Todos");
    if (!strcmp(v, "busca")) return _("Busca");
    if (!strcmp(v, "ultima")) return _("A última aberta");
    if (!strncmp(v, "cat:", 4)) return _(v + 4);
    return _("Início");
}
/* aplica um valor (sem gravar): escolhe o chip; devolve 1 se pede a busca com o teclado */
static int aba_aplica(const char *v) {
    aba_recentes = 0; chip_sel = 0;
    if (!strcmp(v, "recentes")) { aba_recentes = 1; return 0; }
    if (!strcmp(v, "busca")) return 1;
    int alvo = !strcmp(v, "favoritos") ? C_FAV : !strcmp(v, "todos") ? C_TODOS : C_INICIO;
    if (!strncmp(v, "cat:", 4)) for (int c = C_INTERNET; c < NCATS; c++) if (!strcmp(v + 4, CATS[c])) alvo = c;
    for (int i = 0; i < nchips; i++) if (chips[i] == alvo) chip_sel = i;   /* categoria sem apps agora: fica no Início */
    return 0;
}
/* ao abrir: lê menu_aba (por interface) e aplica; "ultima" usa menu_aba_ultima */
static int aba_inicial(void) {
    snprintf(aba_conf, sizeof aba_conf, "%s", conf_le_itf("menu_aba", "inicio"));
    snprintf(aba_ult_lida, sizeof aba_ult_lida, "%s", conf_le_itf("menu_aba_ultima", "inicio"));
    return aba_aplica(!strcmp(aba_conf, "ultima") ? aba_ult_lida : aba_conf);
}
static void aba_grava(const char *k, const char *v) { char kk[64]; snprintf(kk, sizeof kk, "%s@%s", k, est_interface()); conf_grava(kk, v); }
/* ao sair: com "ultima", guarda a aba atual (só se mudou: nada de escrever no SD à toa) */
static void aba_guarda_ultima(void) {
    if (strcmp(aba_conf, "ultima")) return;
    const char *v = foco_busca || busca[0] ? "busca" : aba_de_chip(chip_sel);
    if (strcmp(v, aba_ult_lida)) aba_grava("menu_aba_ultima", v);
}
/* opções da folha "Abrir sempre em…": Início, Favoritos, Recentes, Todos, Busca, as categorias com apps e "a última" */
static void aba_opcoes(void) {
    const char *fixos[] = {"inicio", "favoritos", "recentes", "todos", "busca"}; nabas_op = 0;
    for (int i = 0; i < 5; i++) snprintf(aba_op[nabas_op++], 48, "%s", fixos[i]);
    for (int c = C_INTERNET; c < NCATS; c++) if (ncat[c]) snprintf(aba_op[nabas_op++], 48, "cat:%s", CATS[c]);
    snprintf(aba_op[nabas_op++], 48, "ultima");
}
/* ---------- dock (dock@<interface> → dock → /usr/share/estacao/tela-inicial) ---------- */
/* F3 (24/12): leitura e gravação comuns do estacao.h (est_dock_le / est_dock_alterna), as mesmas das cascas */
static void dock_le(char *out, size_t n) { setenv("EST_TELA_INICIAL", DOCK_PADRAO, 1); est_dock_le(out, n); }
static int dock_tem(const char *base) { char l[700], k[80]; dock_le(l + 1, sizeof l - 2); l[0] = ','; strcat(l, ","); snprintf(k, sizeof k, ",%s,", base); return strstr(l, k) != NULL; }
static void dock_alterna(App *a) {
    setenv("EST_TELA_INICIAL", DOCK_PADRAO, 1); int entrou = est_dock_alterna(a->base);
    if (!ABRE_LOG) est_executa("killall -q -HUP lancador brisa-classica");   /* a Sob Medida vê a troca pelo inotify do estacao.conf */
    char m[160]; snprintf(m, sizeof m, entrou ? _("%s foi fixado no dock") : _("%s saiu do dock"), a->nome); aviso(m);
}
/* id do pacote da Loja que trouxe o atalho (procura "usr/share/applications/<base>.desktop" nos .lista); 0 = app da imagem */
static int loja_id(const char *base, char *id, size_t n) {
    DIR *dd = opendir(LOJA_INST); struct dirent *e; char alvo[120], p[600], l[400]; id[0] = 0;
    if (!dd) return 0;
    snprintf(alvo, sizeof alvo, "usr/share/applications/%s.desktop", base);
    while (!id[0] && (e = readdir(dd))) {
        size_t k = strlen(e->d_name); if (k < 7 || strcmp(e->d_name + k - 6, ".lista")) continue;
        snprintf(p, sizeof p, "%s/%s", LOJA_INST, e->d_name); FILE *f = fopen(p, "r");
        while (f && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; const char *q = l[0] == '/' ? l + 1 : l;
            if (!strcmp(q, alvo)) { snprintf(id, n, "%.*s", (int)(k - 6), e->d_name); break; } }
        if (f) fclose(f);
    }
    closedir(dd); return id[0] != 0;
}
static void recarrega(void) {
    est_marca_limpa(&mc); est_dois_toques_rele();   /* SIGHUP: a lista e a opção "dois toques" podem ter mudado */
    solta_apps(); le_apps(); le_recentes();
    filtra();
}
static void alterna_favorito(App *a) {
    /* trava de 0,6 s por app: toque duplo do touch (ou toque + segurar) não desfaz na hora */
    static App *ult; static double t_ult;
    if (a == ult && agora() - t_ult < 0.6) return;
    ult = a; t_ult = agora();
    char novo[1024] = "", velho[1024]; a->fav = !a->fav;
    /* favoritos de apps que não estão instalados agora ficam guardados (voltam se o app for reinstalado) */
    snprintf(velho, sizeof velho, "%s", conf_le("favoritos", ""));
    for (char *s = NULL, *t = strtok_r(velho, ",", &s); t; t = strtok_r(NULL, ",", &s)) {
        int existe = 0; for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, t)) existe = 1;
        if (!existe) { if (novo[0]) strcat(novo, ","); strncat(novo, t, sizeof novo - strlen(novo) - 2); }
    }
    for (int i = 0; i < napps; i++) if (apps[i].fav) { if (novo[0]) strcat(novo, ","); strncat(novo, apps[i].base, sizeof novo - strlen(novo) - 2); }
    conf_grava("favoritos", novo);
    char m[160]; snprintf(m, sizeof m, a->fav ? _("%s entrou nos favoritos") : _("%s saiu dos favoritos"), a->nome); aviso(m);
    filtra();
}

/* ---------- desenho ---------- */
static int colunas(double lw) { int c = (int)((lw + GAP) / (TILE_MIN + GAP)); return c < 1 ? 1 : c; }
static void desenha_tile(int i, char sec, double x, double y, double tw, const char *letra) {
    App *a = &apps[i]; int t = ntile < MAXT ? ntile++ : MAXT - 1;
    tile_app[t] = i; tile_sec[t] = sec;
    if (y + TILE_H < zc0 || y > zc1) return;
    if (est_marcado(&mc, i)) {   /* marcado pelo 1º toque: realce; o 2º toque no mesmo app abre */
        hex(T.destaque, 0.14); ret(x + 2, y + 2, tw - 4, TILE_H - 4, 12); cairo_fill(cr);
        hex(T.destaque, 1); cairo_set_line_width(cr, 2.5); ret(x + 3.25, y + 3.25, tw - 6.5, TILE_H - 6.5, 11); cairo_stroke(cr);
    }
    cairo_surface_t *s = ico_de(a); double ix = x + (tw - ICO) / 2, iy = y + 8;
    if (s) {
        cairo_save(cr); ret(ix, iy, ICO, ICO, ICO * 0.24); cairo_clip(cr);
        cairo_set_source_surface(cr, s, ix, iy); cairo_paint(cr); cairo_restore(cr);
    } else {   /* sem ícone nenhum: caixa da categoria com a inicial */
        const char *g, *c; est_categoria(CATS[a->cat], &g, &c); hex(c, 1); ret(ix, iy, ICO, ICO, ICO * 0.24); cairo_fill(cr);
        char ini[8]; int k = 1; while (a->nome[k] && (a->nome[k] & 0xC0) == 0x80) k++;
        snprintf(ini, sizeof ini, "%.*s", k, a->nome); hex("#ffffff", 1); texto(ini, ix + ICO / 2, iy + ICO / 2 + 8, 22, 1, 0, 1);
    }
    hex(T.texto, 1); nome_app(a->nome, x + tw / 2, y + ICO + 26, tw - 8);
    zona_c(x, y, tw, TILE_H, Z_TILE + t);
    /* 3.1: ★ só nos favoritos, pequena e sem zona (segurar o app = Favoritar/Desfavoritar); na lista de favoritos, nada */
    if (a->fav && sec != 'f' && chips[chip_sel] != C_FAV) estrela(x + tw - 13, y + 13, 6, 1);
    if (letra) { hex(T.destaque, 1); texto(letra, x + 8, y + 20, 13, 1, 0, 0); }   /* letra-índice do "Todos" */
}
/* grade de n apps (índices em v) a partir de y; devolve o y do fim */
static double grade(const int *v, int n, char sec, double y, double m, double lw) {
    int cols = colunas(lw); double tw = (lw - GAP * (cols - 1)) / cols;
    char ant = 0, le[4];
    for (int k = 0; k < n; k++) {
        const char *L = NULL;
        if (sec == 't') {   /* 1º app de cada letra (nome dobrado: sem acento) ganha a letra no canto */
            char c0 = apps[v[k]].dnome[0]; if (c0 >= 'a' && c0 <= 'z') c0 -= 32; else if (!(c0 >= 'A' && c0 <= 'Z')) c0 = '#';
            if (c0 != ant) { le[0] = c0; le[1] = 0; L = le; ant = c0; }
        }
        desenha_tile(v[k], sec, m + (k % cols) * (tw + GAP), y + (k / cols) * (TILE_H + GAP), tw, L);
    }
    return y + ((n + cols - 1) / cols) * (TILE_H + GAP);
}
static void secao(const char *tit, double y, double x, double w) { hex(T.texto, 1); texto(tit, x + 2, y + 21, 15, 1, w, 0); }
static const char *chip_nome(int i) { return chips[i] == C_INICIO ? N_("Início") : CATS[chips[i]]; }
static double chip_larg(int i) { return (i == chip_sel ? 12 + 22 + 7 : 16) + larg(_(chip_nome(i)), 13.5, 1) + (i == chip_sel ? 14 : 16); }
static void desenha_chips(double y) {
    zona(0, y, W, 44, Z_CHIPS);
    double tot = 12; for (int i = 0; i < nchips; i++) tot += chip_larg(i) + 8;
    rol_chips_max = (int)(tot + 4 - W); if (rol_chips_max < 0) rol_chips_max = 0;
    if (rol_chips > rol_chips_max) rol_chips = rol_chips_max;
    if (rol_chips < 0) rol_chips = 0;
    double x = 12 - rol_chips;
    for (int i = 0; i < nchips; i++) {
        double w = chip_larg(i); int sel = i == chip_sel;
        if (x + w > 0 && x < W) {
            if (sel) { hex(T.destaque, 1); ret(x, y, w, 44, 22); cairo_fill(cr); }
            else { hex(T.cartao, 1); ret(x, y, w, 44, 22); cairo_fill(cr); hex(T.texto2, 0.25); cairo_set_line_width(cr, 1); ret(x + 0.5, y + 0.5, w - 1, 43, 21.5); cairo_stroke(cr); }
            if (sel) {   /* 3.1: ícone só no chip selecionado (cabem mais chips, menos coisas competindo) */
                if (chips[i] == C_INICIO) est_glifo(cr, "casa", x + 23, y + 22, 18, "#ffffff", 1);
                else est_icone_categoria(cr, CATS[chips[i]], x + 23, y + 22, 22, 1);
            }
            hex(sel ? "#ffffff" : T.texto, 1); texto(_(chip_nome(i)), x + (sel ? 41 : 16), y + 27, 13.5, 1, 0, 0);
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
static void botao_cab(double x, const char *glifo, int z) {
    hex("#ffffff", 0.12); ret(x, 8, BTN, 44, 12); cairo_fill(cr);
    est_glifo(cr, glifo, x + BTN / 2.0, 30, 22, "#ffffff", 1); zona(x, 8, BTN, 44, z);
}
/* 3.1: busca larga + ⏻ + ⋯ (Loja e Configurações foram para o ⋯) */
static void desenha_cabecalho(void) {
    hex(T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    double bx_mais = W - 12 - BTN, bx_en = bx_mais - 8 - BTN;
    botao_cab(bx_en, "energia", Z_ENERGIA); botao_cab(bx_mais, "pontos", Z_MAIS);
    double fx = 12, fy = 8, fw = bx_en - 10 - fx, fh = 44;
    hex(T.cartao, 1); ret(fx, fy, fw, fh, fh / 2); cairo_fill(cr);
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
}
static void vazio(double y, const char *glifo, const char *t1, const char *t2) {
    double cx = W / 2.0, cy = y + 62;
    if (H - y < 170) {   /* pouco espaço (teclado aberto): só o texto */
        hex(T.texto2, 1); texto(t1, cx, y + 14, 13, 0, W - 40, 1); return;
    }
    hex(T.texto2, 0.18); cairo_arc(cr, cx, cy, 34, 0, 2 * M_PI); cairo_fill(cr);
    est_glifo(cr, glifo, cx, cy, 30, T.texto2, 0.9);
    hex(T.texto, 1); texto(t1, cx, cy + 60, 14, 1, W - 40, 1);
    if (t2) { hex(T.texto2, 1); texto(t2, cx, cy + 82, 12, 0, W - 40, 1); }
}
static void desenha_lista(void) {
    int com_chips = !busca[0] && !foco_busca;
    double y0 = TOPO + (com_chips ? CHIPS_H : 6), m = 12, lw = W - 2 * m;
    zona(0, y0, W, H - y0, Z_LISTA); zc0 = y0; zc1 = H; ntile = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y0, W, H - y0); cairo_clip(cr);
    double y = y0 + 8 - rolagem; char t[160]; int c = chips[chip_sel];
    if (busca[0]) {
        if (nvis) snprintf(t, sizeof t, aprox ? _n("%d resultado aproximado", "%d resultados aproximados", nvis) : _n("%d resultado", "%d resultados", nvis), nvis);
        else snprintf(t, sizeof t, "%s", _("Nenhum app encontrado"));
        secao(t, y, m, lw); y += SEC_H;
        if (nvis) y = grade(vis, nvis, 'b', y, m, lw);
        else { vazio(y, "pontos", _("Tente outra palavra (nome, função ou categoria)."), NULL); y += 170; }
    } else if (c == C_INICIO) {   /* 3.1: só Recentes + Favoritos ("Todos" é chip próprio) */
        if (nrecv) {
            int cols = colunas(lw), n = aba_recentes || nrecv < cols ? nrecv : cols;
            secao(_("Recentes"), y, m, lw); y += SEC_H; y = grade(recv_, n, 'r', y, m, lw) + 6;
        }
        if (nfav) { secao(_("Favoritos"), y, m, lw); y += SEC_H; y = grade(favv, nfav, 'f', y, m, lw) + 6; }
        if (!nrecv && !nfav) {
            vazio(y, "estrela", _("Nenhum favorito ainda."), _("Segure o dedo num app para favoritar.")); y += 190;
            double bw = larg(_("Ver todos os apps"), 14, 1) + 48; if (bw > W - 40) bw = W - 40;
            if (y + 56 <= H) { hex(T.destaque, 1); ret((W - bw) / 2, y, bw, 48, 24); cairo_fill(cr);
                hex("#ffffff", 1); texto(_("Ver todos os apps"), W / 2.0, y + 29, 14, 1, bw - 24, 1); zona_c((W - bw) / 2, y, bw, 48, Z_VER_TODOS); }
            y += 60;
        }
    } else if (c == C_TODOS) {
        snprintf(t, sizeof t, _("Todos os apps · %d"), nvis); secao(t, y, m, lw); y += SEC_H;
        y = grade(vis, nvis, 't', y, m, lw);
    } else if (nvis) y = grade(vis, nvis, 'c', y, m, lw);
    else if (c == C_FAV) { vazio(y, "estrela", _("Nenhum favorito ainda."), _("Segure o dedo num app para favoritar.")); y += 190; }
    else { vazio(y, "grade", _("Nada nesta categoria."), NULL); y += 170; }
    cairo_restore(cr);
    rol_max = (int)(y + rolagem + 12 - H); if (rol_max < 0) rol_max = 0;
    if (com_chips) desenha_chips(TOPO + 8);
}
static void foca_busca(int sim);
/* ---------- folhas (3.1): ⋯, segurar um app e "Abrir sempre em…" — cartão no meio, o resto esmaecido, toque fora fecha ---------- */
static void fl_linha(double x, double y, double w, const char *glifo, const char *txt, const char *cor, int z) {
    hex(T.texto2, 0.14); cairo_rectangle(cr, x + 16, y, w - 32, 1); cairo_fill(cr);
    if (glifo) est_glifo(cr, glifo, x + 36, y + FL_LIN / 2.0, 22, cor ? cor : T.destaque, 1);
    hex(cor ? cor : T.texto, 1); texto(txt, x + (glifo ? 64 : 20), y + FL_LIN / 2.0 + 5.5, 15, 0, w - (glifo ? 84 : 40), 0);
    zona(x, y, w, FL_LIN, z);
}
static void fl_cartao(double *x, double *y, double w, double h) {
    hex("#000000", 0.38); cairo_rectangle(cr, 0, 0, W, H); cairo_fill(cr);
    *x = (W - w) / 2; *y = (H - h) / 2; if (*y < 8) *y = 8;
    hex("#000000", 0.22); ret(*x + 1, *y + 4, w, h, 18); cairo_fill(cr);
    hex(T.cartao, 1); ret(*x, *y, w, h, 18); cairo_fill(cr);
    zona(*x, *y, w, h, Z_F_CARTAO);   /* toque no cartão fora das linhas não fecha */
}
static void desenha_folha(void) {
    zonas_limpa(); zona(0, 0, W, H, Z_FORA);
    double x, y, w = W - 32 < 380 ? W - 32 : 380;
    if (folha == F_MAIS) {
        fl_cartao(&x, &y, w, 52 + 4 * FL_LIN + 8);
        hex(T.texto, 1); texto(_("Menu"), x + 20, y + 33, 16, 1, w - 40, 0); y += 52;
        fl_linha(x, y, w, "sacola", _("Loja"), NULL, Z_LOJA); y += FL_LIN;
        fl_linha(x, y, w, "engrenagem", _("Configurações"), NULL, Z_CONF); y += FL_LIN;
        char t[120]; snprintf(t, sizeof t, _("Abrir sempre em… (%s)"), aba_nome(aba_conf));
        fl_linha(x, y, w, "casa", t, NULL, Z_F_ABA); y += FL_LIN;
        fl_linha(x, y, w, "grade", _("Opções do menu"), NULL, Z_F_OPCOES);
    } else if (folha == F_APP && folha_app >= 0 && folha_app < napps) {
        App *a = &apps[folha_app]; int nl = 2 + (folha_loja[0] ? 2 : 0);
        fl_cartao(&x, &y, w, 64 + nl * FL_LIN + 8);
        cairo_surface_t *s = ico_de(a);
        if (s) { cairo_save(cr); cairo_translate(cr, x + 16, y + 12); cairo_scale(cr, 40.0 / ICO, 40.0 / ICO); ret(0, 0, ICO, ICO, ICO * 0.24); cairo_clip(cr);
                 cairo_set_source_surface(cr, s, 0, 0); cairo_paint(cr); cairo_restore(cr); }
        hex(T.texto, 1); texto(a->nome, x + 68, y + 38, 16, 1, w - 88, 0); y += 64;
        fl_linha(x, y, w, "estrela", a->fav ? _("Desfavoritar") : _("Favoritar"), NULL, Z_F_FAV); y += FL_LIN;
        fl_linha(x, y, w, "casa", folha_no_dock ? _("Remover do dock") : _("Fixar no dock"), NULL, Z_F_DOCK); y += FL_LIN;
        if (folha_loja[0]) {
            fl_linha(x, y, w, "sacola", _("Ver na Loja"), NULL, Z_F_LOJA_APP); y += FL_LIN;
            fl_linha(x, y, w, NULL, folha_desinst ? _("Toque de novo para desinstalar") : _("Desinstalar"), T.perigo, Z_F_DESINST);
        }
    } else if (folha == F_ABA) {
        aba_opcoes();
        double ww = W - 32 < 600 ? W - 32 : 600; int cols = ww >= 540 ? 3 : 2;
        int lin = (nabas_op + cols - 1) / cols; double bh = 52;
        while (bh > 40 && 60 + lin * (bh + 6) + 10 > H - 16) bh -= 2;   /* ≥ 40 px (alvo base 36 + folga) */
        fl_cartao(&x, &y, ww, 60 + lin * (bh + 6) + 10);
        hex(T.texto, 1); texto(_("Abrir o menu sempre em…"), x + 20, y + 34, 16, 1, ww - 40, 0);
        double bw = (ww - 32 - (cols - 1) * 6) / cols;
        for (int i = 0; i < nabas_op; i++) {
            double bx = x + 16 + (i % cols) * (bw + 6), by = y + 56 + (i / cols) * (bh + 6); int sel = !strcmp(aba_op[i], aba_conf);
            if (sel) { hex(T.destaque, 1); ret(bx, by, bw, bh, 14); cairo_fill(cr); }
            else { hex(T.texto2, 0.10); ret(bx, by, bw, bh, 14); cairo_fill(cr); }
            hex(sel ? "#ffffff" : T.texto, 1); texto(aba_nome(aba_op[i]), bx + bw / 2, by + bh / 2 + 5, 13.5, sel, bw - 16, 1);
            zona(bx, by, bw, bh, Z_ABA_OP + i);
        }
    } else folha = F_NADA;
}
static void folha_abre_app(int i) {
    if (foco_busca) foca_busca(0);
    folha = F_APP; folha_app = i; folha_desinst = 0; est_marca_limpa(&mc);
    folha_no_dock = dock_tem(apps[i].base); loja_id(apps[i].base, folha_loja, sizeof folha_loja);
}
static void publica(void) {
    if (!tu_estado_abre("MENU_ESTADO")) return;
    FILE *f = tu_est_f;
    { int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch); fprintf(f, "origem=%d %d\n", ox, oy); }
    int ic = 0; for (int i = 0; i < napps; i++) if (apps[i].ico) ic++;
    fprintf(f, "tela=menu\nW=%d\nH=%d\nchip=%s\nbusca=%s\nfoco_busca=%d\nteclado=%d\napps=%d\nvisiveis=%d\naprox=%d\nrecentes=%d\nfavoritos=%d\n",
            W, H, chip_nome(chip_sel), busca, foco_busca, teclado_vis, napps, nvis, aprox, nrecv, nfav);
    fprintf(f, "rol=%d\nrol_max=%d\nrol_chips=%d\nrol_chips_max=%d\nicones=%d\nconteudo=%.0f\nmsg=%s\n", rolagem, rol_max, rol_chips, rol_chips_max, ic, zc0, msg_ate > agora() ? msg : "");
    fprintf(f, "dois_toques=%d\nmarcado=%s\n", est_dois_toques(), mc.item >= 0 && mc.item < napps ? apps[mc.item].base : "");
    { char dk[700]; dock_le(dk, sizeof dk);
      fprintf(f, "versao=3.1\ninterface=%s\naba=%s\naba_conf=%s\nfolha=%s\nfolha_app=%s\nfolha_loja=%s\nfolha_dock=%d\ndesinst=%d\ndock=%s\nchip_n=%d\n",
              est_interface(), foco_busca || busca[0] ? "busca" : aba_de_chip(chip_sel), aba_conf,
              folha == F_MAIS ? "mais" : folha == F_APP ? "app" : folha == F_ABA ? "aba" : "",
              folha == F_APP && folha_app >= 0 && folha_app < napps ? apps[folha_app].base : "", folha_loja, folha_no_dock, folha_desinst, dk, chip_sel); }
    if (folha == F_ABA) for (int i = 0; i < nabas_op; i++) fprintf(f, "abaop %d %s\n", Z_ABA_OP + i, aba_op[i]);
    for (int t = 0; t < ntile; t++) fprintf(f, "item %d %s %c %d %s\n", Z_TILE + t, apps[tile_app[t]].base, tile_sec[t], apps[tile_app[t]].fav, apps[tile_app[t]].nome);
    for (int i = 0; i < nchips; i++) fprintf(f, "chip %d %d %s\n", Z_CHIP + i, chips[i] == C_INICIO ? napps : ncat[chips[i]], chip_nome(i));
    tu_estado_fecha();
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere()) { recarrega(); if (d) est_janela_app(d, win, _("Aplicativos"), "menu-iniciar"); }
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    if (rolagem > rol_max) rolagem = rol_max;
    if (rolagem < 0) rolagem = 0;
    desenha_lista();
    if (rolagem > rol_max) { rolagem = rol_max; zonas_limpa(); est_fundo(cr, W, H); desenha_lista(); }   /* a lista encolheu */
    desenha_cabecalho();
    if (d) est_mt_desenha(cr, W, H);
    if (folha) desenha_folha();
    if (msg_ate > agora()) {   /* aviso flutuante embaixo (só informa; não pega toque) */
        double aw = larg(msg, 13, 0) + 40; if (aw > W - 24) aw = W - 24;
        double ax = (W - aw) / 2, ay = H - 48;
        hex("#000000", 0.25); ret(ax + 1, ay + 3, aw, 38, 19); cairo_fill(cr);
        hex(T.escuro ? "#31475e" : "#1f3b57", 0.96); ret(ax, ay, aw, 38, 19); cairo_fill(cr);
        hex("#ffffff", 1); texto(msg, W / 2.0, ay + 24, 13, 0, aw - 30, 1);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    publica();
}

/* ---------- ações ---------- */
/* roda um comando sem esperar; os sinais que o laço bloqueia voltam ao normal no filho (o app não herda a máscara) */
static void roda(const char *cmd) {
    sigprocmask(SIG_SETMASK, &mask_orig, NULL); est_executa(cmd); sigprocmask(SIG_BLOCK, &mask_bloq, NULL);
}
static void abre(const char *cmd) {
    if (ABRE_LOG) { FILE *f = fopen(ABRE_LOG, "a"); if (f) { fprintf(f, "%s\n", cmd); fclose(f); } }
    else roda(cmd);
    sair = 1;
}
static void abre_app(int i) { grava_recente(apps[i].base); abre(apps[i].cmd); }
/* 25/12: com a trava /tmp/tablet-teste.lock presa (teste automático), Desinstalar não roda de verdade: só anota */
static int teste_trava_presa(void) {
    int fd = open("/tmp/tablet-teste.lock", O_RDONLY | O_CLOEXEC), preso = 0;
    if (fd >= 0) { preso = flock(fd, LOCK_SH | LOCK_NB) < 0; close(fd); }
    if (preso) { FILE *f = fopen("/tmp/desinstalar-teste.log", "a"); if (f) { fputs("lojactl remover recusado: teste em andamento\n", f); fclose(f); } }
    return preso;
}
/* comando que não fecha o menu (Desinstalar): no teste só anota */
static void roda_fica(const char *cmd) {
    if (ABRE_LOG) { FILE *f = fopen(ABRE_LOG, "a"); if (f) { fprintf(f, "%s\n", cmd); fclose(f); } }
    else roda(cmd);
}
static void teclado(int sim) {
    if (sim == teclado_vis) return;
    teclado_vis = sim;
    if (d) { if (sim) est_foca(d, win); roda(sim ? "teclado mostrar" : "teclado esconder"); }
}
static void foca_busca(int sim) { foco_busca = sim; if (!sim) { est_mt.tudo = 0; est_mt.aberto = 0; } teclado(sim); }
static void toque_folha(int z) {
    char c[200]; App *a = folha_app >= 0 && folha_app < napps ? &apps[folha_app] : NULL;
    if (z == Z_F_CARTAO) return;
    if (folha == F_ABA && z >= Z_ABA_OP && z < Z_ABA_OP + nabas_op) {
        snprintf(aba_conf, sizeof aba_conf, "%s", aba_op[z - Z_ABA_OP]); aba_grava("menu_aba", aba_conf);
        snprintf(c, sizeof c, _("O menu vai abrir em: %s"), aba_nome(aba_conf)); aviso(c); folha = F_NADA; return;
    }
    switch (z) {
    case Z_LOJA: folha = F_NADA; abre("loja"); return;
    case Z_CONF: folha = F_NADA; abre("configuracoes"); return;
    case Z_F_OPCOES: folha = F_NADA; abre("configuracoes tela-inicial#menu"); return;
    case Z_F_ABA: folha = F_ABA; return;
    case Z_F_FAV: if (a) alterna_favorito(a); folha = F_NADA; return;
    case Z_F_DOCK: if (a) dock_alterna(a); folha = F_NADA; return;
    case Z_F_LOJA_APP: if (folha_loja[0]) { snprintf(c, sizeof c, "loja --app %s", folha_loja); folha = F_NADA; abre(c); } return;
    case Z_F_DESINST:
        if (!folha_loja[0] || !a) return;
        if (!folha_desinst) { folha_desinst = 1; return; }   /* 1º toque arma, 2º confirma */
        snprintf(c, sizeof c, "lojactl remover %s", folha_loja); if (!teste_trava_presa()) roda_fica(c);   /* o lojactl manda SIGHUP: a lista se refaz */
        snprintf(c, sizeof c, _("Desinstalando %s…"), a->nome); aviso(c); folha = F_NADA; return;
    default: folha = F_NADA;   /* toque fora do cartão */
    }
}
static void toque(int z) {
    if (folha) { toque_folha(z); return; }
    if (est_mt.aberto) { est_mt_toque(z, d, win, busca, sizeof busca); rolagem = 0; filtra(); return; }
    if (!(z >= Z_TILE && z < Z_TILE + ntile)) est_marca_limpa(&mc);
    if (z >= Z_CHIP && z < Z_CHIP + nchips) { chip_sel = z - Z_CHIP; aba_recentes = 0; rolagem = 0; filtra(); return; }
    if (z >= Z_TILE && z < Z_TILE + ntile) {   /* dois toques (23/12): o 1º marca, o 2º no mesmo app abre */
        if (est_toque_abre(&mc, tile_app[z - Z_TILE])) abre_app(tile_app[z - Z_TILE]);
        return;
    }
    switch (z) {
    case Z_BUSCA: if (!foco_busca) foca_busca(1); break;
    case Z_LIMPA: busca[0] = 0; est_mt.tudo = 0; rolagem = 0; filtra(); break;
    case Z_ENERGIA: abre("menu-energia"); break;
    case Z_MAIS: if (foco_busca) foca_busca(0); folha = F_MAIS; break;
    case Z_VER_TODOS: for (int i = 0; i < nchips; i++) if (chips[i] == C_TODOS) chip_sel = i; rolagem = 0; filtra(); break;
    default: if (foco_busca) foca_busca(0);   /* toque fora do campo: fecha o teclado (a busca continua) */
    }
}
static void tecla_busca(XKeyEvent *k) {
    char b[16]; KeySym ks; XLookupString(k, b, sizeof b, &ks, NULL);
    size_t l = strlen(busca);
    if (est_tecla_colar(k)) est_mt_cola(d, win, busca, sizeof busca);
    else if (ks == XK_BackSpace) { if (!est_mt_substitui(busca)) { l = tu_ant(busca, (int)l); busca[l] = 0; } }
    else if (ks == XK_Return || ks == XK_KP_Enter) { if (busca[0] && nvis) { abre_app(vis[0]); return; } foca_busca(0); }   /* Enter abre o 1º */
    else if (ks == XK_Escape) foca_busca(0);
    else if (!(k->state & ControlMask)) {
        char u[8]; int nn = tu_utf8_de_keysym(ks, u);
        if (nn > 0) { if (est_mt_substitui(busca)) l = strlen(busca); if (l + nn < sizeof busca - 1) { memcpy(busca + l, u, nn); busca[l + nn] = 0; } }
    }
    rolagem = 0; filtra();
}
static void ao_sinal(int s) { if (s == SIGHUP) reler_apps = 1; else sair = 1; }
static int erro_x(Display *dp, XErrorEvent *e) { (void)dp; fprintf(stderr, "menu-iniciar: erro do X %d (pedido %d)\n", e->error_code, e->request_code); return 0; }
static void caminhos(void) {
    if (getenv("MENU_APPS") && *getenv("MENU_APPS")) snprintf(APPS_DIR, sizeof APPS_DIR, "%s", getenv("MENU_APPS"));
    if (getenv("MENU_ICONES") && *getenv("MENU_ICONES")) snprintf(ICONES, sizeof ICONES, "%s", getenv("MENU_ICONES"));
    if (getenv("MENU_RECENTES") && *getenv("MENU_RECENTES")) snprintf(REC_ARQ, sizeof REC_ARQ, "%s", getenv("MENU_RECENTES"));
    if (getenv("MENU_ABRE_LOG") && *getenv("MENU_ABRE_LOG")) ABRE_LOG = getenv("MENU_ABRE_LOG");
    if (getenv("MENU_LOJA_INST") && *getenv("MENU_LOJA_INST")) snprintf(LOJA_INST, sizeof LOJA_INST, "%s", getenv("MENU_LOJA_INST"));
    if (getenv("MENU_TELA_INICIAL") && *getenv("MENU_TELA_INICIAL")) snprintf(DOCK_PADRAO, sizeof DOCK_PADRAO, "%s", getenv("MENU_TELA_INICIAL"));
}

int main(void) {
    caminhos();
    if (getenv("MENU_PNG")) {   /* prévia sem X: MENU_PNG=saida.png [MENU_W/MENU_H] [MENU_CHIP=n] [MENU_BUSCA=texto] [MENU_FOCO=1] */
        W = getenv("MENU_W") ? atoi(getenv("MENU_W")) : 800; H = getenv("MENU_H") ? atoi(getenv("MENU_H")) : 414;   /* retrato: 480x734 */
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        tema_carrega(); idioma_inicia("menu-iniciar"); recarrega();
        if (aba_inicial()) foco_busca = teclado_vis = 1;
        if (getenv("MENU_CHIP")) { chip_sel = atoi(getenv("MENU_CHIP")); if (chip_sel >= nchips) chip_sel = 0; }
        { const char *fl = getenv("MENU_FOLHA");   /* mais | aba | app:<id> */
          if (fl && !strcmp(fl, "mais")) folha = F_MAIS; else if (fl && !strcmp(fl, "aba")) folha = F_ABA;
          else if (fl && !strncmp(fl, "app:", 4)) for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, fl + 4)) folha_abre_app(i); }
        if (getenv("MENU_BUSCA")) snprintf(busca, sizeof busca, "%s", getenv("MENU_BUSCA"));
        if (getenv("MENU_FOCO")) foco_busca = teclado_vis = 1;
        filtra(); desenha();
        if (getenv("MENU_ROL")) { rolagem = atoi(getenv("MENU_ROL")); desenha(); }
        cairo_surface_write_to_png(sup, getenv("MENU_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    tema_carrega(); idioma_inicia("menu-iniciar");   /* antes de qualquer desenho (lição de 08/12) */
    if (est_ja_aberto(d, "menu-iniciar")) return 0;   /* já aberto: traz para a frente */
    XSetErrorHandler(erro_x);
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal;   /* sem SA_RESTART */
    sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    sigemptyset(&mask_bloq); sigaddset(&mask_bloq, SIGTERM); sigaddset(&mask_bloq, SIGINT); sigaddset(&mask_bloq, SIGHUP);
    sigprocmask(SIG_BLOCK, &mask_bloq, &mask_orig);   /* só chegam dentro do pselect: nenhum sinal perdido entre o teste e a espera */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    recarrega();
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, WhitePixel(d, scr));
    est_janela_app(d, win, _("Aplicativos"), "menu-iniciar");   /* maximizada abaixo da barra de status */
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    if (aba_inicial()) foca_busca(1);   /* menu_aba=busca: campo focado e teclado */
    int px = 0, py = 0, rol0 = 0, arrastou = 0, alvo = -1, horiz = 0; XEvent e; EstGesto gst = {0};
    sigset_t espera; sigemptyset(&espera);
    while (!sair) {
        while (!XPending(d) && !sair) {
            if (reler_apps) { reler_apps = 0; recarrega(); if (alvo < 0) desenha(); continue; }
            fd_set fsd; FD_ZERO(&fsd); FD_SET(ConnectionNumber(d), &fsd);
            struct timespec ts, *pts = NULL;   /* em repouso: sem prazo (só o aviso tem prazo para sumir) */
            if (msg_ate > 0) {
                double falta = msg_ate - agora();
                if (falta <= 0) { msg_ate = 0; if (alvo < 0) desenha(); continue; }
                ts.tv_sec = (long)falta; ts.tv_nsec = (long)((falta - ts.tv_sec) * 1e9); pts = &ts;
            }
            pselect(ConnectionNumber(d) + 1, &fsd, NULL, NULL, pts, &espera);
        }
        if (sair) break;
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress) {
            KeySym ks0 = XLookupKeysym(&e.xkey, 0);
            if (folha) { if (ks0 == XK_Escape) folha = F_NADA; }
            else if (foco_busca) tecla_busca(&e.xkey);
            else if (ks0 == XK_Escape) break;
            else {   /* teclado físico: digitar já busca */
                char u[8], b[8]; KeySym k2; XLookupString(&e.xkey, b, sizeof b, &k2, NULL);
                if (tu_utf8_de_keysym(k2, u) > 0 || est_tecla_colar(&e.xkey)) { foca_busca(1); tecla_busca(&e.xkey); }
            }
            if (!sair) desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar o dedo (brisa-texto): favorito / seleção no campo */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (folha) { alvo = -2; continue; }
            if (z == Z_BUSCA && !est_mt.aberto) {
                if (!foco_busca) { foca_busca(1); desenha(); }
                est_mt_abre(e.xbutton.x, e.xbutton.y, 0); alvo = -2; desenha();
            } else if (z >= Z_TILE && z < Z_TILE + ntile) {   /* 3.1: segurar o app = folha com as opções dele */
                folha_abre_app(tile_app[z - Z_TILE]); alvo = -2; desenha();
            } else if (z >= Z_CHIP && z < Z_CHIP + nchips && !est_mt.aberto) {   /* segurar um chip = "abrir sempre aqui" */
                char m[160]; snprintf(aba_conf, sizeof aba_conf, "%s", aba_de_chip(z - Z_CHIP)); aba_grava("menu_aba", aba_conf);
                snprintf(m, sizeof m, _("O menu vai abrir em: %s"), aba_nome(aba_conf)); aviso(m); alvo = -2; desenha();
            }
        } else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {
            rolagem += e.xbutton.button == 4 ? -(TILE_H + GAP) : TILE_H + GAP; desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            if (est_mt_aperta(e.xbutton.x, e.xbutton.y)) { alvo = -2; continue; }
            px = e.xbutton.x; py = e.xbutton.y; arrastou = 0;
            est_gesto_aperta(&gst, &e.xbutton);   /* 23/12 (NO6): toque × rolagem */
            alvo = zona_em(px, py); if (alvo < 0) alvo = 0;
            horiz = alvo == Z_CHIPS || (alvo >= Z_CHIP && alvo < Z_CHIP + nchips);
            rol0 = horiz ? rol_chips : rolagem;
            if (alvo != Z_LISTA && alvo != Z_CHIPS) { est_realca(cr, sup, px, py); XFlush(d); }
        } else if (e.type == MotionNotify && alvo >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            est_gesto_move(&gst, e.xmotion.x, e.xmotion.y);
            int dx = e.xmotion.x - px, dy = e.xmotion.y - py;
            int rola = alvo == Z_LISTA || alvo >= Z_TILE;
            if (horiz && (arrastou || abs(dx) > 12)) {
                arrastou = 1; rol_chips = rol0 - dx; if (rol_chips > rol_chips_max) rol_chips = rol_chips_max;
                if (rol_chips < 0) rol_chips = 0;
                desenha();
            } else if (rola && (arrastou || abs(dy) > 12)) { arrastou = 1; rolagem = rol0 - dy; desenha(); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            if (alvo == -2) { alvo = -1; desenha(); continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            /* 23/12 (NO6): ícone, estrela e chip ficam em listas roláveis: só com toque curto e parado */
            int gclique = est_gesto_clique(&gst, &e.xbutton);
            if (!arrastou && alvo >= 0) {
                if (est_mt.aberto) toque(z);
                else if (alvo >= Z_CHIP ? gclique : z == alvo) toque(alvo);
            }
            alvo = -1; arrastou = 0;
            if (!sair) desenha();
        }
    }
    aba_guarda_ultima();
    if (teclado_vis) roda("teclado esconder");
    solta_apps();
    cairo_destroy(cr); cairo_surface_destroy(sup);
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
