/*
 * backup-nas-teste — teste automático do Brisa Backup 3.0 (23/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, sem ninguém tocando:   DISPLAY=:0 backup-nas-teste
 * (no PC: Xvfb + matchbox, TOQUE=xtest). Tudo numa área só do teste em /tmp/backup-nas-teste: cartão falso (sd/), destino
 * local (destino/, BACKUP_TESTE_DIR do motor), arquivos de trabalho (run/, BACKUP_TMP) e central de avisos falsa
 * (BACKUP_AVISO): nada do /mnt/sd nem do NAS é tocado.
 * Passos: abre, alvos ≥ 44 px, tamanhos medidos, marcar item, agenda liga/desliga (serviço), backup com progresso e aviso,
 * fechar o app no meio (o backup continua e o app reabre acompanhando), Cancelar (sem .parcial), restaurar (Cancelar da
 * confirmação e restaurar de verdade), falha (aviso de alerta), agenda vencida (o serviço faz sozinho), motivos da agenda
 * (em dia, bateria), destino (WebDAV, campo, teclado, Voltar sem gravar), instância única, repouso (CPU/forks/RAM),
 * SIGTERM, retrato.
 * Variáveis: BACKUP_BIN (app; padrão "backup-nas"), BACKUP_MOTOR (padrão "backup-nas-motor"), BACKUP_TESTE_MB (tamanho do
 * arquivo grande, padrão 12), RETRATO=0 (pula o giro). Relatório: /tmp/backup-nas-teste.txt; capturas em /tmp/backup-nas-teste/.
 */
#include "teste-toque.h"

static char BIN[300], MOTORB[300], SDD[300], DEST[300], RUND[300], AVISOS[300], AVF[300];
static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) { tt_anota("   (zona %d não existe)\n", id); return 0; } tt_toque(x, y); return 1; }
static char *em(const char *base, const char *nome) { static char p[4][600]; static int k; k = (k + 1) % 4; snprintf(p[k], sizeof p[0], "%s/%s", base, nome); return p[k]; }
static void escreve(const char *arq, const char *txt) { FILE *f = fopen(arq, "w"); if (f) { fputs(txt, f); fclose(f); } }
static void mkdirp(const char *p) { char b[600]; snprintf(b, sizeof b, "%s", p); for (char *s = b + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(b, 0755); *s = '/'; } mkdir(b, 0755); }
static int conf_tem(const char *linha) { char *b = tt_le_arq(em(SDD, "backup.conf")); int r = b && strstr(b, linha); free(b); return r; }
static int avisos_tem(const char *s) { char *b = tt_le_arq(AVISOS); int r = b && strstr(b, s); free(b); return r; }
static int conta_bk(void) { return tt_conta_arquivos(DEST, ".tar.gz"); }
/* backup novo no destino (gravado depois de t; o nome só tem o minuto: dois no mesmo minuto se sobrepõem) */
static int bk_novo(time_t t) {
    int n = 0; DIR *dd = opendir(DEST); struct dirent *e; struct stat st;
    while (dd && (e = readdir(dd))) { size_t l = strlen(e->d_name); if (l > 7 && !strcmp(e->d_name + l - 7, ".tar.gz") && !stat(em(DEST, e->d_name), &st) && st.st_mtime >= t) n++; }
    if (dd) closedir(dd);
    return n;
}
/* processos filhos do app (o repouso não pode criar nenhum) */
static int filhos(pid_t pai, int *vistos, int nv) {
    DIR *dd = opendir("/proc"); struct dirent *e;
    while (dd && (e = readdir(dd))) { int p = atoi(e->d_name); if (p <= 0) continue; char a[64], b[512]; snprintf(a, sizeof a, "/proc/%d/stat", p);
        FILE *f = fopen(a, "r"); if (!f) continue; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
        char *r = strrchr(b, ')'); int pp = 0; if (r) sscanf(r + 2, "%*c %d", &pp);
        if (pp == pai) { int ja = 0; for (int i = 0; i < nv; i++) if (vistos[i] == p) ja = 1; if (!ja && nv < 64) vistos[nv++] = p; } }
    if (dd) closedir(dd);
    return nv;
}
static int conta_parcial(void) { return tt_conta_arquivos(DEST, ".parcial"); }
static void estado_arq(char *o, size_t n) { char *b = tt_le_arq(em(SDD, "backup.estado")); o[0] = 0; if (b) { char *r = strstr(b, "resultado="); if (r) sscanf(r + 10, "%31s", o); } free(b); }
static char *env_de(const char *k, const char *v) { char *s = malloc(strlen(k) + strlen(v) + 2); sprintf(s, "%s=%s", k, v); return s; }
static char **ambiente(void) {
    static char *e[16]; int n = 0;
    e[n++] = env_de("BACKUP_SD", SDD); e[n++] = env_de("BACKUP_CONF", em(SDD, "backup.conf")); e[n++] = env_de("BACKUP_TESTE_DIR", DEST);
    e[n++] = env_de("BACKUP_TMP", RUND); e[n++] = env_de("BACKUP_AVISO", AVF); e[n++] = env_de("BACKUP_MOTOR", MOTORB);
    e[n++] = env_de("BACKUP_BIN", BIN); e[n++] = env_de("BACKUP_ESTADO", tt_estado); e[n++] = env_de("BACKUP_AGENDA_ESPERA", "2");
    e[n++] = env_de("BACKUP_AGENDA_PASSO", "3"); e[n++] = env_de("ESTACAO_IDIOMA", "pt"); e[n] = NULL; return e;
}
static pid_t abre(void) {
    char *argv[] = {BIN, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, ambiente()); tt_app = p; tt_classe = "backup-nas";
    if (!tt_espera("tela", "principal", 10000)) return p;
    tt_ms(700); return p;
}
/* espera o backup em andamento acabar (estado != andamento), anotando o maior progresso visto */
static long max_total, max_feitos; static int viu_bg;
static int espera_fim(int ms) {
    double fim = tt_agora() + ms / 1000.0; int saiu = 0;
    while (tt_agora() < fim) {
        tt_est_le_bruto();
        if (tt_est_int("bg") > 0) { viu_bg = 1; long t = atol(tt_est("bg_total")), f = atol(tt_est("bg_feitos")); if (t > max_total) max_total = t; if (f > max_feitos) max_feitos = f; }
        else if (viu_bg && strcmp(tt_est("estado"), "andamento")) { saiu = 1; break; }
        tt_ms(100);
    }
    tt_est_le(); return saiu;
}
static int espera_bg(int ms) {   /* começou? */
    double fim = tt_agora() + ms / 1000.0;
    while (tt_agora() < fim) { tt_est_le_bruto(); if (tt_est_int("bg") > 0) { viu_bg = 1; return 1; } tt_ms(50); }
    return 0;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_est_int("W") + 2 || cy + h / 2 > tt_est_int("H") + 2;
        if (w < 43.5 || h < 43.5 || fora) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}
static int agenda_pid(void) { char *b = tt_le_arq(em(RUND, "backup-nas-agenda.lock")); int p = b ? atoi(b) : 0; free(b); return p > 0 && kill(p, 0) == 0 ? p : 0; }
static void cria_dados(void) {
    tt_rm_rf(SDD); tt_rm_rf(DEST); tt_rm_rf(RUND);
    mkdirp(em(SDD, "root/Documentos/muitos")); mkdirp(em(SDD, "root/Imagens")); mkdirp(em(SDD, "root/Notas")); mkdirp(em(SDD, "loja/instalados")); mkdirp(DEST); mkdirp(RUND);
    escreve(em(SDD, "root/Documentos/a.txt"), "original\n"); escreve(em(SDD, "root/Notas/n.txt"), "nota\n"); escreve(em(SDD, "wpa.conf"), "network={}\n");
    escreve(em(SDD, "estacao.conf"), "tema=claro\n"); escreve(em(SDD, "loja/instalados/exemplo.lista"), "usr/bin/exemplo\n");
    for (int i = 0; i < 400; i++) { char n[64]; snprintf(n, sizeof n, "root/Documentos/muitos/f%03d.txt", i); escreve(em(SDD, n), "conteúdo de teste do backup\n"); }
    int mb = getenv("BACKUP_TESTE_MB") ? atoi(getenv("BACKUP_TESTE_MB")) : 12;
    { int in = open("/dev/urandom", O_RDONLY), out = open(em(SDD, "root/Imagens/grande.bin"), O_WRONLY | O_CREAT | O_TRUNC, 0644); static char b[65536];
      for (int i = 0; in >= 0 && out >= 0 && i < mb * 16; i++) { if (read(in, b, sizeof b) != sizeof b) break; if (write(out, b, sizeof b) < 0) break; }
      if (in >= 0) close(in);
      if (out >= 0) close(out); }
    escreve(em(SDD, "backup.conf"), "TIPO='arquivos'\nPASTA='Teste/Backups'\nITENS='config wifi apps documentos pessoal'\nAGENDA='desligado'\n");
    chmod(em(SDD, "backup.conf"), 0600);
    escreve(AVF, ""); { FILE *f = fopen(AVF, "w"); if (f) { fprintf(f, "#!/bin/sh\necho \"$*\" >> '%s'\n", AVISOS); fclose(f); } } chmod(AVF, 0755);
    unlink(AVISOS);
}
static void roda(void) {
    char det[600], r[32];
    cria_dados();
    /* B1 */
    app = abre(); tt_est_le();
    tt_passo("B1", "abre na tela principal, estado \"nenhum backup\"", !strcmp(tt_est("tela"), "principal") && !strcmp(tt_est("estado"), "nenhum"), "tela=%s estado=%s", tt_est("tela"), tt_est("estado"));
    tt_png("principal");
    /* B2 */
    int rr = alvos_pequenos(det, sizeof det);
    tt_passo("B2", "alvos de toque ≥ 44 px e dentro da janela", rr == 0, "%s", det);
    /* B3 tamanhos */
    double t0 = tt_agora(); int okt = 0;
    while (tt_agora() - t0 < 20) { tt_est_le_bruto(); if (tt_est_int("tam_pendente") == 0 && atol(tt_est("kb_documentos")) > 0) { okt = 1; break; } tt_ms(200); }
    tt_est_le();
    tt_passo("B3", "mede o tamanho de cada item (documentos, imagens)", okt && atol(tt_est("kb_imagens")) > 1000, "documentos=%s KB imagens=%s KB em %.1f s", tt_est("kb_documentos"), tt_est("kb_imagens"), tt_agora() - t0);
    tt_calibra(tt_W / 2, tt_H - 6);   /* rodapé sem zona */
    /* B4 marcar Imagens */
    toca(14); tt_ms(400); tt_est_le();
    tt_passo("B4", "tocar em Imagens marca e grava no backup.conf", strstr(tt_est("itens"), "imagens") && conf_tem("imagens"), "itens=%s", tt_est("itens"));
    /* B5 agenda (com um backup "recente": senão o serviço já faria o 1º na hora, que é o certo) */
    { char u[120]; time_t ag = time(NULL); struct tm tm; localtime_r(&ag, &tm); strftime(u, sizeof u, "backup-%Y%m%d-%H%M.tar.gz 1000 %d/%m/%Y %H:%M\n", &tm); escreve(em(SDD, "backup.ultimo"), u); }
    toca(6); tt_ms(800); tt_est_le(); int ap = 0; for (int i = 0; i < 30 && !(ap = agenda_pid()); i++) tt_ms(100);
    int ok5a = !strcmp(tt_est("agenda"), "diario") && conf_tem("AGENDA='diario'") && ap > 0;
    toca(5); tt_ms(400); int saiu = 0; for (int i = 0; i < 80; i++) { if (!agenda_pid()) { saiu = 1; break; } tt_ms(100); }
    tt_est_le();
    tt_passo("B5", "agenda Diário liga o serviço; Desligado grava e o serviço sai sozinho", ok5a && conf_tem("AGENDA='desligado'") && saiu, "diário: serviço pid %d; desligado: saiu=%d agenda=%s", ap, saiu, tt_est("agenda"));
    /* B6 backup */
    unlink(em(SDD, "backup.ultimo"));
    int n0 = conta_bk(); time_t t6 = time(NULL); max_total = max_feitos = 0; viu_bg = 0;
    double tb = tt_agora(); toca(2); int com = espera_bg(5000);
    if (com) { tt_ms(300); tt_png("progresso"); }
    int fim6 = espera_fim(180000); double dt6 = tt_agora() - tb; estado_arq(r, sizeof r);
    tt_passo("B6", "Fazer backup agora: progresso com total, arquivo no destino, estado ok", com && fim6 && bk_novo(t6) == 1 && !strcmp(r, "ok") && !strcmp(tt_est("estado"), "ok") && max_total > 400,
             "%.1f s; progresso visto %ld/%ld; arquivos %d → %d; backup.estado=%s; tela=%s", dt6, max_feitos, max_total, n0, conta_bk(), r, tt_est("estado"));
    tt_passo("B7", "aviso na central ao terminar (\"-o backup -q\")", avisos_tem("-o backup -q"), "%s", "");
    tt_png("ok");
    /* B8 fechar o app no meio: o backup continua e o app reabre acompanhando */
    int n1 = conta_bk(); time_t t8 = time(NULL); viu_bg = 0;
    toca(2); int c8 = espera_bg(5000); tt_ms(200); int ms = tt_encerra(app); app = abre(); tt_est_le_bruto();
    int acompanha = tt_est_int("bg") > 0 || bk_novo(t8) == 1;
    viu_bg = 1; int fim8 = espera_fim(180000);
    tt_passo("B8", "fechar o app no meio não para o backup; reabrir mostra o andamento", c8 && ms >= 0 && acompanha && fim8 && bk_novo(t8) == 1,
             "começou=%d SIGTERM %d ms; reaberto acompanhando=%d; arquivos %d → %d", c8, ms, acompanha, n1, conta_bk());
    /* B9 Cancelar */
    int n2 = conta_bk(); time_t t9 = time(NULL); viu_bg = 0;
    toca(2); int c9 = espera_bg(5000); tt_ms(400); tt_est_le_bruto(); int ainda = tt_est_int("bg") > 0;
    if (ainda) { tt_png("cancelar"); toca(4); }
    int fim9 = espera_fim(30000); estado_arq(r, sizeof r);
    if (ainda) tt_passo("B9", "Cancelar para o backup, sem .parcial no destino, estado cancelado", c9 && fim9 && !strcmp(r, "cancelado") && conta_parcial() == 0 && bk_novo(t9) == 0 && !strcmp(tt_est("estado"), "cancelado"),
                        "backup.estado=%s tela=%s parciais=%d arquivos %d → %d", r, tt_est("estado"), conta_parcial(), n2, conta_bk());
    else tt_pula("B9", "Cancelar", "o backup terminou antes do toque (aumente BACKUP_TESTE_MB)");
    /* B10/B11 restaurar */
    escreve(em(SDD, "root/Documentos/a.txt"), "mudado\n");
    toca(3); tt_espera("tela", "lista", 3000); int ok10 = 0; for (int i = 0; i < 100; i++) { tt_est_le_bruto(); if (tt_est_int("nbk") > 0 && tt_est_int("acao") == 0) { ok10 = 1; break; } tt_ms(100); }
    tt_est_le(); toca(60); tt_ms(300); tt_est_le(); int conf = tt_est_int("bk_conf") == 0; tt_png("confirma");
    toca(71); tt_ms(300); tt_est_le(); int cancelou = tt_est_int("bk_conf") == -1;
    char *a = tt_le_arq(em(SDD, "root/Documentos/a.txt")); int intacto = a && !strcmp(a, "mudado\n"); free(a);
    tt_passo("B10", "Restaurar: lista os backups; confirmação; Cancelar não mexe em nada", ok10 && conf && cancelou && intacto, "nbk=%s confirmação=%d cancelou=%d arquivo intacto=%d", tt_est("nbk"), conf, cancelou, intacto);
    toca(60); tt_ms(300); toca(70); viu_bg = 0; espera_bg(5000); int fim11 = espera_fim(120000);
    a = tt_le_arq(em(SDD, "root/Documentos/a.txt")); int volta = a && !strcmp(a, "original\n"); free(a);
    tt_passo("B11", "Restaurar de verdade devolve o arquivo e avisa na central", fim11 && volta && !strcmp(tt_est("tela"), "principal") && avisos_tem("restaurado"), "voltou=%d tela=%s msg=%s", volta, tt_est("tela"), tt_est("msg"));
    /* B12 falha: o destino vira um arquivo */
    char bak[620]; snprintf(bak, sizeof bak, "%s.bak", DEST); rename(DEST, bak); escreve(DEST, "não é pasta\n"); unlink(AVISOS);
    viu_bg = 0; toca(2); espera_bg(5000); int fim12 = espera_fim(60000); estado_arq(r, sizeof r);
    tt_passo("B12", "destino com problema: estado \"falhou\" e aviso de alerta (-a)", fim12 && !strcmp(r, "falha") && !strcmp(tt_est("estado"), "falha") && avisos_tem("-a"), "backup.estado=%s tela=%s msg=%s", r, tt_est("estado"), tt_est("msg"));
    tt_png("falha");
    unlink(DEST); rename(bak, DEST);
    /* B13 agenda vencida: o serviço faz sozinho (passo de 3 s no teste) */
    escreve(em(SDD, "backup.ultimo"), "backup-20200101-0000.tar.gz 1000 01/01/2020 00:00\n"); unlink(em(SDD, "backup.estado"));
    int n3 = conta_bk(); time_t t13 = time(NULL); toca(6); viu_bg = 0;
    int c13 = espera_bg(20000); int fim13 = c13 && espera_fim(180000);
    char *eb = tt_le_arq(em(SDD, "backup.estado")); int origem = eb && strstr(eb, "origem=agenda") && strstr(eb, "resultado=ok"); free(eb);
    tt_passo("B13", "agenda Diário com backup vencido: o serviço faz o backup sozinho (origem=agenda)", c13 && fim13 && origem && bk_novo(t13) == 1, "começou=%d fim=%d origem ok=%d arquivos %d → %d", c13, fim13, origem, n3, conta_bk());
    /* B14 motivos da agenda (--uma-vez, sem lançar): para o serviço antes (ele seguraria a trava e poderia lançar) */
    { int p = agenda_pid(); if (p) { kill(p, SIGTERM); for (int i = 0; i < 50 && agenda_pid(); i++) tt_ms(100); } }
    char cmd[1600], *saida;
    snprintf(cmd, sizeof cmd, "BACKUP_SD='%s' BACKUP_CONF='%s/backup.conf' BACKUP_TESTE_DIR='%s' BACKUP_TMP='%s' BACKUP_MOTOR='%s' BACKUP_AVISO='%s' '%s' --agenda --uma-vez > '%s/agenda.txt' 2>&1",
             SDD, SDD, DEST, RUND, MOTORB, AVF, BIN, tt_dir);
    tt_roda_limpo(cmd); saida = tt_le_arq(em(tt_dir, "agenda.txt")); int emdia = saida && strstr(saida, "em dia"); tt_anota("   agenda: %s", saida ? saida : "(nada)\n"); free(saida);
    escreve(em(SDD, "backup.ultimo"), "backup-20200101-0000.tar.gz 1000 01/01/2020 00:00\n"); unlink(em(SDD, "backup.estado"));
    snprintf(cmd, sizeof cmd, "BACKUP_BATERIA=10 BACKUP_SD='%s' BACKUP_CONF='%s/backup.conf' BACKUP_TESTE_DIR='%s' BACKUP_TMP='%s/b14' BACKUP_MOTOR='%s' BACKUP_AVISO='%s' '%s' --agenda --uma-vez > '%s/agenda2.txt' 2>&1",
             SDD, SDD, DEST, RUND, MOTORB, AVF, BIN, tt_dir);
    mkdirp(em(RUND, "b14")); time_t t14 = time(NULL); tt_roda_limpo(cmd); saida = tt_le_arq(em(tt_dir, "agenda2.txt")); int bat = saida && strstr(saida, "bateria 10%"); tt_anota("   agenda: %s", saida ? saida : "(nada)\n"); free(saida);
    tt_passo("B14", "agenda espera quando em dia e com bateria < 30%", emdia && bat && bk_novo(t14) == 0, "em dia=%d bateria=%d", emdia, bat);
    toca(5); tt_ms(500);
    /* B15 destino */
    toca(1); tt_espera("tela", "destino", 3000); tt_png("destino");
    toca(43); tt_ms(300); tt_est_le(); int dav = !strcmp(tt_est("tipo_ed"), "webdav");
    toca(26); tt_ms(600); tt_est_le(); int foco = tt_est_int("foco") == 6;
    tt_digita("http://exemplo"); tt_ms(300); tt_png("campo");
    tt_tecla_ks(XK_Escape, 0); tt_ms(600); tt_est_le(); int solto = tt_est_int("foco") == -1;
    int rr2 = alvos_pequenos(det, sizeof det);
    toca(32); tt_espera("tela", "principal", 3000);
    tt_passo("B15", "Destino: WebDAV, campo com teclado, Esc, ‹ Backup volta sem gravar", dav && foco && solto && !strcmp(tt_est("tela"), "principal") && conf_tem("TIPO='arquivos'") && !conf_tem("exemplo") && rr2 == 0,
             "webdav=%d foco=%d esc=%d tela=%s alvos:%s", dav, foco, solto, tt_est("tela"), det);
    /* B16 instância única */
    char *argv[] = {BIN, NULL}; pid_t p2 = tt_lanca(argv, ambiente()); int saiu2 = 0; for (int i = 0; i < 60; i++) { if (waitpid(p2, NULL, WNOHANG) == p2) { saiu2 = 1; break; } tt_ms(100); }
    if (!saiu2) { kill(p2, SIGKILL); waitpid(p2, NULL, 0); }
    Window jw[4]; int nj = tt_janelas_classe("backup-nas", jw, 4);
    tt_passo("B16", "instância única: abrir de novo não cria outra janela", saiu2 && nj == 1, "segunda saiu=%d janelas=%d", saiu2, nj);
    /* B17 repouso */
    tt_ms(2500); long c0 = tt_cpu_ticks(app); int vistos[64], nv = 0; double tf = tt_agora() + 10;
    while (tt_agora() < tf) { nv = filhos(app, vistos, nv); tt_ms(100); }
    long c1 = tt_cpu_ticks(app), rss = tt_rss_kb(app);
    tt_passo("B17", "repouso: CPU ≤ 3 tiques em 10 s, sem criar processos", c1 - c0 <= 3 && nv == 0, "%ld tiques, %d processos filhos vistos, RSS %ld KB", c1 - c0, nv, rss);
    /* B18 SIGTERM */
    int ms2 = tt_encerra(app); app = 0;
    tt_passo("B18", "SIGTERM fecha em menos de 1 s", ms2 >= 0 && ms2 < 1000, "%d ms", ms2);
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    if (tt_W < tt_H) { tt_pula("R1", "retrato (giro)", "a tela já está em retrato: a rodada inteira acima já foi em retrato"); return; }
    if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela (rode a rodada num Xvfb 480x800)"); return; }
    char antes[32] = "normal"; { tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null"); FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); } }
    tt_roda_limpo("gira-tela direita >/dev/null 2>&1"); tt_ms(4000);
    { XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height; }
    tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    app = abre(); tt_est_le(); char det[400]; int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem (≥ 44 px)", tt_W < tt_H && r == 0 && tt_est_int("W") < tt_est_int("H"), "tela %dx%d janela %sx%s%s", tt_W, tt_H, tt_est("W"), tt_est("H"), det);
    tt_png("retrato");
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("backup-nas")) return 1;
    snprintf(BIN, sizeof BIN, "%s", getenv("BACKUP_BIN") ? getenv("BACKUP_BIN") : "backup-nas");
    snprintf(MOTORB, sizeof MOTORB, "%s", getenv("BACKUP_MOTOR") ? getenv("BACKUP_MOTOR") : "backup-nas-motor");
    snprintf(SDD, sizeof SDD, "%s/sd", tt_dir); snprintf(DEST, sizeof DEST, "%s/destino", tt_dir); snprintf(RUND, sizeof RUND, "%s/run", tt_dir);
    snprintf(AVISOS, sizeof AVISOS, "%s/avisos.txt", tt_dir); snprintf(AVF, sizeof AVF, "%s/aviso-falso", tt_dir);
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("backup-nas", ja, 4)) { tt_anota("ERRO: o Backup já está aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    { int p = agenda_pid(); if (p) kill(p, SIGTERM); }
    retrato();
    tt_rm_rf(SDD);   /* o arquivo grande no /tmp (RAM do tablet) */
    tt_rm_rf(DEST);
    return tt_resumo();
}
