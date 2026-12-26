/*
 * 1.5 (25/12/2026, docs/36 §23): segurar um app do dock = pílula [◀] [Tirar da dock] [▶] (est_dock_menu_*; ▲/▼ no dock de
 *     lado); publica dock_menu= e as zonas 9400–9402.
 * 1.4 (24/12/2026, F3 do docs/36 §19): cortina do cortina.h, dock por interface (1 toque), barra configurável, grade=CxL.
 * brisa-classica — interface "Brisa Clássica" (22/12/2026, F1 do docs/34-interfaces.md).
 * É o lançador 2.2 da BETA 0.6 (tela inicial com cartões, barra de status fina, ⊞ do menu, ⌨ do teclado e a cortina
 * de atalhos), trazido para o estacao.h, os idiomas (idioma.h) e o tema atuais. A mais simples e econômica das quatro
 * interfaces: um processo só, sem relógio grande, sem dock de vidro e sem avisos da Loja.
 * Mudanças em relação à 0.6 (as lições de 07–20/12):
 *   - Wi-Fi pelo vigia-wifi (est_wifi): nada de "iw" no desenho (o MT7601 travado prendia a barra);
 *   - teclado aberto procurado no /proc (sem processo a cada 5 s) e barra redesenhada só quando muda (≤ 1 vez a 10 s);
 *   - textos traduzíveis (catálogo "classica") e nomes dos apps por Name[<idioma>];
 *   - SIGHUP da Loja vai só para o "lancador": aqui a pasta de atalhos e o estacao.conf são conferidos pelo mtime a
 *     cada 10 s (stat, sem processo);
 *   - "Todos os apps" (apps.desktop) abre o menu-classico, não o menu da Completa.
 * Janelas com os MESMOS nomes do lançador da Completa ("Lancador" = área de trabalho, "Barra" = barra DOCK), para os
 * testes das outras frentes reconhecerem a tela ociosa.
 *
 * 1.1 (23/12, retorno do Alan no caderno IF): relógio grande no centro da tela e os atalhos dentro de uma DOCK (faixa
 * azul-marinho embaixo, no estilo da barra), com o tema clássico do estacao.h (o mesmo de todos os nossos apps quando a
 * interface é a Clássica). Sem lista da tela inicial (todos os apps), volta à grade de cartões. O relógio é redesenhado
 * só na área dele, uma vez por minuto (no ciclo de 10 s da barra). Fundo: /root/.fundo ou, sem ele, o padrão do pacote
 * Planos de fundo (loja), se instalado.
 *
 * 1.2 (23/12, retorno do Alan): tocar na hora abre o Relógio e na data o Calendário (na barra e no relógio grande; com só
 * um dos dois instalado, ele vale para tudo); a hora da barra e a grande viram juntas (o ciclo de 10 s cai nos segundos
 * :00/:10/…, sem acordar mais vezes); "Mostrar a hora na barra" (classica_hora_barra, padrão 1; Configurações → Tela).
 * --toque-relogio: chamado pelo IceWM da Retrô (ClockCommand) — data ou hora, conforme onde o dedo está no relógio.
 *
 * 1.3 (24/12): "Abrir com dois toques" (estacao.h, chave dois_toques, padrão ligada) nos atalhos da dock, da grade e da área de
 * trabalho da Retrô: o 1º toque realça e mostra "toque de novo para abrir", o 2º abre; a marca some no ciclo de 10 s (≥ 8 s
 * parada) ou com um toque fora; a opção é relida com o estacao.conf (mtime). Toque × rolagem (NO6, est_toque_eh_clique) em
 * tudo da área de trabalho. Teste: CLASSICA_ABRE_LOG=<arq> anota em vez de abrir; CLASSICA_APPS/CLASSICA_INICIO trocam a
 * pasta de atalhos e a lista da tela inicial (casca-toque-teste, do pacote lancador).
 *
 * Modo Retrô (--retro): só a área de trabalho, no espírito dos anos 90 (fundo verde-azulado, ícones com o nome
 * embaixo); a barra de tarefas e o menu Iniciar são do IceWM (brisa-retro-wm).
 *
 * Teste/prévia: CLASSICA_ESTADO=<arq> publica as zonas (menu, teclado, apps); CLASSICA_PNG=<arq> desenha a tela num
 * PNG sem X (CLASSICA_W/CLASSICA_H, CLASSICA_PAINEL=<arq> = cortina); RAIZ=<pasta> (compilação) lê os atalhos de uma cópia.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/XF86keysym.h>
#include <X11/Xutil.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#ifndef SEM_IMLIB
#include <Imlib2.h>
#endif
#include <ctype.h>
#include <dirent.h>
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
#include "cortina.h"
#ifndef SEM_IMLIB
#include "fundo-cache.h"
#endif

#ifndef RAIZ
#define RAIZ ""
#endif
static const char *apps_dir(void) { const char *e = getenv("CLASSICA_APPS"); return e && *e ? e : RAIZ "/usr/share/applications"; }
#define APPS_DIR apps_dir()
#define ICONES RAIZ "/usr/share/estacao/icones"
#define MAXAPPS 48
#define BARRA_L 20
#define ESC_B 1.45
#define BARRA ((int)(BARRA_L * ESC_B))
#define TECLA_X0 175
#define TECLA_X1 215
typedef struct { char nome[64], cmd[1024], base[64]; cairo_surface_t *ico; int x, y, w, h; } App;
static App apps[MAXAPPS]; static int napps;
static EstMarca mc = EST_MARCA_VAZIA; static time_t mc_t;   /* 1.3: atalho marcado pelo 1º toque (índice em apps[]) */
static EstGesto gest; static int aberturas;                 /* 1.3: gesto do toque; quantos apps a área de trabalho abriu */
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static cairo_surface_t *fundo; static volatile sig_atomic_t recarregar = 1;
static int retro;   /* --retro: só a área de trabalho (IceWM) */
static void sig_hup(int s) { (void)s; recarregar = 1; }
static volatile sig_atomic_t mostrar_volume;
static void sig_usr1(int s) { (void)s; mostrar_volume = 1; }
static volatile sig_atomic_t sair;
static void sig_term(int s) { (void)s; sair = 1; }
static void executa(const char *cmd) { est_executa(cmd); }
static int le_int(const char *p, int padrao) { FILE *f = fopen(p, "r"); int v = padrao; if (f) { if (fscanf(f, "%d", &v) != 1) v = padrao; fclose(f); } return v; }
static int tem_cmd(const char *c) { char p[96]; snprintf(p, sizeof p, "/usr/bin/%s", c); return access(p, X_OK) == 0; }
/* hora → Relógio, data → Calendário (1.2, 23/12: "é usabilidade do sistema", em todas as interfaces); com só um dos dois
   instalado, ele vale para os dois toques. Teste: /tmp/classica-seco = só anota (toque_relogio= no estado), sem abrir. */
static char toque_rel[16];
/* teste da sincronia (1.2): CLASSICA_HORA_LOG=<arq> anota "barra|relogio HH:MM segundos.ms" a cada desenho da hora */
static void log_hora(const char *quem, const struct tm *tm) {
    const char *a = getenv("CLASSICA_HORA_LOG"); if (!a || !*a) return;
    struct timeval tv; gettimeofday(&tv, NULL); FILE *f = fopen(a, "a"); if (!f) return;
    fprintf(f, "%s %02d:%02d %ld.%03ld\n", quem, tm->tm_hour, tm->tm_min, (long)tv.tv_sec, (long)tv.tv_usec / 1000); fclose(f);
}
static void publica_estado(void);
/* 1.3: abre um atalho (teste: CLASSICA_ABRE_LOG anota em vez de abrir) */
static void abre_cmd(const char *cmd) {
    const char *lg = getenv("CLASSICA_ABRE_LOG"); aberturas++;
    if (lg && *lg) { FILE *f = fopen(lg, "a"); if (f) { fprintf(f, "%s\n", cmd); fclose(f); } publica_estado(); }
    else executa(cmd);
}
static void abre_hora_data(int data) {
    int seco = access("/tmp/classica-seco", F_OK) == 0, rel = seco || tem_cmd("relogio"), cal = seco || tem_cmd("calendario");
    const char *c = data ? (cal ? "calendario" : rel ? "relogio" : NULL) : (rel ? "relogio" : cal ? "calendario" : NULL);
    if (!c) return;
    snprintf(toque_rel, sizeof toque_rel, "%s", c);
    if (seco) publica_estado(); else executa(c);
}

/* ---------------------------------------------------------------- fundo e apps */
/* papel de parede: o escolhido (/root/.fundo) ou o padrão do pacote Planos de fundo (23/12; o pacote é da loja) */
#define FUNDO_PADRAO "/usr/share/brisa-fundos/padrao.jpg"
static const char *origem_fundo(void) {
    const char *e = getenv("CLASSICA_FUNDO"); if (e && *e) return e;   /* prévias/testes */
    {   /* 24/12 (docs/36 §12.2): papel de parede próprio da interface (/root/.fundo@<itf>; vazio = sem imagem) */
        char p[64]; struct stat s; snprintf(p, sizeof p, "/root/.fundo@%s", est_interface());
        if (stat(p, &s) == 0) return s.st_size ? "/root/.fundo" : NULL;   /* o fc_fundo resolve o @itf */
    }
    if (access("/root/.fundo", R_OK) == 0) return "/root/.fundo";
    if (access(FUNDO_PADRAO, R_OK) == 0) return FUNDO_PADRAO;
    return NULL;
}
static void carrega_fundo(void) {
    if (fundo) { cairo_surface_destroy(fundo); fundo = NULL; }
#ifdef SEM_IMLIB
    fundo = cairo_image_surface_create_from_png(RAIZ "/root/fundo.png");
    if (cairo_surface_status(fundo) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(fundo); fundo = NULL; }
#else
    const char *o = origem_fundo();
    if (o) fundo = fc_fundo(o, W, H);   /* recorte guardado em cache (fundo-cache.h); retrato com a versão própria */
#endif
}
static char *chave(char *l, const char *k) {
    size_t n = strlen(k);
    if (!strncmp(l, k, n) && l[n] == '=') { char *v = l + n + 1; v[strcspn(v, "\r\n")] = 0; return v; }
    return NULL;
}
static cairo_surface_t *carrega_ico(const char *base) {
    char p[512]; snprintf(p, sizeof p, ICONES "/%s.png", base);
    cairo_surface_t *s = cairo_image_surface_create_from_png(p);
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s);
    s = cairo_image_surface_create_from_png(ICONES "/padrao.png");
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s); return NULL;
}
static char inicio_lista[24][64]; static int n_inicio = -1;
static char dock_lista[800];
/* 1.4 (F3): dock por interface (est_dock_le: dock@classica → dock → tela-inicial; CLASSICA_INICIO troca o arquivo) */
static void le_tela_inicial(void) {
    const char *ti = getenv("CLASSICA_INICIO"); if (ti && *ti) setenv("EST_TELA_INICIAL", ti, 1);
    est_dock_le(dock_lista, sizeof dock_lista); n_inicio = -1;
    const char *arq = getenv("EST_TELA_INICIAL");
    if (!dock_lista[0] && !conf_le_itf("dock", NULL) && access(arq && *arq ? arq : EST_DOCK_PADRAO_ARQ, R_OK) != 0) return;
    n_inicio = 0; char tmp[800]; snprintf(tmp, sizeof tmp, "%s", dock_lista);
    for (char *sv = NULL, *t = strtok_r(tmp, ",", &sv); t && n_inicio < 24; t = strtok_r(NULL, ",", &sv)) snprintf(inicio_lista[n_inicio++], 64, "%s", t);
}
static int pos_inicio(const char *base) { for (int i = 0; i < n_inicio; i++) if (!strcmp(inicio_lista[i], base)) return i; return -1; }
static int cmp_inicio(const void *a, const void *b) { return ((const App *)a)->x - ((const App *)b)->x; }
static int cmp_nome(const void *a, const void *b) { return strcasecmp(((const App *)a)->nome, ((const App *)b)->nome); }
static void le_apps(void) {
    DIR *dir = opendir(APPS_DIR); struct dirent *e; char p[600], l[2048];
    le_tela_inicial();
    if (!dir) return;
    char kn[16] = ""; if (strcmp(idioma_atual(), "pt")) snprintf(kn, sizeof kn, "Name[%s]", idioma_atual());
    while ((e = readdir(dir)) && napps < MAXAPPS) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext || ext[8]) continue;
        snprintf(p, sizeof p, "%s/%s", APPS_DIR, e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        App a; memset(&a, 0, sizeof a); char nome_tr[64] = ""; int esconder = 0, secao = 0; char *v;
        while (fgets(l, sizeof l, f)) {
            if (l[0] == '[') { secao = !strncmp(l, "[Desktop Entry]", 15); continue; }
            if (!secao) continue;
            if ((v = chave(l, "Name"))) snprintf(a.nome, sizeof a.nome, "%s", v);
            else if (kn[0] && (v = chave(l, kn))) snprintf(nome_tr, sizeof nome_tr, "%s", v);
            else if ((v = chave(l, "Exec"))) { snprintf(a.cmd, sizeof a.cmd, "%s", v); char *pc = strchr(a.cmd, '%'); if (pc) *pc = 0; }
            else if ((v = chave(l, "NoDisplay")) && !strcmp(v, "true")) esconder = 1;
        }
        fclose(f);
        if (nome_tr[0]) snprintf(a.nome, sizeof a.nome, "%s", nome_tr);
        snprintf(a.base, sizeof a.base, "%.*s", (int)(ext - e->d_name), e->d_name);
        if (n_inicio >= 0) { int k = pos_inicio(a.base); if (k < 0) continue; a.x = k; esconder = 0; }
        if (esconder || !a.nome[0] || !a.cmd[0]) continue;
        if (!strncmp(a.cmd, "menu-iniciar", 12)) snprintf(a.cmd, sizeof a.cmd, "menu-classico");   /* "Todos os apps" */
        a.ico = carrega_ico(a.base);
        apps[napps++] = a;
    }
    closedir(dir);
    qsort(apps, napps, sizeof(App), n_inicio >= 0 ? cmp_inicio : cmp_nome);
}
static int dock_x, dock_y, dock_w, dock_h; static EstDock dk; static int dock_nomes = 1;
static char dm_base[64]; static int dm_z = -1;   /* 1.5: pílula do dock aberta (app segurado) e a zona apertada nela */
static int dm_idx(void) { if (!dm_base[0]) return -1; for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, dm_base)) return i; return -1; }
/* 1.4 (F3): dock com a lista da tela inicial (posição, alinhamento e célula por interface; quebra em fileiras) */
static int com_dock(void) { return !retro && n_inicio >= 0 && napps > 0; }
/* relógio grande: área (para redesenhar só ela a cada minuto), no espaço livre que o dock deixa */
static int rel_x, rel_y, rel_w, rel_h;
static void area_relogio(void) {
    int tam = W > H ? 84 : 92; rel_w = W > H ? 460 : W - 20; rel_h = tam + 52;
    if (!dock_w || dk.pos == EST_DOCK_BAIXO) {
        rel_x = (W - rel_w) / 2; rel_y = W > H ? BARRA + (dock_y - BARRA - rel_h) / 2 - 6 : (int)(H * 0.18);
    } else {
        int fx = 0, fy = BARRA, fw = W, fh = H - BARRA;
        if (dk.pos == EST_DOCK_CIMA) { fy = dock_y + dock_h; fh = H - fy; }
        else if (dk.pos == EST_DOCK_ESQ) { fx = dock_x + dock_w; fw = W - fx; }
        else { fw = dock_x; }
        if (rel_w > fw - 16) rel_w = fw - 16;
        rel_x = fx + (fw - rel_w) / 2; rel_y = fy + (fh - rel_h) / 2 - 6;
    }
    if (rel_y < BARRA + 6) rel_y = BARRA + 6;
}
static void layout(void) {
    est_tela(W, H);
    if (retro) {   /* coluna de ícones a partir do canto de cima, como nos anos 90 (desce, depois vai para o lado) */
        int cw = 104, ch = 100, livre = H - 54 - 8, por_col = livre / ch; if (por_col < 1) por_col = 1;
        for (int i = 0; i < napps; i++) { apps[i].w = cw; apps[i].h = ch - 6; apps[i].x = 8 + (i / por_col) * cw; apps[i].y = 8 + (i % por_col) * ch; }
        return;
    }
    if (com_dock()) {
        EstGrade g; est_grade_layout(&g, W, H, BARRA);
        int pad = conf_le_itf("grade", NULL) ? (g.cw < g.ch ? g.cw : g.ch) : 116;
        est_dock_cfg(&dk, pad > 128 ? 128 : pad); dk.pad = dk.cel >= 80 ? 8 : 4; dk.esp = 0;   /* Clássica: células coladas, como antes */
        static int cel[MAXAPPS][4]; est_dock_layout(&dk, napps, W, H, BARRA, cel);
        dock_x = dk.x; dock_y = dk.y; dock_w = dk.w; dock_h = dk.h;
        for (int i = 0; i < napps; i++) { apps[i].x = cel[i][0]; apps[i].y = cel[i][1]; apps[i].w = cel[i][2]; apps[i].h = cel[i][3]; }
        const char *nm = conf_le_itf("grade_nomes", "auto"); dock_nomes = !strcmp(nm, "sempre") ? 1 : !strcmp(nm, "nunca") ? 0 : dk.cel >= 64;
        return;
    }
    dock_w = 0;
    int cols = n_inicio >= 0 ? (napps < 5 ? (napps > 0 ? napps : 1) : 5) : (W >= 700 ? 6 : 4), marg = 16, top = BARRA + 40;
    if (W < 600 && cols > 3) cols = 3;   /* retrato */
    int bw = (W - marg * (cols + 1)) / cols, bh = n_inicio >= 0 ? 140 : 118;
    if (bw > 170) bw = 170;
    int x0 = (W - cols * bw - (cols - 1) * marg) / 2;
    for (int i = 0; i < napps; i++) {
        apps[i].w = bw; apps[i].h = bh;
        apps[i].x = x0 + (i % cols) * (bw + marg); apps[i].y = top + (i / cols) * (bh + marg);
    }
}
static void recarrega_apps(void) {
    for (int i = 0; i < napps; i++) if (apps[i].ico) cairo_surface_destroy(apps[i].ico);
    napps = 0; le_apps(); layout();
}
/* mudou algo lá fora? (sem processo: stat da pasta de atalhos, do estacao.conf e do fundo) */
static time_t mt_apps, mt_conf, mt_fundo;
static int mudou_fora(void) {
    struct stat st; int m = 0;
    time_t a = stat(APPS_DIR, &st) == 0 ? st.st_mtime : 0, c = stat(est_conf_arq(), &st) == 0 ? st.st_mtime : 0,
           f = stat("/root/.fundo", &st) == 0 ? st.st_mtime : 0;
    if (mt_apps && (a != mt_apps || c != mt_conf || f != mt_fundo)) m = 1;
    mt_apps = a; mt_conf = c; mt_fundo = f; return m;
}

/* ---------------------------------------------------------------- desenho básico */
static void ret_arred(double x, double y, double w, double h, double r) { est_ret(cr, x, y, w, h, r); }
static void hex(const char *s, double a) { est_cor(cr, s, a); }
static void texto(const char *s, double x, double y, double tam, int negrito, int centro, double maxw) {
    cairo_select_font_face(cr, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    tam *= EST_FONTE; cairo_set_font_size(cr, tam);
    cairo_text_extents_t te; cairo_text_extents(cr, s, &te);
    while (maxw > 0 && te.x_advance > maxw && tam > 9) { tam -= 1; cairo_set_font_size(cr, tam); cairo_text_extents(cr, s, &te); }
    cairo_move_to(cr, centro ? x - te.x_advance / 2 : x, y); cairo_show_text(cr, s);
}

/* ---------------------------------------------------------------- estados (cache) */
static int wifi_sinal(void) {
    char e[24], s[16]; est_wifi("estado", e, sizeof e);
    if (strcmp(e, "conectado") || !est_wifi("sinal", s, sizeof s)) return -1;
    int dbm = atoi(s);
    if (dbm <= -100 || dbm >= 0) return -1;
    return dbm > -55 ? 4 : dbm > -65 ? 3 : dbm > -75 ? 2 : 1;
}
static int cpu_uso(void) {
    static unsigned long long ant_tot, ant_ocio; unsigned long long v[8] = {0}, tot = 0;
    FILE *f = fopen("/proc/stat", "r"); if (!f) return -1;
    int n = fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
    fclose(f); if (n < 4) return -1;
    for (int i = 0; i < 8; i++) tot += v[i];
    unsigned long long ocio = v[3] + v[4], dt = tot - ant_tot, di = ocio - ant_ocio;
    ant_tot = tot; ant_ocio = ocio;
    return dt ? (int)(100 * (dt - di) / dt) : 0;
}
static int pidof_teclado(void) {
    DIR *dp = opendir("/proc"); struct dirent *e; int achou = 0; char p[64], c[32];
    if (!dp) return 0;
    while (!achou && (e = readdir(dp))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(c, sizeof c, f) && (!strncmp(c, "svkbd-mobile-in", 15) || !strncmp(c, "brisa-teclado", 13))) achou = 1;
        fclose(f);
    }
    closedir(dp); return achou;
}
static int vol = -1; static time_t vol_ate;
static int le_volume(const char *cmd) {
    FILE *f = popen(cmd, "r"); char l[160]; int v = -1;
    if (f) { while (fgets(l, sizeof l, f)) { char *p = strchr(l, '['); if (p && strchr(p, '%')) v = atoi(p + 1); } pclose(f); }
    return v;
}
static int cpu_atual = -1, tecl_atual;

/* ---------------------------------------------------------------- cortina (1.4, 24/12: cortina.h, F3 do docs/36 §10–11) */
static Window painelw; static int painel; static cairo_surface_t *supp; static cairo_t *crp;
static int PW = 800;
#define PH 600
static int ph(void) { return ct.H > 0 ? ct.H : 318; }
static int arraste_slider = -1, painel_ap = CT_Z_NADA;
static int vpn_ligada(void) { return access("/sys/class/net/ppp0", F_OK) == 0; }
static void atualiza_estados(void) { ct_estado(); }
static void desenha_painel(void) {
    if (!crp) return;
    char h[16], dt[64]; time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
    static const char *dia[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
    static const char *mes[] = {N_("jan"), N_("fev"), N_("mar"), N_("abr"), N_("mai"), N_("jun"), N_("jul"), N_("ago"), N_("set"), N_("out"), N_("nov"), N_("dez")};
    strftime(h, sizeof h, "%H:%M", &tm); snprintf(dt, sizeof dt, _("%1$s, %2$d %3$s"), _(dia[tm.tm_wday]), tm.tm_mday, _(mes[tm.tm_mon]));
    ct.arraste = arraste_slider;
    cairo_save(crp); cairo_rectangle(crp, 0, 0, PW, ph()); cairo_clip(crp);
    cairo_push_group(crp); ct_desenha_cairo(crp, PW, painel_ap, h, dt); cairo_pop_group_to_source(crp); cairo_paint(crp);
    cairo_restore(crp);
    if (painel && d) XRaiseWindow(d, painelw);
    cairo_surface_flush(supp); if (d) XFlush(d);
}
static void painel_prepara(void) { ct_carrega("classica"); ct.W = PW; ct_estado(); ct_layout(PW, H - BARRA); }
static void abre_painel(void) {
    if (painel || !ct_ligada()) return;
    painel = 1; painel_ap = CT_Z_NADA; painel_prepara(); XMoveResizeWindow(d, painelw, 0, BARRA, PW, ph()); XMapRaised(d, painelw); desenha_painel();
    XSync(d, False); usleep(120000); XRaiseWindow(d, painelw); XSync(d, False);
    XGrabPointer(d, painelw, True, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
}
static void fecha_painel(void) {
    if (!painel) return;
    XUngrabPointer(d, CurrentTime); XUnmapWindow(d, painelw); XFlush(d); painel = 0; arraste_slider = -1; painel_ap = CT_Z_NADA;
}
static void slider_valor(int i, int x, int final) { ct_slider(i, x, final); if (i == 1) vol = ct.volume; desenha_painel(); }
static void desenha_barra(void); static void barra_atualiza(int forca); static void desenha(int apertado);
static void acao_tile(int t, int longo) {
    int r = ct_toque(t, longo);
    if (r & CT_R_CASCA) { usleep(350000); tema_carrega(); tecl_atual = pidof_teclado(); ct_estado(); if (!(r & CT_R_FECHA)) { barra_atualiza(1); desenha(-1); } }
    if (r & CT_R_FECHA) fecha_painel(); else if (painel) desenha_painel();
}
static int tile_em(int x, int y) { int z = ct_em(x, y); return z >= 0 || z == CT_Z_EDITAR || z == CT_Z_AJUSTES ? z : -1000; }
static int slider_em(int x, int y) { int z = ct_em(x, y); return z == CT_Z_SL0 ? 0 : z == CT_Z_SL1 ? 1 : -1; }

/* ---------------------------------------------------------------- barra */
static Window barra; static cairo_surface_t *supb; static cairo_t *crb;
static int vpn_x0 = -1, vpn_x1 = -1;
static int hora_barra = 1;   /* classica_hora_barra (1.2): mostrar a hora na barra; lido junto com o tema (recarregar) */
static int hora_x0 = -1, hora_x1 = -1, data_x0 = -1, data_x1 = -1;   /* zonas de toque (px reais) */
static EstBarra bar;
static void barra_le(void) {   /* 1.4 (F3): barra configurável; classica_hora_barra=0 (antigo) tira a hora se a barra não foi personalizada */
    est_barra_le(&bar, "classica");
    if (!hora_barra && !conf_le_itf("barra_esq", NULL) && bar.tem[EB_RELOGIO]) {
        int k = 0; for (int i = 0; i < bar.nzona[0]; i++) if (bar.zona[0][i] != EB_RELOGIO) bar.zona[0][k++] = bar.zona[0][i];
        bar.nzona[0] = k; bar.tem[EB_RELOGIO] = 0;
    }
}
static void desenha_barra(void) {
    if (!crb) return;
    EstBarraDados b; memset(&b, 0, sizeof b); b.agora = time(NULL); b.bateria = b.wifi = b.volume = b.cpu = -1;
    struct tm tm; localtime_r(&b.agora, &tm); log_hora("barra", &tm);
    static const char *dia[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
    static const char *mes[] = {N_("jan"), N_("fev"), N_("mar"), N_("abr"), N_("mai"), N_("jun"), N_("jul"), N_("ago"), N_("set"), N_("out"), N_("nov"), N_("dez")};
    snprintf(b.data_txt, sizeof b.data_txt, _("%1$s, %2$d %3$s"), _(dia[tm.tm_wday]), tm.tm_mday, _(mes[tm.tm_mon]));
    if (bar.tem[EB_BATERIA]) { int cap = le_int("/sys/class/power_supply/axp20x-battery/capacity", -1);
        if (cap >= 0) { b.bateria = est_bateria_real(cap); FILE *f = fopen("/sys/class/power_supply/axp20x-battery/status", "r");
            if (f) { char st[32] = ""; if (fgets(st, sizeof st, f) && !strncmp(st, "Charging", 8)) b.carregando = 1; fclose(f); } } }
    if (bar.tem[EB_WIFI]) b.wifi = wifi_sinal();
    b.vpn = bar.tem[EB_VPN] && vpn_ligada();
    if (bar.tem[EB_TEMP]) { FILE *f = fopen("/tmp/tempo-agora", "r"); if (f) { if (fscanf(f, "%d", &b.temp) == 1) b.temp_ok = 1; fclose(f); } }
    b.vol_osd = vol_ate > b.agora && vol >= 0; if (b.vol_osd) b.volume = vol;
    else if (bar.tem[EB_VOLUME]) b.volume = le_int("/root/.estacao/volume", vol);
    b.teclado = tecl_atual;
    if (bar.tem[EB_MEMORIA] && W >= 500) {   /* retrato: sem espaço para RAM e CPU */
        FILE *f = fopen("/proc/meminfo", "r"); long ma = 0; char l[128];
        if (f) { while (fgets(l, sizeof l, f)) sscanf(l, "MemAvailable: %ld", &ma); fclose(f); }
        b.ram_mb = (int)(ma / 1024); b.cpu = cpu_atual;
    }
    EstBarra b2 = bar;
    if (b.vol_osd && !b2.tem[EB_VOLUME]) { memmove(&b2.zona[2][1], &b2.zona[2][0], sizeof(int) * b2.nzona[2]); b2.zona[2][0] = EB_VOLUME; b2.nzona[2]++; b2.tem[EB_VOLUME] = 1; }
    est_barra_desenha(crb, W, BARRA, &b2, &b);
    memcpy(bar.z, b2.z, sizeof bar.z); bar.nz = b2.nz;
    hora_x0 = hora_x1 = data_x0 = data_x1 = vpn_x0 = vpn_x1 = -1;
    for (int i = 0; i < bar.nz; i++) {
        if (bar.z[i].item == EB_RELOGIO) { hora_x0 = bar.z[i].x0; hora_x1 = bar.z[i].x1; }
        if (bar.z[i].item == EB_DATA) { data_x0 = bar.z[i].x0; data_x1 = bar.z[i].x1; }
        if (bar.z[i].item == EB_VPN) { vpn_x0 = bar.z[i].x0; vpn_x1 = bar.z[i].x1; }
    }
    cairo_surface_flush(supb); if (d) XFlush(d);
    if (d) publica_estado();   /* 1.2: zonas da hora/data mudam com a barra (só grava com o teste ligado) */
}
/* ciclo da barra (10 s): só redesenha se algo que ela mostra mudou; item escondido não é lido */
static void barra_atualiza(int forca) {
    static char ult[128];
    if (bar.tem[EB_MEMORIA]) cpu_atual = cpu_uso();
    if (bar.tem[EB_TECLADO]) tecl_atual = pidof_teclado();
    time_t t = time(NULL); struct tm *tm = localtime(&t); char sig[128];
    snprintf(sig, sizeof sig, "%d %d:%d %d %d %d %d %d %d %d", hora_barra, tm->tm_hour, tm->tm_min, bar.tem[EB_WIFI] ? wifi_sinal() : 0,
             bar.tem[EB_BATERIA] ? le_int("/sys/class/power_supply/axp20x-battery/capacity", -1) : 0, tecl_atual, bar.tem[EB_MEMORIA] ? cpu_atual / 10 : 0,
             bar.tem[EB_VPN] && vpn_ligada(), vol_ate > t, T.escuro);
    if (forca || strcmp(sig, ult)) { snprintf(ult, sizeof ult, "%s", sig); desenha_barra(); }
}

/* ---------------------------------------------------------------- área de trabalho */
static void desenha_app(int i, int apertado) {
    App *a = &apps[i]; if (est_marcado(&mc, i)) apertado = 2;   /* 1.3: marcado = realce de apertado + contorno */
    if (retro) {   /* ícone 48 px com o nome embaixo (fundo do nome realçado ao tocar) */
        if (a->ico) est_desenha_icone(cr, a->ico, a->x + (a->w - 48) / 2.0, a->y + 6, 48);
        cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL); double tam = 13 * EST_FONTE; cairo_set_font_size(cr, tam);
        cairo_text_extents_t te; cairo_text_extents(cr, a->nome, &te);
        while (te.x_advance > a->w - 6 && tam > 9) { tam -= 0.5; cairo_set_font_size(cr, tam); cairo_text_extents(cr, a->nome, &te); }
        double tx = a->x + (a->w - te.x_advance) / 2, ty = a->y + 76;
        if (apertado) { hex("#0a3d6b", 1); cairo_rectangle(cr, tx - 3, ty - tam - 1, te.x_advance + 6, tam + 7); cairo_fill(cr); }
        if (apertado == 2) { hex("#ffffff", 0.9); cairo_set_line_width(cr, 1); cairo_set_dash(cr, (double[]){2, 2}, 2, 0);
                             cairo_rectangle(cr, a->x + 2.5, a->y + 1.5, a->w - 5, a->h - 3); cairo_stroke(cr); cairo_set_dash(cr, NULL, 0, 0); }
        else { hex("#000000", 0.55); cairo_move_to(cr, tx + 1, ty + 1); cairo_show_text(cr, a->nome); }
        hex("#ffffff", 1); cairo_move_to(cr, tx, ty); cairo_show_text(cr, a->nome);
        return;
    }
    if (dock_w) {   /* na dock: ícone 56 px e o nome em branco; apertado = realce claro atrás */
        if (apertado) { if (EST_98) est_relevo3d(cr, a->x + 3, a->y + 2, a->w - 6, a->h - 4, 1);   /* C98: afunda sob o dedo */
                        else { hex("#ffffff", 0.18); ret_arred(a->x + 3, a->y + 2, a->w - 6, a->h - 4, 10); cairo_fill(cr); } }
        if (apertado == 2) { hex(T.destaque, 1); cairo_set_line_width(cr, 2); cairo_rectangle(cr, a->x + 2, a->y + 1, a->w - 4, a->h - 2); cairo_stroke(cr); }
        double rot = dock_nomes ? 24 : 0, is = fmin(a->w * 0.6, a->h - rot - 8); if (a->w >= 100) is = 56;
        if (is > 56) is = 56;
        if (is < 28) is = 28;
        if (a->ico) est_desenha_icone(cr, a->ico, a->x + (a->w - is) / 2.0, a->w >= 100 && dock_nomes ? a->y + 10 : a->y + (a->h - rot - is) / 2, is);
        if (dock_nomes) { hex(EST_98 ? T.texto : "#ffffff", 1); est_rotulo(cr, a->nome, a->x + a->w / 2.0, a->y + a->h - 14, a->w - 8, 13, 1, 1); }
        return;
    }
    est_cartao(cr, a->x, a->y, a->w, a->h, apertado);
    if (apertado == 2) { hex(T.destaque, 1); cairo_set_line_width(cr, 2.5); cairo_rectangle(cr, a->x + 1.25, a->y + 1.25, a->w - 2.5, a->h - 2.5); cairo_stroke(cr); }
    if (a->ico) est_desenha_icone(cr, a->ico, a->x + (a->w - 64) / 2.0, a->y + 12, 64);
    est_cor(cr, T.texto, 1); texto(a->nome, a->x + a->w / 2.0, a->y + a->h - 14, 14, 1, 1, a->w - 10);
}
static void desenha_dock(void) {
    if (!dock_w) return;
    if (EST_98) { est_cartao(cr, dock_x, dock_y, dock_w, dock_h, 0); return; }   /* C98: dock = placa cinza em relevo */
    est_cor(cr, T.barra, 0.86); ret_arred(dock_x, dock_y, dock_w, dock_h, 12); cairo_fill(cr);   /* Brisa: vidro azul das primeiras versões */
    hex("#ffffff", 0.14); cairo_set_line_width(cr, 1); ret_arred(dock_x + 0.5, dock_y + 0.5, dock_w - 1, dock_h - 1, 12); cairo_stroke(cr);
}
static int ult_min = -1;
static void desenha_relogio(void) {
    if (!dock_w) return;
    area_relogio();
    time_t t = time(NULL); struct tm a; localtime_r(&t, &a); char hm[16], dt[96]; ult_min = a.tm_hour * 60 + a.tm_min; log_hora("relogio", &a);
    static const char *DIAS[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"), N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
    static const char *MESES[] = {N_("janeiro"), N_("fevereiro"), N_("março"), N_("abril"), N_("maio"), N_("junho"), N_("julho"), N_("agosto"),
                                  N_("setembro"), N_("outubro"), N_("novembro"), N_("dezembro")};
    strftime(hm, sizeof hm, "%H:%M", &a);
    snprintf(dt, sizeof dt, _("%1$s, %2$d de %3$s"), _(DIAS[a.tm_wday]), a.tm_mday, _(MESES[a.tm_mon]));
    int tam = W > H ? 84 : 92; double cx = rel_x + rel_w / 2.0, by = rel_y + tam;
    const char *cor = fundo ? "#ffffff" : T.texto, *cor2 = fundo ? "#eef3f8" : T.texto2;
    if (fundo) {   /* sombra suave para ler sobre qualquer foto */
        hex("#000000", 0.35); est_texto(cr, hm, cx + 2, by + 3, tam, 1, 1, 0); est_texto(cr, dt, cx + 1, by + 38, 18, 0, 1, rel_w - 10);
    }
    est_cor(cr, cor, 1); est_texto(cr, hm, cx, by, tam, 1, 1, 0);
    est_cor(cr, cor2, 1); est_texto(cr, dt, cx, by + 36, 18, 0, 1, rel_w - 10);
}
static void publica_estado(void) {
    const char *arq = getenv("CLASSICA_ESTADO");
    /* interface-teste: as cascas sobem pelo brisa-sessao (sem a variável); com a marca do teste, publicam mesmo assim */
    if ((!arq || !*arq) && access("/tmp/interface-teste.on", F_OK) == 0) arq = "/tmp/classica-estado";
    if (!arq || !*arq) return;
    char tmp[300]; snprintf(tmp, sizeof tmp, "%s.novo", arq);
    FILE *f = fopen(tmp, "w"); if (!f) return;
    fprintf(f, "hora_barra=%d\nzona_hora=%d %d\nzona_data=%d %d\ntoque_relogio=%s\n", hora_barra, hora_x0, hora_x1, data_x0, data_x1, toque_rel);
    fprintf(f, "modo=%s\nW=%d\nH=%d\nbarra=%d\npainel=%d\napps=%d\nversao=1.4\nfundo=%s\n", retro ? "retro" : "classica", W, H, retro ? 0 : BARRA, painel, napps,
            fundo ? origem_fundo() : "");
    if (dock_w) { area_relogio(); fprintf(f, "dock=%d %d %d %d\nrelogio=%d %d %d %d\nrelogio_min=%d\n", dock_x, dock_y, dock_w, dock_h, rel_x, rel_y, rel_w, rel_h, ult_min); }
    if (!retro) {   /* 1.4: zonas da barra configurável */
        for (int i = 0; i < bar.nz; i++) {
            if (bar.z[i].item == EB_MENU) fprintf(f, "zona=menu %d 0 %d %d\n", bar.z[i].x0, bar.z[i].x1 - bar.z[i].x0, BARRA);
            if (bar.z[i].item == EB_TECLADO) fprintf(f, "zona=teclado %d 0 %d %d\n", bar.z[i].x0, bar.z[i].x1 - bar.z[i].x0, BARRA);
            fprintf(f, "zb %s %d %d\n", EB_ID[bar.z[i].item], bar.z[i].x0, bar.z[i].x1);
        }
        fprintf(f, "barra_itens=");
        for (int z = 0; z < 3; z++) { for (int k = 0; k < bar.nzona[z]; k++) fprintf(f, "%s%s", k ? "," : "", EB_ID[bar.zona[z][k]]); fprintf(f, z < 2 ? "|" : "\n"); }
        static const char *POS[] = {"baixo", "cima", "esquerda", "direita"};
        fprintf(f, "dock_lista=%s\ndock_pos=%s\ndock_alinha=%s\ndock_cel=%d\ndock_vidro=%d %d %d %d\ndock_nomes=%d\ndock_filas=%d\n", dock_lista, POS[dk.pos],
                dk.esticado ? "esticado" : "centro", dk.cel, dock_x, dock_y, dock_w, dock_h, dock_nomes, dk.filas);
        if (n_inicio >= 0) for (int i = 0; i < napps; i++) fprintf(f, "dv %s %d %d\n", apps[i].base, apps[i].x + apps[i].w / 2, apps[i].y + apps[i].h / 2);   /* 25/12 (§24): ícones do dock na tela, na ordem */
        if (painel) ct_publica(f, BARRA);
    }
    for (int i = 0; i < napps; i++) fprintf(f, "app=%s %d %d %d %d\n", apps[i].base, apps[i].x, apps[i].y, apps[i].w, apps[i].h);
    fprintf(f, "dois_toques=%d\nmarcado=%d\naberturas=%d\n", est_dois_toques(), mc.item, aberturas);   /* 1.3 */
    for (int i = 0; i < napps; i++) fprintf(f, "z %d %d %d %d %d\n", 100 + i, apps[i].x + apps[i].w / 2, apps[i].y + apps[i].h / 2, apps[i].w, apps[i].h);
    fprintf(f, "dock_menu=%s\n", dm_idx() >= 0 ? dm_base : "");   /* 1.5 */
    if (dm_idx() >= 0) for (int i = 0; i < est_nz; i++) if (est_z[i].id >= EST_DM_ESQ && est_z[i].id <= EST_DM_DIR)
        fprintf(f, "z %d %.0f %.0f %.0f %.0f\n", est_z[i].id, est_z[i].x + est_z[i].w / 2, est_z[i].y + est_z[i].h / 2, est_z[i].w - 12, est_z[i].h - 12);
    fclose(f); rename(tmp, arq);
}
/* rx/ry/rw/rh > 0: redesenha só essa área (relógio a cada minuto); 0 = tela toda */
static void desenha_area(int apertado, int rx, int ry, int rw, int rh) {
    if (recarregar) { recarregar = 0; tema_carrega(); idioma_confere(); carrega_fundo(); est_marca_limpa(&mc); est_dois_toques_rele(); recarrega_apps(); rw = 0; hora_barra = conf_le_int("classica_hora_barra", 1) != 0; barra_le(); if (painel) painel_prepara(); }
    else tema_carrega();   /* tema (e interface) sempre atual: barato, uma leitura do estacao.conf */
    cairo_save(cr);
    if (rw > 0) { cairo_rectangle(cr, rx, ry, rw, rh); cairo_clip(cr); }
    cairo_push_group(cr);
    if (fundo) { cairo_set_source_surface(cr, fundo, 0, 0); cairo_paint(cr); }
    else if (retro) { hex("#1f7a7a", 1); cairo_paint(cr); }
    else est_fundo(cr, W, H);
    if (!retro) { desenha_relogio(); desenha_dock(); }
    for (int i = 0; i < napps; i++) desenha_app(i, i == apertado || (dock_w && i == dm_idx()));
    if (rw <= 0) {   /* 1.5: pílula do dock (segurar o ícone); o redesenho parcial do relógio não mexe nas zonas */
        zonas_limpa();
        if (dock_w && dm_idx() >= 0) { App *a = &apps[dm_idx()];
            est_dock_menu_desenha(cr, a->base, dm_idx(), napps, a->x, a->y, a->w, a->h, W, H, dk.pos == EST_DOCK_ESQ || dk.pos == EST_DOCK_DIR, BARRA); }
        else dm_base[0] = 0;
    } else if (dock_w && dm_idx() >= 0) { App *a = &apps[dm_idx()];
        est_dock_menu_desenha(cr, a->base, dm_idx(), napps, a->x, a->y, a->w, a->h, W, H, dk.pos == EST_DOCK_ESQ || dk.pos == EST_DOCK_DIR, BARRA); }
    if (mc.item >= 0 && mc.item < napps && est_dois_toques()) {   /* 1.3: dica acima do atalho marcado */
        App *a = &apps[mc.item]; const char *t = _("toque de novo para abrir");
        cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(cr, 13 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(cr, t, &te);
        double pw = te.x_advance + 24, ph = 28, px = a->x + a->w / 2.0 - pw / 2, py = (dock_w ? dock_y : a->y) - ph - 6;
        if (retro || py < BARRA + 4) py = a->y + a->h + 4;   /* sem espaço em cima (Retrô, 1ª fileira): embaixo */
        if (px > W - 6 - pw) px = W - 6 - pw;
        if (px < 6) px = 6;
        hex(retro ? "#000080" : T.destaque, 1); cairo_rectangle(cr, px, py, pw, ph); cairo_fill(cr);
        hex("#ffffff", 1); cairo_move_to(cr, px + 12, py + ph / 2 + te.height / 2 - 1); cairo_show_text(cr, t);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    cairo_restore(cr);
    cairo_surface_flush(sup); if (d) XFlush(d);
    if (rw <= 0) publica_estado();
}
static void desenha(int apertado) { desenha_area(apertado, 0, 0, 0, 0); }
/* chamado no ciclo da barra: virou o minuto? redesenha só o relógio */
static void relogio_atualiza(void) {
    if (!dock_w || !sup) return;
    time_t t = time(NULL); struct tm a; localtime_r(&t, &a);
    if (a.tm_hour * 60 + a.tm_min == ult_min) return;
    area_relogio(); desenha_area(-1, rel_x, rel_y, rel_w, rel_h);
}


/* erros do X: janela de outro app que sumiu entre a lista e a consulta (menu fechando, teclado saindo) não pode derrubar
   a casca. 22/12 (tablet): BadWindow em X_GetProperty no acha_teclados matava a Retrô a cada abertura. */
static int erro_x(Display *dd, XErrorEvent *e) {
    (void)dd;
    if (e->error_code == BadWindow || e->error_code == BadMatch || e->error_code == BadDrawable) return 0;
    fprintf(stderr, "brisa-classica: erro do X %d (pedido %d)\n", e->error_code, e->request_code);
    return 0;
}
/* ---------------------------------------------------------------- Retrô: ajudas ao IceWM */
/* (1) janelas adotadas na troca Matchbox → IceWM chegam com o tamanho antigo: pede "maximizar" a cada app normal
   (o winoptions .startMaximized só vale para janela nova); (2) o teclado (svkbd/brisa-teclado, tipo DOCK) não publica
   _NET_WM_STRUT: o Matchbox reserva o espaço sozinho, o IceWM não. Aqui o strut é posto na janela do teclado quando
   ela aparece, e o app encolhe acima dele. */
static int eh_teclado(Window w) {
    XClassHint ch = {0}; int r = 0;
    if (XGetClassHint(d, w, &ch)) {
        if (ch.res_name && (!strcmp(ch.res_name, "svkbd") || !strncmp(ch.res_name, "brisa-teclado", 13))) r = 1;
        if (ch.res_class && (!strcmp(ch.res_class, "svkbd") || !strncmp(ch.res_class, "brisa-teclado", 13))) r = 1;
        if (ch.res_name) XFree(ch.res_name);
        if (ch.res_class) XFree(ch.res_class);
    }
    return r;
}
static int tipo_janela(Window w, const char *nome) {
    Atom t, *v = NULL; int f, r = 0; unsigned long n = 0, resto;
    Atom alvo = XInternAtom(d, nome, False);
    if (XGetWindowProperty(d, w, XInternAtom(d, "_NET_WM_WINDOW_TYPE", False), 0, 8, False, XA_ATOM, &t, &f, &n, &resto, (unsigned char **)&v) == Success && v) {
        for (unsigned long i = 0; i < n; i++) if (v[i] == alvo) r = 1;
        XFree(v);
    }
    return r;
}
static void strut_teclado(Window w) {
    XWindowAttributes a; Window filho; int x, y;
    if (!XGetWindowAttributes(d, w, &a) || a.map_state != IsViewable) return;
    XTranslateCoordinates(d, w, RootWindow(d, scr), 0, 0, &x, &y, &filho);
    int baixo = H - y; if (baixo <= 0 || baixo > H / 2 + 60 || a.height > H / 2 + 60) return;   /* só teclado encaixado embaixo */
    long strut[12] = {0, 0, 0, baixo, 0, 0, 0, 0, 0, 0, 0, W - 1};
    XChangeProperty(d, w, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 12);
    XChangeProperty(d, w, XInternAtom(d, "_NET_WM_STRUT", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 4);
    XFlush(d);
}
/* procura janelas de teclado a partir da raiz (o IceWM emoldura: raiz → moldura → "Container" → cliente) */
static void acha_teclados_em(Window w, int nivel) {
    Window r, p, *f = NULL; unsigned n = 0;
    if (!XQueryTree(d, w, &r, &p, &f, &n)) return;
    for (unsigned i = 0; i < n; i++) {
        if (eh_teclado(f[i])) strut_teclado(f[i]);
        else if (nivel < 3) acha_teclados_em(f[i], nivel + 1);
    }
    if (f) XFree(f);
}
static void acha_teclados(void) { acha_teclados_em(RootWindow(d, scr), 1); }
static int wm_e_icewm(void) {
    Atom t; int f; unsigned long n = 0, resto; unsigned char *p = NULL; Window w = 0; int r = 0;
    if (XGetWindowProperty(d, RootWindow(d, scr), XInternAtom(d, "_NET_SUPPORTING_WM_CHECK", False), 0, 1, False, XA_WINDOW, &t, &f, &n, &resto, &p) == Success && p && n) w = *(Window *)p;
    if (p) XFree(p);
    if (!w) return 0;
    XClassHint ch = {0};
    if (XGetClassHint(d, w, &ch)) { if (ch.res_name && strstr(ch.res_name, "icewm")) r = 1; if (ch.res_name) XFree(ch.res_name); if (ch.res_class) XFree(ch.res_class); }
    return r;
}
static void maximiza_abertas(void) {
    Atom t; int f; unsigned long n = 0, resto; unsigned char *p = NULL;
    if (XGetWindowProperty(d, RootWindow(d, scr), XInternAtom(d, "_NET_CLIENT_LIST", False), 0, 1024, False, XA_WINDOW, &t, &f, &n, &resto, &p) != Success || !p) return;
    Window *w = (Window *)p; Atom st = XInternAtom(d, "_NET_WM_STATE", False);
    for (unsigned long i = 0; i < n; i++) {
        if (w[i] == win || eh_teclado(w[i]) || tipo_janela(w[i], "_NET_WM_WINDOW_TYPE_DOCK") || tipo_janela(w[i], "_NET_WM_WINDOW_TYPE_DESKTOP") ||
            tipo_janela(w[i], "_NET_WM_WINDOW_TYPE_DIALOG")) continue;
        Window dono = 0; if (XGetTransientForHint(d, w[i], &dono) && dono) continue;
        XEvent e; memset(&e, 0, sizeof e); e.xclient.type = ClientMessage; e.xclient.window = w[i]; e.xclient.message_type = st; e.xclient.format = 32;
        e.xclient.data.l[0] = 1; e.xclient.data.l[1] = XInternAtom(d, "_NET_WM_STATE_MAXIMIZED_VERT", False);
        e.xclient.data.l[2] = XInternAtom(d, "_NET_WM_STATE_MAXIMIZED_HORZ", False); e.xclient.data.l[3] = 1;
        XSendEvent(d, RootWindow(d, scr), False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
    }
    XFree(p); XFlush(d);
}

/* ---------------------------------------------------------------- principal */
static void cria_barra(Atom tipo) {
    XSetWindowAttributes ab; ab.background_pixel = BlackPixel(d, scr);
    barra = XCreateWindow(d, RootWindow(d, scr), 0, 0, W, BARRA, 0, CopyFromParent, InputOutput, CopyFromParent, CWBackPixel, &ab);
    Atom dock = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False);
    XChangeProperty(d, barra, tipo, XA_ATOM, 32, PropModeReplace, (unsigned char *)&dock, 1);
    long strut[12] = {0, 0, BARRA, 0, 0, 0, 0, 0, 0, W - 1, 0, 0};
    XChangeProperty(d, barra, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 12);
    XChangeProperty(d, barra, XInternAtom(d, "_NET_WM_STRUT", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 4);
    XStoreName(d, barra, "Barra");
    XClassHint ch = {"brisa-classica", "Barra"}; XSetClassHint(d, barra, &ch);
    XSelectInput(d, barra, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask);
    XMapWindow(d, barra);
    supb = cairo_xlib_surface_create(d, barra, DefaultVisual(d, scr), W, BARRA); crb = cairo_create(supb);
    XSetWindowAttributes ap; ap.override_redirect = True; ap.background_pixel = BlackPixel(d, scr);
    PW = W;
    painelw = XCreateWindow(d, RootWindow(d, scr), 0, BARRA, PW, PH, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel, &ap);
    XSelectInput(d, painelw, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask);
    supp = cairo_xlib_surface_create(d, painelw, DefaultVisual(d, scr), PW, 600); crp = cairo_create(supp);
}
int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--retro")) retro = 1;
    if (argc > 1 && !strcmp(argv[1], "--ponteiro")) {   /* interface-teste: outro cliente prendeu o ponteiro? (0 = livre, 1 = preso) */
        Display *dp = XOpenDisplay(NULL); if (!dp) return 2;
        int g = XGrabPointer(dp, DefaultRootWindow(dp), False, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
        if (g == GrabSuccess) XUngrabPointer(dp, CurrentTime);
        printf("%s\n", g == GrabSuccess ? "livre" : "preso"); XCloseDisplay(dp); return g == GrabSuccess ? 0 : 1;
    }
    if (argc > 1 && !strcmp(argv[1], "--toque-relogio")) {
        /* Retrô (1.2): o IceWM roda isto ao tocar no relógio da barra de tarefas (ClockCommand). O relógio mostra
           "dd/mm HH:MM": dedo na metade esquerda da janela do relógio = data → Calendário; na direita = hora → Relógio.
           A janela do relógio é a mais funda debaixo do ponteiro (cada applet do IceWM é uma janela X). */
        int data = 0; Display *dp = XOpenDisplay(NULL);
        if (dp) {
            Window r = DefaultRootWindow(dp), w = r, filho = 0, raiz; int rx = 0, ry = 0, wx, wy; unsigned m;
            for (int n = 0; n < 8 && XQueryPointer(dp, w, &raiz, &filho, &rx, &ry, &wx, &wy, &m) && filho; n++) w = filho;
            XWindowAttributes at;
            if (w != r && XGetWindowAttributes(dp, w, &at) && at.width > 20 && at.width < 260) {
                int ox, oy; Window f2; XTranslateCoordinates(dp, w, r, 0, 0, &ox, &oy, &f2);
                data = rx - ox < at.width * 48 / 100;
            }
            XCloseDisplay(dp);
        }
        int rel = tem_cmd("relogio"), cal = tem_cmd("calendario");
        const char *c = data ? (cal ? "calendario" : rel ? "relogio" : NULL) : (rel ? "relogio" : cal ? "calendario" : NULL);
        if (getenv("CLASSICA_TOQUE_SECO")) { printf("%s\n", data ? "data" : "hora"); return 0; }
        if (c) execlp(c, c, (char *)NULL);
        return 1;
    }
    signal(SIGCHLD, SIG_IGN); signal(SIGHUP, sig_hup); signal(SIGUSR1, sig_usr1); signal(SIGTERM, sig_term);
    if (getenv("CLASSICA_PNG")) {   /* prévia sem X */
        W = getenv("CLASSICA_W") ? atoi(getenv("CLASSICA_W")) : 800; H = getenv("CLASSICA_H") ? atoi(getenv("CLASSICA_H")) : 480; PW = W;
        tema_carrega(); idioma_inicia("classica"); hora_barra = conf_le_int("classica_hora_barra", 1) != 0; barra_le(); le_apps(); layout();
        cairo_surface_t *tudo = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
        sup = cairo_surface_create_for_rectangle(tudo, 0, 0, W, H); cr = cairo_create(sup);
        recarregar = 0; carrega_fundo(); desenha(-1);
        if (!retro) { supb = cairo_surface_create_for_rectangle(tudo, 0, 0, W, BARRA); crb = cairo_create(supb); cpu_atual = 3; desenha_barra(); }
        if (!retro && getenv("CLASSICA_PAINEL")) {
            painel_prepara(); ct.brilho = 60; ct.volume = 40;
            supp = cairo_surface_create_for_rectangle(tudo, 0, BARRA, PW, ph()); crp = cairo_create(supp); desenha_painel();
        }
        cairo_surface_write_to_png(tudo, getenv("CLASSICA_PNG"));
        return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    XSetErrorHandler(erro_x);
    tema_carrega(); idioma_inicia("classica"); hora_barra = conf_le_int("classica_hora_barra", 1) != 0; barra_le();
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    le_apps(); layout(); mudou_fora();
    XSetWindowAttributes at; at.background_pixel = WhitePixel(d, scr);
    win = XCreateWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWBackPixel, &at);
    Atom tipo = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False), desk = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
    XChangeProperty(d, win, tipo, XA_ATOM, 32, PropModeReplace, (unsigned char *)&desk, 1);
    XStoreName(d, win, "Lancador");
    XClassHint chw = {"brisa-classica", "Lancador"}; XSetClassHint(d, win, &chw);
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask);
    XSelectInput(d, RootWindow(d, scr), StructureNotifyMask | (retro ? SubstructureNotifyMask : 0));   /* giro da tela; Retrô: teclado */
    XMapWindow(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    est_redesenha_todas(d);   /* 23/12: os apps abertos redesenham com o tema desta interface */
    int ice_pronto = 0, ice_tent = 0;   /* Retrô: maximizar as janelas adotadas quando o IceWM estiver no ar */
    if (!retro) {
        cria_barra(tipo);
        KeyCode kup = XKeysymToKeycode(d, XF86XK_AudioRaiseVolume), kdn = XKeysymToKeycode(d, XF86XK_AudioLowerVolume);
        unsigned mods[] = {0, Mod2Mask, LockMask, Mod2Mask | LockMask};
        for (int m = 0; m < 4; m++) {
            if (kup) XGrabKey(d, kup, mods[m], RootWindow(d, scr), True, GrabModeAsync, GrabModeAsync);
            if (kdn) XGrabKey(d, kdn, mods[m], RootWindow(d, scr), True, GrabModeAsync, GrabModeAsync);
        }
    }
    int sel = -1, barra_x = -1, barra_y = 0, p_y0 = 0, p_x0 = 0, p_arrastou = 0, p_tile = -1000, p_slider = -1, p_dentro = 0, sel_rolou = 0; Time p_t0 = 0; XEvent e;
    while (!sair) {
        while (!XPending(d) && !sair) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            time_t ag = time(NULL); struct timeval tv = {painel ? 5 : 10, 0};
            {   /* 1.2: o ciclo cai nos segundos redondos (:00, :10, …; cortina: de 5 em 5), +20 ms: a hora da barra e a grande
                   viram juntas, logo no início do minuto, sem acordar mais vezes do que antes */
                struct timeval ag2; gettimeofday(&ag2, NULL); int per = painel ? 5 : 10;
                long us = (long)(per - ag2.tv_sec % per) * 1000000L - ag2.tv_usec + 20000;
                tv.tv_sec = us / 1000000; tv.tv_usec = us % 1000000; ag = ag2.tv_sec;
            }
            if (retro && !ice_pronto && ice_tent < 40) {   /* até 10 s esperando o IceWM, de 250 em 250 ms */
                ice_tent++; if (wm_e_icewm()) { ice_pronto = 1; usleep(300000); maximiza_abertas(); acha_teclados(); }
                else { tv.tv_sec = 0; tv.tv_usec = 250000; }
            }
            if (vol_ate > ag && vol_ate - ag + 1 < tv.tv_sec) { tv.tv_sec = vol_ate - ag + 1; tv.tv_usec = 0; }
            if (XQLength(d)) break;   /* as idas e voltas acima (IceWM, teclado) já leram eventos para a fila: não dormir com eles lá */
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0) {
                if (!retro) { relogio_atualiza(); barra_atualiza(0); }
                if (mudou_fora()) recarregar = 1;
                else if (mc.item >= 0 && time(NULL) - mc_t >= 8) { est_marca_limpa(&mc); desenha(-1); }   /* 1.3: marca esquecida */
                if (painel && arraste_slider < 0) { static Cortina ant; static int min_ant = -1; time_t tt = time(NULL); int mi = (int)(tt / 60);   /* F3: redesenha só se o estado ou o minuto mudou */
                    memcpy(&ant, &ct, sizeof ct); atualiza_estados(); if (memcmp(&ant, &ct, sizeof ct) || mi != min_ant) { min_ant = mi; desenha_painel(); } }
            }
            if (recarregar) { desenha(-1); if (!retro) barra_atualiza(1); if (painel) desenha_painel(); }
            if (mostrar_volume) { mostrar_volume = 0; int v = le_volume("amixer get 'Power Amplifier' 2>/dev/null"); if (v >= 0) vol = v; vol_ate = time(NULL) + 3; if (!retro) barra_atualiza(1); }
        }
        if (sair) break;
        XNextEvent(d, &e);
        if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XF86XK_AudioRaiseVolume || k == XF86XK_AudioLowerVolume) {
                /* 23/12: pelo comando "volume" (ponto único: grava o volume escolhido para o próximo boot) */
                FILE *f = popen(k == XF86XK_AudioLowerVolume ? "VOLUME_SEM_AVISO=1 volume -5 2>/dev/null" : "VOLUME_SEM_AVISO=1 volume +5 2>/dev/null", "r");
                int v = -1; if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; pclose(f); }
                if (v >= 0) vol = v; vol_ate = time(NULL) + 3;
            }
            if (painel) desenha_painel();
            if (!retro) barra_atualiza(1);
            continue;
        }
        if (e.type == Expose && e.xexpose.count == 0) {
            if (e.xany.window == barra) barra_atualiza(1); else if (e.xany.window == painelw) desenha_painel(); else desenha(-1);
            continue;
        }
        if (retro && (e.type == MapNotify || (e.type == ConfigureNotify && e.xconfigure.window != RootWindow(d, scr)))) {
            Window w = e.type == MapNotify ? e.xmap.window : e.xconfigure.window;
            if (eh_teclado(w)) strut_teclado(w); else if (e.type == MapNotify) acha_teclados();
            continue;
        }
        if (e.type == ConfigureNotify && e.xconfigure.window == RootWindow(d, scr)) {   /* giro: barra e cortina na largura nova */
            if (e.xconfigure.width != W || e.xconfigure.height != H) {
                fecha_painel(); W = e.xconfigure.width; H = e.xconfigure.height; PW = W;
                XMoveResizeWindow(d, win, 0, 0, W, H); cairo_xlib_surface_set_size(sup, W, H);
                if (barra) {
                    XResizeWindow(d, barra, W, BARRA); cairo_xlib_surface_set_size(supb, W, BARRA);
                    long strut[12] = {0, 0, BARRA, 0, 0, 0, 0, 0, 0, W - 1, 0, 0};
                    XChangeProperty(d, barra, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 12);
                    XChangeProperty(d, barra, XInternAtom(d, "_NET_WM_STRUT", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 4);
                    cairo_xlib_surface_set_size(supp, PW, 600);
                }
                layout(); carrega_fundo(); desenha(-1); if (!retro) barra_atualiza(1);
            }
            continue;
        }
        if (painel && (e.type == ButtonPress || e.type == ButtonRelease || e.type == MotionNotify)) {
            if (e.type != MotionNotify && e.xbutton.button != 1) continue;
            int x = e.type == MotionNotify ? e.xmotion.x : e.xbutton.x, y = e.type == MotionNotify ? e.xmotion.y : e.xbutton.y;
            if (e.xany.window != painelw) { Window f; XTranslateCoordinates(d, e.xany.window, painelw, x, y, &x, &y, &f); }
            if (e.type == ButtonPress) {
                if (x < 0 || y < 0 || x >= PW || y >= ph()) { fecha_painel(); publica_estado(); continue; }
                p_y0 = y; p_x0 = x; p_arrastou = 0; p_tile = tile_em(x, y); p_dentro = 1; p_t0 = e.xbutton.time;
                p_slider = slider_em(x, y); arraste_slider = -1;
                if (p_tile != -1000 && p_slider < 0) { painel_ap = p_tile; desenha_painel(); }   /* realce na hora */
            } else if (e.type == MotionNotify) {
                while (XCheckTypedEvent(d, MotionNotify, &e)) ;
                if (!p_dentro) continue;
                if (arraste_slider >= 0) { slider_valor(arraste_slider, x, 0); continue; }
                if (p_slider >= 0 && !p_arrastou) {
                    int dx = abs(x - p_x0), dy = y - p_y0;
                    if (dx > 10 && dx >= abs(dy)) { arraste_slider = p_slider; p_slider = -1; slider_valor(arraste_slider, x, 0); continue; }
                    if (dy < -10 && abs(dy) > dx) p_slider = -1;
                }
                if (y - p_y0 < -40) { p_arrastou = 1; fecha_painel(); publica_estado(); }
                else if (abs(y - p_y0) > 14) p_arrastou = 1;
            } else {
                if (!p_dentro) continue;
                p_dentro = 0;
                if (arraste_slider >= 0) { slider_valor(arraste_slider, x, 1); arraste_slider = -1; continue; }
                if (p_slider >= 0 && !p_arrastou) { slider_valor(p_slider, x, 1); p_slider = -1; continue; }
                p_slider = -1;
                int pt = p_tile; p_tile = -1000;
                if (painel_ap != CT_Z_NADA) { painel_ap = CT_Z_NADA; if (p_arrastou || pt != tile_em(x, y)) desenha_painel(); }
                if (!p_arrastou && pt != -1000 && pt == tile_em(x, y)) acao_tile(pt, e.xbutton.time - p_t0 >= 450);   /* segurar = ajustes */
                publica_estado();
            }
            continue;
        }
        int na_barra = !retro && (e.xany.window == barra || (e.xany.window == win && e.type != MotionNotify && e.xbutton.y < BARRA + (dock_w && dk.pos == EST_DOCK_CIMA ? 4 : 22)));
        if (e.type == ButtonPress && na_barra) { barra_x = e.xbutton.x; barra_y = e.xbutton.y_root; continue; }
        if (e.type == MotionNotify && barra_x >= 0) {
            while (XCheckTypedEvent(d, MotionNotify, &e)) ;
            if (e.xmotion.y_root - barra_y > 30) { barra_x = -1; p_dentro = 0; p_slider = -1; abre_painel(); publica_estado(); }
            continue;
        }
        if (e.type == ButtonRelease && barra_x >= 0) {
            if (e.xbutton.y_root - barra_y > 30) { barra_x = -1; p_dentro = 0; p_slider = -1; abre_painel(); publica_estado(); continue; }
            int xr = e.xbutton.x;
            /* 1.4 (F3): itens da barra configurável */
            int ta = est_barra_item_em(&bar, barra_x), tb = est_barra_item_em(&bar, xr);
            if (ta < 0 && barra_x < 64) ta = EB_MENU;
            if (tb < 0 && xr < 64) tb = EB_MENU;
            if (ta >= 0 && ta == tb) {
                if (ta == EB_MENU) executa("menu-classico");
                else if (ta == EB_TECLADO) { executa("teclado"); usleep(300000); tecl_atual = pidof_teclado(); barra_atualiza(1); }
                else if (ta == EB_VPN) executa("vpn-fortinet");
                else if (ta == EB_RELOGIO || ta == EB_DATA) abre_hora_data(ta == EB_DATA);   /* 1.2: hora → Relógio, data → Calendário */
                else if (ta == EB_AVISOS) executa("avisos");
                else if (ta == EB_TEMP && tem_cmd("tempo")) executa("tempo");
                else if (ta == EB_WIFI) executa("configuracoes wifi");
                else if (ta == EB_BATERIA) executa("configuracoes energia");
                else if (ta == EB_VOLUME) executa("configuracoes som");
            }
            barra_x = -1; continue;
        }
        if (e.type == ButtonPress && e.xbutton.button == 3 && sel >= 0 && sel < 1000 && dock_w && !sel_rolou) {
            /* 1.5: o brisa-texto manda o botão 3 com o dedo ainda na tela (segurar 0,7 s): abre a pílula do dock já */
            snprintf(dm_base, sizeof dm_base, "%s", apps[sel].base); dm_z = -1; sel = -1; est_marca_limpa(&mc); desenha(-1); continue;
        }
        if (e.type == ButtonPress && e.xbutton.button == 1 && dm_base[0]) {   /* 1.5: pílula aberta: só ela responde */
            dm_z = zona_em(e.xbutton.x, e.xbutton.y);
            if (dm_z < EST_DM_ESQ || dm_z > EST_DM_DIR) { dm_z = -1; dm_base[0] = 0; desenha(-1); }   /* toque fora: fecha (e só fecha) */
            continue;
        }
        if (e.type == ButtonRelease && e.xbutton.button == 1 && dm_z >= 0) {
            int z = zona_em(e.xbutton.x, e.xbutton.y), fechar = 0;
            if (z == dm_z) { char b[64]; snprintf(b, sizeof b, "%s", dm_base);
                if (est_dock_menu_acao(b, z, &fechar)) { recarrega_apps(); layout(); }
                if (fechar) dm_base[0] = 0; }
            dm_z = -1; desenha(-1); continue;
        }
        if (e.type == ButtonPress && e.xbutton.button == 1) {
            sel = -1; sel_rolou = 0; est_gesto_aperta(&gest, &e.xbutton);
            if (dock_w) {   /* 1.2: relógio grande — hora (em cima) → Relógio, data (embaixo) → Calendário */
                area_relogio(); int tam = W > H ? 84 : 92, x = e.xbutton.x, y = e.xbutton.y;
                if (x >= rel_x && x < rel_x + rel_w && y >= rel_y - 6 && y < rel_y + rel_h + 6) sel = y < rel_y + tam + 10 ? 1003 : 1001;
            }
            for (int i = 0; i < napps && sel < 0; i++)
                if (e.xbutton.x >= apps[i].x && e.xbutton.x < apps[i].x + apps[i].w &&
                    e.xbutton.y >= apps[i].y && e.xbutton.y < apps[i].y + apps[i].h) { sel = i; desenha(i); }
            if (sel < 0 && mc.item >= 0) { est_marca_limpa(&mc); desenha(-1); }   /* 1.3: toque fora desmarca */
        } else if (e.type == MotionNotify && e.xany.window == win && sel >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            est_gesto_move(&gest, e.xmotion.x, e.xmotion.y);
            if (sel < 1000 && !sel_rolou && est_gesto_rolou(&gest)) { sel_rolou = 1; desenha(-1); }   /* virou arrasto: solta o realce */
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && sel >= 0) {
            int s = sel; sel = -1;
            /* 1.3 (NO6): só o toque curto e parado abre; arrastar, deslizar ou segurar não abre nada */
            if (!est_gesto_clique(&gest, &e.xbutton)) {
                /* 1.5: segurar parado (≥ 500 ms) um app do dock = pílula (sem o brisa-texto, ou com o toque longo desligado) */
                if (s < 1000 && dock_w && gest.maxd2 <= (long)gest.lim * gest.lim && ((e.xbutton.time - gest.t0) & 0xffffffffUL) >= 500) {
                    snprintf(dm_base, sizeof dm_base, "%s", apps[s].base); dm_z = -1; est_marca_limpa(&mc); }
                if (s < 1000) desenha(-1);
                continue; }
            if (s >= 1001) abre_hora_data(s == 1001);
            else if (dock_w) { est_marca_limpa(&mc); desenha(-1); abre_cmd(apps[s].cmd); }   /* 1.4 (F3): o dock abre com 1 toque */
            else if (est_toque_abre(&mc, s)) { desenha(-1); abre_cmd(apps[s].cmd); }   /* grade e Retrô: dois toques (o 2º no mesmo atalho abre) */
            else { mc_t = time(NULL); desenha(-1); }                                    /* 1º toque: só marca */
        }
    }
    /* SIGTERM (troca de interface): sai limpo, sem deixar janela nem ponteiro preso */
    if (painel) fecha_painel();
    XCloseDisplay(d);
    return 0;
}
