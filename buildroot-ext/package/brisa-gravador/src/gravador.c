/*
 * gravador — Brisa Gravador de voz (C6 do docs/28, 21/12/2026, alpha 0.1): lembretes falados e reuniões.
 *   - botão grande Gravar/Parar, tempo e medidor de nível; grava do microfone do tablet (ALSA, codec sun4i: Mic1 com
 *     o ganho "Mic1 Boost") em OGG Vorbis mono 16 kHz (~20 kbit/s: 1 h ≈ 9 MB; libvorbis já usada por outros apps);
 *   - lista das gravações (mais nova no alto) com duração; tocar → Ouvir/Pausar com barra de progresso, Renomear e
 *     Apagar (com confirmação). Arquivos em /root/Gravacoes (vão para o NAS pelo backup).
 *   - gravar e tocar rodam num processo filho (fork, sem exec): a tela não trava; o filho manda o nível/posição por um
 *     pipe (só enquanto grava/toca). Parado: nenhum temporizador.
 *   - a gravação continua com a tela apagada (reunião longa sem gastar bateria com a tela): o standby só baixa a CPU
 *     para 432 MHz e o Vorbis 16 kHz mono cabe folgado.
 *   - 0.2 (22/12): ganho do microfone ajustável no app (−/+, níveis 1–7 = Mic1 Boost do codec + ganho digital com
 *     limite), lembrado em <pasta>/.ganho; muda na hora, até gravando; medidor de nível em dB (−60 a 0 dBFS).
 * Teste: GRAVADOR_DIR=<pasta> (no lugar de /root/Gravacoes), GRAVADOR_ESTADO=<arquivo> (estado + zonas),
 *        GRAVADOR_DEV=<dispositivo ALSA> (padrão "default"), GRAVADOR_ENTRADA=<arquivo .raw S16 16 kHz mono> (grava
 *        dele em vez do microfone; no PC sem placa de som), GRAVADOR_SAIDA=null (toca sem placa de som).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <alsa/asoundlib.h>
#include <vorbis/vorbisenc.h>
#include <vorbis/vorbisfile.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

#define TAXA 16000
static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char DIRG[400];
static volatile sig_atomic_t sair;

enum { Z_GRAVAR = 1, Z_TOCAR, Z_RENOMEAR, Z_APAGAR, Z_BARRA, Z_D_SIM = 30, Z_D_NAO, Z_R_SALVAR, Z_R_CANCELA, Z_R_CAMPO,
       Z_G_MENOS = 40, Z_G_MAIS, Z_LISTA = 90, Z_ITEM = 100 };
/* ganho (22/12): o codec do A13 só tem o "Mic1 Boost" (0 = 0 dB; 1–3 = 35/38/41 dB) e nenhum controle do ADC; acima
   disso o ganho é digital (multiplica as amostras, com limite para não estourar). Medido no tablet: docs/03 (22/12). */
static const struct { int boost, mult; } GANHO[] = {{1, 1}, {2, 1}, {3, 1}, {3, 2}, {3, 3}, {3, 4}, {3, 6}};
#define NGANHO (int)(sizeof GANHO / sizeof GANHO[0])
#define GANHO_PADRAO 4
static int ganho = GANHO_PADRAO;   /* 1..NGANHO */
static volatile sig_atomic_t mult_filho = 1;
typedef struct { char arq[400]; char nome[256]; double dur; time_t mt; long tam; } Grav;
static Grav *gv; static int ng, cap;
static int sel = -1;                       /* gravação escolhida */
static pid_t filho; static int fpipe = -1; /* processo que grava ou toca */
enum { O_PARADO, O_GRAVANDO, O_TOCANDO, O_PAUSADO };
static int op = O_PARADO;
static double t_ini, t_grav, pos_toca, nivel; static int tocando = -1;
static char gravando_arq[400];
static int dlg_apagar, renomeando; static char nome_novo[200]; static int teclado_vis;
static double rol;
static char aviso[200];

static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void teclado(int sim) {
    if (sim == teclado_vis) return;
    teclado_vis = sim;
    if (d) { if (sim) est_foca(d, win); est_executa(sim ? "teclado mostrar" : "teclado esconder"); }
}

/* ---------------------------------------------------------------- lista */
static double duracao(const char *arq) {
    OggVorbis_File vf; FILE *f = fopen(arq, "rb"); if (!f) return 0;
    if (ov_open_callbacks(f, &vf, NULL, 0, OV_CALLBACKS_DEFAULT) < 0) { fclose(f); return 0; }
    double t = ov_time_total(&vf, -1); ov_clear(&vf); return t > 0 ? t : 0;
}
static int cmp_g(const void *a, const void *b) { const Grav *x = a, *y = b; return x->mt < y->mt ? 1 : x->mt > y->mt ? -1 : strcmp(x->nome, y->nome); }
static void carrega(void) {
    char sel_arq[400] = ""; if (sel >= 0 && sel < ng) snprintf(sel_arq, sizeof sel_arq, "%s", gv[sel].arq);
    ng = 0; tu_mkdir_p(DIRG);
    DIR *dd = opendir(DIRG); struct dirent *e;
    while (dd && (e = readdir(dd))) {
        size_t l = strlen(e->d_name);
        if (e->d_name[0] == '.' || l < 5 || strcasecmp(e->d_name + l - 4, ".ogg")) continue;
        if (ng == cap) { cap = cap ? cap * 2 : 32; gv = realloc(gv, sizeof *gv * cap); }
        Grav *g = &gv[ng]; snprintf(g->arq, sizeof g->arq, "%s/%s", DIRG, e->d_name);
        struct stat st; if (stat(g->arq, &st)) continue;
        g->mt = st.st_mtime; g->tam = (long)st.st_size;
        snprintf(g->nome, sizeof g->nome, "%.*s", (int)(l - 4), e->d_name);
        g->dur = duracao(g->arq);
        ng++;
    }
    if (dd) closedir(dd);
    qsort(gv, ng, sizeof *gv, cmp_g);
    sel = -1; for (int i = 0; i < ng; i++) if (!strcmp(gv[i].arq, sel_arq)) sel = i;
}

/* ---------------------------------------------------------------- filho: gravar */
static volatile sig_atomic_t filho_para, filho_reganho;
static void filho_term(int s) { (void)s; filho_para = 1; }
static void filho_usr1(int s) { (void)s; filho_reganho = 1; }
static void ganho_arq(char *o, size_t n) { snprintf(o, n, "%s/.ganho", DIRG); }
static int ganho_le(void) {
    const char *e = getenv("GRAVADOR_GANHO"); if (e && *e) { int g = atoi(e); return g < 1 ? 1 : g > NGANHO ? NGANHO : g; }
    char a[420]; ganho_arq(a, sizeof a); FILE *f = fopen(a, "r"); int g = GANHO_PADRAO;
    if (f) { if (fscanf(f, "%d", &g) != 1) g = GANHO_PADRAO; fclose(f); }
    return g < 1 ? 1 : g > NGANHO ? NGANHO : g;
}
static void grava_filho(const char *arq, int fdo) {
    signal(SIGTERM, filho_term); signal(SIGINT, SIG_IGN); signal(SIGPIPE, SIG_IGN); signal(SIGUSR1, filho_usr1);
    /* captura pelo arecord (21/12): no tablet o snd_pcm_readi direto dava EIO no sun4i-codec e o arecord, com o
       mesmo "default", grava; o arecord só existe enquanto grava. Teste: GRAVADOR_ENTRADA = arquivo .raw no lugar. */
    FILE *ent = NULL; pid_t arec = 0; const char *e = getenv("GRAVADOR_ENTRADA"); int de_arquivo = e && *e;
    if (de_arquivo) ent = fopen(e, "rb");
    else {
        int p[2]; if (pipe(p)) _exit(3);
        arec = fork();
        if (arec == 0) {
            dup2(p[1], 1); close(p[0]); close(p[1]); close(fdo);
            int nul = open("/dev/null", O_WRONLY); if (nul >= 0) { dup2(nul, 2); close(nul); }
            signal(SIGTERM, SIG_DFL);
            const char *dev = getenv("GRAVADOR_DEV");
            execlp("arecord", "arecord", "-q", "-t", "raw", "-f", "S16_LE", "-r", "16000", "-c", "1", "-D", dev && *dev ? dev : "default", (char *)NULL);
            _exit(127);
        }
        close(p[1]); if (arec < 0) _exit(3);
        ent = fdopen(p[0], "rb");
    }
    if (!ent) _exit(3);
    struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0); long lidos = 0;
    char parcial[420]; snprintf(parcial, sizeof parcial, "%s.parcial", arq);
    FILE *out = fopen(parcial, "wb"); if (!out) _exit(4);
    vorbis_info vi; vorbis_comment vc; vorbis_dsp_state vd; vorbis_block vb; ogg_stream_state os; ogg_page og; ogg_packet op_, h1, h2, h3;
    vorbis_info_init(&vi);
    if (vorbis_encode_init_vbr(&vi, 1, TAXA, 0.1f)) _exit(5);
    vorbis_comment_init(&vc); vorbis_comment_add_tag(&vc, "ENCODER", "Brisa Gravador 0.2");
    vorbis_analysis_init(&vd, &vi); vorbis_block_init(&vd, &vb);
    srand((unsigned)time(NULL) ^ (unsigned)getpid()); ogg_stream_init(&os, rand());
    vorbis_analysis_headerout(&vd, &vc, &h1, &h2, &h3);
    ogg_stream_packetin(&os, &h1); ogg_stream_packetin(&os, &h2); ogg_stream_packetin(&os, &h3);
    while (ogg_stream_flush(&os, &og)) { fwrite(og.header, 1, og.header_len, out); fwrite(og.body, 1, og.body_len, out); }
    short buf[1600]; int fim = 0;   /* 100 ms */
    while (!fim) {
        int n;
        if (filho_para) n = 0;
        else if (de_arquivo) {   /* arquivo do teste: no ritmo do relógio (o A13 codifica devagar; usleep fixo atrasava) */
            n = (int)fread(buf, 2, 1600, ent); if (n <= 0) { rewind(ent); n = (int)fread(buf, 2, 1600, ent); }
            lidos += n > 0 ? n : 0;
            struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
            long falta = (long)(lidos * 1000000LL / TAXA) - ((t.tv_sec - t0.tv_sec) * 1000000L + (t.tv_nsec - t0.tv_nsec) / 1000);
            if (falta > 0) usleep((useconds_t)falta);
        } else {
            n = (int)fread(buf, 2, 1600, ent);   /* o arecord dita o ritmo; SIGTERM interrompe a leitura */
            if (n <= 0) { if (!filho_para && ferror(ent) && errno == EINTR) { clearerr(ent); continue; } n = 0; }
        }
        if (n <= 0) { vorbis_analysis_wrote(&vd, 0); fim = 1; }
        else {
            if (filho_reganho) { filho_reganho = 0; mult_filho = GANHO[ganho_le() - 1].mult; }
            float **b = vorbis_analysis_buffer(&vd, n); int pico = 0, mu = mult_filho;
            for (int i = 0; i < n; i++) {
                int v = buf[i] * mu; if (v > 32767) v = 32767; else if (v < -32768) v = -32768;   /* limite: não dá a volta */
                b[0][i] = v / 32768.f; int a = v < 0 ? -v : v; if (a > pico) pico = a;
            }
            vorbis_analysis_wrote(&vd, n);
            /* medidor em dB: 0 = −60 dBFS ou menos, 100 = 0 dBFS (a voz normal fica no meio, o silêncio perto de 0) */
            double db = pico > 0 ? 20 * log10(pico / 32768.0) : -99; int pc = (int)((db + 60) * 100 / 60);
            unsigned char nv = (unsigned char)(pc < 0 ? 0 : pc > 100 ? 100 : pc); if (write(fdo, &nv, 1) < 0) {}
        }
        while (vorbis_analysis_blockout(&vd, &vb) == 1) {
            vorbis_analysis(&vb, NULL); vorbis_bitrate_addblock(&vb);
            while (vorbis_bitrate_flushpacket(&vd, &op_)) {
                ogg_stream_packetin(&os, &op_);
                while (ogg_stream_pageout(&os, &og)) { fwrite(og.header, 1, og.header_len, out); fwrite(og.body, 1, og.body_len, out); }
            }
        }
    }
    while (ogg_stream_flush(&os, &og)) { fwrite(og.header, 1, og.header_len, out); fwrite(og.body, 1, og.body_len, out); }
    ogg_stream_clear(&os); vorbis_block_clear(&vb); vorbis_dsp_clear(&vd); vorbis_comment_clear(&vc); vorbis_info_clear(&vi);
    fflush(out); fsync(fileno(out)); fclose(out);
    if (arec > 0) { kill(arec, SIGTERM); waitpid(arec, NULL, 0); }
    fclose(ent);
    rename(parcial, arq);
    _exit(0);
}
/* ---------------------------------------------------------------- filho: tocar */
static void toca_filho(const char *arq, int fdo) {
    signal(SIGTERM, SIG_DFL); signal(SIGPIPE, SIG_IGN);
    FILE *f = fopen(arq, "rb"); OggVorbis_File vf;
    if (!f || ov_open_callbacks(f, &vf, NULL, 0, OV_CALLBACKS_DEFAULT) < 0) _exit(3);
    vorbis_info *vi = ov_info(&vf, -1);
    snd_pcm_t *pcm = NULL; const char *sd = getenv("GRAVADOR_SAIDA"); int nulo = sd && !strcmp(sd, "null");
    if (!nulo) {
        const char *dev = getenv("GRAVADOR_DEV");
        if (snd_pcm_open(&pcm, dev && *dev ? dev : "default", SND_PCM_STREAM_PLAYBACK, 0) < 0 ||
            snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, vi->channels, vi->rate, 1, 200000) < 0) _exit(4);
    }
    char buf[8192]; int sec; double ult = -1;
    for (;;) {
        long n = ov_read(&vf, buf, sizeof buf, 0, 2, 1, &sec);
        if (n == 0) break;
        if (n < 0) continue;
        snd_pcm_sframes_t fr = n / (2 * vi->channels);
        if (pcm) { const char *p = buf; while (fr > 0) { snd_pcm_sframes_t w = snd_pcm_writei(pcm, p, fr); if (w < 0) { if (snd_pcm_recover(pcm, (int)w, 1) < 0) break; continue; } p += w * 2 * vi->channels; fr -= w; } }
        else usleep((useconds_t)(fr * 1000000LL / vi->rate));
        double t = ov_time_tell(&vf);
        if (t - ult >= 0.2) { ult = t; unsigned short ds = (unsigned short)(t * 10); if (write(fdo, &ds, 2) < 0) {} }
    }
    if (pcm) { snd_pcm_drain(pcm); snd_pcm_close(pcm); }
    ov_clear(&vf);
    _exit(0);
}
static void para_filho(void) {
    if (filho <= 0) return;
    if (op == O_PAUSADO) kill(filho, SIGCONT);
    kill(filho, SIGTERM);
    double fim = agora() + 5; int st;
    while (waitpid(filho, &st, WNOHANG) == 0 && agora() < fim) usleep(20000);
    if (waitpid(filho, &st, WNOHANG) == 0) { kill(filho, SIGKILL); waitpid(filho, &st, 0); }
    filho = 0; if (fpipe >= 0) { close(fpipe); fpipe = -1; }
}
static pid_t lanca_filho(int grava, const char *arq) {
    int p[2]; if (pipe(p)) return -1;
    pid_t f = fork();
    if (f == 0) {
        close(p[0]); if (d) close(ConnectionNumber(d));
        if (grava) grava_filho(arq, p[1]); else toca_filho(arq, p[1]);
        _exit(0);
    }
    close(p[1]);
    if (f < 0) { close(p[0]); return -1; }
    fpipe = p[0]; fcntl(fpipe, F_SETFL, O_NONBLOCK);
    return f;
}
static void nome_grav(char *o, size_t n) {
    time_t t = time(NULL); struct tm a; localtime_r(&t, &a); char b[64];
    strftime(b, sizeof b, "%Y-%m-%d %Hh%Mm%S", &a);
    snprintf(o, n, "%s/%s %s.ogg", DIRG, _("Gravação"), b);
}
static void mic_prepara(void) {   /* microfone do tablet (sun4i-codec): ganho do Mic1; nunca liga o retorno no alto-falante */
    mult_filho = GANHO[ganho - 1].mult;
    { const char *e = getenv("GRAVADOR_ENTRADA"); if (e && *e) return; }
    char c[200];   /* Mic1 Boost 0..3 (o codec do A13 não tem controle do ADC) */
    snprintf(c, sizeof c, "amixer -q sset 'Mic1 Boost' %d 2>/dev/null; amixer -q sset 'Mic1' off 2>/dev/null", GANHO[ganho - 1].boost);
    est_sistema(c);
}
static void muda_ganho(int delta) {
    int g = ganho + delta; if (g < 1 || g > NGANHO) return;
    ganho = g; char a[420]; ganho_arq(a, sizeof a); tu_mkdir_p(DIRG);
    FILE *f = fopen(a, "w"); if (f) { fprintf(f, "%d\n", ganho); fclose(f); }
    if (op == O_GRAVANDO) { mic_prepara(); if (filho > 0) kill(filho, SIGUSR1); }   /* vale na hora, gravando */
}
static void para_tudo(void);
static void comeca_gravar(void) {
    para_tudo(); tu_mkdir_p(DIRG); mic_prepara();
    nome_grav(gravando_arq, sizeof gravando_arq);
    filho = lanca_filho(1, gravando_arq);
    if (filho < 0) { filho = 0; snprintf(aviso, sizeof aviso, "%s", _("Não consegui gravar.")); return; }
    op = O_GRAVANDO; t_ini = agora(); t_grav = 0; nivel = 0; aviso[0] = 0;
}
static void para_gravar(void) {
    para_filho(); op = O_PARADO;
    {   /* o filho teve de ser morto (não fechou em 5 s): salva o que já foi gravado (OGG sem a última página toca) */
        char parcial[420]; snprintf(parcial, sizeof parcial, "%s.parcial", gravando_arq);
        if (!tu_existe(gravando_arq) && tu_existe(parcial)) rename(parcial, gravando_arq);
    }
    carrega();
    for (int i = 0; i < ng; i++) if (!strcmp(gv[i].arq, gravando_arq)) sel = i;
    if (sel < 0 || !tu_existe(gravando_arq)) snprintf(aviso, sizeof aviso, "%s", _("A gravação falhou (microfone?)."));
}
static void toca(int i) {
    para_tudo(); if (i < 0 || i >= ng) return;
    filho = lanca_filho(0, gv[i].arq);
    if (filho < 0) { filho = 0; return; }
    op = O_TOCANDO; tocando = i; pos_toca = 0;
}
static void para_tudo(void) {
    if (op == O_GRAVANDO) { para_gravar(); return; }
    if (op == O_TOCANDO || op == O_PAUSADO) { para_filho(); op = O_PARADO; tocando = -1; }
}
static void le_pipe(void) {
    unsigned char b[256]; ssize_t n;
    while (fpipe >= 0 && (n = read(fpipe, b, sizeof b)) != 0) {
        if (n < 0) { if (errno == EAGAIN || errno == EINTR) return; break; }
        if (op == O_GRAVANDO) nivel = b[n - 1] / 100.0;
        else if (n >= 2) { unsigned short ds; memcpy(&ds, b + ((n / 2) - 1) * 2, 2); pos_toca = ds / 10.0; }
    }
    /* EOF: o filho acabou (fim da música ou erro) */
    if (fpipe >= 0) { close(fpipe); fpipe = -1; }
    if (filho > 0) { int st; waitpid(filho, &st, 0); filho = 0;
        if (op == O_GRAVANDO) { op = O_PARADO; carrega(); snprintf(aviso, sizeof aviso, "%s", _("A gravação parou (microfone?).")); }
        else { op = O_PARADO; tocando = -1; pos_toca = 0; } }
}

/* ---------------------------------------------------------------- desenho */
static void fmt_t(double s, char *o, size_t n) { int t = (int)s; if (t >= 3600) snprintf(o, n, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); else snprintf(o, n, "%d:%02d", t / 60, t % 60); }
static void desenha_painel(double x, double y, double w, double h) {
    est_cartao(cr, x, y, w, h, 0);
    double cx = x + w / 2, r = 46, cy = y + (h < 230 ? h / 2 : 26 + r);
    if (h < 230) cx = x + 30 + r;   /* retrato baixo: botão à esquerda, tempo à direita */
    int g = op == O_GRAVANDO;
    est_cor(cr, g ? T.perigo : "#d32f2f", 1); cairo_arc(cr, cx, cy, r, 0, 2 * M_PI); cairo_fill(cr);
    est_cor(cr, "#ffffff", 1);
    if (g) { est_ret(cr, cx - 16, cy - 16, 32, 32, 5); cairo_fill(cr); }
    else { cairo_arc(cr, cx, cy, 18, 0, 2 * M_PI); cairo_fill(cr); }
    zona(cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12, Z_GRAVAR);
    char t[32]; fmt_t(g ? t_grav : 0, t, sizeof t);
    double tx = h < 230 ? cx + r + 30 : cx, ty = h < 230 ? cy - 4 : cy + r + 42;
    int al = h < 230 ? 0 : 1;
    est_cor(cr, g ? T.perigo : T.texto2, 1); est_texto(cr, t, tx, ty, 30, 1, al, 0);
    est_cor(cr, T.texto2, 1); est_rotulo(cr, g ? _("Gravando… toque para parar") : _("Toque para gravar"), tx, ty + 26, h < 230 ? x + w - tx - 14 : w - 20, 13.5, 0, al);
    /* medidor de nível */
    double mw = h < 230 ? x + w - tx - 20 : w - 40, mx = h < 230 ? tx : x + 20, my = ty + 40;
    est_cor(cr, T.texto2, 0.2); est_ret(cr, mx, my, mw, 10, 5); cairo_fill(cr);
    if (g) { double v = nivel < 0.02 ? 0.02 : nivel > 1 ? 1 : nivel; est_cor(cr, v > 0.9 ? T.perigo : T.ok, 1); est_ret(cr, mx, my, mw * v, 10, 5); cairo_fill(cr); }
    /* ganho do microfone: − N + */
    double gy = my + 16, gh = 44, bw = 52;
    char gt[64]; snprintf(gt, sizeof gt, _("Microfone: %d de %d"), ganho, NGANHO);
    est_cor(cr, T.texto2, 1); est_rotulo(cr, gt, mx, gy + gh / 2 + 5, mw - 2 * bw - 16, 13.5, 1, 0);
    est_pilula(cr, mx + mw - 2 * bw - 8, gy, bw, gh, "−", ganho > 1 ? T.destaque : T.texto2, 1, 20); zona(mx + mw - 2 * bw - 8, gy, bw, gh, Z_G_MENOS);
    est_pilula(cr, mx + mw - bw, gy, bw, gh, "+", ganho < NGANHO ? T.destaque : T.texto2, 1, 20); zona(mx + mw - bw, gy, bw, gh, Z_G_MAIS);
}
static double zc0 = -1e9, zc1 = 1e9;
static void zona_l(double x, double y, double w, double h, int id) { double a = y > zc0 ? y : zc0, b = y + h < zc1 ? y + h : zc1; if (b - a >= 16) zona(x, a, w, b - a, id); }
static void desenha_lista(double x, double y, double w, double h) {
    double ih0 = 70, ihs = 140;
    double tot = 0; for (int i = 0; i < ng; i++) tot += (i == sel ? ihs : ih0) + 8;
    double maxrol = tot - h; if (maxrol < 0) maxrol = 0;
    if (rol > maxrol) rol = maxrol;
    if (rol < 0) rol = 0;
    cairo_save(cr); cairo_rectangle(cr, x, y, w, h); cairo_clip(cr);
    zona(x, y, w, h, Z_LISTA); zc0 = y; zc1 = y + h;
    if (!ng) { est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Nenhuma gravação ainda."), x + w / 2, y + 60, w - 20, 16, 0, 1); }
    double iy = y - rol;
    for (int i = 0; i < ng; i++) {
        double ih = i == sel ? ihs : ih0;
        if (iy + ih >= y && iy <= y + h) {
            Grav *g = &gv[i];
            est_cartao(cr, x, iy, w, ih, i == sel);
            char du[32], dt[64]; fmt_t(g->dur, du, sizeof du);
            struct tm a; localtime_r(&g->mt, &a); snprintf(dt, sizeof dt, "%02d/%02d %02d:%02d · %ld KB", a.tm_mday, a.tm_mon + 1, a.tm_hour, a.tm_min, g->tam / 1024);
            est_glifo(cr, "som", x + 30, iy + 35, 24, tocando == i ? T.ok : T.destaque, 1);
            est_cor(cr, T.texto, 1); est_rotulo(cr, g->nome, x + 56, iy + 30, w - 56 - 80, 15.5, 1, 0);
            est_cor(cr, T.texto2, 1); est_rotulo(cr, dt, x + 56, iy + 52, w - 56 - 80, 12.5, 0, 0);
            est_cor(cr, T.texto2, 1); est_rotulo(cr, du, x + w - 14, iy + 30, 80, 14, 1, 2);
            zona_l(x, iy, w, ih0, Z_ITEM + i);
            if (i == sel) {
                double by = iy + 76, bh = 52, bw = (w - 16 - 3 * 8) / 3;
                const char *rt = tocando == i ? (op == O_PAUSADO ? _("Continuar") : _("Pausar")) : _("Ouvir");
                est_pilula(cr, x + 8, by, bw, bh, rt, T.ok, 0, 14); zona_l(x + 8, by, bw, bh, Z_TOCAR);
                est_pilula(cr, x + 16 + bw, by, bw, bh, _("Renomear"), T.destaque, 1, 14); zona_l(x + 16 + bw, by, bw, bh, Z_RENOMEAR);
                est_pilula(cr, x + 24 + 2 * bw, by, bw, bh, _("Apagar"), T.perigo, 1, 14); zona_l(x + 24 + 2 * bw, by, bw, bh, Z_APAGAR);
                if (tocando == i && g->dur > 0) {   /* progresso */
                    double p = pos_toca / g->dur; if (p > 1) p = 1;
                    est_cor(cr, T.ok, 1); cairo_rectangle(cr, x + 14, iy + 66, (w - 28) * p, 4); cairo_fill(cr);
                }
            }
        }
        iy += ih + 8;
    }
    cairo_restore(cr);
}
static void desenha_renomear(void) {
    cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.5); cairo_fill(cr);
    zonas_limpa();
    double cw = W - 24 < 560 ? W - 24 : 560, chh = 196, cx = (W - cw) / 2, cy = H > 420 ? (H - chh) / 2 : 8;
    est_cartao(cr, cx, cy, cw, chh, 0);
    est_cor(cr, T.texto, 1); est_rotulo(cr, _("Novo nome"), cx + 20, cy + 34, cw - 40, 17, 1, 0);
    double fx = cx + 16, fy = cy + 50, fw = cw - 32, fh = 52;
    est_cor(cr, T.escuro ? "#0e151d" : "#eef4fa", 1); est_ret(cr, fx, fy, fw, fh, 12); cairo_fill(cr);
    est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2.5); est_ret(cr, fx + 1, fy + 1, fw - 2, fh - 2, 12); cairo_stroke(cr);
    est_mt_campo(cr, nome_novo, NULL, fx + 14, fy + fh / 2 + 6, 16, fw - 28, fy + 10, fh - 20);
    est_cor(cr, T.texto, 1); EST_TEXTO_RESPONSIVO = 0; double lw = est_texto(cr, nome_novo, fx + 14, fy + fh / 2 + 6, 16, 0, 0, fw - 28); EST_TEXTO_RESPONSIVO = 1;   /* campo em edição: encolhe, sem "…" */
    if (!est_mt.tudo) { est_cor(cr, T.destaque, 1); cairo_rectangle(cr, fx + 16 + lw, fy + 12, 2, fh - 24); cairo_fill(cr); }
    zona(fx, fy, fw, fh, Z_R_CAMPO);
    double bw = (cw - 3 * 16) / 2, yb = cy + chh - 74;
    est_botao(cr, cx + 16, yb, bw, 56, _("Salvar"), T.ok, 16); zona(cx + 16, yb, bw, 56, Z_R_SALVAR);
    est_botao(cr, cx + 32 + bw, yb, bw, 56, _("Cancelar"), T.texto2, 16); zona(cx + 32 + bw, yb, bw, 56, Z_R_CANCELA);
    est_mt_desenha(cr, W, H);
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere() && d) est_janela_app(d, win, _("Gravador"), "gravador");
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    double m = 10;
    if (W > H) { double pw = W * 0.38; desenha_painel(m, m, pw, H - 2 * m - (aviso[0] ? 50 : 0)); desenha_lista(pw + 2 * m, m, W - pw - 3 * m, H - 2 * m); }
    else { double ph = 200; desenha_painel(m, m, W - 2 * m, ph); desenha_lista(m, ph + 2 * m, W - 2 * m, H - ph - 3 * m - (aviso[0] ? 50 : 0)); }
    if (aviso[0]) { double aw = W > H ? W * 0.38 : W - 2 * m; est_cartao(cr, m, H - 52, aw, 42, 0); est_cor(cr, T.perigo, 1); est_rotulo(cr, aviso, m + 12, H - 25, aw - 24, 13, 1, 0); }
    if (dlg_apagar && sel >= 0) {
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.5); cairo_fill(cr);
        zonas_limpa();
        double cw = W - 40 < 480 ? W - 40 : 480, chh = 180, cx = (W - cw) / 2, cy = (H - chh) / 2;
        est_cartao(cr, cx, cy, cw, chh, 0);
        char q[300]; snprintf(q, sizeof q, _("Apagar \"%s\"?"), gv[sel].nome);
        est_cor(cr, T.texto, 1); est_rotulo(cr, q, cx + 20, cy + 44, cw - 40, 17, 1, 0);
        double bw = (cw - 3 * 16) / 2, yb = cy + chh - 76;
        est_botao(cr, cx + 16, yb, bw, 58, _("Apagar"), T.perigo, 16); zona(cx + 16, yb, bw, 58, Z_D_SIM);
        est_botao(cr, cx + 32 + bw, yb, bw, 58, _("Cancelar"), T.texto2, 16); zona(cx + 32 + bw, yb, bw, 58, Z_D_NAO);
    }
    if (renomeando) desenha_renomear();
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    if (tu_estado_abre("GRAVADOR_ESTADO")) {
        int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch);
        static const char *ON[] = {"parado", "gravando", "tocando", "pausado"};
        fprintf(tu_est_f, "origem=%d %d\nW=%d\nH=%d\ntela=principal\nop=%s\ngravacoes=%d\nsel=%d\ntocando=%d\npos=%.1f\nnivel=%.2f\ntempo=%.1f\nrenomeando=%d\nnome_novo=%s\ndialogo=%d\nteclado=%d\naviso=%s\nganho=%d\n",
                ox, oy, W, H, ON[op], ng, sel, tocando, pos_toca, nivel, t_grav, renomeando, nome_novo, dlg_apagar, teclado_vis, aviso, ganho);
        for (int i = 0; i < ng; i++) fprintf(tu_est_f, "item %d %.1f %s\n", Z_ITEM + i, gv[i].dur, gv[i].nome);
        tu_estado_fecha();
    }
}
static void renomeia(void) {
    char base[200]; tu_nome_arquivo(nome_novo, base, sizeof base, "");
    if (!base[0] || sel < 0) { renomeando = 0; teclado(0); return; }
    char novo[600]; snprintf(novo, sizeof novo, "%s/%s.ogg", DIRG, base);
    if (strcmp(novo, gv[sel].arq) && tu_existe(novo)) { snprintf(aviso, sizeof aviso, "%s", _("Já existe uma gravação com esse nome.")); }
    else if (rename(gv[sel].arq, novo)) snprintf(aviso, sizeof aviso, _("Não consegui renomear: %s"), strerror(errno));
    else { struct stat st; snprintf(gv[sel].arq, sizeof gv[sel].arq, "%s", novo); (void)st; aviso[0] = 0; carrega(); }
    renomeando = 0; teclado(0); est_mt.tudo = 0; est_mt.aberto = 0;
}
static void toque(int z) {
    if (est_mt.aberto && renomeando) { est_mt_toque(z, d, win, nome_novo, sizeof nome_novo); return; }
    if (renomeando) {
        if (z == Z_R_SALVAR) renomeia();
        else if (z == Z_R_CANCELA) { renomeando = 0; teclado(0); }
        else if (z == Z_R_CAMPO) teclado(1);
        return;
    }
    if (dlg_apagar) {
        if (z == Z_D_SIM && sel >= 0) { if (tocando == sel) para_tudo(); unlink(gv[sel].arq); sel = -1; carrega(); }
        dlg_apagar = 0; return;
    }
    aviso[0] = 0;
    if (z >= Z_ITEM && z < Z_ITEM + ng) { int i = z - Z_ITEM; sel = sel == i ? -1 : i; return; }
    switch (z) {
    case Z_GRAVAR: if (op == O_GRAVANDO) para_gravar(); else comeca_gravar(); break;
    case Z_TOCAR:
        if (sel < 0) break;
        if (tocando == sel && op == O_TOCANDO) { kill(filho, SIGSTOP); op = O_PAUSADO; }
        else if (tocando == sel && op == O_PAUSADO) { kill(filho, SIGCONT); op = O_TOCANDO; }
        else toca(sel);
        break;
    case Z_RENOMEAR: if (sel >= 0) { if (tocando == sel) para_tudo(); snprintf(nome_novo, sizeof nome_novo, "%s", gv[sel].nome); renomeando = 1; est_mt.tudo = 0; teclado(1); } break;
    case Z_APAGAR: if (sel >= 0) dlg_apagar = 1; break;
    case Z_G_MENOS: muda_ganho(-1); break;
    case Z_G_MAIS: muda_ganho(+1); break;
    }
}
static void tecla_nome(XKeyEvent *k) {
    char b[16]; KeySym ks; XLookupString(k, b, sizeof b, &ks, NULL); size_t l = strlen(nome_novo);
    if (est_tecla_colar(k)) est_mt_cola(d, win, nome_novo, sizeof nome_novo);
    else if (ks == XK_BackSpace) { if (!est_mt_substitui(nome_novo)) { l = tu_ant(nome_novo, (int)l); nome_novo[l] = 0; } }
    else if (ks == XK_Return || ks == XK_KP_Enter) renomeia();
    else if (ks == XK_Escape) { renomeando = 0; teclado(0); }
    else if (!(k->state & ControlMask)) { char u[8]; int n = tu_utf8_de_keysym(ks, u); if (n > 0) { if (est_mt_substitui(nome_novo)) l = strlen(nome_novo); if (l + n < sizeof nome_novo - 1) { memcpy(nome_novo + l, u, n); nome_novo[l + n] = 0; } } }
}

/* ---------------------------------------------------------------- principal */
static void ao_sinal(int s) { (void)s; sair = 1; }
int main(void) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (docs/36 §18): est_texto/est_botao/est_pilula com limite → curta, piso 0,85×, "…" */
    const char *e = getenv("GRAVADOR_DIR");
    snprintf(DIRG, sizeof DIRG, "%s", e && *e ? e : "/root/Gravacoes");
    ganho = ganho_le();
    if (getenv("GRAVADOR_PNG")) {
        tema_carrega(); idioma_inicia("gravador");
        if (getenv("GRAVADOR_W")) W = atoi(getenv("GRAVADOR_W"));
        if (getenv("GRAVADOR_H")) H = atoi(getenv("GRAVADOR_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        carrega(); if (ng) sel = 0;
        desenha(); cairo_surface_write_to_png(sup, getenv("GRAVADOR_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "gravador: sem DISPLAY\n"); return 1; }
    tema_carrega();
    if (est_ja_aberto(d, "gravador")) return 0;
    idioma_inicia("gravador");
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    signal(SIGPIPE, SIG_IGN);   /* SIGCHLD padrão: o filho (gravar/tocar) é recolhido com waitpid */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Gravador"), "gravador");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega();
    int alvo = -1, py0 = 0, arrastou = 0; double r0 = 0; XEvent ev; EstGesto gst = {0};
    while (!sair) {
        while (!XPending(d) && !sair) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
            if (fpipe >= 0) { FD_SET(fpipe, &fs); if (fpipe > mx) mx = fpipe; }
            struct timeval tv = {0, 250000};
            int r = select(mx + 1, &fs, NULL, NULL, op == O_GRAVANDO ? &tv : NULL);
            if (r < 0) continue;
            if (fpipe >= 0 && FD_ISSET(fpipe, &fs)) le_pipe();
            if (op == O_GRAVANDO) t_grav = agora() - t_ini;
            if (r == 0 || (fpipe < 0 || op != O_PARADO)) desenha();
        }
        if (sair) break;
        XNextEvent(d, &ev);
        if (est_pediu_fechar(&ev)) break;
        if (ev.type == Expose && ev.xexpose.count == 0) desenha();
        else if (ev.type == ConfigureNotify && (ev.xconfigure.width != W || ev.xconfigure.height != H)) {
            W = ev.xconfigure.width; H = ev.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (ev.type == KeyPress) {
            if (renomeando) tecla_nome(&ev.xkey);
            else { KeySym ks = XLookupKeysym(&ev.xkey, 0);
                   if (ks == XK_Escape) { if (dlg_apagar) dlg_apagar = 0; else break; }
                   else if (ks == XK_space) toque(Z_GRAVAR); }
            desenha();
        } else if (ev.type == ButtonPress && ev.xbutton.button == 3) {
            if (renomeando && zona_em(ev.xbutton.x, ev.xbutton.y) == Z_R_CAMPO && !est_mt.aberto) { est_mt_abre(ev.xbutton.x, ev.xbutton.y, 0); alvo = -2; desenha(); }
        } else if (ev.type == ButtonPress && (ev.xbutton.button == 4 || ev.xbutton.button == 5)) {
            rol += ev.xbutton.button == 4 ? -60 : 60; desenha();
        } else if (ev.type == ButtonPress && ev.xbutton.button == 1) {
            if (renomeando && est_mt_aperta(ev.xbutton.x, ev.xbutton.y)) { alvo = -2; continue; }
            alvo = zona_em(ev.xbutton.x, ev.xbutton.y); py0 = ev.xbutton.y; arrastou = 0; r0 = rol;
            est_gesto_aperta(&gst, &ev.xbutton);   /* 23/12 (NO6): toque × rolagem */
            if (alvo != Z_LISTA && !(alvo >= Z_ITEM)) { est_realca(cr, sup, ev.xbutton.x, ev.xbutton.y); XFlush(d); }
        } else if (ev.type == MotionNotify && alvo >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &ev)) ;
            est_gesto_move(&gst, ev.xmotion.x, ev.xmotion.y);
            int dy = ev.xmotion.y - py0;
            if ((alvo == Z_LISTA || alvo >= Z_ITEM) && !dlg_apagar && !renomeando && (arrastou || abs(dy) > 14)) { arrastou = 1; rol = r0 - dy; desenha(); }
        } else if (ev.type == ButtonRelease && ev.xbutton.button == 1) {
            if (alvo == -2) { alvo = -1; desenha(); continue; }
            int z = zona_em(ev.xbutton.x, ev.xbutton.y);
            int gclique = est_gesto_clique(&gst, &ev.xbutton);   /* 23/12 (NO6): item da lista só com toque curto e parado */
            if (!arrastou && alvo != -1 && (est_mt.aberto || alvo == Z_GRAVAR || (alvo >= Z_ITEM ? gclique : z == alvo))) toque(est_mt.aberto ? z : alvo);
            alvo = -1; arrastou = 0; desenha();
        }
    }
    para_tudo();
    if (teclado_vis) est_executa("teclado esconder");
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
