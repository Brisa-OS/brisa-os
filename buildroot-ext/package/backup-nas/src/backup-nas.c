/*
 * backup-nas (Brisa Backup 2.0, 15/12): app "Backup no NAS", tela touch nativa (antes: painel em terminal).
 * Pedido do Alan (14/12): escolher O QUE entra no backup, EM QUAL NAS (protocolo como no Arquivos), usuário e senha.
 * Telas:
 *   principal  destino (resumo + Alterar), "O que copiar" (9 interruptores, gravados na hora), último backup,
 *              Fazer backup agora / Restaurar
 *   destino    NAS do Arquivos | SMB | SFTP | WebDAV, campos de cada um, Testar e salvar
 *   lista      backups no destino (mais novo primeiro); tocar → confirmar → restaurar
 * O trabalho é do script backup-nas-motor (salvar | testar | enviar | listar | restaurar | campo), rodado em
 * segundo plano: a tela mostra a última linha de progresso. A senha nunca é lida de volta para a tela: campo vazio
 * ao salvar = mantém a senha guardada (no /mnt/sd/backup.conf, 600, como o nas.conf do Arquivos).
 * Prévia no PC: BACKUP_PNG=saida.png BACKUP_TELA=0|1|2|3 (3 = backup em andamento).
 * 2.1 (15/12): textos traduzíveis (idioma.h + idioma.sh no motor, catálogo backup-nas; docs/19-idiomas.md).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"

#define MOTOR "backup-nas-motor"
static Display *d; static Window win; static int W = 800, H = 451, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static void flush(void) { cairo_surface_flush(sup); if (d) XFlush(d); }

/* ---- o que copiar ---- */
#define NI 9
static const char *ITEM_ID[NI]  = {"config", "wifi", "apps", "documentos", "imagens", "musica", "videos", "jogos", "pessoal"};
static const char *ITEM_ROT[NI] = {N_("Configurações"), N_("Wi-Fi"), N_("Lista de apps"), N_("Documentos"), N_("Imagens"), N_("Música"), N_("Vídeos"), N_("Jogos e ROMs"), N_("Outros pessoais")};
static int item_on[NI];

/* ---- destino ---- */
enum { TP_ARQ, TP_SMB, TP_SFTP, TP_DAV, NTP };
static const char *TP_ID[NTP]  = {"arquivos", "smb", "sftp", "webdav"};
static const char *TP_ROT[NTP] = {N_("NAS do Arquivos"), N_("SMB (Windows)"), N_("SFTP (SSH)"), N_("WebDAV")};
enum { F_SERV, F_PASTA, F_USU, F_SENHA, F_DOM, F_CHAVE, F_URL, NF };
static const char *F_CHAVE_CONF[NF] = {"SERVIDOR", "PASTA", "USUARIO", "SENHA", "DOMINIO", "CHAVE", "URL"};
static const char *F_ROT[NF] = {N_("Servidor"), N_("Pasta"), N_("Usuário"), N_("Senha"), N_("Domínio"), N_("Chave"), N_("Endereço")};
static const int CAMPOS[NTP][6] = {   /* campos de cada tipo (-1 = fim) */
    {F_PASTA, -1}, {F_SERV, F_PASTA, F_USU, F_SENHA, F_DOM, -1},
    {F_SERV, F_PASTA, F_USU, F_SENHA, F_CHAVE, -1}, {F_URL, F_USU, F_SENHA, -1}};
static int tipo, tipo_ed;               /* salvo / em edição */
static char campo_v[NF][200];
static int tem_senha;                   /* há senha guardada (não é lida de volta) */
static int foco = -1;                   /* campo em edição */
static char pastas_nas[160];            /* pastas conectadas do Arquivos, para a dica */
#define NPN 4
static char pn[NPN][40]; static int npn;  /* as mesmas, como botões (tocar preenche a Pasta) */

/* ---- estado da tela ---- */
enum { T_PRINC, T_DEST, T_LISTA };
static int tela = T_PRINC;
static char msg[220], ultimo[120];
static int msg_erro;
#define NB 12
static char bk_nome[NB][40]; static double bk_tam[NB]; static int nbk, bk_conf = -1;

/* ---- tarefa em segundo plano (motor) ---- */
enum { A_NADA, A_TESTAR, A_ENVIAR, A_LISTAR, A_RESTAURAR };
static int acao; static pid_t filho; static int fd_filho = -1;
static char saida[4096]; static int nsai; static char progresso[160];

static void le_cmd(const char *cmd, char *o, size_t n) {
    o[0] = 0; FILE *p = popen(cmd, "r"); if (!p) return;
    if (fgets(o, n, p)) o[strcspn(o, "\n")] = 0;
    pclose(p);
}
static void campo_conf(const char *k, char *o, size_t n) { char c[80]; snprintf(c, sizeof c, MOTOR " campo %s 2>/dev/null", k); le_cmd(c, o, n); }
static void carrega(void) {
    char t[32], it[200], s[8];
    campo_conf("TIPO", t, sizeof t); tipo = TP_ARQ;
    for (int i = 0; i < NTP; i++) if (!strcmp(t, TP_ID[i])) tipo = i;
    for (int f = 0; f < NF; f++) if (f != F_SENHA) campo_conf(F_CHAVE_CONF[f], campo_v[f], sizeof campo_v[f]);
    campo_conf("TEM_SENHA", s, sizeof s); tem_senha = s[0] == '1';
    campo_conf("ITENS", it, sizeof it);
    for (int i = 0; i < NI; i++) { char b[48]; snprintf(b, sizeof b, " %s ", ITEM_ID[i]); char e[220]; snprintf(e, sizeof e, " %s ", it); item_on[i] = strstr(e, b) != NULL; }
    /* último backup: "nome bytes dd/mm/aaaa hh:mm" */
    FILE *f = fopen("/mnt/sd/backup.ultimo", "r"); ultimo[0] = 0;
    if (f) { char n[64], dt[16], hr[8]; double b; if (fscanf(f, "%63s %lf %15s %7s", n, &b, dt, hr) == 4)
        snprintf(ultimo, sizeof ultimo, _("Último backup: %s %s  ·  %.1f MB"), dt, hr, b / 1048576.0); fclose(f); }
}
static void le_pastas_nas(void) {
    pastas_nas[0] = 0; npn = 0; DIR *dd = opendir("/mnt/nas"); struct dirent *e;
    while (dd && (e = readdir(dd))) { if (e->d_name[0] == '.') continue;
        if (npn < NPN) snprintf(pn[npn++], sizeof pn[0], "%.39s", e->d_name);
        size_t l = strlen(pastas_nas); snprintf(pastas_nas + l, sizeof pastas_nas - l, "%s%s", l ? ", " : "", e->d_name); }
    if (dd) closedir(dd);
}
static void teclado(const char *a) { char c[64]; snprintf(c, sizeof c, "teclado %s", a); est_executa(c); }
static void foca(int f) {
    if (f != F_SENHA) est_ver_senha = 0;
    foco = f; if (f >= 0 && d) est_foca(d, win);
    if (d) teclado(f >= 0 ? "mostrar" : "esconder");
}
/* grava a configuração pelo motor (stdin KEY=valor; valores sem quebra de linha) */
static void grava(const char *texto) {
    FILE *p = popen(MOTOR " salvar >/dev/null 2>&1", "w"); if (!p) return;
    fputs(texto, p); pclose(p);
}
static void grava_itens(void) {
    char t[240] = "ITENS="; for (int i = 0; i < NI; i++) if (item_on[i]) { strcat(t, ITEM_ID[i]); strcat(t, " "); }
    strcat(t, "\n"); grava(t);
}
static void roda(int a, const char *args) {
    if (filho) return;
    int po[2]; if (pipe(po)) return;
    filho = fork();
    if (filho == 0) {
        dup2(po[1], 1); dup2(po[1], 2); int nul = open("/dev/null", O_RDONLY); if (nul >= 0) dup2(nul, 0);
        for (int f = 3; f < 1024; f++) close(f);
        setsid(); char c[300]; snprintf(c, sizeof c, MOTOR " %s", args);
        execlp("sh", "sh", "-c", c, (char *)NULL); _exit(127);
    }
    close(po[1]); fd_filho = po[0]; fcntl(fd_filho, F_SETFL, O_NONBLOCK);
    acao = a; nsai = 0; saida[0] = 0; progresso[0] = 0; msg[0] = 0; msg_erro = 0;
}
static const char *ultima_linha(void) {
    static char l[200]; saida[nsai] = 0; char *e = saida + nsai;
    while (e > saida && (e[-1] == '\n' || e[-1] == '\r')) e--;
    char *b = e; while (b > saida && b[-1] != '\n') b--;
    size_t n = e - b; if (n >= sizeof l) n = sizeof l - 1; memcpy(l, b, n); l[n] = 0; return l;
}
static void fim_filho(void) {
    close(fd_filho); fd_filho = -1; int st; waitpid(filho, &st, 0); filho = 0;
    const char *u = ultima_linha(); int ok = !strncmp(u, "OK", 2);
    int a = acao; acao = A_NADA;
    if (a == A_LISTAR) {
        nbk = 0; char *s = saida, *nl;
        for (; *s && nbk < NB; s = nl + 1) {
            nl = strchr(s, '\n'); if (!nl) nl = s + strlen(s);
            char n[64]; double t; char ln[200]; size_t k = nl - s < 199 ? (size_t)(nl - s) : 199; memcpy(ln, s, k); ln[k] = 0;
            if (sscanf(ln, "%63s %lf", n, &t) == 2 && !strncmp(n, "backup-", 7)) { snprintf(bk_nome[nbk], sizeof bk_nome[0], "%s", n); bk_tam[nbk++] = t; }
            else if (!strncmp(ln, "ERRO", 4)) { snprintf(msg, sizeof msg, "%s", ln + 6); msg_erro = 1; }
            if (!*nl) break;
        }
        if (!nbk && !msg[0]) snprintf(msg, sizeof msg, _("Nenhum backup neste destino ainda."));
        return;
    }
    snprintf(msg, sizeof msg, "%s", !strncmp(u, "OK: ", 4) ? u + 4 : !strncmp(u, "ERRO: ", 6) ? u + 6 : (u[0] ? u : _("Terminou sem resposta.")));
    msg_erro = !ok;
    if (a == A_TESTAR && ok) { tela = T_PRINC; carrega(); snprintf(msg, sizeof msg, _("Destino salvo: %s"), u + 4); }
    if (a == A_ENVIAR || a == A_RESTAURAR) carrega();
    if (a == A_RESTAURAR && ok) tela = T_PRINC;
}
static void sh_linha(char *o, size_t n, const char *k, const char *v) {   /* "K=v\n" (sem quebras dentro) */
    size_t l = strlen(o); snprintf(o + l, n - l, "%s=", k); l = strlen(o);
    for (; *v && l < n - 2; v++) if (*v != '\n' && *v != '\r') o[l++] = *v;
    o[l++] = '\n'; o[l] = 0;
}
static void salva_destino(void) {
    const int *cs = CAMPOS[tipo_ed];
    for (int k = 0; cs[k] >= 0; k++) { int f = cs[k];
        if (f == F_SENHA || f == F_DOM || f == F_CHAVE) continue;
        if (!campo_v[f][0]) { snprintf(msg, sizeof msg, _("Preencha: %s."), _(F_ROT[f])); msg_erro = 1; return; } }
    char t[1400] = ""; sh_linha(t, sizeof t, "TIPO", TP_ID[tipo_ed]);
    for (int k = 0; cs[k] >= 0; k++) { int f = cs[k];
        if (f == F_SENHA && !campo_v[f][0]) continue;   /* vazio = mantém a senha guardada */
        sh_linha(t, sizeof t, F_CHAVE_CONF[f], campo_v[f]); }
    grava(t); memset(t, 0, sizeof t); memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]); tem_senha = 1;
    tipo = tipo_ed; foca(-1); roda(A_TESTAR, "testar");
}
static void data_do_nome(const char *n, char *o, size_t k) {   /* backup-AAAAMMDD-HHMM.tar.gz → dd/mm/aaaa hh:mm */
    int a, me, di, h, mi;
    if (sscanf(n, "backup-%4d%2d%2d-%2d%2d", &a, &me, &di, &h, &mi) == 5) snprintf(o, k, "%02d/%02d/%04d  %02d:%02d", di, me, a, h, mi);
    else snprintf(o, k, "%s", n);
}

/* ---- desenho ---- */
static void resumo_destino(char *o, size_t n) {
    switch (tipo) {
    case TP_ARQ: snprintf(o, n, campo_v[F_PASTA][0] ? _("NAS do Arquivos  ·  %s") : _("NAS do Arquivos  ·  escolha a pasta"), campo_v[F_PASTA]); break;
    case TP_DAV: snprintf(o, n, campo_v[F_URL][0] ? _("WebDAV  ·  %s") : _("Não configurado"), campo_v[F_URL]); break;
    default: snprintf(o, n, campo_v[F_SERV][0] ? "%s  ·  %s  ·  %s" : _("Não configurado"), tipo == TP_SMB ? "SMB" : "SFTP", campo_v[F_SERV], campo_v[F_PASTA]);
    }
}
static void linha_msg(double y) {
    const char *t = acao && progresso[0] ? progresso : msg;
    if (!t[0]) return;
    est_cor(cr, msg_erro && !acao ? T.perigo : T.texto2, 1); est_texto(cr, t, 18, y, 14, msg_erro && !acao, 0, W - 36);
}
static void desenha_principal(void) {
    double m = 14, y = m;
    /* destino */
    est_cartao(cr, m, y, W - 2 * m, 64, 0);
    est_cor(cr, T.texto2, 1); est_texto(cr, _("Destino"), m + 16, y + 24, 12, 1, 0, 200);
    char r[260]; resumo_destino(r, sizeof r);
    est_cor(cr, T.texto, 1); est_texto(cr, r, m + 16, y + 48, 16, 1, 0, W - 2 * m - 170);
    est_pilula(cr, W - m - 140, y + 10, 126, 44, _("Alterar"), T.destaque, 0, 15); zona(W - m - 146, y, 146, 64, 1);
    y += 76;
    /* o que copiar */
    est_cor(cr, T.texto2, 1); est_texto(cr, _("O QUE COPIAR (toque para marcar)"), m + 4, y + 12, 12, 1, 0, W);
    y += 22;
    double gw = (W - 2 * m - 2 * 10) / 3.0, gh = 50;
    for (int i = 0; i < NI; i++) {
        double x = m + (i % 3) * (gw + 10), yy = y + (i / 3) * (gh + 8);
        est_ret(cr, x, yy, gw, gh, 14); est_cor(cr, item_on[i] ? T.destaque : (T.escuro ? "#1b2530" : "#ffffff"), item_on[i] ? 1 : 0.9); cairo_fill(cr);
        est_ret(cr, x + 0.5, yy + 0.5, gw - 1, gh - 1, 14); est_cor(cr, item_on[i] ? T.destaque : T.texto2, item_on[i] ? 1 : 0.35); cairo_set_line_width(cr, 1.5); cairo_stroke(cr);
        /* caixinha */
        double cx = x + 14, cy = yy + gh / 2 - 11;
        est_ret(cr, cx, cy, 22, 22, 6); est_cor(cr, item_on[i] ? "#ffffff" : T.texto2, item_on[i] ? 1 : 0.6); cairo_set_line_width(cr, 2); cairo_stroke(cr);
        if (item_on[i]) { cairo_set_line_width(cr, 3); cairo_move_to(cr, cx + 5, cy + 11); cairo_line_to(cr, cx + 9.5, cy + 16); cairo_line_to(cr, cx + 17, cy + 6); cairo_stroke(cr); }
        est_cor(cr, item_on[i] ? "#ffffff" : T.texto, 1); est_texto(cr, _(ITEM_ROT[i]), x + 46, yy + gh / 2 + 6, 15, item_on[i], 0, gw - 54);
        zona(x, yy, gw, gh, 10 + i);
    }
    y += 3 * (gh + 8) + 4;
    est_cor(cr, T.texto2, 1);
    est_texto(cr, item_on[8] ? _("\"Outros pessoais\" = o resto da pasta Início (ajustes dos apps, e-mail, arquivos soltos).")
                             : _("Senhas de NAS, VPN e Ponte não entram no backup."), m + 4, y + 10, 11.5, 0, 0, W - 2 * m);
    if (ultimo[0]) { est_cor(cr, T.texto, 1); est_texto(cr, ultimo, m + 4, y + 32, 13.5, 1, 0, W - 2 * m); }
    /* ações */
    double bh = 60, by = H - bh - 34, bw = (W - 3 * m) * 0.62;
    if (acao) { est_botao(cr, m, by, W - 2 * m, bh, acao == A_ENVIAR ? _("Fazendo o backup…") : acao == A_RESTAURAR ? _("Restaurando…") : _("Aguarde…"), T.texto2, 18); }
    else {
        est_botao(cr, m, by, bw, bh, _("Fazer backup agora"), T.ok, 18); zona(m, by, bw, bh, 2);
        est_botao(cr, 2 * m + bw, by, W - 3 * m - bw, bh, _("Restaurar…"), T.destaque, 17); zona(2 * m + bw, by, W - 3 * m - bw, bh, 3);
    }
    linha_msg(H - 12);
}
static void caixa(double x, double y, double w, double h, int f) {
    est_cartao(cr, x, y, w, h, 0);
    if (foco == f) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 3); est_ret(cr, x + 1.5, y + 1.5, w - 3, h - 3, 13); cairo_stroke(cr); }
    char mostra[240];
    if (f == F_SENHA && !est_ver_senha) { size_t n = strlen(campo_v[f]); mostra[0] = 0; for (size_t k = 0; k < n && k < 40; k++) strcat(mostra, "•"); }
    else snprintf(mostra, sizeof mostra, "%s", campo_v[f]);
    if (!mostra[0] && foco != f) {
        const char *ph = "";
        switch (f) {
        case F_SERV: ph = tipo_ed == TP_SFTP ? _("ex.: 192.168.0.10 ou servidor:2222") : _("ex.: 192.168.0.10 ou \\\\servidor"); break;
        case F_PASTA: ph = tipo_ed == TP_ARQ ? _("ex.: Dados/Backups/tablet") : tipo_ed == TP_SMB ? _("compartilhamento/caminho, ex.: Dados/Backups/tablet") : _("ex.: Backups/tablet ou /srv/backups"); break;
        case F_USU: ph = _("usuário no NAS"); break;
        case F_SENHA: ph = tem_senha ? _("(guardada; deixe vazio para manter)") : (tipo_ed == TP_SFTP ? _("senha ou frase da chave") : _("senha")); break;
        case F_DOM: ph = _("opcional (rede com AD)"); break;
        case F_CHAVE: ph = _("opcional: arquivo da chave (ex.: /mnt/sd/.ssh/id_ed25519)"); break;
        case F_URL: ph = _("ex.: http://192.168.0.10:8088/backup/tablet"); break;
        }
        est_cor(cr, T.texto2, 0.7); est_texto(cr, ph, x + 14, y + h / 2 + 6, 14, 0, 0, w - 28);
    } else {
        if (foco == f) est_mt_campo(cr, mostra, NULL, x + 14, y + h / 2 + 6, 16, w - 40, y + 10, h - 20);   /* seleção (Selecionar 2.1) */
        est_cor(cr, T.texto, 1); double lw = est_texto(cr, mostra, x + 14, y + h / 2 + 6, 16, 0, 0, w - 40);
        if (foco == f) { est_cor(cr, T.destaque, 1); cairo_rectangle(cr, x + 16 + lw, y + 12, 2, h - 24); cairo_fill(cr); }
    }
    zona(x, y, w, h, 20 + f);
    if (f == F_SENHA) { cairo_new_path(cr); est_olho(cr, x + w - h, y + 4, h - 8); zona(x + w - h, y, h, h, 50); }
}
static void desenha_destino(void) {
    double m = 14, y = m;
    if (foco >= 0) {   /* editando: só o campo, no alto (o teclado cobre a metade de baixo) */
        est_cor(cr, T.texto2, 1); est_texto(cr, _(F_ROT[foco]), m, 26, 14, 1, 0, W);
        caixa(m, 36, W - 2 * m, 58, foco);
        const int *cs = CAMPOS[tipo_ed]; int ult = 0; for (int k = 0; cs[k] >= 0; k++) ult = cs[k];
        double bw = (W - 3 * m) / 2;
        est_botao(cr, m, 106, bw, 52, foco == ult ? _("Pronto") : _("Próximo"), T.destaque, 16); zona(m, 106, bw, 52, 30);
        est_botao(cr, 2 * m + bw, 106, bw, 52, _("Testar e salvar"), T.ok, 16); zona(2 * m + bw, 106, bw, 52, 31);
        est_mt_desenha(cr, W, H); return;
    }
    /* tipo */
    double pw = (W - 2 * m - 3 * 8) / 4.0;
    for (int i = 0; i < NTP; i++) {
        double x = m + i * (pw + 8);
        est_pilula(cr, x, y, pw, 46, _(TP_ROT[i]), T.destaque, tipo_ed != i, 14); zona(x, y - 4, pw, 54, 40 + i);
    }
    y += 58;
    if (tipo_ed == TP_ARQ) {
        est_cor(cr, T.texto2, 1);
        char dica[260]; snprintf(dica, sizeof dica, pastas_nas[0] ? _("Usa o NAS configurado no app Arquivos. Pastas conectadas: %s") :
                                 _("Usa o NAS configurado no app Arquivos (Arquivos → NAS). Nenhuma pasta conectada agora."), pastas_nas);
        est_texto(cr, dica, m + 4, y + 12, 12.5, 0, 0, W - 2 * m); y += 24;
        if (npn) {   /* tocar numa pasta preenche "<pasta>/Backups/<nome do tablet>" */
            double x = m + 104;
            for (int i = 0; i < npn; i++) { double bw = 150; est_pilula(cr, x, y, bw, 44, pn[i], T.ok, 1, 14); zona(x, y - 4, bw, 52, 80 + i); x += bw + 10; }
            y += 56;
        }
    }
    const int *cs = CAMPOS[tipo_ed]; double lw = 104;
    for (int k = 0; cs[k] >= 0; k++) {
        est_cor(cr, T.texto2, 1); est_texto(cr, _(F_ROT[cs[k]]), m + 4, y + 29, 14, 1, 0, lw - 8);
        caixa(m + lw, y, W - 2 * m - lw, 48, cs[k]); y += 54;
    }
    double bh = 58, by = H - bh - 34, bw = (W - 3 * m) * 0.62;
    if (acao) est_botao(cr, m, by, W - 2 * m, bh, _("Testando a conexão…"), T.texto2, 17);
    else {
        est_botao(cr, m, by, bw, bh, _("Testar e salvar"), T.ok, 18); zona(m, by, bw, bh, 31);
        est_botao(cr, 2 * m + bw, by, W - 3 * m - bw, bh, _("Voltar"), T.texto2, 17); zona(2 * m + bw, by, W - 3 * m - bw, bh, 32);
    }
    linha_msg(H - 12);
    est_mt_desenha(cr, W, H);
}
static void desenha_lista(void) {
    double m = 14, y = m;
    est_cor(cr, T.texto, 1); est_texto(cr, _("Restaurar um backup"), m + 4, y + 22, 19, 1, 0, W);
    est_cor(cr, T.texto2, 1); est_texto(cr, _("Mais novo primeiro. Tocar escolhe; você confirma antes."), m + 4, y + 44, 12.5, 0, 0, W);
    y += 58;
    double bh = 56, by = H - bh - 34;
    int cabe = (int)((by - y - 6) / 54); if (cabe > nbk) cabe = nbk;
    if (acao == A_LISTAR) { est_cor(cr, T.texto2, 1); est_texto(cr, _("Procurando backups no destino…"), m + 4, y + 30, 15, 0, 0, W); }
    for (int i = 0; i < cabe; i++) {
        est_cartao(cr, m, y, W - 2 * m, 48, bk_conf == i);
        char dt[40]; data_do_nome(bk_nome[i], dt, sizeof dt);
        est_cor(cr, T.texto, 1); est_texto(cr, dt, m + 16, y + 30, 16, 1, 0, 300);
        char t[40]; if (bk_tam[i] >= 1048576) snprintf(t, sizeof t, "%.1f MB", bk_tam[i] / 1048576.0); else snprintf(t, sizeof t, "%.0f KB", bk_tam[i] / 1024.0);
        est_cor(cr, T.texto2, 1); est_texto(cr, t, W - m - 16, y + 30, 14, 0, 2, 200);
        if (i == 0) { est_cor(cr, T.ok, 1); est_texto(cr, _("mais recente"), m + 230, y + 30, 12, 1, 0, 160); }
        zona(m, y, W - 2 * m, 48, 60 + i); y += 54;
    }
    if (acao == A_RESTAURAR) est_botao(cr, m, by, W - 2 * m, bh, _("Restaurando…"), T.texto2, 17);
    else { est_botao(cr, m, by, W - 2 * m, bh, _("Voltar"), T.texto2, 17); zona(m, by, W - 2 * m, bh, 32); }
    linha_msg(H - 12);
    if (bk_conf >= 0 && !acao) {   /* confirmação */
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.55); cairo_fill(cr);
        double cw = 560, ch = 230, cx = (W - cw) / 2, cy = (H - ch) / 2;
        est_cartao(cr, cx, cy, cw, ch, 0);
        char dt[40], q[120]; data_do_nome(bk_nome[bk_conf], dt, sizeof dt); snprintf(q, sizeof q, _("Restaurar o backup de %s?"), dt);
        est_cor(cr, T.texto, 1); est_texto(cr, q, cx + 22, cy + 42, 18, 1, 0, cw - 44);
        est_cor(cr, T.texto2, 1);
        est_texto(cr, _("Os arquivos e ajustes do backup substituem os atuais."), cx + 22, cy + 76, 13.5, 0, 0, cw - 44);
        est_texto(cr, _("Apps da lista que faltarem são reinstalados pela Loja."), cx + 22, cy + 98, 13.5, 0, 0, cw - 44);
        double bw = (cw - 3 * 18) / 2, yb = cy + ch - 78;
        est_botao(cr, cx + 18, yb, bw, 58, _("Restaurar"), T.perigo, 17); zona(cx + 18, yb, bw, 58, 70);
        est_botao(cr, cx + 36 + bw, yb, bw, 58, _("Cancelar"), T.texto2, 17); zona(cx + 36 + bw, yb, bw, 58, 71);
    }
}
static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Backup no NAS"), "backup-nas");   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    if (tela == T_DEST) desenha_destino(); else if (tela == T_LISTA) desenha_lista(); else desenha_principal();
    cairo_pop_group_to_source(cr); cairo_paint(cr); flush();
}
static void abre_destino(void) { tela = T_DEST; tipo_ed = tipo; msg[0] = 0; le_pastas_nas(); memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]); }
static void toque(int z) {
    if (est_mt.aberto) { if (foco >= 0) est_mt_toque(z, d, win, campo_v[foco], sizeof campo_v[0]); else est_mt.aberto = 0; return; }
    if (tela == T_LISTA && bk_conf >= 0) {
        if (z == 70) { char c[120]; snprintf(c, sizeof c, "restaurar '%s'", bk_nome[bk_conf]); bk_conf = -1; roda(A_RESTAURAR, c); }
        else if (z == 71) bk_conf = -1;
        return;
    }
    if (z == 50) { est_ver_senha = !est_ver_senha; return; }
    if (z >= 20 && z < 20 + NF) { if (foco != z - 20) est_mt.tudo = 0; foca(z - 20); return; }
    if (z >= 10 && z < 10 + NI && !acao) { item_on[z - 10] = !item_on[z - 10]; grava_itens(); return; }
    if (z >= 40 && z < 40 + NTP) { tipo_ed = z - 40; foca(-1); msg[0] = 0; if (tipo_ed == TP_ARQ) le_pastas_nas(); return; }
    if (z >= 60 && z < 60 + NB && !acao) { bk_conf = z - 60; return; }
    if (z >= 80 && z < 80 + npn) { char h[64] = "tablet"; gethostname(h, sizeof h); h[sizeof h - 1] = 0;
        snprintf(campo_v[F_PASTA], sizeof campo_v[F_PASTA], "%s/Backups/%s", pn[z - 80], h); return; }
    switch (z) {
    case 1: if (!acao) abre_destino(); break;
    case 2: if (!acao) {
                int algum = 0; for (int i = 0; i < NI; i++) algum |= item_on[i];
                if (!algum) { snprintf(msg, sizeof msg, _("Marque ao menos um item em \"O que copiar\".")); msg_erro = 1; break; }
                roda(A_ENVIAR, "enviar"); }
            break;
    case 3: if (!acao) { tela = T_LISTA; nbk = 0; bk_conf = -1; roda(A_LISTAR, "listar"); } break;
    case 30: { const int *cs = CAMPOS[tipo_ed]; int k = 0; while (cs[k] >= 0 && cs[k] != foco) k++;
               foca(cs[k] >= 0 && cs[k + 1] >= 0 ? cs[k + 1] : -1); break; }
    case 31: if (!acao) salva_destino(); break;
    case 32: if (!acao) { foca(-1); tela = T_PRINC; msg[0] = 0; memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]); carrega(); } break;
    default: if (foco >= 0) foca(-1);
    }
}
static void le_filho(void) {
    int k = read(fd_filho, saida + nsai, sizeof saida - 1 - nsai);
    if (k > 0) { nsai += k; saida[nsai] = 0; snprintf(progresso, sizeof progresso, "%s", ultima_linha());
                 if (nsai > (int)sizeof saida - 200) { memmove(saida, saida + 1024, nsai - 1024); nsai -= 1024; } }
    else if (k == 0) fim_filho();
}
int main(void) {
    const char *png = getenv("BACKUP_PNG");   /* prévia no PC */
    if (png) {
        tema_carrega(); idioma_inicia("backup-nas"); W = 800; H = 451; sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        int t = getenv("BACKUP_TELA") ? atoi(getenv("BACKUP_TELA")) : 0;
        tipo = TP_SMB; snprintf(campo_v[F_SERV], 200, "nas.local"); snprintf(campo_v[F_PASTA], 200, "Dados/Backups/meu-tablet");
        snprintf(campo_v[F_USU], 200, "brisa"); tem_senha = 1; snprintf(pastas_nas, sizeof pastas_nas, "Dados, Fotos"); npn = 2; snprintf(pn[0], 40, "Dados"); snprintf(pn[1], 40, "Fotos");
        for (int i = 0; i < NI; i++) item_on[i] = i < 4 || i == 8;
        snprintf(ultimo, sizeof ultimo, _("Último backup: %s %s  ·  %.1f MB"), "15/12/2026", "14:57", 12.4);
        if (t == 1) { tela = T_DEST; tipo_ed = TP_SMB; }
        if (t == 2) { tela = T_LISTA; nbk = 3; snprintf(bk_nome[0], 40, "backup-20261215-1457.tar.gz"); bk_tam[0] = 13002342;
                      snprintf(bk_nome[1], 40, "backup-20261208-0930.tar.gz"); bk_tam[1] = 11800000; snprintf(bk_nome[2], 40, "backup-20261128-1712.tar.gz"); bk_tam[2] = 812000;
                      if (getenv("BACKUP_CONF_PNG")) bk_conf = 1; }
        if (t == 3) { acao = A_ENVIAR; snprintf(progresso, sizeof progresso, "%s", _("Compactando e enviando...")); }
        if (t == 4) { tela = T_DEST; tipo_ed = TP_ARQ; snprintf(campo_v[F_PASTA], 200, "Dados/Backups/meu-tablet"); }
        desenha(); cairo_surface_write_to_png(sup, png); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    if (est_ja_aberto(d, "backup-nas")) return 0;
    idioma_inicia("backup-nas");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Backup no NAS"), "backup-nas");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    carrega();
    if (tipo == TP_ARQ && !campo_v[F_PASTA][0] && tipo != TP_DAV) snprintf(msg, sizeof msg, _("Primeiro, toque em \"Alterar\" e escolha onde guardar os backups."));
    int alvo = -1; XEvent e;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); int mx = ConnectionNumber(d);
            if (fd_filho >= 0) { FD_SET(fd_filho, &fs); if (fd_filho > mx) mx = fd_filho; }
            struct timeval tv = {5, 0};
            int r = select(mx + 1, &fs, NULL, NULL, &tv);
            if (fd_filho >= 0 && r > 0 && FD_ISSET(fd_filho, &fs)) { le_filho(); desenha(); }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress) {
            char b[16] = ""; KeySym k; int n = XLookupString(&e.xkey, b, sizeof b - 1, &k, NULL);
            if (k == XK_Escape) foca(-1);
            else if (foco >= 0) {
                char *v = campo_v[foco]; size_t l = strlen(v);
                if (est_tecla_colar(&e.xkey)) est_mt_cola(d, win, v, sizeof campo_v[0]);
                else if (k == XK_BackSpace && est_mt_substitui(v)) { }
                else if (k == XK_BackSpace) { while (l && (v[l - 1] & 0xC0) == 0x80) v[--l] = 0; if (l) v[--l] = 0; }
                else if (k == XK_Return || k == XK_KP_Enter || k == XK_Tab) toque(30);
                else if (n > 0 && (unsigned char)b[0] >= 32 && l + n < sizeof campo_v[0] - 1) { if (est_mt_substitui(v)) l = strlen(v); memcpy(v + l, b, n); v[l + n] = 0; }
            }
            desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar num campo: Copiar/Colar/Selecionar tudo */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (!est_mt.aberto && z >= 20 && z < 20 + NF) { if (foco != z - 20) { est_mt.tudo = 0; foca(z - 20); desenha(); }
                est_mt_abre(e.xbutton.x, e.xbutton.y, foco == F_SENHA); desenha(); alvo = -2; }
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            if (est_mt_aperta(e.xbutton.x, e.xbutton.y)) { alvo = -2; continue; }   /* arrastou uma alça da seleção */
            alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d);
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo == -2) { alvo = -1; continue; }
            if (z == alvo || (est_mt.aberto && alvo != z)) toque(z); desenha();
        }
    }
    memset(campo_v[F_SENHA], 0, sizeof campo_v[F_SENHA]);
    if (foco >= 0) teclado("esconder");
    if (filho) { /* backup em andamento: continua sozinho (setsid); a próxima abertura mostra o resultado em "Último backup" */ }
    return 0;
}
