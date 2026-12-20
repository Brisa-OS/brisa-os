/*
 * monitor.c — Brisa Monitor 0.2 (20/12/2026): o tablet vigia o homelab sozinho, sem servidor e sem agente
 * (decisões do Alan, 19–20/12; desenho em docs/26-monitor-de-recursos.md).
 *  - lista manual em ~/.estacao/monitor.conf ("nome | ip | verificações | mac | opções") + lista importada do NetBox
 *    em ~/.estacao/monitor-netbox.conf (botão Mais → Importar do NetBox; a manual vence quando o nome se repete);
 *  - 4 grupos com abas: Físicos, Rede, Linux, Windows (classificação: papel/plataforma do NetBox, nome e portas);
 *  - verificações numa thread: ping por socket ICMP próprio, porta TCP, HTTP, SSH (Linux, 1 fork a cada 5 min);
 *  - saúde sem agente pela API do Proxmox (1 chamada por host, 60 s): estado da VM, CPU, RAM, disco, storage;
 *    CPU ≥ 90%, RAM ≥ 92% ou disco ≥ 90% = "atenção" (amarelo); VM parada no Proxmox = "desligada" (cinza);
 *  - 3 falhas seguidas = vermelho, 2 sucessos = verde (histerese); caiu → faixa, tela acesa e (opcional) som;
 *  - Wake-on-LAN nos físicos: broadcast dirigido (calculado do prefixo), unicast e repetidor por SSH;
 *  - modo painel: tela cheia, tema escuro, páginas que giram sozinhas e tela sempre acesa no carregador;
 *  - Wi-Fi do tablet fora → cinza ("sem rede"), sem alarme falso.
 * Segredos (root 600, fora do projeto): /mnt/sd/monitor/netbox.conf (url=, token=) e /mnt/sd/monitor/proxmox.conf
 * ("url | usuario@realm!token=segredo", um host por linha). Os tokens vão para o curl por arquivo temporário (-K),
 * nunca na linha de comando.
 * Uso: monitor [--painel]   ·   teste automático sem X: monitor --teste (ver monitor-teste)
 * Prévia sem X: MONITOR_PNG=saida.png [MONITOR_DETALHE=1] [MONITOR_PAINEL=1] [MONITOR_ABA=0..4].
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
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
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>
#include "estacao.h"
#include "json-mini.h"

#define VERSAO "0.2"
#define MAXM 96
#define MAXV 6
enum { V_PING, V_PORTA, V_HTTP, V_SSH };
enum { E_NOVO, E_OK, E_FORA, E_SEMREDE, E_DESLIGADA };
enum { G_TODOS, G_FISICO, G_REDE, G_LINUX, G_WINDOWS, G_OUTRO };
static const char *G_NOME[] = {"Todos", "Físicos", "Rede", "Linux", "Windows", "Outros"};
static const char *G_CHAVE[] = {"", "fisico", "rede", "linux", "windows", "outro"};
typedef struct { int tipo, porta; char usuario[40]; int ok; int ms; char txt[48]; } Verif;
typedef struct {
    char nome[40], ip[48], mac[24], wol_destino[48], wol_ssh[64];
    Verif v[MAXV]; int nv;
    int grupo, netbox, desligada_ok, ignorar;
    int estado, falhas, sucessos, checando, parcial;
    time_t ultima, prox_ssh, acordando_ate;
    char ssh_txt[120]; double carga, ram, disco, dias; int tem_ssh;
    /* Proxmox */
    int tem_pve; time_t pve_quando; char pve_estado[16], pve_no[32];
    double pve_cpu, pve_ram, pve_disco, pve_storage, pve_dias; int pve_ncpu;
    char saude[120], atencao[64];
} Maq;

static Maq M[MAXM]; static int nm;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static int aviso_pipe[2] = {-1, -1};
static volatile int pedir_agora, conf_mudou, pedir_importa;
static char aviso[160]; static time_t aviso_ate; static int aviso_ruim;
/* opções gerais (linhas "@chave=valor" no monitor.conf) */
static int op_som, op_painel_ao_abrir, op_wol_porta = 9, op_lim_cpu = 90, op_lim_ram = 92, op_lim_disco = 90;
static char op_wol_ssh[64];

static Display *d; static Window win; static int W = 800, H = 424, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int detalhe = -1, pagina, aba, menu_mais, painel;
static char import_txt[160];

/* ---------------- caminhos ---------------- */
static const char *dir_estacao(void) {
    static char p[200]; const char *h = getenv("HOME"); snprintf(p, sizeof p, "%s/.estacao", h ? h : "/root"); return p;
}
static const char *conf_monitor(void) { static char p[220]; snprintf(p, sizeof p, "%s/monitor.conf", dir_estacao()); return p; }
static const char *conf_netbox_lista(void) { static char p[220]; snprintf(p, sizeof p, "%s/monitor-netbox.conf", dir_estacao()); return p; }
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

/* ---------------- configuração ---------------- */
static void cria_exemplo(void) {
    mkdir(dir_estacao(), 0755);
    FILE *f = fopen(conf_monitor(), "w"); if (!f) return;
    fputs("# Brisa Monitor — uma máquina por linha:\n"
          "#   nome | ip | verificações | mac (WOL, opcional) | opções\n"
          "# verificações: ping, porta:445, http:8088, ssh:usuario (Linux; chave em Mais → Chave SSH)\n"
          "# opções: grupo=fisico|rede|linux|windows, wol_destino=192.168.10.255, wol_ssh=usuario@maquina, desligada_ok=1\n"
          "# As máquinas do NetBox entram por Mais → Importar do NetBox (arquivo monitor-netbox.conf, não editar).\n"
          "# Opções gerais: @som=1 (toca ao cair), @painel=1 (abre no modo painel), @wol_ssh=usuario@maquina (repetidor\n"
          "#   padrão), @limite_cpu=90, @limite_ram=92, @limite_disco=90\n"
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
static int le_arquivo(const char *arq, Maq *novo, int n, int netbox) {
    FILE *f = fopen(arq, "r"); if (!f) return n;
    char l[400];
    while (fgets(l, sizeof l, f) && n < MAXM) {
        char *p = l; apara(p); if (!*p || *p == '#') continue;
        if (*p == '@') {   /* opção geral */
            if (netbox) continue;
            char *ig = strchr(p, '='); if (!ig) continue; *ig = 0; const char *v = ig + 1;
            if (!strcmp(p, "@som")) op_som = atoi(v);
            else if (!strcmp(p, "@painel")) op_painel_ao_abrir = atoi(v);
            else if (!strcmp(p, "@wol_ssh")) snprintf(op_wol_ssh, sizeof op_wol_ssh, "%s", v);
            else if (!strcmp(p, "@wol_porta")) op_wol_porta = atoi(v) > 0 ? atoi(v) : 9;
            else if (!strcmp(p, "@limite_cpu")) op_lim_cpu = atoi(v);
            else if (!strcmp(p, "@limite_ram")) op_lim_ram = atoi(v);
            else if (!strcmp(p, "@limite_disco")) op_lim_disco = atoi(v);
            continue;
        }
        char *campo[5] = {0}; int k = 0; char *s = p;
        while (k < 5) { campo[k++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
        for (int i = 0; i < k; i++) apara(campo[i]);
        if (k < 2 || !*campo[0] || !*campo[1]) continue;
        int rep = -1;   /* a lista manual vence a importada (mesmo nome) */
        for (int i = 0; i < n; i++) if (!strcasecmp(novo[i].nome, campo[0])) rep = i;
        if (rep >= 0) continue;
        Maq *m = &novo[n++]; memset(m, 0, sizeof *m); m->netbox = netbox; m->grupo = -1;
        snprintf(m->nome, sizeof m->nome, "%s", campo[0]); snprintf(m->ip, sizeof m->ip, "%s", campo[1]);
        if (k > 3) snprintf(m->mac, sizeof m->mac, "%s", campo[3]);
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
            else if (!strncmp(t, "wol_ssh=", 8)) snprintf(m->wol_ssh, sizeof m->wol_ssh, "%s", t + 8);
            else if (!strncmp(t, "grupo=", 6)) m->grupo = grupo_por_nome(t + 6);
            else if (!strcmp(t, "desligada_ok=1")) m->desligada_ok = 1;
            else if (!strcmp(t, "ignorar=1")) m->ignorar = 1;   /* tira da tela uma máquina que veio do NetBox */
        } }
        if (m->grupo < 0) m->grupo = grupo_auto(m);
    }
    fclose(f); return n;
}
static void le_conf(void) {
    if (access(conf_monitor(), F_OK)) cria_exemplo();
    static Maq novo[MAXM]; memset(novo, 0, sizeof novo);
    int n = le_arquivo(conf_monitor(), novo, 0, 0);
    n = le_arquivo(conf_netbox_lista(), novo, n, 1);
    int k = 0; for (int i = 0; i < n; i++) if (!novo[i].ignorar) { if (k != i) novo[k] = novo[i]; k++; }
    n = k;
    pthread_mutex_lock(&mx);
    for (int i = 0; i < n; i++) for (int j = 0; j < nm; j++)   /* mantém o estado de quem já existia */
        if (!strcmp(novo[i].nome, M[j].nome) && !strcmp(novo[i].ip, M[j].ip)) {
            Maq *a = &novo[i], *b = &M[j];
            a->estado = b->estado; a->falhas = b->falhas; a->sucessos = b->sucessos; a->ultima = b->ultima;
            a->tem_pve = b->tem_pve; a->pve_quando = b->pve_quando; memcpy(a->pve_estado, b->pve_estado, sizeof a->pve_estado);
            memcpy(a->pve_no, b->pve_no, sizeof a->pve_no); a->pve_cpu = b->pve_cpu; a->pve_ram = b->pve_ram;
            a->pve_disco = b->pve_disco; a->pve_storage = b->pve_storage; a->pve_dias = b->pve_dias; a->pve_ncpu = b->pve_ncpu;
            memcpy(a->saude, b->saude, sizeof a->saude); memcpy(a->atencao, b->atencao, sizeof a->atencao);
            memcpy(a->ssh_txt, b->ssh_txt, sizeof a->ssh_txt);
            for (int k = 0; k < a->nv && k < b->nv; k++) if (a->v[k].tipo == b->v[k].tipo && a->v[k].porta == b->v[k].porta) {
                a->v[k].ok = b->v[k].ok; a->v[k].ms = b->v[k].ms; memcpy(a->v[k].txt, b->v[k].txt, sizeof a->v[k].txt); }
        }
    memcpy(M, novo, sizeof M); nm = n;
    pthread_mutex_unlock(&mx);
}

/* ---------------- verificações (sem fork, exceto SSH e curl) ---------------- */
static long agora_ms(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec * 1000L + t.tv_usec / 1000; }
static unsigned short soma(void *b, int n) {
    unsigned int s = 0; unsigned short *p = b;
    for (; n > 1; n -= 2) s += *p++;
    if (n == 1) s += *(unsigned char *)p;
    s = (s >> 16) + (s & 0xffff); s += s >> 16; return ~s;
}
static int faz_ping(const char *ip, int prazo_ms) {   /* ms ou -1 */
    struct sockaddr_in a = {0}; a.sin_family = AF_INET; if (inet_pton(AF_INET, ip, &a.sin_addr) != 1) return -1;
    int s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP); if (s < 0) return -1;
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
            int n = recvfrom(s, rb, sizeof rb, 0, (void *)&de, &dl); if (n < 28) continue;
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
    static Maq c; pthread_mutex_lock(&mx); if (i >= nm) { pthread_mutex_unlock(&mx); return; } c = M[i]; M[i].checando = 1; pthread_mutex_unlock(&mx); avisa_tela();
    int n_ok = 0, n_tot = 0; time_t t = time(NULL);
    for (int k = 0; k < c.nv; k++) {
        Verif *v = &c.v[k]; int ms = 0;
        switch (v->tipo) {
        case V_PING: ms = faz_ping(c.ip, 1500); if (ms < 0) ms = faz_ping(c.ip, 1500);
                     v->ok = ms >= 0; v->ms = ms; if (v->ok) snprintf(v->txt, sizeof v->txt, "ping %d ms", ms); else snprintf(v->txt, sizeof v->txt, "ping sem resposta"); break;
        case V_PORTA: { int s = conecta(c.ip, v->porta, 2000, &ms); v->ok = s >= 0; if (s >= 0) close(s);
                     if (v->ok) snprintf(v->txt, sizeof v->txt, "porta %d aberta (%d ms)", v->porta, ms); else snprintf(v->txt, sizeof v->txt, "porta %d fechada", v->porta); break; }
        case V_HTTP: { int cod = faz_http(c.ip, v->porta, v->txt, sizeof v->txt); v->ok = cod > 0 && cod < 500; break; }
        case V_SSH:
            if (t >= c.prox_ssh || v->ok < 0) { v->ok = faz_ssh(&M[i], v); c.prox_ssh = t + 300;
                snprintf(v->txt, sizeof v->txt, v->ok ? "SSH %s ok" : "SSH %s falhou", v->usuario); }
            continue;   /* SSH não decide se a máquina está de pé (só traz números) */
        }
        n_tot++; if (v->ok) n_ok++;
    }
    pthread_mutex_lock(&mx);
    if (i < nm && !strcmp(M[i].nome, c.nome)) {
        Maq *m = &M[i];
        int ok_geral = n_tot ? n_ok > 0 : (c.nv && c.v[0].ok == 1);   /* só SSH: vale o SSH */
        int parada_pve = m->tem_pve && t - m->pve_quando < 300 && !strcmp(m->pve_estado, "stopped");
        m->parcial = n_ok > 0 && n_ok < n_tot; memcpy(m->v, c.v, sizeof m->v); m->prox_ssh = c.prox_ssh; m->ultima = t; m->checando = 0;
        if (ok_geral) { m->falhas = 0; if (++m->sucessos >= 2 || m->estado != E_FORA) { m->estado = E_OK; m->acordando_ate = 0; } }
        else if (parada_pve || m->desligada_ok) {
            /* parada de propósito: o Proxmox diz "stopped" (ou o NetBox marca como offline). Cinza, sem alarme de queda. */
            if (m->estado == E_OK) { char a[160]; snprintf(a, sizeof a, "%s foi desligada%s", m->nome, parada_pve ? " (Proxmox)" : ""); poe_aviso(a, 0, 120); }
            m->estado = E_DESLIGADA; m->sucessos = 0; m->falhas = 0;
        } else {
            m->sucessos = 0;
            if (++m->falhas >= 3 && m->estado != E_FORA) {
                int era_ok = m->estado == E_OK; m->estado = E_FORA;
                if (era_ok) { char a[160]; snprintf(a, sizeof a, "%s fora do ar", m->nome); poe_aviso(a, 1, 600); acende_tela(); toca_som(); }
            } else if ((m->estado == E_NOVO || m->estado == E_SEMREDE) && m->falhas >= 1) m->estado = E_FORA;
        }
    }
    pthread_mutex_unlock(&mx);
    avisa_tela();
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
    fprintf(f, "# Gerado pelo Brisa Monitor a partir do NetBox em %s. Não editar: para mudar uma máquina, copie a linha\n"
               "# para o monitor.conf (a lista manual vence); para tirar, crie lá \"nome | - | | | ignorar=1\".\n", h);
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
    snprintf(import_txt, sizeof import_txt, "NetBox: %d máquinas (%d físicos, %d rede, %d Linux, %d Windows)",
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
                Maq *m = &M[i]; if (strcasecmp(m->nome, nome)) continue;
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
    for (;;) {
        if (conf_mudou) { conf_mudou = 0; le_conf(); memset(prox, 0, sizeof prox); pve_prox = 0; }
        if (pedir_importa) {
            pedir_importa = 0; snprintf(import_txt, sizeof import_txt, "Importando do NetBox…"); avisa_tela();
            int n = importa_netbox(); poe_aviso(import_txt, n < 0, n < 0 ? 20 : 10);
            if (n >= 0) { le_conf(); memset(prox, 0, sizeof prox); pve_prox = 0; }
            avisa_tela();
        }
        if (pedir_agora) { pedir_agora = 0; memset(prox, 0, sizeof prox); pve_prox = 0; }
        if (!wifi_ok()) {
            pthread_mutex_lock(&mx); for (int i = 0; i < nm; i++) { M[i].estado = E_SEMREDE; M[i].falhas = M[i].sucessos = 0; } pthread_mutex_unlock(&mx);
            avisa_tela(); sleep(5); continue;
        }
        time_t t = time(NULL); int fez = 0;
        if (t >= pve_prox) { proxmox_le(); pve_prox = time(NULL) + 60; fez = 1; avisa_tela(); }
        for (int i = 0; i < nm && !pedir_agora && !pedir_importa && !conf_mudou; i++) if (t >= prox[i]) {
            verifica(i); fez = 1;
            pthread_mutex_lock(&mx); int fora = i < nm && M[i].estado == E_FORA; pthread_mutex_unlock(&mx);
            prox[i] = time(NULL) + (fora ? 20 : 30);
        }
        if (!fez) sleep(1);
    }
    return NULL;
}

/* ---------------- Wake-on-LAN ---------------- */
static int le_mac(const char *s, unsigned char *m) {
    unsigned int v[6]; if (sscanf(s, "%x%*[:-]%x%*[:-]%x%*[:-]%x%*[:-]%x%*[:-]%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return 0;
    for (int i = 0; i < 6; i++) m[i] = (unsigned char)v[i];
    return 1;
}
static int acorda(int i) {
    Maq c; pthread_mutex_lock(&mx); c = M[i]; pthread_mutex_unlock(&mx);
    unsigned char mac[6], pk[102]; char a[160];
    if (!le_mac(c.mac, mac)) { snprintf(a, sizeof a, "%s: sem MAC válido (NetBox ou monitor.conf)", c.nome); poe_aviso(a, 1, 8); return 0; }
    const char *rep = c.wol_ssh[0] ? c.wol_ssh : op_wol_ssh;
    if (rep[0]) {   /* repetidor: uma máquina da mesma rede manda o pacote */
        char cmd[400], out[256];
        snprintf(cmd, sizeof cmd, "ssh -i %s/id_ed25519 -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=%s/known_hosts %s "
                 "'wakeonlan %s || etherwake %s || ether-wake %s' 2>&1", dir_chave(), dir_chave(), rep, c.mac, c.mac, c.mac);
        est_le_cmd(cmd, out, sizeof out, 15);
    }
    /* e sempre direto também: broadcast dirigido, unicast e broadcast local */
    memset(pk, 0xff, 6); for (int k = 0; k < 16; k++) memcpy(pk + 6 + k * 6, mac, 6);
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
    int um = 1; setsockopt(s, SOL_SOCKET, SO_BROADCAST, &um, sizeof um);
    struct sockaddr_in sa = {0}; sa.sin_family = AF_INET; sa.sin_port = htons(op_wol_porta);
    const char *dest[3] = {c.wol_destino[0] ? c.wol_destino : NULL, c.ip, "255.255.255.255"};
    for (int k = 0; k < 3; k++) if (dest[k] && inet_pton(AF_INET, dest[k], &sa.sin_addr) == 1)
        for (int r = 0; r < 3; r++) sendto(s, pk, sizeof pk, 0, (void *)&sa, sizeof sa);
    close(s);
    pthread_mutex_lock(&mx); M[i].acordando_ate = time(NULL) + 180; pthread_mutex_unlock(&mx);
    snprintf(a, sizeof a, "Pacote de acordar enviado para %s", c.nome); poe_aviso(a, 0, 8); pedir_agora = 1;
    return 1;
}
static void chave_ssh(void) {
    char pub[300], cmd[400], out[600];
    snprintf(pub, sizeof pub, "%s/id_ed25519.pub", dir_chave());
    if (access(pub, F_OK)) {
        snprintf(cmd, sizeof cmd, "mkdir -p %s && chmod 700 %s && ssh-keygen -q -t ed25519 -N '' -C brisa-monitor -f %s/id_ed25519 </dev/null", dir_chave(), dir_chave(), dir_chave());
        est_le_cmd(cmd, out, sizeof out, 20);
    }
    FILE *f = fopen(pub, "r"); if (!f) { poe_aviso("Não consegui criar a chave SSH", 1, 8); return; }
    char l[400] = ""; if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); l[strcspn(l, "\n")] = 0;
    char linha[700];
    snprintf(linha, sizeof linha, "command=\"cat /proc/loadavg /proc/uptime; grep -E '^(MemTotal|MemAvailable):' /proc/meminfo; df -P / | tail -1\",no-pty,no-port-forwarding,no-agent-forwarding,no-X11-forwarding %s", l);
    est_copia(linha);
    poe_aviso("Linha do authorized_keys copiada (cole no servidor Linux)", 0, 10);
}

/* ---------------- desenho ---------------- */
static const char *AMARELO = "#e8a317", *CINZA = "#8a9bb0";
static int gravidade(const Maq *m) {   /* ordem na tela: fora, atenção, acordando, resto */
    if (m->estado == E_FORA && !m->acordando_ate) return 0;
    if (m->estado == E_OK && m->atencao[0]) return 1;
    if (m->acordando_ate && m->estado != E_OK) return 2;
    if (m->estado == E_OK && m->parcial) return 3;
    return 4;
}
static const char *cor_estado(const Maq *m) {
    if (m->acordando_ate && m->estado != E_OK) return AMARELO;
    if (m->estado == E_OK && (m->parcial || m->atencao[0])) return AMARELO;
    return m->estado == E_OK ? T.ok : m->estado == E_FORA ? T.perigo : CINZA;
}
static const char *txt_estado(const Maq *m) {
    static char b[96];
    if (m->acordando_ate && m->estado != E_OK) return "acordando…";
    if (m->estado == E_OK && m->atencao[0]) { snprintf(b, sizeof b, "atenção: %s", m->atencao); return b; }
    if (m->estado == E_OK && m->parcial) return "no ar, com falhas";
    return m->estado == E_OK ? "no ar" : m->estado == E_FORA ? "FORA DO AR" : m->estado == E_SEMREDE ? "sem rede no tablet"
         : m->estado == E_DESLIGADA ? "desligada" : "verificando…";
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
/* índices visíveis na aba atual, já em ordem de gravidade (estável) */
static int visiveis(int g, int *idx) {
    int n = 0;
    for (int grav = 0; grav <= 4; grav++)
        for (int i = 0; i < nm; i++) if ((g == G_TODOS || M[i].grupo == g) && gravidade(&M[i]) == grav) idx[n++] = i;
    return n;
}
static void conta_grupo(int g, int *tot, int *fora) {
    *tot = *fora = 0;
    for (int i = 0; i < nm; i++) if (g == G_TODOS || M[i].grupo == g) { (*tot)++; if (M[i].estado == E_FORA) (*fora)++; }
}
static void cartao_maq(Maq *m, int i, double x, double y, double cw, double ch, int compacto) {
    est_cartao(cr, x, y, cw, ch, 0);
    est_cor(cr, cor_estado(m), 1); est_ret(cr, x, y, 10, ch, 5); cairo_fill(cr);
    est_cor(cr, cor_estado(m), 1); cairo_arc(cr, x + cw - 18, y + 20, 7, 0, 2 * M_PI); cairo_fill(cr);
    if (m->checando) { est_cor(cr, T.texto2, 0.6); cairo_set_line_width(cr, 2); cairo_arc(cr, x + cw - 18, y + 20, 11, 0, 2 * M_PI); cairo_stroke(cr); }
    est_cor(cr, T.texto, 1); est_texto(cr, m->nome, x + 20, y + 25, compacto ? 14 : 16, 1, 0, cw - 52);
    char l2[96]; snprintf(l2, sizeof l2, "%s · %s", m->ip, G_NOME[m->grupo]);
    est_cor(cr, T.texto2, 1); est_texto(cr, l2, x + 20, y + (compacto ? 42 : 45), compacto ? 11 : 12, 0, 0, cw - 30);
    est_cor(cr, cor_estado(m), 1); est_texto(cr, txt_estado(m), x + 20, y + (compacto ? 60 : 65), compacto ? 12 : 13, 1, 0, cw - 30);
    char r[160]; resumo(m, r, sizeof r);
    double yl = y + (compacto ? 78 : 85);
    if (yl < y + ch - 6) { est_cor(cr, T.texto2, 1); est_texto(cr, m->saude[0] ? m->saude : r, x + 20, yl, 11.5, 0, 0, cw - 30); yl += 18; }
    if (yl < y + ch - 6 && m->saude[0] && r[0]) { est_cor(cr, T.texto2, 1); est_texto(cr, r, x + 20, yl, 11.5, 0, 0, cw - 30); }
    zona(x, y, cw, ch, i);
}
static void desenha_aviso(double *y0) {
    if (aviso[0] && time(NULL) < aviso_ate) {
        est_cor(cr, aviso_ruim ? T.perigo : T.destaque, 1); est_ret(cr, 8, *y0, W - 16, 40, 10); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_texto(cr, aviso, 22, *y0 + 26, 14, 1, 0, W - 120);
        est_texto(cr, "OK", W - 40, *y0 + 26, 14, 1, 1, 40); zona(W - 80, *y0, 72, 40, 910);
        *y0 += 48;
    }
}
static void desenha_detalhe(void) {
    Maq *m = &M[detalhe]; zonas_limpa();
    est_cor(cr, "#000000", 0.45); cairo_paint(cr);
    double pw = W - 80 < 660 ? W - 80 : 660, ph = H - 30, px = (W - pw) / 2, py = 15;
    est_cartao(cr, px, py, pw, ph, 0);
    est_cor(cr, cor_estado(m), 1); est_ret(cr, px, py, pw, 8, 4); cairo_fill(cr);
    est_cor(cr, T.texto, 1); est_texto(cr, m->nome, px + 20, py + 38, 19, 1, 0, pw - 40);
    char l[200]; snprintf(l, sizeof l, "%s · %s · %s%s%s%s", m->ip, G_NOME[m->grupo], txt_estado(m), m->mac[0] ? " · MAC " : "", m->mac, m->netbox ? " · NetBox" : "");
    est_cor(cr, T.texto2, 1); est_texto(cr, l, px + 20, py + 61, 12.5, 0, 0, pw - 40);
    double ly = py + 92;
    for (int k = 0; k < m->nv; k++) {
        Verif *v = &m->v[k];
        est_cor(cr, v->ok < 0 ? CINZA : v->ok ? T.ok : T.perigo, 1); cairo_arc(cr, px + 28, ly - 5, 6, 0, 2 * M_PI); cairo_fill(cr);
        est_cor(cr, T.texto, 1); est_texto(cr, v->ok < 0 ? "ainda não verificado" : v->txt, px + 44, ly, 14, 0, 0, pw - 70); ly += 26;
    }
    if (m->tem_pve) {
        snprintf(l, sizeof l, "Proxmox (%s): %s%s%s", m->pve_no, !strcmp(m->pve_estado, "running") ? "ligada" : "parada",
                 m->saude[0] && !strcmp(m->pve_estado, "running") ? " · " : "", !strcmp(m->pve_estado, "running") ? m->saude : "");
        est_cor(cr, T.texto, 1); est_texto(cr, l, px + 20, ly + 2, 13.5, 1, 0, pw - 40); ly += 26;
    }
    if (m->ssh_txt[0]) { est_cor(cr, T.texto, 1); est_texto(cr, m->ssh_txt, px + 20, ly + 2, 13.5, 1, 0, pw - 40); ly += 26; }
    if (m->atencao[0]) { snprintf(l, sizeof l, "Atenção: %s", m->atencao); est_cor(cr, AMARELO, 1); est_texto(cr, l, px + 20, ly + 2, 13.5, 1, 0, pw - 40); ly += 26; }
    if (m->ultima) { struct tm tm; localtime_r(&m->ultima, &tm); char h[64]; strftime(h, sizeof h, "última verificação às %H:%M:%S", &tm);
                     est_cor(cr, T.texto2, 1); est_texto(cr, h, px + 20, ly + 2, 12, 0, 0, pw - 40); }
    double by = py + ph - 60, bw = (pw - 60) / 3;
    est_pilula(cr, px + 20, by, bw, 46, "Fechar", CINZA, 1, 14); zona(px + 20, by, bw, 46, 950);
    est_pilula(cr, px + 30 + bw, by, bw, 46, "Verificar", T.destaque, 1, 14); zona(px + 30 + bw, by, bw, 46, 951);
    if (m->mac[0]) { est_pilula(cr, px + 40 + 2 * bw, by, bw, 46, "Acordar (WOL)", T.ok, 0, 14); zona(px + 40 + 2 * bw, by, bw, 46, 952); }
}
static void desenha_mais(void) {
    zonas_limpa(); est_cor(cr, "#000000", 0.45); cairo_paint(cr);
    zona(0, 0, W, H, 939);   /* tocar fora fecha: registrada antes, os botões (por cima) vencem */
    double pw = 420, ph = 4 * 56 + 90, px = W - pw - 10, py = 10;
    if (ph > H - 20) ph = H - 20;
    est_cartao(cr, px, py, pw, ph, 0);
    const char *rot[4] = {"Importar do NetBox", "Editar lista manual", "Chave SSH (Linux)", "Verificar todas agora"};
    for (int b = 0; b < 4; b++) { est_pilula(cr, px + 16, py + 16 + b * 56, pw - 32, 46, rot[b], T.destaque, b != 0, 14.5); zona(px + 16, py + 16 + b * 56, pw - 32, 46, 930 + b); }
    est_cor(cr, T.texto2, 1);
    est_texto(cr, import_txt[0] ? import_txt : "NetBox: ainda não importado", px + 18, py + 16 + 4 * 56 + 12, 12, 0, 0, pw - 36);
    if (pve_txt[0]) est_texto(cr, pve_txt, px + 18, py + 16 + 4 * 56 + 32, 12, 0, 0, pw - 36);
}
static void desenha_normal(void) {
    int fora = 0; for (int i = 0; i < nm; i++) if (M[i].estado == E_FORA) fora++;
    double fh = 54; est_faixa(cr, W, NULL, fh);
    char t[96]; snprintf(t, sizeof t, nm ? (fora ? "%d máquinas · %d fora do ar" : "%d máquinas · todas no ar") : "Nenhuma máquina", nm, fora);
    est_cor(cr, fora ? T.perigo : T.barra_txt, 1); est_texto(cr, t, 14, fh / 2 + 6, 15, 1, 0, W - 400);
    const char *rot[3] = {"Verificar", "Painel", "Mais…"}; double bx = W - 3 * 124 - 8;
    for (int b = 0; b < 3; b++) { est_pilula(cr, bx + b * 124, 7, 116, 40, rot[b], T.destaque, b != 1, 13.5); zona(bx + b * 124, 7, 116, 40, 900 + b); }
    /* abas */
    double y0 = fh + 6, aw = (W - 16 - 4 * 6) / 5.0;
    for (int g = G_TODOS; g <= G_WINDOWS; g++) {
        int tot, fr; conta_grupo(g, &tot, &fr); char r[48]; snprintf(r, sizeof r, "%s %d", G_NOME[g], tot);
        double x = 8 + g * (aw + 6);
        est_pilula(cr, x, y0, aw, 44, r, g == aba ? T.destaque : T.texto2, g != aba, 13.5);
        if (fr) { est_cor(cr, T.perigo, 1); cairo_arc(cr, x + aw - 12, y0 + 10, 9, 0, 2 * M_PI); cairo_fill(cr);
                  char n[8]; snprintf(n, sizeof n, "%d", fr); est_cor(cr, "#ffffff", 1); est_texto(cr, n, x + aw - 12, y0 + 14.5, 11, 1, 1, 16); }
        zona(x, y0, aw, 44, 940 + g);
    }
    y0 += 52;
    desenha_aviso(&y0);
    static int idx[MAXM]; int nv = visiveis(aba, idx);
    const int por_pag = 6;
    int pags = (nv + por_pag - 1) / por_pag; if (pagina >= pags) pagina = pags ? pags - 1 : 0;
    double rod = pags > 1 ? 50 : 0, m8 = 8, cw = (W - 4 * m8) / 3, ch = (H - y0 - rod - 2 * m8) / 2; if (ch > 130) ch = 130;
    for (int s = 0; s < por_pag; s++) {
        int k = pagina * por_pag + s; if (k >= nv) break;
        cartao_maq(&M[idx[k]], idx[k], m8 + (s % 3) * (cw + m8), y0 + (s / 3) * (ch + m8), cw, ch, 0);
    }
    if (!nv) { est_cor(cr, T.texto2, 1); est_texto(cr, nm ? "Nenhuma máquina neste grupo." : "Toque em \"Mais…\" para importar do NetBox ou editar a lista.", W / 2, y0 + 80, 15, 0, 1, W - 40); }
    if (pags > 1) {
        double py = H - rod + 4; char pg[32]; snprintf(pg, sizeof pg, "%d / %d", pagina + 1, pags);
        est_pilula(cr, W / 2 - 170, py, 110, 42, "◀", T.destaque, 1, 15); zona(W / 2 - 170, py, 110, 42, 920);
        est_cor(cr, T.texto, 1); est_texto(cr, pg, W / 2, py + 27, 14, 1, 1, 100);
        est_pilula(cr, W / 2 + 60, py, 110, 42, "▶", T.destaque, 1, 15); zona(W / 2 + 60, py, 110, 42, 921);
    }
}
/* modo painel: tela cheia, tema escuro, mais máquinas por página, páginas giram sozinhas, problemas sempre primeiro */
static int carregador(void) {
    glob_t g; int on = 0;
    if (glob("/sys/class/power_supply/*/online", 0, NULL, &g)) return 0;
    for (size_t i = 0; i < g.gl_pathc; i++) { FILE *f = fopen(g.gl_pathv[i], "r"); if (f) { int v = 0; if (fscanf(f, "%d", &v) == 1 && v) on = 1; fclose(f); } }
    globfree(&g); return on;
}
static void desenha_painel(void) {
    double fh = 64; est_cor(cr, "#0b1219", 1); cairo_rectangle(cr, 0, 0, W, fh); cairo_fill(cr);
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); char h[16]; strftime(h, sizeof h, "%H:%M", &tm);
    est_cor(cr, "#e6eef6", 1); est_texto(cr, h, 16, 44, 30, 1, 0, 110);
    int tot, fora; conta_grupo(G_TODOS, &tot, &fora);
    char r[80]; snprintf(r, sizeof r, fora ? "%d fora do ar" : "Tudo no ar", fora);
    est_cor(cr, fora ? T.perigo : T.ok, 1); est_texto(cr, r, 130, 30, 17, 1, 0, 220);
    /* resumo por grupo */
    char gr[160]; size_t k = 0;
    for (int g = G_FISICO; g <= G_WINDOWS; g++) { int a, b; conta_grupo(g, &a, &b); if (a) k += snprintf(gr + k, sizeof gr - k, "%s%s %d/%d", k ? " · " : "", G_NOME[g], a - b, a); }
    if (!k) snprintf(gr, sizeof gr, "%d máquinas", tot);
    est_cor(cr, "#9fb3c8", 1); est_texto(cr, gr, 130, 52, 12, 0, 0, W - 130 - 130);
    est_pilula(cr, W - 116, 11, 104, 42, "Sair", "#9fb3c8", 1, 14); zona(W - 116, 11, 104, 42, 960);
    if (!carregador()) { est_cor(cr, AMARELO, 1); est_texto(cr, "sem carregador: a tela apaga", W - 128, 36, 11, 0, 2, 200); }
    double y0 = fh + 8; desenha_aviso(&y0);
    static int idx[MAXM]; int nv = visiveis(G_TODOS, idx);
    const int col = 4, lin = 3, por_pag = col * lin;
    int pags = (nv + por_pag - 1) / por_pag; if (pagina >= pags) pagina = 0;
    double m8 = 6, cw = (W - (col + 1) * m8) / col, ch = (H - y0 - (lin) * m8 - (pags > 1 ? 14 : 0)) / lin;
    for (int s = 0; s < por_pag; s++) {
        int kk = pagina * por_pag + s; if (kk >= nv) break;
        cartao_maq(&M[idx[kk]], idx[kk], m8 + (s % col) * (cw + m8), y0 + (s / col) * (ch + m8), cw, ch, 1);
    }
    if (pags > 1) for (int p = 0; p < pags; p++) { est_cor(cr, p == pagina ? "#e6eef6" : "#4a6178", 1); cairo_arc(cr, W / 2 - (pags - 1) * 9 + p * 18, H - 8, 4, 0, 2 * M_PI); cairo_fill(cr); }
    if (!nv) { est_cor(cr, "#9fb3c8", 1); est_texto(cr, "Nenhuma máquina cadastrada.", W / 2, H / 2, 16, 0, 1, W - 40); }
}
static void desenha(void) {
    cairo_push_group(cr); tema_carrega(); if (painel) T = TEMA_ESCURO;
    est_fundo(cr, W, H); zonas_limpa();
    pthread_mutex_lock(&mx);
    if (painel) desenha_painel(); else desenha_normal();
    if (menu_mais) desenha_mais();
    if (detalhe >= 0 && detalhe < nm) desenha_detalhe();
    pthread_mutex_unlock(&mx);
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static void tela_cheia(int sim) {
    if (!d) return;
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = win;
    e.xclient.message_type = XInternAtom(d, "_NET_WM_STATE", False); e.xclient.format = 32;
    e.xclient.data.l[0] = sim ? 1 : 0; e.xclient.data.l[1] = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
    XSendEvent(d, DefaultRootWindow(d), False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(d);
}
static void mantem_tela_acesa(void) {   /* painel no carregador: avisa o standby-tela (SIGUSR1 recomeça a contagem) */
    static time_t ult; time_t t = time(NULL); if (t - ult < 10) return; ult = t;
    if (!painel || !carregador()) return;
    FILE *f = fopen("/tmp/standby-tela.pid", "r"); int pid = 0;
    if (f) { if (fscanf(f, "%d", &pid) != 1) pid = 0; fclose(f); }
    if (pid > 1) kill(pid, SIGUSR1);
}
static void toque(int z) {
    if (z >= 0 && z < MAXM) { detalhe = z; menu_mais = 0; return; }
    switch (z) {
    case 900: pedir_agora = 1; break;
    case 901: painel = 1; pagina = 0; tela_cheia(1); break;
    case 902: menu_mais = 1; break;
    case 910: aviso[0] = 0; break;
    case 920: if (pagina > 0) pagina--; break;
    case 921: pagina++; break;
    case 930: menu_mais = 0; pedir_importa = 1; break;
    case 931: { menu_mais = 0; char c[300]; snprintf(c, sizeof c, "com-teclado leafpad %s", conf_monitor()); est_executa(c); break; }
    case 932: menu_mais = 0; chave_ssh(); break;
    case 933: menu_mais = 0; pedir_agora = 1; break;
    case 939: menu_mais = 0; break;
    case 940: case 941: case 942: case 943: case 944: aba = z - 940; pagina = 0; break;
    case 950: detalhe = -1; break;
    case 951: pedir_agora = 1; break;
    case 952: if (detalhe >= 0) acorda(detalhe); break;
    case 960: painel = 0; pagina = 0; tela_cheia(0); break;
    }
}

/* ---------------- teste automático sem X (monitor-teste) ---------------- */
static int teste_wol(int i) {   /* manda o WOL para 127.0.0.1 e confere o pacote recebido */
    int s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_port = htons(op_wol_porta); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (s < 0 || bind(s, (void *)&a, sizeof a)) { printf("WOL: não consegui escutar na porta %d\n", op_wol_porta); return 0; }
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

int main(int argc, char **argv) {
    signal(SIGPIPE, SIG_IGN);
    if (argc > 1 && !strcmp(argv[1], "--teste")) return modo_teste(argc, argv);
    if (getenv("MONITOR_PNG")) {   /* prévia: estados de exemplo, sem rede */
        tema_carrega(); setenv("HOME", "/tmp/monitor-previa", 1);
        const char *nomes[] = {"pve1", "pve2", "firewall", "switch-core", "srv-linux-01", "srv-linux-02", "srv-win-ad", "srv-win-ts", "nas", "Internet"};
        int grp[] = {G_FISICO, G_FISICO, G_REDE, G_REDE, G_LINUX, G_LINUX, G_WINDOWS, G_WINDOWS, G_FISICO, G_REDE};
        nm = 10; for (int i = 0; i < nm; i++) { Maq *m = &M[i]; memset(m, 0, sizeof *m); snprintf(m->nome, sizeof m->nome, "%s", nomes[i]);
            snprintf(m->ip, sizeof m->ip, "192.168.%d.%d", 1 + i % 2, 10 + i); m->grupo = grp[i]; m->estado = i == 1 ? E_FORA : i == 7 ? E_DESLIGADA : E_OK; m->nv = 2;
            m->v[0] = (Verif){V_PING, 0, "", i != 1, 3 + i, ""}; snprintf(m->v[0].txt, 48, i != 1 ? "ping %d ms" : "ping sem resposta", 3 + i);
            m->v[1] = (Verif){V_PORTA, 22, "", i != 1, 4, ""}; snprintf(m->v[1].txt, 48, i != 1 ? "porta 22 aberta (4 ms)" : "porta 22 fechada"); }
        snprintf(M[4].saude, sizeof M[4].saude, "CPU 12%% · RAM 61%% · ligada 12 d"); M[4].tem_pve = 1; snprintf(M[4].pve_estado, 16, "running"); snprintf(M[4].pve_no, 32, "pve1");
        snprintf(M[5].saude, sizeof M[5].saude, "CPU 95%% · RAM 70%% · ligada 3 d"); snprintf(M[5].atencao, sizeof M[5].atencao, "CPU em 95%%");
        snprintf(M[1].mac, 24, "aa:bb:cc:dd:ee:ff"); snprintf(M[1].wol_destino, 48, "192.168.2.255");
        poe_aviso("pve2 fora do ar", 1, 60);
        if (getenv("MONITOR_ABA")) aba = atoi(getenv("MONITOR_ABA"));
        if (getenv("MONITOR_PAINEL")) painel = 1;
        if (getenv("MONITOR_DETALHE")) detalhe = 1;
        if (getenv("MONITOR_MAIS")) { menu_mais = 1; snprintf(import_txt, sizeof import_txt, "NetBox: 42 máquinas (4 físicos, 3 rede, 29 Linux, 6 Windows)"); }
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        desenha(); cairo_surface_write_to_png(sup, getenv("MONITOR_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    if (est_ja_aberto(d, "monitor")) return 0;
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, "Brisa Monitor", "monitor");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | KeyPressMask);
    le_conf();
    painel = (argc > 1 && !strcmp(argv[1], "--painel")) || op_painel_ao_abrir;
    if (painel) {   /* já nasce em tela cheia */
        Atom st = XInternAtom(d, "_NET_WM_STATE", False), fs = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);
        XChangeProperty(d, win, st, XA_ATOM, 32, PropModeReplace, (unsigned char *)&fs, 1);
    }
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    if (pipe(aviso_pipe) == 0) fcntl(aviso_pipe[0], F_SETFL, O_NONBLOCK);
    pthread_t th; pthread_create(&th, NULL, vigia, NULL);
    struct stat st0; time_t mt0 = stat(conf_monitor(), &st0) == 0 ? st0.st_mtime : 0;
    int xf = ConnectionNumber(d), alvo = -1, giro = 0; XEvent e;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(xf, &fs); FD_SET(aviso_pipe[0], &fs);
            struct timeval tv = {5, 0};
            int r = select((xf > aviso_pipe[0] ? xf : aviso_pipe[0]) + 1, &fs, NULL, NULL, &tv);
            if (r > 0 && FD_ISSET(aviso_pipe[0], &fs)) { char b[64]; while (read(aviso_pipe[0], b, sizeof b) > 0) {} desenha(); }
            if (r == 0) {   /* a cada 5 s: lista editada? painel: gira a página a cada 10 s e segura a tela acesa */
                struct stat st; if (stat(conf_monitor(), &st) == 0 && st.st_mtime != mt0) { mt0 = st.st_mtime; conf_mudou = 1; }
                if (painel && detalhe < 0 && ++giro % 2 == 0) pagina++;
                mantem_tela_acesa();
                desenha();
            }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) {
            if (detalhe >= 0) detalhe = -1; else if (menu_mais) menu_mais = 0; else if (painel) { painel = 0; tela_cheia(0); } else break;
            desenha();
        }
        else if (e.type == ButtonPress && e.xbutton.button == 1) { alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        else if (e.type == ButtonRelease && e.xbutton.button == 1) {   /* vale ao soltar, na mesma zona */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z >= 0 && z == alvo) toque(z);
            else if (detalhe >= 0 && z < 0 && alvo < 0) detalhe = -1;   /* tocar fora fecha os detalhes */
            alvo = -1; giro = 0; desenha();
        }
    }
    return 0;
}
