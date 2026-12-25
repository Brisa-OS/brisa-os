/*
 * camera 1.0 (Brisa Câmera, 16/12/2026): câmera do tablet, extremamente leve. Estudo e hardware: docs/25-camera.md.
 * - Captura V4L2 por mmap (4 buffers), sem GStreamer. Formatos: YUV420M (sun4i-csi do A13, multiplanar),
 *   YUV420 e YUYV (webcams USB). Exibição pela GPU (GLES2 no lima): os planos sobem como textura e o shader
 *   converte YUV→RGB; sem conversão na CPU. 640x480 cabe 1:1 numa tela 800x480 (coluna de 160 px à direita).
 * - Foto: JPEG direto dos planos YUV (libjpeg, raw_data_in: sem converter para RGB) em
 *   ~/Imagens/Câmera/foto-AAAAMMDD-HHMMSS.jpg. Galeria = "abrir" na última foto (app Imagens).
 * - Duas câmeras (traseira/dianteira): mapeamento por ~/.estacao/camera.conf (traseira_dev=/dev/videoN ou parte do
 *   nome do "card"), senão por nome (front/back) e ordem. Opções: desativar cada câmera; com uma só ativa, o
 *   botão de trocar some. Sem câmera: "Nenhuma câmera encontrada", sem travar.
 * - Leveza: dorme em select() no fd do V4L2 e no do X. Janela coberta, desmapeada ou tela apagada (bl_power)
 *   → fecha o dispositivo (o sensor desliga); volta sozinho.
 * - sun4i-csi: o vídeo sai em YUV420M e o sensor precisa estar em YUYV8_2X8 (o gc0308 começa em UYVY e o
 *   link CSI↔sensor não valida): o app acerta o formato no /dev/v4l-subdevN do sensor antes de ligar.
 * Uso: camera                      (app)
 *      camera --teste-foto [ARQ]   (sem X: abre a câmera atual, espera 20 quadros, grava a foto e diz o formato)
 * Variáveis de teste: CAMERA_JANELA=1 (sem tela cheia), CAMERA_SAI=N (sai depois de N s), CAMERA_FOTO=N (foto aos N s),
 *      CAMERA_PNG=ARQ (ao sair, grava o retrato da janela), CAMERA_OPCOES=1 (começa nas Opções).
 * 1.1 (24/12, F6b): texto responsivo (EST_TEXTO_RESPONSIVO); mensagens e textos das Opções quebram em linhas e o cartão
 *      cresce. Prévia sem X, V4L2 nem EGL: CAMERA_TELA=sem|inativa|duas|opcoes + CAMERA_PNG/_W/_H (câmeras fictícias).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <linux/videodev2.h>
#include <linux/v4l2-subdev.h>
#include <linux/media-bus-format.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <time.h>
#include <stdio.h>
#include <jpeglib.h>
#include "estacao.h"
#include "idioma.h"

#define LAT 160          /* coluna de botões à direita */
#define NB 4             /* buffers do V4L2 */
enum { TRAS = 0, DIANT = 1 };
static const char *CHAVE[2] = {"traseira", "dianteira"};
static const char *NOME[2] = {N_("Traseira"), N_("Dianteira")};
static const char *TITULO[2] = {N_("Câmera traseira"), N_("Câmera dianteira")};
enum { Z_SAIR = 1, Z_OPC, Z_TROCA, Z_FOTO, Z_GAL, Z_VOLTA = 10, Z_TOG = 11 /* 11, 12 */, Z_ESPELHO = 13 };

/* ---------- configuração própria: ~/.estacao/camera.conf (chave=valor) ---------- */
static char arq_cfg[300];
static const char *cfg_le(const char *k, const char *padrao) {
    static char v[128]; char l[200]; size_t n = strlen(k);
    FILE *f = fopen(arq_cfg, "r"); if (!f) return padrao;
    while (fgets(l, sizeof l, f))
        if (!strncmp(l, k, n) && l[n] == '=') { l[strcspn(l, "\r\n")] = 0; snprintf(v, sizeof v, "%s", l + n + 1); fclose(f); return v; }
    fclose(f); return padrao;
}
static int cfg_int(const char *k, int padrao) { const char *v = cfg_le(k, NULL); return v && *v ? atoi(v) : padrao; }
static void cfg_grava(const char *k, const char *val) {
    char tmp[310], l[200]; size_t n = strlen(k); snprintf(tmp, sizeof tmp, "%s.novo", arq_cfg);
    FILE *f = fopen(arq_cfg, "r"), *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return; }
    if (f) { while (fgets(l, sizeof l, f)) if (!(!strncmp(l, k, n) && l[n] == '=')) fputs(l, o); fclose(f); }
    fprintf(o, "%s=%s\n", k, val); fclose(o); rename(tmp, arq_cfg);
}
static void mkdir_p(const char *p) {
    char b[300]; snprintf(b, sizeof b, "%s", p);
    for (char *s = b + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(b, 0755); *s = '/'; }
    mkdir(b, 0755);
}

/* ---------- câmeras ---------- */
typedef struct { char dev[32], card[40]; int achou, ativa; } Cam;
static Cam cams[2];
static int atual = -1;              /* câmera em uso (TRAS/DIANT) ou -1 */
static int espelhar = 1;            /* prévia da dianteira espelhada (como um espelho); a foto sai sem espelho */

static int caps_captura(int fd, int *mplane, char *card, size_t n) {
    struct v4l2_capability cap; memset(&cap, 0, sizeof cap);
    if (ioctl(fd, VIDIOC_QUERYCAP, &cap)) return 0;
    unsigned c = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;
    if (!(c & V4L2_CAP_STREAMING)) return 0;
    if (c & (V4L2_CAP_VIDEO_M2M | V4L2_CAP_VIDEO_M2M_MPLANE | V4L2_CAP_VIDEO_OUTPUT | V4L2_CAP_VIDEO_OUTPUT_MPLANE)) return 0;   /* cedrus (VPU) */
    if (!(c & (V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_VIDEO_CAPTURE_MPLANE))) return 0;              /* nós de metadados */
    if (mplane) *mplane = !(c & V4L2_CAP_VIDEO_CAPTURE) && (c & V4L2_CAP_VIDEO_CAPTURE_MPLANE);
    if (card) snprintf(card, n, "%s", (char *)cap.card);
    return 1;
}
/* formato preferido que o dispositivo oferece (0 = nenhum que saibamos exibir) */
static unsigned escolhe_formato(int fd, int mplane) {
    static const unsigned pref[] = {V4L2_PIX_FMT_YUV420M, V4L2_PIX_FMT_YUV420, V4L2_PIX_FMT_YUYV};
    int tem[3] = {0, 0, 0};
    struct v4l2_fmtdesc fd_; memset(&fd_, 0, sizeof fd_);
    fd_.type = mplane ? V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE : V4L2_BUF_TYPE_VIDEO_CAPTURE;
    for (fd_.index = 0; !ioctl(fd, VIDIOC_ENUM_FMT, &fd_); fd_.index++)
        for (int i = 0; i < 3; i++) if (fd_.pixelformat == pref[i]) tem[i] = 1;
    for (int i = 0; i < 3; i++) if (tem[i]) return pref[i];
    return 0;
}
static int contem(const char *s, const char *a) { return strcasestr(s, a) != NULL; }
static char dev[16][32], card[16][40];
static void poe(int k, int i) {
    cams[k].achou = 1; memcpy(cams[k].dev, dev[i], sizeof cams[k].dev); memcpy(cams[k].card, card[i], sizeof cams[k].card);
}
static void detecta(void) {
    int n = 0, usado[16] = {0};
    for (int i = 0; i < 16 && n < 16; i++) {
        char p[16]; snprintf(p, sizeof p, "/dev/video%d", i);
        int fd = open(p, O_RDWR | O_NONBLOCK | O_CLOEXEC); if (fd < 0) continue;
        int mp = 0;
        if (caps_captura(fd, &mp, card[n], sizeof card[n]) && escolhe_formato(fd, mp)) { snprintf(dev[n], sizeof dev[n], "%s", p); n++; }
        close(fd);
    }
    memset(cams, 0, sizeof cams);
    for (int k = 0; k < 2; k++) {                     /* 1) configuração: caminho ou parte do nome */
        char ch[32]; snprintf(ch, sizeof ch, "%s_dev", CHAVE[k]);
        const char *m = cfg_le(ch, NULL); if (!m || !*m) continue;
        for (int i = 0; i < n; i++) if (!usado[i] && (!strcmp(dev[i], m) || contem(card[i], m))) { usado[i] = 1; poe(k, i); break; }
    }
    for (int i = 0; i < n; i++) {                     /* 2) nome do dispositivo */
        if (usado[i]) continue;
        int k = contem(card[i], "front") || contem(card[i], "diant") ? DIANT : contem(card[i], "back") || contem(card[i], "rear") || contem(card[i], "tras") ? TRAS : -1;
        if (k < 0 || cams[k].achou) continue;
        usado[i] = 1; poe(k, i);
    }
    int livres = 0; for (int i = 0; i < n; i++) livres += !usado[i];
    for (int i = 0; i < n; i++) {                     /* 3) ordem: uma só = dianteira; duas = traseira e dianteira */
        if (usado[i]) continue;
        int k = livres == 1 ? (cams[DIANT].achou ? TRAS : DIANT) : (cams[TRAS].achou ? DIANT : TRAS);
        if (cams[k].achou) break;
        usado[i] = 1; poe(k, i);
    }
#ifdef CAMERA_TESTE_DUAS   /* só para ver a tela com duas câmeras num notebook de uma webcam */
    if (cams[DIANT].achou && !cams[TRAS].achou) cams[TRAS] = cams[DIANT];
#endif
    for (int k = 0; k < 2; k++) cams[k].ativa = cams[k].achou && cfg_int(CHAVE[k], 1);
    espelhar = cfg_int("espelhar", 1);
    const char *a = cfg_le("atual", "dianteira"); int pref = !strcmp(a, "traseira") ? TRAS : DIANT;
    atual = cams[pref].ativa ? pref : cams[!pref].ativa ? !pref : -1;
}
static int n_ativas(void) { return cams[0].ativa + cams[1].ativa; }

/* ---------- captura ---------- */
static int vfd = -1, mplane, FW = 640, FH = 480, quadros;
static int tem_quadro;
static unsigned fourcc, bpl[3];
static struct { unsigned char *p[3]; size_t len[3]; int nm; } bufs[NB];
static int nbuf;
static char erro[160];

/* sun4i-csi: o sensor (subdev) precisa sair em YUYV8_2X8 do mesmo tamanho do CSI (senão o STREAMON falha com EPIPE) */
static void acerta_sensor(void) {
    for (int i = 0; i < 16; i++) {
        char p[96], nome[64] = ""; snprintf(p, sizeof p, "/sys/class/video4linux/v4l-subdev%d/name", i);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (!fgets(nome, sizeof nome, f)) nome[0] = 0;
        fclose(f);
        if (!strncmp(nome, "sun4i", 5) || !strncmp(nome, "sun6i", 5)) continue;   /* o próprio CSI */
        snprintf(p, sizeof p, "/dev/v4l-subdev%d", i);
        int fd = open(p, O_RDWR | O_CLOEXEC); if (fd < 0) continue;
        struct v4l2_subdev_format sf; memset(&sf, 0, sizeof sf);
        sf.which = V4L2_SUBDEV_FORMAT_ACTIVE; sf.pad = 0;
        ioctl(fd, VIDIOC_SUBDEV_G_FMT, &sf);
        sf.format.width = FW; sf.format.height = FH; sf.format.code = MEDIA_BUS_FMT_YUYV8_2X8; sf.format.field = V4L2_FIELD_NONE;
        if (ioctl(fd, VIDIOC_SUBDEV_S_FMT, &sf)) fprintf(stderr, "camera: %s não aceitou YUYV %dx%d: %s\n", p, FW, FH, strerror(errno));
        close(fd);
    }
}
static void ctrl(int fd, unsigned id, int v) { struct v4l2_control c = {id, v}; ioctl(fd, VIDIOC_S_CTRL, &c); }
static void cam_fecha(void) {
    if (vfd < 0) return;
    int tipo = mplane ? V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE : V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ioctl(vfd, VIDIOC_STREAMOFF, &tipo);
    for (int i = 0; i < nbuf; i++) for (int j = 0; j < bufs[i].nm; j++) if (bufs[i].p[j]) munmap(bufs[i].p[j], bufs[i].len[j]);
    memset(bufs, 0, sizeof bufs); nbuf = 0;
    struct v4l2_requestbuffers rb; memset(&rb, 0, sizeof rb); rb.count = 0; rb.type = tipo; rb.memory = V4L2_MEMORY_MMAP;
    ioctl(vfd, VIDIOC_REQBUFS, &rb);
    close(vfd); vfd = -1; tem_quadro = 0;
}
static int cam_abre(int k) {
    erro[0] = 0; quadros = 0;
    if (k < 0 || !cams[k].achou) return -1;
    vfd = open(cams[k].dev, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (vfd < 0) { snprintf(erro, sizeof erro, "%s: %s", cams[k].dev, strerror(errno)); return -1; }
    if (!caps_captura(vfd, &mplane, NULL, 0) || !(fourcc = escolhe_formato(vfd, mplane))) {
        snprintf(erro, sizeof erro, _("%s: formato de imagem não suportado"), cams[k].dev); close(vfd); vfd = -1; return -1;
    }
    int tipo = mplane ? V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE : V4L2_BUF_TYPE_VIDEO_CAPTURE;
    FW = 640; FH = 480;
    if (fourcc == V4L2_PIX_FMT_YUV420M) acerta_sensor();
    struct v4l2_format f; memset(&f, 0, sizeof f); f.type = tipo;
    if (mplane) { f.fmt.pix_mp.width = FW; f.fmt.pix_mp.height = FH; f.fmt.pix_mp.pixelformat = fourcc; f.fmt.pix_mp.field = V4L2_FIELD_NONE; }
    else { f.fmt.pix.width = FW; f.fmt.pix.height = FH; f.fmt.pix.pixelformat = fourcc; f.fmt.pix.field = V4L2_FIELD_NONE; }
    if (ioctl(vfd, VIDIOC_S_FMT, &f)) { snprintf(erro, sizeof erro, "S_FMT: %s", strerror(errno)); goto falha; }
    if (mplane) {
        FW = f.fmt.pix_mp.width; FH = f.fmt.pix_mp.height; fourcc = f.fmt.pix_mp.pixelformat;
        for (int i = 0; i < 3; i++) bpl[i] = i < f.fmt.pix_mp.num_planes ? f.fmt.pix_mp.plane_fmt[i].bytesperline : 0;
    } else {
        FW = f.fmt.pix.width; FH = f.fmt.pix.height; fourcc = f.fmt.pix.pixelformat;
        bpl[0] = f.fmt.pix.bytesperline; bpl[1] = bpl[2] = bpl[0] / 2;
    }
    if (FW < 16 || FH < 16 || FW > 4096 || FH > 4096 || (fourcc != V4L2_PIX_FMT_YUV420M && fourcc != V4L2_PIX_FMT_YUV420 && fourcc != V4L2_PIX_FMT_YUYV)) {
        snprintf(erro, sizeof erro, _("%s: formato de imagem não suportado"), cams[k].dev); goto falha;
    }
    { char ch[32]; snprintf(ch, sizeof ch, "%s_hflip", CHAVE[k]); int h = cfg_int(ch, -1); if (h >= 0) ctrl(vfd, V4L2_CID_HFLIP, h);
      snprintf(ch, sizeof ch, "%s_vflip", CHAVE[k]); int v = cfg_int(ch, -1); if (v >= 0) ctrl(vfd, V4L2_CID_VFLIP, v); }
    struct v4l2_requestbuffers rb; memset(&rb, 0, sizeof rb); rb.count = NB; rb.type = tipo; rb.memory = V4L2_MEMORY_MMAP;
    if (ioctl(vfd, VIDIOC_REQBUFS, &rb) || rb.count < 2) { snprintf(erro, sizeof erro, "REQBUFS: %s", strerror(errno)); goto falha; }
    nbuf = rb.count > NB ? NB : rb.count;
    for (int i = 0; i < nbuf; i++) {
        struct v4l2_buffer b; struct v4l2_plane pl[VIDEO_MAX_PLANES]; memset(&b, 0, sizeof b); memset(pl, 0, sizeof pl);
        b.type = tipo; b.memory = V4L2_MEMORY_MMAP; b.index = i;
        if (mplane) { b.m.planes = pl; b.length = VIDEO_MAX_PLANES; }
        if (ioctl(vfd, VIDIOC_QUERYBUF, &b)) { snprintf(erro, sizeof erro, "QUERYBUF: %s", strerror(errno)); goto falha; }
        bufs[i].nm = mplane ? (int)b.length : 1; if (bufs[i].nm > 3) bufs[i].nm = 3;
        for (int j = 0; j < bufs[i].nm; j++) {
            size_t len = mplane ? pl[j].length : b.length; off_t off = mplane ? pl[j].m.mem_offset : b.m.offset;
            void *p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, vfd, off);
            if (p == MAP_FAILED) { snprintf(erro, sizeof erro, "mmap: %s", strerror(errno)); goto falha; }
            bufs[i].p[j] = p; bufs[i].len[j] = len;
        }
        if (ioctl(vfd, VIDIOC_QBUF, &b)) { snprintf(erro, sizeof erro, "QBUF: %s", strerror(errno)); goto falha; }
    }
    if (ioctl(vfd, VIDIOC_STREAMON, &tipo)) { snprintf(erro, sizeof erro, "STREAMON: %s", strerror(errno)); goto falha; }
    return 0;
falha:
    fprintf(stderr, "camera: %s\n", erro); cam_fecha(); return -1;
}
/* Cópia do quadro com cache (16/12): os buffers do V4L2 (dma-contig) são memória SEM cache; ler deles pixel a
   pixel (upload da textura, JPEG, miniatura) é lento no A8 (lição do videos). Um memcpy em bloco por plano para
   esta cópia e o buffer volta na hora para o driver; tudo o mais lê daqui. */
static unsigned char *qc; static size_t qc_tam, qc_off[3];
static void planos(unsigned char *pp[3]) {
    pp[0] = qc; pp[1] = pp[2] = NULL;
    if (fourcc != V4L2_PIX_FMT_YUYV) { pp[1] = qc + qc_off[1]; pp[2] = qc + qc_off[2]; }
}
static int copia_quadro(int i) {
    size_t ty = (size_t)bpl[0] * FH, tc = fourcc == V4L2_PIX_FMT_YUYV ? 0 : (size_t)bpl[1] * (FH / 2), tot = ty + 2 * tc;
    if (tot > qc_tam) { free(qc); qc = malloc(tot); qc_tam = qc ? tot : 0; if (!qc) return -1; }
    qc_off[1] = ty; qc_off[2] = ty + tc;
    const unsigned char *src[3] = {bufs[i].p[0], NULL, NULL};
    if (fourcc == V4L2_PIX_FMT_YUV420M && bufs[i].nm >= 3) {
        if (ty > bufs[i].len[0] || tc > bufs[i].len[1] || tc > bufs[i].len[2]) return -1;
        src[1] = bufs[i].p[1]; src[2] = bufs[i].p[2];
    } else {   /* YUV420 contíguo (ou YUV420M num plano só) e YUYV */
        if (tot > bufs[i].len[0]) return -1;
        src[1] = src[0] + ty; src[2] = src[1] + tc;
    }
    memcpy(qc, src[0], ty);
    if (tc) { memcpy(qc + qc_off[1], src[1], tc); memcpy(qc + qc_off[2], src[2], tc); }
    return 0;
}
static void devolve(int i) {
    struct v4l2_buffer b; struct v4l2_plane pl[VIDEO_MAX_PLANES]; memset(&b, 0, sizeof b); memset(pl, 0, sizeof pl);
    b.type = mplane ? V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE : V4L2_BUF_TYPE_VIDEO_CAPTURE; b.memory = V4L2_MEMORY_MMAP; b.index = i;
    if (mplane) { b.m.planes = pl; b.length = bufs[i].nm; }
    ioctl(vfd, VIDIOC_QBUF, &b);
}
/* pega o quadro mais novo (devolve os mais velhos sem copiar), copia e devolve */
static int novo_quadro(void) {
    int novo = -1;
    for (;;) {
        struct v4l2_buffer b; struct v4l2_plane pl[VIDEO_MAX_PLANES]; memset(&b, 0, sizeof b); memset(pl, 0, sizeof pl);
        b.type = mplane ? V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE : V4L2_BUF_TYPE_VIDEO_CAPTURE; b.memory = V4L2_MEMORY_MMAP;
        if (mplane) { b.m.planes = pl; b.length = VIDEO_MAX_PLANES; }
        if (ioctl(vfd, VIDIOC_DQBUF, &b)) break;
        if (b.flags & V4L2_BUF_FLAG_ERROR) { devolve(b.index); continue; }
        if (novo >= 0) devolve(novo);
        novo = b.index;
    }
    if (novo < 0) return 0;
    int ok = copia_quadro(novo) == 0; devolve(novo);
    if (ok) { tem_quadro = 1; quadros++; }
    return ok;
}

/* ---------- foto (JPEG direto do YUV) ---------- */
typedef struct { struct jpeg_error_mgr pub; jmp_buf pulo; } ErroJ;
static void erro_jpeg(j_common_ptr ci) { longjmp(((ErroJ *)ci->err)->pulo, 1); }
static char ult_foto[520];
static int salva_jpeg(const char *arq) {
    if (!tem_quadro) return -1;
    unsigned char *pp[3]; planos(pp);
    int is422 = fourcc == V4L2_PIX_FMT_YUYV;
    unsigned char *tmp = NULL, *py = pp[0], *pu = pp[1], *pv = pp[2]; unsigned sy = bpl[0], sc = bpl[1];
    if (is422) {   /* YUYV → planos 4:2:2 */
        tmp = malloc((size_t)FW * FH * 2); if (!tmp) return -1;
        py = tmp; pu = tmp + FW * FH; pv = pu + FW / 2 * FH; sy = FW; sc = FW / 2;
        for (int y = 0; y < FH; y++) {
            const unsigned char *s = pp[0] + (size_t)y * bpl[0];
            unsigned char *dy = py + y * FW, *du = pu + y * sc, *dv = pv + y * sc;
            for (int x = 0; x < FW / 2; x++) { dy[2 * x] = s[4 * x]; du[x] = s[4 * x + 1]; dy[2 * x + 1] = s[4 * x + 2]; dv[x] = s[4 * x + 3]; }
        }
    }
    char t[320]; snprintf(t, sizeof t, "%s.tmp", arq);
    FILE *f = fopen(t, "wb"); if (!f) { free(tmp); return -1; }
    struct jpeg_compress_struct ci; ErroJ je;
    ci.err = jpeg_std_error(&je.pub); je.pub.error_exit = erro_jpeg;
    if (setjmp(je.pulo)) { jpeg_destroy_compress(&ci); fclose(f); unlink(t); free(tmp); return -1; }
    jpeg_create_compress(&ci); jpeg_stdio_dest(&ci, f);
    ci.image_width = FW; ci.image_height = FH; ci.input_components = 3; ci.in_color_space = JCS_YCbCr;
    jpeg_set_defaults(&ci); jpeg_set_colorspace(&ci, JCS_YCbCr); jpeg_set_quality(&ci, 90, TRUE);
    ci.raw_data_in = TRUE; ci.dct_method = JDCT_IFAST;
    ci.comp_info[0].h_samp_factor = 2; ci.comp_info[0].v_samp_factor = is422 ? 1 : 2;
    ci.comp_info[1].h_samp_factor = ci.comp_info[1].v_samp_factor = ci.comp_info[2].h_samp_factor = ci.comp_info[2].v_samp_factor = 1;
    jpeg_start_compress(&ci, TRUE);
    int passo = is422 ? 8 : 16, cv = is422 ? 1 : 2;   /* linhas por chamada; divisor vertical do croma */
    JSAMPROW ly[16], lu[16], lv[16]; JSAMPARRAY pl[3] = {ly, lu, lv};
    while (ci.next_scanline < ci.image_height) {
        int y0 = ci.next_scanline;
        for (int i = 0; i < passo; i++) { int y = y0 + i < FH ? y0 + i : FH - 1; ly[i] = py + (size_t)y * sy; }
        for (int i = 0; i < passo / cv; i++) { int y = y0 / cv + i < FH / cv ? y0 / cv + i : FH / cv - 1; lu[i] = pu + (size_t)y * sc; lv[i] = pv + (size_t)y * sc; }
        jpeg_write_raw_data(&ci, pl, passo);
    }
    jpeg_finish_compress(&ci); jpeg_destroy_compress(&ci); fclose(f); free(tmp);
    return rename(t, arq);
}
static int nova_foto(char *arq, size_t n) {
    const char *h = getenv("HOME"); char pasta[200]; snprintf(pasta, sizeof pasta, "%s/Imagens/Câmera", h ? h : "/root");
    mkdir_p(pasta);
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); char base[32]; strftime(base, sizeof base, "foto-%Y%m%d-%H%M%S", &tm);
    snprintf(arq, n, "%s/%s.jpg", pasta, base);
    for (int i = 2; access(arq, F_OK) == 0 && i < 100; i++) snprintf(arq, n, "%s/%s-%d.jpg", pasta, base, i);
    return salva_jpeg(arq);
}
static void acha_ultima_foto(void) {   /* a de nome maior (foto-AAAAMMDD-HHMMSS ordena por data) */
    const char *h = getenv("HOME"); char pasta[256]; snprintf(pasta, sizeof pasta, "%s/Imagens/Câmera", h ? h : "/root");
    DIR *dp = opendir(pasta); ult_foto[0] = 0; if (!dp) return;
    struct dirent *e; char melhor[256] = "";
    while ((e = readdir(dp))) if (!strncmp(e->d_name, "foto-", 5) && strstr(e->d_name, ".jpg") && strcmp(e->d_name, melhor) > 0) snprintf(melhor, sizeof melhor, "%s", e->d_name);
    closedir(dp);
    if (*melhor) snprintf(ult_foto, sizeof ult_foto, "%s/%s", pasta, melhor);
}

/* ---------- miniatura da última foto (cairo) ---------- */
#define MW 120
#define MH 90
static cairo_surface_t *mini;
static void yuv_rgb(int y, int u, int v, unsigned char *r, unsigned char *g, unsigned char *b) {
    int c = (y - 16) * 298, d = u - 128, e = v - 128;
    int R = (c + 409 * e + 128) >> 8, G = (c - 100 * d - 208 * e + 128) >> 8, B = (c + 516 * d + 128) >> 8;
    *r = R < 0 ? 0 : R > 255 ? 255 : R; *g = G < 0 ? 0 : G > 255 ? 255 : G; *b = B < 0 ? 0 : B > 255 ? 255 : B;
}
static void mini_do_quadro(void) {   /* amostra 120x90 do último quadro (barato: ~11 mil pontos) */
    if (!tem_quadro) return;
    if (!mini) mini = cairo_image_surface_create(CAIRO_FORMAT_RGB24, MW, MH);
    unsigned char *pp[3]; planos(pp); cairo_surface_flush(mini);
    unsigned char *d = cairo_image_surface_get_data(mini); int st = cairo_image_surface_get_stride(mini);
    for (int ty = 0; ty < MH; ty++) for (int tx = 0; tx < MW; tx++) {
        int x = tx * FW / MW, y = ty * FH / MH, Y, U, V;
        if (fourcc == V4L2_PIX_FMT_YUYV) { const unsigned char *s = pp[0] + (size_t)y * bpl[0] + (x & ~1) * 2; Y = s[(x & 1) * 2]; U = s[1]; V = s[3]; }
        else { Y = pp[0][(size_t)y * bpl[0] + x]; U = pp[1][(size_t)(y / 2) * bpl[1] + x / 2]; V = pp[2][(size_t)(y / 2) * bpl[2] + x / 2]; }
        unsigned char *o = d + ty * st + tx * 4; yuv_rgb(Y, U, V, &o[2], &o[1], &o[0]); o[3] = 255;
    }
    cairo_surface_mark_dirty(mini);
}
static void mini_do_arquivo(const char *arq) {   /* decodifica em 1/8 (rápido) e reduz para 120x90 */
    FILE *f = fopen(arq, "rb"); if (!f) return;
    struct jpeg_decompress_struct ci; ErroJ je; unsigned char *lin = NULL;
    ci.err = jpeg_std_error(&je.pub); je.pub.error_exit = erro_jpeg;
    if (setjmp(je.pulo)) { jpeg_destroy_decompress(&ci); fclose(f); free(lin); return; }
    jpeg_create_decompress(&ci); jpeg_stdio_src(&ci, f); jpeg_read_header(&ci, TRUE);
    ci.scale_num = 1; ci.scale_denom = 8; ci.out_color_space = JCS_RGB; ci.dct_method = JDCT_IFAST;
    jpeg_start_decompress(&ci);
    int w = ci.output_width, h = ci.output_height;
    if (!mini) mini = cairo_image_surface_create(CAIRO_FORMAT_RGB24, MW, MH);
    cairo_surface_flush(mini);
    unsigned char *d = cairo_image_surface_get_data(mini); int st = cairo_image_surface_get_stride(mini);
    memset(d, 0, st * MH); lin = malloc(w * 3);
    while (lin && ci.output_scanline < (unsigned)h) {
        int y = ci.output_scanline; JSAMPROW r = lin; jpeg_read_scanlines(&ci, &r, 1);
        for (int ty = y * MH / h; ty < (y + 1) * MH / h && ty < MH; ty++)
            for (int tx = 0; tx < MW; tx++) { const unsigned char *s = lin + (tx * w / MW) * 3; unsigned char *o = d + ty * st + tx * 4; o[0] = s[2]; o[1] = s[1]; o[2] = s[0]; o[3] = 255; }
    }
    jpeg_finish_decompress(&ci); jpeg_destroy_decompress(&ci); fclose(f); free(lin);
    cairo_surface_mark_dirty(mini);
}

/* ---------- GLES: prévia ---------- */
static Display *d; static Window win, vwin; static int scr, W = 800, H = 480, PX, PY, PW = 640, PH = 480;
static cairo_surface_t *sup; static cairo_t *cr;
static EGLDisplay edpy = EGL_NO_DISPLAY; static EGLSurface esurf; static EGLContext ectx; static int gl_ok;
static GLuint prog420, prog422, tex[3], vbo; static int tw[3], th[3], flash;
static const char *VS =
    "attribute vec2 p; attribute vec2 t; varying vec2 v; void main() { gl_Position = vec4(p, 0.0, 1.0); v = t; }";
#define CONV "y = 1.164 * (y - 0.0627); gl_FragColor = vec4(y + 1.596 * cr, y - 0.391 * cb - 0.813 * cr, y + 2.018 * cb, 1.0);"
static const char *FS420 = "precision mediump float; varying vec2 v; uniform sampler2D ty, tu, tv;\n"
    "void main() { float y = texture2D(ty, v).r, cb = texture2D(tu, v).r - 0.5, cr = texture2D(tv, v).r - 0.5; " CONV " }";
/* YUYV numa textura LUMINANCE_ALPHA de FW texels: L = Y de cada ponto; A = U (pares) / V (ímpares) */
static const char *FS422 = "precision mediump float; varying vec2 v; uniform sampler2D ty; uniform float w;\n"
    "void main() { float x = floor(v.x * w); float xe = x - mod(x, 2.0);\n"
    " float y = texture2D(ty, v).r, cb = texture2D(ty, vec2((xe + 0.5) / w, v.y)).a - 0.5, cr = texture2D(ty, vec2((xe + 1.5) / w, v.y)).a - 0.5; " CONV " }";
static GLuint shader(GLenum t, const char *src) {
    GLuint s = glCreateShader(t); glShaderSource(s, 1, &src, NULL); glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char l[512]; glGetShaderInfoLog(s, sizeof l, NULL, l); fprintf(stderr, "camera: shader: %s\n", l); }
    return s;
}
static GLuint programa(const char *fs) {
    GLuint p = glCreateProgram(); glAttachShader(p, shader(GL_VERTEX_SHADER, VS)); glAttachShader(p, shader(GL_FRAGMENT_SHADER, fs));
    glBindAttribLocation(p, 0, "p"); glBindAttribLocation(p, 1, "t"); glLinkProgram(p);
    GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok); return ok ? p : 0;
}
static int inicia_gl(void) {
    edpy = eglGetDisplay((EGLNativeDisplayType)d);
    if (edpy == EGL_NO_DISPLAY || !eglInitialize(edpy, NULL, NULL)) return -1;
    EGLint at[] = {EGL_RED_SIZE, 5, EGL_GREEN_SIZE, 6, EGL_BLUE_SIZE, 5, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_NONE};
    EGLConfig cfg; EGLint n; if (!eglChooseConfig(edpy, at, &cfg, 1, &n) || n < 1) return -1;
    esurf = eglCreateWindowSurface(edpy, cfg, (EGLNativeWindowType)vwin, NULL);
    EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    ectx = eglCreateContext(edpy, cfg, EGL_NO_CONTEXT, ca);
    if (esurf == EGL_NO_SURFACE || ectx == EGL_NO_CONTEXT || !eglMakeCurrent(edpy, esurf, esurf, ectx)) return -1;
    eglSwapInterval(edpy, 0);   /* não somar vblanks no X (lição do videos, 16/12) */
    prog420 = programa(FS420); prog422 = programa(FS422);
    if (!prog420) return -1;
    glGenTextures(3, tex); glGenBuffers(1, &vbo); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int i = 0; i < 3; i++) {
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    return 0;
}
/* sobe um plano (linhas com sobra no bytesperline: uma a uma; o GLES2 não tem UNPACK_ROW_LENGTH) */
static void sobe(int i, GLenum fmt, int w, int h, int bpp, const unsigned char *p, unsigned stride) {
    glBindTexture(GL_TEXTURE_2D, tex[i]);
    GLint filtro = fmt == GL_LUMINANCE_ALPHA ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filtro); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filtro);
    if (tw[i] != w || th[i] != h) { glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, NULL); tw[i] = w; th[i] = h; }
    if (stride == (unsigned)(w * bpp)) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, fmt, GL_UNSIGNED_BYTE, p);
    else for (int y = 0; y < h; y++) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y, w, 1, fmt, GL_UNSIGNED_BYTE, p + (size_t)y * stride);
}
static void desenha_previa(void) {
    if (!gl_ok || vfd < 0) return;
    glViewport(0, 0, PW, PH);
    if (flash) { flash = 0; glClearColor(1, 1, 1, 1); glClear(GL_COLOR_BUFFER_BIT); eglSwapBuffers(edpy, esurf); return; }
    if (!tem_quadro) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); eglSwapBuffers(edpy, esurf); return; }
    unsigned char *pp[3]; planos(pp);
    GLuint pg;
    if (fourcc == V4L2_PIX_FMT_YUYV) {
        sobe(0, GL_LUMINANCE_ALPHA, FW, FH, 2, pp[0], bpl[0]);
        pg = prog422; glUseProgram(pg);
        glUniform1i(glGetUniformLocation(pg, "ty"), 0); glUniform1f(glGetUniformLocation(pg, "w"), (float)FW);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex[0]);
    } else {
        sobe(0, GL_LUMINANCE, FW, FH, 1, pp[0], bpl[0]);
        sobe(1, GL_LUMINANCE, FW / 2, FH / 2, 1, pp[1], bpl[1]);
        sobe(2, GL_LUMINANCE, FW / 2, FH / 2, 1, pp[2], bpl[2]);
        pg = prog420; glUseProgram(pg);
        static const char *nm[3] = {"ty", "tu", "tv"};
        for (int i = 0; i < 3; i++) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, tex[i]); glUniform1i(glGetUniformLocation(pg, nm[i]), i); }
    }
    float x0 = 0, x1 = 1; if (atual == DIANT && espelhar) { x0 = 1; x1 = 0; }
    float q[] = {-1, -1, x0, 1,  1, -1, x1, 1,  -1, 1, x0, 0,  1, 1, x1, 0};
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (void *)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (void *)8);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    eglSwapBuffers(edpy, esurf);
}

/* ---------- interface (cairo) ---------- */
static int opcoes, mapeada = 1, visivel = 1, tela_acesa = 1, alvo = -1;
static char aviso[96]; static double aviso_ate;
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int previa_visivel(void) { return !opcoes && atual >= 0 && vfd >= 0; }
static void layout(void) {
    double asp = FH > 0 ? (double)FW / FH : 4.0 / 3, aw = W - LAT, ah = H;
    PW = aw; PH = PW / asp; if (PH > ah) { PH = ah; PW = PH * asp; }
    PX = (aw - PW) / 2; PY = (ah - PH) / 2;
    XMoveResizeWindow(d, vwin, PX, PY, PW, PH);
    if (previa_visivel()) XMapWindow(d, vwin); else XUnmapWindow(d, vwin);
}
static void glifo_x(cairo_t *c, double cx, double cy, double r) {
    cairo_set_line_width(c, 3.5); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(c, cx - r, cy - r); cairo_line_to(c, cx + r, cy + r); cairo_move_to(c, cx + r, cy - r); cairo_line_to(c, cx - r, cy + r); cairo_stroke(c);
}
static void glifo_troca(cairo_t *c, double cx, double cy) {   /* duas setas em círculo */
    cairo_set_line_width(c, 3.2); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);
    for (int k = 0; k < 2; k++) {
        double a0 = k ? M_PI * 0.15 : M_PI * 1.15, a1 = a0 + M_PI * 0.7;
        cairo_new_path(c); cairo_arc(c, cx, cy, 14, a0, a1); cairo_stroke(c);
        /* ponta da seta no fim do arco: para trás na tangente (tx,ty), abrindo para os lados no raio (nx,ny) */
        double nx = cos(a1), ny = sin(a1), ex = cx + 14 * nx, ey = cy + 14 * ny, tx = -ny, ty = nx;
        cairo_move_to(c, ex - 7 * tx + 5 * nx, ey - 7 * ty + 5 * ny); cairo_line_to(c, ex, ey);
        cairo_line_to(c, ex - 7 * tx - 5 * nx, ey - 7 * ty - 5 * ny); cairo_stroke(c);
    }
}
static void interruptor(cairo_t *c, double x, double y, int lig) {   /* 64x34 */
    est_cor(c, lig ? T.ok : T.texto2, lig ? 1 : 0.35); est_ret(c, x, y, 64, 34, 17); cairo_fill(c);
    est_cor(c, "#ffffff", 1); cairo_arc(c, lig ? x + 47 : x + 17, y + 17, 13, 0, 2 * M_PI); cairo_fill(c);
}
static void desenha_opcoes(cairo_t *c) {
    est_fundo(c, W, H);
    int alt = 56;
    est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, W, alt); cairo_fill(c);
    est_cor(c, T.barra_txt, 1); est_texto(c, _("Opções da câmera"), 18, alt / 2.0 + 7, 19, 1, 0, W - 40);
    double x = 24, w = W - 48, y = alt + 16, h = 78;
    for (int k = 0; k < 3; k++, y += h + 12) {
        /* F6b: título e linha de baixo quebram (até 2 linhas cada) e o cartão cresce; numa linha, igual a antes */
        char sub[200]; int lig; const char *tit;
        if (k < 2) {
            tit = _(TITULO[k]);
            if (cams[k].achou) snprintf(sub, sizeof sub, "%s  (%s)", cams[k].dev, cams[k].card); else snprintf(sub, sizeof sub, "%s", _("Não encontrada"));
            lig = cfg_int(CHAVE[k], 1);
        } else {
            tit = _("Espelhar a prévia da dianteira");
            snprintf(sub, sizeof sub, "%s", _("Só na tela: a foto sai como as outras pessoas veem"));
            lig = espelhar;
        }
        char L[2][160]; int nt = est_quebra(c, tit, w - 130, 17, 1, L, 2), nsb = est_quebra(c, sub, w - 130, 13, 0, L, 2);
        double lt = est_entrelinha(17), ls = est_entrelinha(13);
        h = 78 + (nt - 1) * lt + (nsb - 1) * ls;
        est_cartao(c, x, y, w, h, 0);
        est_cor(c, T.texto, 1); est_texto_caixa(c, tit, x + 18, y + 32 - 17 * EST_FONTE * 0.95, w - 130, 17, 1, 2, 0);
        est_cor(c, T.texto2, 1); est_texto_caixa(c, sub, x + 18, y + 58 + (nt - 1) * lt - 13 * EST_FONTE * 0.95, w - 130, 13, 0, 2, 0);
        interruptor(c, x + w - 84, y + (h - 34) / 2, lig);
        zona(x, y, w, h, k < 2 ? Z_TOG + k : Z_ESPELHO);
    }
    est_cor(c, T.texto2, 1);   /* F6b: quebra na largura toda (o Voltar fica embaixo, à direita) */
    est_texto_caixa(c, _("Desative a câmera com defeito: com uma só ativa, o botão de trocar some."), x, y + 6 + (EST_FONTE - 1) * 13 - 13 * EST_FONTE * 0.95, w, 13, 0, 4, 0);
    est_pilula(c, W - 24 - 170, H - 24 - 60, 170, 60, _("Voltar"), T.destaque, 0, 18);
    zona(W - 24 - 170, H - 24 - 60, 170, 60, Z_VOLTA);
}
static void desenha(void) {
    idioma_confere(); tema_carrega();
    cairo_push_group(cr); zonas_limpa();
    if (opcoes) { desenha_opcoes(cr); goto fim; }
    cairo_set_source_rgb(cr, 0, 0, 0); cairo_paint(cr);
    double x0 = W - LAT, cx = x0 + LAT / 2.0;
    cairo_set_source_rgb(cr, 0.07, 0.08, 0.09); cairo_rectangle(cr, x0, 0, LAT, H); cairo_fill(cr);
    if (!previa_visivel()) {   /* mensagem no lugar da prévia */
        const char *m = atual < 0 ? (cams[0].achou || cams[1].achou ? _("Nenhuma câmera ativa: ative uma em Opções") : _("Nenhuma câmera encontrada"))
                      : *erro ? _("Não consegui abrir a câmera") : _("Câmera em pausa");
        /* F6b: quebra em linhas (1ª linha na mesma base de antes; o resto desce) */
        cairo_set_source_rgb(cr, 1, 1, 1);
        double lh = est_entrelinha(20), hm = est_texto_caixa(cr, m, 20, H / 2.0 - 20 * EST_FONTE * 0.95, W - LAT - 40, 20, 1, 3, 1);
        if (*erro && atual >= 0) { cairo_set_source_rgba(cr, 1, 1, 1, 0.7); est_texto_caixa(cr, erro, 20, H / 2.0 + 32 + (hm - lh) - 13 * EST_FONTE * 0.95, W - LAT - 40, 13, 0, 3, 1); }
    }
    /* Opções e Sair no alto */
    est_glifo(cr, "engrenagem", x0 + 40, 42, 30, "#ffffff", 0.95); zona(x0 + 4, 6, 72, 72, Z_OPC);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.95); glifo_x(cr, x0 + 120, 42, 11); zona(x0 + 84, 6, 72, 72, Z_SAIR);
    /* trocar de câmera (só com duas ativas) */
    if (n_ativas() > 1) {
        cairo_set_source_rgba(cr, 1, 1, 1, 0.12); est_ret(cr, x0 + 16, 96, LAT - 32, 70, 14); cairo_fill(cr);
        cairo_set_source_rgb(cr, 1, 1, 1); glifo_troca(cr, cx, 120);
        est_texto(cr, _(NOME[atual]), cx, 156, 12, 0, 1, LAT - 40);
        zona(x0 + 10, 90, LAT - 20, 82, Z_TROCA);
    }
    /* disparo */
    double fy = H / 2.0 + 10; int pode = previa_visivel() && tem_quadro;
    cairo_set_source_rgba(cr, 1, 1, 1, pode ? 1 : 0.3); cairo_set_line_width(cr, 5); cairo_new_path(cr); cairo_arc(cr, cx, fy, 44, 0, 2 * M_PI); cairo_stroke(cr);
    cairo_arc(cr, cx, fy, 35, 0, 2 * M_PI); cairo_fill(cr);
    zona(x0 + 8, fy - 62, LAT - 16, 124, Z_FOTO);
    /* aviso curto ("Foto salva") */
    if (*aviso && agora() < aviso_ate) { cairo_set_source_rgb(cr, 1, 1, 1); est_texto(cr, aviso, cx, fy + 70, 13, 1, 1, LAT - 12); }
    /* galeria: miniatura da última foto */
    double gx = x0 + (LAT - MW) / 2.0, gy = H - MH - 18;
    cairo_save(cr); est_ret(cr, gx, gy, MW, MH, 10); cairo_clip(cr);
    if (mini && *ult_foto) { cairo_set_source_surface(cr, mini, gx, gy); cairo_paint(cr); }
    else { cairo_set_source_rgba(cr, 1, 1, 1, 0.12); cairo_paint(cr); est_glifo(cr, "imagem", gx + MW / 2.0, gy + MH / 2.0, 34, "#ffffff", 0.8); }
    cairo_restore(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.8); cairo_set_line_width(cr, 2); est_ret(cr, gx, gy, MW, MH, 10); cairo_stroke(cr);
    zona(gx - 10, gy - 14, MW + 20, MH + 26, Z_GAL);
fim:
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}

/* ---------- estado: liga a câmera só quando dá para ver ---------- */
static int le_bl_power(void) {   /* 1 = tela acesa; sem backlight (notebook) = acesa */
    static char arq[300]; static int procurado;
    if (!procurado) { procurado = 1; DIR *dp = opendir("/sys/class/backlight"); struct dirent *e;
        if (dp) { while ((e = readdir(dp))) if (e->d_name[0] != '.') { snprintf(arq, sizeof arq, "/sys/class/backlight/%s/bl_power", e->d_name); break; } closedir(dp); } }
    if (!*arq) return 1;
    int fd = open(arq, O_RDONLY | O_CLOEXEC); if (fd < 0) return 1;
    char b[8] = ""; ssize_t n = read(fd, b, sizeof b - 1); close(fd);
    return n <= 0 || atoi(b) == 0;
}
static void atualiza_estado(void) {
    int quer = mapeada && visivel && tela_acesa && !opcoes && atual >= 0 && !*erro;
    if (quer && vfd < 0) { if (cam_abre(atual) == 0) { layout(); } desenha(); }
    else if (!quer && vfd >= 0) { cam_fecha(); layout(); desenha(); }
}
static void troca_camera(int k) {
    cam_fecha(); erro[0] = 0; atual = k; cfg_grava("atual", CHAVE[k]); layout(); atualiza_estado(); desenha();
}
static void tira_foto(void) {
    if (vfd < 0 || !tem_quadro) return;
    char arq[300];
    if (nova_foto(arq, sizeof arq) == 0) {
        snprintf(ult_foto, sizeof ult_foto, "%s", arq); mini_do_quadro(); flash = 1; desenha_previa();
        snprintf(aviso, sizeof aviso, "%s", _("Foto salva"));
    } else snprintf(aviso, sizeof aviso, "%s", _("Não consegui salvar a foto"));
    aviso_ate = agora() + 2.5; desenha();
}
static void abre_galeria(void) {
    char c[600];
    if (*ult_foto && access(ult_foto, F_OK) == 0) snprintf(c, sizeof c, "abrir '%s'", ult_foto);
    else { const char *h = getenv("HOME"); snprintf(c, sizeof c, "arquivos '%s/Imagens'", h ? h : "/root"); }
    est_executa(c);
}
static void toque(int z) {
    if (opcoes) {
        if (z == Z_VOLTA) { opcoes = 0; detecta(); erro[0] = 0; layout(); atualiza_estado(); }
        else if (z == Z_TOG || z == Z_TOG + 1) { int k = z - Z_TOG; cfg_grava(CHAVE[k], cfg_int(CHAVE[k], 1) ? "0" : "1"); }
        else if (z == Z_ESPELHO) { espelhar = !espelhar; cfg_grava("espelhar", espelhar ? "1" : "0"); }
        desenha(); return;
    }
    if (z == Z_OPC) { opcoes = 1; cam_fecha(); layout(); desenha(); }
    else if (z == Z_TROCA && n_ativas() > 1) troca_camera(!atual);
    else if (z == Z_FOTO) tira_foto();
    else if (z == Z_GAL) abre_galeria();
}

/* ---------- modo de teste sem X ---------- */
static int teste_foto(const char *arq) {
    detecta();
    for (int k = 0; k < 2; k++) printf("%s: %s %s %s\n", CHAVE[k], cams[k].achou ? cams[k].dev : "-", cams[k].card, cams[k].ativa ? "(ativa)" : "(desativada)");
    if (atual < 0) { printf("Nenhuma câmera encontrada\n"); return 1; }
    if (cam_abre(atual)) { printf("erro: %s\n", erro); return 1; }
    char f4[5] = {fourcc & 255, fourcc >> 8 & 255, fourcc >> 16 & 255, fourcc >> 24 & 255, 0};
    printf("formato %s %dx%d, bytesperline %u/%u/%u, %d buffers, %s\n", f4, FW, FH, bpl[0], bpl[1], bpl[2], nbuf, mplane ? "multiplanar" : "plano único");
    double t0 = agora();
    while (quadros < 20 && agora() - t0 < 10) {
        fd_set fs; FD_ZERO(&fs); FD_SET(vfd, &fs); struct timeval tv = {1, 0};
        if (select(vfd + 1, &fs, NULL, NULL, &tv) > 0) novo_quadro();
    }
    printf("%d quadros em %.2f s\n", quadros, agora() - t0);
    if (!quadros) { cam_fecha(); printf("erro: nenhum quadro chegou\n"); return 1; }
    char a[300];
    int r = arq ? salva_jpeg(arq) : nova_foto(a, sizeof a);
    printf("%s %s\n", r ? "falhou:" : "foto:", arq ? arq : a);
    cam_fecha(); return r != 0;
}

int main(int argc, char **argv) {
    const char *h = getenv("HOME"); char pasta[256]; snprintf(pasta, sizeof pasta, "%s/.estacao", h ? h : "/root");
    mkdir_p(pasta); snprintf(arq_cfg, sizeof arq_cfg, "%s/camera.conf", pasta);
    EST_TEXTO_RESPONSIVO = 1;   /* F6b (24/12): rótulos com limite abreviam / "…" em vez de encolher sem fim */
    if (argc > 1 && !strcmp(argv[1], "--teste-foto")) return teste_foto(argc > 2 ? argv[2] : NULL);
    if (getenv("CAMERA_TELA") && getenv("CAMERA_PNG")) {   /* prévia sem X/V4L2/EGL (F6b): câmeras fictícias */
        const char *t = getenv("CAMERA_TELA"); arq_cfg[0] = 0;   /* não lê o camera.conf de verdade */
        tema_carrega(); idioma_inicia("camera");
        if (getenv("CAMERA_W")) W = atoi(getenv("CAMERA_W"));
        if (getenv("CAMERA_H")) H = atoi(getenv("CAMERA_H"));
        memset(cams, 0, sizeof cams);
        if (strcmp(t, "sem")) {
            snprintf(cams[TRAS].dev, sizeof cams[TRAS].dev, "/dev/video1"); snprintf(cams[TRAS].card, sizeof cams[TRAS].card, "sun4i-csi gc0308 (traseira, flat 24 pinos)");
            snprintf(cams[DIANT].dev, sizeof cams[DIANT].dev, "/dev/video0"); snprintf(cams[DIANT].card, sizeof cams[DIANT].card, "USB 2.0 Camera: HD Webcam frontal");
            cams[TRAS].achou = cams[DIANT].achou = 1;
            cams[TRAS].ativa = cams[DIANT].ativa = strcmp(t, "inativa") != 0;
        }
        atual = cams[DIANT].ativa ? DIANT : -1;
        if (!strcmp(t, "duas")) snprintf(erro, sizeof erro, "%s", "VIDIOC_STREAMON: Input/output error (o sensor não respondeu no barramento I2C)");
        opcoes = !strcmp(t, "opcoes");
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        desenha(); cairo_surface_write_to_png(sup, getenv("CAMERA_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega(); idioma_inicia("camera");   /* antes de qualquer desenho (armadilha de 08/12) */
    if (est_ja_aberto(d, "camera")) return 0;
    detecta(); acha_ultima_foto(); if (*ult_foto) mini_do_arquivo(ult_foto);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    const char *ja = getenv("CAMERA_JANELA"); int janela = ja && *ja == '1';
    if (janela) { W = 800; H = 480; }
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Câmera"), "camera");
    if (!janela) {   /* tela cheia, como vídeo e jogos */
        Atom st = XInternAtom(d, "_NET_WM_STATE", False), fs = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
        XChangeProperty(d, win, st, XA_ATOM, 32, PropModeReplace, (unsigned char *)&fs, 1);
    }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask | VisibilityChangeMask);
    vwin = XCreateSimpleWindow(d, win, 0, 0, PW, PH, 0, 0, BlackPixel(d, scr));
    XSelectInput(d, vwin, ExposureMask);
    XMapRaised(d, win); XSync(d, False);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    gl_ok = inicia_gl() == 0;
    if (!gl_ok) { fprintf(stderr, "camera: EGL/GLES indisponível\n"); snprintf(erro, sizeof erro, "%s", _("Sem OpenGL ES: não dá para mostrar a imagem")); }
    { const char *op = getenv("CAMERA_OPCOES"); opcoes = op && *op == '1'; }
    layout(); atualiza_estado(); desenha();
    const char *s1 = getenv("CAMERA_SAI"), *s2 = getenv("CAMERA_FOTO");
    double t_ini = agora(), t_sai = s1 ? atof(s1) : 0, t_foto = s2 ? atof(s2) : 0, t_bl = 0;
    XEvent e;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); int xf = ConnectionNumber(d), mx = xf; FD_SET(xf, &fs);
            if (vfd >= 0) { FD_SET(vfd, &fs); if (vfd > mx) mx = vfd; }
            struct timeval tv = {1, 0};
            int r = select(mx + 1, &fs, NULL, NULL, &tv);
            if (r > 0 && vfd >= 0 && FD_ISSET(vfd, &fs) && novo_quadro()) {
                desenha_previa();
                if (quadros == 1) desenha();   /* habilita o disparo */
            }
            double t = agora();
            if (t - t_bl >= 1) {   /* 1x/s, sem processo: tela apagada? aviso vencido? */
                t_bl = t; int ac = le_bl_power(); if (ac != tela_acesa) { tela_acesa = ac; atualiza_estado(); }
                if (*aviso && t >= aviso_ate) { aviso[0] = 0; desenha(); }
            }
            if (t_foto > 0 && t - t_ini >= t_foto) { t_foto = 0; tira_foto(); }
            if (t_sai > 0 && t - t_ini >= t_sai) goto sai;
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        switch (e.type) {
        case Expose: if (e.xexpose.count == 0) { if (e.xany.window == win) desenha(); else desenha_previa(); } break;
        case ConfigureNotify:
            if (e.xany.window == win && (e.xconfigure.width != W || e.xconfigure.height != H)) {
                W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); layout(); desenha();
            }
            break;
        case MapNotify: if (e.xany.window == win) { mapeada = 1; atualiza_estado(); } break;
        case UnmapNotify: if (e.xany.window == win) { mapeada = 0; atualiza_estado(); } break;
        case VisibilityNotify:
            if (e.xany.window == win) { visivel = e.xvisibility.state != VisibilityFullyObscured; atualiza_estado(); }
            break;
        case KeyPress: {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XK_Escape) { if (opcoes) toque(Z_VOLTA); else goto sai; }
            else if (k == XK_space || k == XK_Return) tira_foto();
            break; }
        case ButtonPress:
            if (e.xbutton.button == 1 && e.xany.window == win) { alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
            break;
        case ButtonRelease:
            if (e.xbutton.button == 1 && e.xany.window == win) {
                int z = zona_em(e.xbutton.x, e.xbutton.y);
                if (z >= 0 && z == alvo) { if (!opcoes && z == Z_SAIR) goto sai; toque(z); } else desenha();
                alvo = -1;
            }
            break;
        }
    }
sai:
    { const char *png = getenv("CAMERA_PNG"); if (png) cairo_surface_write_to_png(sup, png); }   /* teste: retrato da janela */
    cam_fecha();
    if (edpy != EGL_NO_DISPLAY) { eglMakeCurrent(edpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT); eglTerminate(edpy); }
    return 0;
}
