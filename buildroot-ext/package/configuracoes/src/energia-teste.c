/*
 * energia-teste — teste automático de Configurações → "Energia e bateria" (2.2, 23/12/2026; DIRETRIZ BÁSICA de 20/12).
 * No tablet, por SSH:  DISPLAY=:0 energia-teste      (no PC: Xvfb + matchbox, TOQUE=xtest, CONF_BIN=..., GB_BIN=...)
 * A bateria é de mentira (CONF_BAT_DIR/CONF_BAT_CSV numa pasta do teste): nada lê nem grava a bateria de verdade.
 * Ajustes tocados (aviso, apagar a tela, modo economia, economia do Wi-Fi, manter acesa) voltam ao valor de antes,
 * e o estacao.conf é conferido no fim. Reiniciar/Desligar NUNCA são tocados (só a presença das zonas).
 * Relatório: /tmp/energia-teste.txt e capturas em /tmp/energia-teste/.
 * 24/12 (Configurações 3.0, docs/36 §6.3): as seções são achadas pelo NOME (secz_<id> no estado), não pela zona 1000+índice,
 * e os atalhos para cá pelos links publicados (link_<zona>=energia#<âncora>).
 */
#pragma GCC diagnostic ignored "-Wunused-function"
#include "teste-toque.h"
#include "estacao.h"

static char BIN[300], PS[300], CSV[300];
static pid_t app;
static const char *SECS[] = {"wifi", "energia", "tela", "aparencia", "inicio", "som", "toque", "seguranca", "apps", "sistema"};
#define NSECS 10

static void escreve(const char *dev, const char *arq, const char *v) {
    char p[400]; snprintf(p, sizeof p, "%s/%s", PS, dev); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/%s/%s", PS, dev, arq); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%s\n", v); fclose(f); }
}
static void bateria(int axp, const char *status, int tomada, long ua) {
    char b[32]; snprintf(b, sizeof b, "%d", axp); escreve("axp20x-battery", "capacity", b);
    escreve("axp20x-battery", "status", status); escreve("axp20x-battery", "voltage_now", "3800000");
    snprintf(b, sizeof b, "%ld", ua); escreve("axp20x-battery", "current_now", b);
    escreve("axp20x-usb", "online", tomada ? "1" : "0"); escreve("axp20x-ac", "online", "0");
}
/* curva de 2 h (uma linha a cada 5 min) indo de axp0 a axp1 */
static void curva(int axp0, int axp1, const char *status, int tomada) {
    FILE *f = fopen(CSV, "w"); if (!f) return;
    fprintf(f, "data;status;axp_pct;uV;uA;tomada\n");
    time_t ag = time(NULL);
    for (int i = 0; i <= 24 && axp0 >= 0; i++) {
        time_t t = ag - (24 - i) * 300; char h[32]; strftime(h, sizeof h, "%F %T", localtime(&t));
        fprintf(f, "%s;%s;%d;3800000;-300000;%d\n", h, status, axp0 + (axp1 - axp0) * i / 24, tomada);
    }
    fclose(f);
}
static int toca(int id) { int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0; tt_toque(x, y); tt_quieto(1500); return 1; }
static int tem_zona(int id) { int x, y; tt_est_le(); return tt_zona(id, &x, &y); }
/* rola o conteúdo até a zona ficar na tela (arrasto na área do conteúdo); 1 se ficou visível */
static int ve(int id) {
    for (int k = 0; k < 6; k++) {
        int x, y; tt_est_le(); if (!tt_zona(id, &x, &y)) return 0;
        int oy = 0, ox = 0; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
        int H = tt_est_int("H"), W = tt_est_int("W"), topo = oy + 50, base = oy + H - 60;
        if (y >= topo && y <= base) return 1;
        int rol = tt_est_int("rol"), rm = tt_est_int("rol_max");
        if (y >= oy + 22 && y <= oy + H - 22 && ((y > base && rol >= rm) || (y < topo && rol <= 0))) return 1;   /* já no fim da rolagem */
        int dx = ox + W - 40, meio = oy + H / 2, d = y > base ? -(y - meio) : meio - y;
        if (d > H / 2 - 40) d = d > 0 ? H / 2 - 40 : -(H / 2 - 40);
        tt_arrasta(dx, meio - d / 2, dx, meio + d / 2, 400); tt_quieto(1500);
    }
    return 0;
}
/* zona da seção pelo nome (estado: secz_<id>=<zona>); 0 se o estado não tem (versão antiga) */
static int sz(const char *id) { char k[40]; snprintf(k, sizeof k, "secz_%s", id); tt_est_le_bruto(); return tt_est_int(k); }
static int toca_sec(const char *id) { int z = sz(id); return z ? toca(z) : 0; }
/* zona do link que leva à seção (link_<zona>=<sec>#<âncora>); 0 se não há */
static int link_para(const char *sec) {
    char pref[48]; int n = snprintf(pref, sizeof pref, "=%s#", sec); tt_est_le_bruto();
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int z; if (sscanf(l, "link_%d", &z) != 1) continue;
        const char *e = strchr(l, '='); if (e && !strncmp(e, pref, n)) return z;
    }
    return 0;
}
static void reentra(void) { toca_sec("tela"); tt_ms(300); toca_sec("energia"); tt_ms(500); tt_est_le(); }
static int alvos_pequenos(char *det, size_t n) {
    int ruins = 0; det[0] = 0;
    for (const char *l = tt_est_buf; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        int id; double cx, cy, w, h;
        if (sscanf(l, "z %d %lf %lf %lf %lf", &id, &cx, &cy, &w, &h) != 5) continue;
        double min = id >= 1000 && id < 1100 ? 36 : 44;   /* coluna lateral: 10 seções em 418 px (3.0: ≥ 36 em cima, ~53 na faixa de baixo) */
        if (w < min || h < min) { ruins++; size_t k = strlen(det); snprintf(det + k, n - k, " z%d(%.0fx%.0f)", id, w, h); }
    }
    return ruins;
}
/* valores EFETIVOS (com o padrão de cada chave): o teste nunca deixa uma chave vazia */
static char antes[5][24]; static const char *CH[5] = {"bateria_aviso", "standby", "economia", "wifi_economia", "wifi_ligado"}, *PAD[5] = {"10", "30", "0", "0", "1"};
static void guarda(void) { for (int i = 0; i < 5; i++) snprintf(antes[i], sizeof antes[i], "%s", conf_le(CH[i], PAD[i])); }
static int confere_conf(char *det, size_t n) {
    int ok = 1; det[0] = 0;
    for (int i = 0; i < 5; i++) { const char *v = conf_le(CH[i], PAD[i]); if (strcmp(v, antes[i])) { ok = 0; size_t k = strlen(det); snprintf(det + k, n - k, " %s: «%s»→«%s»", CH[i], antes[i], v); } }
    return ok;
}
static void devolve(void) { for (int i = 0; i < 5; i++) if (strcmp(conf_le(CH[i], PAD[i]), antes[i])) conf_grava(CH[i], antes[i]); }
static int nh_antes;
static void ao_sair(int s) { (void)s; if (app > 0) tt_encerra(app); devolve(); if (!nh_antes) unlink("/tmp/nao-hibernar"); tt_fim_toque(); _exit(2); }

static void roda(void) {
    char det[600]; int ok;
    /* E1: na bateria, descarga de 60% → 45% em 2 h = 7,5%/h → ~6h00 */
    bateria(60, "Discharging", 0, -300000); curva(70, 60, "Discharging", 0);
    static char e1[400], e2[400], e3[400];
    snprintf(e1, sizeof e1, "CONF_ESTADO=%s", tt_estado); snprintf(e2, sizeof e2, "CONF_BAT_DIR=%s", PS); snprintf(e3, sizeof e3, "CONF_BAT_CSV=%s", CSV);
    char *env[] = {e1, e2, e3, NULL}; char *argv[] = {BIN, "energia", NULL};
    Window ja[4]; if (tt_janelas_classe("configuracoes", ja, 4)) { tt_anota("ERRO: as Configurações já estão abertas; feche antes do teste.\n"); return; }
    unlink(tt_estado); app = tt_lanca(argv, env); tt_app = app; tt_classe = "configuracoes";
    ok = tt_espera("sec", "Energia e bateria", 8000); tt_quieto(1500); tt_est_le();
    tt_png("energia");
    tt_passo("E1", "\"configuracoes energia\" abre a seção com a bateria no topo e estima pela curva", ok && tt_est_int("bat_real") == 45 && !tt_est_int("bat_carr")
             && tt_est_int("est_fonte") == 1 && !strcmp(tt_est("est_txt"), "~6h00"),
             "sec=%s real=%s fonte=%s est=«%s» pontos=%s registros=%s", tt_est("sec"), tt_est("bat_real"), tt_est("est_fonte"), tt_est("est_txt"), tt_est("npontos"), tt_est("nreg"));
    /* E2: carregando: 22% → 45% em 2 h = 11,5%/h → cheia em ~4h47 */
    bateria(60, "Charging", 1, 500000); curva(40, 60, "Charging", 1); reentra();
    tt_png("carregando");
    tt_passo("E2", "carregando: \"cheia em\" pela curva", tt_est_int("bat_carr") && tt_est_int("bat_tomada") && tt_est_int("est_fonte") == 1 && !strcmp(tt_est("est_txt"), "~4h47"),
             "carr=%s tomada=%s fonte=%s est=«%s»", tt_est("bat_carr"), tt_est("bat_tomada"), tt_est("est_fonte"), tt_est("est_txt"));
    /* E3: sem curva: pela corrente (400 mA de ~1.600 mAh úteis = 25%/h → 45% dura ~1h48); sem corrente: sem estimativa */
    bateria(60, "Discharging", 0, -400000); curva(-1, -1, "", 0); reentra();
    int f2 = tt_est_int("est_fonte"); char t2[32]; snprintf(t2, sizeof t2, "%s", tt_est("est_txt"));
    bateria(60, "Discharging", 0, 0); reentra();
    tt_png("sem-curva");
    tt_passo("E3", "sem curva: estima pelo consumo; sem consumo: avisa que estima depois", f2 == 2 && !strcmp(t2, "~1h48") && tt_est_int("est_fonte") == 0,
             "pela corrente fonte=%d «%s»; sem corrente fonte=%s", f2, t2, tt_est("est_fonte"));
    bateria(60, "Discharging", 0, -300000); curva(70, 60, "Discharging", 0); reentra();
    /* E4: alvos */
    int r = alvos_pequenos(det, sizeof det);
    tt_passo("E4", "alvos de toque ≥ 44 px (coluna lateral ≥ 36)", r == 0, "%s", det);
    /* E5: aviso de bateria baixa */
    { int v0 = conf_le_int("bateria_aviso", 10);
      ok = ve(171); toca(171); int v1 = conf_le_int("bateria_aviso", 10); toca(170); toca(170); int v2 = conf_le_int("bateria_aviso", 10);
      tt_passo("E5", "aviso de bateria baixa: + e − mudam o limite (5/10/15/20)", ok && v1 == (v0 >= 20 ? 20 : v0 + 5) && v2 == (v1 - 10 < 5 ? 5 : v1 - 10),
               "%d → %d → %d", v0, v1, v2);
      char b[8]; snprintf(b, sizeof b, "%d", v0); conf_grava("bateria_aviso", b); }
    /* E6: apagar a tela após */
    { const char *s0c = conf_le("standby", "30"); char s0[16]; snprintf(s0, sizeof s0, "%s", s0c);
      ok = ve(13); toca(13); char s1[16]; snprintf(s1, sizeof s1, "%s", conf_le("standby", "30"));
      int mudou = strcmp(s0, s1) != 0; if (mudou) toca(12); else { toca(12); toca(13); }
      tt_passo("E6", "apagar a tela após: o ajuste mora aqui e grava", ok && mudou && !strcmp(conf_le("standby", "30"), s0), "%s → %s → %s", s0, s1, conf_le("standby", "30")); }
    /* E7: modo economia e economia do Wi-Fi (liga e devolve) */
    { int e0 = conf_le_int("economia", 0), w0 = conf_le_int("wifi_economia", 0);
      ok = ve(63); toca(63); int e1v = conf_le_int("economia", 0); toca(63);
      int ok2 = ve(36); toca(36); int w1 = conf_le_int("wifi_economia", 0); toca(36);
      tt_passo("E7", "modo economia (CPU) e economia do Wi-Fi alternam aqui", ok && ok2 && e1v == !e0 && w1 == !w0 && conf_le_int("economia", 0) == e0 && conf_le_int("wifi_economia", 0) == w0,
               "economia %d→%d→%d, wifi_economia %d→%d→%d", e0, e1v, conf_le_int("economia", 0), w0, w1, conf_le_int("wifi_economia", 0)); }
    /* E8: manter a tela acesa */
    { int a0 = tt_existe("/tmp/nao-hibernar"); ok = ve(172); toca(172); tt_ms(400); int a1 = tt_existe("/tmp/nao-hibernar"); toca(172); tt_ms(400);
      tt_passo("E8", "manter a tela acesa: liga e desliga (/tmp/nao-hibernar)", ok && a1 == !a0 && tt_existe("/tmp/nao-hibernar") == a0, "%d → %d → %d", a0, a1, tt_existe("/tmp/nao-hibernar")); }
    /* E9: Reiniciar/Desligar aqui (só presença; nunca tocados) */
    tt_passo("E9", "Reiniciar e Desligar ficam em Energia e bateria", tem_zona(60) && tem_zona(61), "zonas 60=%d 61=%d", tem_zona(60), tem_zona(61));
    /* E10: rola */
    { tt_est_le(); int rm = tt_est_int("rol_max");
      if (rm > 0) { ve(171); int x, y; tt_zona(sz("energia"), &x, &y); int ox, oy; sscanf(tt_est("origem"), "%d %d", &ox, &oy);
                    int H = tt_est_int("H"), W = tt_est_int("W"), r0 = tt_est_int("rol"); tt_arrasta(ox + W - 40, oy + H - 80, ox + W - 40, oy + 80, 500); tt_quieto(1500); tt_est_le();
                    tt_passo("E10", "arrastar rola o conteúdo", tt_est_int("rol") > r0, "rol %d → %s (máx %d)", r0, tt_est("rol"), rm); }
      else tt_pula("E10", "arrastar rola", "tudo coube na tela"); }
    /* E11–E13: nada duplicado; os atalhos antigos levam para cá */
    toca_sec("tela"); tt_espera("sec", "Tela", 3000);
    int t_dup = tem_zona(10) || tem_zona(11) || tem_zona(12) || tem_zona(13), lz = link_para("energia");
    ok = lz && ve(lz); if (lz) toca(lz); int veio = tt_espera("sec", "Energia e bateria", 3000);
    tt_passo("E11", "Tela: sem brilho/apagar duplicados; \"Energia ›\" leva para cá", !t_dup && ok && veio, "duplicado=%d atalho=%d veio=%d", t_dup, ok, veio);
    toca_sec("wifi"); tt_espera("sec", "Wi-Fi e rede", 3000); tt_quieto(1500);
    int w_dup = tem_zona(36), wl = conf_le_int("wifi_ligado", 1); lz = link_para("energia");
    ok = !wl || (lz && ve(lz) && (toca(lz), tt_espera("sec", "Energia e bateria", 3000)));
    tt_passo("E12", "Wi-Fi: economia não duplicada; \"Energia ›\" leva para cá", !w_dup && ok, "duplicado=%d wifi_ligado=%d atalho=%d", w_dup, wl, ok);
    toca_sec("sistema"); tt_espera("sec", "Sistema", 3000); tt_quieto(1500);
    int s_dup = tem_zona(60) || tem_zona(61) || tem_zona(63); lz = link_para("energia");
    ok = lz && ve(lz); if (lz) toca(lz); veio = tt_espera("sec", "Energia e bateria", 3000);
    tt_passo("E13", "Sistema: economia e desligar não duplicados; \"Energia ›\" leva para cá", !s_dup && ok && veio, "duplicado=%d atalho=%d veio=%d", s_dup, ok, veio);
    /* E14: repouso na seção (redesenha só quando a bateria muda) */
    tt_ms(2500);
    long c0 = tt_cpu_ticks(app); tt_ms(20000); long c1 = tt_cpu_ticks(app);
    tt_passo("E14", "parado na seção Energia: CPU ≤ 0,15% em 20 s", c0 >= 0 && c1 - c0 <= 3, "%ld tiques", c1 - c0);
    /* E15: a bateria mudou → a tela acompanha sem toque */
    { char esp[8]; snprintf(esp, sizeof esp, "%d", est_bateria_real(64));
      bateria(64, "Discharging", 0, -300000); tt_espera("bat_real", esp, 14000); tt_est_le(); }   /* a seção confere a cada 10 s */
    tt_passo("E15", "a % muda sozinha quando a bateria muda (≤ 12 s)", tt_est_int("bat_real") == est_bateria_real(64), "real=%s (esperado %d)", tt_est("bat_real"), est_bateria_real(64));
    /* E19 (24/12): repouso em TODAS as seções (Sistema gastava 16–21 tiques a cada 10 s: redesenho da tela toda a cada 2 s).
       Meta ≤ 2 tiques a cada 10 s por seção, em média: 30 s parado (≤ 6), depois de 3 s para assentar (um redesenho legítimo
       — virada do minuto em Sistema/Hora/Wi-Fi — custa 3–5 tiques no A13 e cai em qualquer janela de 10 s); redesenhos no detalhe */
    { char d2[600] = ""; int ruins = 0, medidas = 0; long pior = 0;
      for (int i = 0; i < NSECS; i++) {
          if (!toca_sec(SECS[i])) continue;
          tt_quieto(3000); tt_ms(3000); tt_est_le_bruto(); int r0 = tt_est_int("redesenhos_ciclo");
          long a0 = tt_cpu_ticks(app); tt_ms(30000); long a1 = tt_cpu_ticks(app); tt_est_le_bruto(); int r1 = tt_est_int("redesenhos_ciclo");
          long t = a1 - a0; medidas++; if (t > pior) pior = t; if (t > 6) ruins++;
          size_t k = strlen(d2); snprintf(d2 + k, sizeof d2 - k, "%s%s %ld(%d)", k ? ", " : "", SECS[i], t, r1 - r0);
      }
      tt_passo("E19", "repouso em cada seção: ≤ 6 tiques em 30 s (≤ 2 a cada 10 s; tiques e redesenhos do ciclo)", medidas == 10 && ruins == 0, "%d seções, pior %ld: %s", medidas, pior, d2);
      toca_sec("energia"); tt_espera("sec", "Energia e bateria", 3000); }
    int ms = tt_encerra(app); app = 0;
    tt_passo("E16", "SIGTERM: sai rápido", ms >= 0 && ms < 1500, "%d ms", ms);
    /* E17: guarda-bateria lê o limite do aviso (bateria de mentira, avisos trocados por stubs) */
    {
        const char *gb = getenv("GB_BIN") ? getenv("GB_BIN") : "/usr/sbin/guarda-bateria";
        char cmd[1600], conf[400], logp[400], stub[400];
        snprintf(conf, sizeof conf, "%s/gb.conf", tt_dir); snprintf(logp, sizeof logp, "%s/gb.log", tt_dir); snprintf(stub, sizeof stub, "%s/stub", tt_dir);
        mkdir(stub, 0755);
        snprintf(cmd, sizeof cmd, "printf '#!/bin/sh\\nexit 0\\n' > %s/aviso-janela; cp %s/aviso-janela %s/aviso; cp %s/aviso-janela %s/desligar; chmod +x %s/*", stub, stub, stub, stub, stub, stub);
        tt_roda_limpo(cmd);
        bateria(25, "Discharging", 0, -300000);   /* AXP 25% = 12% real */
        int aviso[2];
        for (int k = 0; k < 2; k++) {
            FILE *f = fopen(conf, "w"); if (f) { fprintf(f, "bateria_aviso=%d\n", k ? 10 : 15); fclose(f); }
            unlink(logp);
            snprintf(cmd, sizeof cmd, "PATH=%s:$PATH GB_INTERVALO=1 GB_PS=%s GB_CONF=%s GB_CSV=%s/gb.csv GB_LOG=%s timeout 4 sh %s >/dev/null 2>&1", stub, PS, conf, tt_dir, logp, gb);
            tt_roda_limpo(cmd);
            char *lg = tt_le_arq(logp); aviso[k] = lg && strstr(lg, "aviso:") != NULL; free(lg);
        }
        tt_passo("E17", "guarda-bateria: avisa com 12% se o limite é 15%, não avisa se é 10%", aviso[0] && !aviso[1], "limite 15: %s; limite 10: %s", aviso[0] ? "avisou" : "NÃO avisou", aviso[1] ? "AVISOU" : "não avisou");
    }
}
int main(void) {
    /* teste geral 24/12: conf PRÓPRIO (cópia do real), como o config-teste — antes, os ajustes tocados eram gravados e
       devolvidos no /mnt/sd/estacao.conf de verdade (o conteúdo voltava, mas a ordem das linhas mudava) */
    if (!getenv("ENERGIA_TESTE_CONF_REAL")) {
        const char *real = access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf";
        char *r = tt_le_arq(real); FILE *g = fopen("/tmp/energia-teste.conf", "w");
        if (g) { if (r) fputs(r, g); fclose(g); }
        setenv("EST_CONF", "/tmp/energia-teste.conf", 1);
    }
    if (!tt_inicia("energia")) return 1;
    snprintf(BIN, sizeof BIN, "%s", getenv("CONF_BIN") ? getenv("CONF_BIN") : "configuracoes");
    snprintf(PS, sizeof PS, "%s/ps", tt_dir); mkdir(PS, 0755); snprintf(CSV, sizeof CSV, "%s/bateria.csv", tt_dir);
    guarda(); nh_antes = tt_existe("/tmp/nao-hibernar");
    signal(SIGINT, ao_sair); signal(SIGTERM, ao_sair); signal(SIGHUP, ao_sair);
    roda();
    if (app > 0) { tt_encerra(app); app = 0; }
    char det[400]; int ok = confere_conf(det, sizeof det); devolve();
    tt_passo("E18", "estacao.conf como antes (aviso, standby, economias, Wi-Fi)", ok, "%s", ok ? "igual" : det);
    if (!nh_antes) unlink("/tmp/nao-hibernar");
    return tt_resumo();
}
