/*
 * tocador 1.0: tocador de música touch da Estação A13 (cairo). O som é do mpg123 em modo remoto
 * (mpg123 -R): o app manda LOAD/PAUSE/JUMP/STOP pelo stdin dele e lê o progresso (@F) e o fim (@P 0).
 *   tocador [ARQUIVO.mp3 | PASTA]     (padrão: /root/Musica)
 * Tela: lista de faixas da pasta; embaixo a faixa atual, barra de progresso (tocar = pular para ali)
 * e botões grandes ⏮ ⏯ ⏭ − +. Ao terminar uma faixa, toca a próxima.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/select.h>
#include <sys/stat.h>
#include "estacao.h"
#include "idioma.h"

#define MAXF 512
#define PAINEL 150     /* área de baixo: faixa atual + progresso + botões */
#define LINHA 46
static char pasta[PATH_MAX] = "/root/Musica", fx[MAXF][256]; static int nf, atual = -1, tocando, pausado;
static double seg, seg_total; static int volume = 80;
static long taxa = 44100;     /* amostras/s da faixa (linha @S do mpg123) para converter @SAMPLE em segundos */
static FILE *mp_in; static int mp_out = -1; static pid_t mp_pid; static char buf[4096]; static int nbuf;
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int rolagem, rol_max; static char msg[160];
/* F6 (24/12): o painel e as linhas crescem com o texto acima de 100% (abaixo ficam: o alvo não encolhe) */
static double fk(void) { return EST_FONTE > 1 ? EST_FONTE : 1; }
static int linha_h(void) { return (int)(LINHA * fk() + 0.5); }
static int painel_h(void) { return (int)(PAINEL + 50 * (fk() - 1) + 0.5); }

static int e_musica(const char *n) {
    const char *p = strrchr(n, '.'); if (!p) return 0;
    char e[8]; snprintf(e, sizeof e, "%s", p + 1); for (char *c = e; *c; c++) *c = tolower((unsigned char)*c);
    return !strcmp(e, "mp3") || !strcmp(e, "mp2") || !strcmp(e, "mpga");
}
static int cmp(const void *a, const void *b) { return strcasecmp(a, b); }
static void le_pasta(void) {
    nf = 0; DIR *dp = opendir(pasta); struct dirent *e;
    if (dp) { while ((e = readdir(dp)) && nf < MAXF) if (e->d_name[0] != '.' && e_musica(e->d_name)) snprintf(fx[nf++], 256, "%s", e->d_name); closedir(dp); }
    qsort(fx, nf, sizeof fx[0], cmp);
}
/* inicia o mpg123 em modo remoto, com pipes nos dois sentidos */
static int inicia_mpg123(void) {
    int pin[2], pout[2]; if (pipe(pin) || pipe(pout)) return -1;
    mp_pid = fork();
    if (mp_pid == 0) {
        dup2(pin[0], 0); dup2(pout[1], 1); dup2(pout[1], 2); close(pin[1]); close(pout[0]);
        execlp("mpg123", "mpg123", "-R", "--remote-err", (char *)NULL); _exit(127);
    }
    if (mp_pid < 0) return -1;
    close(pin[0]); close(pout[1]);
    mp_in = fdopen(pin[1], "w"); mp_out = pout[0]; fcntl(mp_out, F_SETFL, O_NONBLOCK);
    return 0;
}
static void cmd(const char *fmt, const char *arg) {
    if (!mp_in) return;
    if (arg) fprintf(mp_in, fmt, arg); else fputs(fmt, mp_in);
    fputc('\n', mp_in); fflush(mp_in);
}
static void toca(int i) {
    if (i < 0 || i >= nf) return;
    char p[PATH_MAX + 260]; snprintf(p, sizeof p, "%s/%s", pasta, fx[i]);
    atual = i; seg = seg_total = 0; tocando = 1; pausado = 0;
    cmd("LOAD %s", p);
    /* SILENCE: o mpg123 para de mandar "@F" a cada quadro (~38/s); era isso que travava o app
       (redesenho contínuo). A posição é pedida com SAMPLE 2x por segundo. */
    cmd("SILENCE", NULL);
    char v[16]; snprintf(v, sizeof v, "%d", volume); cmd("VOLUME %s", v);
}
/* lê o que o mpg123 contou: "@F quadro restam seg seg_restantes", "@P 0" = acabou */
static int le_mpg123(void) {
    int mudou = 0, n;
    while ((n = read(mp_out, buf + nbuf, sizeof buf - 1 - nbuf)) > 0) nbuf += n;
    buf[nbuf] = 0; char *ini = buf, *nl;
    while ((nl = strchr(ini, '\n'))) {
        *nl = 0;
        if (!strncmp(ini, "@F ", 3)) { int a, b; double s1, s2; if (sscanf(ini + 3, "%d %d %lf %lf", &a, &b, &s1, &s2) == 4) { if ((int)s1 != (int)seg) mudou = 1; seg = s1; seg_total = s1 + s2; } }
        else if (!strncmp(ini, "@S ", 3)) {   /* @S versão camada taxa modo ... */
            char v1[16]; int camada; long t; if (sscanf(ini + 3, "%15s %d %ld", v1, &camada, &t) == 3 && t > 0) taxa = t; }
        else if (!strncmp(ini, "@SAMPLE ", 8)) {
            long cur, tot; if (sscanf(ini + 8, "%ld %ld", &cur, &tot) == 2 && taxa > 0) {
                double s = (double)cur / taxa, st = (double)tot / taxa;
                if ((int)s != (int)seg || (int)st != (int)seg_total) mudou = 1;   /* só redesenha quando o segundo muda */
                seg = s; seg_total = st; } }
        else if (!strncmp(ini, "@P 0", 4) && tocando) { tocando = 0; mudou = 1; if (atual + 1 < nf) toca(atual + 1); }
        else if (!strncmp(ini, "@E ", 3)) { snprintf(msg, sizeof msg, _("Erro: %s"), ini + 3); mudou = 1; }
        ini = nl + 1;
    }
    nbuf = strlen(ini); memmove(buf, ini, nbuf + 1);
    return mudou;
}
static void limites(void) {
    rol_max = nf * linha_h() + 10 - (H - painel_h()); if (rol_max < 0) rol_max = 0;
    if (rolagem > rol_max) rolagem = rol_max;
    if (rolagem < 0) rolagem = 0;
}
static void tempo(double s, char *o, size_t n) { int t = (int)s; snprintf(o, n, "%d:%02d", t / 60, t % 60); }
static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Tocador"), "tocador");   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    est_fundo(cr, W, H);
    double k = fk(); int LH = linha_h(), PH = painel_h();
    cairo_save(cr); cairo_rectangle(cr, 0, 0, W, H - PH); cairo_clip(cr);
    for (int i = 0; i < nf; i++) {
        double y = 6 + i * LH - rolagem; if (y > H - PH || y + LH < 0) continue;
        est_cartao(cr, 10, y, W - 20, LH - 6, i == atual);
        est_cor(cr, i == atual ? T.destaque : T.texto, 1); est_rotulo(cr, fx[i], 24, y + 26 * k, W - 60, 14, i == atual, 0);
        zona(10, y, W - 20, LH - 6, 100 + i);
    }
    if (!nf) {   /* parágrafo centrado: quebra em vez de encolher */
        const char *v = _("Nenhum MP3 nesta pasta (coloque músicas em /root/Musica).");
        est_cor(cr, T.texto2, 1);
        if (est_mede(cr, v, 14, 0) <= W - 30) est_rotulo(cr, v, W / 2.0, (H - PH) / 2.0, W - 30, 14, 0, 1);
        else est_texto_caixa(cr, v, 15, (H - PH) / 2.0 - est_entrelinha(14), W - 30, 14, 0, 3, 1);
    }
    cairo_restore(cr);
    /* painel de controle */
    double py = H - PH;
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, py, W, PH); cairo_fill(cr);
    est_cor(cr, T.barra_txt, 1);
    est_rotulo(cr, msg[0] ? msg : atual >= 0 ? fx[atual] : _("Escolha uma música"), 16, py + 24 * k, W - 32, 14, 1, 0);
    /* progresso */
    double bx = 70, bw = W - 140, by = py + 38 * k;
    est_cor(cr, "#ffffff", 0.25); est_ret(cr, bx, by, bw, 10, 5); cairo_fill(cr);
    if (seg_total > 0) { est_cor(cr, T.ok, 1); est_ret(cr, bx, by, bw * seg / seg_total, 10, 5); cairo_fill(cr); }
    char t1[16], t2[16]; tempo(seg, t1, sizeof t1); tempo(seg_total, t2, sizeof t2);
    est_cor(cr, T.barra_txt, 1); est_rotulo(cr, t1, bx - 10, by + 10, bx - 14, 12, 0, 2); est_rotulo(cr, t2, bx + bw + 10, by + 10, W - bx - bw - 14, 12, 0, 0);
    zona(bx, by - 14, bw, 38, 50);
    /* botões */
    double bwid = (W - 20.0 - 4 * 10) / 5, bh = 64, byy = py + PH - bh - 12;
    for (int k = 0; k < 5; k++) {
        double x = 10 + k * (bwid + 10), cx = x + bwid / 2, cy = byy + bh / 2 - (k >= 3 ? 6 : 0);
        char vol[16];
        /* ícones desenhados (a fonte DejaVu não tem ⏮⏯⏭: saíam quadrados) */
        est_botao(cr, x, byy, bwid, bh, k == 3 ? "−" : k == 4 ? "+" : "", k == 1 ? T.ok : k >= 3 ? "#5b7894" : T.destaque, 26 / fk());   /* F6: − e + são ícones: não crescem com o texto */
        est_cor(cr, "#ffffff", 1);
        if (k == 0 || k == 2) {   /* ⏮ / ⏭: barra + dois triângulos */
            double s = k == 0 ? -1 : 1;
            cairo_move_to(cr, cx - s * 2, cy - 12); cairo_line_to(cr, cx - s * 2, cy + 12); cairo_line_to(cr, cx + s * 12, cy); cairo_close_path(cr); cairo_fill(cr);
            cairo_move_to(cr, cx - s * 16, cy - 12); cairo_line_to(cr, cx - s * 16, cy + 12); cairo_line_to(cr, cx - s * 4, cy); cairo_close_path(cr); cairo_fill(cr);
            cairo_rectangle(cr, k == 0 ? cx - 20 : cx + 14, cy - 12, 5, 24); cairo_fill(cr);
        } else if (k == 1) {
            if (tocando && !pausado) { cairo_rectangle(cr, cx - 11, cy - 13, 8, 26); cairo_rectangle(cr, cx + 3, cy - 13, 8, 26); cairo_fill(cr); }   /* ⏸ */
            else { cairo_move_to(cr, cx - 9, cy - 14); cairo_line_to(cr, cx - 9, cy + 14); cairo_line_to(cr, cx + 14, cy); cairo_close_path(cr); cairo_fill(cr); }   /* ▶ */
        }
        if (k == 3) { snprintf(vol, sizeof vol, "vol %d%%", volume); est_cor(cr, "#ffffff", 0.85); est_rotulo(cr, vol, cx, byy + bh - 6 + 5 * (fk() - 1), bwid - 8, 11, 0, 1); }
        zona(x, byy, bwid, bh, 10 + k);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static void toque(int z, int x) {
    if (z >= 100) { toca(z - 100); return; }
    switch (z) {
    case 10: toca(atual > 0 ? atual - 1 : 0); break;
    case 11: if (atual < 0) toca(0); else { cmd("PAUSE", NULL); pausado = !pausado; } break;
    case 12: if (atual + 1 < nf) toca(atual + 1); break;
    case 13: volume -= 10; if (volume < 0) volume = 0; { char v[16]; snprintf(v, sizeof v, "%d", volume); cmd("VOLUME %s", v); } break;
    case 14: volume += 10; if (volume > 100) volume = 100; { char v[16]; snprintf(v, sizeof v, "%d", volume); cmd("VOLUME %s", v); } break;
    case 50: if (seg_total > 0) {   /* pular para o ponto tocado da barra */
        double bx = 70, bw = W - 140, f = (x - bx) / bw; if (f < 0) f = 0; if (f > 1) f = 1;
        char j[32]; snprintf(j, sizeof j, "%ds", (int)(f * seg_total)); cmd("JUMP %s", j); } break;
    }
}
int main(int argc, char **argv) {
    char inicial[256] = "";
    if (argc > 1) {
        struct stat st;
        if (stat(argv[1], &st) == 0 && S_ISDIR(st.st_mode)) snprintf(pasta, sizeof pasta, "%s", argv[1]);
        else { snprintf(pasta, sizeof pasta, "%s", argv[1]); char *b = strrchr(pasta, '/');
               if (b) { snprintf(inicial, sizeof inicial, "%s", b + 1); if (b == pasta) b[1] = 0; else *b = 0; } }
    }
    EST_TEXTO_RESPONSIVO = 1;   /* F6: est_texto com limite abrevia em vez de encolher até 8 px */
    if (getenv("TOCADOR_PNG")) {   /* F6 (24/12): prévia sem X. TOCADOR_DIR (pasta), TOCADOR_TELA=1 (tocando a 1ª), _W/_H */
        tema_carrega(); idioma_inicia("tocador");
        if (getenv("TOCADOR_W")) W = atoi(getenv("TOCADOR_W"));
        if (getenv("TOCADOR_H")) H = atoi(getenv("TOCADOR_H"));
        if (getenv("TOCADOR_DIR")) snprintf(pasta, sizeof pasta, "%s", getenv("TOCADOR_DIR"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        le_pasta(); limites();
        if (getenv("TOCADOR_TELA") && atoi(getenv("TOCADOR_TELA")) == 1 && nf) { atual = 0; tocando = 1; seg = 83; seg_total = 241; }
        desenha(); cairo_surface_write_to_png(sup, getenv("TOCADOR_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();   /* antes de qualquer desenho (lição de 08/12) */
    if (est_unico(d, "tocador", argc > 1)) return 0;   /* instância única (28/11): com arquivo, troca pelo novo */
    idioma_inicia("tocador");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Tocador"), "tocador");   /* maximizado abaixo da barra de status */
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    le_pasta(); limites();
    if (inicia_mpg123()) snprintf(msg, sizeof msg, "%s", _("mpg123 não encontrado"));
    if (inicial[0]) for (int i = 0; i < nf; i++) if (!strcmp(fx[i], inicial)) { toca(i); break; }
    int px = 0, py = 0, rol0 = 0, arrastou = 0, apertado = 0, alvo = -1; XEvent e;
    for (;;) {
        while (!XPending(d)) {   /* espera X ou o mpg123 */
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
            if (mp_out >= 0) { FD_SET(mp_out, &fs); if (mp_out > mx) mx = mp_out; }
            struct timeval tv = {0, 500000};
            int r = select(mx + 1, &fs, NULL, NULL, &tv);
            if (r > 0 && mp_out >= 0 && FD_ISSET(mp_out, &fs) && le_mpg123()) desenha();
            if (r == 0 && tocando && !pausado) cmd("SAMPLE", NULL);   /* posição 2x por segundo */
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); limites(); desenha();
        } else if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XK_Escape) break; else if (k == XK_space) toque(11, 0); else if (k == XK_Right) toque(12, 0); else if (k == XK_Left) toque(10, 0);
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            px = e.xbutton.x; py = e.xbutton.y; rol0 = rolagem; arrastou = 0; apertado = 1; alvo = zona_em(px, py);
            est_realca(cr, sup, px, py); XFlush(d);
        } else if (e.type == MotionNotify && apertado) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (abs(dy) > 12 && py < H - painel_h()) arrastou = 1;
            if (arrastou) { rolagem = rol0 - dy; limites(); desenha(); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && apertado) {
            apertado = 0;
            if (!arrastou) { int z = zona_em(e.xbutton.x, e.xbutton.y); if (z >= 0 && z == alvo) toque(z, e.xbutton.x); }
            desenha();
        }
    }
    cmd("QUIT", NULL); if (mp_pid > 0) kill(mp_pid, SIGTERM);
    return 0;
}
