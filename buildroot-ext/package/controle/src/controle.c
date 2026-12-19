/*
 * Brisa Controle 3.0 (08/12): controle de videogame na tela, POR CIMA do jogo (até em tela cheia).
 *   controle                          avulso: por cima do que estiver na tela (emulador, qualquer app)
 *   controle PERFIL                   avulso, com as teclas do perfil
 *   controle PERFIL COMANDO [ARGS...] abre o jogo junto e fecha com ele (comando "jogar" dos jogos)
 *   controle --config [PERFIL]        tela de configuração (app "Controle virtual" da loja)
 * - Esquerda: direcionais OU joystick (modo=direcional|joystick). Direita: 2 (✕ ○), 4 (△ ○ ✕ □) ou 6 (+ L e R)
 *   botões (botoes=2|4|6). Meio: SELECT e START. Canto: ✕ vermelho fecha tudo. tamanho=80..130 (%).
 * - Joystick: o dedo que começa na base é dono dele até soltar (pode escorregar para fora); 8 direções (diagonal =
 *   duas teclas juntas), zona morta de 30% do raio; só a região do joystick é redesenhada (leve).
 * - Janela recortada no formato dos botões (extensão Shape do X): só os botões cobrem o jogo.
 * - O toque vem direto do /dev/input (multitoque), com a calibração do X, e o touch fica PRESO ao controle enquanto
 *   o jogo roda. Quando o alternador (botão Home) abre, o controle solta o touch.
 * - Teclas padrão: setas, ✕=z ○=x □=a △=s L=q R=w SELECT=Tab START=Return.
 * - Perfis (cada um sobrepõe o anterior; ordem de 12/12): CONTROLES/padrao.conf (padrão do usuário para todos) →
 *   /usr/share/estacao/controles/PERFIL.conf (do jogo) → CONTROLES/PERFIL.conf (ajuste do usuário para o jogo); CONTROLES =
 *   /mnt/sd/controles (sem a área de dados: ~/.estacao/controles). Chaves: cima baixo esquerda direita x circulo
 *   quadrado triangulo l r select start (=Keysym), modo, botoes, tamanho, prender_toque=0/1, nome=, recorte=N,
 *   joy_vel=1..15 (joystick pulsa as teclas: 1 = 20% do tempo apertada … 15 = sempre), mostrar=sempre|inicio|nunca (14/12: escondido = custo de desenho zero; os toques seguem pelo /dev/input).
 *   PERFIL também pode ser o caminho de um .conf (jogos de DOS, 02/12).
 * - Com o touch preso, o standby-tela não vê os toques: o controle avisa (SIGUSR1, no máx. a cada 5 s).
 * - 19/12 (A7): joy_flutuante=1 (a base do joystick nasce onde o dedo encosta, no lado da direção), lado=canhoto
 *   (direção à direita, botões à esquerda), visual=vazado (sem compositor não há transparência de verdade: só o contorno
 *   e o símbolo cobrem o jogo; o joystick continua cheio), turbo=x|circulo|quadrado|triangulo|l|r (segurar = aperta e
 *   solta ~12 vezes/s), atalhos=1 (MENU, SALVAR, CARREGAR, PAUSA no alto; teclas menu/salvar/carregar/pausa, padrão
 *   F1/F2/F4/p do RetroArch; no modo gamepad vão pelo X).
 * - saida=x|teclado|gamepad (15/12): x = XTest (padrão); teclado = teclado virtual no kernel (uinput, mesmas teclas;
 *   o X adota pelo hotplug do udev); gamepad = controle de Xbox 360 virtual (uinput: botões BTN_*, direcional = hat,
 *   joystick = ABS_X/ABS_Y com a deflexão real, sem pulso). Sem /dev/uinput, cai no XTest sem erro.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <X11/extensions/shape.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#include "estacao.h"

enum { CIMA, BAIXO, ESQ, DIREITA, BX, BCIRC, BQUAD, BTRI, BL, BR, SELECT, START, BMENU, BSALVA, BCARREGA, BPAUSA, FECHAR, NB };
#define NTECLAS FECHAR
static const char *CHAVE[NB] = {"cima", "baixo", "esquerda", "direita", "x", "circulo", "quadrado", "triangulo", "l", "r", "select", "start", "menu", "salvar", "carregar", "pausa", ""};
static const char *ROTULO[NB] = {"Cima", "Baixo", "Esquerda", "Direita", "✕", "○", "□", "△", "L", "R", "SELECT", "START", "MENU", "SALVAR", "CARREGAR", "PAUSA", ""};
static const char *PADRAO[NB] = {"Up", "Down", "Left", "Right", "z", "x", "a", "s", "q", "w", "Tab", "Return", "F1", "F2", "F4", "p", ""};
typedef struct { char tecla[NB][32]; int joystick, botoes, tamanho, prender, recorte, mostrar, sens, saida, flutua, canhoto, vazado, turbo, atalhos; char nome[64]; } Perfil;   /* turbo: índice do botão ou -1 */   /* mostrar: 0 sempre, 1 só no início, 2 nunca; saida: 0 XTest, 1 teclado uinput, 2 gamepad uinput */
static Perfil pf;
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int estado[NB];          /* botão apertado agora (por algum dedo) */
/* joystick "analógico" com teclas (14/12, pedido do Alan): a tecla de direção pulsa (aperta/solta num ciclo de
 * PWM_P s); a fração apertada = sensibilidade (1..15) × quanto o dedo saiu do centro. 15 = sempre apertada (como antes). */
#define PWM_P 0.06       /* ciclo de 60 ms (15/12: 150 ms dava "trancos") */
#define PWM_MIN 0.02     /* tecla apertada no mínimo 20 ms (> 1 quadro a 60 fps; menos que isso o jogo perde o aperto) */
static int joy_quer[4];         /* direções pedidas pelo joystick (CIMA, BAIXO, ESQ, DIREITA) */
static double joy_duty[4];      /* fração do ciclo com a tecla apertada */
static int tec_dir[4];          /* estado real das teclas de direção no X */
static KeyCode kc[NB];

/* ---------- perfis ---------- */
static const char *dir_usuario(void) {
    static char p[128];
    if (access("/mnt/sd/lost+found", F_OK) == 0) snprintf(p, sizeof p, "/mnt/sd/controles");
    else { const char *h = getenv("HOME"); snprintf(p, sizeof p, "%s/.estacao/controles", h ? h : "/root"); }
    return p;
}
static void le_arquivo(Perfil *p, const char *arq) {
    FILE *f = fopen(arq, "r"); char l[160]; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; char *eq = strchr(l, '='); if (!eq || l[0] == '#') continue; *eq = 0; const char *v = eq + 1;
        if (!strcmp(l, "prender_toque")) p->prender = atoi(v);
        else if (!strcmp(l, "modo")) p->joystick = !strcmp(v, "joystick");
        else if (!strcmp(l, "botoes")) { int b = atoi(v); p->botoes = b == 2 || b == 6 ? b : 4; }
        else if (!strcmp(l, "tamanho")) { int t = atoi(v); p->tamanho = t < 80 ? 80 : t > 130 ? 130 : t; }
        else if (!strcmp(l, "joy_vel")) { int v_ = atoi(v); p->sens = v_ < 1 ? 1 : v_ > 15 ? 15 : v_; }
        else if (!strcmp(l, "mostrar")) p->mostrar = !strcmp(v, "inicio") ? 1 : !strcmp(v, "nunca") ? 2 : 0;
        else if (!strcmp(l, "saida")) p->saida = !strcmp(v, "teclado") ? 1 : !strcmp(v, "gamepad") ? 2 : 0;
        else if (!strcmp(l, "recorte")) { int r = atoi(v); p->recorte = r < 1 ? 1 : r > 16 ? 16 : r; }
        else if (!strcmp(l, "nome")) snprintf(p->nome, sizeof p->nome, "%s", v);
        else if (!strcmp(l, "joy_flutuante")) p->flutua = atoi(v) != 0;
        else if (!strcmp(l, "lado")) p->canhoto = !strcmp(v, "canhoto");
        else if (!strcmp(l, "visual")) p->vazado = !strcmp(v, "vazado");
        else if (!strcmp(l, "atalhos")) p->atalhos = atoi(v) != 0;
        else if (!strcmp(l, "turbo")) { p->turbo = -1; for (int i = BX; i <= BR; i++) if (!strcmp(v, CHAVE[i])) p->turbo = i; }
        else for (int i = 0; i < NTECLAS; i++) if (!strcmp(l, CHAVE[i])) snprintf(p->tecla[i], sizeof p->tecla[i], "%s", v);
    }
    fclose(f);
}
/* jogos de DOS (19/12): perfil "dos-<pasta>" (pasta de Início/DOS em minúsculas, sem espaços). A base é o controle.conf
 * da pasta do jogo (gerado pelo dos-jogo ou escrito à mão); o ajuste do usuário fica em CONTROLES/dos-<pasta>.conf. */
#define DOS_DIR (getenv("CTRL_DOSDIR") ? getenv("CTRL_DOSDIR") : "/root/DOS")   /* CTRL_DOSDIR: só para a prévia */
static void dos_id_da_pasta(const char *pasta, char *o, size_t n) {
    size_t k = snprintf(o, n, "dos-"); for (const char *c = pasta; *c && k + 1 < n; c++) if (*c != ' ') o[k++] = (*c >= 'A' && *c <= 'Z') ? *c + 32 : *c;
    o[k] = 0;
}
static int dos_pasta(const char *perfil, char *pasta, size_t n) {   /* acha a pasta do jogo pelo id */
    if (strncmp(perfil, "dos-", 4)) return 0;
    DIR *dp = opendir(DOS_DIR); struct dirent *e; int ok = 0; char id[80];
    while (dp && (e = readdir(dp)) && !ok) {
        if (e->d_name[0] == '.') continue;
        dos_id_da_pasta(e->d_name, id, sizeof id);
        if (!strcmp(id, perfil)) { snprintf(pasta, n, "%s/%s", DOS_DIR, e->d_name); ok = 1; }
    }
    if (dp) closedir(dp);
    return ok;
}
/* ordem (12/12): padrão embutido → padrão do usuário → perfil do jogo → ajuste do usuário para o jogo. Antes o padrão
 * do usuário vinha depois do jogo: um "modo=joystick" geral passava por cima do "modo=direcional" que o jogo de grade
 * pede (2048, Cobrinha...). usa_padrao: lê o padrao.conf do usuário; usa_jogo_usuario: lê o ajuste do usuário. */
static void carrega_perfil_de(Perfil *p, const char *perfil, int usa_padrao, int usa_jogo_usuario) {
    memset(p, 0, sizeof *p); p->botoes = 4; p->tamanho = 100; p->prender = 1; p->recorte = 1; p->sens = 15; p->turbo = -1;
    for (int i = 0; i < NTECLAS; i++) snprintf(p->tecla[i], sizeof p->tecla[i], "%s", PADRAO[i]);
    char a[300];
    if (usa_padrao) { snprintf(a, sizeof a, "%s/padrao.conf", dir_usuario()); le_arquivo(p, a); }
    if (strchr(perfil, '/')) { le_arquivo(p, perfil); }
    else {
        char pasta[280];
        if (dos_pasta(perfil, pasta, sizeof pasta)) {   /* jogo de DOS: genérico "dos" do sistema + controle.conf da pasta */
            le_arquivo(p, "/usr/share/estacao/controles/dos.conf");
            snprintf(a, sizeof a, "%s/controle.conf", pasta); le_arquivo(p, a);
        } else { snprintf(a, sizeof a, "/usr/share/estacao/controles/%s.conf", perfil); le_arquivo(p, a); }
    }
    if (usa_jogo_usuario && !strchr(perfil, '/')) { snprintf(a, sizeof a, "%s/%s.conf", dir_usuario(), perfil); le_arquivo(p, a); }
}
static void carrega_perfil(Perfil *p, const char *perfil, int com_usuario) { carrega_perfil_de(p, perfil, com_usuario, com_usuario); }
/* grava só o que difere do perfil de base (sistema + padrão do usuário) */
static int grava_perfil(const char *perfil, const Perfil *p) {
    Perfil base; mkdir(dir_usuario(), 0755);
    int padrao = !strcmp(perfil, "padrao");
    if (padrao) carrega_perfil_de(&base, "/nao/existe", 0, 0);
    else carrega_perfil_de(&base, perfil, 1, 0);   /* base = padrão do usuário + jogo (sem o ajuste do usuário) */
    char arq[300], tmp[310]; snprintf(arq, sizeof arq, "%s/%s.conf", dir_usuario(), perfil); snprintf(tmp, sizeof tmp, "%s.novo", arq);
    FILE *f = fopen(tmp, "w"); if (!f) return -1;
    fprintf(f, "# Brisa Controle: ajustes do usuário (%s)\n", padrao ? "padrão para todos os jogos" : perfil);
    if (p->joystick != base.joystick || padrao) fprintf(f, "modo=%s\n", p->joystick ? "joystick" : "direcional");
    if (p->botoes != base.botoes || padrao) fprintf(f, "botoes=%d\n", p->botoes);
    if (p->tamanho != base.tamanho || padrao) fprintf(f, "tamanho=%d\n", p->tamanho);
    if (p->sens != base.sens || (padrao && p->sens != 15)) fprintf(f, "joy_vel=%d\n", p->sens);
    if (p->mostrar != base.mostrar || (padrao && p->mostrar)) fprintf(f, "mostrar=%s\n", p->mostrar == 1 ? "inicio" : p->mostrar == 2 ? "nunca" : "sempre");
    if (p->saida != base.saida || (padrao && p->saida)) fprintf(f, "saida=%s\n", p->saida == 1 ? "teclado" : p->saida == 2 ? "gamepad" : "x");
    if (p->flutua != base.flutua || (padrao && p->flutua)) fprintf(f, "joy_flutuante=%d\n", p->flutua);
    if (p->canhoto != base.canhoto || (padrao && p->canhoto)) fprintf(f, "lado=%s\n", p->canhoto ? "canhoto" : "destro");
    if (p->vazado != base.vazado || (padrao && p->vazado)) fprintf(f, "visual=%s\n", p->vazado ? "vazado" : "cheio");
    if (p->atalhos != base.atalhos || (padrao && p->atalhos)) fprintf(f, "atalhos=%d\n", p->atalhos);
    if (p->turbo != base.turbo || (padrao && p->turbo >= 0)) fprintf(f, "turbo=%s\n", p->turbo >= 0 ? CHAVE[p->turbo] : "nenhum");
    for (int i = 0; i < NTECLAS; i++) if (strcmp(p->tecla[i], base.tecla[i])) fprintf(f, "%s=%s\n", CHAVE[i], p->tecla[i]);
    fflush(f); fsync(fileno(f)); fclose(f);
    return rename(tmp, arq);
}

/* ---------- geometria ---------- */
typedef struct { double x, y, a, b; int circ; } Geo;
static Geo g[NB];
static int visivel[NB];
static double joy_x, joy_y, joy_r, joy_k;   /* joystick: centro, raio da base, raio da bolinha */
static double joy_hx, joy_hy;               /* posição de repouso (o flutuante volta para cá) */
static void geometria_em(const Perfil *p, double w, double h, Geo *gg, int *vis, double esc_extra) {
    double e = p->tamanho / 100.0 * esc_extra;
    for (int b = 0; b < NB; b++) vis[b] = 1;
    double dx = 125 * esc_extra + (e - esc_extra) * 40, dy = h - 140 * esc_extra - (e - esc_extra) * 40, t = 50 * e;   /* direcionais */
    if (p->canhoto) dx = w - dx;   /* canhoto: direção à direita, botões à esquerda */
    gg[CIMA] = (Geo){dx, dy - t, 26 * e, 30 * e, 0}; gg[BAIXO] = (Geo){dx, dy + t, 26 * e, 30 * e, 0};
    gg[ESQ] = (Geo){dx - t, dy, 30 * e, 26 * e, 0};  gg[DIREITA] = (Geo){dx + t, dy, 30 * e, 26 * e, 0};
    if (p->joystick) for (int b = CIMA; b <= DIREITA; b++) vis[b] = 0;
    joy_x = joy_hx = dx; joy_y = joy_hy = dy; joy_r = 78 * e; joy_k = 32 * e;
    double fx = w - dx, fy = dy, r = 33 * e, s = 58 * e;   /* botões de ação */
    if (p->botoes == 2) {
        gg[BX] = (Geo){fx - 40 * e, fy + 26 * e, r * 1.1, 0, 1}; gg[BCIRC] = (Geo){fx + 42 * e, fy - 30 * e, r * 1.1, 0, 1};
        vis[BQUAD] = vis[BTRI] = 0;
    } else {
        gg[BTRI] = (Geo){fx, fy - s, r, 0, 1}; gg[BX] = (Geo){fx, fy + s, r, 0, 1};
        gg[BQUAD] = (Geo){fx - s, fy, r, 0, 1}; gg[BCIRC] = (Geo){fx + s, fy, r, 0, 1};
    }
    gg[BL] = (Geo){70 * esc_extra, 112 * esc_extra, 46 * e, 22 * e, 0}; gg[BR] = (Geo){w - 70 * esc_extra, 112 * esc_extra, 46 * e, 22 * e, 0};
    if (p->botoes != 6) vis[BL] = vis[BR] = 0;
    gg[SELECT] = (Geo){w / 2.0 - 70 * esc_extra, h - 40 * esc_extra, 50 * esc_extra, 18 * esc_extra, 0};
    gg[START] = (Geo){w / 2.0 + 70 * esc_extra, h - 40 * esc_extra, 50 * esc_extra, 18 * esc_extra, 0};
    gg[FECHAR] = (Geo){w - 32 * esc_extra, 32 * esc_extra, 22 * esc_extra, 0, 1};
    for (int b = BMENU; b <= BPAUSA; b++) {   /* atalhos: fileira no alto, no meio */
        gg[b] = (Geo){w / 2.0 + (b - BMENU - 1.5) * 104 * esc_extra, 30 * esc_extra, 48 * esc_extra, 17 * esc_extra, 0};
        vis[b] = p->atalhos;
    }
}
static void forma_g(cairo_t *c, const Geo *q, double cresce) {
    if (q->circ) { cairo_new_sub_path(c); cairo_arc(c, q->x, q->y, q->a + cresce, 0, 2 * M_PI); }
    else est_ret(c, q->x - q->a - cresce, q->y - q->b - cresce, 2 * (q->a + cresce), 2 * (q->b + cresce), 10);
}
static int dentro(int b, double x, double y) {   /* alvo 12 px maior que o desenho */
    Geo *q = &g[b];
    if (q->circ) return (x - q->x) * (x - q->x) + (y - q->y) * (y - q->y) <= (q->a + 12) * (q->a + 12);
    return x >= q->x - q->a - 12 && x <= q->x + q->a + 12 && y >= q->y - q->b - 12 && y <= q->y + q->b + 12;
}
static const char *cor_de(int b) {
    switch (b) { case BX: return "#5b8def"; case BCIRC: return "#e05a5a"; case BQUAD: return "#d76ee0"; case BTRI: return "#3fbf8f";
                 case BL: case BR: return "#e0a32e"; case FECHAR: return "#d9534f"; case BSALVA: case BCARREGA: return "#3fbf8f";
                 case BMENU: case BPAUSA: return "#e0a32e"; default: return "#c8d3df"; }
}
static void simbolo_g(cairo_t *c, int b, const Geo *q, double e) {
    double x = q->x, y = q->y;
    cairo_set_line_width(c, 3 * e); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_new_path(c);
    switch (b) {
    case CIMA: cairo_move_to(c, x, y - 10 * e); cairo_line_to(c, x - 10 * e, y + 7 * e); cairo_line_to(c, x + 10 * e, y + 7 * e); cairo_close_path(c); cairo_fill(c); break;
    case BAIXO: cairo_move_to(c, x, y + 10 * e); cairo_line_to(c, x - 10 * e, y - 7 * e); cairo_line_to(c, x + 10 * e, y - 7 * e); cairo_close_path(c); cairo_fill(c); break;
    case ESQ: cairo_move_to(c, x - 10 * e, y); cairo_line_to(c, x + 7 * e, y - 10 * e); cairo_line_to(c, x + 7 * e, y + 10 * e); cairo_close_path(c); cairo_fill(c); break;
    case DIREITA: cairo_move_to(c, x + 10 * e, y); cairo_line_to(c, x - 7 * e, y - 10 * e); cairo_line_to(c, x - 7 * e, y + 10 * e); cairo_close_path(c); cairo_fill(c); break;
    case BX: cairo_move_to(c, x - 11 * e, y - 11 * e); cairo_line_to(c, x + 11 * e, y + 11 * e); cairo_move_to(c, x + 11 * e, y - 11 * e); cairo_line_to(c, x - 11 * e, y + 11 * e); cairo_stroke(c); break;
    case BCIRC: cairo_arc(c, x, y, 12 * e, 0, 2 * M_PI); cairo_stroke(c); break;
    case BQUAD: cairo_rectangle(c, x - 11 * e, y - 11 * e, 22 * e, 22 * e); cairo_stroke(c); break;
    case BTRI: cairo_move_to(c, x, y - 13 * e); cairo_line_to(c, x - 12 * e, y + 9 * e); cairo_line_to(c, x + 12 * e, y + 9 * e); cairo_close_path(c); cairo_stroke(c); break;
    case BL: est_texto(c, "L", x, y + 6 * e, 15 * e, 1, 1, 0); break;
    case BR: est_texto(c, "R", x, y + 6 * e, 15 * e, 1, 1, 0); break;
    case SELECT: est_texto(c, "SELECT", x, y + 5 * e, 12 * e, 1, 1, 0); break;
    case START: est_texto(c, "START", x, y + 5 * e, 12 * e, 1, 1, 0); break;
    case BMENU: case BSALVA: case BCARREGA: case BPAUSA: est_texto(c, ROTULO[b], x, y + 4 * e, 10.5 * e, 1, 1, 0); break;
    case FECHAR: cairo_move_to(c, x - 8 * e, y - 8 * e); cairo_line_to(c, x + 8 * e, y + 8 * e); cairo_move_to(c, x + 8 * e, y - 8 * e); cairo_line_to(c, x - 8 * e, y + 8 * e); cairo_stroke(c); break;
    }
}
/* desenha o controle inteiro num contexto (overlay e prévia da configuração) */
static double kx, ky;   /* bolinha do joystick (deslocamento do centro) */
static void desenha_controle(cairo_t *c, const Geo *gg, const int *vis, const int *est, int joystick, double e, int miolo_escuro) {
    for (int b = 0; b < NB; b++) {
        if (!vis[b]) continue;
        int ap = (est && est[b]) || b == FECHAR;
        forma_g(c, &gg[b], 0);
        if (ap) { est_cor(c, cor_de(b), b == FECHAR ? 0.95 : 0.9); cairo_fill_preserve(c); }
        else if (miolo_escuro) { est_cor(c, "#0e151d", 1); cairo_fill_preserve(c); }
        est_cor(c, cor_de(b), 1); cairo_set_line_width(c, 3 * e); cairo_stroke(c);
        est_cor(c, ap ? "#ffffff" : cor_de(b), 1); simbolo_g(c, b, &gg[b], e);
    }
    if (joystick) {
        if (miolo_escuro) { est_cor(c, "#0e151d", 1); cairo_arc(c, joy_x, joy_y, joy_r, 0, 2 * M_PI); cairo_fill(c); }
        est_cor(c, "#c8d3df", 0.9); cairo_set_line_width(c, 3 * e); cairo_arc(c, joy_x, joy_y, joy_r - 1.5 * e, 0, 2 * M_PI); cairo_stroke(c);
        est_cor(c, "#c8d3df", 0.35); cairo_set_line_width(c, 1.5 * e);
        for (int i = 0; i < 4; i++) { double a = i * M_PI / 2; cairo_move_to(c, joy_x + cos(a) * joy_r * 0.62, joy_y + sin(a) * joy_r * 0.62);
            cairo_line_to(c, joy_x + cos(a) * joy_r * 0.8, joy_y + sin(a) * joy_r * 0.8); cairo_stroke(c); }
        int mex = fabs(kx) > 1 || fabs(ky) > 1;
        est_cor(c, mex ? "#5b8def" : "#c8d3df", mex ? 0.95 : 0.8); cairo_arc(c, joy_x + kx, joy_y + ky, joy_k, 0, 2 * M_PI); cairo_fill(c);
        est_cor(c, "#ffffff", 0.35); cairo_arc(c, joy_x + kx - joy_k * 0.25, joy_y + ky - joy_k * 0.3, joy_k * 0.45, 0, 2 * M_PI); cairo_fill(c);
    }
}

/* ---------- overlay (por cima do jogo) ---------- */
/* recorte=N (perfil, 12/12): a máscara por pixel vira ~1 retângulo por linha de cada botão (centenas no total). Cada
 * desenho da janela de baixo é recortado contra isso: jogos SDL (um desenho por quadro) não sentem, mas o xterm (um
 * desenho por trecho de texto) levava o X a 100% de CPU com o nSnake. Com N > 1 a máscara é agrupada em faixas de N
 * pixels de altura (união das linhas): N vezes menos retângulos, com cantos em degrau de até N px. */
/* o que cobre o jogo: botões cheios, ou só contorno + símbolo (visual=vazado); o joystick fica sempre cheio */
static void mascara(cairo_t *mc) {
    double e = pf.tamanho / 100.0;
    for (int b = 0; b < NB; b++) if (visivel[b]) {
        if (pf.vazado && b != FECHAR) {
            forma_g(mc, &g[b], 1); cairo_set_line_width(mc, 7 * e); cairo_stroke(mc);
            simbolo_g(mc, b, &g[b], e); cairo_new_path(mc);
            if (b <= DIREITA || b == BQUAD || b == BCIRC || b == BTRI || b == BX) {   /* símbolo de traço: engrossa */
                cairo_set_line_width(mc, 6 * e); simbolo_g(mc, b, &g[b], e); }
            cairo_new_path(mc);
        } else { forma_g(mc, &g[b], 1); cairo_fill(mc); }
    }
    if (pf.joystick) { cairo_arc(mc, joy_x, joy_y, joy_r + 1, 0, 2 * M_PI); cairo_fill(mc); }
}
static int recorte_em_faixas(int n) {
    cairo_surface_t *is = cairo_image_surface_create(CAIRO_FORMAT_A8, W, H);
    cairo_t *mc = cairo_create(is); cairo_set_source_rgba(mc, 1, 1, 1, 1);
    mascara(mc);
    cairo_destroy(mc); cairo_surface_flush(is);
    const unsigned char *px = cairo_image_surface_get_data(is); int st = cairo_image_surface_get_stride(is);
    unsigned char *col = malloc(W); int cap = 256, nr = 0; XRectangle *r = malloc(cap * sizeof *r);
    if (!col || !r) { free(col); free(r); cairo_surface_destroy(is); return -1; }
    for (int y0 = 0; y0 < H; y0 += n) {
        int y1 = y0 + n > H ? H : y0 + n;
        memset(col, 0, W);
        for (int y = y0; y < y1; y++) { const unsigned char *l = px + (size_t)y * st; for (int x = 0; x < W; x++) if (l[x] > 127) col[x] = 1; }
        for (int x = 0; x < W; ) {
            if (!col[x]) { x++; continue; }
            int x0 = x; while (x < W && col[x]) x++;
            if (nr == cap) { cap *= 2; XRectangle *nv = realloc(r, cap * sizeof *r); if (!nv) break; r = nv; }
            r[nr++] = (XRectangle){ x0, y0, x - x0, y1 - y0 };
        }
    }
    XShapeCombineRectangles(d, win, ShapeBounding, 0, 0, r, nr, ShapeSet, YXBanded);
    free(col); free(r); cairo_surface_destroy(is);
    return nr;
}
static void aplica_recorte(void) {
    if (pf.recorte > 1 && recorte_em_faixas(pf.recorte) >= 0) {
        XShapeCombineRectangles(d, win, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);   /* o X não manda toque para cá */
        return;
    }
    Pixmap m = XCreatePixmap(d, win, W, H, 1);
    cairo_surface_t *ms = cairo_xlib_surface_create_for_bitmap(d, m, DefaultScreenOfDisplay(d), W, H);
    cairo_t *mc = cairo_create(ms);
    cairo_set_operator(mc, CAIRO_OPERATOR_CLEAR); cairo_paint(mc);
    cairo_set_operator(mc, CAIRO_OPERATOR_OVER); cairo_set_source_rgba(mc, 1, 1, 1, 1);
    mascara(mc);
    cairo_destroy(mc); cairo_surface_flush(ms); cairo_surface_destroy(ms);
    XShapeCombineMask(d, win, ShapeBounding, 0, 0, m, ShapeSet);
    XShapeCombineRectangles(d, win, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);   /* o X não manda toque para cá */
    XFreePixmap(d, m);
}
static void desenha(void) {
    cairo_push_group(cr);
    cairo_set_source_rgb(cr, 0, 0, 0); cairo_paint(cr);   /* fora do recorte nada aparece */
    desenha_controle(cr, g, visivel, estado, pf.joystick, pf.tamanho / 100.0, 1);
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); XFlush(d);
}
static void desenha_joystick(void) {   /* só a região do joystick */
    cairo_save(cr); cairo_rectangle(cr, joy_x - joy_r - 2, joy_y - joy_r - 2, 2 * joy_r + 4, 2 * joy_r + 4); cairo_clip(cr);
    cairo_push_group(cr); cairo_set_source_rgb(cr, 0, 0, 0); cairo_paint(cr);
    int vis0[NB] = {0}; desenha_controle(cr, g, vis0, NULL, 1, pf.tamanho / 100.0, 1);
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_restore(cr); cairo_surface_flush(sup); XFlush(d);
}
/* ---- touch direto (multitoque tipo B) ---- */
#define DEDOS 5
static int dx_[DEDOS], dy_[DEDOS], ativo[DEDOS], ativo_ant[DEDOS], slot, joy_dono = -1;
static int t_min[2] = {0, 0}, t_max[2] = {1, 1}; static double cal[6] = {1, 0, 0, 0, 1, 0};
static int abre_touch(void) {
    DIR *dir = opendir("/sys/class/input"); struct dirent *e; char p[300], nome[128]; int fd = -1;
    if (!dir) return -1;
    while ((e = readdir(dir)) && fd < 0) {
        if (strncmp(e->d_name, "event", 5)) continue;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/name", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        int ok = fgets(nome, sizeof nome, f) && strstr(nome, "silead"); fclose(f);
        if (ok) { snprintf(p, sizeof p, "/dev/input/%s", e->d_name); fd = open(p, O_RDONLY | O_NONBLOCK); }
    }
    closedir(dir); if (fd < 0) return -1;
    struct input_absinfo a;
    if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &a) && a.maximum > a.minimum) { t_min[0] = a.minimum; t_max[0] = a.maximum; }
    if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &a) && a.maximum > a.minimum) { t_min[1] = a.minimum; t_max[1] = a.maximum; }
    FILE *f = fopen("/etc/X11/xorg.conf.d/99-calibracao-toque.conf", "r"); char l[256];
    while (f && fgets(l, sizeof l, f)) { char *m = strstr(l, "CalibrationMatrix\" \"");
        if (m) sscanf(m + 20, "%lf %lf %lf %lf %lf %lf", &cal[0], &cal[1], &cal[2], &cal[3], &cal[4], &cal[5]); }
    if (f) fclose(f);
    return fd;
}
static void para_tela(int rx, int ry, double *x, double *y) {
    double nx = (double)(rx - t_min[0]) / (t_max[0] - t_min[0]), ny = (double)(ry - t_min[1]) / (t_max[1] - t_min[1]);
    *x = (cal[0] * nx + cal[1] * ny + cal[2]) * W; *y = (cal[3] * nx + cal[4] * ny + cal[5]) * H;
}
static void mantem_acordado(void) {
    static time_t ult; time_t t = time(NULL);
    if (t - ult < 5) return; ult = t;
    FILE *f = fopen("/tmp/standby-tela.pid", "r"); int pid = 0;
    if (f) { if (fscanf(f, "%d", &pid) != 1) pid = 0; fclose(f); }
    if (pid > 1) kill(pid, SIGUSR1);
}
/* ---- saída das teclas (15/12): XTest (padrão), teclado uinput ou gamepad uinput ----
 * uinput: um write() por mudança (eventos acumulados + EV_SYN), nenhum laço extra. */
static int ui_fd = -1, saida_ef;   /* saída em uso: 0 XTest, 1 teclado uinput, 2 gamepad uinput */
static struct input_event ui_buf[24]; static int ui_n;
static int pad_ax, pad_ay, pad_hx, pad_hy;   /* último valor enviado dos eixos e do hat */
/* gamepad = "Microsoft X-Box 360 pad" (xpad, 045e:028e): o SDL acha o mapeamento pronto (SDL_GameControllerDB) e os
 * jogos SDL 1.2 veem os botões na mesma ordem (b0 = A ...). Físico do xpad: BTN_X = esquerda, BTN_Y = topo. */
static int pad_botao(int b) {
    switch (b) { case BX: return BTN_A; case BCIRC: return BTN_B; case BQUAD: return BTN_X; case BTRI: return BTN_Y;
                 case BL: return BTN_TL; case BR: return BTN_TR; case SELECT: return BTN_SELECT; case START: return BTN_START; }
    return 0;
}
static void ui_ev(int tipo, int cod, int val) {
    if (ui_n >= (int)(sizeof ui_buf / sizeof ui_buf[0]) - 1) return;
    struct input_event *e = &ui_buf[ui_n++]; memset(e, 0, sizeof *e); e->type = tipo; e->code = cod; e->value = val;
}
static void saida_flush(void) {   /* fecha o lote com EV_SYN e manda tudo de uma vez */
    if (ui_fd < 0 || !ui_n) return;
    ui_ev(EV_SYN, SYN_REPORT, 0);
    if (write(ui_fd, ui_buf, ui_n * sizeof ui_buf[0]) < 0) { /* dispositivo sumiu: ignora (o jogo segue) */ }
    ui_n = 0;
}
static int ui_abre(int modo) {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC); if (fd < 0) return -1;
    struct uinput_setup us; memset(&us, 0, sizeof us);
    int ok = !ioctl(fd, UI_SET_EVBIT, EV_KEY);
    if (modo == 1) {   /* teclado "completo" (teclas 1..255): o udev marca ID_INPUT_KEYBOARD e o X o adota (libinput) */
        for (int k = 1; k < 256; k++) ok = ok && !ioctl(fd, UI_SET_KEYBIT, k);
        us.id.bustype = BUS_VIRTUAL; us.id.version = 1;
        snprintf(us.name, sizeof us.name, "Brisa Controle (teclado)");
    } else {
        static const int bt[] = {BTN_A, BTN_B, BTN_X, BTN_Y, BTN_TL, BTN_TR, BTN_SELECT, BTN_START, BTN_MODE, BTN_THUMBL, BTN_THUMBR};
        static const int ax[][5] = {{ABS_X, -32768, 32767, 16, 128}, {ABS_Y, -32768, 32767, 16, 128}, {ABS_Z, 0, 255, 0, 0},
                                    {ABS_RX, -32768, 32767, 16, 128}, {ABS_RY, -32768, 32767, 16, 128}, {ABS_RZ, 0, 255, 0, 0},
                                    {ABS_HAT0X, -1, 1, 0, 0}, {ABS_HAT0Y, -1, 1, 0, 0}};   /* os mesmos eixos do xpad */
        ok = ok && !ioctl(fd, UI_SET_EVBIT, EV_ABS);
        for (unsigned i = 0; i < sizeof bt / sizeof bt[0]; i++) ok = ok && !ioctl(fd, UI_SET_KEYBIT, bt[i]);
        for (unsigned i = 0; i < sizeof ax / sizeof ax[0]; i++) {
            struct uinput_abs_setup a; memset(&a, 0, sizeof a);
            a.code = ax[i][0]; a.absinfo.minimum = ax[i][1]; a.absinfo.maximum = ax[i][2]; a.absinfo.fuzz = ax[i][3]; a.absinfo.flat = ax[i][4];
            ok = ok && !ioctl(fd, UI_SET_ABSBIT, ax[i][0]) && !ioctl(fd, UI_ABS_SETUP, &a);
        }
        us.id.bustype = BUS_USB; us.id.vendor = 0x045e; us.id.product = 0x028e; us.id.version = 0x0114;
        snprintf(us.name, sizeof us.name, "Microsoft X-Box 360 pad");
    }
    ok = ok && !ioctl(fd, UI_DEV_SETUP, &us) && !ioctl(fd, UI_DEV_CREATE);
    if (!ok) { close(fd); return -1; }
    return fd;
}
/* aperta/solta o botão b na saída em uso (uinput: só acumula; quem chama faz o saida_flush/XFlush) */
static void envia(int b, int on) {
    if (saida_ef == 1) { if (kc[b] > 8) ui_ev(EV_KEY, kc[b] - 8, on); return; }   /* evdev = keycode do X - 8 */
    if (saida_ef == 2 && b >= BMENU) { if (kc[b]) XTestFakeKeyEvent(d, kc[b], on, 0); return; }   /* atalhos: teclas pelo X */
    if (saida_ef == 2) {
        if (b <= DIREITA) {   /* direcional = hat (como a cruz de um controle de verdade) */
            int hx = estado[DIREITA] - estado[ESQ], hy = estado[BAIXO] - estado[CIMA];
            if (hx != pad_hx) ui_ev(EV_ABS, ABS_HAT0X, pad_hx = hx);
            if (hy != pad_hy) ui_ev(EV_ABS, ABS_HAT0Y, pad_hy = hy);
        } else if (pad_botao(b)) ui_ev(EV_KEY, pad_botao(b), on);
        return;
    }
    if (kc[b]) XTestFakeKeyEvent(d, kc[b], on, 0);
}
static void pad_eixos(double fx, double fy) {   /* joystick no gamepad: deflexão real, -1..1 */
    int x = (int)lround(fx * 32767), y = (int)lround(fy * 32767);
    if (x != pad_ax) ui_ev(EV_ABS, ABS_X, pad_ax = x);
    if (y != pad_ay) ui_ev(EV_ABS, ABS_Y, pad_ay = y);
}
static void saida_fecha(void) {   /* solta tudo, zera os eixos e destrói o dispositivo */
    if (ui_fd < 0) return;
    if (saida_ef == 2) { pad_eixos(0, 0); if (pad_hx) ui_ev(EV_ABS, ABS_HAT0X, pad_hx = 0); if (pad_hy) ui_ev(EV_ABS, ABS_HAT0Y, pad_hy = 0); }
    saida_flush();
    ioctl(ui_fd, UI_DEV_DESTROY); close(ui_fd); ui_fd = -1;
}

/* recalcula os botões apertados a partir dos dedos e manda as teclas que mudaram */
static int fechar_pedido;
static void aplica_recorte(void);
/* joystick flutuante: o dedo novo no lado da direção (abaixo dos L/R, fora de qualquer botão) vira o centro */
static int no_lado_flutuante(double x, double y) {
    if ((pf.canhoto ? x < W / 2.0 : x > W / 2.0) || y < H * 0.3) return 0;
    for (int b = 0; b < NB; b++) if (visivel[b] && b > DIREITA && dentro(b, x, y)) return 0;
    return 1;
}
static void atualiza_botoes(void) {
    int novo[NB] = {0}, moveu_base = 0; double nkx = 0, nky = 0, jfx = 0, jfy = 0;   /* jf: deflexão do joystick (-1..1) para o gamepad */
    for (int k = 0; k < DEDOS; k++) {
        if (!ativo[k]) {
            if (joy_dono == k) { joy_dono = -1; if (pf.flutua && (joy_x != joy_hx || joy_y != joy_hy)) { joy_x = joy_hx; joy_y = joy_hy; moveu_base = 1; } }
            ativo_ant[k] = 0; continue;
        }
        double x, y; para_tela(dx_[k], dy_[k], &x, &y);
        if (pf.joystick && !ativo_ant[k] && joy_dono < 0 && hypot(x - joy_x, y - joy_y) <= joy_r + 24) joy_dono = k;   /* dedo novo na base */
        else if (pf.joystick && pf.flutua && !ativo_ant[k] && joy_dono < 0 && no_lado_flutuante(x, y)) {
            joy_dono = k; moveu_base = 1;   /* a base nasce sob o dedo (sem sair da tela) */
            joy_x = x < joy_r ? joy_r : x > W - joy_r ? W - joy_r : x; joy_y = y < joy_r ? joy_r : y > H - joy_r ? H - joy_r : y;
        }
        ativo_ant[k] = 1;
        if (pf.joystick && joy_dono == k) {
            double vx = x - joy_x, vy = y - joy_y, len = hypot(vx, vy), lim = joy_r - joy_k * 0.6;
            if (len > lim) { vx *= lim / len; vy *= lim / len; }
            nkx = vx; nky = vy;
            { double rr = hypot(vx, vy) / lim;   /* gamepad: zona morta de 15% e o resto reescalado (sem degrau) */
              if (rr > 0.15) { double f = (rr - 0.15) / 0.85 / rr; jfx = vx / lim * f; jfy = vy / lim * f; } }
            if (len > joy_r * 0.25) {   /* zona morta 25%; 8 setores de 45° */
                int n = pf.sens < 1 ? 1 : pf.sens > 15 ? 15 : pf.sens;
                double vmax = 0.2 + 0.8 * (n - 1) / 14.0;   /* 1 → 20% do tempo apertada … 15 → 100% */
                double fx = fabs(vx) / lim, fy = fabs(vy) / lim;   /* quanto saiu do centro em cada eixo (0..1) */
                double dxu = n >= 15 ? 1 : vmax * (0.5 + 0.5 * (fx > 1 ? 1 : fx));
                double dyu = n >= 15 ? 1 : vmax * (0.5 + 0.5 * (fy > 1 ? 1 : fy));
                joy_duty[ESQ] = joy_duty[DIREITA] = dxu; joy_duty[CIMA] = joy_duty[BAIXO] = dyu;
                double a = atan2(vy, vx);   /* 0 = direita, +90° = baixo */
                int s = (int)floor((a + M_PI / 8) / (M_PI / 4)); s = (s + 8) % 8;
                if (s == 7 || s == 0 || s == 1) novo[DIREITA] = 1;
                if (s >= 1 && s <= 3) novo[BAIXO] = 1;
                if (s >= 3 && s <= 5) novo[ESQ] = 1;
                if (s >= 5 && s <= 7) novo[CIMA] = 1;
            }
            continue;
        }
        for (int b = 0; b < NB; b++) if (visivel[b] && dentro(b, x, y)) { novo[b] = 1; break; }
    }
    int mudou = 0;
    for (int b = 0; b < NB; b++) {
        if (novo[b] == estado[b]) continue;
        mudou = 1; estado[b] = novo[b];
        if (b == FECHAR) { if (!novo[b]) fechar_pedido = 1; continue; }   /* fecha ao soltar */
        if (pf.joystick && b <= DIREITA) continue;   /* direções do joystick: quem manda é o pwm_aplica (ou os eixos do gamepad) */
        if (b == pf.turbo) continue;                  /* turbo: quem manda é o turbo_aplica */
        envia(b, novo[b]);
    }
    if (pf.joystick && saida_ef == 2) pad_eixos(jfx, jfy);
    saida_flush();
    if (pf.joystick) for (int b = CIMA; b <= DIREITA; b++) joy_quer[b] = novo[b];
    int joy_mexeu = pf.joystick && (fabs(nkx - kx) > 3 || fabs(nky - ky) > 3 || ((nkx == 0) != (kx == 0)));
    if (joy_mexeu) { kx = nkx; ky = nky; }
    if (moveu_base) { aplica_recorte(); XFlush(d); desenha(); }
    else if (mudou) { XFlush(d); desenha(); }
    else if (joy_mexeu) desenha_joystick();
}
static double agora_s(void);
/* aplica o pulso nas teclas de direção do joystick; devolve 1 se ainda há pulso em curso (precisa acordar logo) */
static int pwm_aplica(void) {
    if (!pf.joystick || saida_ef == 2) return 0;   /* gamepad: eixo analógico, sem pulso */
    double t = agora_s(); int pulsando = 0, mudou = 0;
    for (int b = CIMA; b <= DIREITA; b++) {
        /* ciclo de PWM_P; se a fração apertada daria menos de PWM_MIN, o ciclo se alonga (aperto fixo de PWM_MIN) */
        double du = joy_duty[b] > 0.01 ? joy_duty[b] : 0.01, per = PWM_P * du < PWM_MIN ? PWM_MIN / du : PWM_P;
        int on = joy_quer[b] && (joy_duty[b] >= 0.999 || fmod(t, per) < du * per);
        if (joy_quer[b] && joy_duty[b] < 0.999) pulsando = 1;
        if (on != tec_dir[b]) { tec_dir[b] = on; envia(b, on); mudou = 1; }
    }
    if (mudou) { saida_flush(); XFlush(d); }
    return pulsando;
}
/* turbo (19/12): com o botão seguro, aperta e solta a cada 40 ms (~12 vezes/s); devolve 1 enquanto seguro */
static int turbo_on; static double turbo_t;
static int turbo_aplica(void) {
    int b = pf.turbo; if (b < 0) return 0;
    if (!estado[b]) { if (turbo_on) { turbo_on = 0; envia(b, 0); saida_flush(); XFlush(d); } return 0; }
    double t = agora_s();
    if (t - turbo_t >= 0.04) { turbo_t = t; turbo_on = !turbo_on; envia(b, turbo_on); saida_flush(); XFlush(d); }
    return 1;
}
static int processo_existe(const char *nome, int ignorar_pid, int prefixo) {
    DIR *p = opendir("/proc"); struct dirent *e; char c[64], n[64]; int r = 0;
    while (p && (e = readdir(p)) && !r) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9' || atoi(e->d_name) == ignorar_pid) continue;
        snprintf(c, sizeof c, "/proc/%s/comm", e->d_name); FILE *f = fopen(c, "r");
        if (f) { if (fgets(n, sizeof n, f)) { n[strcspn(n, "\n")] = 0; if (prefixo ? !strncmp(n, nome, strlen(nome)) : !strcmp(n, nome)) r = 1; } fclose(f); }
    }
    if (p) closedir(p);
    return r;
}
/* o alternador segura um flock em /tmp/alternador.lock enquanto está aberto (14/12: antes, varredura do /proc a cada
 * 300 ms, ~100 arquivos abertos por vez) */
static int alternador_aberto(void) {
    int fd = open("/tmp/alternador.lock", O_RDWR | O_CLOEXEC); if (fd < 0) return 0;
    int r = flock(fd, LOCK_EX | LOCK_NB) < 0; close(fd);   /* fechar solta o nosso lock, se o pegamos */
    return r;
}
static double agora_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int overlay_main(int argc, char **argv) {
    carrega_perfil(&pf, argc > 1 ? argv[1] : "padrao", 1);
    if (argc <= 2 && processo_existe("controle", getpid(), 0)) return 0;   /* um controle avulso por vez */
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    for (int b = 0; b < NTECLAS; b++) { KeySym ks = XStringToKeysym(pf.tecla[b]); kc[b] = ks != NoSymbol ? XKeysymToKeycode(d, ks) : 0; }
    /* saída por uinput (15/12): criada antes do jogo abrir (o jogo e o X precisam ver o dispositivo novo); sem
     * /dev/uinput (módulo ausente, sem permissão) fica no XTest */
    if (pf.saida && (ui_fd = ui_abre(pf.saida)) >= 0) saida_ef = pf.saida;
    else if (pf.saida) fprintf(stderr, "controle: /dev/uinput indisponível, usando o XTest\n");
    geometria_em(&pf, W, H, g, visivel, 1.0);
    XSetWindowAttributes at; at.override_redirect = True; at.background_pixel = BlackPixel(d, scr);
    win = XCreateWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel, &at);
    XStoreName(d, win, "Controle");
    XClassHint ch = {"controle", "Controle"}; XSetClassHint(d, win, &ch);
    XSelectInput(d, win, ExposureMask);
    /* 14/12: subir por cima do jogo só quando outra janela aparece ou muda de lugar na pilha (antes: XRaiseWindow a
     * cada 300 ms, o tempo todo) */
    XSelectInput(d, RootWindow(d, scr), SubstructureNotifyMask);
    aplica_recorte();
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int tfd = abre_touch();
    if (tfd < 0) fprintf(stderr, "controle: touch não encontrado\n");
    pid_t jogo = 0;   /* 0 = modo avulso (sem jogo; fecha só pelo ✕) */
    if (argc > 2) { jogo = fork(); if (jogo == 0) { execvp(argv[2], argv + 2); _exit(127); } sleep(1); }
    /* mostrar=nunca: a janela nem aparece (custo de desenho zero; os toques seguem pelo /dev/input);
     * mostrar=inicio: aparece por 3 s para lembrar onde ficam os botões */
    int mapeado = pf.mostrar != 2; double esconde_em = pf.mostrar == 1 ? agora_s() + 3 : 0;
    if (mapeado) XMapRaised(d, win);
    XFlush(d);
    int preso = 0, sobe = 0; double ult_sobe = 0;
    for (;;) {
        if (jogo > 0 && waitpid(jogo, NULL, WNOHANG) == jogo) break;   /* o jogo fechou: fecha junto */
        if (fechar_pedido) { if (jogo > 0) { kill(jogo, SIGTERM); usleep(500000); kill(jogo, SIGKILL); } break; }
        if (mapeado && esconde_em > 0 && agora_s() >= esconde_em) { XUnmapWindow(d, win); XFlush(d); mapeado = 0; esconde_em = 0; }
        int alt = alternador_aberto();
        if (tfd >= 0 && pf.prender && !alt && !preso) { preso = !ioctl(tfd, EVIOCGRAB, 1); }
        if (tfd >= 0 && preso && alt) { ioctl(tfd, EVIOCGRAB, 0); preso = 0; memset(ativo, 0, sizeof ativo); atualiza_botoes(); }
        if (sobe && mapeado && !alt && agora_s() - ult_sobe > 0.2) { XRaiseWindow(d, win); XFlush(d); ult_sobe = agora_s(); sobe = 0; }
        fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
        if (tfd >= 0) { FD_SET(tfd, &fs); if (tfd > mx) mx = tfd; }
        int pulsa = pwm_aplica() | turbo_aplica();
        struct timeval tv = {0, pulsa ? 10000 : sobe || esconde_em > 0 ? 200000 : 500000};
        select(mx + 1, &fs, NULL, NULL, &tv);
        while (XPending(d)) { XEvent e; XNextEvent(d, &e);
            if (e.type == Expose && e.xexpose.count == 0) desenha();
            else if (e.type == MapNotify && e.xmap.window != win) sobe = 1;
            else if (e.type == ConfigureNotify && e.xconfigure.window != win) sobe = 1; }
        if (tfd >= 0 && FD_ISSET(tfd, &fs)) {
            struct input_event ev; int sinc = 0;
            while (read(tfd, &ev, sizeof ev) == sizeof ev) {
                if (ev.type == EV_ABS) {
                    if (ev.code == ABS_MT_SLOT) slot = ev.value >= 0 && ev.value < DEDOS ? ev.value : 0;
                    else if (ev.code == ABS_MT_TRACKING_ID) ativo[slot] = ev.value >= 0;
                    else if (ev.code == ABS_MT_POSITION_X) dx_[slot] = ev.value;
                    else if (ev.code == ABS_MT_POSITION_Y) dy_[slot] = ev.value;
                } else if (ev.type == EV_SYN) sinc = 1;
            }
            if (sinc) { atualiza_botoes(); pwm_aplica(); turbo_aplica(); mantem_acordado(); }
        }
    }
    for (int b = 0; b < NTECLAS; b++) if ((estado[b] || (b <= DIREITA && tec_dir[b])) && (saida_ef != 2 || b > DIREITA)) envia(b, 0);   /* solta tudo */
    saida_fecha();   /* uinput: solta, zera eixos/hat e destrói o dispositivo */
    if (tfd >= 0) ioctl(tfd, EVIOCGRAB, 0);
    XFlush(d); return 0;
}

/* ---------- tela de configuração (controle --config) ---------- */
static int lista_aberta;   /* retrato: lista de jogos em tela cheia (tocar no nome do jogo abre) */
#define ESQ_W (W < 600 ? (lista_aberta ? W : 0) : 200)   /* 19/12: em retrato o painel usa a largura toda */
#define MAXJ 40
static char jid[MAXJ][48], jnome[MAXJ][64]; static int nj, jsel, rol_l, picker = -1, cfg_rol, cfg_rol_max; static char aviso[120];
static Perfil cp;   /* perfil em edição */
static const char *TECLAS_OPC[][2] = {
    {"Up", "Seta ↑"}, {"Down", "Seta ↓"}, {"Left", "Seta ←"}, {"Right", "Seta →"}, {"Return", "Enter"}, {"Escape", "Esc"},
    {"space", "Espaço"}, {"Control_L", "Ctrl"}, {"Alt_L", "Alt"}, {"Shift_L", "Shift"}, {"Tab", "Tab"}, {"BackSpace", "Apagar"},
    {"z", "Z"}, {"x", "X"}, {"a", "A"}, {"s", "S"}, {"q", "Q"}, {"w", "W"}, {"e", "E"}, {"d", "D"}, {"c", "C"}, {"y", "Y"}, {"n", "N"},
    {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"F1", "F1"}, {"F2", "F2"}, {"F3", "F3"}, {"F4", "F4"}, {"F5", "F5"}, {"F6", "F6"}, {"F7", "F7"}, {"F8", "F8"}, {"F9", "F9"}, {"F10", "F10"},
    {"bracketleft", "["}, {"bracketright", "]"}, {"Page_Up", "PgUp"}, {"Page_Down", "PgDn"}, {"Home", "Home"}, {"End", "End"},
    {"Insert", "Ins"}, {"Delete", "Del"}, {"p", "P"}};
#define NOPC ((int)(sizeof TECLAS_OPC / sizeof TECLAS_OPC[0]))
static const char *nome_tecla(const char *ks) { for (int i = 0; i < NOPC; i++) if (!strcmp(TECLAS_OPC[i][0], ks)) return TECLAS_OPC[i][1]; return ks; }
static void nome_do_jogo(const char *id, char *o, size_t n) {
    Perfil p; carrega_perfil(&p, id, 0);
    if (p.nome[0]) { snprintf(o, n, "%s", p.nome); return; }
    /* procura o atalho do jogo: Exec com "jogar ID " ou "jogo-ID" */
    DIR *dp = opendir("/usr/share/applications"); struct dirent *e; char a[400], l[400], nm[64] = "", j1[64], j2[64];
    snprintf(j1, sizeof j1, "jogar %s ", id); snprintf(j2, sizeof j2, "jogo-%s", id);
    while (dp && (e = readdir(dp)) && !nm[0]) {
        if (!strstr(e->d_name, ".desktop")) continue;
        snprintf(a, sizeof a, "/usr/share/applications/%s", e->d_name); FILE *f = fopen(a, "r"); if (!f) continue;
        char nome_l[64] = ""; int casa = 0;
        while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0;
            if (!strncmp(l, "Name=", 5)) snprintf(nome_l, sizeof nome_l, "%s", l + 5);
            if (!strncmp(l, "Exec=", 5) && (strstr(l, j1) || strstr(l, j2) || (!strcmp(id, "retroarch") && strstr(l, "retroarch-sistema")))) casa = 1; }
        fclose(f); if (casa && nome_l[0]) snprintf(nm, sizeof nm, "%s", !strcmp(id, "retroarch") ? "Emuladores (RetroArch)" : nome_l);
    }
    if (dp) closedir(dp);
    if (nm[0]) snprintf(o, n, "%s", nm); else { snprintf(o, n, "%s", id); if (o[0] >= 'a' && o[0] <= 'z') o[0] -= 32; }
}
static char (*ord_nome)[64];   /* nomes usados pelo qsort */
static int cmp_j(const void *a, const void *b) { return strcasecmp(ord_nome[*(const int *)a], ord_nome[*(const int *)b]); }
/* lista agrupada (19/12): Padrão → Emuladores → Jogos → Jogos de DOS. Cabeçalho de grupo = jid vazio (não seleciona). */
static int eh_emulador(const char *id, const char *nome) { return !strcmp(id, "retroarch") || !strcmp(id, "stella") || strstr(nome, "Emulador") != NULL; }
static void poe_grupo(const char *titulo, char tid[][48], char tnome[][64], int nt) {
    if (!nt || nj >= MAXJ - 1) return;
    int idx[MAXJ]; for (int i = 0; i < nt; i++) idx[i] = i;
    ord_nome = tnome; qsort(idx, nt, sizeof(int), cmp_j);
    jid[nj][0] = 0; snprintf(jnome[nj], 64, "%s", titulo); nj++;
    for (int i = 0; i < nt && nj < MAXJ; i++) { snprintf(jid[nj], 48, "%s", tid[idx[i]]); snprintf(jnome[nj], 64, "%s", tnome[idx[i]]); nj++; }
}
static void le_jogos(void) {
    nj = 0; snprintf(jid[nj], 48, "padrao"); snprintf(jnome[nj], 64, "Padrão (todos)"); nj++;
    static char eid[MAXJ][48], enome[MAXJ][64], gid[MAXJ][48], gnome[MAXJ][64], did[MAXJ][48], dnome[MAXJ][64];
    int ne = 0, ng = 0, nd = 0; char tid[48], tnome[64];
    DIR *dp = opendir("/usr/share/estacao/controles"); struct dirent *e;
    while (dp && (e = readdir(dp))) {
        char *ext = strstr(e->d_name, ".conf"); if (!ext || ext[5] || !strcmp(e->d_name, "padrao.conf") || !strcmp(e->d_name, "dos.conf")) continue;
        snprintf(tid, 48, "%.*s", (int)(ext - e->d_name), e->d_name); nome_do_jogo(tid, tnome, 64);
        if (eh_emulador(tid, tnome)) { if (ne < MAXJ) { snprintf(eid[ne], 48, "%s", tid); snprintf(enome[ne], 64, "%s", tnome); ne++; } }
        else if (ng < MAXJ) { snprintf(gid[ng], 48, "%s", tid); snprintf(gnome[ng], 64, "%s", tnome); ng++; }
    }
    if (dp) closedir(dp);
    /* jogos de DOS: pastas de Início/DOS com controle.conf ou jogo.ini (nome do NOME= do jogo.ini) */
    dp = opendir(DOS_DIR);
    while (dp && (e = readdir(dp)) && nd < MAXJ) {
        if (e->d_name[0] == '.') continue;
        char a[400], b[400]; snprintf(a, sizeof a, "%s/%s/jogo.ini", DOS_DIR, e->d_name); snprintf(b, sizeof b, "%s/%s/controle.conf", DOS_DIR, e->d_name);
        int tem_ini = access(a, R_OK) == 0; if (!tem_ini && access(b, R_OK)) continue;
        dos_id_da_pasta(e->d_name, did[nd], 48); snprintf(dnome[nd], 64, "%s", e->d_name);
        FILE *f = tem_ini ? fopen(a, "r") : NULL; char l[160];
        while (f && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (!strncmp(l, "NOME=", 5) && l[5]) snprintf(dnome[nd], 64, "%s", l + 5); }
        if (f) fclose(f);
        nd++;
    }
    if (dp) closedir(dp);
    poe_grupo("Emuladores", eid, enome, ne);
    poe_grupo("Jogos", gid, gnome, ng);
    poe_grupo("Jogos de DOS", did, dnome, nd);
}
static void seleciona(int i) {
    jsel = i; picker = -1; cfg_rol = 0;
    if (!strcmp(jid[i], "padrao")) { carrega_perfil(&cp, "/nao/existe", 0); char a[300]; snprintf(a, sizeof a, "%s/padrao.conf", dir_usuario()); le_arquivo(&cp, a); }
    else carrega_perfil(&cp, jid[i], 1);
}
static void salva(void) { if (grava_perfil(jid[jsel], &cp)) snprintf(aviso, sizeof aviso, "Não consegui gravar."); else snprintf(aviso, sizeof aviso, "Salvo."); }
static int usa_controle(void) { if (!strcmp(jid[jsel], "padrao")) return 1; char k[64]; snprintf(k, sizeof k, "controle_%s", jid[jsel]); return conf_le_int(k, 1); }
static void pilula_opc(double x, double y, double w, const char *rot, int sel, int id) {
    est_pilula(cr, x, y, w, 36, rot, sel ? T.destaque : "#5b7894", !sel, 13); zona(x - 3, y - 6, w + 6, 48, id);
}
static void desenha_cfg(void) {
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    est_fundo(cr, W, H);
    double X = ESQ_W + 16, CWd = W - ESQ_W - 32, y = 8 - cfg_rol;
    /* cabeçalho */
    est_cor(cr, "#2d6cdf", 1); est_ret(cr, X, y + 10, 42, 42, 12); cairo_fill(cr); est_glifo(cr, "controle", X + 21, y + 31, 24, "#ffffff", 1);
    if (W < 600) { char t[80]; snprintf(t, sizeof t, "%s ▾", jnome[jsel]); est_cor(cr, T.texto, 1); est_texto(cr, t, X + 56, y + 29, 17, 1, 0, CWd - 200);
        est_cor(cr, T.destaque, 1); est_texto(cr, "toque para trocar de jogo", X + 56, y + 48, 12, 0, 0, CWd - 200);
        zona(X - 8, y + 4, CWd - 140, 56, 60); }
    else {
    est_cor(cr, T.texto, 1); est_texto(cr, jnome[jsel], X + 56, y + 29, 18, 1, 0, CWd - 210);
    est_cor(cr, T.texto2, 1); est_texto(cr, !strcmp(jid[jsel], "padrao") ? "vale para os jogos sem ajuste próprio" : "ajustes deste jogo", X + 56, y + 48, 12, 0, 0, CWd - 210); }
    est_pilula(cr, X + CWd - 128, y + 13, 128, 38, "Testar", T.ok, 0, 13.5); zona(X + CWd - 132, y + 6, 136, 52, 5);
    y += 66;
    /* prévia (escala 0.42) */
    double pw = CWd, ph = pw * 480.0 / 800.0 * 0.62; if (ph > 190) ph = 190; double esc = ph / 480.0, pwr = 800 * esc;
    est_cartao(cr, X, y, CWd, ph + 16, 0);
    cairo_save(cr); cairo_translate(cr, X + (CWd - pwr) / 2, y + 8);
    est_cor(cr, "#1b2733", 1); est_ret(cr, 0, 0, pwr, ph, 8); cairo_fill(cr);
    { Geo gg[NB]; int vis[NB]; double ojx = joy_x, ojy = joy_y, ojr = joy_r, ojk = joy_k; double okx = kx, oky = ky; kx = ky = 0;
      geometria_em(&cp, pwr, ph, gg, vis, esc); desenha_controle(cr, gg, vis, NULL, cp.joystick, cp.tamanho / 100.0 * esc, !cp.vazado);
      if (!usa_controle()) { est_cor(cr, "#000000", 0.55); est_ret(cr, 0, 0, pwr, ph, 8); cairo_fill(cr);
          est_cor(cr, "#ffffff", 1); est_texto(cr, "controle desligado neste jogo", pwr / 2, ph / 2 + 5, 14, 1, 1, 0); }
      joy_x = ojx; joy_y = ojy; joy_r = ojr; joy_k = ojk; kx = okx; ky = oky; }
    cairo_restore(cr);
    y += ph + 30;
    /* opções */
    if (strcmp(jid[jsel], "padrao")) {
        est_cartao(cr, X, y, CWd, 58, 0);
        est_cor(cr, T.texto, 1); est_texto(cr, "Usar o controle neste jogo", X + 18, y + 25, 14.5, 1, 0, CWd - 120);
        est_cor(cr, T.texto2, 1); est_texto(cr, "abre junto com o jogo", X + 18, y + 44, 11.5, 0, 0, CWd - 120);
        int lig = usa_controle(); double sx = X + CWd - 72, cy = y + 29;
        est_cor(cr, lig ? T.ok : (T.escuro ? "#4a5d72" : "#b8c6d4"), 1); est_ret(cr, sx, cy - 16, 54, 32, 16); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_arc(cr, lig ? sx + 38 : sx + 16, cy, 12.5, 0, 2 * M_PI); cairo_fill(cr); zona(sx - 20, cy - 28, 90, 56, 6);
        y += 70;
    }
    est_cartao(cr, X, y, CWd, 11 * 58, 0);
    est_cor(cr, T.texto, 1); est_texto(cr, "Direção", X + 18, y + 34, 14.5, 1, 0, 0);
    pilula_opc(X + CWd - 296, y + 11, 136, "Direcional", !cp.joystick, 10); pilula_opc(X + CWd - 150, y + 11, 136, "Joystick", cp.joystick, 11);
    est_cor(cr, T.texto2, 0.18); cairo_rectangle(cr, X + 16, y + 58, CWd - 32, 1); cairo_fill(cr);
    est_cor(cr, T.texto, 1); est_texto(cr, "Botões", X + 18, y + 92, 14.5, 1, 0, 0);
    pilula_opc(X + CWd - 296, y + 69, 88, "2", cp.botoes == 2, 12); pilula_opc(X + CWd - 198, y + 69, 88, "4", cp.botoes == 4, 13); pilula_opc(X + CWd - 100, y + 69, 88, "6", cp.botoes == 6, 14);
    est_cor(cr, T.texto2, 0.18); cairo_rectangle(cr, X + 16, y + 116, CWd - 32, 1); cairo_fill(cr);
    est_cor(cr, T.texto, 1); est_texto(cr, "Tamanho", X + 18, y + 150, 14.5, 1, 0, 0);
    { char v[16]; snprintf(v, sizeof v, "%d%%", cp.tamanho); double sw = 176, sx = X + CWd - 14 - sw, cy = y + 145;
      est_cor(cr, T.escuro ? "#0e151d" : "#e6eef6", 1); est_ret(cr, sx, cy - 19, sw, 38, 19); cairo_fill(cr);
      for (int k = 0; k < 2; k++) { double bx = k ? sx + sw - 19 : sx + 19; est_cor(cr, T.destaque, 1); cairo_arc(cr, bx, cy, 17, 0, 2 * M_PI); cairo_fill(cr);
          est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 2.8); cairo_move_to(cr, bx - 6.5, cy); cairo_line_to(cr, bx + 6.5, cy);
          if (k) { cairo_move_to(cr, bx, cy - 6.5); cairo_line_to(cr, bx, cy + 6.5); } cairo_stroke(cr); zona(bx - 25, cy - 25, 50, 50, 15 + k); }
      est_cor(cr, T.texto, 1); est_texto(cr, v, sx + sw / 2, cy + 5, 14, 1, 1, 0); }
    est_cor(cr, T.texto2, 0.18); cairo_rectangle(cr, X + 16, y + 174, CWd - 32, 1); cairo_fill(cr);
    est_cor(cr, T.texto, 1); est_texto(cr, "Mostrar", X + 18, y + 208, 14.5, 1, 0, 0);
    est_cor(cr, T.texto2, 1); est_texto(cr, "escondido = jogo mais leve", X + 18, y + 224, 10.5, 0, 0, 0);
    pilula_opc(X + CWd - 336, y + 185, 100, "Sempre", cp.mostrar == 0, 17); pilula_opc(X + CWd - 228, y + 185, 112, "No início", cp.mostrar == 1, 18);
    pilula_opc(X + CWd - 108, y + 185, 94, "Nunca", cp.mostrar == 2, 19);
    est_cor(cr, T.texto2, 0.18); cairo_rectangle(cr, X + 16, y + 232, CWd - 32, 1); cairo_fill(cr);
    est_cor(cr, cp.joystick ? T.texto : T.texto2, 1); est_texto(cr, "Sensibilidade", X + 18, y + 266, 14.5, 1, 0, 0);
    est_cor(cr, T.texto2, 1); est_texto(cr, cp.joystick ? "do joystick: menos = anda mais devagar" : "vale no modo Joystick", X + 18, y + 282, 10.5, 0, 0, 0);
    { char NSb[40]; int nn = cp.sens < 1 ? 1 : cp.sens > 15 ? 15 : cp.sens;
      if (nn == 15) snprintf(NSb, sizeof NSb, "15 · máxima"); else snprintf(NSb, sizeof NSb, "%d de 15", nn);
      double sw = 210, sx = X + CWd - 14 - sw, cy = y + 261;
      est_cor(cr, T.escuro ? "#0e151d" : "#e6eef6", 1); est_ret(cr, sx, cy - 19, sw, 38, 19); cairo_fill(cr);
      for (int k = 0; k < 2; k++) { double bx = k ? sx + sw - 19 : sx + 19; est_cor(cr, T.destaque, 1); cairo_arc(cr, bx, cy, 17, 0, 2 * M_PI); cairo_fill(cr);
          est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 2.8); cairo_move_to(cr, bx - 6.5, cy); cairo_line_to(cr, bx + 6.5, cy);
          if (k) { cairo_move_to(cr, bx, cy - 6.5); cairo_line_to(cr, bx, cy + 6.5); } cairo_stroke(cr); zona(bx - 25, cy - 25, 50, 50, 22 + k); }
      est_cor(cr, T.texto, 1); est_texto(cr, NSb, sx + sw / 2, cy + 5, 13.5, 1, 1, 0); }
    /* saída (15/12): XTest (padrão) / teclado uinput / gamepad uinput */
    est_cor(cr, T.texto2, 0.18); cairo_rectangle(cr, X + 16, y + 290, CWd - 32, 1); cairo_fill(cr);
    est_cor(cr, T.texto, 1); est_texto(cr, "Saída", X + 18, y + 324, 14.5, 1, 0, 0);
    est_cor(cr, T.texto2, 1);
    est_texto(cr, cp.saida && access("/dev/uinput", F_OK) ? "sem /dev/uinput: usa o X" : cp.saida == 2 ? "jogos que leem controle" : cp.saida == 1 ? "teclado virtual do kernel" : "teclas pelo X (padrão)",
              X + 18, y + 340, 10.5, 0, 0, CWd - 392);
    pilula_opc(X + CWd - 372, y + 301, 112, "Teclado (X)", cp.saida == 0, 24); pilula_opc(X + CWd - 252, y + 301, 140, "Teclado (uinput)", cp.saida == 1, 25);
    pilula_opc(X + CWd - 104, y + 301, 90, "Gamepad", cp.saida == 2, 26);
    /* 19/12 (A7): lado, joystick flutuante, visual, turbo, atalhos */
    { double ry = y + 358; const char *sep = T.texto2;
#define LINHA_CV(rot, sub) do { est_cor(cr, sep, 0.18); cairo_rectangle(cr, X + 16, ry - 10, CWd - 32, 1); cairo_fill(cr); \
        est_cor(cr, T.texto, 1); est_texto(cr, rot, X + 18, ry + 24, 14.5, 1, 0, 0); \
        est_cor(cr, T.texto2, 1); est_texto(cr, sub, X + 18, ry + 40, 10.5, 0, 0, CWd - 330); } while (0)
      LINHA_CV("Lado", cp.canhoto ? "direção à direita, botões à esquerda" : "direção à esquerda, botões à direita");
      pilula_opc(X + CWd - 296, ry + 1, 136, "Destro", !cp.canhoto, 30); pilula_opc(X + CWd - 150, ry + 1, 136, "Canhoto", cp.canhoto, 31); ry += 58;
      LINHA_CV("Joystick", cp.joystick ? (cp.flutua ? "nasce onde o dedo encosta" : "fica sempre no mesmo lugar") : "vale no modo Joystick");
      pilula_opc(X + CWd - 296, ry + 1, 136, "Fixo", !cp.flutua, 32); pilula_opc(X + CWd - 150, ry + 1, 136, "Flutuante", cp.flutua, 33); ry += 58;
      LINHA_CV("Visual", cp.vazado ? "só contorno: o jogo aparece por dentro" : "botões cheios");
      pilula_opc(X + CWd - 296, ry + 1, 136, "Cheio", !cp.vazado, 34); pilula_opc(X + CWd - 150, ry + 1, 136, "Vazado", cp.vazado, 35); ry += 58;
      LINHA_CV("Turbo", "segurar = repete o botão");
      { int nb = cp.botoes == 2 ? 2 : cp.botoes == 4 ? 4 : 6; double bw = 52, x0 = X + CWd - 14 - (nb + 1) * (bw + 6) - 34;
        static const int ORD[6] = {BX, BCIRC, BQUAD, BTRI, BL, BR};
        pilula_opc(x0, ry + 1, bw + 34, "Não", cp.turbo < 0, 36); x0 += bw + 40;
        for (int i = 0; i < nb; i++) { pilula_opc(x0, ry + 1, bw, ROTULO[ORD[i]], cp.turbo == ORD[i], 37 + ORD[i] - BX); x0 += bw + 6; } }
      ry += 58;
      LINHA_CV("Atalhos", "MENU, SALVAR, CARREGAR e PAUSA no alto");
      pilula_opc(X + CWd - 296, ry + 1, 136, "Não", !cp.atalhos, 43); pilula_opc(X + CWd - 150, ry + 1, 136, "Sim", cp.atalhos, 44);
#undef LINHA_CV
    }
    y += 11 * 58 + 16;
    /* teclas */
    est_cor(cr, T.texto2, 1); est_texto(cr, "TECLAS (toque para trocar)", X + 6, y + 14, 11.5, 1, 0, 0); y += 22;
    int lista[NTECLAS], nl = 0;
    for (int b = 0; b < NTECLAS; b++) {
        if ((b == BQUAD || b == BTRI) && cp.botoes == 2) continue;
        if ((b == BL || b == BR) && cp.botoes != 6) continue;
        if (b >= BMENU && b <= BPAUSA && !cp.atalhos) continue;
        lista[nl++] = b;
    }
    int col = 3, lin = (nl + col - 1) / col; double cw = (CWd - 2 * 10) / col, chh = 50;
    for (int i = 0; i < nl; i++) {
        int b = lista[i]; double bx = X + (i % col) * (cw + 10), by = y + (i / col) * (chh + 8);
        est_cartao(cr, bx, by, cw, chh, 0);
        est_cor(cr, (b <= DIREITA || b >= SELECT) ? T.texto : cor_de(b), 1); est_texto(cr, ROTULO[b], bx + 14, by + 31, b >= SELECT || b <= DIREITA ? 13 : 16, 1, 0, 80);
        est_cor(cr, T.texto, 1); est_texto(cr, nome_tecla(cp.tecla[b]), bx + cw - 14, by + 31, 14, 0, 2, cw - 90);
        zona(bx, by, cw, chh, 100 + b);
    }
    y += lin * (chh + 8) + 8;
    { const char *r = "Restaurar o padrão deste jogo"; double bw = 300; est_pilula(cr, X + (CWd - bw) / 2, y, bw, 40, r, T.perigo, 1, 13); zona(X + (CWd - bw) / 2, y - 4, bw, 48, 7); y += 56; }
    cfg_rol_max = (int)(y + cfg_rol - H + 6); if (cfg_rol_max < 0) cfg_rol_max = 0;
    if (aviso[0]) { cairo_select_font_face(cr, "DejaVu Sans", 0, 0); cairo_set_font_size(cr, 12.5 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(cr, aviso, &te); double aw = te.x_advance + 36, ax = X + (CWd - aw) / 2, ay = H - 52;
        est_cor(cr, "#0b1219", 0.88); est_ret(cr, ax, ay, aw, 38, 19); cairo_fill(cr); est_cor(cr, "#ffffff", 1); est_texto(cr, aviso, ax + aw / 2, ay + 24, 12.5, 0, 1, 0); }
    /* lateral: jogos */
    est_cor(cr, T.lateral, 1); cairo_rectangle(cr, 0, 0, ESQ_W, H); cairo_fill(cr);
    est_cor(cr, "#000000", T.escuro ? 0.3 : 0.06); cairo_rectangle(cr, ESQ_W, 0, 3, H); cairo_fill(cr);
    for (int i = 0; i < nj && ESQ_W > 0; i++) {   /* retrato com a lista fechada: sem lateral */
        double cy = 8 + i * 44 - rol_l; if (cy < -44 || cy > H) continue;
        if (!jid[i][0]) {   /* cabeçalho do grupo */
            est_cor(cr, T.texto2, 1); est_texto(cr, jnome[i], 14, cy + 30, 11.5, 1, 0, ESQ_W - 24);
            est_cor(cr, T.texto2, 0.25); cairo_rectangle(cr, 14, cy + 37, ESQ_W - 28, 1); cairo_fill(cr);
            continue;
        }
        int dos = !strncmp(jid[i], "dos-", 4);
        est_item_lateral(cr, 8, cy, ESQ_W - 16, 38, i == jsel, i ? "controle" : "estrela", i ? (dos ? "#7a5cd6" : "#2d6cdf") : "#e0a32e", jnome[i], -1, 0);
        zona(0, cy, ESQ_W, 40, 1000 + i);
    }
    /* seletor de tecla */
    if (picker >= 0) {
        est_cor(cr, "#000000", 0.55); cairo_paint(cr); zonas_limpa();
        double fx = 24, fy = 10, fw = W - 48, fh = H - 20;
        est_cartao(cr, fx, fy, fw, fh, 0);
        char t[80]; snprintf(t, sizeof t, "Tecla do botão %s", ROTULO[picker]);
        est_cor(cr, T.texto, 1); est_texto(cr, t, fx + 20, fy + 30, 16, 1, 0, 0);
        est_pilula(cr, fx + fw - 140, fy + 10, 120, 34, "Cancelar", "#8a9bb0", 1, 13); zona(fx + fw - 144, fy + 4, 128, 46, 8);
        int cols = 7; double bw = (fw - 40 - (cols - 1) * 8) / cols, bh = 42;
        for (int i = 0; i < NOPC; i++) {
            double bx = fx + 20 + (i % cols) * (bw + 8), by = fy + 58 + (i / cols) * (bh + 8);
            int s = !strcmp(cp.tecla[picker], TECLAS_OPC[i][0]);
            est_pilula(cr, bx, by, bw, bh, TECLAS_OPC[i][1], s ? T.destaque : "#5b7894", !s, 13); zona(bx, by, bw, bh, 2000 + i);
        }
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static void toque_cfg(int z) {
    aviso[0] = 0;
    if (picker >= 0) {
        if (z >= 2000 && z < 2000 + NOPC) { snprintf(cp.tecla[picker], sizeof cp.tecla[picker], "%s", TECLAS_OPC[z - 2000][0]); salva(); }
        if (z == 8 || z >= 2000) picker = -1;
        return;
    }
    if (z >= 1000 && z < 1000 + nj && jid[z - 1000][0]) { seleciona(z - 1000); lista_aberta = 0; return; }
    if (z == 60) { lista_aberta = 1; return; }
    if (z >= 100 && z < 100 + NTECLAS) { picker = z - 100; return; }
    switch (z) {
    case 5: { char c[128]; snprintf(c, sizeof c, "controle %s", jid[jsel]); est_executa(c); break; }
    case 6: { char k[64], v[4]; snprintf(k, sizeof k, "controle_%s", jid[jsel]); snprintf(v, sizeof v, "%d", !usa_controle()); conf_grava(k, v); break; }
    case 7: { char a[300]; snprintf(a, sizeof a, "%s/%s.conf", dir_usuario(), jid[jsel]); unlink(a); seleciona(jsel); snprintf(aviso, sizeof aviso, "Padrão restaurado."); break; }
    case 10: cp.joystick = 0; salva(); break;
    case 11: cp.joystick = 1; salva(); break;
    case 12: case 13: case 14: cp.botoes = z == 12 ? 2 : z == 13 ? 4 : 6; salva(); break;
    case 15: if (cp.tamanho > 80) cp.tamanho -= 10; salva(); break;
    case 16: if (cp.tamanho < 130) cp.tamanho += 10; salva(); break;
    case 17: case 18: case 19: cp.mostrar = z - 17; salva(); break;
    case 22: if (cp.sens > 1) cp.sens--; salva(); break;
    case 23: if (cp.sens < 15) cp.sens++; salva(); break;
    case 24: case 25: case 26: cp.saida = z - 24; salva(); break;
    case 30: case 31: cp.canhoto = z - 30; salva(); break;
    case 32: case 33: cp.flutua = z - 32; salva(); break;
    case 34: case 35: cp.vazado = z - 34; salva(); break;
    case 36: cp.turbo = -1; salva(); break;
    case 37: case 38: case 39: case 40: case 41: case 42: cp.turbo = BX + z - 37; salva(); break;
    case 43: case 44: cp.atalhos = z - 43; salva(); break;
    }
}
static int config_main(int argc, char **argv) {
    prctl(PR_SET_NAME, "controle-cfg");   /* o overlay (comm "controle") não confunde com esta tela */
    le_jogos(); jsel = 0;
    if (argc > 2) for (int i = 0; i < nj; i++) if (!strcmp(jid[i], argv[2])) jsel = i;
    seleciona(jsel);
    if (getenv("CTRL_PNG")) {   /* pré-visualização sem X */
        tema_carrega(); H = 414; if (getenv("CTRL_W")) W = atoi(getenv("CTRL_W")); lista_aberta = getenv("CTRL_LISTA") != NULL; if (getenv("CTRL_H")) H = atoi(getenv("CTRL_H")); if (getenv("CTRL_JOY")) cp.joystick = 1; if (getenv("CTRL_B")) cp.botoes = atoi(getenv("CTRL_B"));
        if (getenv("CTRL_PICK")) picker = BX; if (getenv("CTRL_ROL")) cfg_rol = atoi(getenv("CTRL_ROL"));
        if (getenv("CTRL_SAIDA")) cp.saida = atoi(getenv("CTRL_SAIDA"));
        cp.canhoto |= getenv("CTRL_CANHOTO") != NULL; cp.vazado |= getenv("CTRL_VAZADO") != NULL; cp.flutua |= getenv("CTRL_FLUT") != NULL;
        cp.atalhos |= getenv("CTRL_ATALHOS") != NULL;
        if (getenv("CTRL_TURBO")) cp.turbo = BX;
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); desenha_cfg();
        cairo_surface_write_to_png(sup, getenv("CTRL_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    if (est_ja_aberto(d, "controle-config")) return 0;
    signal(SIGCHLD, SIG_IGN);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, "Controle virtual", "controle-config");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int alvo = -1, px = 0, py = 0, r0 = 0, apertado = 0, arrastou = 0; XEvent e;
    for (;;) {
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha_cfg();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha_cfg();
        } else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) { if (picker >= 0) { picker = -1; desenha_cfg(); } else break; }
        else if (e.type == ButtonPress && e.xbutton.button == 1) {
            alvo = zona_em(e.xbutton.x, e.xbutton.y); px = e.xbutton.x; py = e.xbutton.y; apertado = 1; arrastou = 0;
            r0 = px < ESQ_W ? rol_l : cfg_rol;
            est_realca(cr, sup, px, py); XFlush(d);
        } else if (e.type == MotionNotify && apertado && picker < 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (arrastou || abs(dy) > 12) {
                arrastou = 1;
                if (px < ESQ_W) { int mx = nj * 44 + 16 - H; if (mx < 0) mx = 0; rol_l = r0 - dy; if (rol_l < 0) rol_l = 0; if (rol_l > mx) rol_l = mx; }
                else { cfg_rol = r0 - dy; if (cfg_rol < 0) cfg_rol = 0; if (cfg_rol > cfg_rol_max) cfg_rol = cfg_rol_max; }
                desenha_cfg();
            }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && apertado) {
            apertado = 0;
            if (arrastou) { desenha_cfg(); continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z >= 0 && z == alvo) toque_cfg(z);
            desenha_cfg();
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "--config")) return config_main(argc, argv);
    return overlay_main(argc, argv);
}
