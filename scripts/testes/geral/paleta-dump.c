/* paleta-dump.c — teste geral de coerência (24/12/2026): imprime as cores do tema (T e EST_REL), o EST_RAIO, a fonte e as
 * métricas do cabeçalho depois do tema_carrega(), com o EST_CONF/EST_INTERFACE do ambiente. Uma linha: chave=valor. */
#include "estacao.h"
int main(void) {
    tema_carrega();
    const char **c = (const char **)&T; const char **r = (const char **)&EST_REL;
    printf("cores="); for (int i = 0; i < 13; i++) printf("%s%s", i ? "," : "", c[i] + 1);
    for (int i = 0; i < 5; i++) printf(",%s", r[i] + 1);
    printf("\nraio=%g\nface=%s\nfonte=%g\ncab_h=%d\nestilo=%d\n", EST_RAIO, EST_FACE, EST_FONTE, EST_M.cab_h, EST_ESTILO);
    return 0;
}
