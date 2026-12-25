/*
 * videos 2.0: player de vídeo touch da Estação A13 com decodificação no HARDWARE.
 *   videos ARQUIVO      (sem arquivo: abre o Arquivos em /root/Videos)
 * - O VPU do A13 (cedrus, plugin v4l2codecs do GStreamer) decodifica H.264, VP8 e MPEG-2.
 * - O VPU entrega quadros NV12 "ladrilhados" (blocos 32x32, NV12_32L32) que a GPU não aceita e que
 *   o videoconvert desembaralha devagar demais (24 s para 10 s de vídeo, 27/11). Aqui: parsebin +
 *   decodificador escolhido pelo tipo do fluxo; o app recebe os quadros (fakesink handoff).
 * - videos 3.0 (15/12): a CPU não desladrilha mais. O buffer ladrilhado vira textura "um ladrilho por
 *   linha" (1024 bytes = 32x32 de Y; UV em pares) e a GPU (Mali-400, GLES2 pelo lima) desladrilha e
 *   converte YUV->RGB num shader (passo 1, resolução nativa, num FBO); o passo 2 escala com filtro
 *   linear para a janela. Zero cópia: o dmabuf do VPU é importado como textura (EGL_EXT_image_dma_buf_import,
 *   R8/GR88 linear); se o EGL recusar, sobe o buffer ladrilhado cru com glTexSubImage2D (1 cópia).
 *   Uma sonda no fakesink anuncia GstVideoMeta: sem isso o v4l2slh264dec COPIA cada quadro para memória comum.
 *   VIDEOS_STATS=1 imprime quadros/s e o custo por quadro; VIDEOS_ZC=0 desliga a importação zero cópia.
 * - Outros formatos (sem VPU) chegam em I420/NV12 pelo gst-libav (software).
 * - videos 3.1 (17/12, Brisa YT): `videos --rede URL [TÍTULO]` toca um fluxo HTTP (Matroska ao vivo do servidor
 *   Brisa YT: H.264 + AAC já no tamanho certo). Token em BRISA_YT_TOKEN (cabeçalho X-YT-Token). Sem souphttpsrc
 *   (libsoup pesaria): o app abre o socket, lê o cabeçalho e entrega o fd ao fdsrc. Pular = novo pedido com &t=.
 *   `videos --rede URL TÍTULO INÍCIO_S`; a posição vai para /tmp/videos-rede.pos (URL, pos, dur) a cada 10 s e ao sair.
 *   VIDEOS_SW=1: decodifica na CPU (sem o VPU).
 * - Tela: vídeo em cima; barra com ▶/⏸, progresso (tocar = pular), tempo, tela cheia, ✕.
 *   Tocar no vídeo mostra/esconde a barra. Mostra se a decodificação é hardware ou software.
 * - 3.3 (24/12, F6b do docs/36): janela estreita (retrato, sobretudo com o Brisa YT) = barra em DUAS fileiras
 *   (tempo | progresso | duração em cima; ▶, velocidade, legenda, tela cheia, ✕ embaixo); antes o progresso ficava com
 *   largura 0. A paisagem continua igual. Prévia sem X/GStreamer: VIDEOS_PNG=arq VIDEOS_W/_H VIDEOS_TELA=arquivo|rede|vivo.
 */
#include <signal.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <gst/gst.h>
#include <gst/video/video.h>
#include <gst/allocators/gstdmabuf.h>
#include <linux/dma-buf.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>
#include "estacao.h"

#define BARRA1 78    /* barra de uma fileira (paisagem) */
#define BARRA2 128   /* duas fileiras (janela estreita) */
static Display *d; static Window win, vwin; static int W = 800, H = 480, scr, VW = 800, VH = 402;
static cairo_surface_t *sup; static cairo_t *cr;
static GstElement *pipe_; static int tocando, mostra_barra = 1, tela_cheia, fim, hw = -1;
static gint64 pos_ns, dur_ns; static char msg[200], nome[256];
static char rede_url[600]; static int rede_fd = -1; static gint64 base_ns;   /* --rede: posição = base + do fluxo */
static const char *arquivo; static int rede_inicio;
/* 3.2 (18/12): velocidade e legenda do Brisa YT, feitas no servidor (parâmetros v= e leg= da URL). A posição mostrada
   é a do vídeo original: tempo da fonte = início + tempo tocado × velocidade. */
static double rede_vel = 1.0; static int rede_vivo;   /* X-AoVivo: transmissão ao vivo (sem velocidade, legenda nem pulo) */
static const char *VEL_URL[5] = {"0.75", "1", "1.25", "1.5", "2"}, *VEL_TXT[5] = {"0,75×", "1×", "1,25×", "1,5×", "2×"};
static const char *LEG_URL[4] = {"", "pt", "en", "pt-auto"}, *LEG_TXT[4] = {"CC", "CC pt", "CC en", "CC tr"};
static void url_param(const char *chave, char *val, size_t n) {   /* lê ?chave=valor da URL */
    char k[16]; snprintf(k, sizeof k, "%s=", chave); val[0] = 0;
    for (const char *p = strchr(rede_url, '?'); p; p = strchr(p + 1, '&'))
        if (!strncmp(p + 1, k, strlen(k))) { snprintf(val, n, "%.*s", (int)strcspn(p + 1 + strlen(k), "&"), p + 1 + strlen(k)); return; }
}
static void url_troca(const char *chave, const char *val) {   /* troca (ou põe) ?chave=valor na URL */
    char nova[600], k[16]; snprintf(k, sizeof k, "%s=", chave);
    char *q = strchr(rede_url, '?'); size_t base = q ? (size_t)(q - rede_url) : strlen(rede_url);
    snprintf(nova, sizeof nova, "%.*s", (int)base, rede_url);
    char sep = '?';
    for (char *p = q; p && *p; ) {
        char *f = strchr(p + 1, '&'); size_t l = f ? (size_t)(f - p - 1) : strlen(p + 1);
        if (l && strncmp(p + 1, k, strlen(k))) { size_t t = strlen(nova); snprintf(nova + t, sizeof nova - t, "%c%.*s", sep, (int)l, p + 1); sep = '&'; }
        p = f;
    }
    size_t t = strlen(nova); snprintf(nova + t, sizeof nova - t, "%c%s%s", sep, k, val);
    snprintf(rede_url, sizeof rede_url, "%s", nova);
}
static int idx_de(const char **lista, int n, const char *v, int padrao) { for (int i = 0; i < n; i++) if (!strcmp(lista[i], v)) return i; return padrao; }
/* EGL/GLES */
static EGLDisplay edpy; static EGLSurface esurf; static EGLContext ectx;
static GLuint prog, tex_y, tex_uv, sw_y, sw_uv, vbo; static GLint loc_pos, loc_tc, loc_ty, loc_tuv;
static unsigned char *buf_y, *buf_uv; static int fw, fh, tem_quadro;
/* caminho ladrilhado (VPU): passo 1 = desladrilha + YUV->RGB no FBO; passo 2 = escala na janela */
static GLuint prog_lad, prog_rgb, fbo, tex_rgb; static int fbo_w, fbo_h, modo_lad;
static GLint ll_ty, ll_tuv, ll_tx, ll_ihy, ll_ihuv, ll_kuv, ll_vm, ll_pos, lr_t, lr_pos, lr_tc;
static int zc = -1;   /* importação de dmabuf: -1 = não testada, 0 = indisponível, 1 = em uso */
static PFNEGLCREATEIMAGEKHRPROC p_criaimg; static PFNEGLDESTROYIMAGEKHRPROC p_apagaimg;
static PFNGLEGLIMAGETARGETTEXTURE2DOESPROC p_img2tex;
static gint64 ult_quadro; static int tot_rec;   /* diagnóstico de travamento (VIDEOS_STATS) */
static int stats; static gint64 st_t0, st_us, st_cp, st_up, st_dr, st_sw, st_g1; static int st_n, st_rec, st_desc;
/* cópia (plano B): buffer intermediário com cache + anel de 3 pares de texturas (o lima não espera a GPU) */
#define ANEL 3
static GLuint lin_y[ANEL], lin_uv[ANEL]; static int lin_w[ANEL], lin_h[ANEL], lin_i; static unsigned char *cpu_y, *cpu_uv, *rasc; static size_t cpu_tam, rasc_tam;
static int gpu_lad;   /* VIDEOS_GPU=1: desladrilhar no shader (79 ms/quadro de GPU em 480p no Mali-400: só para teste) */
static GLuint anel_y[ANEL], anel_uv[ANEL]; static int anel_hy[ANEL], anel_huv[ANEL], anel_i; static unsigned char *stg; static size_t stg_tam;

static void prioriza_hardware(void) {   /* decodificadores do VPU primeiro na escolha do playbin */
    const char *dec[] = {"v4l2slh264dec", "v4l2slvp8dec", "v4l2slmpeg2dec"};
    for (unsigned i = 0; i < 3; i++) {
        GstPluginFeature *f = gst_registry_lookup_feature(gst_registry_get(), dec[i]);
        if (f) { gst_plugin_feature_set_rank(f, GST_RANK_PRIMARY + 100); gst_object_unref(f); }
    }
}
/* ---- GLES: textura Y (LUMINANCE) + UV (LUMINANCE_ALPHA) -> RGB no shader (BT.601) ---- */
static const char *VS = "attribute vec2 p; attribute vec2 t; varying vec2 v; void main(){ v=t; gl_Position=vec4(p,0.0,1.0); }";
static const char *FS =
    "precision mediump float; varying vec2 v; uniform sampler2D ty; uniform sampler2D tuv;\n"
    "void main(){ float y=1.1643*(texture2D(ty,v).r-0.0625); vec2 c=texture2D(tuv,v).ra-0.5;\n"
    " gl_FragColor=vec4(y+1.5958*c.y, y-0.39173*c.x-0.8129*c.y, y+2.017*c.x, 1.0); }";
/* Passo 1 (NV12_32L32 -> RGB, 1 fragmento = 1 pixel do vídeo). Texturas "um ladrilho por linha":
   Y = 1024 x (ladrilhos), byte (ix,iy) do ladrilho na coluna iy*32+ix; UV = 512 pares x (ladrilhos de croma).
   Mali-400 só tem mediump (fp16) no fragmento: todos os inteiros ficam < 2048 e as coordenadas
   (2k+1)/2048 são exatas; por isso o passo 1 exige largura <= 1024 e <= 512 linhas de ladrilho. */
static const char *FS_LAD =
    "precision mediump float; uniform sampler2D ty; uniform sampler2D tuv;\n"
    "uniform float tx; uniform float ihy; uniform float ihuv; uniform float kuv; uniform vec4 vm;\n"
    "void main(){ vec2 p=floor(gl_FragCoord.xy);\n"
    " vec2 t=floor(p/32.0); vec2 i=p-t*32.0;\n"
    " float y=texture2D(ty, vec2((i.y*32.0+i.x+0.5)/1024.0, (t.y*tx+t.x+0.5)*ihy)).r;\n"
    /* par UV: o ladrilho de croma sai do de luma (ct.x = t.x, ct.y = t.y/2) -> menos instruções por pixel */
    " vec2 ct=vec2(t.x, floor(t.y*0.5)); vec2 ci=vec2(floor(i.x*0.5), floor(p.y*0.5)-ct.y*32.0);\n"
    " vec4 uv=texture2D(tuv, vec2((ci.y*16.0+ci.x+0.5)/512.0, (ct.y*tx+ct.x+kuv+0.5)*ihuv));\n"
    " float u=uv.r-0.5; float v=dot(uv,vm)-0.5; y=1.1643*(y-0.0625);\n"
    " gl_FragColor=vec4(y+1.5958*v, y-0.39173*u-0.8129*v, y+2.017*u, 1.0); }";
static const char *VS_LAD = "attribute vec2 p; void main(){ gl_Position=vec4(p,0.0,1.0); }";
static const char *FS_RGB = "precision mediump float; varying vec2 v; uniform sampler2D img; void main(){ gl_FragColor=texture2D(img,v); }";
static GLuint shader(GLenum t, const char *src) {
    GLuint s = glCreateShader(t); glShaderSource(s, 1, &src, NULL); glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char l[512]; glGetShaderInfoLog(s, sizeof l, NULL, l); fprintf(stderr, "shader: %s\n", l); }
    return s;
}
static int inicia_gl(void) {
    edpy = eglGetDisplay((EGLNativeDisplayType)d);
    if (edpy == EGL_NO_DISPLAY || !eglInitialize(edpy, NULL, NULL)) return -1;
    EGLint at[] = {EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_NONE};
    EGLConfig cfg; EGLint n; if (!eglChooseConfig(edpy, at, &cfg, 1, &n) || n < 1) return -1;
    esurf = eglCreateWindowSurface(edpy, cfg, (EGLNativeWindowType)vwin, NULL);
    EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    ectx = eglCreateContext(edpy, cfg, EGL_NO_CONTEXT, ca);
    if (esurf == EGL_NO_SURFACE || ectx == EGL_NO_CONTEXT || !eglMakeCurrent(edpy, esurf, esurf, ectx)) return -1;
    prog = glCreateProgram(); glAttachShader(prog, shader(GL_VERTEX_SHADER, VS)); glAttachShader(prog, shader(GL_FRAGMENT_SHADER, FS));
    glLinkProgram(prog); glUseProgram(prog);
    loc_pos = glGetAttribLocation(prog, "p"); loc_tc = glGetAttribLocation(prog, "t");
    loc_ty = glGetUniformLocation(prog, "ty"); loc_tuv = glGetUniformLocation(prog, "tuv");
    GLuint t[2]; glGenTextures(2, t); tex_y = sw_y = t[0]; tex_uv = sw_uv = t[1];
    for (int i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, t[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glGenBuffers(1, &vbo); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    /* Swap sem esperar o vblank (16/12): com intervalo 1, o eglSwapBuffers no X (DRI + glamor) somava vblanks e
       o ciclo passava de 41 ms -> o handoff descartava 1 de cada 2 quadros (12 q/s em vídeo de 24). VIDEOS_VSYNC=1 volta. */
    { const char *vs = getenv("VIDEOS_VSYNC"); eglSwapInterval(edpy, vs && *vs == '1' ? 1 : 0); }
    /* programas do caminho ladrilhado */
    prog_lad = glCreateProgram(); glAttachShader(prog_lad, shader(GL_VERTEX_SHADER, VS_LAD)); glAttachShader(prog_lad, shader(GL_FRAGMENT_SHADER, FS_LAD));
    glLinkProgram(prog_lad);
    GLint ok = 0; glGetProgramiv(prog_lad, GL_LINK_STATUS, &ok); if (!ok) { fprintf(stderr, "videos: shader de desladrilhar falhou\n"); prog_lad = 0; }
    if (prog_lad) {
        ll_ty = glGetUniformLocation(prog_lad, "ty"); ll_tuv = glGetUniformLocation(prog_lad, "tuv"); ll_tx = glGetUniformLocation(prog_lad, "tx");
        ll_ihy = glGetUniformLocation(prog_lad, "ihy"); ll_ihuv = glGetUniformLocation(prog_lad, "ihuv"); ll_vm = glGetUniformLocation(prog_lad, "vm"); ll_kuv = glGetUniformLocation(prog_lad, "kuv");
        ll_pos = glGetAttribLocation(prog_lad, "p");
    }
    prog_rgb = glCreateProgram(); glAttachShader(prog_rgb, shader(GL_VERTEX_SHADER, VS)); glAttachShader(prog_rgb, shader(GL_FRAGMENT_SHADER, FS_RGB));
    glLinkProgram(prog_rgb); lr_t = glGetUniformLocation(prog_rgb, "img"); lr_pos = glGetAttribLocation(prog_rgb, "p"); lr_tc = glGetAttribLocation(prog_rgb, "t");
    glGenTextures(1, &tex_rgb); glBindTexture(GL_TEXTURE_2D, tex_rgb);   /* RGB do passo 1: escala com filtro linear */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &fbo);
    glGenTextures(ANEL, anel_y); glGenTextures(ANEL, anel_uv);
    glGenTextures(ANEL, lin_y); glGenTextures(ANEL, lin_uv);
    for (int i = 0; i < 2 * ANEL; i++) {   /* texturas lineares do desladrilhar na CPU: filtro linear (a escala é no shader simples) */
        glBindTexture(GL_TEXTURE_2D, i < ANEL ? lin_y[i] : lin_uv[i - ANEL]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    for (int i = 0; i < 2 * ANEL; i++) {
        glBindTexture(GL_TEXTURE_2D, i < ANEL ? anel_y[i] : anel_uv[i - ANEL]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    const char *ex = eglQueryString(edpy, EGL_EXTENSIONS); const char *zce = getenv("VIDEOS_ZC");
    if (ex && strstr(ex, "EGL_EXT_image_dma_buf_import") && !(zce && *zce == '0')) {
        p_criaimg = (PFNEGLCREATEIMAGEKHRPROC)eglGetProcAddress("eglCreateImageKHR");
        p_apagaimg = (PFNEGLDESTROYIMAGEKHRPROC)eglGetProcAddress("eglDestroyImageKHR");
        p_img2tex = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress("glEGLImageTargetTexture2DOES");
    }
    if (!p_criaimg || !p_apagaimg || !p_img2tex) zc = 0;
    return 0;
}
/* desenha o último quadro, ajustado à janela mantendo a proporção */
static gint64 t_desenho;   /* início do desenho (stats) */
static void troca(void) {
    gint64 a = stats ? g_get_monotonic_time() : 0;
    if (stats > 1) glFinish();   /* VIDEOS_STATS=2: separa o tempo da GPU do tempo do swap */
    gint64 b = stats ? g_get_monotonic_time() : 0;
    eglSwapBuffers(edpy, esurf);
    if (stats) { gint64 c = g_get_monotonic_time(); st_dr += b - t_desenho; st_sw += c - b; (void)a; }
}
static void desenha_video(void) {
    if (stats) t_desenho = g_get_monotonic_time();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, VW, VH); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    if (tem_quadro && fw > 0 && fh > 0) {
        double ej = (double)VW / VH, ev = (double)fw / fh, sx = 1, sy = 1;
        if (ev > ej) sy = ej / ev; else sx = ev / ej;
        GLfloat q[] = {-sx, -sy, 0, 1,  sx, -sy, 1, 1,  -sx, sy, 0, 0,  sx, sy, 1, 0};
        glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STREAM_DRAW);
        if (modo_lad) {   /* passo 2: o RGB do FBO, escalado com filtro linear (linha 0 do FBO = topo do vídeo) */
            glUseProgram(prog_rgb);
            glEnableVertexAttribArray(lr_pos); glVertexAttribPointer(lr_pos, 2, GL_FLOAT, GL_FALSE, 16, (void *)0);
            glEnableVertexAttribArray(lr_tc); glVertexAttribPointer(lr_tc, 2, GL_FLOAT, GL_FALSE, 16, (void *)8);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex_rgb); glUniform1i(lr_t, 0);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            troca();
            return;
        }
        glUseProgram(prog);
        glEnableVertexAttribArray(loc_pos); glVertexAttribPointer(loc_pos, 2, GL_FLOAT, GL_FALSE, 16, (void *)0);
        glEnableVertexAttribArray(loc_tc); glVertexAttribPointer(loc_tc, 2, GL_FLOAT, GL_FALSE, 16, (void *)8);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex_y); glUniform1i(loc_ty, 0);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, tex_uv); glUniform1i(loc_tuv, 1);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    troca();
}
/* NV12_32L32 -> NV12 linear na CPU: só a reserva para quadros grandes demais para o shader (> 1024 de largura) */
static void desladrilha(const unsigned char *src, int stride_tiles_x, unsigned char *dst, int w, int h) {
    for (int ty = 0; ty * 32 < h; ty++)
        for (int tx = 0; tx * 32 < w; tx++) {
            const unsigned char *t = src + ((size_t)ty * stride_tiles_x + tx) * 1024;
            int cw = w - tx * 32 < 32 ? w - tx * 32 : 32;
            for (int r = 0; r < 32 && ty * 32 + r < h; r++) memcpy(dst + (size_t)(ty * 32 + r) * w + tx * 32, t + r * 32, cw);
        }
}
/* geometria do quadro ladrilhado: ladrilhos por linha, linhas de ladrilho de Y e de UV, offsets dos planos */
typedef struct { int w, h, tx, ty, tyuv; gsize off[2]; } Lad;
static int lad_geom(GstBuffer *b, const GstVideoInfo *info, Lad *g) {
    g->w = GST_VIDEO_INFO_WIDTH(info); g->h = GST_VIDEO_INFO_HEIGHT(info);
    g->tx = (g->w + 31) / 32; g->ty = (g->h + 31) / 32; g->tyuv = (g->h / 2 + 31) / 32;
    g->off[0] = GST_VIDEO_INFO_PLANE_OFFSET(info, 0); g->off[1] = GST_VIDEO_INFO_PLANE_OFFSET(info, 1);
    GstVideoMeta *m = gst_buffer_get_video_meta(b);
    if (m && m->n_planes >= 2) {   /* o decodificador manda a geometria real (alinhamento do cedrus) */
        g->off[0] = m->offset[0]; g->off[1] = m->offset[1];
        int sx = GST_VIDEO_TILE_X_TILES(m->stride[0]), sy = GST_VIDEO_TILE_Y_TILES(m->stride[0]), uy = GST_VIDEO_TILE_Y_TILES(m->stride[1]);
        if (sx > 0) g->tx = sx;
        if (sy > 0) g->ty = sy;
        if (uy > 0) g->tyuv = uy;
    }
    return g->w <= 1024 && g->tx * g->ty <= 512 && g->tx * g->tyuv <= 512;   /* limites do fp16 no shader */
}
/* quadro chega pelo "handoff" do fakesink (thread do GStreamer).
   - NV12_32L32 (VPU): só guarda uma referência; a thread principal entrega o buffer à GPU.
   - NV12/I420 (software): copia para o buffer de preparo, como antes.
   (appsink/decodebin quebravam a negociação de memória do decodificador do VPU, 27/11) */
static GMutex trava; static unsigned char *prep_y, *prep_uv; static int pw, ph, prep_novo;
static GstBuffer *pend_buf, *atual_buf; static GstVideoInfo pend_info;
static int acorda[2] = {-1, -1};   /* o handoff acorda o laço principal na hora (antes: até 8 ms no select) */
static void avisa_quadro(void) { if (acorda[1] >= 0) { char c = 1; if (write(acorda[1], &c, 1) < 0) {} } }
static void handoff(GstElement *fs, GstBuffer *b, GstPad *pad, gpointer u) {
    (void)fs; (void)u;
    GstCaps *caps = gst_pad_get_current_caps(pad); if (!caps) return;
    GstVideoInfo info; GstVideoFrame f; int ok = gst_video_info_from_caps(&info, caps); gst_caps_unref(caps);
    if (!ok) return;
    int w = GST_VIDEO_INFO_WIDTH(&info), h = GST_VIDEO_INFO_HEIGHT(&info); GstVideoFormat fmt = GST_VIDEO_INFO_FORMAT(&info);
    if (hw < 0) hw = fmt == GST_VIDEO_FORMAT_NV12_32L32;
    if (fmt == GST_VIDEO_FORMAT_NV12_32L32) {   /* só guarda a referência: o trabalho é feito só no quadro exibido */
        {
            g_mutex_lock(&trava);
            st_rec++; tot_rec++;
            if (pend_buf) { gst_buffer_unref(pend_buf); st_desc++; }   /* a tela não acompanhou: descarta o quadro anterior */
            pend_buf = gst_buffer_ref(b); pend_info = info; prep_novo = 1;
            g_mutex_unlock(&trava);
            avisa_quadro();
            return;
        }
    }
    if (!gst_video_frame_map(&f, &info, b, GST_MAP_READ)) return;
    g_mutex_lock(&trava);
    if (w != pw || h != ph || !prep_y) { free(prep_y); free(prep_uv); pw = w; ph = h; prep_y = malloc((size_t)w * h); prep_uv = malloc((size_t)w * ((h + 1) / 2)); }
    if (fmt == GST_VIDEO_FORMAT_NV12_32L32) {
        int tx = (w + 31) / 32;
        desladrilha(GST_VIDEO_FRAME_PLANE_DATA(&f, 0), tx, prep_y, w, h);
        desladrilha(GST_VIDEO_FRAME_PLANE_DATA(&f, 1), tx, prep_uv, w, (h + 1) / 2);
    } else if (fmt == GST_VIDEO_FORMAT_NV12) {
        for (int r = 0; r < h; r++) memcpy(prep_y + (size_t)r * w, (unsigned char *)GST_VIDEO_FRAME_PLANE_DATA(&f, 0) + (size_t)r * GST_VIDEO_FRAME_PLANE_STRIDE(&f, 0), w);
        for (int r = 0; r < (h + 1) / 2; r++) memcpy(prep_uv + (size_t)r * w, (unsigned char *)GST_VIDEO_FRAME_PLANE_DATA(&f, 1) + (size_t)r * GST_VIDEO_FRAME_PLANE_STRIDE(&f, 1), w);
    } else {   /* I420: U e V intercalados em UV */
        for (int r = 0; r < h; r++) memcpy(prep_y + (size_t)r * w, (unsigned char *)GST_VIDEO_FRAME_PLANE_DATA(&f, 0) + (size_t)r * GST_VIDEO_FRAME_PLANE_STRIDE(&f, 0), w);
        unsigned char *uu = GST_VIDEO_FRAME_PLANE_DATA(&f, 1), *vv = GST_VIDEO_FRAME_PLANE_DATA(&f, 2);
        int su = GST_VIDEO_FRAME_PLANE_STRIDE(&f, 1), sv = GST_VIDEO_FRAME_PLANE_STRIDE(&f, 2);
        for (int r = 0; r < (h + 1) / 2; r++) for (int c = 0; c < w / 2; c++) { prep_uv[(size_t)r * w + 2 * c] = uu[r * su + c]; prep_uv[(size_t)r * w + 2 * c + 1] = vv[r * sv + c]; }
    }
    if (pend_buf) { gst_buffer_unref(pend_buf); pend_buf = NULL; }
    prep_novo = 1;
    g_mutex_unlock(&trava);
    gst_video_frame_unmap(&f);
    avisa_quadro();
}
/* Sem GstVideoMeta no allocation query o v4l2slh264dec copia cada quadro para memória comum
   ("GstVideoMeta support required, copying frames"): a sonda anuncia o suporte no lugar do fakesink. */
static GstPadProbeReturn sonda_alocacao(GstPad *pad, GstPadProbeInfo *pi, gpointer u) {
    (void)pad; (void)u;
    GstQuery *q = GST_PAD_PROBE_INFO_QUERY(pi);
    if (GST_QUERY_TYPE(q) == GST_QUERY_ALLOCATION) {
        gst_query_add_allocation_meta(q, GST_VIDEO_META_API_TYPE, NULL);
        /* o app segura até 2 quadros (o exibido + o pendente): pede folga ao pool do decodificador
           (v4l2slh264dec: buffers = DPB + max(2, min) + 4) */
        if (gst_query_get_n_allocation_pools(q) == 0) gst_query_add_allocation_pool(q, NULL, 0, 4, 0);
    }
    return GST_PAD_PROBE_OK;
}
/* ---- importação zero cópia: cache de EGLImage por memória do pool do decodificador ---- */
#define FOURCC(a, b, c, d) ((EGLint)((a) | ((b) << 8) | ((c) << 16) | ((unsigned)(d) << 24)))
/* SEM gst_memory_ref: a memória do v4l2codecs só volta ao pool quando o refcount zera (dispose do alocador);
   segurar a ref no cache esgotava o pool e o vídeo congelava no 1º quadro (3.0-7, 15/12). Identidade = ponteiro
   + fd + inode do dmabuf (o EGLImage tem a sua própria importação, então nunca aponta para memória liberada). */
typedef struct { GstMemory *mem; int fd; ino_t ino; Lad g; EGLImageKHR iy, iuv; GLuint ty, tuv; } Img;
static Img cache[12]; static int ncache;
static void cache_limpa(void) {
    for (int i = 0; i < ncache; i++) {
        glDeleteTextures(1, &cache[i].ty); glDeleteTextures(1, &cache[i].tuv);
        p_apagaimg(edpy, cache[i].iy); p_apagaimg(edpy, cache[i].iuv);
    }
    ncache = 0;
}
static GLuint tex_nearest(void) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
/* O lima arredonda a altura de uma imagem importada para múltiplo de 16 linhas e exige que pitch x altura
   caiba no BO a partir do offset (lima_resource_from_handle). Ex. 854x480: UV = 216 linhas de 1024 -> 224, e
   o BO (sizeimage 635904, 638976 com a página) só tem 224256 bytes depois do UV: "imported bo size is smaller".
   Solução: a imagem do UV começa kuv linhas ANTES (dentro do Y) e termina exatamente no fim do plano; o shader
   soma kuv. O Y (altura arredondada) avança sobre o UV, que vem logo depois. */
#define A16(n) (((n) + 15) & ~15)
static int kuv_de(const Lad *g) { return (16 - (g->tx * g->tyuv) % 16) % 16; }
static Img *importa(GstBuffer *b, const Lad *g) {
    if (gst_buffer_n_memory(b) != 1) return NULL;
    GstMemory *m = gst_buffer_peek_memory(b, 0);
    if (!gst_is_dmabuf_memory(m)) return NULL;
    int fd = gst_dmabuf_memory_get_fd(m);
    struct stat st; if (fstat(fd, &st)) return NULL;
    for (int i = 0; i < ncache; i++)
        if (cache[i].mem == m && cache[i].fd == fd && cache[i].ino == st.st_ino && !memcmp(&cache[i].g, g, sizeof *g)) return &cache[i];
    if (ncache == (int)(sizeof cache / sizeof cache[0])) cache_limpa();
    int hy = A16(g->tx * g->ty), k = kuv_de(g), huv = g->tx * g->tyuv + k;
    gsize o_y = m->offset + g->off[0], o_uv = m->offset + g->off[1] - (gsize)k * 1024;
    if (g->off[1] < (gsize)k * 1024 || g->off[1] - (gsize)k * 1024 < g->off[0] ||
        o_y + (gsize)hy * 1024 > m->maxsize || o_uv + (gsize)huv * 1024 > m->maxsize) {
        fprintf(stderr, "videos: geometria do quadro não cabe na importação (%dx%d); uso a cópia\n", g->w, g->h);
        return NULL;
    }
    EGLint ay[] = {EGL_WIDTH, 1024, EGL_HEIGHT, hy, EGL_LINUX_DRM_FOURCC_EXT, FOURCC('R', '8', ' ', ' '),
                   EGL_DMA_BUF_PLANE0_FD_EXT, fd, EGL_DMA_BUF_PLANE0_OFFSET_EXT, (EGLint)o_y,
                   EGL_DMA_BUF_PLANE0_PITCH_EXT, 1024, EGL_NONE};
    EGLint auv[] = {EGL_WIDTH, 512, EGL_HEIGHT, huv, EGL_LINUX_DRM_FOURCC_EXT, FOURCC('G', 'R', '8', '8'),
                    EGL_DMA_BUF_PLANE0_FD_EXT, fd, EGL_DMA_BUF_PLANE0_OFFSET_EXT, (EGLint)o_uv,
                    EGL_DMA_BUF_PLANE0_PITCH_EXT, 1024, EGL_NONE};
    EGLImageKHR iy = p_criaimg(edpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, ay);
    EGLImageKHR iuv = iy != EGL_NO_IMAGE_KHR ? p_criaimg(edpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, auv) : EGL_NO_IMAGE_KHR;
    if (iy == EGL_NO_IMAGE_KHR || iuv == EGL_NO_IMAGE_KHR) {
        fprintf(stderr, "videos: EGL recusou o dmabuf do VPU (0x%x); uso a cópia para textura\n", eglGetError());
        if (iy != EGL_NO_IMAGE_KHR) p_apagaimg(edpy, iy);
        return NULL;
    }
    Img *c = &cache[ncache++]; c->mem = m; c->fd = fd; c->ino = st.st_ino; c->g = *g; c->iy = iy; c->iuv = iuv;
    c->ty = tex_nearest(); p_img2tex(GL_TEXTURE_2D, (GLeglImageOES)iy);
    c->tuv = tex_nearest(); p_img2tex(GL_TEXTURE_2D, (GLeglImageOES)iuv);
    if (glGetError() != GL_NO_ERROR) {
        fprintf(stderr, "videos: glEGLImageTargetTexture2DOES falhou; uso a cópia para textura\n");
        glDeleteTextures(1, &c->ty); glDeleteTextures(1, &c->tuv); p_apagaimg(edpy, iy); p_apagaimg(edpy, iuv);
        ncache--; return NULL;
    }
    return c;
}
/* passo 1: quadro ladrilhado -> RGB no FBO (fw x fh), tudo na GPU */
static int passo1(GstBuffer *b, const GstVideoInfo *info) {
    Lad g; lad_geom(b, info, &g);
    if (g.w != fbo_w || g.h != fbo_h) {
        glBindTexture(GL_TEXTURE_2D, tex_rgb); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g.w, g.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_rgb, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { fprintf(stderr, "videos: FBO incompleto\n"); return -1; }
        fbo_w = g.w; fbo_h = g.h;
        if (zc == 1) cache_limpa();   /* tamanho novo = pool novo */
    }
    int ny = g.tx * g.ty, nuv = g.tx * g.tyuv;
    GLuint ty, tuv; float vm_a = 0, k = 0, hy = ny, huv = nuv;   /* V: canal G (GR88 importado) ou A (LUMINANCE_ALPHA) */
    Img *c = zc != 0 ? importa(b, &g) : NULL;
    if (c) { ty = c->ty; tuv = c->tuv; zc = 1; hy = A16(ny); k = kuv_de(&g); huv = nuv + k; }
    else {
        if (zc == -1) zc = 0;
        /* Plano B. O buffer do VPU é memória coerente = SEM cache na CPU: o lima, ao subir a textura, reladrilha
           (blocos 16x16 do Mali) lendo byte a byte -> cada leitura vira um acesso à DRAM (72 ms/quadro em 480p,
           15/12). Primeiro 1 memcpy em bloco (a glibc usa NEON) para memória com cache, depois a textura. */
        gint64 c0 = stats ? g_get_monotonic_time() : 0;
        GstMapInfo mi; if (!gst_buffer_map(b, &mi, GST_MAP_READ)) return -1;
        if (g.off[1] + (gsize)nuv * 1024 > mi.size) { gst_buffer_unmap(b, &mi); return -1; }
        size_t tam = (size_t)(ny + nuv) * 1024;
        if (tam > stg_tam) { free(stg); stg = malloc(tam); stg_tam = stg ? tam : 0; if (!stg) { gst_buffer_unmap(b, &mi); return -1; } }
        memcpy(stg, mi.data + g.off[0], (size_t)ny * 1024);
        memcpy(stg + (size_t)ny * 1024, mi.data + g.off[1], (size_t)nuv * 1024);
        gst_buffer_unmap(b, &mi);
        gint64 c1 = stats ? g_get_monotonic_time() : 0;
        anel_i = (anel_i + 1) % ANEL; ty = anel_y[anel_i]; tuv = anel_uv[anel_i];
        glBindTexture(GL_TEXTURE_2D, ty);
        if (anel_hy[anel_i] != ny) { anel_hy[anel_i] = ny; glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 1024, ny, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, stg); }
        else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1024, ny, GL_LUMINANCE, GL_UNSIGNED_BYTE, stg);
        glBindTexture(GL_TEXTURE_2D, tuv);
        if (anel_huv[anel_i] != nuv) { anel_huv[anel_i] = nuv; glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE_ALPHA, 512, nuv, 0, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, stg + (size_t)ny * 1024); }
        else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 512, nuv, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, stg + (size_t)ny * 1024);
        if (stats) { gint64 c2 = g_get_monotonic_time(); st_cp += c1 - c0; st_up += c2 - c1; }
        vm_a = 1;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, g.w, g.h);
    glUseProgram(prog_lad);
    static const GLfloat tela[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, sizeof tela, tela, GL_STREAM_DRAW);
    glEnableVertexAttribArray(ll_pos); glVertexAttribPointer(ll_pos, 2, GL_FLOAT, GL_FALSE, 8, (void *)0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, ty); glUniform1i(ll_ty, 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, tuv); glUniform1i(ll_tuv, 1);
    glUniform1f(ll_tx, (float)g.tx); glUniform1f(ll_ihy, 1.0f / hy); glUniform1f(ll_ihuv, 1.0f / huv); glUniform1f(ll_kuv, k);
    glUniform4f(ll_vm, 0, vm_a ? 0 : 1, 0, vm_a);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    if (stats > 1) { gint64 a = g_get_monotonic_time(); glFinish(); st_g1 += g_get_monotonic_time() - a; }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    fw = g.w; fh = g.h;
    return 0;
}
/* Desladrilhar na CPU (padrão desde 16/12). O buffer do VPU não tem cache: cada fileira de ladrilhos
   (tx x 1024 bytes, contígua) é lida de uma vez com memcpy em bloco (NEON da glibc) para um rascunho com cache,
   e o reembaralhamento de 32 bytes é feito a partir dele. Depois, textura linear (anel de 3, sem esperar a GPU)
   e o shader simples YUV->RGB com escala. */
static void desl_plano(const unsigned char *src, int tx, unsigned char *dst, int larg, int alt) {
    for (int ty = 0; ty * 32 < alt; ty++) {
        memcpy(rasc, src + (size_t)ty * tx * 1024, (size_t)tx * 1024);
        int nr = alt - ty * 32 < 32 ? alt - ty * 32 : 32;
        for (int r = 0; r < nr; r++) {
            unsigned char *d = dst + (size_t)(ty * 32 + r) * larg; const unsigned char *o = rasc + r * 32;
            int t = 0;
            for (; (t + 1) * 32 <= larg; t++) memcpy(d + t * 32, o + (size_t)t * 1024, 32);
            if (t * 32 < larg) memcpy(d + t * 32, o + (size_t)t * 1024, larg - t * 32);
        }
    }
}
static int passo_cpu(GstBuffer *b, const GstVideoInfo *info) {
    Lad g; lad_geom(b, info, &g);
    int w = g.w, h = g.h, wuv = (w + 1) & ~1, huv = (h + 1) / 2;
    gint64 c0 = stats ? g_get_monotonic_time() : 0;
    GstMapInfo mi; if (!gst_buffer_map(b, &mi, GST_MAP_READ)) return -1;
    if (g.off[1] + (gsize)g.tx * g.tyuv * 1024 > mi.size || g.tx * 32 < wuv) { gst_buffer_unmap(b, &mi); return -1; }
    size_t ty_tam = (size_t)w * h, tuv_tam = (size_t)wuv * huv;
    if (ty_tam + tuv_tam > cpu_tam) { free(cpu_y); cpu_y = malloc(ty_tam + tuv_tam); cpu_tam = cpu_y ? ty_tam + tuv_tam : 0; }
    if ((size_t)g.tx * 1024 > rasc_tam) { free(rasc); rasc = malloc((size_t)g.tx * 1024); rasc_tam = rasc ? (size_t)g.tx * 1024 : 0; }
    if (!cpu_y || !rasc) { gst_buffer_unmap(b, &mi); return -1; }
    cpu_uv = cpu_y + ty_tam;
    desl_plano(mi.data + g.off[0], g.tx, cpu_y, w, h);
    desl_plano(mi.data + g.off[1], g.tx, cpu_uv, wuv, huv);
    gst_buffer_unmap(b, &mi);
    gint64 c1 = stats ? g_get_monotonic_time() : 0;
    lin_i = (lin_i + 1) % ANEL; tex_y = lin_y[lin_i]; tex_uv = lin_uv[lin_i];
    glBindTexture(GL_TEXTURE_2D, tex_y);
    if (lin_w[lin_i] != w || lin_h[lin_i] != h) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, w, h, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, cpu_y);
        glBindTexture(GL_TEXTURE_2D, tex_uv);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE_ALPHA, wuv / 2, huv, 0, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, cpu_uv);
        lin_w[lin_i] = w; lin_h[lin_i] = h;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_LUMINANCE, GL_UNSIGNED_BYTE, cpu_y);
        glBindTexture(GL_TEXTURE_2D, tex_uv);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, wuv / 2, huv, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, cpu_uv);
    }
    if (stats) { gint64 c2 = g_get_monotonic_time(); st_cp += c1 - c0; st_up += c2 - c1; }
    fw = w; fh = h;
    return 0;
}
static int novo_quadro(void) {
    g_mutex_lock(&trava);
    if (!prep_novo) { g_mutex_unlock(&trava); return 0; }
    gint64 t0 = stats ? g_get_monotonic_time() : 0;
    if (pend_buf) {   /* caminho do VPU: o buffer vai direto para a GPU */
        GstBuffer *b = pend_buf; GstVideoInfo info = pend_info; pend_buf = NULL; prep_novo = 0;
        g_mutex_unlock(&trava);
        Lad gg; int cabe_gpu = gpu_lad && prog_lad && lad_geom(b, &info, &gg);
        if (!cabe_gpu) {   /* padrão: desladrilha na CPU e devolve o buffer na hora */
            if (passo_cpu(b, &info) == 0) { modo_lad = 0; tem_quadro = 1; }
            if (atual_buf) { gst_buffer_unref(atual_buf); atual_buf = NULL; }
            gst_buffer_unref(b);
        } else if (passo1(b, &info) == 0) {
            modo_lad = 1; tem_quadro = 1;
            if (atual_buf) { gst_buffer_unref(atual_buf); atual_buf = NULL; }
            /* zero cópia: a GPU ainda lê o dmabuf -> segura até o próximo quadro (a GPU executa em ordem).
               cópia: os dados já estão na textura -> devolve ao decodificador na hora. */
            if (zc == 1) atual_buf = b; else gst_buffer_unref(b);
        } else gst_buffer_unref(b);
    } else {
        unsigned char *ty = buf_y, *tuv = buf_uv;   /* troca preparo <-> exibição */
        if (fw != pw || fh != ph || modo_lad) { free(ty); free(tuv); ty = malloc((size_t)pw * ph); tuv = malloc((size_t)pw * ((ph + 1) / 2)); }
        buf_y = prep_y; buf_uv = prep_uv; prep_y = ty; prep_uv = tuv; fw = pw; fh = ph; prep_novo = 0; modo_lad = 0;
        g_mutex_unlock(&trava);
        tex_y = sw_y; tex_uv = sw_uv;
        glBindTexture(GL_TEXTURE_2D, tex_y); glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, fw, fh, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, buf_y);
        glBindTexture(GL_TEXTURE_2D, tex_uv); glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE_ALPHA, fw / 2, (fh + 1) / 2, 0, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, buf_uv);
        tem_quadro = 1;
    }
    if (stats) {
        gint64 t1 = g_get_monotonic_time(); st_us += t1 - t0; st_n++; ult_quadro = t1;
        if (!st_t0) st_t0 = t1;
        if (t1 - st_t0 >= 2000000) {
            fprintf(stderr, "videos: %dx%d %s  %.1f quadros/s  %.2f ms/quadro (entrega à GPU; cópia %.2f + textura %.2f)\n", fw, fh,
                    modo_lad ? (zc == 1 ? "VPU->GPU zero cópia" : "VPU->GPU 1 cópia") : hw == 1 ? "VPU, desladrilha na CPU" : "CPU", st_n * 1e6 / (t1 - st_t0), st_us / 1000.0 / st_n,
                    st_cp / 1000.0 / st_n, st_up / 1000.0 / st_n);
            fprintf(stderr, "videos:   handoff %d recebidos, %d descartados; desenho %.2f ms + swap %.2f ms por quadro%s",
                    st_rec, st_desc, st_dr / 1000.0 / st_n, st_sw / 1000.0 / st_n, stats > 1 ? "" : "\n");
            if (stats > 1) fprintf(stderr, "; GPU passo 1 (glFinish) %.2f ms\n", st_g1 / 1000.0 / st_n);
            st_t0 = t1; st_us = 0; st_n = 0; st_cp = 0; st_up = 0; st_dr = 0; st_sw = 0; st_g1 = 0; st_rec = 0; st_desc = 0;
        }
    }
    return 1;
}
/* parsebin entregou um fluxo: vídeo -> decodificador do VPU (ou software) -> fakesink; áudio -> alsasink */
static GstElement *ramo(const char *desc) {
    GError *er = NULL; GstElement *b = gst_parse_bin_from_description(desc, TRUE, &er);
    if (!b) { fprintf(stderr, "videos: %s\n", er ? er->message : desc); if (er) g_error_free(er); return NULL; }
    gst_bin_add(GST_BIN(pipe_), b); gst_element_sync_state_with_parent(b); return b;
}
static void novo_fluxo(GstElement *pb, GstPad *pad, gpointer u) {
    (void)pb; (void)u;
    GstCaps *c = gst_pad_get_current_caps(pad); if (!c) c = gst_pad_query_caps(pad, NULL);
    const char *tipo = gst_structure_get_name(gst_caps_get_structure(c, 0)); GstElement *b = NULL;
    const char *fim_video = "video/x-raw,format={NV12_32L32,NV12,I420} ! fakesink name=saida sync=true signal-handoffs=true";
    char d1[512];
    if (g_str_has_prefix(tipo, "video/")) {
        int mv = 0; gst_structure_get_int(gst_caps_get_structure(c, 0), "mpegversion", &mv);
        const char *dec = !strcmp(tipo, "video/x-h264") ? "v4l2slh264dec" : !strcmp(tipo, "video/x-vp8") ? "v4l2slvp8dec" :
                          (!strcmp(tipo, "video/mpeg") && mv >= 1 && mv <= 2) ? "v4l2slmpeg2dec" : NULL;   /* MPEG-4 parte 2: software */
        if (getenv("VIDEOS_SW") && *getenv("VIDEOS_SW") == '1') dec = NULL;   /* 3.1: opção "decodificar na CPU" (Brisa YT) */
        GstElementFactory *f = dec ? gst_element_factory_find(dec) : NULL;
        if (f) { gst_object_unref(f); snprintf(d1, sizeof d1, "queue ! %s ! %s", dec, fim_video); }
        else snprintf(d1, sizeof d1, "queue ! decodebin ! videoconvert ! %s", fim_video);   /* sem VPU para este formato */
        b = ramo(d1);
        if (b) { GstElement *fs = gst_bin_get_by_name(GST_BIN(b), "saida");
            if (fs) {
                g_signal_connect(fs, "handoff", G_CALLBACK(handoff), NULL);
                GstPad *sp = gst_element_get_static_pad(fs, "sink");
                if (sp) { gst_pad_add_probe(sp, GST_PAD_PROBE_TYPE_QUERY_DOWNSTREAM, sonda_alocacao, NULL, NULL); gst_object_unref(sp); }
                gst_object_unref(fs);
            } }
    } else if (g_str_has_prefix(tipo, "audio/")) {
        /* 15/12: o decodebin criado dentro do pad-added recusava o AAC ("not-negotiated"): decodificador explícito
           para os formatos comuns; decodebin só para o resto */
        int mv = 0; gst_structure_get_int(gst_caps_get_structure(c, 0), "mpegversion", &mv);
        const char *adec = !strcmp(tipo, "audio/mpeg") && (mv == 2 || mv == 4) ? "avdec_aac" :
                           !strcmp(tipo, "audio/mpeg") && mv == 1 ? "avdec_mp3" :
                           !strcmp(tipo, "audio/x-opus") ? "avdec_opus" :
                           !strcmp(tipo, "audio/x-vorbis") ? "avdec_vorbis" : NULL;
        char d2[256];
        const char *ultimo = adec ? (strrchr(adec, ' ') ? strrchr(adec, ' ') + 1 : adec) : NULL;
        GstElementFactory *af = ultimo ? gst_element_factory_find(ultimo) : NULL;
        if (af) { gst_object_unref(af); snprintf(d2, sizeof d2, "queue ! %s ! audioconvert ! audioresample ! alsasink", adec); }
        else snprintf(d2, sizeof d2, "queue ! decodebin ! audioconvert ! audioresample ! alsasink");
        b = ramo(d2);
    }
    if (b) {
        GstPad *sp = gst_element_get_static_pad(b, "sink"); GstPadLinkReturn r = gst_pad_link(pad, sp);
        /* 15/12: com o ramo recém-criado, o decodebin responde à consulta de caps sem o AAC ("no common format")
           e o vídeo com som nem começava. Liga sem checar caps: o decodebin acha o decodificador ao receber o fluxo. */
        if (r == GST_PAD_LINK_NOFORMAT) r = gst_pad_link_full(pad, sp, GST_PAD_LINK_CHECK_NOTHING);
        gst_object_unref(sp);
        if (r != GST_PAD_LINK_OK) {   /* nunca deixar um fluxo solto: "not-linked" para o vídeo inteiro */
            fprintf(stderr, "videos: não liguei %s (%d): descartado\n", tipo, (int)r);
            gst_element_set_state(b, GST_STATE_NULL); gst_bin_remove(GST_BIN(pipe_), b);   /* sink sem dados travaria o preroll */
            GstElement *fk = ramo("fakesink sync=false");
            if (fk) { GstPad *fp = gst_element_get_static_pad(fk, "sink"); gst_pad_link(pad, fp); gst_object_unref(fp); }
        }
    }
    gst_caps_unref(c);
}
/* ---- fluxo pela rede (Brisa YT) ---- */
static int abre_rede(int t) {
    char host[128], porta[8] = "80", cam[700]; const char *u = rede_url;
    if (strncmp(u, "http://", 7)) return -1;
    u += 7; const char *barra = strchr(u, '/'); if (!barra) return -1;
    size_t hl = (size_t)(barra - u); if (hl >= sizeof host) return -1;
    memcpy(host, u, hl); host[hl] = 0;
    char *dp = strchr(host, ':'); if (dp) { *dp = 0; snprintf(porta, sizeof porta, "%s", dp + 1); }
    snprintf(cam, sizeof cam, "%s%st=%d", barra, strchr(barra, '?') ? "&" : "?", t);
    struct addrinfo dica = {0}, *r = NULL; dica.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, porta, &dica, &r) || !r) return -1;
    int fd = socket(r->ai_family, SOCK_STREAM | SOCK_CLOEXEC, 0);
    struct timeval to = {20, 0}; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &to, sizeof to);
    if (fd < 0 || connect(fd, r->ai_addr, r->ai_addrlen)) { freeaddrinfo(r); if (fd >= 0) close(fd); return -1; }
    freeaddrinfo(r);
    const char *tk = getenv("BRISA_YT_TOKEN"); char ped[1200];
    int n = snprintf(ped, sizeof ped, "GET %s HTTP/1.0\r\nHost: %s\r\nX-YT-Token: %s\r\nConnection: close\r\n\r\n", cam, host, tk ? tk : "");
    if (write(fd, ped, n) != n) { close(fd); return -1; }
    char cab[2048]; size_t k = 0;   /* cabeçalho byte a byte: o resto do socket é o vídeo, para o fdsrc */
    while (k + 1 < sizeof cab && read(fd, cab + k, 1) == 1) { k++; if (k >= 4 && !memcmp(cab + k - 4, "\r\n\r\n", 4)) break; }
    cab[k] = 0;
    if (strncmp(cab, "HTTP/1.", 7) || strncmp(cab + 9, "200", 3)) {
        char *fim = strstr(cab, "\r\n"); if (fim) *fim = 0;
        char corpo[200] = ""; ssize_t c = read(fd, corpo, sizeof corpo - 1); if (c > 0) { corpo[c] = 0; corpo[strcspn(corpo, "\r\n")] = 0; }
        snprintf(msg, sizeof msg, "Servidor: %s", corpo[0] ? corpo : cab); close(fd); return -1;
    }
    char *dur = strcasestr(cab, "X-Duracao:"); if (dur) { long s = atol(dur + 10); if (s > 0) dur_ns = (gint64)s * GST_SECOND; }
    char *av = strcasestr(cab, "X-AoVivo:"); rede_vivo = av && atoi(av + 9) == 1;
    char *vl = strcasestr(cab, "X-Velocidade:"); rede_vel = vl ? atof(vl + 13) : 1.0; if (rede_vel < 0.25 || rede_vel > 4) rede_vel = 1.0;
    to.tv_sec = 0; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &to, sizeof to);   /* o fdsrc espera o quanto precisar */
    return fd;
}
static void monta_pipeline(void) {
    pipe_ = gst_pipeline_new("videos");
    GstElement *src = gst_element_factory_make(rede_fd >= 0 ? "fdsrc" : "filesrc", NULL), *pb = gst_element_factory_make("parsebin", NULL);
    if (!pipe_ || !src || !pb) { fprintf(stderr, "GStreamer incompleto (parsebin)\n"); exit(1); }
    if (rede_fd >= 0) g_object_set(src, "fd", rede_fd, NULL); else g_object_set(src, "location", arquivo, NULL);
    gst_bin_add_many(GST_BIN(pipe_), src, pb, NULL); gst_element_link(src, pb);
    g_signal_connect(pb, "pad-added", G_CALLBACK(novo_fluxo), NULL);
    gst_element_set_state(pipe_, GST_STATE_PLAYING); tocando = 1;
}
static void desmonta_pipeline(void) {
    gst_element_set_state(pipe_, GST_STATE_NULL);
    g_mutex_lock(&trava);
    if (pend_buf) { gst_buffer_unref(pend_buf); pend_buf = NULL; }
    prep_novo = 0;
    g_mutex_unlock(&trava);
    if (atual_buf) { gst_buffer_unref(atual_buf); atual_buf = NULL; }
    if (ncache) cache_limpa();
    gst_object_unref(pipe_); pipe_ = NULL;
}
/* --rede: posição para quem abriu (Brisa YT guarda o histórico e o "continuar de onde parei") */
static void rede_pos(void) {
    if (!rede_url[0] || pos_ns <= 0) return;
    FILE *f = fopen("/tmp/videos-rede.pos.novo", "w"); if (!f) return;
    fprintf(f, "%s\t%d\t%d\n", rede_url, (int)(pos_ns / GST_SECOND), (int)(dur_ns / GST_SECOND)); fclose(f);
    rename("/tmp/videos-rede.pos.novo", "/tmp/videos-rede.pos");
}
static void rede_vai(int t) {   /* (re)abre o fluxo em t segundos */
    if (pipe_) desmonta_pipeline();
    if (rede_fd >= 0) { close(rede_fd); rede_fd = -1; }
    snprintf(msg, sizeof msg, "Carregando…");
    rede_fd = abre_rede(t);
    if (rede_fd < 0) { if (!strncmp(msg, "Carregando", 10)) snprintf(msg, sizeof msg, "Sem conexão com o servidor"); tocando = 0; return; }
    base_ns = (gint64)t * GST_SECOND; pos_ns = base_ns; fim = 0; msg[0] = 0;
    monta_pipeline();
}
/* ---- interface ---- */
/* F6 (24/12): botão da barra com rótulo que abrevia (est_rotulo) no lugar do est_texto que encolhia até 8 px */
static void botao_b(double x, double y, double w, double h, const char *rot, const char *cor, double tam) {
    if (EST_98) { est_botao(cr, x, y, w, h, rot, cor, tam); return; }
    est_botao(cr, x, y, w, h, "", cor, tam); est_cor(cr, "#ffffff", 1); est_rotulo(cr, rot, x + w / 2, y + h / 2 + tam * 0.36, w - 10, tam, 1, 1);
}
static void tempo(gint64 ns, char *o, size_t n) { int s = ns > 0 ? (int)(ns / GST_SECOND) : 0; snprintf(o, n, "%d:%02d", s / 60, s % 60); }
/* geometria da barra (desenho, toque no progresso e tamanho do vídeo usam a mesma conta). Uma fileira enquanto o
   progresso tiver ≥ 160 px; senão duas: o progresso ganha a largura toda e os botões descem. */
typedef struct { int duas; double h, y0, bx, bw, by, yb; } GeoB;
static GeoB geo(void) {
    GeoB g; g.duas = W - 340 - (rede_url[0] ? 156 : 0) < 160;
    g.h = g.duas ? BARRA2 : BARRA1; g.y0 = H - g.h;
    if (g.duas) { g.bx = 62; g.bw = W - 124; g.by = g.y0 + 30; g.yb = g.y0 + 62; }
    else {   /* o progresso termina antes da duração, que termina antes do 1º botão da direita (antes a duração caía
                em cima de "Tela cheia"/velocidade) */
        char t2[16]; tempo(dur_ns, t2, sizeof t2);
        double tw = cr ? est_mede_px(cr, t2, 12 * EST_FONTE, 0) : 36 * EST_FONTE, dir = W - (rede_url[0] ? 326 : 172) - 8;
        g.bx = 150; g.bw = dir - tw - 10 - g.bx; g.by = g.y0 + 34; g.yb = g.y0 + 12;
    }
    if (g.bw < 0) g.bw = 0;
    return g;
}
static void layout(void) {
    GeoB g = geo();
    VW = W; VH = mostra_barra ? H - (int)g.h : H; if (VH < 10) VH = 10;
    XMoveResizeWindow(d, vwin, 0, 0, VW, VH);
}
static void desenha(void) {
    if (!mostra_barra) return;
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    GeoB g = geo();
    double y0 = g.y0, yb = g.yb;   /* yb: topo dos botões (y0 + 12 numa fileira) */
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, y0, W, g.h); cairo_fill(cr);
    est_botao(cr, 10, yb, 70, 54, "", T.ok, 20); zona(10, yb, 70, 54, 1);
    est_cor(cr, "#ffffff", 1); double cx = 45, cy = yb + 27;
    if (tocando) { cairo_rectangle(cr, cx - 10, cy - 12, 7, 24); cairo_rectangle(cr, cx + 3, cy - 12, 7, 24); cairo_fill(cr); }
    else { cairo_move_to(cr, cx - 8, cy - 13); cairo_line_to(cr, cx - 8, cy + 13); cairo_line_to(cr, cx + 13, cy); cairo_close_path(cr); cairo_fill(cr); }
    double bx = g.bx, bw = g.bw, by = g.by;
    est_cor(cr, "#ffffff", 0.25); est_ret(cr, bx, by, bw, 10, 5); cairo_fill(cr);
    if (dur_ns > 0) { est_cor(cr, T.destaque, 1); est_ret(cr, bx, by, bw * pos_ns / dur_ns, 10, 5); cairo_fill(cr); }
    if (!rede_vivo) zona(bx, by - 16, bw, 42, 2);   /* ao vivo não há para onde pular */
    char t1[16], t2[16]; tempo(pos_ns, t1, sizeof t1); tempo(dur_ns, t2, sizeof t2);
    if (g.duas) { est_cor(cr, T.barra_txt, 1); est_rotulo(cr, t1, bx - 8, by + 10, bx - 14, 12, 0, 2); est_rotulo(cr, t2, bx + bw + 8, by + 10, W - bx - bw - 14, 12, 0, 0); }
    else { est_cor(cr, T.barra_txt, 1); est_rotulo(cr, t1, bx - 10, by + 10, bx - 94, 12, 0, 2); est_rotulo(cr, t2, bx + bw + 10, by + 10, 70, 12, 0, 0); }
    char inf[320]; snprintf(inf, sizeof inf, "%s%s", msg[0] ? msg : nome, hw < 0 ? "" : hw ? "  ·  hardware (VPU + GPU)" : "  ·  software (CPU) + GPU");
    est_cor(cr, "#b9d0e8", 1); if (bw > 20) est_rotulo(cr, inf, bx, g.duas ? y0 + 17 : y0 + 22, bw, 11, 0, 0);
    if (rede_url[0]) {   /* 3.2: velocidade e legenda (o servidor refaz o vídeo a partir da posição atual) */
        char v[16], l[16]; url_param("v", v, sizeof v); url_param("leg", l, sizeof l);
        int iv = idx_de(VEL_URL, 5, v[0] ? v : "1", 1), il = idx_de(LEG_URL, 4, l, 0);
        if (rede_vivo) {   /* ao vivo: no lugar dos botões, o selo AO VIVO (sem toque) */
            est_cor(cr, "#d93025", 1); est_ret(cr, W - 326, yb + 12, 150, 30, 15); cairo_fill(cr);
            est_cor(cr, "#ffffff", 1); cairo_arc(cr, W - 306, yb + 27, 5, 0, 2 * M_PI); cairo_fill(cr);
            est_rotulo(cr, "AO VIVO", W - 244, yb + 33, 120, 14, 1, 1);
        } else {
            botao_b(W - 326, yb, 72, 54, VEL_TXT[iv], iv == 1 ? "#5b7894" : T.destaque, 14); zona(W - 326, yb, 72, 54, 5);
            botao_b(W - 250, yb, 74, 54, LEG_TXT[il], il ? T.destaque : "#5b7894", 13); zona(W - 250, yb, 74, 54, 6);
        }
    }
    botao_b(W - 172, yb, 90, 54, tela_cheia ? "Janela" : "Tela cheia", "#5b7894", 13); zona(W - 172, yb, 90, 54, 3);
    est_botao(cr, W - 74, yb, 64, 54, "✕", T.perigo, 20); zona(W - 74, yb, 64, 54, 4);
    cairo_pop_group_to_source(cr); cairo_rectangle(cr, 0, y0, W, g.h); cairo_fill(cr);
    cairo_surface_flush(sup); if (d) XFlush(d);
}
/* 16/12 (Alan): vídeo tocando = tela não apaga. Avisa o standby-tela (SIGUSR1 recomeça a contagem, como o controle
   virtual dos jogos) a cada 10 s enquanto toca. Pausado/fim: a tela volta a apagar normalmente. A guarda da bateria
   (guarda-bateria) é outro serviço e continua desligando o tablet com bateria crítica. */
static void mantem_tela_acesa(void) {
    static gint64 ult; gint64 t = g_get_monotonic_time();
    if (ult && t - ult < 10000000) return;
    ult = t;
    FILE *f = fopen("/tmp/standby-tela.pid", "r"); int pid = 0;
    if (f) { if (fscanf(f, "%d", &pid) != 1) pid = 0; fclose(f); }
    if (pid > 1) kill(pid, SIGUSR1);
}
static void alterna_tela_cheia(void) {
    tela_cheia = !tela_cheia;
    mostra_barra = !tela_cheia;   /* 16/12: em tela cheia a barra some até um toque no vídeo */
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = win;
    e.xclient.message_type = XInternAtom(d, "_NET_WM_STATE", False); e.xclient.format = 32;
    e.xclient.data.l[0] = tela_cheia ? 1 : 0; e.xclient.data.l[1] = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
    XSendEvent(d, DefaultRootWindow(d), False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
}
static void pula(int x) {
    if (dur_ns <= 0) return;
    GeoB g = geo(); if (g.bw <= 0) return;
    double f = (x - g.bx) / g.bw; if (f < 0) f = 0; if (f > 1) f = 1;
    if (rede_url[0]) { rede_vai((int)(f * dur_ns / GST_SECOND)); desenha(); return; }
    gst_element_seek_simple(pipe_, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT, (gint64)(f * dur_ns));
}
static void play_pause(void) {
    if (rede_url[0] && (fim || !pipe_)) { rede_vai(fim ? 0 : (int)(pos_ns / GST_SECOND)); return; }
    if (fim) { gst_element_seek_simple(pipe_, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH, 0); fim = 0; msg[0] = 0; }
    if (!pipe_) return;
    tocando = !tocando; gst_element_set_state(pipe_, tocando ? GST_STATE_PLAYING : GST_STATE_PAUSED);
}
static void barramento(void) {
    if (!pipe_) return;
    GstBus *bus = gst_element_get_bus(pipe_); GstMessage *m;
    while ((m = gst_bus_pop(bus))) {
        if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR) {
            GError *er = NULL; gst_message_parse_error(m, &er, NULL);
            snprintf(msg, sizeof msg, "Erro: %s", er ? er->message : "?"); if (er) g_error_free(er); tocando = 0;
            static gint64 ult_re;
            if (rede_url[0] && g_get_monotonic_time() - ult_re > 5000000) {   /* rede: retoma de onde parou */
                ult_re = g_get_monotonic_time(); gst_message_unref(m); gst_object_unref(bus);
                rede_vai((int)(pos_ns / GST_SECOND)); desenha(); return;
            }
            desenha();
        } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_EOS) { tocando = 0; fim = 1; snprintf(msg, sizeof msg, "Fim do vídeo"); desenha(); }
        gst_message_unref(m);
    }
    gst_object_unref(bus);
}
/* prévia sem X nem GStreamer (F6b, 24/12): só a barra, com valores de exemplo */
static int previa(const char *png) {
    const char *t = getenv("VIDEOS_TELA"), *e; if (!t) t = "arquivo";
    W = (e = getenv("VIDEOS_W")) ? atoi(e) : 800; H = (e = getenv("VIDEOS_H")) ? atoi(e) : 418;
    sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); tema_carrega();
    pos_ns = 83 * GST_SECOND; dur_ns = 1267 * GST_SECOND; hw = 1; tocando = 1;
    snprintf(nome, sizeof nome, "Como montar um computador do zero: guia completo para iniciantes.mp4");
    if (strcmp(t, "arquivo")) {
        snprintf(rede_url, sizeof rede_url, "http://10.0.0.5:8097/yt/video?id=abc&v=1.5&leg=pt");
        snprintf(nome, sizeof nome, "Como montar um computador do zero: guia completo para iniciantes com todas as peças");
        rede_vivo = !strcmp(t, "vivo");
    }
    desenha(); cairo_surface_write_to_png(sup, png); return 0;
}
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6: est_texto com limite abrevia em vez de encolher até 8 px */
    if (getenv("VIDEOS_PNG")) return previa(getenv("VIDEOS_PNG"));
    if (argc < 2) { execlp("arquivos", "arquivos", "/root/Videos", (char *)NULL); return 1; }
    gst_init(&argc, &argv);
    if (!(getenv("VIDEOS_SW") && *getenv("VIDEOS_SW") == '1')) prioriza_hardware();
    if (!strcmp(argv[1], "--rede") && argc >= 3) {
        snprintf(rede_url, sizeof rede_url, "%s", argv[2]);
        snprintf(nome, sizeof nome, "%s", argc >= 4 ? argv[3] : "Vídeo");
        if (argc >= 5) rede_inicio = atoi(argv[4]);   /* 3.1: continuar de onde parou (Brisa YT) */
    } else {
        arquivo = argv[1];
        const char *b = strrchr(argv[1], '/'); snprintf(nome, sizeof nome, "%s", b ? b + 1 : argv[1]);
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();   /* antes de qualquer desenho (armadilha de 08/12) */
    { const char *gv = getenv("VIDEOS_GPU"); gpu_lad = gv && *gv == '1'; }
    { const char *sv = getenv("VIDEOS_STATS"); stats = sv ? (atoi(sv) > 1 ? 2 : 1) : 0; }
    if (est_unico(d, "videos", argc > 1)) return 0;   /* instância única (28/11): com arquivo, troca pelo novo */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, "Vídeos", "videos");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    vwin = XCreateSimpleWindow(d, win, 0, 0, W, H - (int)geo().h, 0, 0, BlackPixel(d, scr));
    /* ButtonPress também: sem ele o press sobe para a janela-mãe, que leva o grab implícito, e o release nunca
       chegava ao vídeo (tocar no vídeo não escondia a barra, 16/12) */
    XSelectInput(d, vwin, ButtonPressMask | ButtonReleaseMask | ExposureMask);
    XMapWindow(d, vwin); XMapRaised(d, win); XSync(d, False);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    if (inicia_gl()) { fprintf(stderr, "videos: EGL/GLES indisponível\n"); snprintf(msg, sizeof msg, "Sem OpenGL ES: não dá para exibir"); }
    /* pipeline: filesrc ! parsebin; os ramos de vídeo/áudio entram em novo_fluxo() */
    g_mutex_init(&trava);
    if (pipe(acorda) == 0) { fcntl(acorda[0], F_SETFL, O_NONBLOCK); fcntl(acorda[1], F_SETFL, O_NONBLOCK); fcntl(acorda[0], F_SETFD, FD_CLOEXEC); fcntl(acorda[1], F_SETFD, FD_CLOEXEC); }
    if (rede_url[0]) { desenha(); XFlush(d); rede_vai(rede_inicio); } else monta_pipeline();
    int px = 0, alvo = -1; XEvent e; int seg_ant = -1;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {0, 50000};
            int mx = ConnectionNumber(d); if (acorda[0] >= 0) { FD_SET(acorda[0], &fs); if (acorda[0] > mx) mx = acorda[0]; }
            if (select(mx + 1, &fs, NULL, NULL, &tv) > 0 && acorda[0] >= 0 && FD_ISSET(acorda[0], &fs)) { char lixo[64]; while (read(acorda[0], lixo, sizeof lixo) > 0) {} }
            if (novo_quadro()) desenha_video();
            else if (stats && tocando && ult_quadro && g_get_monotonic_time() - ult_quadro > 2000000) {
                GstState est = GST_STATE_VOID_PENDING; if (pipe_) gst_element_get_state(pipe_, &est, NULL, 0);
                fprintf(stderr, "videos: SEM QUADRO NOVO há %.1f s (handoff total %d, estado %s, barra %d, tela cheia %d, %dx%d)\n",
                        (g_get_monotonic_time() - ult_quadro) / 1e6, tot_rec, gst_element_state_get_name(est), mostra_barra, tela_cheia, VW, VH);
                ult_quadro = g_get_monotonic_time();
            }
            barramento();
            gint64 p = 0, du = 0;
            if (pipe_ && gst_element_query_position(pipe_, GST_FORMAT_TIME, &p)) pos_ns = base_ns + (gint64)(p * rede_vel);
            if (pipe_ && dur_ns <= 0 && gst_element_query_duration(pipe_, GST_FORMAT_TIME, &du)) dur_ns = du;
            if ((int)(pos_ns / GST_SECOND) != seg_ant) { seg_ant = (int)(pos_ns / GST_SECOND); desenha(); if (tocando) mantem_tela_acesa(); if (seg_ant % 10 == 0) rede_pos(); }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) { if (e.xany.window == win) desenha(); else desenha_video(); }
        else if (e.type == ConfigureNotify && e.xany.window == win && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); layout(); desenha(); desenha_video();
        } else if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XK_Escape) break; else if (k == XK_space) play_pause(); desenha();
        } else if (e.type == ButtonRelease && e.xany.window == vwin) { mostra_barra = !mostra_barra; layout(); desenha(); desenha_video(); }
        else if (e.type == ButtonPress && e.xany.window == win && e.xbutton.button == 1) {
            px = e.xbutton.x; alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d);
        } else if (e.type == ButtonRelease && e.xany.window == win && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z == alvo) { if (z == 1) play_pause(); else if (z == 2) pula(px); else if (z == 3) alterna_tela_cheia(); else if (z == 4) break;
                             else if (z == 5 || z == 6) {   /* troca velocidade/legenda e continua do mesmo ponto */
                                 char v[16]; url_param(z == 5 ? "v" : "leg", v, sizeof v);
                                 if (z == 5) url_troca("v", VEL_URL[(idx_de(VEL_URL, 5, v[0] ? v : "1", 1) + 1) % 5]);
                                 else url_troca("leg", LEG_URL[(idx_de(LEG_URL, 4, v, 0) + 1) % 4]);
                                 rede_vai((int)(pos_ns / GST_SECOND)); desenha();
                             } }
            desenha();
        }
    }
    if (fim && dur_ns > 0) pos_ns = dur_ns;
    rede_pos();
    if (pipe_) desmonta_pipeline();
    if (rede_fd >= 0) close(rede_fd);
    return 0;
}
