/*
 * monitor.c — Brisa Monitor 0.1 (19/12/2026): o tablet vigia as máquinas do homelab sozinho, sem servidor
 * (decisão do Alan, 19/12; desenho em docs/26-monitor-de-recursos.md).
 *  - lista em ~/.estacao/monitor.conf ("nome | ip | verificações | mac | opções"; exemplo criado no 1º uso);
 *  - verificações numa thread (a tela nunca trava): ping por socket ICMP próprio, porta TCP por connect()
 *    não bloqueante, HTTP (linha de status), SSH para Linux (1 fork a cada 5 min: load, RAM, disco, uptime);
 *  - no ar = pelo menos uma verificação respondeu (alguma falhou = amarelo "com falhas", sem alarme);
 *  - 3 falhas seguidas = vermelho, 2 sucessos = verde (histerese); caiu → faixa de aviso e a tela acende;
 *  - Wi-Fi do tablet fora → cinza ("sem rede"), sem alarme falso;
 *  - tocar num cartão = detalhes, com Acordar (Wake-on-LAN: broadcast dirigido, unicast ou repetidor por SSH).
 * Prévia sem X: MONITOR_PNG=saida.png [MONITOR_DETALHE=1].
 */
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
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

#define VERSAO "0.1"
#define MAXM 24
#define MAXV 6
enum { V_PING, V_PORTA, V_HTTP, V_SSH };
enum { E_NOVO, E_OK, E_FORA, E_SEMREDE };
typedef struct { int tipo, porta; char usuario[40]; int ok; int ms; char txt[48]; } Verif;
typedef struct {
    char nome[40], ip[48], mac[24], wol_destino[48], wol_ssh[64];
    Verif v[MAXV]; int nv;
    int estado, falhas, sucessos, checando, parcial;
    time_t ultima, prox_ssh, acordando_ate;
    char ssh_txt[120]; double carga, ram, disco, dias; int tem_ssh;
} Maq;

static Maq M[MAXM]; static int nm;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static int aviso_pipe[2] = {-1, -1};
static volatile int pedir_agora, conf_mudou;
static char aviso[160]; static time_t aviso_ate;

static Display *d; static Window win; static int W = 800, H = 424, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int detalhe = -1, pagina;

/* ---------------- configuração ---------------- */
static const char *conf_monitor(void) {
    static char p[200]; const char *h = getenv("HOME"); snprintf(p, sizeof p, "%s/.estacao/monitor.conf", h ? h : "/root"); return p;
}
static const char *dir_chave(void) { return access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/monitor" : "/root/.estacao/monitor"; }
static void apara(char *s) {
    char *a = s; while (*a == ' ' || *a == '\t') a++;
    memmove(s, a, strlen(a) + 1);
    size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
}
static void cria_exemplo(void) {
    char dir[200]; snprintf(dir, sizeof dir, "%s", conf_monitor()); char *b = strrchr(dir, '/'); if (b) { *b = 0; mkdir(dir, 0755); }
    FILE *f = fopen(conf_monitor(), "w"); if (!f) return;
    fputs("# Brisa Monitor — uma máquina por linha:\n"
          "#   nome | ip | verificações | mac (WOL, opcional) | opções\n"
          "# verificações: ping, porta:445, http:8088, ssh:usuario (Linux; chave em Detalhes → Chave SSH)\n"
          "# opções: wol_destino=192.168.10.255 (broadcast dirigido ou IP do alvo), wol_ssh=usuario@maquina (repetidor)\n"
          "NAS        | 192.168.10.30 | http:8088      |  |\n"
          "Internet   | 1.1.1.1     | ping           |  |\n", f);
    fclose(f);
}
static void le_conf(void) {
    FILE *f = fopen(conf_monitor(), "r");
    if (!f) { cria_exemplo(); f = fopen(conf_monitor(), "r"); if (!f) return; }
    Maq novo[MAXM]; int n = 0; char l[400];
    memset(novo, 0, sizeof novo);
    while (fgets(l, sizeof l, f) && n < MAXM) {
        char *p = l; apara(p); if (!*p || *p == '#') continue;
        char *campo[5] = {0}; int k = 0; char *s = p;
        while (k < 5) { campo[k++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
        for (int i = 0; i < k; i++) apara(campo[i]);
        if (k < 2 || !*campo[0] || !*campo[1]) continue;
        Maq *m = &novo[n++];
        snprintf(m->nome, sizeof m->nome, "%s", campo[0]); snprintf(m->ip, sizeof m->ip, "%s", campo[1]);
        if (k > 3) snprintf(m->mac, sizeof m->mac, "%s", campo[3]);
        char vs[200]; snprintf(vs, sizeof vs, "%s", k > 2 && *campo[2] ? campo[2] : "ping");
        for (char *t = strtok(vs, ","); t && m->nv < MAXV; t = strtok(NULL, ",")) {
            apara(t); Verif *v = &m->v[m->nv];
            if (!strcasecmp(t, "ping")) v->tipo = V_PING;
            else if (!strncasecmp(t, "porta:", 6)) { v->tipo = V_PORTA; v->porta = atoi(t + 6); }
            else if (!strncasecmp(t, "http:", 5)) { v->tipo = V_HTTP; v->porta = atoi(t + 5); }
            else if (!strcasecmp(t, "http")) { v->tipo = V_HTTP; v->porta = 80; }
            else if (!strncasecmp(t, "ssh:", 4)) { v->tipo = V_SSH; snprintf(v->usuario, sizeof v->usuario, "%s", t + 4); m->tem_ssh = 1; }
            else continue;
            v->ok = -1; m->nv++;
        }
        if (k > 4) for (char *t = strtok(campo[4], " ;"); t; t = strtok(NULL, " ;")) {
            if (!strncmp(t, "wol_destino=", 12)) snprintf(m->wol_destino, sizeof m->wol_destino, "%s", t + 12);
            else if (!strncmp(t, "wol_ssh=", 8)) snprintf(m->wol_ssh, sizeof m->wol_ssh, "%s", t + 8);
        }
    }
    fclose(f);
    pthread_mutex_lock(&mx);
    for (int i = 0; i < n; i++) for (int j = 0; j < nm; j++)   /* mantém o estado de quem já existia */
        if (!strcmp(novo[i].nome, M[j].nome) && !strcmp(novo[i].ip, M[j].ip)) {
            novo[i].estado = M[j].estado; novo[i].falhas = M[j].falhas; novo[i].sucessos = M[j].sucessos; novo[i].ultima = M[j].ultima;
        }
    memcpy(M, novo, sizeof M); nm = n;
    pthread_mutex_unlock(&mx);
}

/* ---------------- verificações (sem fork, exceto o SSH) ---------------- */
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
    static unsigned short seq; unsigned short id = getpid() & 0xffff;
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
static int faz_http(const char *ip, int porta, char *txt, size_t n) {   /* código HTTP ou -1 */
    int ms, s = conecta(ip, porta, 2000, &ms); if (s < 0) return -1;
    struct timeval tv = {3, 0}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    char req[160]; int k = snprintf(req, sizeof req, "HEAD / HTTP/1.0\r\nHost: %s\r\nUser-Agent: brisa-monitor\r\n\r\n", ip);
    int cod = -1; char r[128] = "";
    if (write(s, req, k) == k) { int m = read(s, r, sizeof r - 1); if (m > 12) { r[m] = 0; if (!strncmp(r, "HTTP/", 5)) cod = atoi(strchr(r, ' ') ? strchr(r, ' ') + 1 : r); } }
    close(s); snprintf(txt, n, cod > 0 ? "HTTP %d" : "sem resposta", cod); return cod;
}
static int faz_ssh(Maq *m, Verif *v) {
    char cmd[512], out[2048];
    snprintf(cmd, sizeof cmd, "ssh -i %s/id_ed25519 -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new "
             "-o UserKnownHostsFile=%s/known_hosts %s@%s "
             "'cat /proc/loadavg /proc/uptime; grep -E \"^(MemTotal|MemAvailable):\" /proc/meminfo; df -P / | tail -1' 2>/dev/null",
             dir_chave(), dir_chave(), v->usuario, m->ip);
    if (est_le_cmd(cmd, out, sizeof out, 12) <= 0) return 0;
    double la = -1, up = -1; long mt = 0, ma = 0; int disco = -1;
    char *l = strtok(out, "\n"); int linha = 0;
    for (; l; l = strtok(NULL, "\n"), linha++) {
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
    pthread_mutex_unlock(&mx);
    return 1;
}
static void avisa_tela(void) { if (aviso_pipe[1] >= 0) { char c = 1; if (write(aviso_pipe[1], &c, 1) < 0) {} } }
static void acende_tela(void) {
    FILE *f = fopen("/tmp/standby-tela.pid", "r"); int p = 0;
    if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); }
    if (p > 1 && access("/tmp/standby-tela.acende", F_OK) == 0) kill(p, SIGUSR2);
}
static void verifica(int i) {
    Maq c; pthread_mutex_lock(&mx); if (i >= nm) { pthread_mutex_unlock(&mx); return; } c = M[i]; M[i].checando = 1; pthread_mutex_unlock(&mx); avisa_tela();
    int n_ok = 0, n_tot = 0; time_t t = time(NULL);
    for (int k = 0; k < c.nv; k++) {
        Verif *v = &c.v[k]; int ms = 0;
        switch (v->tipo) {
        case V_PING: ms = faz_ping(c.ip, 1500); if (ms < 0) ms = faz_ping(c.ip, 1500);
                     v->ok = ms >= 0; v->ms = ms; snprintf(v->txt, sizeof v->txt, v->ok ? "ping %d ms" : "ping sem resposta", ms); break;
        case V_PORTA: { int s = conecta(c.ip, v->porta, 2000, &ms); v->ok = s >= 0; if (s >= 0) close(s);
                     snprintf(v->txt, sizeof v->txt, v->ok ? "porta %d aberta (%d ms)" : "porta %d fechada", v->porta, ms); break; }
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
        int ok_geral = n_tot ? n_ok > 0 : (c.nv && c.v[0].ok == 1);   /* só SSH: vale o SSH */
        Maq *m = &M[i]; m->parcial = n_ok > 0 && n_ok < n_tot; memcpy(m->v, c.v, sizeof m->v); m->prox_ssh = c.prox_ssh; m->ultima = t; m->checando = 0;
        if (ok_geral) { m->falhas = 0; if (++m->sucessos >= 2 || m->estado == E_NOVO || m->estado == E_SEMREDE) { m->estado = E_OK; m->acordando_ate = 0; } }
        else {
            m->sucessos = 0;
            if (++m->falhas >= 3 && m->estado != E_FORA) {
                int era_ok = m->estado == E_OK; m->estado = E_FORA;
                if (era_ok) { snprintf(aviso, sizeof aviso, "%s fora do ar", m->nome); aviso_ate = t + 600; acende_tela(); }
            } else if (m->estado == E_NOVO && m->falhas >= 1) m->estado = E_FORA;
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
static void *vigia(void *u) {
    (void)u; time_t prox[MAXM] = {0};
    for (;;) {
        if (conf_mudou) { conf_mudou = 0; le_conf(); memset(prox, 0, sizeof prox); }
        if (pedir_agora) { pedir_agora = 0; memset(prox, 0, sizeof prox); }
        if (!wifi_ok()) {
            pthread_mutex_lock(&mx); for (int i = 0; i < nm; i++) { M[i].estado = E_SEMREDE; M[i].falhas = M[i].sucessos = 0; } pthread_mutex_unlock(&mx);
            avisa_tela(); sleep(5); continue;
        }
        time_t t = time(NULL); int fez = 0;
        for (int i = 0; i < nm && !pedir_agora; i++) if (t >= prox[i]) {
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
    for (int i = 0; i < 6; i++) m[i] = v[i];
    return 1;
}
static int acorda(int i) {
    Maq c; pthread_mutex_lock(&mx); c = M[i]; pthread_mutex_unlock(&mx);
    unsigned char mac[6], pk[102]; if (!le_mac(c.mac, mac)) { snprintf(aviso, sizeof aviso, "%s: MAC inválido no monitor.conf", c.nome); aviso_ate = time(NULL) + 8; return 0; }
    if (c.wol_ssh[0]) {   /* repetidor: uma máquina da mesma rede manda o pacote */
        char cmd[400], out[256];
        snprintf(cmd, sizeof cmd, "ssh -i %s/id_ed25519 -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=%s/known_hosts %s "
                 "'wakeonlan %s || etherwake %s || ether-wake %s' 2>&1", dir_chave(), dir_chave(), c.wol_ssh, c.mac, c.mac, c.mac);
        est_le_cmd(cmd, out, sizeof out, 15);
    } else {
        memset(pk, 0xff, 6); for (int k = 0; k < 16; k++) memcpy(pk + 6 + k * 6, mac, 6);
        int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
        int um = 1; setsockopt(s, SOL_SOCKET, SO_BROADCAST, &um, sizeof um);
        struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(9);
        const char *dest[3] = {c.wol_destino[0] ? c.wol_destino : NULL, c.ip, "255.255.255.255"};
        for (int k = 0; k < 3; k++) if (dest[k] && inet_pton(AF_INET, dest[k], &a.sin_addr) == 1)
            for (int r = 0; r < 3; r++) sendto(s, pk, sizeof pk, 0, (void *)&a, sizeof a);
        close(s);
    }
    pthread_mutex_lock(&mx); M[i].acordando_ate = time(NULL) + 180; pthread_mutex_unlock(&mx);
    snprintf(aviso, sizeof aviso, "Pacote de acordar enviado para %s", c.nome); aviso_ate = time(NULL) + 8; pedir_agora = 1;
    return 1;
}
static void chave_ssh(void) {
    char pub[300], cmd[400], out[600];
    snprintf(pub, sizeof pub, "%s/id_ed25519.pub", dir_chave());
    if (access(pub, F_OK)) {
        snprintf(cmd, sizeof cmd, "mkdir -p %s && ssh-keygen -q -t ed25519 -N '' -C brisa-monitor -f %s/id_ed25519 </dev/null", dir_chave(), dir_chave());
        est_le_cmd(cmd, out, sizeof out, 20);
    }
    FILE *f = fopen(pub, "r"); if (!f) { snprintf(aviso, sizeof aviso, "Não consegui criar a chave SSH"); aviso_ate = time(NULL) + 8; return; }
    char l[400] = ""; if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); l[strcspn(l, "\n")] = 0;
    char linha[700];
    snprintf(linha, sizeof linha, "command=\"cat /proc/loadavg /proc/uptime; grep -E '^(MemTotal|MemAvailable):' /proc/meminfo; df -P / | tail -1\",no-pty,no-port-forwarding,no-agent-forwarding,no-X11-forwarding %s", l);
    est_copia(linha);
    snprintf(aviso, sizeof aviso, "Linha do authorized_keys copiada (cole no servidor Linux)"); aviso_ate = time(NULL) + 10;
}

/* ---------------- desenho ---------------- */
#define POR_PAG 9
static const char *cor_estado(const Maq *m) {
    if (m->acordando_ate && m->estado != E_OK) return "#e8a317";
    if (m->estado == E_OK && m->parcial) return "#e8a317";
    return m->estado == E_OK ? T.ok : m->estado == E_FORA ? T.perigo : "#8a9bb0";
}
static const char *txt_estado(const Maq *m) {
    if (m->acordando_ate && m->estado != E_OK) return "acordando…";
    if (m->estado == E_OK && m->parcial) return "no ar, com falhas";
    return m->estado == E_OK ? "no ar" : m->estado == E_FORA ? "FORA DO AR" : m->estado == E_SEMREDE ? "sem rede no tablet" : "verificando…";
}
static void resumo(const Maq *m, char *o, size_t n) {   /* "ping 4 ms · 445 ✓ · http:8088 ✓" */
    size_t k = 0; o[0] = 0;
    for (int i = 0; i < m->nv && k + 4 < n; i++) {
        const Verif *v = &m->v[i]; if (v->ok < 0 || v->tipo == V_SSH) continue;
        const char *sep = k ? " · " : "";
        if (v->tipo == V_PING) k += v->ok ? snprintf(o + k, n - k, "%sping %d ms", sep, v->ms) : snprintf(o + k, n - k, "%sping ✗", sep);
        else k += snprintf(o + k, n - k, "%s%s%d %s", sep, v->tipo == V_HTTP ? "http:" : "", v->porta, v->ok ? "✓" : "✗");
    }
}
static void desenha(void) {
    cairo_push_group(cr); tema_carrega(); est_fundo(cr, W, H); zonas_limpa();
    pthread_mutex_lock(&mx);
    int fora = 0; for (int i = 0; i < nm; i++) if (M[i].estado == E_FORA) fora++;
    /* faixa de cima */
    double fh = 54; est_faixa(cr, W, NULL, fh);
    char t[96]; snprintf(t, sizeof t, nm ? (fora ? "%d máquinas · %d fora do ar" : "%d máquinas · todas no ar") : "Nenhuma máquina", nm, fora);
    est_cor(cr, fora ? T.perigo : T.barra_txt, 1); est_texto(cr, t, 14, fh / 2 + 6, 15, 1, 0, W - 420);
    const char *rot[3] = {"Verificar", "Editar lista", "Chave SSH"}; double bx = W - 3 * 128 - 8;
    for (int b = 0; b < 3; b++) { est_pilula(cr, bx + b * 128, 8, 120, 38, rot[b], T.destaque, b != 0, 13.5); zona(bx + b * 128, 8, 120, 38, 900 + b); }
    double y0 = fh + 8;
    if (aviso[0] && time(NULL) < aviso_ate) {
        int ruim = strstr(aviso, "fora") != NULL;
        est_cor(cr, ruim ? T.perigo : T.destaque, 1); est_ret(cr, 8, y0, W - 16, 40, 10); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_texto(cr, aviso, 22, y0 + 26, 14, 1, 0, W - 120);
        est_texto(cr, "OK", W - 40, y0 + 26, 14, 1, 1, 40); zona(W - 80, y0, 72, 40, 910);
        y0 += 48;
    }
    /* cartões: 3 colunas; páginas de 9 */
    int pags = (nm + POR_PAG - 1) / POR_PAG; if (pagina >= pags) pagina = pags ? pags - 1 : 0;
    double rod = pags > 1 ? 52 : 0, m8 = 8, cw = (W - 4 * m8) / 3, ch = (H - y0 - rod - 3 * m8) / 3; if (ch > 120) ch = 120;
    for (int s = 0; s < POR_PAG; s++) {
        int i = pagina * POR_PAG + s; if (i >= nm) break;
        Maq *m = &M[i]; double x = m8 + (s % 3) * (cw + m8), y = y0 + (s / 3) * (ch + m8);
        est_cartao(cr, x, y, cw, ch, 0);
        est_cor(cr, cor_estado(m), 1); est_ret(cr, x, y, 10, ch, 5); cairo_fill(cr);
        est_cor(cr, cor_estado(m), 1); cairo_arc(cr, x + cw - 18, y + 20, 7, 0, 2 * M_PI); cairo_fill(cr);
        if (m->checando) { est_cor(cr, T.texto2, 0.6); cairo_set_line_width(cr, 2); cairo_arc(cr, x + cw - 18, y + 20, 11, 0, 2 * M_PI); cairo_stroke(cr); }
        est_cor(cr, T.texto, 1); est_texto(cr, m->nome, x + 22, y + 26, 16, 1, 0, cw - 60);
        est_cor(cr, T.texto2, 1); est_texto(cr, m->ip, x + 22, y + 46, 12, 0, 0, cw - 30);
        est_cor(cr, cor_estado(m), 1); est_texto(cr, txt_estado(m), x + 22, y + 66, 13, 1, 0, cw - 30);
        char r[160]; resumo(m, r, sizeof r);
        if (ch > 84) { est_cor(cr, T.texto2, 1); est_texto(cr, m->ssh_txt[0] ? m->ssh_txt : r, x + 22, y + 86, 11.5, 0, 0, cw - 30); }
        if (ch > 104 && m->ssh_txt[0]) { est_cor(cr, T.texto2, 1); est_texto(cr, r, x + 22, y + 104, 11.5, 0, 0, cw - 30); }
        zona(x, y, cw, ch, i);
    }
    if (!nm) { est_cor(cr, T.texto2, 1); est_texto(cr, "Toque em \"Editar lista\" para cadastrar as máquinas.", W / 2, y0 + 80, 15, 0, 1, W - 40); }
    if (pags > 1) {
        double py = H - rod + 6; char pg[32]; snprintf(pg, sizeof pg, "%d / %d", pagina + 1, pags);
        est_pilula(cr, W / 2 - 170, py, 110, 40, "◀", T.destaque, 1, 15); zona(W / 2 - 170, py, 110, 40, 920);
        est_cor(cr, T.texto, 1); est_texto(cr, pg, W / 2, py + 26, 14, 1, 1, 100);
        est_pilula(cr, W / 2 + 60, py, 110, 40, "▶", T.destaque, 1, 15); zona(W / 2 + 60, py, 110, 40, 921);
    }
    /* detalhes por cima */
    if (detalhe >= 0 && detalhe < nm) {
        Maq *m = &M[detalhe]; zonas_limpa();
        est_cor(cr, "#000000", 0.45); cairo_paint(cr);
        double pw = W - 80 < 640 ? W - 80 : 640, ph = H - 40, px = (W - pw) / 2, py = 20;
        est_cartao(cr, px, py, pw, ph, 0);
        est_cor(cr, cor_estado(m), 1); est_ret(cr, px, py, pw, 8, 4); cairo_fill(cr);
        est_cor(cr, T.texto, 1); est_texto(cr, m->nome, px + 20, py + 40, 19, 1, 0, pw - 40);
        char l[160]; snprintf(l, sizeof l, "%s · %s%s%s", m->ip, txt_estado(m), m->mac[0] ? " · MAC " : "", m->mac);
        est_cor(cr, T.texto2, 1); est_texto(cr, l, px + 20, py + 64, 13, 0, 0, pw - 40);
        double ly = py + 98;
        for (int k = 0; k < m->nv; k++) {
            Verif *v = &m->v[k];
            est_cor(cr, v->ok < 0 ? "#8a9bb0" : v->ok ? T.ok : T.perigo, 1); cairo_arc(cr, px + 28, ly - 5, 6, 0, 2 * M_PI); cairo_fill(cr);
            est_cor(cr, T.texto, 1); est_texto(cr, v->ok < 0 ? "ainda não verificado" : v->txt, px + 44, ly, 14, 0, 0, pw - 70); ly += 28;
        }
        if (m->ssh_txt[0]) { est_cor(cr, T.texto, 1); est_texto(cr, m->ssh_txt, px + 20, ly + 4, 14, 1, 0, pw - 40); ly += 30; }
        if (m->ultima) { struct tm tm; localtime_r(&m->ultima, &tm); char h[64]; strftime(h, sizeof h, "última verificação às %H:%M:%S", &tm);
                         est_cor(cr, T.texto2, 1); est_texto(cr, h, px + 20, ly + 4, 12, 0, 0, pw - 40); }
        double by = py + ph - 62, bw = (pw - 60) / 3;
        est_pilula(cr, px + 20, by, bw, 44, "Fechar", "#8a9bb0", 1, 14); zona(px + 20, by, bw, 44, 950);
        est_pilula(cr, px + 30 + bw, by, bw, 44, "Verificar", T.destaque, 1, 14); zona(px + 30 + bw, by, bw, 44, 951);
        if (m->mac[0]) { est_pilula(cr, px + 40 + 2 * bw, by, bw, 44, "Acordar", T.ok, 0, 14); zona(px + 40 + 2 * bw, by, bw, 44, 952); }
    }
    pthread_mutex_unlock(&mx);
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}

static void toque(int z) {
    if (z >= 0 && z < MAXM) { detalhe = z; return; }
    switch (z) {
    case 900: pedir_agora = 1; break;
    case 901: { char c[300]; snprintf(c, sizeof c, "com-teclado leafpad %s", conf_monitor()); est_executa(c); break; }
    case 902: chave_ssh(); break;
    case 910: aviso[0] = 0; break;
    case 920: if (pagina > 0) pagina--; break;
    case 921: pagina++; break;
    case 950: detalhe = -1; break;
    case 951: pedir_agora = 1; break;
    case 952: if (detalhe >= 0) acorda(detalhe); break;
    }
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);
    if (getenv("MONITOR_PNG")) {   /* prévia: estados de exemplo, sem rede */
        tema_carrega(); setenv("HOME", "/tmp/monitor-previa", 1); le_conf();
        const char *nomes[] = {"NAS", "SERVIDOR-CASA", "Proxmox", "Internet", "Notebook"};
        nm = 5; for (int i = 0; i < nm; i++) { memset(&M[i], 0, sizeof M[i]); snprintf(M[i].nome, sizeof M[i].nome, "%s", nomes[i]);
            snprintf(M[i].ip, sizeof M[i].ip, "10.10.2%d.%d", i, 10 + i); M[i].estado = i == 2 ? E_FORA : E_OK; M[i].nv = 2;
            M[i].v[0] = (Verif){V_PING, 0, "", i != 2, 3 + i, ""}; snprintf(M[i].v[0].txt, 48, i != 2 ? "ping %d ms" : "ping sem resposta", 3 + i);
            M[i].v[1] = (Verif){V_PORTA, 22, "", i != 2, 4, ""}; snprintf(M[i].v[1].txt, 48, i != 2 ? "porta 22 aberta (4 ms)" : "porta 22 fechada"); }
        snprintf(M[1].ssh_txt, sizeof M[1].ssh_txt, "carga 0.42 · RAM 61%% · disco 48%% · ligado 12 d"); snprintf(M[2].mac, 24, "aa:bb:cc:dd:ee:ff");
        snprintf(aviso, sizeof aviso, "Proxmox fora do ar"); aviso_ate = time(NULL) + 60;
        if (getenv("MONITOR_DETALHE")) detalhe = 2;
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
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    le_conf();
    if (pipe(aviso_pipe) == 0) fcntl(aviso_pipe[0], F_SETFL, O_NONBLOCK);
    pthread_t th; pthread_create(&th, NULL, vigia, NULL);
    struct stat st0; time_t mt0 = stat(conf_monitor(), &st0) == 0 ? st0.st_mtime : 0;
    int xf = ConnectionNumber(d), alvo = -1; XEvent e;
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(xf, &fs); FD_SET(aviso_pipe[0], &fs);
            struct timeval tv = {5, 0};
            int r = select((xf > aviso_pipe[0] ? xf : aviso_pipe[0]) + 1, &fs, NULL, NULL, &tv);
            if (r > 0 && FD_ISSET(aviso_pipe[0], &fs)) { char b[64]; while (read(aviso_pipe[0], b, sizeof b) > 0) {} desenha(); }
            if (r == 0) {   /* a cada 5 s: lista editada? */
                struct stat st; if (stat(conf_monitor(), &st) == 0 && st.st_mtime != mt0) { mt0 = st.st_mtime; conf_mudou = 1; }
                desenha();
            }
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) { if (detalhe >= 0) { detalhe = -1; desenha(); } else break; }
        else if (e.type == ButtonPress && e.xbutton.button == 1) { alvo = zona_em(e.xbutton.x, e.xbutton.y); est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        else if (e.type == ButtonRelease && e.xbutton.button == 1) {   /* vale ao soltar, na mesma zona */
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z >= 0 && z == alvo) toque(z);
            else if (detalhe >= 0 && z < 0 && alvo < 0) detalhe = -1;   /* tocar fora fecha os detalhes */
            alvo = -1; desenha();
        }
    }
    return 0;
}
