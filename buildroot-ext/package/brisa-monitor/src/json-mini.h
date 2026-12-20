/*
 * json-mini.h — leitor de JSON mínimo do Brisa Monitor (20/12/2026). Sem biblioteca externa (leveza): quebra o texto
 * em fichas (objeto, lista, texto, primitivo) num vetor, na ordem em que aparecem, e oferece buscas por chave.
 * Não valida o JSON a fundo: serve para respostas de API conhecidas (NetBox, Proxmox).
 *   Jm j; jm_le(&j, texto);                     → 0 ok, -1 erro (j.n fichas; j.t[0] é a raiz)
 *   int v = jm_chave(&j, obj, "nome");          → ficha do valor ou -1
 *   int v = jm_caminho(&j, obj, "role.slug");   → idem, por caminho com pontos
 *   for (int f = jm_filho(&j, lista, 0); f >= 0; f = jm_prox(&j, lista, f)) …   (itens de uma lista)
 *   jm_txt(&j, v, buf, n); jm_num(&j, v)        → texto (sem escapes) ou número
 *   jm_solta(&j)
 */
#ifndef JSON_MINI_H
#define JSON_MINI_H
#include <stdlib.h>
#include <string.h>

enum { JM_OBJ = 1, JM_LISTA, JM_TXT, JM_PRIM };
typedef struct { int tipo, ini, fim, filhos, pai; } JmF;
typedef struct { const char *s; JmF *t; int n, cap; } Jm;

static int jm_nova(Jm *j, int tipo, int ini, int pai) {
    if (j->n >= j->cap) { int c = j->cap ? j->cap * 2 : 256; JmF *t = realloc(j->t, c * sizeof *t); if (!t) return -1; j->t = t; j->cap = c; }
    j->t[j->n] = (JmF){tipo, ini, -1, 0, pai}; return j->n++;
}
static __attribute__((unused)) void jm_solta(Jm *j) { free(j->t); j->t = NULL; j->n = j->cap = 0; }
static __attribute__((unused)) int jm_le(Jm *j, const char *s) {
    memset(j, 0, sizeof *j); j->s = s; int pai = -1;
    for (int i = 0; s[i]; i++) {
        char c = s[i];
        if (c == '{' || c == '[') {
            if (pai >= 0) j->t[pai].filhos++;
            int k = jm_nova(j, c == '{' ? JM_OBJ : JM_LISTA, i, pai); if (k < 0) return -1; pai = k;
        } else if (c == '}' || c == ']') {
            if (pai < 0) return -1;
            j->t[pai].fim = i + 1; pai = j->t[pai].pai;
        } else if (c == '"') {
            int ini = i + 1; i++;
            while (s[i] && s[i] != '"') { if (s[i] == '\\' && s[i + 1]) i++; i++; }
            if (!s[i]) return -1;
            if (pai >= 0) j->t[pai].filhos++;
            int k = jm_nova(j, JM_TXT, ini, pai); if (k < 0) return -1; j->t[k].fim = i;
        } else if (c == '-' || (c >= '0' && c <= '9') || c == 't' || c == 'f' || c == 'n') {
            int ini = i;
            while (s[i] && !strchr(",]} \t\r\n:", s[i])) i++;
            if (pai >= 0) j->t[pai].filhos++;
            int k = jm_nova(j, JM_PRIM, ini, pai); if (k < 0) return -1; j->t[k].fim = i; i--;
        }
    }
    return j->n ? 0 : -1;
}
/* ficha seguinte ao fim da subárvore de f (as fichas estão em ordem de início) */
static int jm_pula(const Jm *j, int f) {
    int fim = j->t[f].fim, k = f + 1;
    while (k < j->n && j->t[k].ini < fim) k++;
    return k;
}
/* filho número "qual" (0 = primeiro) de uma lista/objeto; em objeto, conta chave e valor separados */
static __attribute__((unused)) int jm_filho(const Jm *j, int f, int qual) {
    if (f < 0 || f >= j->n || (j->t[f].tipo != JM_OBJ && j->t[f].tipo != JM_LISTA) || qual >= j->t[f].filhos) return -1;
    int k = f + 1; for (int i = 0; i < qual; i++) k = jm_pula(j, k);
    return k < j->n ? k : -1;
}
static __attribute__((unused)) int jm_prox(const Jm *j, int pai, int f) {
    int k = jm_pula(j, f);
    return k < j->n && j->t[k].pai == pai ? k : -1;
}
static int jm_igual(const Jm *j, int f, const char *chave, size_t n) {
    return j->t[f].tipo == JM_TXT && (size_t)(j->t[f].fim - j->t[f].ini) == n && !strncmp(j->s + j->t[f].ini, chave, n);
}
static int jm_chave_n(const Jm *j, int obj, const char *chave, size_t n) {
    if (obj < 0 || obj >= j->n || j->t[obj].tipo != JM_OBJ) return -1;
    for (int k = jm_filho(j, obj, 0); k >= 0; ) {
        int v = jm_prox(j, obj, k); if (v < 0) return -1;
        if (jm_igual(j, k, chave, n)) return v;
        k = jm_prox(j, obj, v);
    }
    return -1;
}
static __attribute__((unused)) int jm_chave(const Jm *j, int obj, const char *chave) { return jm_chave_n(j, obj, chave, strlen(chave)); }
static __attribute__((unused)) int jm_caminho(const Jm *j, int obj, const char *cam) {
    while (obj >= 0 && *cam) {
        const char *p = strchr(cam, '.'); size_t n = p ? (size_t)(p - cam) : strlen(cam);
        obj = jm_chave_n(j, obj, cam, n); cam += n + (p ? 1 : 0);
    }
    return obj;
}
static __attribute__((unused)) int jm_nulo(const Jm *j, int f) { return f < 0 || (j->t[f].tipo == JM_PRIM && j->s[j->t[f].ini] == 'n'); }
/* texto sem aspas, com \" \\ \/ \n \t e \uXXXX (UTF-8) resolvidos; primitivo sai como está */
static __attribute__((unused)) char *jm_txt(const Jm *j, int f, char *o, size_t n) {
    size_t k = 0; o[0] = 0; if (f < 0 || n < 2) return o;
    if (j->t[f].tipo != JM_TXT && j->t[f].tipo != JM_PRIM) return o;
    if (jm_nulo(j, f)) return o;
    for (int i = j->t[f].ini; i < j->t[f].fim && k + 4 < n; i++) {
        char c = j->s[i];
        if (c != '\\' || j->t[f].tipo != JM_TXT) { o[k++] = c; continue; }
        c = j->s[++i];
        if (c == 'n') o[k++] = ' '; else if (c == 't') o[k++] = ' ';
        else if (c == 'u' && i + 4 < j->t[f].fim) {
            char h[5]; memcpy(h, j->s + i + 1, 4); h[4] = 0; unsigned u = (unsigned)strtoul(h, NULL, 16); i += 4;
            if (u < 0x80) o[k++] = (char)u;
            else if (u < 0x800) { o[k++] = (char)(0xc0 | (u >> 6)); o[k++] = (char)(0x80 | (u & 0x3f)); }
            else { o[k++] = (char)(0xe0 | (u >> 12)); o[k++] = (char)(0x80 | ((u >> 6) & 0x3f)); o[k++] = (char)(0x80 | (u & 0x3f)); }
        } else o[k++] = c;
    }
    o[k] = 0; return o;
}
static __attribute__((unused)) double jm_num(const Jm *j, int f) {
    if (f < 0 || jm_nulo(j, f)) return 0;
    char b[40]; jm_txt(j, f, b, sizeof b); return atof(b);
}
#endif
