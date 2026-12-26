/*
 * configuracoes 1.0: todas as configurações da Estação A13 num lugar só (tela cheia, toque).
 * Seções: Tela, Som, Wi-Fi, Toque e teclado, Data e hora, Sistema.
 * Grava em /mnt/sd/estacao.conf (estacao.h) e nos arquivos que o sistema já usa
 * (/mnt/sd/brilho, standby-tela). Avisa o lançador (SIGHUP) quando muda tema/fundo.
 * 3.4 (26/12, "o menu está lento, toques fantasmas"): quadro montado numa imagem do app e subido de uma vez (o X gastava
 *   233 ms/quadro no glamor), rolagem por imagem alta, cartões recortados, entrada pelo relógio do X (segurar, toque velho,
 *   movimentos seguidos), volume sem popen; Tela inicial com rascunho + barra Desfazer/Aplicar (grava e avisa a casca 1 vez).
 * 3.3 (25/12 noite, docs/36 §24): Tela inicial com lista suspensa (est_lista_*) em «Abrir o Menu em» e «Nomes dos apps»;
 *     barra em chips com ícone, segurar e arrastar muda ordem e zona (duas divisórias; barra_* + barra_ordem); ícones do
 *     dock arrastáveis (est_dock_ordem). Toque curto e parado liga/desliga; no arrasto só a caixa é redesenhada.
 * 2.0 (08/12): visual da Loja 3.0 — coluna lateral com ícones, cabeçalho da seção, linhas agrupadas em cartões
 * (chaves, −/+ em pílula, botões em pílula) e rolagem vertical; Atualizações sem processos a cada 2 s (cache).
 * 2.1 (15/12): textos traduzíveis (idioma.h, catálogo em ../idiomas/; docs/19-idiomas.md) e a linha
 * "Idioma / Language" em Tela → Aparência (grava idioma= e roda aplicar-idioma; a tela troca ao vivo).
 * 2.2 (23/12, pedido do Alan "Energia e bateria num lugar só"): seção nova com o estado da bateria no topo (%, carregando,
 * estimativa pela curva /root/.estacao/bateria.csv ou pela corrente, curva das últimas 24 h) e os ajustes que estavam
 * espalhados: aviso de bateria baixa, brilho, apagar a tela, manter acesa, modo economia (CPU), economia do Wi-Fi,
 * Reiniciar/Desligar. Tela, Wi-Fi e Sistema ficam com uma linha "… → Energia e bateria" (nenhum ajuste duplicado);
 * a cortina (segurar Economia/Café) abre "configuracoes energia". Estado para o teste com CONF_ESTADO.
 * 3.0 (24/12, docs/36 F2/F2b, aprovada pelo Alan): 10 categorias (Wi-Fi e rede, Energia e bateria, Tela, Aparência,
 * Tela inicial, Som, Toque e teclado, Segurança, Apps, Sistema) numa tabela só (SEC[]), "uma casa por ajuste" (nos
 * outros lugares só um link "… ›"), âncoras (configuracoes <seção>#<âncora>; o link rola até a linha e a realça 1,2 s),
 * "Mais opções ▾" recolhido, cartões que crescem com o texto (push_group), texto pelo est_rotulo/est_quebra (abrevia
 * pelo curtos.txt antes de cortar), alvos ≥ 36 px e ≥ 56 px na faixa física de baixo (est_faixa_baixo; soltar a até
 * 24 px conta como toque ali). F2b: "Ajustando: <interface>" em Aparência e Tela inicial (chave@<interface>),
 * "Replicar para…" e a migração única (conf3=1). Mesmas chaves de antes; aliases antigos da linha de comando valem.
 * 3.2 (25/12, docs/36 §23, retorno do Alan): sem o seletor "Ajustando" (vale sempre a interface em uso) e "Usar estes ajustes
 * também em…" no lugar; estilo dos apps em cartões-miniatura; Tela inicial nova: prévia que é mapa (toque leva à seção),
 * chaves da barra (ordem padrão da interface), dock com posição/tamanho segmentados e os ícones reais, grade em
 * miniaturas + "Personalizar ›", cortina com "Editar cortina ›" (página própria; o ✎ da cortina abre nela).
 * 3.1 (24/12, docs/36 F5): busca (🔍 no cabeçalho ou digitar; ~75 entradas pt/en com sinônimos → sec_vai com realce) e os
 * estilos lidos dos temas instalados (pacote "Temas" da Loja; sem ele, "Mais estilos na Loja ›").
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
#include <fcntl.h>
#include <sys/file.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"
#include "busca.h"
#include "cortina.h"

#define TOPO 0   /* sem cabeçalho próprio: título e ✕ na barra do Matchbox */
#define ESQ (W < 600 ? EST_M.lateral_ret : EST_M.lateral)   /* C98 23/12: medidas do tema (padrão 66/200). Retrato (480 px, A3 19/12): coluna lateral só com ícones */
/* 3.0 (24/12): uma tabela só no lugar dos 5 vetores paralelos (docs/36 §6.1); o id é o nome na linha de comando e no teste */
typedef struct { const char *id, *nome, *ico, *cor, *desc; void (*fn)(void); } Secao;
static void secao_wifi(void), secao_energia(void), secao_tela(void), secao_aparencia(void), secao_inicio(void), secao_som(void),
            secao_toque(void), secao_seguranca(void), secao_apps(void), secao_sistema(void);
static const Secao SEC[] = {
    {"wifi", N_("Wi-Fi e rede"), "wifi", "#2d6cdf", N_("Redes sem fio, cabo USB como rede e servidores"), secao_wifi},
    {"energia", N_("Energia e bateria"), "energia", "#3fa34d", N_("Bateria, brilho, tela apagada, economia e desligar"), secao_energia},
    {"tela", N_("Tela"), "sol", "#e0a32e", N_("Orientação e luz noturna"), secao_tela},
    {"aparencia", N_("Aparência"), "imagem", "#c2410c", N_("Interface, estilo, modo escuro, texto e papel de parede"), secao_aparencia},
    {"inicio", N_("Tela inicial"), "casa", "#0f8b8d", N_("O que cada interface mostra na tela inicial"), secao_inicio},
    {"som", N_("Som"), "som", "#d94f8a", N_("Volume, teste do alto-falante e alarme"), secao_som},
    {"toque", N_("Toque e teclado"), "mao", "#16a394", N_("Dois toques, toque longo, calibração e teclado"), secao_toque},
    {"seguranca", N_("Segurança"), "escudo", "#b45309", N_("PIN, tela de entrada e nome do tablet"), secao_seguranca},
    {"apps", N_("Apps"), "grade", "#e07a2e", N_("Apps padrão, Loja, jogos e ajustes dos apps"), secao_apps},
    {"sistema", N_("Sistema"), "chip", "#5b7894", N_("Atualizações, idioma e hora, cabo USB e sobre"), secao_sistema},
};
#define NSEC 10
enum { S_WIFI, S_ENERGIA, S_TELA, S_APAR, S_INICIO, S_SOM, S_TOQUE, S_SEG, S_APPS, S_SISTEMA };
static int rol, rol_max;   /* rolagem do conteúdo (arrastar o dedo) */
static int sec;
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
/* 26/12 (fluidez): o quadro é desenhado NO APP (sup = imagem W×H, pixman) e só a parte que mudou sobe para a janela
   (xsup/xcr, uma imagem por quadro). Antes cada linha, texto e cartão ia ao X como pedido Render, e o glamor do Mali-400
   levava 100–230 ms de X por quadro (medido 26/12: Tela inicial 233 ms de X + 65 ms do app = 3 q/s na rolagem). */
static cairo_surface_t *xsup; static cairo_t *xcr;
static double up_soma, up_ult; static int up_n; static long up_px;   /* subida das imagens (ms) */
static cairo_surface_t *alto, *fundo_img; static int alto_ok, alto_h, alto_w, alto_montagens, rol_quadros;   /* rolagem (desenha_rolagem) */
static void apresenta(double x, double y, double w, double h) {
    cairo_surface_flush(sup);
    if (!xcr) return;   /* CONF_PNG: a própria imagem é a saída */
    struct timespec t0_; clock_gettime(CLOCK_MONOTONIC, &t0_);
    cairo_save(xcr); cairo_rectangle(xcr, floor(x), floor(y), ceil(w) + 1, ceil(h) + 1); cairo_clip(xcr);
    cairo_set_operator(xcr, CAIRO_OPERATOR_SOURCE); cairo_set_source_surface(xcr, sup, 0, 0); cairo_paint(xcr); cairo_restore(xcr);
    cairo_surface_flush(xsup);
    if (d) XSync(d, False);   /* espera o X pôr na tela: o próximo quadro só sai depois (sem fila de quadros atrasados) */
    struct timespec t1_; clock_gettime(CLOCK_MONOTONIC, &t1_); double ms = (t1_.tv_sec - t0_.tv_sec) * 1000.0 + (t1_.tv_nsec - t0_.tv_nsec) / 1e6;
    up_soma += ms; up_n++; up_ult = ms; up_px += (long)(w * h);
}
static int pf_passes; static double ev_t0, ult_rel_ms, ult_ap_ms, ult_toque_ms; static int ult_desenhos0; static int ev_tipo; static long ult_rel_idade;
static int g_estourou, g_refaz, g_k, g_lin;   /* 26/12: cartões com mais linhas que o recorte (o quadro é refeito uma vez) */
static short g_prev[NSEC][96];   /* linhas que cada cartão (pela ordem na seção) usou no último quadro */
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
static double agora_s(void);
static int volume_pct(int delta) {
    /* 23/12: pelo comando "volume" (ponto único: só ele grava /root/.estacao/volume, que o S96audio restaura no boot) */
    char c[96]; int v = -1;
    if (delta) snprintf(c, sizeof c, "VOLUME_SEM_AVISO=1 volume %+d 2>/dev/null", delta);
    else snprintf(c, sizeof c, "volume 2>/dev/null");
    /* 26/12: a seção Som lia o volume com um popen A CADA QUADRO (~50 ms no A13); agora guarda por 3 s (e o que o +/− devolve) */
    static int vc = -1; static double vt; double ag = agora_s();
    if (!delta && vc >= 0 && ag - vt < 3) return vc;
    if (!delta) {   /* o volume guardado pelo próprio "volume" (sem processo); o popen só se não houver o arquivo */
        const char *va = getenv("VOLUME_ARQ"); FILE *f = fopen(va && *va ? va : "/root/.estacao/volume", "r");
        if (f) { int x = -1; if (fscanf(f, "%d", &x) != 1) x = -1; fclose(f); if (x >= 0 && x <= 100) { vc = x; vt = ag; return x; } } }
    FILE *p = popen(c, "r"); if (p) { if (fscanf(p, "%d", &v) != 1) v = -1; pclose(p); }
    if (v >= 0) { vc = v; vt = ag; }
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
static int campo_loja;   /* 09/12: a janela de texto serve também para o endereço da loja (pedindo_senha && campo_loja); 3.0: 2 = nome do tablet */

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
#define LH (W < 600 ? EST_M.linha_ret : EST_M.linha)     /* C98: do tema (padrão 74/58; crescem com o texto, F1). Linha com controle; retrato (19/12): mais alta, o subtítulo quebra em até 3 linhas */
#define LHI EST_M.linha_info    /* linha de informação (padrão 40) */
static double Y, G0, GLH, FIM; static int GI, GN;
static void pend_desenha(void);
static double X0(void) { return ESQ + EST_M.margem; }
static double CW(void) { return W - ESQ - 2 * EST_M.margem; }
static double XDIR(void) { return X0() + CW() - EST_M.pad; }
static double X_TXT(void) { return X0() + EST_M.pad + 4; }   /* texto dentro do cartão (padrão X0 + 18) */   /* borda direita dos controles */
static double EF(void) { return EST_FONTE > 1 ? EST_FONTE : 1; }   /* fator das posições do texto (as linhas só crescem) */
/* ---- 3.0: toque e a faixa física de baixo (docs/36 §3.1 item 6) ----
 * OX/OY = origem da janela na tela (XTranslateCoordinates; nas prévias, a janela encostada embaixo). zt() é o zona()
 * das Configurações: na faixa de baixo o alvo cresce até 56 px na direção física do dedo (altura; com a tela girada,
 * a largura). */
static int OX, OY;
static int lado_girado(void) { const char *r = getenv("EST_ROTACAO"); if (!r || !*r) r = EST_ROTACAO; return !strcmp(r, "direita") || !strcmp(r, "esquerda"); }
static int na_faixa(double x, double y) { return est_faixa_baixo((int)(OX + x), (int)(OY + y)); }
static void zt(double x, double y, double w, double h, int id) {
    if (na_faixa(x + w / 2, y + h / 2) || na_faixa(x + w / 2, y + h - 1) || na_faixa(x + w - 1, y + h / 2)) {
        if (!lado_girado()) { if (h < EST_ALVO_BAIXO) { y -= (EST_ALVO_BAIXO - h) / 2; h = EST_ALVO_BAIXO; } }
        else if (w < EST_ALVO_BAIXO) { x -= (EST_ALVO_BAIXO - w) / 2; w = EST_ALVO_BAIXO; }
    }
    zona(x, y, w, h, id);
}
/* ---- 3.0: âncoras, links e "Mais opções" (docs/36 §6.1) ---- */
#define MAXANC 40
static struct { char n[24]; double y; } ANC[MAXANC]; static int nanc;   /* y no conteúdo (sem a rolagem) */
static char anc_pend[24], anc_realce[24]; static double realce_ate; static int realce_prox, anc_tentou;
static double agora_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void ancora(const char *n) {
    if (nanc < MAXANC) { snprintf(ANC[nanc].n, sizeof ANC[0].n, "%s", n); ANC[nanc++].y = Y + rol; }
    if (anc_realce[0] && !strcmp(anc_realce, n)) realce_prox = 1;   /* a próxima linha desenhada fica realçada */
}
#define MAXLNK 24
static struct { int sec; char anc[24], cmd[120]; } LNK[MAXLNK]; static int nlnk;
static int ini_pers, ed_cortina;   /* 3.2: grade "Personalizar ›" aberto; página "Editar cortina" (zeram ao trocar de seção) */
static int mais;   /* "Mais opções ▾" aberto: só na memória, fecha ao trocar de seção (não grava estado) */
static int sec_ini(int s);   /* entra na seção (lê o que ela precisa) */
static void sec_vai_limpa(void);   /* 3.3: fecha a lista suspensa e larga o arrasto */
static void sec_vai(int s, const char *anc) {
    sec = s; rol = 0; aviso[0] = 0; mais = 0; confirma = 0; anc_tentou = 0; ini_pers = 0; sec_vai_limpa();
    ed_cortina = s == S_INICIO && anc && (!strcmp(anc, "editar_cortina") || !strcmp(anc, "cortina_add"));   /* 3.2: o ✎ da cortina abre a página de editar */
    snprintf(anc_pend, sizeof anc_pend, "%s", anc ? anc : ""); sec_ini(s);
}
static void busca_lupa(double cx, double cy, double r, const char *cor);
static void cabecalho_secao(void) {
    double ic = EST_M.cab_ic, p = EST_M.cab_pad, ef = EF();   /* C98: medidas do tema (padrão ícone 42, recuo 10, fontes 19/12, 68 px) */
    est_cor(cr, SEC[sec].cor, 1); est_ret(cr, X0(), Y + p, ic, ic, 12); cairo_fill(cr);
    est_glifo(cr, SEC[sec].ico, X0() + ic / 2, Y + p + ic / 2, 24 * ic / 42, "#ffffff", 1);
    double ty = ef > 1 ? Y + p + EST_M.titulo * ef * 0.95 : Y + p + ic / 2 - 2, dy = ef > 1 ? ty + EST_M.desc * ef * 1.4 : Y + p + ic - 4;
    {   /* F5: 🔍 da busca, no canto do cabeçalho (rola com o conteúdo; alvo 48 px) */
        double bx = X0() + CW() - 48, by = Y + p + ic / 2 - 24;
        est_cor(cr, T.cartao, 1); est_ret(cr, bx + 4, by + 4, 40, 40, 20); cairo_fill(cr);
        busca_lupa(bx + 24, by + 24, 11, T.texto2); zt(bx, by, 48, 48, 1400);
    }
    est_cor(cr, T.texto, 1); est_rotulo(cr, _(SEC[sec].nome), X0() + ic + 14, ty, CW() - ic - 30 - 52, EST_M.titulo, 1, 0);
    est_cor(cr, T.texto2, 1);
    {   /* descrição: uma linha; se não couber, duas (o cabeçalho cresce com o texto) */
        char dl[2][160]; int n = est_quebra(cr, _(SEC[sec].desc), CW() - ic - 30 - 52, EST_M.desc, 0, dl, 2);
        if (n < 2) est_rotulo(cr, _(SEC[sec].desc), X0() + ic + 14, dy, CW() - ic - 30 - 52, EST_M.desc, 0, 0);
        else { double ly = (EST_M.desc + 3) * EST_FONTE; if (ef <= 1) dy -= 6;
               for (int i = 0; i < 2; i++) est_texto(cr, dl[i], X0() + ic + 14, dy + i * ly, EST_M.desc, 0, 0, 0);
               if (dy + ly + 6 > Y + EST_M.cab_h) Y += dy + ly + 6 - (Y + EST_M.cab_h); }
    }
    Y += EST_M.cab_h;
}
/* Cartão que cresce (§6.2): o grupo desenha as linhas num push_group e o cartão entra por baixo no grupo_fecha, com a
   altura das linhas que de fato vieram (o n do grupo() é só a reserva). Quem desenha fora de cartão chama grupo_fecha()
   (botoes_largos, texto_solto, mais_opcoes, cartões de estado). */
static int g_aberto;
static int linha_sem_div;   /* 3.2: grades de chips/cartões sem o fio entre as fileiras */
static void grupo_fecha(void) {
    pend_desenha();
    if (!g_aberto) return;
    g_aberto = 0; int n = GI > 0 ? GI : 1;
    if (g_k < 96) g_prev[sec][g_k] = (short)GI;
    if (GI > g_lin) { g_estourou++; g_refaz = 1; }
    g_k++;
    est_cartao_fim_em(cr, X0(), G0, CW(), n * GLH, 0);
    Y = G0 + n * GLH + EST_M.espaco; if (Y > FIM) FIM = Y;
}
static void grupo_lh(const char *titulo, int n, double lh) {
    grupo_fecha(); linha_sem_div = 0;
    if (titulo) { est_cor(cr, T.texto2, 1); est_rotulo(cr, titulo, X0() + 6, Y + EST_M.grupo_h - 8, CW() - 6, EST_M.grupo, 1, 0); Y += EST_M.grupo_h; }
    if (n < 1) n = 1;
    G0 = Y; GI = 0; GN = n; GLH = lh; g_aberto = 1;
    g_lin = n; if (g_k < 96 && g_prev[sec][g_k] > g_lin) g_lin = g_prev[sec][g_k];
    est_cartao_ini_em(cr, X0(), G0, CW(), g_lin * lh);   /* 26/12: grupo recortado no cartão (linhas previstas ou as do último quadro) */
    Y += n * lh + EST_M.espaco; if (Y > FIM) FIM = Y;
}
static void grupo(const char *titulo, int n) { grupo_lh(titulo, n, LH); }
static void grupo_a(const char *anc, const char *titulo, int n) { grupo_fecha(); ancora(anc); grupo(titulo, n); }
/* próxima linha do grupo: rótulo (e subtítulo); devolve o y do topo da linha */
/* Texto da linha (19/12, retrato rodada 2): desenhado só depois do controle da linha, até a borda esquerda dele
   (pend_lim). 3.0: título pelo est_rotulo (inteiro → curta → encolhe até 0,85× → "…"), subtítulo pelo est_quebra. */
static struct { char t[160], sub[320]; double ry, lim; int on; } PL;
static int quebra(const char *s, double maxw, double tam, char out[][160], int maxl) { return est_quebra(cr, s, maxw, tam, 0, out, maxl); }
static void pend_desenha(void) {
    if (!PL.on) return;
    PL.on = 0;
    double x = X_TXT(), maxw = PL.lim - x - 12; if (maxw < 60) maxw = 60;
    double fs = W < 600 ? EST_M.sub + 0.5 : EST_M.sub, fr = EST_M.rotulo, ef = EST_FONTE;   /* C98: fontes do tema (padrão 11,5 e 14,5) */
    char sl[3][160]; int nl = PL.sub[0] ? quebra(PL.sub, maxw, fs, sl, GLH / EF() >= 70 ? 3 : 2) : 0;
    double lh = (W < 600 ? EST_M.sub + 3.5 : EST_M.sub + 2.5) * ef, bloco = (fr + 3.5) * ef + nl * lh, top = PL.ry + (GLH - bloco) / 2 - (nl ? 2 : 0);
    est_cor(cr, T.texto, 1);
    est_rotulo(cr, PL.t, x, nl ? top + (fr + 0.5) * ef : PL.ry + GLH / 2 + 5 * ef, maxw, fr, 1, 0);
    est_cor(cr, T.texto2, 1);
    for (int i = 0; i < nl; i++) est_texto(cr, sl[i], x, top + (fr + 3.5 + EST_M.sub + 1.5) * ef + i * lh, fs, 0, 0, 0);
}
static void pend_limite(double x) { if (PL.on && x < PL.lim) PL.lim = x; }   /* chamado pelos controles da linha */
static double linha(const char *t, const char *sub) {
    pend_desenha();
    double ry = G0 + GI * GLH;
    if (GI > 0 && !linha_sem_div) { est_cor(cr, T.texto2, 0.18); cairo_rectangle(cr, X0() + 16, ry, CW() - 32, 1); cairo_fill(cr); }
    if (realce_prox) { realce_prox = 0; est_cor(cr, T.destaque, T.escuro ? 0.30 : 0.16); est_ret(cr, X0() + 4, ry + 3, CW() - 8, GLH - 6, 10); cairo_fill(cr); }
    GI++;
    if (t) { snprintf(PL.t, sizeof PL.t, "%s", t); snprintf(PL.sub, sizeof PL.sub, "%s", sub ? sub : ""); PL.ry = ry; PL.lim = X0() + CW(); PL.on = 1; }
    return ry;
}
static double linha_a(const char *anc, const char *t, const char *sub) { pend_desenha(); double y0 = Y; Y = G0 + GI * GLH; ancora(anc); Y = y0; return linha(t, sub); }
/* texto que encolhe até o piso, abrevia e depois corta com "…" (3.0: est_rotulo; o "min" antigo virou o piso de 0,85×) */
static double texto_corta(const char *s, double x, double y, double tam, int negrito, int alinh, double maxw, double min) {
    (void)min; return est_rotulo(cr, s, x, y, maxw, tam, negrito, alinh);
}
/* linha de informação: chave à esquerda, valor à direita */
static void info(const char *k, const char *v) {
    double ry = linha(NULL, NULL), ef = EST_FONTE;
    double fi = EST_M.rotulo - 1.5;   /* C98: fonte do tema (padrão 13) */
    est_cor(cr, T.texto2, 1); double kw = texto_corta(k, X_TXT(), ry + GLH / 2 + 5 * ef, fi, 0, 0, 150 * EF(), fi - 1);
    double mw = CW() - 36 - kw - 18;
    double vw = est_mede(cr, v, fi, 1);
    est_cor(cr, T.texto, 1);
    if (vw <= mw) { texto_corta(v, XDIR(), ry + GLH / 2 + 5 * ef, fi, 1, 2, mw, fi - 1.5); return; }
    /* 19/12: não cabe → quebra em 2 linhas alinhadas à direita (antes cortava com "…": "Instalado em") */
    char l[2][160]; int n;
    const char *par = strstr(v, " (");
    if (par) {   /* 19/12: o que está entre parênteses vai inteiro para a linha de baixo ("Instalado em") */
        snprintf(l[0], sizeof l[0], "%.*s", (int)(par - v), v); snprintf(l[1], sizeof l[1], "%s", par + 1); n = 2;
    } else n = est_quebra(cr, v, mw - 14, fi - 1, 1, l, 2);
    double y0 = ry + GLH / 2 + 5 * ef - (n - 1) * 8 * ef;
    for (int i = 0; i < n; i++) texto_corta(l[i], XDIR(), y0 + i * 16 * ef, fi - 1, 1, 2, mw, fi - 2.5);
}
/* parágrafo com quebra de linha (até maxl linhas); devolve a altura usada */
static double paragrafo(const char *s, double x, double y, double maxw, double tam, int maxl) {
    char l[8][160]; if (maxl > 8) maxl = 8; int n = quebra(s, maxw, tam, l, maxl);
    for (int i = 0; i < n; i++) est_texto(cr, l[i], x, y + i * (tam + 5) * EST_FONTE, tam, 0, 0, 0);
    return n * (tam + 5) * EST_FONTE;
}
/* texto fora de cartão (explicações): fecha o grupo antes */
static void texto_solto(const char *s, int maxl) {
    grupo_fecha(); est_cor(cr, T.texto2, 1);
    Y += 4 + paragrafo(s, X0() + 6, Y + 8, CW() - 12, 12.5, maxl); Y += 12; if (Y > FIM) FIM = Y;
}
/* − valor + em pílula (ids id_menos, id_mais); sw = largura total */
static void controle_w(double ry, const char *val, int id_menos, int id_mais, double sw) {
    sw *= EST_M.botao_f;   /* C98: largura do tema (padrão × 1) */
    double x = XDIR() - sw, cy = ry + GLH / 2; pend_limite(x);
    est_ajuste(cr, x, XDIR(), cy, sw, val);   /* pílula − valor + (padrão) / campo com botões em relevo (Clássica) */
    zt(x - 6, ry + 2, 50, GLH - 4, id_menos); zt(XDIR() - 44, ry + 2, 50, GLH - 4, id_mais);
}
static void controle(double ry, const char *val, int id_menos, int id_mais) { controle_w(ry, val, id_menos, id_mais, 176); }
static void chave_lig(double ry, int ligado, int id) {
    double x = XDIR() - 54, cy = ry + GLH / 2; pend_limite(x);
    est_interruptor(cr, x, cy, ligado);   /* deslizante (padrão) / caixa de marcar (Clássica) */
    zt(x - 30, ry + 2, 90, GLH - 4, id);
}
/* botão em pílula alinhado à direita da linha; dx = recuo extra (dois botões na mesma linha) */
static void botao_dir_w(double ry, const char *rot, const char *cor, int contorno, int id, double w, double dx) {
    /* retrato (W < 600, 19/12): pílulas 20% mais estreitas (altura e zona de toque iguais), senão duas pílulas
       (Idioma, Orientação, Papel de parede) cobriam o rótulo da linha */
    double f = (W < 600 ? 0.8 : 1) * EST_M.botao_f, bh = EST_M.botao_h; w *= f; dx *= f;   /* C98: altura e largura do tema (padrão 38, × 1) */
    double x = XDIR() - w - dx, y = ry + (GLH - bh) / 2; pend_limite(x);
    est_pilula(cr, x, y, w, bh, rot, cor, contorno, W < 600 ? EST_M.rotulo - 2 : EST_M.rotulo - 1); if (id >= 0) zt(x - 4, y - 6, w + 8, bh + 12, id);
}
static void botao_dir(double ry, const char *rot, const char *cor, int id) { botao_dir_w(ry, rot, cor, 0, id, 150, 0); }
/* link (§3.1 item 1): pílula com contorno e "›"; leva a outra seção/âncora (zonas 1100+k) ou abre um app */
static double lnk_w(const char *rot) { double w = est_mede(cr, rot, EST_M.rotulo - 1, 1) / ((W < 600 ? 0.8 : 1) * EST_M.botao_f) + 34; return w < 104 ? 104 : w > 220 ? 220 : w; }
static void link_dir(double ry, const char *rot, int s, const char *anc) {
    if (nlnk >= MAXLNK) return;
    LNK[nlnk].sec = s; snprintf(LNK[nlnk].anc, sizeof LNK[0].anc, "%s", anc ? anc : ""); LNK[nlnk].cmd[0] = 0;
    botao_dir_w(ry, rot, T.destaque, 1, 1100 + nlnk, lnk_w(rot), 0); nlnk++;
}
static void link_app(double ry, const char *rot, const char *cmd) {
    if (nlnk >= MAXLNK) return;
    LNK[nlnk].sec = -1; LNK[nlnk].anc[0] = 0; snprintf(LNK[nlnk].cmd, sizeof LNK[0].cmd, "%s", cmd);
    botao_dir_w(ry, rot, T.destaque, 1, 1100 + nlnk, lnk_w(rot), 0); nlnk++;
}
/* "Mais opções ▾" (§3.1 item 2): devolve 1 se aberto */
static int mais_opcoes(void) {
    grupo(NULL, 1); double ry = linha(mais ? _("Menos opções ▴") : _("Mais opções ▾"), NULL); zt(X0(), ry, CW(), GLH, 1090);
    grupo_fecha(); return mais;
}
/* app instalado (imagem ou loja) */
static int tem_bin(const char *b) {
    char p[200]; snprintf(p, sizeof p, "/usr/bin/%s", b); if (access(p, X_OK) == 0) return 1;
    snprintf(p, sizeof p, "/mnt/sd/loja/raiz/usr/bin/%s", b); return access(p, X_OK) == 0;
}
/* fileira de botões largos (fora dos cartões) */
static void botoes_largos(int n, const char **rot, const char **cor, const int *contorno, const int *id) {
    grupo_fecha();
    double gap = 12, bw = (CW() - gap * (n - 1)) / n;
    for (int i = 0; i < n; i++) {
        double x = X0() + i * (bw + gap);
        est_pilula(cr, x, Y, bw, EST_M.botao_h + 6, rot[i], cor[i], contorno[i], EST_M.rotulo - 0.5); if (id[i] >= 0) zt(x, Y - 4, bw, EST_M.botao_h + 14, id[i]);
    }
    Y += EST_M.botao_h + 20; if (Y > FIM) FIM = Y;
}
/* ---- F2b (docs/36 §12): "Ajustando: <interface>" — as chaves por interface gravam chave@<interface> ---- */
static const char *AJ_ID[4] = {"classica", "completa", "sobmedida", ""};
static const char *AJ_NOME[4] = {N_("Clássica"), N_("Completa"), N_("Sob Medida"), N_("Padrão (todas)")};
static int ajust = -1;   /* -1 = a interface em uso (a Retrô e as outras ajustam o padrão) */
static int aj_em_uso(void) { const char *a = est_interface(); for (int i = 0; i < 3; i++) if (!strcmp(a, AJ_ID[i])) return i; return 3; }
static int aj_atual(void) { if (ajust < 0 || ajust > 3) ajust = aj_em_uso(); return ajust; }
static const char *aj_itf(void) { return AJ_ID[aj_atual()]; }
static void aj_chave(const char *k, char *o, size_t n) { const char *i = aj_itf(); if (*i) snprintf(o, n, "%s@%s", k, i); else snprintf(o, n, "%s", k); }
static const char *aj_le(const char *k, const char *def) { return conf_le_itf_de(k, aj_itf(), def); }
/* ---- 26/12 (Alan: "configura no sistema e abaixo fica um Aplicar"): rascunho da Tela inicial ----
 * As chaves da Tela inicial (barra, dock, grade, nomes, menu, cortina) não vão para o estacao.conf na hora: ficam num
 * rascunho em memória que o est_cc_sobre (estacao.h) põe por cima do arquivo, então a prévia e as fichas já mostram o
 * rascunho. Barra fixa embaixo com Desfazer/Aplicar enquanto ele difere do gravado; Aplicar grava tudo numa troca só
 * (conf_grava_n) e avisa as cascas UMA vez. Sair da seção ou fechar com pendência pergunta (Aplicar / Descartar). */
#define RS_MAX 64
static struct { char k[64]; char v[600]; int apaga; } RS[RS_MAX]; static int rs_n, rs_avisos, rs_aplicados;
static int rs_perg, rs_pend_z = -1, rs_pend_sair;   /* pergunta aberta; o que fazer depois dela */
static const char *RS_K[] = {"dock", "dock_pos", "dock_alinha", "dock_cel", "barra_esq", "barra_centro", "barra_dir", "barra_ordem",
                             "grade", "grade_nomes", "menu_aba", "cortina", "cortina_controles", "cortina_ligada"};
static int rs_eh(const char *k) {   /* chave (com ou sem @interface) é da Tela inicial? */
    size_t n = strcspn(k, "@"); for (size_t i = 0; i < sizeof RS_K / sizeof RS_K[0]; i++) if (strlen(RS_K[i]) == n && !strncmp(RS_K[i], k, n)) return 1; return 0;
}
static const char *rs_sobre(const char *k, int *tem) {
    for (int i = 0; i < rs_n; i++) if (!strcmp(RS[i].k, k)) { *tem = 1; return RS[i].apaga ? NULL : RS[i].v; }
    *tem = 0; return NULL;
}
static void rs_poe(const char *k, const char *v) {   /* v NULL = apagar; igual ao gravado = sai do rascunho */
    est_cc_sobre = NULL; char g[600]; const char *gv = est_cc_le(k, g, sizeof g); est_cc_sobre = rs_sobre;
    int igual = (!v && !gv) || (v && gv && !strcmp(v, gv)), i = 0;
    while (i < rs_n && strcmp(RS[i].k, k)) i++;
    if (igual) { if (i < rs_n) { memmove(&RS[i], &RS[i + 1], (size_t)(rs_n - i - 1) * sizeof RS[0]); rs_n--; } return; }
    if (i == rs_n) { if (rs_n >= RS_MAX) return; rs_n++; snprintf(RS[i].k, sizeof RS[i].k, "%s", k); }
    RS[i].apaga = !v; snprintf(RS[i].v, sizeof RS[i].v, "%s", v ? v : "");
}
static void conf_ou_rascunho(const char *kk, const char *v) { if (rs_eh(kk)) rs_poe(kk, v); else if (v) conf_grava(kk, v); else conf_apaga(kk); }
static void aj_grava(const char *k, const char *v) { char kk[96]; aj_chave(k, kk, sizeof kk); conf_ou_rascunho(kk, v); }
static void rs_casca_avisa(void) { rs_avisos++; if (!getenv("CONF_PNG")) est_executa("killall -q -HUP lancador brisa-classica brisa-sobmedida"); }
static void rs_aplica(void) {
    if (!rs_n) return;
    const char *k[RS_MAX], *v[RS_MAX]; for (int i = 0; i < rs_n; i++) { k[i] = RS[i].k; v[i] = RS[i].apaga ? NULL : RS[i].v; }
    est_cc_sobre = NULL; conf_grava_n(rs_n, k, v); est_cc_sobre = rs_sobre;
    rs_n = 0; rs_aplicados++; rs_casca_avisa();
}
static void rs_descarta(void) { rs_n = 0; }
static int rs_barra_on(void);
/* a escolha vale na hora na interface em uso (aplicar-tema: GTK, xterm, Matchbox e SIGHUP nas cascas); nas outras, na troca */
static void aj_aplica(void) { est_executa("aplicar-tema"); }
/* tamanho do texto (§8.3): 8…14 pt de referência, 10 pt = 100%; grava fonte= em % (80…140, passos de 10). Os antigos 115 e
   125 continuam valendo ("11,5 pt", "12,5 pt") até mexer: o passo seguinte cai na dezena. */
static void txt_tamanho(int f, char *o, size_t n) {
    if (f % 10) snprintf(o, n, "%s pt", idioma_dec(f / 10.0, 1)); else snprintf(o, n, "%d pt", f / 10);
    if (f == 100) { size_t k = strlen(o); snprintf(o + k, n - k, " %s", _("(padrão)")); }
}
static void muda_fonte(int passo) {
    int f = atoi(aj_le("fonte", "100")); if (f < 80 || f > 140) f = 100;
    f = passo > 0 ? (f / 10 + 1) * 10 : ((f + 9) / 10 - 1) * 10;
    if (f < 80) f = 80; else if (f > 140) f = 140;
    char v[8]; snprintf(v, sizeof v, "%d", f); aj_grava("fonte", v);
    aj_aplica();   /* GTK (próxima abertura) + lançador/loja */
}
/* F5 (24/12): estilos = Automático, Brisa, os temas instalados (pacote "Temas" da Loja: anos90…) e Retrô */
static const char *ESTILO_FIXO[3] = {"auto", "brisa", "retro"};
static const char *ESTILO_NOME[3] = {N_("Automático"), N_("Brisa"), N_("Retrô")};
static char est_ids[12][12]; static int est_n;
static int estilos_le(void) {   /* auto, brisa, <temas>, retro (só a seção Aparência e o toque chamam: opendir de 2 pastas) */
    char t[9][12]; int nt = est_temas_lista(t, 9); est_n = 0;
    snprintf(est_ids[est_n++], 12, "auto"); snprintf(est_ids[est_n++], 12, "brisa");
    for (int i = 0; i < nt; i++) snprintf(est_ids[est_n++], 12, "%s", t[i]);
    snprintf(est_ids[est_n++], 12, "retro"); return nt;
}
static int estilo_atual(void) { const char *e = aj_le("estilo", "auto"); for (int i = 0; i < est_n; i++) if (!strcmp(e, est_ids[i])) return i; return 0; }
static const char *estilo_nome(int i, char *o, size_t n) {
    for (int k = 0; k < 3; k++) if (!strcmp(est_ids[i], ESTILO_FIXO[k])) { snprintf(o, n, "%s", _(ESTILO_NOME[k])); return o; }
    return est_tema_titulo(est_ids[i], idioma_atual(), o, n);
}
static int familia_atual(void) { int i = est_fonte_indice(aj_le("fonte_familia", "sans")); return i < 0 ? 0 : i; }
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
    int ret = W < 600; double ef = EF(), ch = (ret ? 196 : 124) * ef, cx0 = X0(), cy0 = Y;
    est_cartao(cr, cx0, cy0, CW(), ch, 0);
    if (!bat.ok) { est_cor(cr, T.texto2, 1); est_texto(cr, _("Bateria não encontrada"), cx0 + 20, cy0 + 40, 15, 1, 0, CW() - 40); }
    else {
        bat_desenha_icone(cx0 + 18, cy0 + 20, 56, 30);
        snprintf(v, sizeof v, "%d%%", bat.real);
        est_cor(cr, T.texto, 1); est_texto(cr, v, cx0 + 92, cy0 + 46 * ef, 30, 1, 0, 0);
        const char *estado = bat.carr ? _("Carregando") : bat.cheia ? _("Carga completa") : bat.tomada ? _("Na tomada, sem carregar") : _("Na bateria");
        double tw = ret ? CW() - 36 : CW() * 0.5 - 30;
        est_cor(cr, bat.carr || bat.cheia ? T.ok : T.texto, 1); est_texto(cr, estado, cx0 + 18, cy0 + 76 * ef, 14, 1, 0, tw);
        if (bat_est_fonte) snprintf(v, sizeof v, bat.tomada ? _("cheia em %s") : _("dura %s"), bat_est_txt);
        else if (bat.tomada && !bat.carr) snprintf(v, sizeof v, "%s", _("o carregador mantém a carga"));
        else snprintf(v, sizeof v, "%s", _("estimativa depois de ~30 min de uso"));
        if (bat_est_fonte == 2) { size_t k = strlen(v); snprintf(v + k, sizeof v - k, " %s", _("(pelo consumo agora)")); }
        est_cor(cr, T.texto2, 1); est_texto(cr, v, cx0 + 18, cy0 + 96 * ef, 12, 0, 0, tw);
        snprintf(v, sizeof v, "%s V · %ld mA", idioma_dec(bat.uv / 1e6, 2), labs(bat.ua) / 1000);
        est_texto(cr, v, cx0 + 18, cy0 + 114 * ef, 11, 0, 0, tw);
        if (ret) bat_desenha_curva(cx0 + 14, cy0 + 126 * ef, CW() - 28, 60);
        else bat_desenha_curva(cx0 + CW() * 0.5, cy0 + 14, CW() * 0.5 - 14, ch - 28);
    }
    Y += ch + 16; if (Y > FIM) FIM = Y;
    /* bateria */
    grupo_a("bateria", _("BATERIA"), 3);
    { int av = conf_le_int("bateria_aviso", 10), k = 0; while (k < 3 && AVISOS[k] < av) k++;
      snprintf(v, sizeof v, "%d%%", AVISOS[k]);
      controle(linha_a("aviso_bateria", _("Avisar com bateria baixa"), _("janela e aviso na central")), v, 170, 171); }
    info(_("Desliga sozinho com"), _("3% (protege a bateria)"));
    if (bat_desde) { struct tm *tm = localtime(&bat_desde); char d0[16]; strftime(d0, sizeof d0, "%d/%m", tm);
                     snprintf(v, sizeof v, _("%ld registros desde %s"), bat_nreg, d0); }
    else snprintf(v, sizeof v, "%s", _("ainda sem registros"));
    info(_("Curva da bateria"), v);
    /* tela */
    grupo_a("tela", _("TELA"), 3);
    { int b = brilho_pct(0); if (b < 0) snprintf(a, sizeof a, "—"); else snprintf(a, sizeof a, "%d%%", b); } controle(linha_a("brilho", _("Brilho"), NULL), a, 10, 11);
    controle(linha_a("standby", _("Apagar a tela após"), _("sem toque; o botão Power acende")), txt_standby(), 12, 13);
    chave_lig(linha_a("acesa", _("Manter a tela acesa"), _("até reiniciar (também na cortina: ☕)")), access("/tmp/nao-hibernar", F_OK) == 0, 172);
    /* desempenho e rede */
    int wl = conf_le_int("wifi_ligado", 1);
    grupo_a("economia", _("ECONOMIA"), 3);
    chave_lig(linha_a("economia_cpu", _("Modo economia"), _("CPU até 624 MHz: mais bateria, apps mais lentos")), conf_le_int("economia", 0), 63);
    chave_lig(linha_a("economia_wifi", _("Economia do Wi-Fi"), wl ? _("desliga o rádio com a tela apagada e a rede parada") : _("o Wi-Fi está desligado")), conf_le_int("wifi_economia", 0), 36);
    info(_("Com a tela apagada"), _("CPU a 432 MHz (automático)"));
    /* desligar */
    grupo_fecha(); ancora("desligar");
    est_cor(cr, T.texto2, 1); est_texto(cr, _("DESLIGAR"), X0() + 6, Y + 14 * EF(), 11.5, 1, 0, CW()); Y += 24 * EF();
    const char *rot[] = {confirma == 1 ? _("Toque de novo: reiniciar") : _("Reiniciar"), confirma == 2 ? _("Toque de novo: desligar") : _("Desligar")};
    const char *cor[] = {confirma == 1 ? T.perigo : T.destaque, T.perigo};
    int ct[] = {0, confirma == 2 ? 0 : 1}, id[] = {60, 61};
    botoes_largos(2, rot, cor, ct, id);
}
static void manter_acesa(int lig) {   /* mesmos comandos da cortina (lançador, T_ACORDADO) */
    if (!lig) est_executa("rm -f /tmp/nao-hibernar; killall standby-tela; S=$(sed -n 's/^standby=//p' /mnt/sd/estacao.conf 2>/dev/null); [ \"${S:-30}\" = 0 ] && S=999999; standby-tela ${S:-30} > /tmp/standby.log 2>&1");
    else { FILE *f = fopen("/tmp/nao-hibernar", "w"); if (f) fclose(f); est_executa("killall standby-tela; standby-tela 999999 > /tmp/standby.log 2>&1"); }
}
/* ---- Tela (3.0): o brilho e o apagar moram em Energia (link); orientação e luz noturna; calibrar é link ---- */
static void secao_tela(void) {
    char v[48];
    grupo(NULL, 2);
    snprintf(v, sizeof v, _("brilho %d%% · %s"), brilho_pct(0), txt_standby());
    link_dir(linha_a("brilho", _("Brilho e tela apagada"), v), _("Energia ›"), S_ENERGIA, "brilho");
    /* orientação (A3, 19/12): gira-tela (xrandr + matriz do toque), salva em tela_rotacao; ids 130–139 */
    { int ret = strcmp(conf_le("tela_rotacao", "normal"), "normal") != 0; double ry = linha_a("orientacao", _("Orientação"), ret ? _("retrato (480×800)") : _("paisagem (800×480)"));
      botao_dir_w(ry, _("Retrato"), T.destaque, !ret, 131, 112, 0);
      botao_dir_w(ry, _("Paisagem"), T.destaque, ret, 130, 112, 122); }
    /* luz noturna (C8, 21/12): tom quente pela matriz de cor do display (luz-noturna); ids 140–149 */
    { static const char *LM[] = {N_("desligada"), N_("ligada agora"), N_("pelo horário")};
      int lm = conf_le_int("luz_modo", 0); if (lm < 0 || lm > 2) lm = 0;
      grupo_a("luz", _("LUZ NOTURNA"), lm == 2 ? 5 : 2);
      controle_w(linha(_("Luz noturna"), _("tela mais quente, cansa menos a vista à noite")), _(LM[lm]), 140, 141, 200);
      if (lm == 2) {
          int a = conf_le_int("luz_inicio", 1200), f = conf_le_int("luz_fim", 360);
          snprintf(v, sizeof v, "%02d:%02d", a / 60, a % 60); controle(linha(_("Começa às"), NULL), v, 142, 143);
          snprintf(v, sizeof v, "%02d:%02d", f / 60, f % 60); controle(linha(_("Termina às"), NULL), v, 144, 145);
      }
      snprintf(v, sizeof v, "%d%%", conf_le_int("luz_forca", 50)); controle(linha(_("Intensidade"), NULL), v, 146, 147);
      if (lm == 2) { int lb = conf_le_int("luz_brilho", 0); if (lb) snprintf(v, sizeof v, "%d%%", lb); else snprintf(v, sizeof v, "%s", _("não muda"));
          controle(linha(_("Brilho à noite"), _("volta ao normal de manhã")), v, 148, 149); } }
    if (mais_opcoes()) {
        grupo(NULL, 1);
        link_dir(linha(_("Calibrar o toque"), _("mora em Toque e teclado")), _("Toque ›"), S_TOQUE, "calibrar");
    }
}
/* interface (22/12, docs/34 F0): Clássica, Completa (padrão), Sob Medida, Retrô. A troca é ao vivo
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
    grupo_a("interface", _("INTERFACE"), 4);
    for (int i = 0; i < 4; i++) {
        double ry = linha(_(IFC_NOME[i]), _(IFC_DESC[i]));
        if (i == at) botao_dir_w(ry, _("✓ Em uso"), T.ok, 1, -1, 120, 0);
        else if (!ifc_disp(i)) botao_dir_w(ry, _("em breve"), T.texto2, 1, -1, 120, 0);
        else botao_dir_w(ry, _("Usar"), T.destaque, 0, 160 + i, 120, 0);
    }
}
/* papel de parede da interface ajustada: /root/.fundo@<itf> (vazio = "sem imagem"), senão o /root/.fundo (§12.2) */
static void fundo_arq_aj(char *o, size_t n, const char *ext) { const char *i = aj_itf(); if (*i) snprintf(o, n, "/root/.fundo@%s%s", i, ext); else snprintf(o, n, "/root/.fundo%s", ext); }
static int fundo_estado(void) {   /* 0 nenhum, 1 imagem, 2 "sem imagem" explícito na interface, 3 herda o padrão */
    struct stat st; char p[64]; fundo_arq_aj(p, sizeof p, "");
    if (stat(p, &st) == 0) return st.st_size > 0 ? 1 : 2;
    if (*aj_itf()) return access("/root/.fundo", F_OK) == 0 ? 3 : 0;
    return 0;
}
/* ---- Aparência (3.2, 25/12, docs/36 §23): sempre a interface em uso (sem o seletor "Ajustando"); "Usar estes ajustes
   também em…" no lugar dele; o estilo dos apps em cartões-miniatura (desenho em cairo nas cores de cada estilo) ---- */
static void usar_tambem(const char *anc) {
    int u = aj_atual(); char sub[200];
    if (u == 3) snprintf(sub, sizeof sub, "%s", _("na Retrô você ajusta o padrão, que vale para todas"));
    else snprintf(sub, sizeof sub, _("você está ajustando a %s, a interface em uso"), _(AJ_NOME[u]));
    grupo_a(anc, NULL, 1);
    botao_dir_w(linha(_("Usar estes ajustes também em…"), sub), _("Escolher…"), T.destaque, 1, 198, 130, 0);
}
/* cores de um estilo para a miniatura (sem mexer no tema do app) */
static Tema est_mini_t; static int est_mini_rel;
static const Tema *estilo_tema(const char *id) {
    int esc = T.escuro; est_mini_rel = 0;
    if (!strcmp(id, "auto")) id = !strcmp(est_interface(), "retro") ? "retro" : "brisa";
    if (!strcmp(id, "retro")) { est_mini_rel = 1; return esc ? &TEMA_RETRO_ESCURO : &TEMA_RETRO; }
    if (strcmp(id, "brisa") && est_tema_le(id)) { est_mini_t = est_ta.t[esc]; est_mini_rel = est_ta.relevo; return &est_mini_t; }
    return esc ? &TEMA_ESCURO : &TEMA_CLARO;
}
static void hexrgb(const char *s, double *r, double *g, double *b) { unsigned v = (s && s[0] == '#') ? strtoul(s + 1, NULL, 16) : 0x808080; *r = ((v >> 16) & 255) / 255.0; *g = ((v >> 8) & 255) / 255.0; *b = (v & 255) / 255.0; }
static void ret_r(double x, double y, double w, double h, double r) {   /* retângulo com cantos r (0 = reto), fora do EST_RAIO */
    if (r <= 0.5) { cairo_rectangle(cr, x, y, w, h); return; }
    cairo_new_sub_path(cr); cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(cr, x + r, y + r, r, M_PI, 1.5 * M_PI); cairo_close_path(cr);
}
static void bisel(double x, double y, double w, double h, int fundo) {   /* relevo dos estilos anos 90: luz em cima/esquerda */
    cairo_set_line_width(cr, 1);
    cairo_set_source_rgba(cr, 1, 1, 1, fundo ? 0.5 : 0.9); cairo_move_to(cr, x + 0.5, y + h - 0.5); cairo_line_to(cr, x + 0.5, y + 0.5); cairo_line_to(cr, x + w - 0.5, y + 0.5); cairo_stroke(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.55); cairo_move_to(cr, x + w - 0.5, y + 0.5); cairo_line_to(cr, x + w - 0.5, y + h - 0.5); cairo_line_to(cr, x + 0.5, y + h - 0.5); cairo_stroke(cr);
}
/* miniatura de um estilo: janela com cabeçalho, um cartão com duas linhas de texto e um botão */
static void mini_estilo(double x, double y, double w, double h, const Tema *t, int rel) {
    double r = rel ? 0 : 7, hb = h * 0.22;
    cairo_save(cr); ret_r(x, y, w, h, r); cairo_clip(cr);
    cairo_pattern_t *g = cairo_pattern_create_linear(0, y, 0, y + h); double a, b, c2;
    hexrgb(t->fundo1, &a, &b, &c2); cairo_pattern_add_color_stop_rgb(g, 0, a, b, c2);
    hexrgb(t->fundo2, &a, &b, &c2); cairo_pattern_add_color_stop_rgb(g, 1, a, b, c2);
    cairo_set_source(cr, g); cairo_paint(cr); cairo_pattern_destroy(g);
    est_cor(cr, t->barra, 1); cairo_rectangle(cr, x, y, w, hb); cairo_fill(cr);
    est_cor(cr, t->barra_txt, 0.9); ret_r(x + 6, y + hb / 2 - 2, w * 0.34, 4, rel ? 0 : 2); cairo_fill(cr);
    double cx = x + 6, cy = y + hb + 6, cw = w - 12, ch = h - hb - 12;
    if (!rel) { est_cor(cr, "#000000", t->escuro ? 0.25 : 0.10); ret_r(cx + 1, cy + 2, cw, ch, 6); cairo_fill(cr); }
    est_cor(cr, t->cartao, 1); ret_r(cx, cy, cw, ch, rel ? 0 : 6); cairo_fill(cr);
    if (rel) bisel(cx, cy, cw, ch, 0);
    est_cor(cr, t->texto, 0.85); ret_r(cx + 6, cy + 7, cw * 0.55, 4, rel ? 0 : 2); cairo_fill(cr);
    est_cor(cr, t->texto2, 0.7); ret_r(cx + 6, cy + 15, cw * 0.38, 3, rel ? 0 : 1.5); cairo_fill(cr);
    double bw = cw * 0.42, bh = ch * 0.30 < 9 ? 9 : ch * 0.30, bx = cx + cw - bw - 6, by = cy + ch - bh - 5;
    est_cor(cr, t->destaque, 1); ret_r(bx, by, bw, bh, rel ? 0 : bh / 2); cairo_fill(cr);
    if (rel) bisel(bx, by, bw, bh, 0);
    cairo_restore(cr);
    est_cor(cr, T.texto2, 0.35); cairo_set_line_width(cr, 1); ret_r(x + 0.5, y + 0.5, w - 1, h - 1, r); cairo_stroke(cr);
}
/* link de um retângulo para um app (cartão "Mais na Loja ›") */
static void link_ret(double x, double y, double w, double h, const char *cmd) {
    if (nlnk >= MAXLNK) return;
    LNK[nlnk].sec = -1; LNK[nlnk].anc[0] = 0; snprintf(LNK[nlnk].cmd, sizeof LNK[0].cmd, "%s", cmd);
    zt(x, y, w, h, 1100 + nlnk); nlnk++;
}
static void estilo_cartoes(void) {
    int nt = estilos_le(), sel = estilo_atual(), n = est_n + (nt ? 0 : 1);
    double pad = EST_M.pad, gap = 10, minw = W < 600 ? 96 : 112;
    int cols = (int)((CW() - 2 * pad + gap) / (minw + gap)); if (cols < 2) cols = 2; if (cols > n) cols = n;
    int rows = (n + cols - 1) / cols;
    double cw = (CW() - 2 * pad - (cols - 1) * gap) / cols, mh = cw * 0.62, lh = 18 * EF() + 8, rh = mh + lh + 18;
    if (cw > 150) { cw = 150; mh = cw * 0.62; rh = mh + lh + 18; }
    grupo_fecha(); ancora("estilo");
    grupo_lh(_("ESTILO DOS APPS"), rows, rh); linha_sem_div = 1;
    for (int r = 0; r < rows; r++) {
        double ry = linha(NULL, NULL);
        if (r == 0) { double y0 = Y; Y = ry; ancora("estilo_apps"); Y = y0; }
        for (int k = 0; k < cols; k++) {
            int i = r * cols + k; if (i >= n) break;
            double x = X0() + pad + k * (cw + gap), y = ry + 10;
            if (i >= est_n) {   /* sem o pacote Temas: cartão que leva à Loja */
                est_cor(cr, T.texto2, 0.6); cairo_set_line_width(cr, 1.5); double dsh[] = {5, 4}; cairo_set_dash(cr, dsh, 2, 0);
                ret_r(x + 1, y + 1, cw - 2, mh - 2, 7); cairo_stroke(cr); cairo_set_dash(cr, NULL, 0, 0);
                est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 3); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                cairo_move_to(cr, x + cw / 2 - 10, y + mh / 2); cairo_line_to(cr, x + cw / 2 + 10, y + mh / 2);
                cairo_move_to(cr, x + cw / 2, y + mh / 2 - 10); cairo_line_to(cr, x + cw / 2, y + mh / 2 + 10); cairo_stroke(cr);
                est_cor(cr, T.destaque, 1); est_rotulo(cr, _("Mais na Loja ›"), x + cw / 2, y + mh + lh, cw, 12.5, 1, 1);
                link_ret(x, y, cw, mh + lh + 4, "loja --app temas");
                continue;
            }
            const Tema *t = estilo_tema(est_ids[i]); mini_estilo(x, y, cw, mh, t, est_mini_rel);
            if (i == sel) {
                est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 3); ret_r(x - 3, y - 3, cw + 6, mh + 6, est_mini_rel ? 0 : 9); cairo_stroke(cr);
                double ox = x + cw - 4, oy = y + 4;   /* ✓ no canto */
                est_cor(cr, T.destaque, 1); cairo_arc(cr, ox, oy, 10, 0, 2 * M_PI); cairo_fill(cr);
                cairo_set_source_rgb(cr, 1, 1, 1); cairo_set_line_width(cr, 2.4); cairo_move_to(cr, ox - 4.5, oy); cairo_line_to(cr, ox - 1, oy + 3.5); cairo_line_to(cr, ox + 5, oy - 3.5); cairo_stroke(cr);
            }
            char nm[48]; estilo_nome(i, nm, sizeof nm);
            est_cor(cr, i == sel ? T.texto : T.texto2, 1); est_rotulo(cr, nm, x + cw / 2, y + mh + lh, cw, 12.5, i == sel, 1);
            zt(x, y, cw, mh + lh + 4, 2500 + i);
        }
    }
    texto_solto(nt ? _("Automático escolhe sozinho: Brisa nas interfaces novas, Retrô na Retrô.")
                   : _("Automático escolhe sozinho: Brisa nas interfaces novas, Retrô na Retrô. O Anos 90 e outros vêm no pacote Temas, na Loja."), 3);
}
static void secao_aparencia(void) {
    char v[64];
    secao_interface();
    usar_tambem("ajustes");
    estilo_cartoes();
    grupo(NULL, 1);
    chave_lig(linha_a("escuro", _("Modo escuro"), _("cores escuras, boas para a noite")), !strcmp(aj_le("tema", "claro"), "escuro"), 14);
    grupo_a("texto", _("TEXTO"), 3);
    { int fi = familia_atual(); controle_w(linha_a("fonte", _("Fonte"), est_fonte_instalada(fi) ? _("o tipo de letra (mais na Loja)") : _("não instalada: usando a DejaVu Sans")),
                                           EST_FONTES[fi].nome, 192, 193, 236); }
    { int f = atoi(aj_le("fonte", "100")); if (f < 80 || f > 140) f = 100; txt_tamanho(f, v, sizeof v);
      double ry = linha_a("tamanho", _("Tamanho do texto"), _("letras maiores ou menores nos apps"));
      controle_w(ry, v, 17, 18, 200); }
    {   /* prévia de uma linha, na família e no tamanho escolhidos (sem mexer no EST_FACE do app) */
        double ry = linha(NULL, NULL); int f = atoi(aj_le("fonte", "100")), fi = familia_atual(); if (f < 80 || f > 140) f = 100;
        if (!est_fonte_instalada(fi)) fi = 0;
        (cairo_select_font_face)(cr, EST_FONTES[fi].face, 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(cr, EST_M.rotulo * f / 100.0);
        est_cor(cr, T.texto, 1); cairo_save(cr); cairo_rectangle(cr, X0() + 4, ry, CW() - 8, GLH); cairo_clip(cr);
        cairo_move_to(cr, X_TXT(), ry + GLH / 2 + 5); cairo_show_text(cr, _("Assim fica o texto: Configurações, 10:30, ç ã é")); cairo_restore(cr);
    }
    grupo_a("fundo", NULL, 1);
    { int e = fundo_estado(); double ry = linha(_("Papel de parede"), e == 1 ? _("imagem escolhida") : e == 2 ? _("sem imagem (degradê)") : e == 3 ? _("o mesmo do padrão")
                                               : access(FUNDOS_PACOTE "/padrao.jpg", R_OK) == 0 ? _("padrão (Hubble) na Clássica e na Retrô") : _("sem imagem (degradê)"));
      botao_dir_w(ry, _("Escolher"), T.destaque, 0, 15, 112, 0);
      if (e == 1 || e == 3) botao_dir_w(ry, _("Remover"), T.perigo, 1, 16, 104, 122); }
    if (mais_opcoes()) {
        grupo(NULL, 1);
        botao_dir_w(linha_a("restaurar", _("Restaurar a aparência padrão"), *aj_itf() ? _("esta interface volta a seguir o padrão") : _("estilo, cores, fonte e tamanho de fábrica")),
                    confirma == 4 ? _("Toque de novo: restaurar") : _("Restaurar"), T.perigo, confirma != 4, 199, 150, 0);
    }
}
/* ---- Tela inicial (3.0, F3 de 24/12): prévia, barra superior, dock, grade, cortina e a aba do Menu, por interface ----
 * Tudo grava chave@<interface ajustada> (aj_grava) e avisa as cascas (SIGHUP: lancador, brisa-classica, brisa-sobmedida).
 * Zonas 2000–2399: 2000+i item i da barra (zona seguinte); 2020 posição do dock, 2021 alinhamento, 2022/2023 célula;
 * 2024 nomes; 2030–2033 colunas/linhas da grade; 2040 cortina ligada, 2041/2042 brilho/volume; 2050 aba do Menu;
 * 2060 restaurar (2º toque); 2100+4i(+0 ▲, +1 ▼, +2 ✕) apps do dock; 2200+4i botões da cortina; 2300+k adicionar à cortina. */
static const char *INI_NOME[EB_N] = {N_("Menu"), N_("Hora"), N_("Data"), N_("Avisos"), N_("Temperatura"), N_("Wi-Fi"), N_("Volume"), N_("Bateria"),
                                     N_("Teclado"), N_("VPN"), N_("Memória e CPU")};
static const char *INI_BK[3] = {"barra_esq", "barra_centro", "barra_dir"};
static const char *ini_casca(void) { int a = aj_atual(); return a == 0 ? "classica" : a == 2 ? "sobmedida" : "completa"; }
static int ini_cel_padrao(void) { return aj_atual() == 0 ? 116 : 112; }
static int ini_lista(const char *v, char it[][64], int max) {
    char tmp[800]; int n = 0; snprintf(tmp, sizeof tmp, "%s", v ? v : "");
    for (char *sv = NULL, *t = strtok_r(tmp, ",", &sv); t && n < max; t = strtok_r(NULL, ",", &sv)) { while (*t == ' ') t++; if (*t) snprintf(it[n++], 64, "%s", t); }
    return n;
}
static void ini_junta(char it[][64], int n, char *o, size_t on) { o[0] = 0; for (int i = 0; i < n; i++) { size_t k = strlen(o); snprintf(o + k, on - k, "%s%s", i ? "," : "", it[i]); } }
static void ini_avisa(void) { }   /* 26/12: as mudanças da Tela inicial ficam no rascunho; quem avisa as cascas é o Aplicar (rs_aplica) */
/* barra: zona do item (0..2; 3 = oculto) */
static int ini_barra(char z[3][EB_N][64], int nz[3]) {
    for (int k = 0; k < 3; k++) nz[k] = ini_lista(aj_le(INI_BK[k], est_barra_padrao(ini_casca(), k)), z[k], EB_N);
    return 0;
}
static void ini_dock_le(char it[][64], int *n) {
    const char *v = aj_le("dock", NULL);
    if (v) { *n = ini_lista(v, it, 24); return; }
    char buf[800]; const char *e = getenv("EST_TELA_INICIAL"); FILE *f = fopen(e && *e ? e : EST_DOCK_PADRAO_ARQ, "r"); char l[128]; buf[0] = 0;
    while (f && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n \t#")] = 0; if (!l[0]) continue; size_t k = strlen(buf); snprintf(buf + k, sizeof buf - k, "%s%s", k ? "," : "", l); }
    if (f) fclose(f);
    *n = ini_lista(buf, it, 24);
}
static void ini_app_nome(const char *base, char *o, size_t n) {   /* Name (ou Name[idioma]) do .desktop; sem ele, o id */
    const char *d = getenv("CORTINA_APPS"); char p[300], l[300], kn[24]; snprintf(o, n, "%s", base);
    snprintf(p, sizeof p, "%s/%s.desktop", d && *d ? d : "/usr/share/applications", base); snprintf(kn, sizeof kn, "Name[%s]=", idioma_atual());
    FILE *f = fopen(p, "r"); int tr = 0; if (!f) return;
    while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0;
        if (!strncmp(l, kn, strlen(kn))) { snprintf(o, n, "%s", l + strlen(kn)); tr = 1; }
        else if (!tr && !strncmp(l, "Name=", 5)) snprintf(o, n, "%s", l + 5); }
    fclose(f);
}
static void ini_grava_lista(const char *k, char it[][64], int n) { char v[900]; ini_junta(it, n, v, sizeof v); aj_grava(k, v); ini_avisa(); }
static void ini_move(char it[][64], int n, int i, int op) {   /* op 0 ▲, 1 ▼, 2 ✕ */
    if (i < 0 || i >= n) return;
    if (op == 2) { for (int j = i; j < n - 1; j++) memcpy(it[j], it[j + 1], 64); return; }
    int q = op ? i + 1 : i - 1; if (q < 0 || q >= n) return;
    char t[64]; memcpy(t, it[i], 64); memcpy(it[i], it[q], 64); memcpy(it[q], t, 64);
}
static void ini_grade_le(int *c, int *l) { *c = 4; *l = 7; if (sscanf(aj_le("grade", "4x7"), "%dx%d", c, l) != 2) { *c = 4; *l = 7; } }
static const char *ini_cicla(const char *k, const char *def, const char **ops, int n) {
    const char *v = aj_le(k, def); int i = 0; while (i < n && strcmp(ops[i], v)) i++;
    const char *nv = ops[(i + 1) % n]; aj_grava(k, nv); ini_avisa(); return nv;
}
static const char *DOCK_POS[4] = {"baixo", "cima", "esquerda", "direita"};
static const char *NOMES_ID[3] = {"auto", "sempre", "nunca"}, *NOMES_N[3] = {N_("Automático"), N_("Sempre"), N_("Nunca")};
static int ini_idx(const char **ops, int n, const char *v) { for (int i = 0; i < n; i++) if (!strcmp(ops[i], v)) return i; return 0; }
/* cortina: nome de um botão (sistema ou programa) */
static void ini_ct_nome(const char *id, char *o, size_t n) {
    if (!strncmp(id, "app:", 4)) { CtBotao b; memset(&b, 0, sizeof b); if (ct_programa_(id + 4, &b)) snprintf(o, n, "%s", b.nome); else snprintf(o, n, "%s (%s)", id + 4, _("não instalado")); return; }
    int k = ct_sis_idx(id); snprintf(o, n, "%s", k >= 0 ? _(CT_SIS[k].nome) : id);
}
static char ini_add[64][64]; static int ini_nadd;
static void ini_add_prog(const char *id, const char *nome, void *u) { (void)nome; (void)u; if (ini_nadd < 64) snprintf(ini_add[ini_nadd++], 64, "app:%s", id); }
static void ini_previa(void) {   /* esquema ao vivo da tela inicial (barra, dock, grade); 3.2: é também o mapa (toque leva à seção) */
    grupo_fecha(); est_cor(cr, T.texto2, 1); est_rotulo(cr, _("PRÉVIA: TOQUE NUMA PARTE PARA AJUSTAR"), X0() + 6, Y + EST_M.grupo_h - 8, CW() - 6, EST_M.grupo, 1, 0); Y += EST_M.grupo_h;
    grupo_lh(NULL, 1, 172); double ry = linha(NULL, NULL);
    int sw = 800, sh = 480;
    const char *r = getenv("EST_ROTACAO"); if (!r || !*r) r = EST_ROTACAO; if (!strcmp(r, "direita") || !strcmp(r, "esquerda")) { sw = 480; sh = 800; }
    double ph = 150, pw = ph * sw / sh, px = X0() + 16, py = ry + 11, k = ph / sh;
    est_cor(cr, T.texto2, 0.25); est_ret(cr, px - 2, py - 2, pw + 4, ph + 4, 8); cairo_fill(cr);
    est_cor(cr, T.escuro ? "#22303f" : "#dfe8f2", 1); est_ret(cr, px, py, pw, ph, 6); cairo_fill(cr);
    double bh = 30 * k; est_cor(cr, T.barra, 1); cairo_rectangle(cr, px, py, pw, bh < 6 ? 6 : bh); cairo_fill(cr);
    static char z[3][EB_N][64]; int nz[3]; ini_barra(z, nz);
    for (int q = 0; q < 3; q++) for (int i = 0; i < nz[q]; i++) {   /* um tracinho por item, na zona */
        double w = 9, x = q == 0 ? px + 3 + i * (w + 2) : q == 2 ? px + pw - 3 - (nz[q] - i) * (w + 2) : px + pw / 2 - nz[q] * (w + 2) / 2 + i * (w + 2);
        est_cor(cr, "#ffffff", !strcmp(z[q][i], "menu") ? 1 : 0.7); est_ret(cr, x, py + 1.5, w, (bh < 6 ? 6 : bh) - 3, 1.5); cairo_fill(cr);
    }
    int C, L; ini_grade_le(&C, &L); int cols = sw < sh ? C : L, fil = sw < sh ? L : C;
    est_cor(cr, T.texto2, 0.35);
    for (int i = 0; i < cols; i++) for (int j = 0; j < fil; j++) { cairo_arc(cr, px + (i + 0.5) * pw / cols, py + bh + (j + 0.5) * (ph - bh) / fil, 1.4, 0, 2 * M_PI); cairo_fill(cr); }
    zt(px, py + 22, pw, ph - 22, 2431);   /* grade (o resto da prévia) */
    zt(px, py - 8, pw, 36, 2430);         /* barra (o desenho tem 9 px: o alvo, 36) */
    char it[24][64]; int n; ini_dock_le(it, &n);
    int pos = ini_idx(DOCK_POS, 4, aj_le("dock_pos", "baixo")), est = !strcmp(aj_le("dock_alinha", "centro"), "esticado");
    if (aj_atual() == 2) { pos = 0; est = 0; }   /* a Sob Medida: sempre embaixo */
    double cel = atoi(aj_le("dock_cel", aj_atual() == 0 ? "116" : "112")) * k; if (cel < 6) cel = 6;
    if (n) {
        int vert = pos >= 2; double comp = n * cel + 8, cmax = vert ? ph - bh - 6 : pw - 6; if (comp > cmax || est) comp = cmax;
        double dw = vert ? cel + 6 : comp, dh = vert ? comp : cel + 6;
        double dx = pos == 2 ? px + 3 : pos == 3 ? px + pw - 3 - dw : px + (pw - dw) / 2, dy = pos == 1 ? py + bh + 3 : pos == 0 ? py + ph - 3 - dh : py + bh + (ph - bh - dh) / 2;
        est_cor(cr, "#3b4a5c", 0.85); est_ret(cr, dx, dy, dw, dh, 4); cairo_fill(cr);
        for (int i = 0; i < n; i++) { double cx = vert ? dx + 3 : dx + 4 + i * (comp - 8) / n, cy = vert ? dy + 4 + i * (comp - 8) / n : dy + 3;
            double s = cel - 2; if (vert && (comp - 8) / n < s) s = (comp - 8) / n - 1; if (!vert && (comp - 8) / n < s) s = (comp - 8) / n - 1;
            est_cor(cr, T.destaque, 1); est_ret(cr, cx + 1, cy + 1, s, s, 2); cairo_fill(cr); }
        double zw = dw < 40 ? 40 : dw, zh = dh < 40 ? 40 : dh; zt(dx + dw / 2 - zw / 2, dy + dh / 2 - zh / 2, zw, zh, 2432);
    }
    double tx = px + pw + 18, tw = X0() + CW() - tx - 12; char t[160];
    if (tw > 90) {   /* resumo: cada linha leva à sua seção */
        est_cor(cr, T.texto2, 1);
        snprintf(t, sizeof t, _("Barra: %d itens ›"), nz[0] + nz[1] + nz[2]); est_rotulo(cr, t, tx, py + 22, tw, 12.5, 0, 0); zt(tx - 6, py + 22 - 24, tw + 6, 36, 2430);
        snprintf(t, sizeof t, _("Dock: %d apps ›"), n); est_rotulo(cr, t, tx, py + 58, tw, 12.5, 0, 0); zt(tx - 6, py + 58 - 24, tw + 6, 36, 2432);
        snprintf(t, sizeof t, _("Grade: %d × %d ›"), C, L); est_rotulo(cr, t, tx, py + 94, tw, 12.5, 0, 0); zt(tx - 6, py + 94 - 24, tw + 6, 36, 2431);
        snprintf(t, sizeof t, _("Cortina: %s ›"), conf_le_itf_de("cortina_ligada", aj_itf(), "1")[0] == '0' ? _("desligada") : _("ligada")); est_rotulo(cr, t, tx, py + 130, tw, 12.5, 0, 0); zt(tx - 6, py + 130 - 24, tw + 6, 36, 2433);
    }
}
/* barra: ordem padrão da casca (zona padrão de cada item) — ligar um item o põe na zona dele, na posição da ordem padrão */
static int ini_barra_ordem(int ord[EB_N], int zona_de[EB_N]) {
    int n = 0, tem[EB_N] = {0};
    for (int zz = 0; zz < 3; zz++) { char it[EB_N][64]; int m = ini_lista(est_barra_padrao(ini_casca(), zz), it, EB_N);
        for (int i = 0; i < m; i++) { int k = est_barra_item_id(it[i]); if (k >= 0 && !tem[k]) { tem[k] = 1; ord[n++] = k; zona_de[k] = zz; } } }
    for (int k = 0; k < EB_N; k++) if (!tem[k]) { ord[n++] = k; zona_de[k] = (k == EB_MENU || k == EB_RELOGIO || k == EB_DATA) ? 0 : 2; }
    return n;
}
/* controle segmentado (Embaixo | Esquerda | Direita; P | M | G) alinhado à direita da linha */
static int seg_cabe(int n, const char **rot, double w) {   /* o segmentado cabe ao lado do título? senão vai para a linha de baixo */
    double f = (W < 600 ? 0.8 : 1) * EST_M.botao_f, maxw = CW() - 150 * EF(); w *= f; if (w > maxw) w = maxw;
    for (int i = 0; i < n; i++) if (est_mede(cr, rot[i], W < 600 ? EST_M.rotulo - 2 : EST_M.rotulo - 1.5, 1) > w / n - 12) return 0;
    return 1;
}
static void segmentado(double ry, int n, const char **rot, int sel, const int *id, double w) {
    double f = (W < 600 ? 0.8 : 1) * EST_M.botao_f; w *= f; double maxw = CW() - 150 * EF(); if (w > maxw) w = maxw;
    if (w < 0) w = XDIR() - X_TXT();   /* largo: a linha inteira (o título ficou na linha de cima) */
    double h = EST_M.botao_h, x = XDIR() - w, y = ry + (GLH - h) / 2, sw = w / n; pend_limite(x);
    est_cor(cr, T.texto2, T.escuro ? 0.22 : 0.13); est_ret(cr, x, y, w, h, h / 2); cairo_fill(cr);
    for (int i = 0; i < n; i++) {
        double sx = x + i * sw;
        if (i == sel) { est_cor(cr, T.destaque, 1); est_ret(cr, sx + 2, y + 2, sw - 4, h - 4, (h - 4) / 2); cairo_fill(cr); }
        else if (i > 0 && i - 1 != sel) { est_cor(cr, T.texto2, 0.3); cairo_rectangle(cr, floor(sx), y + 9, 1, h - 18); cairo_fill(cr); }
        est_cor(cr, i == sel ? "#ffffff" : T.texto, 1); est_rotulo(cr, rot[i], sx + sw / 2, y + h / 2 + 4.5 * EST_FONTE, sw - 10, W < 600 ? EST_M.rotulo - 2 : EST_M.rotulo - 1.5, i == sel, 1);
        zt(sx, ry + 2, sw, GLH - 4, id[i]);
    }
}
/* ícones do dock (cache: relê só quando a lista muda) */
static struct { char base[64], nome[80]; cairo_surface_t *ico; } INI_IC[24]; static int ini_nic; static char ini_ic_lista[800];
static void ini_icones(char it[][64], int n) {
    char l[800]; ini_junta(it, n, l, sizeof l); if (!strcmp(l, ini_ic_lista) && ini_nic == n) return;
    for (int i = 0; i < ini_nic; i++) if (INI_IC[i].ico) cairo_surface_destroy(INI_IC[i].ico);
    snprintf(ini_ic_lista, sizeof ini_ic_lista, "%s", l); ini_nic = 0;
    const char *ic = getenv("CONF_ICONES"); if (!ic || !*ic) ic = "/usr/share/estacao/icones";
    for (int i = 0; i < n && i < 24; i++) {
        snprintf(INI_IC[i].base, 64, "%s", it[i]); ini_app_nome(it[i], INI_IC[i].nome, sizeof INI_IC[i].nome);
        char p[300]; snprintf(p, sizeof p, "%s/%s.png", ic, it[i]); cairo_surface_t *s = cairo_image_surface_create_from_png(p);
        if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(s); snprintf(p, sizeof p, "%s/padrao.png", ic); s = cairo_image_surface_create_from_png(p); }
        if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(s); s = NULL; }
        INI_IC[i].ico = s; ini_nic++;
    }
}
static const int GR_C[5] = {4, 4, 5, 6, 7}, GR_L[5] = {5, 7, 6, 7, 9};
static int ini_tam_padrao(void) { return ini_cel_padrao(); }
static int ini_tam_sel(void) {
    int c = conf_le_itf_de("dock_cel", aj_itf(), NULL) ? atoi(aj_le("dock_cel", "112")) : ini_cel_padrao(), m = ini_tam_padrao();
    return c < (80 + m) / 2 ? 0 : c > (m + 128) / 2 ? 2 : 1;
}
static void ini_cortina_editar(void) {   /* página "Editar cortina" (o ✎ da cortina abre aqui): brilho/volume, ordem, tirar e pôr */
    int a = aj_atual();
    grupo_a("editar_cortina", NULL, 1);
    { double ry = linha(_("‹ Voltar à Tela inicial"), NULL); zt(X0(), ry, CW(), GLH, 2440); }
    char it[CT_MAX][64]; int n = ini_lista(aj_le("cortina", ct_padrao(ini_casca())), it, CT_MAX);
    const char *cc = aj_le("cortina_controles", "brilho,volume");
    grupo_a("cortina", _("CORTINA"), 2 + n);
    chave_lig(linha(_("Brilho"), _("barra deslizante no alto")), strstr(cc, "brilho") != NULL, 2041);
    chave_lig(linha(_("Volume"), _("barra deslizante no alto")), strstr(cc, "volume") != NULL, 2042);
    for (int i = 0; i < n; i++) {
        char nome[80]; ini_ct_nome(it[i], nome, sizeof nome); double ry = linha(nome, !strncmp(it[i], "app:", 4) ? _("programa") : NULL);
        botao_dir_w(ry, "✕", T.perigo, 1, 2200 + 4 * i + 2, 52, 0);
        botao_dir_w(ry, "▼", T.destaque, 1, 2200 + 4 * i + 1, 52, 60);
        botao_dir_w(ry, "▲", T.destaque, 1, 2200 + 4 * i, 52, 120);
    }
    ini_nadd = 0;
    for (int k = 0; k < CT_NSIS; k++) { int tem = 0; for (int i = 0; i < n; i++) if (!strcmp(it[i], CT_SIS[k].id)) tem = 1;
        if (!tem && (strcmp(CT_SIS[k].id, "personalizar") || a == 2) && ini_nadd < 64) snprintf(ini_add[ini_nadd++], 64, "%s", CT_SIS[k].id); }
    int n0 = ini_nadd; ct_programas(ini_add_prog, NULL);
    { int j = n0; for (int k = n0; k < ini_nadd; k++) { int tem = 0; for (int i = 0; i < n; i++) if (!strcmp(it[i], ini_add[k])) tem = 1; if (!tem) memcpy(ini_add[j++], ini_add[k], 64); } ini_nadd = j; }
    if (n >= CT_MAX) texto_solto(_("A cortina está cheia (16 botões)."), 1);
    else if (ini_nadd) {
        grupo_a("cortina_add", _("PÔR NA CORTINA"), ini_nadd);
        for (int k = 0; k < ini_nadd; k++) { char nome[80]; ini_ct_nome(ini_add[k], nome, sizeof nome);
            botao_dir_w(linha(nome, !strncmp(ini_add[k], "app:", 4) ? _("programa") : NULL), _("Pôr"), T.destaque, 1, 2300 + k, 90, 0); }
    }
}
/* ---- 25/12 noite (docs/36 §24, Configurações 3.3): barra com ícones e arrastar para reordenar (duas divisórias =
 * esquerda | centro | direita), dock arrastável e listas suspensas (est_lista_* do estacao.h) ----
 * Caixa da barra = sequência de fichas: itens ligados e desligados (o desligado fica esmaecido e guarda o lugar) e as
 * divisórias BT_D1/BT_D2. Grava barra_esq/barra_centro/barra_dir (só os ligados, na ordem) e barra_ordem (a sequência
 * inteira, com "|" nas divisórias; só as Configurações leem: é o lugar dos desligados). Segurar ~400 ms (CONF_SEGURAR_MS)
 * parado começa o arrasto; o toque curto e parado liga/desliga; soltar grava e avisa as cascas. Zonas: 2000+item (chips),
 * 2450+i (ícones do dock). Durante o arrasto só a caixa é redesenhada (desenha_arrasto). */
#define BT_D1 100
#define BT_D2 101
#define BT_VAZ 110   /* 110 + k: zona k vazia (só no desenho: o alvo para soltar) */
typedef struct { double x, y, w, h; int tok; } BtSl;
static double bt_w[EB_N];
static BtSl bt_sl[EB_N + 8]; static int bt_nsl;
static struct { double x0, y0, wmax, rh, ch, cx, cy, cw, chh; int rows; } BG;                 /* geometria da caixa da barra */
static struct { double x0, y0, cell, rh, ih, cx, cy, cw, chh; int por, nvis; } DG;             /* geometria dos ícones do dock */
static struct { int tipo, cand, ativo, de, para, n, seq[EB_N + 2], on[EB_N], rows_min, feitos; double t0, offx, offy, w, h; int fx, fy; } ARR = {.cand = -1};
static int arr_quadros;   /* redesenhos parciais (estado do teste) */
static const char *INI_GLIFO[EB_N] = {"grade", "relogio", "calendario", "sino", NULL, "wifi", "som", "energia", "teclado", "escudo", "chip"};
static int ini_sm_mostra(int k) { return k == EB_RELOGIO || k == EB_DATA || k == EB_WIFI || k == EB_BATERIA || k == EB_TECLADO; }
static int ini_bt_vale(int k) { return aj_atual() != 2 || ini_sm_mostra(k); }   /* a Sob Medida só mostra estes */
static double ini_ch(void) { return EST_FONTE > 1.15 ? 44 : 40; }
/* durante o arrasto o alvo de zona vazia tem a largura da ficha levada: quando ela entra na zona, o lugar dela ocupa
   exatamente o do alvo e nada reflui (sem isso a ficha entrava, o alvo sumia, as fileiras mudavam e ela era "expulsa") */
static double ini_bt_larg(int t) { return t < EB_N ? bt_w[t] : (t == BT_D1 || t == BT_D2) ? 26 : (ARR.tipo == 1 && ARR.ativo && ARR.w > 0) ? ARR.w : 92 * EF(); }
static void ini_bt_mede(double wmax) {
    for (int k = 0; k < EB_N; k++) { double w = est_mede(cr, _(INI_NOME[k]), EST_M.rotulo - 1, 1) + 12 + 18 + 8 + 16; if (w < 72) w = 72; if (w > wmax) w = wmax; bt_w[k] = w; }
}
static void ini_bt_ins(int *seq, int *n, int at, int t) { memmove(seq + at + 1, seq + at, (size_t)(*n - at) * sizeof(int)); seq[at] = t; (*n)++; }
static int ini_bt_pos(const int *seq, int n, int t) { for (int i = 0; i < n; i++) if (seq[i] == t) return i; return -1; }
static int ini_bt_seq(int *seq, int *on) {
    static char z[3][EB_N][64]; int nz[3]; ini_barra(z, nz);
    int n = 0, tem[EB_N] = {0};
    for (int k = 0; k < EB_N; k++) on[k] = 0;
    for (int q = 0; q < 3; q++) {
        if (q) seq[n++] = q == 1 ? BT_D1 : BT_D2;
        for (int i = 0; i < nz[q]; i++) { int k = est_barra_item_id(z[q][i]); if (k < 0 || tem[k]) continue; tem[k] = 1; on[k] = 1; if (ini_bt_vale(k)) seq[n++] = k; }
    }
    /* desligados: logo depois de quem vinha antes deles no barra_ordem */
    char ord[EB_N + 4][64]; int no = ini_lista(aj_le("barra_ordem", ""), ord, EB_N + 4), prev = -1, divs = 0;
    for (int i = 0; i < no; i++) {
        int t = !strcmp(ord[i], "|") ? (++divs == 1 ? BT_D1 : divs == 2 ? BT_D2 : -1) : est_barra_item_id(ord[i]);
        if (t < 0) continue;
        if (t >= BT_D1) { prev = t; continue; }
        if (!ini_bt_vale(t)) continue;
        if (tem[t]) { prev = t; continue; }
        int at = 0; if (prev >= 0) { int p = ini_bt_pos(seq, n, prev); if (p >= 0) at = p + 1; }
        ini_bt_ins(seq, &n, at, t); tem[t] = 1; prev = t;
    }
    /* o resto (nunca arrumado): no fim da zona padrão dele */
    int ordp[EB_N], zd[EB_N], m = ini_barra_ordem(ordp, zd);
    for (int i = 0; i < m; i++) { int k = ordp[i]; if (tem[k] || !ini_bt_vale(k)) continue;
        int at = zd[k] == 0 ? ini_bt_pos(seq, n, BT_D1) : zd[k] == 1 ? ini_bt_pos(seq, n, BT_D2) : n; if (at < 0) at = n;
        ini_bt_ins(seq, &n, at, k); tem[k] = 1; }
    return n;
}
static void ini_bt_grava(const int *seq, int n, const int *on) {
    static char z[3][EB_N][64]; int nz[3]; ini_barra(z, nz);
    int it[3][EB_N], ni[3] = {0, 0, 0}, q = 0;
    for (int h = 0; h < 3; h++) for (int i = 0; i < nz[h]; i++) { int k = est_barra_item_id(z[h][i]); if (k >= 0 && !ini_bt_vale(k)) it[h][ni[h]++] = k; }   /* Sob Medida: o que ela não mostra (menu, volume…) fica no começo da zona onde estava */
    for (int i = 0; i < n; i++) { int t = seq[i]; if (t == BT_D1) q = 1; else if (t == BT_D2) q = 2; else if (t < EB_N && on[t]) it[q][ni[q]++] = t; }
    static char kb[4][64], vb[4][600]; const char *k[4], *v[4];
    for (int h = 0; h < 3; h++) { vb[h][0] = 0; for (int i = 0; i < ni[h]; i++) { size_t l = strlen(vb[h]); snprintf(vb[h] + l, sizeof vb[h] - l, "%s%s", i ? "," : "", EB_ID[it[h][i]]); } }
    vb[3][0] = 0; for (int i = 0; i < n; i++) { size_t l = strlen(vb[3]); snprintf(vb[3] + l, sizeof vb[3] - l, "%s%s", i ? "," : "", seq[i] < EB_N ? EB_ID[seq[i]] : "|"); }
    static const char *K4[4] = {"barra_esq", "barra_centro", "barra_dir", "barra_ordem"};
    for (int i = 0; i < 4; i++) { aj_chave(K4[i], kb[i], sizeof kb[0]); k[i] = kb[i]; v[i] = vb[i]; }
    for (int i = 0; i < 4; i++) conf_ou_rascunho(k[i], v[i]); ini_avisa();
}
/* fluxo da caixa: as fichas em fileiras; zona vazia ganha um alvo tracejado ("Centro") */
static int ini_bt_flui(const int *seq, int n, BtSl *sl, int *nsl, double x0, double y0, double wmax, double rh, double ch) {
    int ns = 0, row = 0, seg = 0, nseg = 0; double x = 0, gap = 8;
#define BT_ADD(t_) do { int tt_ = (t_); double w_ = ini_bt_larg(tt_); if (x > 0 && x + w_ > wmax) { row++; x = 0; } \
        sl[ns++] = (BtSl){x0 + x, y0 + row * rh + (rh - ch) / 2, w_, ch, tt_}; x += w_ + gap; } while (0)
    for (int i = 0; i <= n; i++) {
        int fim = i == n, t = fim ? -1 : seq[i];
        if (fim || t == BT_D1 || t == BT_D2) { if (!nseg) BT_ADD(BT_VAZ + seg); seg++; nseg = 0; if (fim) break; }
        else nseg++;
        BT_ADD(t);
    }
#undef BT_ADD
    *nsl = ns; return row + 1;
}
static void ini_bt_prov(const int *seq, int n, int de, int para, int *out) {   /* seq com a ficha de levada para a posição para */
    int tmp[EB_N + 2], m = 0; for (int i = 0; i < n; i++) if (i != de) tmp[m++] = seq[i];
    for (int i = 0, j = 0; i < n; i++) out[i] = i == para ? seq[de] : tmp[j++];
}
static void ini_termometro(double cx, double cy, double s, const char *cor, double a) {
    double k = s / 24.0; est_cor(cr, cor, a); cairo_set_line_width(cr, 2 * k);
    est_ret(cr, cx - 3 * k, cy - 10 * k, 6 * k, 13 * k, 3 * k); cairo_stroke(cr);
    cairo_arc(cr, cx, cy + 6 * k, 4.6 * k, 0, 2 * M_PI); cairo_fill(cr); cairo_rectangle(cr, cx - 1.2 * k, cy - 5 * k, 2.4 * k, 9 * k); cairo_fill(cr);
}
static void ini_chip(int k, int on, double x, double y, double w, double h, int flutua) {
    double r = EST_98 ? 3 : h / 2; const char *cor = on ? T.destaque : "#8a9bb0";
    if (flutua) { est_cor(cr, "#000000", T.escuro ? 0.45 : 0.25); est_ret(cr, x + 2, y + 6, w, h, r); cairo_fill(cr); }
    if (on) { est_cor(cr, cor, 1); est_ret(cr, x, y, w, h, r); cairo_fill(cr); }
    else { est_cor(cr, flutua ? T.cartao : cor, flutua ? 1 : (T.escuro ? 0.14 : 0.07)); est_ret(cr, x, y, w, h, r); cairo_fill(cr);
           est_cor(cr, cor, 0.6); cairo_set_line_width(cr, 1.4); est_ret(cr, x + 0.7, y + 0.7, w - 1.4, h - 1.4, r - 0.7); cairo_stroke(cr); }
    const char *ct = on ? "#ffffff" : T.texto; double a = on ? 1 : 0.5, ic = 18, cx = x + 12 + ic / 2, cy = y + h / 2;
    if (INI_GLIFO[k]) est_glifo(cr, INI_GLIFO[k], cx, cy, ic, ct, a); else ini_termometro(cx, cy, ic, ct, a);
    double tam = EST_M.rotulo - 1; est_cor(cr, ct, on ? 1 : 0.6);
    est_rotulo(cr, _(INI_NOME[k]), x + 12 + ic + 8, y + h / 2 + tam * EST_FONTE * 0.36, w - (12 + ic + 8) - 10, tam, 1, 0);
}
static void ini_bt_caixa(int registra) {   /* desenha as fichas (e a ficha flutuante, no arrasto) */
    int seq[EB_N + 2], on[EB_N], n;
    if (ARR.ativo && ARR.tipo == 1) { n = ARR.n; ini_bt_prov(ARR.seq, n, ARR.de, ARR.para, seq); memcpy(on, ARR.on, sizeof on); }
    else n = ini_bt_seq(seq, on);
    ini_bt_flui(seq, n, bt_sl, &bt_nsl, BG.x0, BG.y0, BG.wmax, BG.rh, BG.ch);
    int arr_tok = ARR.ativo && ARR.tipo == 1 ? ARR.seq[ARR.de] : -999;
    static const char *ZN[3] = {N_("Esquerda"), N_("Centro"), N_("Direita")};
    for (int i = 0; i < bt_nsl; i++) {
        BtSl *s = &bt_sl[i]; int t = s->tok;
        if (t == arr_tok) {   /* o lugar onde a ficha vai cair */
            static const double tr[2] = {5, 4}; est_cor(cr, T.destaque, 0.8); cairo_set_line_width(cr, 1.6); cairo_set_dash(cr, tr, 2, 0);
            est_ret(cr, s->x + 1, s->y + 1, s->w - 2, s->h - 2, EST_98 ? 3 : s->h / 2 - 1); cairo_stroke(cr); cairo_set_dash(cr, NULL, 0, 0);
            est_cor(cr, T.destaque, 0.10); est_ret(cr, s->x + 1, s->y + 1, s->w - 2, s->h - 2, EST_98 ? 3 : s->h / 2 - 1); cairo_fill(cr); continue;
        }
        if (t < EB_N) { ini_chip(t, on[t], s->x, s->y, s->w, s->h, 0); if (registra) zt(s->x, s->y - 2, s->w, s->h + 4, 2000 + t); }
        else if (t == BT_D1 || t == BT_D2) { est_cor(cr, T.texto2, 0.7); est_ret(cr, s->x + s->w / 2 - 2, s->y - 3, 4, s->h + 6, 2); cairo_fill(cr); }
        else {   /* zona vazia */
            static const double tr[2] = {4, 4}; est_cor(cr, T.texto2, 0.55); cairo_set_line_width(cr, 1.2); cairo_set_dash(cr, tr, 2, 0);
            est_ret(cr, s->x + 1, s->y + 1, s->w - 2, s->h - 2, EST_98 ? 3 : s->h / 2 - 1); cairo_stroke(cr); cairo_set_dash(cr, NULL, 0, 0);
            est_cor(cr, T.texto2, 0.8); est_rotulo(cr, _(ZN[t - BT_VAZ]), s->x + s->w / 2, s->y + s->h / 2 + (EST_M.rotulo - 2) * EST_FONTE * 0.36, s->w - 10, EST_M.rotulo - 2, 0, 1);
        }
    }
    if (arr_tok != -999) {
        double x = ARR.fx - ARR.offx, y = ARR.fy - ARR.offy;
        if (x < BG.cx + 2) x = BG.cx + 2;
        if (x + ARR.w > BG.cx + BG.cw - 2) x = BG.cx + BG.cw - 2 - ARR.w;
        if (y < BG.cy + 2) y = BG.cy + 2;
        if (y + ARR.h > BG.cy + BG.chh - 8) y = BG.cy + BG.chh - 8 - ARR.h;
        ini_chip(arr_tok, ARR.on[arr_tok], x, y - 3, ARR.w, ARR.h, 1);
    }
}
static int ini_bt_para(void) {
    /* onde a ficha cairia: a posição p cujo arranjo (com a ficha em p) deixa o lugar dela mais perto do centro da ficha
       flutuante. Depende só do dedo (não do alvo atual): não oscila, e o lugar tracejado fica sempre debaixo do dedo
       (o que se vê é onde cai). Medir no arranjo SEM a ficha foi tentado e descartado: o fluxo das fileiras muda e o
       alvo tracejado aparecia longe do dedo. */
    double fx = ARR.fx - ARR.offx + ARR.w / 2, fy = ARR.fy - ARR.offy + ARR.h / 2, bd = 1e18; int best = ARR.para, tok = ARR.seq[ARR.de];
    BtSl sl[EB_N + 8]; int ns, seq[EB_N + 2];
    /* o dedo em cima do alvo tracejado de uma zona vazia (no que está na tela agora) = essa zona, sem medir distâncias
       (25/12: com fileiras quebrando, o arranjo "na zona" às vezes punha a ficha longe do alvo e ela nunca entrava) */
    for (int i = 0; i < bt_nsl; i++) {
        int t = bt_sl[i].tok;
        if (t < BT_VAZ || t > BT_VAZ + 2) continue;
        if (fx < bt_sl[i].x - 10 || fx > bt_sl[i].x + bt_sl[i].w + 10 || fy < bt_sl[i].y - 8 || fy > bt_sl[i].y + bt_sl[i].h + 8) continue;
        int k = t - BT_VAZ; if (k == 2) return ARR.n - 1;
        int m = 0; for (int j = 0; j < ARR.n; j++) { if (j == ARR.de) continue; if (ARR.seq[j] == (k == 0 ? BT_D1 : BT_D2)) return m; m++; }
    }
    for (int p = 0; p < ARR.n; p++) {
        ini_bt_prov(ARR.seq, ARR.n, ARR.de, p, seq); ini_bt_flui(seq, ARR.n, sl, &ns, BG.x0, BG.y0, BG.wmax, BG.rh, BG.ch);
        for (int i = 0; i < ns; i++) if (sl[i].tok == tok) { double dx = sl[i].x + sl[i].w / 2 - fx, dy = (sl[i].y + sl[i].h / 2 - fy) * 2.5, dd = dx * dx + dy * dy + abs(p - ARR.para) * 4.0; if (dd < bd) { bd = dd; best = p; } }   /* empate (mesmo lugar na tela, só a divisória muda): fica o mais perto do atual */
    }
    return best;
}
/* ---- dock: ícones (desenho comum ao normal e ao arrasto) ---- */
static void ini_dk_icone(int i, double cx, double ry, int flutua) {
    double cell = DG.cell, ih = flutua ? DG.ih * 1.15 : DG.ih;
    if (flutua) { est_cor(cr, T.cartao, 0.92); est_ret(cr, cx + 2, ry + 2, cell - 4, DG.rh - 4, 12); cairo_fill(cr);
                  est_cor(cr, T.destaque, 0.9); cairo_set_line_width(cr, 2); est_ret(cr, cx + 2, ry + 2, cell - 4, DG.rh - 4, 12); cairo_stroke(cr); }
    if (INI_IC[i].ico) est_desenha_icone(cr, INI_IC[i].ico, cx + (cell - ih) / 2, ry + 8 - (flutua ? 3 : 0), ih);
    est_cor(cr, T.texto, 1); est_rotulo(cr, INI_IC[i].nome, cx + cell / 2, ry + 8 + DG.ih + 16 * EF(), cell - 6, 11.5, 0, 1);
}
static void ini_dk_caixa(int registra) {
    int ord[24], n = DG.nvis; for (int j = 0; j < n; j++) ord[j] = j;
    int arr = ARR.ativo && ARR.tipo == 2;
    if (arr) { int tmp[24], m = 0; for (int j = 0; j < n; j++) if (j != ARR.de) tmp[m++] = j; for (int j = 0, q = 0; j < n; j++) ord[j] = j == ARR.para ? ARR.de : tmp[q++]; }
    for (int j = 0; j < n; j++) {
        int i = ord[j]; double cx = DG.x0 + (j % DG.por) * DG.cell, ry = DG.y0 + (j / DG.por) * DG.rh;
        if (arr && i == ARR.de) { static const double tr[2] = {5, 4}; est_cor(cr, T.destaque, 0.8); cairo_set_line_width(cr, 1.6); cairo_set_dash(cr, tr, 2, 0);
            est_ret(cr, cx + 4, ry + 4, DG.cell - 8, DG.rh - 8, 12); cairo_stroke(cr); cairo_set_dash(cr, NULL, 0, 0); continue; }
        ini_dk_icone(i, cx, ry, 0);
        if (registra) zt(cx + 4, ry + 4, DG.cell - 8, DG.rh - 8, 2450 + i);
    }
    if (arr) {
        double x = ARR.fx - ARR.offx, y = ARR.fy - ARR.offy;
        if (x < DG.cx + 2) x = DG.cx + 2;
        if (x + DG.cell > DG.cx + DG.cw - 2) x = DG.cx + DG.cw - 2 - DG.cell;
        if (y < DG.cy + 2) y = DG.cy + 2;
        if (y + DG.rh > DG.cy + DG.chh - 2) y = DG.cy + DG.chh - 2 - DG.rh;
        ini_dk_icone(ARR.de, x, y, 1);
    }
}
static int ini_dk_para(void) {
    double fx = ARR.fx - ARR.offx + DG.cell / 2, fy = ARR.fy - ARR.offy + DG.rh / 2, bd = 1e18; int best = ARR.para;
    for (int j = 0; j < DG.nvis; j++) { double dx = DG.x0 + (j % DG.por + 0.5) * DG.cell - fx, dy = DG.y0 + (j / DG.por + 0.5) * DG.rh - fy, dd = dx * dx + dy * dy; if (dd < bd) { bd = dd; best = j; } }
    return best;
}
static void ini_dk_grava(int de, int para) {
    char it[24][64]; int n; ini_dock_le(it, &n);   /* 26/12: no rascunho (o est_dock_ordem gravaria na hora) */
    if (est_ordem_move(it, n, de, para)) { char v[900]; ini_junta(it, n, v, sizeof v); aj_grava("dock", v); }
    ini_avisa();
}
/* ---- arrasto: começar (segurou), mover, soltar ---- */
static int arr_segurar_ms(void) { const char *e = getenv("CONF_SEGURAR_MS"); return e && *e ? atoi(e) : 400; }
static int arr_pode(int z) { return sec == S_INICIO && !ed_cortina && ((z >= 2000 && z < 2000 + EB_N) || (z >= 2450 && z < 2450 + DG.nvis)); }
static void desenha(void);
static void desenha_arrasto(void);
static void arr_inicia(int z, int x, int y) {
    ARR.ativo = 1; ARR.fx = x; ARR.fy = y; ARR.rows_min = 0;
    if (z < 2000 + EB_N) {
        int k = z - 2000; ARR.tipo = 1; ARR.n = ini_bt_seq(ARR.seq, ARR.on); ARR.de = ARR.para = ini_bt_pos(ARR.seq, ARR.n, k);
        if (ARR.de < 0) { ARR.ativo = 0; return; }
        for (int i = 0; i < bt_nsl; i++) if (bt_sl[i].tok == k) { ARR.offx = x - bt_sl[i].x; ARR.offy = y - bt_sl[i].y; ARR.w = bt_sl[i].w; ARR.h = bt_sl[i].h; }
        /* reserva: a caixa não pode crescer no meio do arrasto (uma fileira a mais, se algum lugar pedir) */
        BtSl sl[EB_N + 8]; int ns, seq[EB_N + 2], mx = BG.rows;
        for (int p = 0; p < ARR.n; p++) { ini_bt_prov(ARR.seq, ARR.n, ARR.de, p, seq); int r = ini_bt_flui(seq, ARR.n, sl, &ns, BG.x0, BG.y0, BG.wmax, BG.rh, BG.ch); if (r > mx) mx = r; }
        ARR.rows_min = mx;
    } else {
        int i = z - 2450; ARR.tipo = 2; ARR.n = DG.nvis; ARR.de = ARR.para = i;
        ARR.offx = x - (DG.x0 + (i % DG.por) * DG.cell); ARR.offy = y - (DG.y0 + (i / DG.por) * DG.rh); ARR.w = DG.cell; ARR.h = DG.rh;
    }
    desenha();   /* inteiro uma vez (a reserva e o realce do aperto); depois só a caixa */
}
static void arr_move(int x, int y) {
    ARR.fx = x; ARR.fy = y;
    ARR.para = ARR.tipo == 1 ? ini_bt_para() : ini_dk_para();
    desenha_arrasto();
}
static void arr_termina(void) {
    if (ARR.ativo && ARR.para != ARR.de) {
        if (ARR.tipo == 1) { int seq[EB_N + 2]; ini_bt_prov(ARR.seq, ARR.n, ARR.de, ARR.para, seq); ini_bt_grava(seq, ARR.n, ARR.on); }
        else ini_dk_grava(ARR.de, ARR.para);
        ARR.feitos++;
    }
    ARR.ativo = 0; ARR.cand = -1; ARR.rows_min = 0;
}
/* ---- listas suspensas desta seção: "Abrir o Menu em" e "Nomes dos apps" ---- */
static EstLista ini_lst; static int ini_lst_qual; static char ini_lst_v[EST_LISTA_MAX][64];
static double ini_campo_menu[4], ini_campo_nomes[4];
static const char *MENU_CATS[] = {N_("Internet"), N_("Escritório"), N_("Multimídia"), N_("Jogos"), N_("Emuladores"), N_("Utilitários"),
                                  N_("Desenvolvimento"), N_("Diagnóstico"), N_("Segurança"), N_("Sistema"), N_("Outros")};
#define NMENU_CATS ((int)(sizeof MENU_CATS / sizeof MENU_CATS[0]))
static const char *ini_menu_def(void) { return aj_atual() == 2 ? "todos" : "inicio"; }
static void ini_menu_nome(const char *v, char *o, size_t n) {
    if (!strncmp(v, "cat:", 4)) { snprintf(o, n, "%s", _(v + 4)); return; }
    static const char *ABA_ID_[5] = {"inicio", "favoritos", "recentes", "todos", "ultima"};
    for (int i = 0; i < 5; i++) if (!strcmp(v, ABA_ID_[i])) { static const char *N5[5] = {N_("Início"), N_("Favoritos"), N_("Recentes"), N_("Todos"), N_("A última usada")}; snprintf(o, n, "%s", _(N5[i])); return; }
    snprintf(o, n, "%s", _("Início"));
}
static void ini_lista_menu(void) {
    const char *rot[EST_LISTA_MAX], *ico[EST_LISTA_MAX]; static char rb[EST_LISTA_MAX][64], ib[EST_LISTA_MAX][48];
    static const char *ID5[5] = {"inicio", "favoritos", "recentes", "todos", "ultima"}, *IC5[5] = {"casa", "estrela", "relogio", "grade", "setas"};
    const char *cur = aj_le("menu_aba", ini_menu_def()); int n = 0, sel = -1;
    for (int k = 0; k < 5; k++) { if (aj_atual() == 2 && k != 3) continue;   /* a gaveta da Sob Medida: Todos ou uma categoria */
        snprintf(ini_lst_v[n], 64, "%s", ID5[k]); ini_menu_nome(ID5[k], rb[n], 64); snprintf(ib[n], 48, "%s", IC5[k]); n++; }
    for (int c = 0; c < NMENU_CATS && n < EST_LISTA_MAX; c++) { snprintf(ini_lst_v[n], 64, "cat:%s", MENU_CATS[c]); snprintf(rb[n], 64, "%s", _(MENU_CATS[c])); snprintf(ib[n], 48, "cat:%s", MENU_CATS[c]); n++; }
    for (int i = 0; i < n; i++) { rot[i] = rb[i]; ico[i] = ib[i]; if (!strcmp(ini_lst_v[i], cur)) sel = i; }
    ini_lst_qual = 1; est_lista_abre(&ini_lst, n, rot, ico, sel, ini_campo_menu[0], ini_campo_menu[1], ini_campo_menu[2], ini_campo_menu[3]);
}
static void ini_lista_nomes(void) {
    const char *rot[3]; int sel = ini_idx(NOMES_ID, 3, aj_le("grade_nomes", "auto"));
    for (int i = 0; i < 3; i++) { rot[i] = _(NOMES_N[i]); snprintf(ini_lst_v[i], 64, "%s", NOMES_ID[i]); }
    ini_lst_qual = 2; est_lista_abre(&ini_lst, 3, rot, NULL, sel, ini_campo_nomes[0], ini_campo_nomes[1], ini_campo_nomes[2], ini_campo_nomes[3]);
}
static void ini_lista_toque(int z) {
    int r = est_lista_toque(&ini_lst, z); if (r < 0) return;
    if (ini_lst_qual == 1) aj_grava("menu_aba", ini_lst_v[r]); else aj_grava("grade_nomes", ini_lst_v[r]);
    ini_avisa();
}
/* campo suspenso: pílula com o valor e "▾", alinhada à direita; guarda o retângulo (a lista abre junto dele) */
static void campo_suspenso(double ry, const char *val, int id, double w, double *ret) {
    double f = (W < 600 ? 0.8 : 1) * EST_M.botao_f, bh = EST_M.botao_h; w *= f; double maxw = CW() - 150 * EF(); if (w > maxw) w = maxw;
    double x = XDIR() - w, y = ry + (GLH - bh) / 2; pend_limite(x);
    est_cor(cr, T.texto2, T.escuro ? 0.18 : 0.10); est_ret(cr, x, y, w, bh, EST_98 ? 3 : bh / 2); cairo_fill(cr);
    est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 1.5); est_ret(cr, x + 0.75, y + 0.75, w - 1.5, bh - 1.5, EST_98 ? 3 : bh / 2 - 0.75); cairo_stroke(cr);
    double tam = W < 600 ? EST_M.rotulo - 2 : EST_M.rotulo - 1; est_cor(cr, T.texto, 1);
    est_rotulo(cr, val, x + 16, y + bh / 2 + tam * EST_FONTE * 0.36, w - 16 - 30, tam, 1, 0);
    est_cor(cr, T.destaque, 1); cairo_move_to(cr, x + w - 24, y + bh / 2 - 3); cairo_line_to(cr, x + w - 14, y + bh / 2 - 3); cairo_line_to(cr, x + w - 19, y + bh / 2 + 3); cairo_close_path(cr); cairo_fill(cr);
    zt(x - 4, y - 6, w + 8, bh + 12, id);
    ret[0] = x; ret[1] = y; ret[2] = w; ret[3] = bh;
}
static void secao_inicio(void) {
    int a = aj_atual();
    if (a == 3) {   /* Retrô: usa a barra e o menu do IceWM; nada desta seção vale para ela */
        grupo_a("ajustes", NULL, 1); info(_("Retrô"), _("usa a barra e o menu do IceWM"));
        texto_solto(_("A barra, o dock, a grade e a cortina existem na Clássica, na Completa e na Sob Medida. Troque de interface em Aparência → Interface."), 3);
        return;
    }
    if (ed_cortina) { ini_cortina_editar(); return; }
    ini_previa();
    /* barra superior (3.3, §24): chips com ícone; toque curto liga/desliga; segurar e arrastar muda a ordem e a zona */
    {   double ch = ini_ch(), rh = ch + 14, pad = EST_M.pad; ini_bt_mede(CW() - 2 * pad);
        int seq[EB_N + 2], on[EB_N], n; BtSl tmp[EB_N + 8]; int ns;
        if (ARR.ativo && ARR.tipo == 1) { n = ARR.n; ini_bt_prov(ARR.seq, n, ARR.de, ARR.para, seq); } else n = ini_bt_seq(seq, on);
        int nr = ini_bt_flui(seq, n, tmp, &ns, 0, 0, CW() - 2 * pad, rh, ch);
        if (ARR.ativo && ARR.tipo == 1 && ARR.rows_min > nr) nr = ARR.rows_min;
        grupo_fecha(); ancora("barra");
        grupo_lh(_("BARRA SUPERIOR"), nr, rh); linha_sem_div = 1;
        for (int r = 0; r < nr; r++) linha(NULL, NULL);
        BG.x0 = X0() + pad; BG.y0 = G0; BG.wmax = CW() - 2 * pad; BG.rh = rh; BG.ch = ch; BG.cx = X0(); BG.cy = G0; BG.cw = CW(); BG.chh = nr * rh; BG.rows = nr;
        ini_bt_caixa(!ARR.ativo);
        texto_solto(a == 2 ? _("Toque para mostrar ou esconder. Segure e arraste para mudar a ordem; os dois risquinhos separam esquerda, centro e direita. O menu da Sob Medida fica sempre à esquerda.")
                           : _("Toque para mostrar ou esconder. Segure e arraste para mudar a ordem; os dois risquinhos separam esquerda, centro e direita."), 4);
    }
    /* dock */
    {   char it[24][64]; int n; ini_dock_le(it, &n); ini_icones(it, n);
        if (a != 2) {
            grupo_a("dock", _("DOCK"), 3);
            {   int p = ini_idx(DOCK_POS, 4, aj_le("dock_pos", "baixo")), cabe4 = CW() - 150 * EF() >= 4 * 78, nn = 0, ids[4], sel = 0; const char *rt[4];
                static const int ORD[4] = {0, 1, 2, 3};
                for (int k = 0; k < 4; k++) { int q = ORD[k]; if (q == 1 && !cabe4 && p != 1) continue;
                    static const char *CURTO[4] = {N_("Embaixo"), N_("Em cima"), N_("Esquerda"), N_("Direita")};
                    rt[nn] = _(CURTO[q]); ids[nn] = 2420 + q; if (q == p) sel = nn; nn++; }
                if (seg_cabe(nn, rt, nn * 92)) segmentado(linha(_("Posição"), NULL), nn, rt, sel, ids, nn * 92);
                else { linha(_("Posição"), NULL); segmentado(linha(NULL, NULL), nn, rt, sel, ids, -1); } }
            {   const char *rt[3] = {_("P"), _("M"), _("G")}; int ids[3] = {2425, 2426, 2427};
                segmentado(linha_a("dock_tam", _("Tamanho"), _("dos ícones do dock")), 3, rt, ini_tam_sel(), ids, 156); }
            chave_lig(linha(_("De ponta a ponta"), _("o dock ocupa a largura toda")), !strcmp(aj_le("dock_alinha", "centro"), "esticado"), 2021);
        } else { grupo_fecha(); ancora("dock"); est_cor(cr, T.texto2, 1); est_rotulo(cr, _("DOCK"), X0() + 6, Y + EST_M.grupo_h - 8, CW() - 6, EST_M.grupo, 1, 0); Y += EST_M.grupo_h; }
        /* apps: ícones reais com o nome */
        double cell = W < 600 ? 72 : 82, ih = 40, rh = ih + 30 * EF() + 14;
        int por = (int)((CW() - 2 * EST_M.pad) / cell); if (por < 1) por = 1;
        int rows = n ? (n + por - 1) / por : 1; if (rows > 3) rows = 3;
        grupo_lh(NULL, rows, rh); linha_sem_div = 1;
        if (!n) info(_("Nenhum app"), _("segure um app no Menu e toque em Fixar no dock"));
        DG.x0 = X0() + EST_M.pad; DG.y0 = G0; DG.cell = cell; DG.rh = rh; DG.ih = ih; DG.por = por; DG.cx = X0(); DG.cy = G0; DG.cw = CW(); DG.chh = rows * rh;
        DG.nvis = n < rows * por ? n : rows * por; if (DG.nvis > ini_nic) DG.nvis = ini_nic;
        for (int r = 0; r < rows && n; r++) linha(NULL, NULL);
        if (n) ini_dk_caixa(!ARR.ativo);   /* 3.3: segurar e arrastar um ícone muda a ordem (dock=) */
        grupo(NULL, 1);
        { double ry = linha(_("Editar na tela inicial ›"), _("aqui: segure um ícone e arraste para mudar a ordem. Na tela inicial: segure um ícone do dock para Tirar da dock. Para pôr, segure o app no Menu."));
          zt(X0(), ry, CW(), GLH, 2442); }
        if (a == 2) texto_solto(_("Na Sob Medida a dock fica sempre embaixo, com até 6 apps."), 2);
    }
    /* grade: miniaturas das grades que cabem */
    {   int C, L; ini_grade_le(&C, &L); int ng = 0, gi[5];
        for (int k = 0; k < 5; k++) if (est_grade_cabe(GR_C[k], GR_L[k], 800, 480, 30)) gi[ng++] = k;
        int sw = 800, sh = 480; if (lado_girado()) { sw = 480; sh = 800; }
        double pad = EST_M.pad, gap = 10, minw = 84; int cols = (int)((CW() - 2 * pad + gap) / (minw + gap)); if (cols > ng) cols = ng; if (cols < 1) cols = 1;
        int rows = (ng + cols - 1) / cols; double cw = (CW() - 2 * pad - (cols - 1) * gap) / cols; if (cw > 120) cw = 120;
        double mh = sw > sh ? cw * 0.6 : cw * 1.0, mw = sw > sh ? cw : cw * 0.6, rh = mh + 18 * EF() + 22;
        grupo_fecha(); ancora("grade");
        grupo_lh(_("GRADE"), rows, rh); linha_sem_div = 1;
        for (int r = 0; r < rows; r++) { double ry = linha(NULL, NULL);
            for (int k = 0; k < cols; k++) { int j = r * cols + k; if (j >= ng) break; int g = gi[j];
                double x = X0() + pad + k * (cw + gap), mx = x + (cw - mw) / 2, my = ry + 8; int sel = GR_C[g] == C && GR_L[g] == L;
                est_cor(cr, T.escuro ? "#22303f" : "#dfe8f2", 1); est_ret(cr, mx, my, mw, mh, 5); cairo_fill(cr);
                est_cor(cr, T.barra, 1); cairo_rectangle(cr, mx + 2, my + 2, mw - 4, 4); cairo_fill(cr);
                int gc = sw < sh ? GR_C[g] : GR_L[g], gl = sw < sh ? GR_L[g] : GR_C[g]; double gy = my + 8, gh = mh - 10;
                est_cor(cr, sel ? T.destaque : T.texto2, sel ? 0.9 : 0.55);
                for (int ii = 0; ii < gc; ii++) for (int jj = 0; jj < gl; jj++) { double s = fmin(mw / gc, gh / gl) * 0.55;
                    est_ret(cr, mx + (ii + 0.5) * mw / gc - s / 2, gy + (jj + 0.5) * gh / gl - s / 2, s, s, s / 4); cairo_fill(cr); }
                if (sel) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 3); est_ret(cr, mx - 3, my - 3, mw + 6, mh + 6, 7); cairo_stroke(cr); }
                char t[24]; snprintf(t, sizeof t, "%d × %d", GR_C[g], GR_L[g]);
                est_cor(cr, sel ? T.texto : T.texto2, 1); est_rotulo(cr, t, x + cw / 2, my + mh + 16 * EF(), cw, 12.5, sel, 1);
                zt(x, ry + 4, cw, mh + 18 * EF() + 12, 2410 + g); }
        }
        grupo(NULL, 1);
        { char sub[80]; snprintf(sub, sizeof sub, _("agora %d × %d; colunas, fileiras e nomes"), C, L);
          double ry = linha(ini_pers ? _("Personalizar ▴") : _("Personalizar ›"), sub); zt(X0(), ry, CW(), GLH, 2441); }
        if (ini_pers) { char v[32];
            grupo(NULL, 3);
            snprintf(v, sizeof v, "%d", C); controle(linha(_("Colunas"), _("no retrato (na paisagem viram fileiras)")), v, 2030, 2031);
            snprintf(v, sizeof v, "%d", L); controle(linha(_("Fileiras"), _("no retrato")), v, 2032, 2033);
            campo_suspenso(linha(_("Nomes dos apps"), _("automático: só quando o ícone tem espaço")), _(NOMES_N[ini_idx(NOMES_ID, 3, aj_le("grade_nomes", "auto"))]), 2024, 170, ini_campo_nomes); }
    }
    /* cortina */
    {   int lig = atoi(aj_le("cortina_ligada", "1")) != 0;
        grupo_a("cortina", _("CORTINA"), lig ? 2 : 1);
        chave_lig(linha(_("Ligada"), _("puxe a barra de cima para baixo")), lig, 2040);
        if (lig) { double ry = linha(_("Editar cortina ›"), _("botões, ordem, brilho e volume")); zt(X0(), ry, CW(), GLH, 2443); }
    }
    /* menu */
    grupo_a("menu", _("MENU"), 1);
    { char v[64]; ini_menu_nome(aj_le("menu_aba", ini_menu_def()), v, sizeof v);   /* 3.3: lista suspensa */
      campo_suspenso(linha(_("Abrir o Menu em"), a == 2 ? _("na Sob Medida: a gaveta abre em Todos ou na categoria") : _("a aba que aparece ao abrir o Menu")), v, 2050, 200, ini_campo_menu); }
    usar_tambem("replicar");
    grupo(NULL, 1);
    botao_dir_w(linha_a("restaurar", _("Restaurar o padrão"), _("só desta interface")), confirma == 5 ? _("Toque de novo: restaurar") : _("Restaurar"), T.perigo, confirma != 5, 2060, 190, 0);
}
static const char *REP_INICIO[] = {"dock", "dock_pos", "dock_alinha", "dock_cel", "barra_esq", "barra_centro", "barra_dir", "grade", "grade_nomes", "menu_aba", "cortina", "cortina_controles", "cortina_ligada", "barra_ordem"};
#define NREP_INICIO ((int)(sizeof REP_INICIO / sizeof REP_INICIO[0]))
static void inicio_toque(int z) {
    char it[24][64]; int n;
    if (z >= 2000 && z < 2000 + EB_N) { int seq[EB_N + 2], on[EB_N], n = ini_bt_seq(seq, on), k = z - 2000; if (ini_bt_pos(seq, n, k) < 0) return;
        on[k] = !on[k]; ini_bt_grava(seq, n, on); return; }   /* 3.3: liga/desliga no mesmo lugar */
    if (z >= 2450 && z < 2480) return;   /* ícone do dock: só arrasta */
    if (z >= 2430 && z <= 2433) { static const char *A[4] = {"barra", "grade", "dock", "cortina"}; sec_vai(S_INICIO, A[z - 2430]); return; }   /* prévia = mapa */
    if (z == 2440) { ed_cortina = 0; sec_vai(S_INICIO, "cortina"); return; }
    if (z == 2443) { sec_vai(S_INICIO, "editar_cortina"); return; }
    if (z == 2441) { ini_pers = !ini_pers; return; }
    if (z >= 2410 && z < 2415) { int g = z - 2410; char v[16]; snprintf(v, sizeof v, "%dx%d", GR_C[g], GR_L[g]); aj_grava("grade", v); ini_avisa(); return; }
    if (z >= 2420 && z <= 2423) { aj_grava("dock_pos", DOCK_POS[z - 2420]); ini_avisa(); return; }
    if (z >= 2425 && z <= 2427) {
        int m = ini_tam_padrao(), c = z == 2425 ? 80 : z == 2426 ? m : 128; char v[8]; snprintf(v, sizeof v, "%d", c);
        if (z == 2426) { char kk[64]; aj_chave("dock_cel", kk, sizeof kk); conf_ou_rascunho(kk, NULL); } else aj_grava("dock_cel", v);
        ini_avisa(); return;
    }
    if (z == 2020) { ini_cicla("dock_pos", "baixo", DOCK_POS, 4); return; }
    if (z == 2021) { const char *o[2] = {"centro", "esticado"}; ini_cicla("dock_alinha", "centro", o, 2); return; }
    if (z == 2022 || z == 2023) {
        int c = conf_le_itf_de("dock_cel", aj_itf(), NULL) ? atoi(aj_le("dock_cel", "112")) : ini_cel_padrao();
        c += z == 2023 ? 8 : -8; int min = strcmp(aj_le("dock_pos", "baixo"), "cima") ? EST_ALVO_BAIXO : 40;
        if (c < min) c = min;
        if (c > 128) c = 128;
        char v[8]; snprintf(v, sizeof v, "%d", c); aj_grava("dock_cel", v); ini_avisa(); return;
    }
    if (z == 2024) { ini_lista_nomes(); return; }
    if (z >= 2030 && z <= 2033) {
        int C, L; ini_grade_le(&C, &L);
        if (z == 2030) C--; else if (z == 2031) C++; else if (z == 2032) L--; else L++;
        if (C < 3 || C > 10 || L < 5 || L > 16) { snprintf(aviso, sizeof aviso, "%s", _("A grade vai de 3 × 5 a 10 × 16.")); return; }
        if (!est_grade_cabe(C, L, 800, 480, 30)) { snprintf(aviso, sizeof aviso, "%s", _("Não cabe: os ícones ficariam pequenos demais.")); return; }
        char v[16]; snprintf(v, sizeof v, "%dx%d", C, L); aj_grava("grade", v); ini_avisa(); return;
    }
    if (z == 2040) { aj_grava("cortina_ligada", atoi(aj_le("cortina_ligada", "1")) ? "0" : "1"); ini_avisa(); return; }
    if (z == 2041 || z == 2042) {
        const char *cc = aj_le("cortina_controles", "brilho,volume"); int b = strstr(cc, "brilho") != NULL, v = strstr(cc, "volume") != NULL;
        if (z == 2041) b = !b; else v = !v;
        aj_grava("cortina_controles", b && v ? "brilho,volume" : b ? "brilho" : v ? "volume" : "nenhum"); ini_avisa(); return;
    }
    if (z == 2050) { ini_lista_menu(); return; }
    if (z == 2060) {
        if (confirma != 5) { confirma = 5; return; }
        confirma = 0; static char kb[NREP_INICIO][64]; const char *k[NREP_INICIO], *nulo[NREP_INICIO];
        for (int i = 0; i < NREP_INICIO; i++) { aj_chave(REP_INICIO[i], kb[i], sizeof kb[0]); k[i] = kb[i]; nulo[i] = NULL; }
        (void)nulo; for (int i = 0; i < NREP_INICIO; i++) conf_ou_rascunho(k[i], NULL);
        snprintf(aviso, sizeof aviso, "%s", rs_n ? _("Padrão de fábrica na prévia: toque em Aplicar.") : _("Tela inicial de fábrica nesta interface.")); return;
    }
    if (z >= 2100 && z < 2196) { ini_dock_le(it, &n); int i = (z - 2100) / 4, op = (z - 2100) % 4; if (op > 2 || i >= n) return;
        ini_move(it, n, i, op); ini_grava_lista("dock", it, op == 2 ? n - 1 : n); return; }
    if (z >= 2200 && z < 2264) { n = ini_lista(aj_le("cortina", ct_padrao(ini_casca())), it, CT_MAX); int i = (z - 2200) / 4, op = (z - 2200) % 4; if (op > 2 || i >= n) return;
        ini_move(it, n, i, op); ini_grava_lista("cortina", it, op == 2 ? n - 1 : n); return; }
    if (z >= 2300 && z < 2364) { int k = z - 2300; if (k >= ini_nadd) return; n = ini_lista(aj_le("cortina", ct_padrao(ini_casca())), it, CT_MAX);
        if (n >= CT_MAX) return; snprintf(it[n++], 64, "%s", ini_add[k]); ini_grava_lista("cortina", it, n); return; }
}
static void luz_muda(const char *k, int passo, int def, int min, int max, int ciclo) {   /* C8: grava e aplica na hora */
    int x = conf_le_int(k, def) + passo;
    if (ciclo) { x %= ciclo; if (x < 0) x += ciclo; } else { if (x < min) x = min; if (x > max) x = max; }
    char b[16]; snprintf(b, sizeof b, "%d", x); conf_grava(k, b); est_executa("luz-noturna aplica");
}
static void secao_som(void) {
    char v[16]; int vo = volume_pct(0); snprintf(v, sizeof v, "%d%%", vo < 0 ? 0 : vo);
    grupo(NULL, 2);
    controle(linha_a("volume", _("Volume"), _("os botões físicos + e − também ajustam")), v, 20, 21);
    botao_dir(linha(_("Testar o som"), _("toca um som curto no alto-falante")), _("Tocar teste"), T.destaque, 22);
    /* 3.0: a casa do volume do alarme (era só no Relógio → Ajustes; a chave é a mesma) */
    grupo_a("alarme", _("ALARME"), 1);
    snprintf(v, sizeof v, "%d%%", conf_le_int("relogio_volume_toque", 100));
    controle(linha(_("Volume mínimo do alarme"), _("o alarme sobe o volume até aqui enquanto toca")), v, 200, 201);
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
    double ch = 82 * EF();
    est_cartao(cr, X0(), Y, CW(), ch, 0);
    est_cor(cr, con ? T.ok : "#8a9bb0", 1); cairo_arc(cr, X0() + 40, Y + ch / 2, 24, 0, 2 * M_PI); cairo_fill(cr);
    est_glifo(cr, "wifi", X0() + 40, Y + ch / 2 - 1, 26, "#ffffff", 1);
    est_cor(cr, T.texto, 1);
    int dorme = !strcmp(estado, "dormindo");   /* economia: o rádio volta sozinho ao acender a tela */
    double tw = CW() - (con ? 220 : 100);
    est_rotulo(cr, !ligado ? _("Wi-Fi desligado") : !livre ? _("Reiniciando o módulo Wi-Fi...") : con ? ssid : dorme ? _("Religando o Wi-Fi...") : _("Desconectado"), X0() + 76, Y + 36 * EF(), tw, 17, 1, 0);
    char l2[140]; int dbm = atoi(sinal);
    const char *q = !sinal[0] ? "" : dbm > -55 ? _("excelente") : dbm > -65 ? _("bom") : dbm > -75 ? _("fraco") : _("muito fraco");
    if (con && sinal[0]) snprintf(l2, sizeof l2, _("sinal %s dBm (%s)"), sinal, q);
    else if (con) snprintf(l2, sizeof l2, "%s", _("sinal —"));
    else snprintf(l2, sizeof l2, "%s", !ligado ? _("toque na chave abaixo para ligar") : !livre ? _("o resto do tablet segue normal")
                                     : dorme ? _("economia de energia: volta em alguns segundos") : _("toque em Procurar redes"));
    est_cor(cr, T.texto2, 1); est_rotulo(cr, l2, X0() + 76, Y + 58 * EF(), tw, 12, 0, 0);
    if (con) { double bx = XDIR() - 116, by = Y + ch / 2 - 19; est_pilula(cr, bx, by, 116, 38, _("Esquecer"), T.perigo, 1, 13.5); zt(bx - 4, by - 6, 124, 50, 31); }
    Y += ch + 14;
    /* rádio */
    grupo_a("radio", _("RÁDIO"), ligado ? 2 : 1);
    chave_lig(linha("Wi-Fi", ligado ? _("ligado") : _("desligado: economiza bateria")), ligado, 33);
    if (ligado)   /* 23/12: o ajuste mora em Energia e bateria */
        link_dir(linha(_("Economia de energia"), conf_le_int("wifi_economia", 0) ? _("ligada: o rádio dorme com a tela apagada") : _("desligada")),
                 _("Energia ›"), S_ENERGIA, "economia_wifi");
    if (ligado) {
        char r[48]; snprintf(r, sizeof r, _("Redes salvas (%d)"), nsalvas);
        const char *rot[] = {nredes ? _("Procurar de novo") : _("Procurar redes"), r}, *cor[] = {T.destaque, T.destaque};
        int ct[] = {0, 1}, id[] = {30, 32};
        botoes_largos(2, rot, cor, ct, id);
        secao_wifi_redes();
    }
    /* cabo USB como rede (3.0: a casa; vinha de USB) */
    grupo_a("usb_internet", _("CABO USB COMO REDE"), 1);
    chave_lig(linha(_("Internet do computador pelo cabo"), _("reserva quando não há Wi-Fi (o PC precisa compartilhar a conexão)")), conf_le_int("usb_internet", 0), 185);
    /* servidores do Brisa: só o estado (o token nunca aparece); editar = app ou arquivo no cartão */
    {   static const char *SV_ARQ[] = {"tela", "yt", "info", "heroes", "nas"};
        static const char *SV_NOME[] = {N_("Navegador do Brisa"), "Brisa YT", N_("Tempo, rádio e notícias"), "Heroes III Remoto", N_("NAS (Arquivos e backup)")};
        grupo_fecha(); ancora("servidores"); grupo_lh(_("SERVIDORES DO BRISA"), 5, LHI);
        for (int i = 0; i < 5; i++) { char p[64]; snprintf(p, sizeof p, "/mnt/sd/%s.conf", SV_ARQ[i]);
            info(_(SV_NOME[i]), access(p, R_OK) == 0 ? _("configurado ✓") : _("não configurado")); } }
    if (tem_bin("vpn-fortinet")) { grupo(NULL, 1); link_app(linha_a("vpn", _("VPN Fortinet"), _("conectar fora de casa")), _("Abrir ›"), "vpn-fortinet"); }
    if (!mais_opcoes()) return;
    /* detalhes */
    char mac[32] = "—", drv[64] = "—"; char lk[256];
    FILE *f = fopen("/sys/class/net/wlan0/address", "r"); if (f) { if (fgets(mac, sizeof mac, f)) mac[strcspn(mac, "\n")] = 0; fclose(f); }
    ssize_t n = readlink("/sys/class/net/wlan0/device/driver", lk, sizeof lk - 1);
    if (n > 0) { lk[n] = 0; const char *b = strrchr(lk, '/'); snprintf(drv, sizeof drv, "%s", b ? b + 1 : lk); }
    grupo_fecha(); ancora("detalhes"); grupo_lh(_("DETALHES"), 5, LHI);
    char v[64];
    info(_("Endereço IP"), con && ip[0] ? ip : "—");
    snprintf(v, sizeof v, "%s%s", vel[0] ? vel : "—", vel[0] ? " Mbit/s" : ""); info(_("Velocidade"), con ? v : "—");
    info(_("Potência"), _("fixa (o módulo não permite ajuste)"));
    info(_("Endereço MAC"), mac);
    snprintf(v, sizeof v, "%s", !strcmp(drv, "rtl8xxxu") ? "Realtek RTL8188EUS (rtl8xxxu)" : !strcmp(drv, "mt7601u") ? "MediaTek MT7601U" : drv);
    info(_("Módulo"), v);
    if (ligado) { grupo(NULL, 1); botao_dir_w(linha(_("Reiniciar o módulo"), _("quando o Wi-Fi não responde")), _("Reiniciar o Wi-Fi"), T.destaque, 1, 37, 190, 0); }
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
    est_cor(cr, T.texto, 1); est_texto(cr, campo_loja == 2 ? _("Nome do tablet") : _("Endereço da loja"), px + 20, py + 32, 15, 1, 0, pw - 40);
    est_cor(cr, T.escuro ? "#0e151d" : "#eef3f8", 1); est_ret(cr, px + 20, py + 46, pw - 40, 46, 8); cairo_fill(cr);
    zona(px + 20, py + 46, pw - 40, 46, 83);
    char v[300]; size_t n = strlen(senha); const char *ini = n > 70 ? senha + n - 70 : senha;   /* mostra o fim (onde se digita) */
    snprintf(v, sizeof v, "%s%s▏", n > 70 ? "…" : "", ini);
    { char so[300]; snprintf(so, sizeof so, "%s", n > 70 ? v : senha); if (n > 70) { size_t k = strlen(so); if (k >= 3) so[k - 3] = 0; }
      est_mt_campo(cr, so, v, px + 32, py + 76, 14, pw - 60, py + 54, 30); }   /* seleção (Selecionar 2.1; >70: só tudo) */
    est_cor(cr, T.texto, 1); est_texto(cr, v, px + 32, py + 76, 14, 0, 0, pw - 60);
    est_cor(cr, T.texto2, 1);
    est_texto(cr, aviso[0] ? aviso : campo_loja == 2 ? _("Aparece na tela de entrada (até 40 letras).") : _("Vários endereços separados por espaço: vale o primeiro que responder."), px + 20, py + 112, 11.5, 0, 0, pw - 40);
    double by = py + 128, bw = (pw - 40 - 3 * 10) / 4;
    if (campo_loja == 2) {   /* 3.0: nome do tablet (Segurança) */
        bw = (pw - 40 - 10) / 2;
        est_pilula(cr, px + 20, by, bw, 42, _("Cancelar"), "#8a9bb0", 1, 13.5); zona(px + 20, by - 4, bw, 50, 80);
        est_pilula(cr, px + 30 + bw, by, bw, 42, _("Salvar"), T.ok, 0, 13.5); zona(px + 30 + bw, by - 4, bw, 50, 89);
        return;
    }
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
    grupo_a("toque", _("TOQUE"), 3);
    /* 23/12 (Alan): estacao.h est_toque_abre; vale para os apps abertos depois (o Menu relê no SIGHUP) */
    chave_lig(linha_a("dois_toques", _("Abrir com dois toques"), _("o 1º toque marca o item, o 2º abre (evita toques sem querer)")), conf_le_int("dois_toques", 1), 43);
    chave_lig(linha_a("toque_longo", _("Toque longo"), _("segurar o dedo: copiar, colar, selecionar e menus")), conf_le_int("clique_longo", 1), 42);
    botao_dir(linha_a("calibrar", _("Calibrar o toque"), _("9 pontos; salvo no cartão SD")), _("Calibrar"), T.destaque, 40);
    int tec = tec_instalado();
    grupo_a("teclado", _("TECLADO"), tec ? 2 : 1);
    if (tec) { int t = tec_atual(); botao_dir(linha(_("Modelo do teclado"), _(TEC_SUB[t])), _(TEC_NOME[t]), T.destaque, 120); }
    botao_dir(linha(_("Testar o teclado"), _("mostrar ou esconder o teclado virtual")), _("Teclado"), T.destaque, 41);
    if (mais_opcoes() && tem_bin("sobre")) { grupo(NULL, 1); link_app(linha(_("Teste de toque"), _("15 alvos e desenho livre, no Sobre → Testes")), _("Sobre ›"), "sobre"); }
}
/* ---- Segurança (3.0): PIN, tela de entrada e nome do tablet (vieram de Tela) ---- */
static void secao_seguranca(void) {
    /* tela de entrada + PIN (22/12, docs/34 F3; o bloqueio com PIN é o C7 de 21/12): os dois desligados por padrão.
       A tela de entrada aparece ao ligar se uma das chaves estiver ligada; ao acender, só com PIN. ids 150–153.
       Recuperação: ssh … 'bloqueio-tela --desliga' (apaga o PIN e desliga a tela de entrada) */
    int pin = access("/root/.estacao/pin", F_OK) == 0, ent = strcmp(conf_le("tela_entrada", "0"), "0") != 0;
    grupo_a("pin", _("BLOQUEIO"), pin ? 2 : 1);
    chave_lig(linha(_("Pedir PIN"), _("na entrada e ao acender a tela")), pin, 150);
    if (pin) botao_dir(linha(_("Trocar o PIN"), NULL), _("Trocar"), T.destaque, 151);
    grupo_a("entrada", _("TELA DE ENTRADA"), 2);
    chave_lig(linha(_("Mostrar tela de entrada"), _("ao ligar: relógio e escolha da interface")), ent, 152);
    { const char *n = conf_le("nome_tablet", ""); char sub[96]; snprintf(sub, sizeof sub, "%s", n[0] ? n : _("sem nome (aparece na entrada)"));
      botao_dir_w(linha_a("nome", _("Nome do tablet"), sub), _("Alterar"), T.destaque, 1, 153, 116, 0); }
    if (tem_bin("senhas")) {
        char sub[96]; int m = conf_le_int("senhas_tranca_min", 5);
        if (m > 0) snprintf(sub, sizeof sub, _("tranca depois de %d min"), m); else snprintf(sub, sizeof sub, "%s", _("tranca só ao fechar"));
        grupo(NULL, 1); link_app(linha_a("senhas", _("Senhas"), sub), _("Senhas ›"), "senhas");
    }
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
/* 25/12 (teste geral: um toque de teste desligou o tablet em 24/12): com a trava /tmp/tablet-teste.lock presa, nenhuma ação
   irreversível (reiniciar, desligar, instalar/voltar a atualização) roda de verdade: só anota em /tmp/configuracoes-teste.log */
static int irreversivel_recusa(const char *o) {
    int fd = open("/tmp/tablet-teste.lock", O_RDONLY | O_CLOEXEC), preso = 0;
    if (fd >= 0) { preso = flock(fd, LOCK_SH | LOCK_NB) < 0; close(fd); }
    if (!preso) return 0;
    FILE *f = fopen("/tmp/configuracoes-teste.log", "a"); if (f) { fprintf(f, "%s recusado: teste em andamento\n", o); fclose(f); }
    return 1;
}
/* ---- Atualizações do sistema pela rede (atualiza-sistema, A/B com seletor de boot, 29/11) ---- */
static char atu_msg[200]; static int atu_rodando, atu_pronta;
static void atu_ultimo_log(char *o, size_t n) {   /* última linha do log da instalação em andamento */
    o[0] = 0; FILE *f = fopen("/tmp/atualiza-sistema.log", "r"); char l[220];
    if (f) { while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; if (strlen(l) > 9) snprintf(o, n, "%s", l + 9); } fclose(f); }
}
static char atu_inst[200], atu_uso[200]; static int atu_cache, atu_kexec;   /* 08/12: lidos só ao entrar e depois das ações */
/* ---- USB (24/12, A14 "modos de conexão USB", como no Android): usb-modo carga|arquivos|rede|hid ---- */
static const char *USB_M[4] = {"carga", "arquivos", "rede", "hid"};
static const char *USB_R[4] = {N_("Carregar"), N_("Arquivos"), N_("Rede"), N_("Teclado e touchpad")};
static const char *USB_S[4] = {N_("só carrega; o console de emergência continua"),
                               N_("MTP: pasta pessoal e cartão, sem desmontar nada (sem a rede do cabo)"),
                               N_("console + rede 192.168.7.2 (SSH e atualizações pelo cabo)"),
                               N_("o tablet vira o teclado e o touchpad do computador")};
static char usb_modo[24]; static int usb_con, usb_recusados;   /* toques nos botões do USB recusados (não curtos; teste) */
static void usb_le(void) {   /* sem processos: arquivos do usb-modo e do UDC */
    usb_modo[0] = 0; usb_con = 0; char s[32]; FILE *f = fopen("/tmp/usb-modo", "r");
    if (f) { if (fgets(usb_modo, sizeof usb_modo, f)) usb_modo[strcspn(usb_modo, "\n")] = 0; fclose(f); }
    if ((f = fopen("/sys/class/udc/musb-hdrc.1.auto/state", "r"))) { if (fgets(s, sizeof s, f)) usb_con = !strncmp(s, "configured", 10); fclose(f); }
}
static void apps_padrao(void) {
    const char *atual = conf_le("navegador", ""); int idx[NNAV], n = 0;
    for (int i = 0; i < NNAV; i++) {
        char p[200]; snprintf(p, sizeof p, "/usr/share/applications/%s.desktop", NAV_DESK[i]);
        if (!access(p, F_OK)) idx[n++] = i;
    }
    grupo_fecha(); ancora("navegador");
    grupo_lh(_("NAVEGADOR PADRÃO"), n, 50 * EF());
    if (!n) { double ry = linha(NULL, NULL); est_cor(cr, T.texto2, 1); est_texto_caixa(cr, _("Nenhum navegador instalado (Loja → Internet)."), X_TXT(), ry + 12, CW() - 36, 13, 0, 2, 0); }
    for (int k = 0; k < n; k++) {
        int i = idx[k], sel = !strcmp(atual, NAV_DESK[i]) || (!atual[0] && k == 0);
        double ry = linha(_(NAV_NOME[i]), NULL), cx = XDIR() - 14, cy = ry + GLH / 2; pend_limite(cx - 16);
        if (sel) { est_cor(cr, T.ok, 1); cairo_arc(cr, cx, cy, 13, 0, 2 * M_PI); cairo_fill(cr); est_glifo(cr, "check", cx, cy, 15, "#ffffff", 1); }
        else { est_cor(cr, T.texto2, 0.6); cairo_set_line_width(cr, 2); cairo_arc(cr, cx, cy, 12, 0, 2 * M_PI); cairo_stroke(cr); }
        zt(X0(), ry, CW(), GLH, 700 + i);
    }
    texto_solto(_("O ícone \"Navegador\" e os atalhos de busca abrem este."), 2);
    le_abrir_com();
    int m = nabr < 4 ? nabr : 4;
    grupo_fecha(); ancora("abrir_com");
    grupo_lh(_("\"SEMPRE ABRIR COM\""), m, 50 * EF());
    if (!m) { double ry = linha(NULL, NULL); est_cor(cr, T.texto2, 1); est_texto_caixa(cr, _("Nenhum: o Arquivos usa o app padrão de cada tipo (escolha no app Arquivos)."), X_TXT(), ry + 12, CW() - 36, 13, 0, 2, 0); }
    for (int i = 0; i < m; i++) {
        char t[160]; snprintf(t, sizeof t, ".%s → %s", abr_ext[i], abr_cmd[i]);
        double ry = linha(NULL, NULL);
        est_cor(cr, T.texto, 1); est_rotulo(cr, t, X_TXT(), ry + GLH / 2 + 5, CW() - 170, 13, 0, 0);
        botao_dir_w(ry, _("Esquecer"), T.perigo, 1, 750 + i, 116, 0);
    }
}
static void apps_jogos(void) {
    int tem = tem_bin("controle");
    grupo_fecha(); ancora("jogos");
    est_cor(cr, T.texto2, 1); est_rotulo(cr, _("JOGOS"), X0() + 6, Y + EST_M.grupo_h - 8, CW() - 6, EST_M.grupo, 1, 0); Y += EST_M.grupo_h;
    est_texto(cr, tem ? _("Abre junto com o jogo; o ✕ vermelho do controle fecha os dois.") :
                        _("Instale o app \"Controle virtual\" na Loja (categoria Jogos)."), X0() + 6, Y + 6 * EF(), 12, 0, 0, CW());
    Y += 20 * EF();
    le_jogos();
    int n = njogos < 6 ? njogos : 6;
    grupo(NULL, (tem ? 1 : 0) + (n ? n : 1));
    if (tem) botao_dir(linha(_("Controle virtual"), _("joystick, botões, tamanho e teclas por jogo")), _("Configurar"), T.destaque, 799);
    if (!n) { double ry = linha(NULL, NULL); est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Nenhum jogo instalado."), X_TXT(), ry + GLH / 2 + 5, CW() - 36, 13, 0, 0); return; }
    for (int i = 0; i < n; i++) {
        char k[64]; snprintf(k, sizeof k, "controle_%s", jogo_perfil[i]);
        chave_lig(linha(jogo_perfil[i], _("usar o controle virtual")), tem && conf_le_int(k, 1), 800 + i);
    }
}
/* ---- Apps (3.0): apps padrão, Loja (casa do "atualizar sozinho" e do endereço), jogos e os ajustes de cada app ---- */
static void secao_apps(void) {
    apps_padrao();
    grupo_a("loja", _("LOJA"), 2);
    chave_lig(linha_a("loja_auto", _("Atualizar apps automaticamente"), _("no boot e a cada 6 h, pela Loja")), conf_le_int("loja_auto", 1), 62);
    {   char la[256]; int prop; loja_atual(la, sizeof la, &prop); char sub[300];
        snprintf(sub, sizeof sub, prop ? "%s" : _("padrão: %s"), la[0] ? la : _("nenhum"));
        botao_dir_w(linha_a("loja_endereco", _("Endereço da loja"), sub), _("Alterar"), T.destaque, 1, 88, 116, 0); }
    apps_jogos();
    /* ajustes que moram dentro de cada app: links (só os instalados) */
    static const struct { const char *bin, *nome, *cmd; } AJ[] = {
        {"arquivos", N_("Arquivos"), "arquivos"}, {"relogio", N_("Relógio"), "relogio Ajustes"}, {"monitor", "Brisa Monitor", "monitor"},
        {"noticias", N_("Notícias"), "noticias"}, {"loja", N_("Loja"), "loja"}};
    int n = 0; for (int i = 0; i < 5; i++) n += tem_bin(AJ[i].bin);
    if (!n) return;
    grupo_a("ajustes_apps", _("AJUSTES DOS APPS"), n);
    for (int i = 0; i < 5; i++) if (tem_bin(AJ[i].bin)) link_app(linha(_(AJ[i].nome), _("o ⚙ do app")), _("Abrir ›"), AJ[i].cmd);
}
/* ---- Sistema (3.0): atualizações, idioma e hora, cabo USB, sobre; o técnico em "Mais opções" ---- */
static void sistema_atualizacoes(void) {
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
    char ver[96] = "";
    {   FILE *f = fopen("/etc/estacao-versao", "r"); if (f) { if (!fgets(ver, sizeof ver, f)) ver[0] = 0; fclose(f); ver[strcspn(ver, "\n")] = 0; }
        char *pv = strstr(ver, " (vertente "); if (pv) *pv = 0; }
    grupo_fecha(); ancora("atualizacoes");
    grupo_lh(_("ATUALIZAÇÕES"), 1, LHI);
    info(_("Versão"), ver[0] ? ver : "?");
    {   const char *m = atu_msg[0] ? atu_msg : _("Toque em \"Procurar atualização\" para ver se há versão nova.");
        char l[4][160]; double tam = W < 600 ? 12.5 : 13; int n = quebra(m, CW() - 64, tam, l, 4);
        grupo_fecha();
        double h = 24 * EF() + n * (tam + 6) * EST_FONTE; est_cartao(cr, X0(), Y, CW(), h, 0);
        est_cor(cr, atu_rodando ? T.destaque : atu_pronta ? T.ok : T.texto, 1);
        for (int i = 0; i < n; i++) est_texto(cr, l[i], X_TXT(), Y + (14 + tam) * EST_FONTE + i * (tam + 6) * EST_FONTE, tam, 0, 0, 0);
        Y += h + 16; }
    /* botões: em retrato, um por linha (alvos largos); em paisagem, 2 × 2 */
    const char *rot[] = {_("Procurar atualização"), atu_rodando ? _("Instalando...") : _("Atualizar agora"),
                         confirma == 3 ? _("Toque de novo: reiniciar") : _("Reiniciar"), _("Voltar à anterior")};
    const char *cor[] = {T.destaque, atu_rodando ? "#8a9bb0" : T.ok, atu_pronta || confirma == 3 ? T.ok : "#5b7894", T.perigo};
    int ct[] = {1, 0, atu_pronta || confirma == 3 ? 0 : 1, 1}, id[] = {64, atu_rodando ? -1 : 65, 66, 67};
    if (W < 600) for (int i = 0; i < 4; i++) { est_pilula(cr, X0(), Y, CW(), 48, rot[i], cor[i], ct[i], 14.5); if (id[i] >= 0) zt(X0(), Y - 4, CW(), 56, id[i]); Y += 60; }
    else { botoes_largos(2, rot, cor, ct, id); botoes_largos(2, rot + 2, cor + 2, ct + 2, id + 2); }
    if (Y > FIM) FIM = Y;
    grupo(NULL, 1);
    link_dir(linha(_("Apps da Loja"), conf_le_int("loja_auto", 1) ? _("atualizam sozinhos") : _("só quando você pedir")), _("Apps ›"), S_APPS, "loja_auto");
}
static void sistema_idioma_hora(void) {
    time_t t = time(NULL); struct tm *tm = localtime(&t); char s[96], hm[16];
    static const char *dia[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"), N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
    static const char *mes[] = {N_("janeiro"), N_("fevereiro"), N_("março"), N_("abril"), N_("maio"), N_("junho"), N_("julho"), N_("agosto"), N_("setembro"), N_("outubro"), N_("novembro"), N_("dezembro")};
    grupo_a("idioma", _("IDIOMA E HORA"), 4);
    /* 15/12 (docs/19, D2): rótulo nos dois idiomas, para quem trocou sem querer achar o caminho de volta; o nome de
       cada idioma fica sempre na própria língua. Pílulas de 38 px com zona de 50 (botao_dir_w) */
    { int en = !strcmp(idioma_atual(), "en"); double ry = linha("Idioma / Language", _("o sistema e os apps da Brisa"));
      botao_dir_w(ry, "English", T.destaque, !en, 25, 112, 0);
      botao_dir_w(ry, "Português", T.destaque, en, 24, 112, 122); }
    strftime(hm, sizeof hm, "%H:%M", tm);
    /* posicionais: em inglês a ordem muda ("Tuesday, December 15, 2026") */
    snprintf(s, sizeof s, _("%1$s, %2$d de %3$s de %4$d"), _(dia[tm->tm_wday]), tm->tm_mday, _(mes[tm->tm_mon]), tm->tm_year + 1900);
    { char ag[128]; snprintf(ag, sizeof ag, "%s · %s", hm, s); info(_("Agora"), ag); }
    controle_w(linha_a("hora", _("Fuso horário"), NULL), _(FUSO_NOME[fuso_atual()]), 52, 53, 236);
    botao_dir_w(linha(_("Acertar pela internet"), _("precisa do Wi-Fi; grava no relógio interno")), _("Sincronizar"), T.destaque, 0, 50, 140, 0);
}
static void sistema_usb(void) {
    usb_le(); int k = -1; for (int i = 0; i < 4; i++) if (!strcmp(usb_modo, USB_M[i])) k = i;
    grupo_fecha(); ancora("usb");
    grupo_lh(_("CABO USB"), 2, LHI);
    info(_("Modo"), k >= 0 ? _(USB_R[k]) : _("desligado"));
    info(_("Computador"), usb_con ? _("conectado") : _("não conectado (ou só o carregador)"));
    grupo(_("USAR O CABO PARA"), 4);
    for (int i = 0; i < 4; i++)
        botao_dir(linha(_(USB_R[i]), _(USB_S[i])), i == k ? _("Em uso") : _("Usar"), i == k ? T.ok : T.destaque, 180 + i);
    /* 25/12: os botões acima valem só para esta conexão; o padrão (aplicado ao conectar) muda só por este botão */
    grupo(NULL, 3);
    {   const char *pd = conf_le("usb_padrao", "rede"); int kp = -1; for (int i = 0; i < 4; i++) if (!strcmp(pd, USB_M[i])) kp = i;
        char sb[200]; snprintf(sb, sizeof sb, _("padrão: %s"), kp >= 0 ? _(USB_R[kp]) : pd);
        int igual = k >= 0 && k == kp;
        botao_dir(linha(_("Modo ao conectar no computador"), sb), igual || k < 0 ? _("É o padrão") : _("Usar o atual"), igual || k < 0 ? T.ok : T.destaque, 187); }
    chave_lig(linha(_("Avisar ao conectar no computador"), _("pergunta o modo desta conexão")), conf_le_int("usb_avisar", 1), 184);
    link_dir(linha(_("Internet do computador pelo cabo"), conf_le_int("usb_internet", 0) ? _("ligada") : _("desligada")), _("Rede ›"), S_WIFI, "usb_internet");
}
static void secao_sistema(void) {
    char v[160]; FILE *f;
    sistema_atualizacoes();
    sistema_idioma_hora();
    sistema_usb();
    /* sobre (o diagnóstico e os testes ficam no app Sobre) */
    grupo_fecha(); ancora("sobre");
    grupo_lh(_("SOBRE"), 2, LHI);
    long mt = 0, ma = 0; char l[128]; f = fopen("/proc/meminfo", "r");
    if (f) { while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &mt); sscanf(l, "MemAvailable: %ld", &ma); } fclose(f); }
    snprintf(v, sizeof v, _("%ld MB livres de %ld MB"), ma / 1024, mt / 1024); info(_("Memória"), v);
    struct statvfs sv; if (statvfs("/mnt/sd", &sv) == 0 && access("/mnt/sd/lost+found", F_OK) == 0) {
        snprintf(v, sizeof v, _("%ld MB livres de %ld MB"), (long)(sv.f_bavail * (double)sv.f_frsize / 1048576 + 0.5), (long)(sv.f_blocks * (double)sv.f_frsize / 1048576 + 0.5));
        info(_("Dados"), v); } else info(_("Dados"), _("não encontrado"));
    grupo(NULL, tem_bin("sobre") ? 2 : 1);
    if (tem_bin("sobre")) link_app(linha(_("Sobre o tablet"), _("diagnóstico e testes de CPU, GPU e toque")), _("Sobre ›"), "sobre");
    /* 23/12: modo economia e Reiniciar/Desligar moraram aqui; agora ficam em Energia e bateria */
    link_dir(linha(_("Reiniciar e desligar"), _("modo economia, bateria, Reiniciar e Desligar")), _("Energia ›"), S_ENERGIA, "desligar");
    if (!mais_opcoes()) return;
    /* técnico (19/12, retrato: cada dado numa linha própria) */
    char ver[96] = "", vert[48] = "", build[40] = "", quando[80] = "", ker[64] = "", lado[16] = "—", prox[16] = "—";
    {   f = fopen("/etc/estacao-versao", "r"); if (f) { if (!fgets(ver, sizeof ver, f)) ver[0] = 0; fclose(f); ver[strcspn(ver, "\n")] = 0; }
        char *pv = strstr(ver, " (vertente "); if (pv) { snprintf(vert, sizeof vert, "%s", pv + 11); vert[strcspn(vert, ")")] = 0; *pv = 0; }
        f = fopen("/etc/estacao-build", "r"); if (f) { if (!fgets(build, sizeof build, f)) build[0] = 0; fclose(f); build[strcspn(build, "\n")] = 0; }
        char *pq = strstr(atu_inst, "— "); if (pq) snprintf(quando, sizeof quando, "%s", pq + 4); else snprintf(quando, sizeof quando, "%s", _("gravada pelo cabo"));
        if (pq) { char *e = strstr(quando, " em "); char tmp[80]; if (e) { snprintf(tmp, sizeof tmp, "%s (%.*s)", e + 4, (int)(e - quando), quando); snprintf(quando, sizeof quando, "%s", tmp); } }
        char *a = strstr(atu_uso, "uso: sistema-"); if (a) { lado[0] = toupper((unsigned char)a[13]); lado[1] = 0; }
        char *b = strstr(atu_uso, "boot: sistema-"); if (b) { prox[0] = toupper((unsigned char)b[14]); prox[1] = 0; }
        struct utsname u; uname(&u); char *sp = strchr(u.version, ' ');
        snprintf(ker, sizeof ker, "%s %.*s", u.release, sp ? (int)(sp - u.version) : (int)strlen(u.version), u.version);
        if (atu_kexec) { size_t n = strlen(ker); snprintf(ker + n, sizeof ker - n, " · %s", _("pela rede")); } }
    grupo_fecha(); ancora("tecnico");
    grupo_lh(_("TÉCNICO"), 8, LHI);
    info(_("Vertente"), vert[0] ? vert : "—");
    info("Build", build[0] ? build : "—");
    info(_("Instalado em"), quando);
    info("Kernel", ker);
    { char vv[64]; snprintf(vv, sizeof vv, _("%s (próximo boot: %s)"), lado, prox); info(_("Lado em uso"), vv); }
    snprintf(v, sizeof v, "%d MHz (Cortex-A8)", le_int("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", 0) / 1000); info("CPU", v);
    double up = 0; f = fopen("/proc/uptime", "r"); if (f) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
    snprintf(v, sizeof v, "%dh%02d", (int)up / 3600, ((int)up % 3600) / 60); info(_("Ligado há"), v);
    info(_("Configurações"), "3.2");
    texto_solto(_("A versão nova vai para o lado livre (A ou B) e a atual fica guardada. Se a nova não ligar, o tablet volta sozinho para a anterior depois de 3 tentativas. Para atualizar, a bateria precisa estar acima de 20%. Seus dados não são tocados."), 6);
}
/* ---- F2b "Replicar para…" (§12.3): copia as chaves do grupo de @origem para @destino numa gravação só ---- */
static int replicando, rep_marca[3];
static const char *REP_APAR[] = {"estilo", "tema", "fonte", "fonte_familia"};
static void abre_replicar(void) { replicando = 1; memset(rep_marca, 0, sizeof rep_marca); }
static void desenha_replicar(void) {
    est_fundo(cr, W, H); zonas_limpa();
    char t[160]; snprintf(t, sizeof t, _("Usar %s da %s também em:"), sec == S_APAR ? _("a aparência") : _("a tela inicial"), _(AJ_NOME[aj_atual()]));
    est_faixa(cr, W, t, 40);
    int k = 0, algum = 0;
    for (int i = 0; i < 3; i++) {
        if (i == aj_atual()) continue;
        double y = 54 + k++ * 62;
        est_cartao(cr, 14, y, W - 28, 54, 0);
        est_cor(cr, T.texto, 1); est_rotulo(cr, _(AJ_NOME[i]), 34, y + 33, W - 160, 15, 1, 0);
        est_interruptor(cr, W - 90, y + 27, rep_marca[i]); zt(14, y, W - 28, 54, 1300 + i);
        algum |= rep_marca[i];
    }
    est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Nenhuma vem marcada. As outras interfaces não mudam."), 20, 54 + k * 62 + 18, W - 40, 12, 0, 0);
    double by = H - 58;
    est_botao(cr, 14, by, 150, 46, _("Cancelar"), "#8a9bb0", 14); zt(14, by, 150, 46, 1311);
    est_botao(cr, W - 164, by, 150, 46, _("Usar"), algum ? T.ok : "#8a9bb0", 14); if (algum) zt(W - 164, by, 150, 46, 1310);
}
static void faz_replicar(void) {
    const char **ks = sec == S_APAR ? REP_APAR : REP_INICIO; int nk = sec == S_APAR ? 4 : NREP_INICIO, n = 0;
    const char *orig = aj_itf(); static char kb[40][64], vb[40][256]; const char *kk[40], *vv[40]; char quem[120] = "";
    for (int i = 0; i < 3; i++) {
        if (!rep_marca[i] || i == aj_atual()) continue;
        for (int j = 0; j < nk && n < 40; j++) {
            const char *v = conf_le_itf_de(ks[j], orig, NULL);
            snprintf(kb[n], sizeof kb[0], "%s@%s", ks[j], AJ_ID[i]); kk[n] = kb[n];
            if (v) { snprintf(vb[n], sizeof vb[0], "%s", v); vv[n] = vb[n]; } else vv[n] = NULL;
            n++;
        }
        if (sec == S_APAR) {   /* papel de parede: copia o próprio; se a origem herda, o destino passa a herdar também */
            char o1[64], o2[64], q[400]; fundo_arq_aj(o1, sizeof o1, ""); fundo_arq_aj(o2, sizeof o2, ".retrato");
            if (*orig && access(o1, F_OK) == 0)
                snprintf(q, sizeof q, "cp '%s' /root/.fundo@%s && { [ -f '%s' ] && cp '%s' /root/.fundo@%s.retrato || rm -f /root/.fundo@%s.retrato; }", o1, AJ_ID[i], o2, o2, AJ_ID[i], AJ_ID[i]);
            else snprintf(q, sizeof q, "rm -f /root/.fundo@%s /root/.fundo@%s.retrato", AJ_ID[i], AJ_ID[i]);
            est_sistema(q);
        }
        size_t l = strlen(quem); snprintf(quem + l, sizeof quem - l, "%s%s", l ? _(" e ") : "", _(AJ_NOME[i]));
    }
    if (n) conf_grava_n(n, kk, vv);
    snprintf(aviso, sizeof aviso, sec == S_APAR ? _("A Aparência agora vale também na %s.") : _("A Tela inicial agora vale também na %s."), quem);
    replicando = 0; aj_aplica(); avisa_lancador();
}
static void restaura_aparencia(void) {
    const char *k[4]; char kb[4][64]; const char *nulo[4] = {NULL, NULL, NULL, NULL};
    for (int i = 0; i < 4; i++) { aj_chave(REP_APAR[i], kb[i], sizeof kb[0]); k[i] = kb[i]; }
    conf_grava_n(4, k, nulo);
    if (*aj_itf()) { char a[64], b[64], q[160]; fundo_arq_aj(a, sizeof a, ""); fundo_arq_aj(b, sizeof b, ".retrato"); snprintf(q, sizeof q, "rm -f '%s' '%s'", a, b); est_sistema(q); }
    snprintf(aviso, sizeof aviso, "%s", *aj_itf() ? _("Esta interface voltou a seguir o padrão.") : _("Aparência de fábrica."));
    aj_aplica(); avisa_lancador();
}
/* papel de parede da interface ajustada: "sem imagem" = arquivo vazio numa interface; no padrão, apaga */
static void fundo_sem(void) {
    char a[64], b[64], q[200]; fundo_arq_aj(a, sizeof a, ""); fundo_arq_aj(b, sizeof b, ".retrato");
    if (*aj_itf()) snprintf(q, sizeof q, ": > '%s'; rm -f '%s'", a, b); else snprintf(q, sizeof q, "rm -f '%s' '%s'", a, b);
    est_sistema(q); avisa_lancador();
}
/* ---- nome do tablet (Segurança): campo nativo, a mesma janela de texto do endereço da loja (campo_loja == 2) ---- */
static void abre_nome_campo(void) {
    snprintf(senha, sizeof senha, "%s", conf_le("nome_tablet", "")); campo_loja = 2; est_mt.tudo = 0; aviso[0] = 0; pedindo_senha = 1;
    if (d) { est_foca(d, win); est_executa("teclado mostrar"); }
}
static void salva_nome(void) {
    char v[48]; size_t k = 0;
    for (const char *c = senha; *c; ) {   /* caractere UTF-8 inteiro ou nada; sem \ ` $ (o nome vai para scripts) */
        int l = (*c & 0x80) == 0 ? 1 : (*c & 0xE0) == 0xC0 ? 2 : (*c & 0xF0) == 0xE0 ? 3 : 4, ok = 1;
        for (int j = 1; j < l; j++) if (!c[j]) ok = 0;
        if (!ok || k + l >= sizeof v) break;
        if ((unsigned char)*c >= 32 && *c != '\\' && *c != '`' && *c != '$') { memcpy(v + k, c, l); k += l; }
        c += l;
    }
    v[k] = 0;
    conf_grava("nome_tablet", v); snprintf(aviso, sizeof aviso, "%s", v[0] ? _("Nome do tablet salvo.") : _("Nome do tablet apagado."));
}
/* ---- migração única para a 3.0 (§3.5, §12.4; marca conf3=1): as chaves antigas ficam (as cascas ainda as leem) ---- */
static void migra(void) {
    if (conf_le_int("conf3", 0)) return;
    const char *k[4]; const char *v[4]; int n = 0; static char dock[600];
    if (!conf_le_int("classica_hora_barra", 1) && !conf_tem_itf("barra_esq", "classica")) { k[n] = "barra_esq@classica"; v[n++] = "menu,data,teclado"; }   /* sem o relógio (F3: a data e o teclado ficam) */
    {   char p[300], l[640]; const char *e = getenv("SOBMEDIDA_CONF");
        if (e && *e) snprintf(p, sizeof p, "%s", e);
        else { char dd[256]; snprintf(dd, sizeof dd, "%s", est_conf_arq()); char *b = strrchr(dd, '/'); if (b) *b = 0; snprintf(p, sizeof p, "%s/sobmedida.conf", dd); }
        FILE *f = fopen(p, "r");
        if (f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "dock=", 5)) { l[strcspn(l, "\r\n")] = 0; snprintf(dock, sizeof dock, "%s", l + 5); } fclose(f); }
        if (dock[0] && !conf_tem_itf("dock", "sobmedida")) { k[n] = "dock@sobmedida"; v[n++] = dock;
            snprintf(aviso, sizeof aviso, "%s", _("O dock da Sob Medida agora mora em Configurações → Tela inicial.")); } }
    k[n] = "conf3"; v[n++] = "1";
    conf_grava_n(n, k, v);
}
/* seção pelo nome (id, nome em pt ou no idioma, aliases antigos ou prefixo de 3 letras) e "#âncora" */
static const struct { const char *a, *sec, *anc; } ALIAS[] = {
    {"rede", "wifi", ""}, {"bateria", "energia", ""}, {"usb", "sistema", "usb"}, {"atualizacoes", "sistema", "atualizacoes"},
    {"atualizações", "sistema", "atualizacoes"}, {"hora", "sistema", "hora"}, {"data", "sistema", "hora"}, {"idioma", "sistema", "idioma"},
    {"jogos", "apps", "jogos"}, {"padrao", "apps", ""}, {"loja", "apps", "loja"}, {"fundos", "aparencia", "fundo"},
    {"interface", "aparencia", "interface"}, {"sobre", "sistema", "sobre"}, {"tela-inicial", "inicio", ""}, {"pin", "seguranca", "pin"},
    {"calibrar", "toque", "calibrar"}, {"teclado", "toque", "teclado"}, {"alarme", "som", "alarme"}, {"luz", "tela", "luz"}, {"vpn", "wifi", "vpn"}};
static int sec_de_nome(const char *s0, char *anc, size_t na) {
    char s[64]; snprintf(s, sizeof s, "%s", s0); char *h = strchr(s, '#'); anc[0] = 0;
    if (h) { *h = 0; snprintf(anc, na, "%s", h + 1); }
    if (!s[0]) return -1;
    if (isdigit((unsigned char)s[0])) { int n = atoi(s); return n >= 0 && n < NSEC ? n : -1; }
    for (int i = 0; i < NSEC; i++) if (!strcasecmp(s, SEC[i].id) || !strcasecmp(s, SEC[i].nome) || !strcasecmp(s, _(SEC[i].nome))) return i;
    for (size_t k = 0; k < sizeof ALIAS / sizeof ALIAS[0]; k++) if (!strcasecmp(s, ALIAS[k].a)) {
        if (!anc[0]) snprintf(anc, na, "%s", ALIAS[k].anc);
        for (int i = 0; i < NSEC; i++) if (!strcmp(SEC[i].id, ALIAS[k].sec)) return i; }
    if (strlen(s) >= 3) for (int i = 0; i < NSEC; i++) if (!strncasecmp(s, SEC[i].nome, 3) || !strncasecmp(s, _(SEC[i].nome), 3)) return i;
    return -1;
}
/* ---- F5 (24/12, docs/36 §7 e §21): busca dentro das Configurações ----
 * Tabela estática {seção, âncora, rótulo, sinônimos} (~80 entradas, ~6 KB) sobre as mesmas âncoras dos links; as regras
 * são as do busca.h (Loja/Menu: sem acento, todas as palavras, aproximação "brilio" → Brilho numa 2ª passada). O rótulo é
 * procurado em pt e no idioma da tela; os sinônimos (já sem acento) trazem as palavras dos dois idiomas. Abre pela 🔍 do
 * cabeçalho da seção (zona 1400) ou digitando no teclado físico; tocar no resultado = sec_vai(sec, âncora) (rola e realça).
 * Nada roda em repouso: a lista é filtrada no desenho (80 itens < 1 ms). */
typedef struct { unsigned char sec; const char *anc, *rot, *sin, *bin; } BuscaItem;   /* bin: a linha só existe com esse app instalado */
static const BuscaItem BUSCA[] = {
    {S_WIFI, "", N_("Wi-Fi e rede"), "wifi rede internet sem fio wireless network"},
    {S_WIFI, "radio", N_("Redes Wi-Fi"), "wifi rede conectar ligar desligar sem fio wireless network connect"},
    {S_WIFI, "radio", N_("Ligar ou desligar o Wi-Fi"), "ligar desligar wifi aviao on off airplane"},
    {S_WIFI, "radio", N_("Senha do Wi-Fi"), "senha rede conectar password key"},
    {S_WIFI, "radio", N_("Redes salvas"), "esquecer salvas lembradas saved forget networks"},
    {S_WIFI, "usb_internet", N_("Cabo USB como rede"), "cabo usb rede internet computador pc cable tethering"},
    {S_WIFI, "servidores", N_("Servidores do Brisa"), "servidor navegador yt heroes info tela server"},
    {S_WIFI, "vpn", N_("VPN Fortinet"), "vpn fortinet trabalho empresa tunel work", "vpn-fortinet"},
    {S_WIFI, "detalhes", N_("Detalhes da rede (IP)"), "ip endereco mac sinal velocidade details address signal"},
    {S_ENERGIA, "", N_("Energia e bateria"), "energia bateria power battery"},
    {S_ENERGIA, "bateria", N_("Bateria"), "carga carregar carregando estimativa curva battery charge charging"},
    {S_ENERGIA, "aviso_bateria", N_("Avisar com bateria baixa"), "aviso alerta baixa fraca low battery warning"},
    {S_ENERGIA, "brilho", N_("Brilho"), "luz tela claridade escuro claro brightness light screen"},
    {S_ENERGIA, "standby", N_("Apagar a tela após"), "desligar apagar tela tempo dormir standby sleep timeout screen off"},
    {S_ENERGIA, "acesa", N_("Manter a tela acesa"), "acordado cafe acesa nao apagar keep awake screen on"},
    {S_ENERGIA, "economia_cpu", N_("Modo economia"), "economia energia bateria processador cpu lento power saving"},
    {S_ENERGIA, "economia_wifi", N_("Economia do Wi-Fi"), "economia wifi rede bateria power saving"},
    {S_ENERGIA, "economia", N_("Economia de energia"), "economia energia bateria durar mais saving"},
    {S_ENERGIA, "desligar", N_("Reiniciar e desligar"), "desligar reiniciar religar power off restart reboot shutdown"},
    {S_TELA, "", N_("Tela"), "tela display screen"},
    {S_TELA, "orientacao", N_("Orientação"), "girar rotacao retrato paisagem deitado em pe rotate portrait landscape"},
    {S_TELA, "luz", N_("Luz noturna"), "noite amarelo cor azul olhos dormir night light warm"},
    {S_TELA, "luz", N_("Horário da luz noturna"), "horario agenda noite inicio fim schedule night"},
    {S_APAR, "", N_("Aparência"), "aparencia visual look appearance"},
    {S_APAR, "interface", N_("Interface"), "classica completa sob medida retro area de trabalho tela inicial desktop shell"},
    {S_APAR, "interface", N_("Trocar de interface"), "trocar mudar interface classica retro switch change"},
    {S_APAR, "ajustes", N_("Usar estes ajustes também em…"), "interface por interface replicar copiar usar tambem ajustando adjust copy per interface"},
    {S_APAR, "estilo_apps", N_("Estilo dos apps"), "estilo tema visual anos 90 retro brisa style theme"},
    {S_APAR, "estilo", N_("Mais estilos"), "temas loja anos 90 baixar themes store download"},
    {S_APAR, "escuro", N_("Modo escuro"), "escuro noite preto tema dark mode night theme"},
    {S_APAR, "fonte", N_("Fonte"), "fonte letra tipo familia font typeface family"},
    {S_APAR, "tamanho", N_("Tamanho do texto"), "letra grande pequena texto tamanho zoom ler text size font"},
    {S_APAR, "fundo", N_("Papel de parede"), "fundo imagem foto figura wallpaper background picture"},
    {S_APAR, "restaurar", N_("Restaurar a aparência padrão"), "padrao fabrica restaurar reset default appearance"},
    {S_INICIO, "", N_("Tela inicial"), "tela inicial inicio home screen"},
    {S_INICIO, "barra", N_("Barra superior"), "barra topo relogio hora status bateria status bar top clock"},
    {S_INICIO, "dock", N_("Dock"), "dock atalhos fixar barra inferior apps posicao shortcuts pin"},
    {S_INICIO, "dock", N_("Posição do dock"), "posicao lado embaixo em cima esquerda direita dock position"},
    {S_INICIO, "grade", N_("Grade de ícones"), "grade icones colunas fileiras nomes grid icons columns rows labels"},
    {S_INICIO, "cortina", N_("Cortina"), "cortina atalhos rapidos painel puxar quick settings shade"},
    {S_INICIO, "cortina", N_("Usar a cortina"), "ligar desligar cortina gesto puxar enable shade"},
    {S_INICIO, "cortina_add", N_("Pôr na cortina"), "botao cortina adicionar programa add button"},
    {S_INICIO, "editar_cortina", N_("Editar cortina"), "editar cortina ordem botoes brilho volume edit shade buttons order"},
    {S_INICIO, "dock_tam", N_("Tamanho do dock"), "tamanho dock icones grande pequeno dock size icons"},
    {S_INICIO, "grade", N_("Nomes dos ícones"), "nomes rotulos legenda icones labels names"},
    {S_INICIO, "menu", N_("Aba inicial do menu"), "menu iniciar aba favoritos recentes start menu tab"},
    {S_INICIO, "replicar", N_("Usar estes ajustes também em…"), "replicar copiar usar tambem interface copy"},
    {S_INICIO, "restaurar", N_("Restaurar o padrão"), "padrao fabrica restaurar reset default"},
    {S_SOM, "", N_("Som"), "som audio sound"},
    {S_SOM, "volume", N_("Volume"), "som volume alto baixo mudo audio sound loud mute"},
    {S_SOM, "volume", N_("Testar o alto-falante"), "teste alto falante caixa speaker test"},
    {S_SOM, "alarme", N_("Volume do alarme"), "alarme despertador relogio acordar alarm clock"},
    {S_TOQUE, "", N_("Toque e teclado"), "toque teclado touch keyboard"},
    {S_TOQUE, "dois_toques", N_("Abrir com dois toques"), "dois toques duplo clique abrir double tap click"},
    {S_TOQUE, "toque_longo", N_("Toque longo"), "segurar copiar colar selecionar long press hold paste"},
    {S_TOQUE, "calibrar", N_("Calibrar o toque"), "calibrar touch tela precisao errado calibrate touchscreen"},
    {S_TOQUE, "teclado", N_("Teclado virtual"), "teclado digitar escrever keyboard on screen type"},
    {S_TOQUE, "teclado", N_("Modelo do teclado"), "numerico letras completo layout keyboard model"},
    {S_SEG, "", N_("Segurança"), "seguranca security"},
    {S_SEG, "pin", N_("PIN de bloqueio"), "pin senha bloqueio bloquear tela codigo lock password code"},
    {S_SEG, "pin", N_("Bloquear a tela"), "bloquear tela travar lock screen"},
    {S_SEG, "entrada", N_("Tela de entrada"), "login entrada usuario boot login screen user"},
    {S_SEG, "nome", N_("Nome do tablet"), "nome hostname apelido rede device name"},
    {S_SEG, "senhas", N_("Senhas"), "senhas cofre chave passwords vault keys", "senhas"},
    {S_APPS, "", N_("Apps"), "apps aplicativos programas applications"},
    {S_APPS, "navegador", N_("Navegador padrão"), "navegador internet browser netsurf web site"},
    {S_APPS, "abrir_com", N_("Sempre abrir com"), "abrir com arquivo extensao app padrao open with default"},
    {S_APPS, "jogos", N_("Controle dos jogos"), "jogos controle virtual joystick botoes games gamepad controller"},
    {S_APPS, "loja", N_("Loja"), "loja apps instalar baixar store install"},
    {S_APPS, "loja_auto", N_("Atualizar apps automaticamente"), "atualizar apps loja automatico auto update"},
    {S_APPS, "loja_endereco", N_("Endereço da loja"), "endereco loja espelho servidor nas store address mirror"},
    {S_APPS, "ajustes_apps", N_("Ajustes dos apps"), "ajustes apps opcoes app settings options", "loja"},
    {S_SISTEMA, "", N_("Sistema"), "sistema system"},
    {S_SISTEMA, "atualizacoes", N_("Atualizações do sistema"), "atualizar sistema versao nova update upgrade system"},
    {S_SISTEMA, "atualizacoes", N_("Voltar à versão anterior"), "voltar reverter anterior desfazer rollback revert"},
    {S_SISTEMA, "atualizacoes", N_("Versão do sistema"), "versao build sistema numero version"},
    {S_SISTEMA, "idioma", N_("Idioma"), "idioma lingua ingles portugues traducao language english portuguese"},
    {S_SISTEMA, "hora", N_("Fuso horário"), "fuso horario hora regiao time zone"},
    {S_SISTEMA, "idioma", N_("Data e hora"), "data hora relogio sincronizar internet date time clock sync"},
    {S_SISTEMA, "usb", N_("Cabo USB"), "usb cabo carregar arquivos computador pc modo cable mode charge files"},
    {S_SISTEMA, "usb", N_("Teclado e touchpad pelo USB"), "hid touchpad mouse teclado computador pc usb keyboard"},
    {S_SISTEMA, "sobre", N_("Sobre o tablet"), "sobre versao build memoria armazenamento modelo about version"},
    {S_SISTEMA, "tecnico", N_("Informações técnicas"), "tecnico kernel cpu memoria processos technical"},
};
#define NBUSCA (int)(sizeof BUSCA / sizeof BUSCA[0])
#define BUSCA_MAXR 12
static char busca_txt[64]; static int buscando, busca_res[BUSCA_MAXR], busca_nr, busca_aprox, busca_vis;
static void busca_filtra(void) {
    char pal[BU_MAXPAL][64]; int np = bu_palavras(busca_txt, pal, BU_MAXPAL), id[NBUSCA], pt[NBUSCA], n = 0;
    busca_nr = 0; busca_aprox = 0; if (!np) return;
    for (int ap = 0; ap < 2 && !n; ap++) {   /* 2ª passada (aproximada) só se a 1ª não achou nada */
        for (int i = 0; i < NBUSCA; i++) {
            char nm[200], c[120], a[100], b[100];
            tu_dobra(BUSCA[i].rot, a, sizeof a); tu_dobra(_(BUSCA[i].rot), b, sizeof b); snprintf(nm, sizeof nm, "%s %s", a, b);
            tu_dobra(SEC[BUSCA[i].sec].nome, a, sizeof a); tu_dobra(_(SEC[BUSCA[i].sec].nome), b, sizeof b); snprintf(c, sizeof c, "%s %s", a, b);
            int p = bu_pontua(nm, c, BUSCA[i].sin, pal, np, ap); if (!p) continue;
            if (BUSCA[i].bin && !tem_bin(BUSCA[i].bin)) continue;   /* a linha não existe sem o app */
            if (!BUSCA[i].anc[0]) p -= 1;   /* a seção inteira vem depois da linha de mesmo peso */
            int k = n++; while (k > 0 && pt[k - 1] < p) { id[k] = id[k - 1]; pt[k] = pt[k - 1]; k--; }   /* inserção estável */
            id[k] = i; pt[k] = p;
        }
        busca_aprox = ap && n;
    }
    busca_nr = n < BUSCA_MAXR ? n : BUSCA_MAXR; memcpy(busca_res, id, sizeof(int) * busca_nr);
}
static void busca_abre(const char *ini) {
    buscando = 1; snprintf(busca_txt, sizeof busca_txt, "%s", ini ? ini : ""); busca_filtra();
    if (d && !ini) { est_foca(d, win); est_executa("teclado mostrar"); }   /* aberta digitando no teclado físico: sem o da tela */
}
static void busca_fecha(void) { buscando = 0; busca_txt[0] = 0; busca_nr = 0; if (d) est_executa("teclado esconder"); }
static void busca_lupa(double cx, double cy, double r, const char *cor) {
    est_cor(cr, cor, 1); cairo_set_line_width(cr, r * 0.32); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_new_path(cr); cairo_arc(cr, cx - r * 0.2, cy - r * 0.2, r * 0.62, 0, 2 * M_PI); cairo_stroke(cr);
    cairo_move_to(cr, cx + r * 0.25, cy + r * 0.25); cairo_line_to(cr, cx + r * 0.85, cy + r * 0.85); cairo_stroke(cr);
}
static void desenha_busca(void) {
    est_fundo(cr, W, H);
    double m = 12, fh = 48 * EF(), bw = 96, fx = m, fy = 10, fw = W - 2 * m - bw - 8;
    est_campo(cr, fx, fy, fw, fh, 14, T.cartao); zt(fx, fy, fw, fh, 1402);
    busca_lupa(fx + 22, fy + fh / 2, 10, T.texto2);
    double tx = fx + 42, tw = fw - 52, tam = 15;
    if (busca_txt[0]) {
        est_cor(cr, T.texto, 1); est_texto(cr, busca_txt, tx, fy + fh / 2 + 5.5 * EF(), tam, 0, 0, 0);
        double cw = est_mede(cr, busca_txt, tam, 0); if (cw > tw) cw = tw;
        est_cor(cr, T.destaque, 1); cairo_rectangle(cr, tx + cw + 2, fy + 12, 2, fh - 24); cairo_fill(cr);   /* cursor */
    } else { est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Buscar nas Configurações"), tx, fy + fh / 2 + 5.5 * EF(), tw, tam, 0, 0);
             est_cor(cr, T.destaque, 1); cairo_rectangle(cr, tx, fy + 12, 2, fh - 24); cairo_fill(cr); }
    est_pilula(cr, fx + fw + 8, fy, bw, fh, _("Fechar"), T.destaque, 1, 14); zt(fx + fw + 8, fy, bw, fh, 1401);
    double y = fy + fh + 14, lh = 56 * EF();
    est_cor(cr, T.texto2, 1);
    if (!busca_txt[0]) { est_texto_caixa(cr, _("Digite o que procura: brilho, senha, fonte, volume…"), m + 4, y, W - 2 * m - 8, 13, 0, 3, 0); busca_vis = 0; return; }
    if (!busca_nr) { est_texto_caixa(cr, _("Nada encontrado. Tente outra palavra."), m + 4, y, W - 2 * m - 8, 13, 0, 3, 0); busca_vis = 0; return; }
    if (busca_aprox) { est_rotulo(cr, _("Resultados aproximados"), m + 4, y + 12, W - 2 * m, 12, 1, 0); y += 22; }
    busca_vis = 0;
    for (int k = 0; k < busca_nr && y + lh <= H - 4; k++, busca_vis++) {
        const BuscaItem *b = &BUSCA[busca_res[k]];
        est_cartao(cr, m, y, W - 2 * m, lh - 6, 0);
        est_cor(cr, SEC[b->sec].cor, 1); est_ret(cr, m + 10, y + (lh - 6) / 2 - 15, 30, 30, 8); cairo_fill(cr);
        est_glifo(cr, SEC[b->sec].ico, m + 25, y + (lh - 6) / 2, 17, "#ffffff", 1);
        double x2 = m + 52, w2 = W - 2 * m - 64;
        est_cor(cr, T.texto, 1); est_rotulo(cr, _(b->rot), x2, y + (lh - 6) / 2 - 2 * EF(), w2, 14.5, 1, 0);
        est_cor(cr, T.texto2, 1); est_rotulo(cr, _(SEC[b->sec].nome), x2, y + (lh - 6) / 2 + 14 * EF(), w2, 11.5, 0, 0);
        zt(m, y, W - 2 * m, lh - 6, 1410 + k);
        y += lh;
    }
}
static void busca_toque(int z) {
    if (z == 1401) { busca_fecha(); return; }
    if (z == 1402) { if (d) { est_foca(d, win); est_executa("teclado mostrar"); } return; }
    if (z >= 1410 && z < 1410 + BUSCA_MAXR && z - 1410 < busca_nr) {
        const BuscaItem *b = &BUSCA[busca_res[z - 1410]]; busca_fecha(); sec_vai(b->sec, b->anc[0] ? b->anc : NULL);
    }
}
/* tecla no campo de busca: 1 se tratou */
static int busca_tecla(XKeyEvent *ke) {
    char b[16] = ""; KeySym k; int n = est_lookup(ke, b, sizeof b - 1, &k); b[n > 0 ? n : 0] = 0;
    if (k == XK_Escape) busca_fecha();
    else if (k == XK_Return || k == XK_KP_Enter) { if (busca_nr) busca_toque(1410); }
    else if (k == XK_BackSpace) { size_t l = strlen(busca_txt); while (l && (busca_txt[l - 1] & 0xC0) == 0x80) l--; if (l) busca_txt[l - 1] = 0; busca_filtra(); }
    else if (est_tecla_colar(ke)) { char c[64] = ""; est_cola(d, win, c, sizeof c); for (char *q = c; *q; q++) if (*q == '\n' || *q == '\t') *q = ' ';
                                    size_t l = strlen(busca_txt); snprintf(busca_txt + l, sizeof busca_txt - l, "%s", c); busca_filtra(); }
    else if (n > 0 && (unsigned char)b[0] >= 32 && strlen(busca_txt) + n < sizeof busca_txt - 1) { strcat(busca_txt, b); busca_filtra(); }
    else return 0;
    return 1;
}
/* estado para o teste automático (só com CONF_ESTADO; texto-util.h): seção, rolagem, âncoras, links e as zonas */
static int sec_redesenhos, desenhos_total;   /* 24/12: desenhos pelo ciclo de 2 s (estado do teste SA_*) */
/* 26/12 (fluidez): medição por quadro e por evento, sempre ligada (só contas; vai no estado do teste).
   pf_cli = tempo do app montando o quadro; pf_x = espera do X terminar o quadro (XSync, só com CONF_PERFIL_SYNC=1);
   lat = idade do evento de toque (relógio do X = CLOCK_MONOTONIC em ms) quando o app o trata. */
static double pf_cli_soma, pf_cli_max, pf_x_soma, pf_x_max, pf_ult; static int pf_n, pf_prof;
static long lat_soma, lat_max, lat_n; static int mov_n, mov_junt, toques_n, toques_velhos;
static unsigned long pf_ms_agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)t.tv_sec * 1000UL + t.tv_nsec / 1000000; }
static double x_agora_s(void) { return (pf_ms_agora() & 0xffffffffUL) / 1000.0; }   /* no relógio do X (ms do CLOCK_MONOTONIC, 32 bits) */
static unsigned long t_layout;   /* 26/12: hora (relógio do X) do último quadro que mudou o lugar dos alvos */
static void pf_lat(unsigned long t_ev) { long l = (long)((pf_ms_agora() - t_ev) & 0xffffffffUL); if (l > 100000) return; lat_soma += l; lat_n++; if (l > lat_max) lat_max = l; }
static void publica(void) {
    if (!tu_estado_abre("CONF_ESTADO")) return;
    fprintf(tu_est_f, "sec=%s\nsec_id=%s\nsec_n=%d\nrol=%d\nrol_max=%d\nW=%d\nH=%d\norigem=%d %d\naviso=%s\nconfirma=%d\nmais=%d\nrealce=%s\n",
            SEC[sec].nome, SEC[sec].id, sec, rol, rol_max, W, H, OX, OY, aviso, confirma, mais, anc_realce);
    fprintf(tu_est_f, "ajustando=%s\nem_uso=%s\nversao=3.0\nversao_f5=3.1\nversao_32=3.2\ned_cortina=%d\npers=%d\n", *aj_itf() ? aj_itf() : "padrao", est_interface(), ed_cortina, ini_pers);
    fprintf(tu_est_f, "redesenhos_ciclo=%d\ndesenhos=%d\n", sec_redesenhos, desenhos_total);
    fprintf(tu_est_f, "pf_n=%d\npf_cli_med=%.1f\npf_cli_max=%.1f\npf_x_med=%.1f\npf_x_max=%.1f\nlat_n=%ld\nlat_med=%.1f\nlat_max=%ld\nmov_n=%d\nmov_junt=%d\ng_estourou=%d\ntoques_n=%d\ntoques_velhos=%d\npf_cli_soma=%.1f\npf_x_soma=%.1f\n",
            pf_n, pf_n ? pf_cli_soma / pf_n : 0, pf_cli_max, pf_n ? pf_x_soma / pf_n : 0, pf_x_max, lat_n, lat_n ? (double)lat_soma / lat_n : 0, lat_max, mov_n, mov_junt, g_estourou, toques_n, toques_velhos, pf_cli_soma, pf_x_soma);
    fprintf(tu_est_f, "usb_recusados=%d\nversao_usb=0.2\n", usb_recusados);
    fprintf(tu_est_f, "rol_quadros=%d\nalto_montagens=%d\nult_soltar_ms=%.0f\nult_soltar_idade=%ld\nult_aperto_ms=%.0f\nsubida_med=%.1f\nsubida_ult=%.1f\nsubida_n=%d\nult_toque_ms=%.0f\nult_quadro_cli=%.1f\nult_quadro_passes=%d\n", rol_quadros, alto_montagens, ult_rel_ms, ult_rel_idade, ult_ap_ms, up_n ? up_soma / up_n : 0, up_ult, up_n, ult_toque_ms, pf_ult, pf_passes);
    fprintf(tu_est_f, "versao_34=3.4\nrascunho_n=%d\nrs_avisos=%d\nrs_aplicados=%d\nrs_perg=%d\nrs_barra=%d\nrascunho=", rs_n, rs_avisos, rs_aplicados, rs_perg, rs_barra_on());
    for (int i = 0; i < rs_n; i++) fprintf(tu_est_f, "%s%s=%s", i ? ";" : "", RS[i].k, RS[i].apaga ? "(apagar)" : RS[i].v);
    fprintf(tu_est_f, "\n");
    fprintf(tu_est_f, "buscando=%d\nbusca=%s\nbusca_n=%d\nbusca_vis=%d\nbusca_aprox=%d\nbusca_total=%d\n", buscando, busca_txt, busca_nr, busca_vis, busca_aprox, NBUSCA);
    for (int i = 0; i < busca_nr; i++) fprintf(tu_est_f, "busca_%d=%s#%s\n", 1410 + i, SEC[BUSCA[busca_res[i]].sec].id, BUSCA[busca_res[i]].anc);
    fprintf(tu_est_f, "estilo_nome=%s\nestilos=", EST_ESTILO_NOME);
    if (sec == S_APAR) for (int i = 0; i < est_n; i++) fprintf(tu_est_f, "%s%s", i ? "," : "", est_ids[i]);
    fprintf(tu_est_f, "\n");
    if (sec == S_APAR) for (int i = 0; i < est_n; i++) fprintf(tu_est_f, "estilo_z_%s=%d\n", est_ids[i], 2500 + i);   /* 3.2: cartões */
    for (int i = 0; i < NSEC; i++) fprintf(tu_est_f, "secz_%s=%d\n", SEC[i].id, 1000 + i);
    for (int i = 0; i < nanc; i++) fprintf(tu_est_f, "ancora_%s=%.0f\n", ANC[i].n, ANC[i].y - rol);
    for (int i = 0; i < nlnk; i++) {
        if (LNK[i].sec >= 0) fprintf(tu_est_f, "link_%d=%s#%s\n", 1100 + i, SEC[LNK[i].sec].id, LNK[i].anc);
        else fprintf(tu_est_f, "link_%d=!%s\n", 1100 + i, LNK[i].cmd);
    }
    if (sec == S_ENERGIA)
        fprintf(tu_est_f, "bat_ok=%d\nbat_real=%d\nbat_carr=%d\nbat_tomada=%d\nest_fonte=%d\nest_txt=%s\nnpontos=%d\nnreg=%ld\n",
                bat.ok, bat.real, bat.carr, bat.tomada, bat_est_fonte, bat_est_txt, nbp, bat_nreg);
    /* 3.3 (§24): lista suspensa, arrasto, caixa da barra e ordem do dock */
    fprintf(tu_est_f, "versao_33=3.3\nlista_aberta=%d\nlista_qual=%d\nlista_n=%d\nlista_sel=%d\nlista_rol=%.0f\nlista_rol_max=%.0f\nlista_caixa=%.0f %.0f %.0f %.0f\n",
            ini_lst.aberta, ini_lst_qual, ini_lst.n, ini_lst.sel, ini_lst.rol, ini_lst.rol_max, ini_lst.bx, ini_lst.by, ini_lst.bw, ini_lst.bh);
    if (ini_lst.aberta) for (int i = 0; i < ini_lst.n; i++) fprintf(tu_est_f, "lista_%d=%s\n", i, ini_lst_v[i]);
    fprintf(tu_est_f, "arrasto=%d\narr_tipo=%d\narr_de=%d\narr_para=%d\narr_feitos=%d\narr_quadros=%d\n", ARR.ativo, ARR.tipo, ARR.de, ARR.para, ARR.feitos, arr_quadros);
    if (sec == S_INICIO && !ed_cortina && aj_atual() != 3) {
        int seq[EB_N + 2], on[EB_N], n = ini_bt_seq(seq, on);
        fprintf(tu_est_f, "barra_caixa=");
        for (int i = 0; i < n; i++) fprintf(tu_est_f, "%s%s%s", i ? "," : "", seq[i] < EB_N && !on[seq[i]] ? "-" : "", seq[i] < EB_N ? EB_ID[seq[i]] : "|");
        fprintf(tu_est_f, "\n");
        for (int i = 0; i < bt_nsl; i++) { int t = bt_sl[i].tok; char nm[24];
            if (t < EB_N) snprintf(nm, sizeof nm, "%s", EB_ID[t]); else if (t == BT_D1) snprintf(nm, sizeof nm, "|1"); else if (t == BT_D2) snprintf(nm, sizeof nm, "|2"); else snprintf(nm, sizeof nm, "vazio%d", t - BT_VAZ);
            fprintf(tu_est_f, "bts %s %.0f %.0f %.0f %.0f\n", nm, bt_sl[i].x + bt_sl[i].w / 2, bt_sl[i].y + bt_sl[i].h / 2, bt_sl[i].w, bt_sl[i].h); }
        char it[24][64]; int nd; ini_dock_le(it, &nd); char v[900]; ini_junta(it, nd, v, sizeof v);
        fprintf(tu_est_f, "dock_caixa=%s\ndock_nvis=%d\n", v, DG.nvis);
    }
    tu_estado_fecha();
}
/* assinatura barata do que a seção Energia mostra (redesenha só se mudar; senão a cada 60 s) */
static long energia_assinatura(void) {
    bat_agora();
    return bat.axp * 1000L + bat.carr * 100 + bat.cheia * 10 + bat.tomada + (access("/tmp/nao-hibernar", F_OK) == 0) * 7 + brilho_pct(0) * 100000L;
}
static long en_ult; static time_t en_t_ult;   /* o que a seção Energia mostrou por último (redesenho só se mudar) */
/* 24/12: assinatura barata (sem processo) do que as OUTRAS seções mostram e muda sozinho: redesenha só quando muda.
   Sistema = minuto (hora, memória, "Ligado há") + log da instalação + modo/cabo USB; Wi-Fi e rede = o /tmp/wifi-estado
   (faixa do sinal; o número relido a cada minuto); as demais não mudam sozinhas (0). Testes: SA_* do energia-teste. */
static unsigned long sec_ult; static int sec_ult_n = -1;
static unsigned long sec_assinatura(void) {
    unsigned long h = 5381; FILE *f;
    switch (sec) {
    case S_SISTEMA: {
        double up = 0; struct stat st;
        if ((f = fopen("/proc/uptime", "r"))) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
        h = (unsigned long)(time(NULL) / 60) * 131 + (unsigned long)(up / 60);
        if (atu_rodando) { h = h * 31 + (stat("/tmp/atualiza-sistema.log", &st) == 0 ? (unsigned long)st.st_size * 31 + (unsigned long)st.st_mtime : 0);
                           h = h * 2 + (access("/tmp/atualiza-sistema.fim", F_OK) == 0); }
        char m[24] = "", su[32] = ""; FILE *u;   /* modo e cabo (o vigia/aviso pode trocar com a tela aberta) */
        if ((u = fopen("/tmp/usb-modo", "r"))) { if (!fgets(m, sizeof m, u)) m[0] = 0; fclose(u); }
        if ((u = fopen("/sys/class/udc/musb-hdrc.1.auto/state", "r"))) { if (!fgets(su, sizeof su, u)) su[0] = 0; fclose(u); }
        for (char *c = m; *c; c++) h = h * 33 + (unsigned char)*c;
        for (char *c = su; *c; c++) h = h * 33 + (unsigned char)*c;
        return h; }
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
    default: return 0;
    }
}
static int sec_ini(int s) {   /* o que a seção precisa ler ao entrar */
    atu_cache = 0;
    if (s == S_WIFI) carrega_salvas();
    if (s == S_ENERGIA) bat_curva(1);
    return 0;
}
/* coluna lateral (3.0-2, 25/12, pedido do Alan: "mantenha um padrão"): 10 itens com o MESMO passo, distribuídos pela altura
   toda. Antes os 3 de baixo ficavam mais altos por causa da faixa física de baixo (7 × 37 + 3 × 53), e o espaçamento parecia
   errado. Passo uniforme ≥ 36 px (premissa do Alan, 24/12); o alvo é o passo inteiro. */
static double LAT_Y[NSEC + 1];
static void lateral_calcula(void) {
    double top = TOPO + 4, bot = H - 4; int n = NSEC;
    double uni = (bot - top) / (double)n;
    if (W < 600 && uni > 62) uni = 62;                       /* retrato: como antes, no máximo 62 */
    if (W >= 600 && uni > EST_M.item_lat) uni = EST_M.item_lat;
    for (int i = 0; i <= n; i++) LAT_Y[i] = top + i * uni;
}
/* 26/12: barra fixa do rascunho (Desfazer | Aplicar) e a pergunta ao sair com pendência */
#define RS_BH 76
static int rs_barra_on(void) { return sec == S_INICIO && rs_n > 0 && !buscando && !replicando && !vendo_salvas && !escolhendo_fundo && !pedindo_senha; }
static void rs_barra_desenha(void) {
    double x0 = ESQ, w = W - ESQ, y = H - RS_BH;
    est_cor(cr, T.escuro ? "#0e151d" : "#ffffff", 0.97); cairo_rectangle(cr, x0, y, w, RS_BH); cairo_fill(cr);
    est_cor(cr, T.texto2, 0.35); cairo_rectangle(cr, x0, y, w, 1); cairo_fill(cr);
    double bh = 56, by = y + (RS_BH - bh) / 2, gap = 10, bw = W < 600 ? (w - 3 * gap) / 2 : 170, xa = x0 + w - gap - bw, xd = xa - gap - bw;
    if (W >= 600) { est_cor(cr, T.texto, 1); est_texto(cr, _("Mudanças ainda não aplicadas"), x0 + 18, by + bh / 2 + 5 * EST_FONTE, EST_M.rotulo, 0, 0, xd - x0 - 30); }
    est_pilula(cr, xd, by, bw, bh, _("Desfazer"), T.texto2, 1, EST_M.rotulo);
    est_pilula(cr, xa, by, bw, bh, _("Aplicar"), T.destaque, 0, EST_M.rotulo);
    zona(x0, y, w, RS_BH, 2498);   /* a faixa da barra não deixa o toque cair no conteúdo de baixo */
    zt(xd, by, bw, bh, 2496); zt(xa, by, bw, bh, 2495);
}
static void rs_pergunta_desenha(void) {
    est_cor(cr, "#000000", 0.45); cairo_rectangle(cr, 0, 0, W, H); cairo_fill(cr); zona(0, 0, W, H, 2497);
    double cw = W < 600 ? W - 40 : 460, ch = 200, cx = (W - cw) / 2, cy = (H - ch) / 2;
    est_cartao(cr, cx, cy, cw, ch, 0);
    est_cor(cr, T.texto, 1); est_texto(cr, _("Aplicar as mudanças?"), cx + cw / 2, cy + 44, EST_M.rotulo + 3, 1, 1, cw - 30);
    est_cor(cr, T.texto2, 1); est_texto(cr, _("A Tela inicial tem mudanças que ainda não foram aplicadas."), cx + cw / 2, cy + 78, EST_M.rotulo - 1, 0, 1, cw - 30);
    double bw = (cw - 3 * 14) / 2, bh = 56, by = cy + ch - bh - 18;
    est_pilula(cr, cx + 14, by, bw, bh, _("Descartar"), T.perigo, 1, EST_M.rotulo);
    est_pilula(cr, cx + 28 + bw, by, bw, bh, _("Aplicar"), T.destaque, 0, EST_M.rotulo);
    zona(cx, cy, cw, ch, 2499); zt(cx + 14, by, bw, bh, 2491); zt(cx + 28 + bw, by, bw, bh, 2490);
}
static int rs_sai(int z) {   /* este toque sai da Tela inicial (ou fecha o app)? */
    if (z == 2442 || z == 1 || z == 1400 || z == 198) return 1;
    if (z >= 1000 && z < 1000 + NSEC) return z - 1000 != S_INICIO;
    if (z >= 1100 && z < 1100 + MAXLNK) { int k = z - 1100; return k < nlnk && LNK[k].sec != S_INICIO; }
    return 0;
}
static void desenha_q(void);
static void desenha_arrasto_q(void);
static void desenha_rolagem_q(void);
static int pf_sync = -1;
static void pf_quadro(void (*fn)(void)) {   /* mede um quadro (o de fora; os redesenhos internos contam junto) */
    if (pf_prof) { fn(); return; }
    if (pf_sync < 0) pf_sync = getenv("CONF_PERFIL_SYNC") && *getenv("CONF_PERFIL_SYNC") == '1';
    pf_prof = 1; int d0_ = desenhos_total; double t0 = agora_s(); fn(); pf_passes = desenhos_total - d0_; double t1 = agora_s(), t2 = t1;
    if (pf_sync && d) { XSync(d, False); t2 = agora_s(); }
    pf_prof = 0; double c = (t1 - t0) * 1000, x = (t2 - t1) * 1000; pf_ult = c; pf_n++; pf_cli_soma += c; pf_x_soma += x; if (c > pf_cli_max) pf_cli_max = c; if (x > pf_x_max) pf_x_max = x;
}
static void desenha(void) { pf_quadro(desenha_q); }
static void desenha_q(void) {
    desenhos_total++; alto_ok = 0; if (alto) { cairo_surface_destroy(alto); alto = NULL; alto_h = 0; }   /* 26/12: a imagem alta (até 25 MB) só vive durante a rolagem (é remontada a cada quadro completo de qualquer jeito) */
    if (sec == S_ENERGIA) { en_ult = energia_assinatura(); en_t_ult = time(NULL); }
    else { sec_ult = sec_assinatura(); sec_ult_n = sec; }
    cairo_save(cr); zonas_limpa(); tema_carrega();
    if (idioma_confere() && d) est_janela_app(d, win, _("Configurações"), "configuracoes");   /* idioma trocado: título novo */
    est_fundo(cr, W, H);
    Y = TOPO + 8 - rol; FIM = 0; nanc = 0; nlnk = 0; realce_prox = 0; g_aberto = 0; PL.on = 0; g_k = 0; g_refaz = 0;
    if (anc_realce[0] && agora_s() >= realce_ate) anc_realce[0] = 0;
    cabecalho_secao();
    SEC[sec].fn();
    grupo_fecha();
    if (Y > FIM) FIM = Y;
    if (rs_barra_on()) FIM += RS_BH;   /* 26/12: o fim do conteúdo rola para cima da barra do rascunho */
    rol_max = (int)(FIM + rol - H + 6); if (rol_max < 0) rol_max = 0;
    if (anc_pend[0]) {   /* link/linha de comando com âncora: rola até ela e realça 1,2 s (um redesenho a mais) */
        int k = -1; for (int i = 0; i < nanc; i++) if (!strcmp(ANC[i].n, anc_pend)) k = i;
        if (k >= 0) {
            int r = (int)(ANC[k].y - 12); if (r < 0) r = 0; if (r > rol_max) r = rol_max;
            snprintf(anc_realce, sizeof anc_realce, "%s", anc_pend); realce_ate = agora_s() + 1.2; anc_pend[0] = 0;
            rol = r; cairo_restore(cr); desenha(); return;
        }
        if (!mais && !anc_tentou) { anc_tentou = 1; mais = 1; cairo_restore(cr); desenha(); return; }   /* pode estar em "Mais opções" */
        if (anc_tentou == 1 && mais) mais = 0;
        anc_pend[0] = 0;
    }
    if (rol > rol_max) { rol = rol_max; cairo_restore(cr); desenha(); return; }   /* conteúdo encolheu */
    {   static int g_prof; if (g_refaz && g_prof < 2) { g_prof++; cairo_restore(cr); desenha(); g_prof--; return; } }   /* 26/12: cartão passou do recorte: refaz já sabendo */
    if (vendo_salvas) { desenha_salvas(); cairo_restore(cr); apresenta(0, 0, W, H); publica(); return; }
    if (escolhendo_fundo) { desenha_seletor_fundo(); cairo_restore(cr); apresenta(0, 0, W, H); publica(); return; }
    if (buscando) { desenha_busca(); cairo_restore(cr); apresenta(0, 0, W, H); publica(); return; }
    if (replicando) { desenha_replicar(); cairo_restore(cr); apresenta(0, 0, W, H); publica(); return; }
    if (pedindo_senha) { desenha_senha(); est_mt_desenha(cr, W, H); cairo_restore(cr); apresenta(0, 0, W, H); publica(); return; }
    /* indicador de rolagem */
    if (rol_max > 0) {
        double area = H - 16, alt = area * (H / (double)(H + rol_max)); if (alt < 30) alt = 30;
        est_cor(cr, T.texto2, 0.35); est_ret(cr, W - 7, 8 + (area - alt) * rol / (double)rol_max, 4, alt, 2); cairo_fill(cr);
    }
    /* aviso: pílula escura no rodapé do conteúdo (quebra em até 2 linhas) */
    if (aviso[0]) {
        char al[2][160]; double fs = 12.5; int n = est_quebra(cr, aviso, CW() - 40, fs, 0, al, 2);
        double aw = n > 1 ? CW() : est_mede(cr, aviso, fs, 0) + 36; if (aw > CW()) aw = CW();
        double ah = (n > 1 ? 54 : 38) * EF(), ax = X0() + (CW() - aw) / 2, ay = H - 14 - ah - (rs_barra_on() ? RS_BH : 0);
        est_cor(cr, "#0b1219", 0.88); est_ret(cr, ax, ay, aw, ah, 19); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1);
        for (int i = 0; i < n; i++) est_texto(cr, al[i], ax + aw / 2, ay + ah / 2 + (fs * 0.36 + (i - (n - 1) / 2.0) * (fs + 4)) * EST_FONTE, fs, 0, 1, aw - 24);
    }
    if (rs_barra_on()) rs_barra_desenha();
    /* coluna lateral */
    lateral_calcula();
    est_lateral(cr, 0, TOPO, ESQ, H - TOPO, 1);   /* cor lateral + divisa (padrão) / lista branca afundada (Clássica) */
    for (int i = 0; i < NSEC; i++) {
        double cy = LAT_Y[i], ch = LAT_Y[i + 1] - LAT_Y[i];
        const char *rot = _(SEC[i].nome);
        if (ESQ >= 100) {   /* 3.0: abrevia pelo curtos.txt antes do "…" ("Toque/teclado") */
            double lw = ESQ - 16 - (EST_M.ic_lat + 24) - 6;
            if (est_mede_px(cr, rot, EST_M.fonte_lat * EST_FONTE, i == sec) > lw) { const char *k = est_curto(rot, 1);
                if (k && est_mede_px(cr, k, EST_M.fonte_lat * EST_FONTE, i == sec) > lw && est_curto(rot, 2)) k = est_curto(rot, 2);
                if (k) rot = k; }
        }
        double cap = W < 600 ? 56 : EST_M.item_lat - 6, ih = ch - 4 > cap ? cap : ch - 4;   /* caixa de seleção: no máximo a de antes; o alvo é o passo inteiro */
        est_item_lateral(cr, 8, cy + (ch - ih) / 2, ESQ - 16, ih, i == sec, SEC[i].ico, SEC[i].cor, ESQ < 100 ? "" : rot, -1, 0);
        zona(0, cy, ESQ, ch, 1000 + i);   /* contínua: a de baixo vence na sobra de 6 px do zona(), então o alvo é o passo */
    }
    if (ini_lst.aberta) est_lista_desenha(cr, &ini_lst, W, H);   /* 3.3: por cima de tudo (a zona "fora" cobre a lateral) */
    if (rs_perg) rs_pergunta_desenha();
    publica();
    cairo_restore(cr); apresenta(0, 0, W, H);
    {   static unsigned long ass0; unsigned long a = 5381;   /* assinatura dos alvos (sem a barra/pergunta do rascunho) */
        for (int i = 0; i < est_nz; i++) { if (est_z[i].id >= 2490 && est_z[i].id <= 2499) continue;
            a = a * 33 + (unsigned long)est_z[i].id; a = a * 33 + (unsigned long)(long)est_z[i].x; a = a * 33 + (unsigned long)(long)est_z[i].y; a = a * 33 + (unsigned long)(long)est_z[i].w; a = a * 33 + (unsigned long)(long)est_z[i].h; }
        if (a != ass0) { ass0 = a; t_layout = pf_ms_agora() & 0xffffffffUL; } }
}
/* 3.3: no arrasto só a caixa (barra ou dock) é refeita: fundo + cartão + fichas, recortado no cartão */
static void desenha_arrasto(void) { pf_quadro(desenha_arrasto_q); }
static void desenha_arrasto_q(void) {
    double cx = ARR.tipo == 1 ? BG.cx : DG.cx, cy = ARR.tipo == 1 ? BG.cy : DG.cy, cw = ARR.tipo == 1 ? BG.cw : DG.cw, ch = ARR.tipo == 1 ? BG.chh : DG.chh;
    arr_quadros++;
    cairo_save(cr); cairo_rectangle(cr, cx, cy, cw, ch); cairo_clip(cr);
    est_fundo(cr, W, H); est_cartao(cr, cx, cy, cw, ch, 0);
    if (ARR.tipo == 1) ini_bt_caixa(0); else ini_dk_caixa(0);
    cairo_restore(cr);
    apresenta(cx, cy, cw, ch); publica();
}
/* 26/12: rolagem sem redesenhar a seção. No 1º movimento de cada rolagem o conteúdo inteiro (cabeçalho + seção) é
   desenhado uma vez numa imagem alta e transparente (rol = 0); cada quadro da rolagem só compõe fundo + essa imagem
   deslocada + indicador e sobe a área à direita da coluna lateral. Ao soltar, um quadro completo refaz zonas e estado. */
static void alto_invalida(void) { alto_ok = 0; }
static int alto_monta(void) {
    int ht = rol_max + H + 16; if (ht > 8000) return 0;
    if (!alto || alto_h < ht || alto_w != W) { if (alto) cairo_surface_destroy(alto); alto = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, ht); alto_h = ht; alto_w = W; }
    if (fundo_img) cairo_surface_destroy(fundo_img);
    fundo_img = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); { cairo_t *f = cairo_create(fundo_img); est_fundo(f, W, H); cairo_destroy(f); }
    static EstZona zs[EST_MAXZ]; int nzs = est_nz; memcpy(zs, est_z, sizeof zs);
    cairo_t *salvo = cr, *c = cairo_create(alto); int rol_s = rol, fim_s = FIM;
    cairo_set_operator(c, CAIRO_OPERATOR_CLEAR); cairo_paint(c); cairo_set_operator(c, CAIRO_OPERATOR_OVER);
    cr = c; rol = 0; zonas_limpa();
    Y = TOPO + 8; FIM = 0; nanc = 0; nlnk = 0; realce_prox = 0; g_aberto = 0; PL.on = 0; g_k = 0; g_refaz = 0;
    cabecalho_secao(); SEC[sec].fn(); grupo_fecha();
    cr = salvo; rol = rol_s; FIM = fim_s; cairo_destroy(c);
    memcpy(est_z, zs, sizeof zs); est_nz = nzs;   /* as zonas do último quadro completo (o soltar refaz) */
    alto_ok = 1; alto_montagens++; return 1;
}
static void desenha_rolagem(void) { pf_quadro(desenha_rolagem_q); }
static void desenha_rolagem_q(void) {
    if (!alto_ok && !alto_monta()) { desenha_q(); return; }
    rol_quadros++;
    cairo_save(cr); cairo_rectangle(cr, ESQ, 0, W - ESQ, H); cairo_clip(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE); cairo_set_source_surface(cr, fundo_img, 0, 0); cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER); cairo_set_source_surface(cr, alto, 0, -rol); cairo_paint(cr);
    /* a divisa da coluna lateral passa 3 px da borda (est_lateral) */
    if (EST_98) est_cor(cr, T.fundo1, 1); else est_cor(cr, "#000000", T.escuro ? 0.3 : 0.06);
    cairo_rectangle(cr, ESQ, TOPO, 3, H - TOPO); cairo_fill(cr);
    if (rol_max > 0) {
        double area = H - 16, alt = area * (H / (double)(H + rol_max)); if (alt < 30) alt = 30;
        est_cor(cr, T.texto2, 0.35); est_ret(cr, W - 7, 8 + (area - alt) * rol / (double)rol_max, 4, alt, 2); cairo_fill(cr);
    }
    if (rs_barra_on()) rs_barra_desenha();
    cairo_restore(cr);
    apresenta(ESQ, 0, W - ESQ, H); t_layout = pf_ms_agora() & 0xffffffffUL; publica();
}
/* realce do aperto: sobe só o retângulo da zona sob o dedo */
static void apresenta_zona(int x, int y) {
    for (int i = est_nz - 1; i >= 0; i--) { EstZona *z = &est_z[i];
        if (x >= z->x && x < z->x + z->w && y >= z->y && y < z->y + z->h) { apresenta(z->x, z->y, z->w, z->h); return; } }
}
static void sec_vai_limpa(void) { est_lista_fecha(&ini_lst); ARR.ativo = 0; ARR.cand = -1; ARR.rows_min = 0; }
static int toque(int z) {   /* devolve 1 para sair */
    if (est_mt.aberto) { est_mt_toque(z, d, win, senha, sizeof senha); return 0; }
    if (ini_lst.aberta) { ini_lista_toque(z); return 0; }   /* 3.3: lista suspensa aberta: escolhe ou fecha */
    if (rs_perg) {   /* 26/12: "Aplicar as mudanças?" — Aplicar/Descartar e segue para onde ia; fora = fica */
        int pz = rs_pend_z, ps = rs_pend_sair; rs_perg = 0; rs_pend_z = -1; rs_pend_sair = 0;
        if (z == 2499) { rs_perg = 1; rs_pend_z = pz; rs_pend_sair = ps; return 0; }   /* no cartão, fora dos botões */
        if (z != 2490 && z != 2491) return 0;
        if (z == 2490) rs_aplica(); else rs_descarta();
        if (ps) return 1;
        return pz >= 0 ? toque(pz) : 0;
    }
    if (z == 2495) { rs_aplica(); snprintf(aviso, sizeof aviso, "%s", _("Tela inicial aplicada.")); return 0; }
    if (z == 2496) { rs_descarta(); snprintf(aviso, sizeof aviso, "%s", _("Mudanças desfeitas.")); return 0; }
    if (z == 2498) return 0;
    if (rs_n && rs_sai(z)) { rs_perg = 1; rs_pend_z = z; return 0; }
    if (z == 83) return 0;
    if (z == 84) { est_ver_senha = !est_ver_senha; return 0; }
    if (z == 979) { if (est_senha_do_cofre(d, win, senha, sizeof senha)) est_mt.tudo = 0; return 0; }
    if (z != 60 && z != 61 && z != 66 && z != 199 && z != 2060) confirma = 0;
    if (z == 2442) { if (getenv("CONF_PNG")) return 0; return 1; }   /* 3.2: "Editar na tela inicial ›" fecha as Configurações */
    if (z >= 2000 && z < 2480) { inicio_toque(z); return 0; }
    if (z >= 2500 && z < 2520) { estilos_le(); if (z - 2500 < est_n) { aj_grava("estilo", est_ids[z - 2500]); aj_aplica(); } return 0; }   /* 3.2: cartões do estilo */
    if (z == 1) return 1;
    if (z == 1400) { busca_abre(NULL); return 0; }
    if (buscando) { busca_toque(z); return 0; }
    if (z >= 1000 && z < 1000 + NSEC) { sec_vai(z - 1000, NULL); return 0; }
    if (z == 1090) { mais = !mais; return 0; }
    if (z >= 1100 && z < 1100 + MAXLNK) {   /* link: outra seção/âncora ou um app */
        int k = z - 1100; if (k >= nlnk) return 0;
        if (LNK[k].sec >= 0) { char a[24]; snprintf(a, sizeof a, "%s", LNK[k].anc); sec_vai(LNK[k].sec, a); }
        else est_executa(LNK[k].cmd);
        return 0;
    }
    if (z >= 1300 && z <= 1302) { rep_marca[z - 1300] = !rep_marca[z - 1300]; return 0; }
    if (z == 1310) { faz_replicar(); return 0; }
    if (z == 1311) { replicando = 0; return 0; }
    if (z >= 180 && z <= 187) {   /* USB (24/12): troca ao vivo; 25/12: só esta conexão, o padrão só pelo 187 */
        char c[200];
        if (z <= 183) { snprintf(c, sizeof c, "usb-modo %s > /tmp/usb-modo-conf.log 2>&1", USB_M[z - 180]);
                        snprintf(aviso, sizeof aviso, _("Cabo USB: %s (só esta conexão)"), _(USB_R[z - 180])); est_sistema(c);
                        if (z == 183) est_executa("touchpad-pc"); }
        else if (z == 187) { usb_le(); int k = -1; for (int i = 0; i < 4; i++) if (!strcmp(usb_modo, USB_M[i])) k = i;
                             if (k >= 0 && strcmp(conf_le("usb_padrao", "rede"), USB_M[k])) {
                                 snprintf(c, sizeof c, "usb-modo padrao %s", USB_M[k]); est_sistema(c);
                                 snprintf(aviso, sizeof aviso, _("Ao conectar no computador: %s"), _(USB_R[k])); } }
        else if (z == 184) conf_grava("usb_avisar", conf_le_int("usb_avisar", 1) ? "0" : "1");
        else if (z == 185) { snprintf(c, sizeof c, "usb-modo internet %d", conf_le_int("usb_internet", 0) ? 0 : 1); est_sistema(c); }
        else est_executa("touchpad-pc");
        return 0;
    }
    if (z == 175) { sec_vai(S_ENERGIA, NULL); return 0; }   /* 2.2: atalho antigo (o teste antigo ainda pode tocar) */
    int s = conf_le_int("standby", 30), k = 0; while (k < 5 && STANDBY[k] != s) k++;
    switch (z) {
    case 10: brilho_pct(-1); break;
    case 11: brilho_pct(1); break;
    case 12: if (k > 0) aplica_standby(STANDBY[k - 1]); break;
    case 13: if (k < 5) aplica_standby(STANDBY[k + 1]); break;
    case 14: aj_grava("tema", !strcmp(aj_le("tema", "claro"), "escuro") ? "claro" : "escuro"); aj_aplica();
             snprintf(aviso, sizeof aviso, "%s", _("Navegador e Editor mudam de tema na próxima vez que o tablet ligar.")); break;
    case 190: case 191: { estilos_le(); int i = (estilo_atual() + (z == 191 ? 1 : est_n - 1)) % est_n; aj_grava("estilo", est_ids[i]); aj_aplica(); break; }
    case 192: case 193: {   /* fonte: só as famílias instaladas (a sans sempre) */
        int i = familia_atual();
        for (int n = 0; n < EST_NFONTES; n++) { i = (i + (z == 193 ? 1 : EST_NFONTES - 1)) % EST_NFONTES; if (est_fonte_instalada(i)) break; }
        aj_grava("fonte_familia", EST_FONTES[i].id); aj_aplica(); break; }
    case 198: abre_replicar(); break;
    case 199: if (confirma == 4) { confirma = 0; restaura_aparencia(); } else confirma = 4; break;
    case 153: abre_nome_campo(); break;
    case 89: salva_nome(); pedindo_senha = 0; campo_loja = 0; est_executa("teclado esconder"); memset(senha, 0, sizeof senha); break;
    case 200: case 201: { int v = conf_le_int("relogio_volume_toque", 100) + (z == 200 ? -10 : 10); if (v < 30) v = 30; if (v > 100) v = 100;
                          char b[8]; snprintf(b, sizeof b, "%d", v); conf_grava("relogio_volume_toque", b); break; }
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
        char c[64]; conf_grava("interface", IFC_ID[z - 160]); snprintf(c, sizeof c, "brisa-interface trocar %s", IFC_ID[z - 160]); est_executa(c);
        ajust = -1; break; }   /* os ajustes seguem a interface em uso */
    case 15: abre_seletor_fundo(); break;
    case 17: muda_fonte(-1); break;
    case 18: muda_fonte(1); break;
    case 16: fundo_sem(); break;
    case 950: escolhendo_fundo = 0; break;
    case 952: if (fundo_pag > 0) fundo_pag--; break;
    case 953: if (fundo_pag + 1 < fundo_paginas()) fundo_pag++; break;
    case 951: escolhendo_fundo = 0; fundo_sem(); snprintf(aviso, sizeof aviso, "%s", _("Papel de parede removido.")); break;
    case 900: case 901: case 902: case 903: case 904: case 905: case 906: case 907: {
        int i = fundo_pag * 8 + (z - 900); if (i >= nfundos) break;
        char cmd[1500], q[640], qr[660], rp[320], dst[64], dstr[64]; const char *p = fundo_arq[i];
        fundo_arq_aj(dst, sizeof dst, ""); fundo_arq_aj(dstr, sizeof dstr, ".retrato");   /* F2b: a da interface ajustada */
        aspas_sh(p, q, sizeof q); retrato_de(p, rp, sizeof rp);
        if (strcmp(rp, p) && access(rp, R_OK) == 0) { aspas_sh(rp, qr, sizeof qr); snprintf(cmd, sizeof cmd, "cp %s '%s' && cp %s '%s'", q, dst, qr, dstr); }
        else snprintf(cmd, sizeof cmd, "cp %s '%s' && rm -f '%s'", q, dst, dstr);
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
    case 80: pedindo_senha = 0; campo_loja = 0; aviso[0] = 0; est_executa("teclado esconder"); memset(senha, 0, sizeof senha); break;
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
        char kc[64]; snprintf(kc, sizeof kc, "controle_%s", jogo_perfil[z - 800]);
        conf_grava(kc, conf_le_int(kc, 1) ? "0" : "1"); break; }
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
    case 60: if (confirma == 1) { if (irreversivel_recusa("reiniciar")) { confirma = 0; break; } est_executa("sync; reboot"); return 1; } confirma = 1; break;
    case 64: { char r[200]; atu_cache = 0; snprintf(atu_msg, sizeof atu_msg, "%s", _("procurando no NAS...")); desenha();
               le_linha("atualiza-sistema verificar 2>&1 | tail -1", r, sizeof r); snprintf(atu_msg, sizeof atu_msg, "%s", r); } break;
    case 65: if (irreversivel_recusa("atualiza-sistema instalar")) break;
             unlink("/tmp/atualiza-sistema.fim"); unlink("/tmp/atualiza-sistema.log");
             est_executa("atualiza-sistema instalar > /tmp/atualiza-sistema.out 2>&1; touch /tmp/atualiza-sistema.fim");
             atu_rodando = 1; atu_pronta = 0; atu_cache = 0; snprintf(atu_msg, sizeof atu_msg, _("Em andamento: %s"), _("começando...")); break;
    case 66: if (confirma == 3) { if (irreversivel_recusa("reiniciar (atualização)")) { confirma = 0; break; } est_executa("sync; reboot"); return 1; } confirma = 3; break;
    case 67: if (irreversivel_recusa("atualiza-sistema voltar")) break;
             { char r[200]; atu_cache = 0; le_linha("atualiza-sistema voltar 2>&1 | tail -1", r, sizeof r); snprintf(atu_msg, sizeof atu_msg, "%s", r); } break;
    case 62: conf_grava("loja_auto", conf_le_int("loja_auto", 1) ? "0" : "1"); break;
    case 63: conf_grava("economia", conf_le_int("economia", 0) ? "0" : "1"); est_executa("energia acesa"); break;
    case 170: case 171: {   /* aviso de bateria baixa (lido pelo guarda-bateria a cada 5 min) */
        int av = conf_le_int("bateria_aviso", 10), kk = 0; while (kk < 3 && AVISOS[kk] < av) kk++;
        kk += z == 171 ? 1 : -1; if (kk < 0) kk = 0; if (kk > 3) kk = 3;
        char b[8]; snprintf(b, sizeof b, "%d", AVISOS[kk]); conf_grava("bateria_aviso", b); break; }
    case 172: manter_acesa(access("/tmp/nao-hibernar", F_OK) != 0); usleep(150000); break;
    case 61: if (confirma == 2) { if (irreversivel_recusa("desligar")) { confirma = 0; break; } est_executa("desligar"); return 1; } confirma = 2; break;
    }
    return 0;
}
static void origem_janela(void) {
    if (!d || !win) return;
    int ox = 0, oy = 0; Window filho; XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &filho); OX = ox; OY = oy;
}
int main(int argc, char **argv) {
    char anc[24] = "";
    if (getenv("CONF_PNG")) {   /* pré-visualização sem X: CONF_PNG=saida.png [CONF_SEC=n|nome[#âncora]] [CONF_ROL=px] [CONF_MAIS=1] [CONF_AJUSTA=itf] */
        W = getenv("CONF_W") ? atoi(getenv("CONF_W")) : 800; H = getenv("CONF_H") ? atoi(getenv("CONF_H")) : 414;   /* retrato: 480x734 */
        if (W < 600) setenv("EST_ROTACAO", "direita", 0);   /* retrato = tela girada: a faixa de baixo é a borda direita */
        est_cc_sobre = rs_sobre; tema_carrega(); idioma_inicia("configuracoes");
        est_tela(W < 600 ? 480 : 800, W < 600 ? 800 : 480);
        OX = 0; OY = getenv("CONF_OY") ? atoi(getenv("CONF_OY")) : (W < 600 ? 800 : 480) - H;   /* janela encostada embaixo (barra no alto) */
        if (getenv("CONF_MIGRA")) migra();
        if (getenv("CONF_SEC")) { int s = sec_de_nome(getenv("CONF_SEC"), anc, sizeof anc); sec = s >= 0 ? s : 0; }
        sec_ini(sec); if (anc[0]) snprintf(anc_pend, sizeof anc_pend, "%s", anc); ed_cortina = sec == S_INICIO && (!strcmp(anc, "editar_cortina") || !strcmp(anc, "cortina_add"));
        if (getenv("CONF_MAIS")) mais = 1;
        if (getenv("CONF_AJUSTA")) { const char *a = getenv("CONF_AJUSTA"); for (int i = 0; i < 4; i++) if (!strcmp(a, AJ_ID[i]) || (i == 3 && !strcmp(a, "padrao"))) ajust = i; }
        rol = getenv("CONF_ROL") ? atoi(getenv("CONF_ROL")) : 0; if (getenv("CONF_AVISO")) snprintf(aviso, sizeof aviso, "%s", getenv("CONF_AVISO"));
        if (getenv("CONF_LOJA")) { abre_loja_campo(); if (getenv("CONF_AVISO")) snprintf(aviso, sizeof aviso, "%s", getenv("CONF_AVISO")); }
        if (getenv("CONF_NOME")) abre_nome_campo();
        if (getenv("CONF_REPLICAR")) abre_replicar();
        if (getenv("CONF_BUSCA")) busca_abre(getenv("CONF_BUSCA"));   /* F5: página da busca com o texto dado ("" = vazia) */
        if (getenv("CONF_BUSCA_VERIFICA")) {   /* F5 (teste): toda entrada da busca cai numa âncora que existe; saída = quantas não */
            sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); int ruins = 0;
            for (int i = 0; i < NBUSCA; i++) {
                sec_vai(BUSCA[i].sec, BUSCA[i].anc[0] ? BUSCA[i].anc : NULL); anc_realce[0] = 0; desenha();
                int ok = !BUSCA[i].anc[0] || !strcmp(anc_realce, BUSCA[i].anc) || (BUSCA[i].bin && !tem_bin(BUSCA[i].bin));
                if (!ok) { ruins++; printf("AUSENTE %s#%s (%s)\n", SEC[BUSCA[i].sec].id, BUSCA[i].anc, BUSCA[i].rot); }
            }
            printf("busca: %d entradas, %d sem âncora\n", NBUSCA, ruins); return ruins;
        }
        if (getenv("CONF_SELETOR")) { abre_seletor_fundo(); fundo_pag = atoi(getenv("CONF_SELETOR")); }   /* 23/12: seletor de fundo, página n */
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); desenha();
        if (getenv("CONF_PNG_ROLAGEM")) { int r = atoi(getenv("CONF_PNG_ROLAGEM")); rol = 0; desenha(); rol = r > rol_max ? rol_max : r; desenha_rolagem(); }   /* 26/12: quadro da rolagem (comparar com CONF_ROL) */
        if (getenv("CONF_PNG_VEZES")) { int nv = atoi(getenv("CONF_PNG_VEZES")); double t0 = agora_s(); for (int i = 0; i < nv; i++) { rol = (i * 7) % (rol_max + 1); desenha(); } fprintf(stderr, "%d quadros: %.1f ms/quadro\n", nv, (agora_s() - t0) * 1000 / (nv ? nv : 1)); }   /* 26/12: perfil */
        if (getenv("CONF_LISTA")) { if (!strcmp(getenv("CONF_LISTA"), "nomes")) { ini_pers = 1; desenha(); ini_lista_nomes(); } else ini_lista_menu(); desenha(); }   /* 3.3: prévias da lista aberta */
        if (getenv("CONF_ARRASTO")) {   /* 3.3: prévia no meio de um arrasto: "zona dx dy" (zona 2000+item ou 2450+i) */
            int z = 0, dx = 0, dy = 0; sscanf(getenv("CONF_ARRASTO"), "%d %d %d", &z, &dx, &dy);
            for (int i = 0; i < est_nz; i++) if (est_z[i].id == z) { int cx = (int)(est_z[i].x + est_z[i].w / 2), cy = (int)(est_z[i].y + est_z[i].h / 2);
                arr_inicia(z, cx, cy); arr_move(cx + dx, cy + dy); desenha(); break; }
        }
        cairo_surface_write_to_png(sup, getenv("CONF_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    est_cc_sobre = rs_sobre; tema_carrega(); idioma_inicia("configuracoes");   /* antes de qualquer desenho (lição de 08/12) */
    if (est_ja_aberto(d, "configuracoes")) return 0;   /* já aberto: traz para a frente */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    migra();
    int abrir_loja = 0;
    if (argc > 1) {   /* 3.0: configuracoes <seção>[#âncora]; os nomes antigos continuam (wifi, energia, bateria, loja, fundos, Sistema, prefixo) */
        int s = sec_de_nome(argv[1], anc, sizeof anc); if (s >= 0) sec = s;
        if (!strcasecmp(argv[1], "loja")) abrir_loja = 1;
        if (!strcasecmp(argv[1], "fundos")) abre_seletor_fundo();   /* 23/12: direto no seletor (loja, testes) */
    }
    carrega_salvas();   /* redes Wi-Fi salvas (para marcar na lista) */
    sec_ini(sec); if (anc[0]) snprintf(anc_pend, sizeof anc_pend, "%s", anc); ed_cortina = sec == S_INICIO && (!strcmp(anc, "editar_cortina") || !strcmp(anc, "cortina_add"));
    tema_carrega();
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Configurações"), "configuracoes");   /* maximizada abaixo da barra de status */
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    xsup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); xcr = cairo_create(xsup);
    sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);   /* 26/12: o quadro é montado aqui */
    signal(SIGCHLD, SIG_IGN);
    if (abrir_loja) abre_loja_campo();   /* "configuracoes loja" (botão ⚙ da Loja) */
    if (getenv("EST_CHAVE_ESTADO")) { snprintf(senha_ssid, sizeof senha_ssid, "teste-chave"); senha[0] = 0; pedindo_senha = 1; }   /* teste da chave (chave-teste); nada conecta sem tocar em Conectar */
    int alvo = -1, px = 0, py = 0, rol0 = 0, apertado = 0, arrastou = 0, faixa = 0; XEvent e;
    EstGesto gs = {0};   /* 25/12: as zonas do cabo USB (180–187) só agem com toque curto e parado (est_gesto) */
    for (;;) {
        if (ev_tipo) { double ms = (agora_s() - ev_t0) * 1000; if (ev_tipo == ButtonRelease) ult_rel_ms = ms; else if (ev_tipo == ButtonPress) ult_ap_ms = ms; ev_tipo = 0; }
        while (!XPending(d)) {   /* atualiza a cada 2 s (Wi-Fi, hora, memória) */
            fd_set fsd; FD_ZERO(&fsd); FD_SET(ConnectionNumber(d), &fsd); struct timeval tv = {2, 0};
            int espera_arr = apertado && ARR.cand >= 0 && !ARR.ativo;   /* 3.3: segurando um chip/ícone: acorda no prazo do "segurar" */
            if (espera_arr) { double r = ARR.t0 + arr_segurar_ms() / 1000.0 - x_agora_s(); if (r < 0) r = 0; tv.tv_sec = (long)r; tv.tv_usec = (long)((r - (long)r) * 1e6); }
            int sel_r = select(ConnectionNumber(d) + 1, &fsd, NULL, NULL, &tv);
            if (sel_r == 0 && espera_arr) { XSync(d, False); if (XPending(d)) continue; }   /* 26/12: o soltar pode estar no X ainda: buscar antes de decidir que segurou */
            if (sel_r == 0 && espera_arr && !arrastou && !est_gesto_rolou(&gs) && x_agora_s() - ARR.t0 >= arr_segurar_ms() / 1000.0 - 0.005) {
                arr_inicia(ARR.cand, px, py); ARR.cand = -1; continue; }
            if (sel_r != 0 || apertado) continue;
            if (anc_realce[0] && agora_s() >= realce_ate) { desenha(); continue; }   /* fim do realce da âncora: um redesenho */
            if (sec == S_TELA || sec == S_SOM) continue;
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
        if (est_pediu_fechar(&e)) { if (rs_n && !rs_perg) { rs_perg = 1; rs_pend_sair = 1; desenha(); continue; } break; }
        if (e.type == ButtonPress || e.type == ButtonRelease) { pf_lat(e.xbutton.time); ev_t0 = agora_s(); ev_tipo = e.type; if (e.type == ButtonRelease) ult_rel_idade = (long)((pf_ms_agora() - e.xbutton.time) & 0xffffffffUL); } else if (e.type == MotionNotify) pf_lat(e.xmotion.time);
        {   static FILE *evf; static int evl = -1; if (evl < 0) { const char *a = getenv("CONF_EVLOG"); evl = a && *a; if (evl) evf = fopen(a, "a"); }
            if (evf && (e.type == ButtonPress || e.type == ButtonRelease || e.type == MotionNotify)) {
                int ex = e.type == MotionNotify ? e.xmotion.x : e.xbutton.x, ey = e.type == MotionNotify ? e.xmotion.y : e.xbutton.y; unsigned long et = e.type == MotionNotify ? e.xmotion.time : e.xbutton.time;
                fprintf(evf, "%s %d %d t=%lu idade=%ld z=%d\n", e.type == ButtonPress ? "P" : e.type == ButtonRelease ? "R" : "M", ex, ey, et, (long)((pf_ms_agora() - et) & 0xffffffffUL), zona_em(ex, ey)); fflush(evf); } }
        if (e.type == Expose && e.xexpose.count == 0) { origem_janela(); desenha(); }
        else if (e.type == ConfigureNotify) {
            origem_janela();
            if (e.xconfigure.width != W || e.xconfigure.height != H) { W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(xsup, W, H);
                cairo_destroy(cr); cairo_surface_destroy(sup); sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); alto_invalida(); desenha(); }
        } else if (e.type == KeyPress && pedindo_senha) {   /* digitando a senha */
            char b[16] = ""; KeySym k; int n = est_lookup(&e.xkey, b, sizeof b - 1, &k); b[n > 0 ? n : 0] = 0;
            if (est_tecla_colar(&e.xkey)) est_mt_cola(d, win, senha, sizeof senha);   /* tecla "Colar" */
            else if (k == XK_BackSpace && est_mt_substitui(senha)) { }
            else if (k == XK_Return || k == XK_KP_Enter) { toque(campo_loja == 2 ? 89 : campo_loja ? 86 : 81); }
            else if (k == XK_Escape) toque(80);
            else if (k == XK_BackSpace) { size_t l = strlen(senha); while (l && (senha[l - 1] & 0xC0) == 0x80) l--; if (l) senha[l - 1] = 0; }   /* UTF-8 (22/12) */
            else if (n > 0 && (unsigned char)b[0] >= 32 && strlen(senha) + n < sizeof senha - 1) { est_mt_substitui(senha); strcat(senha, b); }
            desenha();
        } else if (e.type == KeyPress && buscando) { if (busca_tecla(&e.xkey)) desenha(); }
        else if (e.type == KeyPress && !replicando && !escolhendo_fundo && !vendo_salvas && XLookupKeysym(&e.xkey, 0) != XK_Escape) {   /* F5: digitar já busca */
            char b[16] = ""; KeySym k; int n = est_lookup(&e.xkey, b, sizeof b - 1, &k); b[n > 0 ? n : 0] = 0;
            if (n > 0 && (unsigned char)b[0] > 32 && !(e.xkey.state & ControlMask)) { busca_abre(b); desenha(); }
        }
        else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) { if (rs_perg) { rs_perg = 0; rs_pend_z = -1; rs_pend_sair = 0; desenha(); continue; } if (rs_n) { rs_perg = 1; rs_pend_sair = 1; desenha(); continue; } break; }
        else if (e.type == ButtonPress && e.xbutton.button == 3 && pedindo_senha && !est_mt.aberto && zona_em(e.xbutton.x, e.xbutton.y) == 83) {
            est_mt_abre(e.xbutton.x, e.xbutton.y, !campo_loja || strlen(senha) > 70); desenha(); alvo = -2;   /* segurar o dedo no campo da senha */
        }
        else if (e.type == ButtonPress && e.xbutton.button == 1) {
            if (est_mt_aperta(e.xbutton.x, e.xbutton.y)) { alvo = -2; continue; }   /* arrastou uma alça da seleção */
            alvo = zona_em(e.xbutton.x, e.xbutton.y); px = e.xbutton.x; py = e.xbutton.y; rol0 = rol; apertado = 1; arrastou = 0;
            /* 26/12: toque velho = apertado ANTES do último quadro que mudou os alvos de lugar (o dedo mirou na tela de antes):
               não aciona nada nem começa arrasto; só a rolagem continua valendo */
            int velho = t_layout && (long)((t_layout - e.xbutton.time) & 0xffffffffUL) > 0 && (long)((t_layout - e.xbutton.time) & 0xffffffffUL) < 100000;
            if (velho) { toques_velhos++; alvo = -3; }
            est_gesto_aperta(&gs, &e.xbutton);
            faixa = na_faixa(px, py);   /* 3.0: na faixa de baixo o dedo deriva até ~24 px entre apertar e soltar */
            ARR.cand = -1; if (ARR.ativo) arr_termina();   /* (soltar perdido) */
            if (ini_lst.aberta) est_lista_aperta(&ini_lst, py);
            else if (!rs_perg && !velho && !vendo_salvas && !escolhendo_fundo && !pedindo_senha && !replicando && !buscando && arr_pode(alvo)) { ARR.cand = alvo; ARR.t0 = e.xbutton.time / 1000.0; }   /* 26/12: o "segurar" conta da hora do aperto no X, não de quando o app o viu */
            if (alvo != -3 && !(ini_lst.aberta && alvo == EST_LISTA_FORA)) { est_realca(cr, sup, e.xbutton.x, e.xbutton.y); apresenta_zona(e.xbutton.x, e.xbutton.y); }
            XFlush(d);
        }
        else if (e.type == MotionNotify && apertado) {   /* arrastar o conteúdo = rolar (sem janelas por cima) */
            /* 26/12: junta só os movimentos SEGUIDOS (o XCheckTypedWindowEvent pegava um movimento de depois do soltar/do
               próximo aperto e o aplicava neste gesto: rolagem que saltava e alvo fora de ordem) */
            mov_n++; while (XEventsQueued(d, QueuedAfterReading) > 0) { XEvent nx; XPeekEvent(d, &nx); if (nx.type != MotionNotify || nx.xmotion.window != win) break; XNextEvent(d, &e); mov_junt++; }
            est_gesto_move(&gs, e.xmotion.x, e.xmotion.y);
            if (ARR.ativo) { arr_move(e.xmotion.x, e.xmotion.y); continue; }   /* 3.3: arrastando um chip/ícone */
            if (ARR.cand >= 0 && est_gesto_rolou(&gs)) ARR.cand = -1;        /* andou antes do prazo: é rolagem */
            if (ini_lst.aberta) { if (est_gesto_rolou(&gs)) { arrastou = 1; if (est_lista_arrasta(&ini_lst, e.xmotion.y)) desenha(); } continue; }
            int dy = e.xmotion.y - py;
            if (px > ESQ && !rs_perg && !vendo_salvas && !escolhendo_fundo && !pedindo_senha && !replicando && !buscando && rol_max > 0 && (arrastou || abs(dy) > (faixa ? 24 : 12))) {
                arrastou = 1; int r0 = rol; rol = rol0 - dy; if (rol < 0) rol = 0; if (rol > rol_max) rol = rol_max; if (rol != r0) desenha_rolagem();
            }
        }
        else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            apertado = 0;
            int curto = est_gesto_clique(&gs, &e.xbutton);   /* sempre: registra o fim da rolagem para a emenda */
            ARR.cand = -1;
            if (ARR.ativo) { arr_termina(); arrastou = 0; alvo = -1; desenha(); continue; }   /* 3.3: soltou o chip/ícone: grava a ordem */
            if (arrastou) { arrastou = 0; alvo = -1; desenha(); continue; }
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo == -2 || alvo == -3) { alvo = -1; desenha(); continue; }   /* soltar o dedo depois de abrir o menu / toque velho */
            if (z != alvo && alvo >= 0 && faixa && abs(e.xbutton.x - px) <= 24 && abs(e.xbutton.y - py) <= 24) z = alvo;   /* toque curto na faixa */
            if (z == alvo && z >= 180 && z <= 187 && !curto) { alvo = -1; usb_recusados++; desenha(); continue; }
            if (z == alvo && !curto && (ini_lst.aberta || (z >= 2000 && z < 2000 + EB_N) || z == 2050 || z == 2024 || (z >= 2490 && z <= 2496))) { alvo = -1; desenha(); continue; }   /* 3.3: ajuste persistente só com toque curto */
            if (est_mt.aberto && (z != alvo || z < 0)) { est_mt.aberto = est_mt.tudo = 0; }
            else if (z >= 0 && z == alvo) { toques_n++; double tq = agora_s(); int sai_ = toque(z); ult_toque_ms = (agora_s() - tq) * 1000; ult_desenhos0 = desenhos_total; if (sai_) break; }
            desenha();   /* tira o realce do toque */
        }
    }
    return 0;
}
