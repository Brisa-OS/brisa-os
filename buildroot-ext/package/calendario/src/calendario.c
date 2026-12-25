/*
 * calendario 1.0 (08/12): Calendário da Brisa (Xlib + cairo, toque, visual da Loja 3.0). App da loja.
 * - Mês em grade (domingo a sábado), hoje em destaque, feriados nacionais (fixos e móveis, calculados offline).
 * - Trocar de mês: ‹ ›, arrastar o dedo para os lados ou "Hoje".
 * - Tocar num dia: painel à direita com o feriado e os compromissos; "+ Novo" abre o formulário (hora e texto,
 *   acima do teclado virtual); tocar num compromisso mostra "Remover".
 * - Compromissos em /mnt/sd/calendario.txt (sem a área de dados: /root/.estacao/calendario.txt), uma linha por
 *   compromisso: AAAA-MM-DD<TAB>HH:MM (ou "--:--" = dia todo)<TAB>texto.
 * - "calendario" abre no dia de hoje; o lançador abre ao tocar no relógio (tela inicial e barra).
 * Pré-visualização sem X: CAL_PNG=saida.png [CAL_DATA=AAAA-MM-DD] [CAL_FORM=1].
 * 1.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md): meses e dias pelo catálogo comum, datas com
 * posicionais; os feriados ficam com o nome brasileiro (decisão D5 do Alan).
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "estacao.h"
#include "idioma.h"

#define TOPO 58
#define PAINEL_W 262   /* painel do dia, à direita */
#define MAXEV 400
static Display *d; static Window win; static int W = 800, H = 414, scr;
static cairo_surface_t *sup; static cairo_t *cr;

static const char *MES[] = {N_("janeiro"), N_("fevereiro"), N_("março"), N_("abril"), N_("maio"), N_("junho"), N_("julho"), N_("agosto"), N_("setembro"), N_("outubro"), N_("novembro"), N_("dezembro")};
static const char *MES_C[] = {N_("Janeiro"), N_("Fevereiro"), N_("Março"), N_("Abril"), N_("Maio"), N_("Junho"), N_("Julho"), N_("Agosto"), N_("Setembro"), N_("Outubro"), N_("Novembro"), N_("Dezembro")};
static const char *DIA[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"), N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
static const char *DIA_C[] = {"D", "S", "T", "Q", "Q", "S", "S"};
static const char *DIA_C_EN[] = {"S", "M", "T", "W", "T", "F", "S"};   /* iniciais repetidas: não dá para traduzir pela chave */

static int hoje_a, hoje_m, hoje_d;         /* hoje */
static int ver_a, ver_m;                   /* mês mostrado (m: 1..12) */
static int sel_a, sel_m, sel_d;            /* dia escolhido */
static int ev_sel = -1;                    /* compromisso tocado (mostra Remover) */

/* ---------- datas ---------- */
static int bissexto(int a) { return (a % 4 == 0 && a % 100) || a % 400 == 0; }
static int dias_mes(int a, int m) { static const int n[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return m == 2 && bissexto(a) ? 29 : n[m - 1]; }
static int dia_semana(int a, int m, int dd) {   /* 0 = domingo (Sakamoto) */
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) a--; return (a + a / 4 - a / 100 + a / 400 + t[m - 1] + dd) % 7;
}
/* dia juliano simples para somar dias (Páscoa ± n) */
static long jd(int a, int m, int dd) { int x = (14 - m) / 12, y = a + 4800 - x, mm = m + 12 * x - 3;
    return dd + (153 * mm + 2) / 5 + 365L * y + y / 4 - y / 100 + y / 400 - 32045; }
static long pascoa(int a) {   /* algoritmo anônimo gregoriano */
    int A = a % 19, b = a / 100, c = a % 100, dd = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3,
        h = (19 * A + b - dd - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7, m = (A + 11 * h + 22 * l) / 451;
    int mes = (h + l - 7 * m + 114) / 31, dia = ((h + l - 7 * m + 114) % 31) + 1; return jd(a, mes, dia);
}
/* feriado nacional (ou data comemorativa móvel); NULL se não for */
static const char *feriado(int a, int m, int dd) {
    static const struct { int m, d; const char *n; } fx[] = {
        {1, 1, "Confraternização Universal"}, {4, 21, "Tiradentes"}, {5, 1, "Dia do Trabalho"}, {9, 7, "Independência do Brasil"},
        {10, 12, "Nossa Senhora Aparecida"}, {11, 2, "Finados"}, {11, 15, "Proclamação da República"},
        {11, 20, "Consciência Negra"}, {12, 25, "Natal"}};
    for (unsigned i = 0; i < sizeof fx / sizeof fx[0]; i++) if (fx[i].m == m && fx[i].d == dd) return fx[i].n;
    long p = pascoa(a), j = jd(a, m, dd);
    if (j == p - 47) return "Carnaval";
    if (j == p - 48) return "Carnaval (segunda)";
    if (j == p - 46) return "Quarta-feira de Cinzas";
    if (j == p - 2) return "Sexta-feira Santa";
    if (j == p) return "Páscoa";
    if (j == p + 60) return "Corpus Christi";
    return NULL;
}
static int feriado_folga(const char *f) { return f && strcmp(f, "Quarta-feira de Cinzas") && strcmp(f, "Páscoa"); }

/* ---------- compromissos ---------- */
typedef struct { int a, m, d; char hora[6]; char txt[120]; } Ev;
static Ev ev[MAXEV]; static int nev;
static const char *arq_eventos(void) {
    static char p[96];
    if (access("/mnt/sd/lost+found", F_OK) == 0) snprintf(p, sizeof p, "/mnt/sd/calendario.txt");
    else { const char *h = getenv("HOME"); snprintf(p, sizeof p, "%s/.estacao/calendario.txt", h ? h : "/root"); }
    return p;
}
/* integração com o app Relógio (08/12): alarmes do dia no painel e sino nos compromissos que ele vai avisar */
static int tem_relogio(void) { return access("/usr/bin/relogio", X_OK) == 0; }
typedef struct { int h, m; char rot[64]; } AlDia;
static int alarmes_do_dia(int a, int m, int d, AlDia *o, int max) {
    char p[96]; const char *arq = arq_eventos(); snprintf(p, sizeof p, "%.*salarmes.txt", (int)(strrchr(arq, '/') - arq + 1), arq);
    FILE *f = tem_relogio() ? fopen(p, "r") : NULL; char l[200]; int n = 0;
    time_t agora = time(NULL); struct tm hj; localtime_r(&agora, &hj);
    long jsel = jd(a, m, d), jhj = jd(hj.tm_year + 1900, hj.tm_mon + 1, hj.tm_mday);
    while (f && n < max && fgets(l, sizeof l, f)) {
        int id, h, mi, dias, ativo; char rot[64] = "";
        if (sscanf(l, "%d\t%d:%d\t%d\t%d\t%63[^\n]", &id, &h, &mi, &dias, &ativo, rot) < 5 || !ativo || jsel < jhj) continue;
        int ok;
        if (dias) ok = (dias >> dia_semana(a, m, d)) & 1;
        else { int passou = h * 60 + mi <= hj.tm_hour * 60 + hj.tm_min; ok = jsel == jhj + (passou ? 1 : 0); }   /* "uma vez" */
        if (jsel == jhj && dias && h * 60 + mi <= hj.tm_hour * 60 + hj.tm_min) ok = 0;   /* hoje, já tocou */
        if (!ok) continue;
        o[n].h = h; o[n].m = mi; snprintf(o[n].rot, sizeof o[n].rot, "%s", rot[0] ? rot : _("Alarme")); n++;
    }
    if (f) fclose(f);
    return n;
}
static int cmp_ev(const void *x, const void *y) {
    const Ev *a = x, *b = y; long ja = jd(a->a, a->m, a->d), jb = jd(b->a, b->m, b->d);
    if (ja != jb) return ja < jb ? -1 : 1;
    return strcmp(a->hora, b->hora);   /* "--:--" (dia todo) vem antes */
}
static void le_eventos(void) {
    nev = 0; FILE *f = fopen(arq_eventos(), "r"); char l[256];
    while (f && nev < MAXEV && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; Ev e = {0}; char *t1 = strchr(l, '\t'); if (!t1) continue; *t1 = 0;
        char *t2 = strchr(t1 + 1, '\t'); if (!t2) continue; *t2 = 0;
        if (sscanf(l, "%d-%d-%d", &e.a, &e.m, &e.d) != 3) continue;
        snprintf(e.hora, sizeof e.hora, "%.5s", t1 + 1); snprintf(e.txt, sizeof e.txt, "%s", t2 + 1);
        ev[nev++] = e;
    }
    if (f) fclose(f);
    qsort(ev, nev, sizeof(Ev), cmp_ev);
}
static int grava_eventos(void) {
    char tmp[110]; snprintf(tmp, sizeof tmp, "%s.novo", arq_eventos());
    { char dir[110]; snprintf(dir, sizeof dir, "%s", arq_eventos()); char *b = strrchr(dir, '/'); if (b) { *b = 0; mkdir(dir, 0755); } }
    FILE *f = fopen(tmp, "w"); if (!f) return -1;
    for (int i = 0; i < nev; i++) fprintf(f, "%04d-%02d-%02d\t%s\t%s\n", ev[i].a, ev[i].m, ev[i].d, ev[i].hora, ev[i].txt);
    fflush(f); fsync(fileno(f)); fclose(f);
    return rename(tmp, arq_eventos());
}
static int conta_ev(int a, int m, int dd) { int k = 0; for (int i = 0; i < nev; i++) if (ev[i].a == a && ev[i].m == m && ev[i].d == dd) k++; return k; }

/* ---------- formulário (novo compromisso) ---------- */
static int form;                    /* aberto? */
static char form_txt[120];
static int form_min = -1;           /* minutos desde 00:00; -1 = dia todo */
static char aviso[120];

/* ---------- desenho ---------- */
static double grade_x0(void) { return 12; }
/* F6 (24/12): retrato (W < 600) = grade em cima, na largura toda, e o painel do dia embaixo (antes a grade ficava com
   188 px e os números se encostavam) */
static int retr(void) { return W < 600; }
static double grade_w(void) { return retr() ? W - 32 : W - PAINEL_W - 30; }
static double grade_card_h(void) { return retr() ? floor((H - TOPO) * 0.56) : H - TOPO - 14; }
#define SEM_H 24
static double cel_w(void) { return grade_w() / 7.0; }
static double cel_h(void) { return (TOPO + 6 + grade_card_h() - 2 - (TOPO + 10 + SEM_H)) / 6.0; }
static double grade_y0(void) { return TOPO + 10 + SEM_H; }
static void glifo_calendario(double cx, double cy, double s, const char *cor) {   /* ícone de calendário */
    est_cor(cr, cor, 1); cairo_set_line_width(cr, 2.2 * s / 24); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    est_ret(cr, cx - s * 0.45, cy - s * 0.36, s * 0.9, s * 0.8, s * 0.12); cairo_stroke(cr);
    cairo_rectangle(cr, cx - s * 0.45, cy - s * 0.36, s * 0.9, s * 0.2); cairo_fill(cr);
    cairo_move_to(cr, cx - s * 0.22, cy - s * 0.48); cairo_line_to(cr, cx - s * 0.22, cy - s * 0.28);
    cairo_move_to(cr, cx + s * 0.22, cy - s * 0.48); cairo_line_to(cr, cx + s * 0.22, cy - s * 0.28); cairo_stroke(cr);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) { cairo_arc(cr, cx - s * 0.22 + i * s * 0.22, cy + s * 0.04 + j * s * 0.2, s * 0.05, 0, 2 * M_PI); cairo_fill(cr); }
}
static void seta(double cx, double cy, int dir, const char *cor) {
    est_cor(cr, cor, 1); cairo_set_line_width(cr, 2.6); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, cx + 4 * dir, cy - 8); cairo_line_to(cr, cx - 4 * dir, cy); cairo_line_to(cr, cx + 4 * dir, cy + 8); cairo_stroke(cr);
}
static void desenha_cabecalho(void) {
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    est_cor(cr, "#d94f4f", 1); est_ret(cr, 14, 11, 36, 36, 10); cairo_fill(cr);
    glifo_calendario(32, 30, 22, "#ffffff");
    char t[64]; snprintf(t, sizeof t, _("%s de %d"), _(MES_C[ver_m - 1]), ver_a);
    double nav = retr() ? 196 : 300;   /* ‹ Hoje › (retrato: setas 44 e Hoje 72) */
    est_cor(cr, T.barra_txt, 1); est_texto(cr, t, 62, 25, 17, 1, 0, W - 62 - nav);
    snprintf(t, sizeof t, _("hoje: %1$s, %2$d de %3$s"), _(DIA[dia_semana(hoje_a, hoje_m, hoje_d)]), hoje_d, _(MES[hoje_m - 1]));
    est_cor(cr, "#b9d0e8", 1); est_texto(cr, t, 62, 45, 12, 0, 0, W - 62 - nav);
    /* ‹  Hoje  › */
    double sw = retr() ? 44 : 54, hw = retr() ? 72 : 100;
    double x = W - 12 - sw;
    est_cor(cr, "#ffffff", 0.12); est_ret(cr, x, 9, sw, 40, 12); cairo_fill(cr); seta(x + sw / 2, 29, -1, "#ffffff"); zona(x - 4, 0, sw + 8, TOPO, 2);
    x -= hw + 12;
    int e_hoje = ver_a == hoje_a && ver_m == hoje_m && sel_a == hoje_a && sel_m == hoje_m && sel_d == hoje_d;
    est_cor(cr, e_hoje ? "#ffffff" : T.destaque, e_hoje ? 0.12 : 1); est_ret(cr, x, 9, hw, 40, 20); cairo_fill(cr);
    est_cor(cr, "#ffffff", 1); est_texto(cr, _("Hoje"), x + hw / 2, 34, 14, 1, 1, hw - 10); zona(x - 4, 0, hw + 8, TOPO, 3);
    x -= sw + 12;
    est_cor(cr, "#ffffff", 0.12); est_ret(cr, x, 9, sw, 40, 12); cairo_fill(cr); seta(x + sw / 2, 29, 1, "#ffffff"); zona(x - 4, 0, sw + 8, TOPO, 1);
}
static void desenha_grade(void) {
    double x0 = grade_x0(), cw = cel_w(), ch = cel_h(), y0 = grade_y0();
    est_cartao(cr, x0 - 4, TOPO + 6, grade_w() + 8, grade_card_h(), 0);
    for (int i = 0; i < 7; i++) {
        est_cor(cr, i == 0 ? "#d94f4f" : T.texto2, 1); est_texto(cr, (strcmp(idioma_atual(), "en") ? DIA_C : DIA_C_EN)[i], x0 + i * cw + cw / 2, TOPO + 28, 11.5, 1, 1, 0);
    }
    int ini = dia_semana(ver_a, ver_m, 1), n = dias_mes(ver_a, ver_m);
    int pa = ver_m == 1 ? ver_a - 1 : ver_a, pm = ver_m == 1 ? 12 : ver_m - 1, np = dias_mes(pa, pm);
    for (int k = 0; k < 42; k++) {
        int dd = k - ini + 1, a = ver_a, m = ver_m, fora = 0;
        if (dd < 1) { dd += np; a = pa; m = pm; fora = 1; }
        else if (dd > n) { dd -= n; m = ver_m == 12 ? 1 : ver_m + 1; a = ver_m == 12 ? ver_a + 1 : ver_a; fora = 1; }
        double cx = x0 + (k % 7) * cw, cy = y0 + (k / 7) * ch, mx = cx + cw / 2, my = cy + ch / 2 - 4;
        int hoje = a == hoje_a && m == hoje_m && dd == hoje_d, sel = a == sel_a && m == sel_m && dd == sel_d;
        const char *f = feriado(a, m, dd); int folga = feriado_folga(f), dom = k % 7 == 0;
        double r = ch / 2 - 6 < 19 ? ch / 2 - 6 : 19;
        if (sel && !hoje) { est_cor(cr, T.destaque, T.escuro ? 0.3 : 0.14); cairo_arc(cr, mx, my, r, 0, 2 * M_PI); cairo_fill(cr);
                            est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2); cairo_arc(cr, mx, my, r, 0, 2 * M_PI); cairo_stroke(cr); }
        if (hoje) { est_cor(cr, T.destaque, 1); cairo_arc(cr, mx, my, r, 0, 2 * M_PI); cairo_fill(cr); }
        char s[4]; snprintf(s, sizeof s, "%d", dd);
        est_cor(cr, hoje ? "#ffffff" : (folga || dom) ? "#d94f4f" : T.texto, fora ? 0.35 : 1);
        est_texto(cr, s, mx, my + 5.5, 15, hoje || sel || folga, 1, 0);
        /* marcas: pontinho azul = compromisso; traço vermelho = feriado */
        int ne = conta_ev(a, m, dd);
        double py = cy + ch - 7;
        if (f && !ne) { est_cor(cr, "#d94f4f", fora ? 0.3 : 0.9); est_ret(cr, mx - 7, py - 1.5, 14, 3, 1.5); cairo_fill(cr); }
        if (ne) {
            int k2 = ne > 3 ? 3 : ne; double px = mx - (k2 - 1) * 4.5;
            for (int i = 0; i < k2; i++) { est_cor(cr, i == 0 && f ? "#d94f4f" : T.ok, fora ? 0.35 : 1); cairo_arc(cr, px + i * 9, py, 2.8, 0, 2 * M_PI); cairo_fill(cr); }
        }
        zona(cx, cy, cw, ch, 1000 + k);
    }
}
static void desenha_painel(void) {
    double px = W - PAINEL_W - 10, pw = PAINEL_W, py = TOPO + 6, ph = H - TOPO - 14;
    if (retr()) { px = 8; pw = W - 16; py = TOPO + 6 + grade_card_h() + 8; ph = H - py - 8; }
    est_cartao(cr, px, py, pw, ph, 0);
    int ds = dia_semana(sel_a, sel_m, sel_d);
    char t[80]; snprintf(t, sizeof t, "%d", sel_d);
    est_cor(cr, T.destaque, 1); est_texto(cr, t, px + 18, py + 46, 38, 1, 0, 0);
    double nw = 0; { cairo_text_extents_t te; cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 38 * EST_FONTE); cairo_text_extents(cr, t, &te); nw = te.x_advance; }
    est_cor(cr, T.texto, 1); est_texto(cr, _(DIA[ds]), px + 28 + nw, py + 28, 13.5, 1, 0, pw - 40 - nw);
    snprintf(t, sizeof t, _("%s de %d"), _(MES[sel_m - 1]), sel_a);
    est_cor(cr, T.texto2, 1); est_texto(cr, t, px + 28 + nw, py + 46, 12, 0, 0, pw - 40 - nw);
    double y = py + 62;
    const char *f = feriado(sel_a, sel_m, sel_d);
    if (f) {
        est_cor(cr, "#d94f4f", T.escuro ? 0.25 : 0.12); est_ret(cr, px + 12, y, pw - 24, 30, 15); cairo_fill(cr);
        est_glifo(cr, "estrela", px + 28, y + 15, 13, "#d94f4f", 1);
        est_cor(cr, "#d94f4f", 1); est_texto(cr, f, px + 42, y + 20, 12, 1, 0, pw - 64);
        y += 38;
    }
    /* compromissos do dia */
    int k = 0; double botao_y = py + ph - 56;
    int lembra = tem_relogio() && conf_le_int("relogio_lembrete", 10) > 0;
    AlDia ad[6]; int nad = alarmes_do_dia(sel_a, sel_m, sel_d, ad, 6);
    for (int i = 0; i < nev; i++) {
        if (ev[i].a != sel_a || ev[i].m != sel_m || ev[i].d != sel_d) continue;
        if (y + 50 > botao_y) { est_cor(cr, T.texto2, 1); est_texto(cr, _("(mais compromissos...)"), px + 18, y + 14, 11, 0, 0, 0); break; }
        int s = i == ev_sel;
        est_cor(cr, s ? T.destaque : T.texto2, s ? (T.escuro ? 0.3 : 0.14) : 0.08); est_ret(cr, px + 12, y, pw - 24, 46, 10); cairo_fill(cr);
        est_cor(cr, T.ok, 1); est_ret(cr, px + 12, y + 8, 4, 30, 2); cairo_fill(cr);
        est_cor(cr, T.texto2, 1); double hw = est_texto(cr, strcmp(ev[i].hora, "--:--") ? ev[i].hora : _("dia todo"), px + 26, y + 18, 11, 1, 0, 0);
        if (lembra && strcmp(ev[i].hora, "--:--")) est_glifo(cr, "sino", px + 34 + hw, y + 14, 11, "#e07a2e", 1);   /* o Relógio avisa */
        est_cor(cr, T.texto, 1); est_texto(cr, ev[i].txt, px + 26, y + 37, 13, 0, 0, s ? pw - 140 : pw - 50);
        zona(px + 12, y, pw - 24, 46, 3000 + i);
        if (s) { double bx = px + pw - 104; est_pilula(cr, bx, y + 8, 84, 30, _("Remover"), T.perigo, 0, 12); zona(bx - 6, y, 96, 46, 4000 + i); }
        y += 52; k++;
    }
    for (int i = 0; i < nad; i++) {   /* alarmes do dia (app Relógio): toque abre os Alarmes */
        if (y + 34 > botao_y) break;
        est_cor(cr, "#e07a2e", T.escuro ? 0.22 : 0.10); est_ret(cr, px + 12, y, pw - 24, 30, 15); cairo_fill(cr);
        est_glifo(cr, "sino", px + 28, y + 15, 13, "#e07a2e", 1);
        char t2[96]; snprintf(t2, sizeof t2, "%02d:%02d  %s", ad[i].h, ad[i].m, ad[i].rot);
        est_cor(cr, T.texto, 1); est_texto(cr, t2, px + 42, y + 20, 12, 0, 0, pw - 64);
        zona(px + 12, y - 2, pw - 24, 34, 5000);
        y += 36; k++;
    }
    if (!k) {
        est_cor(cr, T.texto2, 0.15); cairo_arc(cr, px + pw / 2, y + 44, 26, 0, 2 * M_PI); cairo_fill(cr);
        glifo_calendario(px + pw / 2, y + 45, 26, T.texto2);
        est_cor(cr, T.texto2, 1); est_texto(cr, _("Nenhum compromisso."), px + pw / 2, y + 92, 12.5, 0, 1, pw - 30);
    }
    est_pilula(cr, px + 12, botao_y, pw - 24, 44, _("+ Novo compromisso"), T.ok, 0, 14); zona(px + 12, botao_y - 4, pw - 24, 52, 10);
}
static void hora_txt(char *o, size_t n) { if (form_min < 0) snprintf(o, n, _("Dia todo")); else snprintf(o, n, "%02d:%02d", form_min / 60, form_min % 60); }
static void desenha_form(void) {
    est_cor(cr, "#000000", 0.5); cairo_paint(cr); zonas_limpa();
    if (est_tlog_ok) est_tlog(cr, "⧉camada", 0, 0, 0, 0, 0, 0, 0);   /* texto-apps: o formulário cobre a grade */
    double k = EST_FONTE > 1 ? EST_FONTE : 1;   /* F6: rótulos e linhas crescem com o texto acima de 100% */
    /* no alto: o teclado virtual fica embaixo e encolhe a janela */
    double fx = retr() ? 12 : 40, fw = W - 2 * fx, fy = 10, fh = 196 + 50 * (k - 1);
    est_cartao(cr, fx, fy, fw, fh, 0);
    char t[96]; snprintf(t, sizeof t, _("Novo compromisso · %1$s, %2$d de %3$s"), _(DIA[dia_semana(sel_a, sel_m, sel_d)]), sel_d, _(MES[sel_m - 1]));
    est_cor(cr, T.texto, 1); est_texto(cr, t, fx + 20, fy + 30, 15, 1, 0, fw - 40);
    /* hora: − valor + */
    double lx = 70 * k + 20;   /* largura da coluna dos rótulos (90 a 100%) */
    est_cor(cr, T.texto2, 1); est_texto(cr, _("Hora"), fx + 20, fy + 66, 13, 1, 0, lx - 24);
    double sx = fx + lx, sw = retr() ? 150 : 200, cy = fy + 61;
    est_cor(cr, T.escuro ? "#0e151d" : "#e6eef6", 1); est_ret(cr, sx, cy - 19, sw, 38, 19); cairo_fill(cr);
    for (int k = 0; k < 2; k++) {
        double bx = k ? sx + sw - 19 : sx + 19;
        est_cor(cr, T.destaque, 1); cairo_arc(cr, bx, cy, 15, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 2.6); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(cr, bx - 6, cy); cairo_line_to(cr, bx + 6, cy); if (k) { cairo_move_to(cr, bx, cy - 6); cairo_line_to(cr, bx, cy + 6); } cairo_stroke(cr);
    }
    char h[16]; hora_txt(h, sizeof h); est_cor(cr, T.texto, 1); est_texto(cr, h, sx + sw / 2, cy + 5, 15, 1, 1, 0);
    zona(sx - 6, cy - 26, 50, 52, 20); zona(sx + sw - 44, cy - 26, 50, 52, 21);
    double dw = fx + fw - 16 - (sx + sw + 14); if (dw > 112) dw = 112;
    est_pilula(cr, sx + sw + 14, cy - 17, dw, 34, _("Dia todo"), "#5b7894", form_min >= 0, 12.5); zona(sx + sw + 10, cy - 24, dw + 8, 48, 22);
    /* texto */
    double ty = fy + 90 + 14 * (k - 1);
    est_cor(cr, T.texto2, 1); est_texto(cr, _("O quê"), fx + 20, ty + 21 * k + 5, 13, 1, 0, lx - 24);
    est_cor(cr, T.escuro ? "#0e151d" : "#eef3f8", 1); est_ret(cr, fx + lx, ty, fw - lx - 20, 42 * k, 10); cairo_fill(cr);
    zona(fx + lx, ty, fw - lx - 20, 42 * k, 23);
    char v[140]; snprintf(v, sizeof v, "%s▏", form_txt);
    est_cor(cr, form_txt[0] ? T.texto : T.texto2, 1);
    est_texto(cr, form_txt[0] ? v : _("▏ex.: dentista, reunião, aniversário"), fx + lx + 12, ty + 21 * k + 6, 14, 0, 0, fw - lx - 44);
    /* botões */
    double by = fy + fh - 54;
    double b1 = 140, b2 = 130, x2 = fx + 176;
    if (retr()) { b1 = b2 = (fw - 40 - 24) / 3; x2 = fx + 20 + b1 + 12; }   /* retrato: três iguais (antes o Teclado encostava no Salvar) */
    est_pilula(cr, fx + 20, by, b1, 40, _("Cancelar"), T.texto2, 1, 13.5); zona(fx + 16, by - 4, b1 + 8, 48, 24);
    est_pilula(cr, x2, by, b2, 40, _("Teclado"), "#5b7894", 1, 13.5); zona(x2 - 4, by - 4, b2 + 8, 48, 26);
    est_pilula(cr, fx + fw - 20 - b1, by, b1, 40, _("Salvar"), form_txt[0] ? T.ok : "#8a9bb0", 0, 13.5); zona(fx + fw - 24 - b1, by - 4, b1 + 8, 48, 25);
}
static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Calendário"), "calendario");   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    est_fundo(cr, W, H);
    desenha_grade(); desenha_painel(); desenha_cabecalho();
    if (aviso[0] && !form) {
        cairo_select_font_face(cr, "DejaVu Sans", 0, 0); cairo_set_font_size(cr, 12.5 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(cr, aviso, &te); double aw = te.x_advance + 36, ax = (grade_w() - aw) / 2 + 12, ay = H - 54;
        est_cor(cr, "#0b1219", 0.88); est_ret(cr, ax, ay, aw, 36, 18); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_texto(cr, aviso, ax + aw / 2, ay + 23, 12.5, 0, 1, 0);
    }
    if (form) desenha_form();
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}

/* ---------- ações ---------- */
static void muda_mes(int delta) {
    ver_m += delta; while (ver_m > 12) { ver_m -= 12; ver_a++; } while (ver_m < 1) { ver_m += 12; ver_a--; }
    sel_a = ver_a; sel_m = ver_m; if (sel_d > dias_mes(ver_a, ver_m)) sel_d = dias_mes(ver_a, ver_m);
    if (ver_a == hoje_a && ver_m == hoje_m) sel_d = hoje_d;
    ev_sel = -1; aviso[0] = 0;
}
static void abre_form(void) {
    form = 1; form_txt[0] = 0; form_min = -1; aviso[0] = 0;
    if (d) { est_foca(d, win); est_executa("teclado mostrar"); }
}
static void fecha_form(void) { form = 0; if (d) est_executa("teclado esconder"); }
static void salva_form(void) {
    char *p = form_txt; while (*p == ' ') p++;
    if (!*p) return;
    for (char *q = p; *q; q++) if (*q == '\t' || *q == '\n') *q = ' ';
    if (nev >= MAXEV) { snprintf(aviso, sizeof aviso, _("Limite de %d compromissos."), MAXEV); fecha_form(); return; }
    Ev e = {sel_a, sel_m, sel_d, "", ""}; hora_txt(e.hora, sizeof e.hora); if (form_min < 0) snprintf(e.hora, sizeof e.hora, "--:--");
    snprintf(e.txt, sizeof e.txt, "%s", p);
    ev[nev++] = e; qsort(ev, nev, sizeof(Ev), cmp_ev);
    if (grava_eventos() == 0) snprintf(aviso, sizeof aviso, _("Compromisso salvo."));
    else snprintf(aviso, sizeof aviso, _("Não consegui gravar o compromisso."));
    fecha_form();
}
static int toque(int z) {   /* devolve 1 para sair */
    if (form) {
        switch (z) {
        case 20: form_min = form_min < 0 ? 8 * 60 : (form_min + 24 * 60 - 15) % (24 * 60); break;
        case 21: form_min = form_min < 0 ? 8 * 60 : (form_min + 15) % (24 * 60); break;
        case 22: form_min = form_min < 0 ? 8 * 60 : -1; break;
        case 23: if (d) est_foca(d, win); break;
        case 24: fecha_form(); break;
        case 25: salva_form(); break;
        case 26: est_executa("teclado"); break;
        }
        return 0;
    }
    if (z == 1) muda_mes(-1);
    else if (z == 2) muda_mes(1);
    else if (z == 3) { ver_a = sel_a = hoje_a; ver_m = sel_m = hoje_m; sel_d = hoje_d; ev_sel = -1; aviso[0] = 0; }
    else if (z == 10) abre_form();
    else if (z >= 1000 && z < 1042) {
        int k = z - 1000, ini = dia_semana(ver_a, ver_m, 1), dd = k - ini + 1;
        if (dd < 1) { muda_mes(-1); sel_d = dd + dias_mes(ver_a, ver_m); }
        else if (dd > dias_mes(ver_a, ver_m)) { int n = dias_mes(ver_a, ver_m); muda_mes(1); sel_d = dd - n; }
        else { sel_a = ver_a; sel_m = ver_m; sel_d = dd; }
        ev_sel = -1; aviso[0] = 0;
    }
    else if (z == 5000) est_executa("relogio alarmes");
    else if (z >= 3000 && z < 3000 + MAXEV) ev_sel = ev_sel == z - 3000 ? -1 : z - 3000;
    else if (z >= 4000 && z < 4000 + MAXEV) {
        int i = z - 4000; memmove(ev + i, ev + i + 1, sizeof(Ev) * (nev - i - 1)); nev--; ev_sel = -1;
        snprintf(aviso, sizeof aviso, grava_eventos() == 0 ? _("Compromisso removido.") : _("Não consegui gravar."));
    }
    return 0;
}
static void le_hoje(void) {
    time_t t = time(NULL); struct tm *tm = localtime(&t);
    hoje_a = tm->tm_year + 1900; hoje_m = tm->tm_mon + 1; hoje_d = tm->tm_mday;
}
int main(void) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite abreviam/"…" em vez de encolher (docs/36 §18) */
    le_hoje(); ver_a = sel_a = hoje_a; ver_m = sel_m = hoje_m; sel_d = hoje_d;
    if (getenv("CAL_PNG")) {   /* pré-visualização sem X */
        if (getenv("CAL_DATA")) { sscanf(getenv("CAL_DATA"), "%d-%d-%d", &sel_a, &sel_m, &sel_d); ver_a = sel_a; ver_m = sel_m; }
        if (getenv("CAL_W")) W = atoi(getenv("CAL_W"));   /* F6: prévia em retrato */
        if (getenv("CAL_H")) H = atoi(getenv("CAL_H"));
        tema_carrega(); idioma_inicia("calendario"); le_eventos(); if (getenv("CAL_EV")) ev_sel = atoi(getenv("CAL_EV"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        if (getenv("CAL_FORM")) { form = 1; form_min = 14 * 60 + 30; snprintf(form_txt, sizeof form_txt, "Dentista"); }
        desenha(); cairo_surface_write_to_png(sup, getenv("CAL_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "sem DISPLAY\n"); return 1; }
    tema_carrega();   /* antes de qualquer desenho (lição de 08/12) */
    if (est_ja_aberto(d, "calendario")) return 0;   /* já aberto: traz para a frente */
    idioma_inicia("calendario");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Calendário"), "calendario");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    le_eventos();
    int alvo = -1, px = 0, py = 0, apertado = 0, arrastou = 0; XEvent e;
    for (;;) {
        while (!XPending(d)) {   /* virada do dia com o app aberto */
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {30, 0};
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0) {
                int a = hoje_a, m = hoje_m, dd = hoje_d; le_hoje();
                if (a != hoje_a || m != hoje_m || dd != hoje_d) desenha();
            }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress && form) {
            char b[16] = ""; KeySym k; int n = est_lookup(&e.xkey, b, sizeof b - 1, &k); b[n > 0 ? n : 0] = 0;
            if (est_tecla_colar(&e.xkey)) est_cola(d, win, form_txt, sizeof form_txt);
            else if (k == XK_Return || k == XK_KP_Enter) salva_form();
            else if (k == XK_Escape) fecha_form();
            else if (k == XK_BackSpace) { size_t l = strlen(form_txt); while (l && (form_txt[l - 1] & 0xC0) == 0x80) l--; if (l) form_txt[l - 1] = 0; }
            else if (n > 0 && (unsigned char)b[0] >= 32 && strlen(form_txt) + n < sizeof form_txt - 1) strcat(form_txt, b);
            desenha();
        } else if (e.type == KeyPress) {
            KeySym k = XLookupKeysym(&e.xkey, 0);
            if (k == XK_Escape) break;
            else if (k == XK_Left || k == XK_Page_Up) { muda_mes(-1); desenha(); }
            else if (k == XK_Right || k == XK_Page_Down) { muda_mes(1); desenha(); }
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            alvo = zona_em(e.xbutton.x, e.xbutton.y); px = e.xbutton.x; py = e.xbutton.y; apertado = 1; arrastou = 0;
            est_realca(cr, sup, px, py); XFlush(d);
        } else if (e.type == MotionNotify && apertado) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dx = e.xmotion.x - px, dy = e.xmotion.y - py;
            /* arrastar para os lados na grade = trocar de mês */
            if (!form && !arrastou && px < grade_w() + 20 && py > TOPO && (!retr() || py < TOPO + 6 + grade_card_h()) && abs(dx) > 60 && abs(dx) > 2 * abs(dy)) {
                arrastou = 1; muda_mes(dx < 0 ? 1 : -1); desenha();
            }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && apertado) {
            apertado = 0;
            if (arrastou) { arrastou = 0; continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z >= 0 && z == alvo) { if (toque(z)) break; }
            desenha();
        }
    }
    return 0;
}
