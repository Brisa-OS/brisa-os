/*
 * monitor-teste — teste automático do Brisa Monitor 2.0 com toque virtual (22/12/2026; DIRETRIZ BÁSICA de 20/12).
 * Roda no tablet por SSH, com ninguém tocando a tela:   DISPLAY=:0 monitor-teste
 * (no PC: num Xvfb com o matchbox; TOQUE=xtest força o ponteiro em vez do uinput; MONITOR_REDE=0 pula a parte de rede).
 * Tudo numa área isolada (/tmp/monitor-teste: HOME, segredos e respostas de API falsos; nada do monitor.conf real).
 * Os alvos são do próprio teste: portas TCP em 127.0.0.1 que o teste abre e fecha (queda e volta de verdade),
 * 192.0.2.10 (rede de documentação, nunca responde) e ouvintes UDP em 127.0.0.1 para conferir o pacote mágico do
 * Ligar (portas 40009/40007 no lugar de 9/7, relé em 40019). Nenhuma máquina real é ligada.
 * Passos: abrir, alvos ≥ 44 px, faixa de alerta, detalhe, editar (nome, MAC), validação, novo ativo, editar ativo do
 * NetBox e reimportar, queda → aviso, reconhecer 30 min, volta → aviso, reconhecer até voltar, Ligar (portas e relé),
 * Ligar por ativo (wol=, wol_porta=, mac=; M23–M25: pacote de 102 bytes, "respondeu" / "não respondeu"),
 * painel girando com a tela inibida, histórico em lote, toque sai do painel, repouso, instância única, SIGTERM, idioma
 * en, retrato. Antes, roda o monitor-teste-rede (importação do NetBox, Proxmox, ping/porta/HTTP) e soma os passos.
 * Relatório: /tmp/monitor-teste.txt; capturas em /tmp/monitor-teste/.
 * Variáveis: MONITOR_BIN (padrão "monitor"), MONITOR_REDE=0, RETRATO=0, ESTACAO_IDIOMAS.
 */
#include "teste-toque.h"
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>

static char BIN[300], HOMED[300], DADOS[300], FX[300], AVLOG[300], CONF[400], NBCONF[400];
static pid_t app, lp1, lp2;
static int P1 = 40101, P2 = 40102;

static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static void volta_lista(void) { toca(20); }
static int zona_item(const char *nome) {
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z; char t[300];
        if (sscanf(l, "item %d %299[^\n]", &z, t) == 2 && !strcmp(t, nome)) return z;
    }
    return -1;
}
/* toca a zona; se ela não está na tela (lista que rola), arrasta a lista e tenta de novo: primeiro para baixo (dedo
   sobe) e depois de volta para cima. 24/12: só descia; no tablet (800×480) a lista já tinha descido no M14 e os ativos
   fora do ar do M23/M25 (no topo da lista) nunca voltavam à tela → tocou=0 */
static int toca_rolando(int z) {
    int x, y;
    for (int t = 0; t < 14; t++) {
        tt_est_le(); if (tt_zona(z, &x, &y)) { tt_toque(x, y); return 1; }
        if (t < 4) tt_arrasta(tt_W / 2, tt_H - 70, tt_W / 2, tt_H - 230, 300);
        else tt_arrasta(tt_W / 2, tt_H - 230, tt_W / 2, tt_H - 70, 300);
    }
    return 0;
}
static int toca_item(const char *nome) { tt_est_le(); int z = zona_item(nome); return z >= 0 && toca_rolando(z); }
/* campo k (0 nome, 1 estado, 2 rec, 3 mac, 4 ip, 5 grupo) da linha "a nome|..." */
static const char *ativo(const char *nome, int k) {
    static char o[8][128]; static int r; char *v = o[r++ & 7]; v[0] = 0;
    char pref[160]; int n = snprintf(pref, sizeof pref, "a %s|", nome);
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        if (strncmp(l, pref, n)) continue;
        const char *p = l + 2;
        for (int i = 0; i < k && p; i++) { p = strchr(p, '|'); if (p) p++; }
        if (!p) return v;
        size_t m = strcspn(p, "|\n"); if (m > 127) m = 127; memcpy(v, p, m); v[m] = 0; return v;
    }
    return v;
}
static int espera_ativo(const char *nome, int k, const char *val, int ms) {
    double fim = tt_agora() + ms / 1000.0;
    do { tt_est_le_bruto(); if (!strcmp(ativo(nome, k), val)) { tt_est_le(); return 1; } tt_ms(150); } while (tt_agora() < fim);
    tt_est_le(); return 0;
}
static int conta_linhas(const char *arq, const char *txt) {
    char *b = tt_le_arq(arq); int n = 0; if (!b) return 0;
    for (char *p = b; (p = strstr(p, txt)); p += strlen(txt)) n++;
    free(b); return n;
}
/* servidor TCP num processo filho (aceita e fecha); matar = porta fechada */
static pid_t escuta_tcp(int porta) {
    pid_t p = fork();
    if (p == 0) {
        for (int f = 3; f < 1024; f++) close(f);
        int s = socket(AF_INET, SOCK_STREAM, 0), um = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &um, sizeof um);
        struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(porta); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(s, (void *)&a, sizeof a) || listen(s, 64)) _exit(1);
        for (;;) { int c = accept(s, NULL, NULL); if (c >= 0) close(c); }
    }
    tt_ms(200); return p;
}
static void fecha_tcp(pid_t *p) { if (*p > 0) { kill(*p, SIGKILL); waitpid(*p, NULL, 0); *p = 0; } }
static int udp(int porta) {
    int s = socket(AF_INET, SOCK_DGRAM, 0), um = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &um, sizeof um);
    struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(porta); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(s, (void *)&a, sizeof a)) { close(s); return -1; }
    return s;
}
static int magico(int s, const unsigned char *mac) {   /* 1 = chegou um pacote mágico certo em até 3 s */
    if (s < 0) return 0;
    struct timeval tv = {3, 0}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    unsigned char b[200]; int n = recv(s, b, sizeof b, 0);
    if (n != 102) return 0;
    for (int k = 0; k < 6; k++) if (b[k] != 0xff) return 0;
    for (int k = 0; k < 16; k++) if (memcmp(b + 6 + k * 6, mac, 6)) return 0;
    return 1;
}
static void escreve(const char *arq, const char *txt) { FILE *f = fopen(arq, "w"); if (f) { fputs(txt, f); fclose(f); } }
static void prepara(void) {
    snprintf(HOMED, sizeof HOMED, "%s/home", tt_dir); snprintf(DADOS, sizeof DADOS, "%s/dados", tt_dir); snprintf(FX, sizeof FX, "%s/fx", tt_dir);
    char p[500]; snprintf(p, sizeof p, "%s/.estacao", HOMED); mkdir(HOMED, 0755); mkdir(p, 0755); mkdir(DADOS, 0700); mkdir(FX, 0755);
    snprintf(CONF, sizeof CONF, "%s/.estacao/monitor.conf", HOMED); snprintf(NBCONF, sizeof NBCONF, "%s/.estacao/monitor-netbox.conf", HOMED);
    snprintf(AVLOG, sizeof AVLOG, "%s/avisos.log", tt_dir);
    char c[2000];
    snprintf(c, sizeof c, "# teste\n@wol_portas=40009,40007\n@wol_rele=127.0.0.1:40019\n@painel_giro=2\n"
             "Web-teste    | 127.0.0.1  | porta:%d |  | grupo=linux\n"
             "Caixa-fora   | 192.0.2.10 | porta:9  |  | grupo=rede\n"
             "Servidor-wol | 127.0.0.1  | porta:%d | aa:bb:cc:dd:ee:01 | grupo=fisico\n"
             "srv-linux-01 | 127.0.0.1  | porta:%d |  | grupo=linux\n", P1, P2, P2);
    escreve(CONF, c);
    snprintf(c, sizeof c, "# Gerado (teste)\nnb-servidor | 127.0.0.1 | porta:%d | aa:bb:cc:00:00:99 | grupo=fisico wol_destino=127.255.255.255 motivo=teste\n", P2);
    escreve(NBCONF, c);
    snprintf(p, sizeof p, "%s/proxmox.conf", DADOS); escreve(p, "https://pve.exemplo:8006 | monitor@pve!brisa=00000000-0000\n"); chmod(p, 0600);
    snprintf(p, sizeof p, "%s/pve-1.json", FX);
    escreve(p, "{\"data\":[{\"id\":\"qemu/101\",\"type\":\"qemu\",\"vmid\":101,\"name\":\"srv-linux-01\",\"node\":\"pve\",\"status\":\"running\",\"cpu\":0.31,"
               "\"maxcpu\":2,\"mem\":1073741824,\"maxmem\":4294967296,\"disk\":0,\"maxdisk\":34359738368,\"uptime\":259200}]}\n");
    snprintf(p, sizeof p, "%s/aviso-falso", tt_dir);
    snprintf(c, sizeof c, "#!/bin/sh\necho \"$*\" >> %s\n", AVLOG); escreve(p, c); chmod(p, 0755);
}
static const char *abre_tela = "lista";   /* tela esperada ao abrir (M27: "painel") */
static pid_t abre(const char *idioma, int rapido) {
    static char e[12][400];
    snprintf(e[0], 400, "HOME=%s", HOMED); snprintf(e[1], 400, "MONITOR_DADOS=%s", DADOS); snprintf(e[2], 400, "MONITOR_FIXTURES=%s", FX);
    snprintf(e[3], 400, "MONITOR_ESTADO=%s", tt_estado); snprintf(e[4], 400, "MONITOR_AVISO=%s/aviso-falso", tt_dir);
    snprintf(e[5], 400, "MONITOR_SEM_WIFI_CHECK=1"); snprintf(e[6], 400, "ESTACAO_IDIOMA=%s", idioma ? idioma : "pt");
    snprintf(e[7], 400, "MONITOR_INTERVALO=%s", rapido ? "2" : "30"); snprintf(e[8], 400, "MONITOR_HIST_LOTE=%s", rapido ? "4" : "600");
    snprintf(e[9], 400, "MONITOR_WOL_PRAZO=%s", rapido ? "12" : "180");
    char *env[] = {e[0], e[1], e[2], e[3], e[4], e[5], e[6], e[7], e[8], e[9], NULL}; char *argv[] = {BIN, NULL};
    unlink(tt_estado);
    pid_t p = tt_lanca(argv, env); tt_app = p; tt_classe = "monitor";
    if (tt_espera("tela", abre_tela, 10000)) tt_ms(700);
    return p;
}
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        if (id == 7 || id == 26 || id == 54 || id == 90 || id == 34 || id == 45) continue;
        int fora = cx - w / 2 < -2 || cy - h / 2 < -2 || cx + w / 2 > tt_W + 2 || cy + h / 2 > tt_H + 2;
        int corte = id >= 100 && h >= 16;   /* cartão cortado na borda da lista que rola */
        if (w < 44 || (h < 44 && !corte) || fora) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f%s)", id, w, h, fora ? " fora" : ""); }
    }
    return ruins;
}
static void digita_teclas(KeySym ks, int n) { for (int i = 0; i < n; i++) tt_tecla_ks(ks, 0); tt_ms(150); }

/* ---- parte de rede (sem X): monitor-teste-rede; cada linha PASSOU/FALHOU vira um passo ---- */
static void rede(void) {
    const char *r = getenv("MONITOR_REDE");
    if (r && !strcmp(r, "0")) { tt_pula("N", "parte de rede (monitor-teste-rede)", "MONITOR_REDE=0"); return; }
    char cmd[600]; snprintf(cmd, sizeof cmd, "MONITOR_BIN=%s monitor-teste-rede >/dev/null 2>&1", BIN);
    if (access("/usr/bin/monitor-teste-rede", X_OK) && getenv("MONITOR_TESTE_REDE"))
        snprintf(cmd, sizeof cmd, "MONITOR_BIN=%s %s >/dev/null 2>&1", BIN, getenv("MONITOR_TESTE_REDE"));
    tt_roda_limpo(cmd);
    FILE *f = fopen("/tmp/monitor-teste-rede.txt", "r"); if (!f) { tt_passo("N0", "monitor-teste-rede rodou", 0, "sem relatório"); return; }
    char l[600]; int k = 0;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\n")] = 0; int ok = !strncmp(l, "PASSOU", 6);
        if (!ok && strncmp(l, "FALHOU", 6)) continue;
        char id[8]; snprintf(id, sizeof id, "N%d", ++k); const char *d2 = l + 6; while (*d2 == ' ') d2++;
        tt_passo(id, d2, ok, "%s", "");
    }
    fclose(f);
}

static void roda(void) {
    char det[600], c[400];
    lp1 = escuta_tcp(P1); lp2 = escuta_tcp(P2);
    app = abre(NULL, 1);
    int ok1 = espera_ativo("Web-teste", 1, "ok", 15000);
    tt_passo("M1", "abre na lista com os 5 ativos (4 locais + 1 do NetBox) e verifica", !strcmp(tt_est("tela"), "lista") && tt_est_int("ativos") == 5 && ok1,
             "ativos=%s Web-teste=%s", tt_est("ativos"), ativo("Web-teste", 1));
    tt_calibra(tt_W / 2, tt_H / 2);
    /* no tablet a calibração toca de verdade no meio da tela (uinput) e abre o cartão que estiver lá: voltar à lista */
    tt_ms(600); tt_est_le();
    if (strcmp(tt_est("tela"), "lista")) { toca(20); tt_espera("tela", "lista", 3000); tt_ms(400); }
    /* no A13 o ping real (raiz) leva mais para somar 3 falhas; a lista reordena quando ele cai: esperar a lista assentar */
    espera_ativo("Caixa-fora", 1, "fora", 40000); tt_ms(1800); tt_est_le();
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("M2", "alvos ≥ 44 px na lista", r == 0, "%s", det);
    tt_png("lista");
    tt_passo("M3", "faixa de alerta com o ativo fora (sem aviso de queda: já nasceu fora)", !strcmp(tt_est("banner"), "Caixa-fora") && !tt_existe(AVLOG),
             "banner=«%s»", tt_est("banner"));
    tt_passo_fantasma("M3b", "a página de um ativo", 100, 200, "tela", "lista", volta_lista, 1);   /* 23/12: est_toque_eh_clique */
    /* detalhe e edição */
    toca_item("Web-teste"); tt_espera("tela", "detalhe", 3000);
    tt_passo("M4", "tocar no cartão abre a página do ativo", !strcmp(tt_est("det"), "Web-teste"), "tela=%s det=%s", tt_est("tela"), tt_est("det"));
    tt_png("detalhe");
    toca(21); tt_espera("tela", "edita", 3000);
    snprintf(c, sizeof c, "%d", P1);
    tt_passo("M5", "Editar abre o formulário preenchido", !strcmp(tt_est("campo0"), "Web-teste") && !strcmp(tt_est("campo2"), c) && tt_est_int("grupo") == 3,
             "campo0=«%s» portas=«%s» grupo=%s", tt_est("campo0"), tt_est("campo2"), tt_est("grupo"));
    toca(70); tt_espera("foco", "0", 2000); tt_digita(" B");
    digita_teclas(XK_Tab, 5); tt_digita("AA-BB-CC-DD-EE-02"); tt_est_le();
    int fy = tt_est_int("foco_y"), hj = tt_est_int("H");
    tt_passo("M6", "campo em foco (MAC) à vista acima do teclado", tt_est_int("foco") == 5 && fy > 60 && fy < hj, "foco=%s foco_y=%d H=%d", tt_est("foco"), fy, hj);
    tt_png("editando");
    toca(51); tt_espera("tela", "detalhe", 3000);
    char *cf = tt_le_arq(CONF);
    snprintf(c, sizeof c, "porta:%d", P1);
    int m7 = cf && strstr(cf, "Web-teste B ") && strstr(cf, "aa:bb:cc:dd:ee:02") && strstr(cf, c) && !strstr(cf, "Web-teste    |") && strstr(cf, "# teste") && strstr(cf, "@painel_giro=2");
    tt_passo("M7", "Salvar grava no monitor.conf (nome, MAC normalizado) e mantém comentários e opções", m7 && !strcmp(tt_est("det"), "Web-teste B"),
             "det=%s", tt_est("det"));
    free(cf);
    /* novo ativo com validação */
    toca(20); tt_espera("tela", "lista", 2000);
    toca(4); tt_espera("tela", "edita", 2000);
    tt_digita("Novo-teste"); tt_tecla_ks(XK_Tab, 0); tt_digita("300.1.1.1"); toca(51); tt_est_le();
    int m8a = !strcmp(tt_est("tela"), "edita") && strstr(tt_est("erro"), "IPv4") != NULL;
    digita_teclas(XK_BackSpace, 9); tt_digita("127.0.0.1"); tt_tecla_ks(XK_Tab, 0); snprintf(c, sizeof c, "%d", P2); tt_digita(c);
    toca(51); tt_espera("tela", "lista", 3000);
    tt_passo("M8", "Novo ativo: IP inválido é barrado com aviso; corrigido, entra na lista", m8a && tt_est_int("ativos") == 6 && zona_item("Novo-teste") >= 0,
             "erro_antes=%d ativos=%s", m8a, tt_est("ativos"));
    /* ativo do NetBox: edição local que sobrevive à reimportação */
    toca_item("nb-servidor"); tt_espera("tela", "detalhe", 2000); toca(21); tt_espera("tela", "edita", 2000);
    toca(70); tt_espera("foco", "0", 2000); digita_teclas(XK_Tab, 5); digita_teclas(XK_BackSpace, 17); tt_digita("aa:bb:cc:00:00:77");
    toca(51); tt_espera("tela", "detalhe", 3000);
    cf = tt_le_arq(CONF); int salvo = cf && strstr(cf, "nb=nb-servidor") && strstr(cf, "aa:bb:cc:00:00:77"); free(cf);
    snprintf(c, sizeof c, "# Gerado (teste, reimportado)\nnb-servidor | 127.0.0.1 | porta:%d | aa:bb:cc:00:00:99 | grupo=fisico motivo=teste\n"
             "nb-outro | 192.0.2.77 | ping | | grupo=rede motivo=teste\n", P2);
    tt_ms(1100); escreve(NBCONF, c);
    int vivo = 0; double fim = tt_agora() + 12;
    while (tt_agora() < fim) { tt_est_le_bruto(); if (strstr(tt_est_buf ? tt_est_buf : "", "a nb-outro|")) { vivo = 1; break; } tt_ms(300); }
    tt_est_le();
    tt_passo("M9", "editar ativo do NetBox grava local (nb=) e a mudança continua depois da reimportação", salvo && vivo && !strcmp(ativo("nb-servidor", 3), "aa:bb:cc:00:00:77")
             && tt_est_int("ativos") == 7, "salvo=%d reimportou=%d mac=%s ativos=%s", salvo, vivo, ativo("nb-servidor", 3), tt_est("ativos"));
    toca(20); tt_espera("tela", "lista", 2000);
    /* queda → aviso → reconhecer → volta */
    espera_ativo("Web-teste B", 1, "ok", 10000);
    fecha_tcp(&lp1);
    int caiu = espera_ativo("Web-teste B", 1, "fora", 25000);
    tt_ms(600);
    tt_passo("M10", "queda: fora do ar em 3 falhas, faixa e \"aviso -o monitor -a\"", caiu && conta_linhas(AVLOG, "-o monitor -a Web-teste B fora do ar") == 1,
             "estado=%s avisos=%d", ativo("Web-teste B", 1), conta_linhas(AVLOG, "fora do ar"));
    tt_png("queda");
    toca_item("Web-teste B"); tt_espera("tela", "detalhe", 2000);
    toca(24); tt_espera("rec_dlg", "1", 2000); tt_png("reconhecer"); toca(40); tt_espera("rec_dlg", "0", 2000);
    snprintf(c, sizeof c, "%s/.estacao/monitor-reconhecidos", HOMED);
    tt_passo("M11", "Reconhecer 30 min: some da faixa e da contagem, aparece \"reconhecido\" e fica gravado",
             !strcmp(ativo("Web-teste B", 1), "reconhecido") && !strcmp(ativo("Web-teste B", 2), "tempo") && conta_linhas(c, "Web-teste B\t") == 1 &&
             strcmp(tt_est("banner"), "Web-teste B"), "estado=%s rec=%s", ativo("Web-teste B", 1), ativo("Web-teste B", 2));
    toca(20); tt_espera("tela", "lista", 2000); tt_est_le();
    int fora_rec = tt_est_int("fora"), nrec = tt_est_int("reconhecidos");
    lp1 = escuta_tcp(P1);
    int voltou = espera_ativo("Web-teste B", 1, "ok", 20000); tt_ms(600);
    tt_passo("M12", "volta: no ar, \"aviso\" de volta e o reconhecimento acaba", voltou && conta_linhas(AVLOG, "-o monitor Web-teste B voltou") == 1 &&
             !strcmp(ativo("Web-teste B", 2), "-") && nrec == 1 && fora_rec == 2, "voltou=%d avisos=%d rec=%s fora=%d recs=%d", voltou,
             conta_linhas(AVLOG, "voltou"), ativo("Web-teste B", 2), fora_rec, nrec);
    fecha_tcp(&lp1); espera_ativo("Web-teste B", 1, "fora", 25000);
    toca_item("Web-teste B"); tt_espera("tela", "detalhe", 2000); toca(24); tt_espera("rec_dlg", "1", 2000); toca(43); tt_espera("rec_dlg", "0", 2000);
    int ate = !strcmp(ativo("Web-teste B", 2), "volta");
    lp1 = escuta_tcp(P1); int v2 = espera_ativo("Web-teste B", 1, "ok", 20000);
    tt_passo("M13", "Reconhecer \"até voltar\" vale até o ativo voltar", ate && v2 && !strcmp(ativo("Web-teste B", 2), "-"), "ate=%d voltou=%d", ate, v2);
    toca(20); tt_espera("tela", "lista", 2000);
    /* Ligar (Wake-on-LAN) */
    int u9 = udp(40009), u7 = udp(40007), ur = udp(40019);
    tt_est_le(); int zi = zona_item("Servidor-wol"), zl = zi >= 0 ? zi - 100 + 300 : -1;
    int tocou = zl > 0 && toca_rolando(zl);
    unsigned char mac[6] = {0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x01};
    int a9 = magico(u9, mac), a7 = magico(u7, mac), ar = magico(ur, mac);
    close(u9); close(u7); close(ur); tt_est_le();
    tt_passo("M14", "Ligar no cartão: pacote mágico certo nas portas do WOL (9 e 7 → 40009/40007 no teste)", tocou && a9 && a7, "tocou=%d 9=%d 7=%d", tocou, a9, a7);
    tt_passo("M15", "Ligar também pede ao relé (@wol_rele) e avisa na tela", ar && strstr(tt_est("aviso"), "relé") != NULL, "relé=%d aviso=«%s»", ar, tt_est("aviso"));
    /* Ligar por ativo (docs/35: wol=<destino> e wol_porta=; FortiGate com ARP estático para o broadcast): dois ativos locais
       entram no monitor.conf: um que volta depois do Ligar (porta TCP 40103 aberta pelo teste) e um que nunca responde
       (192.0.2.20, TEST-NET). Pacotes só para 127.0.0.1:40011/40012; MAC falso; prazo do teste 12 s (MONITOR_WOL_PRAZO). */
    { char *cf0 = tt_le_arq(CONF); char nc[4096];
      snprintf(nc, sizeof nc, "%s%s", cf0 ? cf0 : "",
               "Wol-alvo     | 127.0.0.1  | porta:40103 | | grupo=fisico mac=AA-BB-CC-DD-EE-03 wol=127.0.0.1 wol_porta=40011\n"
               "Wol-mudo     | 192.0.2.20 | porta:9     | aa:bb:cc:dd:ee:04 | grupo=fisico wol=127.0.0.1 wol_porta=40012\n");
      tt_ms(1100); escreve(CONF, nc);
      int apareceu = espera_ativo("Wol-alvo", 1, "fora", 25000) && espera_ativo("Wol-mudo", 1, "fora", 25000); tt_ms(1600);
      int ua = udp(40011), u9b = udp(40009);
      tt_est_le(); int za = zona_item("Wol-alvo"); int ta = za >= 0 && toca_rolando(za - 100 + 300);
      unsigned char maca[6] = {0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x03};
      int okA = magico(ua, maca);
      struct timeval tv0 = {1, 0}; setsockopt(u9b, SOL_SOCKET, SO_RCVTIMEO, &tv0, sizeof tv0);
      unsigned char lixo[200]; int vazou = recv(u9b, lixo, sizeof lixo, 0) > 0;   /* wol_porta= troca as portas gerais */
      close(ua); close(u9b);
      int lig = 0; double fl = tt_agora() + 4;   /* "ligando" (ou já "respondeu", se a máquina voltou rápido) */
      while (tt_agora() < fl && !lig) { tt_est_le_bruto(); lig = !strcmp(ativo("Wol-alvo", 7), "ligando"); if (!lig) tt_ms(200); }
      tt_est_le();
      tt_passo("M23", "Ligar com wol=/wol_porta= (e mac= com hífen): 102 bytes, 6×FF + 16×MAC, só para o destino e a porta do ativo",
               apareceu && ta && okA && !vazou && lig, "apareceu=%d tocou=%d pacote=%d porta_geral=%d estado=%s", apareceu, ta, okA, vazou, ativo("Wol-alvo", 7));
      pid_t lp3 = escuta_tcp(40103);
      double f0 = tt_agora() + 20; int resp = 0;
      while (tt_agora() < f0 && !(resp = !strcmp(ativo("Wol-alvo", 7), "respondeu"))) { tt_ms(400); tt_est_le_bruto(); }
      tt_est_le();
      tt_passo("M24", "Ligar acompanha o ping: \"respondeu\" quando a máquina volta (aviso na tela e na Central)", resp && !strcmp(ativo("Wol-alvo", 1), "ok") &&
               conta_linhas(AVLOG, "Wol-alvo respondeu") == 1, "res=%s estado=%s avisos=%d", ativo("Wol-alvo", 7), ativo("Wol-alvo", 1), conta_linhas(AVLOG, "Wol-alvo respondeu"));
      int um = udp(40012); tt_est_le(); int zm = zona_item("Wol-mudo"); int tm = zm >= 0 && toca_rolando(zm - 100 + 300);
      unsigned char macm[6] = {0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x04}; int okM = magico(um, macm); close(um);
      f0 = tt_agora() + 30; int nao = 0;
      while (tt_agora() < f0 && !(nao = !strcmp(ativo("Wol-mudo", 7), "nao_respondeu"))) { tt_ms(500); tt_est_le_bruto(); }
      tt_est_le();
      tt_passo("M25", "Ligar sem resposta no prazo: \"não respondeu\" (aviso de alerta)", tm && okM && nao && conta_linhas(AVLOG, "Wol-mudo não respondeu") == 1,
               "tocou=%d pacote=%d res=%s avisos=%d", tm, okM, ativo("Wol-mudo", 7), conta_linhas(AVLOG, "Wol-mudo não respondeu"));
      fecha_tcp(&lp3);
      if (cf0) { tt_ms(1100); escreve(CONF, cf0); free(cf0); }   /* tira os dois ativos de novo */
      espera_ativo("Wol-alvo", 0, "", 8000); tt_ms(600);
    }
    /* painel */
    /* 24/12: a 1ª página é lida do estado bruto no instante em que o painel abre; o tt_espera relê com tt_est_le, que
       espera a tela cheia assentar (no A13 > 2 s = @painel_giro) e já pegava a 2ª página (o "resumo" nunca aparecia).
       E o giro espera uma volta inteira (resumo + painel_n páginas) quando o resumo não foi visto. */
    toca(1);
    char vistos[12][64]; int nvis = 0; char alvo0[64] = "";
    { double f1 = tt_agora() + 3; do { tt_est_le_bruto(); if (tt_est_int("painel") == 1) { snprintf(alvo0, sizeof alvo0, "%s", tt_est("painel_alvo")); break; } tt_ms(60); } while (tt_agora() < f1); }
    if (alvo0[0]) snprintf(vistos[nvis++], 64, "%s", alvo0);
    tt_est_le(); tt_png("painel-resumo");
    int inibe = tt_est_int("inibe"), volta = (tt_est_int("painel_n") + 1) * 2 + 3; double fim9 = tt_agora() + 9; fim = tt_agora() + (volta > 9 ? volta : 9);
    int viu_resumo = !strcmp(alvo0, "resumo");
    while ((tt_agora() < fim9 || (!viu_resumo && tt_agora() < fim)) && nvis < 12) {
        tt_est_le_bruto(); const char *a = tt_est("painel_alvo"); int novo = 1;
        for (int i = 0; i < nvis; i++) if (!strcmp(vistos[i], a)) novo = 0;
        if (novo && a[0]) { snprintf(vistos[nvis++], 64, "%s", a); if (nvis == 2) tt_png("painel"); if (!strcmp(a, "resumo")) viu_resumo = 1; }
        tt_ms(250);
    }
    int resumo = 0; for (int i = 0; i < nvis; i++) if (!strcmp(vistos[i], "resumo")) resumo = 1;
    tt_est_le();
    tt_passo("M16", "Painel: tela cheia, tela inibida de apagar e gira entre o resumo e os ativos", tt_est_int("painel") == 1 && inibe && nvis >= 3 && resumo,
             "inibe=%d páginas vistas=%d (%s, %s, %s) W=%s H=%s", inibe, nvis, nvis > 0 ? vistos[0] : "", nvis > 1 ? vistos[1] : "", nvis > 2 ? vistos[2] : "", tt_est("W"), tt_est("H"));
    tt_png("painel-2");
    snprintf(c, sizeof c, "%s/.estacao/monitor-historico", HOMED);
    char *hs = tt_le_arq(c); int okh = 0;
    if (hs) { char *l = strstr(hs, "\nWeb-teste B\t"); unsigned a1, b1;
              if (l) { char *fl = strchr(l + 1, '\n'); if (fl) *fl = 0; }
              unsigned so = 0, st = 0; char *q = l ? strchr(l + 1, '\t') : NULL; q = q ? strchr(q + 1, '\t') : NULL;   /* soma as 24 horas */
              for (char *c = q; c && *c; c = strchr(c, ',') ? strchr(c, ',') + 1 : NULL) if (sscanf(c + (*c == '\t'), "%u/%u", &a1, &b1) == 2) { so += a1; st += b1; }
              okh = st > so && so > 0; }
    struct stat sh; int tam = stat(c, &sh) == 0 ? (int)sh.st_size : -1;
    tt_passo("M17", "histórico de 24 h gravado em lote (no ar e fora na hora atual), arquivo pequeno", okh && tam > 0 && tam < 4096, "tamanho=%d B", tam);
    free(hs);
    int x, y; tt_zona(90, &x, &y); tt_toque(tt_W / 2, tt_H / 2); tt_espera("painel", "0", 3000); tt_ms(300); tt_est_le();
    tt_passo("M18", "toque sai do painel e devolve a tela", tt_est_int("painel") == 0 && tt_est_int("inibe") == 0, "painel=%s inibe=%s", tt_est("painel"), tt_est("inibe"));
    (void)x; (void)y;
    /* instância única, SIGTERM */
    Window ws[8]; int nw0 = tt_janelas_classe("monitor", ws, 8);
    char e1[400]; snprintf(e1, sizeof e1, "HOME=%s", HOMED); char *env[] = {e1, NULL}; char *argv[] = {BIN, NULL};
    pid_t p2 = tt_lanca(argv, env); int saiu = 0;
    for (int i = 0; i < 80 && !saiu; i++) { if (waitpid(p2, NULL, WNOHANG) == p2) saiu = 1; else tt_ms(50); }
    if (!saiu) tt_encerra(p2);
    tt_ms(300);
    tt_passo("M19", "abrir de novo não cria 2ª janela", saiu && nw0 == 1 && tt_janelas_classe("monitor", ws, 8) == 1, "saiu=%d janelas=%d", saiu, nw0);
    int ms = tt_encerra(app); app = 0;
    tt_passo("M20", "SIGTERM: sai rápido", ms >= 0 && ms < 1500, "%d ms", ms);
    fecha_tcp(&lp1);
    /* repouso com os intervalos normais (30 s) */
    lp1 = escuta_tcp(P1);
    app = abre(NULL, 0); tt_ms(7000);
    long c1 = tt_cpu_ticks(app), f1 = tt_forks(); tt_ms(15000); long c2 = tt_cpu_ticks(app), f2 = tt_forks(); long rss = tt_rss_kb(app);
    tt_passo("M21", "repouso (intervalos normais): CPU baixa em 15 s, RAM baixa", c2 - c1 <= 15 && rss > 0 && rss < 20000, "CPU %ld tiques em 15 s, forks do sistema +%ld, RSS %ld KB", c2 - c1, f2 - f1, rss);
    tt_encerra(app); app = 0;
    app = abre("en", 0); tt_ms(500); tt_est_le();
    tt_passo("M22", "idioma en: chips em inglês", !strcmp(tt_est("chip0"), "All"), "chip0=«%s»", tt_est("chip0"));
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
    app = abre(NULL, 1); tt_est_le(); char det[600]; int r = alvos_pequenos(det, sizeof det);
    tt_passo("R1", "retrato: abre e os alvos cabem", tt_W < tt_H && r == 0, "%s", det);
    tt_png("retrato");
    toca(1); tt_espera("painel", "1", 3000); tt_ms(2500); tt_png("retrato-painel"); tt_est_le();
    int pn = tt_est_int("painel"); tt_toque(tt_W / 2, tt_H / 2); tt_espera("painel", "0", 3000);
    tt_passo("R2", "retrato: painel abre e o toque sai", pn == 1 && tt_est_int("painel") == 0, "painel=%d depois=%s", pn, tt_est("painel"));
    tt_encerra(app); app = 0;
    char c[80]; snprintf(c, sizeof c, "gira-tela %s >/dev/null 2>&1", antes); tt_roda_limpo(c); tt_ms(3000);
}
/* M27 (24/12): "Abrir no painel (modo quiosque)" no menu ⋯: desligada por padrão; ligar grava @painel=1 (o resto do
   monitor.conf fica) e o próximo abrir já entra no painel; desligar grava @painel=0 */
static int conta_ativos_conf(void) { char *c = tt_le_arq(CONF); int n = 0; for (char *l = c; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) if (*l != '#' && *l != '@' && *l != '\n' && strchr(l, '|') && (!strchr(l, '\n') || strchr(l, '|') < strchr(l, '\n'))) n++; free(c); return n; }
static int conf_tem(const char *t) { char *c = tt_le_arq(CONF); int r = c && strstr(c, t); free(c); return r; }
static void quiosque(void) {
    int n0 = conta_ativos_conf();
    app = abre(NULL, 1); tt_est_le();
    int padrao = tt_est_int("op_painel") == 0 && !strcmp(tt_est("tela"), "lista");
    toca(3); tt_espera("menu", "1", 3000); tt_png("menu-quiosque");
    int tem = 0, x, y; tt_est_le(); tem = tt_zona(35, &x, &y);
    toca(35); int lig = tt_espera("op_painel", "1", 3000); tt_est_le(); int menu = tt_est_int("menu");
    int grav1 = conf_tem("@painel=1") && conf_tem("@painel_giro=2") && conf_tem("# teste") && conta_ativos_conf() == n0;
    tt_encerra(app); app = 0;
    abre_tela = "painel"; app = abre(NULL, 1); abre_tela = "lista";
    int no_painel = tt_espera("painel", "1", 3000);
    tt_toque(tt_W / 2, tt_H / 2); tt_espera("painel", "0", 3000); tt_ms(300);
    toca(3); tt_espera("menu", "1", 3000); toca(35); int desl = tt_espera("op_painel", "0", 3000);
    int grav0 = conf_tem("@painel=0") && !conf_tem("@painel=1") && conta_ativos_conf() == n0;
    tt_encerra(app); app = 0;
    tt_passo("M27", "⋯ → \"Abrir no painel (modo quiosque)\": desligada por padrão, grava @painel=1/0 e o próximo abrir entra no painel",
             padrao && tem && lig && menu && grav1 && no_painel && desl && grav0,
             "padrão=%d item=%d ligou=%d menu=%d grava1=%d abriu_no_painel=%d desligou=%d grava0=%d ativos=%d", padrao, tem, lig, menu, grav1, no_painel, desl, grav0, n0);
}
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); fecha_tcp(&lp1); fecha_tcp(&lp2); tt_fim_toque(); _exit(2); }
int main(void) {
    /* o app roda com HOME isolado: sem isto o Xlib procura o cookie em $HOME/.Xauthority e o X do tablet (startx com -auth)
       recusa a conexão ("sem DISPLAY"); no Xvfb do PC não há cookie e o erro não aparecia */
    if (!getenv("XAUTHORITY")) {
        char xa[300]; snprintf(xa, sizeof xa, "%s/.Xauthority", getenv("HOME") ? getenv("HOME") : "/root");
        if (access(xa, R_OK) == 0) setenv("XAUTHORITY", xa, 1);
    }
    if (!tt_inicia("monitor")) return 1;
    snprintf(BIN, sizeof BIN, "%s", getenv("MONITOR_BIN") ? getenv("MONITOR_BIN") : "monitor");
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    Window ja[4];
    if (tt_janelas_classe("monitor", ja, 4)) { tt_anota("ERRO: o Monitor já está aberto; feche antes do teste.\n"); return 1; }
    rede();
    prepara();
    roda();
    if (app > 0) { tt_encerra(app); app = 0; }
    quiosque();
    fecha_tcp(&lp1);
    retrato();
    fecha_tcp(&lp2);
    return tt_resumo();
}
