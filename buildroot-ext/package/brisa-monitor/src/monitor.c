/*
 * monitor.c — Brisa Monitor 2.0 (22/12/2026, pedido do Alan depois da queda de energia; desenho em docs/26 §10).
 * O tablet vigia o homelab sozinho, sem servidor e sem agente (decisões de 19–20/12).
 *  - lista manual em ~/.estacao/monitor.conf ("nome | ip | verificações | mac | opções") + lista importada do NetBox
 *    em ~/.estacao/monitor-netbox.conf (Mais → Importar do NetBox). Editar um ativo do NetBox grava a mudança no
 *    monitor.conf com "nb=<nome no NetBox>": a linha local vence e continua valendo depois da próxima importação;
 *  - 4 grupos (Físicos, Rede, Linux, Windows) em chips; verificações numa thread: ping por socket ICMP próprio, porta
 *    TCP, HTTP, SSH (Linux, 1 fork a cada 5 min) e saúde pela API do Proxmox (1 chamada por host a cada 60 s);
 *  - 3 falhas seguidas = fora do ar, 2 sucessos = no ar (histerese); caiu/voltou → aviso na tela, tela acesa e o
 *    comando "aviso" (Central de avisos, origem "monitor");
 *  - **2.0:** Wake-on-LAN com botão "Ligar" em todo ativo com MAC (UDP 9 e 7 para o broadcast dirigido, para
 *    255.255.255.255 e para o IP; relé opcional @wol_rele=host:porta, ver projetos/brisa-wol-rele); modo painel
 *    (quiosque) em tela cheia que gira entre um resumo e cada ativo, com gráfico de disponibilidade das últimas 24 h
 *    (histórico em ~/.estacao/monitor-historico, gravado em lote a cada 10 min); formulário nativo para criar e
 *    editar ativos; reconhecer alerta por 30 min, 2 h, 1 dia ou até voltar (~/.estacao/monitor-reconhecidos);
 *    visual no padrão da Loja 4.0 (cartões, chips, etiquetas, ícones); pt/en.
 * Segredos (root 600, fora do projeto): /mnt/sd/monitor/netbox.conf e /mnt/sd/monitor/proxmox.conf. Os tokens vão para
 * o curl por arquivo temporário (-K), nunca na linha de comando, nunca no log nem na tela.
 * Uso: monitor [--painel]   ·   teste da rede sem X: monitor --teste (ver monitor-teste-rede)   ·   teste com toque: monitor-teste
 * Teste/prévia: MONITOR_ESTADO=<arq> (estado + zonas), MONITOR_INTERVALO=<s>, MONITOR_HIST_LOTE=<s>, MONITOR_AVISO=<cmd>,
 *   MONITOR_PNG=<arq> com MONITOR_TELA=lista|detalhe|edita|reconhecer|mais|painel|painel-ativo, MONITOR_W/MONITOR_H.
 */
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <signal.h>
#include <pthread.h>
#include <time.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"
#include "json-mini.h"

#define VERSAO "2.0"
#define MAXM 96
#define MAXV 10
enum { V_PING, V_PORTA, V_HTTP, V_SSH };
enum { E_NOVO, E_OK, E_FORA, E_SEMREDE, E_DESLIGADA };
enum { G_TODOS, G_FISICO, G_REDE, G_LINUX, G_WINDOWS, G_OUTRO };
static const char *G_NOME[] = {N_("Todos"), N_("Físicos"), N_("Rede"), "Linux", "Windows", N_("Outros")};
static const char *G_CHAVE[] = {"", "fisico", "rede", "linux", "windows", "outro"};
static const char *G_COR[] = {"#2d6cdf", "#e07a2e", "#3aa0d8", "#16a394", "#6b7bd6", "#8a9bb0"};
typedef struct { int tipo, porta; char usuario[40]; int ok; int ms; char txt[48]; } Verif;
typedef struct {
    char nome[40], ip[48], mac[24], wol_destino[48], wol_ssh[64], wol_rele[64], nb[40];
    int wol_porta;            /* wol_porta=N: só essa porta (padrão: @wol_portas, 9 e 7) */
    char wol_res[16];         /* depois do Ligar: ligando | respondeu | nao_respondeu (acompanha o ping por até 3 min) */
    Verif v[MAXV]; int nv;
    int grupo, netbox, desligada_ok, ignorar, pve_usar;
    int estado, falhas, sucessos, checando, parcial, caiu;
    time_t ultima, prox_ssh, acordando_ate, desde, rec_ate;   /* rec_ate: 0 = não reconhecido, -1 = até voltar */
    char ssh_txt[120]; double carga, ram, disco, dias; int tem_ssh;
    /* Proxmox */
    int tem_pve; time_t pve_quando; char pve_estado[16], pve_no[32];
    double pve_cpu, pve_ram, pve_disco, pve_storage, pve_dias; int pve_ncpu;
    char saude[120], atencao[64];
} Maq;

static Maq M[MAXM]; static int nm;
/* quanto tempo o Ligar acompanha o ping (s); MONITOR_WOL_PRAZO só para o teste */
static int wol_prazo(void) { static int p; if (!p) { const char *e = getenv("MONITOR_WOL_PRAZO"); p = e && atoi(e) > 0 ? atoi(e) : 180; } return p; }
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static int aviso_pipe[2] = {-1, -1};
static volatile int pedir_agora, conf_mudou, pedir_importa;
static char aviso[200]; static time_t aviso_ate; static int aviso_ruim;
/* opções gerais (linhas "@chave=valor" no monitor.conf) */
static int op_som, op_painel_ao_abrir, op_lim_cpu = 90, op_lim_ram = 92, op_lim_disco = 90, op_painel_giro = 8;
static int op_wol_portas[4] = {9, 7}, op_n_wol_portas = 2;
static char op_wol_ssh[64], op_wol_rele[64];
static int sem_notifica;   /* --teste: nada de "aviso" de verdade */

static Display *d; static Window win; static int W = 800, H = 424, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static char import_txt[160];
static char det_nome[40];   /* ativo aberto na página de detalhe (a verificação dele sempre redesenha) */

/* ---------------- caminhos ---------------- */
static const char *dir_estacao(void) {
    static char p[200]; const char *h = getenv("HOME"); snprintf(p, sizeof p, "%s/.estacao", h ? h : "/root"); return p;
}
static const char *conf_monitor(void) { static char p[220]; snprintf(p, sizeof p, "%s/monitor.conf", dir_estacao()); return p; }
static const char *conf_netbox_lista(void) { static char p[220]; snprintf(p, sizeof p, "%s/monitor-netbox.conf", dir_estacao()); return p; }
static const char *arq_hist(void) { static char p[220]; snprintf(p, sizeof p, "%s/monitor-historico", dir_estacao()); return p; }
static const char *arq_rec(void) { static char p[220]; snprintf(p, sizeof p, "%s/monitor-reconhecidos", dir_estacao()); return p; }
static const char *dir_chave(void) {
    if (getenv("MONITOR_DADOS")) return getenv("MONITOR_DADOS");
    return access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/monitor" : "/root/.estacao/monitor";
}
static void apara(char *s) {
    char *a = s; while (*a == ' ' || *a == '\t') a++;
    memmove(s, a, strlen(a) + 1);
    size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
}
static void minusculas(char *s) { for (; *s; s++) *s = (char)tolower((unsigned char)*s); }
static int env_int(const char *v, int padrao) { const char *s = getenv(v); return s && atoi(s) > 0 ? atoi(s) : padrao; }

/* ---------------- configuração ---------------- */
static void cria_exemplo(void) {
    mkdir(dir_estacao(), 0755);
    FILE *f = fopen(conf_monitor(), "w"); if (!f) return;
    fputs("# Brisa Monitor 2.0 — um ativo por linha (o app edita este arquivo pelo formulário; comentários ficam):\n"
          "#   nome | ip | verificações | mac (Ligar/WOL, opcional) | opções\n"
          "# verificações: ping, porta:445, http:8088, ssh:usuario (Linux; chave em Mais → Chave SSH)\n"
          "# opções: grupo=fisico|rede|linux|windows|outro, wol=192.168.10.255 (destino do Ligar; antes wol_destino=), wol_porta=9, mac=aa:bb:.., wol_rele=host:porta, wol_ssh=usuario@maquina,\n"
          "#   desligada_ok=1, pve=0 (não usar o Proxmox), nb=<nome no NetBox> (mudança local de um ativo importado), ignorar=1\n"
          "# Os ativos do NetBox entram por Mais → Importar do NetBox (arquivo monitor-netbox.conf, gerado).\n"
          "# Opções gerais: @som=1, @painel=1 (abre no painel), @painel_giro=8 (s), @wol_portas=9,7, @wol_rele=host:40009,\n"
          "#   @wol_ssh=usuario@maquina (repetidor por SSH), @limite_cpu=90, @limite_ram=92, @limite_disco=90\n"
          "NAS        | 192.168.10.30 | http:8088      |  |\n"
          "Internet   | 1.1.1.1     | ping           |  | grupo=rede\n", f);
    fclose(f);
}
static int grupo_por_nome(const char *s) {
    for (int g = G_FISICO; g <= G_OUTRO; g++) if (!strcasecmp(s, G_CHAVE[g])) return g;
    return -1;
}
/* grupo de uma linha manual sem "grupo=": pelas verificações (3389 = Windows, 22/ssh = Linux) */
static int grupo_auto(const Maq *m) {
    for (int k = 0; k < m->nv; k++) if (m->v[k].tipo == V_PORTA && (m->v[k].porta == 3389 || m->v[k].porta == 5985)) return G_WINDOWS;
    for (int k = 0; k < m->nv; k++) if (m->v[k].tipo == V_SSH || (m->v[k].tipo == V_PORTA && m->v[k].porta == 22)) return G_LINUX;
    return G_OUTRO;
}
static void le_portas_wol(const char *v) {
    op_n_wol_portas = 0; char b[64]; snprintf(b, sizeof b, "%s", v); char *sv = NULL;
    for (char *t = strtok_r(b, ", ", &sv); t && op_n_wol_portas < 4; t = strtok_r(NULL, ", ", &sv))
        if (atoi(t) > 0 && atoi(t) < 65536) op_wol_portas[op_n_wol_portas++] = atoi(t);
    if (!op_n_wol_portas) { op_wol_portas[0] = 9; op_wol_portas[1] = 7; op_n_wol_portas = 2; }
}
static int le_arquivo(const char *arq, Maq *novo, int n, int netbox) {
    FILE *f = fopen(arq, "r"); if (!f) return n;
    char l[400]; int n_manual = n;
    while (fgets(l, sizeof l, f) && n < MAXM) {
        char *p = l; apara(p); if (!*p || *p == '#') continue;
        if (*p == '@') {   /* opção geral */
            if (netbox) continue;
            char *ig = strchr(p, '='); if (!ig) continue; *ig = 0; const char *v = ig + 1;
            if (!strcmp(p, "@som")) op_som = atoi(v);
            else if (!strcmp(p, "@painel")) op_painel_ao_abrir = atoi(v);
            else if (!strcmp(p, "@painel_giro")) op_painel_giro = atoi(v) >= 2 ? atoi(v) : 8;
            else if (!strcmp(p, "@wol_ssh")) snprintf(op_wol_ssh, sizeof op_wol_ssh, "%s", v);
            else if (!strcmp(p, "@wol_rele")) snprintf(op_wol_rele, sizeof op_wol_rele, "%s", v);
            else if (!strcmp(p, "@wol_porta") || !strcmp(p, "@wol_portas")) le_portas_wol(v);
            else if (!strcmp(p, "@limite_cpu")) op_lim_cpu = atoi(v);
            else if (!strcmp(p, "@limite_ram")) op_lim_ram = atoi(v);
            else if (!strcmp(p, "@limite_disco")) op_lim_disco = atoi(v);
            continue;
        }
        char *campo[5] = {0}; int k = 0; char *s = p;
        while (k < 5) { campo[k++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
        for (int i = 0; i < k; i++) apara(campo[i]);
        if (k < 2 || !*campo[0] || !*campo[1]) continue;
        int rep = -1;   /* a lista manual vence a importada (mesmo nome, ou nb= apontando para o nome do NetBox) */
        for (int i = 0; i < n; i++) if (!strcasecmp(novo[i].nome, campo[0])) rep = i;
        if (netbox) for (int i = 0; i < n_manual; i++) if (novo[i].nb[0] && !strcasecmp(novo[i].nb, campo[0])) rep = i;
        if (rep >= 0) continue;
        Maq *m = &novo[n++]; memset(m, 0, sizeof *m); m->netbox = netbox; m->grupo = -1; m->pve_usar = 1;
        snprintf(m->nome, sizeof m->nome, "%s", campo[0]); snprintf(m->ip, sizeof m->ip, "%s", campo[1]);
        if (netbox) snprintf(m->nb, sizeof m->nb, "%s", campo[0]);
        if (k > 3) { snprintf(m->mac, sizeof m->mac, "%s", campo[3]); minusculas(m->mac); }
        char vs[200]; snprintf(vs, sizeof vs, "%s", k > 2 && *campo[2] ? campo[2] : "ping");
        char *sv = NULL;
        for (char *t = strtok_r(vs, ",", &sv); t && m->nv < MAXV; t = strtok_r(NULL, ",", &sv)) {
            apara(t); Verif *v = &m->v[m->nv];
            if (!strcasecmp(t, "ping")) v->tipo = V_PING;
            else if (!strncasecmp(t, "porta:", 6)) { v->tipo = V_PORTA; v->porta = atoi(t + 6); }
            else if (!strncasecmp(t, "http:", 5)) { v->tipo = V_HTTP; v->porta = atoi(t + 5); }
            else if (!strcasecmp(t, "http")) { v->tipo = V_HTTP; v->porta = 80; }
            else if (!strncasecmp(t, "ssh:", 4)) { v->tipo = V_SSH; snprintf(v->usuario, sizeof v->usuario, "%s", t + 4); m->tem_ssh = 1; }
            else continue;
            v->ok = -1; m->nv++;
        }
        if (k > 4) { char *so = NULL; for (char *t = strtok_r(campo[4], " ;", &so); t; t = strtok_r(NULL, " ;", &so)) {
            if (!strncmp(t, "wol_destino=", 12)) snprintf(m->wol_destino, sizeof m->wol_destino, "%s", t + 12);
            else if (!strncmp(t, "wol=", 4)) snprintf(m->wol_destino, sizeof m->wol_destino, "%s", t + 4);   /* nome curto (docs/35) */
            else if (!strncmp(t, "wol_porta=", 10)) { int pp = atoi(t + 10); m->wol_porta = pp > 0 && pp < 65536 ? pp : 0; }
            else if (!strncmp(t, "mac=", 4)) { snprintf(m->mac, sizeof m->mac, "%s", t + 4); minusculas(m->mac); }
            else if (!strncmp(t, "wol_ssh=", 8)) snprintf(m->wol_ssh, sizeof m->wol_ssh, "%s", t + 8);
            else if (!strncmp(t, "wol_rele=", 9)) snprintf(m->wol_rele, sizeof m->wol_rele, "%s", t + 9);
            else if (!strncmp(t, "nb=", 3) && !netbox) snprintf(m->nb, sizeof m->nb, "%s", t + 3);
            else if (!strncmp(t, "grupo=", 6)) m->grupo = grupo_por_nome(t + 6);
            else if (!strcmp(t, "desligada_ok=1")) m->desligada_ok = 1;
            else if (!strcmp(t, "pve=0")) m->pve_usar = 0;
            else if (!strcmp(t, "ignorar=1")) m->ignorar = 1;   /* tira da tela um ativo que veio do NetBox */
        } }
        if (m->grupo < 0) m->grupo = grupo_auto(m);
    }
    fclose(f); return n;
}
static void le_conf(void) {
    if (access(conf_monitor(), F_OK)) cria_exemplo();
    op_som = op_painel_ao_abrir = 0; op_painel_giro = 8; op_wol_ssh[0] = op_wol_rele[0] = 0;
    op_lim_cpu = 90; op_lim_ram = 92; op_lim_disco = 90; le_portas_wol("9,7");
    static Maq novo[MAXM]; memset(novo, 0, sizeof novo);
    int n = le_arquivo(conf_monitor(), novo, 0, 0);
    n = le_arquivo(conf_netbox_lista(), novo, n, 1);
    int k = 0; for (int i = 0; i < n; i++) if (!novo[i].ignorar) { if (k != i) novo[k] = novo[i]; k++; }
    n = k;
    time_t t = time(NULL);
    pthread_mutex_lock(&mx);
    for (int i = 0; i < n; i++) {
        Maq *a = &novo[i]; a->desde = t;
        for (int j = 0; j < nm; j++) {
            Maq *b = &M[j];
            if (!strcmp(a->nome, b->nome)) { a->rec_ate = b->rec_ate; a->caiu = b->caiu; }   /* reconhecimento: pelo nome */
            if (strcmp(a->nome, b->nome) || strcmp(a->ip, b->ip)) continue;   /* estado: mesmo nome e mesmo IP */
            a->estado = b->estado; a->falhas = b->falhas; a->sucessos = b->sucessos; a->ultima = b->ultima; a->desde = b->desde;
            a->acordando_ate = b->acordando_ate; memcpy(a->wol_res, b->wol_res, sizeof a->wol_res);
            if (a->pve_usar) {
                a->tem_pve = b->tem_pve; a->pve_quando = b->pve_quando; memcpy(a->pve_estado, b->pve_estado, sizeof a->pve_estado);
                memcpy(a->pve_no, b->pve_no, sizeof a->pve_no); a->pve_cpu = b->pve_cpu; a->pve_ram = b->pve_ram;
                a->pve_disco = b->pve_disco; a->pve_storage = b->pve_storage; a->pve_dias = b->pve_dias; a->pve_ncpu = b->pve_ncpu;
                memcpy(a->saude, b->saude, sizeof a->saude); memcpy(a->atencao, b->atencao, sizeof a->atencao);
            }
            memcpy(a->ssh_txt, b->ssh_txt, sizeof a->ssh_txt); a->ram = b->ram; a->disco = b->disco; a->dias = b->dias; a->carga = b->carga;
            for (int q = 0; q < a->nv && q < b->nv; q++) if (a->v[q].tipo == b->v[q].tipo && a->v[q].porta == b->v[q].porta) {
                a->v[q].ok = b->v[q].ok; a->v[q].ms = b->v[q].ms; memcpy(a->v[q].txt, b->v[q].txt, sizeof a->v[q].txt); }
        }
    }
    memcpy(M, novo, sizeof M); nm = n;
    pthread_mutex_unlock(&mx);
}

/* ---------------- reconhecimento (persistente, gravado só quando muda) ---------------- */
static int reconhecido(const Maq *m) { return m->rec_ate == -1 || (m->rec_ate > 0 && m->rec_ate > time(NULL)); }
static void rec_grava(void) {   /* chamar com mx travado */
    char tmp[260]; snprintf(tmp, sizeof tmp, "%s.novo", arq_rec()); mkdir(dir_estacao(), 0755);
    FILE *f = fopen(tmp, "w"); if (!f) return;
    fputs("# Brisa Monitor: alertas reconhecidos (nome<TAB>até, epoch; -1 = até voltar)\n", f);
    for (int i = 0; i < nm; i++) if (M[i].rec_ate) fprintf(f, "%s\t%ld\n", M[i].nome, (long)M[i].rec_ate);
    fclose(f); rename(tmp, arq_rec());
}
static void rec_carrega(void) {
    FILE *f = fopen(arq_rec(), "r"); if (!f) return;
    char l[200]; time_t t = time(NULL);
    pthread_mutex_lock(&mx);
    while (fgets(l, sizeof l, f)) {
        if (l[0] == '#') continue;
        char *tab = strchr(l, '\t'); if (!tab) continue; *tab = 0; long ate = atol(tab + 1);
        if (ate > 0 && ate <= t) continue;
        for (int i = 0; i < nm; i++) if (!strcmp(M[i].nome, l)) M[i].rec_ate = ate;
    }
    pthread_mutex_unlock(&mx); fclose(f);
}

/* ---------------- histórico de disponibilidade: 24 horas por ativo, em RAM; arquivo em lote ----------------
 * Uma linha por ativo: nome<TAB>hora_atual(epoch/3600)<TAB>ok/total × 24 (da mais velha para a mais nova).
 * ~100 bytes por ativo; gravado a cada MONITOR_HIST_LOTE s (padrão 600) e ao sair, só se mudou (poupa a NAND). */
typedef struct { char nome[40]; long hora[24]; unsigned short ok[24], tot[24]; } Hist;
static Hist HI[MAXM * 2]; static int nhi, hist_sujo;
static Hist *hist_de(const char *nome, int cria) {
    for (int i = 0; i < nhi; i++) if (!strcmp(HI[i].nome, nome)) return &HI[i];
    if (!cria || nhi >= MAXM * 2) return NULL;
    Hist *h = &HI[nhi++]; memset(h, 0, sizeof *h); snprintf(h->nome, sizeof h->nome, "%s", nome); return h;
}
static void hist_registra(const char *nome, int up) {   /* up: 1 no ar, 0 fora (desligada/sem rede não contam) */
    long hr = time(NULL) / 3600; int s = (int)(hr % 24); Hist *h = hist_de(nome, 1); if (!h) return;
    if (h->hora[s] != hr) { h->hora[s] = hr; h->ok[s] = h->tot[s] = 0; }
    if (h->tot[s] < 65000) { h->tot[s]++; if (up) h->ok[s]++; }
    hist_sujo = 1;
}
/* k = 0..23 (23 = hora atual): fração no ar, ou -1 sem dado */
static double hist_hora(const Hist *h, int k) {
    if (!h) return -1;
    long hr = time(NULL) / 3600 - 23 + k; int s = (int)(hr % 24);
    if (h->hora[s] != hr || !h->tot[s]) return -1;
    return (double)h->ok[s] / h->tot[s];
}
static double hist_total(const Hist *h) {
    long ok = 0, tot = 0; long hr = time(NULL) / 3600;
    for (int k = 0; h && k < 24; k++) { long x = hr - 23 + k; int s = (int)(x % 24); if (h->hora[s] == x) { ok += h->ok[s]; tot += h->tot[s]; } }
    return tot ? (double)ok / tot : -1;
}
static void hist_grava(void) {   /* com mx travado */
    if (!hist_sujo) return;
    char tmp[260]; snprintf(tmp, sizeof tmp, "%s.novo", arq_hist()); mkdir(dir_estacao(), 0755);
    FILE *f = fopen(tmp, "w"); if (!f) return;
    long hr = time(NULL) / 3600;
    fprintf(f, "# Brisa Monitor: disponibilidade por hora (no ar/verificações), 24 h, mais velha → mais nova\n");
    for (int i = 0; i < nhi; i++) {
        int existe = 0; for (int j = 0; j < nm && !existe; j++) if (!strcmp(M[j].nome, HI[i].nome)) existe = 1;
        if (!existe) continue;   /* ativo apagado: some do arquivo */
        fprintf(f, "%s\t%ld\t", HI[i].nome, hr);
        for (int k = 0; k < 24; k++) { long x = hr - 23 + k; int s = (int)(x % 24);
            if (HI[i].hora[s] == x) fprintf(f, "%u/%u%s", HI[i].ok[s], HI[i].tot[s], k < 23 ? "," : ""); else fprintf(f, "-%s", k < 23 ? "," : ""); }
        fputc('\n', f);
    }
    fclose(f); rename(tmp, arq_hist()); hist_sujo = 0;
}
static void hist_carrega(void) {
    FILE *f = fopen(arq_hist(), "r"); if (!f) return;
    char l[600];
    while (fgets(l, sizeof l, f)) {
        if (l[0] == '#') continue;
        char *t1 = strchr(l, '\t'); if (!t1) continue; *t1 = 0; char *t2 = strchr(t1 + 1, '\t'); if (!t2) continue;
        long hr = atol(t1 + 1); Hist *h = hist_de(l, 1); if (!h) break;
        char *sv = NULL; int k = 0;
        for (char *c = strtok_r(t2 + 1, ",\n", &sv); c && k < 24; c = strtok_r(NULL, ",\n", &sv), k++) {
            unsigned a, b; if (sscanf(c, "%u/%u", &a, &b) != 2) continue;
            long x = hr - 23 + k; int s = (int)(x % 24); h->hora[s] = x; h->ok[s] = (unsigned short)a; h->tot[s] = (unsigned short)b;
        }
    }
    fclose(f);
}

/* ---------------- verificações (sem fork, exceto SSH e curl) ---------------- */
static long agora_ms(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec * 1000L + t.tv_usec / 1000; }
static unsigned short soma(void *b, int n) {
    unsigned int s = 0; unsigned short *p = b;
    for (; n > 1; n -= 2) s += *p++;
    if (n == 1) s += *(unsigned char *)p;
    s = (s >> 16) + (s & 0xffff); s += s >> 16; return ~s;
}
static int faz_ping(const char *ip, int prazo_ms) {   /* ms ou -1. Raiz: SOCK_RAW; sem raiz (PC de teste): SOCK_DGRAM (ping_group_range) */
    struct sockaddr_in a = {0}; a.sin_family = AF_INET; if (inet_pton(AF_INET, ip, &a.sin_addr) != 1) return -1;
    int dg = 0, s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (s < 0) { s = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP); dg = 1; }
    if (s < 0) return -1;
    static unsigned short seq; unsigned short id = (unsigned short)((getpid() + (long)pthread_self()) & 0xffff);
    unsigned char pk[64] = {0}; struct icmphdr *h = (void *)pk;
    h->type = ICMP_ECHO; h->un.echo.id = htons(id); h->un.echo.sequence = htons(++seq); h->checksum = soma(pk, sizeof pk);
    long t0 = agora_ms(); int r = -1;
    if (sendto(s, pk, sizeof pk, 0, (void *)&a, sizeof a) > 0) {
        for (;;) {
            long falta = prazo_ms - (agora_ms() - t0); if (falta <= 0) break;
            fd_set fs; FD_ZERO(&fs); FD_SET(s, &fs); struct timeval tv = {falta / 1000, (falta % 1000) * 1000};
            if (select(s + 1, &fs, NULL, NULL, &tv) <= 0) break;
            unsigned char rb[256]; struct sockaddr_in de; socklen_t dl = sizeof de;
            int n = recvfrom(s, rb, sizeof rb, 0, (void *)&de, &dl);
            if (dg) {   /* sem cabeçalho IP; o kernel troca e confere o id */
                struct icmphdr *rh = (void *)rb;
                if (n >= 8 && rh->type == ICMP_ECHOREPLY && de.sin_addr.s_addr == a.sin_addr.s_addr) { r = (int)(agora_ms() - t0); break; }
                continue;
            }
            if (n < 28) continue;
            struct iphdr *iph = (void *)rb; int hl = iph->ihl * 4; if (n < hl + 8) continue;
            struct icmphdr *rh = (void *)(rb + hl);
            if (rh->type == ICMP_ECHOREPLY && ntohs(rh->un.echo.id) == id && de.sin_addr.s_addr == a.sin_addr.s_addr) { r = (int)(agora_ms() - t0); break; }
        }
    }
    close(s); return r;
}
static int conecta(const char *ip, int porta, int prazo_ms, int *ms) {   /* socket conectado ou -1 */
    struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(porta); if (inet_pton(AF_INET, ip, &a.sin_addr) != 1) return -1;
    int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return -1;
    fcntl(s, F_SETFL, O_NONBLOCK); long t0 = agora_ms();
    if (connect(s, (void *)&a, sizeof a) < 0 && errno != EINPROGRESS) { close(s); return -1; }
    fd_set fs; FD_ZERO(&fs); FD_SET(s, &fs); struct timeval tv = {prazo_ms / 1000, (prazo_ms % 1000) * 1000};
    int er = 0; socklen_t el = sizeof er;
    if (select(s + 1, NULL, &fs, NULL, &tv) <= 0 || getsockopt(s, SOL_SOCKET, SO_ERROR, &er, &el) || er) { close(s); return -1; }
    if (ms) *ms = (int)(agora_ms() - t0);
    fcntl(s, F_SETFL, 0); return s;
}
static int porta_aberta(const char *ip, int porta, int prazo_ms) { int s = conecta(ip, porta, prazo_ms, NULL); if (s >= 0) close(s); return s >= 0; }
static int faz_http(const char *ip, int porta, char *txt, size_t n) {   /* código HTTP ou -1 */
    int ms, s = conecta(ip, porta, 2000, &ms); if (s < 0) { snprintf(txt, n, "http:%d sem resposta", porta); return -1; }
    struct timeval tv = {3, 0}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    char req[160]; int k = snprintf(req, sizeof req, "HEAD / HTTP/1.0\r\nHost: %s\r\nUser-Agent: brisa-monitor\r\n\r\n", ip);
    int cod = -1; char r[128] = "";
    if (write(s, req, k) == k) { int m = read(s, r, sizeof r - 1); if (m > 12) { r[m] = 0; if (!strncmp(r, "HTTP/", 5)) cod = atoi(strchr(r, ' ') ? strchr(r, ' ') + 1 : r); } }
    close(s);
    if (cod > 0) snprintf(txt, n, "http:%d → HTTP %d", porta, cod); else snprintf(txt, n, "http:%d sem resposta", porta);
    return cod;
}
static void atualiza_saude(Maq *m);
static int faz_ssh(Maq *m, Verif *v) {
    char cmd[512], out[2048];
    snprintf(cmd, sizeof cmd, "ssh -i %s/id_ed25519 -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new "
             "-o UserKnownHostsFile=%s/known_hosts %s@%s "
             "'cat /proc/loadavg /proc/uptime; grep -E \"^(MemTotal|MemAvailable):\" /proc/meminfo; df -P / | tail -1' 2>/dev/null",
             dir_chave(), dir_chave(), v->usuario, m->ip);
    if (est_le_cmd(cmd, out, sizeof out, 12) <= 0) return 0;
    double la = -1, up = -1; long mt = 0, ma = 0; int disco = -1;
    char *sv = NULL, *l = strtok_r(out, "\n", &sv); int linha = 0;
    for (; l; l = strtok_r(NULL, "\n", &sv), linha++) {
        if (linha == 0) sscanf(l, "%lf", &la);
        else if (linha == 1) sscanf(l, "%lf", &up);
        else if (!strncmp(l, "MemTotal:", 9)) mt = atol(l + 9);
        else if (!strncmp(l, "MemAvailable:", 13)) ma = atol(l + 13);
        else { char *p = strchr(l, '%'); if (p) { while (p > l && p[-1] >= '0' && p[-1] <= '9') p--; disco = atoi(p); } }
    }
    if (la < 0) return 0;
    pthread_mutex_lock(&mx);
    m->carga = la; m->dias = up / 86400; m->ram = mt ? 100.0 * (mt - ma) / mt : -1; m->disco = disco;
    snprintf(m->ssh_txt, sizeof m->ssh_txt, "carga %.2f · RAM %.0f%% · disco %d%% · ligado %.0f d", la, m->ram, disco, m->dias);
    atualiza_saude(m);
    pthread_mutex_unlock(&mx);
    return 1;
}
static void avisa_tela(void) { if (aviso_pipe[1] >= 0) { char c = 1; if (write(aviso_pipe[1], &c, 1) < 0) {} } }
static void acende_tela(void) {
    FILE *f = fopen("/tmp/standby-tela.pid", "r"); int p = 0;
    if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); }
    if (p > 1 && access("/tmp/standby-tela.acende", F_OK) == 0) kill(p, SIGUSR2);
}
static void toca_som(void) {
    if (!op_som || access("/usr/share/estacao/alarme.wav", R_OK)) return;
    est_executa("aplay -q /usr/share/estacao/alarme.wav");
}
static void poe_aviso(const char *txt, int ruim, int seg) {
    snprintf(aviso, sizeof aviso, "%s", txt); aviso_ruim = ruim; aviso_ate = time(NULL) + seg;
}
/* Central de avisos (package/brisa-avisos): "aviso -o monitor [-a] texto". MONITOR_AVISO troca o comando (teste). */
static void notifica(const char *txt, int alerta) {
    if (sem_notifica || !txt[0]) return;
    const char *cmd = getenv("MONITOR_AVISO");
    if (!cmd || !*cmd) { if (access("/usr/bin/aviso", X_OK)) return; cmd = "aviso"; }
    char t[200]; size_t k = 0;
    for (const char *s = txt; *s && k + 1 < sizeof t; s++) t[k++] = *s == '\'' || *s == '\\' ? ' ' : *s;
    t[k] = 0;
    char c[500]; snprintf(c, sizeof c, "%s -o monitor%s '%s' </dev/null >/dev/null 2>&1", cmd, alerta ? " -a" : "", t);
    est_executa(c);
}
static void tempo_txt(long s, char *o, size_t n) {   /* "12 min", "3 h", "5 d" */
    if (s < 0) s = 0;
    if (s < 3600) snprintf(o, n, "%ld min", s / 60 ? s / 60 : 1);
    else if (s < 86400 * 2) snprintf(o, n, "%ld h", s / 3600);
    else snprintf(o, n, "%ld d", s / 86400);
}
/* "atenção" e texto de saúde: Proxmox (CPU/RAM/disco) ou SSH (carga/RAM/disco), com os limites do monitor.conf */
static void atualiza_saude(Maq *m) {
    m->atencao[0] = 0; m->saude[0] = 0;
    double cpu = -1, ram = -1, disco = -1;
    if (m->tem_pve && !strcmp(m->pve_estado, "running")) {
        cpu = m->pve_cpu; ram = m->pve_ram; disco = m->pve_storage > m->pve_disco ? m->pve_storage : m->pve_disco;
        char dsc[24] = ""; if (disco >= 0) snprintf(dsc, sizeof dsc, " · disco %.0f%%", disco);
        snprintf(m->saude, sizeof m->saude, "CPU %.0f%% · RAM %.0f%%%s · ligada %.0f d", cpu, ram, dsc, m->pve_dias);
    } else if (m->ssh_txt[0]) {
        ram = m->ram; disco = m->disco; snprintf(m->saude, sizeof m->saude, "%s", m->ssh_txt);
    }
    if (m->ssh_txt[0] && m->disco > disco) disco = m->disco;   /* SSH vê o disco de dentro (o Proxmox não, nas VMs) */
    if (cpu >= op_lim_cpu) snprintf(m->atencao, sizeof m->atencao, "CPU em %.0f%%", cpu);
    else if (ram >= op_lim_ram) snprintf(m->atencao, sizeof m->atencao, "RAM em %.0f%%", ram);
    else if (disco >= op_lim_disco) snprintf(m->atencao, sizeof m->atencao, "disco em %.0f%%", disco);
}
static void verifica(int i) {
    static Maq c; pthread_mutex_lock(&mx); if (i >= nm) { pthread_mutex_unlock(&mx); return; } c = M[i]; pthread_mutex_unlock(&mx);
    int n_ok = 0, n_tot = 0; time_t t = time(NULL);
    for (int k = 0; k < c.nv; k++) {
        Verif *v = &c.v[k]; int ms = 0;
        switch (v->tipo) {
        case V_PING: ms = faz_ping(c.ip, 1500); if (ms < 0) ms = faz_ping(c.ip, 1500);
                     v->ok = ms >= 0; v->ms = ms; if (v->ok) snprintf(v->txt, sizeof v->txt, "ping %d ms", ms); else snprintf(v->txt, sizeof v->txt, "ping sem resposta"); break;
        case V_PORTA: { int s = conecta(c.ip, v->porta, 2000, &ms); v->ok = s >= 0; v->ms = v->ok ? ms : -1; if (s >= 0) close(s);
                     if (v->ok) snprintf(v->txt, sizeof v->txt, "porta %d aberta (%d ms)", v->porta, ms); else snprintf(v->txt, sizeof v->txt, "porta %d fechada", v->porta); break; }
        case V_HTTP: { int cod = faz_http(c.ip, v->porta, v->txt, sizeof v->txt); v->ok = cod > 0 && cod < 500; break; }
        case V_SSH:
            if (t >= c.prox_ssh || v->ok < 0) { v->ok = faz_ssh(&M[i], v); c.prox_ssh = t + 300;
                snprintf(v->txt, sizeof v->txt, v->ok ? "SSH %s ok" : "SSH %s falhou", v->usuario); }
            continue;   /* SSH não decide se a máquina está de pé (só traz números) */
        }
        n_tot++; if (v->ok) n_ok++;
    }
    char notif[200] = ""; int alerta = 0, rec_mudou = 0, mudou = 0;
    pthread_mutex_lock(&mx);
    if (i < nm && !strcmp(M[i].nome, c.nome)) {
        Maq *m = &M[i]; int antes = m->estado, parc0 = m->parcial;
        int ok_geral = n_tot ? n_ok > 0 : (c.nv && c.v[0].ok == 1);   /* só SSH: vale o SSH */
        int parada_pve = m->tem_pve && t - m->pve_quando < 300 && !strcmp(m->pve_estado, "stopped");
        for (int k = 0; k < c.nv && k < m->nv; k++) if (m->v[k].ok != c.v[k].ok) mudou = 1;
        m->parcial = n_ok > 0 && n_ok < n_tot; memcpy(m->v, c.v, sizeof m->v); m->prox_ssh = c.prox_ssh; m->ultima = t; m->checando = 0;
        if (ok_geral) {
            m->falhas = 0;
            if (++m->sucessos >= 2 || m->estado != E_FORA) {
                if (m->estado == E_FORA && m->caiu) {
                    char q[24]; tempo_txt(t - m->desde, q, sizeof q);
                    snprintf(notif, sizeof notif, "%s voltou (fora por %s)", m->nome, q); poe_aviso(notif, 0, 30);
                }
                if (m->estado == E_FORA) { m->caiu = 0; if (m->rec_ate) { m->rec_ate = 0; rec_mudou = 1; } }
                if (m->acordando_ate) {   /* pedido de ligar atendido */
                    long seg = (long)(t - (m->acordando_ate - wol_prazo())); if (seg < 0) seg = 0;
                    snprintf(m->wol_res, sizeof m->wol_res, "respondeu"); mudou = 1;
                    if (!notif[0]) { snprintf(notif, sizeof notif, "%s respondeu depois do Ligar (%ld s)", m->nome, seg); poe_aviso(notif, 0, 30); }
                }
                m->estado = E_OK; m->acordando_ate = 0;
            }
        } else if (parada_pve || m->desligada_ok) {
            /* parada de propósito: o Proxmox diz "stopped" (ou o NetBox marca como offline). Cinza, sem alarme de queda. */
            if (m->estado == E_OK) { char a[160]; snprintf(a, sizeof a, "%s foi desligada%s", m->nome, parada_pve ? " (Proxmox)" : ""); poe_aviso(a, 0, 120); }
            m->estado = E_DESLIGADA; m->sucessos = 0; m->falhas = 0;
        } else {
            m->sucessos = 0;
            if (++m->falhas >= 3 && m->estado != E_FORA) {
                int era_ok = m->estado == E_OK; m->estado = E_FORA;
                if (era_ok) {
                    m->caiu = 1;
                    if (!reconhecido(m)) { snprintf(notif, sizeof notif, "%s fora do ar", m->nome); alerta = 1; poe_aviso(notif, 1, 600); acende_tela(); toca_som(); }
                }
            } else if ((m->estado == E_NOVO || m->estado == E_SEMREDE) && m->falhas >= 1) m->estado = E_FORA;
        }
        if (m->estado != antes) { m->desde = t; mudou = 1; }
        if (m->parcial != parc0) mudou = 1;
        if (m->estado == E_OK || m->estado == E_FORA) hist_registra(m->nome, m->estado == E_OK);
        if (rec_mudou) rec_grava();
    }
    pthread_mutex_unlock(&mx);
    notifica(notif, alerta);
    if (mudou || !strcmp(det_nome, c.nome)) avisa_tela();   /* só redesenha se algo visível mudou (CPU em repouso) */
}
static int wifi_ok(void) {
    if (getenv("MONITOR_SEM_WIFI_CHECK")) return 1;
    char e[24]; if (!est_wifi("estado", e, sizeof e)) return 1;   /* sem vigia-wifi (notebook): segue */
    return !strcmp(e, "conectado");
}

/* ---------------- APIs (NetBox, Proxmox) por curl, com o token num arquivo temporário ---------------- */
#define MAX_RESP (3 << 20)
/* GET em JSON; "fixture" = nome do arquivo de teste em $MONITOR_FIXTURES (teste automático, sem rede).
   Devolve buffer alocado (liberar) ou NULL. */
static char *busca(const char *url, const char *cabecalho, const char *fixture, char *erro, size_t ne) {
    char *buf = malloc(MAX_RESP); if (!buf) return NULL; buf[0] = 0;
    const char *fx = getenv("MONITOR_FIXTURES");
    if (fx && *fx) {
        char arq[300]; snprintf(arq, sizeof arq, "%s/%s.json", fx, fixture);
        FILE *f = fopen(arq, "r"); if (!f) { snprintf(erro, ne, "sem %s", arq); free(buf); return NULL; }
        size_t n = fread(buf, 1, MAX_RESP - 1, f); buf[n] = 0; fclose(f); return buf;
    }
    char cfg[] = "/tmp/monitor-curl.XXXXXX"; int fd = mkstemp(cfg);
    if (fd < 0) { snprintf(erro, ne, "sem arquivo temporário"); free(buf); return NULL; }
    FILE *f = fdopen(fd, "w");
    fprintf(f, "header = \"Accept: application/json\"\nheader = \"%s\"\nurl = \"%s\"\n", cabecalho, url); fclose(f);
    char cmd[400]; snprintf(cmd, sizeof cmd, "curl -sSk -m 20 -w '\\n%%{http_code}' -K %s 2>&1", cfg);
    int n = est_le_cmd(cmd, buf, MAX_RESP, 25);
    unlink(cfg);
    /* última linha = código HTTP */
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
    char *ul = n > 0 ? strrchr(buf, '\n') : NULL; int cod = ul ? atoi(ul + 1) : (n > 0 ? atoi(buf) : 0);
    if (ul) *ul = 0;
    if (cod != 200) {
        char r[80]; snprintf(r, sizeof r, "%s", ul ? buf : (n > 0 ? buf : "")); r[strcspn(r, "\n")] = 0;
        if (cod == 401 || cod == 403) snprintf(erro, ne, "token recusado (HTTP %d)", cod);
        else if (cod) snprintf(erro, ne, "HTTP %d", cod);
        else snprintf(erro, ne, "sem resposta (%s)", r[0] ? r : "rede bloqueada?");
        free(buf); return NULL;
    }
    return buf;
}
/* lê "chave=valor" de um arquivo de segredos (root 600) */
static int le_segredo(const char *arq, const char *chave, char *out, size_t n) {
    char p[260]; snprintf(p, sizeof p, "%s/%s", dir_chave(), arq); out[0] = 0;
    FILE *f = fopen(p, "r"); if (!f) return 0;
    char l[600]; size_t k = strlen(chave);
    while (fgets(l, sizeof l, f)) { apara(l); if (!strncmp(l, chave, k) && l[k] == '=') { snprintf(out, n, "%s", l + k + 1); break; } }
    fclose(f); return out[0] != 0;
}

/* ----- NetBox → monitor-netbox.conf ----- */
typedef struct { int id; char nome[40], ip[48], mac[24], papel[48], plataforma[64], tags[128], estado[16], bcast[20]; int vm, mascara; } NbItem;
typedef struct { int id, dispositivo, gerencia; char mac[24]; } NbIf;
static int contem(const char *s, const char *const *lista) { for (; *lista; lista++) if (strstr(s, *lista)) return 1; return 0; }
static void ip_e_broadcast(const char *cidr, NbItem *it) {
    char b[64]; snprintf(b, sizeof b, "%s", cidr); char *barra = strchr(b, '/'); int len = 24;
    if (barra) { *barra = 0; len = atoi(barra + 1); }
    snprintf(it->ip, sizeof it->ip, "%s", b); it->mascara = len; it->bcast[0] = 0;
    struct in_addr a; if (inet_pton(AF_INET, b, &a) != 1 || len < 8 || len > 30) return;
    uint32_t h = ntohl(a.s_addr), mk = len ? 0xffffffffu << (32 - len) : 0; a.s_addr = htonl(h | ~mk);
    inet_ntop(AF_INET, &a, it->bcast, sizeof it->bcast);
}
static int nb_lista(const char *base, const char *cab, const char *caminho, const char *fixture, void (*cada)(Jm *, int, void *), void *u, char *erro, size_t ne) {
    char url[600]; snprintf(url, sizeof url, "%s%s", base, caminho); int total = 0;
    for (int pag = 0; pag < 20 && url[0]; pag++) {
        char fxn[64]; snprintf(fxn, sizeof fxn, pag ? "%s-%d" : "%s", fixture, pag + 1);
        char *r = busca(url, cab, fxn, erro, ne); if (!r) return pag ? total : -1;
        Jm j; if (jm_le(&j, r)) { snprintf(erro, ne, "resposta inválida em %s", fixture); free(r); return -1; }
        int res = jm_chave(&j, 0, "results");
        for (int f = jm_filho(&j, res, 0); f >= 0; f = jm_prox(&j, res, f)) { cada(&j, f, u); total++; }
        int prox = jm_chave(&j, 0, "next"); url[0] = 0;
        const char *fx = getenv("MONITOR_FIXTURES");
        if (!jm_nulo(&j, prox) && !(fx && *fx)) jm_txt(&j, prox, url, sizeof url);
        else if (!jm_nulo(&j, prox)) { snprintf(url, sizeof url, "x"); }   /* teste: há página 2 na fixture */
        jm_solta(&j); free(r);
    }
    return total;
}
typedef struct { NbItem *it; int n, max; int vm; } ColItens;
typedef struct { NbIf *f; int n, max; } ColIfs;
typedef struct { int iface; char ip[48]; } NbIp;
typedef struct { NbIp *p; int n, max; } ColIps;
static void lista_tags(Jm *j, int obj, char *out, size_t n) {
    int t = jm_chave(j, obj, "tags"); out[0] = 0; size_t k = 0;
    for (int f = jm_filho(j, t, 0); f >= 0 && k + 2 < n; f = jm_prox(j, t, f)) {
        char s[48]; jm_txt(j, jm_chave(j, f, "slug"), s, sizeof s); if (!s[0]) jm_txt(j, jm_chave(j, f, "name"), s, sizeof s);
        k += snprintf(out + k, n - k, "%s ", s);
    }
    minusculas(out);
}
static void cada_item(Jm *j, int f, void *u) {
    ColItens *c = u; if (c->n >= c->max) return;
    NbItem *it = &c->it[c->n]; memset(it, 0, sizeof *it); it->vm = c->vm;
    it->id = (int)jm_num(j, jm_chave(j, f, "id"));
    jm_txt(j, jm_chave(j, f, "name"), it->nome, sizeof it->nome); if (!it->nome[0]) return;
    char cidr[64]; jm_txt(j, jm_caminho(j, f, "primary_ip4.address"), cidr, sizeof cidr);
    if (!cidr[0]) jm_txt(j, jm_caminho(j, f, "primary_ip.address"), cidr, sizeof cidr);
    if (!cidr[0] || strchr(cidr, ':')) return;   /* sem IPv4 principal: não dá para vigiar */
    ip_e_broadcast(cidr, it);
    char a[48], b[48];
    jm_txt(j, jm_caminho(j, f, "role.slug"), a, sizeof a); jm_txt(j, jm_caminho(j, f, "role.name"), b, sizeof b);
    if (!a[0]) jm_txt(j, jm_caminho(j, f, "device_role.slug"), a, sizeof a);
    snprintf(it->papel, sizeof it->papel, "%s %s", a, b); minusculas(it->papel);
    jm_txt(j, jm_caminho(j, f, "platform.slug"), a, sizeof a); jm_txt(j, jm_caminho(j, f, "platform.name"), b, sizeof b);
    snprintf(it->plataforma, sizeof it->plataforma, "%s %s", a, b); minusculas(it->plataforma);
    lista_tags(j, f, it->tags, sizeof it->tags);
    jm_txt(j, jm_caminho(j, f, "status.value"), it->estado, sizeof it->estado);
    if (!it->estado[0]) jm_txt(j, jm_chave(j, f, "status"), it->estado, sizeof it->estado);
    c->n++;
}
static void cada_if(Jm *j, int f, void *u) {
    ColIfs *c = u; if (c->n >= c->max) return;
    NbIf *x = &c->f[c->n]; memset(x, 0, sizeof *x);
    x->id = (int)jm_num(j, jm_chave(j, f, "id")); x->dispositivo = (int)jm_num(j, jm_caminho(j, f, "device.id"));
    char g[8]; jm_txt(j, jm_chave(j, f, "mgmt_only"), g, sizeof g); x->gerencia = !strcmp(g, "true");
    jm_txt(j, jm_caminho(j, f, "primary_mac_address.mac_address"), x->mac, sizeof x->mac);
    if (!x->mac[0]) jm_txt(j, jm_chave(j, f, "mac_address"), x->mac, sizeof x->mac);
    if (x->mac[0]) { minusculas(x->mac); c->n++; }
}
static void cada_ip(Jm *j, int f, void *u) {
    ColIps *c = u; if (c->n >= c->max) return;
    NbIp *p = &c->p[c->n]; char cidr[64], tipo[40];
    jm_txt(j, jm_chave(j, f, "assigned_object_type"), tipo, sizeof tipo); if (strcmp(tipo, "dcim.interface")) return;
    p->iface = (int)jm_num(j, jm_chave(j, f, "assigned_object_id"));
    jm_txt(j, jm_chave(j, f, "address"), cidr, sizeof cidr); char *b = strchr(cidr, '/'); if (b) *b = 0;
    snprintf(p->ip, sizeof p->ip, "%s", cidr); c->n++;
}
static const char *const PAL_REDE[] = {"switch", "firewall", "router", "roteador", "access-point", "access point", "wireless", "wifi",
                                       "rede", "network", "modem", "gateway", "wlc", "fortigate", NULL};
static const char *const PAL_WIN[] = {"windows", "win-", "win1", "win2", "winserver", "microsoft", NULL};
static const char *const PAL_LNX[] = {"linux", "ubuntu", "debian", "centos", "rocky", "alma", "red hat", "rhel", "fedora", "suse",
                                      "alpine", "arch", "proxmox", "openmediavault", "truenas", "docker", NULL};
/* classificação "inteligente": NetBox primeiro (papel, plataforma, etiquetas), depois o nome, depois as portas */
static int classifica(const NbItem *it, const char **motivo) {
    char nome[48]; snprintf(nome, sizeof nome, "%s", it->nome); minusculas(nome);
    char tudo[300]; snprintf(tudo, sizeof tudo, "%s %s %s", it->papel, it->plataforma, it->tags);
    if (!it->vm) {
        if (contem(tudo, PAL_REDE)) { *motivo = "papel/etiqueta de rede"; return G_REDE; }
        if (!strncmp(nome, "sw", 2) || !strncmp(nome, "fgt", 3) || !strncmp(nome, "ap-", 3)) { *motivo = "nome de ativo de rede"; return G_REDE; }
        *motivo = "dispositivo físico"; return G_FISICO;
    }
    if (contem(tudo, PAL_WIN)) { *motivo = "plataforma Windows"; return G_WINDOWS; }
    if (contem(tudo, PAL_LNX)) { *motivo = "plataforma Linux"; return G_LINUX; }
    if (strstr(nome, "win") || strstr(nome, "w2k") || strstr(nome, "ad-") || strstr(nome, "dc0")) { *motivo = "nome (win)"; return G_WINDOWS; }
    if (strstr(nome, "lnx") || strstr(nome, "linux") || strstr(nome, "ubuntu") || strstr(nome, "debian")) { *motivo = "nome (lnx)"; return G_LINUX; }
    if (porta_aberta(it->ip, 3389, 700) || porta_aberta(it->ip, 5985, 500)) { *motivo = "porta 3389/5985 aberta"; return G_WINDOWS; }
    if (porta_aberta(it->ip, 22, 700)) { *motivo = "porta 22 aberta"; return G_LINUX; }
    *motivo = "sem pistas (Linux por padrão)"; return G_LINUX;
}
/* importa; devolve o número de máquinas gravadas (ou -1) e um resumo em import_txt */
static int importa_netbox(void) {
    char url[200], token[200], cab[260], erro[120] = "";
    if (!le_segredo("netbox.conf", "url", url, sizeof url) || !le_segredo("netbox.conf", "token", token, sizeof token)) {
        snprintf(import_txt, sizeof import_txt, "Falta %s/netbox.conf (url= e token=)", dir_chave()); return -1;
    }
    size_t ul = strlen(url); while (ul && url[ul - 1] == '/') url[--ul] = 0;
    /* token v2 (NetBox 4.5+: "nbt_<chave>.<segredo>") vai como Bearer; o antigo (40 hex) como Token */
    snprintf(cab, sizeof cab, "Authorization: %s %s", !strncmp(token, "nbt_", 4) ? "Bearer" : "Token", token);
    memset(token, 0, sizeof token);
    static NbItem itens[MAXM * 2]; static NbIf ifs[1500]; static NbIp ips[1500];
    ColItens ci = {itens, 0, MAXM * 2, 0}; ColIfs cf = {ifs, 0, 1500}; ColIps cp = {ips, 0, 1500};
    int r = nb_lista(url, cab, "/api/dcim/devices/?limit=500&status=active&fields=id,name,role,platform,primary_ip4,status,tags",
                     "netbox-dispositivos", cada_item, &ci, erro, sizeof erro);
    if (r < 0) { snprintf(import_txt, sizeof import_txt, "NetBox: %s", erro); memset(cab, 0, sizeof cab); return -1; }
    int nd = ci.n; ci.vm = 1;
    r = nb_lista(url, cab, "/api/virtualization/virtual-machines/?limit=500&fields=id,name,role,platform,primary_ip4,status,tags",
                 "netbox-vms", cada_item, &ci, erro, sizeof erro);
    if (r < 0) { snprintf(import_txt, sizeof import_txt, "NetBox (VMs): %s", erro); memset(cab, 0, sizeof cab); return -1; }
    /* MACs só para os físicos (WOL): interface do IP principal; senão a 1ª que não é de gerência */
    if (nd) {
        nb_lista(url, cab, "/api/dcim/interfaces/?limit=1000&fields=id,device,name,mgmt_only,mac_address,primary_mac_address",
                 "netbox-interfaces", cada_if, &cf, erro, sizeof erro);
        nb_lista(url, cab, "/api/ipam/ip-addresses/?limit=1000&assigned_object_type=dcim.interface&fields=address,assigned_object_type,assigned_object_id",
                 "netbox-ips", cada_ip, &cp, erro, sizeof erro);
    }
    memset(cab, 0, sizeof cab);
    char tmp[260]; snprintf(tmp, sizeof tmp, "%s.novo", conf_netbox_lista());
    mkdir(dir_estacao(), 0755);
    FILE *f = fopen(tmp, "w"); if (!f) { snprintf(import_txt, sizeof import_txt, "Não consegui gravar %s", tmp); return -1; }
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); char h[32]; strftime(h, sizeof h, "%d/%m %H:%M", &tm);
    fprintf(f, "# Gerado pelo Brisa Monitor a partir do NetBox em %s. Não editar: mude pelo app (ativo → Editar); a mudança\n"
               "# fica no monitor.conf (nb=nome) e vale também depois da próxima importação.\n", h);
    int cont[6] = {0}, n = 0;
    for (int i = 0; i < ci.n && n < MAXM; i++) {
        NbItem *it = &itens[i]; const char *mot = "";
        if (it->vm && strcmp(it->estado, "active") && strcmp(it->estado, "offline")) continue;   /* planejada, desativada… */
        int g = classifica(it, &mot);
        if (!it->vm) {
            int alvo = -1;   /* interface que tem o IP principal */
            for (int k = 0; k < cp.n && alvo < 0; k++) if (!strcmp(ips[k].ip, it->ip)) alvo = ips[k].iface;
            for (int k = 0; k < cf.n && !it->mac[0]; k++) if (ifs[k].id == alvo) snprintf(it->mac, sizeof it->mac, "%s", ifs[k].mac);
            for (int k = 0; k < cf.n && !it->mac[0]; k++) if (ifs[k].dispositivo == it->id && !ifs[k].gerencia) snprintf(it->mac, sizeof it->mac, "%s", ifs[k].mac);
        }
        int win = g == G_WINDOWS || (g == G_FISICO && contem(it->plataforma, PAL_WIN));
        const char *ver = g == G_REDE ? "ping" : win ? "ping,porta:3389" : "ping,porta:22";
        char verx[64]; snprintf(verx, sizeof verx, "%s%s", ver, strstr(it->papel, "hypervisor") || strstr(it->plataforma, "proxmox") ? ",porta:8006" : "");
        fprintf(f, "%-22s | %-15s | %-24s | %-17s | grupo=%s%s%s%s motivo=%s\n", it->nome, it->ip, verx, it->mac, G_CHAVE[g],
                !strcmp(it->estado, "offline") ? " desligada_ok=1" : "",
                g == G_FISICO && it->bcast[0] ? " wol_destino=" : "", g == G_FISICO && it->bcast[0] ? it->bcast : "", mot);
        cont[g]++; n++;
    }
    fclose(f);
    rename(tmp, conf_netbox_lista());
    snprintf(import_txt, sizeof import_txt, _("NetBox: %d máquinas (%d físicos, %d rede, %d Linux, %d Windows)"),
             n, cont[G_FISICO], cont[G_REDE], cont[G_LINUX], cont[G_WINDOWS]);
    return n;
}

/* ----- Proxmox: GET /api2/json/cluster/resources (uma chamada traz nós, VMs, contêineres e storages) ----- */
static time_t pve_prox;
static char pve_txt[120];
static void proxmox_le(void) {
    char p[260]; snprintf(p, sizeof p, "%s/proxmox.conf", dir_chave());
    FILE *f = fopen(p, "r"); if (!f) return;
    char l[600]; int hosts = 0, ok = 0; pve_txt[0] = 0;
    while (fgets(l, sizeof l, f)) {
        apara(l); if (!l[0] || l[0] == '#') continue;
        char *b = strchr(l, '|'); if (!b) continue; *b = 0; char *url = l, *tok = b + 1; apara(url); apara(tok);
        size_t ul = strlen(url); while (ul && url[ul - 1] == '/') url[--ul] = 0;
        char cab[400], full[300], erro[120] = "", fx[16];
        snprintf(cab, sizeof cab, "Authorization: PVEAPIToken=%s", tok);
        snprintf(full, sizeof full, "%s/api2/json/cluster/resources", url); snprintf(fx, sizeof fx, "pve-%d", ++hosts);
        memset(l, 0, sizeof l);
        char *r = busca(full, cab, fx, erro, sizeof erro); memset(cab, 0, sizeof cab);
        if (!r) { snprintf(pve_txt, sizeof pve_txt, "Proxmox %d: %s", hosts, erro); continue; }
        Jm j; if (jm_le(&j, r)) { free(r); continue; }
        ok++;
        int dados = jm_chave(&j, 0, "data"); time_t t = time(NULL);
        /* 1ª passada: storages (pior % por nó) */
        struct { char no[32]; double pct; } st[16]; int nst = 0;
        for (int it = jm_filho(&j, dados, 0); it >= 0; it = jm_prox(&j, dados, it)) {
            char tipo[16]; jm_txt(&j, jm_chave(&j, it, "type"), tipo, sizeof tipo);
            if (strcmp(tipo, "storage")) continue;
            double md = jm_num(&j, jm_chave(&j, it, "maxdisk")), dd = jm_num(&j, jm_chave(&j, it, "disk")); if (md <= 0) continue;
            char no[32]; jm_txt(&j, jm_chave(&j, it, "node"), no, sizeof no); int k;
            for (k = 0; k < nst && strcmp(st[k].no, no); k++) {}
            if (k == nst && nst < 16) { snprintf(st[nst].no, sizeof st[nst].no, "%s", no); st[nst++].pct = 0; }
            if (k < 16 && 100 * dd / md > st[k].pct) st[k].pct = 100 * dd / md;
        }
        pthread_mutex_lock(&mx);
        for (int it = jm_filho(&j, dados, 0); it >= 0; it = jm_prox(&j, dados, it)) {
            char tipo[16], nome[48], est[16], no[32];
            jm_txt(&j, jm_chave(&j, it, "type"), tipo, sizeof tipo);
            int eh_no = !strcmp(tipo, "node"); if (!eh_no && strcmp(tipo, "qemu") && strcmp(tipo, "lxc")) continue;
            jm_txt(&j, jm_chave(&j, it, eh_no ? "node" : "name"), nome, sizeof nome);
            jm_txt(&j, jm_chave(&j, it, "status"), est, sizeof est); jm_txt(&j, jm_chave(&j, it, "node"), no, sizeof no);
            if (eh_no) snprintf(est, sizeof est, "%s", strcmp(est, "online") ? "stopped" : "running");
            for (int i = 0; i < nm; i++) {
                Maq *m = &M[i]; if (!m->pve_usar || (strcasecmp(m->nome, nome) && strcasecmp(m->nb, nome))) continue;
                m->tem_pve = 1; m->pve_quando = t; snprintf(m->pve_estado, sizeof m->pve_estado, "%s", est);
                snprintf(m->pve_no, sizeof m->pve_no, "%s", no);
                double mm = jm_num(&j, jm_chave(&j, it, "maxmem")), md = jm_num(&j, jm_chave(&j, it, "maxdisk"));
                m->pve_cpu = 100 * jm_num(&j, jm_chave(&j, it, "cpu")); m->pve_ncpu = (int)jm_num(&j, jm_chave(&j, it, "maxcpu"));
                m->pve_ram = mm > 0 ? 100 * jm_num(&j, jm_chave(&j, it, "mem")) / mm : -1;
                double dd = jm_num(&j, jm_chave(&j, it, "disk"));
                m->pve_disco = md > 0 && dd > 0 ? 100 * dd / md : -1;   /* VM (qemu) sem agente: disk = 0 → desconhecido */
                m->pve_dias = jm_num(&j, jm_chave(&j, it, "uptime")) / 86400; m->pve_storage = -1;
                if (eh_no) for (int k = 0; k < nst; k++) if (!strcmp(st[k].no, nome)) m->pve_storage = st[k].pct;
                atualiza_saude(m);
            }
        }
        pthread_mutex_unlock(&mx);
        jm_solta(&j); free(r);
    }
    fclose(f);
    if (hosts && ok == hosts) snprintf(pve_txt, sizeof pve_txt, "Proxmox: %d host%s ok", hosts, hosts > 1 ? "s" : "");
}


static void *vigia(void *u) {
    (void)u; static time_t prox[MAXM];
    int intervalo = env_int("MONITOR_INTERVALO", 30), intervalo_fora = env_int("MONITOR_INTERVALO", 20);
    int lote = env_int("MONITOR_HIST_LOTE", 600); time_t hist_prox = time(NULL) + lote;
    for (;;) {
        if (conf_mudou) { conf_mudou = 0; le_conf(); memset(prox, 0, sizeof prox); pve_prox = 0; avisa_tela(); }
        if (pedir_importa) {
            pedir_importa = 0; snprintf(import_txt, sizeof import_txt, "Importando do NetBox…"); avisa_tela();
            int n = importa_netbox(); poe_aviso(import_txt, n < 0, n < 0 ? 20 : 10);
            if (n >= 0) { le_conf(); memset(prox, 0, sizeof prox); pve_prox = 0; }
            avisa_tela();
        }
        if (pedir_agora) { pedir_agora = 0; memset(prox, 0, sizeof prox); pve_prox = 0; }
        time_t t = time(NULL);
        /* reconhecimento vencido: volta a alertar se ainda está fora */
        { char re[200] = ""; int mud = 0;
          pthread_mutex_lock(&mx);
          for (int i = 0; i < nm; i++) if (M[i].rec_ate > 0 && t >= M[i].rec_ate) {
              M[i].rec_ate = 0; mud = 1;
              if (M[i].estado == E_FORA) { snprintf(re, sizeof re, "%s continua fora do ar", M[i].nome); poe_aviso(re, 1, 600); }
          }
          if (mud) rec_grava();
          for (int i = 0; i < nm; i++) {
              if (M[i].acordando_ate && t >= M[i].acordando_ate && M[i].estado != E_OK) {   /* Ligar sem resposta no prazo */
                  M[i].acordando_ate = 0; snprintf(M[i].wol_res, sizeof M[i].wol_res, "nao_respondeu"); mud = 1;
                  if (!re[0]) { snprintf(re, sizeof re, "%s não respondeu ao Ligar em %d min", M[i].nome, (wol_prazo() + 59) / 60); poe_aviso(re, 1, 30); }
              }
              if (M[i].acordando_ate && prox[i] > t + 5) prox[i] = t + 5;   /* ligando: ping a cada 5 s */
          }
          if (hist_sujo && t >= hist_prox) { hist_grava(); hist_prox = t + lote; }
          pthread_mutex_unlock(&mx);
          if (re[0]) { notifica(re, 1); acende_tela(); }
          if (mud) avisa_tela(); }
        if (!wifi_ok()) {
            pthread_mutex_lock(&mx); for (int i = 0; i < nm; i++) { if (M[i].estado != E_SEMREDE) M[i].desde = t; M[i].estado = E_SEMREDE; M[i].falhas = M[i].sucessos = 0; } pthread_mutex_unlock(&mx);
            avisa_tela(); sleep(5); continue;
        }
        int fez = 0;
        if (t >= pve_prox) { proxmox_le(); pve_prox = time(NULL) + 60; fez = 1; avisa_tela(); }
        for (int i = 0; i < nm && !pedir_agora && !pedir_importa && !conf_mudou; i++) if (t >= prox[i]) {
            verifica(i); fez = 1;
            pthread_mutex_lock(&mx); int fora = i < nm && M[i].estado == E_FORA; pthread_mutex_unlock(&mx);
            prox[i] = time(NULL) + (fora ? intervalo_fora : intervalo);
        }
        if (!fez) sleep(1);
    }
    return NULL;
}

/* ---------------- Wake-on-LAN ----------------
 * Pacote mágico (6×FF + 16×MAC, 102 bytes) por UDP, portas @wol_portas (padrão 9 e 7), para:
 *   1. o broadcast dirigido da rede do ativo (wol_destino; sem ele, o /24 do IP: 192.168.10.30 → 192.168.10.255);
 *   2. 255.255.255.255 (rede do próprio tablet);
 *   3. o IP do ativo (funciona enquanto o roteador ainda lembra o ARP dele);
 *   4. o relé (wol_rele / @wol_rele = host:porta, padrão 40009): um host da rede dos servidores que repete o pacote em
 *      broadcast local (projetos/brisa-wol-rele);
 *   5. repetidor por SSH (wol_ssh / @wol_ssh), como na 0.2. */
static int le_mac(const char *s, unsigned char *m) {
    unsigned int v[6]; if (sscanf(s, "%x%*[:-]%x%*[:-]%x%*[:-]%x%*[:-]%x%*[:-]%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return 0;
    for (int i = 0; i < 6; i++) { if (v[i] > 255) return 0; m[i] = (unsigned char)v[i]; }
    return 1;
}
static void bcast24(const char *ip, char *o, size_t n) {
    struct in_addr a; o[0] = 0; if (inet_pton(AF_INET, ip, &a) != 1) return;
    uint32_t h = ntohl(a.s_addr) | 0xff; a.s_addr = htonl(h); inet_ntop(AF_INET, &a, o, n);
}
static int acorda(int i) {
    Maq c; pthread_mutex_lock(&mx); c = M[i]; pthread_mutex_unlock(&mx);
    unsigned char mac[6], pk[102]; char a[200];
    if (!le_mac(c.mac, mac)) { snprintf(a, sizeof a, _("%s: sem MAC válido (edite o ativo)"), c.nome); poe_aviso(a, 1, 8); return 0; }
    const char *rep = c.wol_ssh[0] ? c.wol_ssh : op_wol_ssh;
    if (rep[0]) {   /* repetidor por SSH: uma máquina da mesma rede manda o pacote */
        char cmd[400], out[256];
        snprintf(cmd, sizeof cmd, "ssh -i %s/id_ed25519 -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=%s/known_hosts %s "
                 "'wakeonlan %s || etherwake %s || ether-wake %s' 2>&1", dir_chave(), dir_chave(), rep, c.mac, c.mac, c.mac);
        est_le_cmd(cmd, out, sizeof out, 15);
    }
    memset(pk, 0xff, 6); for (int k = 0; k < 16; k++) memcpy(pk + 6 + k * 6, mac, 6);
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
    int um = 1; setsockopt(s, SOL_SOCKET, SO_BROADCAST, &um, sizeof um);
    char dirigido[48]; if (c.wol_destino[0]) snprintf(dirigido, sizeof dirigido, "%s", c.wol_destino); else bcast24(c.ip, dirigido, sizeof dirigido);
    const char *dest[3] = {dirigido, "255.255.255.255", c.ip}; int env = 0;
    struct sockaddr_in sa = {0}; sa.sin_family = AF_INET;
    for (int k = 0; k < 3; k++) {
        if (!dest[k][0] || inet_pton(AF_INET, dest[k], &sa.sin_addr) != 1) continue;
        if (k == 2 && !strcmp(dest[2], dest[0])) continue;
        int np = c.wol_porta ? 1 : op_n_wol_portas;
        for (int p = 0; p < np; p++) { sa.sin_port = htons(c.wol_porta ? c.wol_porta : op_wol_portas[p]);
            for (int r = 0; r < 2; r++) if (sendto(s, pk, sizeof pk, 0, (void *)&sa, sizeof sa) == (ssize_t)sizeof pk) env++; }
    }
    const char *rele = c.wol_rele[0] ? c.wol_rele : op_wol_rele; int via_rele = 0;
    if (rele[0]) {   /* relé: host:porta (o host pode ser nome; resolvido aqui, uma vez por toque) */
        char h[64]; snprintf(h, sizeof h, "%s", rele); char *dp = strrchr(h, ':'); int porta = 40009;
        if (dp) { *dp = 0; porta = atoi(dp + 1) > 0 ? atoi(dp + 1) : 40009; }
        struct addrinfo dica = {0}, *res = NULL; dica.ai_family = AF_INET; dica.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(h, NULL, &dica, &res) == 0 && res) {
            struct sockaddr_in r = *(struct sockaddr_in *)res->ai_addr; r.sin_port = htons(porta);
            for (int k = 0; k < 2; k++) if (sendto(s, pk, sizeof pk, 0, (void *)&r, sizeof r) == (ssize_t)sizeof pk) via_rele = 1;
            freeaddrinfo(res);
        }
    }
    close(s);
    pthread_mutex_lock(&mx); if (i < nm && !strcmp(M[i].nome, c.nome)) { M[i].acordando_ate = time(NULL) + wol_prazo(); snprintf(M[i].wol_res, sizeof M[i].wol_res, "ligando"); } pthread_mutex_unlock(&mx);
    if (via_rele) snprintf(a, sizeof a, _("Pedido de ligar enviado para %s (direto e pelo relé)"), c.nome);
    else snprintf(a, sizeof a, _("Pedido de ligar enviado para %s (%d pacotes)"), c.nome, env);
    poe_aviso(a, env == 0 && !via_rele, 8); pedir_agora = 1;
    return env > 0 || via_rele;
}
static void chave_ssh(void) {
    char pub[300], cmd[400], out[600];
    snprintf(pub, sizeof pub, "%s/id_ed25519.pub", dir_chave());
    if (access(pub, F_OK)) {
        snprintf(cmd, sizeof cmd, "mkdir -p %s && chmod 700 %s && ssh-keygen -q -t ed25519 -N '' -C brisa-monitor -f %s/id_ed25519 </dev/null", dir_chave(), dir_chave(), dir_chave());
        est_le_cmd(cmd, out, sizeof out, 20);
    }
    FILE *f = fopen(pub, "r"); if (!f) { poe_aviso(_("Não consegui criar a chave SSH"), 1, 8); return; }
    char l[400] = ""; if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); l[strcspn(l, "\n")] = 0;
    char linha[700];
    snprintf(linha, sizeof linha, "command=\"cat /proc/loadavg /proc/uptime; grep -E '^(MemTotal|MemAvailable):' /proc/meminfo; df -P / | tail -1\",no-pty,no-port-forwarding,no-agent-forwarding,no-X11-forwarding %s", l);
    if (d) est_copia_dp(d, linha); else est_copia(linha);
    poe_aviso(_("Linha do authorized_keys copiada (cole no servidor Linux)"), 0, 10);
}

/* ======================================================================== desenho (visual da Loja 4.0) */
static const char *AMARELO = "#e8a317", *CINZA = "#8a9bb0", *ROXO = "#8b5cf6";
enum { Z_PAINEL = 1, Z_VERIFICA, Z_MAIS, Z_NOVO, Z_BANNER, Z_TOAST, Z_LISTA,
       Z_CHIP = 10,
       Z_VOLTAR = 20, Z_EDITAR, Z_LIGAR_D, Z_VERIF_D, Z_RECON, Z_DESRECON, Z_DET,
       Z_M_NOVO = 30, Z_M_IMPORTA, Z_M_CHAVE, Z_M_VERIF, Z_M_FORA, Z_M_PAINEL,
       Z_R_30 = 40, Z_R_2H, Z_R_1D, Z_R_VOLTA, Z_R_CANC, Z_R_FORA,
       Z_F_CANC = 50, Z_F_SALVAR, Z_F_TECLADO, Z_F_APAGAR, Z_F_FORM, Z_F_PING, Z_F_PVE,
       Z_F_GRUPO = 60, Z_F_CAMPO = 70, Z_D_SIM = 80, Z_D_NAO, Z_PAINEL_TOQUE = 90,
       Z_CARD = 100, Z_LIGAR = 300 };
enum { T_LISTA, T_DET, T_EDITA };
static int tela = T_LISTA, aba, menu_mais, dlg_rec, dlg_apagar, painel, painel_pag, teclado_vis, foco = -1, seguir;
static double rol, rol_det, rol_form, rol_max, rol_det_max;
enum { F_NOME, F_IP, F_PORTAS, F_HTTP, F_SSH, F_MAC, F_BCAST, NF };
static const char *F_ROT[NF] = {N_("Nome"), N_("Endereço IPv4"), N_("Portas TCP"), N_("Portas HTTP"), N_("Usuário SSH (métricas do Linux)"),
                                N_("MAC (para Ligar)"), N_("Destino do Ligar (wol=)")};
static const char *F_DICA[NF] = {N_("ex.: NAS da sala"), N_("ex.: 192.168.10.30"), N_("ex.: 22, 445, 3389"), N_("ex.: 80, 8088"), N_("opcional"),
                                 N_("ex.: aa:bb:cc:dd:ee:ff"), N_("automático")};
static struct { char c[NF][96]; int grupo, ping, pve, novo, netbox, desligada_ok; char nome_orig[40], nb[40], wol_ssh[64], wol_rele[64]; int wol_porta; } fm;
static char erro_form[160];

static double larg(const char *s, double tam, int neg) {
    cairo_select_font_face(cr, "DejaVu Sans", 0, neg ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(cr, s, &te); return te.x_advance;
}
static double etiqueta(const char *t, double x, double y, const char *cor) {
    double w = larg(t, 10, 1) + 14;
    est_cor(cr, cor, T.escuro ? 0.28 : 0.15); est_ret(cr, x, y, w, 19, 9.5); cairo_fill(cr);
    est_cor(cr, cor, 1); est_texto(cr, t, x + 7, y + 13.5, 10, 1, 0, 0); return w;
}
static int acha(const char *nome) { for (int i = 0; i < nm; i++) if (!strcmp(M[i].nome, nome)) return i; return -1; }
static int gravidade(const Maq *m) {   /* ordem na tela: fora, atenção, acordando, reconhecido, falhas, resto */
    int rec = reconhecido(m);
    if (m->estado == E_FORA && !m->acordando_ate && !rec) return 0;
    if (m->estado == E_OK && m->atencao[0] && !rec) return 1;
    if (m->acordando_ate && m->estado != E_OK) return 2;
    if (rec && (m->estado == E_FORA || m->atencao[0])) return 3;
    if (m->estado == E_OK && m->parcial) return 4;
    return 5;
}
static const char *chave_estado(const Maq *m) {
    if (m->acordando_ate && m->estado != E_OK) return "acordando";
    if (reconhecido(m) && (m->estado == E_FORA || (m->estado == E_OK && m->atencao[0]))) return "reconhecido";
    if (m->estado == E_OK && m->atencao[0]) return "atencao";
    if (m->estado == E_OK && m->parcial) return "parcial";
    return m->estado == E_OK ? "ok" : m->estado == E_FORA ? "fora" : m->estado == E_SEMREDE ? "semrede" : m->estado == E_DESLIGADA ? "desligada" : "novo";
}
static const char *cor_estado(const Maq *m) {
    const char *k = chave_estado(m);
    if (!strcmp(k, "ok")) return T.ok;
    if (!strcmp(k, "fora")) return T.perigo;
    if (!strcmp(k, "reconhecido")) return ROXO;
    if (!strcmp(k, "atencao") || !strcmp(k, "parcial") || !strcmp(k, "acordando")) return AMARELO;
    return CINZA;
}
static const char *rotulo_estado(const Maq *m) {   /* etiqueta curta, maiúsculas */
    const char *k = chave_estado(m);
    if (!strcmp(k, "ok")) return _("NO AR");
    if (!strcmp(k, "fora")) return _("FORA DO AR");
    if (!strcmp(k, "reconhecido")) return _("RECONHECIDO");
    if (!strcmp(k, "atencao")) return _("ATENÇÃO");
    if (!strcmp(k, "parcial")) return _("COM FALHAS");
    if (!strcmp(k, "acordando")) return _("LIGANDO…");
    if (!strcmp(k, "semrede")) return _("SEM REDE");
    if (!strcmp(k, "desligada")) return _("DESLIGADA");
    return _("VERIFICANDO");
}
/* texto longo (também usado pelo monitor --teste: em português, sem catálogo) */
static const char *txt_estado(const Maq *m) {
    static char b[96];
    if (m->acordando_ate && m->estado != E_OK) return _("ligando…");
    if (reconhecido(m) && m->estado == E_FORA) return _("fora do ar (reconhecido)");
    if (m->estado == E_OK && m->atencao[0]) { snprintf(b, sizeof b, _("atenção: %s"), m->atencao); return b; }
    if (m->estado == E_OK && m->parcial) return _("no ar, com falhas");
    return m->estado == E_OK ? _("no ar") : m->estado == E_FORA ? _("FORA DO AR") : m->estado == E_SEMREDE ? _("sem rede no tablet")
         : m->estado == E_DESLIGADA ? _("desligada") : _("verificando…");
}
static void resumo(const Maq *m, char *o, size_t n) {   /* "ping 4 ms · 22 ✓ · http:8088 ✓" */
    size_t k = 0; o[0] = 0;
    for (int i = 0; i < m->nv && k + 4 < n; i++) {
        const Verif *v = &m->v[i]; if (v->ok < 0 || v->tipo == V_SSH) continue;
        const char *sep = k ? " · " : "";
        if (v->tipo == V_PING) k += v->ok ? snprintf(o + k, n - k, "%sping %d ms", sep, v->ms) : snprintf(o + k, n - k, "%sping ✗", sep);
        else k += snprintf(o + k, n - k, "%s%s%d %s", sep, v->tipo == V_HTTP ? "http:" : "", v->porta, v->ok ? "✓" : "✗");
    }
}
static int latencia(const Maq *m) {   /* ms do ping; sem ping, da 1ª porta aberta; -1 */
    for (int i = 0; i < m->nv; i++) if (m->v[i].tipo == V_PING && m->v[i].ok == 1) return m->v[i].ms;
    for (int i = 0; i < m->nv; i++) if (m->v[i].tipo == V_PORTA && m->v[i].ok == 1) return m->v[i].ms;
    return -1;
}
static double ligado_ha(const Maq *m) {   /* segundos ligado (Proxmox ou SSH), -1 */
    if (m->tem_pve && !strcmp(m->pve_estado, "running") && m->pve_dias > 0) return m->pve_dias * 86400;
    if (m->ssh_txt[0] && m->dias > 0) return m->dias * 86400;
    return -1;
}
static void metricas(const Maq *m, double *cpu, double *ram, double *dsc) {
    *cpu = *ram = *dsc = -1;
    if (m->tem_pve && !strcmp(m->pve_estado, "running")) { *cpu = m->pve_cpu; *ram = m->pve_ram; *dsc = m->pve_storage > m->pve_disco ? m->pve_storage : m->pve_disco; }
    else if (m->ssh_txt[0]) { *ram = m->ram; *dsc = m->disco; }
    if (m->ssh_txt[0] && m->disco > *dsc) *dsc = m->disco;
}
static int visiveis(int g, int *idx) {   /* índices na aba, já em ordem de gravidade (estável) */
    int n = 0;
    for (int grav = 0; grav <= 5; grav++)
        for (int i = 0; i < nm; i++) if ((g == G_TODOS || M[i].grupo == g) && gravidade(&M[i]) == grav) idx[n++] = i;
    return n;
}
static void conta(int g, int *tot, int *fora, int *rec, int *desl) {
    *tot = *fora = *rec = *desl = 0;
    for (int i = 0; i < nm; i++) if (g == G_TODOS || M[i].grupo == g) {
        (*tot)++;
        if (M[i].estado == E_FORA) { if (reconhecido(&M[i])) (*rec)++; else (*fora)++; }
        else if (M[i].estado == E_DESLIGADA) (*desl)++;
    }
}
static void icone_estado(const Maq *m, double cx, double cy, double r) {
    const char *k = chave_estado(m);
    est_cor(cr, cor_estado(m), 1); cairo_arc(cr, cx, cy, r, 0, 2 * M_PI); cairo_fill(cr);
    if (!strcmp(k, "fora")) {
        est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, r * 0.16); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        double q = r * 0.36; cairo_move_to(cr, cx - q, cy - q); cairo_line_to(cr, cx + q, cy + q); cairo_move_to(cr, cx + q, cy - q); cairo_line_to(cr, cx - q, cy + q); cairo_stroke(cr);
    } else if (!strcmp(k, "atencao") || !strcmp(k, "parcial")) { est_cor(cr, "#ffffff", 1); est_texto(cr, "!", cx, cy + r * 0.42, r * 1.25, 1, 1, 0); }
    else {
        const char *g = !strcmp(k, "ok") ? "check" : !strcmp(k, "reconhecido") ? "sino" : !strcmp(k, "desligada") ? "lua"
                      : !strcmp(k, "acordando") ? "energia" : !strcmp(k, "semrede") ? "wifi" : "ampulheta";
        est_glifo(cr, g, cx, cy, r * 1.15, "#ffffff", 1);
    }
}
/* ---- tela principal ---- */
#define TOPO 60
static double zc0 = -1e9, zc1 = 1e9;
static void zona_l(double x, double y, double w, double h, int id) { double a = y > zc0 ? y : zc0, b = y + h < zc1 ? y + h : zc1; if (b - a >= 16) zona(x, a, w, b - a, id); }
static void botao_topo(double x, const char *glifo, int z, int ativo) {
    est_cor(cr, "#ffffff", ativo ? 0.28 : 0.12); est_ret(cr, x, 8, 48, 44, 12); cairo_fill(cr);
    est_glifo(cr, glifo, x + 24, 30, 22, "#ffffff", 1); zona(x, 8, 48, 44, z);
}
static void desenha_cabecalho(void) {
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    est_cor(cr, "#16a394", 1); est_ret(cr, 12, 10, 40, 40, 11); cairo_fill(cr);
    est_glifo(cr, "pulso", 32, 30, 24, "#ffffff", 1);
    int tot, fora, rec, desl; conta(G_TODOS, &tot, &fora, &rec, &desl);
    double bx = W - 12 - 4 * 48 - 3 * 8;
    est_cor(cr, T.barra_txt, 1); est_rotulo(cr, _("Monitor"), 62, 27, bx - 70, 17, 1, 0);
    char st[120];
    if (!nm) snprintf(st, sizeof st, "%s", _("nenhum ativo"));
    else if (fora) snprintf(st, sizeof st, _n("%d ativo · %d fora do ar", "%d ativos · %d fora do ar", tot), tot, fora);
    else snprintf(st, sizeof st, _n("%d ativo · tudo no ar", "%d ativos · tudo no ar", tot), tot);
    est_cor(cr, fora ? "#ff9b98" : "#b9d0e8", 1); est_rotulo(cr, st, 62, 45, bx - 70, 11.5, fora ? 1 : 0, 0);
    botao_topo(bx, "grade", Z_PAINEL, 0);
    botao_topo(bx + 56, "setas", Z_VERIFICA, 0);
    est_cor(cr, "#ffffff", 0.12); est_ret(cr, bx + 112, 8, 48, 44, 12); cairo_fill(cr);   /* + novo */
    est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, bx + 112 + 14, 30); cairo_line_to(cr, bx + 112 + 34, 30); cairo_move_to(cr, bx + 112 + 24, 20); cairo_line_to(cr, bx + 112 + 24, 40); cairo_stroke(cr);
    zona(bx + 112, 8, 48, 44, Z_NOVO);
    botao_topo(bx + 168, "pontos", Z_MAIS, menu_mais);
}
static void desenha_chips(double y) {
    int ng = 5; for (int i = 0; i < nm; i++) if (M[i].grupo == G_OUTRO) { ng = 6; break; }
    double gap = 8, w = (W - 24 - gap * (ng - 1)) / ng, x = 12;
    for (int g = 0; g < ng; g++, x += w + gap) {
        int tot, fora, rec, desl; conta(g, &tot, &fora, &rec, &desl); int sel = g == aba;
        if (sel) { est_cor(cr, T.destaque, 1); est_ret(cr, x, y, w, 44, 22); cairo_fill(cr); }
        else { est_cor(cr, T.cartao, 1); est_ret(cr, x, y, w, 44, 22); cairo_fill(cr); est_cor(cr, T.texto2, 0.25); cairo_set_line_width(cr, 1); est_ret(cr, x + 0.5, y + 0.5, w - 1, 43, 21.5); cairo_stroke(cr); }
        char n[12]; snprintf(n, sizeof n, "%d", fora ? fora : tot);
        if (w < 120) {   /* retrato: rótulo no meio e o número em bolinha no canto (sem o ponto colorido) */
            est_cor(cr, sel ? "#ffffff" : T.texto, 1); est_rotulo(cr, _(G_NOME[g]), x + w / 2, y + 27, w - 22, 12.5, 1, 1);
            double r = 9; est_cor(cr, fora ? T.perigo : sel ? "#ffffff" : T.texto2, fora ? 1 : sel ? 0.35 : 0.3);
            cairo_arc(cr, x + w - 8, y + 6, r, 0, 2 * M_PI); cairo_fill(cr);
            est_cor(cr, "#ffffff", 1); est_texto(cr, n, x + w - 8, y + 10, 10, 1, 1, 0);
            zona(x, y, w, 44, Z_CHIP + g); continue;
        }
        double cw = larg(n, 11, 1) + 12; if (cw < 22) cw = 22;
        double rotw = w - 14 - 10 - cw - 8 - 10;
        double cx = x + 14; est_cor(cr, sel ? "#ffffff" : G_COR[g], 1); cairo_arc(cr, cx + 4, y + 22, 5, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, sel ? "#ffffff" : T.texto, 1); est_rotulo(cr, _(G_NOME[g]), cx + 14, y + 27, rotw, 13.5, 1, 0);
        double px = x + w - 10 - cw;
        est_cor(cr, fora ? T.perigo : sel ? "#ffffff" : T.texto2, fora ? 1 : sel ? 0.3 : 0.18); est_ret(cr, px, y + 12, cw, 20, 10); cairo_fill(cr);
        est_cor(cr, fora || sel ? "#ffffff" : T.texto2, 1); est_texto(cr, n, px + cw / 2, y + 26.5, 11, 1, 1, 0);
        zona(x, y, w, 44, Z_CHIP + g);
    }
}
static void cartao_ativo(Maq *m, int k, double x, double y, double w, double h) {
    est_cartao(cr, x, y, w, h, 0);
    zona_l(x, y, w, h, Z_CARD + k);
    const char *cor = cor_estado(m);
    if (gravidade(m) <= 1) { est_cor(cr, cor, 1); est_ret(cr, x, y + 14, 4, h - 28, 2); cairo_fill(cr); }
    icone_estado(m, x + 32, y + h / 2, 20);
    double bw = m->mac[0] ? 96 : 0, tx = x + 62, maxw = w - 62 - 12 - (bw ? bw + 10 : 16);
    est_cor(cr, T.texto, 1); est_rotulo(cr, m->nome, tx, y + 27, maxw, 15, 1, 0);
    char l2[120]; snprintf(l2, sizeof l2, "%s · %s", m->ip, _(G_NOME[m->grupo]));
    est_cor(cr, T.texto2, 1); est_rotulo(cr, l2, tx, y + 45, maxw, 11.5, 0, 0);
    double ex = tx + etiqueta(rotulo_estado(m), tx, y + h - 32, cor) + 6;
    char r[160], q[24]; r[0] = 0;
    if (m->estado == E_FORA || m->estado == E_DESLIGADA) { tempo_txt(time(NULL) - m->desde, q, sizeof q); snprintf(r, sizeof r, _("há %s"), q); }
    else if (m->atencao[0]) snprintf(r, sizeof r, "%s", m->atencao);
    else { int ms = latencia(m); double up = ligado_ha(m); double cpu, ram, dsc; metricas(m, &cpu, &ram, &dsc); size_t k2 = 0;
        if (ms >= 0) k2 += snprintf(r + k2, sizeof r - k2, "%d ms", ms);
        if (cpu >= 0) k2 += snprintf(r + k2, sizeof r - k2, "%sCPU %.0f%%", k2 ? " · " : "", cpu);
        if (ram >= 0) k2 += snprintf(r + k2, sizeof r - k2, "%sRAM %.0f%%", k2 ? " · " : "", ram);
        if (up > 0) { tempo_txt((long)up, q, sizeof q); k2 += snprintf(r + k2, sizeof r - k2, "%s↑ %s", k2 ? " · " : "", q); } }
    if (r[0] && ex - tx < maxw - 30) { est_cor(cr, T.texto2, 1); est_rotulo(cr, r, ex, y + h - 18, maxw - (ex - tx), 11, 0, 0); }
    if (bw) {
        double bx = x + w - 12 - bw, by = y + (h - 44) / 2; int fora = m->estado != E_OK;
        if (fora) { est_cor(cr, T.ok, 1); est_ret(cr, bx, by, bw, 44, 22); cairo_fill(cr); }
        else { est_cor(cr, T.ok, T.escuro ? 0.16 : 0.08); est_ret(cr, bx, by, bw, 44, 22); cairo_fill(cr); est_cor(cr, T.ok, 1); cairo_set_line_width(cr, 1.6); est_ret(cr, bx + 0.8, by + 0.8, bw - 1.6, 42.4, 21.2); cairo_stroke(cr); }
        est_glifo(cr, "energia", bx + 22, by + 22, 18, fora ? "#ffffff" : T.ok, 1);
        est_cor(cr, fora ? "#ffffff" : T.ok, 1); est_rotulo(cr, _("Ligar"), bx + 36, by + 27, bw - 42, 14, 1, 0);
        zona_l(bx, by, bw, 44, Z_LIGAR + k);
    } else {   /* › */
        est_cor(cr, T.texto2, 0.7); cairo_set_line_width(cr, 2.4); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(cr, x + w - 24, y + h / 2 - 7); cairo_line_to(cr, x + w - 17, y + h / 2); cairo_line_to(cr, x + w - 24, y + h / 2 + 7); cairo_stroke(cr);
    }
}
static int banner_idx = -1;
static void desenha_lista(void) {
    desenha_cabecalho();
    double y = TOPO + 8; desenha_chips(y); y += 52;
    /* faixa de alerta: ativos fora do ar e não reconhecidos */
    int nf = 0; char nomes[160] = ""; size_t kk = 0; banner_idx = -1;
    for (int i = 0; i < nm; i++) if (M[i].estado == E_FORA && !reconhecido(&M[i]) && !M[i].acordando_ate) {
        if (banner_idx < 0) banner_idx = i;
        nf++; if (kk < sizeof nomes - 2) kk += snprintf(nomes + kk, sizeof nomes - kk, "%s%s", kk ? ", " : "", M[i].nome);
    }
    if (nf) {
        double m = 12, bh = 48;
        est_cor(cr, T.perigo, 1); est_ret(cr, m, y, W - 2 * m, bh, 14); cairo_fill(cr);
        est_glifo(cr, "sino", m + 26, y + bh / 2, 20, "#ffffff", 1);
        char t[220];
        if (nf == 1) snprintf(t, sizeof t, _("%s fora do ar"), nomes);
        else snprintf(t, sizeof t, _("%d fora do ar: %s"), nf, nomes);
        double pw = 120; est_cor(cr, "#ffffff", 1); est_rotulo(cr, t, m + 48, y + bh / 2 + 5.5, W - 2 * m - 60 - pw, 14, 1, 0);
        est_pilula(cr, W - m - pw - 6, y + 5, pw, bh - 10, nf == 1 ? _("Reconhecer") : _("Ver"), "#ffffff", 1, 13);
        zona(m, y, W - 2 * m, bh, Z_BANNER);
        y += bh + 8;
    }
    const char *av = aviso[0] && time(NULL) < aviso_ate ? aviso : NULL; double pe = av ? 54 : 0;
    double m = 12, gap = 10, lw = W - 2 * m; int cols = lw >= 640 ? 2 : 1; double cw = (lw - gap * (cols - 1)) / cols, ch = 92;
    static int idx[MAXM]; int nv = visiveis(aba, idx);
    double area = H - y - pe, tot = ((nv + cols - 1) / cols) * (ch + gap);
    rol_max = tot - area + 4; if (rol_max < 0) rol_max = 0;
    if (rol > rol_max) rol = rol_max;
    if (rol < 0) rol = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y, W, area); cairo_clip(cr);
    zona(0, y, W, area, Z_LISTA); zc0 = y; zc1 = y + area;
    for (int k = 0; k < nv; k++) {
        double cx = m + (k % cols) * (cw + gap), cy = y + 2 + (k / cols) * (ch + gap) - rol;
        if (cy + ch < y || cy > y + area) continue;
        cartao_ativo(&M[idx[k]], k, cx, cy, cw, ch);
    }
    if (!nv) {
        est_cor(cr, T.texto2, 1);
        est_rotulo(cr, nm ? _("Nenhum ativo neste grupo.") : _("Nenhum ativo ainda."), W / 2.0, y + 60, W - 40, 16, 1, 1);
        if (!nm) {
            double bw2 = 200; est_pilula(cr, W / 2.0 - bw2 - 6, y + 84, bw2, 48, _("Novo ativo"), T.destaque, 0, 15); zona(W / 2.0 - bw2 - 6, y + 84, bw2, 48, Z_NOVO);
            est_pilula(cr, W / 2.0 + 6, y + 84, bw2, 48, _("Importar do NetBox"), T.destaque, 1, 15); zona(W / 2.0 + 6, y + 84, bw2, 48, Z_M_IMPORTA);
        }
    }
    cairo_restore(cr);
    if (av) {
        est_cor(cr, aviso_ruim ? T.perigo : "#1f2d3d", 0.95); est_ret(cr, m, H - pe + 4, W - 2 * m, pe - 10, 14); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_rotulo(cr, av, m + 16, H - pe / 2 + 4, W - 2 * m - 32, 13.5, 1, 0);
        zona(m, H - pe + 4, W - 2 * m, pe - 10, Z_TOAST);
    }
}
/* ---- gráfico de 24 h: uma barra por hora; verde de baixo para cima = fração no ar, vermelho = fora ---- */
static void disp_ativo(const char *nome, double *dsp) { Hist *h = hist_de(nome, 0); for (int k = 0; k < 24; k++) dsp[k] = hist_hora(h, k); }
static double disp_geral(double *dsp) {
    long hr = time(NULL) / 3600, ok_t = 0, tot_t = 0;
    for (int k = 0; k < 24; k++) {
        long x = hr - 23 + k, ok = 0, tot = 0; int s = (int)(x % 24);
        for (int i = 0; i < nm; i++) { Hist *h = hist_de(M[i].nome, 0); if (h && h->hora[s] == x) { ok += h->ok[s]; tot += h->tot[s]; } }
        dsp[k] = tot ? (double)ok / tot : -1; ok_t += ok; tot_t += tot;
    }
    return tot_t ? (double)ok_t / tot_t : -1;
}
static void grafico(const double *dsp, double x, double y, double w, double h, double tam) {
    double gap = w > 420 ? 4 : 2.5, bw = (w - 23 * gap) / 24;
    for (int k = 0; k < 24; k++) {
        double bx = x + k * (bw + gap), r = bw > 8 ? 3 : 1.5;
        est_cor(cr, T.texto2, T.escuro ? 0.18 : 0.14); est_ret(cr, bx, y, bw, h, r); cairo_fill(cr);
        if (dsp[k] < 0) continue;
        double hv = h * dsp[k];
        cairo_save(cr); est_ret(cr, bx, y, bw, h, r); cairo_clip(cr);
        est_cor(cr, T.perigo, 1); cairo_rectangle(cr, bx, y, bw, h - hv); cairo_fill(cr);
        est_cor(cr, dsp[k] >= 0.999 ? T.ok : dsp[k] >= 0.9 ? AMARELO : T.ok, 1); cairo_rectangle(cr, bx, y + h - hv, bw, hv); cairo_fill(cr);
        cairo_restore(cr);
    }
    est_cor(cr, T.texto2, 1);
    est_texto(cr, _("-24 h"), x, y + h + tam + 4, tam, 0, 0, 0);
    est_texto(cr, _("-12 h"), x + 12 * (bw + gap), y + h + tam + 4, tam, 0, 1, 0);
    est_texto(cr, _("agora"), x + w, y + h + tam + 4, tam, 0, 2, 0);
}
static void titulo_disp(const char *base, double v, char *o, size_t n) {
    if (v < 0) snprintf(o, n, _("%s · ainda sem dados"), base);
    else snprintf(o, n, "%s · %s%%", base, idioma_dec(v * 100, v >= 0.9995 ? 0 : 1));
}
static void barra_pct(const char *rot, double pct, double x, double y, double w, double tam) {
    char v[16]; snprintf(v, sizeof v, "%.0f%%", pct);
    est_cor(cr, T.texto2, 1); est_rotulo(cr, rot, x, y + tam, w / 2, tam, 1, 0);
    est_cor(cr, T.texto, 1); est_texto(cr, v, x + w, y + tam, tam, 1, 2, 0);
    double by = y + tam + 7, bh = tam * 0.7 < 8 ? 8 : tam * 0.7;
    est_cor(cr, T.texto2, T.escuro ? 0.2 : 0.15); est_ret(cr, x, by, w, bh, bh / 2); cairo_fill(cr);
    double p = pct < 0 ? 0 : pct > 100 ? 100 : pct;
    est_cor(cr, p >= 90 ? T.perigo : p >= 70 ? AMARELO : T.ok, 1); if (p > 0) { est_ret(cr, x, by, w * p / 100 < bh ? bh : w * p / 100, bh, bh / 2); cairo_fill(cr); }
}
/* ---- página do ativo ---- */
static void desenha_detalhe(void) {
    int i = acha(det_nome); if (i < 0) { tela = T_LISTA; return; }
    Maq *m = &M[i];
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    double vw = W < 600 ? 118 : 136;
    est_pilula(cr, 12, 8, vw, 44, _("‹ Monitor"), "#ffffff", 1, 14); zona(12, 8, vw, 44, Z_VOLTAR);
    double ew = 104; est_pilula(cr, W - 12 - ew, 8, ew, 44, _("Editar"), "#ffffff", 1, 14); zona(W - 12 - ew, 8, ew, 44, Z_EDITAR);
    est_cor(cr, T.barra_txt, 1); est_rotulo(cr, m->nome, 12 + vw + 14, 36, W - vw - ew - 60, 16, 1, 0);
    if (rol_det > rol_det_max) rol_det = rol_det_max;
    if (rol_det < 0) rol_det = 0;
    double y0 = TOPO, area = H - y0; int duas = W >= 640;
    double m0 = 12, colw = duas ? (W - 3 * m0) / 2 : W - 2 * m0, x1 = m0, x2 = duas ? 2 * m0 + colw : m0;
    cairo_save(cr); cairo_rectangle(cr, 0, y0, W, area); cairo_clip(cr); zona(0, y0, W, area, Z_DET); zc0 = y0; zc1 = H;
    double y = y0 + 10 - rol_det;
    /* herói */
    double hh = 112; est_cartao(cr, x1, y, colw, hh, 0);
    icone_estado(m, x1 + 40, y + 42, 26);
    est_cor(cr, cor_estado(m), 1); est_rotulo(cr, txt_estado(m), x1 + 80, y + 34, colw - 92, 16, 1, 0);
    char l[220], q[24]; struct tm tm; localtime_r(&m->desde, &tm); char hhmm[16]; strftime(hhmm, sizeof hhmm, "%H:%M", &tm);
    tempo_txt(time(NULL) - m->desde, q, sizeof q); snprintf(l, sizeof l, _("desde %s (há %s)"), hhmm, q);
    est_cor(cr, T.texto2, 1); est_rotulo(cr, l, x1 + 80, y + 56, colw - 92, 12.5, 0, 0);
    snprintf(l, sizeof l, "%s · %s%s%s", m->ip, _(G_NOME[m->grupo]), m->mac[0] ? " · MAC " : "", m->mac);
    est_rotulo(cr, l, x1 + 16, y + 86, colw - 32, 12, 0, 0);
    const char *orig = m->netbox ? _("NetBox") : m->nb[0] ? _("NetBox, editado aqui") : _("lista local");
    snprintf(l, sizeof l, _("origem: %s"), orig); est_rotulo(cr, l, x1 + 16, y + 104, colw - 32, 11, 0, 0);
    y += hh + 10;
    /* ações */
    int fora_ou_at = m->estado == E_FORA || (m->estado == E_OK && m->atencao[0]);
    const char *rot[3]; int zs[3], nb = 0; const char *cores[3]; int cont[3];
    if (m->mac[0]) { rot[nb] = _("Ligar"); zs[nb] = Z_LIGAR_D; cores[nb] = T.ok; cont[nb] = m->estado == E_OK; nb++; }
    rot[nb] = _("Verificar"); zs[nb] = Z_VERIF_D; cores[nb] = T.destaque; cont[nb] = 1; nb++;
    if (reconhecido(m)) { rot[nb] = _("Tirar reconhecimento"); zs[nb] = Z_DESRECON; cores[nb] = ROXO; cont[nb] = 1; nb++; }
    else if (fora_ou_at) { rot[nb] = _("Reconhecer"); zs[nb] = Z_RECON; cores[nb] = ROXO; cont[nb] = 0; nb++; }
    double bw = (colw - 8 * (nb - 1)) / nb;
    for (int b = 0; b < nb; b++) { est_pilula(cr, x1 + b * (bw + 8), y, bw, 50, rot[b], cores[b], cont[b], 14); zona_l(x1 + b * (bw + 8), y, bw, 50, zs[b]); }
    y += 60;
    if (reconhecido(m)) {
        if (m->rec_ate == -1) snprintf(l, sizeof l, "%s", _("Alerta reconhecido até voltar."));
        else { struct tm t2; localtime_r(&m->rec_ate, &t2); char hb[24]; strftime(hb, sizeof hb, "%d/%m %H:%M", &t2); snprintf(l, sizeof l, _("Alerta reconhecido até %s."), hb); }
        est_cor(cr, ROXO, 1); est_rotulo(cr, l, x1 + 4, y + 8, colw, 12.5, 1, 0); y += 22;
    }
    /* verificações */
    double vh = 40 + (m->nv ? m->nv : 1) * 26; est_cartao(cr, x1, y, colw, vh, 0);
    est_cor(cr, T.texto, 1); est_rotulo(cr, _("Verificações"), x1 + 16, y + 26, colw - 32, 14, 1, 0);
    double ly = y + 52;
    for (int k = 0; k < m->nv; k++) {
        Verif *v = &m->v[k];
        est_cor(cr, v->ok < 0 ? CINZA : v->ok ? T.ok : T.perigo, 1); cairo_arc(cr, x1 + 24, ly - 5, 6, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, T.texto, 1); est_rotulo(cr, v->ok < 0 ? _("ainda não verificado") : v->txt, x1 + 40, ly, colw - 56, 13, 0, 0); ly += 26;
    }
    if (!m->nv) { est_cor(cr, T.texto2, 1); est_rotulo(cr, _("nenhuma"), x1 + 16, ly, colw, 13, 0, 0); }
    double yfim1 = y + vh + 10;
    /* coluna 2: saúde + disponibilidade */
    double y2 = duas ? y0 + 10 - rol_det : yfim1;
    double cpu, ram, dsc; metricas(m, &cpu, &ram, &dsc); int nbar = (cpu >= 0) + (ram >= 0) + (dsc >= 0);
    double sh = 44 + nbar * 40 + 24; est_cartao(cr, x2, y2, colw, sh, 0);
    est_cor(cr, T.texto, 1); est_rotulo(cr, _("Saúde"), x2 + 16, y2 + 26, colw - 32, 14, 1, 0);
    double by = y2 + 38;
    if (cpu >= 0) { barra_pct("CPU", cpu, x2 + 16, by, colw - 32, 12); by += 40; }
    if (ram >= 0) { barra_pct("RAM", ram, x2 + 16, by, colw - 32, 12); by += 40; }
    if (dsc >= 0) { barra_pct(_("Disco"), dsc, x2 + 16, by, colw - 32, 12); by += 40; }
    { int ms = latencia(m); double up = ligado_ha(m); size_t k2 = 0; l[0] = 0;
      if (ms >= 0) k2 += snprintf(l + k2, sizeof l - k2, _("latência %d ms"), ms);
      if (up > 0) { tempo_txt((long)up, q, sizeof q); k2 += snprintf(l + k2, sizeof l - k2, _("%sligado há %s"), k2 ? " · " : "", q); }
      if (!nbar && !k2) snprintf(l, sizeof l, "%s", _("sem métricas (Proxmox ou SSH)"));
      est_cor(cr, T.texto2, 1); est_rotulo(cr, l, x2 + 16, by + 12, colw - 32, 12, 0, 0); }
    y2 += sh + 10;
    double dsp[24]; disp_ativo(m->nome, dsp); char tt[120];
    titulo_disp(_("Disponibilidade 24 h"), hist_total(hist_de(m->nome, 0)), tt, sizeof tt);
    double gh = 128; est_cartao(cr, x2, y2, colw, gh, 0);
    est_cor(cr, T.texto, 1); est_rotulo(cr, tt, x2 + 16, y2 + 26, colw - 32, 14, 1, 0);
    grafico(dsp, x2 + 16, y2 + 40, colw - 32, 54, 10.5);
    y2 += gh + 10;
    double fim = (duas ? (yfim1 > y2 ? yfim1 : y2) : y2) + rol_det;
    rol_det_max = fim - H + 4; if (rol_det_max < 0) rol_det_max = 0;
    cairo_restore(cr);
    const char *av = aviso[0] && time(NULL) < aviso_ate ? aviso : NULL;
    if (av) { est_cor(cr, aviso_ruim ? T.perigo : "#1f2d3d", 0.95); est_ret(cr, 12, H - 50, W - 24, 44, 14); cairo_fill(cr);
              est_cor(cr, "#ffffff", 1); est_rotulo(cr, av, 28, H - 23, W - 56, 13.5, 1, 0); zona(12, H - 50, W - 24, 44, Z_TOAST); }
}
static void desenha_reconhecer(void) {
    int i = acha(det_nome); if (i < 0) { dlg_rec = 0; return; }
    if (est_tlog_ok) est_tlog(cr, "⧉camada", 0, 0, 0, 0, 0, 0, 0);   /* F6: diálogo opaco (texto-apps) */ 
    zonas_limpa(); est_cor(cr, "#000000", 0.5); cairo_paint(cr); zona(0, 0, W, H, Z_R_FORA);
    double cw = W - 32 < 520 ? W - 32 : 520, chh = 262, cx = (W - cw) / 2, cy = (H - chh) / 2;
    est_cartao(cr, cx, cy, cw, chh, 0); zona(cx, cy, cw, chh, Z_R_CANC + 100);
    char t[160]; snprintf(t, sizeof t, _("Reconhecer o alerta de %s"), M[i].nome);
    est_cor(cr, T.texto, 1); est_rotulo(cr, t, cx + 20, cy + 38, cw - 40, 17, 1, 0);
    est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Some da faixa e dos avisos durante:"), cx + 20, cy + 62, cw - 40, 13, 0, 0);
    const char *r[4] = {_("30 min"), _("2 h"), _("1 dia"), _("Até voltar")};
    double bw = (cw - 40 - 10) / 2;
    for (int b = 0; b < 4; b++) { double bx = cx + 20 + (b % 2) * (bw + 10), by = cy + 80 + (b / 2) * 60;
        est_pilula(cr, bx, by, bw, 50, r[b], ROXO, b != 3, 15); zona(bx, by, bw, 50, Z_R_30 + b); }
    est_pilula(cr, cx + 20, cy + chh - 58, cw - 40, 46, _("Cancelar"), T.texto2, 1, 14); zona(cx + 20, cy + chh - 58, cw - 40, 46, Z_R_CANC);
}
static void desenha_mais(void) {
    if (est_tlog_ok) est_tlog(cr, "⧉camada", 0, 0, 0, 0, 0, 0, 0);   /* F6: menu opaco por cima da lista (texto-apps) */
    zonas_limpa(); est_cor(cr, "#000000", 0.4); cairo_paint(cr); zona(0, 0, W, H, Z_M_FORA);
    double k = EST_FONTE > 1 ? EST_FONTE : 1;   /* F6: linhas crescem com o texto acima de 100% */
    double pw = W - 24 < 400 ? W - 24 : 400, px = W - pw - 12, py = TOPO - 4, ih = 54 * k;
    const char *rot[4] = {_("Novo ativo"), _("Importar do NetBox"), _("Chave SSH (Linux)"), _("Verificar todos agora")};
    const char *gl[4] = {"check", "nuvem", "chave", "setas"};
    double ph = 5 * ih + (16 + 50) * k; if (ph > H - py - 8) ph = H - py - 8;
    est_cartao(cr, px, py, pw, ph, 0); zona(px, py, pw, ph, Z_M_FORA + 100);
    for (int b = 0; b < 4; b++) {
        double by = py + 8 + b * ih;
        est_cor(cr, T.destaque, 1); est_ret(cr, px + 14, by + 9, 36, 36, 10); cairo_fill(cr);
        if (b == 0) { est_cor(cr, "#ffffff", 1); cairo_set_line_width(cr, 3); cairo_move_to(cr, px + 24, by + 27); cairo_line_to(cr, px + 40, by + 27); cairo_move_to(cr, px + 32, by + 19); cairo_line_to(cr, px + 32, by + 35); cairo_stroke(cr); }
        else est_glifo(cr, gl[b], px + 32, by + 27, 20, "#ffffff", 1);
        est_cor(cr, T.texto, 1); est_rotulo(cr, rot[b], px + 62, by + 32, pw - 80, 15, 1, 0);
        zona(px + 6, by + 3, pw - 12, ih - 6, Z_M_NOVO + b);
    }
    {   /* 24/12 (Alan): "Abrir no painel (modo quiosque)" = @painel=1|0 no monitor.conf; desligada por padrão */
        double by = py + 8 + 4 * ih, sw = 52, sh = 30, sx = px + pw - 18 - sw, sy = by + (ih - sh) / 2; int on = op_painel_ao_abrir;
        est_glifo(cr, "grade", px + 32, by + 27, 22, T.destaque, 1);
        est_cor(cr, T.texto, 1); est_rotulo(cr, _("Abrir no painel (modo quiosque)"), px + 62, by + 32, pw - 80 - sw, 15, 1, 0);
        est_cor(cr, on ? T.ok : T.texto2, on ? 1 : 0.35); est_ret(cr, sx, sy, sw, sh, sh / 2); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_arc(cr, on ? sx + sw - sh / 2 : sx + sh / 2, sy + sh / 2, sh / 2 - 3, 0, 2 * M_PI); cairo_fill(cr);
        zona(px + 6, by + 3, pw - 12, ih - 6, Z_M_PAINEL);
    }
    est_cor(cr, T.texto2, 1);
    est_rotulo(cr, import_txt[0] ? import_txt : _("NetBox: ainda não importado"), px + 18, py + 8 + 5 * ih + 16 * k, pw - 36, 11.5, 0, 0);
    if (pve_txt[0]) est_rotulo(cr, pve_txt, px + 18, py + 8 + 5 * ih + 36 * k, pw - 36, 11.5, 0, 0);
}
/* ---- formulário ---- */
typedef struct { int tipo, campo; double h; } Linha;   /* tipo: 0 texto, 1 grupo, 2 ping/proxmox, 3 apagar */
static const Linha LIN[] = {{0, F_NOME, 76}, {1, 0, 76}, {0, F_IP, 76}, {2, 0, 66}, {0, F_PORTAS, 76}, {0, F_HTTP, 76},
                            {0, F_SSH, 76}, {0, F_MAC, 76}, {0, F_BCAST, 76}, {3, 0, 70}};
#define NLIN ((int)(sizeof LIN / sizeof LIN[0]))
static double campo_y[NF];
static void interruptor(const char *rot, int on, double x, double y, double w, double h, int z) {
    est_cartao(cr, x, y, w, h, 0);
    est_cor(cr, T.texto, 1); est_rotulo(cr, rot, x + 16, y + h / 2 + 5, w - 90, 14.5, 1, 0);
    double sw = 52, sh = 30, sx = x + w - 16 - sw, sy = y + (h - sh) / 2;
    est_cor(cr, on ? T.ok : T.texto2, on ? 1 : 0.35); est_ret(cr, sx, sy, sw, sh, sh / 2); cairo_fill(cr);
    est_cor(cr, "#ffffff", 1); cairo_arc(cr, on ? sx + sw - sh / 2 : sx + sh / 2, sy + sh / 2, sh / 2 - 3, 0, 2 * M_PI); cairo_fill(cr);
    zona_l(x, y, w, h, z);
}
static const char *rot_apagar(void) {
    if (fm.novo) return NULL;
    if (fm.netbox) return _("Esconder da lista");
    if (fm.nb[0]) return _("Voltar aos dados do NetBox");
    return _("Apagar ativo");
}
static void desenha_edita(void) {
    double m = 10, bh = 44, y = 8;
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    double vw = W < 600 ? 112 : 130;
    est_pilula(cr, m, y, vw, bh, _("Cancelar"), "#ffffff", 1, 14); zona(m, y, vw, bh, Z_F_CANC);
    double sw = W < 600 ? 100 : 120, kw = 56;
    est_pilula(cr, W - m - sw, y, sw, bh, _("Salvar"), T.ok, 0, 14); zona(W - m - sw, y, sw, bh, Z_F_SALVAR);
    double kx = W - m - sw - 8 - kw;
    est_ret(cr, kx, y, kw, bh, 12); est_cor(cr, teclado_vis ? T.destaque : "#ffffff", teclado_vis ? 1 : 0.12); cairo_fill(cr);
    est_glifo(cr, "teclado", kx + kw / 2, y + bh / 2, 26, "#ffffff", 1); zona(kx, y, kw, bh, Z_F_TECLADO);
    est_cor(cr, T.barra_txt, 1); est_rotulo(cr, fm.novo ? _("Novo ativo") : _("Editar ativo"), m + vw + 14, y + bh / 2 + 6, kx - m - vw - 24, 16, 1, 0);
    double y0 = TOPO, area = H - y0 - (erro_form[0] ? 34 : 0);
    double tot = 8; for (int r = 0; r < NLIN; r++) tot += LIN[r].h;
    double maxrol = tot - area; if (maxrol < 0) maxrol = 0;
    if (foco >= 0 && seguir) {   /* campo em foco sempre à vista (com o teclado aberto a janela encolhe) */
        double fy = 4; for (int r = 0; r < NLIN; r++) { if (LIN[r].tipo == 0 && LIN[r].campo == foco) break; fy += LIN[r].h; }
        seguir = 0; if (fy < rol_form) rol_form = fy; if (fy + 76 > rol_form + area) rol_form = fy + 76 - area;
    }
    if (rol_form > maxrol) rol_form = maxrol;
    if (rol_form < 0) rol_form = 0;
    cairo_save(cr); cairo_rectangle(cr, 0, y0, W, area); cairo_clip(cr);
    zona(0, y0, W, area, Z_F_FORM); zc0 = y0; zc1 = y0 + area;
    double cy = y0 + 4 - rol_form;
    for (int r = 0; r < NLIN; r++) {
        const Linha *L = &LIN[r];
        if (L->tipo == 0) {
            int k = L->campo; campo_y[k] = cy;
            est_cor(cr, T.texto2, 1); est_rotulo(cr, _(F_ROT[k]), m + 6, cy + 16, W - 40, 12.5, 1, 0);
            double fy = cy + 22, fh = 46;
            est_cartao(cr, m, fy, W - 2 * m, fh, 0);
            if (foco == k) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2.5); est_ret(cr, m + 1.5, fy + 1.5, W - 2 * m - 3, fh - 3, 13); cairo_stroke(cr); }
            double tx = m + 14, tw = W - 2 * m - 28;
            if (!fm.c[k][0] && foco != k) {
                char dica[120]; snprintf(dica, sizeof dica, "%s", _(F_DICA[k]));
                if (k == F_BCAST) { char b[48]; bcast24(fm.c[F_IP], b, sizeof b); if (b[0]) snprintf(dica, sizeof dica, _("automático (%s)"), b); }
                est_cor(cr, T.texto2, 0.7); est_rotulo(cr, dica, tx, fy + fh / 2 + 6, tw, 15, 0, 0);
            } else {
                if (foco == k) est_mt_campo(cr, fm.c[k], NULL, tx, fy + fh / 2 + 6, 16, tw, fy + 8, fh - 16);
                est_cor(cr, T.texto, 1); EST_TEXTO_RESPONSIVO = 0; double lw = est_texto(cr, fm.c[k], tx, fy + fh / 2 + 6, 16, 0, 0, tw); EST_TEXTO_RESPONSIVO = 1;   /* campo em edição: encolhe, sem "…" */
                if (foco == k && !est_mt.tudo) { est_cor(cr, T.destaque, 1); cairo_rectangle(cr, tx + lw + 2, fy + 10, 2, fh - 20); cairo_fill(cr); }
            }
            zona_l(m, cy, W - 2 * m, L->h - 4, Z_F_CAMPO + k);
        } else if (L->tipo == 1) {
            est_cor(cr, T.texto2, 1); est_rotulo(cr, _("Grupo"), m + 6, cy + 16, W - 40, 12.5, 1, 0);
            double gap = 6, gw = (W - 2 * m - 4 * gap) / 5, gx = m;
            for (int g = G_FISICO; g <= G_OUTRO; g++, gx += gw + gap) {
                int sel = fm.grupo == g;
                if (sel) { est_cor(cr, G_COR[g], 1); est_ret(cr, gx, cy + 24, gw, 44, 22); cairo_fill(cr); }
                else { est_cor(cr, T.cartao, 1); est_ret(cr, gx, cy + 24, gw, 44, 22); cairo_fill(cr); est_cor(cr, G_COR[g], 0.6); cairo_set_line_width(cr, 1.4); est_ret(cr, gx + 0.7, cy + 24.7, gw - 1.4, 42.6, 21.3); cairo_stroke(cr); }
                est_cor(cr, sel ? "#ffffff" : T.texto, 1); est_rotulo(cr, _(G_NOME[g]), gx + gw / 2, cy + 51, gw - 12, 13, 1, 1);
                zona_l(gx, cy + 24, gw, 44, Z_F_GRUPO + g - G_FISICO);
            }
        } else if (L->tipo == 2) {
            double w2 = (W - 2 * m - 10) / 2;
            interruptor(_("Ping"), fm.ping, m, cy + 6, w2, 54, Z_F_PING);
            interruptor(_("Proxmox"), fm.pve, m + w2 + 10, cy + 6, w2, 54, Z_F_PVE);
        } else if (L->tipo == 3) {
            const char *ra = rot_apagar();
            if (ra) { int perigo = !fm.nb[0] || fm.netbox; est_pilula(cr, m, cy + 12, W - 2 * m, 48, ra, perigo ? T.perigo : T.destaque, 1, 14); zona_l(m, cy + 12, W - 2 * m, 48, Z_F_APAGAR); }
        }
        cy += L->h;
    }
    cairo_restore(cr);
    if (erro_form[0]) { est_cor(cr, T.perigo, 1); est_ret(cr, 0, H - 34, W, 34, 0); cairo_fill(cr); est_cor(cr, "#ffffff", 1); est_rotulo(cr, erro_form, m + 6, H - 12, W - 30, 13, 1, 0); }
    if (dlg_apagar) {
        if (est_tlog_ok) est_tlog(cr, "⧉camada", 0, 0, 0, 0, 0, 0, 0);   /* F6: diálogo opaco (texto-apps) */ 
        cairo_rectangle(cr, 0, 0, W, H); cairo_set_source_rgba(cr, 0, 0, 0, 0.5); cairo_fill(cr);
        zonas_limpa();
        double cw = W - 40 < 480 ? W - 40 : 480, chh = 180, cx = (W - cw) / 2, cy2 = (H - chh) / 2;
        est_cartao(cr, cx, cy2, cw, chh, 0);
        char q[200]; snprintf(q, sizeof q, "%s: %s?", rot_apagar(), fm.nome_orig);
        est_cor(cr, T.texto, 1); est_rotulo(cr, q, cx + 20, cy2 + 44, cw - 40, 17, 1, 0);
        double bw = (cw - 3 * 16) / 2, yb = cy2 + chh - 76;
        est_botao(cr, cx + 16, yb, bw, 58, _("Confirmar"), T.perigo, 16); zona(cx + 16, yb, bw, 58, Z_D_SIM);
        est_botao(cr, cx + 32 + bw, yb, bw, 58, _("Cancelar"), T.texto2, 16); zona(cx + 32 + bw, yb, bw, 58, Z_D_NAO);
    }
    est_mt_desenha(cr, W, H);
}
/* ---- modo painel (quiosque): tela cheia, tema escuro, gira entre o resumo e cada ativo; toque sai ---- */
static int painel_ordem[MAXM], painel_n;
static void relogio_txt(char *h, size_t nh, char *dt, size_t nd) {
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); strftime(h, nh, "%H:%M", &tm); if (dt) strftime(dt, nd, "%d/%m/%Y", &tm);
}
static void pontos_painel(void) {
    int tot = painel_n + 1; if (tot > 24) tot = 24;
    double esp = 14, x0 = W / 2.0 - (tot - 1) * esp / 2;
    for (int p = 0; p < tot; p++) { est_cor(cr, p == painel_pag ? "#e6eef6" : "#4a6178", 1); cairo_arc(cr, x0 + p * esp, H - 12, p == painel_pag ? 4.5 : 3.5, 0, 2 * M_PI); cairo_fill(cr); }
    est_cor(cr, T.texto2, 0.7); est_texto(cr, _("toque para sair"), W - 14, H - 8, 11, 0, 2, 0);
}
static void tile(double x, double y, double w, double h, const char *num, const char *rot, const char *cor) {
    est_cartao(cr, x, y, w, h, 0);
    est_cor(cr, cor, 1); est_ret(cr, x, y + 12, 5, h - 24, 2.5); cairo_fill(cr);
    double tn = h * 0.36 > 40 ? 40 : h * 0.36, k = EST_FONTE > 1 ? EST_FONTE : 1;
    if (EST_FONTE > 1) tn /= EST_FONTE;   /* F6: o número grande fica do tamanho do cartão; o rótulo cresce e desce */
    est_cor(cr, cor, 1); est_rotulo(cr, num, x + 18, y + h * 0.52, w - 26, tn, 1, 0);
    est_cor(cr, T.texto2, 1); est_rotulo(cr, rot, x + 18, y + h * 0.52 + 24 * k, w - 26, 13, 1, 0);
}
static void desenha_painel_resumo(void) {
    char h[16], dt[32]; relogio_txt(h, sizeof h, dt, sizeof dt);
    double m = 20, y = 16;
    est_cor(cr, T.texto, 1); est_texto(cr, h, m, y + 44, 46, 1, 0, 0);
    est_cor(cr, T.texto2, 1); est_texto(cr, dt, m, y + 44 + 26 * (EST_FONTE > 1 ? EST_FONTE : 1), 15, 0, 0, W - 2 * m);
    int tot, fora, rec, desl; conta(G_TODOS, &tot, &fora, &rec, &desl);
    char st[80]; if (fora) snprintf(st, sizeof st, _n("%d fora do ar", "%d fora do ar", fora), fora); else snprintf(st, sizeof st, "%s", _("Tudo no ar"));
    double pw = larg(st, 22, 1) + 70; if (pw > W - 2 * m) pw = W - 2 * m;
    double px = W >= 640 ? W - m - pw : m, py = W >= 640 ? y + 10 : y + 86;
    est_cor(cr, fora ? T.perigo : T.ok, 1); est_ret(cr, px, py, pw, 56, 28); cairo_fill(cr);
    est_glifo(cr, fora ? "sino" : "check", px + 32, py + 28, 24, "#ffffff", 1);
    est_cor(cr, "#ffffff", 1); est_rotulo(cr, st, px + 54, py + 36, pw - 64, 22, 1, 0);
    y = (W >= 640 ? y + 96 : py + 70);
    int cols = W >= 640 ? 4 : 2; double tg = 12, tw = (W - 2 * m - tg * (cols - 1)) / cols, th = 92;
    char n[4][12]; snprintf(n[0], 12, "%d", tot - fora - rec - desl); snprintf(n[1], 12, "%d", fora); snprintf(n[2], 12, "%d", rec); snprintf(n[3], 12, "%d", desl);
    const char *rt[4] = {_("no ar"), _("fora do ar"), _("reconhecidos"), _("desligados")}; const char *ct[4] = {T.ok, T.perigo, ROXO, CINZA};
    for (int k = 0; k < 4; k++) tile(m + (k % cols) * (tw + tg), y + (k / cols) * (th + tg), tw, th, n[k], rt[k], ct[k]);
    y += ((4 + cols - 1) / cols) * (th + tg) + 2;
    /* grupos */
    double gx = m;
    for (int g = G_FISICO; g <= G_OUTRO; g++) {
        int a, b, c2, d2; conta(g, &a, &b, &c2, &d2); if (!a) continue;
        char t[64]; snprintf(t, sizeof t, "%s %d/%d", _(G_NOME[g]), a - b - c2 - d2, a);
        double w = larg(t, 14, 1) + 40; if (gx + w > W - m) { gx = m; y += 46; }
        est_cor(cr, T.cartao, 1); est_ret(cr, gx, y, w, 38, 19); cairo_fill(cr);
        est_cor(cr, b ? T.perigo : G_COR[g], 1); cairo_arc(cr, gx + 18, y + 19, 6, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, T.texto, 1); est_texto(cr, t, gx + 30, y + 24.5, 14, 1, 0, 0); gx += w + 10;
    }
    y += 50;
    /* problemas */
    double gh = 120, ylim = H - 28 - gh; int np = 0;
    for (int k = 0; k < painel_n && y + 26 <= ylim; k++) {
        Maq *mm = &M[painel_ordem[k]]; if (gravidade(mm) > 3) break;
        char t[160], q[24]; tempo_txt(time(NULL) - mm->desde, q, sizeof q);
        snprintf(t, sizeof t, "%s — %s (%s)", mm->nome, txt_estado(mm), q);
        est_cor(cr, cor_estado(mm), 1); cairo_arc(cr, m + 8, y + 12, 6, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, T.texto, 1); est_rotulo(cr, t, m + 24, y + 17, W - 2 * m - 30, 15, 0, 0); y += 28; np++;
    }
    if (!np && y + 26 <= ylim) { est_cor(cr, T.texto2, 1); est_rotulo(cr, nm ? _("Nenhum problema agora.") : _("Nenhum ativo cadastrado."), m, y + 17, W - 2 * m, 15, 0, 0); }
    /* disponibilidade geral */
    double dsp[24]; double v = disp_geral(dsp); char tt[120]; titulo_disp(_("Disponibilidade geral · 24 h"), v, tt, sizeof tt);
    double gy = H - 28 - gh;
    est_cor(cr, T.texto, 1); est_rotulo(cr, tt, m, gy + 18, W - 2 * m, 15, 1, 0);
    grafico(dsp, m, gy + 30, W - 2 * m, gh - 58, 11);
}
static void desenha_painel_ativo(Maq *mm) {
    char h[16]; relogio_txt(h, sizeof h, NULL, 0);
    double m = 20, y = 14;
    est_cor(cr, T.texto2, 1); est_texto(cr, h, W - m, y + 26, 24, 1, 2, 0);
    est_cor(cr, T.texto, 1); est_rotulo(cr, mm->nome, m, y + 34, W - 2 * m - 90, 30, 1, 0);
    char l[160]; snprintf(l, sizeof l, "%s · %s", mm->ip, _(G_NOME[mm->grupo]));
    est_cor(cr, T.texto2, 1); est_rotulo(cr, l, m, y + 60, W - 2 * m, 15, 0, 0);
    y += 78;
    int duas = W >= 640; double bw = duas ? 280 : W - 2 * m, bh = 118;
    const char *cor = cor_estado(mm);
    est_cor(cr, cor, 1); est_ret(cr, m, y, bw, bh, 20); cairo_fill(cr);
    icone_estado(mm, m + 44, y + bh / 2, 28);
    est_cor(cr, "#ffffff", 0.9); cairo_arc(cr, m + 44, y + bh / 2, 28, 0, 2 * M_PI); cairo_set_line_width(cr, 2); cairo_stroke(cr);
    est_cor(cr, "#ffffff", 1); est_rotulo(cr, rotulo_estado(mm), m + 86, y + bh / 2 + 2, bw - 96, 24, 1, 0);
    char q[24]; tempo_txt(time(NULL) - mm->desde, q, sizeof q); snprintf(l, sizeof l, _("há %s"), q);
    est_cor(cr, "#ffffff", 0.85); est_rotulo(cr, mm->atencao[0] ? mm->atencao : l, m + 86, y + bh / 2 + 26, bw - 96, 14, 0, 0);
    /* números */
    double tx = duas ? m + bw + 12 : m, ty = duas ? y : y + bh + 12, tw2 = duas ? (W - m - tx - 2 * 12) / 3 : (W - 2 * m - 2 * 12) / 3;
    int ms = latencia(mm); double up = ligado_ha(mm); int vok = 0, vt = 0;
    for (int k = 0; k < mm->nv; k++) if (mm->v[k].tipo != V_SSH && mm->v[k].ok >= 0) { vt++; if (mm->v[k].ok) vok++; }
    char a[24], b[24], c[24];
    if (ms >= 0) snprintf(a, sizeof a, "%d ms", ms); else snprintf(a, sizeof a, "—");
    if (up > 0) tempo_txt((long)up, b, sizeof b); else snprintf(b, sizeof b, "—");
    snprintf(c, sizeof c, "%d/%d", vok, vt);
    tile(tx, ty, tw2, bh, a, _("latência"), T.destaque);
    tile(tx + tw2 + 12, ty, tw2, bh, b, _("ligado há"), "#16a394");
    tile(tx + 2 * (tw2 + 12), ty, tw2, bh, c, _("verificações ok"), vok == vt ? T.ok : AMARELO);
    y = (duas ? y + bh : ty + bh) + 14;
    double cpu, ram, dsc; metricas(mm, &cpu, &ram, &dsc);
    double gh = 112, ylim = H - 26 - gh;
    if ((cpu >= 0 || ram >= 0 || dsc >= 0) && y + 40 <= ylim) {
        int nbar = (cpu >= 0) + (ram >= 0) + (dsc >= 0); double g = 20, w3 = (W - 2 * m - g * (nbar - 1)) / nbar, x = m;
        if (cpu >= 0) { barra_pct("CPU", cpu, x, y, w3, 15); x += w3 + g; }
        if (ram >= 0) { barra_pct("RAM", ram, x, y, w3, 15); x += w3 + g; }
        if (dsc >= 0) { barra_pct(_("Disco"), dsc, x, y, w3, 15); }
        y += 50;
    } else if (y + 24 <= ylim) {
        char r[160]; resumo(mm, r, sizeof r); est_cor(cr, T.texto2, 1); est_rotulo(cr, r[0] ? r : _("sem métricas"), m, y + 18, W - 2 * m, 15, 0, 0); y += 30;
    }
    double dsp[24]; disp_ativo(mm->nome, dsp); char tt[120]; titulo_disp(_("Disponibilidade · 24 h"), hist_total(hist_de(mm->nome, 0)), tt, sizeof tt);
    double gy = H - 26 - gh; if (gy < y) gy = y;
    est_cor(cr, T.texto, 1); est_rotulo(cr, tt, m, gy + 18, W - 2 * m, 15, 1, 0);
    grafico(dsp, m, gy + 30, W - 2 * m, H - 26 - gy - 58 > 20 ? H - 26 - gy - 58 : 20, 11);
}
static void desenha_painel(void) {
    painel_n = visiveis(G_TODOS, painel_ordem);
    if (painel_pag > painel_n) painel_pag = 0;
    if (painel_pag == 0) desenha_painel_resumo(); else desenha_painel_ativo(&M[painel_ordem[painel_pag - 1]]);
    pontos_painel();
    zonas_limpa(); zona(0, 0, W, H, Z_PAINEL_TOQUE);
}
/* ---- estado para o teste automático (MONITOR_ESTADO) ---- */
static void publica(void) {
    if (!tu_estado_abre("MONITOR_ESTADO")) return;
    FILE *f = tu_est_f;
    int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, DefaultRootWindow(d), 0, 0, &ox, &oy, &ch);
    static const char *TN[] = {"lista", "detalhe", "edita"};
    int tot, fora, rec, desl; conta(G_TODOS, &tot, &fora, &rec, &desl);
    char inibe[64]; snprintf(inibe, sizeof inibe, "/tmp/inibe-tela/%d", (int)getpid());
    fprintf(f, "origem=%d %d\nW=%d\nH=%d\ntela=%s\naba=%d\npainel=%d\npainel_pag=%d\npainel_n=%d\npainel_alvo=%s\ninibe=%d\nativos=%d\nfora=%d\nreconhecidos=%d\n"
               "op_painel=%d\nmenu=%d\nrec_dlg=%d\napagar_dlg=%d\nteclado=%d\nfoco=%d\naviso=%s\nbanner=%s\nrol=%.0f\nrol_max=%.0f\ndet=%s\nerro=%s\nchip0=%s\n",
            ox, oy, W, H, painel ? "painel" : TN[tela], aba, painel, painel_pag, painel_n,
            painel && painel_pag > 0 && painel_pag <= painel_n ? M[painel_ordem[painel_pag - 1]].nome : "resumo",
            access(inibe, F_OK) == 0, tot, fora, rec, op_painel_ao_abrir, menu_mais, dlg_rec, dlg_apagar, teclado_vis, foco,
            aviso[0] && time(NULL) < aviso_ate ? aviso : "", banner_idx >= 0 && !painel && tela == T_LISTA ? M[banner_idx].nome : "", rol, rol_max, det_nome, erro_form, _(G_NOME[0]));
    if (tela == T_EDITA) { for (int k = 0; k < NF; k++) fprintf(f, "campo%d=%s\n", k, fm.c[k]); fprintf(f, "grupo=%d\nping=%d\npve=%d\n", fm.grupo, fm.ping, fm.pve);
                           if (foco >= 0) fprintf(f, "foco_y=%.0f\n", campo_y[foco] + 45); }
    for (int i = 0; i < nm; i++) fprintf(f, "a %s|%s|%s|%s|%s|%s|%ld|%s\n", M[i].nome, chave_estado(&M[i]), reconhecido(&M[i]) ? (M[i].rec_ate == -1 ? "volta" : "tempo") : "-",
                                         M[i].mac, M[i].ip, G_CHAVE[M[i].grupo], (long)M[i].rec_ate, M[i].wol_res[0] ? M[i].wol_res : "-");
    if (!painel && tela == T_LISTA) { static int idx[MAXM]; int nv = visiveis(aba, idx);
        for (int k = 0; k < nv; k++) fprintf(f, "item %d %s\n", Z_CARD + k, M[idx[k]].nome); }
    tu_estado_fecha();
}
static void desenha(void) {
    if (!cr) return;
    if (idioma_confere() && d) est_janela_app(d, win, _("Brisa Monitor"), "monitor");
    cairo_push_group(cr); tema_carrega(); if (painel) T = TEMA_ESCURO;
    est_fundo(cr, W, H); zonas_limpa();
    pthread_mutex_lock(&mx);
    if (painel) desenha_painel();
    else {
        if (tela == T_DET && acha(det_nome) < 0) tela = T_LISTA;
        if (tela == T_LISTA) desenha_lista(); else if (tela == T_DET) desenha_detalhe(); else desenha_edita();
        if (menu_mais && tela == T_LISTA) desenha_mais();
        if (dlg_rec && tela == T_DET) desenha_reconhecer();
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    publica();
    pthread_mutex_unlock(&mx);
}

/* ======================================================================== ações */
static void teclado(int sim) {
    if (sim == teclado_vis) return;
    teclado_vis = sim;
    if (d) { if (sim) est_foca(d, win); est_executa(sim ? "teclado mostrar" : "teclado esconder"); }
}
static void tela_cheia(int sim) {
    if (!d) return;
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = win;
    e.xclient.message_type = XInternAtom(d, "_NET_WM_STATE", False); e.xclient.format = 32;
    e.xclient.data.l[0] = sim ? 1 : 0; e.xclient.data.l[1] = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
    XSendEvent(d, DefaultRootWindow(d), False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(d);
}
static time_t prox_giro;
static void entra_painel(void) {
    painel = 1; painel_pag = 0; menu_mais = dlg_rec = 0; teclado(0); tela_cheia(1);
    est_inibe_tela(1); prox_giro = time(NULL) + op_painel_giro;
}
static void sai_painel(void) { painel = 0; painel_pag = 0; tela_cheia(0); est_inibe_tela(0); }
static void junta_portas(const Maq *m, int tipo, char *o, size_t n) {
    size_t k = 0; o[0] = 0;
    for (int i = 0; i < m->nv; i++) if (m->v[i].tipo == tipo) k += snprintf(o + k, n - k, "%s%d", k ? ", " : "", m->v[i].porta);
}
static void abre_form(int i) {
    memset(&fm, 0, sizeof fm); erro_form[0] = 0; dlg_apagar = 0; rol_form = 0;
    if (i < 0) { fm.novo = 1; fm.grupo = G_FISICO; fm.ping = 1; fm.pve = 1; }
    else {
        Maq *m = &M[i];
        snprintf(fm.c[F_NOME], 96, "%s", m->nome); snprintf(fm.c[F_IP], 96, "%s", m->ip);
        junta_portas(m, V_PORTA, fm.c[F_PORTAS], 96); junta_portas(m, V_HTTP, fm.c[F_HTTP], 96);
        for (int k = 0; k < m->nv; k++) { if (m->v[k].tipo == V_PING) fm.ping = 1; if (m->v[k].tipo == V_SSH) snprintf(fm.c[F_SSH], 96, "%s", m->v[k].usuario); }
        snprintf(fm.c[F_MAC], 96, "%s", m->mac); snprintf(fm.c[F_BCAST], 96, "%s", m->wol_destino);
        fm.grupo = m->grupo; fm.pve = m->pve_usar; fm.netbox = m->netbox; fm.desligada_ok = m->desligada_ok;
        snprintf(fm.nome_orig, sizeof fm.nome_orig, "%s", m->nome); snprintf(fm.nb, sizeof fm.nb, "%s", m->nb);
        snprintf(fm.wol_ssh, sizeof fm.wol_ssh, "%s", m->wol_ssh); snprintf(fm.wol_rele, sizeof fm.wol_rele, "%s", m->wol_rele); fm.wol_porta = m->wol_porta;
    }
    tela = T_EDITA; menu_mais = 0; foco = -1;
    if (fm.novo) { foco = F_NOME; seguir = 1; est_mt.tudo = 0; teclado(1); }
}
static void foca_campo(int k) { foco = k; seguir = 1; est_mt.tudo = 0; est_mt.aberto = 0; teclado(k >= 0); }
/* troca (ou apaga, linha NULL) a linha do ativo "alvo" no monitor.conf; comentários e opções gerais ficam */
static int conf_troca(const char *alvo, const char *linha) {
    FILE *f = fopen(conf_monitor(), "r"); char tmp[260]; snprintf(tmp, sizeof tmp, "%s.novo", conf_monitor());
    mkdir(dir_estacao(), 0755);
    FILE *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return 0; }
    char l[600]; int feito = 0;
    while (f && fgets(l, sizeof l, f)) {
        char c[600]; snprintf(c, sizeof c, "%s", l); apara(c);
        if (c[0] && c[0] != '#' && c[0] != '@') {
            char nome[80]; snprintf(nome, sizeof nome, "%s", c); char *b = strchr(nome, '|'); if (b) *b = 0; apara(nome);
            if (!strcasecmp(nome, alvo)) { if (linha && !feito) { fprintf(o, "%s\n", linha); feito = 1; } continue; }
        }
        fputs(l, o); if (l[0] && l[strlen(l) - 1] != '\n') fputc('\n', o);
    }
    if (linha && !feito) fprintf(o, "%s\n", linha);
    if (f) fclose(f);
    fclose(o); return rename(tmp, conf_monitor()) == 0;
}
/* 24/12: troca (ou acrescenta) a opção geral "@chave=valor" no monitor.conf, pelo mesmo caminho do Editar (arquivo .novo +
   rename; ativos, comentários e as outras opções ficam) */
static int conf_opcao(const char *chave, const char *valor) {
    FILE *f = fopen(conf_monitor(), "r"); char tmp[260]; snprintf(tmp, sizeof tmp, "%s.novo", conf_monitor());
    mkdir(dir_estacao(), 0755);
    FILE *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return 0; }
    char l[600]; int feito = 0; size_t k = strlen(chave);
    while (f && fgets(l, sizeof l, f)) {
        char c[600]; snprintf(c, sizeof c, "%s", l); apara(c);
        if (c[0] == '@' && !strncmp(c, chave, k) && (c[k] == '=' || c[k] == ' ')) { if (!feito) { fprintf(o, "%s=%s\n", chave, valor); feito = 1; } continue; }
        fputs(l, o); if (l[0] && l[strlen(l) - 1] != '\n') fputc('\n', o);
    }
    if (!feito) fprintf(o, "%s=%s\n", chave, valor);
    if (f) fclose(f);
    fclose(o); return rename(tmp, conf_monitor()) == 0;
}
static int le_lista_portas(const char *s, int *v, int max) {   /* "22, 445 3389" → números; -1 se algum é inválido */
    char b[96]; snprintf(b, sizeof b, "%s", s); int n = 0; char *sv = NULL;
    for (char *t = strtok_r(b, ",; ", &sv); t; t = strtok_r(NULL, ",; ", &sv)) {
        char *e; long p = strtol(t, &e, 10); if (*e || p < 1 || p > 65535) return -1;
        if (n < max) v[n++] = (int)p;
    }
    return n;
}
static void sem_barra(char *s) { for (; *s; s++) if (*s == '|' || *s == '\t') *s = ' '; }
static void salva_form(void) {
    for (int k = 0; k < NF; k++) { sem_barra(fm.c[k]); apara(fm.c[k]); }
    struct in_addr a; int pt[8], ph[8], npt = 0, nph = 0; unsigned char mac[6] = {0};
    erro_form[0] = 0;
    if (!fm.c[F_NOME][0]) snprintf(erro_form, sizeof erro_form, "%s", _("Dê um nome ao ativo."));
    else if (inet_pton(AF_INET, fm.c[F_IP], &a) != 1) snprintf(erro_form, sizeof erro_form, "%s", _("Endereço IPv4 inválido (ex.: 192.168.10.30)."));
    else if ((npt = le_lista_portas(fm.c[F_PORTAS], pt, 8)) < 0) snprintf(erro_form, sizeof erro_form, "%s", _("Portas TCP: números de 1 a 65535, separados por vírgula."));
    else if ((nph = le_lista_portas(fm.c[F_HTTP], ph, 8)) < 0) snprintf(erro_form, sizeof erro_form, "%s", _("Portas HTTP: números de 1 a 65535, separados por vírgula."));
    else if (fm.c[F_MAC][0] && !le_mac(fm.c[F_MAC], mac)) snprintf(erro_form, sizeof erro_form, "%s", _("MAC inválido (ex.: aa:bb:cc:dd:ee:ff)."));
    else if (fm.c[F_BCAST][0] && inet_pton(AF_INET, fm.c[F_BCAST], &a) != 1) snprintf(erro_form, sizeof erro_form, "%s", _("Destino do Ligar inválido (ex.: 192.168.10.255)."));
    else if (strchr(fm.c[F_SSH], ' ')) snprintf(erro_form, sizeof erro_form, "%s", _("Usuário SSH sem espaços."));
    if (!erro_form[0]) {
        pthread_mutex_lock(&mx);
        for (int i = 0; i < nm; i++) if (!strcasecmp(M[i].nome, fm.c[F_NOME]) && (fm.novo || strcasecmp(M[i].nome, fm.nome_orig)))
            snprintf(erro_form, sizeof erro_form, "%s", _("Já existe um ativo com esse nome."));
        pthread_mutex_unlock(&mx);
    }
    if (erro_form[0]) return;
    if (fm.c[F_MAC][0]) snprintf(fm.c[F_MAC], 96, "%02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    char ver[300] = ""; size_t k = 0;
    if (fm.ping) k += snprintf(ver + k, sizeof ver - k, "ping");
    for (int i = 0; i < npt; i++) k += snprintf(ver + k, sizeof ver - k, "%sporta:%d", k ? "," : "", pt[i]);
    for (int i = 0; i < nph; i++) k += snprintf(ver + k, sizeof ver - k, "%shttp:%d", k ? "," : "", ph[i]);
    if (fm.c[F_SSH][0]) k += snprintf(ver + k, sizeof ver - k, "%sssh:%s", k ? "," : "", fm.c[F_SSH]);
    if (!k) snprintf(ver, sizeof ver, "ping");
    char op[300]; size_t j = snprintf(op, sizeof op, "grupo=%s", G_CHAVE[fm.grupo]);
    if (fm.c[F_BCAST][0]) j += snprintf(op + j, sizeof op - j, " wol=%s", fm.c[F_BCAST]);
    if (fm.wol_porta) j += snprintf(op + j, sizeof op - j, " wol_porta=%d", fm.wol_porta);
    if (!fm.pve) j += snprintf(op + j, sizeof op - j, " pve=0");
    if (fm.desligada_ok) j += snprintf(op + j, sizeof op - j, " desligada_ok=1");
    if (fm.wol_ssh[0]) j += snprintf(op + j, sizeof op - j, " wol_ssh=%s", fm.wol_ssh);
    if (fm.wol_rele[0]) j += snprintf(op + j, sizeof op - j, " wol_rele=%s", fm.wol_rele);
    if (fm.nb[0] && !strchr(fm.nb, ' ')) j += snprintf(op + j, sizeof op - j, " nb=%s", fm.nb);
    char linha[800]; snprintf(linha, sizeof linha, "%-14s | %-15s | %-24s | %-17s | %s", fm.c[F_NOME], fm.c[F_IP], ver, fm.c[F_MAC], op);
    if (!conf_troca(fm.novo ? fm.c[F_NOME] : fm.nome_orig, linha)) { snprintf(erro_form, sizeof erro_form, _("Não consegui gravar: %s"), strerror(errno)); return; }
    le_conf(); pedir_agora = 1;
    snprintf(det_nome, sizeof det_nome, "%s", fm.c[F_NOME]);
    char t[160]; snprintf(t, sizeof t, fm.novo ? _("%s adicionado") : _("%s salvo"), fm.c[F_NOME]); poe_aviso(t, 0, 5);
    foca_campo(-1); teclado(0); tela = fm.novo ? T_LISTA : T_DET; rol_det = 0;
}
static void apaga_form(void) {
    char linha[200];
    if (fm.netbox) { snprintf(linha, sizeof linha, "%s | - | | | ignorar=1 nb=%s", fm.nome_orig, fm.nb); conf_troca(fm.nome_orig, linha); }
    else conf_troca(fm.nome_orig, NULL);
    le_conf(); pedir_agora = 1;
    char t[160]; snprintf(t, sizeof t, fm.netbox ? _("%s escondido") : fm.nb[0] ? _("%s voltou aos dados do NetBox") : _("%s apagado"), fm.nome_orig); poe_aviso(t, 0, 5);
    dlg_apagar = 0; foca_campo(-1); teclado(0); tela = T_LISTA;
}
static void reconhece(int z) {
    int i = acha(det_nome); if (i < 0) return;
    time_t t = time(NULL);
    pthread_mutex_lock(&mx);
    M[i].rec_ate = z == Z_R_30 ? t + 1800 : z == Z_R_2H ? t + 7200 : z == Z_R_1D ? t + 86400 : -1;
    rec_grava();
    pthread_mutex_unlock(&mx);
    char a[160]; snprintf(a, sizeof a, _("Alerta de %s reconhecido"), M[i].nome); poe_aviso(a, 0, 5);
    if (aviso_ruim) aviso_ruim = 0;
    dlg_rec = 0;
}
static void toque(int z) {
    if (painel) { if (z == Z_PAINEL_TOQUE) sai_painel(); return; }
    if (est_mt.aberto) { if (tela == T_EDITA && foco >= 0) est_mt_toque(z, d, win, fm.c[foco], sizeof fm.c[foco]); return; }
    if (tela == T_LISTA && menu_mais) {
        menu_mais = 0;
        switch (z) {
        case Z_M_NOVO: abre_form(-1); break;
        case Z_M_IMPORTA: pedir_importa = 1; break;
        case Z_M_CHAVE: chave_ssh(); break;
        case Z_M_VERIF: pedir_agora = 1; poe_aviso(_("Verificando todos…"), 0, 4); break;
        case Z_M_PAINEL: {   /* 24/12: alterna e continua no menu (o interruptor mostra o novo estado) */
            int novo = !op_painel_ao_abrir;
            if (conf_opcao("@painel", novo ? "1" : "0")) { le_conf(); poe_aviso(novo ? _("Vai abrir no painel") : _("Vai abrir na lista"), 0, 3); }
            else poe_aviso(_("Não consegui gravar a opção"), 1, 4);
            menu_mais = 1; break; }
        }
        return;
    }
    if (tela == T_DET && dlg_rec) { if (z >= Z_R_30 && z <= Z_R_VOLTA) reconhece(z); else if (z == Z_R_CANC || z == Z_R_FORA) dlg_rec = 0; return; }
    if (tela == T_EDITA && dlg_apagar) { if (z == Z_D_SIM) apaga_form(); else dlg_apagar = 0; return; }
    if (z == Z_TOAST) { aviso[0] = 0; return; }
    if (tela == T_LISTA) {
        static int idx[MAXM]; pthread_mutex_lock(&mx); int nv = visiveis(aba, idx); pthread_mutex_unlock(&mx);
        if (z >= Z_LIGAR && z < Z_LIGAR + nv) { acorda(idx[z - Z_LIGAR]); return; }
        if (z >= Z_CARD && z < Z_CARD + nv) { snprintf(det_nome, sizeof det_nome, "%s", M[idx[z - Z_CARD]].nome); tela = T_DET; rol_det = 0; return; }
        if (z >= Z_CHIP && z < Z_CHIP + 6) { aba = z - Z_CHIP; rol = 0; return; }
        switch (z) {
        case Z_PAINEL: entra_painel(); break;
        case Z_VERIFICA: pedir_agora = 1; poe_aviso(_("Verificando todos…"), 0, 4); break;
        case Z_MAIS: menu_mais = 1; break;
        case Z_NOVO: abre_form(-1); break;
        case Z_M_IMPORTA: pedir_importa = 1; break;
        case Z_BANNER: if (banner_idx >= 0 && banner_idx < nm) { snprintf(det_nome, sizeof det_nome, "%s", M[banner_idx].nome); tela = T_DET; rol_det = 0;
                                                  int nf = 0; for (int i = 0; i < nm; i++) if (M[i].estado == E_FORA && !reconhecido(&M[i]) && !M[i].acordando_ate) nf++;
                                                  if (nf == 1) dlg_rec = 1; } break;
        }
        return;
    }
    if (tela == T_DET) {
        int i = acha(det_nome);
        switch (z) {
        case Z_VOLTAR: tela = T_LISTA; det_nome[0] = 0; break;
        case Z_EDITAR: if (i >= 0) abre_form(i); break;
        case Z_LIGAR_D: if (i >= 0) acorda(i); break;
        case Z_VERIF_D: pedir_agora = 1; poe_aviso(_("Verificando…"), 0, 3); break;
        case Z_RECON: dlg_rec = 1; break;
        case Z_DESRECON: if (i >= 0) { pthread_mutex_lock(&mx); M[i].rec_ate = 0; rec_grava(); pthread_mutex_unlock(&mx); } break;
        }
        return;
    }
    /* formulário */
    switch (z) {
    case Z_F_CANC: foca_campo(-1); teclado(0); erro_form[0] = 0; tela = fm.novo ? T_LISTA : T_DET; break;
    case Z_F_SALVAR: salva_form(); break;
    case Z_F_TECLADO: if (teclado_vis) teclado(0); else { if (foco < 0) foco = F_NOME; seguir = 1; teclado(1); } break;
    case Z_F_APAGAR: if (rot_apagar()) { foca_campo(-1); dlg_apagar = 1; } break;
    case Z_F_PING: fm.ping = !fm.ping; break;
    case Z_F_PVE: fm.pve = !fm.pve; break;
    default:
        if (z >= Z_F_GRUPO && z < Z_F_GRUPO + 5) fm.grupo = G_FISICO + z - Z_F_GRUPO;
        else if (z >= Z_F_CAMPO && z < Z_F_CAMPO + NF) foca_campo(z - Z_F_CAMPO);
    }
}
static void tecla_campo(XKeyEvent *k) {
    char *campo = fm.c[foco]; size_t n = sizeof fm.c[foco];
    char b[16]; KeySym ks; XLookupString(k, b, sizeof b, &ks, NULL);
    size_t l = strlen(campo); erro_form[0] = 0;
    if (est_tecla_colar(k)) est_mt_cola(d, win, campo, n);
    else if (ks == XK_BackSpace) { if (!est_mt_substitui(campo)) { l = tu_ant(campo, (int)l); campo[l] = 0; } }
    else if (ks == XK_Escape) { foca_campo(-1); }
    else if (ks == XK_Return || ks == XK_KP_Enter || ks == XK_Tab) { if (foco + 1 < NF) foca_campo(foco + 1); else foca_campo(-1); }
    else if (!(k->state & ControlMask)) {
        char u[8]; int nu = tu_utf8_de_keysym(ks, u);
        if (nu > 0 && !(nu == 1 && u[0] == '|')) { if (est_mt_substitui(campo)) l = strlen(campo); if (l + nu < n - 1) { memcpy(campo + l, u, nu); campo[l + nu] = 0; } }
    }
}

/* ======================================================================== teste sem X (monitor-teste-rede) */
static int teste_wol(int i) {   /* manda o WOL e confere o pacote recebido em 127.0.0.1 (1ª porta de @wol_portas) */
    int s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_port = htons(op_wol_portas[0]); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (s < 0 || bind(s, (void *)&a, sizeof a)) { printf("WOL: não consegui escutar na porta %d\n", op_wol_portas[0]); return 0; }
    acorda(i);
    struct timeval tv = {2, 0}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    unsigned char b[200], mac[6]; int n = recv(s, b, sizeof b, 0); close(s);
    if (n != 102 || !le_mac(M[i].mac, mac)) { printf("WOL: recebi %d bytes\n", n); return 0; }
    for (int k = 0; k < 6; k++) if (b[k] != 0xff) return 0;
    for (int k = 0; k < 16; k++) if (memcmp(b + 6 + k * 6, mac, 6)) return 0;
    return 1;
}
static int modo_teste(int argc, char **argv) {
    int importar = 0, rodadas = 2; const char *wol = NULL;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--importa")) importar = 1;
        else if (!strcmp(argv[i], "--rodadas") && i + 1 < argc) rodadas = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--wol") && i + 1 < argc) wol = argv[++i];
    }
    sem_notifica = 1;
    tema_carrega(); le_conf();
    if (importar) { int n = importa_netbox(); printf("IMPORTA %d %s\n", n, import_txt); le_conf(); }
    proxmox_le(); printf("PROXMOX %s\n", pve_txt[0] ? pve_txt : "sem proxmox.conf");
    for (int r = 0; r < rodadas; r++) { for (int i = 0; i < nm; i++) verifica(i); proxmox_le(); for (int i = 0; i < nm; i++) atualiza_saude(&M[i]); }
    for (int i = 0; i < nm; i++) {
        Maq *m = &M[i]; char r[160]; resumo(m, r, sizeof r);
        printf("MAQ %s|%s|%s|%s|%s|%s|%s|%s\n", m->nome, m->ip, G_CHAVE[m->grupo], txt_estado(m), r, m->saude, m->mac, m->wol_destino);
    }
    if (wol) for (int i = 0; i < nm; i++) if (!strcmp(M[i].nome, wol)) printf("WOL %s %s\n", wol, teste_wol(i) ? "ok" : "falhou");
    if (aviso[0]) printf("AVISO %s\n", aviso);
    return 0;
}

/* ======================================================================== prévia PNG (sem X, sem rede) */
static int previa(void) {
    tema_carrega(); idioma_inicia("monitor"); setenv("HOME", "/tmp/monitor-previa", 1);
    W = env_int("MONITOR_W", 800); H = env_int("MONITOR_H", 424);
    const char *nomes[] = {"pve1", "pve2", "firewall", "switch-core", "srv-linux-01", "srv-linux-02", "srv-win-ad", "srv-win-ts", "nas", "Internet"};
    int grp[] = {G_FISICO, G_FISICO, G_REDE, G_REDE, G_LINUX, G_LINUX, G_WINDOWS, G_WINDOWS, G_FISICO, G_REDE};
    time_t t = time(NULL); nm = 10;
    for (int i = 0; i < nm; i++) { Maq *m = &M[i]; memset(m, 0, sizeof *m); snprintf(m->nome, sizeof m->nome, "%s", nomes[i]); m->pve_usar = 1;
        snprintf(m->ip, sizeof m->ip, "192.168.%d.%d", 20 + i % 2, 10 + i); m->grupo = grp[i]; m->estado = i == 1 || i == 6 ? E_FORA : i == 7 ? E_DESLIGADA : E_OK; m->nv = 2;
        m->desde = t - (i == 1 ? 760 : i == 6 ? 4000 : 86400 * 3);
        m->v[0] = (Verif){V_PING, 0, "", m->estado == E_OK, 3 + i, ""}; snprintf(m->v[0].txt, 48, m->estado == E_OK ? "ping %d ms" : "ping sem resposta", 3 + i);
        m->v[1] = (Verif){V_PORTA, 22, "", m->estado == E_OK, 4, ""}; snprintf(m->v[1].txt, 48, m->estado == E_OK ? "porta 22 aberta (4 ms)" : "porta 22 fechada");
        Hist *h = hist_de(m->nome, 1); long hr = t / 3600;
        for (int k = 0; k < 24; k++) { long x = hr - 23 + k; int s = (int)(x % 24); h->hora[s] = x; h->tot[s] = 120;
            h->ok[s] = (i == 1 && k == 23) ? 60 : (i == 1 && k == 9) ? 110 : (i == 6 && k >= 22) ? (k == 22 ? 80 : 0) : (i == 3 && k == 15) ? 100 : 120; }
    }
    M[6].rec_ate = -1; M[6].caiu = 1;
    M[0].tem_pve = 1; snprintf(M[0].pve_estado, 16, "running"); M[0].pve_cpu = 23; M[0].pve_ram = 61; M[0].pve_disco = -1; M[0].pve_storage = 72; M[0].pve_dias = 12;
    M[4].tem_pve = 1; snprintf(M[4].pve_estado, 16, "running"); M[4].pve_cpu = 12; M[4].pve_ram = 48; M[4].pve_disco = -1; M[4].pve_storage = -1; M[4].pve_dias = 12;
    M[5].tem_pve = 1; snprintf(M[5].pve_estado, 16, "running"); M[5].pve_cpu = 95; M[5].pve_ram = 70; M[5].pve_disco = -1; M[5].pve_storage = -1; M[5].pve_dias = 3;
    for (int i = 0; i < nm; i++) atualiza_saude(&M[i]);
    snprintf(M[0].mac, 24, "aa:bb:cc:00:00:01"); snprintf(M[1].mac, 24, "aa:bb:cc:00:00:02"); snprintf(M[8].mac, 24, "aa:bb:cc:00:00:08");
    M[1].netbox = 1; snprintf(M[1].nb, 40, "pve2");
    const char *tl = getenv("MONITOR_TELA"); if (!tl) tl = "lista";
    snprintf(det_nome, sizeof det_nome, "pve2");
    if (!strcmp(tl, "detalhe")) tela = T_DET;
    else if (!strcmp(tl, "detalhe-ok")) { tela = T_DET; snprintf(det_nome, sizeof det_nome, "pve1"); }
    else if (!strcmp(tl, "reconhecer")) { tela = T_DET; dlg_rec = 1; }
    else if (!strcmp(tl, "edita")) { abre_form(1); foco = F_MAC; teclado_vis = 0; }
    else if (!strcmp(tl, "novo")) { abre_form(-1); teclado_vis = 0; snprintf(fm.c[F_NOME], 96, "Servidor novo"); foco = F_IP; }
    else if (!strcmp(tl, "mais")) { menu_mais = 1; snprintf(import_txt, sizeof import_txt, _("NetBox: %d máquinas (%d físicos, %d rede, %d Linux, %d Windows)"), 42, 4, 3, 29, 6); }
    else if (!strcmp(tl, "painel")) painel = 1;
    else if (!strcmp(tl, "painel-ativo")) { painel = 1; painel_pag = env_int("MONITOR_PAG", 1); }
    if (getenv("MONITOR_ABA")) aba = atoi(getenv("MONITOR_ABA"));
    if (!strcmp(tl, "lista")) { char pa[160]; snprintf(pa, sizeof pa, _("Pedido de ligar enviado para %s (%d pacotes)"), "nas", 12); poe_aviso(pa, 0, 60); }
    if (getenv("MONITOR_W")) W = atoi(getenv("MONITOR_W"));   /* F6: prévia em retrato */
    if (getenv("MONITOR_H")) H = atoi(getenv("MONITOR_H"));
    sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
    desenha(); cairo_surface_write_to_png(sup, getenv("MONITOR_PNG")); return 0;
}

/* ======================================================================== principal */
static volatile sig_atomic_t sair;
static void ao_sinal(int s) { (void)s; sair = 1; }
static double agora_s(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec / 1e6; }
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (docs/36 §18): est_texto/est_botao/est_pilula com limite → curta, piso 0,85×, "…" */
    signal(SIGPIPE, SIG_IGN);
    if (argc > 1 && !strcmp(argv[1], "--teste")) { setenv("ESTACAO_IDIOMA", "pt", 1); return modo_teste(argc, argv); }
    if (getenv("MONITOR_PNG")) return previa();
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "monitor: sem DISPLAY\n"); return 1; }
    tema_carrega();
    if (est_ja_aberto(d, "monitor")) return 0;
    idioma_inicia("monitor");
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_sinal; sigaction(SIGTERM, &sg, NULL); sigaction(SIGINT, &sg, NULL); sigaction(SIGHUP, &sg, NULL);
    signal(SIGCHLD, SIG_IGN);
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Brisa Monitor"), "monitor");
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | StructureNotifyMask | KeyPressMask);
    le_conf(); rec_carrega(); hist_carrega();
    int abre_painel = (argc > 1 && !strcmp(argv[1], "--painel")) || op_painel_ao_abrir;
    if (abre_painel) {   /* já nasce em tela cheia (quiosque) */
        Atom st = XInternAtom(d, "_NET_WM_STATE", False), fs = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
        XChangeProperty(d, win, st, XA_ATOM, 32, PropModeReplace, (unsigned char *)&fs, 1);
        painel = 1; est_inibe_tela(1); prox_giro = time(NULL) + op_painel_giro;
    }
    XMapRaised(d, win); est_mt_liga(d, win, desenha);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    if (pipe(aviso_pipe) == 0) { fcntl(aviso_pipe[0], F_SETFL, O_NONBLOCK); fcntl(aviso_pipe[1], F_SETFL, O_NONBLOCK); }
    {   /* a thread de verificação não recebe os sinais (o SIGTERM interrompe o select do laço principal) */
        sigset_t s, velho; sigemptyset(&s); sigaddset(&s, SIGTERM); sigaddset(&s, SIGINT); sigaddset(&s, SIGHUP);
        pthread_sigmask(SIG_BLOCK, &s, &velho); pthread_t th; pthread_create(&th, NULL, vigia, NULL); pthread_sigmask(SIG_SETMASK, &velho, NULL);
    }
    struct stat st0; time_t mt0 = stat(conf_monitor(), &st0) == 0 ? st0.st_mtime : 0, mt1 = stat(conf_netbox_lista(), &st0) == 0 ? st0.st_mtime : 0;
    int xf = ConnectionNumber(d), alvo = -1, py0 = 0, arrastou = 0, precisa = 0; double r0 = 0, prox_desenho = 0; time_t aviso_visto = 0, prox_conf = time(NULL) + 5;
    XEvent ev; EstGesto gst = {0};
    while (!sair) {
        while (!XPending(d) && !sair) {
            double t = agora_s(), espera = 30;
            if (precisa) espera = prox_desenho - t;
            if (painel) { double g = prox_giro - t; if (g < espera) espera = g; }
            if (aviso[0] && aviso_ate > (time_t)t && aviso_ate - t + 0.2 < espera) espera = aviso_ate - t + 0.2;
            if (prox_conf - t < espera) espera = prox_conf - t;
            if (espera < 0) espera = 0;
            fd_set fs; FD_ZERO(&fs); FD_SET(xf, &fs); FD_SET(aviso_pipe[0], &fs);
            struct timeval tv = {(long)espera, (long)((espera - (long)espera) * 1e6)};
            int r = select((xf > aviso_pipe[0] ? xf : aviso_pipe[0]) + 1, &fs, NULL, NULL, &tv);
            if (sair) break;
            if (r > 0 && FD_ISSET(aviso_pipe[0], &fs)) { char b[64]; while (read(aviso_pipe[0], b, sizeof b) > 0) {} if (!precisa) { precisa = 1; if (prox_desenho < agora_s()) prox_desenho = agora_s() + 0.15; } }
            time_t tn = time(NULL);
            if (tn >= prox_conf) {   /* a cada 5 s: lista editada fora do app (Editor ou importação)? */
                prox_conf = tn + 5; struct stat st;
                if (stat(conf_monitor(), &st) == 0 && st.st_mtime != mt0) { mt0 = st.st_mtime; conf_mudou = 1; }
                if (stat(conf_netbox_lista(), &st) == 0 && st.st_mtime != mt1) { mt1 = st.st_mtime; conf_mudou = 1; }
            }
            if (painel && tn >= prox_giro) { painel_pag++; if (painel_pag > painel_n) painel_pag = 0; prox_giro = tn + op_painel_giro; precisa = 1; prox_desenho = 0; }
            if (aviso[0] && aviso_ate && tn >= aviso_ate && aviso_visto != aviso_ate) { aviso_visto = aviso_ate; precisa = 1; prox_desenho = 0; }
            if (precisa && agora_s() >= prox_desenho) { desenha(); precisa = 0; prox_desenho = agora_s() + (painel ? 1 : 1.5); }
        }
        if (sair) break;
        XNextEvent(d, &ev);
        if (est_pediu_fechar(&ev)) break;
        if (ev.type == Expose && ev.xexpose.count == 0) desenha();
        else if (ev.type == ConfigureNotify && (ev.xconfigure.width != W || ev.xconfigure.height != H)) {
            W = ev.xconfigure.width; H = ev.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); seguir = 1; desenha();
        } else if (ev.type == KeyPress) {
            if (!painel && tela == T_EDITA && foco >= 0 && !dlg_apagar) { seguir = 1; tecla_campo(&ev.xkey); }
            else if (XLookupKeysym(&ev.xkey, 0) == XK_Escape) {
                if (painel) sai_painel(); else if (dlg_rec) dlg_rec = 0; else if (dlg_apagar) dlg_apagar = 0; else if (menu_mais) menu_mais = 0;
                else if (tela == T_EDITA) { teclado(0); tela = fm.novo ? T_LISTA : T_DET; } else if (tela == T_DET) tela = T_LISTA; else break;
            }
            desenha();
        } else if (ev.type == ButtonPress && ev.xbutton.button == 3 && !painel && tela == T_EDITA && !dlg_apagar) {   /* segurar: seleção no campo */
            int z = zona_em(ev.xbutton.x, ev.xbutton.y);
            if (z >= Z_F_CAMPO && z < Z_F_CAMPO + NF && !est_mt.aberto) { if (foco != z - Z_F_CAMPO) { foca_campo(z - Z_F_CAMPO); desenha(); } est_mt_abre(ev.xbutton.x, ev.xbutton.y, 0); alvo = -2; desenha(); }
        } else if (ev.type == ButtonPress && (ev.xbutton.button == 4 || ev.xbutton.button == 5) && !painel) {
            double dv = ev.xbutton.button == 4 ? -60 : 60; if (tela == T_EDITA) rol_form += dv; else if (tela == T_DET) rol_det += dv; else rol += dv; desenha();
        } else if (ev.type == ButtonPress && ev.xbutton.button == 1) {
            if (!painel && est_mt_aperta(ev.xbutton.x, ev.xbutton.y)) { alvo = -2; continue; }
            alvo = zona_em(ev.xbutton.x, ev.xbutton.y); py0 = ev.xbutton.y; arrastou = 0; r0 = tela == T_EDITA ? rol_form : tela == T_DET ? rol_det : rol;
            est_gesto_aperta(&gst, &ev.xbutton);   /* 23/12 (NO6): toque × rolagem */
            int rolavel = alvo == Z_LISTA || alvo == Z_DET || alvo == Z_F_FORM || (alvo >= Z_CARD && alvo < Z_LIGAR) || (alvo >= Z_F_CAMPO && alvo < Z_F_CAMPO + NF);
            if (!painel && !rolavel) { est_realca(cr, sup, ev.xbutton.x, ev.xbutton.y); XFlush(d); }
        } else if (ev.type == MotionNotify && alvo >= 0 && !painel) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &ev)) ;
            est_gesto_move(&gst, ev.xmotion.x, ev.xmotion.y);
            int dy = ev.xmotion.y - py0;
            int rolavel = !menu_mais && !dlg_rec && !dlg_apagar && (alvo == Z_LISTA || alvo == Z_DET || alvo == Z_F_FORM || alvo >= Z_CARD || (alvo >= Z_F_CAMPO && alvo < Z_F_CAMPO + NF)
                          || (tela == T_DET && alvo >= Z_LIGAR_D && alvo <= Z_DESRECON));
            if (rolavel && (arrastou || abs(dy) > 14)) {
                arrastou = 1;
                if (tela == T_EDITA) rol_form = r0 - dy; else if (tela == T_DET) { rol_det = r0 - dy; if (rol_det > rol_det_max) rol_det = rol_det_max; if (rol_det < 0) rol_det = 0; } else rol = r0 - dy;
                desenha();
            }
        } else if (ev.type == ButtonRelease && ev.xbutton.button == 1) {
            if (alvo == -2) { alvo = -1; desenha(); continue; }
            int z = zona_em(ev.xbutton.x, ev.xbutton.y);
            int gclique = est_gesto_clique(&gst, &ev.xbutton);   /* 23/12 (NO6): cartão da lista só com toque curto e parado */
            if (painel) { if (alvo == Z_PAINEL_TOQUE) toque(Z_PAINEL_TOQUE); }
            else if (!arrastou && alvo != -1 && (est_mt.aberto || (alvo >= Z_CARD && alvo < Z_LIGAR ? gclique : z == alvo))) toque(est_mt.aberto ? z : alvo);
            else if (!arrastou && tela == T_EDITA && foco >= 0 && z == Z_F_FORM) foca_campo(-1);
            alvo = -1; arrastou = 0; desenha();
        }
    }
    pthread_mutex_lock(&mx); hist_grava(); pthread_mutex_unlock(&mx);
    est_inibe_tela(0);
    if (teclado_vis) est_executa("teclado esconder");
    XDestroyWindow(d, win); XCloseDisplay(d);
    return 0;
}
