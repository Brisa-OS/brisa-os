/*
 * 3.7 (25/12/2026, docs/36 §23): segurar um app do dock = pílula [◀] [Tirar da dock] [▶] (est_dock_menu_*; ▲/▼ no dock
 *     de lado); publica dock_menu= e as zonas 9400–9402.
 * 3.6 (24/12/2026, F3 do docs/36 §19): cortina do cortina.h, dock por interface (posição/alinhamento/célula, 1 toque),
 *     barra configurável (est_barra_desenha), grade=CxL; publica dock_*, barra_itens, zb e ct no estado.
 * lancador 2.0: tela inicial touch estilo celular (Xlib + cairo).
 * - Barra de status: hora, data, Wi-Fi (sinal/rede), bateria, memória livre.
 * - Grade de cartões arredondados com ícone PNG + nome.
 * Apps: /usr/share/applications/*.desktop (Name, Exec, NoDisplay).
 * Ícone: /usr/share/estacao/icones/<nome-do-arquivo-desktop>.png (senão padrao.png).
 * Janela _NET_WM_WINDOW_TYPE_DESKTOP (o Matchbox mantém atrás das demais).
 * SIGHUP: relê o fundo, o tema e a lista de apps (Loja e Configurações mandam).
 * 2.2 (ALFA 0.7): botão ⊞ do menu iniciar na barra; tela inicial só com os essenciais
 * (/usr/share/estacao/tela-inicial); painel rápido com atalhos; Home abre o alternador;
 * área de toque da barra estendida para baixo (a borda superior do touch é imprecisa); modo escuro.
 * 3.0 (08/12): tela inicial repaginada (relógio grande, dock de vidro com os essenciais, aviso de atualizações da
 * Loja); leveza: o teclado é procurado no /proc (antes, um "sh -c pidof" a cada 5 s) e a barra só é redesenhada
 * quando o que ela mostra muda (a cada 10 s no máximo).
 * 3.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md): painel rápido, datas da barra e da tela inicial,
 * alarme, aviso de atualizações e nome dos apps por Name[<idioma>] do .desktop. O SIGHUP (aplicar-idioma) relê tudo.
 * 3.2 (22/12): volume lembrado (/root/.estacao/volume, o S96audio restaura no boot); temperatura ao lado do relógio
 * (/tmp/tempo-agora, do app Tempo ou de um pedido leve ao Brisa Info a cada 30 min no próprio ciclo de 10 s, num processo
 * filho com prazo); avisos não lidos (Brisa Avisos) na barra e na cortina (o arquivo só é relido quando muda).
 * Teste: LANCADOR_ESTADO=<arquivo> publica o estado e as zonas; AVISOS_DIR, TEMPO_AGORA, VOLUME_ARQ, INFO_CONF trocam os
 * caminhos; LANCADOR_TEMPO=1 busca a temperatura mesmo sem o app Tempo e sem o vigia-wifi (PC).
 * 3.3 (23/12): o volume escolhido é gravado só pelo comando "volume" (ponto único; botões, cortina): o SIGUSR1 só mostra.
 * 3.5 (24/12): "Abrir com dois toques" (estacao.h, chave dois_toques, padrão ligada) nos apps do dock: o 1º toque realça e
 * mostra "toque de novo para abrir", o 2º abre; a marca some sozinha no ciclo de 10 s (≥ 8 s parada) ou com um toque fora.
 * Toque × rolagem (NO6, est_toque_eh_clique) em tudo da tela inicial: arrastar, deslizar ou segurar não abre nada.
 * Teste: LANCADOR_ABRE_LOG=<arq> anota o comando em vez de abrir; LANCADOR_APPS/LANCADOR_INICIO trocam a pasta de atalhos
 * e a lista da tela inicial (casca-toque-teste).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/XF86keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#ifndef SEM_IMLIB
#include <Imlib2.h>
#endif
#include <glob.h>
#include <dirent.h>
#include <ctype.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>
#include <stdarg.h>
#include "estacao.h"
#include "idioma.h"
#include <sys/stat.h>
#include "info-cliente.h"
#include "cortina.h"
#ifndef SEM_IMLIB
#include "fundo-cache.h"
#endif

#define MAXAPPS 48
#ifndef RAIZ
#define RAIZ ""   /* -DRAIZ=... só na pré-visualização no notebook (lê atalhos/ícones de uma cópia) */
#endif
#define ICONES RAIZ "/usr/share/estacao/icones"
/* barra de status: desenhada em 20 px lógicos e ampliada 1,45x (29 px reais) — ALFA 0.7 */
#define BARRA_L 20
#define ESC_B 1.45
#define BARRA ((int)(BARRA_L * ESC_B))
#define TECLA_X0 175   /* tecla ⌨ (x lógico) */
#define TECLA_X1 215
typedef struct { char nome[64], cmd[1024]; cairo_surface_t *ico; int x, y, w, h; char base[64]; } App;   /* cmd: 03/12, 256 cortava o Exec dos emuladores */
static App apps[MAXAPPS]; static int napps;
static EstMarca mc = EST_MARCA_VAZIA; static time_t mc_t;   /* 3.5: app marcado pelo 1º toque (índice em apps[]) */
static EstGesto gest; static int aberturas;                 /* 3.5: gesto do toque; quantos apps a tela inicial abriu */
static const char *dir_apps(void) { const char *e = getenv("LANCADOR_APPS"); return e && *e ? e : RAIZ "/usr/share/applications"; }
static Display *d; static Window win; static int W, H, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static cairo_surface_t *fundo; static volatile sig_atomic_t recarregar = 1;
static void sig_hup(int s) { (void)s; recarregar = 1; }
/* SIGUSR1: o serviço "teclas" mudou o volume (botões físicos) -> mostra na barra */
static volatile sig_atomic_t mostrar_volume;
static void sig_usr1(int s) { (void)s; mostrar_volume = 1; }
/* /root/.fundo (qualquer formato do imlib2), escalado para cobrir a tela */
static void carrega_fundo(void) {
    if (fundo) { cairo_surface_destroy(fundo); fundo = NULL; }
#ifdef SEM_IMLIB   /* pré-visualização: PNG já no tamanho da tela */
    fundo = cairo_image_surface_create_from_png(RAIZ "/root/fundo.png");
    if (cairo_surface_status(fundo) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(fundo); fundo = NULL; }
}
#else
    /* 22/12 (docs/34 F0): o recorte fica guardado em cache por tamanho de tela (fundo-cache.h); carregar e recortar
       o JPEG/PNG grande era ~80% do tempo de abertura do lançador */
    fundo = fc_fundo("/root/.fundo", W, H);
}
#endif

static char *chave(char *l, const char *k) {
    size_t n = strlen(k);
    if (!strncmp(l, k, n) && l[n] == '=') { char *v = l + n + 1; v[strcspn(v, "\r\n")] = 0; return v; }
    return NULL;
}
static int cmp(const void *a, const void *b) { return strcasecmp(((App *)a)->nome, ((App *)b)->nome); }
static cairo_surface_t *carrega_ico(const char *base) {
    char p[512]; snprintf(p, sizeof p, ICONES "/%s.png", base);
    cairo_surface_t *s = cairo_image_surface_create_from_png(p);
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s);
    s = cairo_image_surface_create_from_png(ICONES "/padrao.png");
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s); return NULL;
}
/* tela inicial limpa: só os .desktop listados (na ordem do arquivo); sem o arquivo, todos */
static char inicio_lista[24][64]; static int n_inicio = -1;
static char dock_lista[800];
/* 3.6 (F3): a lista do dock é por interface (est_dock_le: dock@completa → dock → /usr/share/estacao/tela-inicial;
   LANCADOR_INICIO troca o arquivo nos testes). Sem chave e sem arquivo: a grade antiga com todos os apps. */
static void le_tela_inicial(void) {
    const char *ti = getenv("LANCADOR_INICIO"); if (ti && *ti) setenv("EST_TELA_INICIAL", ti, 1);
    else if (RAIZ[0]) setenv("EST_TELA_INICIAL", RAIZ "/usr/share/estacao/tela-inicial", 1);
    est_dock_le(dock_lista, sizeof dock_lista); n_inicio = -1;
    const char *arq = getenv("EST_TELA_INICIAL");
    if (!dock_lista[0] && !conf_le_itf("dock", NULL) && access(arq && *arq ? arq : EST_DOCK_PADRAO_ARQ, R_OK) != 0) return;
    n_inicio = 0; char tmp[800]; snprintf(tmp, sizeof tmp, "%s", dock_lista);
    for (char *sv = NULL, *t = strtok_r(tmp, ",", &sv); t && n_inicio < 24; t = strtok_r(NULL, ",", &sv)) snprintf(inicio_lista[n_inicio++], 64, "%s", t);
}
static int pos_inicio(const char *base) { for (int i = 0; i < n_inicio; i++) if (!strcmp(inicio_lista[i], base)) return i; return -1; }
static int cmp_inicio(const void *a, const void *b) { return ((App *)a)->x - ((App *)b)->x; }
static void le_apps(void) {
    DIR *dir = opendir(dir_apps()); struct dirent *e; char p[512], l[2048];
    le_tela_inicial();
    if (!dir) return;
    while ((e = readdir(dir)) && napps < MAXAPPS) {
        char *ext = strstr(e->d_name, ".desktop"); if (!ext) continue;
        snprintf(p, sizeof p, "%s/%s", dir_apps(), e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        App a = {0}; int esconder = 0, secao = 0; char *v, nome_tr[sizeof a.nome] = "";
        char kn[16] = ""; if (strcmp(idioma_atual(), "pt")) snprintf(kn, sizeof kn, "Name[%s]", idioma_atual());   /* Name[en] */
        while (fgets(l, sizeof l, f)) {
            if (l[0] == '[') { secao = !strncmp(l, "[Desktop Entry]", 15); continue; }
            if (!secao) continue;
            if ((v = chave(l, "Name"))) snprintf(a.nome, sizeof a.nome, "%s", v);
            else if (kn[0] && (v = chave(l, kn))) snprintf(nome_tr, sizeof nome_tr, "%s", v);
            else if ((v = chave(l, "Exec"))) {
                snprintf(a.cmd, sizeof a.cmd, "%s", v); char *pc = strchr(a.cmd, '%'); if (pc) *pc = 0;
            } else if ((v = chave(l, "NoDisplay")) && !strcmp(v, "true")) esconder = 1;
        }
        fclose(f);
        if (nome_tr[0]) snprintf(a.nome, sizeof a.nome, "%s", nome_tr);
        char base[256]; snprintf(base, sizeof base, "%.*s", (int)(ext - e->d_name), e->d_name);
        if (n_inicio >= 0) { int k = pos_inicio(base); if (k < 0) continue; a.x = k; esconder = 0; }   /* x = ordem (até o layout) */
        if (esconder || !a.nome[0] || !a.cmd[0]) continue;
        a.ico = carrega_ico(base); snprintf(a.base, sizeof a.base, "%s", base);
        apps[napps++] = a;
    }
    closedir(dir);
    if (n_inicio >= 0) qsort(apps, napps, sizeof(App), cmp_inicio); else qsort(apps, napps, sizeof(App), cmp);
}
/* ---- tela inicial 3.0 (08/12): relógio grande à esquerda, dock de vidro com os essenciais embaixo ---- */
#define DOCK_CEL 112   /* célula do dock (alvo de toque bem maior que o ícone) */
#define DOCK_ESP 8
#define DOCK_PAD 14
static EstBarra bar; static EstDock dk; static int dock_nomes = 1; static int rel_dx, rel_dy;   /* 3.6: relógio desviado do dock */
static int dock_x, dock_y, dock_w, dock_h;
static char dm_base[64]; static int dm_z = -1;   /* 3.7: pílula do dock aberta (app segurado) e a zona apertada nela */
static int dm_idx(void) { if (!dm_base[0]) return -1; for (int i = 0; i < napps; i++) if (!strcmp(apps[i].base, dm_base)) return i; return -1; }
static int n_atual;                                   /* apps da loja com atualização (instalados/<id>.versao com "*") */
static int chip_x0 = -1, chip_x1, chip_y0, chip_y1;   /* aviso "N atualizações" (toque abre a Loja) */
static int alrm_x0 = -1, alrm_x1, alrm_y0, alrm_y1;   /* próximo alarme do app Relógio (toque abre os Alarmes) */
static void layout(void) {
    est_tela(W, H);
    if (n_inicio >= 0) {   /* 3.6 (F3): dock por interface — posição, alinhamento, célula (dock_cel ou a da grade) */
        EstGrade g; est_grade_layout(&g, W, H, BARRA);
        int pad = conf_le_itf("grade", NULL) ? (g.cw < g.ch ? g.cw : g.ch) : DOCK_CEL;
        est_dock_cfg(&dk, pad > 128 ? 128 : pad);
        static int cel[MAXAPPS][4]; est_dock_layout(&dk, napps, W, H, BARRA, cel);
        dock_x = dk.x; dock_y = dk.y; dock_w = dk.w; dock_h = dk.h;
        for (int i = 0; i < napps; i++) { apps[i].x = cel[i][0]; apps[i].y = cel[i][1]; apps[i].w = cel[i][2]; apps[i].h = cel[i][3]; }
        const char *nm = conf_le_itf("grade_nomes", "auto");
        dock_nomes = !strcmp(nm, "sempre") ? 1 : !strcmp(nm, "nunca") ? 0 : dk.cel >= 64;
        rel_dx = dk.pos == EST_DOCK_ESQ ? dk.x + dk.w : 0; rel_dy = dk.pos == EST_DOCK_CIMA ? dk.y + dk.h - BARRA : 0;
        if (!napps) dock_w = dock_h = 1;   /* dock vazio: continua no modo da tela limpa (relógio) */
        return;
    }
    /* sem a lista da tela inicial: grade com todos (modo antigo) */
    int cols = W >= 700 ? 6 : 4, marg = 16, top = BARRA + 40;
    int bw = (W - marg * (cols + 1)) / cols, bh = 118;
    if (bw > 170) bw = 170;
    int x0 = (W - cols * bw - (cols - 1) * marg) / 2;
    dock_w = 0;
    for (int i = 0; i < napps; i++) {
        apps[i].w = bw; apps[i].h = bh;
        apps[i].x = x0 + (i % cols) * (bw + marg); apps[i].y = top + (i / cols) * (bh + marg);
    }
}
static char loja_prog[96];   /* "i/n Nome" enquanto o lojactl atualiza apps (/tmp/loja-atualizando, 15/12) */
static void conta_atualizacoes(void) {
    { FILE *pf = fopen(RAIZ "/tmp/loja-atualizando", "r"); loja_prog[0] = 0;
      if (pf) { if (fgets(loja_prog, sizeof loja_prog, pf)) loja_prog[strcspn(loja_prog, "\r\n")] = 0; else strcpy(loja_prog, "..."); fclose(pf); } }
    DIR *dp = opendir(RAIZ "/mnt/sd/loja/instalados"); struct dirent *e; char p[300], l[64]; n_atual = 0;
    if (!dp) return;
    while ((e = readdir(dp))) {
        size_t k = strlen(e->d_name);
        if (k < 8 || strcmp(e->d_name + k - 7, ".versao") || !strncmp(e->d_name, "bib-", 4)) continue;
        snprintf(p, sizeof p, RAIZ "/mnt/sd/loja/instalados/%s", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(l, sizeof l, f) && strchr(l, '*')) n_atual++;
        fclose(f);
    }
    closedir(dp);
}
static void ret_arred(double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}
static void hex(const char *s, double a) {
    unsigned v = strtoul(s + 1, NULL, 16);
    cairo_set_source_rgba(cr, ((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a);
}
static void texto(const char *s, double x, double y, double tam, int negrito, int centro, double maxw) {
    cairo_select_font_face(cr, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam);
    cairo_text_extents_t te; cairo_text_extents(cr, s, &te);
    while (maxw > 0 && te.x_advance > maxw && tam > 9) { tam -= 1; cairo_set_font_size(cr, tam); cairo_text_extents(cr, s, &te); }
    cairo_move_to(cr, centro ? x - te.x_advance / 2 : x, y); cairo_show_text(cr, s);
}
static int le_int(const char *p, int padrao) { FILE *f = fopen(p, "r"); int v = padrao; if (f) { if (fscanf(f, "%d", &v) != 1) v = padrao; fclose(f); } return v; }

/* Wi-Fi: -1 = desconectado; 0..4 barras pelo sinal (dBm) publicado pelo vigia-wifi (07/12: antes era um
   popen("iw dev wlan0 link") aqui — com o módulo travado o iw ficava preso no kernel e congelava a barra) */
static int wifi_sinal(void) {
    char e[24], s[16]; est_wifi("estado", e, sizeof e);
    if (strcmp(e, "conectado") || !est_wifi("sinal", s, sizeof s)) return -1;
    int dbm = atoi(s);
    if (dbm <= -100 || dbm >= 0) return -1;
    return dbm > -55 ? 4 : dbm > -65 ? 3 : dbm > -75 ? 2 : 1;
}
/* uso de CPU (%) desde a última leitura de /proc/stat */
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
static void desenha_barra(void);
static int cpu_atual = -1, tecl_atual; static int barra_desenhos; static char barra_sig[200];   /* (teste: redesenhos da barra pelo ciclo) */   /* lidos só no ciclo da barra (barra_atualiza) */
/* teclado aberto? procura o processo no /proc (sem criar processo: antes era "sh -c pidof" a cada 5 s) */
static int pidof_teclado(void) {
    DIR *dp = opendir("/proc"); struct dirent *e; int achou = 0; char p[64], c[32];
    if (!dp) return 0;
    while (!achou && (e = readdir(dp))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(c, sizeof c, f) && (!strncmp(c, "svkbd-mobile-in", 15) || !strncmp(c, "brisa-teclado", 13))) achou = 1;   /* comm: 15 caracteres */
        fclose(f);
    }
    closedir(dp); return achou;
}
static int vol = -1; static time_t vol_ate;
/* volume do amplificador (0..63 no sun4i-codec) em %; delta em passos de 5% */
static int le_volume(const char *cmd) {
    FILE *f = popen(cmd, "r"); char l[160]; int v = -1;
    if (f) { while (fgets(l, sizeof l, f)) { char *p = strchr(l, '['); if (p && strchr(p, '%')) v = atoi(p + 1); } pclose(f); }
    return v;
}
/* volume lembrado entre reinícios (22/12; 23/12: ponto único): quem grava /root/.estacao/volume é só o comando "volume"
   (o S96audio restaura no boot). O alarme do Relógio e os testes usam o amixer direto e não contaminam o arquivo. */
static int volume_cmd(const char *arg) {   /* "volume <arg>" → novo valor (%), -1 se falhar */
    char c[96]; snprintf(c, sizeof c, "VOLUME_SEM_AVISO=1 volume %s 2>/dev/null", arg);
    FILE *f = popen(c, "r"); int v = -1; if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; pclose(f); }
    return v;
}
static void muda_volume(int delta) {   /* delta em % (passos de 5) */
    char a[16]; snprintf(a, sizeof a, "%+d", delta);
    int v = volume_cmd(a); if (v >= 0) vol = v;
    vol_ate = time(NULL) + 3;
}
/* brilho: /sys/class/backlight/backlight (0..max) */
static int brilho_max = -1;
static int brilho(int delta) {
    char p[96] = "/sys/class/backlight/backlight/brightness";
    if (brilho_max < 0) brilho_max = le_int("/sys/class/backlight/backlight/max_brightness", 10);
    int b = le_int(p, -1); if (b < 0) return -1;
    if (delta) {
        b += delta; if (b < 1) b = 1; if (b > brilho_max) b = brilho_max;   /* nunca 0 (tela apagada) */
        FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%d", b); fclose(f); }
        f = fopen("/mnt/sd/brilho", "w"); if (f) { fprintf(f, "%d", b); fclose(f); }   /* lembrado no boot */
    }
    return brilho_max ? 100 * b / brilho_max : 0;
}
/* ---- cortina (29/11): painel rápido que desce da barra ----
 * Abre arrastando o dedo de cima para baixo a partir da barra; fecha arrastando de baixo para cima, ou com um
 * toque fora (a cortina pega o ponteiro enquanto está aberta, até por cima de um app). Atalhos com ícones
 * (acesos = ligados) e brilho/volume em barras deslizantes. */
/* diagnóstico dos gestos: só com /tmp/lancador.debug (29/11) */
static void dbg(const char *fmt, ...) {
    static int on = -1; if (on < 0) on = access("/tmp/lancador.debug", F_OK) == 0;
    if (!on) return;
    FILE *f = fopen("/tmp/lancador-gestos.log", "a"); if (!f) return;
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); fprintf(f, "%ld.%03ld ", (long)t.tv_sec, t.tv_nsec / 1000000);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fclose(f);
}
static Window painelw; static int painel; static cairo_surface_t *supp; static cairo_t *crp;
static int PW = 800;
/* 3.6 (24/12, F3 do docs/36 §10–11): a cortina vem do cortina.h (lista configurável por interface, programas com
   X-Cortina, toque = ação, segurar = ajustes, visual novo); a altura segue o conteúdo */
#define PH (ct.H > 0 ? ct.H : 318)
static int avisos_nl; static void avisos_conta(void); static void publica_estado(void);
static void atualiza_estados(void) { ct_estado(); }
static int tem_cmd(const char *c) { char p[96]; snprintf(p, sizeof p, "/usr/bin/%s", c); return access(p, X_OK) == 0; }

/* ---- avisos não lidos (Brisa Avisos, 22/12): /root/.estacao/avisos.txt (seq<TAB>...) e avisos.lido ("lido até").
   Relido só quando um dos dois muda (stat a cada 10 s, sem processo). ---- */
static int avisos_nl;
static void avisos_conta(void) {
    static struct stat ua, ul; static int lido_uma;
    const char *dir = getenv("AVISOS_DIR"); if (!dir || !*dir) dir = "/root/.estacao";
    char a[300], l[300]; snprintf(a, sizeof a, "%s/avisos.txt", dir); snprintf(l, sizeof l, "%s/avisos.lido", dir);
    struct stat sa = {0}, sl = {0}; int ta = stat(a, &sa) == 0, tl = stat(l, &sl) == 0;
    if (lido_uma && sa.st_mtime == ua.st_mtime && sa.st_size == ua.st_size && sa.st_ino == ua.st_ino
        && sl.st_mtime == ul.st_mtime && sl.st_size == ul.st_size && sl.st_ino == ul.st_ino) return;
    lido_uma = 1; ua = sa; ul = sl; avisos_nl = 0;
    if (!ta) return;
    long lido = tl ? le_int(l, 0) : 0;
    FILE *f = fopen(a, "r"); char b[600];
    while (f && fgets(b, sizeof b, f)) { if (atol(b) > lido) avisos_nl++; while (!strchr(b, '\n') && fgets(b, sizeof b, f)) ; }
    if (f) fclose(f);
}

/* ---- temperatura (22/12, docs/33): /tmp/tempo-agora = "temp<TAB>código<TAB>dia<TAB>cidade<TAB>epoch", escrito pelo app
   Tempo (aberto) ou pelo pedido abaixo. Mostrada ao lado do relógio se tiver menos de 3 h. ---- */
static const char *arq_tempo(void) { const char *a = getenv("TEMPO_AGORA"); return a && *a ? a : "/tmp/tempo-agora"; }
static int tempo_le(int *temp) {
    FILE *f = fopen(arq_tempo(), "r"); char l[200] = ""; if (!f) return 0;
    if (!fgets(l, sizeof l, f)) l[0] = 0;
    fclose(f);
    char *p = l, *c[5]; int k = 0;
    while (k < 5 && p) { c[k++] = p; p = strchr(p, '\t'); if (p) *p++ = 0; }
    if (k < 5 || !c[0][0]) return 0;
    long ep = atol(c[4]); time_t t = time(NULL);
    struct stat st; if (ep <= 0 && !stat(arq_tempo(), &st)) ep = st.st_mtime;
    if (t - ep > 3 * 3600L) return 0;   /* velha: some (sem rede há horas) */
    *temp = atoi(c[0]); return 1;
}
/* processo filho: pede /info/tempo ao Brisa Info (token do /mnt/sd/info.conf, nunca na linha de comando nem em log) e
   grava o tempo-agora. Prazo: 25 s de rede + alarm(45) para o resto (DNS). O lançador ignora SIGCHLD (sem zumbi). */
static void tempo_filho(void) {
    signal(SIGALRM, SIG_DFL); alarm(45);
    if (info_conf()) _exit(1);
    char cam[400] = "/info/tempo", b[300]; snprintf(b, sizeof b, "%s", conf_le("tempo_cidade", ""));   /* lat|lon|nome */
    char *p = b, *la = strsep(&p, "|"), *lo = p ? strsep(&p, "|") : NULL;
    if (la && lo && p && *la && *lo) {
        char n2[300]; size_t k = 0;
        for (const unsigned char *q = (const unsigned char *)p; *q && k + 4 < sizeof n2; q++)
            if (isalnum(*q) || strchr("-_.~", *q)) n2[k++] = *q; else k += snprintf(n2 + k, sizeof n2 - k, "%%%02X", *q);
        n2[k] = 0; snprintf(cam, sizeof cam, "/info/tempo?lat=%.15s&lon=%.15s&nome=%s", la, lo, n2);
    }
    int s = info_abre("GET", cam, NULL, 25); if (s < 0 || info_cabecalho(s, NULL, 0) != 200) _exit(1);
    static char r[65536]; size_t n = 0; ssize_t m;
    while (n + 1 < sizeof r && (m = read(s, r + n, sizeof r - 1 - n)) > 0) n += m;
    r[n] = 0; close(s);
    char cid[128] = ""; long atu = 0; int temp = 0, cod = 0, dia = 1, ok = 0;
    for (char *l = strtok(r, "\n"); l; l = strtok(NULL, "\n")) {
        if (!strncmp(l, "cidade=", 7)) snprintf(cid, sizeof cid, "%s", l + 7);
        else if (!strncmp(l, "atualizado=", 11)) atu = atol(l + 11);
        else if (!strncmp(l, "agora=", 6)) ok = sscanf(l + 6, "%d\t%d\t%d", &temp, &cod, &dia) == 3;
    }
    if (!ok) _exit(1);
    for (char *q = cid; *q; q++) if (*q == '\t') *q = ' ';
    char t[300]; snprintf(t, sizeof t, "%s.novo", arq_tempo());
    FILE *f = fopen(t, "w"); if (!f) _exit(1);
    fprintf(f, "%d\t%d\t%d\t%s\t%ld\n", temp, cod, dia, cid, atu > 0 ? atu : (long)time(NULL)); fclose(f);
    rename(t, arq_tempo()); _exit(0);
}
/* chamado no ciclo de 10 s (sem timer próprio): pede de novo quando o arquivo tem 30 min ou mais; só com o app Tempo
   instalado, o info.conf presente e o Wi-Fi conectado. Falhou: tenta de novo em 5 min. */
static time_t tempo_prox;
static int tempo_pedidos;   /* (teste) quantos pedidos o lançador fez */
static void tempo_talvez(void) {
    time_t t = time(NULL); if (t < tempo_prox) return;
    tempo_prox = t + 300;
    int forca = getenv("LANCADOR_TEMPO") && atoi(getenv("LANCADOR_TEMPO"));
    if (!forca && !tem_cmd("tempo")) return;
    struct stat st;
    if (!stat(arq_tempo(), &st) && st.st_mtime <= t && t - st.st_mtime < 1800) { tempo_prox = st.st_mtime + 1800; return; }
    if (!forca) { char e[24] = ""; est_wifi("estado", e, sizeof e); if (strcmp(e, "conectado")) return; }
    const char *ic = getenv("INFO_CONF"); if (access(ic && *ic ? ic : "/mnt/sd/info.conf", R_OK)) return;
    pid_t p = fork();
    if (p == 0) { if (d) close(ConnectionNumber(d)); tempo_filho(); }
    if (p > 0) { tempo_pedidos++; publica_estado(); }
}
static int arraste_slider = -1;   /* 0 = brilho, 1 = volume, enquanto o dedo arrasta */
static int painel_ap = CT_Z_NADA;  /* zona apertada (realce) */
static void desenha_painel(void) {
    cairo_t *c = crp; char h[16], dt[64]; time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
    static const char *dia[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
    static const char *mes[] = {N_("jan"), N_("fev"), N_("mar"), N_("abr"), N_("mai"), N_("jun"), N_("jul"), N_("ago"), N_("set"), N_("out"), N_("nov"), N_("dez")};
    strftime(h, sizeof h, "%H:%M", &tm); snprintf(dt, sizeof dt, _("%1$s, %2$d %3$s"), _(dia[tm.tm_wday]), tm.tm_mday, _(mes[tm.tm_mon]));
    ct.arraste = arraste_slider;
    cairo_push_group(c);   /* buffer duplo: sem piscar */
    ct_desenha_cairo(c, PW, painel_ap, h, dt);
    cairo_pop_group_to_source(c); cairo_paint(c);
    if (painel) XRaiseWindow(d, painelw);   /* sempre por cima (ver abre_painel) */
    cairo_surface_flush(supp); if (d) XFlush(d);
    publica_estado();
}
static void painel_prepara(void) {   /* lista (pode ter mudado), estados e altura */
    ct_carrega("completa"); ct.W = PW; ct_estado(); ct_layout(PW, H - BARRA);
    if (d && painelw && painel) { XMoveResizeWindow(d, painelw, 0, BARRA, PW, PH); cairo_xlib_surface_set_size(supp, PW, PH); }
}
static void move_painel(int y) { XMoveWindow(d, painelw, 0, y); XFlush(d); }
static void publica_estado(void);
static void abre_painel(void) {
    if (painel) { dbg("abre: já aberta"); return; }
    if (!ct_ligada()) { dbg("abre: cortina desligada (cortina_ligada=0)"); return; }
    painel = 1; painel_ap = CT_Z_NADA; painel_prepara();
    XMoveResizeWindow(d, painelw, 0, BARRA, PW, PH); cairo_xlib_surface_set_size(supp, PW, PH);
    XMapRaised(d, painelw); desenha_painel();   /* sem animação: mais leve */
    /* o Matchbox reempilha as janelas dele depois do toque na barra e a cortina ficava POR BAIXO do app aberto
       (29/11): levanta de novo depois que ele termina */
    XSync(d, False); usleep(120000); XRaiseWindow(d, painelw); XSync(d, False);
    int g = XGrabPointer(d, painelw, True, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    dbg("abre: mapeada, grab=%d (0=ok)", g);
    publica_estado();   /* F3: o teste lê a lista da cortina (ct_publica) */
}
static void fecha_painel(void) {
    if (!painel) return;
    dbg("fecha");
    XUngrabPointer(d, CurrentTime);
    XUnmapWindow(d, painelw); XFlush(d); painel = 0; arraste_slider = -1; painel_ap = CT_Z_NADA; publica_estado();
}
static void executa(const char *cmd);
static void slider_valor(int i, int x, int final) {
    ct_slider(i, x, final); if (i == 1) vol = ct.volume;
    desenha_painel();
}
static void desenha_barra(void); static void desenha_tudo(int apertado);
static void acao_tile_r(int r) {
    if (r & CT_R_CASCA) {   /* tema trocado ou teclado: a casca relê */
        usleep(350000); tema_carrega(); tecl_atual = pidof_teclado(); ct_estado();
        if (!(r & CT_R_FECHA)) { desenha_painel(); desenha_barra(); desenha_tudo(-1); }
    }
    if (r & CT_R_FECHA) fecha_painel();
    else if (painel) desenha_painel();   /* também tira o realce quando nada mudou */
}
static void acao_tile(int t) { acao_tile_r(ct_toque(t, 0)); }
static void acao_tile_longo(int t) { acao_tile_r(ct_toque(t, 1)); }
static int tile_em(int x, int y) { int z = ct_em(x, y); return z >= 0 || z == CT_Z_EDITAR || z == CT_Z_AJUSTES ? z : -1000; }
static int slider_em(int x, int y) { int z = ct_em(x, y); return z == CT_Z_SL0 ? 0 : z == CT_Z_SL1 ? 1 : -1; }
/* barra de status: janela DOCK própria no topo (substitui o matchbox-panel) */
static Window barra; static cairo_surface_t *supb; static cairo_t *crb;
static int vpn_x0 = -1, vpn_x1 = -1;   /* área do cadeado da VPN na barra (px reais) */
static int av_x0 = -1, av_x1 = -1;     /* sino dos avisos não lidos (px reais) */
static int temp_x0 = -1, temp_x1, temp_y0, temp_y1; static char temp_txt[16];   /* temperatura ao lado do relógio */
/* estado para o teste automático (só com LANCADOR_ESTADO): valores e zonas de toque (z id cx cy w h, em px da tela) */
static void publica_estado(void) {
    const char *a = getenv("LANCADOR_ESTADO"); if (!a || !*a) return;
    char t[300]; snprintf(t, sizeof t, "%s.novo", a); FILE *f = fopen(t, "w"); if (!f) return;
    fprintf(f, "origem=0 0\nW=%d\nH=%d\nvolume=%d\ntemp=%s\navisos=%d\npainel=%d\ntempo_pedidos=%d\nbarra_desenhos=%d\nbarra_sig=%s\n", W, H, vol, temp_x0 >= 0 ? temp_txt : "",
            avisos_nl, painel, tempo_pedidos, barra_desenhos, barra_sig);
    if (av_x0 >= 0) fprintf(f, "z 1 %d %d %d %d\n", (av_x0 + av_x1) / 2, BARRA / 2, av_x1 - av_x0, BARRA);
    if (temp_x0 >= 0) fprintf(f, "z 2 %d %d %d %d\n", (temp_x0 + temp_x1) / 2, (temp_y0 + temp_y1) / 2, temp_x1 - temp_x0, temp_y1 - temp_y0);
    fprintf(f, "dois_toques=%d\nmarcado=%d\naberturas=%d\n", est_dois_toques(), mc.item, aberturas);
    /* 3.6 (F3): dock, barra e cortina */
    static const char *POS[] = {"baixo", "cima", "esquerda", "direita"};
    fprintf(f, "dock_lista=%s\ndock_pos=%s\ndock_alinha=%s\ndock_cel=%d\ndock_vidro=%d %d %d %d\ndock_nomes=%d\ndock_filas=%d\n", dock_lista, POS[dk.pos],
            dk.esticado ? "esticado" : "centro", dk.cel, dock_x, dock_y, dock_w, dock_h, dock_nomes, dk.filas);
    if (n_inicio >= 0) for (int i = 0; i < napps; i++) fprintf(f, "dv %s %d %d\n", apps[i].base, apps[i].x + apps[i].w / 2, apps[i].y + apps[i].h / 2);   /* 25/12 (§24): ícones do dock na tela, na ordem */
    fprintf(f, "barra_itens=");
    for (int z = 0; z < 3; z++) { for (int k = 0; k < bar.nzona[z]; k++) fprintf(f, "%s%s", k ? "," : "", EB_ID[bar.zona[z][k]]); fprintf(f, z < 2 ? "|" : "\n"); }
    for (int i = 0; i < bar.nz; i++) fprintf(f, "zb %s %d %d\n", EB_ID[bar.z[i].item], bar.z[i].x0, bar.z[i].x1);
    for (int i = 0; i < napps; i++) fprintf(f, "z %d %d %d %d %d\n", 100 + i, apps[i].x + apps[i].w / 2, apps[i].y + apps[i].h / 2, apps[i].w, apps[i].h);
    fprintf(f, "dock_menu=%s\n", dm_idx() >= 0 ? dm_base : "");   /* 3.7 */
    if (dm_idx() >= 0) for (int i = 0; i < est_nz; i++) if (est_z[i].id >= EST_DM_ESQ && est_z[i].id <= EST_DM_DIR)
        fprintf(f, "z %d %.0f %.0f %.0f %.0f\n", est_z[i].id, est_z[i].x + est_z[i].w / 2, est_z[i].y + est_z[i].h / 2, est_z[i].w - 12, est_z[i].h - 12);
    if (painel) {
        for (int i = 0; i < ct.n; i++) if (ct.b[i].sis >= 0 && !strcmp(CT_SIS[ct.b[i].sis].id, "avisos"))
            fprintf(f, "z 3 %d %d %d %d\n", ct.b[i].x + ct.b[i].w / 2, BARRA + ct.b[i].y + ct.b[i].h / 2, ct.b[i].w, ct.b[i].h);
        ct_publica(f, BARRA);
    }
    fclose(f); rename(t, a);
}
/* dados da barra: só o que ela mostra é lido (item escondido não custa nada) */
static void barra_dados(EstBarraDados *b) {
    memset(b, 0, sizeof *b); b->agora = time(NULL); b->bateria = -1; b->wifi = -1; b->volume = -1; b->cpu = -1;
    struct tm tm; localtime_r(&b->agora, &tm);
    static const char *dia[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
    static const char *mes[] = {N_("jan"), N_("fev"), N_("mar"), N_("abr"), N_("mai"), N_("jun"), N_("jul"), N_("ago"), N_("set"), N_("out"), N_("nov"), N_("dez")};
    snprintf(b->data_txt, sizeof b->data_txt, _("%1$s, %2$d %3$s"), _(dia[tm.tm_wday]), tm.tm_mday, _(mes[tm.tm_mon]));   /* en: "Tue, Dec 15" */
    if (bar.tem[EB_BATERIA]) {
        int cap = le_int("/sys/class/power_supply/axp20x-battery/capacity", -1);
        if (cap >= 0) {
            FILE *f = fopen("/sys/class/power_supply/axp20x-battery/status", "r"); char st[32] = "";
            if (f) { if (!fgets(st, sizeof st, f)) st[0] = 0; fclose(f); }
            b->carregando = !strncmp(st, "Charging", 8); b->cheia = !strncmp(st, "Full", 4);
            b->bateria = b->cheia ? 100 : est_bateria_real(cap);   /* % real (calibrado; o AXP209 para em ~97%) */
            b->tomada = le_int("/sys/class/power_supply/axp20x-usb/online", 0) || le_int("/sys/class/power_supply/axp20x-ac/online", 0);
        }
    }
    if (bar.tem[EB_WIFI]) b->wifi = wifi_sinal();
    b->vpn = bar.tem[EB_VPN] && access("/sys/class/net/ppp0", F_OK) == 0;
    b->avisos = bar.tem[EB_AVISOS] ? avisos_nl : 0;
    if (bar.tem[EB_TEMP]) { int tp; if (tempo_le(&tp)) { b->temp_ok = 1; b->temp = tp; } }
    b->vol_osd = vol_ate > b->agora && vol >= 0;
    if (b->vol_osd) b->volume = vol;
    else if (bar.tem[EB_VOLUME]) { int v = le_int(getenv("VOLUME_ARQ") && *getenv("VOLUME_ARQ") ? getenv("VOLUME_ARQ") : "/root/.estacao/volume", -1); b->volume = v >= 0 ? v : vol; }
    b->teclado = tecl_atual;
    if (bar.tem[EB_MEMORIA]) {
        FILE *f = fopen("/proc/meminfo", "r"); long mt = 0, ma = 0; char l[128];
        if (f) { while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &mt); sscanf(l, "MemAvailable: %ld", &ma); } fclose(f); }
        b->ram_mb = mt ? (int)(ma / 1024) : 0; b->cpu = cpu_atual;
        if (W < 600) b->ram_mb = 0, b->cpu = -1;   /* retrato: RAM e CPU somem (como antes) */
    }
}
static void desenha_barra(void) {
    cairo_t *salvo = cr; cr = crb;
    EstBarraDados bd; barra_dados(&bd);
    EstBarra b2 = bar;   /* o "Vol N%" dos botões físicos aparece por 3 s mesmo sem o item volume na barra */
    if (bd.vol_osd && !b2.tem[EB_VOLUME]) { memmove(&b2.zona[2][1], &b2.zona[2][0], sizeof(int) * b2.nzona[2]); b2.zona[2][0] = EB_VOLUME; b2.nzona[2]++; b2.tem[EB_VOLUME] = 1; }
    est_barra_desenha(cr, W, BARRA, &b2, &bd);
    memcpy(bar.z, b2.z, sizeof bar.z); bar.nz = b2.nz;
    av_x0 = av_x1 = vpn_x0 = vpn_x1 = -1;
    for (int i = 0; i < bar.nz; i++) {
        if (bar.z[i].item == EB_AVISOS) { av_x0 = bar.z[i].x0; av_x1 = bar.z[i].x1; }
        if (bar.z[i].item == EB_VPN) { vpn_x0 = bar.z[i].x0; vpn_x1 = bar.z[i].x1; }
    }
    cairo_surface_flush(supb); if (d) XFlush(d);
    cr = salvo; publica_estado();
}
/* texto com sombra (legível sobre qualquer papel de parede) */
static double texto_sombra(const char *s_, double x, double y, double tam, int negrito, int alinh, double alfa) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(cr, s_, &te);
    double x0 = alinh == 1 ? x - te.x_advance / 2 : alinh == 2 ? x - te.x_advance : x;
    cairo_set_source_rgba(cr, 0, 0, 0, 0.35 * alfa); cairo_move_to(cr, x0 + 1, y + 2); cairo_show_text(cr, s_);
    cairo_set_source_rgba(cr, 1, 1, 1, alfa); cairo_move_to(cr, x0, y); cairo_show_text(cr, s_);
    return te.x_advance;
}
/* redesenha a barra só quando algo que ela mostra mudou (cada redesenho custa X + GPU) */
static void barra_atualiza(int forca) {
    static char ant[200]; char sig[200];
    if (bar.tem[EB_MEMORIA]) cpu_atual = cpu_uso();
    if (bar.tem[EB_TECLADO]) tecl_atual = pidof_teclado();
    if (bar.tem[EB_AVISOS]) avisos_conta();
    time_t t = time(NULL); struct tm *tm = localtime(&t);
    long ma = 0; char l[128]; FILE *f;
    if (bar.tem[EB_MEMORIA] && (f = fopen("/proc/meminfo", "r"))) { while (fgets(l, sizeof l, f)) sscanf(l, "MemAvailable: %ld", &ma); fclose(f); }
    char st[16] = "";
    if (bar.tem[EB_BATERIA] && (f = fopen("/sys/class/power_supply/axp20x-battery/status", "r"))) { if (!fgets(st, sizeof st, f)) st[0] = 0; fclose(f); }
    /* 22/12 (L12): só o que a barra mostra (carregando / cheia). Com o carregador e a bateria em ~98% o AXP alterna
       "Not charging" ↔ "Discharging" a cada poucos segundos, e cada troca redesenhava a barra */
    snprintf(st, sizeof st, "%c", !strncmp(st, "Charging", 8) ? 'C' : !strncmp(st, "Full", 4) ? 'F' : '-');
    int tp = -999; if (bar.tem[EB_TEMP]) tempo_le(&tp);
    snprintf(sig, sizeof sig, "%d|%d:%d|%d|%s|%d%d|%d|%d|%d|%ld|%d|%d|%d|%d", avisos_nl, tm->tm_hour, tm->tm_min,
             bar.tem[EB_BATERIA] ? le_int("/sys/class/power_supply/axp20x-battery/capacity", -1) : -1, st,
             bar.tem[EB_BATERIA] ? le_int("/sys/class/power_supply/axp20x-usb/online", 0) : 0, bar.tem[EB_BATERIA] ? le_int("/sys/class/power_supply/axp20x-ac/online", 0) : 0,
             bar.tem[EB_WIFI] ? wifi_sinal() : 0, bar.tem[EB_VPN] && access("/sys/class/net/ppp0", F_OK) == 0, vol_ate > t ? vol : -1, ma / 1024 / 8,
             bar.tem[EB_MEMORIA] ? cpu_atual / 10 : 0, tecl_atual, T.escuro, tp);
    /* 22/12 (L12 do lancador-teste): RAM e CPU entram na assinatura em faixas (8 MB, 10%): com o valor exato a barra
       era redesenhada a cada 10 s em repouso (~50 ms de CPU no A13, 13 tiques em 25 s); o número mostrado é o da hora */
    if (forca || strcmp(sig, ant)) { snprintf(ant, sizeof ant, "%s", sig); snprintf(barra_sig, sizeof barra_sig, "%s", sig); barra_desenhos++; desenha_barra(); }
}
static void desenha_app(int i, int apertado) {
    App *a = &apps[i]; int marc = est_marcado(&mc, i);
    if (dock_w) {   /* no dock: célula de vidro só quando apertada (ou marcada pelo 1º toque, 3.5) */
        if (apertado || marc) { cairo_set_source_rgba(cr, 1, 1, 1, marc ? 0.30 : 0.22); ret_arred(a->x, a->y, a->w, a->h, 18); cairo_fill(cr); }
        if (marc) { cairo_set_source_rgba(cr, 1, 1, 1, 0.95); cairo_set_line_width(cr, 2.5); ret_arred(a->x + 1.25, a->y + 1.25, a->w - 2.5, a->h - 2.5, 17); cairo_stroke(cr); }
        /* 3.6: ícone = clamp(min(w, h − rótulo) × 0,62, 28, 60); com a célula de 112 fica igual (60 px, 8 do topo) */
        double rot = dock_nomes ? 24 : 0, is = fmin(a->w * 0.6, a->h - rot - 8); if (a->w >= 100) is = 60;
        if (is > 60) is = 60;
        if (is < 28) is = 28;
        if (a->ico) {
            int iw = cairo_image_surface_get_width(a->ico), ih = cairo_image_surface_get_height(a->ico);
            double esc = is / (iw > ih ? iw : ih), iy = a->w >= 100 && dock_nomes ? 8 : (a->h - rot - is) / 2;
            cairo_save(cr); cairo_translate(cr, a->x + (a->w - iw * esc) / 2, a->y + iy); cairo_scale(cr, esc, esc);
            cairo_set_source_surface(cr, a->ico, 0, 0); cairo_paint(cr); cairo_restore(cr);
        }
        if (!dock_nomes) return;
        cairo_set_source_rgba(cr, 1, 1, 1, 1); est_rotulo(cr, a->nome, a->x + a->w / 2.0, a->y + a->h - 12, a->w - 8, 13, 1, 1);
        return;
    }
    /* grade antiga (sem lista da tela inicial) */
    est_cartao(cr, a->x, a->y, a->w, a->h, apertado || marc);
    if (marc) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2.5); ret_arred(a->x + 1.25, a->y + 1.25, a->w - 2.5, a->h - 2.5, 12); cairo_stroke(cr); }
    if (a->ico) {
        int iw = cairo_image_surface_get_width(a->ico), ih = cairo_image_surface_get_height(a->ico);
        double esc = 64.0 / (iw > ih ? iw : ih);
        cairo_save(cr); cairo_translate(cr, a->x + (a->w - iw * esc) / 2, a->y + 12); cairo_scale(cr, esc, esc);
        cairo_set_source_surface(cr, a->ico, 0, 0); cairo_paint(cr); cairo_restore(cr);
    }
    est_cor(cr, T.texto, 1); texto(a->nome, a->x + a->w / 2.0, a->y + a->h - 14, 14, 1, 1, a->w - 10);
}
/* relógio grande, data por extenso e aviso de atualizações */
static int ult_minuto = -1;
static void desenha_relogio(void) {
    time_t t = time(NULL); struct tm *tm = localtime(&t); char s_[80];
    static const char *dia[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"), N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
    static const char *mes[] = {N_("janeiro"), N_("fevereiro"), N_("março"), N_("abril"), N_("maio"), N_("junho"), N_("julho"), N_("agosto"), N_("setembro"), N_("outubro"), N_("novembro"), N_("dezembro")};
    ult_minuto = tm->tm_hour * 60 + tm->tm_min;
    double x = 40 + rel_dx, y = BARRA + 96 + rel_dy;
    strftime(s_, sizeof s_, "%H:%M", tm); double rw = texto_sombra(s_, x - 3, y, 72, 1, 0, 1);
    {   /* temperatura (22/12): ao lado do relógio; tocar abre o Tempo */
        int tp; temp_x0 = -1;
        if (tempo_le(&tp)) {
            snprintf(temp_txt, sizeof temp_txt, "%d°C", tp);
            double tx = x - 3 + rw + 18, tw = texto_sombra(temp_txt, tx, y - 6, 30, 0, 0, 0.92);
            temp_x0 = (int)tx - 12; temp_x1 = (int)(tx + tw + 12); temp_y0 = (int)y - 56; temp_y1 = (int)y + 10;
        }
    }
    snprintf(s_, sizeof s_, _("%1$s, %2$d de %3$s"), _(dia[tm->tm_wday]), tm->tm_mday, _(mes[tm->tm_mon]));   /* en: "Tuesday, December 15" */
    texto_sombra(s_, x, y + 34, 19, 0, 0, 0.92);
    chip_x0 = -1; alrm_x0 = -1;
    {   /* próximo alarme (publicado pelo despertador do app Relógio): "epoch<TAB>HH:MM<TAB>rótulo" */
        FILE *f = tem_cmd("relogio") ? fopen("/tmp/proximo-alarme", "r") : NULL; char l[160] = "";
        if (f) { if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); }
        char *h = strchr(l, '\t'), *r = h ? strchr(h + 1, '\t') : NULL; long ep = atol(l);
        if (h && r && ep > t && ep - t < 7 * 86400L) {
            *r++ = 0; r[strcspn(r, "\r\n")] = 0; h++;
            char rot[120]; struct tm ta; time_t e = ep; localtime_r(&e, &ta);
            static const char *dc[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
            const char *q = (ta.tm_yday == tm->tm_yday) ? "" : (ep - t < 2 * 86400L && ta.tm_wday == (tm->tm_wday + 1) % 7) ? _("amanhã") : _(dc[ta.tm_wday]);
            snprintf(rot, sizeof rot, "%s%s%s%s%s", q, q[0] && q[strlen(q) - 1] != ' ' ? " " : "", h, r[0] ? " · " : "", r);
            cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(cr, 13 * EST_FONTE);
            cairo_text_extents_t te; cairo_text_extents(cr, rot, &te);
            double cw = te.x_advance + 54; if (cw > 330) cw = 330;
            double cy = y + 56;
            cairo_set_source_rgba(cr, 0, 0, 0, 0.25); ret_arred(x + 1, cy + 2, cw, 38, 19); cairo_fill(cr);
            est_cor(cr, "#e07a2e", 0.95); ret_arred(x, cy, cw, 38, 19); cairo_fill(cr);
            est_glifo(cr, "sino", x + 22, cy + 19, 18, "#ffffff", 1);
            cairo_set_source_rgb(cr, 1, 1, 1); cairo_save(cr); cairo_rectangle(cr, x + 38, cy, cw - 50, 38); cairo_clip(cr);
            cairo_move_to(cr, x + 38, cy + 24); cairo_show_text(cr, rot); cairo_restore(cr);
            alrm_x0 = (int)x - 8; alrm_x1 = (int)(x + cw + 4); alrm_y0 = (int)cy - 8; alrm_y1 = (int)cy + 46;
            x += cw + 10;
        }
    }
    if (n_atual > 0 || loja_prog[0]) {   /* pílula verde: toque abre a Loja em Atualizações; azul = atualizando agora */
        char r[96], nn[12] = ""; const char *nm = loja_prog;
        if (loja_prog[0]) {   /* "i/n Nome" → "Atualizando i/n: Nome" */
            const char *sp = strchr(loja_prog, ' '); size_t k = sp ? (size_t)(sp - loja_prog) : 0;
            if (k && k < sizeof nn) { memcpy(nn, loja_prog, k); nn[k] = 0; nm = sp + 1; }
            if (nn[0]) snprintf(r, sizeof r, _("Atualizando %s: %.40s"), nn, nm); else snprintf(r, sizeof r, "%s", _("Atualizando apps..."));
        } else snprintf(r, sizeof r, _n("%d atualização na Loja", "%d atualizações na Loja", n_atual), n_atual);
        cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(cr, 13 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(cr, r, &te);
        double cw = te.x_advance + 58, cy = y + 56;
        cairo_set_source_rgba(cr, 0, 0, 0, 0.25); ret_arred(x + 1, cy + 2, cw, 38, 19); cairo_fill(cr);
        if (loja_prog[0]) est_cor(cr, T.destaque, 0.95); else est_cor(cr, T.ok, 0.95);
        ret_arred(x, cy, cw, 38, 19); cairo_fill(cr);
        /* setas circulares */
        cairo_set_source_rgb(cr, 1, 1, 1); cairo_set_line_width(cr, 2.2); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        double ax = x + 22, ay = cy + 19; cairo_new_path(cr); cairo_arc(cr, ax, ay, 8, -M_PI * 0.15, M_PI * 1.25); cairo_stroke(cr);
        double ex = ax + 8 * cos(-M_PI * 0.15), ey = ay + 8 * sin(-M_PI * 0.15);
        cairo_move_to(cr, ex - 5, ey - 2); cairo_line_to(cr, ex + 1, ey + 3); cairo_line_to(cr, ex + 4, ey - 4); cairo_stroke(cr);
        cairo_move_to(cr, x + 40, cy + 24); cairo_show_text(cr, r);
        chip_x0 = (int)x - 8; chip_x1 = (int)(x + cw + 8); chip_y0 = (int)cy - 8; chip_y1 = (int)cy + 46;
    }
}
static void desenha_dock(void) {
    if (!dock_w || !napps) return;
    cairo_set_source_rgba(cr, 0, 0, 0, 0.18); ret_arred(dock_x, dock_y + 3, dock_w, dock_h, 26); cairo_fill(cr);
    cairo_set_source_rgba(cr, T.escuro ? 0.06 : 0.10, T.escuro ? 0.09 : 0.15, T.escuro ? 0.13 : 0.22, 0.62);
    ret_arred(dock_x, dock_y, dock_w, dock_h, 26); cairo_fill(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.16); cairo_set_line_width(cr, 1);
    ret_arred(dock_x + 0.5, dock_y + 0.5, dock_w - 1, dock_h - 1, 25.5); cairo_stroke(cr);
}
/* SIGHUP (lojactl ao instalar/remover, definir-fundo): relê fundo e apps */
static void recarrega_apps(void) {
    for (int i = 0; i < napps; i++) if (apps[i].ico) cairo_surface_destroy(apps[i].ico);
    napps = 0; le_apps(); layout();
}
static void desenha_tudo(int apertado) {
    cairo_push_group(cr);   /* buffer duplo: sem piscar */
    if (fundo) { cairo_set_source_surface(cr, fundo, 0, 0); cairo_paint(cr); }
    else est_fundo(cr, W, H);
    if (dock_w) { desenha_relogio(); desenha_dock(); }
    for (int i = 0; i < napps; i++) desenha_app(i, i == apertado || i == dm_idx());
    zonas_limpa();
    if (dock_w && dm_idx() >= 0) { App *a = &apps[dm_idx()];   /* 3.7: pílula do dock (segurar o ícone) */
        est_dock_menu_desenha(cr, a->base, dm_idx(), napps, a->x, a->y, a->w, a->h, W, H, dk.pos == EST_DOCK_ESQ || dk.pos == EST_DOCK_DIR, BARRA); }
    else dm_base[0] = 0;
    if (mc.item >= 0 && mc.item < napps && est_dois_toques()) {   /* 3.5: dica acima do app marcado */
        App *a = &apps[mc.item]; const char *t = _("toque de novo para abrir");
        cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(cr, 13 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(cr, t, &te);
        double pw = te.x_advance + 28, ph = 30, px = a->x + a->w / 2.0 - pw / 2, py = (dock_w ? dock_y : a->y) - ph - 8;
        if (px > W - 8 - pw) px = W - 8 - pw;
        if (px < 8) px = 8;
        est_cor(cr, T.destaque, 0.96); ret_arred(px, py, pw, ph, ph / 2); cairo_fill(cr);
        cairo_set_source_rgba(cr, 1, 1, 1, 1); cairo_move_to(cr, px + 14, py + ph / 2 + te.height / 2 - 1); cairo_show_text(cr, t);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    cairo_surface_flush(sup); if (d) XFlush(d);
    publica_estado();
}
static void desenha(void) {
    if (recarregar) { recarregar = 0; tema_carrega(); idioma_confere(); est_barra_le(&bar, "completa"); if (painel) painel_prepara(); carrega_fundo(); est_marca_limpa(&mc); est_dois_toques_rele(); recarrega_apps(); conta_atualizacoes();
                      if (d && tem_cmd("despertador")) executa("despertador"); }   /* alarmes do Relógio (sai na hora se já roda) */
    desenha_tudo(-1);
}
static void executa(const char *cmd) {
    est_executa(cmd);   /* fork duplo: sem zumbis (28/11) */
}
/* 3.5: abre um app da tela inicial (teste: LANCADOR_ABRE_LOG anota em vez de abrir) */
static void abre_cmd(const char *cmd) {
    const char *lg = getenv("LANCADOR_ABRE_LOG"); aberturas++;
    if (lg && *lg) { FILE *f = fopen(lg, "a"); if (f) { fprintf(f, "%s\n", cmd); fclose(f); } publica_estado(); }
    else executa(cmd);
}
int main(void) {
    signal(SIGCHLD, SIG_IGN); signal(SIGHUP, sig_hup); signal(SIGUSR1, sig_usr1);
    if (getenv("LANCADOR_PNG")) {   /* pré-visualização sem X: tela inicial + barra num PNG */
        W = getenv("LANCADOR_W") ? atoi(getenv("LANCADOR_W")) : 800; H = getenv("LANCADOR_H") ? atoi(getenv("LANCADOR_H")) : 480;   /* retrato: 480x800 */
        PW = W; tema_carrega(); idioma_inicia("lancador"); est_barra_le(&bar, "completa"); le_apps(); conta_atualizacoes(); layout();
        cairo_surface_t *tudo = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
        sup = cairo_surface_create_for_rectangle(tudo, 0, 0, W, H); cr = cairo_create(sup);
        recarregar = 0; carrega_fundo(); desenha_tudo(getenv("LANCADOR_APERTA") ? atoi(getenv("LANCADOR_APERTA")) : -1);
        supb = cairo_surface_create_for_rectangle(tudo, 0, 0, W, BARRA); crb = cairo_create(supb);
        cpu_atual = 3; tecl_atual = 0; desenha_barra();
        cairo_surface_write_to_png(tudo, getenv("LANCADOR_PNG"));
        if (getenv("LANCADOR_PAINEL")) {   /* prévia da cortina (19/12) */
            painel_prepara(); ct.brilho = 60; ct.volume = 40;
            supp = cairo_image_surface_create(CAIRO_FORMAT_RGB24, PW, PH); crp = cairo_create(supp);
            desenha_painel(); cairo_surface_write_to_png(supp, getenv("LANCADOR_PAINEL"));
        }
        return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    /* tema carregado já na abertura (08/12): antes só no 1º desenho (Expose); no boot o Expose demorava > 5 s, a barra
       redesenhava antes com as cores do tema nulas e o lançador caía (SIGSEGV em est_cor, tela preta sem ícones) */
    tema_carrega(); idioma_inicia("lancador"); est_barra_le(&bar, "completa");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    le_apps(); layout();
    XSetWindowAttributes at; at.background_pixel = WhitePixel(d, scr);
    win = XCreateWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWBackPixel, &at);
    Atom tipo = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False), desk = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
    XChangeProperty(d, win, tipo, XA_ATOM, 32, PropModeReplace, (unsigned char *)&desk, 1);
    XStoreName(d, win, "Lancador");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask);
    XMapWindow(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    est_redesenha_todas(d);   /* 23/12 (docs/34 §10): troca de interface → os apps abertos voltam ao tema da Completa na hora */
    {   /* barra DOCK no topo, com strut (o WM não cobre essa faixa) */
        XSetWindowAttributes ab; ab.background_pixel = BlackPixel(d, scr);
        barra = XCreateWindow(d, RootWindow(d, scr), 0, 0, W, BARRA, 0, CopyFromParent, InputOutput, CopyFromParent, CWBackPixel, &ab);
        Atom dock = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False);
        XChangeProperty(d, barra, tipo, XA_ATOM, 32, PropModeReplace, (unsigned char *)&dock, 1);
        long strut[12] = {0, 0, BARRA, 0, 0, 0, 0, 0, 0, W - 1, 0, 0};
        XChangeProperty(d, barra, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 12);
        XChangeProperty(d, barra, XInternAtom(d, "_NET_WM_STRUT", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 4);
        XStoreName(d, barra, "Barra");
        XSelectInput(d, barra, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask);
        XMapWindow(d, barra);
        supb = cairo_xlib_surface_create(d, barra, DefaultVisual(d, scr), W, BARRA); crb = cairo_create(supb);
        XSetWindowAttributes ap; ap.override_redirect = True; ap.background_pixel = BlackPixel(d, scr);
        PW = W;
        painelw = XCreateWindow(d, RootWindow(d, scr), 0, BARRA, PW, PH, 0, CopyFromParent, InputOutput, CopyFromParent,
                                CWOverrideRedirect | CWBackPixel, &ap);
        XSelectInput(d, painelw, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask);
        supp = cairo_xlib_surface_create(d, painelw, DefaultVisual(d, scr), PW, PH); crp = cairo_create(supp);
        /* brilho salvo no SD */
        int bs = le_int("/mnt/sd/brilho", -1);
        if (bs > 0) { FILE *f = fopen("/sys/class/backlight/backlight/brightness", "w"); if (f) { fprintf(f, "%d", bs); fclose(f); } }
    }
    {   /* botões físicos de volume (LRADC) */
        KeyCode kup = XKeysymToKeycode(d, XF86XK_AudioRaiseVolume), kdn = XKeysymToKeycode(d, XF86XK_AudioLowerVolume), khome = XKeysymToKeycode(d, XF86XK_HomePage);
        unsigned mods[] = {0, Mod2Mask, LockMask, Mod2Mask | LockMask};
        for (int m = 0; m < 4; m++) {
            if (kup) XGrabKey(d, kup, mods[m], RootWindow(d, scr), True, GrabModeAsync, GrabModeAsync);
            if (kdn) XGrabKey(d, kdn, mods[m], RootWindow(d, scr), True, GrabModeAsync, GrabModeAsync);
            if (khome) XGrabKey(d, khome, mods[m], RootWindow(d, scr), True, GrabModeAsync, GrabModeAsync);
        }
    }
    int sel = -1, barra_x = -1, barra_y = 0, p_y0 = 0, p_x0 = 0, p_arrastou = 0, p_tile = -1000, p_slider = -1, p_dentro = 0, sel_rolou = 0; Time p_t0 = 0; XEvent e;
    for (;;) {
        /* a cada 10 s: barra (só se mudou), relógio da tela inicial (só na virada do minuto) e cortina aberta */
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            time_t ag = time(NULL); struct timeval tv = {painel ? 5 : 10, 0};
            if (vol_ate > ag && vol_ate - ag + 1 < tv.tv_sec) tv.tv_sec = vol_ate - ag + 1;   /* some o "Vol" na hora */
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0) {   /* só no tempo esgotado */
                barra_atualiza(0); tempo_talvez();
                time_t t = time(NULL); struct tm *tm = localtime(&t);
                if (mc.item >= 0 && time(NULL) - mc_t >= 8) { est_marca_limpa(&mc); desenha_tudo(-1); }   /* 3.5: marca esquecida */
                else if (dock_w && tm->tm_hour * 60 + tm->tm_min != ult_minuto) { conta_atualizacoes(); desenha_tudo(-1); }
                if (painel && arraste_slider < 0) { static Cortina ant; static int min_ant = -1; time_t tt = time(NULL); int mi = (int)(tt / 60);   /* F3: redesenha só se o estado ou o minuto mudou */
                    memcpy(&ant, &ct, sizeof ct); atualiza_estados(); if (memcmp(&ant, &ct, sizeof ct) || mi != min_ant) { min_ant = mi; desenha_painel(); } }
            }
            if (recarregar) { desenha(); desenha_barra(); if (painel) desenha_painel(); }
            if (mostrar_volume) { mostrar_volume = 0; int v = le_volume("amixer get 'Power Amplifier' 2>/dev/null"); if (v >= 0) vol = v; vol_ate = time(NULL) + 3; desenha_barra();   /* quem gravou foi o "volume" */ if (painel) desenha_painel(); }
        }
        XNextEvent(d, &e);
        if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XF86XK_AudioRaiseVolume) muda_volume(5); else if (k == XF86XK_AudioLowerVolume) muda_volume(-5);
            else if (k == XF86XK_HomePage) { fecha_painel(); executa("alternador"); }   /* 2º Home fecha o alternador */
            if (painel) desenha_painel();
            desenha_barra(); continue;
        }
        if (e.type == Expose && e.xexpose.count == 0) {
            if (e.xany.window == barra) barra_atualiza(1); else if (e.xany.window == painelw) desenha_painel(); else desenha();
            continue;
        }
        /* ---- cortina aberta: o painel pegou o ponteiro (os eventos vêm todos para ele) ---- */
        if (e.type == ButtonPress || e.type == ButtonRelease)
            dbg("%s b%d jan=%s x=%d y=%d yroot=%d painel=%d barra_x=%d", e.type == ButtonPress ? "aperta" : "solta", e.xbutton.button,
                e.xany.window == barra ? "barra" : e.xany.window == win ? "inicio" : e.xany.window == painelw ? "cortina" : "outra",
                e.xbutton.x, e.xbutton.y, e.xbutton.y_root, painel, barra_x);
        if (painel && (e.type == ButtonPress || e.type == ButtonRelease || e.type == MotionNotify)) {
            if (e.type != MotionNotify && e.xbutton.button != 1) continue;   /* clique direito do toque longo: ignora */
            int x = e.type == MotionNotify ? e.xmotion.x : e.xbutton.x, y = e.type == MotionNotify ? e.xmotion.y : e.xbutton.y;
            if (e.xany.window != painelw) {   /* coordenadas de outra janela nossa: converte */
                Window f; XTranslateCoordinates(d, e.xany.window, painelw, x, y, &x, &y, &f);
            }
            if (e.type == ButtonPress) {
                if (x < 0 || y < 0 || x >= PW || y >= PH) { fecha_painel(); continue; }   /* toque fora */
                p_y0 = y; p_x0 = x; p_arrastou = 0; p_tile = tile_em(x, y); p_dentro = 1; p_t0 = e.xbutton.time;
                /* sobre uma barra deslizante: o 1º movimento decide (lateral = valor; para cima = fechar) */
                p_slider = slider_em(x, y); arraste_slider = -1;
                if (p_tile != -1000 && p_slider < 0) { painel_ap = p_tile; desenha_painel(); }   /* realce na hora */
            } else if (e.type == MotionNotify) {
                while (XCheckTypedEvent(d, MotionNotify, &e)) ;
                /* só vale o gesto que COMEÇOU com um toque dentro da cortina: o dedo que acabou de abrir ainda se
                   move e, com o p_y0 do gesto anterior, a cortina fechava sozinha 2 ms depois de abrir (29/11) */
                if (!p_dentro) continue;
                if (arraste_slider >= 0) { slider_valor(arraste_slider, x, 0); continue; }
                if (p_slider >= 0 && !p_arrastou) {
                    int dx = abs(x - p_x0), dy = y - p_y0;
                    if (dx > 10 && dx >= abs(dy)) { arraste_slider = p_slider; p_slider = -1; slider_valor(arraste_slider, x, 0); continue; }
                    if (dy < -10 && abs(dy) > dx) p_slider = -1;   /* vertical: vira gesto de fechar */
                }
                if (y - p_y0 < -40) { p_arrastou = 1; fecha_painel(); }   /* arrastou para cima: fecha */
                else if (abs(y - p_y0) > 14) p_arrastou = 1;
            } else {
                if (!p_dentro) continue;   /* soltou o dedo que abriu a cortina */
                p_dentro = 0;
                if (arraste_slider >= 0) { slider_valor(arraste_slider, x, 1); arraste_slider = -1; continue; }
                if (p_slider >= 0 && !p_arrastou) { slider_valor(p_slider, x, 1); p_slider = -1; continue; }   /* toque na barra */
                p_slider = -1;
                if (painel_ap != CT_Z_NADA) { painel_ap = CT_Z_NADA; if (p_arrastou || p_tile != tile_em(x, y)) desenha_painel(); }
                if (!p_arrastou && p_tile != -1000 && p_tile == tile_em(x, y)) {
                    if (e.xbutton.time - p_t0 >= 450) acao_tile_longo(p_tile); else acao_tile(p_tile);
                }
                p_tile = -1000;
            }
            continue;
        }
        /* ---- barra: ⊞ = menu iniciar, ⌨ = teclado, cadeado = VPN (toque); arrastar para baixo = cortina.
           Na tela inicial a faixa logo abaixo da barra também vale (a borda de cima do touch é imprecisa) ---- */
        int na_barra = e.xany.window == barra || (e.xany.window == win && e.type != MotionNotify && e.xbutton.y < BARRA + (dock_w && dk.pos == EST_DOCK_CIMA ? 4 : 22));
        if (e.type == ButtonPress && na_barra) { barra_x = e.xbutton.x; barra_y = e.xbutton.y_root; continue; }
        if (e.type == MotionNotify && barra_x >= 0) {
            while (XCheckTypedEvent(d, MotionNotify, &e)) ;
            if (e.xmotion.y_root - barra_y > 30) { barra_x = -1; p_dentro = 0; p_slider = -1; abre_painel(); }   /* puxou para baixo */
            continue;
        }
        if (e.type == ButtonRelease && barra_x >= 0) {
            /* o movimento sobre a barra (janela DOCK) não chega: o Matchbox segura o ponteiro e só repassa o apertar
               e o soltar. O gesto vale pela diferença entre o apertar e o soltar (29/11) */
            if (e.xbutton.y_root - barra_y > 30) { barra_x = -1; p_dentro = 0; p_slider = -1; abre_painel(); continue; }
            int xr = e.xbutton.x;
            /* 4 = hora/data da barra (abre o Calendário, se instalado) */
            /* 3.6 (F3): itens da barra configurável (zonas do est_barra_desenha) */
            int ta = est_barra_item_em(&bar, barra_x), tb = est_barra_item_em(&bar, xr);
            if (ta < 0 && barra_x < 64) ta = EB_MENU;   /* canto esquerdo: sempre o menu, como antes */
            if (tb < 0 && xr < 64) tb = EB_MENU;
            if (ta >= 0 && ta == tb) {
                if (ta == EB_MENU) executa("menu-iniciar");
                else if (ta == EB_TECLADO) { executa("teclado"); usleep(300000); tecl_atual = pidof_teclado(); desenha_barra(); }
                else if (ta == EB_VPN) executa("vpn-fortinet");
                else if (ta == EB_AVISOS) executa("avisos");
                else if (ta == EB_TEMP && tem_cmd("tempo")) executa("tempo");
                else if (ta == EB_WIFI) executa("configuracoes wifi");
                else if (ta == EB_BATERIA) executa("configuracoes energia");
                else if (ta == EB_VOLUME) executa("configuracoes som");
                else if ((ta == EB_DATA || ta == EB_RELOGIO) && tem_cmd(ta == EB_DATA ? "calendario" : "relogio")) executa(ta == EB_DATA ? "calendario" : "relogio");
                else if ((ta == EB_DATA || ta == EB_RELOGIO) && tem_cmd("calendario")) executa("calendario");
                else if ((ta == EB_DATA || ta == EB_RELOGIO) && tem_cmd("relogio")) executa("relogio");
            }
            barra_x = -1; continue;
        }
        else if (e.type == ConfigureNotify && e.xany.window == win && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); layout();
            carrega_fundo();   /* 19/12: o papel de parede é recortado (cover) para o tamanho novo; antes ficava o de 800x480 */
        } else if (e.type == ButtonPress && e.xbutton.button == 3 && sel >= 0 && sel < 1000 && dock_w && !sel_rolou) {
            /* 3.7: o brisa-texto manda o botão 3 com o dedo ainda na tela (segurar 0,7 s): abre a pílula do dock já */
            snprintf(dm_base, sizeof dm_base, "%s", apps[sel].base); dm_z = -1; sel = -1; est_marca_limpa(&mc); desenha_tudo(-1);
        } else if (e.type == ButtonPress && e.xbutton.button == 1 && dm_base[0]) {   /* 3.7: pílula aberta: só ela responde */
            dm_z = zona_em(e.xbutton.x, e.xbutton.y);
            if (dm_z < EST_DM_ESQ || dm_z > EST_DM_DIR) { dm_z = -1; dm_base[0] = 0; desenha_tudo(-1); }   /* toque fora: fecha (e só fecha) */
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && dm_z >= 0) {
            int z = zona_em(e.xbutton.x, e.xbutton.y), fechar = 0;
            if (z == dm_z) { char b[64]; snprintf(b, sizeof b, "%s", dm_base);
                if (est_dock_menu_acao(b, z, &fechar)) recarrega_apps();
                if (fechar) dm_base[0] = 0; }
            dm_z = -1; desenha_tudo(-1);
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {   /* 3.5: só o dedo (o botão 3 do toque longo não abre) */
            sel = -1; sel_rolou = 0; est_gesto_aperta(&gest, &e.xbutton);
            if (temp_x0 >= 0 && e.xbutton.x >= temp_x0 && e.xbutton.x <= temp_x1 && e.xbutton.y >= temp_y0 && e.xbutton.y <= temp_y1) sel = 1004;
            else if (chip_x0 >= 0 && e.xbutton.x >= chip_x0 && e.xbutton.x <= chip_x1 && e.xbutton.y >= chip_y0 && e.xbutton.y <= chip_y1) sel = 1000;
            else if (alrm_x0 >= 0 && e.xbutton.x >= alrm_x0 && e.xbutton.x <= alrm_x1 && e.xbutton.y >= alrm_y0 && e.xbutton.y <= alrm_y1) sel = 1002;
            /* relógio grande (08/12): hora → Relógio, data → Calendário; com só um dos dois instalado, ele vale para tudo */
            else if (dock_w && e.xbutton.x >= 24 + rel_dx && e.xbutton.x <= 380 + rel_dx && e.xbutton.y >= BARRA + 22 + rel_dy && e.xbutton.y <= BARRA + 140 + rel_dy) {
                int rel = tem_cmd("relogio"), cal = tem_cmd("calendario"), na_data = e.xbutton.y > BARRA + 106 + rel_dy;
                if (rel || cal) sel = (rel && (!cal || !na_data)) ? 1003 : 1001;
            }
            for (int i = 0; i < napps && sel < 0; i++)
                if (e.xbutton.x >= apps[i].x && e.xbutton.x < apps[i].x + apps[i].w &&
                    e.xbutton.y >= apps[i].y && e.xbutton.y < apps[i].y + apps[i].h) { sel = i; desenha_tudo(i); }
            if (sel < 0 && mc.item >= 0) { est_marca_limpa(&mc); desenha_tudo(-1); }   /* toque fora: desmarca */
        } else if (e.type == MotionNotify && e.xany.window == win && sel >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            est_gesto_move(&gest, e.xmotion.x, e.xmotion.y);
            if (sel < 1000 && !sel_rolou && est_gesto_rolou(&gest)) { sel_rolou = 1; desenha_tudo(-1); }   /* virou arrasto: solta o realce */
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && sel >= 0) {
            int s = sel; sel = -1;
            /* 3.5 (NO6): só o toque curto e parado abre; arrastar, deslizar ou segurar não abre nada */
            if (!est_gesto_clique(&gest, &e.xbutton)) {
                /* 3.7: segurar parado (≥ 500 ms) um app do dock = pílula (sem o brisa-texto, ou com o toque longo desligado) */
                if (s < 1000 && dock_w && gest.maxd2 <= (long)gest.lim * gest.lim && ((e.xbutton.time - gest.t0) & 0xffffffffUL) >= 500) {
                    snprintf(dm_base, sizeof dm_base, "%s", apps[s].base); dm_z = -1; est_marca_limpa(&mc); }
                if (s < 1000) desenha_tudo(-1);
                continue; }
            if (s == 1000) executa("loja --categoria Atualizações");
            else if (s == 1001) executa("calendario");
            else if (s == 1002) executa("relogio alarmes");
            else if (s == 1003) executa("relogio");
            else if (s == 1004) executa("tempo");
            else if (dock_w) { est_marca_limpa(&mc); desenha_tudo(-1); abre_cmd(apps[s].cmd); }   /* 3.6 (F3): o dock abre com 1 toque */
            else if (est_toque_abre(&mc, s)) { desenha_tudo(-1); abre_cmd(apps[s].cmd); }   /* grade antiga: dois toques (o 2º no mesmo app abre) */
            else { mc_t = time(NULL); desenha_tudo(-1); }                                    /* 1º toque: só marca */
        }
    }
}
