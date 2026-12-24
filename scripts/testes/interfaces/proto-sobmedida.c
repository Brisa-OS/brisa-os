/* proto-sobmedida.c (22/12/2026, docs/34-interfaces.md): protótipo MÍNIMO da interface 3 ("Brisa Sob Medida"),
 * só para medir RAM/CPU/tempo de abrir contra o lançador atual. NÃO é o produto: sem ícones PNG, fonte bitmap 5x7
 * embutida, sem barra real. C puro sobre XCB (sem Xlib, sem cairo, sem fontconfig), quadro XRGB8888 em memória (o X do tablet roda em 24 bits),
 * degradê e "vidro" em NEON, envio ao X por xcb_put_image em faixas, redesenho só da região que muda.
 * Repouso: poll() até o próximo minuto (relógio) ou evento; zero forks.
 * Compilar: arm-linux-gcc -O2 -mfpu=neon -mfloat-abi=hard -o proto-sobmedida proto-sobmedida.c -lxcb
 * Rodar (teste): DISPLAY=:0 ./proto-sobmedida   (janela override-redirect 800x480; SIGTERM sai limpo) */
#include <xcb/xcb.h>
#include <arm_neon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <signal.h>
#include <poll.h>
#include <time.h>

#define W 800
#define H 480
static uint32_t fb[W * H] __attribute__((aligned(16)));
static volatile sig_atomic_t sair;
static xcb_connection_t *cx; static xcb_window_t win; static xcb_gcontext_t gc;

/* fonte 5x7: linhas de 5 bits (bit 4 = coluna da esquerda) */
static const uint8_t F_DIG[11][7] = {
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},
    {31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},{0,12,12,0,12,12,0}};
static const uint8_t F_AZ[26][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},
    {31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},
    {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31}};

static inline uint32_t rgb(int r, int g, int b) { return (uint32_t)r << 16 | g << 8 | b; }

static void degrade(int y0, int y1) {   /* NEON: 8 pixels por gravação */
    for (int y = y0; y < y1; y++) {
        int t = y * 256 / H;
        uint32x4_t v = vdupq_n_u32(rgb((30 * (256 - t) + 90 * t) >> 8, (60 * (256 - t) + 40 * t) >> 8, (120 * (256 - t) + 110 * t) >> 8));
        uint32_t *l = fb + y * W;
        for (int x = 0; x < W; x += 16) { vst1q_u32(l + x, v); vst1q_u32(l + x + 4, v); vst1q_u32(l + x + 8, v); vst1q_u32(l + x + 12, v); }
    }
}
static void vidro(int x0, int y0, int w, int h) {   /* escurece 50% e soma um cinza: NEON */
    uint32x4_t m = vdupq_n_u32(0x7f7f7f), k = vdupq_n_u32(0x202020);
    for (int y = y0; y < y0 + h; y++) { uint32_t *l = fb + y * W + x0; int x = 0;
        for (; x + 4 <= w; x += 4) vst1q_u32(l + x, vaddq_u32(vandq_u32(vshrq_n_u32(vld1q_u32(l + x), 1), m), k));
        for (; x < w; x++) l[x] = ((l[x] >> 1) & 0x7f7f7f) + 0x202020; }
}
static void caixa(int x0, int y0, int w, int h, int r, uint32_t c) {   /* retângulo de cantos arredondados (sem AA) */
    for (int y = 0; y < h; y++) {
        int dy = y < r ? r - y : (y >= h - r ? y - (h - r - 1) : 0), cut = 0;
        if (dy) { while (cut < r && (r - cut) * (r - cut) + dy * dy > r * r) cut++; }
        uint32_t *l = fb + (y0 + y) * W + x0;
        for (int x = cut; x < w - cut; x++) l[x] = c;
    }
}
static int texto(int x, int y, const char *s, int esc, uint32_t c) {
    for (; *s; s++) {
        const uint8_t *g = NULL;
        if (*s >= '0' && *s <= '9') g = F_DIG[*s - '0']; else if (*s == ':') g = F_DIG[10];
        else if (*s >= 'A' && *s <= 'Z') g = F_AZ[*s - 'A'];
        if (g) for (int ry = 0; ry < 7; ry++) for (int rx = 0; rx < 5; rx++) if (g[ry] & (16 >> rx))
            for (int a = 0; a < esc; a++) for (int b = 0; b < esc; b++) fb[(y + ry * esc + a) * W + x + rx * esc + b] = c;
        x += 6 * esc;
    }
    return x;
}
static void envia(int x, int y, int w, int h) {   /* manda a região ao X em faixas (cabe no pedido sem BIG-REQUESTS) */
    static uint32_t tmp[W * 40];
    for (int yy = y; yy < y + h; yy += 40) {
        int hh = y + h - yy < 40 ? y + h - yy : 40;
        for (int r = 0; r < hh; r++) memcpy(tmp + r * w, fb + (yy + r) * W + x, w * 4);
        xcb_put_image(cx, XCB_IMAGE_FORMAT_Z_PIXMAP, win, gc, w, hh, x, yy, 0, 24, w * hh * 4, (uint8_t *)tmp);
    }
    xcb_flush(cx);
}

static const char *ROT[8] = {"WEB", "ARQUIVOS", "LOJA", "AJUSTES", "FOTOS", "MUSICA", "NOTAS", "TERMINAL"};
static const uint32_t COR[8] = {0x2a8cf8, 0xfca020, 0x30b050, 0x808890, 0x9040c0, 0xe04040, 0xd0b020, 0x384050};
static int aperto = -1;
static void celula(int i, int realce) {
    int cx0 = 40 + (i % 4) * 184, cy0 = 70 + (i / 4) * 150;
    degrade(cy0, cy0 + 130);   /* refaz o fundo da faixa: barato (NEON) */
    caixa(cx0 + 40, cy0 + 6, 96, 96, 22, realce ? 0xffffff : COR[i]);
    int n = strlen(ROT[i]); texto(cx0 + 88 - n * 6, cy0 + 110, ROT[i], 2, 0xffffff);
}
static void barra(void) {
    char h[8]; time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); snprintf(h, sizeof h, "%02d:%02d", tm.tm_hour, tm.tm_min);
    degrade(0, 40); vidro(0, 0, W, 40); texto(W / 2 - 45, 10, h, 3, 0xffffff); texto(12, 14, "BRISA", 2, 0xffffff);
}
static void tudo(void) {
    degrade(0, H); barra();
    for (int i = 0; i < 8; i++) celula(i, 0);
    vidro(150, 400, 500, 70); texto(330, 425, "MENU", 3, 0xffffff);
}
static int celula_em(int x, int y) {
    for (int i = 0; i < 8; i++) { int cx0 = 40 + (i % 4) * 184, cy0 = 70 + (i / 4) * 150;
        if (x >= cx0 + 20 && x < cx0 + 156 && y >= cy0 && y < cy0 + 140) return i; }   /* alvo maior que o desenho */
    return -1;
}
static void fim(int s) { (void)s; sair = 1; }

int main(void) {
    signal(SIGTERM, fim); signal(SIGINT, fim);
    cx = xcb_connect(NULL, NULL); if (xcb_connection_has_error(cx)) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    xcb_screen_t *sc = xcb_setup_roots_iterator(xcb_get_setup(cx)).data;
    if (sc->root_depth != 24) { fprintf(stderr, "este protótipo só faz 24 bits (X em %d)\n", sc->root_depth); return 1; }
    win = xcb_generate_id(cx);
    uint32_t v[3] = {0, 1, XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE};
    xcb_create_window(cx, 24, win, sc->root, 0, 0, W, H, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, sc->root_visual,
                      XCB_CW_BACK_PIXEL | XCB_CW_OVERRIDE_REDIRECT | XCB_CW_EVENT_MASK, v);
    gc = xcb_generate_id(cx); xcb_create_gc(cx, gc, win, 0, NULL);
    tudo(); xcb_map_window(cx, win); xcb_flush(cx);
    int fd = xcb_get_file_descriptor(cx);
    while (!sair) {
        xcb_generic_event_t *e;
        while ((e = xcb_poll_for_event(cx))) {
            switch (e->response_type & 0x7f) {
            case XCB_EXPOSE: { xcb_expose_event_t *x = (void *)e; if (x->count == 0) envia(0, 0, W, H); break; }
            case XCB_BUTTON_PRESS: { xcb_button_press_event_t *b = (void *)e; aperto = celula_em(b->event_x, b->event_y);
                if (aperto >= 0) { celula(aperto, 1); envia(0, 70 + (aperto / 4) * 150, W, 130); } break; }
            case XCB_BUTTON_RELEASE: if (aperto >= 0) { celula(aperto, 0); envia(0, 70 + (aperto / 4) * 150, W, 130); aperto = -1; } break;
            }
            free(e);
        }
        if (xcb_connection_has_error(cx)) break;
        time_t t = time(NULL); int prazo = (60 - t % 60) * 1000;   /* acorda só na virada do minuto */
        struct pollfd p = {fd, POLLIN, 0};
        if (poll(&p, 1, prazo) == 0) { barra(); envia(0, 0, W, 40); }
    }
    xcb_destroy_window(cx, win); xcb_disconnect(cx); return 0;
}
