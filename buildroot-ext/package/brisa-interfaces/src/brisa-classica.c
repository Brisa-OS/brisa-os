/*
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
static void le_tela_inicial(void) {
    const char *ti = getenv("CLASSICA_INICIO"); FILE *f = fopen(ti && *ti ? ti : RAIZ "/usr/share/estacao/tela-inicial", "r"); char l[128]; n_inicio = -1;
    if (!f) return;
    n_inicio = 0;
    while (n_inicio < 24 && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n #")] = 0; if (l[0]) snprintf(inicio_lista[n_inicio++], 64, "%s", l); }
    fclose(f);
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
#define DOCK_H 112
static int dock_x, dock_y, dock_w, dock_h;
/* dock só com a lista da tela inicial (poucos atalhos) e se couberem numa linha com ≥ 80 px cada */
static int com_dock(void) { return !retro && n_inicio >= 0 && napps > 0 && napps <= 7 && (W - 32) / napps >= 80; }
/* relógio grande: área (para redesenhar só ela a cada minuto) */
static int rel_x, rel_y, rel_w, rel_h;
static void area_relogio(void) {
    int tam = W > H ? 84 : 92; rel_w = W > H ? 460 : W - 20; rel_h = tam + 52;
    rel_x = (W - rel_w) / 2; rel_y = W > H ? BARRA + (dock_y - BARRA - rel_h) / 2 - 6 : (int)(H * 0.18);
    if (rel_y < BARRA + 6) rel_y = BARRA + 6;
}
static void layout(void) {
    if (retro) {   /* coluna de ícones a partir do canto de cima, como nos anos 90 (desce, depois vai para o lado) */
        int cw = 104, ch = 100, livre = H - 54 - 8, por_col = livre / ch; if (por_col < 1) por_col = 1;
        for (int i = 0; i < napps; i++) { apps[i].w = cw; apps[i].h = ch - 6; apps[i].x = 8 + (i / por_col) * cw; apps[i].y = 8 + (i % por_col) * ch; }
        return;
    }
    if (com_dock()) {   /* 1.1: atalhos numa dock embaixo (uma linha), relógio grande acima */
        int cel = (W - 32) / napps; if (cel > 116) cel = 116;
        int dw = cel * napps + 16, dh = DOCK_H, dx = (W - dw) / 2, dy = H - dh - (W > H ? 14 : 22);
        dock_x = dx; dock_y = dy; dock_w = dw; dock_h = dh;
        for (int i = 0; i < napps; i++) { apps[i].w = cel; apps[i].h = dh - 8; apps[i].x = dx + 8 + i * cel; apps[i].y = dy + 4; }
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

/* ---------------------------------------------------------------- cortina (painel rápido) */
static Window painelw; static int painel; static cairo_surface_t *supp; static cairo_t *crp;
static int PW = 800;
#define PH 318
#define NT 10
#define TH 70
enum { T_WIFI, T_VPN, T_ACORDADO, T_ECONOMIA, T_ESCURO, T_TECLADO, T_CAPTURA, T_APPS, T_ARMAZ, T_AJUSTES };
static const char *TNOME[NT] = {"Wi-Fi", "VPN", N_("Não hibernar"), N_("Economia"), N_("Modo escuro"), N_("Teclado"), N_("Capturar tela"), N_("Apps abertos"), N_("Armazenamento"), N_("Ajustes")};
static struct { int wifi, teclado, brilho, volume; char ssid[64]; } est;
static int brilho_max = -1;
static int brilho_pc(void) {
    if (brilho_max < 0) brilho_max = le_int("/sys/class/backlight/backlight/max_brightness", 10);
    int b = le_int("/sys/class/backlight/backlight/brightness", -1); if (b < 0) return -1;
    return brilho_max ? 100 * b / brilho_max : 0;
}
static void atualiza_estados(void) {
    est.wifi = wifi_sinal() >= 0; est.teclado = pidof_teclado(); est.brilho = brilho_pc();
    int v = le_volume("amixer get 'Power Amplifier' 2>/dev/null"); if (v >= 0) est.volume = vol = v;
    est.ssid[0] = 0; if (est.wifi) est_wifi("ssid", est.ssid, sizeof est.ssid);
}
static int vpn_ligada(void) { return access("/sys/class/net/ppp0", F_OK) == 0; }
static int acordado(void) { return access("/tmp/nao-hibernar", F_OK) == 0; }
static int tile_ligado(int t) {
    switch (t) {
    case T_WIFI: return est.wifi;
    case T_VPN: return vpn_ligada();
    case T_ACORDADO: return acordado();
    case T_ECONOMIA: return conf_le_int("economia", 0);
    case T_ESCURO: return T.escuro;
    case T_TECLADO: return est.teclado;
    }
    return -1;
}
static void ico(int t, double x, double y, double s) {
    cairo_t *c = cr; cairo_new_path(c);
    cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, s / 24.0, s / 24.0);
    est_cor(c, T.texto, 1); cairo_set_line_width(c, 2.2); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);   /* C98: cor do texto do tema */
    switch (t) {
    case T_WIFI: for (int i = 1; i <= 3; i++) { cairo_new_sub_path(c); cairo_arc(c, 0, 8, 5.5 * i, -M_PI * 0.78, -M_PI * 0.22); cairo_stroke(c); } cairo_arc(c, 0, 8, 1.8, 0, 2 * M_PI); cairo_fill(c); break;
    case T_VPN: cairo_rectangle(c, -7, -1, 14, 11); cairo_stroke(c); cairo_new_sub_path(c); cairo_arc(c, 0, -3, 5, M_PI, 0); cairo_line_to(c, 5, -1); cairo_move_to(c, -5, -1); cairo_line_to(c, -5, -3); cairo_stroke(c); cairo_arc(c, 0, 4.5, 1.6, 0, 2 * M_PI); cairo_fill(c); break;
    case T_ACORDADO:
        cairo_move_to(c, -8, -3); cairo_line_to(c, -6, 9); cairo_line_to(c, 5, 9); cairo_line_to(c, 7, -3); cairo_close_path(c); cairo_stroke(c);
        cairo_new_sub_path(c); cairo_arc(c, 8, 2, 3.5, -M_PI / 2, M_PI / 2); cairo_stroke(c);
        for (int i = -1; i <= 1; i++) { cairo_move_to(c, i * 4 - 1, -11); cairo_curve_to(c, i * 4 + 2, -9, i * 4 - 3, -7, i * 4, -5); cairo_stroke(c); } break;
    case T_ECONOMIA:
        cairo_move_to(c, -8, 9); cairo_curve_to(c, -10, -6, 2, -10, 10, -10); cairo_curve_to(c, 10, 2, 2, 10, -8, 9); cairo_stroke(c); cairo_move_to(c, -8, 9); cairo_line_to(c, 3, -2); cairo_stroke(c); break;
    case T_ESCURO: cairo_arc(c, 0, 0, 9, 0, 2 * M_PI); cairo_fill(c); cairo_set_operator(c, CAIRO_OPERATOR_CLEAR); cairo_arc(c, 5, -4, 8, 0, 2 * M_PI); cairo_fill(c); cairo_set_operator(c, CAIRO_OPERATOR_OVER); break;
    case T_TECLADO: est_ret(c, -11, -7, 22, 14, 2.5); cairo_stroke(c); for (int i = 0; i < 4; i++) { cairo_rectangle(c, -7.5 + i * 4.5, -3.5, 2.5, 2.5); cairo_fill(c); } cairo_rectangle(c, -5, 2, 10, 2); cairo_fill(c); break;
    case T_CAPTURA: est_ret(c, -11, -6, 22, 15, 3); cairo_stroke(c); cairo_rectangle(c, -4, -10, 8, 4); cairo_fill(c); cairo_arc(c, 0, 1.5, 4.5, 0, 2 * M_PI); cairo_stroke(c); break;
    case T_APPS: for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { est_ret(c, -10 + j * 11, -10 + i * 11, 9, 9, 2); cairo_stroke(c); } break;
    case T_ARMAZ: for (int i = 0; i < 3; i++) { est_ret(c, -10, -10 + i * 7.5, 20, 5.5, 1.5); cairo_stroke(c); } break;
    case T_AJUSTES: for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 7 * cos(a), 7 * sin(a)); cairo_line_to(c, 10.5 * cos(a), 10.5 * sin(a)); cairo_stroke(c); }
        cairo_arc(c, 0, 0, 6.5, 0, 2 * M_PI); cairo_stroke(c); cairo_arc(c, 0, 0, 2.5, 0, 2 * M_PI); cairo_stroke(c); break;
    case 100: cairo_arc(c, 0, 0, 5, 0, 2 * M_PI); cairo_stroke(c);
        for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 8 * cos(a), 8 * sin(a)); cairo_line_to(c, 11 * cos(a), 11 * sin(a)); cairo_stroke(c); } break;
    case 101: cairo_move_to(c, -10, -4); cairo_line_to(c, -5, -4); cairo_line_to(c, 1, -9); cairo_line_to(c, 1, 9); cairo_line_to(c, -5, 4); cairo_line_to(c, -10, 4); cairo_close_path(c); cairo_fill(c);
        for (int i = 1; i <= 2; i++) { cairo_new_sub_path(c); cairo_arc(c, 1, 0, 4.5 * i, -M_PI / 3.5, M_PI / 3.5); cairo_stroke(c); } break;
    }
    cairo_restore(c);
}
static int tcols(void) { return PW < 600 ? 3 : 5; }
static double tile_w(void) { return (PW - (tcols() + 1) * 12) / (double)tcols(); }
static double tile_x(int t) { return 12 + (t % tcols()) * (tile_w() + 12); }
static double tile_y(int t) { return 12 + (t / tcols()) * (TH + 10); }
static int ph(void) { int lin = (NT + tcols() - 1) / tcols(); return 12 + lin * (TH + 10) + 4 + 2 * 56 + 20; }
static double slider_y0(void) { int lin = (NT + tcols() - 1) / tcols(); return 12 + lin * (TH + 10) + 4; }
#define SLIDER_X0 64
static int SLIDER_X1(void) { return PW - 84; }
static int arraste_slider = -1;
static void desenha_painel(void) {
    if (!crp) return;
    cairo_t *salvo = cr; cr = crp; char s[64];
    cairo_push_group(cr);
    est_cor(cr, T.fundo1, 1); cairo_paint(cr); est_relevo3d(cr, 0, 0, PW, ph(), 0);   /* C98 (23/12): cortina cinza em relevo, como uma janela da época */
    double tw = tile_w();
    for (int t = 0; t < NT; t++) {
        double x = tile_x(t), y = tile_y(t); int on = tile_ligado(t);
        if (t == T_VPN && !tem_cmd("vpn-fortinet") && !tem_cmd("vpn")) on = -2;
        /* C98: botão em relevo; ligado = afundado e mais escuro, com o nome na cor de destaque */
        est_cor(cr, on == 1 ? T.cartao_ap : T.cartao, 1); cairo_rectangle(cr, floor(x + 0.5), floor(y + 0.5), floor(tw + 0.5), TH); cairo_fill(cr);
        est_relevo3d(cr, x, y, tw, TH, on == 1 ? 1 : 0);
        ico(t, x + tw / 2, y + 26, 24);
        const char *nome = _(TNOME[t]);
        if (t == T_WIFI && on == 1 && est.ssid[0]) nome = est.ssid;
        est_cor(cr, on == 1 ? est_98_txt(T.destaque) : T.texto, on == -2 ? 0.45 : 1); texto(nome, x + tw / 2, y + TH - 11, 12, 1, 1, tw - 8);
    }
    int val[2] = {est.brilho, est.volume};
    for (int i = 0; i < 2; i++) {
        double y = slider_y0() + i * 56, x0 = SLIDER_X0, x1 = SLIDER_X1(), v = (val[i] < 0 ? 0 : val[i]) / 100.0;
        ico(100 + i, 32, y + 22, 26);
        /* C98: trilho = campo afundado, preenchido em azul-marinho; cursor = botão em relevo */
        est_campo(cr, x0, y + 13, x1 - x0, 18, 0, NULL);
        est_cor(cr, T.destaque, 1); cairo_rectangle(cr, x0 + 2, y + 15, ((x1 - x0) - 4) * v, 14); cairo_fill(cr);
        est_botao98(cr, x0 + (x1 - x0) * v - 8, y + 6, 16, 32, "", NULL, 10, 0, 0);
        snprintf(s, sizeof s, "%d%%", val[i] < 0 ? 0 : val[i]); hex(T.texto, 1); texto(s, PW - 42, y + 28, 15, 1, 1, 70);
    }
    hex(T.texto, 0.4); ret_arred(PW / 2.0 - 30, ph() - 14, 60, 6, 3); cairo_fill(cr);
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    if (painel && d) XRaiseWindow(d, painelw);
    cairo_surface_flush(supp); if (d) XFlush(d); cr = salvo;
}
static void abre_painel(void) {
    if (painel) return;
    painel = 1; atualiza_estados(); XMoveResizeWindow(d, painelw, 0, BARRA, PW, ph()); XMapRaised(d, painelw); desenha_painel();
    XSync(d, False); usleep(120000); XRaiseWindow(d, painelw); XSync(d, False);
    XGrabPointer(d, painelw, True, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
}
static void fecha_painel(void) {
    if (!painel) return;
    XUngrabPointer(d, CurrentTime); XUnmapWindow(d, painelw); XFlush(d); painel = 0; arraste_slider = -1;
}
static void slider_valor(int i, int x, int final) {
    double v = (double)(x - SLIDER_X0) / (SLIDER_X1() - SLIDER_X0); if (v < 0) v = 0; if (v > 1) v = 1;
    if (i == 0) { if (brilho_max < 0) brilho_max = le_int("/sys/class/backlight/backlight/max_brightness", 10);
        int alvo = (int)(v * brilho_max + 0.5), atual = le_int("/sys/class/backlight/backlight/brightness", 1);
        if (alvo < 1) alvo = 1;
        if (alvo != atual) { FILE *f = fopen("/sys/class/backlight/backlight/brightness", "w"); if (f) { fprintf(f, "%d", alvo); fclose(f); } }
        est.brilho = brilho_max ? 100 * alvo / brilho_max : 0;
        if (final) { FILE *f = fopen("/mnt/sd/brilho", "w"); if (f) { fprintf(f, "%d", alvo); fclose(f); } }
    } else {
        int nv = (int)(v * 100 + 0.5); if (nv == est.volume && !final) return;
        est.volume = vol = nv;
        static long ult; struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); long ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
        if (final) { char c[64]; snprintf(c, sizeof c, "VOLUME_SEM_AVISO=1 volume %d >/dev/null 2>&1", nv); executa(c); }   /* grava (ponto único, 23/12) */
        else if (ms - ult >= 160) { ult = ms; char c[96]; snprintf(c, sizeof c, "amixer set 'Power Amplifier' %d%% >/dev/null 2>&1", nv); executa(c); }
    }
    desenha_painel();
}
static void desenha_barra(void);
static void acao_tile(int t) {
    switch (t) {
    case T_WIFI: fecha_painel(); executa("configuracoes wifi"); break;
    case T_VPN: if (tem_cmd("vpn-fortinet")) { fecha_painel(); executa("vpn-fortinet"); } else if (tem_cmd("vpn")) { fecha_painel(); executa("painel /usr/share/estacao/paineis/vpn.painel"); } break;
    case T_ACORDADO:
        if (acordado()) executa("rm -f /tmp/nao-hibernar; killall standby-tela; S=$(sed -n 's/^standby=//p' /mnt/sd/estacao.conf 2>/dev/null); [ \"${S:-30}\" = 0 ] && S=999999; standby-tela ${S:-30} > /tmp/standby.log 2>&1");
        else executa("touch /tmp/nao-hibernar; killall standby-tela; standby-tela 999999 > /tmp/standby.log 2>&1");
        usleep(250000); desenha_painel(); break;
    case T_ECONOMIA: conf_grava("economia", conf_le_int("economia", 0) ? "0" : "1"); executa("energia acesa"); desenha_painel(); break;
    case T_ESCURO: conf_grava("tema", T.escuro ? "claro" : "escuro"); executa("aplicar-tema"); usleep(300000); tema_carrega(); desenha_painel(); break;
    case T_TECLADO: executa("teclado"); usleep(400000); est.teclado = tecl_atual = pidof_teclado(); desenha_painel(); desenha_barra(); break;
    case T_CAPTURA: fecha_painel(); executa("captura 2"); break;
    case T_APPS: fecha_painel(); executa("alternador"); break;
    case T_ARMAZ: if (tem_cmd("armazenamento")) { fecha_painel(); executa("armazenamento"); } break;
    case T_AJUSTES: fecha_painel(); executa("configuracoes"); break;
    }
}
static int tile_em(int x, int y) {
    double tw = tile_w();
    for (int t = 0; t < NT; t++) if (x >= tile_x(t) - 5 && x < tile_x(t) + tw + 5 && y >= tile_y(t) - 4 && y < tile_y(t) + TH + 4) return t;
    return -1;
}
static int slider_em(int x, int y) {
    for (int i = 0; i < 2; i++) { double sy = slider_y0() + i * 56; if (y >= sy - 4 && y < sy + 48 && x >= SLIDER_X0 - 30 && x <= SLIDER_X1() + 30) return i; }
    return -1;
}

/* ---------------------------------------------------------------- barra */
static Window barra; static cairo_surface_t *supb; static cairo_t *crb;
static int vpn_x0 = -1, vpn_x1 = -1;
static int hora_barra = 1;   /* classica_hora_barra (1.2): mostrar a hora na barra; lido junto com o tema (recarregar) */
static int hora_x0 = -1, hora_x1 = -1, data_x0 = -1, data_x1 = -1;   /* zonas de toque (px reais) */
static double txt_dir(const char *s, double x, double tam, int negrito, const char *cor) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam); cairo_text_extents_t te; cairo_text_extents(cr, s, &te);
    x -= te.x_advance; hex(cor, 1); cairo_move_to(cr, x, BARRA_L - 5); cairo_show_text(cr, s); return x;
}
static void desenha_barra(void) {
    if (!crb) return;
    cairo_t *salvo = cr; cr = crb; int W_real = W;
    cairo_save(cr); cairo_scale(cr, ESC_B, ESC_B); W = (int)(W_real / ESC_B);
    /* C98 (23/12): barra de tarefas cinza; luz em cima, sombra dupla embaixo (1 px real cada) */
    est_cor(cr, T.fundo1, 1); cairo_rectangle(cr, 0, 0, W, BARRA_L); cairo_fill(cr);
    est_cor(cr, EST_REL.luz2, 1); cairo_rectangle(cr, 0, 0, W, 1 / ESC_B); cairo_fill(cr);
    est_cor(cr, EST_REL.sombra2, 1); cairo_rectangle(cr, 0, BARRA_L - 2 / ESC_B, W, 1 / ESC_B); cairo_fill(cr);
    est_cor(cr, EST_REL.sombra, 1); cairo_rectangle(cr, 0, BARRA_L - 1 / ESC_B, W, 1 / ESC_B); cairo_fill(cr);
    time_t t = time(NULL); struct tm *tm = localtime(&t); char s[64];
    static const char *dia[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
    static const char *mes[] = {N_("jan"), N_("fev"), N_("mar"), N_("abr"), N_("mai"), N_("jun"), N_("jul"), N_("ago"), N_("set"), N_("out"), N_("nov"), N_("dez")};
    est_botao98(cr, 2, 1, 40, BARRA_L - 3, "", NULL, 10, 0, 0);   /* ⊞ menu (toque em x < 64 px reais); C98: botão em relevo */
    hex(T.texto, 1);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { cairo_rectangle(cr, 14 + j * 6, 3.5 + i * 5, 4, 3.5); cairo_fill(cr); }
    double xd = 50; cairo_text_extents_t te; log_hora("barra", tm);
    hora_x0 = hora_x1 = -1;
    if (hora_barra) {
        strftime(s, sizeof s, "%H:%M", tm);
        cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(cr, 12);
        hex(T.texto, 1); cairo_move_to(cr, 50, BARRA_L - 5); cairo_show_text(cr, s);
        cairo_text_extents(cr, s, &te); hora_x0 = (int)(46 * ESC_B); hora_x1 = (int)((50 + te.x_advance + 3) * ESC_B); xd = 92;
    }
    snprintf(s, sizeof s, _("%1$s, %2$d %3$s"), _(dia[tm->tm_wday]), tm->tm_mday, _(mes[tm->tm_mon]));
    cairo_select_font_face(cr, "DejaVu Sans", 0, 0); cairo_set_font_size(cr, 11);
    hex(T.texto2, 1); cairo_move_to(cr, xd, BARRA_L - 5); cairo_show_text(cr, s);
    cairo_text_extents(cr, s, &te); data_x0 = (int)((xd - 3) * ESC_B); data_x1 = (int)((xd + te.x_advance + 4) * ESC_B);
    if (data_x1 > TECLA_X0 * ESC_B - 14) data_x1 = (int)(TECLA_X0 * ESC_B - 14);   /* não invade o ⌨ */
    if (hora_x1 > data_x0) hora_x1 = data_x0;
    est_botao98(cr, TECLA_X0, 1, TECLA_X1 - TECLA_X0, BARRA_L - 3, "", NULL, 10, 0, tecl_atual != 0);   /* C98: afundado = teclado aberto */
    hex(T.texto, 1); cairo_set_line_width(cr, 1.1); ret_arred(TECLA_X0 + 9, 4.5, 22, 11, 2); cairo_stroke(cr);
    for (int i = 0; i < 4; i++) { cairo_rectangle(cr, TECLA_X0 + 12 + i * 4.5, 7, 2.5, 2); cairo_fill(cr); }
    cairo_rectangle(cr, TECLA_X0 + 14, 11, 12, 2); cairo_fill(cr);
    double x = W - 6;
    int cap = est_bateria_real(le_int("/sys/class/power_supply/axp20x-battery/capacity", -1));
    if (cap >= 0) {
        int carr = 0; FILE *f = fopen("/sys/class/power_supply/axp20x-battery/status", "r");
        if (f) { char st[32] = ""; if (fgets(st, sizeof st, f) && !strncmp(st, "Charging", 8)) carr = 1; fclose(f); }
        snprintf(s, sizeof s, "%d%%", cap); x = txt_dir(s, x, 11, 1, T.texto) - 22;
        hex(T.texto, 1); cairo_set_line_width(cr, 1.2); ret_arred(x, 4, 16, 10, 2); cairo_stroke(cr);
        cairo_rectangle(cr, x + 16, 7, 2, 4); cairo_fill(cr);
        hex(carr ? T.ok : cap < 20 ? T.perigo : T.texto2, 1); cairo_rectangle(cr, x + 2, 6, 12.0 * cap / 100, 6); cairo_fill(cr);
        if (carr) {
            hex("#ffd84a", 1); cairo_move_to(cr, x + 10, 2); cairo_line_to(cr, x + 5, 10); cairo_line_to(cr, x + 9, 10);
            cairo_line_to(cr, x + 6, 17); cairo_line_to(cr, x + 12, 8); cairo_line_to(cr, x + 8, 8); cairo_close_path(cr); cairo_fill(cr);
        }
        x -= 8;
    }
    int q = wifi_sinal(); double cx = x - 8, cy = BARRA_L - 3;
    for (int i = 0; i < 4; i++) {
        hex(q >= 0 && i < q ? T.texto : "#808080", 1);
        if (i == 0) { cairo_arc(cr, cx, cy - 1, 1.6, 0, 2 * M_PI); cairo_fill(cr); continue; }
        cairo_set_line_width(cr, 1.6); cairo_new_sub_path(cr);
        cairo_arc(cr, cx, cy, 3.6 * i + 1, -M_PI * 0.75, -M_PI * 0.25); cairo_stroke(cr);
    }
    if (q < 0) {
        hex(T.perigo, 1); cairo_set_line_width(cr, 1.8);
        cairo_move_to(cr, cx + 3, cy - 9); cairo_line_to(cr, cx + 9, cy - 3);
        cairo_move_to(cr, cx + 9, cy - 9); cairo_line_to(cr, cx + 3, cy - 3); cairo_stroke(cr);
    }
    x = cx - 20;
    vpn_x0 = vpn_x1 = -1;
    if (vpn_ligada()) {
        double lx = x - 10; hex(T.ok, 1); cairo_set_line_width(cr, 1.5);
        cairo_rectangle(cr, lx - 5, 8, 10, 8); cairo_fill(cr);
        cairo_new_sub_path(cr); cairo_arc(cr, lx, 8, 3.5, M_PI, 0); cairo_stroke(cr);
        vpn_x0 = (int)((lx - 14) * ESC_B); vpn_x1 = (int)((lx + 10) * ESC_B);
        x = txt_dir("VPN", lx - 8, 10, 1, T.ok) - 10;
    }
    if (vol_ate > time(NULL) && vol >= 0) { snprintf(s, sizeof s, "Vol %d%%", vol); x = txt_dir(s, x, 11, 1, T.destaque) - 10; }
    if (W >= 500) {   /* retrato: sem espaço para RAM e CPU */
        FILE *f = fopen("/proc/meminfo", "r"); long mt = 0, ma = 0; char l[128];
        if (f) { while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &mt); sscanf(l, "MemAvailable: %ld", &ma); } fclose(f); }
        if (mt) { snprintf(s, sizeof s, "RAM %ldM", ma / 1024); x = txt_dir(s, x, 11, 0, T.texto2) - 10; }
        if (cpu_atual >= 0) { snprintf(s, sizeof s, "CPU %d%%", cpu_atual); txt_dir(s, x, 11, 0, cpu_atual > 80 ? T.perigo : T.texto2); }
    }
    cairo_restore(cr); W = W_real;
    cairo_surface_flush(supb); if (d) XFlush(d);
    cr = salvo;
    if (d) publica_estado();   /* 1.2: zonas da hora/data mudam com a barra (só grava com o teste ligado) */
}
/* ciclo da barra (10 s): só redesenha se algo que ela mostra mudou (hora, Wi-Fi, bateria, teclado, CPU/10) */
static void barra_atualiza(int forca) {
    static char ult[96];
    cpu_atual = cpu_uso(); tecl_atual = pidof_teclado();
    time_t t = time(NULL); struct tm *tm = localtime(&t); char sig[96];
    snprintf(sig, sizeof sig, "%d %d:%d %d %d %d %d %d %d", hora_barra, tm->tm_hour, tm->tm_min, wifi_sinal(),
             le_int("/sys/class/power_supply/axp20x-battery/capacity", -1), tecl_atual, cpu_atual / 10, vpn_ligada(), vol_ate > t);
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
        if (apertado) est_relevo3d(cr, a->x + 3, a->y + 2, a->w - 6, a->h - 4, 1);   /* C98: afunda sob o dedo */
        if (apertado == 2) { hex(T.destaque, 1); cairo_set_line_width(cr, 2); cairo_rectangle(cr, a->x + 2, a->y + 1, a->w - 4, a->h - 2); cairo_stroke(cr); }
        if (a->ico) est_desenha_icone(cr, a->ico, a->x + (a->w - 56) / 2.0, a->y + 10, 56);
        hex(T.texto, 1); texto(a->nome, a->x + a->w / 2.0, a->y + a->h - 14, 13, 1, 1, a->w - 8);
        return;
    }
    est_cartao(cr, a->x, a->y, a->w, a->h, apertado);
    if (apertado == 2) { hex(T.destaque, 1); cairo_set_line_width(cr, 2.5); cairo_rectangle(cr, a->x + 1.25, a->y + 1.25, a->w - 2.5, a->h - 2.5); cairo_stroke(cr); }
    if (a->ico) est_desenha_icone(cr, a->ico, a->x + (a->w - 64) / 2.0, a->y + 12, 64);
    est_cor(cr, T.texto, 1); texto(a->nome, a->x + a->w / 2.0, a->y + a->h - 14, 14, 1, 1, a->w - 10);
}
static void desenha_dock(void) {
    if (!dock_w) return;
    est_cartao(cr, dock_x, dock_y, dock_w, dock_h, 0);   /* C98: dock = placa cinza em relevo */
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
    int tam = W > H ? 84 : 92; double cx = W / 2.0, by = rel_y + tam;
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
    fprintf(f, "modo=%s\nW=%d\nH=%d\nbarra=%d\npainel=%d\napps=%d\nversao=1.3\nfundo=%s\n", retro ? "retro" : "classica", W, H, retro ? 0 : BARRA, painel, napps,
            fundo ? origem_fundo() : "");
    if (dock_w) { area_relogio(); fprintf(f, "dock=%d %d %d %d\nrelogio=%d %d %d %d\nrelogio_min=%d\n", dock_x, dock_y, dock_w, dock_h, rel_x, rel_y, rel_w, rel_h, ult_min); }
    if (!retro) {
        fprintf(f, "zona=menu 0 0 64 %d\n", BARRA);
        fprintf(f, "zona=teclado %d 0 %d %d\n", (int)(TECLA_X0 * ESC_B), (int)((TECLA_X1 - TECLA_X0) * ESC_B), BARRA);
    }
    for (int i = 0; i < napps; i++) fprintf(f, "app=%s %d %d %d %d\n", apps[i].base, apps[i].x, apps[i].y, apps[i].w, apps[i].h);
    fprintf(f, "dois_toques=%d\nmarcado=%d\naberturas=%d\n", est_dois_toques(), mc.item, aberturas);   /* 1.3 */
    for (int i = 0; i < napps; i++) fprintf(f, "z %d %d %d %d %d\n", 100 + i, apps[i].x + apps[i].w / 2, apps[i].y + apps[i].h / 2, apps[i].w, apps[i].h);
    fclose(f); rename(tmp, arq);
}
/* rx/ry/rw/rh > 0: redesenha só essa área (relógio a cada minuto); 0 = tela toda */
static void desenha_area(int apertado, int rx, int ry, int rw, int rh) {
    if (recarregar) { recarregar = 0; tema_carrega(); idioma_confere(); carrega_fundo(); est_marca_limpa(&mc); est_dois_toques_rele(); recarrega_apps(); rw = 0; hora_barra = conf_le_int("classica_hora_barra", 1) != 0; }
    else tema_carrega();   /* tema (e interface) sempre atual: barato, uma leitura do estacao.conf */
    cairo_save(cr);
    if (rw > 0) { cairo_rectangle(cr, rx, ry, rw, rh); cairo_clip(cr); }
    cairo_push_group(cr);
    if (fundo) { cairo_set_source_surface(cr, fundo, 0, 0); cairo_paint(cr); }
    else if (retro) { hex("#1f7a7a", 1); cairo_paint(cr); }
    else est_fundo(cr, W, H);
    if (!retro) { desenha_relogio(); desenha_dock(); }
    for (int i = 0; i < napps; i++) desenha_app(i, i == apertado);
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
        tema_carrega(); idioma_inicia("classica"); le_apps(); layout();
        cairo_surface_t *tudo = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
        sup = cairo_surface_create_for_rectangle(tudo, 0, 0, W, H); cr = cairo_create(sup);
        recarregar = 0; carrega_fundo(); desenha(-1);
        if (!retro) { supb = cairo_surface_create_for_rectangle(tudo, 0, 0, W, BARRA); crb = cairo_create(supb); cpu_atual = 3; desenha_barra(); }
        if (!retro && getenv("CLASSICA_PAINEL")) {
            supp = cairo_surface_create_for_rectangle(tudo, 0, BARRA, PW, ph()); crp = cairo_create(supp);
            est.brilho = 60; est.volume = 40; est.wifi = 1; snprintf(est.ssid, sizeof est.ssid, "Casa"); desenha_painel();
        }
        cairo_surface_write_to_png(tudo, getenv("CLASSICA_PNG"));
        return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    XSetErrorHandler(erro_x);
    tema_carrega(); idioma_inicia("classica");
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
    int sel = -1, barra_x = -1, barra_y = 0, p_y0 = 0, p_x0 = 0, p_arrastou = 0, p_tile = -1, p_slider = -1, p_dentro = 0, sel_rolou = 0; XEvent e;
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
                if (painel && arraste_slider < 0) { atualiza_estados(); desenha_painel(); }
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
                p_y0 = y; p_x0 = x; p_arrastou = 0; p_tile = tile_em(x, y); p_dentro = 1;
                p_slider = slider_em(x, y); arraste_slider = -1;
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
                if (!p_arrastou && p_tile >= 0 && p_tile == tile_em(x, y)) acao_tile(p_tile);
                p_tile = -1; publica_estado();
            }
            continue;
        }
        int na_barra = !retro && (e.xany.window == barra || (e.xany.window == win && e.type != MotionNotify && e.xbutton.y < BARRA + 22));
        if (e.type == ButtonPress && na_barra) { barra_x = e.xbutton.x; barra_y = e.xbutton.y_root; continue; }
        if (e.type == MotionNotify && barra_x >= 0) {
            while (XCheckTypedEvent(d, MotionNotify, &e)) ;
            if (e.xmotion.y_root - barra_y > 30) { barra_x = -1; p_dentro = 0; p_slider = -1; abre_painel(); publica_estado(); }
            continue;
        }
        if (e.type == ButtonRelease && barra_x >= 0) {
            if (e.xbutton.y_root - barra_y > 30) { barra_x = -1; p_dentro = 0; p_slider = -1; abre_painel(); publica_estado(); continue; }
            int xr = e.xbutton.x;
#define ZONA_BARRA(x) ((x) < 64 ? 0 : ((x) >= TECLA_X0 * ESC_B - 12 && (x) <= TECLA_X1 * ESC_B + 12) ? 1 : (vpn_x0 >= 0 && (x) >= vpn_x0 && (x) <= vpn_x1) ? 3 : \
                       (hora_x0 >= 0 && (x) >= hora_x0 && (x) < hora_x1) ? 4 : (data_x0 >= 0 && (x) >= data_x0 && (x) < data_x1) ? 5 : 2)
            int ta = ZONA_BARRA(barra_x), tb = ZONA_BARRA(xr);
            if (ta == tb) {
                if (ta == 0) executa("menu-classico");
                else if (ta == 1) { executa("teclado"); usleep(300000); tecl_atual = pidof_teclado(); barra_atualiza(1); }
                else if (ta == 3) executa("vpn-fortinet");
                else if (ta == 4 || ta == 5) abre_hora_data(ta == 5);   /* 1.2: hora → Relógio, data → Calendário */
            }
            barra_x = -1; continue;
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
            if (!est_gesto_clique(&gest, &e.xbutton)) { if (s < 1000) desenha(-1); continue; }
            if (s >= 1001) abre_hora_data(s == 1001);
            else if (est_toque_abre(&mc, s)) { desenha(-1); abre_cmd(apps[s].cmd); }   /* dois toques: o 2º no mesmo atalho abre */
            else { mc_t = time(NULL); desenha(-1); }                                    /* 1º toque: só marca */
        }
    }
    /* SIGTERM (troca de interface): sai limpo, sem deixar janela nem ponteiro preso */
    if (painel) fecha_painel();
    XCloseDisplay(d);
    return 0;
}
