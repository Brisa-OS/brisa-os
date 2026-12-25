/* tema-dump.c — F5 (24/12, docs/36 §21): imprime T, EST_REL, EST_M, EST_ESTILO, EST_RAIO e o degradê da barra depois do
 * tema_carrega() com estilo=anos90, claro e escuro, em todas as interfaces. Compilado com o estacao.h de ANTES (C98 no
 * código) e com o NOVO (C98 no anos90.tema, EST_TEMAS_DIR=): as duas saídas têm de ser IGUAIS byte a byte (%a = double exato).
 * O degradê de antes é o literal do est_barra98 (000080 → 1084D0). Uso: EST_CONF=/tmp/x.conf tema-dump [rótulo] */
#include "estacao.h"
static void dump(const char *rot) {
    const char **c = (const char **)&T; const char **r = (const char **)&EST_REL;
    printf("%s estilo=%d raio=%a escuro=%d nome=%s\n", rot, EST_ESTILO, EST_RAIO, T.escuro, EST_ESTILO_NOME);
    for (int i = 0; i < 13; i++) printf(" c%d=%s", i, c[i]); printf("\n");
    for (int i = 0; i < 5; i++) printf(" r%d=%s", i, r[i]); printf("\n");
    EstMetricas m = EST_M;
    printf(" m %d %d %d %d %a %d %d %d %d %a %d %d %d %d %d %d %a %a %a %a %a %d\n", m.lateral, m.lateral_ret, m.item_lat, m.ic_lat, m.fonte_lat,
           m.linha, m.linha_ret, m.linha_info, m.botao_h, m.botao_f, m.margem, m.pad, m.espaco, m.cab_h, m.cab_ic, m.cab_pad,
           m.titulo, m.desc, m.rotulo, m.sub, m.grupo, m.grupo_h);
#ifdef NOVO
    printf(" deg=%s %s\n", EST_DEG[0] ? EST_DEG[0] : "-", EST_DEG[1] ? EST_DEG[1] : "-");
#else
    printf(" deg=%s %s\n", EST_ESTILO == 1 ? "#000080" : "-", EST_ESTILO == 1 ? "#1084d0" : "-");
#endif
}
int main(void) {
    const char *itf[4] = {"classica", "completa", "sobmedida", "retro"}, *tema[2] = {"claro", "escuro"};
    const char *fs[3] = {"100", "80", "130"};
    for (int f = 0; f < 3; f++) for (int t = 0; t < 2; t++) for (int i = 0; i < 4; i++) {
        FILE *fp = fopen(est_conf_arq(), "w"); fprintf(fp, "interface=%s\ntema=%s\nestilo=anos90\nfonte=%s\n", itf[i], tema[t], fs[f]); fclose(fp);
        char r[64]; snprintf(r, sizeof r, "%s/%s/%s", itf[i], tema[t], fs[f]); tema_carrega(); dump(r);
    }
    return 0;
}
