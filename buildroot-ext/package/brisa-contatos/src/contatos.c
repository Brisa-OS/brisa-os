/*
 * contatos — Brisa Contatos (C15 do docs/28, 21/12/2026, alpha 0.1): agenda de contatos em vCard local.
 *   - cada contato é um arquivo .vcf em /root/Contatos (vCard 3.0; abre em qualquer app de contatos e vai para o NAS pelo
 *     backup); um .vcf com vários contatos (exportado do celular, vCard 2.1 com QUOTED-PRINTABLE) é separado sozinho ao
 *     abrir, um arquivo por contato (o original vai para /root/Contatos/.importados/);
 *   - lista em ordem alfabética com busca (sem acento e sem maiúsculas; acha também pelo telefone);
 *   - ficha: celular, telefone, e-mail, empresa e observação; Copiar o número; tocar no e-mail abre o app de e-mail
 *     (Sylpheed ou Mutt, se instalados; senão copia o endereço);
 *   - editar e criar num formulário nativo (campo sempre à vista acima do teclado); apagar (vai para .apagados/).
 *     Linhas do vCard que o app não mostra (foto, aniversário, endereço...) são mantidas ao salvar.
 * Leveza: nenhum temporizador; desenho em buffer duplo.
 * Teste: CONTATOS_DIR=<pasta> (no lugar de /root/Contatos), CONTATOS_ESTADO=<arquivo> (estado + zonas),
 *        CONTATOS_EMAIL=<comando com %s> (no lugar do app de e-mail).
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char DIRC[400];
static volatile sig_atomic_t sair;

enum { Z_BUSCA = 1, Z_NOVO, Z_LIMPA_BUSCA, Z_VOLTAR = 10, Z_EDITAR, Z_APAGAR, Z_SALVAR, Z_TECLADO,
       Z_COPIA_CEL = 20, Z_COPIA_TEL, Z_EMAIL, Z_COPIA_EMAIL, Z_D_SIM = 30, Z_D_NAO, Z_LISTA = 90, Z_FORM = 91,
       Z_CAMPO = 60, Z_ITEM = 100 };
#define NC 6
enum { C_NOME, C_CEL, C_TEL, C_EMAIL, C_ORG, C_NOTA };
static const char *ROT[NC] = {N_("Nome"), N_("Celular"), N_("Telefone"), N_("E-mail"), N_("Empresa"), N_("Observação")};
typedef struct { char arq[300]; char c[NC][256]; char *extra; char chave[256]; } Contato;
static Contato *ct; static int nct, cap;
static int *vis; static int nvis;
static char busca[128]; static int foco_busca;
enum { T_LISTA, T_FICHA, T_EDITA };
static int tela = T_LISTA, atual = -1, dlg_apagar;
static Contato ed; static int ed_novo, foco = -1, teclado_vis;
static double rol, rol_form; static int seguir;   /* seguir: no próximo desenho, rola até o campo em foco */
static char aviso[200];

static void teclado(int sim) {
    if (sim == teclado_vis) return;
    teclado_vis = sim;
    if (d) { if (sim) est_foca(d, win); est_executa(sim ? "teclado mostrar" : "teclado esconder"); }
}

/* ---------------------------------------------------------------- vCard */
static void qp_decodifica(char *s) {   /* =C3=A3 → bytes */
    char *o = s;
    for (; *s; s++) {
        if (*s == '=' && s[1] && s[2]) { unsigned v; char h[3] = {s[1], s[2], 0}; if (sscanf(h, "%2x", &v) == 1) { *o++ = (char)v; s += 2; continue; } }
        *o++ = *s;
    }
    *o = 0;
}
static void desescapa(char *s) {   /* \n \, \; \\ */
    char *o = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1]) { s++; *o++ = (*s == 'n' || *s == 'N') ? ' ' : *s; }
        else *o++ = *s;
    }
    *o = 0;
}
static void escapa(const char *s, char *o, size_t n) {
    size_t k = 0;
    for (; *s && k + 3 < n; s++) {
        if (*s == ',' || *s == ';' || *s == '\\') o[k++] = '\\';
        if (*s == '\n') { o[k++] = '\\'; o[k++] = 'n'; continue; }
        o[k++] = *s;
    }
    o[k] = 0;
}
static void extra_poe(Contato *c, const char *l) {
    size_t a = c->extra ? strlen(c->extra) : 0, b = strlen(l);
    c->extra = realloc(c->extra, a + b + 3); memcpy(c->extra + a, l, b); memcpy(c->extra + a + b, "\r\n", 3);
}
/* lê um cartão de p (texto já desdobrado, linhas terminadas em \n); devolve o fim do cartão */
static const char *le_cartao(const char *p, Contato *c) {
    memset(c->c, 0, sizeof c->c); c->extra = NULL;
    char n_campo[256] = "";
    while (*p) {
        const char *fim = strchr(p, '\n'); size_t len = fim ? (size_t)(fim - p) : strlen(p);
        char l[2048]; if (len >= sizeof l) len = sizeof l - 1;
        memcpy(l, p, len); l[len] = 0; if (len && l[len - 1] == '\r') l[--len] = 0;
        p = fim ? fim + 1 : p + strlen(p);
        if (!strncasecmp(l, "END:VCARD", 9)) break;
        char *dp = strchr(l, ':'); if (!dp) continue;
        *dp = 0; char *val = dp + 1, *chave = l, par[256] = "";
        char *pv = strchr(chave, ';'); if (pv) { snprintf(par, sizeof par, "%s", pv + 1); *pv = 0; }
        for (char *q = par; *q; q++) *q = (char)toupper((unsigned char)*q);
        char v[1024]; snprintf(v, sizeof v, "%s", val);
        if (strstr(par, "QUOTED-PRINTABLE")) qp_decodifica(v);
        int alvo = -1;
        if (!strcasecmp(chave, "BEGIN") || !strcasecmp(chave, "VERSION")) continue;
        if (!strcasecmp(chave, "FN")) alvo = C_NOME;
        else if (!strcasecmp(chave, "N")) { snprintf(n_campo, sizeof n_campo, "%s", v); continue; }
        else if (!strcasecmp(chave, "TEL")) {
            int cel = strstr(par, "CELL") != NULL;
            if (cel && !c->c[C_CEL][0]) alvo = C_CEL; else if (!cel && !c->c[C_TEL][0]) alvo = C_TEL; else if (!c->c[C_CEL][0]) alvo = C_CEL;
        } else if (!strcasecmp(chave, "EMAIL") && !c->c[C_EMAIL][0]) alvo = C_EMAIL;
        else if (!strcasecmp(chave, "ORG") && !c->c[C_ORG][0]) { char *s = v; while ((s = strchr(s, ';'))) { if (s > v && s[-1] == '\\') { s++; continue; } *s = ' '; } alvo = C_ORG; }
        else if (!strcasecmp(chave, "NOTE") && !c->c[C_NOTA][0]) alvo = C_NOTA;
        if (alvo >= 0) { desescapa(v); snprintf(c->c[alvo], sizeof c->c[alvo], "%s", v); continue; }
        /* o resto fica como estava (foto, aniversário, endereço, outros telefones...) */
        *dp = ':'; if (pv) *pv = ';';
        extra_poe(c, l);
    }
    if (!c->c[C_NOME][0] && n_campo[0]) {   /* sem FN: monta pelo N (Sobrenome;Nome;...) */
        char sob[128] = "", nom[128] = ""; char *s = strchr(n_campo, ';');
        if (s) { *s = 0; snprintf(sob, sizeof sob, "%s", n_campo); char *t = strchr(s + 1, ';'); if (t) *t = 0; snprintf(nom, sizeof nom, "%s", s + 1); }
        else snprintf(sob, sizeof sob, "%s", n_campo);
        snprintf(c->c[C_NOME], sizeof c->c[C_NOME], "%s%s%s", nom, nom[0] && sob[0] ? " " : "", sob);
        desescapa(c->c[C_NOME]);
    }
    return p;
}
/* texto do arquivo → desdobrado (linha que começa com espaço/tab continua a anterior; QP com "=" no fim continua) */
static char *desdobra(const char *b) {
    size_t n = strlen(b); char *o = malloc(n + 2), *q = o;
    for (const char *p = b; *p; p++) {
        if (*p == '\r') continue;
        if (*p == '\n' && (p[1] == ' ' || p[1] == '\t')) { p++; continue; }
        if (*p == '=' && p[1] == '\r' && p[2] == '\n') { p += 2; continue; }   /* QP: quebra suave */
        if (*p == '=' && p[1] == '\n') { p++; continue; }
        *q++ = *p;
    }
    *q = 0; return o;
}
static int conta_cartoes(const char *b) { int n = 0; for (const char *p = b; (p = strcasestr(p, "BEGIN:VCARD")); p += 11) n++; return n; }
static void compoe(const Contato *c, char *o, size_t n) {
    char e[600], nome[300]; size_t k = 0;
    k += snprintf(o + k, n - k, "BEGIN:VCARD\r\nVERSION:3.0\r\n");
    escapa(c->c[C_NOME], nome, sizeof nome);
    k += snprintf(o + k, n - k, "FN:%s\r\n", nome);
    {   /* N: último nome como sobrenome */
        char t[256]; snprintf(t, sizeof t, "%s", c->c[C_NOME]); char *u = strrchr(t, ' ');
        char sob[256], nom[256];
        if (u) { *u = 0; escapa(u + 1, sob, sizeof sob); escapa(t, nom, sizeof nom); } else { escapa(t, sob, sizeof sob); nom[0] = 0; }
        k += snprintf(o + k, n - k, "N:%s;%s;;;\r\n", sob, nom);
    }
    if (c->c[C_CEL][0]) { escapa(c->c[C_CEL], e, sizeof e); k += snprintf(o + k, n - k, "TEL;TYPE=CELL:%s\r\n", e); }
    if (c->c[C_TEL][0]) { escapa(c->c[C_TEL], e, sizeof e); k += snprintf(o + k, n - k, "TEL;TYPE=VOICE:%s\r\n", e); }
    if (c->c[C_EMAIL][0]) { escapa(c->c[C_EMAIL], e, sizeof e); k += snprintf(o + k, n - k, "EMAIL;TYPE=INTERNET:%s\r\n", e); }
    if (c->c[C_ORG][0]) { escapa(c->c[C_ORG], e, sizeof e); k += snprintf(o + k, n - k, "ORG:%s\r\n", e); }
    if (c->c[C_NOTA][0]) { escapa(c->c[C_NOTA], e, sizeof e); k += snprintf(o + k, n - k, "NOTE:%s\r\n", e); }
    if (c->extra && k < n) k += snprintf(o + k, n - k, "%s", c->extra);
    if (k < n) snprintf(o + k, n - k, "END:VCARD\r\n");
}
static void nome_livre(const char *base, const char *meu, char *o, size_t n) {
    for (int k = 1; k < 1000; k++) {
        if (k == 1) snprintf(o, n, "%s/%s.vcf", DIRC, base); else snprintf(o, n, "%s/%s (%d).vcf", DIRC, base, k);
        if ((meu && !strcmp(o, meu)) || !tu_existe(o)) return;
    }
}
static int grava_contato(Contato *c) {
    char base[96], arq[400]; tu_nome_arquivo(c->c[C_NOME], base, sizeof base, _("Contato"));
    char meu_base[400] = ""; if (c->arq[0]) { const char *b = strrchr(c->arq, '/'); snprintf(meu_base, sizeof meu_base, "%s", b ? b + 1 : c->arq); }
    char want[200]; snprintf(want, sizeof want, "%s.vcf", base);
    if (c->arq[0] && !strncmp(meu_base, base, strlen(base))) snprintf(arq, sizeof arq, "%s", c->arq);
    else nome_livre(base, c->arq[0] ? c->arq : NULL, arq, sizeof arq);
    size_t n = 8192 + (c->extra ? strlen(c->extra) : 0); char *b = malloc(n); compoe(c, b, n);
    tu_mkdir_p(DIRC);
    int r = tu_grava(arq, b, strlen(b)); free(b);
    if (r) { snprintf(aviso, sizeof aviso, _("Não consegui salvar: %s"), strerror(errno)); return 0; }
    if (c->arq[0] && strcmp(c->arq, arq)) unlink(c->arq);
    snprintf(c->arq, sizeof c->arq, "%s", arq);
    return 1;
}
/* .vcf com vários contatos: um arquivo por contato; o original vai para .importados/ */
static void separa(const char *arq, const char *texto) {
    char *u = desdobra(texto); const char *p = u; int n = 0;
    while ((p = strcasestr(p, "BEGIN:VCARD"))) {
        p = strchr(p, '\n'); if (!p) break; p++;
        Contato c; memset(&c, 0, sizeof c); p = le_cartao(p, &c);
        if (c.c[C_NOME][0] || c.c[C_CEL][0] || c.c[C_EMAIL][0]) { if (!c.c[C_NOME][0]) snprintf(c.c[C_NOME], sizeof c.c[C_NOME], "%s", c.c[C_CEL][0] ? c.c[C_CEL] : c.c[C_EMAIL]); grava_contato(&c); n++; }
        free(c.extra);
    }
    free(u);
    char dest[600], pasta[450]; snprintf(pasta, sizeof pasta, "%s/.importados", DIRC); tu_mkdir_p(pasta);
    const char *b = strrchr(arq, '/'); snprintf(dest, sizeof dest, "%s/%s", pasta, b ? b + 1 : arq);
    rename(arq, dest);
    snprintf(aviso, sizeof aviso, _n("%d contato importado.", "%d contatos importados.", n), n);
}
static int cmp_ct(const void *a, const void *b) { return strcmp(((const Contato *)a)->chave, ((const Contato *)b)->chave); }
static void filtra(void) {
    free(vis); vis = malloc(sizeof *vis * (nct + 1)); nvis = 0;
    char dig[64] = ""; int nd = 0; for (const char *s = busca; *s && nd < 60; s++) if (*s >= '0' && *s <= '9') dig[nd++] = *s;
    dig[nd] = 0; int so_num = nd >= 3; for (const char *s = busca; *s; s++) if (!strchr("0123456789 ()-+.", *s)) so_num = 0;
    for (int i = 0; i < nct; i++) {
        Contato *c = &ct[i]; int ok = !busca[0];
        if (!ok) for (int k = 0; k < NC && !ok; k++) if (k != C_NOTA && tu_contem(c->c[k], busca)) ok = 1;
        if (!ok && so_num) for (int k = C_CEL; k <= C_TEL && !ok; k++) {   /* telefone: só os dígitos */
            char t[64]; int m = 0; for (const char *s = c->c[k]; *s && m < 60; s++) if (*s >= '0' && *s <= '9') t[m++] = *s;
            t[m] = 0; ok = strstr(t, dig) != NULL;
        }
        if (ok) vis[nvis++] = i;
    }
}
static void libera(void) { for (int i = 0; i < nct; i++) free(ct[i].extra); nct = 0; }
static void carrega(void) {
    libera(); tu_mkdir_p(DIRC);
    DIR *dd = opendir(DIRC); struct dirent *e;
    while (dd && (e = readdir(dd))) {
        size_t l = strlen(e->d_name);
        if (e->d_name[0] == '.' || l < 5 || strcasecmp(e->d_name + l - 4, ".vcf")) continue;
        char arq[600]; snprintf(arq, sizeof arq, "%s/%s", DIRC, e->d_name);
        char *b = tu_le(arq, NULL); if (!b) continue;
        if (conta_cartoes(b) > 1) { separa(arq, b); free(b); closedir(dd); carrega(); return; }
        char *u = desdobra(b); free(b);
        const char *p = strcasestr(u, "BEGIN:VCARD");
        if (p && (p = strchr(p, '\n'))) {
            if (nct == cap) { cap = cap ? cap * 2 : 64; ct = realloc(ct, sizeof *ct * cap); }
            Contato *c = &ct[nct]; memset(c, 0, sizeof *c); le_cartao(p + 1, c);
            snprintf(c->arq, sizeof c->arq, "%s", arq);
            if (!c->c[C_NOME][0]) snprintf(c->c[C_NOME], sizeof c->c[C_NOME], "%.*s", (int)(l - 4), e->d_name);
            tu_dobra(c->c[C_NOME], c->chave, sizeof c->chave);
            nct++;
        }
        free(u);
    }
    if (dd) closedir(dd);
    qsort(ct, nct, sizeof *ct, cmp_ct);
    filtra();
}

/* ---------------------------------------------------------------- desenho */
static void avatar(const char *nome, double cx, double cy, double r) {
    est_cor(cr, est_cor_de(nome), 1); cairo_arc(cr, cx, cy, r, 0, 2 * M_PI); cairo_fill(cr);
    char ini[8] = "?"; const char *s = nome; while (*s == ' ') s++;
    if (*s) { int j = tu_prox(s, 0, (int)strlen(s)); snprintf(ini, sizeof ini, "%.*s", j, s); if (j == 1) ini[0] = (char)toupper((unsigned char)ini[0]); }
    if (!strncmp(ini, "\xc3", 1) && (unsigned char)ini[1] >= 0xa0) ini[1] -= 0x20;   /* á → Á */
    est_cor(cr, "#ffffff", 1); est_texto(cr, ini, cx, cy + r * 0.38, r * 1.05, 1, 1, 0);
}
static double zc0 = -1e9, zc1 = 1e9;
static void zona_l(double x, double y, double w, double h, int id) { double a = y > zc0 ? y : zc0, b = y + h < zc1 ? y + h : zc1; if (b - a >= 16) zona(x, a, w, b - a, id); }
static void barra_topo(double *y0) { est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, 68); cairo_fill(cr); *y0 = 76; }
static void desenha_lista(void) {
    double m = 10, bh = 52, y = 8, y0; barra_topo(&y0);
    double bw = 60, fx = m, fw = W - 2 * m - bw - 8;
    est_campo(cr, fx, y, fw, bh, 0, NULL);   /* C98: branco afundado na Clássica */
    if (foco_busca) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2.5); est_ret(cr, fx + 1.5, y + 1.5, fw - 3, bh - 3, 13); cairo_stroke(cr); }
    cairo_save(cr); cairo_translate(cr, fx + 24, y + bh / 2); est_cor(cr, T.texto2, 1); cairo_set_line_width(cr, 2.2);
    cairo_arc(cr, -2, -2, 7, 0, 2 * M_PI); cairo_stroke(cr); cairo_move_to(cr, 3, 3); cairo_line_to(cr, 8, 8); cairo_stroke(cr); cairo_restore(cr);
    double tx0 = fx + 44, tw = fw - 44 - (busca[0] ? 48 : 14);
    if (!busca[0] && !foco_busca) { est_cor(cr, T.texto2, 0.8); est_rotulo(cr, _("Buscar por nome ou telefone"), tx0, y + bh / 2 + 6, tw, 16, 0, 0); }
    else {
        if (foco_busca) est_mt_campo(cr, busca, NULL, tx0, y + bh / 2 + 6, 16, tw, y + 10, bh - 20);
        est_cor(cr, T.texto, 1); EST_TEXTO_RESPONSIVO = 0; double lw = est_texto(cr, busca, tx0, y + bh / 2 + 6, 16, 0, 0, tw); EST_TEXTO_RESPONSIVO = 1;   /* campo em edição: encolhe, sem "…" */
        if (foco_busca && !est_mt.tudo) { est_cor(cr, T.destaque, 1); cairo_rectangle(cr, tx0 + lw + 2, y + 12, 2, bh - 24); cairo_fill(cr); }
    }
    zona(fx, y, fw - (busca[0] ? 48 : 0), bh, Z_BUSCA);
    if (busca[0]) {
        double cx = fx + fw - 26, cy = y + bh / 2; est_cor(cr, T.texto2, 1); cairo_set_line_width(cr, 2.4);
        cairo_move_to(cr, cx - 7, cy - 7); cairo_line_to(cr, cx + 7, cy + 7); cairo_move_to(cr, cx + 7, cy - 7); cairo_line_to(cr, cx - 7, cy + 7); cairo_stroke(cr);
        zona(fx + fw - 48, y, 48, bh, Z_LIMPA_BUSCA);
    }
    double x2 = fx + fw + 8;
    est_ret(cr, x2, y, bw, bh, 14); est_cor(cr, T.destaque, 1); cairo_fill(cr);
    est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3.2); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, x2 + bw / 2 - 11, y + bh / 2); cairo_line_to(cr, x2 + bw / 2 + 11, y + bh / 2);
    cairo_move_to(cr, x2 + bw / 2, y + bh / 2 - 11); cairo_line_to(cr, x2 + bw / 2, y + bh / 2 + 11); cairo_stroke(cr);
    zona(x2, y, bw, bh, Z_NOVO);
    double pe = aviso[0] ? 50 : 0, area = H - y0 - pe, ih = 68;
    double maxrol = nvis * ih - area + 8; if (maxrol < 0) maxrol = 0;
    if (rol > maxrol) rol = maxrol;
    if (rol < 0) rol = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y0, W, area); cairo_clip(cr);
    zona(0, y0, W, area, Z_LISTA); zc0 = y0; zc1 = y0 + area;
    if (!nvis) { est_cor(cr, T.texto2, 1); est_rotulo(cr, busca[0] ? _("Nenhum contato com esse texto.") : _("Nenhum contato ainda. Toque em + para criar."), W / 2.0, y0 + 60, W - 40, 16, 0, 1); }
    for (int k = 0; k < nvis; k++) {
        double iy = y0 + k * ih - rol; if (iy + ih < y0 || iy > y0 + area) continue;
        Contato *c = &ct[vis[k]];
        est_cartao(cr, m, iy, W - 2 * m, ih - 8, 0);
        avatar(c->c[C_NOME], m + 32, iy + (ih - 8) / 2, 20);
        const char *sub = c->c[C_CEL][0] ? c->c[C_CEL] : c->c[C_TEL][0] ? c->c[C_TEL] : c->c[C_EMAIL][0] ? c->c[C_EMAIL] : c->c[C_ORG];
        est_cor(cr, T.texto, 1); est_rotulo(cr, c->c[C_NOME], m + 64, iy + (sub[0] ? 26 : 36), W - 2 * m - 80, 16.5, 1, 0);
        if (sub[0]) { est_cor(cr, T.texto2, 1); est_rotulo(cr, sub, m + 64, iy + 48, W - 2 * m - 80, 13.5, 0, 0); }
        zona_l(m, iy, W - 2 * m, ih - 8, Z_ITEM + k);
    }
    cairo_restore(cr);
    if (aviso[0]) { est_cartao(cr, m, H - pe + 4, W - 2 * m, pe - 12, 0); est_cor(cr, T.texto, 1); est_rotulo(cr, aviso, m + 16, H - pe / 2 + 4, W - 2 * m - 32, 14, 0, 0); }
    est_mt_desenha(cr, W, H);
}
static void desenha_ficha(void) {
    Contato *c = &ct[atual]; double m = 10, bh = 52, y = 8, y0; barra_topo(&y0);
    double vw = W < 600 ? 112 : 140;
    est_pilula(cr, m, y, vw, bh, _("‹ Contatos"), "#ffffff", 1, 15); zona(m, y, vw, bh, Z_VOLTAR);
    double aw = W < 600 ? 100 : 120;
    est_pilula(cr, W - m - aw, y, aw, bh, _("Apagar"), T.perigo, 0, 15); zona(W - m - aw, y, aw, bh, Z_APAGAR);
    est_pilula(cr, W - m - 2 * aw - 8, y, aw, bh, _("Editar"), T.destaque, 0, 15); zona(W - m - 2 * aw - 8, y, aw, bh, Z_EDITAR);
    double yy = y0 + 10 - rol;
    avatar(c->c[C_NOME], m + 40, yy + 34, 32);
    est_cor(cr, T.texto, 1); est_rotulo(cr, c->c[C_NOME], m + 86, yy + 32, W - m - 100, 21, 1, 0);
    if (c->c[C_ORG][0]) { est_cor(cr, T.texto2, 1); est_rotulo(cr, c->c[C_ORG], m + 86, yy + 56, W - m - 100, 14, 0, 0); }
    yy += 84;
    struct { int campo, z, zc; } L[] = {{C_CEL, Z_COPIA_CEL, Z_COPIA_CEL}, {C_TEL, Z_COPIA_TEL, Z_COPIA_TEL}, {C_EMAIL, Z_EMAIL, Z_COPIA_EMAIL}};
    for (int i = 0; i < 3; i++) {
        const char *v = c->c[L[i].campo]; if (!v[0]) continue;
        est_cartao(cr, m, yy, W - 2 * m, 62, 0);
        est_cor(cr, T.texto2, 1); est_texto(cr, _(ROT[L[i].campo]), m + 16, yy + 22, 12.5, 1, 0, 0);
        est_cor(cr, L[i].campo == C_EMAIL ? T.destaque : T.texto, 1); est_rotulo(cr, v, m + 16, yy + 46, W - 2 * m - 150, 17, 0, 0);
        est_pilula(cr, W - m - 120, yy + 9, 108, 44, _("Copiar"), T.destaque, 1, 14); zona(W - m - 124, yy + 3, 116, 56, L[i].zc);
        if (L[i].campo == C_EMAIL) zona(m, yy, W - 2 * m - 130, 62, Z_EMAIL);
        yy += 70;
    }
    if (c->c[C_NOTA][0]) {
        est_cartao(cr, m, yy, W - 2 * m, 62, 0);
        est_cor(cr, T.texto2, 1); est_texto(cr, _(ROT[C_NOTA]), m + 16, yy + 22, 12.5, 1, 0, 0);
        est_cor(cr, T.texto, 1); est_rotulo(cr, c->c[C_NOTA], m + 16, yy + 46, W - 2 * m - 32, 15, 0, 0);
        yy += 70;
    }
    if (aviso[0]) { est_cartao(cr, m, H - 50, W - 2 * m, 40, 0); est_cor(cr, T.texto, 1); est_rotulo(cr, aviso, m + 16, H - 24, W - 2 * m - 32, 14, 0, 0); }
    if (dlg_apagar) {
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.5); cairo_fill(cr);
        zonas_limpa();
        double cw = W - 40 < 480 ? W - 40 : 480, chh = 180, cx = (W - cw) / 2, cy = (H - chh) / 2;
        est_cartao(cr, cx, cy, cw, chh, 0);
        char q[300]; snprintf(q, sizeof q, _("Apagar %s?"), c->c[C_NOME]);
        est_cor(cr, T.texto, 1); est_rotulo(cr, q, cx + 20, cy + 44, cw - 40, 18, 1, 0);
        double bw = (cw - 3 * 16) / 2, yb = cy + chh - 76;
        est_botao(cr, cx + 16, yb, bw, 58, _("Apagar"), T.perigo, 16); zona(cx + 16, yb, bw, 58, Z_D_SIM);
        est_botao(cr, cx + 32 + bw, yb, bw, 58, _("Cancelar"), T.texto2, 16); zona(cx + 32 + bw, yb, bw, 58, Z_D_NAO);
    }
}
static double campo_y[NC];
static void desenha_edita(void) {
    double m = 10, bh = 52, y = 8, y0; barra_topo(&y0);
    double vw = W < 600 ? 120 : 140;
    est_pilula(cr, m, y, vw, bh, _("Cancelar"), "#ffffff", 1, 15); zona(m, y, vw, bh, Z_VOLTAR);
    double sw = W < 600 ? 104 : 130, kw = 60;
    est_pilula(cr, W - m - sw, y, sw, bh, _("Salvar"), T.ok, 0, 15); zona(W - m - sw, y, sw, bh, Z_SALVAR);
    double kx = W - m - sw - 8 - kw;
    est_ret(cr, kx, y, kw, bh, 14); est_cor(cr, teclado_vis ? T.destaque : T.lateral, 1); cairo_fill(cr);
    est_glifo(cr, "teclado", kx + kw / 2, y + bh / 2, 28, teclado_vis ? "#ffffff" : T.texto2, 1); zona(kx, y, kw, bh, Z_TECLADO);
    est_cor(cr, T.barra_txt, 1); est_rotulo(cr, ed_novo ? _("Novo contato") : _("Editar"), m + vw + 14, y + bh / 2 + 7, kx - m - vw - 24, 17, 1, 0);
    double ch = 74, area = H - y0;
    /* campo em foco sempre à vista: rola até ele (com o teclado aberto a janela encolhe) */
    double tot = NC * ch + 8, maxrol = tot - area; if (maxrol < 0) maxrol = 0;
    if (foco >= 0 && seguir) { double fy = foco * ch; seguir = 0; if (fy < rol_form) rol_form = fy; if (fy + ch > rol_form + area) rol_form = fy + ch - area; }
    if (rol_form > maxrol) rol_form = maxrol;
    if (rol_form < 0) rol_form = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y0, W, area); cairo_clip(cr);
    zona(0, y0, W, area, Z_FORM); zc0 = y0; zc1 = y0 + area;
    for (int k = 0; k < NC; k++) {
        double cy = y0 + k * ch - rol_form; campo_y[k] = cy;
        est_cor(cr, T.texto2, 1); est_texto(cr, _(ROT[k]), m + 6, cy + 16, 12.5, 1, 0, 0);
        double fy = cy + 22, fh = 46;
        est_campo(cr, m, fy, W - 2 * m, fh, 0, NULL);   /* C98: branco afundado na Clássica */
        if (foco == k) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2.5); est_ret(cr, m + 1.5, fy + 1.5, W - 2 * m - 3, fh - 3, 13); cairo_stroke(cr); }
        double tx = m + 14, tw = W - 2 * m - 28;
        if (foco == k) est_mt_campo(cr, ed.c[k], NULL, tx, fy + fh / 2 + 6, 16, tw, fy + 8, fh - 16);
        est_cor(cr, T.texto, 1); EST_TEXTO_RESPONSIVO = 0; double lw = est_texto(cr, ed.c[k], tx, fy + fh / 2 + 6, 16, 0, 0, tw); EST_TEXTO_RESPONSIVO = 1;   /* campo em edição: encolhe, sem "…" */
        if (foco == k && !est_mt.tudo) { est_cor(cr, T.destaque, 1); cairo_rectangle(cr, tx + lw + 2, fy + 10, 2, fh - 20); cairo_fill(cr); }
        zona_l(m, cy, W - 2 * m, ch - 4, Z_CAMPO + k);
    }
    cairo_restore(cr);
    if (aviso[0]) { est_cor(cr, T.perigo, 1); est_rotulo(cr, aviso, m + 10, H - 10, W - 40, 13, 1, 0); }
    est_mt_desenha(cr, W, H);
}
static void publica(void) {
    if (!tu_estado_abre("CONTATOS_ESTADO")) return;
    FILE *f = tu_est_f;
    int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch);
    static const char *TN[] = {"lista", "ficha", "edita"};
    fprintf(f, "origem=%d %d\nW=%d\nH=%d\ntela=%s\ncontatos=%d\nvisiveis=%d\nbusca=%s\nfoco_busca=%d\nfoco=%d\nteclado=%d\ndialogo=%d\naviso=%s\nrol=%.0f\n",
            ox, oy, W, H, TN[tela], nct, nvis, busca, foco_busca, foco, teclado_vis, dlg_apagar, aviso, rol);
    if (tela == T_EDITA) { for (int k = 0; k < NC; k++) fprintf(f, "campo%d=%s\n", k, ed.c[k]); if (foco >= 0) fprintf(f, "foco_y=%.0f\n", campo_y[foco] + 45); }
    if (tela == T_FICHA && atual >= 0) fprintf(f, "arquivo=%s\nnome=%s\n", ct[atual].arq, ct[atual].c[C_NOME]);
    if (tela == T_LISTA) for (int k = 0; k < nvis; k++) fprintf(f, "item %d %s\n", Z_ITEM + k, ct[vis[k]].c[C_NOME]);
    tu_estado_fecha();
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere() && d) est_janela_app(d, win, _("Contatos"), "contatos");
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    if (tela == T_LISTA) desenha_lista(); else if (tela == T_FICHA && atual >= 0) desenha_ficha(); else desenha_edita();
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    publica();
}

/* ---------------------------------------------------------------- ações */
static int acha(const char *arq) { for (int i = 0; i < nct; i++) if (!strcmp(ct[i].arq, arq)) return i; return -1; }
static void abre_email(const char *addr) {
    char c[600]; const char *t = getenv("CONTATOS_EMAIL");
    if (t && *t) { snprintf(c, sizeof c, t, addr); est_executa(c); return; }
    if (!access("/usr/bin/sylpheed", X_OK)) { snprintf(c, sizeof c, "sylpheed --compose 'mailto:%s'", addr); est_executa(c); return; }
    if (!access("/usr/bin/mutt", X_OK)) { snprintf(c, sizeof c, "xterm -e mutt '%s'", addr); est_executa(c); return; }
    est_copia_dp(d, addr); snprintf(aviso, sizeof aviso, "%s", _("Sem app de e-mail: endereço copiado."));
}
static void foca_campo(int k) { foco = k; seguir = 1; est_mt.tudo = 0; est_mt.aberto = 0; teclado(k >= 0); }
static void sai_edicao(int salvar) {
    if (salvar) {
        int tem = 0; for (int k = 0; k < NC; k++) if (ed.c[k][0]) tem = 1;
        if (!tem) { snprintf(aviso, sizeof aviso, "%s", _("Preencha pelo menos o nome.")); return; }
        if (!ed.c[C_NOME][0]) snprintf(ed.c[C_NOME], sizeof ed.c[C_NOME], "%s", ed.c[C_CEL][0] ? ed.c[C_CEL] : ed.c[C_TEL][0] ? ed.c[C_TEL] : ed.c[C_EMAIL][0] ? ed.c[C_EMAIL] : ed.c[C_ORG]);
        if (!grava_contato(&ed)) return;
        char arq[300]; snprintf(arq, sizeof arq, "%s", ed.arq);
        free(ed.extra); ed.extra = NULL;
        foca_campo(-1); carrega(); atual = acha(arq); tela = atual >= 0 ? T_FICHA : T_LISTA; aviso[0] = 0; rol = 0;
        return;
    }
    free(ed.extra); ed.extra = NULL; foca_campo(-1); aviso[0] = 0;
    tela = !ed_novo && atual >= 0 ? T_FICHA : T_LISTA;
}
static void edita(int novo) {
    memset(&ed, 0, sizeof ed); ed_novo = novo;
    if (!novo && atual >= 0) { ed = ct[atual]; ed.extra = ct[atual].extra ? strdup(ct[atual].extra) : NULL; }
    tela = T_EDITA; rol_form = 0; aviso[0] = 0; foca_campo(novo ? C_NOME : -1);
}
static void toque(int z, int x, int y) {
    (void)x; (void)y;
    if (est_mt.aberto) {
        if (tela == T_LISTA) { est_mt_toque(z, d, win, busca, sizeof busca); filtra(); }
        else if (tela == T_EDITA && foco >= 0) est_mt_toque(z, d, win, ed.c[foco], sizeof ed.c[foco]);
        return;
    }
    if (dlg_apagar) {
        if (z == Z_D_SIM && atual >= 0) {
            char pasta[450], dest[700]; snprintf(pasta, sizeof pasta, "%s/.apagados", DIRC); tu_mkdir_p(pasta);
            const char *b = strrchr(ct[atual].arq, '/'); snprintf(dest, sizeof dest, "%s/%s", pasta, b ? b + 1 : ct[atual].arq);
            rename(ct[atual].arq, dest); snprintf(aviso, sizeof aviso, _("%s apagado."), ct[atual].c[C_NOME]);
            tela = T_LISTA; atual = -1; carrega();
        }
        dlg_apagar = 0; return;
    }
    if (tela == T_LISTA) {
        if (z != Z_BUSCA) aviso[0] = 0;
        if (z >= Z_ITEM && z < Z_ITEM + nvis) { foco_busca = 0; teclado(0); atual = vis[z - Z_ITEM]; tela = T_FICHA; rol = 0; return; }
        switch (z) {
        case Z_BUSCA: if (!foco_busca) { foco_busca = 1; teclado(1); } break;
        case Z_LIMPA_BUSCA: busca[0] = 0; est_mt.tudo = 0; filtra(); break;
        case Z_NOVO: foco_busca = 0; edita(1); break;
        default: if (foco_busca) { foco_busca = 0; est_mt.tudo = 0; teclado(0); }
        }
        return;
    }
    if (tela == T_FICHA) {
        Contato *c = &ct[atual]; aviso[0] = 0;
        switch (z) {
        case Z_VOLTAR: tela = T_LISTA; atual = -1; carrega(); break;
        case Z_EDITAR: edita(0); break;
        case Z_APAGAR: dlg_apagar = 1; break;
        case Z_COPIA_CEL: est_copia_dp(d, c->c[C_CEL]); snprintf(aviso, sizeof aviso, "%s", _("Número copiado.")); break;
        case Z_COPIA_TEL: est_copia_dp(d, c->c[C_TEL]); snprintf(aviso, sizeof aviso, "%s", _("Número copiado.")); break;
        case Z_COPIA_EMAIL: est_copia_dp(d, c->c[C_EMAIL]); snprintf(aviso, sizeof aviso, "%s", _("E-mail copiado.")); break;
        case Z_EMAIL: abre_email(c->c[C_EMAIL]); break;
        }
        return;
    }
    switch (z) {   /* edição */
    case Z_VOLTAR: sai_edicao(0); break;
    case Z_SALVAR: sai_edicao(1); break;
    case Z_TECLADO: if (teclado_vis) teclado(0); else { if (foco < 0) foco = C_NOME; teclado(1); } break;
    default:
        if (z >= Z_CAMPO && z < Z_CAMPO + NC) foca_campo(z - Z_CAMPO);
    }
}
static void tecla_campo(XKeyEvent *k, char *campo, size_t n, int busca_campo) {
    char b[16]; KeySym ks; XLookupString(k, b, sizeof b, &ks, NULL);
    size_t l = strlen(campo);
    if (est_tecla_colar(k)) est_mt_cola(d, win, campo, n);
    else if (ks == XK_BackSpace) { if (!est_mt_substitui(campo)) { l = tu_ant(campo, (int)l); campo[l] = 0; } }
    else if (ks == XK_Escape) { if (busca_campo) { foco_busca = 0; teclado(0); } else sai_edicao(0); }
    else if (ks == XK_Return || ks == XK_KP_Enter || ks == XK_Tab) {
        if (busca_campo) { foco_busca = 0; teclado(0); }
        else if (foco + 1 < NC) foca_campo(foco + 1); else foca_campo(-1);
    } else if (!(k->state & ControlMask)) {
        char u[8]; int nu = tu_utf8_de_keysym(ks, u);
        if (nu > 0) { if (est_mt_substitui(campo)) l = strlen(campo); if (l + nu < n - 1) { memcpy(campo + l, u, nu); campo[l + nu] = 0; } }
    }
    if (busca_campo) { rol = 0; filtra(); }
}

/* ---------------------------------------------------------------- principal */
static void ao_sinal(int s) { (void)s; sair = 1; }
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (docs/36 §18): est_texto/est_botao/est_pilula com limite → curta, piso 0,85×, "…" */
    const char *e = getenv("CONTATOS_DIR");
    snprintf(DIRC, sizeof DIRC, "%s", e && *e ? e : "/root/Contatos");
    const char *png = getenv("CONTATOS_PNG");
    if (png) {
        tema_carrega(); idioma_inicia("contatos");
        if (getenv("CONTATOS_W")) W = atoi(getenv("CONTATOS_W"));
        if (getenv("CONTATOS_H")) H = atoi(getenv("CONTATOS_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        carrega(); int t = getenv("CONTATOS_TELA") ? atoi(getenv("CONTATOS_TELA")) : 0;
        if (t == 1 && nct) { atual = 0; tela = T_FICHA; } else if (t == 2) { if (nct) atual = 0; edita(nct == 0); foco = 1; }
        desenha(); cairo_surface_write_to_png(sup, png); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "contatos: sem DISPLAY\n"); return 1; }
    tema_carrega();
    if (est_ja_aberto(d, "contatos")) return 0;
    idioma_inicia("contatos");
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    signal(SIGCHLD, SIG_IGN);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Contatos"), "contatos");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega();
    if (argc > 1 && !strcmp(argv[1], "--novo")) edita(1);
    int alvo = -1, py0 = 0, arrastou = 0; double r0 = 0; XEvent ev; EstGesto gst = {0};
    while (!sair) {
        while (!XPending(d) && !sair) { fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); select(ConnectionNumber(d) + 1, &fs, NULL, NULL, NULL); }
        if (sair) break;
        XNextEvent(d, &ev);
        if (est_pediu_fechar(&ev)) break;
        if (ev.type == Expose && ev.xexpose.count == 0) desenha();
        else if (ev.type == ConfigureNotify && (ev.xconfigure.width != W || ev.xconfigure.height != H)) {
            W = ev.xconfigure.width; H = ev.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); seguir = 1; desenha();
        } else if (ev.type == KeyPress) {
            if (tela == T_EDITA) { if (foco < 0) foca_campo(C_NOME); seguir = 1; tecla_campo(&ev.xkey, ed.c[foco], sizeof ed.c[foco], 0); }
            else if (tela == T_LISTA && foco_busca) tecla_campo(&ev.xkey, busca, sizeof busca, 1);
            else {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                if (ks == XK_Escape) { if (dlg_apagar) dlg_apagar = 0; else if (tela == T_FICHA) { tela = T_LISTA; atual = -1; } else break; }
                else if (tela == T_LISTA) { char b[8]; KeySym k2; char u[8]; XLookupString(&ev.xkey, b, sizeof b, &k2, NULL);
                    if (tu_utf8_de_keysym(k2, u) > 0) { foco_busca = 1; teclado(1); tecla_campo(&ev.xkey, busca, sizeof busca, 1); } }
            }
            desenha();
        } else if (ev.type == ButtonPress && ev.xbutton.button == 3) {   /* segurar: seleção no campo */
            int z = zona_em(ev.xbutton.x, ev.xbutton.y);
            if (tela == T_LISTA && z == Z_BUSCA && !est_mt.aberto) { if (!foco_busca) { foco_busca = 1; teclado(1); desenha(); } est_mt_abre(ev.xbutton.x, ev.xbutton.y, 0); alvo = -2; desenha(); }
            else if (tela == T_EDITA && z >= Z_CAMPO && z < Z_CAMPO + NC && !est_mt.aberto) { if (foco != z - Z_CAMPO) { foca_campo(z - Z_CAMPO); desenha(); } est_mt_abre(ev.xbutton.x, ev.xbutton.y, 0); alvo = -2; desenha(); }
        } else if (ev.type == ButtonPress && (ev.xbutton.button == 4 || ev.xbutton.button == 5)) {
            double dv = ev.xbutton.button == 4 ? -60 : 60; if (tela == T_EDITA) rol_form += dv; else rol += dv; desenha();
        } else if (ev.type == ButtonPress && ev.xbutton.button == 1) {
            if (est_mt_aperta(ev.xbutton.x, ev.xbutton.y)) { alvo = -2; continue; }
            alvo = zona_em(ev.xbutton.x, ev.xbutton.y); py0 = ev.xbutton.y; arrastou = 0; r0 = tela == T_EDITA ? rol_form : rol;
            est_gesto_aperta(&gst, &ev.xbutton);   /* 23/12 (NO6): toque × rolagem */
            if (alvo != Z_LISTA && alvo != Z_FORM && !(alvo >= Z_ITEM) && !(alvo >= Z_CAMPO && alvo < Z_CAMPO + NC)) { est_realca(cr, sup, ev.xbutton.x, ev.xbutton.y); XFlush(d); }
        } else if (ev.type == MotionNotify && alvo >= 0) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &ev)) ;
            est_gesto_move(&gst, ev.xmotion.x, ev.xmotion.y);
            int dy = ev.xmotion.y - py0;
            int rolavel = alvo == Z_LISTA || alvo == Z_FORM || alvo >= Z_ITEM || (alvo >= Z_CAMPO && alvo < Z_CAMPO + NC) || tela == T_FICHA;
            if (rolavel && !dlg_apagar && (arrastou || abs(dy) > 14)) {
                arrastou = 1;
                if (tela == T_EDITA) { rol_form = r0 - dy; desenha(); }
                else { rol = r0 - dy; desenha(); }
            }
        } else if (ev.type == ButtonRelease && ev.xbutton.button == 1) {
            if (alvo == -2) { alvo = -1; desenha(); continue; }
            int z = zona_em(ev.xbutton.x, ev.xbutton.y);
            int gclique = est_gesto_clique(&gst, &ev.xbutton);   /* 23/12 (NO6): contato da lista só com toque curto e parado */
            if (!arrastou && alvo != -1 && (est_mt.aberto || (alvo >= Z_ITEM ? gclique : z == alvo))) toque(est_mt.aberto ? z : alvo, ev.xbutton.x, ev.xbutton.y);
            alvo = -1; arrastou = 0; desenha();
        }
    }
    if (teclado_vis) est_executa("teclado esconder");
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
