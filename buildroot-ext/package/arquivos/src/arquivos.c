/*
 * Brisa Arquivos 2.0 (08/12): gerenciador de arquivos touch (visual da Loja 3.0: lugares na coluna lateral,
 * cabeçalho com voltar/pasta/caminho, lista em cartões, avisos em pílula). Pré-visualização: ARQ_PNG=saida.png [ARQ_DIR].
 * arquivos 1.0: gerenciador de arquivos touch da Estação A13 (substitui o MC na tela inicial).
 * - Lugares: Início (/root), Dados (/mnt/sd, memória interna), Cartão (/mnt/cartao), Pendrive (/mnt/pendrive),
 *   NAS (/mnt/nas) e Sistema (/); Cartão, Pendrive e NAS só aparecem quando estão montados (29/11).
 * - Tocar: entra na pasta / abre o arquivo pelo script "abrir" (escolhe o app pela extensão).
 * - Segurar o dedo (clique direito do toque-longo) ou o botão ⋮ da linha: Copiar, Recortar,
 *   Renomear, Excluir. Rodapé: Nova pasta, Colar, mostrar ocultos.
 * - Renomear/Nova pasta: campo de texto + teclado virtual (svkbd pelo script "teclado").
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <limits.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include "estacao.h"

#define ESQ 200      /* coluna dos lugares */
#define CAB 62       /* cabeçalho: voltar, pasta, caminho, botões */
#define LINHA 62
#define MAXE 2048
typedef struct { char nome[256]; int pasta; long long tam; time_t mt; } Ent;
static Ent ent[MAXE]; static int ne;
static char dir_atual[PATH_MAX] = "/root";
static int ocultos, rolagem, rol_max;
static Display *d; static Window win; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char msg[200];
static char area[PATH_MAX]; static int area_recortar;   /* "área de transferência" */
enum { NADA, MENU, CONFIRMA, TEXTO, ABRIRCOM, NASCONF, LUGCONF } modo = NADA;
/* NAS (29/11): formulário nativo → "nas salvar" (grava /mnt/sd/nas.conf, 600) e monta em /mnt/nas/<pasta> */
/* 12/12: dois tipos. SMB (Windows/Samba, domínio opcional) e SFTP (SSH, com chave/certificado; sshfs do app Ponte).
 * Campos: 0 servidor, 1 usuário, 2 senha, 3 pastas, 4 domínio (SMB), 5 chave (SFTP); a 5ª linha mostra 4 ou 5. */
static int nas_sftp;
static const char *NAS_ROT_SMB[6] = {"Servidor ou caminho", "Usuário", "Senha", "Pastas ou caminhos", "Domínio", "Chave"};
static const char *NAS_ROT_SFTP[6] = {"Servidor[:porta]", "Usuário", "Senha ou frase", "Pastas ou caminhos", "Domínio", "Chave"};
static const char *NAS_DICA_SMB[6] = {"ex.: 192.168.0.10 ou \\\\servidor\\Dados\\Fotos", "usuário no NAS", "senha do usuário no NAS",
                                      "ex.: Dados  Musica  Dados/Fotos (separe com espaço)", "opcional: só em rede com domínio (AD)", ""};
static const char *NAS_DICA_SFTP[6] = {"ex.: 192.168.0.10 ou nas.local:2222", "usuário SSH", "vazio se a chave não tiver senha",
                                       "ex.: /srv/fotos  Documentos (vazio = pasta do usuário)", "", "ex.: /mnt/sd/chaves/id_ed25519"};
#define NAS_ROT (nas_sftp ? NAS_ROT_SFTP : NAS_ROT_SMB)
#define NAS_DICA (nas_sftp ? NAS_DICA_SFTP : NAS_DICA_SMB)
static char nas_v[6][128], nas_msg[200]; static int txt_nas = -1;
static void nas_carrega(void) {   /* lê /mnt/sd/nas.conf: CHAVE='valor' (com '\'' para aspas) */
    static const char *K[6] = {"SERVIDOR=", "USUARIO=", "SENHA=", "PASTAS=", "DOMINIO=", "CHAVE="};
    for (int i = 0; i < 6; i++) nas_v[i][0] = 0;
    snprintf(nas_v[3], 128, "Dados"); nas_sftp = 0;
    {   /* servidor sugerido: NAS_PADRAO do /etc/brisa-local.conf (09/12; antes fixo no código) */
        FILE *lc = fopen("/etc/brisa-local.conf", "r"); char ll[200];
        while (lc && fgets(ll, sizeof ll, lc)) if (!strncmp(ll, "NAS_PADRAO=", 11)) {
            char *v = ll + 11; v[strcspn(v, "\r\n")] = 0; size_t n = strlen(v);
            if (n >= 2 && v[0] == '"' && v[n - 1] == '"') { v[n - 1] = 0; v++; }
            snprintf(nas_v[0], 128, "%s", v);
        }
        if (lc) fclose(lc);
    }
    FILE *f = fopen("/mnt/sd/nas.conf", "r"); char l[300]; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\n")] = 0;
        if (!strncmp(l, "TIPO=", 5)) nas_sftp = strstr(l, "sftp") != NULL;
        for (int i = 0; i < 6; i++) if (!strncmp(l, K[i], strlen(K[i]))) {
            const char *v = l + strlen(K[i]); char o[128]; size_t k = 0;
            for (; *v && k < sizeof o - 1; v++) { if (!strncmp(v, "'\\''", 4)) { o[k++] = '\''; v += 3; } else if (*v != '\'') o[k++] = *v; }
            o[k] = 0; snprintf(nas_v[i], 128, "%s", o);
        }
    }
    fclose(f);
}
static int nas_montado(void) {
    FILE *f = fopen("/proc/mounts", "r"); char a[512], b[512], t[64]; int r = 0; if (!f) return 0;
    while (fscanf(f, "%511s %511s %63s %*[^\n]", a, b, t) == 3) if (!strncmp(b, "/mnt/nas/", 9) && (!strcmp(t, "cifs") || !strcmp(t, "fuse.sshfs"))) r = 1;
    fclose(f); return r;
}
static int sel = -1;                                      /* item do menu/confirmação */
static char txt[256]; static int txt_renomear;            /* campo de texto */
/* "Abrir com...": apps instalados (dos .desktop) + "sempre usar para .ext" (/mnt/sd/abrir-com.conf) */
#define MAXCOM 24
static char com_nome[MAXCOM][48], com_cmd[MAXCOM][1024]; static int ncom, com_sempre;
static void le_apps_com(void) {
    ncom = 0; DIR *dp = opendir("/usr/share/applications"); struct dirent *e; char p[512], l[2048];
    if (!dp) return;
    while ((e = readdir(dp)) && ncom < MAXCOM) {
        if (!strstr(e->d_name, ".desktop")) continue;
        snprintf(p, sizeof p, "/usr/share/applications/%s", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        char nome[48] = "", cmd[1024] = ""; int esconde = 0;   /* 03/12: 200 cortava o Exec */
        while (fgets(l, sizeof l, f)) {
            l[strcspn(l, "\r\n")] = 0;
            if (!strncmp(l, "Name=", 5)) snprintf(nome, sizeof nome, "%s", l + 5);
            else if (!strncmp(l, "Exec=", 5)) { snprintf(cmd, sizeof cmd, "%s", l + 5); char *pc = strchr(cmd, '%'); if (pc) *pc = 0; }
            else if (!strcmp(l, "NoDisplay=true")) esconde = 1;
        }
        fclose(f);
        /* só apps que abrem arquivos (não os do sistema) */
        if (esconde || !nome[0] || !cmd[0] || strstr(cmd, "configuracoes") || strstr(cmd, "alternador") || strstr(cmd, "menu-iniciar")
            || strstr(cmd, "calibra") || !strncmp(cmd, "loja", 4) || strstr(cmd, "arquivos")) continue;
        size_t n = strlen(cmd); while (n && cmd[n - 1] == ' ') cmd[--n] = 0;
        snprintf(com_nome[ncom], 48, "%s", nome); snprintf(com_cmd[ncom], sizeof com_cmd[ncom], "%s", cmd); ncom++;
    }
    closedir(dp);
}
static const char *extensao(const char *nome) { const char *p = strrchr(nome, '.'); return p && p != nome ? p + 1 : ""; }

static int cmp_ent(const void *a, const void *b) {
    const Ent *x = a, *y = b;
    if (x->pasta != y->pasta) return y->pasta - x->pasta;
    return strcasecmp(x->nome, y->nome);
}
static void le_dir(void) {
    ne = 0; DIR *dp = opendir(dir_atual); struct dirent *e;
    if (!dp) { snprintf(msg, sizeof msg, "Não consegui abrir %s", dir_atual); return; }
    while ((e = readdir(dp)) && ne < MAXE) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (!ocultos && e->d_name[0] == '.') continue;
        char p[PATH_MAX]; struct stat st; snprintf(p, sizeof p, "%s/%s", strcmp(dir_atual, "/") ? dir_atual : "", e->d_name);
        Ent *x = &ent[ne]; snprintf(x->nome, sizeof x->nome, "%s", e->d_name);
        if (stat(p, &st) == 0) { x->pasta = S_ISDIR(st.st_mode); x->tam = st.st_size; x->mt = st.st_mtime; }
        else { x->pasta = 0; x->tam = 0; x->mt = 0; }
        ne++;
    }
    closedir(dp);
    qsort(ent, ne, sizeof(Ent), cmp_ent);
    rolagem = 0;
}
static void caminho(int i, char *out, size_t n) { snprintf(out, n, "%s/%s", strcmp(dir_atual, "/") ? dir_atual : "", ent[i].nome); }
static void limites(void) {
    rol_max = ne * LINHA - (H - CAB) + 12; if (rol_max < 0) rol_max = 0;
    if (rolagem > rol_max) rolagem = rol_max;
    if (rolagem < 0) rolagem = 0;
}
static void tamanho(long long b, char *s, size_t n) {
    if (b >= 1048576) snprintf(s, n, "%.1f MB", b / 1048576.0); else if (b >= 1024) snprintf(s, n, "%.0f KB", b / 1024.0); else snprintf(s, n, "%lld B", b);
    for (char *p = s; *p; p++) if (*p == '.') *p = ',';
}
/* ícone desenhado: pasta ou folha colorida com a extensão (2.0) */
static void icone(double x, double y, const Ent *e) {
    if (e->pasta) {
        est_cor(cr, "#2f6fd6", 1); est_ret(cr, x + 2, y + 6, 18, 10, 3); cairo_fill(cr);
        est_cor(cr, "#4f8ef2", 1); est_ret(cr, x + 2, y + 11, 40, 29, 6); cairo_fill(cr);
        est_cor(cr, "#ffffff", 0.18); est_ret(cr, x + 2, y + 11, 40, 8, 6); cairo_fill(cr);
        return;
    }
    const char *dot = strrchr(e->nome, '.'); char ex[6] = ""; if (dot && strlen(dot) < 6) snprintf(ex, sizeof ex, "%s", dot + 1);
    const char *cor = "#7d8fa6", *gl = "documento";
    if (dot) { char l[8]; snprintf(l, sizeof l, "%s", dot + 1); for (char *p = l; *p; p++) *p = tolower((unsigned char)*p);
        if (strlen(l) && strstr(" jpg jpeg png gif bmp webp ", l)) { cor = "#2e9e5b"; gl = "imagem"; }
        else if (strlen(l) && strstr(" mp3 ogg flac wav m4a opus ", l)) { cor = "#8b5cf6"; gl = "som"; }
        else if (strlen(l) && strstr(" mp4 mkv avi webm mov ", l)) { cor = "#e67e22"; gl = "play"; }
        else if (!strcmp(l, "pdf")) cor = "#d94f4f";
        else if (strlen(l) && strstr(" zip gz xz tar 7z rar zst ", l)) cor = "#b08a3e";
        else if (strlen(l) && strstr(" nes sfc smc gb gbc gba md gen sms pce bin iso cue ", l)) { cor = "#2d6cdf"; gl = "controle"; } }
    est_cor(cr, cor, 1); est_ret(cr, x + 4, y + 2, 36, 40, 7); cairo_fill(cr);
    est_cor(cr, "#ffffff", 0.25); cairo_move_to(cr, x + 30, y + 2); cairo_line_to(cr, x + 40, y + 12); cairo_line_to(cr, x + 30, y + 12); cairo_close_path(cr); cairo_fill(cr);
    if (strcmp(gl, "documento")) est_glifo(cr, gl, x + 22, y + 19, 15, "#ffffff", 1);
    est_cor(cr, "#ffffff", 1); for (char *p = ex; *p; p++) *p = toupper((unsigned char)*p);
    est_texto(cr, ex, x + 22, strcmp(gl, "documento") ? y + 38 : y + 28, strcmp(gl, "documento") ? 8 : 9.5, 1, 1, 32);
}
#define NTL 7
static const char *TODOS_LUG[NTL][2] = {{"Início", "/root"}, {"Dados", "/mnt/sd"}, {"Cartão", "/mnt/cartao"},
                                      {"Pendrive", "/mnt/pendrive"}, {"NAS", "/mnt/nas"}, {"Remoto", "/mnt/remoto"}, {"Sistema", "/"}};
/* lugares que o usuário escondeu (botão "Lugares", 29/11): chave arquivos_ocultar=Dados,Cartão,... */
static int lug_oculto(int k) {
    char l[256]; snprintf(l, sizeof l, ",%s,", conf_le("arquivos_ocultar", ""));
    char n[40]; snprintf(n, sizeof n, ",%s,", TODOS_LUG[k][0]); return strstr(l, n) != NULL;
}
static void lug_alterna(int k) {
    char novo[256] = ""; for (int i = 1; i < NTL; i++) { int oc = lug_oculto(i); if (i == k) oc = !oc;
        if (oc) { if (novo[0]) strcat(novo, ","); strcat(novo, TODOS_LUG[i][0]); } }
    conf_grava("arquivos_ocultar", novo);
}
static const char *LUG_ICO[NTL] = {"casa", "documento", "chip", "pendrive", "globo", "nuvem", "engrenagem"};
static const char *LUG_COR[NTL] = {"#2d6cdf", "#2e9e5b", "#e07a2e", "#8b5cf6", "#0ea5a0", "#5b7894", "#7d8fa6"};
static int lug_idx(const char *nome) { for (int k = 0; k < NTL; k++) if (!strcmp(TODOS_LUG[k][0], nome)) return k; return 0; }
static const char *LUGARES[NTL][2]; static int nlug;
static void lugares(void) {   /* Cartão/Pendrive/NAS só quando há algo montado neles */
    FILE *f = fopen("/proc/mounts", "r"); static char a[PATH_MAX], b[PATH_MAX];
    int tem[NTL] = {1, 1, 0, 0, 1, 0, 1};   /* NAS sempre: sem conexão, abre o formulário */
    if (f) { while (fscanf(f, "%4095s %4095s %*[^\n]", a, b) == 2) {
        if (!strcmp(b, "/mnt/cartao")) tem[2] = 1;
        else if (!strncmp(b, "/mnt/pendrive/", 14)) tem[3] = 1;
        else if (!strcmp(b, "/mnt/nas") || !strncmp(b, "/mnt/nas/", 9)) tem[4] = 1;
        else if (!strncmp(b, "/mnt/remoto/", 12)) tem[5] = 1; } fclose(f); }
    nlug = 0;
    for (int k = 0; k < NTL; k++) if (tem[k] && (k == 0 || !lug_oculto(k))) { LUGARES[nlug][0] = TODOS_LUG[k][0]; LUGARES[nlug][1] = TODOS_LUG[k][1]; nlug++; }
}
static const char *ACOES[] = {"Abrir", "Abrir com…", "Copiar", "Recortar", "Renomear", "Excluir", "Cancelar"};
#define NACOES 7
static void desenha(void) {
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    est_fundo(cr, W, H);
    double X = ESQ + 14, CW_ = W - ESQ - 28;
    /* lista */
    double y0 = CAB;
    cairo_save(cr); cairo_rectangle(cr, ESQ, y0, W - ESQ, H - y0); cairo_clip(cr);
    for (int i = 0; i < ne; i++) {
        double y = y0 + 4 + i * LINHA - rolagem; if (y > H || y + LINHA < y0) continue;
        est_cartao(cr, X, y, CW_, LINHA - 8, 0);
        icone(X + 12, y + 5, &ent[i]);
        est_cor(cr, T.texto, 1); est_texto(cr, ent[i].nome, X + 66, y + 24, 14.5, ent[i].pasta, 0, CW_ - 140);
        char inf[64], t[32]; struct tm *tm = localtime(&ent[i].mt); char dt[24]; strftime(dt, sizeof dt, "%d/%m/%Y %H:%M", tm);
        if (ent[i].pasta) snprintf(inf, sizeof inf, "pasta · %s", dt); else { tamanho(ent[i].tam, t, sizeof t); snprintf(inf, sizeof inf, "%s · %s", t, dt); }
        est_cor(cr, T.texto2, 1); est_texto(cr, inf, X + 66, y + 43, 11.5, 0, 0, CW_ - 140);
        /* ⋮ ações */
        est_cor(cr, T.texto2, 0.12); cairo_arc(cr, X + CW_ - 30, y + (LINHA - 8) / 2.0, 18, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, T.texto2, 1); for (int k = 0; k < 3; k++) { cairo_arc(cr, X + CW_ - 30, y + (LINHA - 8) / 2.0 - 8 + k * 8, 2.4, 0, 2 * M_PI); cairo_fill(cr); }
        if (y >= y0 - 10) { zona(X + CW_ - 70, y, 70, LINHA - 8, 2000 + i); zona(X, y, CW_ - 72, LINHA - 8, 1000 + i); }
    }
    if (!ne) {
        double cx = X + CW_ / 2, cy = y0 + 90;
        est_cor(cr, T.texto2, 0.15); cairo_arc(cr, cx, cy, 34, 0, 2 * M_PI); cairo_fill(cr);
        est_glifo(cr, "pasta", cx, cy, 30, T.texto2, 0.9);
        est_cor(cr, T.texto2, 1); est_texto(cr, "Pasta vazia", cx, cy + 62, 14, 1, 1, 0);
    }
    cairo_restore(cr);
    if (rol_max > 0) { double area = H - y0 - 16, alt = area * ((H - y0) / (double)(H - y0 + rol_max)); if (alt < 30) alt = 30;
        est_cor(cr, T.texto2, 0.35); est_ret(cr, W - 7, y0 + 8 + (area - alt) * rolagem / (double)rol_max, 4, alt, 2); cairo_fill(cr); }
    /* cabeçalho: voltar + pasta + caminho + botões */
    cairo_save(cr); cairo_rectangle(cr, ESQ, 0, W - ESQ, CAB); cairo_clip(cr); est_fundo(cr, W, H); cairo_restore(cr);
    est_cor(cr, "#000000", T.escuro ? 0.18 : 0.05); cairo_rectangle(cr, ESQ, CAB - 1, W - ESQ, 1); cairo_fill(cr);
    int raiz = !strcmp(dir_atual, "/");
    est_cor(cr, raiz ? "#8a9bb0" : T.destaque, raiz ? 0.4 : 1); cairo_arc(cr, X + 21, 31, 21, 0, 2 * M_PI); cairo_fill(cr);
    est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, X + 24, 22); cairo_line_to(cr, X + 15, 31); cairo_line_to(cr, X + 24, 40); cairo_stroke(cr);
    zona(X - 6, 4, 54, 54, 10);
    { const char *b = strrchr(dir_atual, '/'); const char *nome = (b && b[1]) ? b + 1 : (raiz ? "Sistema" : dir_atual);
      for (int k = 0; k < NTL; k++) if (!strcmp(dir_atual, TODOS_LUG[k][1])) nome = TODOS_LUG[k][0];
      double bw = (area[0] ? 128 + 10 : 0) + 132;
      est_cor(cr, T.texto, 1); est_texto(cr, nome, X + 54, 28, 17, 1, 0, CW_ - 60 - bw);
      char sub[PATH_MAX + 40]; snprintf(sub, sizeof sub, "%s · %d %s", dir_atual, ne, ne == 1 ? "item" : "itens");
      est_cor(cr, T.texto2, 1); est_texto(cr, sub, X + 54, 47, 11.5, 0, 0, CW_ - 60 - bw);
      double bx = X + CW_ - 132;
      est_pilula(cr, bx, 13, 132, 38, "+ Nova pasta", T.ok, 0, 13); zona(bx - 4, 6, 140, 52, 20);
      if (area[0]) { bx -= 138; est_pilula(cr, bx, 13, 128, 38, area_recortar ? "Mover aqui" : "Colar aqui", T.destaque, 1, 13); zona(bx - 4, 6, 136, 52, 21); } }
    /* coluna dos lugares */
    est_cor(cr, T.lateral, 1); cairo_rectangle(cr, 0, 0, ESQ, H); cairo_fill(cr);
    est_cor(cr, "#000000", T.escuro ? 0.3 : 0.06); cairo_rectangle(cr, ESQ, 0, 3, H); cairo_fill(cr);
    lugares();
    for (int k = 0; k < nlug; k++) {
        double cy = 8 + k * 44; int at = !strcmp(dir_atual, LUGARES[k][1]) || (strcmp(LUGARES[k][1], "/") && !strncmp(dir_atual, LUGARES[k][1], strlen(LUGARES[k][1])) && dir_atual[strlen(LUGARES[k][1])] == '/');
        int li = lug_idx(LUGARES[k][0]);
        est_item_lateral(cr, 8, cy, ESQ - 16, 38, at, LUG_ICO[li], LUG_COR[li], LUGARES[k][0], -1, 0);
        zona(0, cy, ESQ, 42, 11 + k);
    }
    { double by = H - 96;
      est_item_lateral(cr, 8, by, ESQ - 16, 38, 0, ocultos ? "check" : "pontos", "#5b7894", ocultos ? "Ocultos: sim" : "Ocultos: não", -1, 0); zona(0, by, ESQ, 42, 22);
      est_item_lateral(cr, 8, by + 44, ESQ - 16, 38, 0, "engrenagem", "#5b7894", "Lugares…", -1, 0); zona(0, by + 44, ESQ, 42, 23); }
    /* aviso em pílula */
    if (msg[0]) {
        cairo_select_font_face(cr, "DejaVu Sans", 0, 0); cairo_set_font_size(cr, 12.5 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(cr, msg, &te); double aw = te.x_advance + 36; if (aw > CW_) aw = CW_;
        double ax = X + (CW_ - aw) / 2, ay = H - 52;
        est_cor(cr, "#0b1219", 0.88); est_ret(cr, ax, ay, aw, 38, 19); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_texto(cr, msg, ax + aw / 2, ay + 24, 12.5, 0, 1, aw - 24);
    }
    /* sobreposições: menu de ações / confirmação / texto */
    if (modo != NADA) {
        est_cor(cr, "#000000", 0.45); cairo_paint(cr); zonas_limpa();
        double pw = 360, px = (W - pw) / 2;
        if (modo == MENU) {   /* 2 colunas: cabe na área abaixo da barra */
            double mw = 440, mx = (W - mw) / 2, bw = (mw - 48) / 2, ph = 4 * 56 + 60, py = (H - ph) / 2;
            est_cartao(cr, mx, py, mw, ph, 0);
            est_cor(cr, T.texto, 1); est_texto(cr, ent[sel].nome, mx + mw / 2, py + 32, 15, 1, 1, mw - 30);
            for (int k = 0; k < NACOES; k++) {
                if (k == 1 && ent[sel].pasta) continue;   /* pasta não tem "Abrir com" */
                double bx = mx + 16 + (k % 2) * (bw + 16), by = py + 50 + (k / 2) * 56;
                if (k == NACOES - 1) { bx = mx + 16; bw = mw - 32; }   /* Cancelar ocupa a linha toda */
                est_pilula(cr, bx, by, bw, 48, ACOES[k], k == 5 ? T.perigo : k == 6 ? "#8a9bb0" : T.destaque, k != 0, 15);
                zona(bx, by, bw, 48, 300 + k);
                if (k == NACOES - 1) bw = (mw - 48) / 2;
            }
        } else if (modo == ABRIRCOM) {
            double mw = W - 60, mx = 30, py = 10, ph = H - 20; char t[300];
            est_cartao(cr, mx, py, mw, ph, 0);
            snprintf(t, sizeof t, "Abrir \"%s\" com:", ent[sel].nome);
            est_cor(cr, T.texto, 1); est_texto(cr, t, mx + 18, py + 30, 15, 1, 0, mw - 36);
            double bw = (mw - 36 - 2 * 10) / 3, bh = 44;
            for (int k = 0; k < ncom && k < 15; k++) {
                double bx = mx + 18 + (k % 3) * (bw + 10), by = py + 44 + (k / 3) * (bh + 8);
                est_pilula(cr, bx, by, bw, bh, com_nome[k], T.destaque, 0, 13); zona(bx, by, bw, bh, 600 + k);
            }
            if (!ncom) { est_cor(cr, T.texto2, 1); est_texto(cr, "Nenhum app instalado. Veja a Loja.", mx + mw / 2, py + 100, 14, 0, 1, 0); }
            const char *ex = extensao(ent[sel].nome); double fy = py + ph - 58;
            if (*ex) {
                char s[64]; snprintf(s, sizeof s, "%s Sempre usar para .%s", com_sempre ? "☑" : "☐", ex);
                est_pilula(cr, mx + 18, fy, 300, 46, s, com_sempre ? T.ok : "#5b7894", !com_sempre, 14); zona(mx + 18, fy, 300, 46, 650);
            }
            est_pilula(cr, mx + mw - 168, fy, 150, 46, "Cancelar", "#8a9bb0", 1, 14); zona(mx + mw - 168, fy, 150, 46, 651);
        } else if (modo == CONFIRMA) {
            double ph = 170, py = (H - ph) / 2; char q[300];
            est_cartao(cr, px, py, pw, ph, 0);
            snprintf(q, sizeof q, "Excluir \"%s\"?", ent[sel].nome);
            est_cor(cr, T.texto, 1); est_texto(cr, q, px + pw / 2, py + 44, 15, 1, 1, pw - 30);
            est_cor(cr, T.texto2, 1); est_texto(cr, ent[sel].pasta ? "A pasta e tudo dentro dela serão apagados." : "Não dá para desfazer.", px + pw / 2, py + 70, 12, 0, 1, pw - 30);
            est_pilula(cr, px + 16, py + 100, pw / 2 - 24, 52, "Cancelar", "#8a9bb0", 1, 15); zona(px + 16, py + 100, pw / 2 - 24, 52, 400);
            est_pilula(cr, px + pw / 2 + 8, py + 100, pw / 2 - 24, 52, "Excluir", T.perigo, 0, 15); zona(px + pw / 2 + 8, py + 100, pw / 2 - 24, 52, 401);
        } else if (modo == LUGCONF) {
            double mw = 420, mx = (W - mw) / 2, ph = 44 + (NTL - 1) * 48 + 62, py = (H - ph) / 2; if (py < 4) py = 4;
            est_cartao(cr, mx, py, mw, ph, 0);
            est_cor(cr, T.texto, 1); est_texto(cr, "Lugares que aparecem", mx + 18, py + 30, 16, 1, 0, mw - 36);
            for (int k = 1; k < NTL; k++) {
                double y = py + 44 + (k - 1) * 48; int on = !lug_oculto(k); char r2[64];
                snprintf(r2, sizeof r2, "%s %s", on ? "☑" : "☐", TODOS_LUG[k][0]);
                est_pilula(cr, mx + 18, y, mw - 36, 42, r2, on ? T.ok : "#8a9bb0", !on, 15); zona(mx + 18, y, mw - 36, 42, 800 + k);
            }
            double by = py + 44 + (NTL - 1) * 48 + 4;
            est_pilula(cr, mx + 18, by, mw - 36, 46, "Pronto", T.destaque, 0, 15); zona(mx + 18, by, mw - 36, 46, 799);
        } else if (modo == NASCONF) {
            double mw = W - 40, mx = 20, py = 8, ph = H - 16;
            est_cartao(cr, mx, py, mw, ph, 0);
            est_cor(cr, T.texto, 1); est_texto(cr, "NAS / servidor de arquivos", mx + 18, py + 28, 16, 1, 0, 260);
            /* tipo: SMB | SFTP (pílulas no canto) */
            double tw = 92, tx = mx + mw - 18 - 2 * tw - 8;
            est_pilula(cr, tx, py + 6, tw, 34, "SMB", nas_sftp ? "#8a9bb0" : T.destaque, nas_sftp, 13.5); zona(tx, py, tw, 46, 706);
            est_pilula(cr, tx + tw + 8, py + 6, tw, 34, "SFTP", nas_sftp ? T.destaque : "#8a9bb0", !nas_sftp, 13.5); zona(tx + tw + 8, py, tw, 46, 707);
            int con = nas_montado();
            est_cor(cr, con ? T.ok : T.texto2, 1);
            est_texto(cr, nas_msg[0] ? nas_msg : con ? "conectado" : "desconectado", mx + 290, py + 28, 12, 1, 0, tx - mx - 300);
            for (int i = 0; i < 5; i++) {
                int k = i < 4 ? i : (nas_sftp ? 5 : 4);
                double y = py + 46 + i * 46;
                est_cor(cr, T.texto2, 1); est_texto(cr, NAS_ROT[k], mx + 18, y + 25, 12, 1, 0, 150);
                est_cor(cr, T.escuro ? "#0e151d" : "#eef3f8", 1); est_ret(cr, mx + 176, y, mw - 194, 40, 8); cairo_fill(cr);
                if (k == 2) { est_olho(cr, mx + mw - 18 - 44, y, 40); zona(mx + mw - 18 - 46, y - 2, 46, 44, 709); }
                char v[140]; if (k == 2 && !est_ver_senha) { v[0] = 0; for (size_t q = 0; q < strlen(nas_v[2]) && q < 30; q++) strcat(v, "•"); } else snprintf(v, sizeof v, "%s", nas_v[k]);
                est_cor(cr, v[0] ? T.texto : T.texto2, 1); est_texto(cr, v[0] ? v : NAS_DICA[k], mx + 188, y + 26, v[0] ? 15 : 12.5, 0, 0, mw - 220 - (k == 2 ? 46 : 0));
                zona(mx + 176, y - 3, mw - 194 - (k == 2 ? 48 : 0), 46, 700 + k);
            }
            double by = py + 46 + 5 * 46 + 6, bw = (mw - 36 - 20) / 3;
            est_pilula(cr, mx + 18, by, bw, 46, "Conectar", T.ok, 0, 15); zona(mx + 18, by, bw, 46, 710);
            est_pilula(cr, mx + 28 + bw, by, bw, 46, "Desconectar", con ? T.perigo : "#8a9bb0", 1, 15); zona(mx + 28 + bw, by, bw, 46, 711);
            est_pilula(cr, mx + 38 + 2 * bw, by, bw, 46, "Fechar", "#5b7894", 1, 15); zona(mx + 38 + 2 * bw, by, bw, 46, 712);
            est_cor(cr, T.texto2, 1);
            est_texto(cr, nas_sftp ? (access("/usr/bin/sshfs", X_OK) ? "SFTP precisa do app Ponte (Loja → Internet). A chave privada pode ser copiada para /mnt/sd/chaves pelo Arquivos."
                                                                     : "Chave: arquivo id_ed25519/id_rsa (copie para /mnt/sd/chaves). A senha fica só no tablet (/mnt/sd/nas.conf).")
                                   : "Caminhos: \"Dados/Fotos\" abre direto a subpasta. A senha fica no tablet (/mnt/sd/nas.conf) e conecta ao ligar.",
                      mx + 18, by + 66, 11, 0, 0, mw - 36);
        } else {   /* TEXTO: fica no alto para o teclado virtual caber embaixo */
            double ph = 160, py = 20;
            est_cartao(cr, px - 60, py, pw + 120, ph, 0);
            est_cor(cr, T.texto, 1); est_texto(cr, txt_nas >= 0 ? NAS_ROT[txt_nas] : txt_renomear ? "Novo nome:" : "Nome da nova pasta:", px - 40, py + 30, 14, 1, 0, 0);
            est_cor(cr, T.escuro ? "#0e151d" : "#eef3f8", 1); est_ret(cr, px - 40, py + 44, pw + 80, 44, 8); cairo_fill(cr);
            zona(px - 40, py + 44, pw + 80, 44, 503);   /* o campo: segurar o dedo = Copiar/Colar/Selecionar tudo */
            if (est_mt.tudo && txt[0]) { cairo_text_extents_t te; cairo_set_font_size(cr, 16 * EST_FONTE); cairo_text_extents(cr, txt, &te);
                est_mt_realce(cr, px - 32, py + 52, te.x_advance + 4 < pw + 60 ? te.x_advance + 4 : pw + 60, 28); }
            char vis[270]; snprintf(vis, sizeof vis, "%s▏", txt);
            if (txt_nas == 2) { est_olho(cr, px + pw + 40 - 46, py + 46, 40); zona(px + pw + 40 - 46, py + 44, 46, 44, 504); }
            if (txt_nas == 2 && !est_ver_senha) { size_t n = strlen(txt); vis[0] = 0; for (size_t k = 0; k < n && k < 60; k++) strcat(vis, "•"); strcat(vis, "▏"); }
            est_cor(cr, T.texto, 1); est_texto(cr, vis, px - 30, py + 73, 16, 0, 0, pw + 60);
            est_pilula(cr, px - 40, py + 100, 150, 46, "Cancelar", "#8a9bb0", 1, 14); zona(px - 40, py + 100, 150, 46, 500);
            est_pilula(cr, px + 120, py + 100, 120, 46, "Teclado", "#5b7894", 1, 14); zona(px + 120, py + 100, 120, 46, 502);
            est_pilula(cr, px + pw + 40 - 150, py + 100, 150, 46, "OK", T.ok, 0, 14); zona(px + pw + 40 - 150, py + 100, 150, 46, 501);
        }
    }
    est_mt_desenha(cr, W, H);
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
/* roda um comando e espera; devolve a 1ª linha da saída em msg se falhar */
static int roda(const char *fmt, const char *a, const char *b) {
    char cmd[3 * PATH_MAX + 64], qa[2 * PATH_MAX], qb[2 * PATH_MAX]; size_t k = 0;
    /* aspas simples seguras */
    const char *src[2] = {a, b}; char *dst[2] = {qa, qb};
    for (int i = 0; i < 2; i++) { k = 0; dst[i][k++] = '\''; for (const char *p = src[i] ? src[i] : ""; *p && k < sizeof qa - 6; p++) {
        if (*p == '\'') { memcpy(dst[i] + k, "'\\''", 4); k += 4; } else dst[i][k++] = *p; } dst[i][k++] = '\''; dst[i][k] = 0; }
    snprintf(cmd, sizeof cmd, fmt, qa, qb);
    char full[sizeof cmd + 16]; snprintf(full, sizeof full, "%s 2>&1", cmd);
    FILE *p = popen(full, "r"); char l[200] = ""; if (!p) return -1;
    if (!fgets(l, sizeof l, p)) l[0] = 0;
    char lixo[256]; while (fgets(lixo, sizeof lixo, p)) ;
    int st = pclose(p); l[strcspn(l, "\n")] = 0;
    int rc = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    if (rc) snprintf(msg, sizeof msg, "%s", l[0] ? l : "falhou");
    return rc;
}
static void entra(const char *p) { snprintf(dir_atual, sizeof dir_atual, "%s", p); msg[0] = 0; le_dir(); limites(); }
static void sobe(void) {
    if (!strcmp(dir_atual, "/")) return;
    char *b = strrchr(dir_atual, '/'); if (b == dir_atual) dir_atual[1] = 0; else if (b) *b = 0;
    le_dir(); limites();
}
static void abre_com_menu(int i) { sel = i; com_sempre = 0; le_apps_com(); modo = ABRIRCOM; }
static void abre_item(int i) {
    char p[PATH_MAX]; caminho(i, p, sizeof p);
    if (ent[i].pasta) { entra(p); return; }
    msg[0] = 0;
    int rc = roda("abrir %s", p, NULL);
    if (rc == 0) snprintf(msg, sizeof msg, "Aberto: %s", ent[i].nome);
    else if (rc == 2) {   /* sem app: oferece "Abrir com..." */
        if (!strncmp(msg, "SEM_APP: ", 9)) memmove(msg, msg + 9, strlen(msg + 9) + 1);
        abre_com_menu(i);
    }
}
/* app escolhido no "Abrir com..."; com "sempre", grava ext=comando em /mnt/sd/abrir-com.conf */
static void abre_com(int k) {
    char p[PATH_MAX]; caminho(sel, p, sizeof p); const char *ex = extensao(ent[sel].nome);
    if (com_sempre && *ex) {
        const char *arq = access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/abrir-com.conf" : "/tmp/abrir-com.conf";
        char tmp[300], l[400]; snprintf(tmp, sizeof tmp, "%s.novo", arq);
        FILE *f = fopen(arq, "r"), *o = fopen(tmp, "w");
        if (o) {
            size_t n = strlen(ex);
            if (f) { while (fgets(l, sizeof l, f)) if (!(strncasecmp(l, ex, n) == 0 && l[n] == '=')) fputs(l, o); }
            char exl[16]; snprintf(exl, sizeof exl, "%s", ex); for (char *c = exl; *c; c++) *c = tolower((unsigned char)*c);
            fprintf(o, "%s=%s\n", exl, com_cmd[k]); fclose(o); rename(tmp, arq);
        }
        if (f) fclose(f);
    }
    msg[0] = 0;
    if (roda("abrir --com %s %s", com_cmd[k], p) == 0)
        snprintf(msg, sizeof msg, com_sempre && *ex ? "Aberto (.%s agora abre sempre com %s)" : "Aberto com %s", com_sempre && *ex ? ex : com_nome[k], com_nome[k]);
}
static void conclui_texto(void) {
    if (txt_nas >= 0) { snprintf(nas_v[txt_nas], 128, "%s", txt); memset(txt, 0, sizeof txt); txt_nas = -1; modo = NASCONF; return; }
    if (!txt[0] || strchr(txt, '/')) { snprintf(msg, sizeof msg, "Nome inválido"); return; }
    char novo[PATH_MAX]; snprintf(novo, sizeof novo, "%s/%s", strcmp(dir_atual, "/") ? dir_atual : "", txt);
    if (txt_renomear) { char ant[PATH_MAX]; caminho(sel, ant, sizeof ant); if (rename(ant, novo)) snprintf(msg, sizeof msg, "Erro ao renomear: %s", strerror(errno)); }
    else if (mkdir(novo, 0755)) snprintf(msg, sizeof msg, "Erro ao criar: %s", strerror(errno));
    sync(); le_dir(); limites();
}
static void toque(int z) {
    if (modo == MENU) {
        modo = NADA; if (z < 300 || z > 306) return;
        char p[PATH_MAX]; caminho(sel, p, sizeof p);
        switch (z - 300) {
        case 0: abre_item(sel); break;
        case 1: abre_com_menu(sel); break;
        case 2: snprintf(area, sizeof area, "%s", p); area_recortar = 0; snprintf(msg, sizeof msg, "Copiado: %s", ent[sel].nome); break;
        case 3: snprintf(area, sizeof area, "%s", p); area_recortar = 1; snprintf(msg, sizeof msg, "Recortado: %s", ent[sel].nome); break;
        case 4: snprintf(txt, sizeof txt, "%s", ent[sel].nome); txt_renomear = 1; est_mt.tudo = 0; modo = TEXTO; est_foca(d, win), est_executa("teclado mostrar"); break;
        case 5: modo = CONFIRMA; break;
        }
        return;
    }
    if (modo == ABRIRCOM) {
        if (z == 650) { com_sempre = !com_sempre; return; }
        modo = NADA;
        if (z >= 600 && z < 600 + ncom) abre_com(z - 600);
        return;
    }
    if (modo == LUGCONF) {
        if (z > 800 && z < 800 + NTL) lug_alterna(z - 800);
        else if (z == 799) modo = NADA;
        return;
    }
    if (modo == NASCONF) {
        if (z == 709) { est_ver_senha = !est_ver_senha; return; }
        if (z == 706 || z == 707) { nas_sftp = z == 707; nas_msg[0] = 0;
            if (nas_sftp && !strcmp(nas_v[3], "Dados")) nas_v[3][0] = 0;   /* "Dados" é o padrão do SMB */
            return; }
        if (z >= 700 && z < 706) { txt_nas = z - 700; snprintf(txt, sizeof txt, "%s", nas_v[txt_nas]); est_mt.tudo = 0; modo = TEXTO; est_foca(d, win), est_executa("teclado mostrar"); }
        else if (z == 710) {
            snprintf(nas_msg, sizeof nas_msg, "conectando..."); desenha();
            struct sigaction sn = {0}, sv; sn.sa_handler = SIG_DFL; sigaction(SIGCHLD, &sn, &sv);
            FILE *p = popen("nas salvar > /tmp/nas-saida.txt 2>&1", "w");
            if (p) { fprintf(p, "TIPO=%s\nSERVIDOR=%s\nUSUARIO=%s\nSENHA=%s\nPASTAS=%s\nDOMINIO=%s\nCHAVE=%s\n", nas_sftp ? "sftp" : "smb",
                           nas_v[0], nas_v[1], nas_v[2], nas_v[3], nas_sftp ? "" : nas_v[4], nas_sftp ? nas_v[5] : ""); pclose(p); }
            sigaction(SIGCHLD, &sv, NULL);
            FILE *f = fopen("/tmp/nas-saida.txt", "r"); nas_msg[0] = 0;
            if (f) { char l[200]; while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; if (!strncmp(l, "erro", 4) || !nas_msg[0]) snprintf(nas_msg, sizeof nas_msg, "%s", l); } fclose(f); }
            unlink("/tmp/nas-saida.txt");
            if (nas_montado() && strncmp(nas_msg, "erro", 4)) { modo = NADA; nas_msg[0] = 0; entra("/mnt/nas"); }
        } else if (z == 711) { est_sistema("nas desconectar >/dev/null 2>&1"); snprintf(nas_msg, sizeof nas_msg, "desconectado"); if (!strncmp(dir_atual, "/mnt/nas", 8)) entra("/root"), modo = NASCONF; }
        else if (z == 712) { modo = NADA; est_ver_senha = 0; }
        return;
    }
    if (modo == CONFIRMA) {
        modo = NADA;
        if (z == 401) { char p[PATH_MAX]; caminho(sel, p, sizeof p); if (roda("rm -rf %s", p, NULL) == 0) snprintf(msg, sizeof msg, "Excluído"); sync(); le_dir(); limites(); }
        return;
    }
    if (modo == TEXTO) {
        if (est_mt.aberto) { est_mt_toque(z, d, win, txt, sizeof txt); return; }
        if (z == 503) return;
        if (z == 504) { est_ver_senha = !est_ver_senha; return; }
        if (z == 500) { modo = txt_nas >= 0 ? NASCONF : NADA; txt_nas = -1; memset(txt, 0, sizeof txt); est_executa("killall svkbd-mobile-intl 2>/dev/null"); }
        else if (z == 501) { modo = NADA; est_executa("killall svkbd-mobile-intl 2>/dev/null"); conclui_texto(); }
        else if (z == 502) est_executa("teclado");
        return;
    }
    if (z >= 2000) { sel = z - 2000; modo = MENU; return; }
    if (z >= 1000) { abre_item(z - 1000); return; }
    switch (z) {
    case 10: sobe(); break;
    case 11: case 12: case 13: case 14: case 15: case 16: case 17:
        if (z - 11 >= nlug) break;
        if (!strcmp(LUGARES[z - 11][1], "/mnt/nas") && !nas_montado()) { nas_carrega(); nas_msg[0] = 0; modo = NASCONF; break; }
        entra(LUGARES[z - 11][1]); break;
    case 20: txt[0] = 0; txt_renomear = 0; est_mt.tudo = 0; modo = TEXTO; est_foca(d, win); est_executa("teclado mostrar"); break;
    case 21: {
        const char *b = strrchr(area, '/'); char dest[PATH_MAX]; snprintf(dest, sizeof dest, "%s/%s", strcmp(dir_atual, "/") ? dir_atual : "", b ? b + 1 : area);
        if (!strcmp(dest, area)) { snprintf(msg, sizeof msg, "Já está nesta pasta"); break; }
        snprintf(msg, sizeof msg, "%s...", area_recortar ? "Movendo" : "Copiando"); desenha();
        if (roda(area_recortar ? "mv %s %s" : "cp -a %s %s", area, dest) == 0) { snprintf(msg, sizeof msg, "Pronto"); if (area_recortar) area[0] = 0; }
        sync(); le_dir(); limites(); break; }
    case 22: ocultos = !ocultos; le_dir(); limites(); break;
    case 23: modo = LUGCONF; break;
    }
}
int main(int argc, char **argv) {
    if (argc > 1) snprintf(dir_atual, sizeof dir_atual, "%s", argv[1]);
    if (getenv("ARQ_PNG")) {   /* pré-visualização sem X */
        if (getenv("ARQ_DIR")) snprintf(dir_atual, sizeof dir_atual, "%s", getenv("ARQ_DIR"));
        H = 414; tema_carrega(); le_dir(); limites(); if (getenv("ARQ_MSG")) snprintf(msg, sizeof msg, "%s", getenv("ARQ_MSG"));
        if (getenv("ARQ_AREA")) snprintf(area, sizeof area, "/root/x");
        if (getenv("ARQ_MENU")) { sel = 0; modo = MENU; }
        if (getenv("ARQ_NAS")) { nas_v[0][0] = 0; nas_v[3][0] = 0; nas_sftp = atoi(getenv("ARQ_NAS")) == 2; modo = NASCONF; }
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); desenha();
        cairo_surface_write_to_png(sup, getenv("ARQ_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    if (est_unico(d, "arquivos", argc > 1)) return 0;   /* instância única (28/11): com arquivo, troca pelo novo */
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, "Arquivos", "arquivos");   /* maximizada abaixo da barra de status */
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    signal(SIGCHLD, SIG_DFL);
    le_dir(); limites();
    int px = 0, py = 0, rol0 = 0, arrastou = 0, apertado = 0, alvo = -1; XEvent e;
    for (;;) {
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); limites(); desenha();
        } else if (e.type == KeyPress) {
            char b[16] = ""; KeySym k; int n = XLookupString(&e.xkey, b, sizeof b - 1, &k, NULL); b[n > 0 ? n : 0] = 0;
            if (modo == TEXTO) {
                if (est_tecla_colar(&e.xkey)) { est_mt_substitui(txt); est_cola(d, win, txt, sizeof txt); }   /* tecla "Colar" */
                else if (k == XK_Return || k == XK_KP_Enter) { modo = NADA; est_executa("killall svkbd-mobile-intl 2>/dev/null"); conclui_texto(); }
                else if (k == XK_Escape) modo = NADA;
                else if (k == XK_BackSpace && est_mt_substitui(txt)) { }
                else if (k == XK_BackSpace) { size_t l = strlen(txt); while (l > 0 && (txt[l - 1] & 0xC0) == 0x80) l--; if (l) txt[l - 1] = 0; }
                else if (n > 0 && (unsigned char)b[0] >= 32 && strlen(txt) + n < sizeof txt - 1) { est_mt_substitui(txt); strcat(txt, b); }
                desenha();
            } else if (k == XK_Escape) break;
            else if (k == XK_BackSpace) { sobe(); desenha(); }
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar o dedo = ações do item */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (modo == NADA && z >= 1000 && z < 3000) { sel = (z % 1000); modo = MENU; apertado = 0; desenha(); }
            else if (modo == NADA && z >= 11 && z <= 17 && z - 11 < nlug && !strcmp(LUGARES[z - 11][1], "/mnt/nas")) { nas_carrega(); nas_msg[0] = 0; modo = NASCONF; apertado = 0; desenha(); }
            else if (modo == TEXTO && z == 503 && !est_mt.aberto) { est_mt_abre(e.xbutton.x, e.xbutton.y, txt_nas == 2); apertado = 0; desenha(); }
        } else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {
            rolagem += e.xbutton.button == 4 ? -LINHA : LINHA; limites(); desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            px = e.xbutton.x; py = e.xbutton.y; rol0 = rolagem; arrastou = 0; apertado = 1; alvo = zona_em(px, py);
            est_realca(cr, sup, px, py); XFlush(d);
        } else if (e.type == MotionNotify && apertado && modo == NADA) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (abs(dy) > 12 && px > ESQ && py > CAB) arrastou = 1;
            if (arrastou) { rolagem = rol0 - dy; limites(); desenha(); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && apertado) {
            apertado = 0;
            if (arrastou) continue;
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z == 1 && modo == NADA) break;
            if (est_mt.aberto && z != alvo) { est_mt.aberto = 0; }
            else if (z == alvo) toque(z);
            else if (modo == MENU || modo == CONFIRMA) modo = NADA;   /* tocou fora: cancela */
            desenha();   /* tira o realce do toque */
        }
    }
    return 0;
}
