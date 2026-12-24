/*
 * configuracoes 1.0: todas as configurações da Estação A13 num lugar só (tela cheia, toque).
 * Seções: Tela, Som, Wi-Fi, Toque e teclado, Data e hora, Sistema.
 * Grava em /mnt/sd/estacao.conf (estacao.h) e nos arquivos que o sistema já usa
 * (/mnt/sd/brilho, standby-tela). Avisa o lançador (SIGHUP) quando muda tema/fundo.
 * 2.0 (08/12): visual da Loja 3.0 — coluna lateral com ícones, cabeçalho da seção, linhas agrupadas em cartões
 * (chaves, −/+ em pílula, botões em pílula) e rolagem vertical; Atualizações sem processos a cada 2 s (cache).
 * 2.1 (15/12): textos traduzíveis (idioma.h, catálogo em ../idiomas/; docs/19-idiomas.md) e a linha
 * "Idioma / Language" em Tela → Aparência (grava idioma= e roda aplicar-idioma; a tela troca ao vivo).
 * 2.2 (23/12, pedido do Alan "Energia e bateria num lugar só"): seção nova com o estado da bateria no topo (%, carregando,
 * estimativa pela curva /root/.estacao/bateria.csv ou pela corrente, curva das últimas 24 h) e os ajustes que estavam
 * espalhados: aviso de bateria baixa, brilho, apagar a tela, manter acesa, modo economia (CPU), economia do Wi-Fi,
 * Reiniciar/Desligar. Tela, Wi-Fi e Sistema ficam com uma linha "… → Energia e bateria" (nenhum ajuste duplicado);
 * a cortina (segurar Economia/Café) abre "configuracoes energia". Estado para o teste com CONF_ESTADO.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <time.h>
#include <ctype.h>
#include <dirent.h>
#ifndef SEM_IMLIB
#include <Imlib2.h>
#endif
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"

#define TOPO 0   /* sem cabeçalho próprio: título e ✕ na barra do Matchbox */
#define ESQ (W < 600 ? EST_M.lateral_ret : EST_M.lateral)   /* C98 23/12: medidas do tema (padrão 66/200). Retrato (480 px, A3 19/12): coluna lateral só com ícones */
#define CAT_H (W < 600 ? 62 : ((H - 12) / NSEC < EST_M.item_lat ? (H - 12) / NSEC : EST_M.item_lat))   /* 23/12: 10 seções; paisagem (418 px) → 40 px cada, zona contínua */   /* retrato (19/12): mais espaço entre os ícones (toque impreciso). 9 seções (com Atualizações, 29/11): 9 × 44 + 8 = 404 px ≤ ~414 da janela; 44 = alvo mínimo de toque */
/* N_: chaves em português (também servem de argumento: "configuracoes Sistema"); traduzidas no desenho com _() */
static const char *SECOES[] = {N_("Tela"), N_("Energia e bateria"), N_("Som"), N_("Wi-Fi"), N_("Toque e teclado"), N_("Data e hora"), N_("Apps padrão"), N_("Jogos"), N_("Sistema"), N_("Atualizações"), N_("USB")};
static const char *SEC_ICO[] = {"sol", "energia", "som", "wifi", "mao", "relogio", "grade", "controle", "chip", "setas", "pendrive"};
static const char *SEC_COR[] = {"#e0a32e", "#3fa34d", "#d94f8a", "#2d6cdf", "#16a394", "#8b5cf6", "#e07a2e", "#4f9a2f", "#5b7894", "#2e9e5b", "#0f8b8d"};
static const char *SEC_DESC[] = {N_("Tema, texto, idioma, papel de parede e orientação"), N_("Bateria, brilho, tela apagada, economia e desligar"),
                                 N_("Volume e teste do alto-falante"), N_("Redes sem fio e conexão"),
                                 N_("Calibração, teclado virtual e toque longo"), N_("Relógio, fuso horário e sincronização"),
                                 N_("Navegador e \"Sempre abrir com\""), N_("Controle virtual na tela, por jogo"),
                                 N_("Informações e preferências"), N_("Sistema pela rede, com volta segura"), N_("Carregar, arquivos, rede ou teclado pelo cabo")};
#define NSEC 11   /* 24/12: + USB (A14, modos de conexão) */
enum { S_TELA, S_ENERGIA, S_SOM, S_WIFI, S_TOQUE, S_HORA, S_PADRAO, S_JOGOS, S_SISTEMA, S_ATU, S_USB };
static int rol, rol_max;   /* rolagem do conteúdo (arrastar o dedo) */
static int sec;
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char aviso[160]; static int confirma;   /* confirma: 1 = reiniciar, 2 = desligar (2º toque executa) */

static int le_int(const char *p, int padrao) { FILE *f = fopen(p, "r"); int v = padrao; if (f) { if (fscanf(f, "%d", &v) != 1) v = padrao; fclose(f); } return v; }
static void le_linha(const char *cmd, char *out, size_t n) {
    out[0] = 0; FILE *p = popen(cmd, "r"); if (!p) return;
    if (!fgets(out, n, p)) out[0] = 0; pclose(p); out[strcspn(out, "\n")] = 0;
}
#define BL "/sys/class/backlight/backlight/"
static int brilho_pct(int delta) {
    int mx = le_int(BL "max_brightness", 10), b = le_int(BL "brightness", -1); if (b < 0) return -1;
    if (delta) {
        b += delta; if (b < 1) b = 1; if (b > mx) b = mx;
        FILE *f = fopen(BL "brightness", "w"); if (f) { fprintf(f, "%d", b); fclose(f); }
        f = fopen("/mnt/sd/brilho", "w"); if (f) { fprintf(f, "%d", b); fclose(f); }
    }
    return mx ? 100 * b / mx : 0;
}
static int volume_pct(int delta) {
    /* 23/12: pelo comando "volume" (ponto único: só ele grava /root/.estacao/volume, que o S96audio restaura no boot) */
    char c[96]; int v = -1;
    if (delta) snprintf(c, sizeof c, "VOLUME_SEM_AVISO=1 volume %+d 2>/dev/null", delta);
    else snprintf(c, sizeof c, "volume 2>/dev/null");
    FILE *p = popen(c, "r"); if (p) { if (fscanf(p, "%d", &v) != 1) v = -1; pclose(p); }
    return v;
}
static const int STANDBY[] = {15, 30, 60, 120, 300, 0};   /* 0 = nunca */
static const char *txt_standby(void) {   /* "30 s", "2 min", "nunca" */
    static char v[24]; int s = conf_le_int("standby", 30), k = 0; while (k < 5 && STANDBY[k] != s) k++;
    if (STANDBY[k]) { if (STANDBY[k] < 60) snprintf(v, sizeof v, "%d s", STANDBY[k]); else snprintf(v, sizeof v, "%d min", STANDBY[k] / 60); }
    else snprintf(v, sizeof v, "%s", _("nunca"));
    return v;
}
static void aplica_standby(int s) {
    char v[16]; snprintf(v, sizeof v, "%d", s); conf_grava("standby", v);
    char c[96]; snprintf(c, sizeof c, "killall standby-tela; standby-tela %d > /tmp/standby.log 2>&1", s ? s : 999999);
    est_executa(c);
}
static void avisa_lancador(void) { est_executa("killall -HUP lancador brisa-classica 2>/dev/null"); }   /* 23/12: a Clássica e a Retrô também */

/* ---- Wi-Fi (substitui o antigo config-wifi em GTK) ---- */
#define MAXR 12
static char rede[MAXR][64]; static int rede_sinal[MAXR], nredes, procurando;
static char senha[256], senha_ssid[64]; static int pedindo_senha;
static int campo_loja;   /* 09/12: a janela de texto serve também para o endereço da loja (pedindo_senha && campo_loja) */

/* ---- seletor de papel de parede (miniaturas do pacote Planos de fundo, /root/Imagens e /root) ----
 * 23/12 (docs/34 §10): o pacote da loja "Planos de fundo" põe as imagens em /usr/share/brisa-fundos (paisagem 800×480 +
 * "<nome>-retrato.jpg" 480×800, créditos em creditos.txt); elas vêm primeiro. Escolher uma copia também a versão
 * retrato para /root/.fundo.retrato (fundo-cache.h usa com a tela girada). Páginas de 8, com ◀ ▶. */
#define MAXFUNDO 64
#define FUNDOS_PACOTE "/usr/share/brisa-fundos"
static char fundo_arq[MAXFUNDO][300]; static cairo_surface_t *fundo_mini[MAXFUNDO]; static int nfundos, escolhendo_fundo, fundo_pag;
static int cmp_txt(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static int e_imagem(const char *n) {
    const char *p = strrchr(n, '.'); if (!p) return 0;
    char e[8]; snprintf(e, sizeof e, "%s", p + 1); for (char *c = e; *c; c++) *c = tolower((unsigned char)*c);
    return !strcmp(e, "jpg") || !strcmp(e, "jpeg") || !strcmp(e, "png") || !strcmp(e, "bmp") || !strcmp(e, "gif");
}
static cairo_surface_t *miniatura(const char *p, int mw, int mh) {
#ifdef SEM_IMLIB   /* pré-visualização no notebook */
    (void)p; (void)mw; (void)mh; return NULL;
#else
    Imlib_Image im = imlib_load_image(p); if (!im) return NULL;
    imlib_context_set_image(im);
    int iw = imlib_image_get_width(), ih = imlib_image_get_height();
    double esc = (double)mw / iw < (double)mh / ih ? (double)mw / iw : (double)mh / ih;
    int sw = (int)(iw * esc) < 1 ? 1 : (int)(iw * esc), sh = (int)(ih * esc) < 1 ? 1 : (int)(ih * esc);
    Imlib_Image es = imlib_create_cropped_scaled_image(0, 0, iw, ih, sw, sh); imlib_free_image(); if (!es) return NULL;
    imlib_context_set_image(es);
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, sw, sh); cairo_surface_flush(s);
    unsigned char *dst = cairo_image_surface_get_data(s); int st = cairo_image_surface_get_stride(s);
    DATA32 *src = imlib_image_get_data_for_reading_only();
    for (int y = 0; y < sh; y++) memcpy(dst + y * st, src + y * sw, sw * 4);
    cairo_surface_mark_dirty(s); imlib_free_image(); return s;
#endif
}
static void abre_seletor_fundo(void) {
    for (int i = 0; i < nfundos; i++) if (fundo_mini[i]) { cairo_surface_destroy(fundo_mini[i]); fundo_mini[i] = NULL; }
    nfundos = 0; fundo_pag = 0; const char *pastas[] = {FUNDOS_PACOTE, "/root/Imagens", "/root", "/mnt/sd/Imagens"};
    const char *pe = getenv("CONF_FUNDOS"); if (pe && *pe) pastas[0] = pe;   /* prévias/testes */
    for (int k = 0; k < 4; k++) {
        DIR *dp = opendir(pastas[k]); struct dirent *e; if (!dp) continue; int ini = nfundos;
        while ((e = readdir(dp)) && nfundos < MAXFUNDO) {
            size_t l = strlen(e->d_name);
            if (k == 0 && (strstr(e->d_name, "-retrato.") || !strcmp(e->d_name, "padrao.jpg"))) continue;   /* retrato e o link do padrão */
            if (l && e->d_name[0] != '.' && e_imagem(e->d_name)) snprintf(fundo_arq[nfundos++], 300, "%s/%s", pastas[k], e->d_name);
        }
        closedir(dp);
        qsort(fundo_arq[ini], nfundos - ini, sizeof fundo_arq[0], cmp_txt);   /* ordem estável (o pacote numera 01–12) */
    }
    escolhendo_fundo = 1;
}
static int fundo_paginas(void) { return nfundos ? (nfundos + 7) / 8 : 1; }
static void desenha_seletor_fundo(void) {
    est_fundo(cr, W, H); zonas_limpa();
    est_faixa(cr, W, _("Toque numa imagem para usar como papel de parede"), 40);
    if (fundo_pag >= fundo_paginas()) fundo_pag = fundo_paginas() - 1;
    int ret = W < H, cols = ret ? 2 : 4, lins = ret ? 4 : 2; double cw = (W - 10.0) / cols, by = H - 58;
    double py = ret && fundo_paginas() > 1 ? by - 54 : by;   /* retrato: ◀ 1/2 ▶ numa linha acima dos botões */
    double ch = (py - 52 - lins * 8) / lins;
    if (ch > 150) ch = 150;
    for (int k = 0; k < 8; k++) {
        int i = fundo_pag * 8 + k; if (i >= nfundos) break;
        double x = 5 + (k % cols) * cw, y = 46 + (k / cols) * (ch + 8);
        est_cartao(cr, x + 4, y, cw - 8, ch, 0);
        if (!fundo_mini[i]) fundo_mini[i] = miniatura(fundo_arq[i], (int)cw - 20, (int)ch - 14);
        if (fundo_mini[i]) {
            int mw = cairo_image_surface_get_width(fundo_mini[i]), mh = cairo_image_surface_get_height(fundo_mini[i]);
            cairo_set_source_surface(cr, fundo_mini[i], x + (cw - mw) / 2, y + (ch - mh) / 2); cairo_paint(cr);
        }
        zona(x + 4, y, cw - 8, ch, 900 + k);
    }
    if (!nfundos) { est_cor(cr, T.texto2, 1); est_texto(cr, _("Nenhuma imagem em /root/Imagens. Copie fotos para lá (app Arquivos)."), W / 2.0, H / 2.0 - 30, 13, 0, 1, W - 40);
                    est_texto(cr, _("Ou instale «Planos de fundo» na Loja."), W / 2.0, H / 2.0 - 8, 13, 0, 1, W - 40); }
    double bw = ret ? 150 : 220;
    est_botao(cr, 14, by, bw, 46, ret ? _("Sem imagem") : _("Sem imagem (degradê)"), "#5b7894", 14); zona(14, by, bw, 46, 951);
    est_botao(cr, W - 14 - (ret ? 110 : 150), by, ret ? 110 : 150, 46, _("Cancelar"), "#8a9bb0", 14); zona(W - 14 - (ret ? 110 : 150), by, ret ? 110 : 150, 46, 950);
    if (fundo_paginas() > 1) {   /* páginas: ◀ 1/2 ▶ entre os dois botões */
        double mx = ret ? W / 2.0 : (14 + bw + W - 14 - 150) / 2.0; char pg[16]; snprintf(pg, sizeof pg, "%d/%d", fundo_pag + 1, fundo_paginas());
        est_botao(cr, mx - 104, py, 56, 46, "◀", fundo_pag > 0 ? T.destaque : "#8a9bb0", 18); zona(mx - 104, py, 56, 46, 952);
        est_cor(cr, T.texto, 1); est_texto(cr, pg, mx, py + 29, 15, 1, 1, 0);
        est_botao(cr, mx + 48, py, 56, 46, "▶", fundo_pag + 1 < fundo_paginas() ? T.destaque : "#8a9bb0", 18); zona(mx + 48, py, 56, 46, 953);
    }
    if (getenv("CONF_ESTADO_FUNDO")) {   /* teste: páginas e zonas */
        FILE *f = fopen(getenv("CONF_ESTADO_FUNDO"), "w");
        if (f) { fprintf(f, "nfundos=%d\npag=%d\npaginas=%d\n", nfundos, fundo_pag, fundo_paginas());
                 for (int k = 0; k < 8 && fundo_pag * 8 + k < nfundos; k++) fprintf(f, "img=%s\n", fundo_arq[fundo_pag * 8 + k]); fclose(f); }
    }
}
/* crédito da imagem do pacote (creditos.txt: "arquivo<TAB>nome<TAB>crédito"); vazio se não houver */
static const char *credito_fundo(const char *arq) {
    static char c[200]; c[0] = 0; const char *b = strrchr(arq, '/'); b = b ? b + 1 : arq;
    char p[340]; snprintf(p, sizeof p, "%.*s/creditos.txt", (int)(b - arq - 1 > 0 ? b - arq - 1 : 0), arq);
    FILE *f = fopen(p, "r"); char l[400]; if (!f) return c;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; char *t1 = strchr(l, '\t'); if (!t1) continue; *t1 = 0;
        if (strcmp(l, b)) continue;
        char *t2 = strchr(t1 + 1, '\t'); if (t2 && t2[1]) snprintf(c, sizeof c, "%s", t2 + 1);
        break;
    }
    fclose(f); return c;
}
/* versão retrato ao lado da imagem (mesma regra do fc_retrato do fundo-cache.h) */
static void retrato_de(const char *o, char *r, size_t n) {
    size_t l = strlen(o);
    if (l > 4 && !strcmp(o + l - 4, ".jpg")) snprintf(r, n, "%.*s-retrato.jpg", (int)(l - 4), o); else snprintf(r, n, "%s.retrato", o);
}
/* aspas simples para o shell */
static void aspas_sh(const char *p, char *q, size_t nq) {
    size_t n = 0; q[n++] = '\''; for (; *p && n < nq - 6; p++) { if (*p == '\'') { memcpy(q + n, "'\\''", 4); n += 4; } else q[n++] = *p; } q[n++] = '\''; q[n] = 0;
}
static void procura_redes(void) {
    /* 07/12: com o módulo travado a varredura ficaria presa no kernel e congelava as Configurações: não varre
       enquanto o vigia-wifi reinicia o módulo, e lê com prazo (est_le_cmd) — estourou, desiste e segue */
    nredes = 0;
    if (!est_wifi_livre()) { snprintf(aviso, sizeof aviso, "%s", _("O Wi-Fi está reiniciando. Tente de novo em instantes.")); return; }
    static char saida[4096];
    int r = est_le_cmd("ip link set wlan0 up; iw dev wlan0 scan 2>/dev/null | awk '"
        "/^BSS/{if(s!=\"\")print g\"\\t\"s; s=\"\"; g=\"\"} /signal:/{g=$2} /SSID:/{sub(/^[ \\t]*SSID: /,\"\"); s=$0} "
        "END{if(s!=\"\")print g\"\\t\"s}' | sort -t'\t' -k1 -g -r | awk -F'\\t' '!v[$2]++' | head -12", saida, sizeof saida, 25);
    if (r <= 0 && !est_wifi_livre()) snprintf(aviso, sizeof aviso, "%s", _("O Wi-Fi parou de responder e está sendo reiniciado."));
    for (char *l = strtok(saida, "\n"); l && nredes < MAXR; l = strtok(NULL, "\n")) {
        char *tab = strchr(l, '\t'); if (!tab || !tab[1]) continue;
        *tab = 0; snprintf(rede[nredes], sizeof rede[0], "%s", tab + 1); rede_sinal[nredes] = atoi(l); nredes++;
    }
}
/* redes salvas (wifi-redes, 29/11): conectar numa rede NÃO apaga as outras */
#define MAXS 12
static char salva[MAXS][64]; static int nsalvas, vendo_salvas;
static void carrega_salvas(void) {
    nsalvas = 0; FILE *p = popen("wifi-redes lista 2>/dev/null", "r"); char l[96];
    while (p && nsalvas < MAXS && fgets(l, sizeof l, p)) { l[strcspn(l, "\n")] = 0; if (l[0]) snprintf(salva[nsalvas++], sizeof salva[0], "%s", l); }
    if (p) pclose(p);
}
static int eh_salva(const char *ssid) { for (int i = 0; i < nsalvas; i++) if (!strcmp(salva[i], ssid)) return 1; return 0; }
static void aspas(char *o, size_t n, const char *s) {   /* 'texto' seguro para o sh */
    size_t k = 0; o[k++] = '\''; for (; *s && k < n - 6; s++) { if (*s == '\'') { memcpy(o + k, "'\\''", 4); k += 4; } else o[k++] = *s; }
    o[k++] = '\''; o[k] = 0;
}
static void conecta(const char *ssid, const char *pw) {
    char q[200], cmd[300]; aspas(q, sizeof q, ssid);
    snprintf(cmd, sizeof cmd, "wifi-redes salvar %s > /tmp/wifi-redes.log 2>&1", q);
    struct sigaction novo, velho; memset(&novo, 0, sizeof novo); novo.sa_handler = SIG_DFL; sigaction(SIGCHLD, &novo, &velho);
    FILE *p = popen(cmd, "w");
    if (p) { fprintf(p, "%s\n", pw); pclose(p); }
    sigaction(SIGCHLD, &velho, NULL);
    carrega_salvas();
    snprintf(aviso, sizeof aviso, eh_salva(ssid) ? _("Rede salva. Conectando em %s...") : _("Não consegui salvar %s (senha de 8 a 63 caracteres?)"), ssid);
}
static void wifi_cmd(const char *verbo, const char *ssid) {
    char q[200], cmd[300]; aspas(q, sizeof q, ssid);
    snprintf(cmd, sizeof cmd, "wifi-redes %s %s >/dev/null 2>&1", verbo, q); est_sistema(cmd); carrega_salvas();
}
static void desenha_salvas(void) {
    est_fundo(cr, W, H); zonas_limpa();
    est_faixa(cr, W, _("Redes salvas — o tablet conecta sozinho na melhor disponível"), 40);
    if (!nsalvas) { est_cor(cr, T.texto2, 1); est_texto(cr, _("Nenhuma rede salva."), W / 2.0, H / 2.0, 14, 0, 1, 0); }
    for (int i = 0; i < nsalvas && i < 6; i++) {
        double y = 50 + i * 56;
        est_cartao(cr, 14, y, W - 28, 50, 0);
        est_cor(cr, T.texto, 1); est_texto(cr, salva[i], 30, y + 31, 15, 1, 0, W - 260);
        if (i == 0) { est_cor(cr, T.texto2, 1); est_texto(cr, _("preferida"), W - 196, y + 31, 11, 0, 2, 0); }
        est_botao(cr, W - 150, y + 6, 124, 38, _("Esquecer"), T.perigo, 13); zona(W - 150, y + 6, 124, 38, 960 + i);
    }
    est_botao(cr, W - 164, H - 54, 150, 44, _("Fechar"), "#8a9bb0", 14); zona(W - 164, H - 54, 150, 44, 959);
}

/* linha com rótulo à esquerda; devolve y da próxima */
/* ---- layout em cartões (2.0): cursor Y desce pela seção; grupos = cartões com linhas ---- */
#define LH (W < 600 ? EST_M.linha_ret : EST_M.linha)     /* C98: do tema (padrão 74/58). Linha com controle; retrato (19/12): mais alta, o subtítulo quebra em até 3 linhas */
#define LHI EST_M.linha_info    /* linha de informação (padrão 40) */
static double Y, G0, GLH, FIM; static int GI, GN;
static void pend_desenha(void);
static double X0(void) { return ESQ + EST_M.margem; }
static double CW(void) { return W - ESQ - 2 * EST_M.margem; }
static double XDIR(void) { return X0() + CW() - EST_M.pad; }
static double X_TXT(void) { return X0() + EST_M.pad + 4; }   /* texto dentro do cartão (padrão X0 + 18) */   /* borda direita dos controles */
static void cabecalho_secao(void) {
    double ic = EST_M.cab_ic, p = EST_M.cab_pad;   /* C98: medidas do tema (padrão ícone 42, recuo 10, fontes 19/12, 68 px) */
    est_cor(cr, SEC_COR[sec], 1); est_ret(cr, X0(), Y + p, ic, ic, 12); cairo_fill(cr);
    est_glifo(cr, SEC_ICO[sec], X0() + ic / 2, Y + p + ic / 2, 24 * ic / 42, "#ffffff", 1);
    est_cor(cr, T.texto, 1); est_texto(cr, _(SECOES[sec]), X0() + ic + 14, Y + p + ic / 2 - 2, EST_M.titulo, 1, 0, CW() - 60);
    est_cor(cr, T.texto2, 1); est_texto(cr, _(SEC_DESC[sec]), X0() + ic + 14, Y + p + ic - 4, EST_M.desc, 0, 0, CW() - 60);
    Y += EST_M.cab_h;
}
static void grupo_lh(const char *titulo, int n, double lh) {
    pend_desenha();
    if (titulo) { est_cor(cr, T.texto2, 1); est_texto(cr, titulo, X0() + 6, Y + EST_M.grupo_h - 8, EST_M.grupo, 1, 0, CW()); Y += EST_M.grupo_h; }
    if (n < 1) n = 1;
    est_cartao(cr, X0(), Y, CW(), n * lh, 0); G0 = Y; GI = 0; GN = n; GLH = lh;
    Y += n * lh + EST_M.espaco; if (Y > FIM) FIM = Y;
}
static void grupo(const char *titulo, int n) { grupo_lh(titulo, n, LH); }
/* próxima linha do grupo: rótulo (e subtítulo); devolve o y do topo da linha */
/* Texto da linha (19/12, retrato rodada 2): desenhado só depois do controle da linha, até a borda esquerda dele
   (pend_lim). Antes o rótulo ia até CW()-250 fixo e o subtítulo encolhia a fonte ou passava por baixo do botão
   ("Endereço da loja"). Agora: título com "…" (encolhe no máximo até 13), subtítulo quebra em até 3 linhas. */
static struct { char t[160], sub[320]; double ry, lim; int on; } PL;
static int quebra(const char *s, double maxw, double tam, char out[][160], int maxl) {   /* palavras em até maxl linhas */
    cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(cr, tam * EST_FONTE);
    int nl = 0; const char *p = s; char cur[160] = "";
    while (*p && nl < maxl) {
        const char *e = p; while (*e && *e != ' ') e++;
        char tent[160]; snprintf(tent, sizeof tent, "%s%s%.*s", cur, cur[0] ? " " : "", (int)(e - p), p);
        cairo_text_extents_t te; cairo_text_extents(cr, tent, &te);
        if (te.x_advance <= maxw || !cur[0]) {
            if (te.x_advance > maxw) {   /* palavra sozinha maior que a linha (endereço): corta por caractere */
                size_t l = strlen(tent);
                while (l > 1) { cairo_text_extents(cr, tent, &te); if (te.x_advance <= maxw) break; do l--; while (l > 0 && (tent[l] & 0xC0) == 0x80); tent[l] = 0; }
                snprintf(out[nl++], 160, "%s", tent); p += l; cur[0] = 0; continue;
            }
            snprintf(cur, sizeof cur, "%s", tent); p = *e ? e + 1 : e;
        } else { snprintf(out[nl++], 160, "%s", cur); cur[0] = 0; }
    }
    if (cur[0] && nl < maxl) snprintf(out[nl++], 160, "%s", cur);
    if (*p && nl == maxl) {   /* sobrou texto: "…" na última linha */
        char *u = out[maxl - 1]; size_t l = strlen(u); cairo_text_extents_t te;
        for (;;) { char t2[164]; snprintf(t2, sizeof t2, "%s…", u); cairo_text_extents(cr, t2, &te); if (te.x_advance <= maxw || l < 2) { snprintf(u, 160, "%s", t2); break; }
                   do l--; while (l > 0 && (u[l] & 0xC0) == 0x80); u[l] = 0; }
    }
    return nl;
}
static void pend_desenha(void) {
    if (!PL.on) return;
    PL.on = 0;
    double x = X_TXT(), maxw = PL.lim - x - 12; if (maxw < 60) maxw = 60;
    double fs = W < 600 ? EST_M.sub + 0.5 : EST_M.sub, fr = EST_M.rotulo;   /* C98: fontes do tema (padrão 11,5 e 14,5) */
    char sl[3][160]; int nl = PL.sub[0] ? quebra(PL.sub, maxw, fs, sl, GLH >= 70 ? 3 : 2) : 0;
    double lh = W < 600 ? EST_M.sub + 3.5 : EST_M.sub + 2.5, bloco = fr + 3.5 + nl * lh, top = PL.ry + (GLH - bloco) / 2 - (nl ? 2 : 0);
    est_cor(cr, T.texto, 1);
    {   /* título: encolhe até 13, depois "…" */
        char b[160]; snprintf(b, sizeof b, "%s", PL.t); double tam = fr;
        cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_text_extents_t te;
        for (;;) { cairo_set_font_size(cr, tam * EST_FONTE); cairo_text_extents(cr, b, &te); if (te.x_advance <= maxw || tam <= fr - 1.5) break; tam -= 0.5; }
        size_t l = strlen(b); char t2[164]; snprintf(t2, sizeof t2, "%s", b);
        while (te.x_advance > maxw && l > 1) { do l--; while (l > 0 && (b[l] & 0xC0) == 0x80); b[l] = 0; snprintf(t2, sizeof t2, "%s…", b); cairo_text_extents(cr, t2, &te); }
        est_texto(cr, t2, x, nl ? top + fr + 0.5 : PL.ry + GLH / 2 + 5, tam, 1, 0, 0);
    }
    est_cor(cr, T.texto2, 1);
    for (int i = 0; i < nl; i++) est_texto(cr, sl[i], x, top + fr + 3.5 + EST_M.sub + 1.5 + i * lh, fs, 0, 0, 0);
}
static void pend_limite(double x) { if (PL.on && x < PL.lim) PL.lim = x; }   /* chamado pelos controles da linha */
static double linha(const char *t, const char *sub) {
    pend_desenha();
    double ry = G0 + GI * GLH;
    if (GI > 0) { est_cor(cr, T.texto2, 0.18); cairo_rectangle(cr, X0() + 16, ry, CW() - 32, 1); cairo_fill(cr); }
    GI++;
    if (t) { snprintf(PL.t, sizeof PL.t, "%s", t); snprintf(PL.sub, sizeof PL.sub, "%s", sub ? sub : ""); PL.ry = ry; PL.lim = X0() + CW(); PL.on = 1; }
    return ry;
}
/* linha de informação: chave à esquerda, valor à direita */
/* texto que encolhe só até "min" e depois corta com "…" (19/12: o est_texto encolhia até 8 e ficava ilegível) */
static double texto_corta(const char *s, double x, double y, double tam, int negrito, int alinh, double maxw, double min) {
    char b[256]; snprintf(b, sizeof b, "%s", s); char t2[260]; snprintf(t2, sizeof t2, "%s", b);
    cairo_select_font_face(cr, "DejaVu Sans", 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL); cairo_text_extents_t te;
    for (;;) { cairo_set_font_size(cr, tam * EST_FONTE); cairo_text_extents(cr, t2, &te); if (te.x_advance <= maxw || tam <= min) break; tam -= 0.5; }
    size_t l = strlen(b);
    while (te.x_advance > maxw && l > 1) { do l--; while (l > 0 && (b[l] & 0xC0) == 0x80); b[l] = 0; snprintf(t2, sizeof t2, "%s…", b); cairo_text_extents(cr, t2, &te); }
    return est_texto(cr, t2, x, y, tam, negrito, alinh, 0);
}
static void info(const char *k, const char *v) {
    double ry = linha(NULL, NULL);
    double fi = EST_M.rotulo - 1.5;   /* C98: fonte do tema (padrão 13) */
    est_cor(cr, T.texto2, 1); double kw = texto_corta(k, X_TXT(), ry + GLH / 2 + 5, fi, 0, 0, 150, fi - 1);
    double mw = CW() - 36 - kw - 18;
    cairo_select_font_face(cr, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(cr, fi * EST_FONTE);
    cairo_text_extents_t te; cairo_text_extents(cr, v, &te);
    est_cor(cr, T.texto, 1);
    if (te.x_advance <= mw) { texto_corta(v, XDIR(), ry + GLH / 2 + 5, fi, 1, 2, mw, fi - 1.5); return; }
    /* 19/12: não cabe → quebra em 2 linhas alinhadas à direita (antes cortava com "…": "Instalado em") */
    char l[2][160]; int n;
    const char *par = strstr(v, " (");
    if (par) {   /* 19/12: o que está entre parênteses vai inteiro para a linha de baixo ("Instalado em") */
        snprintf(l[0], sizeof l[0], "%.*s", (int)(par - v), v); snprintf(l[1], sizeof l[1], "%s", par + 1); n = 2;
    } else n = quebra(v, mw - 14, fi - 1, l, 2);   /* mede em normal; folga para o negrito */
    double y0 = ry + GLH / 2 + 5 - (n - 1) * 8;
    for (int i = 0; i < n; i++) texto_corta(l[i], XDIR(), y0 + i * 16, fi - 1, 1, 2, mw, fi - 2.5);
}
/* parágrafo com quebra de linha (até maxl linhas); devolve a altura usada */
static double paragrafo(const char *s, double x, double y, double maxw, double tam, int maxl) {
    char l[8][160]; if (maxl > 8) maxl = 8; int n = quebra(s, maxw, tam, l, maxl);
    for (int i = 0; i < n; i++) est_texto(cr, l[i], x, y + i * (tam + 5), tam, 0, 0, 0);
    return n * (tam + 5);
}
/* − valor + em pílula (ids id_menos, id_mais); sw = largura total */
static void controle_w(double ry, const char *val, int id_menos, int id_mais, double sw) {
    sw *= EST_M.botao_f;   /* C98: largura do tema (padrão × 1) */
    double x = XDIR() - sw, cy = ry + LH / 2; pend_limite(x);
    est_ajuste(cr, x, XDIR(), cy, sw, val);   /* pílula − valor + (padrão) / campo com botões em relevo (Clássica) */
    zona(x - 6, ry + 2, 50, LH - 4, id_menos); zona(XDIR() - 44, ry + 2, 50, LH - 4, id_mais);
}
static void controle(double ry, const char *val, int id_menos, int id_mais) { controle_w(ry, val, id_menos, id_mais, 176); }
static void chave_lig(double ry, int ligado, int id) {
    double x = XDIR() - 54, cy = ry + GLH / 2; pend_limite(x);
    est_interruptor(cr, x, cy, ligado);   /* deslizante (padrão) / caixa de marcar (Clássica) */
    zona(x - 30, ry + 2, 90, GLH - 4, id);
}
/* botão em pílula alinhado à direita da linha; dx = recuo extra (dois botões na mesma linha) */
static void botao_dir_w(double ry, const char *rot, const char *cor, int contorno, int id, double w, double dx) {
    /* retrato (W < 600, 19/12): pílulas 20% mais estreitas (altura e zona de toque iguais), senão duas pílulas
       (Idioma, Orientação, Papel de parede) cobriam o rótulo da linha */
    double f = (W < 600 ? 0.8 : 1) * EST_M.botao_f, bh = EST_M.botao_h; w *= f; dx *= f;   /* C98: altura e largura do tema (padrão 38, × 1) */
    double x = XDIR() - w - dx, y = ry + (GLH - bh) / 2; pend_limite(x);
    est_pilula(cr, x, y, w, bh, rot, cor, contorno, W < 600 ? EST_M.rotulo - 2 : EST_M.rotulo - 1); zona(x - 4, y - 6, w + 8, bh + 12, id);
}
static void botao_dir(double ry, const char *rot, const char *cor, int id) { botao_dir_w(ry, rot, cor, 0, id, 150, 0); }
/* fileira de botões largos (fora dos cartões) */
static void botoes_largos(int n, const char **rot, const char **cor, const int *contorno, const int *id) {
    double gap = 12, bw = (CW() - gap * (n - 1)) / n;
    for (int i = 0; i < n; i++) {
        double x = X0() + i * (bw + gap);
        est_pilula(cr, x, Y, bw, EST_M.botao_h + 6, rot[i], cor[i], contorno[i], EST_M.rotulo - 0.5); if (id[i] >= 0) zona(x, Y - 4, bw, EST_M.botao_h + 14, id[i]);
    }
    Y += EST_M.botao_h + 20; if (Y > FIM) FIM = Y;
}
/* − valor + (ids id_menos, id_mais) */

static const int FONTES[] = {90, 100, 115, 125};
static const char *FONTES_NOME[] = {N_("Pequeno"), N_("Normal"), N_("Grande"), N_("Muito grande")};
static void muda_fonte(int passo) {
    int f = conf_le_int("fonte", 100), i = 0; while (i < 3 && FONTES[i] != f) i++;
    i += passo; if (i < 0) i = 0; if (i > 3) i = 3;
    char v[8]; snprintf(v, sizeof v, "%d", FONTES[i]); conf_grava("fonte", v);
    est_executa("aplicar-tema");   /* GTK (próxima abertura) + lançador/loja */
}
/* ---- Energia e bateria (2.2, 23/12) ----
 * Estado lido do sysfs a cada desenho (arquivos pequenos, sem processo); a curva (/root/.estacao/bateria.csv, uma linha a
 * cada 5 min gravada pelo guarda-bateria) é lida só do fim do arquivo, ao entrar na seção e a cada 60 s.
 * Testes: CONF_BAT_DIR (no lugar de /sys/class/power_supply), CONF_BAT_CSV, CONF_AGORA (hora "agora" da curva). */
static const char *bat_dir(void) { const char *e = getenv("CONF_BAT_DIR"); return e && *e ? e : "/sys/class/power_supply"; }
static const char *bat_csv_arq(void) { const char *e = getenv("CONF_BAT_CSV"); return e && *e ? e : "/root/.estacao/bateria.csv"; }
static long bat_le(const char *dev, const char *arq, long def) {
    char p[256]; snprintf(p, sizeof p, "%s/%s/%s", bat_dir(), dev, arq);
    FILE *f = fopen(p, "r"); long v = def; if (f) { if (fscanf(f, "%ld", &v) != 1) v = def; fclose(f); } return v;
}
static struct { int ok, real, axp, carr, cheia, tomada; long uv, ua; } bat;
static void bat_agora(void) {
    char p[256], st[32] = ""; snprintf(p, sizeof p, "%s/axp20x-battery/status", bat_dir());
    FILE *f = fopen(p, "r"); if (f) { if (!fgets(st, sizeof st, f)) st[0] = 0; fclose(f); }
    bat.axp = (int)bat_le("axp20x-battery", "capacity", -1); bat.ok = bat.axp >= 0;
    bat.carr = !strncmp(st, "Charging", 8); bat.cheia = !strncmp(st, "Full", 4);
    bat.real = bat.cheia ? 100 : est_bateria_real(bat.axp);   /* igual à barra (est_bateria_real) */
    bat.tomada = bat_le("axp20x-usb", "online", 0) == 1 || bat_le("axp20x-ac", "online", 0) == 1;
    bat.uv = bat_le("axp20x-battery", "voltage_now", 0); bat.ua = bat_le("axp20x-battery", "current_now", 0);
}
#define BAT_MAXP 300
static struct { time_t t; short real; char tomada, carr; } bp[BAT_MAXP];
static int nbp; static long bat_nreg; static time_t bat_lido, bat_desde;
static time_t bat_hoje(void) { const char *e = getenv("CONF_AGORA"); return e && *e ? (time_t)atol(e) : time(NULL); }
static void bat_curva(int forca) {
    time_t ag = time(NULL); if (!forca && bat_lido && ag - bat_lido < 60) return;
    bat_lido = ag; nbp = 0; bat_nreg = 0; bat_desde = 0;
    FILE *f = fopen(bat_csv_arq(), "r"); if (!f) return;
    char l[200]; struct tm tm;
    if (fgets(l, sizeof l, f) && fgets(l, sizeof l, f)) {   /* 1ª linha de dados = "desde" */
        memset(&tm, 0, sizeof tm);
        if (sscanf(l, "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) == 6) {
            tm.tm_year -= 1900; tm.tm_mon--; tm.tm_isdst = -1; bat_desde = mktime(&tm); }
    }
    fseek(f, 0, SEEK_END); long tam = ftell(f), ini = tam > 30000 ? tam - 30000 : 0;   /* ~500 linhas = ~40 h */
    fseek(f, ini, SEEK_SET); if (ini && !fgets(l, sizeof l, f)) { fclose(f); return; }   /* descarta a linha cortada */
    long lidos = 0, bytes = 0;
    while (fgets(l, sizeof l, f)) {
        char st[32]; int axp, tom; long uv, ua; memset(&tm, 0, sizeof tm);
        if (sscanf(l, "%d-%d-%d %d:%d:%d;%31[^;];%d;%ld;%ld;%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec,
                   st, &axp, &uv, &ua, &tom) != 11) continue;
        lidos++; bytes += (long)strlen(l);
        tm.tm_year -= 1900; tm.tm_mon--; tm.tm_isdst = -1;
        if (nbp == BAT_MAXP) { memmove(bp, bp + 1, (BAT_MAXP - 1) * sizeof bp[0]); nbp--; }
        bp[nbp].t = mktime(&tm); bp[nbp].real = (short)(!strncmp(st, "Full", 4) ? 100 : est_bateria_real(axp));
        bp[nbp].tomada = (char)(tom == 1); bp[nbp].carr = (char)!strncmp(st, "Charging", 8); nbp++;
    }
    fclose(f);
    bat_nreg = lidos && bytes ? (tam / (bytes / lidos)) : 0;   /* aproximado (média do tamanho das linhas) */
    if (bat_nreg > 0) bat_nreg--;   /* cabeçalho */
}
/* estimativa (texto "~3h10") pela curva: trecho mais recente no mesmo modo (na bateria / carregando), sem buraco > 15 min,
   com ≥ 30 min e ≥ 2 pontos de %; se não houver, pela corrente (descarga; ~1.600 mAh úteis, docs/03 12/12).
   Devolve 1 = curva, 2 = corrente, 0 = sem base. */
static int bat_estima(char *o, size_t n) {
    o[0] = 0; double taxa = 0; int fonte = 0;
    int desc = !bat.tomada, carr = bat.carr;
    if (nbp >= 2 && (desc || carr) && bat_hoje() - bp[nbp - 1].t < 20 * 60) {
        int i = nbp - 1, j = i;
        while (j > 0 && bp[j - 1].t >= bp[j].t - 15 * 60 && bp[i].t - bp[j - 1].t <= 3 * 3600 &&
               (desc ? !bp[j - 1].tomada : bp[j - 1].carr) && (desc ? !bp[j].tomada : bp[j].carr)) j--;
        double dt = (double)(bp[i].t - bp[j].t), dp = desc ? bp[j].real - bp[i].real : bp[i].real - bp[j].real;
        if ((desc ? !bp[i].tomada : bp[i].carr) && dt >= 1800 && dp >= 2) { taxa = dp / dt * 3600; fonte = 1; }
    }
    if (!fonte && desc && bat.ua != 0) {
        double ma = labs(bat.ua) / 1000.0; if (ma > 20) { taxa = ma / 1600.0 * 100; fonte = 2; }
    }
    if (!fonte || taxa <= 0) return 0;
    double h = desc ? bat.real / taxa : (100 - bat.real) / taxa;
    if (h > 72) return 0;
    int mi = (int)(h * 60 + 0.5); snprintf(o, n, mi >= 60 ? "~%dh%02d" : "~%d min", mi >= 60 ? mi / 60 : mi, mi % 60);
    if (mi < 60) snprintf(o, n, "~%d min", mi);
    return fonte;
}
static char bat_est_txt[64]; static int bat_est_fonte;
static const int AVISOS[] = {5, 10, 15, 20};
static void bat_desenha_icone(double x, double y, double w, double h) {
    const char *cor = bat.carr ? T.ok : bat.real < 20 ? T.perigo : T.destaque;
    est_cor(cr, T.texto, 0.85); cairo_set_line_width(cr, 2.4); est_ret(cr, x, y, w, h, 6); cairo_stroke(cr);
    cairo_rectangle(cr, x + w + 1, y + h * 0.3, 5, h * 0.4); cairo_fill(cr);
    est_cor(cr, cor, 1); est_ret(cr, x + 4, y + 4, (w - 8) * (bat.real < 3 ? 3 : bat.real) / 100.0, h - 8, 3); cairo_fill(cr);
    if (bat.carr || bat.tomada) {   /* raio */
        double cx = x + w / 2, cy = y + h / 2;
        cairo_move_to(cr, cx + 3, cy - h * 0.42); cairo_line_to(cr, cx - 6, cy + 2); cairo_line_to(cr, cx, cy + 2);
        cairo_line_to(cr, cx - 3, cy + h * 0.42); cairo_line_to(cr, cx + 6, cy - 2); cairo_line_to(cr, cx, cy - 2); cairo_close_path(cr);
        est_cor(cr, "#ffffff", 1); cairo_fill_preserve(cr); est_cor(cr, "#1f3b57", 1); cairo_set_line_width(cr, 1.2); cairo_stroke(cr);
    }
}
/* curva das últimas 24 h (% real); faixa verde clara = na tomada */
static void bat_desenha_curva(double x, double y, double w, double h) {
    est_cor(cr, T.escuro ? "#0e151d" : "#eef3f8", 1); est_ret(cr, x, y, w, h, 8); cairo_fill(cr);
    time_t fim = bat_hoje(), ini = fim - 24 * 3600;
    est_cor(cr, T.texto2, 0.25); cairo_set_line_width(cr, 1);
    for (int k = 1; k < 4; k++) { cairo_move_to(cr, x + 6, y + h * k / 4); cairo_line_to(cr, x + w - 6, y + h * k / 4); } cairo_stroke(cr);
    int tem = 0;
    for (int i = 0; i < nbp; i++) if (bp[i].t >= ini && bp[i].tomada && i + 1 < nbp) {
        double a = x + (bp[i].t - ini) * w / (24.0 * 3600), b = x + (bp[i + 1].t - ini) * w / (24.0 * 3600);
        est_cor(cr, T.ok, 0.16); cairo_rectangle(cr, a, y + 2, b - a + 0.5, h - 4); cairo_fill(cr);
    }
    est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2); cairo_new_path(cr);
    for (int i = 0; i < nbp; i++) {
        if (bp[i].t < ini) continue;
        double px = x + (bp[i].t - ini) * w / (24.0 * 3600), py = y + h - 4 - (h - 8) * bp[i].real / 100.0;
        if (!tem || bp[i].t - bp[i - 1].t > 20 * 60) cairo_move_to(cr, px, py); else cairo_line_to(cr, px, py);
        tem = 1;
    }
    cairo_stroke(cr);
    est_cor(cr, T.texto2, 1);
    if (!tem) est_texto(cr, _("a curva aparece depois de algumas horas de uso"), x + w / 2, y + h / 2 + 4, 11, 0, 1, w - 16);
    est_texto(cr, _("24 h"), x + 6, y + h - 6, 10, 0, 0, 0); est_texto(cr, _("agora"), x + w - 6, y + h - 6, 10, 0, 2, 0);
}
static void secao_energia(void) {
    char v[160], a[64];
    bat_agora(); bat_curva(0);
    bat_est_fonte = bat.ok ? bat_estima(bat_est_txt, sizeof bat_est_txt) : 0;
    /* cartão de estado no topo */
    int ret = W < 600; double ch = ret ? 196 : 124, cx0 = X0(), cy0 = Y;
    est_cartao(cr, cx0, cy0, CW(), ch, 0);
    if (!bat.ok) { est_cor(cr, T.texto2, 1); est_texto(cr, _("Bateria não encontrada"), cx0 + 20, cy0 + 40, 15, 1, 0, CW() - 40); }
    else {
        bat_desenha_icone(cx0 + 18, cy0 + 20, 56, 30);
        snprintf(v, sizeof v, "%d%%", bat.real);
        est_cor(cr, T.texto, 1); est_texto(cr, v, cx0 + 92, cy0 + 46, 30, 1, 0, 0);
        const char *estado = bat.carr ? _("Carregando") : bat.cheia ? _("Carga completa") : bat.tomada ? _("Na tomada, sem carregar") : _("Na bateria");
        double tw = ret ? CW() - 36 : CW() * 0.5 - 30;
        est_cor(cr, bat.carr || bat.cheia ? T.ok : T.texto, 1); est_texto(cr, estado, cx0 + 18, cy0 + 76, 14, 1, 0, tw);
        if (bat_est_fonte) snprintf(v, sizeof v, bat.tomada ? _("cheia em %s") : _("dura %s"), bat_est_txt);
        else if (bat.tomada && !bat.carr) snprintf(v, sizeof v, "%s", _("o carregador mantém a carga"));
        else snprintf(v, sizeof v, "%s", _("estimativa depois de ~30 min de uso"));
        if (bat_est_fonte == 2) { size_t k = strlen(v); snprintf(v + k, sizeof v - k, " %s", _("(pelo consumo agora)")); }
        est_cor(cr, T.texto2, 1); est_texto(cr, v, cx0 + 18, cy0 + 96, 12, 0, 0, tw);
        snprintf(v, sizeof v, "%s V · %ld mA", idioma_dec(bat.uv / 1e6, 2), labs(bat.ua) / 1000);
        est_texto(cr, v, cx0 + 18, cy0 + 114, 11, 0, 0, tw);
        if (ret) bat_desenha_curva(cx0 + 14, cy0 + 126, CW() - 28, 60);
        else bat_desenha_curva(cx0 + CW() * 0.5, cy0 + 14, CW() * 0.5 - 14, ch - 28);
    }
    Y += ch + 16; if (Y > FIM) FIM = Y;
    /* bateria */
    grupo(_("BATERIA"), 3);
    { int av = conf_le_int("bateria_aviso", 10), k = 0; while (k < 3 && AVISOS[k] < av) k++;
      snprintf(v, sizeof v, "%d%%", AVISOS[k]);
      controle(linha(_("Avisar com bateria baixa"), _("janela e aviso na central")), v, 170, 171); }
    info(_("Desliga sozinho com"), _("3% (protege a bateria)"));
    if (bat_desde) { struct tm *tm = localtime(&bat_desde); char d0[16]; strftime(d0, sizeof d0, "%d/%m", tm);
                     snprintf(v, sizeof v, _("%ld registros desde %s"), bat_nreg, d0); }
    else snprintf(v, sizeof v, "%s", _("ainda sem registros"));
    info(_("Curva da bateria"), v);
    /* tela */
    grupo(_("TELA"), 3);
    { int b = brilho_pct(0); if (b < 0) snprintf(a, sizeof a, "—"); else snprintf(a, sizeof a, "%d%%", b); } controle(linha(_("Brilho"), NULL), a, 10, 11);
    controle(linha(_("Apagar a tela após"), _("sem toque; o botão Power acende")), txt_standby(), 12, 13);
    chave_lig(linha(_("Manter a tela acesa"), _("até reiniciar (também na cortina: ☕)")), access("/tmp/nao-hibernar", F_OK) == 0, 172);
    /* desempenho e rede */
    int wl = conf_le_int("wifi_ligado", 1);
    grupo(_("ECONOMIA"), 3);
    chave_lig(linha(_("Modo economia"), _("CPU até 624 MHz: mais bateria, apps mais lentos")), conf_le_int("economia", 0), 63);
    chave_lig(linha(_("Economia do Wi-Fi"), wl ? _("desliga o rádio com a tela apagada e a rede parada") : _("o Wi-Fi está desligado")), conf_le_int("wifi_economia", 0), 36);
    info(_("Com a tela apagada"), _("CPU a 432 MHz (automático)"));
    /* desligar */
    est_cor(cr, T.texto2, 1); est_texto(cr, _("DESLIGAR"), X0() + 6, Y + 14, 11.5, 1, 0, CW()); Y += 24;
    const char *rot[] = {confirma == 1 ? _("Toque de novo: reiniciar") : _("Reiniciar"), confirma == 2 ? _("Toque de novo: desligar") : _("Desligar")};
    const char *cor[] = {confirma == 1 ? T.perigo : T.destaque, T.perigo};
    int ct[] = {0, confirma == 2 ? 0 : 1}, id[] = {60, 61};
    botoes_largos(2, rot, cor, ct, id);
}
static void manter_acesa(int lig) {   /* mesmos comandos da cortina (lançador, T_ACORDADO) */
    if (!lig) est_executa("rm -f /tmp/nao-hibernar; killall standby-tela; S=$(sed -n 's/^standby=//p' /mnt/sd/estacao.conf 2>/dev/null); [ \"${S:-30}\" = 0 ] && S=999999; standby-tela ${S:-30} > /tmp/standby.log 2>&1");
    else { FILE *f = fopen("/tmp/nao-hibernar", "w"); if (f) fclose(f); est_executa("killall standby-tela; standby-tela 999999 > /tmp/standby.log 2>&1"); }
}
static void secao_interface(void);
static void secao_tela(void) {
    char v[32];
    secao_interface();   /* 22/12: interface (docs/34) em primeiro */
    grupo(_("APARÊNCIA"), 4);
    chave_lig(linha(_("Modo escuro"), _("cores escuras em todos os apps")), T.escuro, 14);
    { int f = conf_le_int("fonte", 100), i = 0; while (i < 3 && FONTES[i] != f) i++;
      controle_w(linha(_("Tamanho do texto"), _("nos apps da Brisa e no GTK")), _(FONTES_NOME[i]), 17, 18, 200); }
    /* 15/12 (docs/19, D2): rótulo nos dois idiomas, para quem trocou sem querer achar o caminho de volta; o nome de
       cada idioma fica sempre na própria língua. Pílulas de 38 px com zona de 50 (botao_dir_w) */
    { int en = !strcmp(idioma_atual(), "en"); double ry = linha("Idioma / Language", _("o sistema e os apps da Brisa"));
      botao_dir_w(ry, "English", T.destaque, !en, 25, 112, 0);
      botao_dir_w(ry, "Português", T.destaque, en, 24, 112, 122); }
    { int tem = access("/root/.fundo", F_OK) == 0, pad = !tem && access(FUNDOS_PACOTE "/padrao.jpg", R_OK) == 0;   /* 23/12: padrão do pacote */
      double ry = linha(_("Papel de parede"), tem ? _("imagem definida") : pad ? _("padrão (Hubble) na Clássica e na Retrô") : _("sem imagem (degradê)"));
      botao_dir_w(ry, _("Escolher"), T.destaque, 0, 15, 112, 0);
      if (tem) botao_dir_w(ry, _("Remover"), T.perigo, 1, 16, 104, 122); }
    grupo(_("TELA"), 2);
    /* orientação (A3, 19/12): gira-tela (xrandr + matriz do toque), salva em tela_rotacao; ids 130–139 */
    { int ret = strcmp(conf_le("tela_rotacao", "normal"), "normal") != 0; double ry = linha(_("Orientação"), ret ? _("retrato (480×800)") : _("paisagem (800×480)"));
      botao_dir_w(ry, _("Retrato"), T.destaque, !ret, 131, 112, 0);
      botao_dir_w(ry, _("Paisagem"), T.destaque, ret, 130, 112, 122); }
    /* 23/12: brilho e "apagar a tela após" moraram aqui; agora ficam em Energia e bateria (atalho, sem duplicar) */
    snprintf(v, sizeof v, _("brilho %d%% · %s"), brilho_pct(0), txt_standby());
    botao_dir_w(linha(_("Brilho e tela apagada"), v), _("Energia ›"), T.destaque, 1, 175, 124, 0);
    /* luz noturna (C8, 21/12): tom quente pela matriz de cor do display (luz-noturna); ids 140–149 */
    { static const char *LM[] = {N_("desligada"), N_("ligada agora"), N_("pelo horário")};
      int lm = conf_le_int("luz_modo", 0); if (lm < 0 || lm > 2) lm = 0;
      grupo(_("LUZ NOTURNA"), lm == 2 ? 5 : 2);
      controle_w(linha(_("Luz noturna"), _("tela mais quente, cansa menos a vista à noite")), _(LM[lm]), 140, 141, 200);
      if (lm == 2) {
          int a = conf_le_int("luz_inicio", 1200), f = conf_le_int("luz_fim", 360);
          snprintf(v, sizeof v, "%02d:%02d", a / 60, a % 60); controle(linha(_("Começa às"), NULL), v, 142, 143);
          snprintf(v, sizeof v, "%02d:%02d", f / 60, f % 60); controle(linha(_("Termina às"), NULL), v, 144, 145);
      }
      snprintf(v, sizeof v, "%d%%", conf_le_int("luz_forca", 50)); controle(linha(_("Intensidade"), NULL), v, 146, 147);
      if (lm == 2) { int lb = conf_le_int("luz_brilho", 0); if (lb) snprintf(v, sizeof v, "%d%%", lb); else snprintf(v, sizeof v, "%s", _("não muda"));
          controle(linha(_("Brilho à noite"), _("volta ao normal de manhã")), v, 148, 149); } }
    /* tela de entrada + PIN (22/12, docs/34 F3; o bloqueio com PIN é o C7 de 21/12): os dois desligados por padrão.
       A tela de entrada aparece ao ligar se uma das chaves estiver ligada; ao acordar, só com PIN. ids 150–152.
       Recuperação: ssh … 'bloqueio-tela --desliga' (apaga o PIN e desliga a tela de entrada) */
    { int pin = access("/root/.estacao/pin", F_OK) == 0, ent = strcmp(conf_le("tela_entrada", "0"), "0") != 0;
      grupo(_("TELA DE ENTRADA"), pin ? 3 : 2);
      chave_lig(linha(_("Mostrar tela de entrada"), _("ao ligar: relógio e escolha da interface")), ent, 152);
      chave_lig(linha(_("Pedir PIN"), _("na entrada e ao acender a tela")), pin, 150);
      if (pin) botao_dir(linha(_("Trocar o PIN"), NULL), _("Trocar"), T.destaque, 151); }
}
/* interface (22/12, docs/34 F0): Clássica, Completa (padrão), Sob Medida (em breve), Retrô. A troca é ao vivo
   (brisa-interface trocar → SIGHUP no brisa-sessao): os apps abertos continuam. ids 160–163 */
static const char *IFC_ID[4] = {"classica", "completa", "sobmedida", "retro"};
static const char *IFC_NOME[4] = {N_("Clássica"), N_("Completa"), N_("Sob Medida"), N_("Retrô")};
static const char *IFC_DESC[4] = {N_("a mais simples e econômica (a tela inicial da BETA 0.6)"),
                                  N_("relógio grande, dock, cortina e Menu 3.0 (padrão)"),
                                  N_("leve e do seu jeito: blocos, cores e gestos"),
                                  N_("janelas como no computador: barra de tarefas e menu Iniciar")};
static int ifc_disp(int i) {
    if (i == 1) return 1;
    if (i == 2) return access("/usr/bin/brisa-sobmedida", X_OK) == 0;
    if (i == 3) return access("/usr/bin/icewm", X_OK) == 0 && access("/usr/bin/brisa-classica", X_OK) == 0;
    return access("/usr/bin/brisa-classica", X_OK) == 0;
}
static void secao_interface(void) {
    const char *a = conf_le("interface", "completa"); int at = 1;
    for (int i = 0; i < 4; i++) if (!strcmp(a, IFC_ID[i]) && ifc_disp(i)) at = i;
    grupo(_("INTERFACE"), 4);
    for (int i = 0; i < 4; i++) {
        double ry = linha(_(IFC_NOME[i]), _(IFC_DESC[i]));
        if (i == at) botao_dir_w(ry, _("✓ Em uso"), T.ok, 1, -1, 120, 0);
        else if (!ifc_disp(i)) botao_dir_w(ry, _("em breve"), T.texto2, 1, -1, 120, 0);
        else botao_dir_w(ry, _("Usar"), T.destaque, 0, 160 + i, 120, 0);
    }
    if (at == 0) {   /* 23/12 (Alan): personalização da Clássica; id 164 */
        grupo(_("BRISA CLÁSSICA"), 1);
        chave_lig(linha(_("Mostrar a hora na barra"), _("além do relógio grande da tela inicial")), conf_le_int("classica_hora_barra", 1), 164);
    }
}
static void luz_muda(const char *k, int passo, int def, int min, int max, int ciclo) {   /* C8: grava e aplica na hora */
    int x = conf_le_int(k, def) + passo;
    if (ciclo) { x %= ciclo; if (x < 0) x += ciclo; } else { if (x < min) x = min; if (x > max) x = max; }
    char b[16]; snprintf(b, sizeof b, "%d", x); conf_grava(k, b); est_executa("luz-noturna aplica");
}
static void secao_som(void) {
    char v[16]; int vo = volume_pct(0); snprintf(v, sizeof v, "%d%%", vo < 0 ? 0 : vo);
    grupo(NULL, 2);
    controle(linha(_("Volume"), _("os botões físicos + e − também ajustam")), v, 20, 21);
    botao_dir(linha(_("Testar o som"), _("toca um som curto no alto-falante")), _("Tocar teste"), T.destaque, 22);
}
/* barrinhas de sinal (0..4) */
static void barras_sinal(double x, double yb, int q, const char *cor) {
    for (int i = 0; i < 4; i++) { est_cor(cr, i < q ? cor : T.texto2, i < q ? 1 : 0.25); est_ret(cr, x + i * 6, yb - 4 - i * 3.5, 4, 4 + i * 3.5, 1); cairo_fill(cr); }
}
static void secao_wifi_redes(void) {
    if (procurando) { grupo_lh(_("REDES ENCONTRADAS"), 1, LH); double ry = linha(NULL, NULL);
        est_cor(cr, T.texto2, 1); est_texto(cr, _("Procurando redes..."), X_TXT(), ry + LH / 2 + 5, 14, 0, 0, 0); return; }
    if (!nredes) return;
    int n = nredes < 5 ? nredes : 5;
    grupo_lh(_("REDES ENCONTRADAS · toque para conectar"), n, 52);
    for (int i = 0; i < n; i++) {
        double ry = linha(NULL, NULL);
        est_cor(cr, T.texto, 1); double tw = est_texto(cr, rede[i], X_TXT(), ry + 31, 14, 1, 0, CW() - 220);
        if (eh_salva(rede[i])) {
            est_cor(cr, T.ok, T.escuro ? 0.28 : 0.14); est_ret(cr, X0() + 28 + tw, ry + 17, 52, 18, 9); cairo_fill(cr);
            est_cor(cr, T.ok, 1); est_texto(cr, _("salva"), X0() + 54 + tw, ry + 30, 10.5, 1, 1, 0);
        }
        int q = rede_sinal[i] > -55 ? 4 : rede_sinal[i] > -65 ? 3 : rede_sinal[i] > -75 ? 2 : 1;
        char sg[16]; snprintf(sg, sizeof sg, "%d dBm", rede_sinal[i]);
        est_cor(cr, T.texto2, 1); est_texto(cr, sg, XDIR() - 34, ry + 31, 11.5, 0, 2, 0);
        barras_sinal(XDIR() - 24, ry + 34, q, T.ok);
        zona(X0(), ry, CW(), 52, 70 + i);
    }
}
/* Brisa Wi-Fi (08/12): liga/desliga e economia pelo comando "wifi" (nunca iw aqui); detalhes vindos do vigia-wifi
   (/tmp/wifi-estado) e do sysfs (MAC e driver: leitura de arquivo, não fala com o módulo).
   15/12: a "Potência do sinal" saiu e a economia mudou: nem o rtl8xxxu (RTL8188EUS) nem o mt7601u implementam a
   potência de transmissão ou o power save do mac80211 (os "iw set" eram aceitos ou recusados sem efeito). A economia
   agora desliga o rádio com a tela apagada e a rede parada (ver /usr/bin/wifi). */
static void secao_wifi(void) {
    char ssid[96], ip[64], sinal[16], vel[16], estado[24];
    est_wifi("ssid", ssid, sizeof ssid); est_wifi("ip", ip, sizeof ip); est_wifi("estado", estado, sizeof estado);
    if (!est_wifi("sinal", sinal, sizeof sinal)) sinal[0] = 0;
    if (!est_wifi("vel", vel, sizeof vel)) vel[0] = 0;
    int ligado = conf_le_int("wifi_ligado", 1), livre = est_wifi_livre(), con = ligado && ssid[0] && livre;
    /* cartão de estado */
    est_cartao(cr, X0(), Y, CW(), 82, 0);
    est_cor(cr, con ? T.ok : "#8a9bb0", 1); cairo_arc(cr, X0() + 40, Y + 41, 24, 0, 2 * M_PI); cairo_fill(cr);
    est_glifo(cr, "wifi", X0() + 40, Y + 40, 26, "#ffffff", 1);
    est_cor(cr, T.texto, 1);
    int dorme = !strcmp(estado, "dormindo");   /* economia: o rádio volta sozinho ao acender a tela */
    est_texto(cr, !ligado ? _("Wi-Fi desligado") : !livre ? _("Reiniciando o módulo Wi-Fi...") : con ? ssid : dorme ? _("Religando o Wi-Fi...") : _("Desconectado"), X0() + 76, Y + 36, 17, 1, 0, CW() - 220);
    char l2[140]; int dbm = atoi(sinal);
    const char *q = !sinal[0] ? "" : dbm > -55 ? _("excelente") : dbm > -65 ? _("bom") : dbm > -75 ? _("fraco") : _("muito fraco");
    if (con && sinal[0]) snprintf(l2, sizeof l2, _("sinal %s dBm (%s)"), sinal, q);
    else if (con) snprintf(l2, sizeof l2, "%s", _("sinal —"));
    else snprintf(l2, sizeof l2, "%s", !ligado ? _("toque na chave abaixo para ligar") : !livre ? _("o resto do tablet segue normal")
                                     : dorme ? _("economia de energia: volta em alguns segundos") : _("toque em Procurar redes"));
    est_cor(cr, T.texto2, 1); est_texto(cr, l2, X0() + 76, Y + 58, 12, 0, 0, CW() - 220);
    if (con) { double bx = XDIR() - 116, by = Y + 22; est_pilula(cr, bx, by, 116, 38, _("Esquecer"), T.perigo, 1, 13.5); zona(bx - 4, by - 6, 124, 50, 31); }
    Y += 96;
    /* rádio */
    grupo(_("RÁDIO"), ligado ? 2 : 1);
    chave_lig(linha("Wi-Fi", ligado ? _("ligado") : _("desligado: economiza bateria")), ligado, 33);
    if (ligado)   /* 23/12: o ajuste mora em Energia e bateria */
        botao_dir_w(linha(_("Economia de energia"), conf_le_int("wifi_economia", 0) ? _("ligada: o rádio dorme com a tela apagada") : _("desligada")),
                    _("Energia ›"), T.destaque, 1, 175, 124, 0);
    if (!ligado) return;
    char r[48]; snprintf(r, sizeof r, _("Redes salvas (%d)"), nsalvas);
    const char *rot[] = {nredes ? _("Procurar de novo") : _("Procurar redes"), r}, *cor[] = {T.destaque, T.destaque};
    int ct[] = {0, 1}, id[] = {30, 32};
    botoes_largos(2, rot, cor, ct, id);
    secao_wifi_redes();
    /* detalhes */
    char mac[32] = "—", drv[64] = "—"; char lk[256];
    FILE *f = fopen("/sys/class/net/wlan0/address", "r"); if (f) { if (fgets(mac, sizeof mac, f)) mac[strcspn(mac, "\n")] = 0; fclose(f); }
    ssize_t n = readlink("/sys/class/net/wlan0/device/driver", lk, sizeof lk - 1);
    if (n > 0) { lk[n] = 0; const char *b = strrchr(lk, '/'); snprintf(drv, sizeof drv, "%s", b ? b + 1 : lk); }
    grupo_lh(_("DETALHES"), 5, 44);
    char v[64];
    info(_("Endereço IP"), con && ip[0] ? ip : "—");
    snprintf(v, sizeof v, "%s%s", vel[0] ? vel : "—", vel[0] ? " Mbit/s" : ""); info(_("Velocidade"), con ? v : "—");
    info(_("Potência"), _("fixa (o módulo não permite ajuste)"));
    info(_("Endereço MAC"), mac);
    snprintf(v, sizeof v, "%s", !strcmp(drv, "rtl8xxxu") ? "Realtek RTL8188EUS (rtl8xxxu)" : !strcmp(drv, "mt7601u") ? "MediaTek MT7601U" : drv);
    info(_("Módulo"), v);
    double ry = Y; botao_dir_w(ry - 8, _("Reiniciar o Wi-Fi"), T.destaque, 1, 37, 190, 0); Y += 48; if (Y > FIM) FIM = Y;
}
/* ---- endereço da loja (09/12): /mnt/sd/loja.conf vale por cima do /etc/loja.conf da imagem ---- */
static void loja_le(const char *arq, char *o, size_t n) {   /* última linha ESPELHOS="..." do arquivo */
    FILE *f = fopen(arq, "r"); char l[400]; if (!f) return;
    while (fgets(l, sizeof l, f)) if (!strncmp(l, "ESPELHOS=", 9)) {
        char *v = l + 9; v[strcspn(v, "\r\n")] = 0; size_t k = strlen(v);
        if (k >= 2 && v[0] == '"' && v[k - 1] == '"') { v[k - 1] = 0; v++; }
        snprintf(o, n, "%s", v);
    }
    fclose(f);
}
static void loja_atual(char *o, size_t n, int *proprio) {
    o[0] = 0; loja_le("/etc/loja.conf", o, n);
    *proprio = access("/mnt/sd/loja.conf", F_OK) == 0; if (*proprio) loja_le("/mnt/sd/loja.conf", o, n);
}
static void loja_salva(const char *v) {   /* o arquivo é lido pelo shell: só caracteres de endereço */
    char limpo[256]; size_t k = 0;
    for (const char *c = v; *c && k < sizeof limpo - 1; c++)
        if (isalnum((unsigned char)*c) || strchr(":/._-~%?=&+@ ", *c)) limpo[k++] = *c;
    limpo[k] = 0;
    FILE *f = fopen("/mnt/sd/loja.conf.n", "w"); if (!f) { snprintf(aviso, sizeof aviso, "%s", _("Não consegui gravar no cartão.")); return; }
    fprintf(f, "# Endereço da loja escolhido em Configurações → Sistema (vale por cima do /etc/loja.conf)\nESPELHOS=\"%s\"\n", limpo);
    fclose(f); rename("/mnt/sd/loja.conf.n", "/mnt/sd/loja.conf"); sync();
    est_executa("lojactl atualizar >/dev/null 2>&1");
    snprintf(aviso, sizeof aviso, "%s", _("Endereço da loja salvo. O catálogo está sendo baixado de novo."));
}
static void loja_testa(const char *v) {
    char u[256], cmd[400], r[32] = ""; snprintf(u, sizeof u, "%s", v); u[strcspn(u, " ")] = 0;
    if (!u[0]) { snprintf(aviso, sizeof aviso, "%s", _("Digite um endereço.")); return; }
    for (char *c = u; *c; c++) if (*c == '\'' || *c == '"' || *c == '`' || *c == '$' || *c == '\\') *c = '_';
    snprintf(cmd, sizeof cmd, "curl -s -L -m 8 -o /dev/null -w '%%{http_code}' '%s/loja.lista'", u);
    est_le_cmd(cmd, r, sizeof r, 10);
    if (!strcmp(r, "200")) snprintf(aviso, sizeof aviso, "%s", _("A loja respondeu: catálogo encontrado."));
    else if (!r[0] || !strcmp(r, "000")) snprintf(aviso, sizeof aviso, _("Sem resposta de %.120s (endereço ou rede)."), u);
    else snprintf(aviso, sizeof aviso, _("A loja respondeu %s: não há catálogo (loja.lista) nesse endereço."), r);
}
static void desenha_loja_campo(void) {
    est_cor(cr, "#000000", 0.45); cairo_paint(cr); zonas_limpa();
    double px = 40, pw = W - 80, py = 12, ph = 190;
    est_cartao(cr, px, py, pw, ph, 0);
    est_cor(cr, T.texto, 1); est_texto(cr, _("Endereço da loja"), px + 20, py + 32, 15, 1, 0, pw - 40);
    est_cor(cr, T.escuro ? "#0e151d" : "#eef3f8", 1); est_ret(cr, px + 20, py + 46, pw - 40, 46, 8); cairo_fill(cr);
    zona(px + 20, py + 46, pw - 40, 46, 83);
    char v[300]; size_t n = strlen(senha); const char *ini = n > 70 ? senha + n - 70 : senha;   /* mostra o fim (onde se digita) */
    snprintf(v, sizeof v, "%s%s▏", n > 70 ? "…" : "", ini);
    { char so[300]; snprintf(so, sizeof so, "%s", n > 70 ? v : senha); if (n > 70) { size_t k = strlen(so); if (k >= 3) so[k - 3] = 0; }
      est_mt_campo(cr, so, v, px + 32, py + 76, 14, pw - 60, py + 54, 30); }   /* seleção (Selecionar 2.1; >70: só tudo) */
    est_cor(cr, T.texto, 1); est_texto(cr, v, px + 32, py + 76, 14, 0, 0, pw - 60);
    est_cor(cr, T.texto2, 1);
    est_texto(cr, aviso[0] ? aviso : _("Vários endereços separados por espaço: vale o primeiro que responder."), px + 20, py + 112, 11.5, 0, 0, pw - 40);
    double by = py + 128, bw = (pw - 40 - 3 * 10) / 4;
    est_pilula(cr, px + 20, by, bw, 42, _("Cancelar"), "#8a9bb0", 1, 13.5); zona(px + 20, by - 4, bw, 50, 80);
    est_pilula(cr, px + 30 + bw, by, bw, 42, _("Padrão"), T.destaque, 1, 13.5); zona(px + 30 + bw, by - 4, bw, 50, 85);
    est_pilula(cr, px + 40 + 2 * bw, by, bw, 42, _("Testar"), T.destaque, 1, 13.5); zona(px + 40 + 2 * bw, by - 4, bw, 50, 87);
    est_pilula(cr, px + 50 + 3 * bw, by, bw, 42, _("Salvar"), T.ok, 0, 13.5); zona(px + 50 + 3 * bw, by - 4, bw, 50, 86);
}
static void abre_loja_campo(void) {
    int p; loja_atual(senha, sizeof senha, &p); campo_loja = 1; est_mt.tudo = 0; aviso[0] = 0; pedindo_senha = 1;
    if (d) { est_foca(d, win); est_executa("teclado mostrar"); }
}
/* janela de senha (no alto: o teclado virtual fica embaixo) */
static void desenha_senha(void) {
    if (campo_loja) { desenha_loja_campo(); return; }
    est_cor(cr, "#000000", 0.45); cairo_paint(cr); zonas_limpa();
    double px = 60, pw = W - 120, py = 16, ph = 170;
    est_cartao(cr, px, py, pw, ph, 0);
    char t[120]; snprintf(t, sizeof t, _("Senha da rede \"%s\":"), senha_ssid);
    est_cor(cr, T.texto, 1); est_texto(cr, t, px + 20, py + 32, 15, 1, 0, pw - 40);
    est_cor(cr, T.escuro ? "#0e151d" : "#eef3f8", 1); est_ret(cr, px + 20, py + 46, pw - 40, 46, 8); cairo_fill(cr);
    zona(px + 20, py + 46, pw - 40, 46, 83);   /* o campo: segurar o dedo = Colar/Selecionar tudo */
    char v[140]; size_t n = strlen(senha); if (n > 60) n = 60; memset(v, 0, sizeof v);
    for (size_t i = 0; i < n; i++) v[i] = '*';
    if (n) v[n - 1] = senha[strlen(senha) - 1];   /* mostra só o último caractere digitado */
    if (est_ver_senha) snprintf(v, sizeof v, "%.60s", senha);
    est_olho(cr, px + pw - 66, py + 49, 40); zona(px + pw - 66, py + 46, 46, 46, 84);   /* 👁 mostrar a senha */
    if (est_tem_senhas()) { est_chave(cr, px + pw - 114, py + 49, 40); zona(px + pw - 114, py + 46, 46, 46, 979); }   /* 🔑 do Senhas */
    { char v2[150]; snprintf(v2, sizeof v2, "%s▏", v); est_mt_campo(cr, v, v2, px + 32, py + 76, 17, pw - 160, py + 54, 30); }
    strcat(v, "▏"); est_cor(cr, T.texto, 1); est_texto(cr, v, px + 32, py + 76, 17, 0, 0, pw - 160);
    est_cor(cr, T.texto2, 1); est_texto(cr, _("Rede aberta: deixe em branco e toque em Conectar."), px + 20, py + 112, 11.5, 0, 0, pw - 40);
    est_botao(cr, px + 20, py + 120, 150, 42, _("Cancelar"), "#8a9bb0", 14); zona(px + 20, py + 120, 150, 42, 80);
    est_botao(cr, px + 190, py + 120, 130, 42, _("Teclado"), "#5b7894", 14); zona(px + 190, py + 120, 130, 42, 82);
    est_botao(cr, px + pw - 170, py + 120, 150, 42, _("Conectar"), T.ok, 14); zona(px + pw - 170, py + 120, 150, 42, 81);
}
/* Brisa Teclados (app da loja, 19/12): modelo escolhido aqui; "padrao" = svkbd do sistema */
static const char *TEC_ID[] = {"padrao", "completo", "numerico", "letras"};
static const char *TEC_NOME[] = {N_("Padrão"), N_("Completo"), N_("Numérico"), N_("Só letras")};
static const char *TEC_SUB[] = {N_("o teclado do sistema"), N_("QWERTY compacto: números, ç, Tab, Ctrl e setas"),
                                N_("teclas grandes: números e contas"), N_("menor; ?123 mostra números e símbolos")};
static int tec_instalado(void) { return access("/mnt/sd/loja/raiz/usr/bin/brisa-teclado", X_OK) == 0 || access("/usr/bin/brisa-teclado", X_OK) == 0; }
static int tec_atual(void) { const char *m = conf_le("teclado_modelo", "padrao"); for (int i = 0; i < 4; i++) if (!strcmp(m, TEC_ID[i])) return i; return 0; }
static void secao_toque(void) {
    int tec = tec_instalado();
    grupo(NULL, tec ? 5 : 4);
    botao_dir(linha(_("Calibrar o toque"), _("9 pontos; salvo no cartão SD")), _("Calibrar"), T.destaque, 40);
    botao_dir(linha(_("Teclado virtual"), _("mostrar ou esconder")), _("Teclado"), T.destaque, 41);
    if (tec) { int t = tec_atual(); botao_dir(linha(_("Modelo do teclado"), _(TEC_SUB[t])), _(TEC_NOME[t]), T.destaque, 120); }
    chave_lig(linha(_("Segurar o dedo"), _("copiar, colar, selecionar e menus de contexto")), conf_le_int("clique_longo", 1), 42);
    /* 23/12 (Alan): estacao.h est_toque_abre; vale para os apps abertos depois (o Menu relê no SIGHUP) */
    chave_lig(linha(_("Abrir com dois toques"), _("o 1º toque marca o item, o 2º abre (evita toques sem querer)")), conf_le_int("dois_toques", 1), 43);
}
/* fusos do Brasil (arquivos mantidos na imagem pelo post-fakeroot.sh) */
static const char *FUSO_ZONA[] = {"America/Noronha", "America/Sao_Paulo", "America/Manaus", "America/Rio_Branco", "UTC"};
static const char *FUSO_NOME[] = {"UTC−2 (Noronha)", N_("UTC−3 (Brasília)"), "UTC−4 (Amazonas)", "UTC−5 (Acre)", "UTC 0"};
#define NFUSO 5
static int fuso_atual(void) { const char *z = conf_le("fuso", "America/Sao_Paulo"); for (int i = 0; i < NFUSO; i++) if (!strcmp(z, FUSO_ZONA[i])) return i; return 1; }
static void aplica_fuso(int i) {
    char c[300]; conf_grava("fuso", FUSO_ZONA[i]);
    setenv("TZ", FUSO_ZONA[i], 1); tzset();   /* este app já mostra a hora nova */
    /* o lançador (relógio da barra) relê o fuso só ao iniciar: encerra ele e o vigia do .xinitrc o reabre em 2 s
       (08/12; antes este app abria outro lançador, o que com o vigia daria dois) */
    snprintf(c, sizeof c, "ln -sf /usr/share/zoneinfo/%s /etc/localtime; killall lancador", FUSO_ZONA[i]);
    est_executa(c);
}
static void secao_hora(void) {
    time_t t = time(NULL); struct tm *tm = localtime(&t); char s[64];
    static const char *dia[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"), N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
    static const char *mes[] = {N_("janeiro"), N_("fevereiro"), N_("março"), N_("abril"), N_("maio"), N_("junho"), N_("julho"), N_("agosto"), N_("setembro"), N_("outubro"), N_("novembro"), N_("dezembro")};
    est_cartao(cr, X0(), Y, CW(), 96, 0);
    strftime(s, sizeof s, "%H:%M", tm); est_cor(cr, T.texto, 1); est_texto(cr, s, X0() + 20, Y + 58, 46, 1, 0, 0);
    /* posicionais: em inglês a ordem muda ("Tuesday, December 15, 2026") */
    snprintf(s, sizeof s, _("%1$s, %2$d de %3$s de %4$d"), _(dia[tm->tm_wday]), tm->tm_mday, _(mes[tm->tm_mon]), tm->tm_year + 1900);
    est_cor(cr, T.texto2, 1); est_texto(cr, s, X0() + 22, Y + 82, 13, 0, 0, CW() - 40);
    Y += 110;
    grupo(NULL, 2);
    controle_w(linha(_("Fuso horário"), NULL), _(FUSO_NOME[fuso_atual()]), 52, 53, 236);
    botao_dir_w(linha(_("Acertar pela internet"), _("precisa do Wi-Fi; grava no relógio interno")), _("Sincronizar"), T.destaque, 0, 50, 140, 0);
}
/* ---- Apps padrão: navegador padrão (chave "navegador") e "Sempre abrir .x com" (abrir-com.conf) ---- */
/* 23/12: o Navegador do Brisa (Tela Remota, pelo servidor) primeiro: é o padrão quando instalado; os outros funcionam sem rede */
static const char *NAV_DESK[] = {"loja-tela", "netsurf", "loja-dillo", "loja-links-grafico", "loja-lynx"};
static const char *NAV_NOME[] = {N_("Navegador do Brisa (pelo servidor)"), "NetSurf", "Dillo", N_("Links (gráfico)"), N_("Lynx (texto)")};
#define NNAV 5
static char abr_ext[8][16], abr_cmd[8][120]; static int nabr;
static const char *abr_arq(void) { return access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/abrir-com.conf" : "/tmp/abrir-com.conf"; }
static void le_abrir_com(void) {
    nabr = 0; FILE *f = fopen(abr_arq(), "r"); char l[200];
    while (f && nabr < 8 && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; char *eq = strchr(l, '='); if (!eq) continue; *eq = 0;
        snprintf(abr_ext[nabr], 16, "%s", l); snprintf(abr_cmd[nabr], 120, "%s", eq + 1); nabr++;
    }
    if (f) fclose(f);
}
static void esquece_abrir_com(int i) {
    FILE *o = fopen("/tmp/abrir-com.novo", "w"); if (!o) return;
    for (int k = 0; k < nabr; k++) if (k != i) fprintf(o, "%s=%s\n", abr_ext[k], abr_cmd[k]);
    fclose(o); char c[200]; snprintf(c, sizeof c, "mv /tmp/abrir-com.novo %s", abr_arq()); est_sistema(c);
}
static void secao_padrao(void) {
    const char *atual = conf_le("navegador", ""); int idx[NNAV], n = 0;
    for (int i = 0; i < NNAV; i++) {
        char p[200]; snprintf(p, sizeof p, "/usr/share/applications/%s.desktop", NAV_DESK[i]);
        if (!access(p, F_OK)) idx[n++] = i;
    }
    grupo_lh(_("NAVEGADOR PADRÃO · o ícone \"Navegador\" e os atalhos de busca abrem este"), n, 50);
    if (!n) { double ry = linha(NULL, NULL); est_cor(cr, T.texto2, 1); est_texto(cr, _("Nenhum navegador instalado (Loja → Internet)."), X_TXT(), ry + 30, 13, 0, 0, CW() - 36); }
    for (int k = 0; k < n; k++) {
        int i = idx[k], sel = !strcmp(atual, NAV_DESK[i]) || (!atual[0] && k == 0);
        double ry = linha(_(NAV_NOME[i]), NULL), cx = XDIR() - 14, cy = ry + 25; pend_limite(cx - 16);
        if (sel) { est_cor(cr, T.ok, 1); cairo_arc(cr, cx, cy, 13, 0, 2 * M_PI); cairo_fill(cr); est_glifo(cr, "check", cx, cy, 15, "#ffffff", 1); }
        else { est_cor(cr, T.texto2, 0.6); cairo_set_line_width(cr, 2); cairo_arc(cr, cx, cy, 12, 0, 2 * M_PI); cairo_stroke(cr); }
        zona(X0(), ry, CW(), 50, 700 + i);
    }
    le_abrir_com();
    int m = nabr < 4 ? nabr : 4;
    grupo_lh(_("\"SEMPRE ABRIR COM\" · escolhidos no app Arquivos"), m, 50);
    if (!m) { double ry = linha(NULL, NULL); est_cor(cr, T.texto2, 1); est_texto(cr, _("Nenhum: o Arquivos usa o app padrão de cada tipo."), X_TXT(), ry + 30, 13, 0, 0, CW() - 36); }
    for (int i = 0; i < m; i++) {
        char t[160]; snprintf(t, sizeof t, ".%s → %s", abr_ext[i], abr_cmd[i]);
        double ry = linha(NULL, NULL);
        est_cor(cr, T.texto, 1); est_texto(cr, t, X_TXT(), ry + 30, 13, 0, 0, CW() - 170);
        botao_dir_w(ry, _("Esquecer"), T.perigo, 1, 750 + i, 116, 0);
    }
}
/* ---- Jogos: controle virtual por jogo (chave controle_<perfil>, padrão ligado; usada pelo "jogar") ---- */
static char jogo_perfil[10][48]; static int njogos;
static void le_jogos(void) {
    njogos = 0; DIR *dp = opendir("/usr/share/estacao/controles"); struct dirent *e;
    while (dp && (e = readdir(dp)) && njogos < 10) {
        char *ext = strstr(e->d_name, ".conf"); if (!ext || ext[5] || !strcmp(e->d_name, "padrao.conf")) continue;
        snprintf(jogo_perfil[njogos++], 48, "%.*s", (int)(ext - e->d_name), e->d_name);
    }
    if (dp) closedir(dp);
}
static void secao_jogos(void) {
    int tem = est_sistema("command -v controle >/dev/null 2>&1") == 0;
    est_cor(cr, T.texto2, 1);
    est_texto(cr, tem ? _("Abre junto com o jogo; o ✕ vermelho do controle fecha os dois.") :
                        _("Instale o app \"Controle virtual\" na Loja (categoria Jogos)."), X0() + 6, Y + 6, 12, 0, 0, CW());
    Y += 20;
    if (tem) { grupo(NULL, 1); botao_dir(linha(_("Controle virtual"), _("joystick, botões, tamanho e teclas por jogo")), _("Configurar"), T.destaque, 799); }
    le_jogos();
    int n = njogos < 6 ? njogos : 6;
    grupo(NULL, n);
    if (!n) { double ry = linha(NULL, NULL); est_cor(cr, T.texto2, 1); est_texto(cr, _("Nenhum jogo instalado."), X_TXT(), ry + 34, 13, 0, 0, 0); return; }
    for (int i = 0; i < n; i++) {
        char k[64]; snprintf(k, sizeof k, "controle_%s", jogo_perfil[i]);
        chave_lig(linha(jogo_perfil[i], _("usar o controle virtual")), tem && conf_le_int(k, 1), 800 + i);
    }
}
static void secao_sistema(void) {
    char v[160], s[96]; struct utsname u; uname(&u);
    FILE *f = fopen("/etc/estacao-versao", "r"); if (f) { if (!fgets(s, sizeof s, f)) s[0] = 0; fclose(f); s[strcspn(s, "\n")] = 0; } else snprintf(s, sizeof s, "?");
    grupo_lh(_("SOBRE"), 6, LHI);
    info(_("Versão"), s);
    info("Kernel", u.release);
    snprintf(v, sizeof v, "%d MHz (Cortex-A8)", le_int("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", 0) / 1000); info("CPU", v);
    long mt = 0, ma = 0; char l[128]; f = fopen("/proc/meminfo", "r");
    if (f) { while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &mt); sscanf(l, "MemAvailable: %ld", &ma); } fclose(f); }
    snprintf(v, sizeof v, _("%ld MB livres de %ld MB"), ma / 1024, mt / 1024); info(_("Memória"), v);
    struct statvfs sv; if (statvfs("/mnt/sd", &sv) == 0 && access("/mnt/sd/lost+found", F_OK) == 0) {
        snprintf(v, sizeof v, _("%ld MB livres de %ld MB"), (long)(sv.f_bavail * (double)sv.f_frsize / 1048576 + 0.5), (long)(sv.f_blocks * (double)sv.f_frsize / 1048576 + 0.5));
        info(_("Dados"), v); } else info(_("Dados"), _("não encontrado"));
    double up = 0; f = fopen("/proc/uptime", "r"); if (f) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
    snprintf(v, sizeof v, "%dh%02d", (int)up / 3600, ((int)up % 3600) / 60); info(_("Ligado há"), v);
    grupo(_("PREFERÊNCIAS"), 3);
    {   char la[256]; int prop; loja_atual(la, sizeof la, &prop); char sub[300];
        snprintf(sub, sizeof sub, prop ? "%s" : _("padrão: %s"), la[0] ? la : _("nenhum"));
        botao_dir_w(linha(_("Endereço da loja"), sub), _("Alterar"), T.destaque, 1, 88, 116, 0); }
    chave_lig(linha(_("Atualizar apps automaticamente"), _("no boot e a cada 6 h, pela Loja")), conf_le_int("loja_auto", 1), 62);
    /* 23/12: modo economia e Reiniciar/Desligar moraram aqui; agora ficam em Energia e bateria */
    botao_dir_w(linha(_("Energia e desligar"), _("modo economia, bateria, Reiniciar e Desligar")), _("Energia ›"), T.destaque, 1, 175, 124, 0);
}
/* ---- Atualizações do sistema pela rede (atualiza-sistema, A/B com seletor de boot, 29/11) ---- */
static char atu_msg[200]; static int atu_rodando, atu_pronta;
static void atu_ultimo_log(char *o, size_t n) {   /* última linha do log da instalação em andamento */
    o[0] = 0; FILE *f = fopen("/tmp/atualiza-sistema.log", "r"); char l[220];
    if (f) { while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; if (strlen(l) > 9) snprintf(o, n, "%s", l + 9); } fclose(f); }
}
static char atu_inst[200], atu_uso[200]; static int atu_cache, atu_kexec;   /* 08/12: lidos só ao entrar e depois das ações */
static void secao_atualizacao(void) {
    if (!atu_cache) {
        le_linha("cat /etc/estacao-instalacao 2>/dev/null || cat /etc/estacao-versao", atu_inst, sizeof atu_inst);
        le_linha("atualiza-sistema estado 2>/dev/null | sed -n 2p", atu_uso, sizeof atu_uso); atu_cache = 1;
        atu_kexec = access("/mnt/seletor/kexec-ok", F_OK) == 0;
    }
    if (atu_rodando) {
        char l[200]; atu_ultimo_log(l, sizeof l);
        if (access("/tmp/atualiza-sistema.fim", F_OK) == 0) {
            atu_rodando = 0; atu_pronta = strstr(l, "OK:") != NULL; atu_cache = 0;
            snprintf(atu_msg, sizeof atu_msg, "%s", l[0] ? l : _("terminou"));
        } else snprintf(atu_msg, sizeof atu_msg, _("Em andamento: %s"), l[0] ? l : _("começando..."));
    }
    /* 19/12 (retrato, rodada 2; pedido do Alan: "reestruture por completo"): cada dado numa linha própria, nada de
       nome + versão + build + data numa linha só (comia o rótulo e saía da tela) */
    char ver[96] = "", vert[48] = "", build[40] = "", quando[80] = "", ker[64] = "", lado[16] = "—", prox[16] = "—";
    {   FILE *f = fopen("/etc/estacao-versao", "r"); if (f) { if (!fgets(ver, sizeof ver, f)) ver[0] = 0; fclose(f); ver[strcspn(ver, "\n")] = 0; }
        char *pv = strstr(ver, " (vertente "); if (pv) { snprintf(vert, sizeof vert, "%s", pv + 11); vert[strcspn(vert, ")")] = 0; *pv = 0; }
        f = fopen("/etc/estacao-build", "r"); if (f) { if (!fgets(build, sizeof build, f)) build[0] = 0; fclose(f); build[strcspn(build, "\n")] = 0; }
        char *pq = strstr(atu_inst, "— "); if (pq) snprintf(quando, sizeof quando, "%s", pq + 4); else snprintf(quando, sizeof quando, "%s", _("gravada pelo cabo"));
        if (pq) { char *e = strstr(quando, " em "); char tmp[80]; if (e) { snprintf(tmp, sizeof tmp, "%s (%.*s)", e + 4, (int)(e - quando), quando); snprintf(quando, sizeof quando, "%s", tmp); } }
        char *a = strstr(atu_uso, "uso: sistema-"); if (a) { lado[0] = toupper((unsigned char)a[13]); lado[1] = 0; }
        char *b = strstr(atu_uso, "boot: sistema-"); if (b) { prox[0] = toupper((unsigned char)b[14]); prox[1] = 0; }
        struct utsname u; uname(&u); char *sp = strchr(u.version, ' ');
        snprintf(ker, sizeof ker, "%s %.*s", u.release, sp ? (int)(sp - u.version) : (int)strlen(u.version), u.version);
        if (atu_kexec) { size_t n = strlen(ker); snprintf(ker + n, sizeof ker - n, " · %s", _("pela rede")); } }
    grupo_lh(_("SISTEMA INSTALADO"), 6, LHI);
    info(_("Versão"), ver[0] ? ver : "?");
    info(_("Vertente"), vert[0] ? vert : "—");
    info("Build", build[0] ? build : "—");
    info(_("Instalado em"), quando);
    info("Kernel", ker);
    {   char v[64]; snprintf(v, sizeof v, _("%s (próximo boot: %s)"), lado, prox); info(_("Lado em uso"), v); }
    /* disponível: estado com quebra de linha (2–3 linhas), fonte legível */
    {   const char *m = atu_msg[0] ? atu_msg : _("Toque em \"Procurar atualização\" para ver se há versão nova.");
        /* 19/12: mede com folga (a 1ª linha sai em negrito, mais larga que a medida em normal) e fonte um pouco menor */
        char l[4][160]; double tam = W < 600 ? 12.5 : 13; int n = quebra(m, CW() - 64, tam, l, 4);
        est_cor(cr, T.texto2, 1); est_texto(cr, _("DISPONÍVEL"), X0() + 6, Y + 14, 11.5, 1, 0, CW()); Y += 22;
        double h = 24 + n * (tam + 6); est_cartao(cr, X0(), Y, CW(), h, 0);
        est_cor(cr, atu_rodando ? T.destaque : atu_pronta ? T.ok : T.texto, 1);
        for (int i = 0; i < n; i++) est_texto(cr, l[i], X_TXT(), Y + 14 + tam + i * (tam + 6), tam, 0, 0, 0);   /* 19/12: tudo em normal (o negrito vazava a caixa) */
        Y += h + 16; }
    /* botões: em retrato, um por linha (alvos largos); em paisagem, 2 × 2 */
    const char *rot[] = {_("Procurar atualização"), atu_rodando ? _("Instalando...") : _("Atualizar agora"),
                         confirma == 3 ? _("Toque de novo: reiniciar") : _("Reiniciar"), _("Voltar à anterior")};
    const char *cor[] = {T.destaque, atu_rodando ? "#8a9bb0" : T.ok, atu_pronta || confirma == 3 ? T.ok : "#5b7894", T.perigo};
    int ct[] = {1, 0, atu_pronta || confirma == 3 ? 0 : 1, 1}, id[] = {64, atu_rodando ? -1 : 65, 66, 67};
    if (W < 600) for (int i = 0; i < 4; i++) { est_pilula(cr, X0(), Y, CW(), 48, rot[i], cor[i], ct[i], 14.5); if (id[i] >= 0) zona(X0(), Y - 4, CW(), 56, id[i]); Y += 60; }
    else { botoes_largos(2, rot, cor, ct, id); botoes_largos(2, rot + 2, cor + 2, ct + 2, id + 2); }
    /* opções */
    grupo(_("OPÇÕES"), 1);
    chave_lig(linha(_("Atualizar apps automaticamente"), _("no boot e a cada 6 h, pela Loja")), conf_le_int("loja_auto", 1), 62);
    est_cor(cr, T.texto2, 1);
    Y += 4 + paragrafo(_("A versão nova vai para o lado livre (A ou B) e a atual fica guardada. Se a nova não ligar, o tablet volta sozinho para a anterior depois de 3 tentativas. Para atualizar, a bateria precisa estar acima de 60%. Seus dados não são tocados."),
                       X0() + 6, Y + 8, CW() - 12, 12.5, 6);
    Y += 12; if (Y > FIM) FIM = Y;
}
/* ---- USB (24/12, A14 "modos de conexão USB", como no Android): usb-modo carga|arquivos|rede|hid ---- */
static const char *USB_M[4] = {"carga", "arquivos", "rede", "hid"};
static const char *USB_R[4] = {N_("Carregar"), N_("Arquivos"), N_("Rede"), N_("Teclado e touchpad")};
static const char *USB_S[4] = {N_("só carrega; o console de emergência continua"),
                               N_("MTP: pasta pessoal e cartão, sem desmontar nada (sem a rede do cabo)"),
                               N_("console + rede 192.168.7.2 (SSH e atualizações pelo cabo)"),
                               N_("o tablet vira o teclado e o touchpad do computador")};
static char usb_modo[24]; static int usb_con;
static void usb_le(void) {   /* sem processos: arquivos do usb-modo e do UDC */
    usb_modo[0] = 0; usb_con = 0; char s[32]; FILE *f = fopen("/tmp/usb-modo", "r");
    if (f) { if (fgets(usb_modo, sizeof usb_modo, f)) usb_modo[strcspn(usb_modo, "\n")] = 0; fclose(f); }
    if ((f = fopen("/sys/class/udc/musb-hdrc.1.auto/state", "r"))) { if (fgets(s, sizeof s, f)) usb_con = !strncmp(s, "configured", 10); fclose(f); }
}
static void secao_usb(void) {
    usb_le(); int k = -1; for (int i = 0; i < 4; i++) if (!strcmp(usb_modo, USB_M[i])) k = i;
    grupo_lh(_("AGORA"), 2, LHI);
    info(_("Modo"), k >= 0 ? _(USB_R[k]) : _("desligado"));
    info(_("Computador"), usb_con ? _("conectado") : _("não conectado (ou só o carregador)"));
    grupo(_("USAR O CABO PARA"), 4);
    for (int i = 0; i < 4; i++)
        botao_dir(linha(_(USB_R[i]), _(USB_S[i])), i == k ? _("Em uso") : _("Usar"), i == k ? T.ok : T.destaque, 180 + i);
    grupo(_("OPÇÕES"), 3);
    chave_lig(linha(_("Avisar ao conectar no computador"), _("pergunta o modo; a escolha vira o padrão")), conf_le_int("usb_avisar", 1), 184);
    chave_lig(linha(_("Internet do computador pelo cabo"), _("reserva quando não há Wi-Fi (o PC precisa compartilhar a conexão)")), conf_le_int("usb_internet", 0), 185);
    botao_dir(linha(_("Teclado e touchpad"), _("app para controlar o computador")), _("Abrir"), T.destaque, 186);
    est_cor(cr, T.texto2, 1);
    Y += 4 + paragrafo(_("O modo escolhido fica como padrão e volta sozinho quando o cabo é ligado num computador. O tablet sempre liga no modo Rede; o console de emergência (ttyACM0 no PC) fica em todos os modos."),
                       X0() + 6, Y + 8, CW() - 12, 12.5, 4);
    Y += 12; if (Y > FIM) FIM = Y;
}
/* estado para o teste automático (só com CONF_ESTADO; texto-util.h): seção, rolagem, bateria e as zonas */
static int sec_redesenhos;   /* 24/12: desenhos pelo ciclo de 2 s (estado do teste SA_*) */
static void publica(void) {
    if (!tu_estado_abre("CONF_ESTADO")) return;
    int ox = 0, oy = 0; Window filho;
    if (d && win) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &filho);
    fprintf(tu_est_f, "sec=%s\nsec_n=%d\nrol=%d\nrol_max=%d\nW=%d\nH=%d\norigem=%d %d\naviso=%s\nconfirma=%d\n",
            SECOES[sec], sec, rol, rol_max, W, H, ox, oy, aviso, confirma);
    fprintf(tu_est_f, "redesenhos_ciclo=%d\n", sec_redesenhos);
    if (sec == S_ENERGIA)
        fprintf(tu_est_f, "bat_ok=%d\nbat_real=%d\nbat_carr=%d\nbat_tomada=%d\nest_fonte=%d\nest_txt=%s\nnpontos=%d\nnreg=%ld\n",
                bat.ok, bat.real, bat.carr, bat.tomada, bat_est_fonte, bat_est_txt, nbp, bat_nreg);
    tu_estado_fecha();
}
/* assinatura barata do que a seção Energia mostra (redesenha só se mudar; senão a cada 60 s) */
static long energia_assinatura(void) {
    bat_agora();
    return bat.axp * 1000L + bat.carr * 100 + bat.cheia * 10 + bat.tomada + (access("/tmp/nao-hibernar", F_OK) == 0) * 7 + brilho_pct(0) * 100000L;
}
static long en_ult; static time_t en_t_ult;   /* o que a seção Energia mostrou por último (redesenho só se mudar) */
/* 24/12: assinatura barata (sem processo) do que as OUTRAS seções mostram e muda sozinho. Antes o ciclo de 2 s redesenhava
   a tela toda em Sistema, Wi-Fi, Toque, Hora, Apps padrão, Jogos e Atualizações (16–21 tiques a cada 10 s no A13, medição
   de 23/12); agora redesenha só quando muda: Sistema = minuto do "Ligado há" (RAM livre e MHz da CPU ficam os do último
   desenho, relidos a cada minuto: o MHz sobe com o próprio desenho e a RAM oscila); Hora = minuto; Wi-Fi = o /tmp/wifi-estado;
   Atualizações = log/fim da instalação; as demais não mudam sozinhas (0). Testes: SA_* do energia-teste. */
static unsigned long sec_ult; static int sec_ult_n = -1;
static unsigned long sec_assinatura(void) {
    unsigned long h = 5381; FILE *f;
    switch (sec) {
    case S_SISTEMA: {   /* só o minuto do "Ligado há": memória e MHz são relidos junto (a RAM em faixas ainda oscilava, 24/12) */
        double up = 0;
        if ((f = fopen("/proc/uptime", "r"))) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
        return (unsigned long)(up / 60); }
    case S_HORA: return (unsigned long)(time(NULL) / 60);
    case S_WIFI: {   /* o vigia-wifi regrava sinal/vel a cada 10 s: vale estado, rede, IP e a FAIXA do sinal (excelente/bom/
                        fraco/muito fraco); o número em dBm é relido uma vez por minuto */
        char b[256] = ""; size_t n = 0;
        if ((f = fopen("/tmp/wifi-estado", "r"))) { n = fread(b, 1, sizeof b - 1, f); fclose(f); } b[n] = 0;
        for (char *l = b; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
            if (!strncmp(l, "sinal=", 6)) { int dbm = atoi(l + 6); h = h * 33 + (dbm > -55 ? 1 : dbm > -65 ? 2 : dbm > -75 ? 3 : 4); continue; }
            if (!strncmp(l, "vel=", 4)) continue;
            for (char *c = l; *c && *c != '\n'; c++) h = h * 33 + (unsigned char)*c;
        }
        return h * 31 + (unsigned long)(time(NULL) / 60); }
    case S_ATU: {
        struct stat st; if (!atu_rodando) return 1;
        h = stat("/tmp/atualiza-sistema.log", &st) == 0 ? (unsigned long)st.st_size * 31 + (unsigned long)st.st_mtime : 0;
        return h * 2 + (access("/tmp/atualiza-sistema.fim", F_OK) == 0); }
    case S_USB: {   /* modo e cabo (o vigia/aviso pode trocar com a tela aberta) */
        char m[24] = "", st[32] = ""; FILE *u;
        if ((u = fopen("/tmp/usb-modo", "r"))) { if (!fgets(m, sizeof m, u)) m[0] = 0; fclose(u); }
        if ((u = fopen("/sys/class/udc/musb-hdrc.1.auto/state", "r"))) { if (!fgets(st, sizeof st, u)) st[0] = 0; fclose(u); }
        for (char *c = m; *c; c++) h = h * 33 + (unsigned char)*c;
        for (char *c = st; *c; c++) h = h * 33 + (unsigned char)*c;
        return h; }
    default: return 0;
    }
}
static void desenha(void) {
    if (sec == S_ENERGIA) { en_ult = energia_assinatura(); en_t_ult = time(NULL); }
    else { sec_ult = sec_assinatura(); sec_ult_n = sec; }
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    if (idioma_confere() && d) est_janela_app(d, win, _("Configurações"), "configuracoes");   /* idioma trocado: título novo */
    est_fundo(cr, W, H);
    Y = TOPO + 8 - rol; FIM = 0;
    cabecalho_secao();
    switch (sec) { case S_TELA: secao_tela(); break; case S_ENERGIA: secao_energia(); break; case S_SOM: secao_som(); break;
                   case S_WIFI: secao_wifi(); break; case S_TOQUE: secao_toque(); break; case S_HORA: secao_hora(); break;
                   case S_PADRAO: secao_padrao(); break; case S_JOGOS: secao_jogos(); break; case S_ATU: secao_atualizacao(); break; case S_USB: secao_usb(); break;
                   default: secao_sistema(); }
    pend_desenha();
    if (Y > FIM) FIM = Y;
    rol_max = (int)(FIM + rol - H + 6); if (rol_max < 0) rol_max = 0;
    if (rol > rol_max) { rol = rol_max; cairo_pattern_destroy(cairo_pop_group(cr)); desenha(); return; }   /* conteúdo encolheu */
    if (vendo_salvas) { desenha_salvas(); cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d); return; }
    if (escolhendo_fundo) { desenha_seletor_fundo(); cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d); return; }
    if (pedindo_senha) { desenha_senha(); est_mt_desenha(cr, W, H); cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d); return; }
    /* indicador de rolagem */
    if (rol_max > 0) {
        double area = H - 16, alt = area * (H / (double)(H + rol_max)); if (alt < 30) alt = 30;
        est_cor(cr, T.texto2, 0.35); est_ret(cr, W - 7, 8 + (area - alt) * rol / (double)rol_max, 4, alt, 2); cairo_fill(cr);
    }
    /* aviso: pílula escura no rodapé do conteúdo */
    if (aviso[0]) {
        cairo_select_font_face(cr, "DejaVu Sans", 0, 0); cairo_set_font_size(cr, 12.5 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(cr, aviso, &te);
        double aw = te.x_advance + 36; if (aw > CW()) aw = CW(); double ax = X0() + (CW() - aw) / 2, ay = H - 52;
        est_cor(cr, "#0b1219", 0.88); est_ret(cr, ax, ay, aw, 38, 19); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_texto(cr, aviso, ax + aw / 2, ay + 24, 12.5, 0, 1, aw - 24);
    }
    /* coluna lateral */
    est_lateral(cr, 0, TOPO, ESQ, H - TOPO, 1);   /* cor lateral + divisa (padrão) / lista branca afundada (Clássica) */
    for (int i = 0; i < NSEC; i++) {
        double cy = TOPO + 8 + i * CAT_H;
        est_item_lateral(cr, 8, cy, ESQ - 16, CAT_H - 6, i == sec, SEC_ICO[i], SEC_COR[i], ESQ < 100 ? "" : _(SECOES[i]), -1, 0);
        zona(0, cy, ESQ, CAT_H, 1000 + i);   /* 23/12: zona contínua (10 seções em 418 px) */
    }
    publica();
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static int toque(int z) {   /* devolve 1 para sair */
    if (est_mt.aberto) { est_mt_toque(z, d, win, senha, sizeof senha); return 0; }
    if (z == 83) return 0;
    if (z == 84) { est_ver_senha = !est_ver_senha; return 0; }
    if (z == 979) { if (est_senha_do_cofre(d, win, senha, sizeof senha)) est_mt.tudo = 0; return 0; }
    if (z != 60 && z != 61 && z != 66) confirma = 0;
    if (z == 1) return 1;
    if (z >= 1000) { sec = z - 1000; aviso[0] = 0; rol = 0; atu_cache = 0; if (sec == S_WIFI) carrega_salvas(); if (sec == S_ENERGIA) bat_curva(1); return 0; }
    if (z >= 180 && z <= 186) {   /* USB (24/12): troca ao vivo; a escolha vira o padrão */
        char c[200];
        if (z <= 183) { snprintf(c, sizeof c, "usb-modo %s > /tmp/usb-modo-conf.log 2>&1; usb-modo padrao %s", USB_M[z - 180], USB_M[z - 180]);
                        snprintf(aviso, sizeof aviso, _("Cabo USB: %s"), _(USB_R[z - 180])); est_sistema(c);
                        if (z == 183) est_executa("touchpad-pc"); }
        else if (z == 184) conf_grava("usb_avisar", conf_le_int("usb_avisar", 1) ? "0" : "1");
        else if (z == 185) { snprintf(c, sizeof c, "usb-modo internet %d", conf_le_int("usb_internet", 0) ? 0 : 1); est_sistema(c); }
        else est_executa("touchpad-pc");
        return 0;
    }
    if (z == 175) { sec = S_ENERGIA; aviso[0] = 0; rol = 0; bat_curva(1); return 0; }   /* atalhos de Tela, Wi-Fi e Sistema */
    int s = conf_le_int("standby", 30), k = 0; while (k < 5 && STANDBY[k] != s) k++;
    switch (z) {
    case 10: brilho_pct(-1); break;
    case 11: brilho_pct(1); break;
    case 12: if (k > 0) aplica_standby(STANDBY[k - 1]); break;
    case 13: if (k < 5) aplica_standby(STANDBY[k + 1]); break;
    case 14: conf_grava("tema", T.escuro ? "claro" : "escuro"); est_executa("aplicar-tema");
             snprintf(aviso, sizeof aviso, "%s", _("Navegador e Editor mudam de tema na próxima vez que o tablet ligar.")); break;
    case 130: case 131:   /* orientação (A3, 19/12): o gira-tela reinicia lançador/barra; esta janela é redimensionada pelo WM */
        if ((z == 131) == (strcmp(conf_le("tela_rotacao", "normal"), "normal") != 0)) break;
        est_executa(z == 131 ? "gira-tela direita" : "gira-tela normal"); break;
    case 24: case 25: {   /* idioma (15/12, docs/19): grava, recarrega aqui na hora e avisa o resto da sessão */
        const char *novo = z == 25 ? "en" : "pt";
        if (!strcmp(idioma_atual(), novo)) break;
        conf_grava("idioma", novo); est_executa("aplicar-idioma");
        if (idioma_confere() && d) est_janela_app(d, win, _("Configurações"), "configuracoes");
        snprintf(aviso, sizeof aviso, "%s", _("Idioma trocado. Programas de outros fabricantes continuam em inglês."));
        break; }
    case 140: luz_muda("luz_modo", -1, 0, 0, 0, 3); break;
    case 141: luz_muda("luz_modo", 1, 0, 0, 0, 3); break;
    case 142: luz_muda("luz_inicio", -30, 1200, 0, 0, 1440); break;
    case 143: luz_muda("luz_inicio", 30, 1200, 0, 0, 1440); break;
    case 144: luz_muda("luz_fim", -30, 360, 0, 0, 1440); break;
    case 145: luz_muda("luz_fim", 30, 360, 0, 0, 1440); break;
    case 146: luz_muda("luz_forca", -10, 50, 10, 100, 0); break;
    case 147: luz_muda("luz_forca", 10, 50, 10, 100, 0); break;
    case 148: luz_muda("luz_brilho", -10, 0, 0, 100, 0); break;
    case 149: luz_muda("luz_brilho", 10, 0, 0, 100, 0); break;
    case 150: est_executa(access("/root/.estacao/pin", F_OK) == 0 ? "bloqueio-tela --remover" : "bloqueio-tela --definir"); break;
    case 151: est_executa("bloqueio-tela --definir"); break;
    case 152: conf_grava("tela_entrada", strcmp(conf_le("tela_entrada", "0"), "0") ? "0" : "1"); break;
    case 164: conf_grava("classica_hora_barra", conf_le_int("classica_hora_barra", 1) ? "0" : "1"); est_executa("killall -q -HUP brisa-classica"); break;
    case 160: case 161: case 162: case 163: {   /* interface (docs/34): grava já (a tela mostra na hora) e troca ao vivo */
        char c[64]; conf_grava("interface", IFC_ID[z - 160]); snprintf(c, sizeof c, "brisa-interface trocar %s", IFC_ID[z - 160]); est_executa(c); break; }
    case 15: abre_seletor_fundo(); break;
    case 17: muda_fonte(-1); break;
    case 18: muda_fonte(1); break;
    case 16: unlink("/root/.fundo"); unlink("/root/.fundo.retrato"); avisa_lancador(); break;
    case 950: escolhendo_fundo = 0; break;
    case 952: if (fundo_pag > 0) fundo_pag--; break;
    case 953: if (fundo_pag + 1 < fundo_paginas()) fundo_pag++; break;
    case 951: escolhendo_fundo = 0; unlink("/root/.fundo"); unlink("/root/.fundo.retrato"); avisa_lancador(); snprintf(aviso, sizeof aviso, "%s", _("Papel de parede removido.")); break;
    case 900: case 901: case 902: case 903: case 904: case 905: case 906: case 907: {
        int i = fundo_pag * 8 + (z - 900); if (i >= nfundos) break;
        char cmd[1500], q[640], qr[660], rp[320]; const char *p = fundo_arq[i];
        aspas_sh(p, q, sizeof q); retrato_de(p, rp, sizeof rp);
        if (strcmp(rp, p) && access(rp, R_OK) == 0) { aspas_sh(rp, qr, sizeof qr); snprintf(cmd, sizeof cmd, "cp %s /root/.fundo && cp %s /root/.fundo.retrato", q, qr); }
        else snprintf(cmd, sizeof cmd, "cp %s /root/.fundo && rm -f /root/.fundo.retrato", q);
        escolhendo_fundo = 0;
        if (est_sistema(cmd) == 0) { avisa_lancador(); const char *cr0 = credito_fundo(p);
            if (cr0[0]) snprintf(aviso, sizeof aviso, _("Papel de parede definido. Crédito: %s"), cr0);
            else snprintf(aviso, sizeof aviso, "%s", _("Papel de parede definido.")); }
        else snprintf(aviso, sizeof aviso, "%s", _("Não consegui copiar a imagem."));
        break; }
    case 20: volume_pct(-5); break;
    case 21: volume_pct(5); break;
    case 22: est_executa("aplay -q /usr/share/estacao/teste-som.wav"); break;
    case 30: procurando = 1; desenha(); procura_redes(); procurando = 0; break;
    case 31: { char ss[96]; est_wifi("ssid", ss, sizeof ss);
               if (ss[0]) { wifi_cmd("esquecer", ss); snprintf(aviso, sizeof aviso, _("Rede %s esquecida."), ss); } } break;
    case 32: carrega_salvas(); vendo_salvas = 1; break;
    case 33: { int lig = !conf_le_int("wifi_ligado", 1);   /* grava aqui (a tela já reflete) e o "wifi" aplica */
             conf_grava("wifi_ligado", lig ? "1" : "0"); est_executa(lig ? "wifi liga" : "wifi desliga");
             snprintf(aviso, sizeof aviso, "%s", lig ? _("Ligando o Wi-Fi...") : _("Wi-Fi desligado.")); break; }
    case 36: { int e = !conf_le_int("wifi_economia", 0); conf_grava("wifi_economia", e ? "1" : "0");
             char c[32]; snprintf(c, sizeof c, "wifi economia %d", e); est_executa(c);
             snprintf(aviso, sizeof aviso, "%s", e ? _("Economia ligada: com a tela apagada o Wi-Fi desliga e volta ao acender.")
                                                   : _("Economia desligada: o Wi-Fi fica sempre ligado.")); break; }
    case 37: est_executa("vigia-wifi --reinicia"); snprintf(aviso, sizeof aviso, "%s", _("Reiniciando o módulo Wi-Fi...")); break;
    case 959: vendo_salvas = 0; break;
    case 960: case 961: case 962: case 963: case 964: case 965:
        if (z - 960 < nsalvas) { char ss[64]; snprintf(ss, sizeof ss, "%s", salva[z - 960]); wifi_cmd("esquecer", ss); snprintf(aviso, sizeof aviso, _("Rede %s esquecida."), ss); } break;
    case 70: case 71: case 72: case 73: case 74:
        if (eh_salva(rede[z - 70])) {   /* rede salva: conecta direto, sem pedir a senha de novo */
            char ss[64]; snprintf(ss, sizeof ss, "%s", rede[z - 70]); wifi_cmd("preferir", ss);
            snprintf(aviso, sizeof aviso, _("Conectando em %s (rede salva)..."), ss); break;
        }
        snprintf(senha_ssid, sizeof senha_ssid, "%s", rede[z - 70]); senha[0] = 0; est_mt.tudo = 0; est_ver_senha = 0; pedindo_senha = 1; est_foca(d, win); est_executa("teclado mostrar"); break;
    case 80: pedindo_senha = 0; campo_loja = 0; aviso[0] = 0; est_executa("teclado esconder"); break;
    case 85: unlink("/mnt/sd/loja.conf"); sync(); { int p; loja_atual(senha, sizeof senha, &p); }
             est_executa("lojactl atualizar >/dev/null 2>&1"); snprintf(aviso, sizeof aviso, "%s", _("De volta ao endereço padrão do sistema.")); break;
    case 86: loja_salva(senha); pedindo_senha = 0; campo_loja = 0; est_executa("teclado esconder"); break;
    case 87: snprintf(aviso, sizeof aviso, "%s", _("Testando...")); desenha(); loja_testa(senha); break;
    case 88: abre_loja_campo(); break;
    case 81: pedindo_senha = 0; est_executa("teclado esconder"); conecta(senha_ssid, senha); memset(senha, 0, sizeof senha); break;
    case 82: est_executa("teclado"); break;
    case 799: est_executa("controle --config"); break;
    case 800: case 801: case 802: case 803: case 804: case 805: {
        le_jogos(); if (z - 800 >= njogos) break;
        char k[64]; snprintf(k, sizeof k, "controle_%s", jogo_perfil[z - 800]);
        conf_grava(k, conf_le_int(k, 1) ? "0" : "1"); break; }
    case 700: case 701: case 702: case 703: case 704:
        conf_grava("navegador", NAV_DESK[z - 700]); snprintf(aviso, sizeof aviso, _("Navegador padrão: %s"), _(NAV_NOME[z - 700])); break;
    case 750: case 751: case 752: case 753:
        le_abrir_com(); if (z - 750 < nabr) { snprintf(aviso, sizeof aviso, _(".%s volta ao app padrão."), abr_ext[z - 750]); esquece_abrir_com(z - 750); } break;
    case 40: est_executa("calibra-toque"); return 1;
    case 41: est_executa("teclado"); return 1;
    case 120: conf_grava("teclado_modelo", TEC_ID[(tec_atual() + 1) % 4]); est_executa("teclado fechar"); break;   /* o próximo abre no modelo novo */
    case 43: conf_grava("dois_toques", conf_le_int("dois_toques", 1) ? "0" : "1"); est_executa("killall -q -HUP menu-iniciar lancador"); break;   /* a Loja sai no SIGHUP: lê ao abrir; 24/12: o lançador relê no SIGHUP, a Clássica pelo mtime do estacao.conf (≤ 10 s) */
    case 42: conf_grava("clique_longo", conf_le_int("clique_longo", 1) ? "0" : "1"); est_executa("killall -HUP brisa-texto"); break;
    case 50: snprintf(aviso, sizeof aviso, "%s", _("Sincronizando a hora...")); est_executa("hora-internet"); break;
    case 52: { int f = fuso_atual(); if (f > 0) aplica_fuso(f - 1); break; }
    case 53: { int f = fuso_atual(); if (f < NFUSO - 1) aplica_fuso(f + 1); break; }
    case 60: if (confirma == 1) { est_executa("sync; reboot"); return 1; } confirma = 1; break;
    case 64: { char r[200]; atu_cache = 0; snprintf(atu_msg, sizeof atu_msg, "%s", _("procurando no NAS...")); desenha();
               le_linha("atualiza-sistema verificar 2>&1 | tail -1", r, sizeof r); snprintf(atu_msg, sizeof atu_msg, "%s", r); } break;
    case 65: unlink("/tmp/atualiza-sistema.fim"); unlink("/tmp/atualiza-sistema.log");
             est_executa("atualiza-sistema instalar > /tmp/atualiza-sistema.out 2>&1; touch /tmp/atualiza-sistema.fim");
             atu_rodando = 1; atu_pronta = 0; atu_cache = 0; snprintf(atu_msg, sizeof atu_msg, _("Em andamento: %s"), _("começando...")); break;
    case 66: if (confirma == 3) { est_executa("sync; reboot"); return 1; } confirma = 3; break;
    case 67: { char r[200]; atu_cache = 0; le_linha("atualiza-sistema voltar 2>&1 | tail -1", r, sizeof r); snprintf(atu_msg, sizeof atu_msg, "%s", r); } break;
    case 62: conf_grava("loja_auto", conf_le_int("loja_auto", 1) ? "0" : "1"); break;
    case 63: conf_grava("economia", conf_le_int("economia", 0) ? "0" : "1"); est_executa("energia acesa"); break;
    case 170: case 171: {   /* aviso de bateria baixa (lido pelo guarda-bateria a cada 5 min) */
        int av = conf_le_int("bateria_aviso", 10), k = 0; while (k < 3 && AVISOS[k] < av) k++;
        k += z == 171 ? 1 : -1; if (k < 0) k = 0; if (k > 3) k = 3;
        char b[8]; snprintf(b, sizeof b, "%d", AVISOS[k]); conf_grava("bateria_aviso", b); break; }
    case 172: manter_acesa(access("/tmp/nao-hibernar", F_OK) != 0); usleep(150000); break;
    case 61: if (confirma == 2) { est_executa("desligar"); return 1; } confirma = 2; break;
    }
    return 0;
}
int main(int argc, char **argv) {
    if (getenv("CONF_PNG")) {   /* pré-visualização sem X: CONF_PNG=saida.png [CONF_SEC=n] [CONF_ROL=px] */
        W = getenv("CONF_W") ? atoi(getenv("CONF_W")) : 800; H = getenv("CONF_H") ? atoi(getenv("CONF_H")) : 414;   /* retrato: 480x734 */
        tema_carrega(); idioma_inicia("configuracoes"); sec = getenv("CONF_SEC") ? atoi(getenv("CONF_SEC")) : 0;
        rol = getenv("CONF_ROL") ? atoi(getenv("CONF_ROL")) : 0; if (getenv("CONF_AVISO")) snprintf(aviso, sizeof aviso, "%s", getenv("CONF_AVISO"));
        if (getenv("CONF_LOJA")) { abre_loja_campo(); if (getenv("CONF_AVISO")) snprintf(aviso, sizeof aviso, "%s", getenv("CONF_AVISO")); }
        if (getenv("CONF_SELETOR")) { abre_seletor_fundo(); fundo_pag = atoi(getenv("CONF_SELETOR")); }   /* 23/12: seletor de fundo, página n */
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); desenha();
        cairo_surface_write_to_png(sup, getenv("CONF_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega(); idioma_inicia("configuracoes");   /* antes de qualquer desenho (lição de 08/12) */
    if (est_ja_aberto(d, "configuracoes")) return 0;   /* já aberto: traz para a frente */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    int abrir_loja = 0;
    if (argc > 1 && !strcasecmp(argv[1], "wifi")) sec = S_WIFI;
    else if (argc > 1 && (!strcasecmp(argv[1], "energia") || !strcasecmp(argv[1], "bateria"))) sec = S_ENERGIA;   /* 23/12: cortina, menu */
    else if (argc > 1 && !strcasecmp(argv[1], "loja")) { for (int i = 0; i < NSEC; i++) if (!strcmp(SECOES[i], "Sistema")) sec = i; abrir_loja = 1; }
    else if (argc > 1 && !strcasecmp(argv[1], "fundos")) { sec = 0; abre_seletor_fundo(); }   /* 23/12: direto no seletor (loja, testes) */
    else if (argc > 1) for (int i = 0; i < NSEC; i++) if (!strcasecmp(argv[1], SECOES[i]) || (argv[1][0] && !strncasecmp(argv[1], SECOES[i], 3))) sec = i;
    carrega_salvas();   /* redes Wi-Fi salvas (para marcar na lista) */
    tema_carrega();
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Configurações"), "configuracoes");   /* maximizada abaixo da barra de status */
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    signal(SIGCHLD, SIG_IGN);
    if (abrir_loja) abre_loja_campo();   /* "configuracoes loja" (botão ⚙ da Loja) */
    if (getenv("EST_CHAVE_ESTADO")) { snprintf(senha_ssid, sizeof senha_ssid, "teste-chave"); senha[0] = 0; pedindo_senha = 1; }   /* teste da chave (chave-teste); nada conecta sem tocar em Conectar */
    int alvo = -1, px = 0, py = 0, rol0 = 0, apertado = 0, arrastou = 0; XEvent e;
    for (;;) {
        while (!XPending(d)) {   /* atualiza a cada 2 s (Wi-Fi, hora, memória) */
            fd_set fsd; FD_ZERO(&fsd); FD_SET(ConnectionNumber(d), &fsd); struct timeval tv = {2, 0};
            if (select(ConnectionNumber(d) + 1, &fsd, NULL, NULL, &tv) != 0 || sec == S_TELA || sec == S_SOM || apertado) continue;
            if (sec == S_ENERGIA) {   /* 23/12: só quando a bateria/tela mudou (ou a cada 60 s, curva e estimativa) */
                static int vez; if (++vez % 5) continue;   /* a cada 10 s: ler o AXP é I2C (custa CPU de sistema) */
                long a = energia_assinatura(); time_t ag = time(NULL);
                if (a == en_ult && ag - en_t_ult < 60) continue;
            } else {   /* 24/12: só redesenha se o que a seção mostra mudou (conferido a cada 10 s, como a Energia) */
                static int vez2; if (++vez2 % 5) continue;
                if (sec_ult_n == sec && sec_assinatura() == sec_ult) continue;
            }
            sec_redesenhos++; desenha();
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress && pedindo_senha) {   /* digitando a senha */
            char b[16] = ""; KeySym k; int n = est_lookup(&e.xkey, b, sizeof b - 1, &k); b[n > 0 ? n : 0] = 0;
            if (est_tecla_colar(&e.xkey)) est_mt_cola(d, win, senha, sizeof senha);   /* tecla "Colar" */
            else if (k == XK_BackSpace && est_mt_substitui(senha)) { }
            else if (k == XK_Return || k == XK_KP_Enter) { toque(campo_loja ? 86 : 81); }
            else if (k == XK_Escape) toque(80);
            else if (k == XK_BackSpace) { size_t l = strlen(senha); while (l && (senha[l - 1] & 0xC0) == 0x80) l--; if (l) senha[l - 1] = 0; }   /* UTF-8 (22/12) */
            else if (n > 0 && (unsigned char)b[0] >= 32 && strlen(senha) + n < sizeof senha - 1) { est_mt_substitui(senha); strcat(senha, b); }
            desenha();
        } else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) break;
        else if (e.type == ButtonPress && e.xbutton.button == 3 && pedindo_senha && !est_mt.aberto && zona_em(e.xbutton.x, e.xbutton.y) == 83) {
            est_mt_abre(e.xbutton.x, e.xbutton.y, !campo_loja || strlen(senha) > 70); desenha(); alvo = -2;   /* segurar o dedo no campo da senha */
        }
        else if (e.type == ButtonPress && e.xbutton.button == 1) {
            if (est_mt_aperta(e.xbutton.x, e.xbutton.y)) { alvo = -2; continue; }   /* arrastou uma alça da seleção */
            alvo = zona_em(e.xbutton.x, e.xbutton.y); px = e.xbutton.x; py = e.xbutton.y; rol0 = rol; apertado = 1; arrastou = 0;
            est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d);
        }
        else if (e.type == MotionNotify && apertado) {   /* arrastar o conteúdo = rolar (sem janelas por cima) */
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (px > ESQ && !vendo_salvas && !escolhendo_fundo && !pedindo_senha && rol_max > 0 && (arrastou || abs(dy) > 12)) {
                arrastou = 1; rol = rol0 - dy; if (rol < 0) rol = 0; if (rol > rol_max) rol = rol_max; desenha();
            }
        }
        else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            apertado = 0;
            if (arrastou) { arrastou = 0; alvo = -1; desenha(); continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo == -2) { alvo = -1; continue; }   /* soltar o dedo depois de abrir o menu */
            if (est_mt.aberto && (z != alvo || z < 0)) { est_mt.aberto = est_mt.tudo = 0; }
            else if (z >= 0 && z == alvo) { if (toque(z)) break; }
            desenha();   /* tira o realce do toque */
        }
    }
    return 0;
}
