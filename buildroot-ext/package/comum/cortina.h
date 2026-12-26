/*
 * cortina.h — Brisa Cortina 2.0 (24/12/2026, F3 do docs/36 §10–§11): dados, ações e layout da cortina COMUNS à Completa
 * (lancador), à Clássica (brisa-classica) e à Sob Medida (brisa-sobmedida, xcb). A Retrô não tem cortina.
 * Incluir DEPOIS de estacao.h (e de idioma.h, se houver). A parte de dados não usa cairo; quem incluiu <cairo/cairo.h>
 * ganha também o desenho pronto (ct_desenha_cairo, ct_glifo), usado pela Completa, pela Clássica e pelo sobmedida-prep
 * (que rasteriza os mesmos glifos no cache da Sob Medida: um desenho só para as três cascas).
 *
 * Configuração (estacao.conf, por interface: chave@<itf> → chave → padrão da casca):
 *   cortina=wifi,vpn,acordado,…,app:calculadora   botões na ordem (até CT_MAX = 16; os app: vão para a fileira PROGRAMAS)
 *   cortina_controles=brilho,volume                deslizantes (vazio = nenhum)
 *   cortina_ligada=1|0                             0: o gesto não abre nada (as cascas conferem ct_ligada())
 * Programas: .desktop com X-Cortina=1 (X-Cortina-Nome[,[en]], X-Cortina-Exec, X-Cortina-Estado) em /usr/share/applications
 *   e /mnt/sd/loja/raiz/usr/share/applications; id = nome do arquivo sem ".desktop" e sem "loja-". Ícone branco com alfa
 *   48×48 em /usr/share/estacao/cortina/<id>.png (ou na raiz da loja); sistema novo em …/cortina/sistema/<id>.png.
 * Regra de toque: toque = ação principal (liga/desliga, abre); segurar (≥ 450 ms) = ajustes. O Wi-Fi liga/desliga no toque.
 * API:
 *   ct_carrega(casca)        lê a lista (casca = "completa" | "classica" | "sobmedida": padrão de cada uma); barato
 *   ct_estado()              relê os estados (sem processo: arquivos, /proc, sysfs); chamar ao abrir e a cada 5 s ABERTA
 *   ct_layout(W, hmax)       posições; devolve a altura da cortina (segue o conteúdo, ≤ hmax)
 *   ct_em(x, y)              índice do botão (0..ct.n-1) ou CT_Z_* (deslizante, ✎, ⚙) ou CT_Z_NADA
 *   ct_toque(z, longo)       executa (CORTINA_ACAO_LOG=<arq>: só anota "toque|longo <id> <comando>") e devolve CT_R_*
 *   ct_slider(k, x, final)   valor do deslizante k pelo x (brilho no sysfs; volume no amixer e, ao soltar, "volume N")
 *   ct_publica(f, oy)        zonas para os testes ("z <id> cx cy w h" com o deslocamento oy da janela)
 * Testes: CORTINA_APPS=<pastas:…> e CORTINA_ICONES=<pastas:…> trocam as pastas; CORTINA_SEM_SYSFS=1 não mexe no brilho.
 */
#ifndef CORTINA_H
#define CORTINA_H
#include <dirent.h>
#include <time.h>
#include <sys/stat.h>
#ifndef N_
#define N_(s) (s)
#endif
#ifdef IDIOMA_H
#define CT_TR(s) _(s)
#else
#define CT_TR(s) (s)
#endif

#define CT_MAX 16
enum { CT_Z_NADA = -1, CT_Z_SL0 = -10, CT_Z_SL1 = -11, CT_Z_EDITAR = -12, CT_Z_AJUSTES = -13 };
enum { CT_R_NADA = 0, CT_R_REDESENHA = 1, CT_R_FECHA = 2, CT_R_CASCA = 4 };   /* CASCA: a casca trata (tema, teclado, personalizar) */
typedef struct { const char *id, *nome, *curto, *glifo; int largo; } CtSis;
static const CtSis CT_SIS[] = {
    {"wifi", "Wi-Fi", "Wi-Fi", "wifi", 1},            {"vpn", "VPN", "VPN", "vpn", 1},
    {"acordado", N_("Não hibernar"), N_("Acordado"), "cafe", 0}, {"economia", N_("Economia"), N_("Economia"), "folha", 0},
    {"escuro", N_("Modo escuro"), N_("Escuro"), "lua", 0},       {"teclado", N_("Teclado"), N_("Teclado"), "teclado", 0},
    {"gira", N_("Retrato"), N_("Girar"), "gira", 0},             {"captura", N_("Capturar tela"), N_("Capturar"), "captura", 0},
    {"apps", N_("Apps abertos"), N_("Apps"), "apps", 0},         {"armaz", N_("Armazenamento"), N_("Espaço"), "armaz", 0},
    {"ajustes", N_("Ajustes"), N_("Ajustes"), "ajustes", 0},     {"avisos", N_("Avisos"), N_("Avisos"), "sino", 0},
    {"personalizar", N_("Personalizar"), N_("Editar"), "personalizar", 0},
    {"luz", N_("Luz noturna"), N_("Luz"), "luz", 0},             {"bloquear", N_("Bloquear agora"), N_("Bloquear"), "bloquear", 0},
    {"mudo", N_("Silenciar"), N_("Mudo"), "mudo", 0},            {"usb", N_("Cabo USB"), N_("USB"), "usb", 0},
    {"desligar", N_("Desligar"), N_("Desligar"), "desligar", 0},
};
#define CT_NSIS ((int)(sizeof CT_SIS / sizeof CT_SIS[0]))
typedef struct {
    char id[48];        /* id do sistema ou do programa (sem "app:") */
    int sis;            /* índice em CT_SIS; -1 = programa */
    char nome[48], exec[200], exec_app[200], estado[128], icone[300];
    int on;             /* 1 aceso, 0 apagado, -1 sem estado (atalho), -2 indisponível */
    int largo, prog;    /* botão largo (Wi-Fi, VPN); programa (fileira PROGRAMAS) */
    int x, y, w, h;     /* zona de toque */
    int cx, cy, r;      /* círculo (redondos) */
    char sub[64];       /* texto de estado dos largos (nome da rede, "desligada") */
} CtBotao;
typedef struct {
    CtBotao b[CT_MAX]; int n, nprog;
    int brilho_on, volume_on, ligada;
    char casca[16];
    int W, H, cols, cw, rowh, cab_h;
    int sl_y[2], sl_x0, sl_x1, sl_ord[2], nsl;     /* deslizantes (y do topo, 44 de altura) */
    int ed_x, at_x, cab_y;                          /* ✎ e ⚙ (círculos de 40 no cabeçalho) */
    int prog_y;                                     /* rótulo PROGRAMAS */
    int brilho, volume, bmax, bateria, carregando, wifi_on, teclado, avisos, vol_salvo, vol_lido;
    char ssid[64];
    int arraste;                                    /* deslizante sendo arrastado (-1) */
} Cortina;
static Cortina ct = {.arraste = -1};

static __attribute__((unused)) const char *ct_padrao(const char *casca) {
    if (!strcmp(casca, "sobmedida")) return "wifi,teclado,escuro,acordado,captura,apps,personalizar,ajustes";
    if (!strcmp(casca, "classica")) return "wifi,vpn,acordado,economia,escuro,teclado,captura,apps,armaz,ajustes";
    return "wifi,vpn,acordado,economia,escuro,teclado,gira,captura,apps,armaz,ajustes,avisos";
}
static int ct_le_int_(const char *p, int padrao) { FILE *f = fopen(p, "r"); int v = padrao; if (f) { if (fscanf(f, "%d", &v) != 1) v = padrao; fclose(f); } return v; }
static int ct_tem_cmd_(const char *c) { char p[96]; snprintf(p, sizeof p, "/usr/bin/%s", c); return access(p, X_OK) == 0; }
static __attribute__((unused)) int ct_ligada(void) { return conf_le_itf_int("cortina_ligada", 1) != 0; }
static const char *ct_pastas_(const char *var, const char *padrao) { const char *e = getenv(var); return e && *e ? e : padrao; }
/* .desktop de um programa (id): procura <id>.desktop e loja-<id>.desktop nas pastas; devolve 1 e preenche o botão */
static int ct_le_desktop_(const char *arq, CtBotao *b, int exige_marca) {
    FILE *f = fopen(arq, "r"); if (!f) return 0;
    char l[400], nome[48] = "", nome_tr[48] = "", cnome[48] = "", cnome_tr[48] = "", ex[200] = "", cex[200] = "", es[128] = "";
    int marca = 0, sec = 0; char kn[24] = "", kc[32] = "";
    if (strcmp(EST_IDIOMA, "pt")) { snprintf(kn, sizeof kn, "Name[%s]=", EST_IDIOMA); snprintf(kc, sizeof kc, "X-Cortina-Nome[%s]=", EST_IDIOMA); }
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (l[0] == '[') { sec = !strcmp(l, "[Desktop Entry]"); continue; }
        if (!sec) continue;
#define CT_K(k) (!strncmp(l, k, sizeof(k) - 1) ? l + sizeof(k) - 1 : NULL)
        const char *v;
        if ((v = CT_K("X-Cortina="))) marca = !strcmp(v, "1") || !strcmp(v, "true");
        else if ((v = CT_K("X-Cortina-Nome="))) snprintf(cnome, sizeof cnome, "%s", v);
        else if ((v = CT_K("X-Cortina-Exec="))) snprintf(cex, sizeof cex, "%s", v);
        else if ((v = CT_K("X-Cortina-Estado="))) snprintf(es, sizeof es, "%s", v);
        else if ((v = CT_K("Name="))) snprintf(nome, sizeof nome, "%s", v);
        else if ((v = CT_K("Exec="))) { snprintf(ex, sizeof ex, "%s", v); char *pc = strchr(ex, '%'); if (pc) *pc = 0; }
        else if (kc[0] && !strncmp(l, kc, strlen(kc))) snprintf(cnome_tr, sizeof cnome_tr, "%s", l + strlen(kc));
        else if (kn[0] && !strncmp(l, kn, strlen(kn))) snprintf(nome_tr, sizeof nome_tr, "%s", l + strlen(kn));
#undef CT_K
    }
    fclose(f);
    if ((exige_marca && !marca) || !ex[0]) return 0;
    snprintf(b->nome, sizeof b->nome, "%s", cnome_tr[0] ? cnome_tr : cnome[0] ? cnome : nome_tr[0] ? nome_tr : nome);
    snprintf(b->exec, sizeof b->exec, "%s", cex[0] ? cex : ex); snprintf(b->exec_app, sizeof b->exec_app, "%s", ex);
    snprintf(b->estado, sizeof b->estado, "%s", es);
    return 1;
}
static void ct_icone_(CtBotao *b, const char *sub) {
    char pastas[400]; snprintf(pastas, sizeof pastas, "%s", ct_pastas_("CORTINA_ICONES", "/usr/share/estacao/cortina:/mnt/sd/loja/raiz/usr/share/estacao/cortina"));
    b->icone[0] = 0;
    for (char *s = NULL, *p = strtok_r(pastas, ":", &s); p; p = strtok_r(NULL, ":", &s)) {
        char a[300]; snprintf(a, sizeof a, "%s/%s%s.png", p, sub, b->id);
        if (access(a, R_OK) == 0) { snprintf(b->icone, sizeof b->icone, "%s", a); return; }
    }
}
static int ct_programa_(const char *id, CtBotao *b) {
    char pastas[400]; snprintf(pastas, sizeof pastas, "%s", ct_pastas_("CORTINA_APPS", "/usr/share/applications:/mnt/sd/loja/raiz/usr/share/applications"));
    for (char *s = NULL, *p = strtok_r(pastas, ":", &s); p; p = strtok_r(NULL, ":", &s))
        for (int l = 0; l < 2; l++) {
            char a[300]; snprintf(a, sizeof a, "%s/%s%s.desktop", p, l ? "loja-" : "", id);
            if (ct_le_desktop_(a, b, 0)) return 1;
        }
    return 0;
}
/* todos os programas com X-Cortina=1 instalados (Configurações → "+ Adicionar"): chama cb(id, nome) uma vez por id */
static __attribute__((unused)) int ct_programas(void (*cb)(const char *id, const char *nome, void *u), void *u) {
    char pastas[400], vistos[64][48]; int nv = 0;
    snprintf(pastas, sizeof pastas, "%s", ct_pastas_("CORTINA_APPS", "/usr/share/applications:/mnt/sd/loja/raiz/usr/share/applications"));
    for (char *s = NULL, *p = strtok_r(pastas, ":", &s); p; p = strtok_r(NULL, ":", &s)) {
        DIR *d = opendir(p); struct dirent *e;
        while (d && (e = readdir(d)) && nv < 64) {
            size_t k = strlen(e->d_name); if (k < 9 || strcmp(e->d_name + k - 8, ".desktop")) continue;
            char id[48]; const char *n0 = !strncmp(e->d_name, "loja-", 5) ? e->d_name + 5 : e->d_name;
            snprintf(id, sizeof id, "%.*s", (int)(strlen(n0) - 8), n0);
            int rep = 0; for (int i = 0; i < nv; i++) if (!strcmp(vistos[i], id)) rep = 1;
            if (rep) continue;
            char a[600]; snprintf(a, sizeof a, "%s/%s", p, e->d_name); CtBotao b; memset(&b, 0, sizeof b);
            if (!ct_le_desktop_(a, &b, 1)) continue;
            snprintf(vistos[nv++], 48, "%s", id); if (cb) cb(id, b.nome, u);
        }
        if (d) closedir(d);
    }
    return nv;
}
static __attribute__((unused)) int ct_sis_idx(const char *id) { for (int i = 0; i < CT_NSIS; i++) if (!strcmp(CT_SIS[i].id, id)) return i; return -1; }
static pid_t ct_tecl_pid; static time_t ct_tecl_ult; static int ct_tecl_ultimo;   /* (ct_teclado_aberto_) */
static __attribute__((unused)) void ct_carrega(const char *casca) {
    ct_tecl_ult = 0;   /* abrir a cortina: estado novo do teclado */
    char v[700]; snprintf(ct.casca, sizeof ct.casca, "%s", casca);
    snprintf(v, sizeof v, "%s", conf_le_itf("cortina", ct_padrao(casca)));
    ct.n = ct.nprog = 0; ct.ligada = ct_ligada();
    CtBotao sis[CT_MAX], prog[CT_MAX]; int ns = 0, np = 0;
    for (char *s = NULL, *t = strtok_r(v, ",", &s); t && ns + np < CT_MAX; t = strtok_r(NULL, ",", &s)) {
        while (*t == ' ') t++;
        CtBotao b; memset(&b, 0, sizeof b); b.on = -1;
        int rep = 0;
        if (!strncmp(t, "app:", 4)) {
            snprintf(b.id, sizeof b.id, "%s", t + 4); b.sis = -1; b.prog = 1;
            for (int i = 0; i < np; i++) if (!strcmp(prog[i].id, b.id)) rep = 1;
            if (rep || !b.id[0] || !ct_programa_(b.id, &b)) continue;   /* não instalado: some (volta quando instalar) */
            ct_icone_(&b, ""); prog[np++] = b;
        } else {
            int k = ct_sis_idx(t); if (k < 0) continue;
            if (!strcmp(t, "personalizar") && strcmp(casca, "sobmedida")) continue;   /* só a Sob Medida tem o editor */
            for (int i = 0; i < ns; i++) if (sis[i].sis == k) rep = 1;
            if (rep) continue;
            snprintf(b.id, sizeof b.id, "%s", t); b.sis = k; b.largo = CT_SIS[k].largo;
            snprintf(b.nome, sizeof b.nome, "%s", CT_SIS[k].curto);
            ct_icone_(&b, "sistema/"); sis[ns++] = b;
        }
    }
    /* largos primeiro (como no desenho do §11), depois os redondos, depois os programas */
    for (int i = 0; i < ns; i++) if (sis[i].largo) ct.b[ct.n++] = sis[i];
    for (int i = 0; i < ns; i++) if (!sis[i].largo) ct.b[ct.n++] = sis[i];
    for (int i = 0; i < np; i++) ct.b[ct.n++] = prog[i];
    ct.nprog = np;
    snprintf(v, sizeof v, "%s", conf_le_itf("cortina_controles", "brilho,volume"));
    ct.brilho_on = ct.volume_on = 0; ct.nsl = 0;
    for (char *s = NULL, *t = strtok_r(v, ",", &s); t; t = strtok_r(NULL, ",", &s)) {
        if (!strcmp(t, "brilho") && !ct.brilho_on) { ct.brilho_on = 1; ct.sl_ord[ct.nsl++] = 0; }
        else if (!strcmp(t, "volume") && !ct.volume_on) { ct.volume_on = 1; ct.sl_ord[ct.nsl++] = 1; }
    }
}
/* teclado aberto? O pid achado fica guardado (1 leitura do /proc/<pid>/comm); sem ele, a varredura do /proc (cara no A13:
   ~200 arquivos) roda no máximo a cada 15 s com a cortina aberta. ct_toque do "teclado" zera a espera (força). */
static int ct_comm_teclado_(const char *pid) {
    char p[64], c[32]; snprintf(p, sizeof p, "/proc/%s/comm", pid); FILE *f = fopen(p, "r"); int r = 0;
    if (f) { if (fgets(c, sizeof c, f) && (!strncmp(c, "svkbd", 5) || !strncmp(c, "brisa-teclado", 13))) r = 1; fclose(f); }
    return r;
}
static int ct_teclado_aberto_(void) {
    if (ct_tecl_pid > 0) { char b[16]; snprintf(b, sizeof b, "%d", (int)ct_tecl_pid); if (ct_comm_teclado_(b)) return ct_tecl_ultimo = 1; ct_tecl_pid = 0; ct_tecl_ult = 0; }
    time_t ag = time(NULL); if (ct_tecl_ult && ag - ct_tecl_ult < 15) return ct_tecl_ultimo = 0;
    ct_tecl_ult = ag;
    DIR *dp = opendir("/proc"); struct dirent *e; int achou = 0;
    while (dp && !achou && (e = readdir(dp))) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        if (ct_comm_teclado_(e->d_name)) { achou = 1; ct_tecl_pid = (pid_t)atoi(e->d_name); }
    }
    if (dp) closedir(dp);
    return ct_tecl_ultimo = achou;
}
static int ct_avisos_(void) {   /* avisos.txt (seq<TAB>…) com seq > avisos.lido */
    const char *dir = getenv("AVISOS_DIR"); if (!dir || !*dir) dir = "/root/.estacao";
    char a[300], l[300]; snprintf(a, sizeof a, "%s/avisos.lido", dir); long lido = ct_le_int_(a, 0), n = 0;
    snprintf(a, sizeof a, "%s/avisos.txt", dir); FILE *f = fopen(a, "r");
    while (f && fgets(l, sizeof l, f)) if (atol(l) > lido) n++;
    if (f) fclose(f);
    return (int)n;
}
static const char *ct_vol_arq_(void) { const char *e = getenv("VOLUME_ARQ"); return e && *e ? e : "/root/.estacao/volume"; }
static __attribute__((unused)) void ct_estado(void) {
    ct.wifi_on = conf_le_int("wifi_ligado", 1); ct.ssid[0] = 0;
    if (ct.wifi_on) est_wifi("ssid", ct.ssid, sizeof ct.ssid);
    ct.teclado = ct_teclado_aberto_(); ct.avisos = ct_avisos_();
    if (ct.bmax < 0 || !ct.bmax) ct.bmax = ct_le_int_("/sys/class/backlight/backlight/max_brightness", 10);
    { int b = ct_le_int_("/sys/class/backlight/backlight/brightness", -1); ct.brilho = b < 0 ? 60 : ct.bmax ? 100 * b / ct.bmax : 0; }
    if (ct.arraste != 1) { int v = ct_le_int_(ct_vol_arq_(), -1); if (v >= 0) ct.volume = v; else if (!ct.vol_lido) ct.volume = 25; ct.vol_lido = 1; }
    { int cap = ct_le_int_("/sys/class/power_supply/axp20x-battery/capacity", -1); ct.bateria = cap < 0 ? -1 : est_bateria_real(cap);
      FILE *f = fopen("/sys/class/power_supply/axp20x-battery/status", "r"); char s[16] = ""; if (f) { if (!fgets(s, sizeof s, f)) s[0] = 0; fclose(f); }
      ct.carregando = !strncmp(s, "Charging", 8); if (!strncmp(s, "Full", 4)) ct.bateria = 100; }
    const char *tema = conf_le_itf("tema", "claro");
    for (int i = 0; i < ct.n; i++) {
        CtBotao *b = &ct.b[i]; b->sub[0] = 0;
        if (b->sis < 0) { b->on = b->estado[0] ? access(b->estado, F_OK) == 0 : -1; continue; }
        const char *id = CT_SIS[b->sis].id; b->on = -1;
#define ID(x) (!strcmp(id, x))
        if (ID("wifi")) { b->on = ct.wifi_on; snprintf(b->sub, sizeof b->sub, "%s", !ct.wifi_on ? CT_TR("desligado") : ct.ssid[0] ? ct.ssid : CT_TR("sem rede")); }
        else if (ID("vpn")) { if (!ct_tem_cmd_("vpn-fortinet") && !ct_tem_cmd_("vpn")) { b->on = -2; snprintf(b->sub, sizeof b->sub, "%s", CT_TR("não instalada")); }
                              else { b->on = access("/sys/class/net/ppp0", F_OK) == 0; snprintf(b->sub, sizeof b->sub, "%s", b->on ? CT_TR("ligada") : CT_TR("desligada")); } }
        else if (ID("acordado")) b->on = access("/tmp/nao-hibernar", F_OK) == 0;
        else if (ID("economia")) b->on = conf_le_int("economia", 0) != 0;
        else if (ID("escuro")) b->on = !strcmp(tema, "escuro");
        else if (ID("teclado")) b->on = ct.teclado;
        else if (ID("gira")) b->on = ct.W > 0 && ct.W < 600;
        else if (ID("avisos")) b->on = ct.avisos > 0;
        else if (ID("armaz")) b->on = ct_tem_cmd_("armazenamento") ? -1 : -2;
        else if (ID("luz")) b->on = conf_le_int("luz_modo", 0) != 0;
        else if (ID("bloquear")) { char p[200]; const char *d = getenv("BLOQUEIO_DIR"); snprintf(p, sizeof p, "%s/pin", d && *d ? d : "/root/.estacao"); b->on = access(p, F_OK) == 0 ? -1 : -2; }
        else if (ID("mudo")) b->on = ct.volume == 0;
        else if (ID("usb")) { FILE *f = fopen("/tmp/usb-modo", "r"); char m[24] = ""; if (f) { if (!fgets(m, sizeof m, f)) m[0] = 0; fclose(f); }
                              b->on = !strncmp(m, "arquivos", 8); if (!f) b->on = -2; }
#undef ID
    }
}
/* layout: cabeçalho, grade de botões (largos ocupam 2 colunas), deslizantes, PROGRAMAS, alça */
static __attribute__((unused)) int ct_layout(int W, int hmax) {
    ct.W = W; ct.cols = W < 600 ? 4 : 6; ct.cw = (W - 24) / ct.cols; ct.cab_h = 48;
    int nsis = ct.n - ct.nprog, filas = 0, col = 0, pfilas = 0;
    for (int pass = 0; pass < 2; pass++) {
        ct.rowh = pass ? 70 : 84; int y0 = ct.cab_h + 4; col = 0; filas = 0;
        for (int i = 0; i < nsis; i++) {
            CtBotao *b = &ct.b[i]; int span = b->largo ? 2 : 1;
            if (col + span > ct.cols) { col = 0; filas++; }
            b->x = 12 + col * ct.cw; b->y = y0 + filas * ct.rowh; b->w = span * ct.cw; b->h = ct.rowh;
            if (b->largo) { b->cx = b->cy = b->r = 0; }
            else { b->r = ct.rowh >= 84 ? 28 : 24; b->cx = b->x + b->w / 2; b->cy = b->y + 6 + b->r; }
            col += span;
        }
        if (nsis) filas++;
        int y = y0 + filas * ct.rowh + 4;
        ct.sl_x0 = 12; ct.sl_x1 = W - 76;
        for (int k = 0; k < ct.nsl; k++) { ct.sl_y[ct.sl_ord[k]] = y; y += 54; }
        ct.prog_y = -1;
        if (ct.nprog) {
            ct.prog_y = y; y += 22; col = 0; pfilas = 0;
            for (int i = nsis; i < ct.n; i++) {
                CtBotao *b = &ct.b[i]; if (col >= ct.cols) { col = 0; pfilas++; }
                b->x = 12 + col * ct.cw; b->y = y + pfilas * ct.rowh; b->w = ct.cw; b->h = ct.rowh;
                b->r = ct.rowh >= 84 ? 28 : 24; b->cx = b->x + b->w / 2; b->cy = b->y + 6 + b->r; col++;
            }
            y += (pfilas + 1) * ct.rowh;
        }
        ct.H = y + 20;
        if (ct.H <= hmax || pass) break;
    }
    ct.cab_y = 0; ct.at_x = W - 12 - 44; ct.ed_x = ct.at_x - 52;
    if (ct.H > hmax && hmax > 0) ct.H = hmax;
    return ct.H;
}
static __attribute__((unused)) int ct_em(int x, int y) {
    if (y >= 0 && y < ct.cab_h) {
        if (x >= ct.at_x - 4 && x < ct.at_x + 48) return CT_Z_AJUSTES;
        if (x >= ct.ed_x - 4 && x < ct.ed_x + 48) return CT_Z_EDITAR;
        return CT_Z_NADA;
    }
    for (int i = 0; i < ct.n; i++) { CtBotao *b = &ct.b[i]; if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) return i; }
    for (int k = 0; k < 2; k++) if ((k ? ct.volume_on : ct.brilho_on) && y >= ct.sl_y[k] - 4 && y < ct.sl_y[k] + 50 && x >= ct.sl_x0 - 10 && x <= ct.sl_x1 + 30) return k ? CT_Z_SL1 : CT_Z_SL0;
    return CT_Z_NADA;
}
static const char *ct_log_(void) { const char *e = getenv("CORTINA_ACAO_LOG"); return e && *e ? e : NULL; }
static int ct_faz_(const char *quem, const char *id, const char *cmd) {   /* 1 = executou de verdade */
    const char *lg = ct_log_();
    if (lg) { FILE *f = fopen(lg, "a"); if (f) { fprintf(f, "%s %s %s\n", quem, id, cmd); fclose(f); } return 0; }
    est_executa(cmd); return 1;
}
static __attribute__((unused)) int ct_toque(int z, int longo) {
    const char *q = longo ? "longo" : "toque";
    if (z == CT_Z_EDITAR) { ct_faz_(q, "editar", "configuracoes inicio#editar_cortina"); return CT_R_FECHA; }   /* 25/12: a página de editar a cortina (docs/36 §23) */
    if (z == CT_Z_AJUSTES) { ct_faz_(q, "ajustes", "configuracoes"); return CT_R_FECHA; }
    if (z < 0 || z >= ct.n) return CT_R_NADA;
    CtBotao *b = &ct.b[z]; char c[300];
    if (b->sis < 0) { ct_faz_(q, b->id, longo ? b->exec_app : b->exec); return CT_R_FECHA; }
    const char *id = CT_SIS[b->sis].id; int log = ct_log_() != NULL;
#define ID(x) (!strcmp(id, x))
    if (b->on == -2 && !ID("vpn")) { ct_faz_(q, id, "(indisponível)"); return CT_R_NADA; }
    if (longo) {   /* segurar = ajustes */
        const char *a = ID("wifi") ? "configuracoes wifi" : ID("vpn") ? "configuracoes wifi#vpn" : ID("economia") || ID("acordado") ? "configuracoes energia#economia"
                      : ID("luz") ? "configuracoes tela#luz" : ID("escuro") ? "configuracoes aparencia" : ID("teclado") ? "configuracoes toque#teclado"
                      : ID("gira") ? "configuracoes tela" : ID("mudo") ? "configuracoes som" : ID("usb") ? "configuracoes sistema#usb"
                      : ID("bloquear") ? "configuracoes seguranca#pin" : ID("avisos") ? "avisos" : NULL;
        if (a) { ct_faz_(q, id, a); return CT_R_FECHA; }
    }
    if (ID("wifi")) { ct_faz_(q, id, "wifi alterna"); b->on = ct.wifi_on = !ct.wifi_on; if (!ct.wifi_on) ct.ssid[0] = 0;
        snprintf(b->sub, sizeof b->sub, "%s", ct.wifi_on ? CT_TR("ligando…") : CT_TR("desligado")); return CT_R_REDESENHA; }
    if (ID("vpn")) { if (ct_tem_cmd_("vpn-fortinet") || log) ct_faz_(q, id, "vpn-fortinet"); else if (ct_tem_cmd_("vpn")) ct_faz_(q, id, "painel /usr/share/estacao/paineis/vpn.painel"); return CT_R_FECHA; }
    if (ID("acordado")) {
        if (b->on == 1) ct_faz_(q, id, "rm -f /tmp/nao-hibernar; killall standby-tela; S=$(sed -n 's/^standby=//p' /mnt/sd/estacao.conf 2>/dev/null); [ \"${S:-30}\" = 0 ] && S=999999; standby-tela ${S:-30} > /tmp/standby.log 2>&1");
        else ct_faz_(q, id, "touch /tmp/nao-hibernar; killall standby-tela; standby-tela 999999 > /tmp/standby.log 2>&1");
        b->on = !(b->on == 1); return CT_R_REDESENHA;
    }
    if (ID("economia")) { if (!log) conf_grava("economia", b->on == 1 ? "0" : "1"); ct_faz_(q, id, "energia acesa"); b->on = !(b->on == 1); return CT_R_REDESENHA; }
    if (ID("escuro")) {
        const char *itf = est_interface(); char k[48]; if (conf_tem_itf("tema", itf)) snprintf(k, sizeof k, "tema@%s", itf); else snprintf(k, sizeof k, "tema");
        if (!log) conf_grava(k, b->on == 1 ? "claro" : "escuro");
        ct_faz_(q, id, "aplicar-tema"); b->on = !(b->on == 1); return CT_R_REDESENHA | CT_R_CASCA;
    }
    if (ID("teclado")) { ct_faz_(q, id, "teclado"); ct_tecl_ult = 0; ct_tecl_pid = 0; return CT_R_REDESENHA | CT_R_CASCA; }
    if (ID("gira")) { ct_faz_(q, id, "[ \"$(gira-tela atual)\" = normal ] && gira-tela direita || gira-tela normal"); return CT_R_FECHA; }
    if (ID("captura")) { ct_faz_(q, id, "captura 2"); return CT_R_FECHA; }
    if (ID("apps")) { ct_faz_(q, id, "alternador"); return CT_R_FECHA; }
    if (ID("armaz")) { ct_faz_(q, id, "armazenamento"); return CT_R_FECHA; }
    if (ID("ajustes")) { ct_faz_(q, id, "configuracoes"); return CT_R_FECHA; }
    if (ID("avisos")) { ct_faz_(q, id, "avisos"); return CT_R_FECHA; }
    if (ID("personalizar")) { ct_faz_(q, id, "(editor da Sob Medida)"); return CT_R_FECHA | CT_R_CASCA; }
    if (ID("luz")) {
        int m = conf_le_int("luz_modo", 0);
        if (!log) { if (m) { char s[8]; snprintf(s, sizeof s, "%d", m); const char *k[2] = {"luz_modo", "luz_modo_ant"}, *v[2] = {"0", s}; conf_grava_n(2, k, v); }
                    else { int a = conf_le_int("luz_modo_ant", 1); char s[8]; snprintf(s, sizeof s, "%d", a ? a : 1); conf_grava("luz_modo", s); } }
        ct_faz_(q, id, "luz-noturna aplica"); b->on = !m; return CT_R_REDESENHA;
    }
    if (ID("bloquear")) { ct_faz_(q, id, "bloqueio-tela --trava"); return CT_R_FECHA; }
    if (ID("mudo")) {
        if (ct.volume > 0) { ct.vol_salvo = ct.volume; snprintf(c, sizeof c, "echo %d > /tmp/cortina-mudo; VOLUME_SEM_AVISO=1 volume 0 >/dev/null 2>&1", ct.volume); ct_faz_(q, id, c); ct.volume = 0; }
        else { int v = ct_le_int_("/tmp/cortina-mudo", ct.vol_salvo > 0 ? ct.vol_salvo : 25); if (v <= 0) v = 25;
               snprintf(c, sizeof c, "VOLUME_SEM_AVISO=1 volume %d >/dev/null 2>&1; rm -f /tmp/cortina-mudo", v); ct_faz_(q, id, c); ct.volume = v; }
        b->on = ct.volume == 0; return CT_R_REDESENHA;
    }
    if (ID("usb")) { ct_faz_(q, id, b->on == 1 ? "usb-modo rede" : "usb-modo arquivos"); b->on = !(b->on == 1); return CT_R_REDESENHA; }
    if (ID("desligar")) { ct_faz_(q, id, "menu-energia"); return CT_R_FECHA; }
#undef ID
    return CT_R_NADA;
}
/* deslizante k (0 brilho, 1 volume) no x; final = soltou o dedo (só então grava no cartão) */
static __attribute__((unused)) void ct_slider(int k, int x, int final) {
    double v = (double)(x - ct.sl_x0) / (ct.sl_x1 - ct.sl_x0); if (v < 0) v = 0; if (v > 1) v = 1;
    int sem = getenv("CORTINA_SEM_SYSFS") != NULL || ct_log_() != NULL;
    if (k == 0) {
        if (ct.bmax <= 0) ct.bmax = ct_le_int_("/sys/class/backlight/backlight/max_brightness", 10);
        int alvo = (int)(v * ct.bmax + 0.5); if (alvo < 1) alvo = 1;
        ct.brilho = ct.bmax ? 100 * alvo / ct.bmax : 0;
        if (!sem) { FILE *f = fopen("/sys/class/backlight/backlight/brightness", "w"); if (f) { fprintf(f, "%d", alvo); fclose(f); }
                    if (final) { f = fopen("/mnt/sd/brilho", "w"); if (f) { fprintf(f, "%d", alvo); fclose(f); } } }
        else if (final) { char c[48]; snprintf(c, sizeof c, "brilho %d", ct.brilho); ct_faz_("toque", "brilho", c); }
    } else {
        int nv = (int)(v * 100 + 0.5); if (nv == ct.volume && !final) return;
        ct.volume = nv; char c[96];
        static long ult; struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); long ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
        if (!sem && (final || ms - ult >= 160)) { ult = ms; snprintf(c, sizeof c, "amixer set 'Power Amplifier' %d%% >/dev/null 2>&1", nv); est_executa(c); }
        if (final) { snprintf(c, sizeof c, "VOLUME_SEM_AVISO=1 volume %d >/dev/null 2>&1", nv); ct_faz_("toque", "volume", c); }
    }
}
static __attribute__((unused)) void ct_publica(FILE *f, int oy) {
    fprintf(f, "cortina_n=%d\ncortina_prog=%d\ncortina_h=%d\ncortina_ligada=%d\ncortina_lista=", ct.n, ct.nprog, ct.H, ct.ligada);
    for (int i = 0; i < ct.n; i++) fprintf(f, "%s%s%s", i ? "," : "", ct.b[i].prog ? "app:" : "", ct.b[i].id);
    fprintf(f, "\ncortina_brilho=%d\ncortina_volume=%d\n", ct.brilho_on ? ct.brilho : -1, ct.volume_on ? ct.volume : -1);
    for (int i = 0; i < ct.n; i++) { CtBotao *b = &ct.b[i]; fprintf(f, "ct %s %d %d %d %d %d\n", b->id, b->x + b->w / 2, oy + b->y + b->h / 2, b->w, b->h, b->on); }
    for (int k = 0; k < 2; k++) if (k ? ct.volume_on : ct.brilho_on) fprintf(f, "ct sl%d %d %d %d %d 0\n", k, (ct.sl_x0 + ct.sl_x1) / 2, oy + ct.sl_y[k] + 22, ct.sl_x1 - ct.sl_x0, 44);
    fprintf(f, "ct editar %d %d 48 %d 0\nct ajustes %d %d 48 %d 0\n", ct.ed_x + 20, oy + ct.cab_h / 2, ct.cab_h, ct.at_x + 20, oy + ct.cab_h / 2, ct.cab_h);
}

#ifdef CAIRO_H
/* ---- desenho em cairo (Completa, Clássica, sobmedida-prep): glifos de traço na grade de 24, cor = a fonte atual ---- */
static __attribute__((unused)) void ct_glifo(cairo_t *c, const char *g, double x, double y, double s) {
    cairo_save(c); cairo_new_path(c); cairo_translate(c, x, y); cairo_scale(c, s / 24.0, s / 24.0);
    cairo_set_line_width(c, 2.2); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);
#define G(x) (!strcmp(g, x))
    if (G("wifi")) { for (int i = 1; i <= 3; i++) { cairo_new_sub_path(c); cairo_arc(c, 0, 8, 5.5 * i, -M_PI * 0.78, -M_PI * 0.22); cairo_stroke(c); } cairo_arc(c, 0, 8, 1.8, 0, 2 * M_PI); cairo_fill(c); }
    else if (G("vpn") || G("bloquear")) { cairo_rectangle(c, -7, -1, 14, 11); if (G("bloquear")) cairo_fill(c); else cairo_stroke(c); cairo_new_sub_path(c); cairo_arc(c, 0, -3, 5, M_PI, 0); cairo_line_to(c, 5, -1); cairo_move_to(c, -5, -1); cairo_line_to(c, -5, -3); cairo_stroke(c); if (G("vpn")) { cairo_arc(c, 0, 4.5, 1.6, 0, 2 * M_PI); cairo_fill(c); } }
    else if (G("cafe")) {
        cairo_move_to(c, -8, -3); cairo_line_to(c, -6, 9); cairo_line_to(c, 5, 9); cairo_line_to(c, 7, -3); cairo_close_path(c); cairo_stroke(c);
        cairo_new_sub_path(c); cairo_arc(c, 8, 2, 3.5, -M_PI / 2, M_PI / 2); cairo_stroke(c);
        for (int i = -1; i <= 1; i++) { cairo_move_to(c, i * 4 - 1, -11); cairo_curve_to(c, i * 4 + 2, -9, i * 4 - 3, -7, i * 4, -5); cairo_stroke(c); } }
    else if (G("folha")) { cairo_move_to(c, -8, 9); cairo_curve_to(c, -10, -6, 2, -10, 10, -10); cairo_curve_to(c, 10, 2, 2, 10, -8, 9); cairo_stroke(c); cairo_move_to(c, -8, 9); cairo_line_to(c, 3, -2); cairo_stroke(c); }
    else if (G("lua") || G("luz")) {   /* lua por recorte: cobre com outro círculo deslocado (operador CLEAR só no grupo) */
        cairo_push_group(c); cairo_arc(c, 0, 0, 9, 0, 2 * M_PI); cairo_fill(c); cairo_set_operator(c, CAIRO_OPERATOR_CLEAR); cairo_arc(c, 5, -4, 8, 0, 2 * M_PI); cairo_fill(c);
        cairo_pop_group_to_source(c); cairo_paint(c);
        if (G("luz")) { cairo_set_line_width(c, 1.8); for (int i = 0; i < 3; i++) { double a = -M_PI / 2 + i * 0.5; cairo_move_to(c, 6 + 9 * cos(a), -6 + 9 * sin(a)); cairo_line_to(c, 6 + 11.5 * cos(a), -6 + 11.5 * sin(a)); } cairo_stroke(c); } }
    else if (G("teclado")) { est_ret(c, -11, -7, 22, 14, 2.5); cairo_stroke(c); for (int i = 0; i < 4; i++) { cairo_rectangle(c, -7.5 + i * 4.5, -3.5, 2.5, 2.5); cairo_fill(c); } cairo_rectangle(c, -5, 2, 10, 2); cairo_fill(c); }
    else if (G("gira")) { est_ret(c, -5, -9, 10, 18, 2); cairo_stroke(c); cairo_new_sub_path(c); cairo_arc(c, 0, 0, 11, -M_PI * 0.15, M_PI * 0.55); cairo_stroke(c);
        cairo_move_to(c, -3.4, 10.5); cairo_line_to(c, -5.5, 7); cairo_move_to(c, -3.4, 10.5); cairo_line_to(c, 0.5, 12); cairo_stroke(c); }
    else if (G("captura")) { est_ret(c, -11, -6, 22, 15, 3); cairo_stroke(c); cairo_rectangle(c, -4, -10, 8, 4); cairo_fill(c); cairo_arc(c, 0, 1.5, 4.5, 0, 2 * M_PI); cairo_stroke(c); }
    else if (G("apps")) { for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { est_ret(c, -10 + j * 11, -10 + i * 11, 9, 9, 2); cairo_stroke(c); } }
    else if (G("armaz")) { for (int i = 0; i < 3; i++) { est_ret(c, -10, -10 + i * 7.5, 20, 5.5, 1.5); cairo_stroke(c); } }
    else if (G("ajustes")) { for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 7 * cos(a), 7 * sin(a)); cairo_line_to(c, 10.5 * cos(a), 10.5 * sin(a)); cairo_stroke(c); }
        cairo_arc(c, 0, 0, 6.5, 0, 2 * M_PI); cairo_stroke(c); cairo_arc(c, 0, 0, 2.5, 0, 2 * M_PI); cairo_stroke(c); }
    else if (G("sino")) { cairo_move_to(c, -8, 6); cairo_curve_to(c, -6, 3, -7, -8, 0, -8); cairo_curve_to(c, 7, -8, 6, 3, 8, 6); cairo_close_path(c); cairo_stroke(c);
        cairo_move_to(c, -3, 9); cairo_line_to(c, 3, 9); cairo_stroke(c); cairo_move_to(c, 0, -8); cairo_line_to(c, 0, -10); cairo_stroke(c); }
    else if (G("personalizar")) { for (int i = 0; i < 3; i++) { cairo_move_to(c, -11, -7 + i * 7); cairo_line_to(c, 11, -7 + i * 7); cairo_stroke(c); cairo_arc(c, -5 + i * 5, -7 + i * 7, 3, 0, 2 * M_PI); cairo_fill(c); } }
    else if (G("brilho")) { cairo_arc(c, 0, 0, 5, 0, 2 * M_PI); cairo_stroke(c); for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 8 * cos(a), 8 * sin(a)); cairo_line_to(c, 11 * cos(a), 11 * sin(a)); cairo_stroke(c); } }
    else if (G("volume") || G("mudo")) {
        cairo_move_to(c, -10, -4); cairo_line_to(c, -5, -4); cairo_line_to(c, 1, -9); cairo_line_to(c, 1, 9); cairo_line_to(c, -5, 4); cairo_line_to(c, -10, 4); cairo_close_path(c); cairo_fill(c);
        if (G("volume")) for (int i = 1; i <= 2; i++) { cairo_new_sub_path(c); cairo_arc(c, 1, 0, 4.5 * i, -M_PI / 3.5, M_PI / 3.5); cairo_stroke(c); }
        else { cairo_move_to(c, 5, -4); cairo_line_to(c, 11, 4); cairo_move_to(c, 11, -4); cairo_line_to(c, 5, 4); cairo_stroke(c); } }
    else if (G("usb")) { cairo_move_to(c, 0, 10); cairo_line_to(c, 0, -8); cairo_stroke(c); cairo_move_to(c, -3, -6); cairo_line_to(c, 0, -10); cairo_line_to(c, 3, -6); cairo_close_path(c); cairo_fill(c);
        cairo_move_to(c, 0, 4); cairo_line_to(c, -6, -1); cairo_line_to(c, -6, -4); cairo_move_to(c, 0, 1); cairo_line_to(c, 6, -3); cairo_line_to(c, 6, -6); cairo_stroke(c);
        cairo_arc(c, 0, 10, 2.4, 0, 2 * M_PI); cairo_fill(c); }
    else if (G("desligar")) { cairo_new_sub_path(c); cairo_arc(c, 0, 1, 9, -M_PI / 2 + 0.6, 3 * M_PI / 2 - 0.6); cairo_stroke(c); cairo_move_to(c, 0, -10); cairo_line_to(c, 0, 0); cairo_stroke(c); }
    else if (G("editar")) { cairo_move_to(c, -8, 8); cairo_line_to(c, -7, 3); cairo_line_to(c, 5, -9); cairo_line_to(c, 9, -5); cairo_line_to(c, -3, 7); cairo_close_path(c); cairo_stroke(c); cairo_move_to(c, 2, -6); cairo_line_to(c, 6, -2); cairo_stroke(c); }
    else { cairo_arc(c, 0, 0, 7, 0, 2 * M_PI); cairo_stroke(c); }
#undef G
    cairo_restore(c);
}
/* ícone do botão: PNG branco com alfa (programa ou sistema novo), pintado com a cor atual; sem PNG, o glifo */
static __attribute__((unused)) void ct_icone_desenha(cairo_t *c, const CtBotao *b, double x, double y, double s) {
    if (b->icone[0]) {
        cairo_surface_t *im = cairo_image_surface_create_from_png(b->icone);
        if (cairo_surface_status(im) == CAIRO_STATUS_SUCCESS) {
            int iw = cairo_image_surface_get_width(im); double e = s / (iw > 0 ? iw : 48);
            cairo_save(c); cairo_translate(c, x - s / 2, y - s / 2); cairo_scale(c, e, e); cairo_mask_surface(c, im, 0, 0); cairo_restore(c);
            cairo_surface_destroy(im); return;
        }
        cairo_surface_destroy(im);
    }
    ct_glifo(c, b->sis >= 0 ? CT_SIS[b->sis].glifo : "?", x, y, s);
}
/* a cortina inteira em (0,0)–(W, ct.H); ap = zona apertada (ct_em) para o realce; hora/data já formatadas pela casca */
static __attribute__((unused)) void ct_desenha_cairo(cairo_t *c, int W, int ap, const char *hora, const char *data) {
    int c98 = EST_98; const char *ctx = c98 ? T.texto : "#ffffff", *ctx2 = c98 ? T.texto2 : "#c9d6e4";
    if (c98) { est_cor(c, T.fundo1, 1); cairo_paint(c); est_relevo3d(c, 0, 0, W, ct.H, 0); }
    else { est_cor(c, T.barra, 1); cairo_paint(c); }
    /* cabeçalho: hora, data, bateria, ✎, ⚙ */
    est_cor(c, ctx, 1); est_fonte_de(c, 20, 1); cairo_move_to(c, 14, 32); cairo_show_text(c, hora); cairo_text_extents_t te; cairo_text_extents(c, hora, &te);
    est_cor(c, ctx2, 1); est_rotulo(c, data, 24 + te.x_advance, 31, ct.ed_x - 120 - te.x_advance, 13, 0, 0);
    if (ct.bateria >= 0) {
        char s[16]; snprintf(s, sizeof s, "%d%%", ct.bateria); double bx = ct.ed_x - 70;
        est_cor(c, ctx, 1); est_fonte_de(c, 13, 1); cairo_move_to(c, bx, 30); cairo_show_text(c, s); cairo_text_extents(c, s, &te);
        double ix = bx + te.x_advance + 6; cairo_set_line_width(c, 1.5); est_ret(c, ix, 19, 20, 12, 2.5); cairo_stroke(c); cairo_rectangle(c, ix + 20, 22.5, 2.5, 5); cairo_fill(c);
        est_cor(c, ct.carregando ? T.ok : ct.bateria < 20 ? T.perigo : ctx, 1); cairo_rectangle(c, ix + 2.5, 21.5, 15.0 * ct.bateria / 100, 7); cairo_fill(c);
    }
    for (int k = 0; k < 2; k++) {
        double x = k ? ct.at_x : ct.ed_x, cy = 24; int zz = k ? CT_Z_AJUSTES : CT_Z_EDITAR;
        cairo_set_source_rgba(c, 1, 1, 1, c98 ? 0 : ap == zz ? 0.30 : 0.14); cairo_arc(c, x + 22, cy, 20, 0, 2 * M_PI); cairo_fill(c);
        if (c98) est_botao98(c, x + 2, cy - 18, 40, 36, "", NULL, 10, 0, ap == zz);
        est_cor(c, ctx, 1); ct_glifo(c, k ? "ajustes" : "editar", x + 22, cy, 20);
    }
    /* botões */
    for (int i = 0; i < ct.n; i++) {
        CtBotao *b = &ct.b[i]; int on = b->on, apt = ap == i;
        const char *cor = on == 1 ? T.destaque : NULL;
        if (b->largo) {
            double x = b->x + 4, y = b->y + 6, w = b->w - 8, h = b->h - 14;
            if (c98) est_botao98(c, x, y, w, h, "", on == 1 ? T.destaque : NULL, 10, 0, apt || on == 1);
            else { if (cor) est_cor(c, cor, 1); else cairo_set_source_rgba(c, 1, 1, 1, apt ? 0.26 : 0.14); est_ret(c, x, y, w, h, 14); cairo_fill(c); }
            double a = on == -2 ? 0.45 : 1; est_cor(c, c98 && on != 1 ? T.texto : "#ffffff", a);
            ct_icone_desenha(c, b, x + 26, y + h / 2, 24);
            est_rotulo(c, CT_TR(b->nome), x + 48, y + h / 2 - 3, w - 80, 14, 1, 0);
            est_cor(c, c98 && on != 1 ? T.texto2 : "#ffffff", a * 0.85); est_rotulo(c, b->sub, x + 48, y + h / 2 + 15, w - 80, 12, 0, 0);
            est_cor(c, c98 && on != 1 ? T.texto : "#ffffff", 0.75); cairo_set_line_width(c, 2.2); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
            cairo_move_to(c, x + w - 20, y + h / 2 - 7); cairo_line_to(c, x + w - 13, y + h / 2); cairo_line_to(c, x + w - 20, y + h / 2 + 7); cairo_stroke(c);
        } else {
            if (c98) { est_botao98(c, b->cx - b->r, b->cy - b->r, 2 * b->r, 2 * b->r, "", on == 1 ? T.destaque : NULL, 10, 0, apt || on == 1); }
            else { if (cor) est_cor(c, cor, 1); else cairo_set_source_rgba(c, 1, 1, 1, apt ? 0.28 : on == -2 ? 0.07 : 0.14);
                   cairo_arc(c, b->cx, b->cy, b->r, 0, 2 * M_PI); cairo_fill(c); }
            double a = on == -2 ? 0.45 : 1;
            est_cor(c, c98 && on != 1 ? T.texto : "#ffffff", a); ct_icone_desenha(c, b, b->cx, b->cy, b->r >= 28 ? 26 : 22);
            if (b->sis >= 0 && !strcmp(CT_SIS[b->sis].id, "avisos") && ct.avisos > 0) {   /* selo com o número */
                char s[8]; snprintf(s, sizeof s, "%d", ct.avisos > 99 ? 99 : ct.avisos);
                est_cor(c, T.perigo, 1); cairo_arc(c, b->cx + b->r * 0.72, b->cy - b->r * 0.72, 10, 0, 2 * M_PI); cairo_fill(c);
                est_cor(c, "#ffffff", 1); est_rotulo(c, s, b->cx + b->r * 0.72, b->cy - b->r * 0.72 + 4.5, 18, 11, 1, 1);
            }
            est_cor(c, ctx, a); est_rotulo(c, CT_TR(b->nome), b->cx, b->y + b->h - 6, b->w - 6, 12, 0, 1);
        }
    }
    /* deslizantes em pílula de 44 px com o ícone dentro */
    for (int k = 0; k < 2; k++) {
        if (!(k ? ct.volume_on : ct.brilho_on)) continue;
        double y = ct.sl_y[k], x0 = ct.sl_x0, x1 = ct.sl_x1, v = ((k ? ct.volume : ct.brilho) < 0 ? 0 : (k ? ct.volume : ct.brilho)) / 100.0;
        if (c98) { est_campo(c, x0, y, x1 - x0, 44, 0, NULL); est_cor(c, T.destaque, 1); cairo_rectangle(c, x0 + 3, y + 3, (x1 - x0 - 6) * v, 38); cairo_fill(c); }
        else {
            cairo_set_source_rgba(c, 1, 1, 1, 0.16); est_ret(c, x0, y, x1 - x0, 44, 22); cairo_fill(c);
            double fw = 44 + (x1 - x0 - 44) * v; est_cor(c, T.destaque, 1); est_ret(c, x0, y, fw, 44, 22); cairo_fill(c);
            cairo_set_source_rgba(c, 1, 1, 1, 1); cairo_arc(c, x0 + fw - 22, y + 22, 15, 0, 2 * M_PI); cairo_fill(c);
        }
        est_cor(c, c98 ? T.texto : "#ffffff", 1); ct_glifo(c, k ? (ct.volume == 0 ? "mudo" : "volume") : "brilho", x0 + 22, y + 22, 22);
        char s[16]; snprintf(s, sizeof s, "%d%%", (int)(v * 100 + 0.5)); est_cor(c, ctx, 1); est_rotulo(c, s, W - 40, y + 28, 66, 15, 1, 1);
    }
    if (ct.prog_y >= 0) { est_cor(c, ctx2, 1); est_rotulo(c, CT_TR("PROGRAMAS"), 16, ct.prog_y + 16, W - 32, 11, 1, 0); }
    est_cor(c, ctx, 0.5); est_ret(c, W / 2.0 - 30, ct.H - 12, 60, 6, 3); cairo_fill(c);
}
#endif /* CAIRO_H */
#endif
