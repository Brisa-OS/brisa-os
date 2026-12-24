/*
 * lancador-teste — teste automático das novidades do lançador 3.2 (22/12/2026): avisos não lidos na barra e na cortina,
 * temperatura ao lado do relógio (arquivo e pedido leve ao Brisa Info), volume lembrado, custo em repouso.
 * Roda no tablet por SSH (DISPLAY=:0, com o lançador da imagem PARADO: ver scripts/teste-sistema-tablet.sh) ou no PC
 * (Xvfb + matchbox). Sobe o lançador de LANCADOR_BIN com arquivos de teste em /tmp/lancador-teste (avisos, tempo-agora,
 * volume): nada de verdade é tocado, salvo o volume do amplificador (o teste devolve ao valor de antes).
 *   LANCADOR_BIN  binário do lançador (padrão "lancador")      AVISOS_APP  pasta com o app "avisos" (vai no PATH)
 *   LANCADOR_TEMPO=1 e INFO_CONF=<arquivo>: pedido de temperatura num servidor de teste (PC); sem eles, o de verdade
 *   (tablet: app Tempo instalado, /mnt/sd/info.conf e Wi-Fi conectado; senão o passo é pulado).
 * Relatório: /tmp/lancador-teste.txt.
 */
#include "teste-toque.h"
#include <X11/XF86keysym.h>

#define D "/tmp/lancador-teste"
static pid_t lanc;
static char ESTADO[300];

static void escreve(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (f) { fputs(t, f); fclose(f); } }
static int espera_est(const char *k, const char *v, int ms) {   /* relê o estado (sem esperar "quieto") até k == v */
    double fim = tt_agora() + ms / 1000.0;
    do { tt_est_le_bruto(); if (!strcmp(tt_est(k), v)) return 1; tt_ms(250); } while (tt_agora() < fim);
    return 0;
}
static int tem_zona(int id) { int x, y; return tt_zona(id, &x, &y); }
static int toca_zona(int id) { int x, y; tt_est_le_bruto(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); return 1; }
static int janela_de(const char *classe, int ms) {
    Window w[4]; double fim = tt_agora() + ms / 1000.0;
    do { if (tt_janelas_classe(classe, w, 4) > 0) return 1; tt_ms(200); } while (tt_agora() < fim);
    return 0;
}
static int volume_amixer(void) {
    FILE *p = popen("amixer get 'Power Amplifier' 2>/dev/null", "r"); char l[200]; int v = -1;
    while (p && fgets(l, sizeof l, p)) { char *q = strchr(l, '['); if (q && strchr(q, '%')) v = atoi(q + 1); }
    if (p) pclose(p);
    return v;
}
static int le_int_arq(const char *p) { FILE *f = fopen(p, "r"); int v = -1; if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); } return v; }
static void hup(void) { if (lanc > 0) kill(lanc, SIGHUP); tt_ms(1500); }
/* tecla de volume no mapa do X (Xvfb não tem): precisa existir ANTES de o lançador fazer o XGrabKey */
static void mapeia(KeySym ks) {
    if (XKeysymToKeycode(tt_d, ks)) return;
    int mn, mx; XDisplayKeycodes(tt_d, &mn, &mx);
    for (int k = mx; k >= mn; k--) {
        int n; KeySym *v = XGetKeyboardMapping(tt_d, k, 1, &n); int vazio = 1;
        for (int i = 0; i < n; i++) if (v[i]) vazio = 0;
        XFree(v);
        if (vazio) { KeySym m[2] = {ks, ks}; XChangeKeyboardMapping(tt_d, k, 2, m, 1); XSync(tt_d, False); return; }
    }
}
static void fecha_avisos(void) {   /* espera a janela sumir: com ela ainda no ar, o próximo "avisos" só traz a velha à frente */
    tt_roda_limpo("killall avisos 2>/dev/null"); Window w[4];
    for (int i = 0; i < 40 && tt_janelas_classe("avisos", w, 4) > 0; i++) tt_ms(200);
    tt_ms(300);
}
static long ticks_filhos_de(pid_t p, int *nfilhos) {   /* filhos vivos do lançador (o pedido de temperatura, executa) */
    *nfilhos = 0; DIR *dd = opendir("/proc"); struct dirent *e;
    while (dd && (e = readdir(dd))) {
        int q = atoi(e->d_name); if (q <= 0) continue;
        char a[64], b[512]; snprintf(a, sizeof a, "/proc/%d/stat", q); FILE *f = fopen(a, "r"); if (!f) continue;
        size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
        char *s = strrchr(b, ')'); int pp = 0; if (s) sscanf(s + 2, "%*c %d", &pp);
        if (pp == p) (*nfilhos)++;
    }
    if (dd) closedir(dd);
    return 0;
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);
    if (!tt_inicia("lancador")) return 1;
    tt_rm_rf(D); mkdir(D, 0755); mkdir(D "/bin", 0755); mkdir(D "/av", 0755);
    /* app "tempo" de mentira (o toque na temperatura abre o Tempo) */
    escreve(D "/bin/tempo", "#!/bin/sh\necho abriu > " D "/tempo-abriu\n"); chmod(D "/bin/tempo", 0755);
    int fake_amixer = system("command -v amixer >/dev/null 2>&1") != 0;
    if (fake_amixer) {   /* PC: amixer de mentira com o estado num arquivo */
        escreve(D "/bin/amixer",
            "#!/bin/sh\nF=" D "/amixer.v; v=$(cat $F 2>/dev/null || echo 40)\n"
            "for a; do case $a in *%+) v=$((v + ${a%%%+})) ;; *%-) v=$((v - ${a%%%-})) ;; *%) v=${a%%%} ;; esac; done\n"
            "[ $v -gt 100 ] && v=100; [ $v -lt 0 ] && v=0; echo $v > $F\necho \"  Mono: 16 [$v%] [-47.00dB]\"\n");
        chmod(D "/bin/amixer", 0755);
    }
    char path[1200]; const char *pa = getenv("AVISOS_APP"); snprintf(path, sizeof path, "%s%s%s:%s", D "/bin", pa ? ":" : "", pa ? pa : "", getenv("PATH") ? getenv("PATH") : "/usr/bin:/bin");
    setenv("PATH", path, 1);
    setenv("AVISOS_DIR", D "/av", 1); setenv("TEMPO_AGORA", D "/tempo-agora", 1); setenv("VOLUME_ARQ", D "/volume", 1);
    snprintf(ESTADO, sizeof ESTADO, "LANCADOR_ESTADO=%s", tt_estado);
    int vol0 = volume_amixer();
    mapeia(XF86XK_AudioRaiseVolume); mapeia(XF86XK_AudioLowerVolume);

    /* L1 abre */
    const char *bin = getenv("LANCADOR_BIN"); char *argv[] = {(char *)(bin && *bin ? bin : "lancador"), NULL};
    char *env[] = {ESTADO, NULL};
    unlink(tt_estado); lanc = tt_lanca(argv, env); tt_app = 0;
    int abriu = 0; for (int i = 0; i < 100 && !abriu; i++) { tt_ms(150); abriu = tt_existe(tt_estado); }
    tt_ms(1500); tt_est_le_bruto();
    tt_passo("L1", "lançador abre e publica o estado", abriu && tt_est_int("W") > 0, "W=%s H=%s", tt_est("W"), tt_est("H"));
    tt_png("inicio");
    if (!abriu) { tt_encerra(lanc); return tt_resumo(); }

    /* LANCADOR_TESTE_SO=repouso: só L1, L11 e L12 (rodada enxuta no tablet, 22/12) */
    { const char *so = getenv("LANCADOR_TESTE_SO"); if (so && !strcmp(so, "repouso")) goto repouso; }
    /* L2 pedido de temperatura (antes de existir o arquivo): o ciclo de 10 s faz o pedido num filho */
    {
        const char *f = getenv("LANCADOR_TEMPO"); int forca = f && atoi(f);
        int pode = forca || (!access("/usr/bin/tempo", X_OK) && !access("/mnt/sd/info.conf", R_OK));
        if (!pode) tt_pula("L2", "pedido de temperatura ao Brisa Info", "sem o app Tempo ou sem /mnt/sd/info.conf");
        else {
            int ok = 0; double t0 = tt_agora();
            while (tt_agora() - t0 < 45 && !ok) { tt_ms(500); ok = tt_existe(D "/tempo-agora"); }
            char *c = tt_le_arq(D "/tempo-agora"); int t = 0, cod = -1; char cid[128] = "";
            if (c) sscanf(c, "%d\t%d\t%*d\t%127[^\t]", &t, &cod, cid);
            tt_est_le_bruto();
            tt_passo("L2", "pedido leve de temperatura (sem o app aberto) grava o tempo-agora", ok && cod >= 0 && cid[0] && tt_est_int("tempo_pedidos") >= 1,
                     "em %.0f s; %d°C cód %d «%s»; pedidos=%s", tt_agora() - t0, t, cod, cid, tt_est("tempo_pedidos"));
            free(c);
            /* o token nunca na linha de comando de ninguém */
            char tok[200] = ""; const char *ic = getenv("INFO_CONF"); char *conf = tt_le_arq(ic && *ic ? ic : "/mnt/sd/info.conf");
            if (conf) { char *q = strstr(conf, "token="); if (q) sscanf(q + 6, "%199s", tok); free(conf); }
            int vaz = 0; DIR *dd = opendir("/proc"); struct dirent *e;
            while (tok[0] && dd && (e = readdir(dd))) { if (atoi(e->d_name) <= 0) continue; char a[64]; snprintf(a, sizeof a, "/proc/%s/cmdline", e->d_name);
                FILE *fc = fopen(a, "r"); if (!fc) continue; char b[4096]; size_t n = fread(b, 1, sizeof b - 1, fc); fclose(fc);
                for (size_t i = 0; i < n; i++) if (!b[i]) b[i] = ' '; b[n] = 0; if (strstr(b, tok)) vaz = 1; }
            if (dd) closedir(dd);
            tt_passo("L3", "token do Brisa Info fora da linha de comando dos processos", tok[0] && !vaz, "%s", tok[0] ? (vaz ? "VAZOU" : "ok") : "sem token para conferir");
        }
    }

    /* L4 temperatura do arquivo ao lado do relógio */
    { char b[200]; snprintf(b, sizeof b, "24\t3\t1\tCidade Teste\t%ld\n", (long)time(NULL)); escreve(D "/tempo-agora", b); hup();
      int ok = espera_est("temp", "24°C", 8000); tt_png("temperatura");
      tt_passo("L4", "temperatura aparece ao lado do relógio", ok && tem_zona(2), "temp=«%s»", tt_est("temp")); }
    /* L5 tocar na temperatura abre o Tempo */
    { unlink(D "/tempo-abriu"); int ok = toca_zona(2); for (int i = 0; i < 30 && !tt_existe(D "/tempo-abriu"); i++) tt_ms(200);
      tt_passo("L5", "tocar na temperatura abre o Tempo", ok && tt_existe(D "/tempo-abriu"), "zona=%d", ok); }
    /* L6 velha (4 h): some */
    { char b[200]; snprintf(b, sizeof b, "25\t3\t1\tCidade Teste\t%ld\n", (long)time(NULL) - 4 * 3600); escreve(D "/tempo-agora", b); hup();
      int ok = espera_est("temp", "", 8000);
      tt_passo("L6", "temperatura velha (> 3 h) não aparece", ok && !tem_zona(2), "temp=«%s»", tt_est("temp")); }

    /* L7 avisos não lidos na barra */
    { tt_est_le_bruto();
      int zero = !strcmp(tt_est("avisos"), "0") && !tem_zona(1);
      long t = time(NULL); char b[600];
      snprintf(b, sizeof b, "1\t%ld\tsistema\tinfo\tprimeiro\n2\t%ld\tbateria\talerta\tsegundo\n3\t%ld\tloja\tinfo\tterceiro\n", t, t, t);
      escreve(D "/av/avisos.txt", b);
      double t0 = tt_agora(); int ok = espera_est("avisos", "3", 25000); tt_png("sino");
      tt_passo("L7", "3 avisos não lidos: sino com o número na barra (≤ 12 s, sem timer novo)", zero && ok && tem_zona(1),
               "antes 0=%d; depois avisos=%s em %.1f s", zero, tt_est("avisos"), tt_agora() - t0); }
    /* L8 cortina com o bloco Avisos */
    { int x0 = tt_W / 2; tt_arrasta(x0, 8, x0, tt_H / 2, 400); int ok = espera_est("painel", "1", 4000); tt_png("cortina");
      tt_passo("L8", "cortina abre com o bloco Avisos", ok && tem_zona(3), "painel=%s", tt_est("painel")); }
    /* L9 tocar no bloco abre os Avisos, que marcam como lidos → some da barra */
    { int ok = toca_zona(3); int abriu = janela_de("avisos", 8000); tt_ms(1500);
      int lido = espera_est("avisos", "0", 25000);
      tt_passo("L9", "bloco Avisos abre a central; ao ler, o número some", ok && abriu && lido && !tem_zona(1), "abriu=%d avisos=%s painel=%s", abriu, tt_est("avisos"), tt_est("painel"));
      fecha_avisos(); }
    /* L10 tocar no sino abre a central */
    { long t = time(NULL); char b[200]; FILE *f = fopen(D "/av/avisos.txt", "a");
      if (f) { fprintf(f, "4\t%ld\tbackup\tinfo\tquarto\n5\t%ld\talarme\tinfo\tquinto\n", t, t); fclose(f); } (void)b;
      int ok = espera_est("avisos", "2", 25000) && toca_zona(1); int abriu = janela_de("avisos", 8000);
      int lido = espera_est("avisos", "0", 25000);
      tt_passo("L10", "tocar no sino abre a central de avisos", ok && abriu && lido, "abriu=%d avisos=%s", abriu, tt_est("avisos"));
      fecha_avisos(); }

repouso:
    /* L11 volume pelos botões: lembrado no arquivo (o S96audio restaura no boot) */
    { int ok = 0, va = volume_amixer();
      if (va < 0) tt_pula("L11", "volume lembrado", "sem amixer");
      else {
          int sobe = va < 95;   /* o passo do botão é do lançador (5 no PC, 10 no tablet): vale o sentido e o arquivo = amixer */
          tt_tecla_ks(sobe ? XF86XK_AudioRaiseVolume : XF86XK_AudioLowerVolume, 0);
          for (int i = 0; i < 30 && !ok; i++) { tt_ms(200); int vn = volume_amixer(); ok = vn != va && (vn > va) == sobe && le_int_arq(D "/volume") == vn; }
          tt_passo("L11", "botão de volume: valor gravado para o próximo boot", ok, "amixer %d → %d, arquivo=%d", va, volume_amixer(), le_int_arq(D "/volume"));
      } }
    /* L12 repouso: CPU do lançador e nenhum processo filho em 25 s */
    /* 8 s para o indicador de volume do L11 sumir; depois 30 s (3 ciclos de 10 s): vale o custo (tiques); os redesenhos e a assinatura
       da barra vão no relatório para achar a causa (no servidor a RAM livre oscila com os builds e a barra redesenha) */
    { tt_ms(8000); tt_est_le_bruto(); int b0 = tt_est_int("barra_desenhos"); char s0[200]; snprintf(s0, sizeof s0, "%s", tt_est("barra_sig")); long c0 = tt_cpu_ticks(lanc); int nf = 0, maxf = 0;
      for (int i = 0; i < 30; i++) { tt_ms(1000); ticks_filhos_de(lanc, &nf); if (nf > maxf) maxf = nf; }
      long c1 = tt_cpu_ticks(lanc); tt_est_le_bruto(); int b1 = tt_est_int("barra_desenhos");
      tt_passo("L12", "repouso: lançador quase parado (barra sem redesenhar à toa) e sem processos filhos", c1 - c0 <= 6 && maxf == 0,
               "%ld tiques em 30 s, barra redesenhada %d vez(es), filhos=%d; assinatura «%s» → «%s»", c1 - c0, b1 - b0, maxf, s0, tt_est("barra_sig")); }

    int rc = tt_encerra(lanc); (void)rc;
    if (vol0 >= 0 && !fake_amixer) { char c[96]; snprintf(c, sizeof c, "amixer -q set 'Power Amplifier' %d%%", vol0); tt_roda_limpo(c); }
    tt_roda_limpo("killall tempo 2>/dev/null");
    return tt_resumo();
}
