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
static Tema T;
/* tamanho do texto global (Configurações → Tela; chave fonte=90|100|115|125, em %): aplicado no
   est_texto, então vale para todos os nossos apps, ao vivo (o tema é relido a cada redesenho) */
static double EST_FONTE = 1.0;
static __attribute__((unused)) void tema_carrega(void) {
    T = strcmp(conf_le("tema", "claro"), "escuro") ? TEMA_CLARO : TEMA_ESCURO;
    int f = conf_le_int("fonte", 100); if (f < 80 || f > 140) f = 100; EST_FONTE = f / 100.0;
}

/* ---- desenho ---- */
static __attribute__((unused)) void est_cor(cairo_t *c, const char *s, double a) {
    /* 08/12: cor nula (tema ainda não carregado) derrubava o lançador no boot com SIGSEGV → cinza neutro */
    unsigned v = (s && s[0] == '#') ? strtoul(s + 1, NULL, 16) : 0x808080;
    cairo_set_source_rgba(c, ((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a);
}
static __attribute__((unused)) void est_ret(cairo_t *c, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(c);
    cairo_arc(c, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(c, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(c, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(c, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(c);
}
static __attribute__((unused)) void est_fundo(cairo_t *c, int w, int h) {
    unsigned a = strtoul(T.fundo1 + 1, NULL, 16), b = strtoul(T.fundo2 + 1, NULL, 16);
    cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, h);
    cairo_pattern_add_color_stop_rgb(g, 0, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0);
    cairo_pattern_add_color_stop_rgb(g, 1, ((b >> 16) & 255) / 255.0, ((b >> 8) & 255) / 255.0, (b & 255) / 255.0);
    cairo_set_source(c, g); cairo_paint(c); cairo_pattern_destroy(g); (void)w;
}
static __attribute__((unused)) void est_cartao(cairo_t *c, double x, double y, double w, double h, int apertado) {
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
    cairo_move_to(c, x0, y); cairo_show_text(c, s); return te.x_advance;
}
/* botão arredondado com rótulo centralizado */
static __attribute__((unused)) void est_botao(cairo_t *c, double x, double y, double w, double h, const char *rot, const char *cor, double tam) {
    est_cor(c, cor, 1); est_ret(c, x, y, w, h, 12); cairo_fill(c);
    est_cor(c, "#ffffff", 1); est_texto(c, rot, x + w / 2, y + h / 2 + tam * 0.36, tam, 1, 1, w - 10);
}
/* cabeçalho padrão com título e botão ✕ (área de toque: x > w-72) */
static __attribute__((unused)) void est_cabecalho(cairo_t *c, int w, const char *titulo, int alt) {
    est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, w, alt); cairo_fill(c);
    est_cor(c, T.barra_txt, 1); est_texto(c, titulo, 18, alt / 2.0 + 7, 19, 1, 0, w - 110);
    est_cor(c, T.perigo, 1); est_ret(c, w - 60, (alt - 36) / 2.0, 52, 36, 10); cairo_fill(c);
    est_cor(c, "#ffffff", 1); cairo_set_line_width(c, 3); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
    double cx = w - 34, cy = alt / 2.0;
    cairo_move_to(c, cx - 8, cy - 8); cairo_line_to(c, cx + 8, cy + 8); cairo_move_to(c, cx + 8, cy - 8); cairo_line_to(c, cx - 8, cy + 8); cairo_stroke(c);
}
/* faixa de ferramentas sem título/✕ (apps normais: o título e o ✕ ficam na barra do Matchbox) */
static __attribute__((unused)) void est_faixa(cairo_t *c, int w, const char *txt, int alt) {
    est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, w, alt); cairo_fill(c);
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
    est_cor(c, sel ? "#ffffff" : cor, sel ? 0.22 : 1); est_ret(c, x + 8, ic - 13, 26, 26, 8); cairo_fill(c);
    est_glifo(c, icone, x + 21, ic, 17, "#ffffff", 1);
    double lw = w - 50 - (cont >= 0 ? 36 : 6);
    est_cor(c, sel ? "#ffffff" : T.texto, 1);
    {   /* rótulo cortado com "…" */
        char b[64], t[72]; snprintf(b, sizeof b, "%s", rot); snprintf(t, sizeof t, "%s", b);
        cairo_select_font_face(c, "DejaVu Sans", 0, sel ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(c, 13.5 * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(c, t, &te); size_t l = strlen(b);
        while (te.x_advance > lw && l > 1) { do l--; while (l > 0 && (b[l] & 0xC0) == 0x80); b[l] = 0; snprintf(t, sizeof t, "%s…", b); cairo_text_extents(c, t, &te); }
        cairo_move_to(c, x + 42, ic + 5); cairo_show_text(c, t);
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
    if (contorno) {
        est_cor(c, cor, T.escuro ? 0.16 : 0.08); est_ret(c, x, y, w, h, h / 2); cairo_fill(c);
        est_cor(c, cor, 1); cairo_set_line_width(c, 1.6); est_ret(c, x + 0.8, y + 0.8, w - 1.6, h - 1.6, h / 2 - 1); cairo_stroke(c);
        est_cor(c, cor, 1);
    } else { est_cor(c, cor, 1); est_ret(c, x, y, w, h, h / 2); cairo_fill(c); est_cor(c, "#ffffff", 1); }
    est_texto(c, rot, x + w / 2, y + h / 2 + tam * 0.36, tam, 1, 1, w - 16);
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
static __attribute__((unused)) void est_copia_dp(Display *dp, const char *txt) {
    Window dono = dp ? XGetSelectionOwner(dp, XInternAtom(dp, "_BRISA_TEXTO", False)) : None;
    if (dono != None) {
        Window raiz = DefaultRootWindow(dp);
        XChangeProperty(dp, raiz, XInternAtom(dp, "_ESTACAO_AREA_TRANSF", False), XInternAtom(dp, "UTF8_STRING", False), 8,
                        PropModeReplace, (const unsigned char *)txt, (int)strlen(txt));
        XEvent e; memset(&e, 0, sizeof e);
        e.xclient.type = ClientMessage; e.xclient.window = dono; e.xclient.format = 32;
        e.xclient.message_type = XInternAtom(dp, "_BRISA_TEXTO_COPIA", False);
        XSendEvent(dp, dono, False, NoEventMask, &e); XFlush(dp);
        return;
    }
    char arq[64]; snprintf(arq, sizeof arq, "/tmp/est-copia-%d", (int)getpid());
    FILE *f = fopen(arq, "w"); if (!f) return; fputs(txt, f); fclose(f);
    char cmd[160]; snprintf(cmd, sizeof cmd, "brisa-texto --copia < %s; rm -f %s", arq, arq); est_executa(cmd);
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
    est_cor(c, T.texto2, 1); cairo_set_line_width(c, 2);
    cairo_save(c); cairo_translate(c, cx, cy); cairo_scale(c, 1, 0.6); cairo_arc(c, 0, 0, r * 1.3, 0, 2 * M_PI); cairo_restore(c); cairo_stroke(c);
    cairo_arc(c, cx, cy, r * 0.45, 0, 2 * M_PI); cairo_fill(c);
    if (!est_ver_senha) { cairo_move_to(c, cx - r * 1.3, cy + r * 1.0); cairo_line_to(c, cx + r * 1.3, cy - r * 1.0); cairo_stroke(c); }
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
            cairo_save(c); cairo_set_source_rgba(c, 0, 0, 0, 0.28);
            est_ret(c, z->x + 6, z->y + 6, z->w - 12, z->h - 12, 12); cairo_fill(c); cairo_restore(c);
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
