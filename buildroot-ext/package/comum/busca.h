/*
 * busca.h — busca "do jeito da Loja 4.0" para qualquer app (22/12/2026; tirada do loja.c para o Menu iniciar 3.0).
 * Só cabeçalho; inclua DEPOIS do texto-util.h (usa tu_dobra).
 *   bu_palavras(busca, pal, max)   texto digitado → palavras dobradas (sem acento, minúsculas); devolve quantas
 *   bu_pontua(nome, cat, resto, pal, np, aproximado)
 *                                  relevância de um item (0 = não casa). Os três textos já DOBRADOS (tu_dobra):
 *                                  nome, categoria (pt + traduzida) e o resto (descrição, id, palavras-chave...).
 *                                  Todas as palavras precisam casar. Pesos: começo do nome 100 > começo de palavra do
 *                                  nome 80 > meio do nome 55 > categoria 35 > resto 15 > aproximado 10.
 *                                  aproximado=1: aceita 1 letra errada (2 a partir de 7 letras) no nome/categoria,
 *                                  palavra inteira ou começo dela ("dood" → DOOM). Use numa 2ª passada, só se a 1ª
 *                                  não achou nada (é o que faz a Loja: o título vira "resultados aproximados").
 *   bu_lev, bu_parecido, bu_comeca_palavra   peças (distância de edição até 32 letras).
 */
#ifndef BUSCA_H
#define BUSCA_H
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define BU_MAXPAL 8
/* distância de edição (até 32 letras) */
static __attribute__((unused)) int bu_lev(const char *a, int la, const char *b, int lb) {
    if (la > 32 || lb > 32) return 99;
    int v0[33], v1[33];
    for (int j = 0; j <= lb; j++) v0[j] = j;
    for (int i = 0; i < la; i++) {
        v1[0] = i + 1;
        for (int j = 0; j < lb; j++) { int c = v0[j] + (a[i] != b[j]), e = v0[j + 1] + 1, f = v1[j] + 1; v1[j + 1] = c < e ? (c < f ? c : f) : (e < f ? e : f); }
        memcpy(v0, v1, sizeof(int) * (lb + 1));
    }
    return v0[lb];
}
/* alguma palavra de s parece com w (até 1 erro; 2 a partir de 7 letras), inteira ou no começo dela */
static __attribute__((unused)) int bu_parecido(const char *s, const char *w) {
    int lw = (int)strlen(w), lim = lw >= 7 ? 2 : 1;
    if (lw < 4) return 0;
    for (const char *p = s; *p; ) {
        while (*p && !isalnum((unsigned char)*p)) p++;
        const char *q = p; while (*q && isalnum((unsigned char)*q)) q++;
        int lp = (int)(q - p);
        if (lp && (bu_lev(p, lp, w, lw) <= lim || (lp > lw && bu_lev(p, lw, w, lw) <= lim))) return 1;
        p = q;
    }
    return 0;
}
/* w no começo de alguma palavra de s */
static __attribute__((unused)) int bu_comeca_palavra(const char *s, const char *w) {
    for (const char *p = s; (p = strstr(p, w)); p++) if (p == s || !isalnum((unsigned char)p[-1])) return 1;
    return 0;
}
static __attribute__((unused)) int bu_palavras(const char *busca, char pal[][64], int max) {
    char db[256]; int np = 0; tu_dobra(busca, db, sizeof db);
    for (char *s = NULL, *t = strtok_r(db, " \t", &s); t && np < max; t = strtok_r(NULL, " \t", &s)) snprintf(pal[np++], 64, "%s", t);
    return np;
}
static __attribute__((unused)) int bu_pontua(const char *nome, const char *cat, const char *resto, char pal[][64], int np, int aproximado) {
    int s = 0;
    for (int i = 0; i < np; i++) {
        const char *w = pal[i]; int p = 0;
        if (!strncmp(nome, w, strlen(w))) p = 100;
        else if (bu_comeca_palavra(nome, w)) p = 80;
        else if (strstr(nome, w)) p = 55;
        else if (cat && strstr(cat, w)) p = 35;
        else if (resto && strstr(resto, w)) p = 15;
        else if (aproximado && (bu_parecido(nome, w) || (cat && bu_parecido(cat, w)))) p = 10;
        if (!p) return 0;
        s += p;
    }
    return s;
}
#endif
