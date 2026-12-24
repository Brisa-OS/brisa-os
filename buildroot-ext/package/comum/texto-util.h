/*
 * texto-util.h — utilidades de texto e arquivo dos apps de anotação (Brisa Notas e Brisa Tarefas, 21/12/2026).
 * Só cabeçalho; inclua DEPOIS do estacao.h (e do Xlib, para as funções de X).
 *   tu_utf8_de_keysym(ks, out)   tecla → UTF-8 (Latin-1 e Unicode; o XLookupString devolve Latin-1 nos acentos)
 *   tu_prox / tu_ant             anda uma letra (UTF-8) para frente / para trás
 *   tu_dobra(s, o, n)            minúsculas e sem acento (busca: "acucar" acha "Açúcar")
 *   tu_contem(texto, busca)      busca dobrada
 *   tu_nome_arquivo(tit, o, n)   título → nome de arquivo seguro (sem / \ : * ? " < > |), até 60 bytes
 *   tu_grava(arq, txt, n)        grava inteiro: arquivo temporário + rename (nunca deixa meio arquivo)
 *   tu_le(arq, &n)               lê inteiro (malloc, terminado em \0)
 *   tu_cola_bruto(d, w, o, n)    CLIPBOARD com as quebras de linha (o est_cola troca \n por espaço)
 *   tu_estado_*                  publica o estado e as zonas de toque para o teste automático (só com <APP>_ESTADO)
 */
#ifndef TEXTO_UTIL_H
#define TEXTO_UTIL_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static __attribute__((unused)) int tu_utf8_cp(unsigned cp, char *o) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | ((cp >> 6) & 63)); o[2] = (char)(0x80 | (cp & 63)); return 3; }
    o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | ((cp >> 12) & 63)); o[2] = (char)(0x80 | ((cp >> 6) & 63)); o[3] = (char)(0x80 | (cp & 63)); return 4;
}
/* keysym já com o Shift aplicado (o que o XLookupString devolve em &ks) → UTF-8; 0 se não for texto */
static __attribute__((unused)) int tu_utf8_de_keysym(unsigned long ks, char *o) {
    if (ks >= 0x20 && ks <= 0x7e) { o[0] = (char)ks; return 1; }
    if (ks >= 0xa0 && ks <= 0xff) return tu_utf8_cp((unsigned)ks, o);              /* Latin-1 = Unicode */
    if (ks >= 0x1000100 && ks <= 0x110ffff) return tu_utf8_cp((unsigned)(ks - 0x1000000), o);
    if (ks == 0x20ac) return tu_utf8_cp(0x20ac, o);                                 /* EuroSign */
    if (ks >= 0xffb0 && ks <= 0xffb9) { o[0] = (char)('0' + ks - 0xffb0); return 1; }  /* teclado numérico */
    return 0;
}
static __attribute__((unused)) int tu_prox(const char *s, int i, int n) { if (i < n) i++; while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80) i++; return i; }
static __attribute__((unused)) int tu_ant(const char *s, int i) { if (i > 0) i--; while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80) i--; return i; }

/* minúsculas e sem acento (Latin-1 em UTF-8: C3 80–BF); o resto passa como está */
static __attribute__((unused)) void tu_dobra(const char *s, char *o, size_t n) {
    static const char M[] = "aaaaaaa" "c" "eeee" "iiii" "dn" "ooooo" "x" "o" "uuuu" "yts"    /* À…ß */
                            "aaaaaaa" "c" "eeee" "iiii" "dn" "ooooo" "x" "o" "uuuu" "yty";  /* à…ÿ */
    size_t k = 0;
    for (; *s && k + 1 < n; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == 0xC3 && (unsigned char)s[1] >= 0x80 && (unsigned char)s[1] <= 0xBF) { o[k++] = M[(unsigned char)s[1] - 0x80]; s++; }
        else o[k++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
    }
    o[k] = 0;
}
static __attribute__((unused)) int tu_contem(const char *txt, const char *busca) {
    if (!busca || !*busca) return 1;
    size_t n = strlen(txt) + 1; char *a = malloc(n), b[256];
    if (!a) return 0;
    tu_dobra(txt, a, n); tu_dobra(busca, b, sizeof b);
    int r = strstr(a, b) != NULL; free(a); return r;
}
/* título → nome de arquivo (sem extensão). Vazio → padrao. */
static __attribute__((unused)) void tu_nome_arquivo(const char *t, char *o, size_t n, const char *padrao) {
    size_t k = 0, lim = n - 1 < 60 ? n - 1 : 60;
    while (*t == ' ' || *t == '\t' || *t == '.') t++;
    for (; *t && *t != '\n' && k < lim; t++) {
        unsigned char c = (unsigned char)*t;
        if (c < 32 || strchr("/\\:*?\"<>|", c)) c = '-';
        o[k++] = (char)c;
    }
    while (k > 0 && ((unsigned char)o[k - 1] & 0xC0) == 0x80) k--;              /* não corta letra no meio */
    if (k > 0 && ((unsigned char)o[k - 1] & 0xC0) == 0xC0) k--;
    while (k > 0 && (o[k - 1] == ' ' || o[k - 1] == '.' || o[k - 1] == '-')) k--;
    o[k] = 0;
    if (!k) snprintf(o, n, "%s", padrao);
}
static __attribute__((unused)) int tu_grava(const char *arq, const char *txt, size_t n) {
    char tmp[600]; const char *b = strrchr(arq, '/');
    if (b) snprintf(tmp, sizeof tmp, "%.*s/.%s.tmp", (int)(b - arq), arq, b + 1); else snprintf(tmp, sizeof tmp, ".%s.tmp", arq);
    FILE *f = fopen(tmp, "w"); if (!f) return -1;
    int ok = fwrite(txt, 1, n, f) == n; ok &= fflush(f) == 0; ok &= fclose(f) == 0;
    if (!ok || rename(tmp, arq)) { unlink(tmp); return -1; }
    return 0;
}
static __attribute__((unused)) char *tu_le(const char *arq, int *n) {
    FILE *f = fopen(arq, "r"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long t = ftell(f); fseek(f, 0, SEEK_SET);
    if (t < 0) t = 0;
    if (t > 4 << 20) t = 4 << 20;
    char *b = malloc(t + 1); if (!b) { fclose(f); return NULL; }
    size_t r = fread(b, 1, t, f); fclose(f); b[r] = 0;
    if (n) *n = (int)r;
    return b;
}
static __attribute__((unused)) int tu_existe(const char *p) { struct stat st; return stat(p, &st) == 0; }
/* pasta (cria com os pais) */
static __attribute__((unused)) void tu_mkdir_p(const char *p) {
    char b[512]; snprintf(b, sizeof b, "%s", p);
    for (char *s = b + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(b, 0755); *s = '/'; }
    mkdir(b, 0755);
}

/* ---- estado para o teste automático ----
 * Com a variável <APP>_ESTADO=arquivo, o app grava a cada desenho: linhas "chave=valor" e "z id cx cy w h" (centro e
 * tamanho de cada zona de toque, já sem a folga de 6 px). O teste lê e toca no lugar certo em qualquer orientação. */
static FILE *tu_est_f; static char tu_est_arq[256], tu_est_tmp[270];
static __attribute__((unused)) int tu_estado_abre(const char *var) {
    const char *a = getenv(var); if (!a || !*a) return 0;
    snprintf(tu_est_arq, sizeof tu_est_arq, "%s", a); snprintf(tu_est_tmp, sizeof tu_est_tmp, "%s.novo", a);
    tu_est_f = fopen(tu_est_tmp, "w"); return tu_est_f != NULL;
}
static __attribute__((unused)) void tu_estado_fecha(void) {
    if (!tu_est_f) return;
    for (int i = 0; i < est_nz; i++)
        fprintf(tu_est_f, "z %d %.0f %.0f %.0f %.0f\n", est_z[i].id, est_z[i].x + est_z[i].w / 2, est_z[i].y + est_z[i].h / 2, est_z[i].w - 12, est_z[i].h - 12);
    fclose(tu_est_f); tu_est_f = NULL; rename(tu_est_tmp, tu_est_arq);
}

#ifdef _X11_XLIB_H_
/* CLIPBOARD inteiro (com quebras de linha) em o; devolve bytes (0 = nada) */
static __attribute__((unused)) int tu_cola_bruto(Display *dp, Window w, char *o, size_t n) {
    Atom clip = XInternAtom(dp, "CLIPBOARD", False), utf8 = XInternAtom(dp, "UTF8_STRING", False), prop = XInternAtom(dp, "_TU_COLA", False);
    o[0] = 0; XConvertSelection(dp, clip, utf8, prop, w, CurrentTime); XFlush(dp);
    XEvent e;
    for (int i = 0; i < 60; i++) {
        if (XCheckTypedWindowEvent(dp, w, SelectionNotify, &e)) {
            if (e.xselection.property == None) return 0;
            Atom tipo; int fmt; unsigned long nn, resto; unsigned char *v = NULL;
            if (XGetWindowProperty(dp, w, prop, 0, 65536, True, AnyPropertyType, &tipo, &fmt, &nn, &resto, &v) != Success || !v) return 0;
            size_t k = 0;
            for (unsigned long j = 0; j < nn && k + 1 < n; j++) if (v[j] != '\r') o[k++] = (char)v[j];
            o[k] = 0; XFree(v); return (int)k;
        }
        usleep(10000);
    }
    return 0;
}
#endif
#endif
