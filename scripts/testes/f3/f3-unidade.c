/* f3-unidade — contas da F3 (24/12/2026) sem X: est_dock_layout, est_grade_layout e ct_layout em paisagem (800×480) e
 * retrato (480×800), todas as posições/células/grades, cortinas de 1 a 16 botões. Usa um EST_CONF próprio (f3-pc.sh).
 *   U1 dock: vidro na tela e abaixo da barra; células dentro do vidro, sem sobrepor, ≥ 36 e ≥ 56 na faixa de baixo
 *   U2 grade 3×5 … 10×16: célula ≥ 40, cabe na tela; est_grade_cabe recusa o que não cabe
 *   U3 cortina: botões dentro da largura, sem sobrepor, altura ≤ a tela, retrato com 4 colunas e paisagem com 6
 *   U4 barra: est_barra_le com itens repetidos/inválidos, zonas vazias; padrões das 3 cascas
 */
#include <cairo.h>
#include <stdio.h>
#include "estacao.h"
#include "cortina.h"
static int passos, falhas;
static void passo(const char *id, int ok, const char *det) { passos++; falhas += !ok; printf("%-4s %s %s\n", id, ok ? "PASSOU" : "FALHOU", det); }
static void grava(const char *k, const char *v) { conf_grava(k, v); }
int main(void) {
    static const int TW[2][2] = {{800, 480}, {480, 800}}; static const char *PO[4] = {"baixo", "cima", "esquerda", "direita"};
    char det[400]; int ruins = 0, casos = 0;
    for (int o = 0; o < 2; o++) for (int p = 0; p < 4; p++) for (int c = 40; c <= 128; c += 8) for (int n = 1; n <= 12; n++) {
        int W = TW[o][0], H = TW[o][1]; char v[8]; snprintf(v, sizeof v, "%d", c); grava("dock_pos", PO[p]); grava("dock_cel", v);
        for (int es = 0; es < 2; es++) { grava("dock_alinha", es ? "esticado" : "centro");
            EstDock dk; est_dock_cfg(&dk, 112); int cel[24][4]; est_dock_layout(&dk, n, W, H, 30, cel); casos++;
            int ok = dk.x >= 0 && dk.y >= 30 && dk.x + dk.w <= W && dk.y + dk.h <= H;
            for (int i = 0; i < n; i++) { int *q = cel[i]; int baixo = q[1] + q[3] > H - 90;
                if (q[0] < dk.x || q[1] < dk.y || q[0] + q[2] > dk.x + dk.w || q[1] + q[3] > dk.y + dk.h || q[2] < 36 || q[3] < (baixo ? 56 : 36)) ok = 0;
                for (int j = 0; j < i; j++) { int *r = cel[j]; if (q[0] < r[0] + r[2] && r[0] < q[0] + q[2] && q[1] < r[1] + r[3] && r[1] < q[1] + q[3]) ok = 0; } }
            if (!ok && ruins++ < 3) printf("     dock %dx%d %s cel=%d n=%d %s: vidro %d,%d %dx%d\n", W, H, PO[p], c, n, es ? "esticado" : "centro", dk.x, dk.y, dk.w, dk.h);
        } }
    snprintf(det, sizeof det, "%d/%d combinações (2 orientações × 4 posições × células 40–128 × 1–12 apps × 2 larguras)", casos - ruins, casos);
    passo("U1", ruins == 0, det);
    conf_apaga("dock_pos"); conf_apaga("dock_cel"); conf_apaga("dock_alinha");
    ruins = casos = 0; int recusou = 0;
    for (int C = 3; C <= 10; C++) for (int L = 5; L <= 16; L++) {
        char v[16]; snprintf(v, sizeof v, "%dx%d", C, L); grava("grade", v);
        int cabe = est_grade_cabe(C, L, 800, 480, 30); if (!cabe) { recusou++; continue; }
        for (int o = 0; o < 2; o++) { EstGrade g; est_grade_layout(&g, TW[o][0], TW[o][1], 30); casos++;
            if (g.cw < 40 || g.ch < 40 || g.x0 < 0 || g.x0 + g.cols * g.cw > TW[o][0] || g.y0 + g.filas * g.ch > TW[o][1]) { if (ruins++ < 3) printf("     grade %s %dx%d: %dx%d cel %dx%d\n", v, TW[o][0], TW[o][1], g.cols, g.filas, g.cw, g.ch); } }
    }
    { EstGrade g; grava("grade", "10x16"); est_grade_layout(&g, 800, 480, 30); snprintf(det, sizeof det, "%d/%d layouts certos; %d grades recusadas por não caber; 10x16 em paisagem = %dx%d cel %dx%d", casos - ruins, casos, recusou, g.cols, g.filas, g.cw, g.ch); }
    passo("U2", ruins == 0 && est_grade_cabe(3, 5, 800, 480, 30) && est_grade_cabe(4, 7, 800, 480, 30), det);
    conf_apaga("grade");
    ruins = casos = 0; int col_ok = 1;
    for (int o = 0; o < 2; o++) for (int k = 1; k <= 16; k++) {
        char l[400] = ""; static const char *S[] = {"wifi", "vpn", "acordado", "economia", "escuro", "teclado", "gira", "captura", "apps", "armaz", "ajustes", "avisos", "luz", "bloquear", "mudo", "usb", "desligar"};
        for (int i = 0; i < k; i++) { size_t z = strlen(l); snprintf(l + z, sizeof l - z, "%s%s", i ? "," : "", S[i]); }
        grava("cortina", l); ct_carrega("completa"); int W = TW[o][0], H = TW[o][1]; ct_layout(W, H - 30); casos++;
        int ok = ct.n == k && ct.H <= H - 30;
        if ((W < 600 ? 4 : 6) != ct.cols) col_ok = 0;
        for (int i = 0; i < ct.n; i++) { CtBotao *b = &ct.b[i]; if (b->x < 0 || b->x + b->w > W || b->w < 44 || b->h < 44) ok = 0;
            for (int j = 0; j < i; j++) { CtBotao *c = &ct.b[j]; if (b->x < c->x + c->w && c->x < b->x + b->w && b->y < c->y + c->h && c->y < b->y + b->h) ok = 0; } }
        if (!ok && ruins++ < 3) printf("     cortina %dx%d k=%d n=%d H=%d\n", W, H, k, ct.n, ct.H);
    }
    snprintf(det, sizeof det, "%d/%d cortinas (1–16 botões, retrato e paisagem); colunas 4/6 %s", casos - ruins, casos, col_ok ? "certas" : "ERRADAS");
    passo("U3", ruins == 0 && col_ok, det);
    conf_apaga("cortina");
    {   EstBarra b; grava("barra_esq", "menu,menu,xyz,relogio"); grava("barra_centro", ""); grava("barra_dir", "relogio,bateria");
        est_barra_le(&b, "completa"); int ok = b.nzona[0] == 2 && b.nzona[1] == 0 && b.nzona[2] == 1 && b.tem[EB_MENU] && b.tem[EB_RELOGIO] && b.tem[EB_BATERIA] && !b.tem[EB_WIFI];
        conf_apaga("barra_esq"); conf_apaga("barra_centro"); conf_apaga("barra_dir");
        EstBarra c[3]; est_barra_le(&c[0], "completa"); est_barra_le(&c[1], "classica"); est_barra_le(&c[2], "sobmedida");
        int pad = c[0].tem[EB_AVISOS] && c[0].tem[EB_MEMORIA] && !c[1].tem[EB_AVISOS] && c[2].tem[EB_VOLUME] && !c[2].tem[EB_MEMORIA];
        snprintf(det, sizeof det, "repetido/inválido ignorados=%d; padrões das 3 cascas=%d", ok, pad);
        passo("U4", ok && pad, det); }
    printf("RESUMO %d/%d passos\n", passos - falhas, passos);
    return falhas != 0;
}
