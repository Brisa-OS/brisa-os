/*
 * Brisa Cobrinha 1.0 (14/12): o jogo da cobrinha nativo (C + cairo), feito para o toque e para o A13.
 * 1.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md).
 * Substitui o nSnake no xterm: o X desenhando um terminal colorido inteiro a cada quadro, com o controle virtual
 * por cima, deixava o jogo injogável (docs/17). Aqui:
 * - controles na própria janela (direcional grande à direita; deslizar o dedo no campo também vira a cobra);
 *   nada por cima do jogo, nenhum recorte;
 * - desenho incremental: a cada passo só as células que mudam (cabeça, pescoço, rabo, comida) são desenhadas;
 * - vira já no toque (sem esperar soltar); até 2 viradas na fila para curvas rápidas;
 * - velocidade cresce com o tamanho; recorde em ~/.estacao/cobrinha.recorde.
 * Teclado: setas, P/espaço pausa, Enter recomeça, Esc sai.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"

#define CEL 20
#define MAXC 2048
static int PAINEL = 250;   /* largura do painel de controles (cresce com o tamanho dos botões) */
static Display *d; static Window win; static int W = 800, H = 440, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int cols, lins; static double fx, fy;   /* campo: colunas, linhas, canto */
static int cx[MAXC], cy[MAXC], ini, tam;       /* cobra num buffer circular: cabeça em (ini + tam - 1) */
static int dir, fila[2], nfila;                /* 0 cima, 1 direita, 2 baixo, 3 esquerda */
static int comx, comy, pontos, recorde, cresce, estado;   /* estado: 0 pronto, 1 jogando, 2 pausa, 3 fim */
static double prox_passo;
static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
static char arq_rec[300], arq_cfg[300];
/* ajustes (⚙, 14/12, pedido do Alan): lado do direcional, tamanho e espaçamento dos botões */
static int cfg_lado = 0, cfg_tam = 78, cfg_esp = 0, config_aberta;   /* lado: 0 direita, 1 esquerda */
static double PX;   /* x do painel */

static void descarrega(void) { cairo_surface_flush(sup); if (d) XFlush(d); }
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static double intervalo(void) { double i = 0.17 - (tam - 4) * 0.003; return i < 0.075 ? 0.075 : i; }
static int ocupado(int x, int y, int ignora_rabo) {
    for (int k = ignora_rabo ? 1 : 0; k < tam; k++) { int i = (ini + k) % MAXC; if (cx[i] == x && cy[i] == y) return 1; }
    return 0;
}
static void nova_comida(void) {
    int livres = cols * lins - tam; if (livres <= 0) { comx = -1; return; }
    int n = rand() % livres;
    for (int y = 0; y < lins; y++) for (int x = 0; x < cols; x++) if (!ocupado(x, y, 0) && n-- == 0) { comx = x; comy = y; return; }
}
static void le_recorde(void) {
    const char *h = getenv("HOME"); snprintf(arq_rec, sizeof arq_rec, "%s/.estacao/cobrinha.recorde", h ? h : "/root");
    FILE *f = fopen(arq_rec, "r"); if (f) { if (fscanf(f, "%d", &recorde) != 1) recorde = 0; fclose(f); }
}
static void grava_recorde(void) {
    char dir_[300]; snprintf(dir_, sizeof dir_, "%s", arq_rec); char *b = strrchr(dir_, '/'); if (b) { *b = 0; mkdir(dir_, 0755); }
    FILE *f = fopen(arq_rec, "w"); if (f) { fprintf(f, "%d\n", recorde); fclose(f); }
}
static void le_cfg(void) {
    const char *h = getenv("HOME"); snprintf(arq_cfg, sizeof arq_cfg, "%s/.estacao/cobrinha.conf", h ? h : "/root");
    FILE *f = fopen(arq_cfg, "r"); char l[80]; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        if (!strncmp(l, "lado=", 5)) cfg_lado = !strncmp(l + 5, "esquerda", 8);
        else if (!strncmp(l, "tamanho=", 8)) cfg_tam = atoi(l + 8);
        else if (!strncmp(l, "espaco=", 7)) cfg_esp = atoi(l + 7);
    }
    fclose(f);
    cfg_tam = cfg_tam < 56 ? 56 : cfg_tam > 100 ? 100 : cfg_tam;
    cfg_esp = cfg_esp < 0 ? 0 : cfg_esp > 30 ? 30 : cfg_esp;
}
static void grava_cfg(void) {
    char dir_[300]; snprintf(dir_, sizeof dir_, "%s", arq_cfg); char *b = strrchr(dir_, '/'); if (b) { *b = 0; mkdir(dir_, 0755); }
    FILE *f = fopen(arq_cfg, "w"); if (!f) return;
    fprintf(f, "lado=%s\ntamanho=%d\nespaco=%d\n", cfg_lado ? "esquerda" : "direita", cfg_tam, cfg_esp); fclose(f);
}
/* geometria: painel do lado escolhido, largura para caber o direcional; o campo fica com o resto */
static void geometria(void) {
    PAINEL = 3 * cfg_tam + 2 * cfg_esp + 22; if (PAINEL < 250) PAINEL = 250;
    PX = cfg_lado ? 0 : W - PAINEL;
    cols = (W - PAINEL - 20) / CEL; lins = (H - 20) / CEL; if (cols < 8) cols = 8; if (lins < 8) lins = 8;
    fx = (cfg_lado ? PAINEL : 0) + 10 + ((W - PAINEL - 20) - cols * CEL) / 2.0; fy = 10 + ((H - 20) - lins * CEL) / 2.0;
}
static void reinicia(void) {
    ini = 0; tam = 4; dir = 1; nfila = 0; pontos = 0; cresce = 0;
    for (int k = 0; k < tam; k++) { cx[k] = cols / 2 - 3 + k; cy[k] = lins / 2; }
    nova_comida(); estado = 0;
}

/* ---------- desenho ---------- */
static void cel(int x, int y, const char *cor, double enc) {
    double px = fx + x * CEL, py = fy + y * CEL;
    if (!cor) { est_cor(cr, "#0e151d", 1); cairo_rectangle(cr, px, py, CEL, CEL); cairo_fill(cr); return; }
    est_cor(cr, cor, 1); est_ret(cr, px + enc, py + enc, CEL - 2 * enc, CEL - 2 * enc, 4); cairo_fill(cr);
}
static void desenha_comida(void) {
    if (comx < 0) return;
    double px = fx + comx * CEL + CEL / 2.0, py = fy + comy * CEL + CEL / 2.0;
    est_cor(cr, "#e05555", 1); cairo_arc(cr, px, py, CEL * 0.38, 0, 2 * M_PI); cairo_fill(cr);
    est_cor(cr, "#ffffff", 0.45); cairo_arc(cr, px - 3, py - 3, CEL * 0.12, 0, 2 * M_PI); cairo_fill(cr);
}
/* redesenho parcial: o fundo do tema é um degradê, então repinta só o retângulo, recortado */
static void fundo_area(double x, double y, double w, double h) {
    cairo_save(cr); cairo_rectangle(cr, x, y, w, h); cairo_clip(cr); est_fundo(cr, W, H); cairo_restore(cr);
}
static void placar(void) {   /* só a área do placar (redesenho parcial) */
    double x = PX + 10, w = PAINEL - 20;
    fundo_area(x, 8, w, 64);
    char b[64];
    est_cor(cr, T.texto2, 1); est_texto(cr, _("PONTOS"), x + 10, 26, 11, 1, 0, 0); est_texto(cr, _("RECORDE"), x + w - 10, 26, 11, 1, 2, 0);
    snprintf(b, sizeof b, "%d", pontos); est_cor(cr, T.texto, 1); est_texto(cr, b, x + 10, 60, 28, 1, 0, 0);
    snprintf(b, sizeof b, "%d", recorde); est_cor(cr, T.destaque, 1); est_texto(cr, b, x + w - 10, 60, 28, 1, 2, 0);
}
/* direcional: 4 botões grandes (≥ 76 px) com zona de toque maior que o desenho */
static double pad_x, pad_y, pad_b;
static void desenha_pad(void) {
    pad_b = cfg_tam; pad_x = PX + PAINEL / 2.0; pad_y = 92 + (H - 92 - 70) / 2.0 + 10;
    double passo_ = pad_b + cfg_esp;   /* distância entre os centros */
    for (int k = 0; k < 4; k++) {
        double bx = pad_x + DX[k] * passo_ - pad_b / 2, by = pad_y + DY[k] * passo_ - pad_b / 2;
        est_cartao(cr, bx + 3, by + 3, pad_b - 6, pad_b - 6, 0);
        double ax = bx + pad_b / 2, ay = by + pad_b / 2, s = 15, a = (k - 1) * M_PI / 2;   /* k=1 (direita) = 0 rad */
        est_cor(cr, T.texto, 1);
        cairo_move_to(cr, ax + cos(a) * s, ay + sin(a) * s);
        cairo_line_to(cr, ax + cos(a + 2.4) * s, ay + sin(a + 2.4) * s);
        cairo_line_to(cr, ax + cos(a - 2.4) * s, ay + sin(a - 2.4) * s); cairo_close_path(cr); cairo_fill(cr);
        /* zona: o quadrante inteiro em volta do centro do direcional (as bordas do touch são imprecisas) */
        double ex = cfg_esp / 2.0;   /* a zona cobre também metade do espaço entre os botões */
        zona(bx - (DX[k] ? 0 : 20 + ex) + (DX[k] < 0 ? -30 : 0) - (DX[k] > 0 ? ex : 0), by - (DY[k] ? 0 : 20 + ex) + (DY[k] < 0 ? -30 : 0) - (DY[k] > 0 ? ex : 0),
             pad_b + (DX[k] ? 30 + ex : 40 + 2 * ex), pad_b + (DY[k] ? 30 + ex : 40 + 2 * ex), 10 + k);
    }
}
static void desenha_botao_acao(void) {
    double x = PX + 20, w = PAINEL - 40, y = H - 62, g = 52;
    fundo_area(x - 4, y - 4, w + 8, 56);
    const char *r = estado == 1 ? _("Pausar") : estado == 2 ? _("Continuar") : estado == 3 ? _("Jogar de novo") : _("Começar");
    est_pilula(cr, x + g + 8, y, w - g - 8, 46, r, estado == 1 ? "#8a9bb0" : T.ok, 0, 14); zona(x + g + 4, y - 6, w - g - 4, 58, 20);
    /* ⚙ ajustes */
    est_cor(cr, T.escuro ? "#3a4d61" : "#9db4cc", 1); est_ret(cr, x, y, g, 46, 23); cairo_fill(cr);
    est_glifo(cr, "engrenagem", x + g / 2, y + 23, 22, "#ffffff", 1); zona(x - 4, y - 6, g + 8, 58, 21);
}
static void mensagem(void) {
    if (estado == 1) return;
    const char *t = estado == 0 ? _("Toque em Começar") : estado == 2 ? _("Pausa") : _("Fim de jogo");
    const char *s = estado == 0 ? _("setas ou deslize o dedo no campo") : estado == 2 ? _("toque em Continuar") : _("toque em Jogar de novo");
    double w = 300, h = 96, x = fx + cols * CEL / 2.0 - w / 2, y = fy + lins * CEL / 2.0 - h / 2;
    est_cor(cr, "#0b1219", 0.88); est_ret(cr, x, y, w, h, 14); cairo_fill(cr);
    est_cor(cr, "#ffffff", 1); est_texto(cr, t, x + w / 2, y + 42, 22, 1, 1, 0);
    est_cor(cr, "#b8c6d4", 1); est_texto(cr, s, x + w / 2, y + 72, 13, 0, 1, 0);
}
/* ajustes: cartão por cima do campo (o direcional ao lado muda ao vivo) */
static void opc(double x, double y, double w, const char *r, int sel, int z) {
    est_pilula(cr, x, y, w, 40, r, sel ? T.destaque : "#5b7894", !sel, 13.5); zona(x - 3, y - 6, w + 6, 52, z);
}
static void maismenos(double x, double y, const char *v, int zm, int zp) {
    for (int k = 0; k < 2; k++) {
        double bx = k ? x + 150 : x + 20, cy = y + 20;
        est_cor(cr, T.destaque, 1); cairo_arc(cr, bx, cy, 20, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3); cairo_move_to(cr, bx - 7, cy); cairo_line_to(cr, bx + 7, cy);
        if (k) { cairo_move_to(cr, bx, cy - 7); cairo_line_to(cr, bx, cy + 7); } cairo_stroke(cr);
        zona(bx - 30, cy - 28, 60, 56, k ? zp : zm);
    }
    est_cor(cr, "#ffffff", 1); est_texto(cr, v, x + 85, y + 27, 16, 1, 1, 0);
}
static void desenha_config(void) {
    double w = cols * CEL - 20, h = lins * CEL - 20, x = fx + 10, y = fy + 10; if (w > 420) { x += (w - 420) / 2; w = 420; }
    est_cor(cr, "#0b1219", 1); est_ret(cr, x, y, w, h, 14); cairo_fill(cr);
    char b[32]; double lx = x + 20, rx = x + w - 20;
    est_cor(cr, "#ffffff", 1); est_texto(cr, _("Ajustes do direcional"), lx, y + 36, 18, 1, 0, 0);
    est_cor(cr, "#b8c6d4", 1); est_texto(cr, _("Lado"), lx, y + 86, 14, 1, 0, 0);
    opc(rx - 214, y + 60, 104, _("Esquerda"), cfg_lado == 1, 40); opc(rx - 104, y + 60, 104, _("Direita"), cfg_lado == 0, 41);
    est_cor(cr, "#b8c6d4", 1); est_texto(cr, _("Tamanho"), lx, y + 146, 14, 1, 0, 0);
    snprintf(b, sizeof b, "%d px", cfg_tam); maismenos(rx - 170, y + 120, b, 42, 43);
    est_cor(cr, "#b8c6d4", 1); est_texto(cr, _("Espaçamento"), lx, y + 206, 14, 1, 0, 0);
    snprintf(b, sizeof b, "%d px", cfg_esp); maismenos(rx - 170, y + 180, b, 44, 45);
    est_pilula(cr, x + (w - 160) / 2, y + h - 60, 160, 44, _("Pronto"), T.ok, 0, 14); zona(x + (w - 160) / 2 - 4, y + h - 66, 168, 56, 46);
}
static void desenha_campo(void) {
    est_cor(cr, "#0e151d", 1); cairo_rectangle(cr, fx, fy, cols * CEL, lins * CEL); cairo_fill(cr);
    for (int k = 0; k < tam; k++) { int i = (ini + k) % MAXC; cel(cx[i], cy[i], k == tam - 1 ? "#8be08f" : "#4caf50", 1.5); }
    desenha_comida();
    if (config_aberta) desenha_config(); else mensagem();
}
static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Cobrinha"), "cobrinha");   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    { int oc = cols, ol = lins; geometria(); if (oc != cols || ol != lins) reinicia(); }   /* mudou o campo: recomeça */
    est_fundo(cr, W, H);
    est_cor(cr, T.texto2, 0.5); est_ret(cr, fx - 3, fy - 3, cols * CEL + 6, lins * CEL + 6, 6); cairo_fill(cr);
    if (!config_aberta) zona(fx, fy, cols * CEL, lins * CEL, 30);   /* campo: deslizar vira; tocar parado começa */
    placar(); desenha_pad(); desenha_botao_acao(); desenha_campo();   /* campo por último: as zonas do cartão de ajustes valem mais */   /* campo: deslizar vira; tocar com o jogo parado começa */
    cairo_pop_group_to_source(cr); cairo_paint(cr); descarrega();
}

/* ---------- jogo ---------- */
static void vira(int nd) {
    int ult = nfila ? fila[nfila - 1] : dir;
    if (nd == ult || (nd + 2) % 4 == ult) return;   /* nem igual, nem meia-volta */
    if (nfila < 2) fila[nfila++] = nd;
}
static void comeca_ou_alterna(void) {
    if (estado == 3) { reinicia(); desenha(); }
    if (estado == 0 || estado == 2) { estado = 1; prox_passo = agora() + intervalo(); desenha(); }
    else if (estado == 1) { estado = 2; desenha_campo(); desenha_botao_acao(); descarrega(); }
}
static void passo(void) {
    if (nfila) { dir = fila[0]; fila[0] = fila[1]; nfila--; }
    int h = (ini + tam - 1) % MAXC, nx = cx[h] + DX[dir], ny = cy[h] + DY[dir];
    int come = nx == comx && ny == comy;
    if (nx < 0 || ny < 0 || nx >= cols || ny >= lins || ocupado(nx, ny, !cresce && !come)) {
        estado = 3; if (pontos > recorde) { recorde = pontos; grava_recorde(); }
        mensagem(); placar(); desenha_botao_acao(); descarrega(); return;
    }
    cel(cx[h], cy[h], "#4caf50", 1.5);   /* a cabeça antiga vira corpo */
    if (come) { pontos += 1; cresce += 2; }
    if (cresce > 0) cresce--;
    else { cel(cx[ini], cy[ini], NULL, 0); ini = (ini + 1) % MAXC; tam--; }   /* o rabo anda */
    int nh = (ini + tam) % MAXC; cx[nh] = nx; cy[nh] = ny; tam++;
    cel(nx, ny, "#8be08f", 1.5);
    if (come) { nova_comida(); desenha_comida(); placar(); }
    descarrega();
}

int main(void) {
    const char *png = getenv("COBRINHA_PNG");   /* prévia no PC: COBRINHA_PNG=saida.png [COBRINHA_ESTADO=0..3] */
    if (png) {
        tema_carrega(); idioma_inicia("cobrinha"); W = 800; H = 440; sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        srand(7); if (getenv("COBRINHA_LADO")) cfg_lado = 1; geometria(); reinicia();
        if (getenv("COBRINHA_CONFIG")) config_aberta = 1;
        const char *es = getenv("COBRINHA_ESTADO"); estado = es ? atoi(es) : 0;
        if (estado) { for (int k = 0; k < 9; k++) { int h = (ini + tam - 1) % MAXC; int nh = (ini + tam) % MAXC; cx[nh] = cx[h] + (k < 5 ? 1 : 0); cy[nh] = cy[h] + (k < 5 ? 0 : 1); tam++; } pontos = 12; recorde = 31; }
        desenha(); cairo_surface_write_to_png(sup, png); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    if (est_ja_aberto(d, "cobrinha")) return 0;
    idioma_inicia("cobrinha");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Cobrinha"), "cobrinha");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    srand(time(NULL) ^ getpid()); le_recorde(); le_cfg();
    geometria(); reinicia();
    int px = 0, py = 0, deslizando = 0, alvo = -1;
    for (;;) {
        double t = agora();
        if (estado == 1 && t >= prox_passo) { passo(); prox_passo += intervalo(); if (prox_passo < t) prox_passo = t + intervalo(); }
        if (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            double espera = estado == 1 ? prox_passo - agora() : 1.0; if (espera < 0) espera = 0;
            struct timeval tv = {(long)espera, (long)((espera - (long)espera) * 1e6)};
            select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv);
            continue;
        }
        XEvent e; XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H);
            desenha();   /* desenha() recalcula a geometria (e recomeça se o campo mudou) */
        } else if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XK_Escape) break;
            else if (k == XK_Up) vira(0); else if (k == XK_Right) vira(1); else if (k == XK_Down) vira(2); else if (k == XK_Left) vira(3);
            else if (k == XK_p || k == XK_space || k == XK_Return) comeca_ou_alterna();
            if (estado == 0 && (k == XK_Up || k == XK_Right || k == XK_Down || k == XK_Left)) comeca_ou_alterna();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            alvo = zona_em(e.xbutton.x, e.xbutton.y); px = e.xbutton.x; py = e.xbutton.y; deslizando = 0;
            if (!config_aberta && alvo >= 10 && alvo <= 13) { vira(alvo - 10); if (estado == 0) comeca_ou_alterna(); }   /* vira já no toque */
        } else if (e.type == MotionNotify && alvo == 30 && !config_aberta) {
            int dx = e.xmotion.x - px, dy = e.xmotion.y - py;
            if (abs(dx) > 28 || abs(dy) > 28) {   /* deslize no campo: direção dominante */
                vira(abs(dx) > abs(dy) ? (dx > 0 ? 1 : 3) : (dy > 0 ? 2 : 0));
                px = e.xmotion.x; py = e.xmotion.y; deslizando = 1;
                if (estado == 0) comeca_ou_alterna();
            }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z != alvo) { alvo = -1; continue; }
            if (z == 21) { if (estado == 1) estado = 2; config_aberta = 1; desenha(); }
            else if (z >= 40 && z <= 45) {
                if (z == 40 || z == 41) cfg_lado = z == 40;
                else if (z == 42 && cfg_tam > 56) cfg_tam -= 4; else if (z == 43 && cfg_tam < 100) cfg_tam += 4;
                else if (z == 44 && cfg_esp > 0) cfg_esp -= 2; else if (z == 45 && cfg_esp < 30) cfg_esp += 2;
                grava_cfg(); desenha();
            }
            else if (z == 46) { config_aberta = 0; desenha(); }
            else if (config_aberta) ;
            else if (z == 20) comeca_ou_alterna();
            else if (z == 30 && alvo == 30 && !deslizando && estado != 1) comeca_ou_alterna();
            alvo = -1;
        }
    }
    return 0;
}
