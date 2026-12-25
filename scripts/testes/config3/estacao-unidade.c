/* estacao-unidade.c — teste de unidade do estacao.h 3.0 (docs/36 F1/F2b, §12.5), 24/12/2026.
 * Roda no PC (teste-config3-pc.sh unidade) ou no tablet (binário ARM em /tmp), com /tmp/estacao.conf próprio (sem SD:
 * o est_conf_arq() cai em /tmp; no tablet: rodar com o SD presente aponta para /mnt/sd — o teste RECUSA nesse caso).
 * Saída: PASSOU/FALHOU por passo; código 0 se tudo passou. */
#include "estacao.h"
#include <time.h>
static int np, nf;
static void passo(const char *id, const char *nome, int ok, const char *det) {
    printf("%s %s: %s%s%s\n", ok ? "PASSOU" : "FALHOU", id, nome, det && *det ? " — " : "", det ? det : ""); if (ok) np++; else nf++;
}
static void conf(const char *txt) { FILE *f = fopen(est_conf_arq(), "w"); if (f) { fputs(txt, f); fclose(f); } usleep(1100); }
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(void) {
    char d[256];
    if (strcmp(est_conf_arq(), getenv("EST_CONF") && *getenv("EST_CONF") ? getenv("EST_CONF") : "/tmp/estacao.conf")) { printf("FALHOU U0: o estacao.conf seria o do cartão (%s); rode sem /mnt/sd/lost+found\n", est_conf_arq()); return 2; }
    unsetenv("EST_INTERFACE");
    /* U1: herança e sufixo */
    conf("interface=completa\ndock=a,b\ndock@classica=c\ntema=escuro\n");
    const char *v1 = conf_le_itf("dock", "x"); char a1[64]; snprintf(a1, sizeof a1, "%s", v1);
    const char *v2 = conf_le_itf_de("dock", "classica", "x"); char a2[64]; snprintf(a2, sizeof a2, "%s", v2);
    const char *v3 = conf_le_itf_de("dock", "sobmedida", "x"); char a3[64]; snprintf(a3, sizeof a3, "%s", v3);
    const char *v4 = conf_le_itf("grade", "4x7");
    snprintf(d, sizeof d, "completa=%s classica=%s sobmedida=%s sem chave=%s", a1, a2, a3, v4);
    passo("U1", "conf_le_itf: sem sufixo = padrão; com sufixo vence; outra interface não vê; sem chave = def",
          !strcmp(a1, "a,b") && !strcmp(a2, "c") && !strcmp(a3, "a,b") && !strcmp(v4, "4x7"), d);
    /* U2: o cache vê a gravação nova (conf_grava troca o inode) */
    conf_grava("dock@completa", "z"); const char *v5 = conf_le_itf("dock", "x");
    snprintf(d, sizeof d, "depois do conf_grava: %s", v5);
    passo("U2", "cache do estacao.conf relê depois do conf_grava", !strcmp(v5, "z"), d);
    conf_apaga("dock@completa"); const char *v6 = conf_le_itf("dock", "x");
    snprintf(d, sizeof d, "depois do conf_apaga: %s", v6);
    passo("U3", "conf_apaga: a interface volta a herdar", !strcmp(v6, "a,b"), d);
    /* U4: tema/fonte/estilo por interface no tema_carrega */
    conf("tema=claro\ntema@classica=escuro\nfonte=100\nfonte@sobmedida=120\ninterface=classica\n");
    tema_carrega(); int e_cl = T.escuro, est_cl = EST_ESTILO; double f_cl = EST_FONTE;
    setenv("EST_INTERFACE", "completa", 1); tema_carrega(); int e_co = T.escuro; double f_co = EST_FONTE;
    setenv("EST_INTERFACE", "sobmedida", 1); tema_carrega(); double f_sm = EST_FONTE;
    snprintf(d, sizeof d, "classica escuro=%d estilo=%d fonte=%.2f; completa escuro=%d fonte=%.2f; sobmedida fonte=%.2f", e_cl, est_cl, f_cl, e_co, f_co, f_sm);
    passo("U4", "tema_carrega: tema@classica só na Clássica, fonte@sobmedida só na Sob Medida", e_cl == 1 && e_co == 0 && f_cl == 1.0 && f_sm == 1.2 && f_co == 1.0, d);
    /* U5: estilo auto */
    conf("interface=completa\n");
    const char *I[4] = {"classica", "completa", "sobmedida", "retro"}; int E[4]; char nm[4][12];
    for (int i = 0; i < 4; i++) { setenv("EST_INTERFACE", I[i], 1); tema_carrega(); E[i] = EST_ESTILO; snprintf(nm[i], 12, "%s", EST_ESTILO_NOME); }
    snprintf(d, sizeof d, "classica=%s completa=%s sobmedida=%s retro=%s", nm[0], nm[1], nm[2], nm[3]);
    passo("U5", "estilo=auto: Clássica, Completa e Sob Medida = brisa; Retrô = retro", E[0] == 0 && E[1] == 0 && E[2] == 0 && E[3] == 2, d);
    conf("estilo@classica=anos90\nestilo=brisa\n"); setenv("EST_INTERFACE", "classica", 1); tema_carrega(); int a90 = EST_ESTILO, a90m = EST_M.lateral;
    setenv("EST_INTERFACE", "completa", 1); tema_carrega();
    snprintf(d, sizeof d, "classica estilo=%d lateral=%d; completa estilo=%d", a90, a90m, EST_ESTILO);
    /* F5 (24/12): o C98 virou dado (pacote "Temas"); com EST_TEMAS_DIR apontando para o anos90.tema, relevo e lateral 176;
       sem o pacote (pasta vazia), cai no Brisa */
    {   const char *td = getenv("EST_TEMAS_DIR"); char p[300]; int tem = td && *td && (snprintf(p, sizeof p, "%s/anos90.tema", td), access(p, R_OK) == 0);
        passo("U6", tem ? "estilo@classica=anos90 com o pacote Temas: o C98 continua (relevo e métricas compactas)"
                        : "estilo@classica=anos90 sem o pacote Temas: cai no Brisa", tem ? (a90 == 1 && a90m == 176 && EST_ESTILO == 0) : (a90 == 0 && EST_ESTILO == 0), d); }
    /* U7: métricas escaladas */
    conf("fonte=140\n"); tema_carrega(); int l140 = EST_M.linha, b140 = EST_M.botao_h;
    conf("fonte=80\n"); tema_carrega(); int l80 = EST_M.linha; double f80 = EST_FONTE;
    conf("fonte=115\n"); tema_carrega(); double f115 = EST_FONTE;
    conf("fonte=999\n"); tema_carrega(); double fx = EST_FONTE;
    snprintf(d, sizeof d, "140: linha %d botão %d; 80: linha %d (fonte %.2f); 115 antigo: %.2f; 999: %.2f", l140, b140, l80, f80, f115, fx);
    passo("U7", "métricas crescem com o texto (140% → linha 81), não encolhem (80% → 58); 115 aceito; fora da faixa = 100",
          l140 == (int)(58 * 1.4 + 0.5) && b140 == (int)(38 * 1.4 + 0.5) && l80 == 58 && f80 == 0.8 && f115 == 1.15 && fx == 1.0, d);
    /* U8: arquivo corrompido */
    { FILE *f = fopen(est_conf_arq(), "w"); for (int i = 0; i < 4000; i++) fputc((i * 7919) & 255, f); fputs("\n=\n@@@\ntema@=escuro\nfonte@xx=130\n", f); fclose(f); }
    usleep(1100); setenv("EST_INTERFACE", "completa", 1); tema_carrega();
    const char *vc = conf_le_itf("dock", "padrao");
    snprintf(d, sizeof d, "escuro=%d fonte=%.2f estilo=%s dock=%s", T.escuro, EST_FONTE, EST_ESTILO_NOME, vc);
    passo("U8", "estacao.conf corrompido → padrão (sem travar)", !T.escuro && EST_FONTE == 1.0 && !strcmp(EST_ESTILO_NOME, "brisa") && !strcmp(vc, "padrao"), d);
    /* U9: família não instalada → DejaVu Sans */
    conf("fonte_familia=cantarell\n"); setenv("EST_FONTES_DIR", "/nao-existe", 1); tema_carrega();
    char f1[48]; snprintf(f1, sizeof f1, "%s", EST_FACE);
    conf("fonte_familia=sans\n"); tema_carrega();
    snprintf(d, sizeof d, "cantarell (ausente) → «%s» (instalada: %d); sans → «%s»", f1, est_fonte_instalada(4), EST_FACE);
    passo("U9", "EST_FACE: família ausente cai na DejaVu Sans", est_fonte_instalada(4) || !strcmp(f1, "DejaVu Sans"), d);
    /* U10: texto responsivo */
    conf("fonte=100\nidioma=pt\n"); tema_carrega();
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 400, 200); cairo_t *c = cairo_create(s);
    double wfull = est_mede(c, "Configurações", 14, 1); int c0 = EST_TEXTO_CORTES;
    const char *k1 = est_curto("Configurações", 1), *k2 = est_curto("Configurações", 2);
    double w = est_rotulo(c, "Configurações", 10, 50, wfull * 0.7, 14, 1, 0);
    snprintf(d, sizeof d, "inteiro %.0f px, cabe %.0f; curto1=%s curto2=%s; desenhou %.0f px; cortes %d", wfull, wfull * 0.7, k1 ? k1 : "-", k2 ? k2 : "-", w, EST_TEXTO_CORTES - c0);
    passo("U10", "est_rotulo abrevia pelo curtos.txt antes de cortar", k1 && w <= wfull * 0.7 + 0.5 && EST_TEXTO_CORTES == c0, d);
    c0 = EST_TEXTO_CORTES; double w2 = est_rotulo(c, "Palavra muito comprida sem curta", 10, 80, 60, 14, 0, 0);
    snprintf(d, sizeof d, "60 px: desenhou %.0f px, cortes %d", w2, EST_TEXTO_CORTES - c0);
    passo("U11", "est_rotulo sem curta: encolhe até o piso e põe \"…\" (cabe na largura)", w2 <= 60.5 && EST_TEXTO_CORTES == c0 + 1, d);
    char L[4][160]; int n = est_quebra(c, "Avisar com bateria baixa no aviso da central", 120, 12, 0, L, 4);
    double h = est_texto_caixa(c, "Avisar com bateria baixa no aviso da central", 10, 100, 120, 12, 0, 4, 0);
    snprintf(d, sizeof d, "%d linhas («%s» / «%s»), altura %.1f", n, L[0], n > 1 ? L[1] : "", h);
    passo("U12", "est_quebra/est_texto_caixa: quebra por palavra e devolve a altura", n >= 2 && h > 12 * 1.3 * (n - 0.01), d);
    conf("idioma=en\n"); tema_carrega(); const char *ke = est_curto("Settings", 1);
    snprintf(d, sizeof d, "en: Settings → %s", ke ? ke : "-");
    passo("U13", "curtos.txt por idioma (en)", ke && !strcmp(ke, "Sett."), d);
    /* U14: faixa de baixo */
    conf("tela_rotacao=normal\n"); tema_carrega(); int fb1 = est_faixa_baixo(400, 470), fb2 = est_faixa_baixo(400, 200);
    conf("tela_rotacao=direita\n"); tema_carrega(); int fb3 = est_faixa_baixo(470, 400), fb4 = est_faixa_baixo(100, 790);
    conf("tela_rotacao=esquerda\n"); tema_carrega(); int fb5 = est_faixa_baixo(10, 400);
    snprintf(d, sizeof d, "normal y470=%d y200=%d; direita x470=%d (x100,y790)=%d; esquerda x10=%d", fb1, fb2, fb3, fb4, fb5);
    passo("U14", "est_faixa_baixo segue a orientação (normal: embaixo; direita: borda direita; esquerda: borda esquerda)",
          fb1 && !fb2 && fb3 && !fb4 && fb5, d);
    /* U15: custo */
    conf("tema=escuro\ninterface=completa\nfonte=100\nidioma=pt\nfavoritos=a,b,c\nstandby=30\ntema@classica=claro\nfonte@sobmedida=120\n");
    double t0 = agora(); for (int i = 0; i < 5000; i++) tema_carrega(); double t1 = agora();
    double t2 = agora(); for (int i = 0; i < 5000; i++) conf_le_itf("dock", "x"); double t3 = agora();
    snprintf(d, sizeof d, "tema_carrega %.1f µs, conf_le_itf %.2f µs (cache)", (t1 - t0) / 5000 * 1e6, (t3 - t2) / 5000 * 1e6);
    passo("U15", "custo: tema_carrega < 100 µs (meta do §12.5 no ARM; no PC só referência)", (t1 - t0) / 5000 * 1e6 < 100, d);
    cairo_destroy(c); cairo_surface_destroy(s); unlink(est_conf_arq());
    printf("RESUMO: %d de %d passaram\n", np, np + nf);
    return nf ? 1 : 0;
}
