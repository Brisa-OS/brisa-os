/*
 * contatos-teste — teste automático do Brisa Contatos (C15, 21/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando a tela:   DISPLAY=:0 contatos-teste
 * (no PC: num Xvfb com o matchbox; TOQUE=xtest força o ponteiro em vez do uinput).
 * Pasta só do teste (/tmp/contatos-teste/dados; nada em /root/Contatos). Gestos de verdade: criar com acentos (vCard
 * 3.0 certo), importar .vcf do celular com 2 contatos (2.1, QUOTED-PRINTABLE), busca sem acento e por telefone, ficha,
 * editar mantendo campos desconhecidos (aniversário), tocar no e-mail, Copiar número, apagar, campo à vista com o
 * teclado, colar, alvos ≥ 44 px, CPU em repouso, instância única, SIGTERM, idioma en, retrato.
 * Variáveis: CONTATOS_BIN (padrão "contatos"), RETRATO=0, ESTACAO_IDIOMAS.
 */
#include "teste-toque.h"

static char DADOS[300], BIN[300];
static pid_t app;
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static void volta_lista(void) { toca(10); }
static int toca_item(const char *nome) {
    tt_est_le(); int x, y;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z; char t[300];
        if (sscanf(l, "item %d %299[^\n]", &z, t) == 2 && !strcmp(t, nome) && tt_zona(z, &x, &y)) { tt_toque(x, y); return 1; }
    }
    return 0;
}
static char *arq(const char *nome) { static char p[600]; snprintf(p, sizeof p, "%s/%s", DADOS, nome); return p; }
static int tem_linha(const char *nome, const char *linha) { char *b = tt_le_arq(arq(nome)); int r = b && strstr(b, linha); free(b); return r; }
static pid_t abre(const char *idioma) {
    char e1[400], e2[400], e3[64] = "ESTACAO_IDIOMA=pt", e4[500];
    snprintf(e1, sizeof e1, "CONTATOS_DIR=%s", DADOS); snprintf(e2, sizeof e2, "CONTATOS_ESTADO=%s", tt_estado);
    snprintf(e4, sizeof e4, "CONTATOS_EMAIL=echo '%%s' > %s/email-aberto", tt_dir);
    if (idioma) snprintf(e3, sizeof e3, "ESTACAO_IDIOMA=%s", idioma);
    char *env[] = {e1, e2, e3, e4, NULL}; char *argv[] = {BIN, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "contatos";
    if (tt_espera("tela", "lista", 8000)) tt_ms(700);
    return p;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5 || id == 90 || id == 91) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_W + 2 || cy + h / 2 > tt_H + 2;
        int corte = (id >= 100 || (id >= 60 && id < 66)) && h >= 16;
        if (w < 44 || (h < 44 && !corte) || fora) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}
static void roda(void) {
    char det[400];
    app = abre(NULL); tt_est_le();
    tt_passo("K1", "abre na lista vazia", !strcmp(tt_est("tela"), "lista") && tt_est_int("contatos") == 0, "contatos=%s", tt_est("contatos"));
    tt_calibra(tt_W / 2, tt_H - 60);
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("K2", "alvos ≥ 44 px (lista)", r == 0, "%s", det);
    /* K3 novo */
    toca(2); tt_espera("tela", "edita", 2000);
    tt_passo("K3", "+ abre o formulário com o Nome em foco e o teclado", tt_est_int("foco") == 0 && tt_est_int("teclado") == 1, "foco=%s teclado=%s", tt_est("foco"), tt_est("teclado"));
    r = alvos_pequenos(det, sizeof det);
    tt_png("novo");
    tt_digita("Maria Conceição\n11 98888-7777\n(11) 3333-4444\nmaria@exemplo.com"); tt_est_le();
    int ok3 = !strcmp(tt_est("campo0"), "Maria Conceição") && !strcmp(tt_est("campo1"), "11 98888-7777") && !strcmp(tt_est("campo3"), "maria@exemplo.com");
    int fy = tt_est_int("foco_y"), hj = tt_est_int("H");
    tt_passo("K4", "digita nos campos (Enter vai ao próximo) e o campo fica à vista acima do teclado", ok3 && fy > 60 && fy < hj && r == 0, "nome=«%s» foco_y=%d janela H=%d%s", tt_est("campo0"), fy, hj, det);
    tt_png("preenchido");
    toca(13); tt_espera("tela", "ficha", 3000);
    int v = tem_linha("Maria Conceição.vcf", "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Maria Conceição\r\nN:Conceição;Maria;;;\r\nTEL;TYPE=CELL:11 98888-7777\r\nTEL;TYPE=VOICE:(11) 3333-4444\r\nEMAIL;TYPE=INTERNET:maria@exemplo.com\r\nEND:VCARD");
    tt_passo("K5", "Salvar grava um vCard 3.0 certo e mostra a ficha", v && !strcmp(tt_est("tela"), "ficha"), "tela=%s", tt_est("tela"));
    tt_png("ficha");
    /* K6 tocar no e-mail */
    char ea[400]; snprintf(ea, sizeof ea, "%s/email-aberto", tt_dir); unlink(ea);
    toca(22); tt_ms(800); char *em = tt_le_arq(ea);
    tt_passo("K6", "tocar no e-mail abre o app de e-mail com o endereço", em && !strncmp(em, "maria@exemplo.com", 17), "recebeu=«%s»", em ? em : "");
    free(em);
    /* K7 copiar número */
    if (XGetSelectionOwner(tt_d, XInternAtom(tt_d, "_BRISA_TEXTO", False)) != None) {
        toca(20); tt_ms(500); char cl[128]; tt_le_clip(cl, sizeof cl);
        tt_passo("K7", "Copiar põe o celular na área de transferência", !strcmp(cl, "11 98888-7777"), "área=«%s»", cl);
    } else { toca(20); tt_ms(300); tt_est_le(); tt_passo("K7", "Copiar o celular avisa \"Número copiado\"", strstr(tt_est("aviso"), "copiado") != NULL, "aviso=«%s»", tt_est("aviso")); }
    toca(10); tt_espera("tela", "lista", 2000);
    /* K8 importar .vcf do celular com 2 contatos (2.1 + QUOTED-PRINTABLE, linha dobrada, aniversário) */
    tt_encerra(app); app = 0;
    FILE *f = fopen(arq("exportado.vcf"), "w");
    fputs("BEGIN:VCARD\r\nVERSION:2.1\r\nN;CHARSET=UTF-8;ENCODING=QUOTED-PRINTABLE:Silva;Jo=C3=A3o;;;\r\nFN;CHARSET=UTF-8;ENCODING=QUOTED-PRINTABLE:Jo=C3=A3o Silva\r\n"
          "TEL;CELL:+55 21 99999-0000\r\nBDAY:1980-05-17\r\nEND:VCARD\r\n"
          "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Ana Paula\r\nTEL;TYPE=WORK:4004-1234\r\nORG:Oficina\r\n  da Ana\r\nEND:VCARD\r\n", f);
    fclose(f);
    app = abre(NULL); tt_est_le();
    char imp[400]; snprintf(imp, sizeof imp, "%s/.importados/exportado.vcf", DADOS);
    int k8 = tt_est_int("contatos") == 3 && strstr(tt_est_buf, "item 100 Ana Paula") && strstr(tt_est_buf, "item 101 João Silva") && tt_existe(imp) && !tt_existe(arq("exportado.vcf"));
    tt_passo("K8", "importa .vcf do celular (2 contatos, 2.1 com acentos codificados, linha dobrada), em ordem", k8, "contatos=%s aviso=«%s»", tt_est("contatos"), tt_est("aviso"));
    tt_png("importados");
    /* K9 busca */
    toca(1); tt_espera("foco_busca", "1", 1500); tt_digita("joao"); tt_ms(300); tt_est_le();
    int b1 = tt_est_int("visiveis") == 1 && strstr(tt_est_buf, "item 100 João Silva");
    toca(3); tt_ms(200); toca(1); tt_digita("98888"); tt_ms(300); tt_est_le();
    int b2 = tt_est_int("visiveis") == 1 && strstr(tt_est_buf, "item 100 Maria Conceição");
    tt_passo("K9", "busca sem acento (\"joao\") e pelo telefone (\"98888\")", b1 && b2, "joao=%d 98888=%d", b1, b2);
    toca(3); tt_ms(200); tt_est_le();
    /* K10 colar na busca */
    pid_t cp = tt_serve_clip_bg("Ana", 3000); tt_tecla_ks(XK_Insert, 1); waitpid(cp, NULL, 0); tt_ms(300); tt_est_le();
    tt_passo("K10", "colar (Shift+Insert) na busca", !strcmp(tt_est("busca"), "Ana") && tt_est_int("visiveis") == 1, "busca=«%s» visiveis=%s", tt_est("busca"), tt_est("visiveis"));
    toca(3); tt_ms(200);
    /* K11 editar João: muda a empresa, mantém o aniversário */
    tt_tecla_ks(XK_Escape, 0); tt_ms(300); tt_est_le();   /* sai da busca */
    tt_passo_fantasma("K6b", "a ficha de um contato", 100, 200, "tela", "lista", volta_lista, 1);   /* 23/12: est_toque_eh_clique */
    toca_item("João Silva"); tt_espera("tela", "ficha", 2000);
    char ja[400]; snprintf(ja, sizeof ja, "%s", tt_est("arquivo"));
    toca(11); tt_espera("tela", "edita", 2000); toca(64); tt_digita("Oficina do João"); toca(13); tt_espera("tela", "ficha", 3000);
    char *jb = tt_le_arq(ja);
    int k11 = jb && strstr(jb, "ORG:Oficina do João\r\n") && strstr(jb, "BDAY:1980-05-17\r\n") && strstr(jb, "TEL;TYPE=CELL:+55 21 99999-0000\r\n") && strstr(jb, "FN:João Silva\r\n");
    tt_passo("K11", "editar muda a empresa e mantém o aniversário (campo que o app não mostra)", k11, "arquivo=%s", ja);
    free(jb);
    /* K12 renomear: mudar o nome muda o arquivo */
    toca(11); tt_espera("tela", "edita", 2000); toca(60); tt_digita(" Jr"); toca(13); tt_espera("tela", "ficha", 3000);
    tt_passo("K12", "mudar o nome renomeia o arquivo", tt_existe(arq("João Silva Jr.vcf")) && !tt_existe(arq("João Silva.vcf")), "arquivo=%s", tt_est("arquivo"));
    /* K13 cancelar não grava */
    toca(11); tt_espera("tela", "edita", 2000); toca(64); tt_digita("\nrascunho"); toca(10); tt_espera("tela", "ficha", 2000);
    tt_passo("K13", "Cancelar descarta a edição", !tem_linha("João Silva Jr.vcf", "rascunho"), "%s", "");
    /* K14 apagar */
    toca(12); tt_ms(300); tt_est_le(); int dl = tt_est_int("dialogo"); toca(30); tt_espera("tela", "lista", 2000);
    char ap[400]; snprintf(ap, sizeof ap, "%s/.apagados/João Silva Jr.vcf", DADOS);
    tt_passo("K14", "Apagar pede confirmação e tira o contato (guardado em .apagados)", dl == 1 && tt_est_int("contatos") == 2 && tt_existe(ap), "contatos=%s", tt_est("contatos"));
    /* K15 rolagem e repouso */
    tt_ms(1500);
    long c1 = tt_cpu_ticks(app), f1 = tt_forks(); tt_ms(10000); long c2 = tt_cpu_ticks(app), f2 = tt_forks(); long rss = tt_rss_kb(app);
    tt_passo("K15", "repouso: CPU ~0 em 10 s, RAM baixa", c2 - c1 <= 2 && rss > 0 && rss < 16000, "CPU %ld tiques, forks do sistema +%ld, RSS %ld KB", c2 - c1, f2 - f1, rss);
    /* K16 instância única */
    Window ws[8]; int nw0 = tt_janelas_classe("contatos", ws, 8);
    char e1[400]; snprintf(e1, sizeof e1, "CONTATOS_DIR=%s", DADOS); char *env[] = {e1, NULL}; char *argv[] = {BIN, NULL};
    pid_t p2 = tt_lanca(argv, env); int saiu = 0;
    for (int i = 0; i < 60 && !saiu; i++) { if (waitpid(p2, NULL, WNOHANG) == p2) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p2);
    tt_ms(300);
    tt_passo("K16", "abrir de novo não cria 2ª janela", saiu && nw0 == 1 && tt_janelas_classe("contatos", ws, 8) == 1, "saiu=%d", saiu);
    int ms = tt_encerra(app); app = 0;
    tt_passo("K17", "SIGTERM: sai rápido", ms >= 0 && ms < 1000, "%d ms", ms);
    app = abre("en"); tt_ms(300);
    Window wn[4]; char *nome = NULL; if (tt_janelas_classe("contatos", wn, 4)) XFetchName(tt_d, wn[0], &nome);
    tt_passo("K18", "idioma en: título \"Contacts\"", nome && !strcmp(nome, "Contacts"), "título=«%s»", nome ? nome : "");
    if (nome) XFree(nome);
    tt_png("ingles");
    tt_encerra(app); app = 0;
}
static void retrato(void) {
    if (getenv("RETRATO") && !strcmp(getenv("RETRATO"), "0")) { tt_pula("R1", "retrato", "RETRATO=0"); return; }
    if (tt_W < tt_H) { tt_pula("R1", "retrato (giro)", "a tela já está em retrato"); return; }
    if (access("/usr/bin/gira-tela", X_OK)) { tt_pula("R1", "retrato", "sem gira-tela"); return; }
    char antes[32] = "normal"; { tt_roda_limpo("gira-tela atual > /tmp/gira-tela-atual 2>/dev/null"); FILE *p = fopen("/tmp/gira-tela-atual", "r"); if (p) { if (fgets(antes, sizeof antes, p)) antes[strcspn(antes, "\n")] = 0; fclose(p); } }
    tt_roda_limpo("gira-tela direita >/dev/null 2>&1"); tt_ms(4000);
    { XWindowAttributes a; XGetWindowAttributes(tt_d, tt_raiz, &a); tt_W = a.width; tt_H = a.height; }
    tt_fim_toque(); if (!getenv("TOQUE")) tt_cria_uinput();
    app = abre(NULL); tt_est_le(); char det[400]; int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem", tt_W < tt_H && r == 0, "%s", det);
    toca(2); tt_espera("tela", "edita", 2000); tt_digita("Retrato Teste\n"); toca(13); tt_espera("tela", "ficha", 3000);
    tt_passo("R2", "retrato: cria contato", tt_existe(arq("Retrato Teste.vcf")), "%s", "");
    tt_png("retrato");
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); tt_fim_toque(); _exit(2); }
int main(void) {
    if (!tt_inicia("contatos")) return 1;
    snprintf(DADOS, sizeof DADOS, "%s/dados", tt_dir); mkdir(DADOS, 0755);
    snprintf(BIN, sizeof BIN, "%s", getenv("CONTATOS_BIN") ? getenv("CONTATOS_BIN") : "contatos");
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("contatos", ja, 4)) { tt_anota("ERRO: o Contatos já está aberto; feche antes do teste.\n"); return 1; }
    roda();
    if (app > 0) tt_encerra(app);
    retrato();
    return tt_resumo();
}
