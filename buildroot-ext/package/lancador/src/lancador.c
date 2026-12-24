/*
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
typedef struct { char nome[64], cmd[1024]; cairo_surface_t *ico; int x, y, w, h; } App;   /* cmd: 03/12, 256 cortava o Exec dos emuladores */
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
static void le_tela_inicial(void) {
    const char *ti = getenv("LANCADOR_INICIO"); FILE *f = fopen(ti && *ti ? ti : RAIZ "/usr/share/estacao/tela-inicial", "r"); char l[128]; n_inicio = -1;
    if (!f) return;
    n_inicio = 0;
    while (n_inicio < 24 && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n #")] = 0; if (l[0]) snprintf(inicio_lista[n_inicio++], 64, "%s", l); }
    fclose(f);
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
        a.ico = carrega_ico(base);
        apps[napps++] = a;
    }
    closedir(dir);
    if (n_inicio >= 0) qsort(apps, napps, sizeof(App), cmp_inicio); else qsort(apps, napps, sizeof(App), cmp);
}
/* ---- tela inicial 3.0 (08/12): relógio grande à esquerda, dock de vidro com os essenciais embaixo ---- */
#define DOCK_CEL 112   /* célula do dock (alvo de toque bem maior que o ícone) */
#define DOCK_ESP 8
#define DOCK_PAD 14
static int dock_x, dock_y, dock_w, dock_h;
static int n_atual;                                   /* apps da loja com atualização (instalados/<id>.versao com "*") */
static int chip_x0 = -1, chip_x1, chip_y0, chip_y1;   /* aviso "N atualizações" (toque abre a Loja) */
static int alrm_x0 = -1, alrm_x1, alrm_y0, alrm_y1;   /* próximo alarme do app Relógio (toque abre os Alarmes) */
static void layout(void) {
    if (n_inicio >= 0) {   /* tela limpa: dock centrado embaixo */
        int n = napps > 0 ? napps : 1, max_n = (W - 2 * DOCK_PAD - 24) / (DOCK_CEL + DOCK_ESP);
        if (n > max_n) n = max_n;
        /* mais de uma fileira quando não cabe (retrato 480x800, 19/12): o vidro cresce para cima e abriga todas */
        int filas = napps > 0 ? (napps + n - 1) / n : 1;
        dock_w = n * DOCK_CEL + (n - 1) * DOCK_ESP + 2 * DOCK_PAD; dock_h = filas * DOCK_CEL + (filas - 1) * DOCK_ESP + 2 * DOCK_PAD - 6;
        dock_x = (W - dock_w) / 2; dock_y = H - dock_h - 18;
        for (int i = 0; i < napps; i++) {
            int c = i % n, l = i / n;
            apps[i].w = DOCK_CEL; apps[i].h = DOCK_CEL - 6;
            apps[i].x = dock_x + DOCK_PAD + c * (DOCK_CEL + DOCK_ESP); apps[i].y = dock_y + DOCK_PAD + l * (DOCK_CEL + DOCK_ESP);
        }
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
#define NT 12
#define TH 70
/* retrato (480 px, 19/12): 4 colunas e 3 fileiras (com 5 colunas os blocos ficavam com 82 px e os nomes cortados) */
#define NCOL (PW < 600 ? 4 : 6)   /* 19/12: 11 blocos (Orientação): 6 colunas em paisagem mantêm 2 fileiras */
#define NLIN ((NT + NCOL - 1) / NCOL)
#define PH (12 + NLIN * (TH + 10) + 4 + 142)   /* paisagem: 318, como antes */
enum { T_WIFI, T_VPN, T_ACORDADO, T_ECONOMIA, T_ESCURO, T_TECLADO, T_GIRA, T_CAPTURA, T_APPS, T_ARMAZ, T_AJUSTES, T_AVISOS };
static const char *TNOME[NT] = {"Wi-Fi", "VPN", N_("Não hibernar"), N_("Economia"), N_("Modo escuro"), N_("Teclado"), N_("Retrato"), N_("Capturar tela"), N_("Apps abertos"), N_("Armazenamento"), N_("Ajustes"), N_("Avisos")};
static int vpn_ligada(void) { return access("/sys/class/net/ppp0", F_OK) == 0; }
/* estados lidos de fora (processos: iw, amixer, pidof) só ao abrir e a cada 5 s; o desenho só usa o cache
   (29/11: cada redesenho criava 4 processos, ~0,5 s no A8, e a cortina ficava instável) */
static struct { int wifi, teclado, brilho, volume; char ssid[64]; } est;
static int avisos_nl; static void avisos_conta(void); static void publica_estado(void);
static void atualiza_estados(void) {
    est.wifi = conf_le_int("wifi_ligado", 1); est.teclado = pidof_teclado(); est.brilho = brilho(0);
    int v = le_volume("amixer get 'Power Amplifier' 2>/dev/null"); if (v >= 0) est.volume = vol = v;
    avisos_conta();
    est.ssid[0] = 0;
    if (est.wifi && wifi_sinal() >= 0) est_wifi("ssid", est.ssid, sizeof est.ssid);
}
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
static int acordado(void) { return access("/tmp/nao-hibernar", F_OK) == 0; }
static int tile_ligado(int t) {
    switch (t) {
    case T_WIFI: return est.wifi;
    case T_VPN: return vpn_ligada();
    case T_ACORDADO: return acordado();
    case T_ECONOMIA: return conf_le_int("economia", 0);
    case T_ESCURO: return T.escuro;
    case T_TECLADO: return est.teclado;
    case T_GIRA: return PW < 600;   /* aceso = em retrato */
    case T_AVISOS: return avisos_nl > 0;   /* aceso = há aviso não lido */
    }
    return -1;   /* atalho simples (sem estado) */
}
/* ícones (cairo, linhas brancas), centrados em (x, y), tamanho ~s */
static void ico(int t, double x, double y, double s) {
    cairo_t *c = cr; cairo_new_path(c);   /* o texto deixa o ponto atual no fim da palavra: sem isto saía um risco até o ícone */
    if (t == T_AVISOS) { est_glifo(c, "sino", x, y, s, "#ffffff", 1); return; }
    cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, s / 24.0, s / 24.0);
    cairo_set_source_rgb(c, 1, 1, 1); cairo_set_line_width(c, 2.2); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);
    switch (t) {
    case T_WIFI: for (int i = 1; i <= 3; i++) { cairo_new_sub_path(c); cairo_arc(c, 0, 8, 5.5 * i, -M_PI * 0.78, -M_PI * 0.22); cairo_stroke(c); } cairo_arc(c, 0, 8, 1.8, 0, 2 * M_PI); cairo_fill(c); break;
    case T_VPN: cairo_rectangle(c, -7, -1, 14, 11); cairo_stroke(c); cairo_new_sub_path(c); cairo_arc(c, 0, -3, 5, M_PI, 0); cairo_line_to(c, 5, -1); cairo_move_to(c, -5, -1); cairo_line_to(c, -5, -3); cairo_stroke(c); cairo_arc(c, 0, 4.5, 1.6, 0, 2 * M_PI); cairo_fill(c); break;
    case T_ACORDADO:   /* xícara de café */
        cairo_move_to(c, -8, -3); cairo_line_to(c, -6, 9); cairo_line_to(c, 5, 9); cairo_line_to(c, 7, -3); cairo_close_path(c); cairo_stroke(c);
        cairo_new_sub_path(c); cairo_arc(c, 8, 2, 3.5, -M_PI / 2, M_PI / 2); cairo_stroke(c);
        for (int i = -1; i <= 1; i++) { cairo_move_to(c, i * 4 - 1, -11); cairo_curve_to(c, i * 4 + 2, -9, i * 4 - 3, -7, i * 4, -5); cairo_stroke(c); } break;
    case T_ECONOMIA:   /* folha */
        cairo_move_to(c, -8, 9); cairo_curve_to(c, -10, -6, 2, -10, 10, -10); cairo_curve_to(c, 10, 2, 2, 10, -8, 9); cairo_stroke(c); cairo_move_to(c, -8, 9); cairo_line_to(c, 3, -2); cairo_stroke(c); break;
    case T_ESCURO: cairo_arc(c, 0, 0, 9, 0, 2 * M_PI); cairo_fill(c); cairo_set_operator(c, CAIRO_OPERATOR_CLEAR); cairo_arc(c, 5, -4, 8, 0, 2 * M_PI); cairo_fill(c); cairo_set_operator(c, CAIRO_OPERATOR_OVER); break;
    case T_TECLADO: ret_arred(-11, -7, 22, 14, 2.5); cairo_stroke(c); for (int i = 0; i < 4; i++) { cairo_rectangle(c, -7.5 + i * 4.5, -3.5, 2.5, 2.5); cairo_fill(c); } cairo_rectangle(c, -5, 2, 10, 2); cairo_fill(c); break;
    case T_GIRA:   /* aparelho + seta circular (orientação) */
        ret_arred(-5, -9, 10, 18, 2); cairo_stroke(c);
        cairo_new_sub_path(c); cairo_arc(c, 0, 0, 11, -M_PI * 0.15, M_PI * 0.55); cairo_stroke(c);
        cairo_move_to(c, -3.4, 10.5); cairo_line_to(c, -5.5, 7); cairo_move_to(c, -3.4, 10.5); cairo_line_to(c, 0.5, 12); cairo_stroke(c); break;
    case T_CAPTURA: ret_arred(-11, -6, 22, 15, 3); cairo_stroke(c); cairo_rectangle(c, -4, -10, 8, 4); cairo_fill(c); cairo_arc(c, 0, 1.5, 4.5, 0, 2 * M_PI); cairo_stroke(c); break;
    case T_APPS: for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { ret_arred(-10 + j * 11, -10 + i * 11, 9, 9, 2); cairo_stroke(c); } break;
    case T_ARMAZ: for (int i = 0; i < 3; i++) { ret_arred(-10, -10 + i * 7.5, 20, 5.5, 1.5); cairo_stroke(c); } break;
    case T_AJUSTES: for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 7 * cos(a), 7 * sin(a)); cairo_line_to(c, 10.5 * cos(a), 10.5 * sin(a)); cairo_stroke(c); }
        cairo_arc(c, 0, 0, 6.5, 0, 2 * M_PI); cairo_stroke(c); cairo_arc(c, 0, 0, 2.5, 0, 2 * M_PI); cairo_stroke(c); break;
    case 100:   /* sol (brilho) */
        cairo_arc(c, 0, 0, 5, 0, 2 * M_PI); cairo_stroke(c);
        for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 8 * cos(a), 8 * sin(a)); cairo_line_to(c, 11 * cos(a), 11 * sin(a)); cairo_stroke(c); } break;
    case 101:   /* alto-falante (volume) */
        cairo_move_to(c, -10, -4); cairo_line_to(c, -5, -4); cairo_line_to(c, 1, -9); cairo_line_to(c, 1, 9); cairo_line_to(c, -5, 4); cairo_line_to(c, -10, 4); cairo_close_path(c); cairo_fill(c);
        for (int i = 1; i <= 2; i++) { cairo_new_sub_path(c); cairo_arc(c, 1, 0, 4.5 * i, -M_PI / 3.5, M_PI / 3.5); cairo_stroke(c); } break;
    }
    cairo_restore(c);
}
static double tile_x(int t) { double tw = (PW - (NCOL + 1) * 12) / (double)NCOL; return 12 + (t % NCOL) * (tw + 12); }
static double tile_y(int t) { return 12 + (t / NCOL) * (TH + 10); }
#define SLIDER_Y0 (12 + NLIN * (TH + 10) + 4)
#define SLIDER_X0 64
static int SLIDER_X1(void) { return PW - 84; }
static int arraste_slider = -1;   /* 0 = brilho, 1 = volume, enquanto o dedo arrasta */
static void desenha_painel(void) {
    cairo_t *salvo = cr; cr = crp; char s[64];
    cairo_push_group(cr);   /* buffer duplo: sem piscar */
    est_cor(cr, T.lateral, 1); cairo_paint(cr);
    double tw = (PW - (NCOL + 1) * 12) / (double)NCOL;
    for (int t = 0; t < NT; t++) {
        double x = tile_x(t), y = tile_y(t); int on = tile_ligado(t);
        if (t == T_VPN && !tem_cmd("vpn-fortinet") && !tem_cmd("vpn")) on = -2;   /* VPN não instalada */
        est_cor(cr, on == 1 ? T.destaque : on == -2 ? "#3a4654" : "#4a5d72", 1); ret_arred(x, y, tw, TH, 12); cairo_fill(cr);
        ico(t, x + tw / 2, y + 26, 24);
        const char *nome = _(TNOME[t]); char rot[64];
        if (t == T_WIFI && on == 1 && est.ssid[0]) { snprintf(rot, sizeof rot, "%s", est.ssid); nome = rot; }
        if (t == T_WIFI && on != 1) nome = _("Wi-Fi desligado");
        if (t == T_AVISOS && avisos_nl > 0) { snprintf(rot, sizeof rot, "%s (%d)", _(TNOME[t]), avisos_nl); nome = rot; }
        if (t == T_WIFI) {   /* "›" no canto: segurar abre as configurações do Wi-Fi */
            est_cor(cr, "#ffffff", 0.7); cairo_set_line_width(cr, 2); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
            cairo_move_to(cr, x + tw - 16, y + 9); cairo_line_to(cr, x + tw - 11, y + 14); cairo_line_to(cr, x + tw - 16, y + 19); cairo_stroke(cr);
        }
        hex("#ffffff", on == -2 ? 0.45 : 1); texto(nome, x + tw / 2, y + TH - 11, 12, 1, 1, tw - 8);
    }
    /* brilho e volume: barras deslizantes (toque ou arraste em qualquer ponto da barra) */
    int val[2] = {est.brilho, est.volume};
    for (int i = 0; i < 2; i++) {
        double y = SLIDER_Y0 + i * 56, x0 = SLIDER_X0, x1 = SLIDER_X1(), v = (val[i] < 0 ? 0 : val[i]) / 100.0;
        ico(100 + i, 32, y + 22, 26);
        est_cor(cr, "#ffffff", 0.18); ret_arred(x0, y + 15, x1 - x0, 14, 7); cairo_fill(cr);
        est_cor(cr, T.destaque, 1); ret_arred(x0, y + 15, (x1 - x0) * v < 14 ? 14 : (x1 - x0) * v, 14, 7); cairo_fill(cr);
        hex("#ffffff", 1); cairo_arc(cr, x0 + (x1 - x0) * v, y + 22, 13, 0, 2 * M_PI); cairo_fill(cr);
        snprintf(s, sizeof s, "%d%%", val[i] < 0 ? 0 : val[i]); hex("#ffffff", 1); texto(s, PW - 42, y + 28, 15, 1, 1, 70);
    }
    /* alça: arrastar para cima fecha */
    hex("#ffffff", 0.5); ret_arred(PW / 2.0 - 30, PH - 14, 60, 6, 3); cairo_fill(cr);
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    if (painel) XRaiseWindow(d, painelw);   /* sempre por cima (ver abre_painel) */
    cairo_surface_flush(supp); if (d) XFlush(d); cr = salvo;
    publica_estado();
}
static void move_painel(int y) { XMoveWindow(d, painelw, 0, y); XFlush(d); }
static void abre_painel(void) {
    if (painel) { dbg("abre: já aberta"); return; }
    painel = 1; atualiza_estados(); move_painel(BARRA); XMapRaised(d, painelw); desenha_painel();   /* sem animação: mais leve */
    /* o Matchbox reempilha as janelas dele depois do toque na barra e a cortina ficava POR BAIXO do app aberto
       (29/11): levanta de novo depois que ele termina */
    XSync(d, False); usleep(120000); XRaiseWindow(d, painelw); XSync(d, False);
    int g = XGrabPointer(d, painelw, True, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    dbg("abre: mapeada, grab=%d (0=ok)", g);

}
static void fecha_painel(void) {
    if (!painel) return;
    dbg("fecha");
    XUngrabPointer(d, CurrentTime);
    XUnmapWindow(d, painelw); XFlush(d); painel = 0; arraste_slider = -1;
}
static void executa(const char *cmd);
static void slider_valor(int i, int x, int final) {
    double v = (double)(x - SLIDER_X0) / (SLIDER_X1() - SLIDER_X0); if (v < 0) v = 0; if (v > 1) v = 1;
    if (i == 0) { if (brilho_max < 0) brilho_max = le_int("/sys/class/backlight/backlight/max_brightness", 10);
        int alvo = (int)(v * brilho_max + 0.5), atual = le_int("/sys/class/backlight/backlight/brightness", 1);
        if (alvo < 1) alvo = 1;
        if (alvo != atual) { FILE *f = fopen("/sys/class/backlight/backlight/brightness", "w"); if (f) { fprintf(f, "%d", alvo); fclose(f); } }
        est.brilho = brilho_max ? 100 * alvo / brilho_max : 0;
        if (final) { FILE *f = fopen("/mnt/sd/brilho", "w"); if (f) { fprintf(f, "%d", alvo); fclose(f); } }   /* NAND: só ao soltar */
    }
    else {
        int nv = (int)(v * 100 + 0.5); if (nv == est.volume && !final) { return; }
        est.volume = vol = nv;
        static long ult; struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); long ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
        if (final || ms - ult >= 160) {   /* amixer em segundo plano, no máximo ~6x/s; o valor final sempre */
            ult = ms; char c[96]; snprintf(c, sizeof c, "amixer set 'Power Amplifier' %d%% >/dev/null 2>&1", nv); executa(c); }
        if (final) { char c[64]; snprintf(c, sizeof c, "VOLUME_SEM_AVISO=1 volume %d >/dev/null 2>&1", nv); executa(c); }   /* grava (ponto único) */
    }
    desenha_painel();
}
static void acao_tile(int t) {
    switch (t) {
    case T_WIFI:   /* toque = liga/desliga (Brisa Wi-Fi, 08/12); segurar = configurações (acao_tile_longo) */
        executa("wifi alterna"); est.wifi = !est.wifi; est.ssid[0] = 0; desenha_painel(); break;
    case T_VPN: if (tem_cmd("vpn-fortinet")) { fecha_painel(); executa("vpn-fortinet"); } else if (tem_cmd("vpn")) { fecha_painel(); executa("painel /usr/share/estacao/paineis/vpn.painel"); } break;
    case T_ACORDADO:   /* não hibernar: a tela não apaga sozinha até desligar (não fica gravado) */
        if (acordado()) executa("rm -f /tmp/nao-hibernar; killall standby-tela; S=$(sed -n 's/^standby=//p' /mnt/sd/estacao.conf 2>/dev/null); [ \"${S:-30}\" = 0 ] && S=999999; standby-tela ${S:-30} > /tmp/standby.log 2>&1");
        else executa("touch /tmp/nao-hibernar; killall standby-tela; standby-tela 999999 > /tmp/standby.log 2>&1");
        usleep(250000); desenha_painel(); break;
    case T_ECONOMIA: conf_grava("economia", conf_le_int("economia", 0) ? "0" : "1"); executa("energia acesa"); desenha_painel(); break;
    case T_ESCURO: conf_grava("tema", T.escuro ? "claro" : "escuro"); executa("aplicar-tema"); usleep(300000); tema_carrega(); desenha_painel(); break;
    case T_TECLADO: executa("teclado"); usleep(400000); est.teclado = tecl_atual = pidof_teclado(); desenha_painel(); desenha_barra(); break;
    case T_GIRA:   /* paisagem <-> retrato (o gira-tela reinicia o lançador) */
        fecha_painel(); executa("[ \"$(gira-tela atual)\" = normal ] && gira-tela direita || gira-tela normal"); break;
    case T_CAPTURA: fecha_painel(); executa("captura 2"); break;
    case T_APPS: fecha_painel(); executa("alternador"); break;
    case T_ARMAZ: if (tem_cmd("armazenamento")) { fecha_painel(); executa("armazenamento"); } break;
    case T_AJUSTES: fecha_painel(); executa("configuracoes"); break;
    case T_AVISOS: fecha_painel(); executa("avisos"); break;
    }
}
static void acao_tile_longo(int t) {
    if (t == T_WIFI) { fecha_painel(); executa("configuracoes wifi"); }
    else if (t == T_ECONOMIA || t == T_ACORDADO) { fecha_painel(); executa("configuracoes energia"); }   /* 23/12: Energia e bateria */
    else acao_tile(t);
}
static int tile_em(int x, int y) {
    double tw = (PW - (NCOL + 1) * 12) / (double)NCOL;
    for (int t = 0; t < NT; t++) if (x >= tile_x(t) - 5 && x < tile_x(t) + tw + 5 && y >= tile_y(t) - 4 && y < tile_y(t) + TH + 4) return t;
    return -1;
}
static int slider_em(int x, int y) {
    for (int i = 0; i < 2; i++) { double sy = SLIDER_Y0 + i * 56; if (y >= sy - 4 && y < sy + 48 && x >= SLIDER_X0 - 30 && x <= SLIDER_X1() + 30) return i; }
    return -1;
}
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
    for (int i = 0; i < napps; i++) fprintf(f, "z %d %d %d %d %d\n", 100 + i, apps[i].x + apps[i].w / 2, apps[i].y + apps[i].h / 2, apps[i].w, apps[i].h);
    if (painel) { double tw = (PW - (NCOL + 1) * 12) / (double)NCOL;
        fprintf(f, "z 3 %d %d %d %d\n", (int)(tile_x(T_AVISOS) + tw / 2), BARRA + (int)(tile_y(T_AVISOS) + TH / 2), (int)tw, TH); }
    fclose(f); rename(t, a);
}
static double txt_dir(const char *s, double x, double tam, int negrito, const char *cor) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam); cairo_text_extents_t te; cairo_text_extents(cr, s, &te);
    x -= te.x_advance; hex(cor, 1); cairo_move_to(cr, x, BARRA_L - 5); cairo_show_text(cr, s); return x;
}
static void desenha_barra(void) {
    cairo_t *salvo = cr; cr = crb; int W_real = W;
    cairo_save(cr); cairo_scale(cr, ESC_B, ESC_B); W = (int)(W_real / ESC_B);
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, BARRA_L); cairo_fill(cr);
    time_t t = time(NULL); struct tm *tm = localtime(&t); char s[64];
    static const char *dia[] = {N_("dom"), N_("seg"), N_("ter"), N_("qua"), N_("qui"), N_("sex"), N_("sáb")};
    static const char *mes[] = {N_("jan"), N_("fev"), N_("mar"), N_("abr"), N_("mai"), N_("jun"), N_("jul"), N_("ago"), N_("set"), N_("out"), N_("nov"), N_("dez")};
    /* ⊞ menu iniciar (toque em x < 56) */
    hex("#2d6cdf", 1); ret_arred(2, 1, 40, BARRA_L - 2, 5); cairo_fill(cr);
    hex("#ffffff", 1);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { cairo_rectangle(cr, 14 + j * 6, 3.5 + i * 5, 4, 3.5); cairo_fill(cr); }
    strftime(s, sizeof s, "%H:%M", tm);
    cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(cr, 12);
    hex("#ffffff", 1); cairo_move_to(cr, 50, BARRA_L - 5); cairo_show_text(cr, s);
    snprintf(s, sizeof s, _("%1$s, %2$d %3$s"), _(dia[tm->tm_wday]), tm->tm_mday, _(mes[tm->tm_mon]));   /* en: "Tue, Dec 15" */
    cairo_select_font_face(cr, "DejaVu Sans", 0, 0); cairo_set_font_size(cr, 11);
    hex("#b9d0e8", 1); cairo_move_to(cr, 92, BARRA_L - 5); cairo_show_text(cr, s);
    /* ⌨ teclado virtual (liga/desliga) */
    hex(tecl_atual ? "#2e9e5b" : "#2d5a87", 1); ret_arred(TECLA_X0, 1, TECLA_X1 - TECLA_X0, BARRA_L - 2, 5); cairo_fill(cr);
    hex("#ffffff", 1); cairo_set_line_width(cr, 1.1); ret_arred(TECLA_X0 + 9, 4.5, 22, 11, 2); cairo_stroke(cr);
    for (int i = 0; i < 4; i++) { cairo_rectangle(cr, TECLA_X0 + 12 + i * 4.5, 7, 2.5, 2); cairo_fill(cr); }
    cairo_rectangle(cr, TECLA_X0 + 14, 11, 12, 2); cairo_fill(cr);
    double x = W - 6;
    /* bateria */
    int cap = le_int("/sys/class/power_supply/axp20x-battery/capacity", -1);
    if (cap >= 0) {
        int carr = 0; FILE *f = fopen("/sys/class/power_supply/axp20x-battery/status", "r");
        int cheia = 0;
        if (f) { char st[32] = ""; if (fgets(st, sizeof st, f)) { if (!strncmp(st, "Charging", 8)) carr = 1; if (!strncmp(st, "Full", 4)) cheia = 1; } fclose(f); }
        /* % real (calibrado, est_bateria_real; o AXP209 para em ~97%, que vira 100%) */
        cap = cheia ? 100 : est_bateria_real(cap);
        int tomada = le_int("/sys/class/power_supply/axp20x-usb/online", 0) || le_int("/sys/class/power_supply/axp20x-ac/online", 0);
        snprintf(s, sizeof s, "%d%%", cap); x = txt_dir(s, x, 11, 1, "#ffffff") - 22;
        hex("#ffffff", 1); cairo_set_line_width(cr, 1.2); ret_arred(x, 4, 16, 10, 2); cairo_stroke(cr);
        cairo_rectangle(cr, x + 16, 7, 2, 4); cairo_fill(cr);
        hex(carr ? "#7ee081" : cap < 20 ? "#ff6b6b" : "#e8eff6", 1); cairo_rectangle(cr, x + 2, 6, 12.0 * cap / 100, 6); cairo_fill(cr);
        if (tomada && !carr) {   /* na fonte sem carregar (USB fraca/bateria cheia): plugue dentro da bateria */
            hex("#1f3b57", 1); cairo_rectangle(cr, x + 3, 5, 11, 8); cairo_fill(cr);
            hex("#ffd84a", 1); cairo_rectangle(cr, x + 5, 6.5, 4, 5); cairo_fill(cr);
            cairo_rectangle(cr, x + 9, 7.2, 3, 1.2); cairo_fill(cr); cairo_rectangle(cr, x + 9, 9.8, 3, 1.2); cairo_fill(cr);
            cairo_rectangle(cr, x + 3, 8.5, 2, 1.2); cairo_fill(cr);
        }
        if (carr) {   /* raio amarelo por cima */
            hex("#1f3b57", 1); cairo_set_line_width(cr, 3);
            cairo_move_to(cr, x + 9, 3); cairo_line_to(cr, x + 6, 10); cairo_line_to(cr, x + 10, 9); cairo_line_to(cr, x + 7, 16); cairo_stroke(cr);
            hex("#ffd84a", 1); cairo_move_to(cr, x + 10, 2); cairo_line_to(cr, x + 5, 10); cairo_line_to(cr, x + 9, 10);
            cairo_line_to(cr, x + 6, 17); cairo_line_to(cr, x + 12, 8); cairo_line_to(cr, x + 8, 8); cairo_close_path(cr); cairo_fill(cr);
        }
        x -= 8;
    }
    /* Wi-Fi: leque de arcos */
    int q = wifi_sinal(); double cx = x - 8, cy = BARRA_L - 3;
    for (int i = 0; i < 4; i++) {
        hex(q >= 0 && i < q ? "#ffffff" : "#5b7894", 1);
        if (i == 0) { cairo_arc(cr, cx, cy - 1, 1.6, 0, 2 * M_PI); cairo_fill(cr); continue; }
        cairo_set_line_width(cr, 1.6); cairo_new_sub_path(cr);
        cairo_arc(cr, cx, cy, 3.6 * i + 1, -M_PI * 0.75, -M_PI * 0.25); cairo_stroke(cr);
    }
    if (q < 0) {   /* desconectado: X vermelho sobre o leque */
        hex("#ff6b6b", 1); cairo_set_line_width(cr, 1.8);
        cairo_move_to(cr, cx + 3, cy - 9); cairo_line_to(cr, cx + 9, cy - 3);
        cairo_move_to(cr, cx + 9, cy - 9); cairo_line_to(cr, cx + 3, cy - 3); cairo_stroke(cr);
    }
    x = cx - 20;
    /* VPN ligada (29/11): cadeado verde; tocar abre o app da VPN */
    vpn_x0 = vpn_x1 = -1;
    if (access("/sys/class/net/ppp0", F_OK) == 0) {
        double lx = x - 10; hex("#7ee081", 1); cairo_set_line_width(cr, 1.5);
        cairo_rectangle(cr, lx - 5, 8, 10, 8); cairo_fill(cr);
        cairo_new_sub_path(cr); cairo_arc(cr, lx, 8, 3.5, M_PI, 0); cairo_stroke(cr);
        vpn_x0 = (int)((lx - 14) * ESC_B); vpn_x1 = (int)((lx + 10) * ESC_B);
        x = txt_dir("VPN", lx - 8, 10, 1, "#7ee081") - 10;
    }
    /* avisos não lidos (22/12): sino + número; tocar abre a central de avisos. Some se não couber antes da tecla ⌨ */
    av_x0 = av_x1 = -1;
    if (avisos_nl > 0 && x - 34 > TECLA_X1 + 6) {
        snprintf(s, sizeof s, "%d", avisos_nl > 99 ? 99 : avisos_nl);
        double xn = txt_dir(s, x, 11, 1, "#ffd84a");
        est_glifo(cr, "sino", xn - 9, BARRA_L / 2.0, 13, "#ffd84a", 1);
        av_x0 = (int)((xn - 22) * ESC_B); av_x1 = (int)((x + 6) * ESC_B);
        x = xn - 26;
    }
    /* volume (aparece por 3 s depois de mexer nos botões físicos) */
    if (vol_ate > time(NULL) && vol >= 0) { snprintf(s, sizeof s, "Vol %d%%", vol); x = txt_dir(s, x, 11, 1, "#ffe08a") - 10; }
    /* memória e CPU */
    FILE *f = fopen("/proc/meminfo", "r"); long mt = 0, ma = 0; char l[128];
    if (f) { while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &mt); sscanf(l, "MemAvailable: %ld", &ma); } fclose(f); }
    /* retrato (19/12): na barra estreita RAM e CPU ficariam em cima da tecla ⌨; somem quando não há espaço */
    if (x - 130 > TECLA_X1) {
        if (mt) { snprintf(s, sizeof s, "RAM %ldM", ma / 1024); x = txt_dir(s, x, 11, 0, "#b9d0e8") - 10; }
        int c = cpu_atual; if (c >= 0) { snprintf(s, sizeof s, "CPU %d%%", c); txt_dir(s, x, 11, 0, c > 80 ? "#ffb36b" : "#b9d0e8"); }
    }
    cairo_restore(cr); W = W_real;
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
    cpu_atual = cpu_uso(); tecl_atual = pidof_teclado(); avisos_conta();
    time_t t = time(NULL); struct tm *tm = localtime(&t);
    long mt = 0, ma = 0; char l[128]; FILE *f = fopen("/proc/meminfo", "r");
    if (f) { while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &mt); sscanf(l, "MemAvailable: %ld", &ma); } fclose(f); }
    char st[16] = ""; f = fopen("/sys/class/power_supply/axp20x-battery/status", "r"); if (f) { if (!fgets(st, sizeof st, f)) st[0] = 0; fclose(f); }
    /* 22/12 (L12): só o que a barra mostra (carregando / cheia). Com o carregador e a bateria em ~98% o AXP alterna
       "Not charging" ↔ "Discharging" a cada poucos segundos, e cada troca redesenhava a barra */
    snprintf(st, sizeof st, "%c", !strncmp(st, "Charging", 8) ? 'C' : !strncmp(st, "Full", 4) ? 'F' : '-');
    snprintf(sig, sizeof sig, "%d|%d:%d|%d|%s|%d%d|%d|%d|%d|%ld|%d|%d|%d", avisos_nl, tm->tm_hour, tm->tm_min,
             le_int("/sys/class/power_supply/axp20x-battery/capacity", -1), st,
             le_int("/sys/class/power_supply/axp20x-usb/online", 0), le_int("/sys/class/power_supply/axp20x-ac/online", 0),
             wifi_sinal(), access("/sys/class/net/ppp0", F_OK) == 0, vol_ate > t ? vol : -1, ma / 1024 / 8, cpu_atual / 10, tecl_atual, T.escuro);
    /* 22/12 (L12 do lancador-teste): RAM e CPU entram na assinatura em faixas (8 MB, 10%): com o valor exato a barra
       era redesenhada a cada 10 s em repouso (~50 ms de CPU no A13, 13 tiques em 25 s); o número mostrado é o da hora */
    if (forca || strcmp(sig, ant)) { snprintf(ant, sizeof ant, "%s", sig); snprintf(barra_sig, sizeof barra_sig, "%s", sig); barra_desenhos++; desenha_barra(); }
}
static void desenha_app(int i, int apertado) {
    App *a = &apps[i]; int marc = est_marcado(&mc, i);
    if (dock_w) {   /* no dock: célula de vidro só quando apertada (ou marcada pelo 1º toque, 3.5) */
        if (apertado || marc) { cairo_set_source_rgba(cr, 1, 1, 1, marc ? 0.30 : 0.22); ret_arred(a->x, a->y, a->w, a->h, 18); cairo_fill(cr); }
        if (marc) { cairo_set_source_rgba(cr, 1, 1, 1, 0.95); cairo_set_line_width(cr, 2.5); ret_arred(a->x + 1.25, a->y + 1.25, a->w - 2.5, a->h - 2.5, 17); cairo_stroke(cr); }
        if (a->ico) {
            int iw = cairo_image_surface_get_width(a->ico), ih = cairo_image_surface_get_height(a->ico);
            double esc = 60.0 / (iw > ih ? iw : ih);
            cairo_save(cr); cairo_translate(cr, a->x + (a->w - iw * esc) / 2, a->y + 8); cairo_scale(cr, esc, esc);
            cairo_set_source_surface(cr, a->ico, 0, 0); cairo_paint(cr); cairo_restore(cr);
        }
        cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD);
        double tam = 13 * EST_FONTE; cairo_set_font_size(cr, tam); cairo_text_extents_t te; cairo_text_extents(cr, a->nome, &te);
        while (te.x_advance > a->w - 8 && tam > 9) { tam -= 0.5; cairo_set_font_size(cr, tam); cairo_text_extents(cr, a->nome, &te); }
        cairo_set_source_rgba(cr, 1, 1, 1, 1); cairo_move_to(cr, a->x + (a->w - te.x_advance) / 2, a->y + a->h - 12); cairo_show_text(cr, a->nome);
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
    double x = 40, y = BARRA + 96;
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
    if (!dock_w) return;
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
    for (int i = 0; i < napps; i++) desenha_app(i, i == apertado);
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
    if (recarregar) { recarregar = 0; tema_carrega(); idioma_confere(); carrega_fundo(); est_marca_limpa(&mc); est_dois_toques_rele(); recarrega_apps(); conta_atualizacoes();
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
        PW = W; tema_carrega(); idioma_inicia("lancador"); le_apps(); conta_atualizacoes(); layout();
        cairo_surface_t *tudo = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
        sup = cairo_surface_create_for_rectangle(tudo, 0, 0, W, H); cr = cairo_create(sup);
        recarregar = 0; carrega_fundo(); desenha_tudo(getenv("LANCADOR_APERTA") ? atoi(getenv("LANCADOR_APERTA")) : -1);
        supb = cairo_surface_create_for_rectangle(tudo, 0, 0, W, BARRA); crb = cairo_create(supb);
        cpu_atual = 3; tecl_atual = 0; desenha_barra();
        cairo_surface_write_to_png(tudo, getenv("LANCADOR_PNG"));
        if (getenv("LANCADOR_PAINEL")) {   /* prévia da cortina (19/12) */
            supp = cairo_image_surface_create(CAIRO_FORMAT_RGB24, PW, PH); crp = cairo_create(supp);
            est.brilho = 60; est.volume = 40; desenha_painel(); cairo_surface_write_to_png(supp, getenv("LANCADOR_PAINEL"));
        }
        return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    /* tema carregado já na abertura (08/12): antes só no 1º desenho (Expose); no boot o Expose demorava > 5 s, a barra
       redesenhava antes com as cores do tema nulas e o lançador caía (SIGSEGV em est_cor, tela preta sem ícones) */
    tema_carrega(); idioma_inicia("lancador");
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
    int sel = -1, barra_x = -1, barra_y = 0, p_y0 = 0, p_x0 = 0, p_arrastou = 0, p_tile = -1, p_slider = -1, p_dentro = 0, sel_rolou = 0; Time p_t0 = 0; XEvent e;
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
                if (painel && arraste_slider < 0) { atualiza_estados(); desenha_painel(); }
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
                if (!p_arrastou && p_tile >= 0 && p_tile == tile_em(x, y)) {
                    if (e.xbutton.time - p_t0 >= 450) acao_tile_longo(p_tile); else acao_tile(p_tile);
                }
                p_tile = -1;
            }
            continue;
        }
        /* ---- barra: ⊞ = menu iniciar, ⌨ = teclado, cadeado = VPN (toque); arrastar para baixo = cortina.
           Na tela inicial a faixa logo abaixo da barra também vale (a borda de cima do touch é imprecisa) ---- */
        int na_barra = e.xany.window == barra || (e.xany.window == win && e.type != MotionNotify && e.xbutton.y < BARRA + 22);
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
            int ta = barra_x < 64 ? 0 : (barra_x >= TECLA_X0 * ESC_B - 12 && barra_x <= TECLA_X1 * ESC_B + 12) ? 1 : (av_x0 >= 0 && barra_x >= av_x0 && barra_x <= av_x1) ? 5 : (vpn_x0 >= 0 && barra_x >= vpn_x0 && barra_x <= vpn_x1) ? 3 : barra_x < TECLA_X0 * ESC_B - 12 ? 4 : 2;
            int tb = xr < 64 ? 0 : (xr >= TECLA_X0 * ESC_B - 12 && xr <= TECLA_X1 * ESC_B + 12) ? 1 : (av_x0 >= 0 && xr >= av_x0 && xr <= av_x1) ? 5 : (vpn_x0 >= 0 && xr >= vpn_x0 && xr <= vpn_x1) ? 3 : xr < TECLA_X0 * ESC_B - 12 ? 4 : 2;
            if (ta == tb) {
                if (ta == 0) executa("menu-iniciar");
                else if (ta == 1) { executa("teclado"); usleep(300000); tecl_atual = pidof_teclado(); desenha_barra(); }
                else if (ta == 3) executa("vpn-fortinet");
                else if (ta == 5) executa("avisos");
                else if (ta == 4 && tem_cmd("calendario")) executa("calendario");
                else if (ta == 4 && tem_cmd("relogio")) executa("relogio");
            }
            barra_x = -1; continue;
        }
        else if (e.type == ConfigureNotify && e.xany.window == win && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); layout();
            carrega_fundo();   /* 19/12: o papel de parede é recortado (cover) para o tamanho novo; antes ficava o de 800x480 */
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {   /* 3.5: só o dedo (o botão 3 do toque longo não abre) */
            sel = -1; sel_rolou = 0; est_gesto_aperta(&gest, &e.xbutton);
            if (temp_x0 >= 0 && e.xbutton.x >= temp_x0 && e.xbutton.x <= temp_x1 && e.xbutton.y >= temp_y0 && e.xbutton.y <= temp_y1) sel = 1004;
            else if (chip_x0 >= 0 && e.xbutton.x >= chip_x0 && e.xbutton.x <= chip_x1 && e.xbutton.y >= chip_y0 && e.xbutton.y <= chip_y1) sel = 1000;
            else if (alrm_x0 >= 0 && e.xbutton.x >= alrm_x0 && e.xbutton.x <= alrm_x1 && e.xbutton.y >= alrm_y0 && e.xbutton.y <= alrm_y1) sel = 1002;
            /* relógio grande (08/12): hora → Relógio, data → Calendário; com só um dos dois instalado, ele vale para tudo */
            else if (dock_w && e.xbutton.x >= 24 && e.xbutton.x <= 380 && e.xbutton.y >= BARRA + 22 && e.xbutton.y <= BARRA + 140) {
                int rel = tem_cmd("relogio"), cal = tem_cmd("calendario"), na_data = e.xbutton.y > BARRA + 106;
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
            if (!est_gesto_clique(&gest, &e.xbutton)) { if (s < 1000) desenha_tudo(-1); continue; }
            if (s == 1000) executa("loja --categoria Atualizações");
            else if (s == 1001) executa("calendario");
            else if (s == 1002) executa("relogio alarmes");
            else if (s == 1003) executa("relogio");
            else if (s == 1004) executa("tempo");
            else if (est_toque_abre(&mc, s)) { desenha_tudo(-1); abre_cmd(apps[s].cmd); }   /* dois toques: o 2º no mesmo app abre */
            else { mc_t = time(NULL); desenha_tudo(-1); }                                    /* 1º toque: só marca */
        }
    }
}
