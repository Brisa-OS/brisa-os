/*
 * estacao.h — base comum dos apps da Estação A13 (lancador, menu-iniciar, alternador,
 * configuracoes, calculadora, arquivos...). Só cabeçalho: inclua e use.
 *  - Configurações em /mnt/sd/estacao.conf (chave=valor; sem SD: /tmp/estacao.conf).
 *  - Tema claro/escuro (chave "tema"), cores comuns e desenho de cartões/botões em cairo.
 */
#ifndef ESTACAO_H
#define ESTACAO_H
#include <cairo/cairo.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static __attribute__((unused)) const char *(*est_tr)(const char *) = 0;   /* 19/12: o idioma.h liga a tradução (idioma_inicia) */
#define EST_TR(s) (est_tr ? est_tr(s) : (s))
static __attribute__((unused)) const char *est_conf_arq(void) {
    return access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf";
}
/* lê "chave=valor"; devolve padrao se não houver */
static __attribute__((unused)) const char *conf_le(const char *k, const char *padrao) {
    static char v[256]; char l[320]; size_t n = strlen(k);
    FILE *f = fopen(est_conf_arq(), "r"); if (!f) return padrao;
    while (fgets(l, sizeof l, f))
        if (!strncmp(l, k, n) && l[n] == '=') { l[strcspn(l, "\r\n")] = 0; snprintf(v, sizeof v, "%s", l + n + 1); fclose(f); return v; }
    fclose(f); return padrao;
}
static __attribute__((unused)) int conf_le_int(const char *k, int padrao) { const char *v = conf_le(k, NULL); return v ? atoi(v) : padrao; }
/* grava (substitui a linha da chave, mantém as outras) */
static __attribute__((unused)) void conf_grava(const char *k, const char *val) {
    char tmp[300], l[320]; size_t n = strlen(k); snprintf(tmp, sizeof tmp, "%s.novo", est_conf_arq());
    FILE *f = fopen(est_conf_arq(), "r"), *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return; }
    if (f) { while (fgets(l, sizeof l, f)) if (!(!strncmp(l, k, n) && l[n] == '=')) fputs(l, o); fclose(f); }
    /* sem sync(): no SD ele travava o app por segundos (menu, Configurações); o S05cartao já
       descarrega no cartão a cada 2 s */
    fprintf(o, "%s=%s\n", k, val); fclose(o); rename(tmp, est_conf_arq());
}

/* ---- tema ---- */
typedef struct {
    const char *fundo1, *fundo2;      /* degradê da tela */
    const char *cartao, *cartao_ap;   /* cartão normal / apertado */
    const char *texto, *texto2;       /* texto principal / secundário */
    const char *barra, *barra_txt;    /* cabeçalhos */
    const char *lateral, *destaque;   /* coluna lateral / seleção e botões primários */
    const char *perigo, *ok;          /* fechar/remover; confirmar/ligado */
    const char *sombra;
    int escuro;
} Tema;
static const Tema TEMA_CLARO  = {"#e1edf7", "#c7dbef", "#ffffff", "#cfe0f2", "#1d3550", "#4a6178",
                                 "#1f3b57", "#ffffff", "#d5e2ef", "#2d6cdf", "#c0504d", "#2e9e5b", "#000000", 0};
static const Tema TEMA_ESCURO = {"#1a2532", "#0e151d", "#243445", "#31475e", "#e6eef6", "#9fb3c8",
                                 "#0b1219", "#e6eef6", "#16212c", "#3b82f6", "#d9534f", "#34b36b", "#000000", 1};
/* 23/12 (pedido do Alan, docs/34 §10): tema por interface. Na Clássica, todos os nossos apps ganham o estilo dela
   (barra azul-marinho, cartões brancos com contorno fino, cantos pequenos, azul mais sóbrio); na Retrô, o cinza/azul do
   IceWM (brisa-retro: C3C7CB / 0A3D6B), cantos quase retos e relevo de 1 px. A Completa (e a Sob Medida) ficam com o
   tema de sempre. Escolha no tema_carrega(), pela chave interface= (EST_INTERFACE= no ambiente: prévias e testes). */
/* 23/12 (C98, docs/34 §12): a Clássica passou ao estilo genérico dos anos 90 — superfície cinza C0C0C0, relevo 3D de
   2 px, barra/seleção azul-marinho 000080 (degradê até 1084D0) com texto branco, campos brancos afundados, cantos
   retos. Só o estilo da época: nenhum logotipo, ícone ou fonte de terceiros (a fonte segue a do sistema). */
static const Tema TEMA_CLASSICO = {"#c0c0c0", "#c0c0c0", "#c0c0c0", "#b4b4b4", "#000000", "#3c3c3c",
                                   "#000080", "#ffffff", "#ffffff", "#000080", "#a00000", "#006f00", "#000000", 0};
static const Tema TEMA_CLASSICO_ESCURO = {"#3a3a3a", "#3a3a3a", "#4a4a4a", "#404040", "#f0f0f0", "#c4c4c4",
                                          "#000080", "#ffffff", "#262626", "#1c4fa8", "#ff7a70", "#5fd47a", "#000000", 1};
/* relevo 3D (Clássica): externo claro, interno claro, interno escuro, externo escuro */
typedef struct { const char *luz, *luz2, *sombra2, *sombra, *campo; } EstRelevo;
static const EstRelevo EST_REL_CLARO = {"#ffffff", "#dfdfdf", "#808080", "#0a0a0a", "#ffffff"};
static const EstRelevo EST_REL_ESCURO = {"#8c8c8c", "#5e5e5e", "#262626", "#0a0a0a", "#1e1e1e"};
static EstRelevo EST_REL;
/* métricas do tema (C98): os apps leem as medidas daqui em vez de constantes. EST_MET_PADRAO = os números de sempre
   (Completa, Sob Medida, Retrô: saem idênticas pixel a pixel); EST_MET_CLASSICO = mais compacto. O desenho pode ficar
   menor, mas a ZONA de toque continua ≥ 44 px (est_zona_alvo). */
typedef struct {
    int lateral, lateral_ret;   /* largura da coluna lateral: paisagem (com rótulos) / retrato (só ícones) */
    int item_lat;               /* altura máxima do item da coluna lateral (zona contínua) */
    int ic_lat; double fonte_lat;   /* ícone e fonte do item da coluna lateral */
    int linha, linha_ret;       /* linha com controle (paisagem / retrato) */
    int linha_info;             /* linha de informação */
    int botao_h; double botao_f;    /* altura desenhada dos botões da linha; fator da largura */
    int margem, pad, espaco;    /* margem do conteúdo, recuo dentro do cartão, espaço depois de um grupo */
    int cab_h, cab_ic, cab_pad; /* cabeçalho de seção: altura total, ícone, recuo de cima */
    double titulo, desc, rotulo, sub, grupo;   /* fontes: título da seção, descrição, rótulo da linha, subtítulo, título do grupo */
    int grupo_h;                /* altura do título do grupo */
} EstMetricas;
static const EstMetricas EST_MET_PADRAO = {200, 66, 44, 26, 13.5, 58, 74, 40, 38, 1.0, 18, 14, 16, 68, 42, 10,
                                           19, 12, 14.5, 11.5, 11.5, 22};
static const EstMetricas EST_MET_CLASSICO = {176, 60, 44, 20, 12, 44, 62, 30, 30, 0.78, 10, 10, 10, 40, 28, 6,
                                             15, 10.5, 12.5, 10.5, 11, 18};
static EstMetricas EST_M;
/* 24/12 (retorno do Alan, docs/34 §13): a Retrô usa o mesmo mecanismo do C98 (relevo de 2 px, botões, campos e caixas de
   marcar em relevo, métricas próprias) com as cores do tema "brisa-retro" do IceWM: face C3C7CB, título azul 0A3D6B
   liso (o IceWM não tem degradê), luz FFFFFF/DDE0E3, sombra 737880/1A1C21 (as do gera-tema-retro.py). */
static const Tema TEMA_RETRO = {"#c3c7cb", "#c3c7cb", "#c3c7cb", "#b3b8bd", "#101214", "#3e454c",
                                "#0a3d6b", "#ffffff", "#ffffff", "#0a3d6b", "#a33a35", "#1f7a3a", "#000000", 0};
static const Tema TEMA_RETRO_ESCURO = {"#2b3036", "#2b3036", "#3a4047", "#4a5159", "#e8eaec", "#aab1b8",
                                       "#0a3d6b", "#ffffff", "#262a2f", "#2f6aa3", "#ff7a70", "#5fd47a", "#000000", 1};
static const EstRelevo EST_REL_RETRO = {"#ffffff", "#dde0e3", "#737880", "#1a1c21", "#ffffff"};
static const EstRelevo EST_REL_RETRO_ESCURO = {"#6a727b", "#4a5159", "#1e2226", "#0a0b0d", "#1b1e22"};
/* métricas da Retrô: um meio-termo entre o padrão e a Clássica (fontes do IceWM: 13–15) */
static const EstMetricas EST_MET_RETRO = {184, 62, 44, 22, 13, 48, 64, 34, 34, 0.85, 12, 12, 12, 46, 30, 8,
                                          16, 11, 13.5, 11, 11.5, 20};
static Tema T;
/* estilo do desenho: 0 moderno (Completa), 1 clássico, 2 retrô. EST_RAIO multiplica todos os cantos (est_ret) */
static int EST_ESTILO; static double EST_RAIO = 1.0;
/* estilos com relevo 3D (C98): Clássica (1) e Retrô (2); o que muda entre elas está no tema, no EST_REL e no EST_M */
#define EST_98 (EST_ESTILO == 1 || EST_ESTILO == 2)
/* tamanho do texto global (Configurações → Tela; chave fonte=90|100|115|125, em %): aplicado no
   est_texto, então vale para todos os nossos apps, ao vivo (o tema é relido a cada redesenho) */
static double EST_FONTE = 1.0;
/* tema, fonte e interface numa leitura só do estacao.conf (antes: 2 aberturas; 23/12: 1, com a interface junto) */
static __attribute__((unused)) void tema_carrega(void) {
    char l[320], tema[24] = "claro", itf[24] = "completa"; int f = 100;
    FILE *fp = fopen(est_conf_arq(), "r");
    if (fp) {
        while (fgets(l, sizeof l, fp)) {
            l[strcspn(l, "\r\n")] = 0;
            if (!strncmp(l, "tema=", 5)) snprintf(tema, sizeof tema, "%s", l + 5);
            else if (!strncmp(l, "fonte=", 6)) f = atoi(l + 6);
            else if (!strncmp(l, "interface=", 10)) snprintf(itf, sizeof itf, "%s", l + 10);
        }
        fclose(fp);
    }
    const char *ei = getenv("EST_INTERFACE"); if (ei && *ei) snprintf(itf, sizeof itf, "%s", ei);
    int escuro = !strcmp(tema, "escuro");
    EST_M = EST_MET_PADRAO; EST_REL = escuro ? EST_REL_ESCURO : EST_REL_CLARO;
    if (!strcmp(itf, "classica")) { T = escuro ? TEMA_CLASSICO_ESCURO : TEMA_CLASSICO; EST_ESTILO = 1; EST_RAIO = 0.01; EST_M = EST_MET_CLASSICO; }
    else if (!strcmp(itf, "retro")) { T = escuro ? TEMA_RETRO_ESCURO : TEMA_RETRO; EST_ESTILO = 2; EST_RAIO = 0.01; EST_M = EST_MET_RETRO;
                                      EST_REL = escuro ? EST_REL_RETRO_ESCURO : EST_REL_RETRO; }
    else { T = escuro ? TEMA_ESCURO : TEMA_CLARO; EST_ESTILO = 0; EST_RAIO = 1.0; }
    if (f < 80 || f > 140) f = 100;
    EST_FONTE = f / 100.0;
}

/* ---- desenho ---- */
static __attribute__((unused)) void est_cor(cairo_t *c, const char *s, double a) {
    /* 08/12: cor nula (tema ainda não carregado) derrubava o lançador no boot com SIGSEGV → cinza neutro */
    unsigned v = (s && s[0] == '#') ? strtoul(s + 1, NULL, 16) : 0x808080;
    cairo_set_source_rgba(c, ((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a);
}
static __attribute__((unused)) void est_ret(cairo_t *c, double x, double y, double w, double h, double r) {
    if (EST_RAIO < 0.05) { cairo_rectangle(c, x, y, w, h); return; }   /* Clássica (C98): cantos retos */
    if (EST_RAIO != 1.0) { r *= EST_RAIO; double m = (w < h ? w : h) / 2; if (r > m) r = m; if (r < 0.5) r = 0.5; }
    cairo_new_sub_path(c);
    cairo_arc(c, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(c, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(c, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(c, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(c);
}
static __attribute__((unused)) void est_fundo(cairo_t *c, int w, int h) {
    if (EST_98) { est_cor(c, T.fundo1, 1); cairo_paint(c); return; }   /* C98/Retrô: superfície lisa (sem degradê) */
    unsigned a = strtoul(T.fundo1 + 1, NULL, 16), b = strtoul(T.fundo2 + 1, NULL, 16);
    cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, h);
    cairo_pattern_add_color_stop_rgb(g, 0, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0);
    cairo_pattern_add_color_stop_rgb(g, 1, ((b >> 16) & 255) / 255.0, ((b >> 8) & 255) / 255.0, (b & 255) / 255.0);
    cairo_set_source(c, g); cairo_paint(c); cairo_pattern_destroy(g); (void)w;
}
/* relevo de 1 px (Retrô): claro em cima/à esquerda, escuro embaixo/à direita (afundado = invertido) */
static __attribute__((unused)) void est_relevo(cairo_t *c, double x, double y, double w, double h, int afundado) {
    cairo_new_path(c); cairo_set_line_width(c, 1);
    est_cor(c, afundado ? "#5d646b" : "#ffffff", T.escuro ? 0.35 : 0.9);
    cairo_move_to(c, x + 0.5, y + h - 0.5); cairo_line_to(c, x + 0.5, y + 0.5); cairo_line_to(c, x + w - 0.5, y + 0.5); cairo_stroke(c);
    est_cor(c, afundado ? "#ffffff" : "#5d646b", T.escuro ? 0.6 : 0.9);
    cairo_move_to(c, x + w - 0.5, y + 0.5); cairo_line_to(c, x + w - 0.5, y + h - 0.5); cairo_line_to(c, x + 0.5, y + h - 0.5); cairo_stroke(c);
}
/* relevo 3D de 2 px (Clássica, C98), em pixels inteiros (nítido). modo: 0 elevado (botão, placa), 1 apertado (botão
   afundado), 2 campo (caixa de texto/lista: branco afundado), 3 moldura gravada (grupo) */
static __attribute__((unused)) void est_relevo3d(cairo_t *c, double x, double y, double w, double h, int modo) {
    x = floor(x + 0.5); y = floor(y + 0.5); w = floor(w + 0.5); h = floor(h + 0.5);
    if (w < 4 || h < 4) return;
    const char *q[4];   /* externo cima/esq, externo baixo/dir, interno cima/esq, interno baixo/dir */
    if (modo == 1)      { q[0] = EST_REL.sombra;  q[1] = EST_REL.luz; q[2] = EST_REL.sombra2; q[3] = EST_REL.luz2; }
    else if (modo == 2) { q[0] = EST_REL.sombra2; q[1] = EST_REL.luz; q[2] = EST_REL.sombra;  q[3] = EST_REL.luz2; }
    else if (modo == 3) { q[0] = EST_REL.sombra2; q[1] = EST_REL.luz; q[2] = EST_REL.luz;     q[3] = EST_REL.sombra2; }
    else                { q[0] = EST_REL.luz;     q[1] = EST_REL.sombra; q[2] = EST_REL.luz2; q[3] = EST_REL.sombra2; }
    cairo_new_path(c);
    for (int k = 0; k < 2; k++) {
        double a = x + k, b = y + k, l = w - 2 * k, m = h - 2 * k;
        est_cor(c, q[2 * k], 1); cairo_rectangle(c, a, b, l - 1, 1); cairo_rectangle(c, a, b, 1, m - 1); cairo_fill(c);
        est_cor(c, q[2 * k + 1], 1); cairo_rectangle(c, a, b + m - 1, l, 1); cairo_rectangle(c, a + l - 1, b, 1, m); cairo_fill(c);
    }
}
/* cor do rótulo de um botão no estilo C98 (face cinza): a cor do app vira cor do texto; cinzas/claras viram o texto
   do tema (legível sobre o cinza) */
static __attribute__((unused)) const char *est_98_txt(const char *cor) {
    unsigned v = (cor && cor[0] == '#') ? strtoul(cor + 1, NULL, 16) : 0x808080;
    int r = (v >> 16) & 255, g = (v >> 8) & 255, b = v & 255, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    double l = (0.299 * r + 0.587 * g + 0.114 * b) / 255;
    if (mx - mn < 48 || (!T.escuro && l > 0.62) || (T.escuro && l < 0.38)) return T.texto;
    return cor;
}
/* botão C98: face do tema, relevo (afunda com apertado), botão principal (destaque/ok) com moldura preta */
static __attribute__((unused)) void est_botao98(cairo_t *c, double x, double y, double w, double h, const char *rot, const char *cor, double tam, int negrito, int apertado) {
    x = floor(x + 0.5); y = floor(y + 0.5); w = floor(w + 0.5); h = floor(h + 0.5);
    int principal = cor && (!strcmp(cor, T.destaque) || !strcmp(cor, T.ok));
    est_cor(c, T.cartao, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c);
    if (principal) {   /* moldura preta de 1 px do botão principal */
        est_cor(c, EST_REL.sombra, 1); cairo_rectangle(c, x, y, w, 1); cairo_rectangle(c, x, y + h - 1, w, 1);
        cairo_rectangle(c, x, y, 1, h); cairo_rectangle(c, x + w - 1, y, 1, h); cairo_fill(c);
        est_relevo3d(c, x + 1, y + 1, w - 2, h - 2, apertado);
    }
    else est_relevo3d(c, x, y, w, h, apertado);
    double d = apertado ? 1 : 0;
    est_cor(c, est_98_txt(cor), 1);
    cairo_select_font_face(c, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    {   /* mesmo corte de tamanho do est_texto */
        double t = tam * EST_FONTE; cairo_set_font_size(c, t); cairo_text_extents_t te; cairo_text_extents(c, rot, &te);
        while (te.x_advance > w - 12 && t > 8) { t -= 0.5; cairo_set_font_size(c, t); cairo_text_extents(c, rot, &te); }
        cairo_move_to(c, floor(x + (w - te.x_advance) / 2 + d), floor(y + h / 2 + t * 0.36 + d + 0.5)); cairo_show_text(c, rot); cairo_new_path(c);
    }
}
static __attribute__((unused)) void est_cartao(cairo_t *c, double x, double y, double w, double h, int apertado) {
    if (EST_98) {   /* Clássica C98: placa cinza com relevo de 2 px (apertada = afundada) */
        est_cor(c, apertado ? T.cartao_ap : T.cartao, 1); cairo_rectangle(c, floor(x + 0.5), floor(y + 0.5), floor(w + 0.5), floor(h + 0.5)); cairo_fill(c);
        est_relevo3d(c, x, y, w, h, apertado ? 1 : 0);
        return;
    }
    est_cor(c, T.sombra, T.escuro ? 0.35 : 0.09); est_ret(c, x + 1, y + 3, w, h, 14); cairo_fill(c);
    est_cor(c, apertado ? T.cartao_ap : T.cartao, 1); est_ret(c, x, y, w, h, 14); cairo_fill(c);
}
/* texto; alinh: 0 esquerda, 1 centro, 2 direita; reduz a fonte até caber em maxw (0 = sem limite) */
static __attribute__((unused)) double est_texto(cairo_t *c, const char *s, double x, double y, double tam, int negrito, int alinh, double maxw) {
    tam *= EST_FONTE;
    cairo_select_font_face(c, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(c, tam); cairo_text_extents_t te; cairo_text_extents(c, s, &te);
    while (maxw > 0 && te.x_advance > maxw && tam > 8) { tam -= 0.5; cairo_set_font_size(c, tam); cairo_text_extents(c, s, &te); }
    double x0 = alinh == 1 ? x - te.x_advance / 2 : alinh == 2 ? x - te.x_advance : x;
    /* 23/12: sem o new_path, o ponto corrente que o show_text deixa no fim do texto virava um RISCO até o próximo
       cairo_arc (bolinhas do PIN no bloqueio-tela). Vale para todos os apps. */
    cairo_move_to(c, x0, y); cairo_show_text(c, s); cairo_new_path(c); return te.x_advance;
}
/* botão arredondado com rótulo centralizado */
static __attribute__((unused)) void est_botao(cairo_t *c, double x, double y, double w, double h, const char *rot, const char *cor, double tam) {
    if (EST_98) { est_botao98(c, x, y, w, h, rot, cor, tam, 1, 0); return; }
    est_cor(c, cor, 1); est_ret(c, x, y, w, h, 12); cairo_fill(c);
    est_cor(c, "#ffffff", 1); est_texto(c, rot, x + w / 2, y + h / 2 + tam * 0.36, tam, 1, 1, w - 10);
}
/* cabeçalho padrão com título e botão ✕ (área de toque: x > w-72) */
/* barra de título C98: degradê azul-marinho 000080 → 1084D0 (um padrão linear por desenho: barato) */
static __attribute__((unused)) void est_barra98(cairo_t *c, double x, double y, double w, double h) {
    if (EST_ESTILO == 2) { est_cor(c, T.barra, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c); return; }   /* Retrô: azul liso do IceWM */
    cairo_pattern_t *g = cairo_pattern_create_linear(x, 0, x + w, 0);
    cairo_pattern_add_color_stop_rgb(g, 0, 0, 0, 0x80 / 255.0); cairo_pattern_add_color_stop_rgb(g, 1, 0x10 / 255.0, 0x84 / 255.0, 0xd0 / 255.0);
    cairo_set_source(c, g); cairo_rectangle(c, x, y, w, h); cairo_fill(c); cairo_pattern_destroy(g);
}
static __attribute__((unused)) void est_cabecalho(cairo_t *c, int w, const char *titulo, int alt) {
    if (EST_98) {   /* C98: barra em degradê, título branco, ✕ cinza em relevo (mesma zona: x > w-72) */
        est_barra98(c, 0, 0, w, alt);
        est_cor(c, T.barra_txt, 1); est_texto(c, titulo, 12, alt / 2.0 + 6, 15, 1, 0, w - 90);
        double bw = 40, bh = alt - 12 < 34 ? alt - 12 : 34, bx = w - bw - 8, by = (alt - bh) / 2.0;
        est_cor(c, T.cartao, 1); cairo_rectangle(c, floor(bx), floor(by), bw, floor(bh)); cairo_fill(c); est_relevo3d(c, bx, by, bw, bh, 0);
        est_cor(c, T.texto, 1); cairo_set_line_width(c, 2.5); cairo_set_line_cap(c, CAIRO_LINE_CAP_SQUARE);
        double cx = floor(bx + bw / 2) + 0.5, cy = floor(by + bh / 2) + 0.5;
        cairo_move_to(c, cx - 6, cy - 6); cairo_line_to(c, cx + 6, cy + 6); cairo_move_to(c, cx + 6, cy - 6); cairo_line_to(c, cx - 6, cy + 6); cairo_stroke(c);
        return;
    }
    est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, w, alt); cairo_fill(c);
    est_cor(c, T.barra_txt, 1); est_texto(c, titulo, 18, alt / 2.0 + 7, 19, 1, 0, w - 110);
    est_cor(c, T.perigo, 1); est_ret(c, w - 60, (alt - 36) / 2.0, 52, 36, 10); cairo_fill(c);
    est_cor(c, "#ffffff", 1); cairo_set_line_width(c, 3); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
    double cx = w - 34, cy = alt / 2.0;
    cairo_move_to(c, cx - 8, cy - 8); cairo_line_to(c, cx + 8, cy + 8); cairo_move_to(c, cx + 8, cy - 8); cairo_line_to(c, cx - 8, cy + 8); cairo_stroke(c);
}
/* faixa de ferramentas sem título/✕ (apps normais: o título e o ✕ ficam na barra do Matchbox) */
static __attribute__((unused)) void est_faixa(cairo_t *c, int w, const char *txt, int alt) {
    if (EST_98) est_barra98(c, 0, 0, w, alt); else { est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, w, alt); cairo_fill(c); }
    if (txt && *txt) { est_cor(c, T.barra_txt, 1); est_texto(c, txt, 14, alt / 2.0 + 6, 14, 1, 0, w - 28); }
}
/* ---- ícones vetoriais (08/12): mesma linguagem visual da Loja 3.0 em todos os apps ----
 * est_glifo(cr, nome, cx, cy, tam, cor, alfa): glifo de traço centrado em (cx, cy), caixa ~tam px.
 * Nomes: estrela grade globo documento play controle joystick chave codigo pulso escudo engrenagem pontos sol som
 *        wifi teclado relogio chip setas check sacola imagem energia lua mao sino cronometro ampulheta calendario casa pasta pendrive nuvem */
static __attribute__((unused)) void est_glifo(cairo_t *c, const char *n, double cx, double cy, double tam, const char *cor, double alfa) {
    cairo_save(c); cairo_new_path(c); cairo_translate(c, cx, cy); cairo_scale(c, tam / 24.0, tam / 24.0);
    est_cor(c, cor, alfa); cairo_set_line_width(c, 2.2); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);
#define EQ(x) (!strcmp(n, x))
    if (EQ("estrela")) {
        for (int i = 0; i < 10; i++) { double a = -M_PI / 2 + i * M_PI / 5, r = i % 2 ? 4.6 : 10.5;
            if (i) cairo_line_to(c, r * cos(a), r * sin(a)); else cairo_move_to(c, r * cos(a), r * sin(a)); }
        cairo_close_path(c); cairo_fill(c);
    } else if (EQ("grade")) {
        for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { est_ret(c, -9 + j * 10, -9 + i * 10, 8, 8, 2); cairo_fill(c); }
    } else if (EQ("globo")) {
        cairo_arc(c, 0, 0, 9.5, 0, 2 * M_PI); cairo_stroke(c);
        cairo_save(c); cairo_scale(c, 0.45, 1); cairo_arc(c, 0, 0, 9.5, 0, 2 * M_PI); cairo_restore(c); cairo_stroke(c);
        cairo_move_to(c, -9.5, 0); cairo_line_to(c, 9.5, 0); cairo_move_to(c, -8, -4.5); cairo_line_to(c, 8, -4.5);
        cairo_move_to(c, -8, 4.5); cairo_line_to(c, 8, 4.5); cairo_stroke(c);
    } else if (EQ("documento")) {
        est_ret(c, -7.5, -10, 15, 20, 2.5); cairo_stroke(c);
        for (int i = 0; i < 3; i++) { cairo_move_to(c, -3.5, -4 + i * 4.5); cairo_line_to(c, i == 2 ? 1 : 3.5, -4 + i * 4.5); } cairo_stroke(c);
    } else if (EQ("play")) {
        cairo_arc(c, 0, 0, 10, 0, 2 * M_PI); cairo_stroke(c);
        cairo_move_to(c, -3, -5.5); cairo_line_to(c, 6, 0); cairo_line_to(c, -3, 5.5); cairo_close_path(c); cairo_fill(c);
    } else if (EQ("controle")) {
        est_ret(c, -11.5, -6.5, 23, 13, 6.5); cairo_stroke(c);
        cairo_move_to(c, -8.5, 0); cairo_line_to(c, -3.5, 0); cairo_move_to(c, -6, -2.5); cairo_line_to(c, -6, 2.5); cairo_stroke(c);
        cairo_arc(c, 4, 1.5, 1.6, 0, 2 * M_PI); cairo_fill(c); cairo_arc(c, 7.5, -1.5, 1.6, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("joystick")) {
        est_ret(c, -9, 4, 18, 6.5, 2.5); cairo_stroke(c);
        cairo_move_to(c, 0, 4); cairo_line_to(c, 0, -4); cairo_stroke(c); cairo_arc(c, 0, -6.5, 3.8, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("chave")) {
        cairo_set_line_width(c, 3.4); cairo_move_to(c, -8, 8); cairo_line_to(c, 2, -2); cairo_stroke(c);
        cairo_set_line_width(c, 2.2); cairo_arc(c, 4.5, -4.5, 5, M_PI * 0.05, M_PI * 1.45); cairo_stroke(c);
    } else if (EQ("codigo")) {
        cairo_move_to(c, -5, -6); cairo_line_to(c, -11, 0); cairo_line_to(c, -5, 6);
        cairo_move_to(c, 5, -6); cairo_line_to(c, 11, 0); cairo_line_to(c, 5, 6);
        cairo_move_to(c, 2, -9); cairo_line_to(c, -2, 9); cairo_stroke(c);
    } else if (EQ("pulso")) {
        cairo_move_to(c, -11, 1); cairo_line_to(c, -5.5, 1); cairo_line_to(c, -2.5, -8); cairo_line_to(c, 2, 8);
        cairo_line_to(c, 5, 1); cairo_line_to(c, 11, 1); cairo_stroke(c);
    } else if (EQ("escudo")) {
        cairo_move_to(c, 0, -10.5); cairo_curve_to(c, 3, -8, 6, -7.5, 9, -7.5); cairo_line_to(c, 9, 0);
        cairo_curve_to(c, 9, 5, 5, 8.5, 0, 10.5); cairo_curve_to(c, -5, 8.5, -9, 5, -9, 0); cairo_line_to(c, -9, -7.5);
        cairo_curve_to(c, -6, -7.5, -3, -8, 0, -10.5); cairo_close_path(c); cairo_stroke(c);
        cairo_move_to(c, -4, 0); cairo_line_to(c, -1, 3); cairo_line_to(c, 4.5, -3); cairo_stroke(c);
    } else if (EQ("engrenagem")) {
        for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 7 * cos(a), 7 * sin(a)); cairo_line_to(c, 10.5 * cos(a), 10.5 * sin(a)); }
        cairo_set_line_width(c, 3); cairo_stroke(c); cairo_set_line_width(c, 2.2);
        cairo_arc(c, 0, 0, 6.8, 0, 2 * M_PI); cairo_stroke(c); cairo_arc(c, 0, 0, 2.6, 0, 2 * M_PI); cairo_stroke(c);
    } else if (EQ("pontos")) {
        for (int i = -1; i <= 1; i++) { cairo_arc(c, i * 7, 0, 2.4, 0, 2 * M_PI); cairo_fill(c); }
    } else if (EQ("sol")) {
        cairo_arc(c, 0, 0, 5, 0, 2 * M_PI); cairo_stroke(c);
        for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 8 * cos(a), 8 * sin(a)); cairo_line_to(c, 10.8 * cos(a), 10.8 * sin(a)); }
        cairo_stroke(c);
    } else if (EQ("som")) {
        cairo_move_to(c, -10, -4); cairo_line_to(c, -5, -4); cairo_line_to(c, 1, -9); cairo_line_to(c, 1, 9); cairo_line_to(c, -5, 4);
        cairo_line_to(c, -10, 4); cairo_close_path(c); cairo_fill(c);
        for (int i = 1; i <= 2; i++) { cairo_new_sub_path(c); cairo_arc(c, 1, 0, 4.5 * i, -M_PI / 3.5, M_PI / 3.5); cairo_stroke(c); }
    } else if (EQ("wifi")) {
        for (int i = 1; i <= 3; i++) { cairo_new_sub_path(c); cairo_arc(c, 0, 8, 5.5 * i, -M_PI * 0.78, -M_PI * 0.22); cairo_stroke(c); }
        cairo_arc(c, 0, 8, 1.9, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("teclado")) {
        est_ret(c, -11, -7, 22, 14, 2.5); cairo_stroke(c);
        for (int i = 0; i < 4; i++) { cairo_rectangle(c, -7.5 + i * 4.5, -3.5, 2.5, 2.5); cairo_fill(c); }
        cairo_rectangle(c, -5, 2, 10, 2); cairo_fill(c);
    } else if (EQ("mao")) {   /* toque: dedo indicador */
        cairo_move_to(c, -2, 9); cairo_line_to(c, -6, 2); cairo_curve_to(c, -7, 0, -4.5, -1, -3.5, 1); cairo_line_to(c, -2, 3);
        cairo_line_to(c, -2, -8); cairo_curve_to(c, -2, -10.5, 2, -10.5, 2, -8); cairo_line_to(c, 2, -1);
        cairo_curve_to(c, 7, -1, 8, 0, 8, 3); cairo_line_to(c, 7, 9); cairo_stroke(c);
    } else if (EQ("relogio")) {
        cairo_arc(c, 0, 0, 10, 0, 2 * M_PI); cairo_stroke(c);
        cairo_move_to(c, 0, -6); cairo_line_to(c, 0, 0); cairo_line_to(c, 4.5, 3); cairo_stroke(c);
    } else if (EQ("chip")) {
        est_ret(c, -7, -7, 14, 14, 2); cairo_stroke(c); est_ret(c, -3, -3, 6, 6, 1); cairo_fill(c);
        for (int i = -1; i <= 1; i++) {
            cairo_move_to(c, i * 4, -7); cairo_line_to(c, i * 4, -10.5); cairo_move_to(c, i * 4, 7); cairo_line_to(c, i * 4, 10.5);
            cairo_move_to(c, -7, i * 4); cairo_line_to(c, -10.5, i * 4); cairo_move_to(c, 7, i * 4); cairo_line_to(c, 10.5, i * 4);
        }
        cairo_stroke(c);
    } else if (EQ("setas")) {
        cairo_arc(c, 0, 0, 8.5, -M_PI * 0.15, M_PI * 1.25); cairo_stroke(c);
        double ex = 8.5 * cos(-M_PI * 0.15), ey = 8.5 * sin(-M_PI * 0.15);
        cairo_move_to(c, ex - 5.5, ey - 2); cairo_line_to(c, ex + 0.5, ey + 3.5); cairo_line_to(c, ex + 4, ey - 4.5); cairo_stroke(c);
    } else if (EQ("check")) {
        cairo_set_line_width(c, 2.8); cairo_move_to(c, -8, 0); cairo_line_to(c, -2, 6); cairo_line_to(c, 8.5, -6); cairo_stroke(c);
    } else if (EQ("sacola")) {
        est_ret(c, -9, -3, 18, 13, 3); cairo_stroke(c); cairo_arc(c, 0, -3, 5, M_PI, 2 * M_PI); cairo_stroke(c);
    } else if (EQ("imagem")) {
        est_ret(c, -11, -8, 22, 16, 2.5); cairo_stroke(c); cairo_arc(c, 4.5, -3, 2, 0, 2 * M_PI); cairo_fill(c);
        cairo_move_to(c, -9, 6); cairo_line_to(c, -3, -1); cairo_line_to(c, 2, 4); cairo_line_to(c, 5, 2); cairo_line_to(c, 9, 6); cairo_stroke(c);
    } else if (EQ("energia")) {
        cairo_arc(c, 0, 1, 9, -M_PI * 0.32, M_PI * 1.32); cairo_stroke(c); cairo_move_to(c, 0, -10); cairo_line_to(c, 0, 0); cairo_stroke(c);
    } else if (EQ("sino")) {
        cairo_move_to(c, -8.5, 5.5); cairo_line_to(c, -6.5, 3); cairo_curve_to(c, -6.5, -3.5, -4.5, -8.5, 0, -8.5);
        cairo_curve_to(c, 4.5, -8.5, 6.5, -3.5, 6.5, 3); cairo_line_to(c, 8.5, 5.5); cairo_close_path(c); cairo_stroke(c);
        cairo_move_to(c, 0, -8.5); cairo_line_to(c, 0, -10.5); cairo_stroke(c); cairo_arc(c, 0, 8.5, 2.3, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("cronometro")) {
        cairo_arc(c, 0, 2, 8.5, 0, 2 * M_PI); cairo_stroke(c); est_ret(c, -2.5, -11, 5, 3, 1); cairo_fill(c);
        cairo_move_to(c, 0, -8); cairo_line_to(c, 0, -6.5); cairo_move_to(c, 6.5, -5); cairo_line_to(c, 8.5, -7);
        cairo_move_to(c, 0, 2); cairo_line_to(c, 3.5, -2.5); cairo_stroke(c);
    } else if (EQ("ampulheta")) {
        cairo_move_to(c, -7.5, -10.5); cairo_line_to(c, 7.5, -10.5); cairo_move_to(c, -7.5, 10.5); cairo_line_to(c, 7.5, 10.5);
        cairo_move_to(c, -5.5, -10.5); cairo_line_to(c, 0, 0); cairo_line_to(c, -5.5, 10.5);
        cairo_move_to(c, 5.5, -10.5); cairo_line_to(c, 0, 0); cairo_line_to(c, 5.5, 10.5); cairo_stroke(c);
        cairo_move_to(c, -3.5, 9); cairo_line_to(c, 3.5, 9); cairo_line_to(c, 0, 4.5); cairo_close_path(c); cairo_fill(c);
    } else if (EQ("calendario")) {
        est_ret(c, -10, -8, 20, 18, 3); cairo_stroke(c); cairo_rectangle(c, -10, -8, 20, 5); cairo_fill(c);
        cairo_move_to(c, -5, -11); cairo_line_to(c, -5, -6); cairo_move_to(c, 5, -11); cairo_line_to(c, 5, -6); cairo_stroke(c);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) { cairo_arc(c, -5 + i * 5, 1.5 + j * 4.5, 1.2, 0, 2 * M_PI); cairo_fill(c); }
    } else if (EQ("casa")) {
        cairo_move_to(c, -10, -1); cairo_line_to(c, 0, -10); cairo_line_to(c, 10, -1); cairo_stroke(c);
        cairo_move_to(c, -7, -3); cairo_line_to(c, -7, 9); cairo_line_to(c, 7, 9); cairo_line_to(c, 7, -3); cairo_stroke(c);
        est_ret(c, -2.5, 2, 5, 7, 1); cairo_fill(c);
    } else if (EQ("pasta")) {
        cairo_move_to(c, -10, -7); cairo_line_to(c, -3, -7); cairo_line_to(c, -1, -4); cairo_line_to(c, 10, -4);
        cairo_line_to(c, 10, 8); cairo_line_to(c, -10, 8); cairo_close_path(c); cairo_stroke(c);
    } else if (EQ("pendrive")) {
        est_ret(c, -5, -4, 10, 14, 2); cairo_stroke(c); cairo_rectangle(c, -3, -10, 6, 6); cairo_stroke(c);
        cairo_rectangle(c, -1.8, -8.5, 1.2, 1.6); cairo_rectangle(c, 0.6, -8.5, 1.2, 1.6); cairo_fill(c);
    } else if (EQ("nuvem")) {
        cairo_new_path(c); cairo_arc(c, -4, 2, 5, M_PI * 0.5, M_PI * 1.5); cairo_arc(c, 1, -3, 6, M_PI * 1.1, M_PI * 1.95);
        cairo_arc(c, 6, 2.5, 4.5, M_PI * 1.5, M_PI * 0.5); cairo_close_path(c); cairo_stroke(c);
    } else if (EQ("lua")) {
        cairo_arc(c, 0, 0, 9.5, 0, 2 * M_PI); cairo_fill(c);
        cairo_set_operator(c, CAIRO_OPERATOR_CLEAR); cairo_arc(c, 5.5, -4.5, 8, 0, 2 * M_PI); cairo_fill(c); cairo_set_operator(c, CAIRO_OPERATOR_OVER);
    }
#undef EQ
    cairo_restore(c);
}
/* item da coluna lateral (Loja 3.0): realce, quadrado colorido com o glifo, rótulo e contador em pílula
   (cont < 0: sem contador; destaca: contador verde, ex.: atualizações) */
/* ---- categorias (19/12): mesmo glifo e cor do menu iniciar (CATS/CAT_ICO/CAT_COR do menu-iniciar.c) para a Loja e
 * quem mais mostrar categorias. est_categoria(nome, &glifo, &cor) devolve 1 se conhece a categoria (chave em português). */
static __attribute__((unused)) int est_categoria(const char *nome, const char **glifo, const char **cor) {
    static const char *t[][3] = {{"Favoritos", "estrela", "#e0a32e"}, {"Todos", "grade", "#2d6cdf"}, {"Internet", "globo", "#3aa0d8"},
        {"Escritório", "documento", "#2f7fd0"}, {"Multimídia", "play", "#d94f8a"}, {"Jogos", "controle", "#8b5cf6"},
        {"Emuladores", "joystick", "#e07a2e"}, {"Utilitários", "chave", "#16a394"}, {"Desenvolvimento", "codigo", "#6b7bd6"},
        {"Diagnóstico", "pulso", "#b5523b"}, {"Segurança", "escudo", "#4f9a2f"}, {"Sistema", "engrenagem", "#5b7894"},
        {"Outros", "pontos", "#8a9bb0"}};
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(nome, t[i][0])) { *glifo = t[i][1]; *cor = t[i][2]; return 1; }
    *glifo = "pontos"; *cor = "#8a9bb0"; return 0;
}
/* caixa arredondada colorida da categoria com o glifo branco, centrada em (cx, cy); sel = item selecionado (fundo claro) */
static __attribute__((unused)) void est_icone_categoria(cairo_t *c, const char *nome, double cx, double cy, double tam, int sel) {
    const char *g, *cor; est_categoria(nome, &g, &cor);
    est_cor(c, sel ? "#ffffff" : cor, sel ? 0.22 : 1); est_ret(c, cx - tam / 2, cy - tam / 2, tam, tam, tam * 0.3); cairo_fill(c);
    est_glifo(c, g, cx, cy, tam * 0.65, "#ffffff", 1);
}
static __attribute__((unused)) void est_item_lateral(cairo_t *c, double x, double y, double w, double h, int sel,
                                                      const char *icone, const char *cor, const char *rot, int cont, int destaca) {
    if (sel) { est_cor(c, T.destaque, 1); est_ret(c, x, y, w, h, 12); cairo_fill(c); }
    double ic = y + h / 2.0;
    if (!rot || !rot[0]) {   /* 19/12: lateral só com ícones (retrato): ícone maior e centrado na caixa de seleção */
        double t = (w < h ? w : h) * 0.62; if (t > 40) t = 40; if (t < 26) t = 26; double cx = x + w / 2.0;
        est_cor(c, sel ? "#ffffff" : cor, sel ? 0.22 : 1); est_ret(c, cx - t / 2, ic - t / 2, t, t, t * 0.3); cairo_fill(c);
        est_glifo(c, icone, cx, ic, t * 0.65, "#ffffff", 1);
        if (cont >= 0 && cont > 0 && destaca) { est_cor(c, T.ok, 1); cairo_arc(c, cx + t / 2, ic - t / 2, 5, 0, 2 * M_PI); cairo_fill(c); }
        return;
    }
    double it = EST_M.ic_lat;   /* C98: ícone e fonte do tema (padrão 26 / 13,5: os números de sempre) */
    est_cor(c, sel ? "#ffffff" : cor, sel ? 0.22 : 1); est_ret(c, x + 8, ic - it / 2, it, it, 8 * it / 26); cairo_fill(c);
    est_glifo(c, icone, x + 8 + it / 2, ic, 17 * it / 26, "#ffffff", 1);
    double lw = w - (it + 24) - (cont >= 0 ? 36 : 6);
    est_cor(c, sel ? "#ffffff" : T.texto, 1);
    {   /* rótulo cortado com "…" */
        char b[64], t[72]; snprintf(b, sizeof b, "%s", rot); snprintf(t, sizeof t, "%s", b);
        cairo_select_font_face(c, "DejaVu Sans", 0, sel ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(c, EST_M.fonte_lat * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(c, t, &te); size_t l = strlen(b);
        while (te.x_advance > lw && l > 1) { do l--; while (l > 0 && (b[l] & 0xC0) == 0x80); b[l] = 0; snprintf(t, sizeof t, "%s…", b); cairo_text_extents(c, t, &te); }
        cairo_move_to(c, x + it + 16, ic + 5); cairo_show_text(c, t);
    }
    if (cont >= 0) {
        char n[12]; snprintf(n, sizeof n, "%d", cont);
        cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(c, n, &te);
        double cw = te.x_advance + 12 < 24 ? 24 : te.x_advance + 12, px = x + w - 8 - cw;
        int d = destaca && cont > 0;
        est_cor(c, d ? T.ok : sel ? "#ffffff" : T.texto2, d ? 1 : sel ? 0.25 : 0.15); est_ret(c, px, ic - 10, cw, 20, 10); cairo_fill(c);
        est_cor(c, d || sel ? "#ffffff" : T.texto2, 1); cairo_move_to(c, px + (cw - te.x_advance) / 2, ic + 4.5); cairo_show_text(c, n);
    }
}
/* cor estável para um nome (categorias): paleta da Loja 3.0 */
static __attribute__((unused)) const char *est_cor_de(const char *s) {
    static const char *pal[] = {"#2d6cdf", "#8b5cf6", "#e07a2e", "#16a394", "#d94f8a", "#4f9a2f", "#c9a227", "#3aa0d8", "#b5523b", "#6b7bd6"};
    unsigned h = 5381; for (const char *p = s; *p; p++) h = h * 33 + (unsigned char)*p; return pal[h % 10];
}
/* botão em pílula: estilo 0 cheio, 1 contorno (ação secundária) */
static __attribute__((unused)) void est_pilula(cairo_t *c, double x, double y, double w, double h, const char *rot, const char *cor, int contorno, double tam) {
    if (EST_98) { est_botao98(c, x, y, w, h, rot, cor, tam, !contorno, 0); return; }   /* C98: botão retangular em relevo */
    if (contorno) {
        est_cor(c, cor, T.escuro ? 0.16 : 0.08); est_ret(c, x, y, w, h, h / 2); cairo_fill(c);
        est_cor(c, cor, 1); cairo_set_line_width(c, 1.6); est_ret(c, x + 0.8, y + 0.8, w - 1.6, h - 1.6, h / 2 - 1); cairo_stroke(c);
        est_cor(c, cor, 1);
    } else { est_cor(c, cor, 1); est_ret(c, x, y, w, h, h / 2); cairo_fill(c); est_cor(c, "#ffffff", 1); }
    est_texto(c, rot, x + w / 2, y + h / 2 + tam * 0.36, tam, 1, 1, w - 16);
}
/* ---- controles comuns que mudam com o estilo (C98, 23/12): o app chama sempre o mesmo; o tema decide o desenho ---- */
/* campo de texto/lista: no padrão, a caixa do app (cor e canto que ele já usava: sai igual; cor NULL = o est_cartao de
   sempre); na Clássica, branco afundado */
static __attribute__((unused)) void est_campo(cairo_t *c, double x, double y, double w, double h, double r, const char *cor) {
    if (EST_98) {
        est_cor(c, EST_REL.campo, 1); cairo_rectangle(c, floor(x + 0.5), floor(y + 0.5), floor(w + 0.5), floor(h + 0.5)); cairo_fill(c);
        est_relevo3d(c, x, y, w, h, 2); return;
    }
    if (!cor) { est_cartao(c, x, y, w, h, 0); return; }
    est_cor(c, cor, 1); est_ret(c, x, y, w, h, r); cairo_fill(c);
}
/* liga/desliga: interruptor deslizante (54×32, x = borda esquerda) no padrão; caixa de marcar na Clássica */
static __attribute__((unused)) void est_interruptor(cairo_t *c, double x, double cy, int ligado) {
    if (EST_98) {
        double t = 22, bx = x + 54 - t, by = floor(cy - t / 2);
        est_cor(c, EST_REL.campo, 1); cairo_rectangle(c, bx, by, t, t); cairo_fill(c); est_relevo3d(c, bx, by, t, t, 2);
        if (ligado) {
            est_cor(c, T.texto, 1); cairo_set_line_width(c, 2.6); cairo_set_line_cap(c, CAIRO_LINE_CAP_SQUARE); cairo_set_line_join(c, CAIRO_LINE_JOIN_MITER);
            cairo_move_to(c, bx + 6, by + 11); cairo_line_to(c, bx + 9.5, by + 15); cairo_line_to(c, bx + 16, by + 7); cairo_stroke(c);
        }
        return;
    }
    est_cor(c, ligado ? T.ok : (T.escuro ? "#4a5d72" : "#b8c6d4"), 1); est_ret(c, x, cy - 16, 54, 32, 16); cairo_fill(c);
    est_cor(c, "#000000", 0.15); cairo_arc(c, ligado ? x + 38 : x + 16, cy + 1.5, 12.5, 0, 2 * M_PI); cairo_fill(c);
    est_cor(c, "#ffffff", 1); cairo_arc(c, ligado ? x + 38 : x + 16, cy, 12.5, 0, 2 * M_PI); cairo_fill(c);
}
/* "− valor +" de x até xd (xd = borda direita), centrado em cy: pílula com dois círculos no padrão; na Clássica, campo
   afundado com dois botões em relevo (altura EST_M.botao_h) */
static __attribute__((unused)) void est_ajuste(cairo_t *c, double x, double xd, double cy, double sw, const char *val) {
    if (EST_98) {
        double h = EST_M.botao_h, bw = h + 4, y = floor(cy - h / 2);
        est_campo(c, x, y, sw, h, 0, NULL);
        for (int k = 0; k < 2; k++) {
            double bx = k ? xd - bw : x; est_botao98(c, bx, y, bw, h, "", NULL, 12, 0, 0);
            double mx = floor(bx + bw / 2) + 0.5, my = y + h / 2;
            est_cor(c, T.texto, 1); cairo_set_line_width(c, 2); cairo_set_line_cap(c, CAIRO_LINE_CAP_BUTT);
            cairo_move_to(c, mx - 5.5, my); cairo_line_to(c, mx + 5.5, my);
            if (k) { cairo_move_to(c, mx, my - 5.5); cairo_line_to(c, mx, my + 5.5); }
            cairo_stroke(c);
        }
        est_cor(c, T.texto, 1); est_texto(c, val, x + sw / 2, cy + 4.5, 12.5, 1, 1, sw - 2 * bw - 8); return;
    }
    est_cor(c, T.escuro ? "#0e151d" : "#e6eef6", 1); est_ret(c, x, cy - 19, sw, 38, 19); cairo_fill(c);
    for (int k = 0; k < 2; k++) {
        double bx = k ? xd - 19 : x + 19;
        est_cor(c, T.destaque, 1); cairo_arc(c, bx, cy, 15, 0, 2 * M_PI); cairo_fill(c);
        est_cor(c, "#ffffff", 1); cairo_set_line_width(c, 2.6); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(c, bx - 6, cy); cairo_line_to(c, bx + 6, cy);
        if (k) { cairo_move_to(c, bx, cy - 6); cairo_line_to(c, bx, cy + 6); }
        cairo_stroke(c);
    }
    est_cor(c, T.texto, 1); est_texto(c, val, x + sw / 2, cy + 5, 14, 1, 1, sw - 84);
}
/* coluna lateral (fundo + divisa): no padrão, a cor lateral com a sombra de 3 px; na Clássica, lista branca afundada */
static __attribute__((unused)) void est_lateral(cairo_t *c, double x, double y, double w, double h, int divisa) {
    if (EST_98) {
        est_cor(c, T.fundo1, 1); cairo_rectangle(c, x, y, w + (divisa ? 3 : 0), h); cairo_fill(c);
        est_campo(c, x + 4, y + 4, w - 6, h - 8, 0, NULL); return;
    }
    est_cor(c, T.lateral, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c);
    if (divisa) { est_cor(c, "#000000", T.escuro ? 0.3 : 0.06); cairo_rectangle(c, x + w, y, 3, h); cairo_fill(c); }
}
/* placa com sombra própria do app (raio r, sombra deslocada 1,3 com alfa claro/escuro); na Clássica, a placa em relevo */
static __attribute__((unused)) void est_placa(cairo_t *c, double x, double y, double w, double h, double r, int apertado, double a_claro, double a_escuro) {
    if (EST_98) { est_cartao(c, x, y, w, h, apertado); return; }
    est_cor(c, "#000000", T.escuro ? a_escuro : a_claro); est_ret(c, x + 1, y + 3, w, h, r); cairo_fill(c);
    est_cor(c, apertado ? T.cartao_ap : T.cartao, 1); est_ret(c, x, y, w, h, r); cairo_fill(c);
}
#ifdef _X11_XLIB_H_
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <signal.h>
/* ---- janelas ----
 * App normal: o Matchbox maximiza ABAIXO da barra de status, com a barra de título (nome + ✕).
 * O ✕ manda WM_DELETE_WINDOW: est_pediu_fechar() reconhece. Tela cheia só para telas de sistema. */
static Atom est_wm_delete;
static __attribute__((unused)) void est_janela_app(Display *dp, Window w, const char *titulo, const char *classe) {
    XStoreName(dp, w, titulo);
    Atom utf8 = XInternAtom(dp, "UTF8_STRING", False), nome = XInternAtom(dp, "_NET_WM_NAME", False);
    XChangeProperty(dp, w, nome, utf8, 8, PropModeReplace, (const unsigned char *)titulo, strlen(titulo));
    XClassHint ch = {(char *)classe, (char *)classe}; XSetClassHint(dp, w, &ch);
    est_wm_delete = XInternAtom(dp, "WM_DELETE_WINDOW", False); XSetWMProtocols(dp, w, &est_wm_delete, 1);
}
/* 23/12 (tema por interface, docs/34 §10): pede um Expose a todas as janelas da lista do WM. Os nossos apps relêem o
   tema a cada redesenho, então trocam de estilo na hora. A casca nova chama uma vez ao subir (troca de interface). */
static __attribute__((unused)) int est_ignora_erro_x(Display *dp, XErrorEvent *e) { (void)dp; (void)e; return 0; }
static __attribute__((unused)) void est_redesenha_todas(Display *dp) {
    Atom t; int f; unsigned long n = 0, resto; unsigned char *p = NULL;
    if (XGetWindowProperty(dp, DefaultRootWindow(dp), XInternAtom(dp, "_NET_CLIENT_LIST", False), 0, 1024, False, XA_WINDOW,
                           &t, &f, &n, &resto, &p) != Success || !p) return;
    Window *w = (Window *)p;
    XSync(dp, False); int (*antes)(Display *, XErrorEvent *) = XSetErrorHandler(est_ignora_erro_x);   /* janela que sumiu no meio */
    for (unsigned long i = 0; i < n; i++) XClearArea(dp, w[i], 0, 0, 0, 0, True);
    XSync(dp, False); XSetErrorHandler(antes); XFree(p);
}
/* pega o foco do teclado para a janela (29/11): chamar ao abrir um campo de texto. Sem isso o X podia
   ficar em "PointerRoot" e as teclas do teclado virtual iam para o próprio teclado (sob o dedo). */
static __attribute__((unused)) void est_foca(Display *dp, Window w) { XSetInputFocus(dp, w, RevertToParent, CurrentTime); XFlush(dp); }
static __attribute__((unused)) int est_pediu_fechar(XEvent *e) {
    return e->type == ClientMessage && (Atom)e->xclient.data.l[0] == est_wm_delete;
}
/* instância única com substituição (28/11): para visualizadores chamados com OUTRO arquivo. Se já
   existe uma janela da classe: substituir=1 fecha a antiga (WM_DELETE e, se não sair, XKillClient) e
   devolve 0 (o novo segue); substituir=0 traz a antiga para a frente e devolve 1 (o novo sai). */
static int est_ja_aberto(Display *dp, const char *classe);
static Window est_acha_janela(Display *dp, const char *classe);
static __attribute__((unused)) int est_unico(Display *dp, const char *classe, int substituir) {
    if (!substituir) return est_ja_aberto(dp, classe);
    Window w = est_acha_janela(dp, classe);
    if (!w) return 0;
    Atom proto = XInternAtom(dp, "WM_PROTOCOLS", False), del = XInternAtom(dp, "WM_DELETE_WINDOW", False);
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = w; e.xclient.message_type = proto;
    e.xclient.format = 32; e.xclient.data.l[0] = del; e.xclient.data.l[1] = CurrentTime;
    XSendEvent(dp, w, False, NoEventMask, &e); XSync(dp, False);
    for (int i = 0; i < 20 && est_acha_janela(dp, classe); i++) usleep(50000);
    if (est_acha_janela(dp, classe)) {
        /* 20/12: SIGTERM antes do XKillClient (matar app GL de uma vez trava a GPU lima; docs/30) */
        Atom a_pid = XInternAtom(dp, "_NET_WM_PID", False), t; int f; unsigned long n, r; unsigned char *p = NULL;
        if (XGetWindowProperty(dp, w, a_pid, 0, 1, False, XA_CARDINAL, &t, &f, &n, &r, &p) == Success && p && n) {
            pid_t pid = (pid_t)*(unsigned long *)p; if (pid > 1) kill(pid, SIGTERM);
        }
        if (p) XFree(p);
        for (int i = 0; i < 50 && est_acha_janela(dp, classe); i++) usleep(100000);
    }
    if (est_acha_janela(dp, classe)) { XKillClient(dp, w); XSync(dp, False); usleep(100000); }
    return 0;
}
/* instância única: se já existe uma janela da classe, traz ela para a frente e devolve 1 (o app
   novo deve sair). Chamar logo depois do XOpenDisplay. */
static __attribute__((unused)) int est_ja_aberto(Display *dp, const char *classe) {
    Window raiz = DefaultRootWindow(dp); Atom lista = XInternAtom(dp, "_NET_CLIENT_LIST", False), t;
    int f; unsigned long n = 0, resto; unsigned char *p = NULL; int achou = 0;
    if (XGetWindowProperty(dp, raiz, lista, 0, 1024, False, XA_WINDOW, &t, &f, &n, &resto, &p) != Success || !p) return 0;
    Window *w = (Window *)p;
    for (unsigned long i = 0; i < n && !achou; i++) {
        XClassHint ch = {0};
        if (XGetClassHint(dp, w[i], &ch)) {
            if (ch.res_name && !strcmp(ch.res_name, classe)) {
                XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = w[i];
                e.xclient.message_type = XInternAtom(dp, "_NET_ACTIVE_WINDOW", False); e.xclient.format = 32;
                e.xclient.data.l[0] = 2; e.xclient.data.l[1] = CurrentTime;
                XSendEvent(dp, raiz, False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(dp);
                achou = 1;
            }
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
        }
    }
    XFree(p);
    return achou;
}
/* procura (sem ativar) a janela de um app pela classe (res_name); 0 se não houver */
static __attribute__((unused)) Window est_acha_janela(Display *dp, const char *classe) {
    Window raiz = DefaultRootWindow(dp), r = 0; Atom lista = XInternAtom(dp, "_NET_CLIENT_LIST", False), t;
    int f; unsigned long n = 0, resto; unsigned char *p = NULL;
    if (XGetWindowProperty(dp, raiz, lista, 0, 1024, False, XA_WINDOW, &t, &f, &n, &resto, &p) != Success || !p) return 0;
    Window *w = (Window *)p;
    for (unsigned long i = 0; i < n && !r; i++) {
        XClassHint ch = {0};
        if (XGetClassHint(dp, w[i], &ch)) {
            if (ch.res_name && !strcmp(ch.res_name, classe)) r = w[i];
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
        }
    }
    XFree(p);
    return r;
}
#endif
/* ícone PNG de /usr/share/estacao/icones/<base>.png (senão padrao.png) */
static __attribute__((unused)) cairo_surface_t *est_icone(const char *base) {
    char p[512]; snprintf(p, sizeof p, "/usr/share/estacao/icones/%s.png", base);
    cairo_surface_t *s = cairo_image_surface_create_from_png(p);
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s); s = cairo_image_surface_create_from_png("/usr/share/estacao/icones/padrao.png");
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s); return NULL;
}
static __attribute__((unused)) void est_desenha_icone(cairo_t *c, cairo_surface_t *ico, double x, double y, double tam) {
    if (!ico) return;
    int iw = cairo_image_surface_get_width(ico); double esc = tam / iw;
    cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, esc, esc);
    cairo_set_source_surface(c, ico, 0, 0); cairo_paint(c); cairo_restore(c);
}
#ifdef _X11_XLIB_H_   /* 15/12: só para apps X (o login desenha no fb, sem Xlib) */
/* colar: busca o texto da área de transferência (CLIPBOARD; o area-transf mantém igual à seleção) e
   acrescenta em dest (sem quebras de linha). Para campos de texto dos nossos apps: chamar quando
   chegar Shift+Insert (tecla "Colar" do teclado virtual) ou Ctrl+V. Devolve quantos bytes colou. */
static __attribute__((unused)) int est_tecla_colar(XKeyEvent *k) {
    KeySym ks = XLookupKeysym(k, 0);
    return (ks == XK_Insert && (k->state & ShiftMask)) || ((ks == XK_v || ks == XK_V) && (k->state & ControlMask));
}
/* 22/12 (docs/08 "Acentos do teclado virtual em Latin-1"): XLookupString em UTF-8. Sem locale UTF-8 o X devolve as letras
   acentuadas do teclado virtual (ç ã é...) em Latin-1 (1 byte) e os campos gravavam bytes inválidos. Mesmo uso do
   XLookupString (b, n = tamanho do buffer, &ks): devolve os bytes em UTF-8 (até 4) e termina com \0 se couber. */
static __attribute__((unused)) int est_lookup(XKeyEvent *k, char *b, int n, KeySym *ks) {
    KeySym s = 0; char t[16]; int r = XLookupString(k, t, sizeof t - 1, &s, NULL); if (ks) *ks = s;
    unsigned cp = 0;
    if (r == 1 && (unsigned char)t[0] >= 0xa0) cp = (unsigned char)t[0];                  /* Latin-1 = Unicode */
    else if (r <= 0 && s >= 0x1000100 && s <= 0x110ffff) cp = (unsigned)(s - 0x1000000);  /* keysym Unicode */
    else if (r <= 0 && s == 0x20ac) cp = 0x20ac;                                          /* EuroSign */
    if (cp) {
        char u[4]; int m;
        if (cp < 0x800) { u[0] = (char)(0xC0 | cp >> 6); u[1] = (char)(0x80 | (cp & 63)); m = 2; }
        else if (cp < 0x10000) { u[0] = (char)(0xE0 | cp >> 12); u[1] = (char)(0x80 | ((cp >> 6) & 63)); u[2] = (char)(0x80 | (cp & 63)); m = 3; }
        else { u[0] = (char)(0xF0 | cp >> 18); u[1] = (char)(0x80 | ((cp >> 12) & 63)); u[2] = (char)(0x80 | ((cp >> 6) & 63)); u[3] = (char)(0x80 | (cp & 63)); m = 4; }
        if (m > n) return 0;
        memcpy(b, u, m); if (m < n) b[m] = 0;
        return m;
    }
    if (r > n) r = n;
    if (r > 0) memcpy(b, t, r);
    if (r >= 0 && r < n) b[r] = 0;
    return r;
}
/* 19/12 (Copiar/Colar 2.0): até 64 KB; quebra de linha vira espaço (campos de uma linha) */
static __attribute__((unused)) int est_cola(Display *dp, Window w, char *dest, size_t n) {
    Atom clip = XInternAtom(dp, "CLIPBOARD", False), utf8 = XInternAtom(dp, "UTF8_STRING", False), prop = XInternAtom(dp, "_EST_COLA", False);
    XConvertSelection(dp, clip, utf8, prop, w, CurrentTime); XFlush(dp);
    XEvent e;
    for (int i = 0; i < 60; i++) {   /* até ~0,6 s */
        if (XCheckTypedWindowEvent(dp, w, SelectionNotify, &e)) {
            if (e.xselection.property == None) return 0;
            Atom tipo; int fmt; unsigned long nn, resto; unsigned char *dados = NULL;
            if (XGetWindowProperty(dp, w, prop, 0, 16384, True, AnyPropertyType, &tipo, &fmt, &nn, &resto, &dados) != Success || !dados) return 0;
            size_t l = strlen(dest), c = 0;
            for (unsigned long k = 0; k < nn && l + 1 < n; k++) {
                if (dados[k] == '\r') continue;
                if (dados[k] == '\n') { if (l && dest[l - 1] != ' ' && k + 1 < nn) { dest[l++] = ' '; c++; } continue; }
                dest[l++] = dados[k]; c++;
            }
            dest[l] = 0; XFree(dados);
            return (int)c;
        }
        usleep(10000);
    }
    return 0;
}
#endif
/* roda um comando e devolve o código de saída. Funciona mesmo com SIGCHLD ignorado (com SIG_IGN o
   system() devolve -1 sempre: era o "não consegui copiar a imagem" das Configurações, 27/11) */
#include <signal.h>
#include <sys/wait.h>
static __attribute__((unused)) int est_sistema(const char *cmd) {
    struct sigaction novo, velho; memset(&novo, 0, sizeof novo); novo.sa_handler = SIG_DFL;
    sigaction(SIGCHLD, &novo, &velho);
    int r = system(cmd);
    sigaction(SIGCHLD, &velho, NULL);
    return r == -1 ? -1 : (WIFEXITED(r) ? WEXITSTATUS(r) : -1);
}
/* roda um comando sem esperar (sessão própria). Fork duplo: o app aberto vira filho do init, que o
   recolhe ao fechar — com um fork só, quem abriu (lançador, menu...) acumulava processos zumbis (28/11). */
static __attribute__((unused)) void est_executa(const char *cmd) {
    pid_t p = fork();
    if (p == 0) {
        if (fork() == 0) { setsid(); execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
        _exit(0);
    }
    if (p > 0) waitpid(p, NULL, 0);
}

/* ---- Wi-Fi isolado (07/12) ----
   Nenhum app chama "iw" direto para saber o estado: com o módulo MT7601 travado (-110 na USB), o iw fica preso no
   kernel (estado D, nem o kill -9 tira) e levava junto quem esperava por ele (barra do lançador, Configurações).
   O vigia-wifi consulta em segundo plano e publica /tmp/wifi-estado (chave=valor):
     estado=conectado|desconectado|reiniciando|travado   ssid=   sinal=-55 (dBm)   vel=72 (Mbit/s)   ip= */
static __attribute__((unused)) int est_wifi(const char *chave, char *out, size_t n) {
    out[0] = 0; FILE *f = fopen("/tmp/wifi-estado", "r"); if (!f) return 0;
    char l[192]; size_t k = strlen(chave);
    while (fgets(l, sizeof l, f))
        if (!strncmp(l, chave, k) && l[k] == '=') { snprintf(out, n, "%s", l + k + 1); out[strcspn(out, "\n")] = 0; break; }
    fclose(f); return out[0] != 0;
}
/* 0 enquanto o vigia reinicia o módulo (não mandar varredura/comando para o Wi-Fi) */
/* Bateria: % real a partir do % do AXP209 (15/12, calibração pela descarga completa de 12/12 em bateria.csv:
 * ~1.600 mAh úteis a ~360 mA). O AXP cai devagar no começo e despenca no fim (36% → 4% em 45 min); a tabela
 * converte para a carga que realmente sobra. Entre os pontos, interpolação linear. */
static __attribute__((unused)) int est_bateria_real(int axp) {
    static const int A[] = {0, 3, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 97, 100};
    static const int R[] = {0, 0, 2,  5,  7, 10, 12, 14, 17, 22, 26, 31, 39, 45, 51, 60, 68, 82, 91, 96, 100, 100};
    if (axp <= 0) return 0;
    for (int i = 1; i < (int)(sizeof A / sizeof A[0]); i++)
        if (axp <= A[i]) return R[i - 1] + (R[i] - R[i - 1]) * (axp - A[i - 1]) / (A[i] - A[i - 1]);
    return 100;
}
static __attribute__((unused)) int est_wifi_livre(void) {
    char e[24]; est_wifi("estado", e, sizeof e); return strcmp(e, "reiniciando") && strcmp(e, "travado");
}
/* roda um comando e lê a saída com PRAZO (segundos). Estourou: mata o grupo do comando e devolve o que leu,
   sem esperar por ele (um processo preso no kernel não morre, mas o app segue). Retorna bytes lidos ou -1. */
/* est_inibe_tela(1) (21/12): pede ao standby-tela que não apague/escureça a tela enquanto este processo viver
   (vídeo, jogo em janela, alarme tocando...); est_inibe_tela(0) devolve. Arquivo /tmp/inibe-tela/<pid>: se o app
   morrer sem devolver, o standby-tela apaga o arquivo sozinho. Janela em tela cheia já inibe sem isto. */
#include <sys/stat.h>
static __attribute__((unused)) void est_inibe_tela(int sim) {
    char p[64]; snprintf(p, sizeof p, "/tmp/inibe-tela/%d", (int)getpid());
    if (sim) { mkdir("/tmp/inibe-tela", 01777); FILE *f = fopen(p, "w"); if (f) fclose(f); }
    else unlink(p);
}
#include <poll.h>
#include <time.h>
static __attribute__((unused)) int est_le_cmd(const char *cmd, char *out, size_t n, int prazo) {
    int fd[2]; size_t t = 0; out[0] = 0; if (n < 2 || pipe(fd)) return -1;
    pid_t p = fork();
    if (p < 0) { close(fd[0]); close(fd[1]); return -1; }
    if (p == 0) { setpgid(0, 0); close(fd[0]); dup2(fd[1], 1); close(fd[1]);
                  execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
    close(fd[1]); time_t fim = time(NULL) + prazo; int estourou = 0;
    for (;;) {
        int falta = (int)(fim - time(NULL)); if (falta <= 0) { estourou = 1; break; }
        struct pollfd pf = {fd[0], POLLIN, 0};
        if (poll(&pf, 1, falta * 1000) <= 0) { estourou = 1; break; }
        ssize_t r = read(fd[0], out + t, n - 1 - t); if (r <= 0) break;
        t += (size_t)r; if (t >= n - 1) break;
    }
    out[t] = 0; close(fd[0]);
    if (estourou) kill(-p, SIGKILL);
    waitpid(p, NULL, WNOHANG);   /* com SIGCHLD ignorado o kernel recolhe; senão fica para o próximo waitpid */
    return (int)t;
}

/* ---- zonas de toque: o desenho registra retângulos com um id; o toque procura ---- */
#define EST_MAXZ 128
typedef struct { double x, y, w, h; int id; } EstZona;
static EstZona est_z[EST_MAXZ]; static int est_nz;
static __attribute__((unused)) void zonas_limpa(void) { est_nz = 0; }
static __attribute__((unused)) void zona(double x, double y, double w, double h, int id) {
    if (est_nz < EST_MAXZ) est_z[est_nz++] = (EstZona){x - 6, y - 6, w + 12, h + 12, id};   /* 6 px a mais: bordas do touch */
}
static __attribute__((unused)) int zona_em(int x, int y) {
    for (int i = est_nz - 1; i >= 0; i--)
        if (x >= est_z[i].x && x < est_z[i].x + est_z[i].w && y >= est_z[i].y && y < est_z[i].y + est_z[i].h) return est_z[i].id;
    return -1;
}
/* ---- toque × rolagem (23/12, NO6: "ao arrastar a lista, as notícias abrem sozinhas") ----
 * Numa lista rolável, só abre o toque CURTO e PARADO, ao soltar. O dedo que andou mais de EST_CLIQUE_PX (12 px) em
 * qualquer direção, ou ficou mais de EST_CLIQUE_MS (400 ms) na tela, é rolagem e NUNCA abre. Antes cada app aceitava
 * "dedo escorregou" até 30–40 px e só olhava o eixo da rolagem: um deslize de lado ou um arrasto curto abria o item.
 * Faixa de baixo da tela (EST_CLIQUE_FAIXA = 90 px; o sensor deriva 10–30 px entre apertar e soltar, docs/03): 24 px.
 * Emenda (como no Arquivos, 16/12): o touch às vezes "solta" e "aperta" de novo no meio do arrasto; um aperto até
 * EST_CLIQUE_EMENDA (300 ms) depois de um gesto que NÃO foi clique (rolagem ou dedo parado demais) é o mesmo gesto e
 * não abre nada, mesmo que o pedaço novo seja curto e parado (era o "abre sozinho" no fim de uma rolagem).
 * Tempos = relógio do X (e.xbutton.time), em ms. Variáveis de ambiente trocam os limites (testes).
 * Uso:  ButtonPress   est_gesto_inicia(&g, x, y, y_raiz, altura_da_tela, e.xbutton.time);
 *       MotionNotify  est_gesto_move(&g, x, y);              (est_gesto_rolou(&g) = já passou do limiar)
 *       ButtonRelease if (est_toque_eh_clique(&g, x, y, e.xbutton.time)) abre o item;   */
typedef struct { int x0, y0, lim; long maxd2; unsigned long t0; int ativo, emenda; } EstGesto;
static unsigned long est_gesto_ult_rolagem;   /* fim (Time do X) do último gesto que não foi clique; 0 = nenhum */
static __attribute__((unused)) int est_clique_cfg(const char *k, int def) { const char *e = getenv(k); return e && *e ? atoi(e) : def; }
static __attribute__((unused)) void est_gesto_inicia(EstGesto *g, int x, int y, int y_raiz, int alt_tela, unsigned long t) {
    g->x0 = x; g->y0 = y; g->maxd2 = 0; g->t0 = t; g->ativo = 1;
    g->emenda = est_gesto_ult_rolagem && ((t - est_gesto_ult_rolagem) & 0xffffffffUL) < (unsigned long)est_clique_cfg("EST_CLIQUE_EMENDA", 300);
    g->lim = est_clique_cfg("EST_CLIQUE_PX", 12);
    if (alt_tela > 0 && y_raiz >= alt_tela - est_clique_cfg("EST_CLIQUE_FAIXA", 90)) g->lim = est_clique_cfg("EST_CLIQUE_BAIXO_PX", 24);
}
static __attribute__((unused)) void est_gesto_move(EstGesto *g, int x, int y) {
    if (!g->ativo) return;
    long dx = x - g->x0, dy = y - g->y0, d2 = dx * dx + dy * dy; if (d2 > g->maxd2) g->maxd2 = d2;
}
static __attribute__((unused)) int est_gesto_rolou(const EstGesto *g) { return g->ativo && g->maxd2 > (long)g->lim * g->lim; }
static __attribute__((unused)) int est_toque_eh_clique(EstGesto *g, int x, int y, unsigned long t) {
    if (!g->ativo) return 0;
    est_gesto_move(g, x, y); g->ativo = 0;
    unsigned long dur = t - g->t0;   /* Time do X é 32 bits sem sinal: a diferença sobrevive à volta */
    int parado = g->maxd2 <= (long)g->lim * g->lim, curto = (dur & 0xffffffffUL) <= (unsigned long)est_clique_cfg("EST_CLIQUE_MS", 400);
    if (!parado || !curto || g->emenda) { est_gesto_ult_rolagem = t ? t : 1; return 0; }
    est_gesto_ult_rolagem = 0; return 1;
}
#ifdef _X11_XLIB_H_
/* atalhos com o evento do X (altura da tela pelo próprio evento) */
static __attribute__((unused)) void est_gesto_aperta(EstGesto *g, const XButtonEvent *b) {
    est_gesto_inicia(g, b->x, b->y, b->y_root, HeightOfScreen(DefaultScreenOfDisplay(b->display)), b->time);
}
static __attribute__((unused)) int est_gesto_clique(EstGesto *g, const XButtonEvent *b) { return est_toque_eh_clique(g, b->x, b->y, b->time); }
#endif
/* ---- Abrir com dois toques (23/12, Alan) ----
 * Opção global "dois_toques" do estacao.conf (Configurações → Toque e teclado), LIGADA por padrão; EST_DOIS_TOQUES=0|1
 * troca (testes). Modelo do Arquivos: o 1º toque num item o MARCA (o app realça e escreve "toque de novo para abrir"), o 2º
 * toque no MESMO item abre. Junto do est_toque_eh_clique: primeiro ele decide se foi toque; depois este, se abre.
 *   static EstMarca mc = EST_MARCA_VAZIA;            item = chave estável (ex.: índice na lista completa; < 0 = nenhum)
 *   no toque que abriria:   if (!est_toque_abre(&mc, item)) { desenha(); return; }     (só marcou)
 *   desenho do item:        if (est_marcado(&mc, item)) realce
 *   aba/filtro/fechar:      est_marca_limpa(&mc);   SIGHUP/recarregar: est_dois_toques_rele() */
typedef struct { int item; } EstMarca;
#define EST_MARCA_VAZIA { -1 }
static int est_dois_toques_v = -1;
static __attribute__((unused)) int est_dois_toques(void) {
    if (est_dois_toques_v < 0) {
        const char *e = getenv("EST_DOIS_TOQUES");
        est_dois_toques_v = e && *e ? atoi(e) != 0 : conf_le_int("dois_toques", 1) != 0;
    }
    return est_dois_toques_v;
}
static __attribute__((unused)) void est_dois_toques_rele(void) { est_dois_toques_v = -1; }
static __attribute__((unused)) int est_toque_abre(EstMarca *m, int item) {
    if (!est_dois_toques() || item < 0) { m->item = -1; return 1; }
    if (m->item == item) { m->item = -1; return 1; }
    m->item = item; return 0;
}
static __attribute__((unused)) int est_marcado(const EstMarca *m, int item) { return item >= 0 && m->item == item && est_dois_toques(); }
static __attribute__((unused)) void est_marca_limpa(EstMarca *m) { m->item = -1; }
#ifdef _X11_XLIB_H_
/* ---- Copiar/Colar/Selecionar 2.1 (19/12) ----
 * Um mecanismo só no sistema: o daemon brisa-texto (área de transferência única + gesto de toque longo).
 * Nos nossos apps o brisa-texto manda o botão 3 com o dedo ainda na tela e o app abre ESTA seleção (mesmo visual):
 *   no início (uma vez)                 → est_mt_liga(d, win, desenha)   (arrastar ao vivo; sem isso só a palavra)
 *   desenho do campo EM FOCO, antes do texto
 *                                       → est_mt_campo(cr, campo, desenhado, tx, base, tam, maxw, topo, alt)
 *                                          (mesmos tx/base/tam/maxw do est_texto do campo; topo/alt = faixa do realce)
 *   ButtonPress botão 3 sobre o campo   → est_mt_abre(x, y, eh_senha): seleciona a PALAVRA sob o dedo; arrastar sem
 *                                          soltar estende (por palavra na âncora, por letra na ponta); lupa 2× acima
 *   ButtonPress botão 1 (antes de tudo) → if (est_mt_aperta(x, y)) { alvo = -2; continue; }  (arrastar as alças)
 *   fim do desenha()                    → est_mt_desenha(cr, W, H)  (alças 9010/9011, lupa, barra 9001–9005)
 *   toque com a barra aberta            → est_mt_toque(z, dp, win, campo, tamanho)  (fecha sozinha; "Selecionar
 *                                          tudo" e as alças a mantêm aberta)
 *   tecla de texto/⌫ no campo           → if (est_mt_substitui(campo)) ...  (apaga a seleção; devolve 1 se apagou)
 *   tecla Colar                         → est_mt_cola(dp, win, campo, tamanho)  (no lugar da seleção)
 * est_mt.tudo continua = "há seleção" (zerar = desmarcar). Senha: a seleção é sempre o campo todo e sem Copiar.
 * Copiar: est_copia_dp(dp, texto) entrega o texto ao brisa-texto SEM criar processo (propriedade na raiz +
 * ClientMessage); o texto continua colável depois que o app fecha. Colar: est_cola (CLIPBOARD). */
typedef struct {
    int aberto, tudo, senha; double x, y;   /* tudo = há seleção; x,y = onde a barra se apoia */
    int ini, fim;                           /* seleção em bytes [ini, fim) do texto do campo */
    int arrasta;                            /* 1 alça do início · 2 alça do fim · 3 depois do toque longo */
    int a_ini, a_fim;                       /* âncora: a palavra do toque longo */
    int tem; double tx, base, tam, topo, alt, maxw, dx, off; char txt[256];   /* geometria do campo em foco */
} EstMenuTexto;
static EstMenuTexto est_mt;
static Display *est_mt_dp; static Window est_mt_win; static void (*est_mt_redesenha)(void);
static __attribute__((unused)) void est_mt_liga(Display *dp, Window w, void (*f)(void)) { est_mt_dp = dp; est_mt_win = w; est_mt_redesenha = f; }
static cairo_t *est_mt_cm(void) {   /* contexto só para medir texto (fonte do campo) */
    static cairo_t *m;
    if (!m) { cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1); m = cairo_create(s); cairo_surface_destroy(s); }
    cairo_select_font_face(m, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(m, est_mt.tam > 1 ? est_mt.tam : 16);
    return m;
}
static double est_mt_xde(int i) {   /* x na tela do limite antes do byte i */
    int n = (int)strlen(est_mt.txt); if (i > n) i = n; if (i < 0) i = 0;
    char b[256]; memcpy(b, est_mt.txt, i); b[i] = 0;
    cairo_text_extents_t te; cairo_text_extents(est_mt_cm(), b, &te);
    double x = est_mt.tx + te.x_advance, lim = est_mt.tx + est_mt.maxw;
    return est_mt.maxw > 0 && x > lim ? lim : x;
}
static int est_mt_idx(double x) {   /* limite de letra (UTF-8) mais perto de x */
    int n = (int)strlen(est_mt.txt), melhor = 0; double dm = 1e9;
    for (int i = 0; i <= n; i++) {
        if (i < n && ((unsigned char)est_mt.txt[i] & 0xC0) == 0x80) continue;
        double dd = fabs(est_mt_xde(i) - x); if (dd < dm) { dm = dd; melhor = i; }
    }
    return melhor;
}
static int est_mt_sep(unsigned char ch) { return ch == ' ' || (ch && strchr("/:.@?&=#,;()[]{}<>\"'|\\\t", ch)); }
static int est_mt_prox(int i) { int n = (int)strlen(est_mt.txt); if (i < n) i++; while (i < n && ((unsigned char)est_mt.txt[i] & 0xC0) == 0x80) i++; return i; }
static int est_mt_ant(int i) { if (i > 0) i--; while (i > 0 && ((unsigned char)est_mt.txt[i] & 0xC0) == 0x80) i--; return i; }
static void est_mt_palavra(int i, int *a, int *b) {   /* palavra que contém o byte i (separadores: espaço e / : . @ ? & = # , ; …: "foto" em foto.jpg) */
    const char *t = est_mt.txt; int n = (int)strlen(t);
    if (!n) { *a = *b = 0; return; }
    if (i >= n) i = est_mt_ant(n);
    if (est_mt_sep(t[i]) && i > 0 && !est_mt_sep(t[i - 1])) i = est_mt_ant(i);
    int x = i, y = i;
    while (x > 0 && !est_mt_sep(t[x - 1])) x--;
    while (y < n && !est_mt_sep(t[y])) y++;
    if (x == y) y = est_mt_prox(x);   /* tocou num separador: ele mesmo */
    *a = x; *b = y;
}
static void est_mt_posiciona(void) {   /* a barra fica em cima do campo, no meio da seleção */
    if (!est_mt.tem) return;
    est_mt.x = est_mt.tudo && !est_mt.senha ? (est_mt_xde(est_mt.ini) + est_mt_xde(est_mt.fim)) / 2 : est_mt.x;
    est_mt.y = est_mt.topo;
}
/* desenho do campo em foco (chamar ANTES do texto): guarda a geometria e realça a seleção */
static __attribute__((unused)) void est_mt_campo(cairo_t *c, const char *txt, const char *desenhado, double tx, double base,
                                                 double tam, double maxw, double topo, double alt) {
    const char *dz = desenhado ? desenhado : txt;
    tam *= EST_FONTE;   /* o mesmo encolhimento do est_texto */
    cairo_save(c); cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(c, tam); cairo_text_extents_t te; cairo_text_extents(c, dz, &te);
    while (maxw > 0 && te.x_advance > maxw && tam > 8) { tam -= 0.5; cairo_set_font_size(c, tam); cairo_text_extents(c, dz, &te); }
    snprintf(est_mt.txt, sizeof est_mt.txt, "%s", txt);
    est_mt.tem = 1; est_mt.tx = tx; est_mt.base = base; est_mt.tam = tam; est_mt.maxw = maxw; est_mt.topo = topo; est_mt.alt = alt;
    int n = (int)strlen(est_mt.txt);
    if (est_mt.tudo && !n) est_mt.tudo = 0;
    if (est_mt.tudo) {
        double x0, x1;
        if (est_mt.senha) { x0 = tx; x1 = tx + (te.x_advance < maxw || maxw <= 0 ? te.x_advance : maxw); }
        else {
            if (est_mt.fim > n) est_mt.fim = n;
            if (est_mt.ini >= est_mt.fim) { est_mt.tudo = 0; cairo_restore(c); return; }
            x0 = est_mt_xde(est_mt.ini); x1 = est_mt_xde(est_mt.fim);
        }
        est_cor(c, T.destaque, 0.38); cairo_rectangle(c, x0 - 1, topo, x1 - x0 + 2, alt); cairo_fill(c);
    }
    cairo_restore(c);
}
/* barra de ações (também usada pelo brisa-texto): n botões em pílula, quebra em mais fileiras se não couber.
   Calcula o tamanho em bw/bh (sem desenhar) quando c == NULL. Botões: 50 px de altura, largura pelo texto. */
#define EST_BARRA_H 50
#define EST_BARRA_G 8
static __attribute__((unused)) void est_barra(cairo_t *c, cairo_t *mede, double x0, double y0, double maxw, int n,
                                              const char **rot, const char **cor, const int *id, int apertado,
                                              double *bw, double *bh) {
    double x = EST_BARRA_G, y = EST_BARRA_G, larg = 0;
    cairo_select_font_face(mede, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(mede, 14 * EST_FONTE);
    for (int i = 0; i < n; i++) {
        cairo_text_extents_t te; cairo_text_extents(mede, rot[i], &te);
        double w = te.x_advance + 30; if (w < 86) w = 86;
        if (x + w + EST_BARRA_G > maxw && x > EST_BARRA_G) { x = EST_BARRA_G; y += EST_BARRA_H + EST_BARRA_G; }
        if (c) {
            est_botao(c, x0 + x, y0 + y, w, EST_BARRA_H, rot[i], cor[i], 14);
            if (i == apertado) { cairo_set_source_rgba(c, 0, 0, 0, 0.28); est_ret(c, x0 + x, y0 + y, w, EST_BARRA_H, 12); cairo_fill(c); }
            if (id) zona(x0 + x, y0 + y, w, EST_BARRA_H, id[i]);
        }
        x += w + EST_BARRA_G; if (x > larg) larg = x;
    }
    if (bw) *bw = larg;
    if (bh) *bh = y + EST_BARRA_H + EST_BARRA_G;
}
static void est_mt_move(double x) {   /* arrasto: estende a seleção até x (alças: x + deslocamento do dedo) */
    int i = est_mt_idx(x + est_mt.off);
    est_mt.dx = x + est_mt.off;
    if (est_mt.arrasta == 3) {
        if (i < est_mt.a_ini) { est_mt.ini = i; est_mt.fim = est_mt.a_fim; }
        else if (i > est_mt.a_fim) { est_mt.ini = est_mt.a_ini; est_mt.fim = i; }
        else { est_mt.ini = est_mt.a_ini; est_mt.fim = est_mt.a_fim; }
    } else if (est_mt.arrasta == 1) est_mt.ini = i < est_mt.fim ? i : est_mt_ant(est_mt.fim);
    else if (est_mt.arrasta == 2) est_mt.fim = i > est_mt.ini ? i : est_mt_prox(est_mt.ini);
    est_mt.tudo = est_mt.fim > est_mt.ini;
}
/* laço do arrasto (o dedo continua na tela): segue o ponteiro até soltar o botão 1. Prende o ponteiro na janela;
   sem evento por 3 s confere se o botão ainda está apertado (nunca fica preso). Expose redesenha. */
static void est_mt_arrasto(int modo) {
    Display *dp = est_mt_dp; if (!dp || !est_mt_redesenha) return;
    Window r, f; int rx, ry, wx, wy; unsigned m;
    if (!XQueryPointer(dp, est_mt_win, &r, &f, &rx, &ry, &wx, &wy, &m) || !(m & Button1Mask)) return;
    const long MASC = ButtonMotionMask | PointerMotionMask | ButtonReleaseMask;
    int g = XGrabPointer(dp, est_mt_win, False, MASC, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    est_mt.arrasta = modo; est_mt.dx = wx + est_mt.off; est_mt_redesenha();
    for (;;) {
        XEvent e;
        if (!XCheckMaskEvent(dp, MASC | ExposureMask, &e)) {
            struct pollfd pf = {ConnectionNumber(dp), POLLIN, 0};
            if (poll(&pf, 1, 3000) == 0 && (!XQueryPointer(dp, est_mt_win, &r, &f, &rx, &ry, &wx, &wy, &m) || !(m & Button1Mask))) break;
            continue;
        }
        if (e.type == Expose) { if (!e.xexpose.count) est_mt_redesenha(); continue; }
        if (e.type == ButtonRelease) { if (e.xbutton.button == 1) break; continue; }
        if (e.type == MotionNotify) {
            while (XCheckMaskEvent(dp, ButtonMotionMask | PointerMotionMask, &e)) ;   /* só o último ponto */
            est_mt_move(e.xmotion.x); est_mt_redesenha();
        }
    }
    if (g == GrabSuccess) XUngrabPointer(dp, CurrentTime);
    est_mt.arrasta = 0; est_mt.off = 0; est_mt_posiciona(); est_mt_redesenha();
}
/* toque longo (botão 3) no campo em foco: seleciona a palavra sob o dedo e, com o dedo ainda na tela, segue o arrasto */
static __attribute__((unused)) void est_mt_abre(int x, int y, int senha) {
    est_mt.aberto = 1; est_mt.x = x; est_mt.y = y; est_mt.senha = senha; est_mt.arrasta = 0; est_mt.off = 0;
    int n = (int)strlen(est_mt.txt);
    if (!est_mt.tem || !n || y < est_mt.topo - 24 || y > est_mt.topo + est_mt.alt + 24) return;
    if (senha) { est_mt.tudo = 1; est_mt.ini = 0; est_mt.fim = n; est_mt_posiciona(); return; }
    if (x > est_mt_xde(n) + 24) { est_mt.tudo = 0; return; }   /* depois do fim do texto: só Colar/Selecionar tudo */
    est_mt_palavra(est_mt_idx(x), &est_mt.a_ini, &est_mt.a_fim);
    est_mt.ini = est_mt.a_ini; est_mt.fim = est_mt.a_fim; est_mt.tudo = est_mt.fim > est_mt.ini;
    est_mt_posiciona();
    if (est_mt.tudo) est_mt_arrasto(3);
}
/* alça de seleção: gota com a ponta para cima em (x, y) (logo abaixo do texto); visível ~22 px, toque 48+ px */
static __attribute__((unused)) void est_alca(cairo_t *c, double x, double y, const char *cor) {
    est_cor(c, cor, 1);
    cairo_move_to(c, x, y); cairo_line_to(c, x + 8.5, y + 9); cairo_line_to(c, x - 8.5, y + 9); cairo_close_path(c); cairo_fill(c);
    cairo_arc(c, x, y + 15, 11, 0, 2 * M_PI); cairo_fill(c);
    est_cor(c, "#ffffff", 0.9); cairo_arc(c, x, y + 15, 4, 0, 2 * M_PI); cairo_fill(c);
}
/* lupa 2× do campo acima do dedo (só durante o arrasto) */
static void est_mt_lupa(cairo_t *c, int w) {
    double cx = est_mt.dx, cy = est_mt.topo + est_mt.alt / 2, lw = 168, lh = 64;
    double lx = cx - lw / 2, ly = est_mt.topo - lh - 18;
    if (lx < 4) lx = 4;
    if (lx + lw > w - 4) lx = w - 4 - lw;
    if (ly < 4) ly = est_mt.topo + est_mt.alt + 40;   /* sem espaço em cima: abaixo das alças */
    cairo_save(c);
    est_cor(c, "#000000", 0.25); est_ret(c, lx + 2, ly + 3, lw, lh, 14); cairo_fill(c);
    est_ret(c, lx, ly, lw, lh, 14); cairo_clip(c);
    est_cor(c, T.escuro ? "#0e151d" : "#ffffff", 1); cairo_paint(c);
    cairo_translate(c, lx + lw / 2, ly + lh / 2); cairo_scale(c, 2, 2); cairo_translate(c, -cx, -cy);
    if (est_mt.tudo) { double x0 = est_mt_xde(est_mt.ini), x1 = est_mt_xde(est_mt.fim);
        est_cor(c, T.destaque, 0.38); cairo_rectangle(c, x0 - 1, est_mt.topo, x1 - x0 + 2, est_mt.alt); cairo_fill(c); }
    est_cor(c, T.texto, 1); cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(c, est_mt.tam);
    cairo_move_to(c, est_mt.tx, est_mt.base); cairo_show_text(c, est_mt.txt);
    double px = est_mt_xde(est_mt.arrasta == 1 ? est_mt.ini : est_mt.fim);
    est_cor(c, T.destaque, 1); cairo_rectangle(c, px - 0.75, est_mt.topo + 1, 1.5, est_mt.alt - 2); cairo_fill(c);
    cairo_restore(c);
    est_cor(c, T.destaque, 1); cairo_set_line_width(c, 2); est_ret(c, lx + 1, ly + 1, lw - 2, lh - 2, 13); cairo_stroke(c);
}
static __attribute__((unused)) void est_mt_desenha(cairo_t *c, int w, int h) {
    if (!est_mt.aberto) return;
    int sel = est_mt.tudo && est_mt.tem;
    if (sel && !est_mt.senha) {   /* alças: ponta logo abaixo do texto */
        double ya = est_mt.base + 5, x0 = est_mt_xde(est_mt.ini), x1 = est_mt_xde(est_mt.fim);
        est_alca(c, x0, ya, T.destaque); est_alca(c, x1, ya, T.destaque);
        if (!est_mt.arrasta) {   /* área de toque 48 px (+6 da zona): a alça mais perto do dedo ganha */
            double meio = (x0 + x1) / 2, e0 = x0 + 24 < meio ? x0 + 24 : meio, d1 = x1 - 24 > meio ? x1 - 24 : meio;
            zona(x0 - 24, ya - 8, e0 - (x0 - 24), 48, 9010);   /* alças juntas: dividem no meio */
            zona(d1, ya - 8, x1 + 24 - d1, 48, 9011);
        }
    }
    if (est_mt.arrasta) { if (sel && !est_mt.senha) est_mt_lupa(c, w); return; }   /* durante o arrasto: sem barra */
    const char *rot[5], *cor[5]; int id[5], n = 0, tudo_sel = sel && (est_mt.senha || (est_mt.ini == 0 && est_mt.fim >= (int)strlen(est_mt.txt)));
    if (sel && !est_mt.senha) { rot[n] = EST_TR("Copiar"); cor[n] = T.destaque; id[n++] = 9001;
                                rot[n] = EST_TR("Recortar"); cor[n] = T.destaque; id[n++] = 9004; }
    rot[n] = EST_TR("Colar"); cor[n] = T.ok; id[n++] = 9002;
    if (sel) { rot[n] = EST_TR("Apagar"); cor[n] = T.perigo; id[n++] = 9005; }
    if (!tudo_sel) { rot[n] = EST_TR("Selecionar tudo"); cor[n] = "#5b7894"; id[n++] = 9003; }
    double mw, mh; est_barra(NULL, c, 0, 0, w - 8, n, rot, cor, id, -1, &mw, &mh);
    double mx = est_mt.x - mw / 2, my = est_mt.y - mh - 12;     /* acima do campo (o dedo cobre o que está embaixo) */
    if (my < 4) my = (est_mt.tem ? est_mt.topo + est_mt.alt : est_mt.y) + 40;   /* sem espaço: abaixo das alças */
    if (mx < 4) mx = 4;
    if (mx + mw > w - 4) mx = w - 4 - mw;
    if (my + mh > h - 4) my = h - 4 - mh;
    est_cor(c, "#000000", 0.22); est_ret(c, mx + 2, my + 3, mw, mh, 14); cairo_fill(c);   /* sombra (sem escurecer a tela: a seleção fica à vista) */
    est_cartao(c, mx, my, mw, mh, 0);
    est_barra(c, c, mx, my, w - 8, n, rot, cor, id, -1, NULL, NULL);
}
/* texto → área de transferência sem processo novo: grava na propriedade _ESTACAO_AREA_TRANSF da raiz e avisa o
   brisa-texto (dono da seleção _BRISA_TEXTO) com uma ClientMessage. Sem o daemon: cai no "brisa-texto --copia". */
static void est_copia_dp_(Display *dp, const char *txt, int secreto);
static __attribute__((unused)) void est_copia_dp(Display *dp, const char *txt) { est_copia_dp_(dp, txt, 0); }
/* texto secreto (21/12, C13): vira o texto atual, mas o brisa-texto 2.3+ NÃO o guarda no histórico do copiar (senhas) */
static __attribute__((unused)) void est_copia_secreta_dp(Display *dp, const char *txt) { est_copia_dp_(dp, txt, 1); }
static __attribute__((unused)) void est_copia_dp_(Display *dp, const char *txt, int secreto) {
    Window dono = dp ? XGetSelectionOwner(dp, XInternAtom(dp, "_BRISA_TEXTO", False)) : None;
    if (dono != None) {
        Window raiz = DefaultRootWindow(dp);
        XChangeProperty(dp, raiz, XInternAtom(dp, "_ESTACAO_AREA_TRANSF", False), XInternAtom(dp, "UTF8_STRING", False), 8,
                        PropModeReplace, (const unsigned char *)txt, (int)strlen(txt));
        XEvent e; memset(&e, 0, sizeof e);
        e.xclient.type = ClientMessage; e.xclient.window = dono; e.xclient.format = 32;
        e.xclient.message_type = XInternAtom(dp, "_BRISA_TEXTO_COPIA", False); e.xclient.data.l[0] = secreto;
        XSendEvent(dp, dono, False, NoEventMask, &e); XFlush(dp);
        return;
    }
    char arq[64]; snprintf(arq, sizeof arq, "/tmp/est-copia-%d", (int)getpid());
    FILE *f = fopen(arq, "w"); if (!f) return; fputs(txt, f); fclose(f);
    char cmd[160]; snprintf(cmd, sizeof cmd, "brisa-texto --copia%s < %s; rm -f %s", secreto ? " --secreto" : "", arq, arq); est_executa(cmd);
}
static __attribute__((unused)) void est_copia(const char *txt) {   /* compatível (sem Display: abre um rápido) */
    Display *dp = XOpenDisplay(NULL); est_copia_dp(dp, txt); if (dp) XCloseDisplay(dp);
}
static void est_mt_faixa(const char *campo, int *a, int *b) {   /* a seleção em bytes do campo (senha: tudo) */
    int n = (int)strlen(campo);
    if (est_mt.senha) { *a = 0; *b = n; return; }
    *a = est_mt.ini < 0 ? 0 : est_mt.ini > n ? n : est_mt.ini; *b = est_mt.fim > n ? n : est_mt.fim; if (*b < *a) *b = *a;
}
static void est_mt_tira(char *campo, int a, int b) { memmove(campo + a, campo + b, strlen(campo + b) + 1); }
/* Colar no lugar da seleção (sem seleção: no fim, como sempre). Devolve os bytes colados. */
static __attribute__((unused)) int est_mt_cola(Display *dp, Window w, char *campo, size_t n) {
    int a = (int)strlen(campo), b = a;
    if (est_mt.tudo) est_mt_faixa(campo, &a, &b);
    char *cauda = strdup(campo + b); if (!cauda) return 0;
    campo[a] = 0; size_t nc = strlen(cauda);
    int r = est_cola(dp, w, campo, n > nc ? n - nc : 1);
    strncat(campo, cauda, n - 1 - strlen(campo)); free(cauda);
    est_mt.tudo = 0; return r;
}
static __attribute__((unused)) int est_mt_toque(int z, Display *dp, Window w, char *campo, size_t n) {
    if (z == 9010 || z == 9011) return 1;   /* tocou a alça sem arrastar: continua aberta */
    if (z == 9003) {   /* Selecionar tudo: a barra continua (Copiar/Recortar/Apagar) */
        int l = (int)strlen(campo);
        if (l) { est_mt.tudo = 1; est_mt.ini = 0; est_mt.fim = l; if (!est_mt.senha) snprintf(est_mt.txt, sizeof est_mt.txt, "%s", campo); est_mt_posiciona(); }
        return 1;
    }
    est_mt.aberto = 0;
    int a, b; est_mt_faixa(campo, &a, &b); int sel = est_mt.tudo && b > a;
    if ((z == 9001 || z == 9004) && !est_mt.senha) {
        char *t = sel ? strndup(campo + a, b - a) : strdup(campo);
        if (t) { est_copia_dp(dp, t); free(t); }
        if (z == 9004) { if (sel) est_mt_tira(campo, a, b); else campo[0] = 0; }
        est_mt.tudo = 0; return 1;
    }
    if (z == 9005) { if (sel) est_mt_tira(campo, a, b); est_mt.tudo = 0; return 1; }
    if (z == 9002) { est_mt_cola(dp, w, campo, n); return 1; }
    est_mt.tudo = 0;   /* toque fora: desmarca */
    return 0;
}
/* olho para mostrar/esconder a senha (pedido do Alan, 29/11): est_ver_senha vale para o campo aberto;
   o app zera ao fechar o campo. est_olho desenha o botão (área de toque: o app registra a zona). */
static int est_ver_senha;
static __attribute__((unused)) void est_olho(cairo_t *c, double x, double y, double s) {   /* x,y = canto; s = lado */
    double cx = x + s / 2, cy = y + s / 2, r = s * 0.30;
    est_cor(c, T.texto2, 1); cairo_set_line_width(c, 2); cairo_new_path(c);   /* sem o traço desde o fim do texto (22/12) */
    cairo_save(c); cairo_translate(c, cx, cy); cairo_scale(c, 1, 0.6); cairo_arc(c, 0, 0, r * 1.3, 0, 2 * M_PI); cairo_restore(c); cairo_stroke(c);
    cairo_arc(c, cx, cy, r * 0.45, 0, 2 * M_PI); cairo_fill(c);
    if (!est_ver_senha) { cairo_move_to(c, cx - r * 1.3, cy + r * 1.0); cairo_line_to(c, cx + r * 1.3, cy - r * 1.0); cairo_stroke(c); }
}
/* 🔑 Senhas integrado (22/12): ao lado do olho, os campos de senha ganham a chave. Tocar chama "senhas escolher"
   (Brisa Senhas, da loja) e a senha escolhida chega PELO CANO (nunca por arquivo) direto no campo do app.
   est_tem_senhas(): 1 se o Senhas está instalado (comando no PATH; relido a cada 10 s): sem ele o app não mostra a chave.
   est_chave(cr, x, y, s): desenha a chave (x,y = canto, s = lado; o app registra a zona).
   est_senha_do_cofre(dp, w, campo, n): espera o usuário escolher; 1 = preencheu; 0 = cancelou (campo intacto).
   Teste automático: com EST_CHAVE_ESTADO=<arq> a chave grava onde foi desenhada ("chave=cx cy") e o resultado vai
   para <arq>.res ("preencheu=<letras>" ou "cancelou") — só o tamanho, nunca a senha. */
static __attribute__((unused)) int est_tem_senhas(void) {
    static int tem = -1; static time_t quando; time_t ag = time(NULL);
    if (tem >= 0 && ag - quando < 10) return tem;
    quando = ag; tem = 0;
    const char *p = getenv("PATH"); if (!p || !*p) p = "/usr/bin:/bin";
    while (*p && !tem) {
        size_t n = strcspn(p, ":"); char a[320];
        if (n && n < 300) { snprintf(a, sizeof a, "%.*s/senhas", (int)n, p); tem = !access(a, X_OK); }
        p += n; if (*p == ':') p++;
    }
    return tem;
}
static __attribute__((unused)) void est_chave(cairo_t *c, double x, double y, double s) {
    double cx = x + s * 0.34, cy = y + s / 2, r = s * 0.15;
    est_cor(c, T.texto2, 1); cairo_set_line_width(c, 2.2); cairo_new_path(c);
    cairo_arc(c, cx, cy, r, 0, 2 * M_PI); cairo_stroke(c);   /* argola */
    cairo_move_to(c, cx + r, cy); cairo_line_to(c, x + s * 0.84, cy);   /* haste e dentes */
    cairo_move_to(c, x + s * 0.72, cy); cairo_line_to(c, x + s * 0.72, cy + s * 0.13);
    cairo_move_to(c, x + s * 0.82, cy); cairo_line_to(c, x + s * 0.82, cy + s * 0.17); cairo_stroke(c);
    const char *e = getenv("EST_CHAVE_ESTADO");
    if (e && *e) { FILE *f = fopen(e, "w"); if (f) { fprintf(f, "chave=%.0f %.0f\n", x + s / 2, y + s / 2); fclose(f); } }
}
static __attribute__((unused)) int est_senha_do_cofre(Display *dp, Window w, char *campo, size_t n) {
    if (!est_tem_senhas() || n < 2) return 0;
    char s[512]; int r = est_le_cmd("exec senhas escolher 2>/dev/null", s, sizeof s, 900);
    size_t l = r > 0 ? strcspn(s, "\n") : 0; s[l] = 0;   /* uma linha só: a senha */
    if (l && l < n) { memcpy(campo, s, l + 1); est_ver_senha = 0; }
    memset(s, 0, sizeof s);
    if (dp) { XRaiseWindow(dp, w); est_foca(dp, w); }
    const char *e = getenv("EST_CHAVE_ESTADO");
    if (e && *e) { char a[300]; snprintf(a, sizeof a, "%s.res", e); FILE *f = fopen(a, "a");
        if (f) { if (l && l < n) fprintf(f, "preencheu=%d\n", (int)l); else fprintf(f, "cancelou\n"); fclose(f); } }
    return l && l < n;
}
/* tecla com seleção: apaga a seleção (o caractere digitado vai depois, no fim, como sempre). 1 = apagou */
static __attribute__((unused)) int est_mt_substitui(char *campo) {
    if (!est_mt.tudo) return 0;
    int a, b; est_mt_faixa(campo, &a, &b); est_mt_tira(campo, a, b); est_mt.tudo = 0; est_mt.aberto = 0; return 1;
}
/* ButtonPress do botão 1 com a barra aberta: se for numa alça, arrasta (o laço consome o soltar). 1 = tratou */
static __attribute__((unused)) int est_mt_aperta(int x, int y) {
    if (!est_mt.aberto || !est_mt.tudo || est_mt.senha || !est_mt.tem) return 0;
    int z = zona_em(x, y); if (z != 9010 && z != 9011) return 0;
    est_mt.off = est_mt_xde(z == 9010 ? est_mt.ini : est_mt.fim) - x;
    est_mt_arrasto(z == 9010 ? 1 : 2);
    return 1;
}
static __attribute__((unused)) void est_mt_realce(cairo_t *c, double x, double y, double w, double h) {
    if (!est_mt.tudo || w <= 0) return;
    est_cor(c, T.destaque, 0.30); cairo_rectangle(c, x, y, w, h); cairo_fill(c);
}
#endif
/* retorno visual ao tocar: escurece o botão/zona sob o dedo na hora (o redesenho ao soltar desfaz).
   Chamar no ButtonPress e depois XFlush. */
static __attribute__((unused)) void est_realca(cairo_t *c, cairo_surface_t *s, int x, int y) {
    for (int i = est_nz - 1; i >= 0; i--) {
        EstZona *z = &est_z[i];
        if (x >= z->x && x < z->x + z->w && y >= z->y && y < z->y + z->h) {
            cairo_save(c);
            if (EST_98) {   /* C98: o que está sob o dedo "afunda" (relevo invertido) */
                cairo_set_source_rgba(c, 0, 0, 0, 0.12); cairo_rectangle(c, z->x + 6, z->y + 6, z->w - 12, z->h - 12); cairo_fill(c);
                est_relevo3d(c, z->x + 6, z->y + 6, z->w - 12, z->h - 12, 1);
            } else { cairo_set_source_rgba(c, 0, 0, 0, 0.28); est_ret(c, z->x + 6, z->y + 6, z->w - 12, z->h - 12, 12); cairo_fill(c); }
            cairo_restore(c);
            cairo_surface_flush(s); return;
        }
    }
}
/* retorno genérico (onde não há zonas): círculo sob o dedo */
static __attribute__((unused)) void est_marca_toque(cairo_t *c, cairo_surface_t *s, int x, int y) {
    cairo_save(c); cairo_set_source_rgba(c, 0.18, 0.42, 0.87, 0.35); cairo_arc(c, x, y, 26, 0, 2 * M_PI); cairo_fill(c);
    cairo_restore(c); cairo_surface_flush(s);
}
#endif
