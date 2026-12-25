/*
 * armazenamento 1.0 (29/11): espaço e saúde de tudo onde o tablet guarda coisas, para toque.
 * Abas: Memória interna (NAND: volumes UBI, blocos ruins, desgaste, ECC), Cartão SD, Pendrives (com
 * Ejetar), NAS (loja e backups), Apps (quanto cada app da loja ocupa) e RAM e swap (RAM, zram, swap).
 * Tudo lido de /proc, /sys e statvfs; o NAS e os apps só quando a aba abre (e no "Atualizar").
 * 1.1 (15/12): textos traduzíveis (idioma.h; docs/19-idiomas.md).
 */
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <dirent.h>
#include <stdarg.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"

#define ESQ 180
#define ABA_H 58
static const char *ABAS[] = {N_("Memória interna"), N_("Cartão SD"), N_("Pendrives"), N_("NAS"), N_("Apps"), N_("RAM e swap")};
#define NABAS 6
static Display *d; static Window win; static int W = 800, H = 414, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static int aba, rolagem, rol_max; static char aviso[200];

static int le(const char *arq, char *o, size_t n) {
    FILE *f = fopen(arq, "r"); if (!f) { o[0] = 0; return 0; }
    size_t r = fread(o, 1, n - 1, f); fclose(f); o[r] = 0;
    while (r && (o[r - 1] == '\n' || o[r - 1] == ' ')) o[--r] = 0;
    return r > 0;
}
static long long le_num(const char *arq, long long padrao) { char b[64]; return le(arq, b, sizeof b) ? atoll(b) : padrao; }
static void tam(double b, char *s, size_t n) {   /* bytes → "1,2 GB" */
    if (b >= 1e9) snprintf(s, n, "%.1f GB", b / 1e9); else if (b >= 1e6) snprintf(s, n, "%.0f MB", b / 1e6);
    else if (b >= 1e3) snprintf(s, n, "%.0f KB", b / 1e3); else snprintf(s, n, "%.0f B", b);
    if (strcmp(idioma_atual(), "en")) for (char *p = s; *p; p++) if (*p == '.') *p = ',';   /* D5: vírgula fora do inglês */
}
static int livre(const char *m, double *tot, double *usado) {
    struct statvfs v; if (statvfs(m, &v) || !v.f_blocks) return 0;
    *tot = (double)v.f_blocks * v.f_frsize; *usado = (double)(v.f_blocks - v.f_bfree) * v.f_frsize; return 1;
}
static int montado(const char *m, char *dev, size_t n) {   /* m montado? devolve o dispositivo */
    FILE *f = fopen("/proc/mounts", "r"); char a[256], b[256]; int r = 0; if (!f) return 0;
    while (fscanf(f, "%255s %255s %*[^\n]", a, b) == 2) if (!strcmp(b, m)) { if (dev) snprintf(dev, n, "%s", a); r = 1; }
    fclose(f); return r;
}

/* ---- desenho: linhas de informação e barras ---- */
static double Y;   /* cursor vertical do conteúdo (com rolagem) */
/* F6 (24/12): k = o texto acima de 100% (as linhas crescem; abaixo, ficam); o que não cabe lado a lado empilha e quebra */
#define KF (EST_FONTE > 1 ? EST_FONTE : 1)
/* parágrafo a partir da linha de base y: cabe numa linha → est_texto de sempre; senão quebra; devolve a altura a mais */
static double par(const char *t, double x, double y, double w, double tam, int neg, int maxl) {
    if (est_mede(cr, t, tam, neg) <= w) { est_texto(cr, t, x, y, tam, neg, 0, w); return 0; }
    return est_texto_caixa(cr, t, x, y - tam * EST_FONTE * 0.95, w, tam, neg, maxl, 0) - est_entrelinha(tam);
}
static void titulo(const char *t) { est_cor(cr, T.destaque, 1); est_rotulo(cr, t, ESQ + 18, Y + 18, W - ESQ - 36, 15, 1, 0); Y += 30 * KF; }
static void linha(const char *rot, const char *fmt, ...) {
    char v[200]; va_list a; va_start(a, fmt); vsnprintf(v, sizeof v, fmt, a); va_end(a);
    double rc = 178 * KF, vx = ESQ + 22 + rc, vw = W - vx - 20;
    if (est_mede(cr, rot, 12, 0) <= rc - 8 && est_mede(cr, v, 12.5, 1) <= vw) {   /* lado a lado (como sempre) */
        est_cor(cr, T.texto2, 1); est_texto(cr, rot, ESQ + 22, Y + 15, 12, 0, 0, rc - 8);
        est_cor(cr, T.texto, 1); est_texto(cr, v, vx, Y + 15, 12.5, 1, 0, vw); Y += 24 * KF; return;
    }
    double w = W - ESQ - 40;   /* não cabe: rótulo numa linha, valor embaixo (quebrando) */
    est_cor(cr, T.texto2, 1); est_rotulo(cr, rot, ESQ + 22, Y + 15, w, 12, 0, 0);
    est_cor(cr, T.texto, 1); double e = par(v, ESQ + 22, Y + 15 + 18 * KF, w, 12.5, 1, 3);
    Y += (24 + 18) * KF + e;
}
static void barra(const char *rot, double usado, double tot, const char *extra) {
    char u[32], t[32], s[160]; tam(usado, u, sizeof u); tam(tot, t, sizeof t);
    double fr = tot > 0 ? usado / tot : 0; if (fr > 1) fr = 1;
    char lv[32]; tam(tot - usado, lv, sizeof lv); snprintf(s, sizeof s, _("%s de %s  ·  %s livres"), u, t, lv);
    double bx = ESQ + 28, bw = W - ESQ - 56;
    /* F6: nome e números lado a lado quando cabem (como sempre); senão um embaixo do outro, e o cartão cresce */
    double rw_ = est_mede(cr, rot, 13.5, 1), sw_ = est_mede(cr, s, 12, 0);
    int junto = rw_ <= (W - ESQ) * 0.5 && sw_ <= (W - ESQ) * 0.48 && rw_ + sw_ + 16 <= bw;   /* tablet 24/12: cada um cabia, os dois juntos não */
    double dy = junto ? 0 : 18 * KF, ex = 0;
    if (extra && *extra && est_mede(cr, extra, 11, 0) > bw) ex = est_entrelinha(11);   /* nota em 2 linhas */
    est_cartao(cr, ESQ + 14, Y, W - ESQ - 28, 62 + dy + ex, 0);
    if (junto) {
        est_cor(cr, T.texto, 1); est_texto(cr, rot, ESQ + 28, Y + 22, 13.5, 1, 0, (W - ESQ) * 0.5);
        est_cor(cr, T.texto2, 1); est_texto(cr, s, W - 28, Y + 22, 12, 0, 2, (W - ESQ) * 0.48);
    } else {
        est_cor(cr, T.texto, 1); est_rotulo(cr, rot, bx, Y + 22, bw, 13.5, 1, 0);
        est_cor(cr, T.texto2, 1); est_rotulo(cr, s, bx, Y + 22 + dy, bw, 12, 0, 0);
    }
    est_cor(cr, T.texto2, 0.2); est_ret(cr, bx, Y + 32 + dy, bw, 10, 5); cairo_fill(cr);
    est_cor(cr, fr > 0.9 ? T.perigo : fr > 0.75 ? "#d4a017" : T.destaque, 1); est_ret(cr, bx, Y + 32 + dy, bw * fr < 10 ? 10 : bw * fr, 10, 5); cairo_fill(cr);
    if (extra && *extra) { est_cor(cr, T.texto2, 1); par(extra, bx, Y + 56 + dy, bw, 11, 0, 2); }
    Y += 70 + dy + ex;
}
static void nota(const char *t) { est_cor(cr, T.texto2, 1); double e = par(t, ESQ + 22, Y + 14, W - ESQ - 40, 11.5, 0, 5); Y += 22 * KF + e; }

/* ---- abas ---- */
static void aba_nand(void) {
    char dev[128], b[160], s[64];
    titulo(_("Memória interna (NAND)"));
    double t, u;
    if (livre("/mnt/sd", &t, &u)) barra(_("Seus dados"), u, t, _("configurações, arquivos, apps da loja, Wi-Fi salvo"));
    if (montado("/", dev, sizeof dev) && livre("/", &t, &u)) {
        snprintf(b, sizeof b, _("Sistema em uso (%s)"), strchr(dev, ':') ? strchr(dev, ':') + 1 : dev); barra(b, u, t, _("a versão que está rodando agora"));
    }
    char outro[16] = ""; le("/mnt/seletor/em-uso", s, sizeof s); snprintf(outro, sizeof outro, "sistema-%s", !strcmp(s, "a") ? "b" : "a");
    for (int i = 0; i < 8; i++) {   /* a versão guardada não está montada: só o tamanho do volume */
        char p[96]; snprintf(p, sizeof p, "/sys/class/ubi/ubi0_%d/name", i); if (!le(p, b, sizeof b)) continue;
        if (!strcmp(b, outro)) { snprintf(p, sizeof p, "/sys/class/ubi/ubi0_%d/data_bytes", i); tam(le_num(p, 0), s, sizeof s);
            linha(_("Versão guardada"), _("%s, %s (para \"Voltar à anterior\")"), outro, s); }
    }
    if (livre("/mnt/seletor", &t, &u)) { char a[32], c[32]; tam(u, a, sizeof a); tam(t, c, sizeof c); linha(_("Seletor de boot"), _("%s de %s"), a, c); }
    Y += 6; titulo(_("Saúde"));
    long long ruins = le_num("/sys/class/ubi/ubi0/bad_peb_count", 0), res = le_num("/sys/class/ubi/ubi0/reserved_for_bad", 0),
              tot = le_num("/sys/class/ubi/ubi0/total_eraseblocks", 0), ec = le_num("/sys/class/ubi/ubi0/max_ec", 0);
    long long corr = 0, falhas = 0, ruins_boot = 0;
    for (int i = 0; i < 8; i++) {
        char p[96]; snprintf(p, sizeof p, "/sys/class/mtd/mtd%d/name", i); if (!le(p, b, sizeof b)) continue;
        snprintf(p, sizeof p, "/sys/class/mtd/mtd%d/corrected_bits", i); corr += le_num(p, 0);
        snprintf(p, sizeof p, "/sys/class/mtd/mtd%d/ecc_failures", i); falhas += le_num(p, 0);
        snprintf(p, sizeof p, "/sys/class/mtd/mtd%d/bad_blocks", i); if (strcmp(b, "ubi")) ruins_boot += le_num(p, 0);
    }
    const char *estado = falhas || ruins > res / 2 ? "atenção" : "boa";
    linha(_("Estado"), "%s", !strcmp(estado, "boa") ? _("boa ✓") : _("atenção: veja abaixo"));
    linha(_("Blocos ruins"), _("%lld de %lld (reserva para trocar: %lld)%s"), ruins, tot, res, ruins_boot ? _(" · há blocos ruins na área de boot") : "");
    linha(_("Desgaste"), _("no máximo %lld apagamentos por bloco"), ec);
    linha(_("Correções de erro"), _("%lld bits corrigidos · %lld falhas"), corr, falhas);
    nota(_("Chip Hynix MLC de 4 GB usado em modo SLC (2 GB, mais durável). Correções de bits são normais; falhas, não."));
}
static void aba_sd(void) {
    char b[128], s[32];
    titulo(_("Cartão microSD"));
    long long setores = le_num("/sys/block/mmcblk0/size", 0);
    if (!setores) { nota(_("Nenhum cartão no slot. O tablet funciona sem ele (tudo fica na memória interna).")); return; }
    le("/sys/block/mmcblk0/device/name", b, sizeof b); tam(setores * 512.0, s, sizeof s);
    linha(_("Cartão"), "%s, %s", b[0] ? b : "microSD", s);
    double t, u;
    if (montado("/mnt/cartao", NULL, 0) && livre("/mnt/cartao", &t, &u)) barra(_("Espaço extra (/mnt/cartao)"), u, t, _("aparece no Arquivos como Cartão"));
    else nota(_("A partição de arquivos do cartão não está montada."));
    FILE *f = fopen("/proc/swaps", "r"); char l[256];
    if (f) { while (fgets(l, sizeof l, f)) { char n[128]; long long sz, us; if (sscanf(l, "%127s %*s %lld %lld", n, &sz, &us) == 3 && strstr(n, "mmcblk")) barra(_("Swap no cartão"), us * 1024.0, sz * 1024.0, _("usado só quando a RAM e o zram enchem")); } fclose(f); }
    nota(_("O slot tem mau contato: se o cartão sumir, encaixe-o de novo com firmeza."));
}
static int npen;
static void aba_pendrive(void) {
    titulo(_("Pendrives e cartões USB"));
    FILE *f = fopen("/proc/mounts", "r"); char a[256], m[256]; npen = 0;
    if (f) { while (fscanf(f, "%255s %255s %*[^\n]", a, m) == 2) if (!strncmp(m, "/mnt/pendrive/", 14)) {
        double t, u; char r[300]; snprintf(r, sizeof r, "%s  (%s)", m + 14, a + 5);
        if (livre(m, &t, &u)) { barra(r, u, t, _("aparece no Arquivos como Pendrive")); npen++; } } fclose(f); }
    if (!npen) { nota(_("Nenhum pendrive conectado. Ligue pelo adaptador OTG (micro-USB): ele aparece aqui e no Arquivos.")); return; }
    Y += 4; double bw = 220;
    if (bw > W - ESQ - 36) bw = W - ESQ - 36;
    est_botao(cr, ESQ + 18, Y, bw, 50, _("Ejetar (pode tirar)"), T.perigo, 14); zona(ESQ + 18, Y, bw, 50, 50); Y += 60;
}
/* NAS: lido por um processo à parte (curl com tempo-limite) que grava /tmp/armazenamento-nas.txt */
static void nas_busca(void) {
    unlink("/tmp/armazenamento-nas.txt");
    est_executa("( E=https://github.com/Brisa-OS/brisa-loja/releases/download/pacotes; [ -f /etc/loja.conf ] && . /etc/loja.conf; [ -f /mnt/sd/loja.conf ] && . /mnt/sd/loja.conf; E=${ESPELHOS%% *};"
                " c=$(curl -s -m 5 -o /dev/null -w '%{http_code}' $E/loja.lista); echo \"loja=$c $E\";"
                /* 15/12: com o Backup 2.0 (destinos Arquivos/SMB/SFTP/WebDAV) quem lista é o motor dele */
                " if command -v backup-nas-motor >/dev/null && [ -f /mnt/sd/backup.conf ]; then"
                "  timeout 20 backup-nas-motor listar 2>/dev/null | sed -n 's/^\\(backup-[0-9-]*\\.tar\\.gz\\) \\([0-9][0-9]*\\)$/backup=\\1 \\2/p';"
                "  T=$(backup-nas-motor campo TIPO); case \"$T\" in webdav) D=$(backup-nas-motor campo URL);;"
                "  *) D=\"$T: $(backup-nas-motor campo SERVIDOR) $(backup-nas-motor campo PASTA)\";; esac; echo \"destino=$D\";"
                " elif [ -f /mnt/sd/backup.conf ]; then . /mnt/sd/backup.conf;"
                "  curl -s -m 8 -u \"$USUARIO:$SENHA\" \"$URL/\" | sed -n 's/.*href=\"\\(backup-[0-9-]*\\.tar\\.gz\\)\".* \\([0-9][0-9]*\\)[[:space:]]*$/\\1 \\2/p' | sed 's/^/backup=/';"
                "  echo \"destino=$URL\"; fi; echo fim=1 ) > /tmp/armazenamento-nas.tmp 2>/dev/null; mv /tmp/armazenamento-nas.tmp /tmp/armazenamento-nas.txt");
}
static void aba_nas(void) {
    titulo(_("Servidor (loja e backup)"));
    FILE *f = fopen("/tmp/armazenamento-nas.txt", "r");
    if (!f) { nota(_("Consultando o NAS...")); return; }
    char l[300], ult[64] = "", dest[200] = ""; int nb = 0, loja = 0; double totb = 0;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\n")] = 0;
        if (!strncmp(l, "loja=", 5)) loja = atoi(l + 5) == 200;
        else if (!strncmp(l, "backup=", 7)) { char n[64]; double s; if (sscanf(l + 7, "%63s %lf", n, &s) == 2) { nb++; totb += s; if (strcmp(n, ult) > 0) snprintf(ult, sizeof ult, "%s", n); } }
        else if (!strncmp(l, "destino=", 8)) snprintf(dest, sizeof dest, "%s", l + 8);
    }
    fclose(f);
    linha(_("Loja e atualizações"), "%s", loja ? _("acessível ✓") : _("sem acesso (fora de casa ou NAS desligado)"));
    if (dest[0]) {
        char t[32]; tam(totb, t, sizeof t);
        linha(_("Backups no NAS"), nb ? _("%d, ocupando %s") : _("nenhum (ou sem acesso)"), nb, t);
        if (ult[0]) { int a, me, di, h, mi; if (sscanf(ult, "backup-%4d%2d%2d-%2d%2d", &a, &me, &di, &h, &mi) == 5) linha(_("Último backup"), "%02d/%02d/%04d %02d:%02d", di, me, a, h, mi); }
    } else linha(_("Backups"), _("não configurado (app Backup)"));
    /* pastas montadas (SMB): o NAS informa o espaço do compartilhamento */
    FILE *m = fopen("/proc/mounts", "r"); char a[256], mp[256], tp[32]; int nm = 0;
    if (m) { while (fscanf(m, "%255s %255s %31s %*[^\n]", a, mp, tp) == 3) if (!strncmp(mp, "/mnt/nas/", 9) && !strcmp(tp, "cifs")) {
        double t, u; char r[300]; snprintf(r, sizeof r, _("Pasta %s  (%s)"), mp + 9, a);
        if (livre(mp, &t, &u)) { barra(r, u, t, _("aparece no Arquivos como NAS")); nm++; } } fclose(m); }
    if (!nm) nota(_("Pastas do NAS: não conectadas (Arquivos → NAS)."));
    Y += 4; est_botao(cr, ESQ + 18, Y, 180, 48, _("Atualizar"), T.destaque, 14); zona(ESQ + 18, Y, 180, 48, 51); Y += 58;
}
/* apps da loja: soma dos arquivos de cada um (a lista do lojactl) */
#define MAXAPP 64
typedef struct { char nome[64]; double bytes; int bib; } App;
static App apps[MAXAPP]; static int napps; static double apps_tot;
static int cmp_app(const void *a, const void *b) { double x = ((App *)a)->bytes, y = ((App *)b)->bytes; return x < y ? 1 : x > y ? -1 : 0; }
static void apps_calcula(void) {
    napps = 0; apps_tot = 0;
    DIR *dd = opendir("/mnt/sd/loja/instalados"); struct dirent *e; if (!dd) return;
    while ((e = readdir(dd)) && napps < MAXAPP) {
        char *pv = strstr(e->d_name, ".versao"); if (!pv || pv[7]) continue;
        App *a = &apps[napps]; char id[64]; snprintf(id, sizeof id, "%.*s", (int)(pv - e->d_name), e->d_name);
        snprintf(a->nome, sizeof a->nome, "%s", id); a->bib = !strncmp(id, "bib-", 4); a->bytes = 0;
        FILE *c = fopen("/mnt/sd/loja/cache/loja.lista", "r"); char l[1024];   /* nome bonito do catálogo (3ª coluna) */
        if (c) { while (fgets(l, sizeof l, c)) { char *t1 = strchr(l, '\t'); if (!t1 || strncmp(l, id, strlen(id)) || l + strlen(id) != t1) continue;
                    char *t2 = strchr(t1 + 1, '\t'); char *t3 = t2 ? strchr(t2 + 1, '\t') : NULL;
                    if (t2 && t3) snprintf(a->nome, sizeof a->nome, "%.*s", (int)(t3 - t2 - 1), t2 + 1); break; } fclose(c); }
        char p[600]; snprintf(p, sizeof p, "/mnt/sd/loja/instalados/%s.lista", id);
        FILE *f = fopen(p, "r");
        if (f) { while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; struct stat st;
                    snprintf(p, sizeof p, "/mnt/sd/loja/raiz/%s", l); if (!lstat(p, &st) && S_ISREG(st.st_mode)) a->bytes += st.st_size; } fclose(f); }
        apps_tot += a->bytes; napps++;
    }
    closedir(dd);
    qsort(apps, napps, sizeof(App), cmp_app);
}
static void aba_apps(void) {
    char t[32]; tam(apps_tot, t, sizeof t);
    titulo(_("Apps da loja"));
    linha(_("Instalados"), _("%d pacotes, %s no total"), napps, t);
    nota(_("Bibliotecas (\"bib-\") são compartilhadas: saem sozinhas quando nenhum app usa mais."));
    double mx = napps ? apps[0].bytes : 1;
    for (int i = 0; i < napps; i++) {
        tam(apps[i].bytes, t, sizeof t);
        /* F6: tela estreita (retrato): sem a barra e o nome até o tamanho */
        double bx = ESQ + 290, bw = W - ESQ - 400, nw = bw >= 40 ? 250 : W - ESQ - 22 - 24 - 90 - 8;
        est_cor(cr, apps[i].bib ? T.texto2 : T.texto, 1); est_rotulo(cr, apps[i].nome, ESQ + 22, Y + 16, nw, 12.5, !apps[i].bib, 0);
        if (bw >= 40) {
            est_cor(cr, T.texto2, 0.2); est_ret(cr, bx, Y + 7, bw, 9, 4.5); cairo_fill(cr);
            est_cor(cr, apps[i].bib ? "#8a9bb0" : T.destaque, 1); est_ret(cr, bx, Y + 7, bw * apps[i].bytes / mx < 9 ? 9 : bw * apps[i].bytes / mx, 9, 4.5); cairo_fill(cr);
        }
        est_cor(cr, T.texto, 1); est_rotulo(cr, t, W - 24, Y + 16, 90, 12, 0, 2); Y += 26 * KF;
    }
    nota(_("Para remover um app: Loja → toque no app → Remover."));
}
static long long meminfo(const char *k) {
    FILE *f = fopen("/proc/meminfo", "r"); char l[128]; long long v = -1; size_t n = strlen(k); if (!f) return -1;
    while (fgets(l, sizeof l, f)) if (!strncmp(l, k, n) && l[n] == ':') { v = atoll(l + n + 1) * 1024; break; }
    fclose(f); return v;
}
static void aba_ram(void) {
    titulo(_("RAM e swap"));
    long long mt = meminfo("MemTotal"), ma = meminfo("MemAvailable"), ca = meminfo("Cached"), ct = meminfo("CmaTotal"), cf = meminfo("CmaFree");
    char c[32]; tam(ca, c, sizeof c); char ex[96]; snprintf(ex, sizeof ex, _("inclui %s de cache de arquivos, liberado quando precisa"), c);
    barra(_("RAM (512 MB, parte reservada ao vídeo)"), mt - ma, mt, ex);
    char zalg[64] = ""; le("/sys/block/zram0/comp_algorithm", zalg, sizeof zalg);
    char *br = strchr(zalg, '['); if (br) { memmove(zalg, br + 1, strlen(br)); zalg[strcspn(zalg, "]")] = 0; }
    unsigned long long orig = 0, comp = 0, usado = 0; char ms[200];
    if (le("/sys/block/zram0/mm_stat", ms, sizeof ms)) sscanf(ms, "%llu %llu %llu", &orig, &comp, &usado);
    FILE *f = fopen("/proc/swaps", "r"); char l[256];
    if (f) { while (fgets(l, sizeof l, f)) { char n[128]; long long sz, us; if (sscanf(l, "%127s %*s %lld %lld", n, &sz, &us) != 3) continue;
        if (strstr(n, "zram")) { char a[32], b2[32], e2[160]; tam(orig, a, sizeof a); tam(usado, b2, sizeof b2);
            snprintf(e2, sizeof e2, orig ? _("%s de dados guardados em %s de RAM (%s, %.1f×)") : _("comprimido na própria RAM (%s), usado primeiro"), orig ? a : zalg, b2, zalg, comp ? (double)orig / comp : 0);
            barra(_("Swap comprimido (zram)"), us * 1024.0, sz * 1024.0, e2); }
        else barra(strstr(n, "mmcblk") ? _("Swap no cartão SD") : n, us * 1024.0, sz * 1024.0, _("usado depois do zram")); }
      fclose(f); }
    if (ct > 0) { char a[32], b2[32]; tam(cf, a, sizeof a); tam(ct, b2, sizeof b2); linha(_("Reserva de vídeo (CMA)"), _("%s livres de %s"), a, b2); }
}

static void desenha(void) {
    if (idioma_confere() && d) est_janela_app(d, win, _("Armazenamento"), "armazenamento");   /* idioma trocado ao vivo */
    cairo_push_group(cr); zonas_limpa(); tema_carrega(); est_fundo(cr, W, H);
    /* conteúdo (rola) */
    cairo_save(cr); cairo_rectangle(cr, ESQ, 0, W - ESQ, H); cairo_clip(cr);
    Y = 10 - rolagem; double y0 = Y;
    switch (aba) { case 0: aba_nand(); break; case 1: aba_sd(); break; case 2: aba_pendrive(); break;
                   case 3: aba_nas(); break; case 4: aba_apps(); break; case 5: aba_ram(); break; }
    if (aviso[0]) { Y += 4; est_cor(cr, T.texto, 1); double e = par(aviso, ESQ + 22, Y + 14, W - ESQ - 40, 13, 1, 3); Y += 24 * KF + e; }
    rol_max = (int)(Y - y0) - H + 20; if (rol_max < 0) rol_max = 0;
    cairo_restore(cr);
    /* abas */
    est_cor(cr, T.lateral, 1); cairo_rectangle(cr, 0, 0, ESQ, H); cairo_fill(cr);
    for (int i = 0; i < NABAS; i++) {
        double y = 8 + i * (ABA_H + 4);
        est_botao(cr, 8, y, ESQ - 16, ABA_H, _(ABAS[i]), i == aba ? T.destaque : "#5b7894", 13.5); zona(8, y, ESQ - 16, ABA_H, 100 + i);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
static void entra_aba(int a) {
    aba = a; rolagem = 0; aviso[0] = 0;
    if (a == 3) nas_busca();
    if (a == 4) apps_calcula();
}
static void toque(int z) {
    if (z >= 100 && z < 100 + NABAS) { entra_aba(z - 100); return; }
    if (z == 50) {   /* ejetar pendrives */
        FILE *p = popen("pendrive ejetar 2>&1 | tail -1", "r"); aviso[0] = 0;
        if (p) { if (fgets(aviso, sizeof aviso, p)) aviso[strcspn(aviso, "\n")] = 0; pclose(p); }
    }
    if (z == 51) nas_busca();
}
int main(void) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite → curta/piso/"…" */
    if (getenv("ARMAZENAMENTO_PNG")) {   /* F6 (24/12): prévia sem X (dados da máquina que roda); _W/_H; _TELA = aba */
        tema_carrega(); idioma_inicia("armazenamento");
        if (getenv("ARMAZENAMENTO_W")) W = atoi(getenv("ARMAZENAMENTO_W"));
        if (getenv("ARMAZENAMENTO_H")) H = atoi(getenv("ARMAZENAMENTO_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        entra_aba(getenv("ARMAZENAMENTO_TELA") ? atoi(getenv("ARMAZENAMENTO_TELA")) : 0);
        desenha(); cairo_surface_write_to_png(sup, getenv("ARMAZENAMENTO_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    if (est_ja_aberto(d, "armazenamento")) return 0;
    tema_carrega(); idioma_inicia("armazenamento");
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, _("Armazenamento"), "armazenamento");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    tema_carrega(); entra_aba(0);
    int px = 0, py = 0, rol0 = 0, arrastou = 0, apertado = 0, alvo = -1, tique = 0; XEvent e;
    for (;;) {
        while (!XPending(d)) {   /* a cada 2 s: NAND/SD/RAM ao vivo; o NAS enquanto a consulta não termina */
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {1, 0};
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0 && !apertado && (++tique % 2 == 0 || aba == 3) && aba != 4) desenha();
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress && XLookupKeysym(&e.xkey, 0) == XK_Escape) break;
        else if (e.type == ButtonPress && (e.xbutton.button == 4 || e.xbutton.button == 5)) {
            rolagem += e.xbutton.button == 4 ? -60 : 60; if (rolagem < 0) rolagem = 0; if (rolagem > rol_max) rolagem = rol_max; desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            px = e.xbutton.x; py = e.xbutton.y; rol0 = rolagem; arrastou = 0; apertado = 1; alvo = zona_em(px, py);
            est_realca(cr, sup, px, py); XFlush(d);
        } else if (e.type == MotionNotify && apertado) {   /* arrastar o conteúdo = rolar */
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) ;
            int dy = e.xmotion.y - py;
            if (abs(dy) > 12 && px > ESQ) arrastou = 1;
            if (arrastou) { rolagem = rol0 - dy; if (rolagem < 0) rolagem = 0; if (rolagem > rol_max) rolagem = rol_max; desenha(); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1 && apertado) {
            apertado = 0;
            if (!arrastou) { int z = zona_em(e.xbutton.x, e.xbutton.y); if (z >= 0 && z == alvo) toque(z); }
            desenha();
        }
    }
    return 0;
}
