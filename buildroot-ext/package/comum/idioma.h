/*
 * idioma.h — tradução dos apps da Brisa (15/12, prova de conceito; plano em docs/19-idiomas.md).
 * Inclua DEPOIS do estacao.h (usa conf_le/est_conf_arq). Só cabeçalho, sem libintl e sem locale do glibc.
 *
 *   idioma_inicia("sobre");                 uma vez, logo após o tema_carrega() (antes de desenhar)
 *   est_texto(cr, _("Memória"), ...);       o texto em português é a chave
 *   snprintf(b, n, _("%ld MB livres"), v);  formatos: o gcc confere os argumentos (format_arg)
 *   static const char *TIT[] = {N_("Processador"), ...};  ...  _(TIT[i])   (tabelas estáticas)
 *   _n("%d arquivo", "%d arquivos", n)      plural simples (n == 1 → singular), vale para pt/en/es
 *   if (idioma_confere()) ...               no desenho: 1 se o idioma mudou (ex.: trocar o título da janela)
 *   snprintf(b, n, _("%s GB livres"), idioma_dec(v, 1));   número decimal: vírgula no português, ponto no inglês
 *
 * Idioma: chave "idioma" do estacao.conf (pt = padrão, sem catálogo, custo zero). Teste/prévia: variável
 * ESTACAO_IDIOMA=en e ESTACAO_IDIOMAS=<pasta dos catálogos> (padrão /usr/share/estacao/idiomas).
 * Catálogos: <pasta>/<código>/comum.txt + <pasta>/<código>/<app>.txt, uma linha por texto:
 *     texto em português<TAB>tradução          (# comentário; \n \t \\ como escapes; linha sem tradução = ignorada)
 * O do app vence o comum. Texto sem tradução aparece em português (nunca some, nunca quebra).
 * Memória: um bloco com o arquivo + tabela de dispersão (~10 KB para 300 textos). Ao trocar de idioma o catálogo
 * velho NÃO é liberado (ponteiros guardados continuam válidos; a troca é rara).
 */
#ifndef IDIOMA_H
#define IDIOMA_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef IDIOMA_PASTA
#define IDIOMA_PASTA "/usr/share/estacao/idiomas"
#endif

typedef struct { const char *pt, *tr; } IdPar;
static struct { char cod[8], app[32]; IdPar *tab; unsigned cap; time_t mt; long mtn; ino_t ino; int pronto; } est_id;

static __attribute__((unused)) unsigned est_id_hash(const char *s) { unsigned h = 2166136261u; while (*s) h = (h ^ (unsigned char)*s++) * 16777619u; return h; }
/* lê o arquivo inteiro (terminado em \0); NULL se não existir */
static __attribute__((unused)) char *est_id_le(const char *cod, const char *nome) {
    const char *pasta = getenv("ESTACAO_IDIOMAS"); char p[256];
    snprintf(p, sizeof p, "%s/%s/%s.txt", pasta && *pasta ? pasta : IDIOMA_PASTA, cod, nome);
    FILE *f = fopen(p, "r"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = n > 0 ? malloc(n + 1) : NULL;
    if (b && fread(b, 1, n, f) != (size_t)n) { free(b); b = NULL; }
    if (b) b[n] = 0;
    fclose(f); return b;
}
static __attribute__((unused)) void est_id_desescapa(char *s) {   /* \n \t \\ no próprio lugar */
    char *o = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1]) { s++; *o++ = *s == 'n' ? '\n' : *s == 't' ? '\t' : *s; }
        else *o++ = *s;
    }
    *o = 0;
}
static __attribute__((unused)) void est_id_poe(const char *pt, const char *tr) {
    unsigned i = est_id_hash(pt) & (est_id.cap - 1);
    while (est_id.tab[i].pt && strcmp(est_id.tab[i].pt, pt)) i = (i + 1) & (est_id.cap - 1);
    est_id.tab[i].pt = pt; est_id.tab[i].tr = tr;
}
static __attribute__((unused)) void est_id_parse(char *b) {
    for (char *l = b; l && *l; ) {
        char *fim = strchr(l, '\n'); if (fim) *fim++ = 0;
        size_t n = strlen(l); if (n && l[n - 1] == '\r') l[n - 1] = 0;
        char *tab = strchr(l, '\t');
        if (l[0] != '#' && tab && tab != l && tab[1]) { *tab = 0; est_id_desescapa(l); est_id_desescapa(tab + 1); est_id_poe(l, tab + 1); }
        l = fim;
    }
}
static __attribute__((unused)) const char *idioma_codigo(void) {   /* "pt", "en"... (só letras minúsculas; o resto vira "pt") */
    static char c[8]; const char *v = getenv("ESTACAO_IDIOMA");
    if (!v || !*v) v = conf_le("idioma", "pt");
    size_t i = 0; while (i < sizeof c - 1 && v[i] >= 'a' && v[i] <= 'z') { c[i] = v[i]; i++; }
    c[i] = 0; if (i < 2 || v[i]) snprintf(c, sizeof c, "pt");
    return c;
}
static __attribute__((unused)) void est_id_carrega(void) {
    est_id.tab = NULL; est_id.cap = 0; est_id.pronto = 1;
    snprintf(est_id.cod, sizeof est_id.cod, "%s", idioma_codigo());
    if (!strcmp(est_id.cod, "pt")) return;                       /* português: sem catálogo */
    char *b1 = est_id_le(est_id.cod, "comum"), *b2 = est_id.app[0] ? est_id_le(est_id.cod, est_id.app) : NULL;
    unsigned n = 1;
    for (const char *s = b1; s && *s; s++) n += *s == '\n';
    for (const char *s = b2; s && *s; s++) n += *s == '\n';
    est_id.cap = 16; while (est_id.cap < 2 * n) est_id.cap <<= 1;
    est_id.tab = calloc(est_id.cap, sizeof *est_id.tab);
    if (!est_id.tab) { est_id.cap = 0; return; }
    if (b1) est_id_parse(b1);
    if (b2) est_id_parse(b2);                                    /* o do app substitui o comum */
}
/* "versão" do estacao.conf: o conf_grava troca o arquivo por rename (inode novo), então inode + mtime em ns pegam
   até duas gravações no mesmo segundo (ex.: tema e idioma trocados em seguida) */
static __attribute__((unused)) int est_id_mudou(int guarda) {
    struct stat st; time_t mt = 0; long mtn = 0; ino_t ino = 0;
    if (stat(est_conf_arq(), &st) == 0) { mt = st.st_mtim.tv_sec; mtn = st.st_mtim.tv_nsec; ino = st.st_ino; }
    int m = mt != est_id.mt || mtn != est_id.mtn || ino != est_id.ino;
    if (guarda) { est_id.mt = mt; est_id.mtn = mtn; est_id.ino = ino; }
    return m;
}
static const char *idioma_tr(const char *pt);
static __attribute__((unused)) void idioma_inicia(const char *app) {
#ifdef EST_TR
    est_tr = idioma_tr;   /* 19/12: barra de texto do estacao.h traduzida */
#endif
    snprintf(est_id.app, sizeof est_id.app, "%s", app ? app : "");
    est_id_mudou(1);
    est_id_carrega();
}
/* 1 se o idioma mudou desde a última vez (recarrega o catálogo). Barato: só um stat() quando nada mudou. */
static __attribute__((unused)) int idioma_confere(void) {
    if (est_id.pronto && !est_id_mudou(1)) return 0;
    if (est_id.pronto && !strcmp(idioma_codigo(), est_id.cod)) return 0;
    est_id_carrega(); return 1;
}
static __attribute__((unused, noinline, format_arg(1))) const char *idioma_tr(const char *pt) {
    if (!est_id.pronto) est_id_carrega();
    if (!est_id.cap || !pt) return pt;
    unsigned i = est_id_hash(pt) & (est_id.cap - 1);
    while (est_id.tab[i].pt) { if (!strcmp(est_id.tab[i].pt, pt)) return est_id.tab[i].tr; i = (i + 1) & (est_id.cap - 1); }
    return pt;
}
static __attribute__((unused, format_arg(1), format_arg(2))) const char *idioma_trn(const char *um, const char *varios, long n) {
    return idioma_tr(n == 1 ? um : varios);
}
/* idioma atual ("pt", "en"...) já carregado (sem reler o estacao.conf) */
static __attribute__((unused)) const char *idioma_atual(void) { if (!est_id.pronto) est_id_carrega(); return est_id.cod; }
/* número decimal no idioma (decisão D5, 15/12): vírgula no português (e nos outros), ponto só no inglês. Sem
   setlocale: o resto do app (strtod, sscanf, awk...) continua lendo e gravando com ponto. Devolve um de 4 buffers
   em rodízio (até 4 números no mesmo printf). Uso: snprintf(b, n, _("%s GB livres"), idioma_dec(v, 1)) */
static __attribute__((unused)) const char *idioma_dec(double v, int casas) {
    static char b[4][32]; static unsigned k; char *s = b[k++ & 3];
    snprintf(s, sizeof b[0], "%.*f", casas, v);
    if (strcmp(idioma_atual(), "en")) { char *p = strchr(s, '.'); if (p) *p = ','; }
    return s;
}
#define _(s) idioma_tr(s)
#define N_(s) (s)
#define _n(um, varios, n) idioma_trn(um, varios, n)
#endif
