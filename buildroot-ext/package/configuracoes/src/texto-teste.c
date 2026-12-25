/*
 * texto-teste — teste automático de texto (docs/36 §8.6, F1/F2, 24/12/2026). Roda o modo PNG das Configurações (e de
 * outros apps com prévia, pela lista abaixo) com EST_TEXTO_LOG ligado e confere cada caixa de texto desenhada:
 *   - fora da janela (x < 0 ou x + w > W);
 *   - duas caixas se sobrepondo em mais de 2 px (nas duas direções);
 *   - texto cortado com "…" ou abaixo do piso de 0,85× (o est_rotulo já tenta as curtas antes; o est_texto antigo
 *     encolhe até 8 px e entra aqui como "abaixo do piso").
 * Combinações: fonte 80 e 140 × paisagem e retrato, mais o estilo anos90 (fonte 100, paisagem). Cada seção é desenhada
 * inteira (janela alta: sem rolagem), com um estacao.conf próprio (EST_CONF): nada do sistema é tocado.
 * Sem X: roda no PC (servidor) e no tablet (pela trava). Relatório /tmp/texto-teste.txt (PASSOU/FALHOU por tela) e as
 * capturas marcadas (retângulo vermelho em cima de cada problema) em /tmp/texto-teste/.
 *   texto-teste [binário das Configurações]      (TEXTO_SECOES="wifi tela" restringe; TEXTO_ESTRITO=1: cortes falham)
 */
#include <cairo/cairo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

typedef struct { double x, y, w, h; int cortou, abr; double tam, piso; char s[160]; } Caixa;
#define MAXC 1200
static Caixa cx[MAXC]; static int nc;
static FILE *rel; static int np, nf, nconh;
static const char *DIR = "/tmp/texto-teste";

static int roda(char *const argv[], char *const env[]) {
    pid_t p = fork();
    if (p == 0) { for (int fd = 3; fd < 64; fd++) close(fd); execve(argv[0], argv, env); _exit(127); }
    int st = 0; if (p < 0 || waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}
static void le_log(const char *arq) {
    nc = 0; FILE *f = fopen(arq, "r"); char l[400]; if (!f) return;
    while (fgets(l, sizeof l, f) && nc < MAXC) {
        Caixa c; int n = 0;
        if (sscanf(l, "t %lf %lf %lf %lf %d %d %lf %lf %n", &c.x, &c.y, &c.w, &c.h, &c.cortou, &c.abr, &c.tam, &c.piso, &n) < 8 || !n) continue;
        snprintf(c.s, sizeof c.s, "%s", l + n); c.s[strcspn(c.s, "\n")] = 0; cx[nc++] = c;
    }
    fclose(f);
}
/* sobreposição: só entre caixas de linhas diferentes (a mesma linha pode ter título e valor lado a lado sem tocar) */
static double sobre(const Caixa *a, const Caixa *b) {
    double ox = (a->x + a->w < b->x + b->w ? a->x + a->w : b->x + b->w) - (a->x > b->x ? a->x : b->x);
    double oy = (a->y + a->h < b->y + b->h ? a->y + a->h : b->y + b->h) - (a->y > b->y ? a->y : b->y);
    return ox > 2 && oy > 2 ? (ox < oy ? ox : oy) : 0;
}
static void marca(const char *png, const char *saida, int *ruim, int W) {
    cairo_surface_t *s = cairo_image_surface_create_from_png(png); if (cairo_surface_status(s)) { cairo_surface_destroy(s); return; }
    cairo_t *c = cairo_create(s); cairo_set_source_rgba(c, 1, 0, 0, 0.9); cairo_set_line_width(c, 2);
    for (int i = 0; i < nc; i++) if (ruim[i]) { cairo_rectangle(c, cx[i].x - 1, cx[i].y - 1, (cx[i].w > 0 ? cx[i].w : 4) + 2, cx[i].h + 2); cairo_stroke(c); }
    (void)W; cairo_destroy(c); cairo_surface_write_to_png(s, saida); cairo_surface_destroy(s);
}
int main(int argc, char **argv) {
    const char *bin = argc > 1 ? argv[1] : "/usr/bin/configuracoes";
    const char *secs_env = getenv("TEXTO_SECOES"); int estrito = getenv("TEXTO_ESTRITO") != NULL;
    char secs[400]; snprintf(secs, sizeof secs, "%s", secs_env && *secs_env ? secs_env : "wifi energia tela aparencia inicio som toque seguranca apps sistema");
    char cmd[300]; snprintf(cmd, sizeof cmd, "rm -rf %s", DIR); if (system(cmd)) {} mkdir(DIR, 0755);
    rel = fopen("/tmp/texto-teste.txt", "w"); if (!rel) return 1;
    fprintf(rel, "texto-teste — %s (docs/36 §8.6)\n", bin);
    static const struct { const char *nome; int fonte, W, H; const char *estilo; } CB[] = {
        {"fonte80-paisagem", 80, 800, 2400, "auto"}, {"fonte140-paisagem", 140, 800, 2400, "auto"},
        {"fonte80-retrato", 80, 480, 2400, "auto"}, {"fonte140-retrato", 140, 480, 2400, "auto"}, {"anos90-paisagem", 100, 800, 2400, "anos90"}};
    int tot_corte = 0, tot_sob = 0, tot_fora = 0;
    for (int k = 0; k < 5; k++) {
        char conf[200], s2[400]; snprintf(conf, sizeof conf, "%s/estacao.conf", DIR);
        FILE *f = fopen(conf, "w"); if (f) { fprintf(f, "interface=completa\nfonte=%d\nestilo=%s\nconf3=1\n", CB[k].fonte, CB[k].estilo); fclose(f); }
        snprintf(s2, sizeof s2, "%s", secs);
        for (char *sc = strtok(s2, " "); sc; sc = strtok(NULL, " ")) {
            char png[300], lg[300], ok_png[300], e1[340], e2[340], e3[64], e4[64], e5[340], e6[340], e7[64], e8[400];
            snprintf(png, sizeof png, "%s/%s-%s.png", DIR, CB[k].nome, sc); snprintf(lg, sizeof lg, "%s/%s-%s.log", DIR, CB[k].nome, sc);
            unlink(lg);
            snprintf(e1, sizeof e1, "CONF_PNG=%s", png); snprintf(e2, sizeof e2, "EST_TEXTO_LOG=%s", lg);
            snprintf(e3, sizeof e3, "CONF_W=%d", CB[k].W); snprintf(e4, sizeof e4, "CONF_H=%d", CB[k].H);
            snprintf(e5, sizeof e5, "EST_CONF=%s", conf); snprintf(e6, sizeof e6, "CONF_SEC=%s", sc); snprintf(e7, sizeof e7, "CONF_MAIS=1");
            const char *ei = getenv("ESTACAO_IDIOMAS"); snprintf(e8, sizeof e8, "ESTACAO_IDIOMAS=%s", ei ? ei : "/usr/share/estacao/idiomas");
            char *env[] = {e1, e2, e3, e4, e5, e6, e7, e8, "HOME=/tmp", "PATH=/usr/bin:/bin", NULL};
            char *av[] = {(char *)bin, NULL};
            int r = roda(av, env);
            le_log(lg);
            int ruim[MAXC] = {0}, corte = 0, sob = 0, fora = 0; char det[900] = "";
            for (int i = 0; i < nc; i++) {
                if (cx[i].x < -1 || cx[i].x + cx[i].w > CB[k].W + 1) { fora++; ruim[i] = 1;
                    size_t l = strlen(det); if (l < 700) snprintf(det + l, sizeof det - l, " fora«%.30s»", cx[i].s); }
                if (cx[i].cortou) { corte++; ruim[i] = 1; size_t l = strlen(det); if (l < 700) snprintf(det + l, sizeof det - l, " corte«%.30s»", cx[i].s); }
                for (int j = i + 1; j < nc; j++) { double o = sobre(&cx[i], &cx[j]);
                    if (o > 0) { sob++; ruim[i] = ruim[j] = 1; size_t l = strlen(det); if (l < 700) snprintf(det + l, sizeof det - l, " sobre«%.20s»×«%.20s»", cx[i].s, cx[j].s); } }
            }
            int falhou = r != 0 || nc == 0 || sob > 0 || fora > 0 || (estrito && corte > 0);
            if (corte || sob || fora) { snprintf(ok_png, sizeof ok_png, "%s/%s-%s-marcado.png", DIR, CB[k].nome, sc); marca(png, ok_png, ruim, CB[k].W); }
            tot_corte += corte; tot_sob += sob; tot_fora += fora;
            if (falhou) nf++; else np++;
            if (!falhou && corte) nconh++;
            fprintf(rel, "%-6s %-18s %-10s %3d textos, %d cortes, %d sobreposições, %d fora (saída %d)%s%s\n", falhou ? "FALHOU" : corte ? "PASSOU*" : "PASSOU",
                    CB[k].nome, sc, nc, corte, sob, fora, r, det[0] ? " —" : "", det);
        }
    }
    fprintf(rel, "\nRESUMO: %d de %d passaram (%.0f%%); %d com cortes conhecidos (PASSOU*); total %d cortes, %d sobreposições, %d fora da janela. Capturas em %s/\n",
            np, np + nf, np + nf ? 100.0 * np / (np + nf) : 0, nconh, tot_corte, tot_sob, tot_fora, DIR);
    fclose(rel);
    return nf ? 3 : 0;
}
