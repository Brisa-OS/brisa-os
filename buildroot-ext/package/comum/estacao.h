/*
 * estacao.h — base comum dos apps da Estação A13 (lancador, menu-iniciar, alternador,
 * configuracoes, calculadora, arquivos...). Só cabeçalho: inclua e use.
 *  - Configurações em /mnt/sd/estacao.conf (chave=valor; sem SD: /tmp/estacao.conf).
 *  - Tema claro/escuro (chave "tema"), cores comuns e desenho de cartões/botões em cairo.
 *
 * ==== API 3.0 (24/12/2026, docs/36 F1/F2b; guia completo em docs/36 § "Como usar") ====
 * Configuração por interface (§12):
 *   conf_le_itf(k, def)        procura "k@<interface atual>", depois "k", depois def (cache por mtime/inode do arquivo:
 *                              chamar a cada redesenho custa um stat()). conf_le_itf_de(k, itf, def): de outra interface.
 *   conf_grava_n(n, k[], v[])  grava várias chaves numa troca atômica só (v[i] NULL = apaga); conf_apaga(k) apaga uma.
 *   EST_CONF=<arq>             (teste) usa outro estacao.conf; o do sistema não é tocado.
 *   est_interface()            "classica" | "completa" | "sobmedida" | "retro" (EST_INTERFACE= no ambiente ou interface=)
 *   tema_carrega()             lê tema, fonte, fonte_familia e estilo (com @itf) numa leitura só; preenche T, EST_M,
 *                              EST_FONTE, EST_FACE, EST_ESTILO_NOME ("brisa"|"anos90"|"retro"), EST_ITF, EST_IDIOMA.
 *   estilo=auto|brisa|retro|<tema> (auto: Retrô → retro; as outras → brisa). <tema> = /usr/share/estacao/temas/<tema>.tema
 *                              (F5: pacote "Temas" da Loja; anos90 = o C98, EST_98 verdadeiro); sem o arquivo = auto.
 *                              est_tema_le/est_tema_arq/est_tema_titulo/est_temas_lista; EST_TEMAS_DIR= nos testes.
 * Fonte (§8.2–8.3):
 *   EST_FACE                   família da interface (fonte_familia=sans|condensada|serif|liberation|cantarell); TODA
 *                              chamada cairo_select_font_face(c, "DejaVu Sans", …) depois deste cabeçalho vira EST_FACE
 *                              (macro abaixo; "DejaVu Sans Mono" e outras faces ficam como estão). EST_SEM_FACE_GLOBAL
 *                              antes do #include desliga. est_fonte_instalada(i), EST_FONTES[] = a tabela das famílias.
 *   EST_FONTE = fonte/100 (80…140; 10 pt = 100%; 115 e 125 antigos valem). EST_M.linha, linha_ret, linha_info, cab_h,
 *                              grupo_h e botao_h crescem com o texto acima de 100% (abaixo, ficam: o alvo não encolhe).
 * Texto responsivo (§8.4): o est_texto antigo continua igual (encolhe até 8 px); código novo usa estas:
 *   est_mede(c, s, tam, neg)                 largura (com EST_FACE e EST_FONTE)
 *   est_quebra(c, s, maxw, tam, neg, L, maxl) palavras em até maxl linhas (char L[][160]); "…" se sobrar; devolve n
 *   est_texto_caixa(c, s, x, y, w, tam, neg, maxl, alinh)  desenha quebrado a partir do TOPO y; devolve a altura
 *   est_curto(s, nivel)                      abreviação (nível 1, 2) do curtos.txt do idioma; NULL = não há
 *   est_rotulo(c, s, x, y, maxw, tam, neg, alinh)  botões/células: inteiro → curto 1 → curto 2 → encolhe até o piso
 *                                            (0,85 × tam, ≥ 9 px) → "…"; devolve a largura desenhada
 *   est_cartao_ini(c) … est_cartao_fim(c, x, y, w, h, apertado)   cartão que cresce: desenha o conteúdo, mede, e o
 *                                            cartão sai POR BAIXO com a altura final (cairo_push_group)
 *   EstRolagem + est_rola_aperta/move/solta/limita/indicador   rolagem vertical comum (arrasto ≥ 12 px)
 *   EST_TEXTO_LOG=<arq>                      (teste) anota a caixa de cada texto: "t x y w h cortou abreviou tam piso texto"
 *   EST_TEXTO_RESPONSIVO = 1                 (F6) no main do app migrado: est_texto/est_botao/est_pilula com limite viram
 *                                            est_rotulo (igual quando cabe); teste: scripts/testes/texto-apps/
 * Toque (§3.1 item 6):
 *   est_faixa_baixo(x, y)       1 se (x, y) da TELA (raiz) cai na faixa física de baixo (EST_FAIXA_PX = 160; com a tela
 *                               girada ela vira uma lateral: tela_rotacao=direita → borda direita, esquerda → esquerda)
 *   EST_ALVO_MIN 36, EST_ALVO_BAIXO 56   alvos mínimos (fora / dentro da faixa)
 */
#ifndef ESTACAO_H
#define ESTACAO_H
#include <cairo/cairo.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

/* ---- fonte da interface (F1, 24/12): EST_FACE no lugar do "DejaVu Sans" escrito à mão ---- */
typedef struct { const char *id, *nome, *face, *arq; } EstFonte;
static const EstFonte EST_FONTES[] = {
    {"sans", "DejaVu Sans", "DejaVu Sans", "dejavu/DejaVuSans.ttf"},
    /* F5 (24/12): os caminhos do pacote "Fontes extras" (brisa-fontes instala tudo em brisa-extras/; os de antes,
       dejavu/…Condensed e cantarell/…-VF, não existem no tablet: o seletor nunca as achava) */
    {"condensada", "DejaVu Sans Condensed", "DejaVu Sans Condensed", "brisa-extras/DejaVuSansCondensed.ttf"},
    {"serif", "DejaVu Serif", "DejaVu Serif", "brisa-extras/DejaVuSerif.ttf"},
    {"liberation", "Liberation Sans", "Liberation Sans", "brisa-extras/LiberationSans-Regular.ttf"},
    {"cantarell", "Cantarell", "Cantarell", "brisa-extras/Cantarell-Regular.otf"}};
#define EST_NFONTES 5
static char EST_FACE[48] = "DejaVu Sans";
/* 1 se a família i está instalada (imagem ou pacote "Fontes extras" da Loja). A "sans" sempre está. */
static __attribute__((unused)) int est_fonte_instalada(int i) {
    if (i <= 0) return 1;
    if (i >= EST_NFONTES) return 0;
    const char *raiz[] = {"/usr/share/fonts/", "/mnt/sd/loja/raiz/usr/share/fonts/"}; char p[200];
    const char *e = getenv("EST_FONTES_DIR");   /* testes: outra pasta de fontes */
    if (e && *e) { snprintf(p, sizeof p, "%s/%s", e, EST_FONTES[i].arq); if (!access(p, R_OK)) return 1; }
    for (int k = 0; k < 2; k++) { snprintf(p, sizeof p, "%s%s", raiz[k], EST_FONTES[i].arq); if (!access(p, R_OK)) return 1; }
    return 0;
}
static __attribute__((unused)) int est_fonte_indice(const char *id) {
    for (int i = 0; i < EST_NFONTES; i++) if (id && !strcmp(id, EST_FONTES[i].id)) return i;
    return 0;
}
/* os 27 pacotes chamam cairo_select_font_face(c, "DejaVu Sans", …) direto: a macro troca pela família da interface
   sem mexer neles (a troca mecânica fica para a F6). Com a "sans" padrão, sai idêntico. */
static __attribute__((unused)) void est_select_face(cairo_t *c, const char *f, cairo_font_slant_t s, cairo_font_weight_t w) {
    if (f && !strcmp(f, "DejaVu Sans")) f = EST_FACE;
    (cairo_select_font_face)(c, f, s, w);
}
#ifndef EST_SEM_FACE_GLOBAL
#define cairo_select_font_face(c, f, s, w) est_select_face((c), (f), (cairo_font_slant_t)(s), (cairo_font_weight_t)(w))
#endif

static __attribute__((unused)) const char *(*est_tr)(const char *) = 0;   /* 19/12: o idioma.h liga a tradução (idioma_inicia) */
#define EST_TR(s) (est_tr ? est_tr(s) : (s))
static __attribute__((unused)) const char *est_conf_arq(void) {
    static const char *e; static int lido; if (!lido) { e = getenv("EST_CONF"); lido = 1; }   /* 24/12: testes (texto-teste, config-teste) com um conf próprio */
    if (e && *e) return e;
    return access("/mnt/sd/lost+found", F_OK) == 0 ? "/mnt/sd/estacao.conf" : "/tmp/estacao.conf";
}
/* lê "chave=valor"; devolve padrao se não houver */
static __attribute__((unused)) const char *conf_le(const char *k, const char *padrao) {
    static char v[256]; char l[320]; size_t n = strlen(k);
    FILE *f = fopen(est_conf_arq(), "r"); if (!f) return padrao;
    while (fgets(l, sizeof l, f))
        if (!strncmp(l, k, n) && l[n] == '=') { l[strcspn(l, "\r\n")] = 0; snprintf(v, sizeof v, "%s", l + n + 1); fclose(f); return v; }
    fclose(f); return padrao;
}
static __attribute__((unused)) int conf_le_int(const char *k, int padrao) { const char *v = conf_le(k, NULL); return v ? atoi(v) : padrao; }
/* grava (substitui a linha da chave, mantém as outras) */
static __attribute__((unused)) void conf_grava(const char *k, const char *val) {
    char tmp[300], l[320]; size_t n = strlen(k); snprintf(tmp, sizeof tmp, "%s.novo", est_conf_arq());
    FILE *f = fopen(est_conf_arq(), "r"), *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return; }
    if (f) { while (fgets(l, sizeof l, f)) if (!(!strncmp(l, k, n) && l[n] == '=')) fputs(l, o); fclose(f); }
    /* sem sync(): no SD ele travava o app por segundos (menu, Configurações); o S05cartao já
       descarrega no cartão a cada 2 s */
    fprintf(o, "%s=%s\n", k, val); fclose(o); rename(tmp, est_conf_arq());
}
/* apaga a chave (a interface volta a herdar o valor sem sufixo) */
static __attribute__((unused)) void conf_apaga(const char *k) {
    char tmp[300], l[320]; size_t n = strlen(k); snprintf(tmp, sizeof tmp, "%s.novo", est_conf_arq());
    FILE *f = fopen(est_conf_arq(), "r"); if (!f) return;
    FILE *o = fopen(tmp, "w"); if (!o) { fclose(f); return; }
    int achou = 0;
    while (fgets(l, sizeof l, f)) { if (!strncmp(l, k, n) && l[n] == '=') { achou = 1; continue; } fputs(l, o); }
    fclose(f); fclose(o);
    if (achou) rename(tmp, est_conf_arq()); else unlink(tmp);
}
/* grava/apaga várias chaves numa gravação só (F2b "Replicar para…", migração): v[i] NULL = apaga a chave */
static __attribute__((unused)) void conf_grava_n(int n, const char *const *k, const char *const *v) {
    char tmp[300], l[400]; snprintf(tmp, sizeof tmp, "%s.novo", est_conf_arq());
    FILE *f = fopen(est_conf_arq(), "r"), *o = fopen(tmp, "w"); if (!o) { if (f) fclose(f); return; }
    if (f) { while (fgets(l, sizeof l, f)) { int fora = 0;
                 for (int i = 0; i < n && !fora; i++) { size_t m = strlen(k[i]); if (!strncmp(l, k[i], m) && l[m] == '=') fora = 1; }
                 if (!fora) fputs(l, o); }
             fclose(f); }
    for (int i = 0; i < n; i++) if (v[i]) fprintf(o, "%s=%s\n", k[i], v[i]);
    fclose(o); rename(tmp, est_conf_arq());
}
/* ---- configuração por interface (F2b, docs/36 §12): sufixo @<interface> no mesmo estacao.conf ----
 * Cache do arquivo inteiro em memória, relido só quando o inode/mtime/tamanho muda (conf_grava troca por rename). */
static char *est_cc_buf; static struct { time_t mt; long mtn; ino_t ino; off_t tam; int ok; } est_cc;
static __attribute__((unused)) const char *est_conf_cache(void) {
    struct stat st;
    if (stat(est_conf_arq(), &st) != 0) { free(est_cc_buf); est_cc_buf = NULL; est_cc.ok = 0; return ""; }
    if (est_cc.ok && est_cc_buf && st.st_mtim.tv_sec == est_cc.mt && st.st_mtim.tv_nsec == est_cc.mtn && st.st_ino == est_cc.ino && st.st_size == est_cc.tam)
        return est_cc_buf;
    FILE *f = fopen(est_conf_arq(), "r"); if (!f) return "";
    size_t cap = st.st_size > 0 && st.st_size < (1 << 20) ? (size_t)st.st_size + 1 : 4096;
    char *b = malloc(cap); size_t n = b ? fread(b, 1, cap - 1, f) : 0; fclose(f);
    if (!b) return "";
    b[n] = 0; free(est_cc_buf); est_cc_buf = b;
    est_cc.mt = st.st_mtim.tv_sec; est_cc.mtn = st.st_mtim.tv_nsec; est_cc.ino = st.st_ino; est_cc.tam = st.st_size; est_cc.ok = 1;
    return est_cc_buf;
}
/* valor de "k=" (k pode trazer o sufixo) no cache; NULL se não houver. A ÚLTIMA linha vale (como o sed | tail -1). */
/* 26/12 (rascunho das Configurações): quem liga est_cc_sobre responde antes do arquivo; *tem = 1 → vale o que
   devolver (NULL = chave apagada no rascunho). Só as Configurações ligam (a prévia mostra o que ainda não foi aplicado). */
static const char *(*est_cc_sobre)(const char *k, int *tem);
static __attribute__((unused)) const char *est_cc_le(const char *k, char *out, size_t on) {
    if (est_cc_sobre) { int tem = 0; const char *r = est_cc_sobre(k, &tem);
        if (tem) { if (!r) return NULL; size_t m = strlen(r); if (m >= on) m = on - 1; memcpy(out, r, m); out[m] = 0; return out; } }
    const char *b = est_conf_cache(), *achou = NULL; size_t n = strlen(k);
    for (const char *l = b; l && *l; ) {
        if (!strncmp(l, k, n) && l[n] == '=') achou = l + n + 1;
        l = strchr(l, '\n'); if (l) l++;
    }
    if (!achou) return NULL;
    size_t m = strcspn(achou, "\r\n"); if (m >= on) m = on - 1;
    memcpy(out, achou, m); out[m] = 0; return out;
}
static char EST_ITF[16] = "completa";   /* preenchida pelo tema_carrega */
static int est_itf_lida;
static __attribute__((unused)) const char *est_interface(void) {
    if (!est_itf_lida) {
        const char *e = getenv("EST_INTERFACE"); char v[24];
        if (e && *e) snprintf(EST_ITF, sizeof EST_ITF, "%s", e);
        else if (est_cc_le("interface", v, sizeof v) && v[0]) snprintf(EST_ITF, sizeof EST_ITF, "%s", v);
    }
    return EST_ITF;
}
/* k@itf → k → def (devolve um de 4 buffers em rodízio) */
static __attribute__((unused)) const char *conf_le_itf_de(const char *k, const char *itf, const char *def) {
    static char b[4][256]; static unsigned r; char *o = b[r++ & 3]; char kk[96];
    if (itf && *itf) { snprintf(kk, sizeof kk, "%s@%s", k, itf); if (est_cc_le(kk, o, sizeof b[0])) return o; }
    if (est_cc_le(k, o, sizeof b[0])) return o;
    return def;
}
static __attribute__((unused)) const char *conf_le_itf(const char *k, const char *def) { return conf_le_itf_de(k, est_interface(), def); }
static __attribute__((unused)) int conf_le_itf_int(const char *k, int def) { const char *v = conf_le_itf(k, NULL); return v ? atoi(v) : def; }
/* 1 se a interface tem valor próprio para k (k@itf no arquivo) */
static __attribute__((unused)) int conf_tem_itf(const char *k, const char *itf) {
    char kk[96], o[8]; snprintf(kk, sizeof kk, "%s@%s", k, itf); return est_cc_le(kk, o, sizeof o) != NULL;
}

/* ---- tema ---- */
typedef struct {
    const char *fundo1, *fundo2;      /* degradê da tela */
    const char *cartao, *cartao_ap;   /* cartão normal / apertado */
    const char *texto, *texto2;       /* texto principal / secundário */
    const char *barra, *barra_txt;    /* cabeçalhos */
    const char *lateral, *destaque;   /* coluna lateral / seleção e botões primários */
    const char *perigo, *ok;          /* fechar/remover; confirmar/ligado */
    const char *sombra;
    int escuro;
} Tema;
static const Tema TEMA_CLARO  = {"#e1edf7", "#c7dbef", "#ffffff", "#cfe0f2", "#1d3550", "#4a6178",
                                 "#1f3b57", "#ffffff", "#d5e2ef", "#2d6cdf", "#c0504d", "#2e9e5b", "#000000", 0};
static const Tema TEMA_ESCURO = {"#1a2532", "#0e151d", "#243445", "#31475e", "#e6eef6", "#9fb3c8",
                                 "#0b1219", "#e6eef6", "#16212c", "#3b82f6", "#d9534f", "#34b36b", "#000000", 1};
/* 23/12 (pedido do Alan, docs/34 §10): tema por interface. Na Clássica, todos os nossos apps ganham o estilo dela
   (barra azul-marinho, cartões brancos com contorno fino, cantos pequenos, azul mais sóbrio); na Retrô, o cinza/azul do
   IceWM (brisa-retro: C3C7CB / 0A3D6B), cantos quase retos e relevo de 1 px. A Completa (e a Sob Medida) ficam com o
   tema de sempre. Escolha no tema_carrega(), pela chave interface= (EST_INTERFACE= no ambiente: prévias e testes). */
/* 23/12 (C98, docs/34 §12) → 24/12 (F5, docs/36 §13): o estilo "Anos 90" (C98: superfície C0C0C0, relevo de 2 px,
   barra azul-marinho em degradê 000080 → 1084D0, cantos retos) saiu do código e virou DADO do pacote "Temas" da Loja:
   /usr/share/estacao/temas/anos90.tema (formato e leitura em est_tema_le, abaixo do EstMetricas). O relevo continua aqui,
   porque a Retrô usa. */
/* relevo 3D (Clássica): externo claro, interno claro, interno escuro, externo escuro */
typedef struct { const char *luz, *luz2, *sombra2, *sombra, *campo; } EstRelevo;
static const EstRelevo EST_REL_CLARO = {"#ffffff", "#dfdfdf", "#808080", "#0a0a0a", "#ffffff"};
static const EstRelevo EST_REL_ESCURO = {"#8c8c8c", "#5e5e5e", "#262626", "#0a0a0a", "#1e1e1e"};
static EstRelevo EST_REL;
/* métricas do tema (C98): os apps leem as medidas daqui em vez de constantes. EST_MET_PADRAO = os números de sempre
   (Completa, Sob Medida, Retrô: saem idênticas pixel a pixel); o "Anos 90" (pacote "Temas", F5) traz as suas no .tema. O desenho pode ficar
   menor, mas a ZONA de toque continua ≥ 44 px (est_zona_alvo). */
typedef struct {
    int lateral, lateral_ret;   /* largura da coluna lateral: paisagem (com rótulos) / retrato (só ícones) */
    int item_lat;               /* altura máxima do item da coluna lateral (zona contínua) */
    int ic_lat; double fonte_lat;   /* ícone e fonte do item da coluna lateral */
    int linha, linha_ret;       /* linha com controle (paisagem / retrato) */
    int linha_info;             /* linha de informação */
    int botao_h; double botao_f;    /* altura desenhada dos botões da linha; fator da largura */
    int margem, pad, espaco;    /* margem do conteúdo, recuo dentro do cartão, espaço depois de um grupo */
    int cab_h, cab_ic, cab_pad; /* cabeçalho de seção: altura total, ícone, recuo de cima */
    double titulo, desc, rotulo, sub, grupo;   /* fontes: título da seção, descrição, rótulo da linha, subtítulo, título do grupo */
    int grupo_h;                /* altura do título do grupo */
} EstMetricas;
static const EstMetricas EST_MET_PADRAO = {200, 66, 44, 26, 13.5, 58, 74, 40, 38, 1.0, 18, 14, 16, 68, 42, 10,
                                           19, 12, 14.5, 11.5, 11.5, 22};
static EstMetricas EST_M;
/* 24/12 (retorno do Alan, docs/34 §13): a Retrô usa o mesmo mecanismo do C98 (relevo de 2 px, botões, campos e caixas de
   marcar em relevo, métricas próprias) com as cores do tema "brisa-retro" do IceWM: face C3C7CB, título azul 0A3D6B
   liso (o IceWM não tem degradê), luz FFFFFF/DDE0E3, sombra 737880/1A1C21 (as do gera-tema-retro.py). */
static const Tema TEMA_RETRO = {"#c3c7cb", "#c3c7cb", "#c3c7cb", "#b3b8bd", "#101214", "#3e454c",
                                "#0a3d6b", "#ffffff", "#ffffff", "#0a3d6b", "#a33a35", "#1f7a3a", "#000000", 0};
static const Tema TEMA_RETRO_ESCURO = {"#2b3036", "#2b3036", "#3a4047", "#4a5159", "#e8eaec", "#aab1b8",
                                       "#0a3d6b", "#ffffff", "#262a2f", "#2f6aa3", "#ff7a70", "#5fd47a", "#000000", 1};
static const EstRelevo EST_REL_RETRO = {"#ffffff", "#dde0e3", "#737880", "#1a1c21", "#ffffff"};
static const EstRelevo EST_REL_RETRO_ESCURO = {"#6a727b", "#4a5159", "#1e2226", "#0a0b0d", "#1b1e22"};
/* métricas da Retrô: um meio-termo entre o padrão e a Clássica (fontes do IceWM: 13–15) */
static const EstMetricas EST_MET_RETRO = {184, 62, 44, 22, 13, 48, 64, 34, 34, 0.85, 12, 12, 12, 46, 30, 8,
                                          16, 11, 13.5, 11, 11.5, 20};
static Tema T;
/* estilo do desenho: 0 moderno (Completa), 1 clássico, 2 retrô. EST_RAIO multiplica todos os cantos (est_ret) */
static int EST_ESTILO; static double EST_RAIO = 1.0;
/* estilos com relevo 3D (C98): Clássica (1) e Retrô (2); o que muda entre elas está no tema, no EST_REL e no EST_M */
#define EST_98 (EST_ESTILO == 1 || EST_ESTILO == 2)
/* tamanho do texto global (Configurações → Tela; chave fonte=90|100|115|125, em %): aplicado no
   est_texto, então vale para todos os nossos apps, ao vivo (o tema é relido a cada redesenho) */
static double EST_FONTE = 1.0;
/* 24/12 (F1): estilo dos apps (estilo=auto|brisa|anos90|retro; auto = retro na Retrô e brisa nas outras: a Clássica
   VOLTOU ao visual Brisa das BETA 0.3–0.7, e o C98 ficou como o estilo opcional "anos90"); idioma e rotação da tela
   (para est_curto e est_faixa_baixo) vêm na mesma leitura. */
static char EST_ESTILO_NOME[12] = "brisa", EST_IDIOMA[8] = "pt", EST_ROTACAO[12] = "normal";
static const char *EST_ITFS[4] = {"classica", "completa", "sobmedida", "retro"};
static __attribute__((unused)) int est_itf_indice(const char *s) { for (int i = 0; i < 4; i++) if (s && !strcmp(s, EST_ITFS[i])) return i; return -1; }
/* tema, fonte, família, estilo e interface numa leitura só do estacao.conf (23/12: 1 abertura; 24/12: + @itf) */
/* ---- F5 (24/12, docs/36 §13/§21): estilos como dado (pacote "Temas" da Loja) ----
 * estilo=<nome> diferente de auto/brisa/retro → lê /usr/share/estacao/temas/<nome>.tema (ou na raiz da Loja; EST_TEMAS_DIR=
 * nos testes). Sem o arquivo (pacote não instalado), cai no auto (Brisa; na Retrô, Retrô), sem mexer na chave: reinstalou,
 * volta. O arquivo é lido só quando o estilo pede, e fica em cache (stat: mtime/inode/tamanho) entre um redesenho e outro.
 * Formato: chave=valor, "#" no começo = comentário. Partida = o tema Brisa (TEMA_CLARO/ESCURO, EST_REL_*, EST_MET_PADRAO);
 * o arquivo só troca o que traz:
 *   nome=…, nome_en=…            nome visível (Configurações → Aparência → Estilo)
 *   relevo=0|1                   1 = desenho com relevo 3D (EST_98: botões, campos, barra em degradê)
 *   raio=<n>                     fator dos cantos (EST_RAIO; < 0,05 = retos)
 *   barra_degrade=#rrggbb #rrggbb   degradê da barra de título no relevo (sem ela: barra lisa na cor "barra")
 *   claro.<cor>=#rrggbb, escuro.<cor>=…   cores do Tema (fundo1 fundo2 cartao cartao_ap texto texto2 barra barra_txt
 *                                lateral destaque perigo ok sombra)
 *   claro.relevo.<luz|luz2|sombra2|sombra|campo>=#rrggbb, escuro.relevo.…   cores do relevo
 *   m.<campo>=<número>           métricas (EstMetricas: lateral lateral_ret item_lat ic_lat fonte_lat linha linha_ret
 *                                linha_info botao_h botao_f margem pad espaco cab_h cab_ic cab_pad titulo desc rotulo sub
 *                                grupo grupo_h); número decimal com ponto, lido sem locale (78/100 = o mesmo double de 0.78) */
#include <stddef.h>
#include <dirent.h>
static const char *EST_DEG[2] = {NULL, NULL};   /* degradê da barra no relevo (NULL = lisa) */
static __attribute__((unused)) int est_tema_nome_ok(const char *n) {
    size_t k = 0; if (!n || !*n) return 0;
    for (; n[k]; k++) if (!((n[k] >= 'a' && n[k] <= 'z') || (n[k] >= '0' && n[k] <= '9') || n[k] == '_' || n[k] == '-')) return 0;
    return k < 12 && strcmp(n, "auto") && strcmp(n, "brisa") && strcmp(n, "retro");
}
/* caminho do <nome>.tema instalado; 0 se não há */
static __attribute__((unused)) int est_tema_arq(const char *nome, char *p, size_t n) {
    if (!est_tema_nome_ok(nome)) return 0;
    const char *e = getenv("EST_TEMAS_DIR");
    if (e && *e) { snprintf(p, n, "%s/%s.tema", e, nome); return access(p, R_OK) == 0; }   /* testes: só essa pasta */
    static const char *R[2] = {"/usr/share/estacao/temas/", "/mnt/sd/loja/raiz/usr/share/estacao/temas/"};
    for (int k = 0; k < 2; k++) { snprintf(p, n, "%s%s.tema", R[k], nome); if (!access(p, R_OK)) return 1; }
    return 0;
}
static double est_num(const char *s) {   /* decimal sem locale: mantissa inteira / 10^k (exato até 15 dígitos) */
    double sg = 1, m = 0, d = 1; if (*s == '-') { sg = -1; s++; }
    for (; *s >= '0' && *s <= '9'; s++) m = m * 10 + (*s - '0');
    if (*s == '.') for (s++; *s >= '0' && *s <= '9'; s++) { m = m * 10 + (*s - '0'); d *= 10; }
    return sg * (d > 1 ? m / d : m);
}
static int est_cor_ok(const char *v) {
    if (v[0] != '#' || strlen(v) != 7) return 0;
    for (int i = 1; i < 7; i++) if (!((v[i] >= '0' && v[i] <= '9') || (v[i] >= 'a' && v[i] <= 'f') || (v[i] >= 'A' && v[i] <= 'F'))) return 0;
    return 1;
}
static struct {
    char nome[12]; time_t mt; ino_t ino; off_t tam; int ok;
    char cor[2][13][8], rel[2][5][8], deg[2][8];   /* [claro/escuro] */
    Tema t[2]; EstRelevo r[2]; EstMetricas m; int relevo; double raio; int tem_deg;
} est_ta;
/* lê (ou reaproveita) o tema <nome>; 1 se ele está instalado e válido. Preenche est_ta. */
static __attribute__((unused)) int est_tema_le(const char *nome) {
    char p[200]; struct stat st;
    if (!est_tema_arq(nome, p, sizeof p) || stat(p, &st) != 0) { est_ta.ok = 0; est_ta.nome[0] = 0; return 0; }
    if (est_ta.ok && !strcmp(est_ta.nome, nome) && est_ta.mt == st.st_mtime && est_ta.ino == st.st_ino && est_ta.tam == st.st_size) return 1;
    FILE *f = fopen(p, "r"); if (!f) return 0;
    static const char *CN[13] = {"fundo1", "fundo2", "cartao", "cartao_ap", "texto", "texto2", "barra", "barra_txt", "lateral", "destaque", "perigo", "ok", "sombra"};
    static const char *RN[5] = {"luz", "luz2", "sombra2", "sombra", "campo"};
#define EST_MI(c) {#c, offsetof(EstMetricas, c), 0}
#define EST_MD(c) {#c, offsetof(EstMetricas, c), 1}
    static const struct { const char *n; size_t o; int dbl; } MN[22] = {EST_MI(lateral), EST_MI(lateral_ret), EST_MI(item_lat), EST_MI(ic_lat), EST_MD(fonte_lat),
        EST_MI(linha), EST_MI(linha_ret), EST_MI(linha_info), EST_MI(botao_h), EST_MD(botao_f), EST_MI(margem), EST_MI(pad), EST_MI(espaco),
        EST_MI(cab_h), EST_MI(cab_ic), EST_MI(cab_pad), EST_MD(titulo), EST_MD(desc), EST_MD(rotulo), EST_MD(sub), EST_MD(grupo), EST_MI(grupo_h)};
#undef EST_MI
#undef EST_MD
    memset(&est_ta, 0, sizeof est_ta);
    est_ta.t[0] = TEMA_CLARO; est_ta.t[1] = TEMA_ESCURO; est_ta.r[0] = EST_REL_CLARO; est_ta.r[1] = EST_REL_ESCURO; est_ta.m = EST_MET_PADRAO; est_ta.raio = 1.0;
    char l[160]; int chaves = 0;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; if (l[0] == '#') continue;
        char *eq = strchr(l, '='); if (!eq || eq == l) continue;
        *eq = 0; const char *k = l, *v = eq + 1; int lado = -1;
        if (!strncmp(k, "claro.", 6)) { lado = 0; k += 6; } else if (!strncmp(k, "escuro.", 7)) { lado = 1; k += 7; }
        if (lado >= 0 && !strncmp(k, "relevo.", 7)) {
            for (int i = 0; i < 5; i++) if (!strcmp(k + 7, RN[i]) && est_cor_ok(v)) { snprintf(est_ta.rel[lado][i], 8, "%s", v); chaves++; }
        } else if (lado >= 0) {
            for (int i = 0; i < 13; i++) if (!strcmp(k, CN[i]) && est_cor_ok(v)) { snprintf(est_ta.cor[lado][i], 8, "%s", v); chaves++; }
        } else if (!strncmp(k, "m.", 2)) {
            for (int i = 0; i < 22; i++) if (!strcmp(k + 2, MN[i].n)) {
                double x = est_num(v); char *b = (char *)&est_ta.m + MN[i].o;
                if (MN[i].dbl) *(double *)b = x; else *(int *)b = (int)x;
                chaves++; }
        } else if (!strcmp(k, "relevo")) { est_ta.relevo = atoi(v) ? 1 : 0; chaves++; }
        else if (!strcmp(k, "raio")) { est_ta.raio = est_num(v); chaves++; }
        else if (!strcmp(k, "barra_degrade")) {
            char a[8] = "", b[8] = ""; if (sscanf(v, "%7s %7s", a, b) == 2 && est_cor_ok(a) && est_cor_ok(b)) {
                snprintf(est_ta.deg[0], 8, "%s", a); snprintf(est_ta.deg[1], 8, "%s", b); est_ta.tem_deg = 1; chaves++; } }
    }
    fclose(f);
    if (!chaves) return 0;
    for (int lado = 0; lado < 2; lado++) {   /* as cores lidas apontam para os buffers do est_ta */
        const char **c = (const char **)&est_ta.t[lado];
        for (int i = 0; i < 13; i++) if (est_ta.cor[lado][i][0]) c[i] = est_ta.cor[lado][i];
        const char **r = (const char **)&est_ta.r[lado];
        for (int i = 0; i < 5; i++) if (est_ta.rel[lado][i][0]) r[i] = est_ta.rel[lado][i];
    }
    snprintf(est_ta.nome, sizeof est_ta.nome, "%s", nome); est_ta.mt = st.st_mtime; est_ta.ino = st.st_ino; est_ta.tam = st.st_size; est_ta.ok = 1;
    return 1;
}
/* nome visível do tema (nome= ou nome_<idioma>=); devolve o id se o arquivo não tem nome */
static __attribute__((unused)) const char *est_tema_titulo(const char *nome, const char *idioma, char *o, size_t n) {
    char p[200], l[160], ki[24]; FILE *f; snprintf(o, n, "%s", nome);
    if (!est_tema_arq(nome, p, sizeof p) || !(f = fopen(p, "r"))) return o;
    snprintf(ki, sizeof ki, "nome_%s=", idioma ? idioma : "pt"); int achou_i = 0;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (!strncmp(l, ki, strlen(ki)) && l[strlen(ki)]) { snprintf(o, n, "%s", l + strlen(ki)); achou_i = 1; }
        else if (!achou_i && !strncmp(l, "nome=", 5) && l[5]) snprintf(o, n, "%s", l + 5);
    }
    fclose(f); return o;
}
/* temas instalados (ids em ordem alfabética, sem repetir entre a imagem e a Loja); devolve quantos */
static __attribute__((unused)) int est_temas_lista(char ids[][12], int max) {
    int n = 0; const char *e = getenv("EST_TEMAS_DIR");
    const char *R[2] = {"/usr/share/estacao/temas", "/mnt/sd/loja/raiz/usr/share/estacao/temas"}; int nr = 2;
    if (e && *e) { R[0] = e; nr = 1; }
    for (int k = 0; k < nr; k++) {
        DIR *d = opendir(R[k]); struct dirent *de; if (!d) continue;
        while ((de = readdir(d)) && n < max) {
            size_t L = strlen(de->d_name); if (L < 6 || strcmp(de->d_name + L - 5, ".tema")) continue;
            char id[16]; snprintf(id, sizeof id, "%.*s", (int)(L - 5), de->d_name); if (!est_tema_nome_ok(id)) continue;
            int ja = 0; for (int i = 0; i < n; i++) if (!strcmp(ids[i], id)) ja = 1;
            if (!ja) snprintf(ids[n++], 12, "%s", id);
        }
        closedir(d);
    }
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && strcmp(ids[j - 1], ids[j]) > 0; j--) { char t[12]; memcpy(t, ids[j], 12); memcpy(ids[j], ids[j - 1], 12); memcpy(ids[j - 1], t, 12); }
    return n;
}
static __attribute__((unused)) void tema_carrega(void) {
    /* K: chaves com valor por interface; v[k][0] = sem sufixo, v[k][1+i] = @EST_ITFS[i] */
    static const char *K[4] = {"tema", "fonte", "fonte_familia", "estilo"};
    char l[320], v[4][5][24], itf[24] = "completa", rot[12] = "normal", idi[8] = "pt"; int tem[4][5];
    memset(tem, 0, sizeof tem);
    FILE *fp = fopen(est_conf_arq(), "r");
    if (fp) {
        while (fgets(l, sizeof l, fp)) {
            l[strcspn(l, "\r\n")] = 0;
            char *eq = strchr(l, '='); if (!eq || eq == l) continue;   /* linha sem "=" (arquivo corrompido): ignora */
            *eq = 0; const char *val = eq + 1; char *arr = strchr(l, '@'); int slot = 0;
            if (arr) { *arr = 0; int i = est_itf_indice(arr + 1); if (i < 0) continue; slot = 1 + i; }
            if (!slot && !strcmp(l, "interface")) { snprintf(itf, sizeof itf, "%s", val); continue; }
            if (!slot && !strcmp(l, "tela_rotacao")) { snprintf(rot, sizeof rot, "%s", val); continue; }
            if (!slot && !strcmp(l, "idioma")) { snprintf(idi, sizeof idi, "%s", val); continue; }
            for (int k = 0; k < 4; k++) if (!strcmp(l, K[k])) { snprintf(v[k][slot], sizeof v[k][slot], "%s", val); tem[k][slot] = 1; break; }
        }
        fclose(fp);
    }
    const char *ei = getenv("EST_INTERFACE"); if (ei && *ei) snprintf(itf, sizeof itf, "%s", ei);
    snprintf(EST_ITF, sizeof EST_ITF, "%s", itf); est_itf_lida = 1;
    snprintf(EST_ROTACAO, sizeof EST_ROTACAO, "%s", rot); snprintf(EST_IDIOMA, sizeof EST_IDIOMA, "%s", idi);
    int si = 1 + est_itf_indice(itf);   /* 0 = interface desconhecida: só o valor sem sufixo */
    const char *r[4]; static const char *PAD[4] = {"claro", "100", "sans", "auto"};
    for (int k = 0; k < 4; k++) r[k] = si > 0 && tem[k][si] ? v[k][si] : tem[k][0] ? v[k][0] : PAD[k];
    int escuro = !strcmp(r[0], "escuro"), f = atoi(r[1]);
    const char *es = r[3]; const char *ee = getenv("EST_ESTILO_CONF"); if (ee && *ee) es = ee;   /* testes */
    /* F5: estilo de arquivo (pacote "Temas"); sem o arquivo, o auto (migração: anos90 sem o pacote cai no Brisa) */
    int de_arq = strcmp(es, "brisa") && strcmp(es, "retro") && est_tema_le(es);
    if (!de_arq && strcmp(es, "brisa") && strcmp(es, "retro")) es = !strcmp(itf, "retro") ? "retro" : "brisa";
    snprintf(EST_ESTILO_NOME, sizeof EST_ESTILO_NOME, "%s", es);
    EST_M = EST_MET_PADRAO; EST_REL = escuro ? EST_REL_ESCURO : EST_REL_CLARO; EST_DEG[0] = EST_DEG[1] = NULL;
    if (de_arq) { T = est_ta.t[escuro]; EST_REL = est_ta.r[escuro]; EST_M = est_ta.m; EST_ESTILO = est_ta.relevo; EST_RAIO = est_ta.raio;
                  if (est_ta.tem_deg) { EST_DEG[0] = est_ta.deg[0]; EST_DEG[1] = est_ta.deg[1]; } }
    else if (!strcmp(es, "retro")) { T = escuro ? TEMA_RETRO_ESCURO : TEMA_RETRO; EST_ESTILO = 2; EST_RAIO = 0.01; EST_M = EST_MET_RETRO;
                                     EST_REL = escuro ? EST_REL_RETRO_ESCURO : EST_REL_RETRO; }
    else { T = escuro ? TEMA_ESCURO : TEMA_CLARO; EST_ESTILO = 0; EST_RAIO = 1.0; }
    if (f < 80 || f > 140) f = 100;
    EST_FONTE = f / 100.0;
    /* métricas acompanham o texto acima de 100% (abaixo ficam: o alvo de toque não encolhe) */
    if (EST_FONTE > 1.0) {
        double e = EST_FONTE;
        EST_M.linha = (int)(EST_M.linha * e + 0.5); EST_M.linha_ret = (int)(EST_M.linha_ret * e + 0.5);
        EST_M.linha_info = (int)(EST_M.linha_info * e + 0.5); EST_M.cab_h = (int)(EST_M.cab_h * e + 0.5);
        EST_M.grupo_h = (int)(EST_M.grupo_h * e + 0.5); EST_M.botao_h = (int)(EST_M.botao_h * e + 0.5);
    }
    int fi = est_fonte_indice(r[2]); if (!est_fonte_instalada(fi)) fi = 0;
    snprintf(EST_FACE, sizeof EST_FACE, "%s", EST_FONTES[fi].face);
}

/* ---- desenho ---- */
static __attribute__((unused)) void est_cor(cairo_t *c, const char *s, double a) {
    /* 08/12: cor nula (tema ainda não carregado) derrubava o lançador no boot com SIGSEGV → cinza neutro */
    unsigned v = (s && s[0] == '#') ? strtoul(s + 1, NULL, 16) : 0x808080;
    cairo_set_source_rgba(c, ((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a);
}
static __attribute__((unused)) void est_ret(cairo_t *c, double x, double y, double w, double h, double r) {
    if (EST_RAIO < 0.05) { cairo_rectangle(c, x, y, w, h); return; }   /* Clássica (C98): cantos retos */
    if (EST_RAIO != 1.0) { r *= EST_RAIO; double m = (w < h ? w : h) / 2; if (r > m) r = m; if (r < 0.5) r = 0.5; }
    cairo_new_sub_path(c);
    cairo_arc(c, x + w - r, y + r, r, -M_PI / 2, 0); cairo_arc(c, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(c, x + r, y + h - r, r, M_PI / 2, M_PI); cairo_arc(c, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(c);
}
static __attribute__((unused)) void est_fundo(cairo_t *c, int w, int h) {
    if (EST_98) { est_cor(c, T.fundo1, 1); cairo_paint(c); return; }   /* C98/Retrô: superfície lisa (sem degradê) */
    unsigned a = strtoul(T.fundo1 + 1, NULL, 16), b = strtoul(T.fundo2 + 1, NULL, 16);
    cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, h);
    cairo_pattern_add_color_stop_rgb(g, 0, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0);
    cairo_pattern_add_color_stop_rgb(g, 1, ((b >> 16) & 255) / 255.0, ((b >> 8) & 255) / 255.0, (b & 255) / 255.0);
    cairo_set_source(c, g); cairo_paint(c); cairo_pattern_destroy(g); (void)w;
}
/* relevo de 1 px (Retrô): claro em cima/à esquerda, escuro embaixo/à direita (afundado = invertido) */
static __attribute__((unused)) void est_relevo(cairo_t *c, double x, double y, double w, double h, int afundado) {
    cairo_new_path(c); cairo_set_line_width(c, 1);
    est_cor(c, afundado ? "#5d646b" : "#ffffff", T.escuro ? 0.35 : 0.9);
    cairo_move_to(c, x + 0.5, y + h - 0.5); cairo_line_to(c, x + 0.5, y + 0.5); cairo_line_to(c, x + w - 0.5, y + 0.5); cairo_stroke(c);
    est_cor(c, afundado ? "#ffffff" : "#5d646b", T.escuro ? 0.6 : 0.9);
    cairo_move_to(c, x + w - 0.5, y + 0.5); cairo_line_to(c, x + w - 0.5, y + h - 0.5); cairo_line_to(c, x + 0.5, y + h - 0.5); cairo_stroke(c);
}
/* relevo 3D de 2 px (Clássica, C98), em pixels inteiros (nítido). modo: 0 elevado (botão, placa), 1 apertado (botão
   afundado), 2 campo (caixa de texto/lista: branco afundado), 3 moldura gravada (grupo) */
static __attribute__((unused)) void est_relevo3d(cairo_t *c, double x, double y, double w, double h, int modo) {
    x = floor(x + 0.5); y = floor(y + 0.5); w = floor(w + 0.5); h = floor(h + 0.5);
    if (w < 4 || h < 4) return;
    const char *q[4];   /* externo cima/esq, externo baixo/dir, interno cima/esq, interno baixo/dir */
    if (modo == 1)      { q[0] = EST_REL.sombra;  q[1] = EST_REL.luz; q[2] = EST_REL.sombra2; q[3] = EST_REL.luz2; }
    else if (modo == 2) { q[0] = EST_REL.sombra2; q[1] = EST_REL.luz; q[2] = EST_REL.sombra;  q[3] = EST_REL.luz2; }
    else if (modo == 3) { q[0] = EST_REL.sombra2; q[1] = EST_REL.luz; q[2] = EST_REL.luz;     q[3] = EST_REL.sombra2; }
    else                { q[0] = EST_REL.luz;     q[1] = EST_REL.sombra; q[2] = EST_REL.luz2; q[3] = EST_REL.sombra2; }
    cairo_new_path(c);
    for (int k = 0; k < 2; k++) {
        double a = x + k, b = y + k, l = w - 2 * k, m = h - 2 * k;
        est_cor(c, q[2 * k], 1); cairo_rectangle(c, a, b, l - 1, 1); cairo_rectangle(c, a, b, 1, m - 1); cairo_fill(c);
        est_cor(c, q[2 * k + 1], 1); cairo_rectangle(c, a, b + m - 1, l, 1); cairo_rectangle(c, a + l - 1, b, 1, m); cairo_fill(c);
    }
}
/* cor do rótulo de um botão no estilo C98 (face cinza): a cor do app vira cor do texto; cinzas/claras viram o texto
   do tema (legível sobre o cinza) */
static __attribute__((unused)) const char *est_98_txt(const char *cor) {
    unsigned v = (cor && cor[0] == '#') ? strtoul(cor + 1, NULL, 16) : 0x808080;
    int r = (v >> 16) & 255, g = (v >> 8) & 255, b = v & 255, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    double l = (0.299 * r + 0.587 * g + 0.114 * b) / 255;
    if (mx - mn < 48 || (!T.escuro && l > 0.62) || (T.escuro && l < 0.38)) return T.texto;
    return cor;
}
/* botão C98: face do tema, relevo (afunda com apertado), botão principal (destaque/ok) com moldura preta */
static __attribute__((unused)) void est_botao98(cairo_t *c, double x, double y, double w, double h, const char *rot, const char *cor, double tam, int negrito, int apertado) {
    x = floor(x + 0.5); y = floor(y + 0.5); w = floor(w + 0.5); h = floor(h + 0.5);
    int principal = cor && (!strcmp(cor, T.destaque) || !strcmp(cor, T.ok));
    est_cor(c, T.cartao, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c);
    if (principal) {   /* moldura preta de 1 px do botão principal */
        est_cor(c, EST_REL.sombra, 1); cairo_rectangle(c, x, y, w, 1); cairo_rectangle(c, x, y + h - 1, w, 1);
        cairo_rectangle(c, x, y, 1, h); cairo_rectangle(c, x + w - 1, y, 1, h); cairo_fill(c);
        est_relevo3d(c, x + 1, y + 1, w - 2, h - 2, apertado);
    }
    else est_relevo3d(c, x, y, w, h, apertado);
    double d = apertado ? 1 : 0;
    est_cor(c, est_98_txt(cor), 1);
    cairo_select_font_face(c, EST_FACE, 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    {   /* mesmo corte de tamanho do est_texto */
        double t = tam * EST_FONTE; cairo_set_font_size(c, t); cairo_text_extents_t te; cairo_text_extents(c, rot, &te);
        while (te.x_advance > w - 12 && t > 8) { t -= 0.5; cairo_set_font_size(c, t); cairo_text_extents(c, rot, &te); }
        cairo_move_to(c, floor(x + (w - te.x_advance) / 2 + d), floor(y + h / 2 + t * 0.36 + d + 0.5)); cairo_show_text(c, rot); cairo_new_path(c);
    }
}
static __attribute__((unused)) void est_cartao(cairo_t *c, double x, double y, double w, double h, int apertado) {
    if (EST_98) {   /* Clássica C98: placa cinza com relevo de 2 px (apertada = afundada) */
        est_cor(c, apertado ? T.cartao_ap : T.cartao, 1); cairo_rectangle(c, floor(x + 0.5), floor(y + 0.5), floor(w + 0.5), floor(h + 0.5)); cairo_fill(c);
        est_relevo3d(c, x, y, w, h, apertado ? 1 : 0);
        return;
    }
    est_cor(c, T.sombra, T.escuro ? 0.35 : 0.09); est_ret(c, x + 1, y + 3, w, h, 14); cairo_fill(c);
    est_cor(c, apertado ? T.cartao_ap : T.cartao, 1); est_ret(c, x, y, w, h, 14); cairo_fill(c);
}
/* ---- registro de texto para o texto-teste (F1, docs/36 §8.6): EST_TEXTO_LOG=<arq>; sem a variável, custo zero ----
 * Linha: "t <x> <y> <w> <h> <cortou> <abreviou> <tam> <piso> <texto>" (caixa em coordenadas de usuário: topo = y − 0,8 tam).
 * cortou = "…" ou encolheu abaixo do piso; abreviou = usou o curtos.txt. EST_TEXTO_CORTES conta os cortes. */
static FILE *est_tlog_f; static int est_tlog_ok = -1; static int EST_TEXTO_CORTES;
static __attribute__((unused)) void est_tlog(cairo_t *c, const char *s, double x0, double base, double w, double tam, int cortou, int abreviou, double piso) {
    if (cortou) EST_TEXTO_CORTES++;
    if (est_tlog_ok < 0) { const char *e = getenv("EST_TEXTO_LOG"); est_tlog_ok = e && *e && (est_tlog_f = fopen(e, "a")) != NULL; }
    if (!est_tlog_ok || !s || !*s) return;
    double ux = x0, uy = base - tam * 0.8; cairo_user_to_device(c, &ux, &uy);   /* em pixels da superfície */
    fprintf(est_tlog_f, "t %.0f %.0f %.0f %.0f %d %d %.1f %.1f %s\n", ux, uy, w, tam * 1.05, cortou, abreviou, tam, piso, s);
    fflush(est_tlog_f);
}
/* F6 (24/12, docs/36 §18): app migrado põe EST_TEXTO_RESPONSIVO = 1 no início do main. Aí todo est_texto COM limite
   (maxw > 0) — e com ele est_botao, est_pilula, est_cabecalho, est_faixa — vira est_rotulo: inteiro → curta 1 → curta 2 →
   encolhe até o piso (0,85×) → "…". Quando o texto cabe, o desenho é o mesmo pixel a pixel. Sem o 1 (padrão), nada muda.
   Texto que deve só encolher (relógio grande, número): zere a variável em volta da chamada. */
static int EST_TEXTO_RESPONSIVO;
static __attribute__((unused)) double est_rotulo(cairo_t *c, const char *s, double x, double y, double maxw, double tam, int negrito, int alinh);
/* texto; alinh: 0 esquerda, 1 centro, 2 direita; reduz a fonte até caber em maxw (0 = sem limite) */
static __attribute__((unused)) double est_texto(cairo_t *c, const char *s, double x, double y, double tam, int negrito, int alinh, double maxw) {
    if (EST_TEXTO_RESPONSIVO && maxw > 0) return est_rotulo(c, s, x, y, maxw, tam, negrito, alinh);
    tam *= EST_FONTE; double tam0 = tam;
    cairo_select_font_face(c, EST_FACE, 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(c, tam); cairo_text_extents_t te; cairo_text_extents(c, s, &te);
    while (maxw > 0 && te.x_advance > maxw && tam > 8) { tam -= 0.5; cairo_set_font_size(c, tam); cairo_text_extents(c, s, &te); }
    double x0 = alinh == 1 ? x - te.x_advance / 2 : alinh == 2 ? x - te.x_advance : x;
    if (est_tlog_ok) { double piso = tam0 * 0.85 < 9 ? 9 : tam0 * 0.85; est_tlog(c, s, x0, y, te.x_advance, tam, tam < piso - 0.01 && tam < tam0, 0, piso); }
    /* 23/12: sem o new_path, o ponto corrente que o show_text deixa no fim do texto virava um RISCO até o próximo
       cairo_arc (bolinhas do PIN no bloqueio-tela). Vale para todos os apps. */
    cairo_move_to(c, x0, y); cairo_show_text(c, s); cairo_new_path(c); return te.x_advance;
}
/* botão arredondado com rótulo centralizado */
static __attribute__((unused)) void est_botao(cairo_t *c, double x, double y, double w, double h, const char *rot, const char *cor, double tam) {
    if (EST_98) { est_botao98(c, x, y, w, h, rot, cor, tam, 1, 0); return; }
    est_cor(c, cor, 1); est_ret(c, x, y, w, h, 12); cairo_fill(c);
    est_cor(c, "#ffffff", 1); est_texto(c, rot, x + w / 2, y + h / 2 + tam * 0.36, tam, 1, 1, w - 10);
}
/* cabeçalho padrão com título e botão ✕ (área de toque: x > w-72) */
/* barra de título com relevo: degradê do tema (Anos 90: 000080 → 1084D0; um padrão linear por desenho: barato) */
static __attribute__((unused)) void est_barra98(cairo_t *c, double x, double y, double w, double h) {
    if (EST_ESTILO == 2) { est_cor(c, T.barra, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c); return; }   /* Retrô: azul liso do IceWM */
    if (!EST_DEG[0]) { est_cor(c, T.barra, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c); return; }   /* tema sem degradê */
    unsigned a = strtoul(EST_DEG[0] + 1, NULL, 16), b = strtoul(EST_DEG[1] + 1, NULL, 16);   /* F5: do .tema (Anos 90: 000080 → 1084D0) */
    cairo_pattern_t *g = cairo_pattern_create_linear(x, 0, x + w, 0);
    cairo_pattern_add_color_stop_rgb(g, 0, ((a >> 16) & 255) / 255.0, ((a >> 8) & 255) / 255.0, (a & 255) / 255.0);
    cairo_pattern_add_color_stop_rgb(g, 1, ((b >> 16) & 255) / 255.0, ((b >> 8) & 255) / 255.0, (b & 255) / 255.0);
    cairo_set_source(c, g); cairo_rectangle(c, x, y, w, h); cairo_fill(c); cairo_pattern_destroy(g);
}
static __attribute__((unused)) void est_cabecalho(cairo_t *c, int w, const char *titulo, int alt) {
    if (EST_98) {   /* C98: barra em degradê, título branco, ✕ cinza em relevo (mesma zona: x > w-72) */
        est_barra98(c, 0, 0, w, alt);
        est_cor(c, T.barra_txt, 1); est_texto(c, titulo, 12, alt / 2.0 + 6, 15, 1, 0, w - 90);
        double bw = 40, bh = alt - 12 < 34 ? alt - 12 : 34, bx = w - bw - 8, by = (alt - bh) / 2.0;
        est_cor(c, T.cartao, 1); cairo_rectangle(c, floor(bx), floor(by), bw, floor(bh)); cairo_fill(c); est_relevo3d(c, bx, by, bw, bh, 0);
        est_cor(c, T.texto, 1); cairo_set_line_width(c, 2.5); cairo_set_line_cap(c, CAIRO_LINE_CAP_SQUARE);
        double cx = floor(bx + bw / 2) + 0.5, cy = floor(by + bh / 2) + 0.5;
        cairo_move_to(c, cx - 6, cy - 6); cairo_line_to(c, cx + 6, cy + 6); cairo_move_to(c, cx + 6, cy - 6); cairo_line_to(c, cx - 6, cy + 6); cairo_stroke(c);
        return;
    }
    est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, w, alt); cairo_fill(c);
    est_cor(c, T.barra_txt, 1); est_texto(c, titulo, 18, alt / 2.0 + 7, 19, 1, 0, w - 110);
    est_cor(c, T.perigo, 1); est_ret(c, w - 60, (alt - 36) / 2.0, 52, 36, 10); cairo_fill(c);
    est_cor(c, "#ffffff", 1); cairo_set_line_width(c, 3); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
    double cx = w - 34, cy = alt / 2.0;
    cairo_move_to(c, cx - 8, cy - 8); cairo_line_to(c, cx + 8, cy + 8); cairo_move_to(c, cx + 8, cy - 8); cairo_line_to(c, cx - 8, cy + 8); cairo_stroke(c);
}
/* faixa de ferramentas sem título/✕ (apps normais: o título e o ✕ ficam na barra do Matchbox) */
static __attribute__((unused)) void est_faixa(cairo_t *c, int w, const char *txt, int alt) {
    if (EST_98) est_barra98(c, 0, 0, w, alt); else { est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, w, alt); cairo_fill(c); }
    if (txt && *txt) { est_cor(c, T.barra_txt, 1); est_texto(c, txt, 14, alt / 2.0 + 6, 14, 1, 0, w - 28); }
}
/* ---- ícones vetoriais (08/12): mesma linguagem visual da Loja 3.0 em todos os apps ----
 * est_glifo(cr, nome, cx, cy, tam, cor, alfa): glifo de traço centrado em (cx, cy), caixa ~tam px.
 * Nomes: estrela grade globo documento play controle joystick chave codigo pulso escudo engrenagem pontos sol som
 *        wifi teclado relogio chip setas check sacola imagem energia lua mao sino cronometro ampulheta calendario casa pasta pendrive nuvem */
static __attribute__((unused)) void est_glifo(cairo_t *c, const char *n, double cx, double cy, double tam, const char *cor, double alfa) {
    cairo_save(c); cairo_new_path(c); cairo_translate(c, cx, cy); cairo_scale(c, tam / 24.0, tam / 24.0);
    est_cor(c, cor, alfa); cairo_set_line_width(c, 2.2); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);
#define EQ(x) (!strcmp(n, x))
    if (EQ("estrela")) {
        for (int i = 0; i < 10; i++) { double a = -M_PI / 2 + i * M_PI / 5, r = i % 2 ? 4.6 : 10.5;
            if (i) cairo_line_to(c, r * cos(a), r * sin(a)); else cairo_move_to(c, r * cos(a), r * sin(a)); }
        cairo_close_path(c); cairo_fill(c);
    } else if (EQ("grade")) {
        for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { est_ret(c, -9 + j * 10, -9 + i * 10, 8, 8, 2); cairo_fill(c); }
    } else if (EQ("globo")) {
        cairo_arc(c, 0, 0, 9.5, 0, 2 * M_PI); cairo_stroke(c);
        cairo_save(c); cairo_scale(c, 0.45, 1); cairo_arc(c, 0, 0, 9.5, 0, 2 * M_PI); cairo_restore(c); cairo_stroke(c);
        cairo_move_to(c, -9.5, 0); cairo_line_to(c, 9.5, 0); cairo_move_to(c, -8, -4.5); cairo_line_to(c, 8, -4.5);
        cairo_move_to(c, -8, 4.5); cairo_line_to(c, 8, 4.5); cairo_stroke(c);
    } else if (EQ("documento")) {
        est_ret(c, -7.5, -10, 15, 20, 2.5); cairo_stroke(c);
        for (int i = 0; i < 3; i++) { cairo_move_to(c, -3.5, -4 + i * 4.5); cairo_line_to(c, i == 2 ? 1 : 3.5, -4 + i * 4.5); } cairo_stroke(c);
    } else if (EQ("play")) {
        cairo_arc(c, 0, 0, 10, 0, 2 * M_PI); cairo_stroke(c);
        cairo_move_to(c, -3, -5.5); cairo_line_to(c, 6, 0); cairo_line_to(c, -3, 5.5); cairo_close_path(c); cairo_fill(c);
    } else if (EQ("controle")) {
        est_ret(c, -11.5, -6.5, 23, 13, 6.5); cairo_stroke(c);
        cairo_move_to(c, -8.5, 0); cairo_line_to(c, -3.5, 0); cairo_move_to(c, -6, -2.5); cairo_line_to(c, -6, 2.5); cairo_stroke(c);
        cairo_arc(c, 4, 1.5, 1.6, 0, 2 * M_PI); cairo_fill(c); cairo_arc(c, 7.5, -1.5, 1.6, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("joystick")) {
        est_ret(c, -9, 4, 18, 6.5, 2.5); cairo_stroke(c);
        cairo_move_to(c, 0, 4); cairo_line_to(c, 0, -4); cairo_stroke(c); cairo_arc(c, 0, -6.5, 3.8, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("chave")) {
        cairo_set_line_width(c, 3.4); cairo_move_to(c, -8, 8); cairo_line_to(c, 2, -2); cairo_stroke(c);
        cairo_set_line_width(c, 2.2); cairo_arc(c, 4.5, -4.5, 5, M_PI * 0.05, M_PI * 1.45); cairo_stroke(c);
    } else if (EQ("codigo")) {
        cairo_move_to(c, -5, -6); cairo_line_to(c, -11, 0); cairo_line_to(c, -5, 6);
        cairo_move_to(c, 5, -6); cairo_line_to(c, 11, 0); cairo_line_to(c, 5, 6);
        cairo_move_to(c, 2, -9); cairo_line_to(c, -2, 9); cairo_stroke(c);
    } else if (EQ("pulso")) {
        cairo_move_to(c, -11, 1); cairo_line_to(c, -5.5, 1); cairo_line_to(c, -2.5, -8); cairo_line_to(c, 2, 8);
        cairo_line_to(c, 5, 1); cairo_line_to(c, 11, 1); cairo_stroke(c);
    } else if (EQ("escudo")) {
        cairo_move_to(c, 0, -10.5); cairo_curve_to(c, 3, -8, 6, -7.5, 9, -7.5); cairo_line_to(c, 9, 0);
        cairo_curve_to(c, 9, 5, 5, 8.5, 0, 10.5); cairo_curve_to(c, -5, 8.5, -9, 5, -9, 0); cairo_line_to(c, -9, -7.5);
        cairo_curve_to(c, -6, -7.5, -3, -8, 0, -10.5); cairo_close_path(c); cairo_stroke(c);
        cairo_move_to(c, -4, 0); cairo_line_to(c, -1, 3); cairo_line_to(c, 4.5, -3); cairo_stroke(c);
    } else if (EQ("engrenagem")) {
        for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 7 * cos(a), 7 * sin(a)); cairo_line_to(c, 10.5 * cos(a), 10.5 * sin(a)); }
        cairo_set_line_width(c, 3); cairo_stroke(c); cairo_set_line_width(c, 2.2);
        cairo_arc(c, 0, 0, 6.8, 0, 2 * M_PI); cairo_stroke(c); cairo_arc(c, 0, 0, 2.6, 0, 2 * M_PI); cairo_stroke(c);
    } else if (EQ("pontos")) {
        for (int i = -1; i <= 1; i++) { cairo_arc(c, i * 7, 0, 2.4, 0, 2 * M_PI); cairo_fill(c); }
    } else if (EQ("sol")) {
        cairo_arc(c, 0, 0, 5, 0, 2 * M_PI); cairo_stroke(c);
        for (int i = 0; i < 8; i++) { double a = i * M_PI / 4; cairo_move_to(c, 8 * cos(a), 8 * sin(a)); cairo_line_to(c, 10.8 * cos(a), 10.8 * sin(a)); }
        cairo_stroke(c);
    } else if (EQ("som")) {
        cairo_move_to(c, -10, -4); cairo_line_to(c, -5, -4); cairo_line_to(c, 1, -9); cairo_line_to(c, 1, 9); cairo_line_to(c, -5, 4);
        cairo_line_to(c, -10, 4); cairo_close_path(c); cairo_fill(c);
        for (int i = 1; i <= 2; i++) { cairo_new_sub_path(c); cairo_arc(c, 1, 0, 4.5 * i, -M_PI / 3.5, M_PI / 3.5); cairo_stroke(c); }
    } else if (EQ("wifi")) {
        for (int i = 1; i <= 3; i++) { cairo_new_sub_path(c); cairo_arc(c, 0, 8, 5.5 * i, -M_PI * 0.78, -M_PI * 0.22); cairo_stroke(c); }
        cairo_arc(c, 0, 8, 1.9, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("teclado")) {
        est_ret(c, -11, -7, 22, 14, 2.5); cairo_stroke(c);
        for (int i = 0; i < 4; i++) { cairo_rectangle(c, -7.5 + i * 4.5, -3.5, 2.5, 2.5); cairo_fill(c); }
        cairo_rectangle(c, -5, 2, 10, 2); cairo_fill(c);
    } else if (EQ("mao")) {   /* toque: dedo indicador */
        cairo_move_to(c, -2, 9); cairo_line_to(c, -6, 2); cairo_curve_to(c, -7, 0, -4.5, -1, -3.5, 1); cairo_line_to(c, -2, 3);
        cairo_line_to(c, -2, -8); cairo_curve_to(c, -2, -10.5, 2, -10.5, 2, -8); cairo_line_to(c, 2, -1);
        cairo_curve_to(c, 7, -1, 8, 0, 8, 3); cairo_line_to(c, 7, 9); cairo_stroke(c);
    } else if (EQ("relogio")) {
        cairo_arc(c, 0, 0, 10, 0, 2 * M_PI); cairo_stroke(c);
        cairo_move_to(c, 0, -6); cairo_line_to(c, 0, 0); cairo_line_to(c, 4.5, 3); cairo_stroke(c);
    } else if (EQ("chip")) {
        est_ret(c, -7, -7, 14, 14, 2); cairo_stroke(c); est_ret(c, -3, -3, 6, 6, 1); cairo_fill(c);
        for (int i = -1; i <= 1; i++) {
            cairo_move_to(c, i * 4, -7); cairo_line_to(c, i * 4, -10.5); cairo_move_to(c, i * 4, 7); cairo_line_to(c, i * 4, 10.5);
            cairo_move_to(c, -7, i * 4); cairo_line_to(c, -10.5, i * 4); cairo_move_to(c, 7, i * 4); cairo_line_to(c, 10.5, i * 4);
        }
        cairo_stroke(c);
    } else if (EQ("setas")) {
        cairo_arc(c, 0, 0, 8.5, -M_PI * 0.15, M_PI * 1.25); cairo_stroke(c);
        double ex = 8.5 * cos(-M_PI * 0.15), ey = 8.5 * sin(-M_PI * 0.15);
        cairo_move_to(c, ex - 5.5, ey - 2); cairo_line_to(c, ex + 0.5, ey + 3.5); cairo_line_to(c, ex + 4, ey - 4.5); cairo_stroke(c);
    } else if (EQ("check")) {
        cairo_set_line_width(c, 2.8); cairo_move_to(c, -8, 0); cairo_line_to(c, -2, 6); cairo_line_to(c, 8.5, -6); cairo_stroke(c);
    } else if (EQ("sacola")) {
        est_ret(c, -9, -3, 18, 13, 3); cairo_stroke(c); cairo_arc(c, 0, -3, 5, M_PI, 2 * M_PI); cairo_stroke(c);
    } else if (EQ("imagem")) {
        est_ret(c, -11, -8, 22, 16, 2.5); cairo_stroke(c); cairo_arc(c, 4.5, -3, 2, 0, 2 * M_PI); cairo_fill(c);
        cairo_move_to(c, -9, 6); cairo_line_to(c, -3, -1); cairo_line_to(c, 2, 4); cairo_line_to(c, 5, 2); cairo_line_to(c, 9, 6); cairo_stroke(c);
    } else if (EQ("energia")) {
        cairo_arc(c, 0, 1, 9, -M_PI * 0.32, M_PI * 1.32); cairo_stroke(c); cairo_move_to(c, 0, -10); cairo_line_to(c, 0, 0); cairo_stroke(c);
    } else if (EQ("sino")) {
        cairo_move_to(c, -8.5, 5.5); cairo_line_to(c, -6.5, 3); cairo_curve_to(c, -6.5, -3.5, -4.5, -8.5, 0, -8.5);
        cairo_curve_to(c, 4.5, -8.5, 6.5, -3.5, 6.5, 3); cairo_line_to(c, 8.5, 5.5); cairo_close_path(c); cairo_stroke(c);
        cairo_move_to(c, 0, -8.5); cairo_line_to(c, 0, -10.5); cairo_stroke(c); cairo_arc(c, 0, 8.5, 2.3, 0, 2 * M_PI); cairo_fill(c);
    } else if (EQ("cronometro")) {
        cairo_arc(c, 0, 2, 8.5, 0, 2 * M_PI); cairo_stroke(c); est_ret(c, -2.5, -11, 5, 3, 1); cairo_fill(c);
        cairo_move_to(c, 0, -8); cairo_line_to(c, 0, -6.5); cairo_move_to(c, 6.5, -5); cairo_line_to(c, 8.5, -7);
        cairo_move_to(c, 0, 2); cairo_line_to(c, 3.5, -2.5); cairo_stroke(c);
    } else if (EQ("ampulheta")) {
        cairo_move_to(c, -7.5, -10.5); cairo_line_to(c, 7.5, -10.5); cairo_move_to(c, -7.5, 10.5); cairo_line_to(c, 7.5, 10.5);
        cairo_move_to(c, -5.5, -10.5); cairo_line_to(c, 0, 0); cairo_line_to(c, -5.5, 10.5);
        cairo_move_to(c, 5.5, -10.5); cairo_line_to(c, 0, 0); cairo_line_to(c, 5.5, 10.5); cairo_stroke(c);
        cairo_move_to(c, -3.5, 9); cairo_line_to(c, 3.5, 9); cairo_line_to(c, 0, 4.5); cairo_close_path(c); cairo_fill(c);
    } else if (EQ("calendario")) {
        est_ret(c, -10, -8, 20, 18, 3); cairo_stroke(c); cairo_rectangle(c, -10, -8, 20, 5); cairo_fill(c);
        cairo_move_to(c, -5, -11); cairo_line_to(c, -5, -6); cairo_move_to(c, 5, -11); cairo_line_to(c, 5, -6); cairo_stroke(c);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) { cairo_arc(c, -5 + i * 5, 1.5 + j * 4.5, 1.2, 0, 2 * M_PI); cairo_fill(c); }
    } else if (EQ("casa")) {
        cairo_move_to(c, -10, -1); cairo_line_to(c, 0, -10); cairo_line_to(c, 10, -1); cairo_stroke(c);
        cairo_move_to(c, -7, -3); cairo_line_to(c, -7, 9); cairo_line_to(c, 7, 9); cairo_line_to(c, 7, -3); cairo_stroke(c);
        est_ret(c, -2.5, 2, 5, 7, 1); cairo_fill(c);
    } else if (EQ("pasta")) {
        cairo_move_to(c, -10, -7); cairo_line_to(c, -3, -7); cairo_line_to(c, -1, -4); cairo_line_to(c, 10, -4);
        cairo_line_to(c, 10, 8); cairo_line_to(c, -10, 8); cairo_close_path(c); cairo_stroke(c);
    } else if (EQ("pendrive")) {
        est_ret(c, -5, -4, 10, 14, 2); cairo_stroke(c); cairo_rectangle(c, -3, -10, 6, 6); cairo_stroke(c);
        cairo_rectangle(c, -1.8, -8.5, 1.2, 1.6); cairo_rectangle(c, 0.6, -8.5, 1.2, 1.6); cairo_fill(c);
    } else if (EQ("nuvem")) {
        cairo_new_path(c); cairo_arc(c, -4, 2, 5, M_PI * 0.5, M_PI * 1.5); cairo_arc(c, 1, -3, 6, M_PI * 1.1, M_PI * 1.95);
        cairo_arc(c, 6, 2.5, 4.5, M_PI * 1.5, M_PI * 0.5); cairo_close_path(c); cairo_stroke(c);
    } else if (EQ("lua")) {
        cairo_arc(c, 0, 0, 9.5, 0, 2 * M_PI); cairo_fill(c);
        cairo_set_operator(c, CAIRO_OPERATOR_CLEAR); cairo_arc(c, 5.5, -4.5, 8, 0, 2 * M_PI); cairo_fill(c); cairo_set_operator(c, CAIRO_OPERATOR_OVER);
    }
#undef EQ
    cairo_restore(c);
}
/* item da coluna lateral (Loja 3.0): realce, quadrado colorido com o glifo, rótulo e contador em pílula
   (cont < 0: sem contador; destaca: contador verde, ex.: atualizações) */
/* ---- categorias (19/12): mesmo glifo e cor do menu iniciar (CATS/CAT_ICO/CAT_COR do menu-iniciar.c) para a Loja e
 * quem mais mostrar categorias. est_categoria(nome, &glifo, &cor) devolve 1 se conhece a categoria (chave em português). */
static __attribute__((unused)) int est_categoria(const char *nome, const char **glifo, const char **cor) {
    static const char *t[][3] = {{"Favoritos", "estrela", "#e0a32e"}, {"Todos", "grade", "#2d6cdf"}, {"Internet", "globo", "#3aa0d8"},
        {"Escritório", "documento", "#2f7fd0"}, {"Multimídia", "play", "#d94f8a"}, {"Jogos", "controle", "#8b5cf6"},
        {"Emuladores", "joystick", "#e07a2e"}, {"Utilitários", "chave", "#16a394"}, {"Desenvolvimento", "codigo", "#6b7bd6"},
        {"Diagnóstico", "pulso", "#b5523b"}, {"Segurança", "escudo", "#4f9a2f"}, {"Sistema", "engrenagem", "#5b7894"},
        {"Outros", "pontos", "#8a9bb0"}};
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(nome, t[i][0])) { *glifo = t[i][1]; *cor = t[i][2]; return 1; }
    *glifo = "pontos"; *cor = "#8a9bb0"; return 0;
}
/* caixa arredondada colorida da categoria com o glifo branco, centrada em (cx, cy); sel = item selecionado (fundo claro) */
static __attribute__((unused)) void est_icone_categoria(cairo_t *c, const char *nome, double cx, double cy, double tam, int sel) {
    const char *g, *cor; est_categoria(nome, &g, &cor);
    est_cor(c, sel ? "#ffffff" : cor, sel ? 0.22 : 1); est_ret(c, cx - tam / 2, cy - tam / 2, tam, tam, tam * 0.3); cairo_fill(c);
    est_glifo(c, g, cx, cy, tam * 0.65, "#ffffff", 1);
}
static __attribute__((unused)) void est_item_lateral(cairo_t *c, double x, double y, double w, double h, int sel,
                                                      const char *icone, const char *cor, const char *rot, int cont, int destaca) {
    if (sel) { est_cor(c, T.destaque, 1); est_ret(c, x, y, w, h, 12); cairo_fill(c); }
    double ic = y + h / 2.0;
    if (!rot || !rot[0]) {   /* 19/12: lateral só com ícones (retrato): ícone maior e centrado na caixa de seleção */
        double t = (w < h ? w : h) * 0.62; if (t > 40) t = 40; if (t < 26) t = 26; double cx = x + w / 2.0;
        est_cor(c, sel ? "#ffffff" : cor, sel ? 0.22 : 1); est_ret(c, cx - t / 2, ic - t / 2, t, t, t * 0.3); cairo_fill(c);
        est_glifo(c, icone, cx, ic, t * 0.65, "#ffffff", 1);
        if (cont >= 0 && cont > 0 && destaca) { est_cor(c, T.ok, 1); cairo_arc(c, cx + t / 2, ic - t / 2, 5, 0, 2 * M_PI); cairo_fill(c); }
        return;
    }
    double it = EST_M.ic_lat;   /* C98: ícone e fonte do tema (padrão 26 / 13,5: os números de sempre) */
    est_cor(c, sel ? "#ffffff" : cor, sel ? 0.22 : 1); est_ret(c, x + 8, ic - it / 2, it, it, 8 * it / 26); cairo_fill(c);
    est_glifo(c, icone, x + 8 + it / 2, ic, 17 * it / 26, "#ffffff", 1);
    double lw = w - (it + 24) - (cont >= 0 ? 36 : 6);
    est_cor(c, sel ? "#ffffff" : T.texto, 1);
    {   /* rótulo cortado com "…" */
        char b[64], t[72]; snprintf(b, sizeof b, "%s", rot); snprintf(t, sizeof t, "%s", b);
        cairo_select_font_face(c, EST_FACE, 0, sel ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(c, EST_M.fonte_lat * EST_FONTE); cairo_text_extents_t te; cairo_text_extents(c, t, &te); size_t l = strlen(b);
        while (te.x_advance > lw && l > 1) { do l--; while (l > 0 && (b[l] & 0xC0) == 0x80); b[l] = 0; snprintf(t, sizeof t, "%s…", b); cairo_text_extents(c, t, &te); }
        cairo_move_to(c, x + it + 16, ic + 5); cairo_show_text(c, t);
    }
    if (cont >= 0) {
        char n[12]; snprintf(n, sizeof n, "%d", cont);
        cairo_select_font_face(c, EST_FACE, 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11 * EST_FONTE);
        cairo_text_extents_t te; cairo_text_extents(c, n, &te);
        double cw = te.x_advance + 12 < 24 ? 24 : te.x_advance + 12, px = x + w - 8 - cw;
        int d = destaca && cont > 0;
        est_cor(c, d ? T.ok : sel ? "#ffffff" : T.texto2, d ? 1 : sel ? 0.25 : 0.15); est_ret(c, px, ic - 10, cw, 20, 10); cairo_fill(c);
        est_cor(c, d || sel ? "#ffffff" : T.texto2, 1); cairo_move_to(c, px + (cw - te.x_advance) / 2, ic + 4.5); cairo_show_text(c, n);
    }
}
/* cor estável para um nome (categorias): paleta da Loja 3.0 */
static __attribute__((unused)) const char *est_cor_de(const char *s) {
    static const char *pal[] = {"#2d6cdf", "#8b5cf6", "#e07a2e", "#16a394", "#d94f8a", "#4f9a2f", "#c9a227", "#3aa0d8", "#b5523b", "#6b7bd6"};
    unsigned h = 5381; for (const char *p = s; *p; p++) h = h * 33 + (unsigned char)*p; return pal[h % 10];
}
/* botão em pílula: estilo 0 cheio, 1 contorno (ação secundária) */
static __attribute__((unused)) void est_pilula(cairo_t *c, double x, double y, double w, double h, const char *rot, const char *cor, int contorno, double tam) {
    if (EST_98) { est_botao98(c, x, y, w, h, rot, cor, tam, !contorno, 0); return; }   /* C98: botão retangular em relevo */
    if (contorno) {
        est_cor(c, cor, T.escuro ? 0.16 : 0.08); est_ret(c, x, y, w, h, h / 2); cairo_fill(c);
        est_cor(c, cor, 1); cairo_set_line_width(c, 1.6); est_ret(c, x + 0.8, y + 0.8, w - 1.6, h - 1.6, h / 2 - 1); cairo_stroke(c);
        est_cor(c, cor, 1);
    } else { est_cor(c, cor, 1); est_ret(c, x, y, w, h, h / 2); cairo_fill(c); est_cor(c, "#ffffff", 1); }
    est_texto(c, rot, x + w / 2, y + h / 2 + tam * 0.36, tam, 1, 1, w - 16);
}
/* ==== texto responsivo (F1, 24/12; docs/36 §8.4) ==== */
static __attribute__((unused)) void est_fonte_de(cairo_t *c, double px, int negrito) {
    cairo_select_font_face(c, EST_FACE, 0, negrito ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(c, px);
}
static __attribute__((unused)) double est_mede_px(cairo_t *c, const char *s, double px, int negrito) {
    est_fonte_de(c, px, negrito); cairo_text_extents_t te; cairo_text_extents(c, s, &te); return te.x_advance;
}
/* largura do texto no tamanho tam (pt de referência × EST_FONTE) */
static __attribute__((unused)) double est_mede(cairo_t *c, const char *s, double tam, int negrito) { return est_mede_px(c, s, tam * EST_FONTE, negrito); }
/* piso de legibilidade: 0,85 × o tamanho escolhido, nunca abaixo de 9 px */
static __attribute__((unused)) double est_piso(double px) { return px * 0.85 < 9 ? (px < 9 ? px : 9) : px * 0.85; }
static __attribute__((unused)) size_t est_utf8_volta(const char *s, size_t l) { do l--; while (l > 0 && ((unsigned char)s[l] & 0xC0) == 0x80); return l; }
/* palavras em até maxl linhas de no máximo maxw; palavra maior que a linha corta por caractere; sobrou texto: "…" */
static __attribute__((unused)) int est_quebra(cairo_t *c, const char *s, double maxw, double tam, int negrito, char out[][160], int maxl) {
    est_fonte_de(c, tam * EST_FONTE, negrito);
    int nl = 0; const char *p = s; char cur[160] = ""; cairo_text_extents_t te;
    while (*p == ' ') p++;
    while (*p && nl < maxl) {
        const char *e = p; while (*e && *e != ' ' && *e != '\n') e++;
        char tent[160]; snprintf(tent, sizeof tent, "%s%s%.*s", cur, cur[0] ? " " : "", (int)(e - p), p);
        cairo_text_extents(c, tent, &te);
        if (te.x_advance <= maxw || !cur[0]) {
            if (te.x_advance > maxw) {   /* palavra sozinha maior que a linha: corta por caractere */
                size_t l = strlen(tent);
                while (l > 1) { cairo_text_extents(c, tent, &te); if (te.x_advance <= maxw) break; l = est_utf8_volta(tent, l); tent[l] = 0; }
                snprintf(out[nl++], 160, "%s", tent); p += l; cur[0] = 0; continue;
            }
            snprintf(cur, sizeof cur, "%s", tent); p = *e ? e + 1 : e;
            if (*e == '\n') { snprintf(out[nl++], 160, "%s", cur); cur[0] = 0; }
        } else { snprintf(out[nl++], 160, "%s", cur); cur[0] = 0; }
    }
    if (cur[0] && nl < maxl) snprintf(out[nl++], 160, "%s", cur);
    if (*p && nl == maxl && maxl > 0) {   /* sobrou texto: "…" na última linha */
        char *u = out[maxl - 1]; size_t l = strlen(u);
        for (;;) { char t2[164]; snprintf(t2, sizeof t2, "%s…", u); cairo_text_extents(c, t2, &te);
                   if (te.x_advance <= maxw || l < 2) { snprintf(u, 160, "%s", t2); break; } l = est_utf8_volta(u, l); u[l] = 0; }
        EST_TEXTO_CORTES++;
    }
    return nl;
}
/* altura de uma linha de texto de tamanho tam (entrelinha 1,3) */
static __attribute__((unused)) double est_entrelinha(double tam) { return tam * EST_FONTE * 1.3; }
/* texto quebrado dentro da largura w a partir do TOPO y; devolve a altura usada (quem chama cresce a caixa) */
static __attribute__((unused)) double est_texto_caixa(cairo_t *c, const char *s, double x, double y, double w, double tam, int negrito, int maxl, int alinh) {
    char l[8][160]; if (maxl > 8) maxl = 8; if (maxl < 1) maxl = 1;
    int n = est_quebra(c, s, w, tam, negrito, l, maxl); double px = tam * EST_FONTE, lh = est_entrelinha(tam);
    for (int i = 0; i < n; i++) {
        double lw = est_mede_px(c, l[i], px, negrito), xx = alinh == 1 ? x + (w - lw) / 2 : alinh == 2 ? x + w - lw : x, b = y + px * 0.95 + i * lh;
        est_fonte_de(c, px, negrito); cairo_move_to(c, xx, b); cairo_show_text(c, l[i]); cairo_new_path(c);
        if (est_tlog_ok) { size_t k = strlen(l[i]); est_tlog(c, l[i], xx, b, lw, px, k >= 3 && !strcmp(l[i] + k - 3, "…"), 0, est_piso(px)); }
    }
    return n * lh;
}
/* abreviações do idioma: /usr/share/estacao/idiomas/<idioma>/curtos.txt, "texto=curto1|curto2" (# comentário).
   Carregado uma vez por idioma (≈ 2 KB); a chave é o texto JÁ traduzido. */
typedef struct { char *k, *c1, *c2; } EstCurto;
static EstCurto *est_curtos; static int est_ncurtos; static char est_curtos_idi[8] = "";
static __attribute__((unused)) const char *est_curto(const char *s, int nivel) {
    if (!s || !*s) return NULL;
    if (strcmp(est_curtos_idi, EST_IDIOMA)) {
        snprintf(est_curtos_idi, sizeof est_curtos_idi, "%s", EST_IDIOMA); est_ncurtos = 0;   /* o bloco velho fica (troca rara) */
        const char *pa = getenv("ESTACAO_IDIOMAS"); char p[256];
        snprintf(p, sizeof p, "%s/%s/curtos.txt", pa && *pa ? pa : "/usr/share/estacao/idiomas", EST_IDIOMA);
        FILE *f = fopen(p, "r");
        if (f) {
            char l[320]; int cap = 0; est_curtos = NULL;
            while (fgets(l, sizeof l, f)) {
                l[strcspn(l, "\r\n")] = 0; char *eq = strchr(l, '=');
                if (l[0] == '#' || !eq || eq == l || !eq[1]) continue;
                if (est_ncurtos == cap) { cap = cap ? cap * 2 : 64; EstCurto *n = realloc(est_curtos, cap * sizeof *n); if (!n) break; est_curtos = n; }
                *eq = 0; char *b = strchr(eq + 1, '|'); if (b) *b++ = 0;
                est_curtos[est_ncurtos].k = strdup(l); est_curtos[est_ncurtos].c1 = strdup(eq + 1); est_curtos[est_ncurtos].c2 = b && *b ? strdup(b) : NULL;
                est_ncurtos++;
            }
            fclose(f);
        }
    }
    for (int i = 0; i < est_ncurtos; i++)
        if (!strcmp(est_curtos[i].k, s)) return nivel >= 2 ? (est_curtos[i].c2 ? est_curtos[i].c2 : NULL) : est_curtos[i].c1;
    return NULL;
}
/* rótulo de botão/célula: inteiro → curto 1 → curto 2 → encolhe até o piso → "…". Devolve a largura desenhada. */
static __attribute__((unused)) double est_rotulo(cairo_t *c, const char *s, double x, double y, double maxw, double tam, int negrito, int alinh) {
    double px = tam * EST_FONTE, piso = est_piso(px), w = est_mede_px(c, s, px, negrito); const char *t = s; int abr = 0, cortou = 0;
    char b[200];
    if (maxw > 0 && w > maxw) {
        for (int n = 1; n <= 2; n++) { const char *k = est_curto(s, n); if (k) { double kw = est_mede_px(c, k, px, negrito); t = k; w = kw; abr = 1; if (kw <= maxw) break; } }
        while (w > maxw && px > piso) { px -= 0.5; if (px < piso) px = piso; w = est_mede_px(c, t, px, negrito); }
        if (w > maxw) {   /* "…" no tamanho do piso */
            snprintf(b, sizeof b, "%s", t); size_t l = strlen(b); char t2[204];
            do { l = est_utf8_volta(b, l); b[l] = 0; snprintf(t2, sizeof t2, "%s…", b); w = est_mede_px(c, t2, px, negrito); } while (w > maxw && l > 1);
            snprintf(b, sizeof b, "%s", t2); t = b; cortou = 1;
        }
    }
    est_fonte_de(c, px, negrito);
    double x0 = alinh == 1 ? x - w / 2 : alinh == 2 ? x - w : x;
    cairo_move_to(c, x0, y); cairo_show_text(c, t); cairo_new_path(c);
    if (est_tlog_ok) est_tlog(c, t, x0, y, w, px, cortou, abr, piso); else if (cortou) EST_TEXTO_CORTES++;
    return w;
}
/* cartão que cresce: est_cartao_ini(c); …desenha o conteúdo e soma a altura…; est_cartao_fim(c, x, y, w, h, 0) */
static __attribute__((unused)) void est_cartao(cairo_t *c, double x, double y, double w, double h, int apertado);
static __attribute__((unused)) void est_cartao_ini(cairo_t *c) { cairo_push_group(c); }
static __attribute__((unused)) void est_cartao_fim(cairo_t *c, double x, double y, double w, double h, int apertado) {
    cairo_pattern_t *p = cairo_pop_group(c);
    est_cartao(c, x, y, w, h, apertado);
    cairo_set_source(c, p); cairo_paint(c); cairo_pattern_destroy(p);
}
/* 26/12 (fluidez): o push_group sem recorte cria uma superfície do TAMANHO DA JANELA a cada cartão (no X com glamor:
   um pixmap 800×480 limpo e composto inteiro). Com 10–15 cartões por quadro eram ~230 ms de X por quadro nas
   Configurações. est_cartao_ini_em recorta o grupo no retângulo onde o conteúdo pode estar (fora da tela = vazio, de graça);
   est_cartao_fim_em tira o recorte antes de desenhar o cartão (a sombra passa da borda). Use os dois juntos. */
static __attribute__((unused)) void est_cartao_ini_em(cairo_t *c, double x, double y, double w, double h) {
    cairo_save(c); cairo_rectangle(c, floor(x), floor(y), ceil(w) + 1, ceil(h) + 1); cairo_clip(c); cairo_push_group(c);
}
static __attribute__((unused)) void est_cartao_fim_em(cairo_t *c, double x, double y, double w, double h, int apertado) {
    cairo_pattern_t *p = cairo_pop_group(c); cairo_restore(c);
    est_cartao(c, x, y, w, h, apertado);
    cairo_set_source(c, p); cairo_paint(c); cairo_pattern_destroy(p);
}
/* rolagem vertical comum: aperta (y, rolagem atual), move (devolve 1 se rolou), solta (devolve 1 se foi arrasto) */
typedef struct { int rol, max, y0, rol0, ativo, arrastou; } EstRolagem;
static __attribute__((unused)) void est_rola_limita(EstRolagem *r, double conteudo, double visivel) {
    r->max = conteudo > visivel ? (int)(conteudo - visivel) : 0; if (r->rol > r->max) r->rol = r->max; if (r->rol < 0) r->rol = 0;
}
static __attribute__((unused)) void est_rola_aperta(EstRolagem *r, int y) { r->y0 = y; r->rol0 = r->rol; r->ativo = 1; r->arrastou = 0; }
static __attribute__((unused)) int est_rola_move(EstRolagem *r, int y) {
    if (!r->ativo || r->max <= 0) return 0;
    int dy = y - r->y0; if (!r->arrastou && abs(dy) <= 12) return 0;
    r->arrastou = 1; int n = r->rol0 - dy; if (n < 0) n = 0; if (n > r->max) n = r->max;
    if (n == r->rol) return 0;
    r->rol = n; return 1;
}
static __attribute__((unused)) int est_rola_solta(EstRolagem *r) { int a = r->arrastou; r->ativo = r->arrastou = 0; return a; }
static __attribute__((unused)) void est_rola_indicador(cairo_t *c, const EstRolagem *r, double x, double y, double h) {
    if (r->max <= 0) return;
    double alt = h * (h / (h + r->max)); if (alt < 30) alt = 30;
    est_cor(c, T.texto2, 0.35); est_ret(c, x, y + (h - alt) * r->rol / (double)r->max, 4, alt, 2); cairo_fill(c);
}
/* ==== toque: alvos e a faixa física de baixo (F1; docs/36 §3.1 item 6) ==== */
#define EST_ALVO_MIN 36
#define EST_ALVO_BAIXO 56
static int EST_TELA_W, EST_TELA_H;   /* tamanho da tela (raiz); 0 = pela rotação (800×480 / 480×800). est_tela(W, H) troca */
static __attribute__((unused)) void est_tela(int w, int h) { EST_TELA_W = w; EST_TELA_H = h; }
static __attribute__((unused)) int est_faixa_px(void) { const char *e = getenv("EST_FAIXA_PX"); return e && *e ? atoi(e) : 160; }
/* 1 se o ponto (x, y) da TELA cai na faixa física de baixo (normal: embaixo; direita: borda direita; esquerda: borda
   esquerda; invertida: em cima). Matrizes do gira-tela: na "direita" o lado de baixo do painel vira a borda direita. */
static __attribute__((unused)) int est_faixa_baixo(int x, int y) {
    const char *r = EST_ROTACAO; const char *er = getenv("EST_ROTACAO"); if (er && *er) r = er;
    int lado = !strcmp(r, "direita") || !strcmp(r, "esquerda");
    int W = EST_TELA_W > 0 ? EST_TELA_W : lado ? 480 : 800, H = EST_TELA_H > 0 ? EST_TELA_H : lado ? 800 : 480, f = est_faixa_px();
    if (!strcmp(r, "direita")) return x >= W - f;
    if (!strcmp(r, "esquerda")) return x < f;
    if (!strcmp(r, "invertida")) return y < f;
    return y >= H - f;
}
/* ---- controles comuns que mudam com o estilo (C98, 23/12): o app chama sempre o mesmo; o tema decide o desenho ---- */
/* campo de texto/lista: no padrão, a caixa do app (cor e canto que ele já usava: sai igual; cor NULL = o est_cartao de
   sempre); na Clássica, branco afundado */
static __attribute__((unused)) void est_campo(cairo_t *c, double x, double y, double w, double h, double r, const char *cor) {
    if (EST_98) {
        est_cor(c, EST_REL.campo, 1); cairo_rectangle(c, floor(x + 0.5), floor(y + 0.5), floor(w + 0.5), floor(h + 0.5)); cairo_fill(c);
        est_relevo3d(c, x, y, w, h, 2); return;
    }
    if (!cor) { est_cartao(c, x, y, w, h, 0); return; }
    est_cor(c, cor, 1); est_ret(c, x, y, w, h, r); cairo_fill(c);
}
/* liga/desliga: interruptor deslizante (54×32, x = borda esquerda) no padrão; caixa de marcar na Clássica */
static __attribute__((unused)) void est_interruptor(cairo_t *c, double x, double cy, int ligado) {
    if (EST_98) {
        double t = 22, bx = x + 54 - t, by = floor(cy - t / 2);
        est_cor(c, EST_REL.campo, 1); cairo_rectangle(c, bx, by, t, t); cairo_fill(c); est_relevo3d(c, bx, by, t, t, 2);
        if (ligado) {
            est_cor(c, T.texto, 1); cairo_set_line_width(c, 2.6); cairo_set_line_cap(c, CAIRO_LINE_CAP_SQUARE); cairo_set_line_join(c, CAIRO_LINE_JOIN_MITER);
            cairo_move_to(c, bx + 6, by + 11); cairo_line_to(c, bx + 9.5, by + 15); cairo_line_to(c, bx + 16, by + 7); cairo_stroke(c);
        }
        return;
    }
    est_cor(c, ligado ? T.ok : (T.escuro ? "#4a5d72" : "#b8c6d4"), 1); est_ret(c, x, cy - 16, 54, 32, 16); cairo_fill(c);
    est_cor(c, "#000000", 0.15); cairo_arc(c, ligado ? x + 38 : x + 16, cy + 1.5, 12.5, 0, 2 * M_PI); cairo_fill(c);
    est_cor(c, "#ffffff", 1); cairo_arc(c, ligado ? x + 38 : x + 16, cy, 12.5, 0, 2 * M_PI); cairo_fill(c);
}
/* "− valor +" de x até xd (xd = borda direita), centrado em cy: pílula com dois círculos no padrão; na Clássica, campo
   afundado com dois botões em relevo (altura EST_M.botao_h) */
static __attribute__((unused)) void est_ajuste(cairo_t *c, double x, double xd, double cy, double sw, const char *val) {
    if (EST_98) {
        double h = EST_M.botao_h, bw = h + 4, y = floor(cy - h / 2);
        est_campo(c, x, y, sw, h, 0, NULL);
        for (int k = 0; k < 2; k++) {
            double bx = k ? xd - bw : x; est_botao98(c, bx, y, bw, h, "", NULL, 12, 0, 0);
            double mx = floor(bx + bw / 2) + 0.5, my = y + h / 2;
            est_cor(c, T.texto, 1); cairo_set_line_width(c, 2); cairo_set_line_cap(c, CAIRO_LINE_CAP_BUTT);
            cairo_move_to(c, mx - 5.5, my); cairo_line_to(c, mx + 5.5, my);
            if (k) { cairo_move_to(c, mx, my - 5.5); cairo_line_to(c, mx, my + 5.5); }
            cairo_stroke(c);
        }
        est_cor(c, T.texto, 1); est_texto(c, val, x + sw / 2, cy + 4.5, 12.5, 1, 1, sw - 2 * bw - 8); return;
    }
    est_cor(c, T.escuro ? "#0e151d" : "#e6eef6", 1); est_ret(c, x, cy - 19, sw, 38, 19); cairo_fill(c);
    for (int k = 0; k < 2; k++) {
        double bx = k ? xd - 19 : x + 19;
        est_cor(c, T.destaque, 1); cairo_arc(c, bx, cy, 15, 0, 2 * M_PI); cairo_fill(c);
        est_cor(c, "#ffffff", 1); cairo_set_line_width(c, 2.6); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(c, bx - 6, cy); cairo_line_to(c, bx + 6, cy);
        if (k) { cairo_move_to(c, bx, cy - 6); cairo_line_to(c, bx, cy + 6); }
        cairo_stroke(c);
    }
    est_cor(c, T.texto, 1); est_texto(c, val, x + sw / 2, cy + 5, 14, 1, 1, sw - 84);
}
/* coluna lateral (fundo + divisa): no padrão, a cor lateral com a sombra de 3 px; na Clássica, lista branca afundada */
static __attribute__((unused)) void est_lateral(cairo_t *c, double x, double y, double w, double h, int divisa) {
    if (EST_98) {
        est_cor(c, T.fundo1, 1); cairo_rectangle(c, x, y, w + (divisa ? 3 : 0), h); cairo_fill(c);
        est_campo(c, x + 4, y + 4, w - 6, h - 8, 0, NULL); return;
    }
    est_cor(c, T.lateral, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c);
    if (divisa) { est_cor(c, "#000000", T.escuro ? 0.3 : 0.06); cairo_rectangle(c, x + w, y, 3, h); cairo_fill(c); }
}
/* placa com sombra própria do app (raio r, sombra deslocada 1,3 com alfa claro/escuro); na Clássica, a placa em relevo */
static __attribute__((unused)) void est_placa(cairo_t *c, double x, double y, double w, double h, double r, int apertado, double a_claro, double a_escuro) {
    if (EST_98) { est_cartao(c, x, y, w, h, apertado); return; }
    est_cor(c, "#000000", T.escuro ? a_escuro : a_claro); est_ret(c, x + 1, y + 3, w, h, r); cairo_fill(c);
    est_cor(c, apertado ? T.cartao_ap : T.cartao, 1); est_ret(c, x, y, w, h, r); cairo_fill(c);
}
#ifdef _X11_XLIB_H_
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <signal.h>
/* ---- janelas ----
 * App normal: o Matchbox maximiza ABAIXO da barra de status, com a barra de título (nome + ✕).
 * O ✕ manda WM_DELETE_WINDOW: est_pediu_fechar() reconhece. Tela cheia só para telas de sistema. */
static Atom est_wm_delete;
static __attribute__((unused)) void est_janela_app(Display *dp, Window w, const char *titulo, const char *classe) {
    XStoreName(dp, w, titulo);
    Atom utf8 = XInternAtom(dp, "UTF8_STRING", False), nome = XInternAtom(dp, "_NET_WM_NAME", False);
    XChangeProperty(dp, w, nome, utf8, 8, PropModeReplace, (const unsigned char *)titulo, strlen(titulo));
    XClassHint ch = {(char *)classe, (char *)classe}; XSetClassHint(dp, w, &ch);
    est_wm_delete = XInternAtom(dp, "WM_DELETE_WINDOW", False); XSetWMProtocols(dp, w, &est_wm_delete, 1);
}
/* 23/12 (tema por interface, docs/34 §10): pede um Expose a todas as janelas da lista do WM. Os nossos apps relêem o
   tema a cada redesenho, então trocam de estilo na hora. A casca nova chama uma vez ao subir (troca de interface). */
static __attribute__((unused)) int est_ignora_erro_x(Display *dp, XErrorEvent *e) { (void)dp; (void)e; return 0; }
static __attribute__((unused)) void est_redesenha_todas(Display *dp) {
    Atom t; int f; unsigned long n = 0, resto; unsigned char *p = NULL;
    if (XGetWindowProperty(dp, DefaultRootWindow(dp), XInternAtom(dp, "_NET_CLIENT_LIST", False), 0, 1024, False, XA_WINDOW,
                           &t, &f, &n, &resto, &p) != Success || !p) return;
    Window *w = (Window *)p;
    XSync(dp, False); int (*antes)(Display *, XErrorEvent *) = XSetErrorHandler(est_ignora_erro_x);   /* janela que sumiu no meio */
    for (unsigned long i = 0; i < n; i++) XClearArea(dp, w[i], 0, 0, 0, 0, True);
    XSync(dp, False); XSetErrorHandler(antes); XFree(p);
}
/* pega o foco do teclado para a janela (29/11): chamar ao abrir um campo de texto. Sem isso o X podia
   ficar em "PointerRoot" e as teclas do teclado virtual iam para o próprio teclado (sob o dedo). */
static __attribute__((unused)) void est_foca(Display *dp, Window w) { XSetInputFocus(dp, w, RevertToParent, CurrentTime); XFlush(dp); }
static __attribute__((unused)) int est_pediu_fechar(XEvent *e) {
    return e->type == ClientMessage && (Atom)e->xclient.data.l[0] == est_wm_delete;
}
/* instância única com substituição (28/11): para visualizadores chamados com OUTRO arquivo. Se já
   existe uma janela da classe: substituir=1 fecha a antiga (WM_DELETE e, se não sair, XKillClient) e
   devolve 0 (o novo segue); substituir=0 traz a antiga para a frente e devolve 1 (o novo sai). */
static int est_ja_aberto(Display *dp, const char *classe);
static Window est_acha_janela(Display *dp, const char *classe);
static __attribute__((unused)) int est_unico(Display *dp, const char *classe, int substituir) {
    if (!substituir) return est_ja_aberto(dp, classe);
    Window w = est_acha_janela(dp, classe);
    if (!w) return 0;
    Atom proto = XInternAtom(dp, "WM_PROTOCOLS", False), del = XInternAtom(dp, "WM_DELETE_WINDOW", False);
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = w; e.xclient.message_type = proto;
    e.xclient.format = 32; e.xclient.data.l[0] = del; e.xclient.data.l[1] = CurrentTime;
    XSendEvent(dp, w, False, NoEventMask, &e); XSync(dp, False);
    for (int i = 0; i < 20 && est_acha_janela(dp, classe); i++) usleep(50000);
    if (est_acha_janela(dp, classe)) {
        /* 20/12: SIGTERM antes do XKillClient (matar app GL de uma vez trava a GPU lima; docs/30) */
        Atom a_pid = XInternAtom(dp, "_NET_WM_PID", False), t; int f; unsigned long n, r; unsigned char *p = NULL;
        if (XGetWindowProperty(dp, w, a_pid, 0, 1, False, XA_CARDINAL, &t, &f, &n, &r, &p) == Success && p && n) {
            pid_t pid = (pid_t)*(unsigned long *)p; if (pid > 1) kill(pid, SIGTERM);
        }
        if (p) XFree(p);
        for (int i = 0; i < 50 && est_acha_janela(dp, classe); i++) usleep(100000);
    }
    if (est_acha_janela(dp, classe)) { XKillClient(dp, w); XSync(dp, False); usleep(100000); }
    return 0;
}
/* instância única: se já existe uma janela da classe, traz ela para a frente e devolve 1 (o app
   novo deve sair). Chamar logo depois do XOpenDisplay. */
static __attribute__((unused)) int est_ja_aberto(Display *dp, const char *classe) {
    Window raiz = DefaultRootWindow(dp); Atom lista = XInternAtom(dp, "_NET_CLIENT_LIST", False), t;
    int f; unsigned long n = 0, resto; unsigned char *p = NULL; int achou = 0;
    if (XGetWindowProperty(dp, raiz, lista, 0, 1024, False, XA_WINDOW, &t, &f, &n, &resto, &p) != Success || !p) return 0;
    Window *w = (Window *)p;
    for (unsigned long i = 0; i < n && !achou; i++) {
        XClassHint ch = {0};
        if (XGetClassHint(dp, w[i], &ch)) {
            if (ch.res_name && !strcmp(ch.res_name, classe)) {
                XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = w[i];
                e.xclient.message_type = XInternAtom(dp, "_NET_ACTIVE_WINDOW", False); e.xclient.format = 32;
                e.xclient.data.l[0] = 2; e.xclient.data.l[1] = CurrentTime;
                XSendEvent(dp, raiz, False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(dp);
                achou = 1;
            }
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
        }
    }
    XFree(p);
    return achou;
}
/* procura (sem ativar) a janela de um app pela classe (res_name); 0 se não houver */
static __attribute__((unused)) Window est_acha_janela(Display *dp, const char *classe) {
    Window raiz = DefaultRootWindow(dp), r = 0; Atom lista = XInternAtom(dp, "_NET_CLIENT_LIST", False), t;
    int f; unsigned long n = 0, resto; unsigned char *p = NULL;
    if (XGetWindowProperty(dp, raiz, lista, 0, 1024, False, XA_WINDOW, &t, &f, &n, &resto, &p) != Success || !p) return 0;
    Window *w = (Window *)p;
    for (unsigned long i = 0; i < n && !r; i++) {
        XClassHint ch = {0};
        if (XGetClassHint(dp, w[i], &ch)) {
            if (ch.res_name && !strcmp(ch.res_name, classe)) r = w[i];
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
        }
    }
    XFree(p);
    return r;
}
#endif
/* ícone PNG de /usr/share/estacao/icones/<base>.png (senão padrao.png) */
static __attribute__((unused)) cairo_surface_t *est_icone(const char *base) {
    char p[512]; snprintf(p, sizeof p, "/usr/share/estacao/icones/%s.png", base);
    cairo_surface_t *s = cairo_image_surface_create_from_png(p);
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s); s = cairo_image_surface_create_from_png("/usr/share/estacao/icones/padrao.png");
    if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_destroy(s); return NULL;
}
static __attribute__((unused)) void est_desenha_icone(cairo_t *c, cairo_surface_t *ico, double x, double y, double tam) {
    if (!ico) return;
    int iw = cairo_image_surface_get_width(ico); double esc = tam / iw;
    cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, esc, esc);
    cairo_set_source_surface(c, ico, 0, 0); cairo_paint(c); cairo_restore(c);
}
#ifdef _X11_XLIB_H_   /* 15/12: só para apps X (o login desenha no fb, sem Xlib) */
/* colar: busca o texto da área de transferência (CLIPBOARD; o area-transf mantém igual à seleção) e
   acrescenta em dest (sem quebras de linha). Para campos de texto dos nossos apps: chamar quando
   chegar Shift+Insert (tecla "Colar" do teclado virtual) ou Ctrl+V. Devolve quantos bytes colou. */
static __attribute__((unused)) int est_tecla_colar(XKeyEvent *k) {
    KeySym ks = XLookupKeysym(k, 0);
    return (ks == XK_Insert && (k->state & ShiftMask)) || ((ks == XK_v || ks == XK_V) && (k->state & ControlMask));
}
/* 22/12 (docs/08 "Acentos do teclado virtual em Latin-1"): XLookupString em UTF-8. Sem locale UTF-8 o X devolve as letras
   acentuadas do teclado virtual (ç ã é...) em Latin-1 (1 byte) e os campos gravavam bytes inválidos. Mesmo uso do
   XLookupString (b, n = tamanho do buffer, &ks): devolve os bytes em UTF-8 (até 4) e termina com \0 se couber. */
static __attribute__((unused)) int est_lookup(XKeyEvent *k, char *b, int n, KeySym *ks) {
    KeySym s = 0; char t[16]; int r = XLookupString(k, t, sizeof t - 1, &s, NULL); if (ks) *ks = s;
    unsigned cp = 0;
    if (r == 1 && (unsigned char)t[0] >= 0xa0) cp = (unsigned char)t[0];                  /* Latin-1 = Unicode */
    else if (r <= 0 && s >= 0x1000100 && s <= 0x110ffff) cp = (unsigned)(s - 0x1000000);  /* keysym Unicode */
    else if (r <= 0 && s == 0x20ac) cp = 0x20ac;                                          /* EuroSign */
    if (cp) {
        char u[4]; int m;
        if (cp < 0x800) { u[0] = (char)(0xC0 | cp >> 6); u[1] = (char)(0x80 | (cp & 63)); m = 2; }
        else if (cp < 0x10000) { u[0] = (char)(0xE0 | cp >> 12); u[1] = (char)(0x80 | ((cp >> 6) & 63)); u[2] = (char)(0x80 | (cp & 63)); m = 3; }
        else { u[0] = (char)(0xF0 | cp >> 18); u[1] = (char)(0x80 | ((cp >> 12) & 63)); u[2] = (char)(0x80 | ((cp >> 6) & 63)); u[3] = (char)(0x80 | (cp & 63)); m = 4; }
        if (m > n) return 0;
        memcpy(b, u, m); if (m < n) b[m] = 0;
        return m;
    }
    if (r > n) r = n;
    if (r > 0) memcpy(b, t, r);
    if (r >= 0 && r < n) b[r] = 0;
    return r;
}
/* 19/12 (Copiar/Colar 2.0): até 64 KB; quebra de linha vira espaço (campos de uma linha) */
static __attribute__((unused)) int est_cola(Display *dp, Window w, char *dest, size_t n) {
    Atom clip = XInternAtom(dp, "CLIPBOARD", False), utf8 = XInternAtom(dp, "UTF8_STRING", False), prop = XInternAtom(dp, "_EST_COLA", False);
    XConvertSelection(dp, clip, utf8, prop, w, CurrentTime); XFlush(dp);
    XEvent e;
    for (int i = 0; i < 60; i++) {   /* até ~0,6 s */
        if (XCheckTypedWindowEvent(dp, w, SelectionNotify, &e)) {
            if (e.xselection.property == None) return 0;
            Atom tipo; int fmt; unsigned long nn, resto; unsigned char *dados = NULL;
            if (XGetWindowProperty(dp, w, prop, 0, 16384, True, AnyPropertyType, &tipo, &fmt, &nn, &resto, &dados) != Success || !dados) return 0;
            size_t l = strlen(dest), c = 0;
            for (unsigned long k = 0; k < nn && l + 1 < n; k++) {
                if (dados[k] == '\r') continue;
                if (dados[k] == '\n') { if (l && dest[l - 1] != ' ' && k + 1 < nn) { dest[l++] = ' '; c++; } continue; }
                dest[l++] = dados[k]; c++;
            }
            dest[l] = 0; XFree(dados);
            return (int)c;
        }
        usleep(10000);
    }
    return 0;
}
#endif
/* roda um comando e devolve o código de saída. Funciona mesmo com SIGCHLD ignorado (com SIG_IGN o
   system() devolve -1 sempre: era o "não consegui copiar a imagem" das Configurações, 27/11) */
#include <signal.h>
#include <sys/wait.h>
static __attribute__((unused)) int est_sistema(const char *cmd) {
    struct sigaction novo, velho; memset(&novo, 0, sizeof novo); novo.sa_handler = SIG_DFL;
    sigaction(SIGCHLD, &novo, &velho);
    int r = system(cmd);
    sigaction(SIGCHLD, &velho, NULL);
    return r == -1 ? -1 : (WIFEXITED(r) ? WEXITSTATUS(r) : -1);
}
/* roda um comando sem esperar (sessão própria). Fork duplo: o app aberto vira filho do init, que o
   recolhe ao fechar — com um fork só, quem abriu (lançador, menu...) acumulava processos zumbis (28/11). */
static __attribute__((unused)) void est_executa(const char *cmd) {
    pid_t p = fork();
    if (p == 0) {
        if (fork() == 0) { setsid(); execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
        _exit(0);
    }
    if (p > 0) waitpid(p, NULL, 0);
}

/* ---- Wi-Fi isolado (07/12) ----
   Nenhum app chama "iw" direto para saber o estado: com o módulo MT7601 travado (-110 na USB), o iw fica preso no
   kernel (estado D, nem o kill -9 tira) e levava junto quem esperava por ele (barra do lançador, Configurações).
   O vigia-wifi consulta em segundo plano e publica /tmp/wifi-estado (chave=valor):
     estado=conectado|desconectado|reiniciando|travado   ssid=   sinal=-55 (dBm)   vel=72 (Mbit/s)   ip= */
static __attribute__((unused)) int est_wifi(const char *chave, char *out, size_t n) {
    out[0] = 0; FILE *f = fopen("/tmp/wifi-estado", "r"); if (!f) return 0;
    char l[192]; size_t k = strlen(chave);
    while (fgets(l, sizeof l, f))
        if (!strncmp(l, chave, k) && l[k] == '=') { snprintf(out, n, "%s", l + k + 1); out[strcspn(out, "\n")] = 0; break; }
    fclose(f); return out[0] != 0;
}
/* 0 enquanto o vigia reinicia o módulo (não mandar varredura/comando para o Wi-Fi) */
/* Bateria: % real a partir do % do AXP209 (15/12, calibração pela descarga completa de 12/12 em bateria.csv:
 * ~1.600 mAh úteis a ~360 mA). O AXP cai devagar no começo e despenca no fim (36% → 4% em 45 min); a tabela
 * converte para a carga que realmente sobra. Entre os pontos, interpolação linear. */
static __attribute__((unused)) int est_bateria_real(int axp) {
    static const int A[] = {0, 3, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 97, 100};
    static const int R[] = {0, 0, 2,  5,  7, 10, 12, 14, 17, 22, 26, 31, 39, 45, 51, 60, 68, 82, 91, 96, 100, 100};
    if (axp <= 0) return 0;
    for (int i = 1; i < (int)(sizeof A / sizeof A[0]); i++)
        if (axp <= A[i]) return R[i - 1] + (R[i] - R[i - 1]) * (axp - A[i - 1]) / (A[i] - A[i - 1]);
    return 100;
}
static __attribute__((unused)) int est_wifi_livre(void) {
    char e[24]; est_wifi("estado", e, sizeof e); return strcmp(e, "reiniciando") && strcmp(e, "travado");
}
/* roda um comando e lê a saída com PRAZO (segundos). Estourou: mata o grupo do comando e devolve o que leu,
   sem esperar por ele (um processo preso no kernel não morre, mas o app segue). Retorna bytes lidos ou -1. */
/* est_inibe_tela(1) (21/12): pede ao standby-tela que não apague/escureça a tela enquanto este processo viver
   (vídeo, jogo em janela, alarme tocando...); est_inibe_tela(0) devolve. Arquivo /tmp/inibe-tela/<pid>: se o app
   morrer sem devolver, o standby-tela apaga o arquivo sozinho. Janela em tela cheia já inibe sem isto. */
#include <sys/stat.h>
static __attribute__((unused)) void est_inibe_tela(int sim) {
    char p[64]; snprintf(p, sizeof p, "/tmp/inibe-tela/%d", (int)getpid());
    if (sim) { mkdir("/tmp/inibe-tela", 01777); FILE *f = fopen(p, "w"); if (f) fclose(f); }
    else unlink(p);
}
#include <poll.h>
#include <time.h>
static __attribute__((unused)) int est_le_cmd(const char *cmd, char *out, size_t n, int prazo) {
    int fd[2]; size_t t = 0; out[0] = 0; if (n < 2 || pipe(fd)) return -1;
    pid_t p = fork();
    if (p < 0) { close(fd[0]); close(fd[1]); return -1; }
    if (p == 0) { setpgid(0, 0); close(fd[0]); dup2(fd[1], 1); close(fd[1]);
                  execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
    close(fd[1]); time_t fim = time(NULL) + prazo; int estourou = 0;
    for (;;) {
        int falta = (int)(fim - time(NULL)); if (falta <= 0) { estourou = 1; break; }
        struct pollfd pf = {fd[0], POLLIN, 0};
        if (poll(&pf, 1, falta * 1000) <= 0) { estourou = 1; break; }
        ssize_t r = read(fd[0], out + t, n - 1 - t); if (r <= 0) break;
        t += (size_t)r; if (t >= n - 1) break;
    }
    out[t] = 0; close(fd[0]);
    if (estourou) kill(-p, SIGKILL);
    waitpid(p, NULL, WNOHANG);   /* com SIGCHLD ignorado o kernel recolhe; senão fica para o próximo waitpid */
    return (int)t;
}

/* ---- zonas de toque: o desenho registra retângulos com um id; o toque procura ---- */
#define EST_MAXZ 128
typedef struct { double x, y, w, h; int id; } EstZona;
static EstZona est_z[EST_MAXZ]; static int est_nz;
static __attribute__((unused)) void zonas_limpa(void) { est_nz = 0; }
static __attribute__((unused)) void zona(double x, double y, double w, double h, int id) {
    if (est_nz < EST_MAXZ) est_z[est_nz++] = (EstZona){x - 6, y - 6, w + 12, h + 12, id};   /* 6 px a mais: bordas do touch */
}
static __attribute__((unused)) int zona_em(int x, int y) {
    for (int i = est_nz - 1; i >= 0; i--)
        if (x >= est_z[i].x && x < est_z[i].x + est_z[i].w && y >= est_z[i].y && y < est_z[i].y + est_z[i].h) return est_z[i].id;
    return -1;
}
/* ---- toque × rolagem (23/12, NO6: "ao arrastar a lista, as notícias abrem sozinhas") ----
 * Numa lista rolável, só abre o toque CURTO e PARADO, ao soltar. O dedo que andou mais de EST_CLIQUE_PX (12 px) em
 * qualquer direção, ou ficou mais de EST_CLIQUE_MS (400 ms) na tela, é rolagem e NUNCA abre. Antes cada app aceitava
 * "dedo escorregou" até 30–40 px e só olhava o eixo da rolagem: um deslize de lado ou um arrasto curto abria o item.
 * Faixa de baixo da tela (EST_CLIQUE_FAIXA = 90 px; o sensor deriva 10–30 px entre apertar e soltar, docs/03): 24 px.
 * Emenda (como no Arquivos, 16/12): o touch às vezes "solta" e "aperta" de novo no meio do arrasto; um aperto até
 * EST_CLIQUE_EMENDA (300 ms) depois de um gesto que NÃO foi clique (rolagem ou dedo parado demais) é o mesmo gesto e
 * não abre nada, mesmo que o pedaço novo seja curto e parado (era o "abre sozinho" no fim de uma rolagem).
 * Tempos = relógio do X (e.xbutton.time), em ms. Variáveis de ambiente trocam os limites (testes).
 * Uso:  ButtonPress   est_gesto_inicia(&g, x, y, y_raiz, altura_da_tela, e.xbutton.time);
 *       MotionNotify  est_gesto_move(&g, x, y);              (est_gesto_rolou(&g) = já passou do limiar)
 *       ButtonRelease if (est_toque_eh_clique(&g, x, y, e.xbutton.time)) abre o item;   */
typedef struct { int x0, y0, lim; long maxd2; unsigned long t0; int ativo, emenda; } EstGesto;
static unsigned long est_gesto_ult_rolagem;   /* fim (Time do X) do último gesto que não foi clique; 0 = nenhum */
static __attribute__((unused)) int est_clique_cfg(const char *k, int def) { const char *e = getenv(k); return e && *e ? atoi(e) : def; }
static __attribute__((unused)) void est_gesto_inicia(EstGesto *g, int x, int y, int y_raiz, int alt_tela, unsigned long t) {
    g->x0 = x; g->y0 = y; g->maxd2 = 0; g->t0 = t; g->ativo = 1;
    g->emenda = est_gesto_ult_rolagem && ((t - est_gesto_ult_rolagem) & 0xffffffffUL) < (unsigned long)est_clique_cfg("EST_CLIQUE_EMENDA", 300);
    g->lim = est_clique_cfg("EST_CLIQUE_PX", 12);
    if (alt_tela > 0 && y_raiz >= alt_tela - est_clique_cfg("EST_CLIQUE_FAIXA", 90)) g->lim = est_clique_cfg("EST_CLIQUE_BAIXO_PX", 24);
}
static __attribute__((unused)) void est_gesto_move(EstGesto *g, int x, int y) {
    if (!g->ativo) return;
    long dx = x - g->x0, dy = y - g->y0, d2 = dx * dx + dy * dy; if (d2 > g->maxd2) g->maxd2 = d2;
}
static __attribute__((unused)) int est_gesto_rolou(const EstGesto *g) { return g->ativo && g->maxd2 > (long)g->lim * g->lim; }
static __attribute__((unused)) int est_toque_eh_clique(EstGesto *g, int x, int y, unsigned long t) {
    if (!g->ativo) return 0;
    est_gesto_move(g, x, y); g->ativo = 0;
    unsigned long dur = t - g->t0;   /* Time do X é 32 bits sem sinal: a diferença sobrevive à volta */
    int parado = g->maxd2 <= (long)g->lim * g->lim, curto = (dur & 0xffffffffUL) <= (unsigned long)est_clique_cfg("EST_CLIQUE_MS", 400);
    if (!parado || !curto || g->emenda) { est_gesto_ult_rolagem = t ? t : 1; return 0; }
    est_gesto_ult_rolagem = 0; return 1;
}
#ifdef _X11_XLIB_H_
/* atalhos com o evento do X (altura da tela pelo próprio evento) */
static __attribute__((unused)) void est_gesto_aperta(EstGesto *g, const XButtonEvent *b) {
    est_gesto_inicia(g, b->x, b->y, b->y_root, HeightOfScreen(DefaultScreenOfDisplay(b->display)), b->time);
}
static __attribute__((unused)) int est_gesto_clique(EstGesto *g, const XButtonEvent *b) { return est_toque_eh_clique(g, b->x, b->y, b->time); }
#endif
/* ---- Abrir com dois toques (23/12, Alan) ----
 * Opção global "dois_toques" do estacao.conf (Configurações → Toque e teclado), LIGADA por padrão; EST_DOIS_TOQUES=0|1
 * troca (testes). Modelo do Arquivos: o 1º toque num item o MARCA (o app realça e escreve "toque de novo para abrir"), o 2º
 * toque no MESMO item abre. Junto do est_toque_eh_clique: primeiro ele decide se foi toque; depois este, se abre.
 *   static EstMarca mc = EST_MARCA_VAZIA;            item = chave estável (ex.: índice na lista completa; < 0 = nenhum)
 *   no toque que abriria:   if (!est_toque_abre(&mc, item)) { desenha(); return; }     (só marcou)
 *   desenho do item:        if (est_marcado(&mc, item)) realce
 *   aba/filtro/fechar:      est_marca_limpa(&mc);   SIGHUP/recarregar: est_dois_toques_rele() */
typedef struct { int item; } EstMarca;
#define EST_MARCA_VAZIA { -1 }
static int est_dois_toques_v = -1;
static __attribute__((unused)) int est_dois_toques(void) {
    if (est_dois_toques_v < 0) {
        const char *e = getenv("EST_DOIS_TOQUES");
        est_dois_toques_v = e && *e ? atoi(e) != 0 : conf_le_int("dois_toques", 1) != 0;
    }
    return est_dois_toques_v;
}
static __attribute__((unused)) void est_dois_toques_rele(void) { est_dois_toques_v = -1; }
static __attribute__((unused)) int est_toque_abre(EstMarca *m, int item) {
    if (!est_dois_toques() || item < 0) { m->item = -1; return 1; }
    if (m->item == item) { m->item = -1; return 1; }
    m->item = item; return 0;
}
static __attribute__((unused)) int est_marcado(const EstMarca *m, int item) { return item >= 0 && m->item == item && est_dois_toques(); }
static __attribute__((unused)) void est_marca_limpa(EstMarca *m) { m->item = -1; }
#ifdef _X11_XLIB_H_
/* ---- Copiar/Colar/Selecionar 2.1 (19/12) ----
 * Um mecanismo só no sistema: o daemon brisa-texto (área de transferência única + gesto de toque longo).
 * Nos nossos apps o brisa-texto manda o botão 3 com o dedo ainda na tela e o app abre ESTA seleção (mesmo visual):
 *   no início (uma vez)                 → est_mt_liga(d, win, desenha)   (arrastar ao vivo; sem isso só a palavra)
 *   desenho do campo EM FOCO, antes do texto
 *                                       → est_mt_campo(cr, campo, desenhado, tx, base, tam, maxw, topo, alt)
 *                                          (mesmos tx/base/tam/maxw do est_texto do campo; topo/alt = faixa do realce)
 *   ButtonPress botão 3 sobre o campo   → est_mt_abre(x, y, eh_senha): seleciona a PALAVRA sob o dedo; arrastar sem
 *                                          soltar estende (por palavra na âncora, por letra na ponta); lupa 2× acima
 *   ButtonPress botão 1 (antes de tudo) → if (est_mt_aperta(x, y)) { alvo = -2; continue; }  (arrastar as alças)
 *   fim do desenha()                    → est_mt_desenha(cr, W, H)  (alças 9010/9011, lupa, barra 9001–9005)
 *   toque com a barra aberta            → est_mt_toque(z, dp, win, campo, tamanho)  (fecha sozinha; "Selecionar
 *                                          tudo" e as alças a mantêm aberta)
 *   tecla de texto/⌫ no campo           → if (est_mt_substitui(campo)) ...  (apaga a seleção; devolve 1 se apagou)
 *   tecla Colar                         → est_mt_cola(dp, win, campo, tamanho)  (no lugar da seleção)
 * est_mt.tudo continua = "há seleção" (zerar = desmarcar). Senha: a seleção é sempre o campo todo e sem Copiar.
 * Copiar: est_copia_dp(dp, texto) entrega o texto ao brisa-texto SEM criar processo (propriedade na raiz +
 * ClientMessage); o texto continua colável depois que o app fecha. Colar: est_cola (CLIPBOARD). */
typedef struct {
    int aberto, tudo, senha; double x, y;   /* tudo = há seleção; x,y = onde a barra se apoia */
    int ini, fim;                           /* seleção em bytes [ini, fim) do texto do campo */
    int arrasta;                            /* 1 alça do início · 2 alça do fim · 3 depois do toque longo */
    int a_ini, a_fim;                       /* âncora: a palavra do toque longo */
    int tem; double tx, base, tam, topo, alt, maxw, dx, off; char txt[256];   /* geometria do campo em foco */
} EstMenuTexto;
static EstMenuTexto est_mt;
static Display *est_mt_dp; static Window est_mt_win; static void (*est_mt_redesenha)(void);
static __attribute__((unused)) void est_mt_liga(Display *dp, Window w, void (*f)(void)) { est_mt_dp = dp; est_mt_win = w; est_mt_redesenha = f; }
static cairo_t *est_mt_cm(void) {   /* contexto só para medir texto (fonte do campo) */
    static cairo_t *m;
    if (!m) { cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1); m = cairo_create(s); cairo_surface_destroy(s); }
    cairo_select_font_face(m, EST_FACE, 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(m, est_mt.tam > 1 ? est_mt.tam : 16);
    return m;
}
static double est_mt_xde(int i) {   /* x na tela do limite antes do byte i */
    int n = (int)strlen(est_mt.txt); if (i > n) i = n; if (i < 0) i = 0;
    char b[256]; memcpy(b, est_mt.txt, i); b[i] = 0;
    cairo_text_extents_t te; cairo_text_extents(est_mt_cm(), b, &te);
    double x = est_mt.tx + te.x_advance, lim = est_mt.tx + est_mt.maxw;
    return est_mt.maxw > 0 && x > lim ? lim : x;
}
static int est_mt_idx(double x) {   /* limite de letra (UTF-8) mais perto de x */
    int n = (int)strlen(est_mt.txt), melhor = 0; double dm = 1e9;
    for (int i = 0; i <= n; i++) {
        if (i < n && ((unsigned char)est_mt.txt[i] & 0xC0) == 0x80) continue;
        double dd = fabs(est_mt_xde(i) - x); if (dd < dm) { dm = dd; melhor = i; }
    }
    return melhor;
}
static int est_mt_sep(unsigned char ch) { return ch == ' ' || (ch && strchr("/:.@?&=#,;()[]{}<>\"'|\\\t", ch)); }
static int est_mt_prox(int i) { int n = (int)strlen(est_mt.txt); if (i < n) i++; while (i < n && ((unsigned char)est_mt.txt[i] & 0xC0) == 0x80) i++; return i; }
static int est_mt_ant(int i) { if (i > 0) i--; while (i > 0 && ((unsigned char)est_mt.txt[i] & 0xC0) == 0x80) i--; return i; }
static void est_mt_palavra(int i, int *a, int *b) {   /* palavra que contém o byte i (separadores: espaço e / : . @ ? & = # , ; …: "foto" em foto.jpg) */
    const char *t = est_mt.txt; int n = (int)strlen(t);
    if (!n) { *a = *b = 0; return; }
    if (i >= n) i = est_mt_ant(n);
    if (est_mt_sep(t[i]) && i > 0 && !est_mt_sep(t[i - 1])) i = est_mt_ant(i);
    int x = i, y = i;
    while (x > 0 && !est_mt_sep(t[x - 1])) x--;
    while (y < n && !est_mt_sep(t[y])) y++;
    if (x == y) y = est_mt_prox(x);   /* tocou num separador: ele mesmo */
    *a = x; *b = y;
}
static void est_mt_posiciona(void) {   /* a barra fica em cima do campo, no meio da seleção */
    if (!est_mt.tem) return;
    est_mt.x = est_mt.tudo && !est_mt.senha ? (est_mt_xde(est_mt.ini) + est_mt_xde(est_mt.fim)) / 2 : est_mt.x;
    est_mt.y = est_mt.topo;
}
/* desenho do campo em foco (chamar ANTES do texto): guarda a geometria e realça a seleção */
static __attribute__((unused)) void est_mt_campo(cairo_t *c, const char *txt, const char *desenhado, double tx, double base,
                                                 double tam, double maxw, double topo, double alt) {
    const char *dz = desenhado ? desenhado : txt;
    tam *= EST_FONTE;   /* o mesmo encolhimento do est_texto */
    cairo_save(c); cairo_select_font_face(c, EST_FACE, 0, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(c, tam); cairo_text_extents_t te; cairo_text_extents(c, dz, &te);
    while (maxw > 0 && te.x_advance > maxw && tam > 8) { tam -= 0.5; cairo_set_font_size(c, tam); cairo_text_extents(c, dz, &te); }
    snprintf(est_mt.txt, sizeof est_mt.txt, "%s", txt);
    est_mt.tem = 1; est_mt.tx = tx; est_mt.base = base; est_mt.tam = tam; est_mt.maxw = maxw; est_mt.topo = topo; est_mt.alt = alt;
    int n = (int)strlen(est_mt.txt);
    if (est_mt.tudo && !n) est_mt.tudo = 0;
    if (est_mt.tudo) {
        double x0, x1;
        if (est_mt.senha) { x0 = tx; x1 = tx + (te.x_advance < maxw || maxw <= 0 ? te.x_advance : maxw); }
        else {
            if (est_mt.fim > n) est_mt.fim = n;
            if (est_mt.ini >= est_mt.fim) { est_mt.tudo = 0; cairo_restore(c); return; }
            x0 = est_mt_xde(est_mt.ini); x1 = est_mt_xde(est_mt.fim);
        }
        est_cor(c, T.destaque, 0.38); cairo_rectangle(c, x0 - 1, topo, x1 - x0 + 2, alt); cairo_fill(c);
    }
    cairo_restore(c);
}
/* menu de texto (Copiar/Colar/…; 25/12, docs/36 "Menu de texto"): UMA pílula discreta com as ações só em texto,
   separadores finos e a fonte global — como a barra do Android, o menu de edição do iOS e o popover do GNOME. Usada
   pelo brisa-texto (apps de fora), pelo est_mt (campos dos nossos apps) e pelo Notas. Calcula o tamanho em bw/bh
   (sem desenhar) quando c == NULL; maxw tem de ser o MESMO na medida e no desenho. Rótulo que não cabe: curto 1/2
   do curtos.txt; ainda sem caber: quebra em mais fileiras. Item com 44 px de altura (alvo de toque ≥ 36) e ≥ 48 de
   largura; a zona do toque é o item inteiro. cor[] fica pela compatibilidade (as ações não têm mais cor própria).
   Retrô/Anos 90 (EST_98): placa cinza em relevo, texto escuro, separadores entalhados, item apertado em azul. */
#define EST_BARRA_H 44
#define EST_BARRA_G 0
#define EST_BARRA_PAD 16
static __attribute__((unused)) void est_barra(cairo_t *c, cairo_t *mede, double x0, double y0, double maxw, int n,
                                              const char **rot, const char **cor, const int *id, int apertado,
                                              double *bw, double *bh) {
    (void)cor;
    enum { MAXB = 12 };
    if (n > MAXB) n = MAXB;
    const char *t[MAXB]; double w[MAXB], tot = 0, px = 14 * EST_FONTE;
    for (int i = 0; i < n; i++) {
        t[i] = rot[i]; w[i] = est_mede_px(mede, t[i], px, 0) + 2 * EST_BARRA_PAD; if (w[i] < 48) w[i] = 48; tot += w[i];
    }
    for (int nivel = 1; nivel <= 2 && tot > maxw; nivel++) {   /* não cabe numa fileira: abreviações, do maior para o menor */
        for (int k = 0; k < n && tot > maxw; k++) {
            int m = -1;
            for (int i = 0; i < n; i++) { const char *a = est_curto(rot[i], nivel); if (a && strcmp(a, t[i]) && (m < 0 || w[i] > w[m])) m = i; }
            if (m < 0) break;
            const char *a = est_curto(rot[m], nivel); double nw = est_mede_px(mede, a, px, 0) + 2 * EST_BARRA_PAD; if (nw < 48) nw = 48;
            tot += nw - w[m]; w[m] = nw; t[m] = a;
        }
    }
    /* fileiras */
    int fil[MAXB]; double larg = 0, x = 0; int nf = 1;
    for (int i = 0; i < n; i++) {
        if (x > 0 && x + w[i] > maxw) { if (x > larg) larg = x; x = 0; nf++; }
        fil[i] = nf - 1; x += w[i];
    }
    if (x > larg) larg = x;
    larg = ceil(larg); double alt = nf * EST_BARRA_H;
    if (bw) *bw = larg;
    if (bh) *bh = alt;
    if (!c) return;
    /* itens de cada fileira esticados até a largura da pílula (fileiras de baixo alinhadas pela da mais larga) */
    double xs[MAXB], ws[MAXB];
    for (int f = 0; f < nf; f++) {
        double sw = 0; int ni = 0; for (int i = 0; i < n; i++) if (fil[i] == f) { sw += w[i]; ni++; }
        double extra = ni ? (larg - sw) / ni : 0, xx = x0;
        for (int i = 0; i < n; i++) if (fil[i] == f) { xs[i] = xx; ws[i] = w[i] + extra; xx += ws[i]; }
    }
    const char *fundo, *txt, *linha; double alin;
    if (EST_98) { fundo = T.cartao; txt = T.texto; linha = EST_REL.sombra2; alin = 1; }
    else if (T.escuro) { fundo = T.cartao; txt = T.texto; linha = "#ffffff"; alin = 0.16; }
    else { fundo = T.barra; txt = T.barra_txt; linha = "#ffffff"; alin = 0.22; }
    cairo_save(c);
    if (EST_98) { est_cor(c, fundo, 1); cairo_rectangle(c, x0, y0, larg, alt); cairo_fill(c); est_relevo3d(c, x0, y0, larg, alt, 0); }
    else {
        est_cor(c, "#000000", T.escuro ? 0.30 : 0.16); est_ret(c, x0 + 1, y0 + 2, larg, alt, 12); cairo_fill(c);   /* sombra curta */
        est_cor(c, fundo, 1); est_ret(c, x0, y0, larg, alt, 12); cairo_fill(c);
        if (T.escuro) { est_cor(c, "#ffffff", 0.10); cairo_set_line_width(c, 1); est_ret(c, x0 + 0.5, y0 + 0.5, larg - 1, alt - 1, 12); cairo_stroke(c); }
        est_ret(c, x0, y0, larg, alt, 12); cairo_clip(c);
    }
    for (int i = 0; i < n; i++) {
        double iy = y0 + fil[i] * EST_BARRA_H, ix = xs[i];
        if (i == apertado) {
            if (EST_98) { est_cor(c, T.destaque, 1); cairo_rectangle(c, ix + 3, iy + 3, ws[i] - 6, EST_BARRA_H - 6); }
            else { est_cor(c, "#ffffff", T.escuro ? 0.12 : 0.18); cairo_rectangle(c, ix, iy, ws[i], EST_BARRA_H); }
            cairo_fill(c);
        }
        if (i > 0 && fil[i - 1] == fil[i]) {   /* separador fino entre itens */
            if (EST_98) { est_cor(c, EST_REL.sombra2, 1); cairo_rectangle(c, floor(ix) - 1, iy + 9, 1, EST_BARRA_H - 18); cairo_fill(c);
                          est_cor(c, EST_REL.luz, 1); cairo_rectangle(c, floor(ix), iy + 9, 1, EST_BARRA_H - 18); cairo_fill(c); }
            else { est_cor(c, linha, alin); cairo_rectangle(c, floor(ix), iy + 11, 1, EST_BARRA_H - 22); cairo_fill(c); }
        }
        est_cor(c, EST_98 && i == apertado ? "#ffffff" : txt, 1);
        est_fonte_de(c, px, 0);
        double tw = est_mede_px(c, t[i], px, 0);
        if (tw > ws[i] - 8) est_rotulo(c, t[i], ix + ws[i] / 2, iy + EST_BARRA_H / 2.0 + px * 0.36, ws[i] - 8, 14, 0, 1);
        else { cairo_move_to(c, ix + (ws[i] - tw) / 2, iy + EST_BARRA_H / 2.0 + px * 0.36); cairo_show_text(c, t[i]); cairo_new_path(c); }
        if (id) zona(ix, iy, ws[i], EST_BARRA_H, id[i]);
    }
    for (int f = 1; f < nf; f++) {   /* linha entre fileiras */
        double ly = floor(y0 + f * EST_BARRA_H);
        if (EST_98) { est_cor(c, EST_REL.sombra2, 1); cairo_rectangle(c, x0 + 4, ly - 1, larg - 8, 1); cairo_fill(c); est_cor(c, EST_REL.luz, 1); cairo_rectangle(c, x0 + 4, ly, larg - 8, 1); cairo_fill(c); }
        else { est_cor(c, linha, alin); cairo_rectangle(c, x0, ly, larg, 1); cairo_fill(c); }
    }
    cairo_restore(c);
}
static void est_mt_move(double x) {   /* arrasto: estende a seleção até x (alças: x + deslocamento do dedo) */
    int i = est_mt_idx(x + est_mt.off);
    est_mt.dx = x + est_mt.off;
    if (est_mt.arrasta == 3) {
        if (i < est_mt.a_ini) { est_mt.ini = i; est_mt.fim = est_mt.a_fim; }
        else if (i > est_mt.a_fim) { est_mt.ini = est_mt.a_ini; est_mt.fim = i; }
        else { est_mt.ini = est_mt.a_ini; est_mt.fim = est_mt.a_fim; }
    } else if (est_mt.arrasta == 1) est_mt.ini = i < est_mt.fim ? i : est_mt_ant(est_mt.fim);
    else if (est_mt.arrasta == 2) est_mt.fim = i > est_mt.ini ? i : est_mt_prox(est_mt.ini);
    est_mt.tudo = est_mt.fim > est_mt.ini;
}
/* laço do arrasto (o dedo continua na tela): segue o ponteiro até soltar o botão 1. Prende o ponteiro na janela;
   sem evento por 3 s confere se o botão ainda está apertado (nunca fica preso). Expose redesenha. */
static void est_mt_arrasto(int modo) {
    Display *dp = est_mt_dp; if (!dp || !est_mt_redesenha) return;
    Window r, f; int rx, ry, wx, wy; unsigned m;
    if (!XQueryPointer(dp, est_mt_win, &r, &f, &rx, &ry, &wx, &wy, &m) || !(m & Button1Mask)) return;
    const long MASC = ButtonMotionMask | PointerMotionMask | ButtonReleaseMask;
    int g = XGrabPointer(dp, est_mt_win, False, MASC, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
    est_mt.arrasta = modo; est_mt.dx = wx + est_mt.off; est_mt_redesenha();
    for (;;) {
        XEvent e;
        if (!XCheckMaskEvent(dp, MASC | ExposureMask, &e)) {
            struct pollfd pf = {ConnectionNumber(dp), POLLIN, 0};
            if (poll(&pf, 1, 3000) == 0 && (!XQueryPointer(dp, est_mt_win, &r, &f, &rx, &ry, &wx, &wy, &m) || !(m & Button1Mask))) break;
            continue;
        }
        if (e.type == Expose) { if (!e.xexpose.count) est_mt_redesenha(); continue; }
        if (e.type == ButtonRelease) { if (e.xbutton.button == 1) break; continue; }
        if (e.type == MotionNotify) {
            while (XCheckMaskEvent(dp, ButtonMotionMask | PointerMotionMask, &e)) ;   /* só o último ponto */
            est_mt_move(e.xmotion.x); est_mt_redesenha();
        }
    }
    if (g == GrabSuccess) XUngrabPointer(dp, CurrentTime);
    est_mt.arrasta = 0; est_mt.off = 0; est_mt_posiciona(); est_mt_redesenha();
}
/* toque longo (botão 3) no campo em foco: seleciona a palavra sob o dedo e, com o dedo ainda na tela, segue o arrasto */
static __attribute__((unused)) void est_mt_abre(int x, int y, int senha) {
    est_mt.aberto = 1; est_mt.x = x; est_mt.y = y; est_mt.senha = senha; est_mt.arrasta = 0; est_mt.off = 0;
    int n = (int)strlen(est_mt.txt);
    if (!est_mt.tem || !n || y < est_mt.topo - 24 || y > est_mt.topo + est_mt.alt + 24) return;
    if (senha) { est_mt.tudo = 1; est_mt.ini = 0; est_mt.fim = n; est_mt_posiciona(); return; }
    if (x > est_mt_xde(n) + 24) { est_mt.tudo = 0; return; }   /* depois do fim do texto: só Colar/Selecionar tudo */
    est_mt_palavra(est_mt_idx(x), &est_mt.a_ini, &est_mt.a_fim);
    est_mt.ini = est_mt.a_ini; est_mt.fim = est_mt.a_fim; est_mt.tudo = est_mt.fim > est_mt.ini;
    est_mt_posiciona();
    if (est_mt.tudo) est_mt_arrasto(3);
}
/* alça de seleção: gota com a ponta para cima em (x, y) (logo abaixo do texto); visível ~22 px, toque 48+ px */
static __attribute__((unused)) void est_alca(cairo_t *c, double x, double y, const char *cor) {
    est_cor(c, cor, 1);
    cairo_move_to(c, x, y); cairo_line_to(c, x + 8.5, y + 9); cairo_line_to(c, x - 8.5, y + 9); cairo_close_path(c); cairo_fill(c);
    cairo_arc(c, x, y + 15, 11, 0, 2 * M_PI); cairo_fill(c);
    est_cor(c, "#ffffff", 0.9); cairo_arc(c, x, y + 15, 4, 0, 2 * M_PI); cairo_fill(c);
}
/* lupa 2× do campo acima do dedo (só durante o arrasto) */
static void est_mt_lupa(cairo_t *c, int w) {
    double cx = est_mt.dx, cy = est_mt.topo + est_mt.alt / 2, lw = 168, lh = 64;
    double lx = cx - lw / 2, ly = est_mt.topo - lh - 18;
    if (lx < 4) lx = 4;
    if (lx + lw > w - 4) lx = w - 4 - lw;
    if (ly < 4) ly = est_mt.topo + est_mt.alt + 40;   /* sem espaço em cima: abaixo das alças */
    cairo_save(c);
    est_cor(c, "#000000", 0.25); est_ret(c, lx + 2, ly + 3, lw, lh, 14); cairo_fill(c);
    est_ret(c, lx, ly, lw, lh, 14); cairo_clip(c);
    est_cor(c, T.escuro ? "#0e151d" : "#ffffff", 1); cairo_paint(c);
    cairo_translate(c, lx + lw / 2, ly + lh / 2); cairo_scale(c, 2, 2); cairo_translate(c, -cx, -cy);
    if (est_mt.tudo) { double x0 = est_mt_xde(est_mt.ini), x1 = est_mt_xde(est_mt.fim);
        est_cor(c, T.destaque, 0.38); cairo_rectangle(c, x0 - 1, est_mt.topo, x1 - x0 + 2, est_mt.alt); cairo_fill(c); }
    est_cor(c, T.texto, 1); cairo_select_font_face(c, EST_FACE, 0, CAIRO_FONT_WEIGHT_NORMAL); cairo_set_font_size(c, est_mt.tam);
    cairo_move_to(c, est_mt.tx, est_mt.base); cairo_show_text(c, est_mt.txt);
    double px = est_mt_xde(est_mt.arrasta == 1 ? est_mt.ini : est_mt.fim);
    est_cor(c, T.destaque, 1); cairo_rectangle(c, px - 0.75, est_mt.topo + 1, 1.5, est_mt.alt - 2); cairo_fill(c);
    cairo_restore(c);
    est_cor(c, T.destaque, 1); cairo_set_line_width(c, 2); est_ret(c, lx + 1, ly + 1, lw - 2, lh - 2, 13); cairo_stroke(c);
}
static __attribute__((unused)) void est_mt_desenha(cairo_t *c, int w, int h) {
    if (!est_mt.aberto) return;
    int sel = est_mt.tudo && est_mt.tem;
    if (sel && !est_mt.senha) {   /* alças: ponta logo abaixo do texto */
        double ya = est_mt.base + 5, x0 = est_mt_xde(est_mt.ini), x1 = est_mt_xde(est_mt.fim);
        est_alca(c, x0, ya, T.destaque); est_alca(c, x1, ya, T.destaque);
        if (!est_mt.arrasta) {   /* área de toque 48 px (+6 da zona): a alça mais perto do dedo ganha */
            double meio = (x0 + x1) / 2, e0 = x0 + 24 < meio ? x0 + 24 : meio, d1 = x1 - 24 > meio ? x1 - 24 : meio;
            zona(x0 - 24, ya - 8, e0 - (x0 - 24), 48, 9010);   /* alças juntas: dividem no meio */
            zona(d1, ya - 8, x1 + 24 - d1, 48, 9011);
        }
    }
    if (est_mt.arrasta) { if (sel && !est_mt.senha) est_mt_lupa(c, w); return; }   /* durante o arrasto: sem barra */
    const char *rot[5], *cor[5]; int id[5], n = 0, tudo_sel = sel && (est_mt.senha || (est_mt.ini == 0 && est_mt.fim >= (int)strlen(est_mt.txt)));
    /* 25/12 (menu de texto): só o que dá para fazer — Colar só com algo na área de transferência */
    int colar = !est_mt_dp || XGetSelectionOwner(est_mt_dp, XInternAtom(est_mt_dp, "CLIPBOARD", False)) != None;
    if (sel && !est_mt.senha) { rot[n] = EST_TR("Recortar"); cor[n] = T.destaque; id[n++] = 9004;
                                rot[n] = EST_TR("Copiar"); cor[n] = T.destaque; id[n++] = 9001; }
    if (colar) { rot[n] = EST_TR("Colar"); cor[n] = T.ok; id[n++] = 9002; }
    if (sel) { rot[n] = EST_TR("Apagar"); cor[n] = T.perigo; id[n++] = 9005; }
    if (!tudo_sel) { rot[n] = EST_TR("Selecionar tudo"); cor[n] = "#5b7894"; id[n++] = 9003; }
    if (!n) return;
    double mw, mh; est_barra(NULL, c, 0, 0, w - 8, n, rot, cor, id, -1, &mw, &mh);
    double mx = est_mt.x - mw / 2, my = est_mt.y - mh - 12;     /* acima do campo (o dedo cobre o que está embaixo) */
    if (my < 4) my = (est_mt.tem ? est_mt.topo + est_mt.alt : est_mt.y) + 40;   /* sem espaço: abaixo das alças */
    if (mx < 4) mx = 4;
    if (mx + mw > w - 4) mx = w - 4 - mw;
    if (my + mh > h - 4) my = h - 4 - mh;
    est_barra(c, c, mx, my, w - 8, n, rot, cor, id, -1, NULL, NULL);   /* a pílula tem fundo e sombra próprios */
}
/* texto → área de transferência sem processo novo: grava na propriedade _ESTACAO_AREA_TRANSF da raiz e avisa o
   brisa-texto (dono da seleção _BRISA_TEXTO) com uma ClientMessage. Sem o daemon: cai no "brisa-texto --copia". */
static void est_copia_dp_(Display *dp, const char *txt, int secreto);
static __attribute__((unused)) void est_copia_dp(Display *dp, const char *txt) { est_copia_dp_(dp, txt, 0); }
/* texto secreto (21/12, C13): vira o texto atual, mas o brisa-texto 2.3+ NÃO o guarda no histórico do copiar (senhas) */
static __attribute__((unused)) void est_copia_secreta_dp(Display *dp, const char *txt) { est_copia_dp_(dp, txt, 1); }
static __attribute__((unused)) void est_copia_dp_(Display *dp, const char *txt, int secreto) {
    Window dono = dp ? XGetSelectionOwner(dp, XInternAtom(dp, "_BRISA_TEXTO", False)) : None;
    if (dono != None) {
        Window raiz = DefaultRootWindow(dp);
        XChangeProperty(dp, raiz, XInternAtom(dp, "_ESTACAO_AREA_TRANSF", False), XInternAtom(dp, "UTF8_STRING", False), 8,
                        PropModeReplace, (const unsigned char *)txt, (int)strlen(txt));
        XEvent e; memset(&e, 0, sizeof e);
        e.xclient.type = ClientMessage; e.xclient.window = dono; e.xclient.format = 32;
        e.xclient.message_type = XInternAtom(dp, "_BRISA_TEXTO_COPIA", False); e.xclient.data.l[0] = secreto;
        XSendEvent(dp, dono, False, NoEventMask, &e); XFlush(dp);
        return;
    }
    char arq[64]; snprintf(arq, sizeof arq, "/tmp/est-copia-%d", (int)getpid());
    FILE *f = fopen(arq, "w"); if (!f) return; fputs(txt, f); fclose(f);
    char cmd[160]; snprintf(cmd, sizeof cmd, "brisa-texto --copia%s < %s; rm -f %s", secreto ? " --secreto" : "", arq, arq); est_executa(cmd);
}
static __attribute__((unused)) void est_copia(const char *txt) {   /* compatível (sem Display: abre um rápido) */
    Display *dp = XOpenDisplay(NULL); est_copia_dp(dp, txt); if (dp) XCloseDisplay(dp);
}
static void est_mt_faixa(const char *campo, int *a, int *b) {   /* a seleção em bytes do campo (senha: tudo) */
    int n = (int)strlen(campo);
    if (est_mt.senha) { *a = 0; *b = n; return; }
    *a = est_mt.ini < 0 ? 0 : est_mt.ini > n ? n : est_mt.ini; *b = est_mt.fim > n ? n : est_mt.fim; if (*b < *a) *b = *a;
}
static void est_mt_tira(char *campo, int a, int b) { memmove(campo + a, campo + b, strlen(campo + b) + 1); }
/* Colar no lugar da seleção (sem seleção: no fim, como sempre). Devolve os bytes colados. */
static __attribute__((unused)) int est_mt_cola(Display *dp, Window w, char *campo, size_t n) {
    int a = (int)strlen(campo), b = a;
    if (est_mt.tudo) est_mt_faixa(campo, &a, &b);
    char *cauda = strdup(campo + b); if (!cauda) return 0;
    campo[a] = 0; size_t nc = strlen(cauda);
    int r = est_cola(dp, w, campo, n > nc ? n - nc : 1);
    strncat(campo, cauda, n - 1 - strlen(campo)); free(cauda);
    est_mt.tudo = 0; return r;
}
static __attribute__((unused)) int est_mt_toque(int z, Display *dp, Window w, char *campo, size_t n) {
    if (z == 9010 || z == 9011) return 1;   /* tocou a alça sem arrastar: continua aberta */
    if (z == 9003) {   /* Selecionar tudo: a barra continua (Copiar/Recortar/Apagar) */
        int l = (int)strlen(campo);
        if (l) { est_mt.tudo = 1; est_mt.ini = 0; est_mt.fim = l; if (!est_mt.senha) snprintf(est_mt.txt, sizeof est_mt.txt, "%s", campo); est_mt_posiciona(); }
        return 1;
    }
    est_mt.aberto = 0;
    int a, b; est_mt_faixa(campo, &a, &b); int sel = est_mt.tudo && b > a;
    if ((z == 9001 || z == 9004) && !est_mt.senha) {
        char *t = sel ? strndup(campo + a, b - a) : strdup(campo);
        if (t) { est_copia_dp(dp, t); free(t); }
        if (z == 9004) { if (sel) est_mt_tira(campo, a, b); else campo[0] = 0; }
        est_mt.tudo = 0; return 1;
    }
    if (z == 9005) { if (sel) est_mt_tira(campo, a, b); est_mt.tudo = 0; return 1; }
    if (z == 9002) { est_mt_cola(dp, w, campo, n); return 1; }
    est_mt.tudo = 0;   /* toque fora: desmarca */
    return 0;
}
/* olho para mostrar/esconder a senha (pedido do Alan, 29/11): est_ver_senha vale para o campo aberto;
   o app zera ao fechar o campo. est_olho desenha o botão (área de toque: o app registra a zona). */
static int est_ver_senha;
static __attribute__((unused)) void est_olho(cairo_t *c, double x, double y, double s) {   /* x,y = canto; s = lado */
    double cx = x + s / 2, cy = y + s / 2, r = s * 0.30;
    est_cor(c, T.texto2, 1); cairo_set_line_width(c, 2); cairo_new_path(c);   /* sem o traço desde o fim do texto (22/12) */
    cairo_save(c); cairo_translate(c, cx, cy); cairo_scale(c, 1, 0.6); cairo_arc(c, 0, 0, r * 1.3, 0, 2 * M_PI); cairo_restore(c); cairo_stroke(c);
    cairo_arc(c, cx, cy, r * 0.45, 0, 2 * M_PI); cairo_fill(c);
    if (!est_ver_senha) { cairo_move_to(c, cx - r * 1.3, cy + r * 1.0); cairo_line_to(c, cx + r * 1.3, cy - r * 1.0); cairo_stroke(c); }
}
/* 🔑 Senhas integrado (22/12): ao lado do olho, os campos de senha ganham a chave. Tocar chama "senhas escolher"
   (Brisa Senhas, da loja) e a senha escolhida chega PELO CANO (nunca por arquivo) direto no campo do app.
   est_tem_senhas(): 1 se o Senhas está instalado (comando no PATH; relido a cada 10 s): sem ele o app não mostra a chave.
   est_chave(cr, x, y, s): desenha a chave (x,y = canto, s = lado; o app registra a zona).
   est_senha_do_cofre(dp, w, campo, n): espera o usuário escolher; 1 = preencheu; 0 = cancelou (campo intacto).
   Teste automático: com EST_CHAVE_ESTADO=<arq> a chave grava onde foi desenhada ("chave=cx cy") e o resultado vai
   para <arq>.res ("preencheu=<letras>" ou "cancelou") — só o tamanho, nunca a senha. */
static __attribute__((unused)) int est_tem_senhas(void) {
    static int tem = -1; static time_t quando; time_t ag = time(NULL);
    if (tem >= 0 && ag - quando < 10) return tem;
    quando = ag; tem = 0;
    const char *p = getenv("PATH"); if (!p || !*p) p = "/usr/bin:/bin";
    while (*p && !tem) {
        size_t n = strcspn(p, ":"); char a[320];
        if (n && n < 300) { snprintf(a, sizeof a, "%.*s/senhas", (int)n, p); tem = !access(a, X_OK); }
        p += n; if (*p == ':') p++;
    }
    return tem;
}
static __attribute__((unused)) void est_chave(cairo_t *c, double x, double y, double s) {
    double cx = x + s * 0.34, cy = y + s / 2, r = s * 0.15;
    est_cor(c, T.texto2, 1); cairo_set_line_width(c, 2.2); cairo_new_path(c);
    cairo_arc(c, cx, cy, r, 0, 2 * M_PI); cairo_stroke(c);   /* argola */
    cairo_move_to(c, cx + r, cy); cairo_line_to(c, x + s * 0.84, cy);   /* haste e dentes */
    cairo_move_to(c, x + s * 0.72, cy); cairo_line_to(c, x + s * 0.72, cy + s * 0.13);
    cairo_move_to(c, x + s * 0.82, cy); cairo_line_to(c, x + s * 0.82, cy + s * 0.17); cairo_stroke(c);
    const char *e = getenv("EST_CHAVE_ESTADO");
    if (e && *e) { FILE *f = fopen(e, "w"); if (f) { fprintf(f, "chave=%.0f %.0f\n", x + s / 2, y + s / 2); fclose(f); } }
}
static __attribute__((unused)) int est_senha_do_cofre(Display *dp, Window w, char *campo, size_t n) {
    if (!est_tem_senhas() || n < 2) return 0;
    char s[512]; int r = est_le_cmd("exec senhas escolher 2>/dev/null", s, sizeof s, 900);
    size_t l = r > 0 ? strcspn(s, "\n") : 0; s[l] = 0;   /* uma linha só: a senha */
    if (l && l < n) { memcpy(campo, s, l + 1); est_ver_senha = 0; }
    memset(s, 0, sizeof s);
    if (dp) { XRaiseWindow(dp, w); est_foca(dp, w); }
    const char *e = getenv("EST_CHAVE_ESTADO");
    if (e && *e) { char a[300]; snprintf(a, sizeof a, "%s.res", e); FILE *f = fopen(a, "a");
        if (f) { if (l && l < n) fprintf(f, "preencheu=%d\n", (int)l); else fprintf(f, "cancelou\n"); fclose(f); } }
    return l && l < n;
}
/* tecla com seleção: apaga a seleção (o caractere digitado vai depois, no fim, como sempre). 1 = apagou */
static __attribute__((unused)) int est_mt_substitui(char *campo) {
    if (!est_mt.tudo) return 0;
    int a, b; est_mt_faixa(campo, &a, &b); est_mt_tira(campo, a, b); est_mt.tudo = 0; est_mt.aberto = 0; return 1;
}
/* ButtonPress do botão 1 com a barra aberta: se for numa alça, arrasta (o laço consome o soltar). 1 = tratou */
static __attribute__((unused)) int est_mt_aperta(int x, int y) {
    if (!est_mt.aberto || !est_mt.tudo || est_mt.senha || !est_mt.tem) return 0;
    int z = zona_em(x, y); if (z != 9010 && z != 9011) return 0;
    est_mt.off = est_mt_xde(z == 9010 ? est_mt.ini : est_mt.fim) - x;
    est_mt_arrasto(z == 9010 ? 1 : 2);
    return 1;
}
static __attribute__((unused)) void est_mt_realce(cairo_t *c, double x, double y, double w, double h) {
    if (!est_mt.tudo || w <= 0) return;
    est_cor(c, T.destaque, 0.30); cairo_rectangle(c, x, y, w, h); cairo_fill(c);
}
#endif
/* retorno visual ao tocar: escurece o botão/zona sob o dedo na hora (o redesenho ao soltar desfaz).
   Chamar no ButtonPress e depois XFlush. */
static __attribute__((unused)) void est_realca(cairo_t *c, cairo_surface_t *s, int x, int y) {
    for (int i = est_nz - 1; i >= 0; i--) {
        EstZona *z = &est_z[i];
        if (x >= z->x && x < z->x + z->w && y >= z->y && y < z->y + z->h) {
            cairo_save(c);
            if (EST_98) {   /* C98: o que está sob o dedo "afunda" (relevo invertido) */
                cairo_set_source_rgba(c, 0, 0, 0, 0.12); cairo_rectangle(c, z->x + 6, z->y + 6, z->w - 12, z->h - 12); cairo_fill(c);
                est_relevo3d(c, z->x + 6, z->y + 6, z->w - 12, z->h - 12, 1);
            } else { cairo_set_source_rgba(c, 0, 0, 0, 0.28); est_ret(c, z->x + 6, z->y + 6, z->w - 12, z->h - 12, 12); cairo_fill(c); }
            cairo_restore(c);
            cairo_surface_flush(s); return;
        }
    }
}
/* retorno genérico (onde não há zonas): círculo sob o dedo */
static __attribute__((unused)) void est_marca_toque(cairo_t *c, cairo_surface_t *s, int x, int y) {
    cairo_save(c); cairo_set_source_rgba(c, 0.18, 0.42, 0.87, 0.35); cairo_arc(c, x, y, 26, 0, 2 * M_PI); cairo_fill(c);
    cairo_restore(c); cairo_surface_flush(s);
}
/* ==== F3 (24/12/2026, docs/36 §4 e §17): tela inicial configurável — dock, barra superior e grade ====
 * Só ACRÉSCIMO (nenhuma função antiga mudou). Dados sem cairo (servem também à Sob Medida, xcb), mais o desenhista
 * comum da barra (est_barra_desenha, cairo) da Completa, da Clássica e da prévia das Configurações.
 *   est_dock_le(out, n)          lista do dock: dock@<itf> → dock → /usr/share/estacao/tela-inicial (EST_TELA_INICIAL=
 *                                troca o arquivo nos testes). "a,b,c" com os nomes dos .desktop.
 *   est_dock_tem(base)           1 se o app está no dock
 *   est_dock_alterna(base)       fixa (no fim) ou tira; grava dock@<itf> (Completa/Clássica/Sob Medida) ou dock;
 *                                devolve 1 = entrou, 0 = saiu. Quem chama avisa a casca (est_casca_avisa()).
 *   est_dock_move(base, delta)   reordena (−1 = para a esquerda); devolve 1 se mudou
 *   est_casca_avisa()            SIGHUP para lancador, brisa-classica e brisa-sobmedida (relêem dock/barra/grade/cortina)
 *   EstDock / est_dock_cfg(&dk, cel_padrao)   dock_pos (baixo|cima|esquerda|direita), dock_alinha (centro|esticado),
 *                                dock_cel (40–128; ≥ EST_ALVO_BAIXO na faixa de baixo), lidos com @itf
 *   est_dock_layout(&dk, n, W, H, topo, cel[])  vidro (dk.x/y/w/h) e as n células; quebra em fileiras/colunas
 *   EstGrade / est_grade_layout(&g, W, H, topo)  grade=CxL (curto×longo; padrão 4x7, 3x5…10x16), célula ≥ 40 px,
 *                                a fileira de baixo ≥ 56 px (senão perde uma fileira); g.nomes (grade_nomes auto|sempre|nunca)
 *   est_grade_cabe(C, L, W, H, topo)  1 se a grade cabe nesta orientação E na outra (o −/+ das Configurações)
 *   EstBarra / est_barra_le(&b, casca)  barra_esq/barra_centro/barra_dir (@itf); b.tem[item] diz o que ler (item
 *                                escondido não é lido: sem temperatura, sem sensor)
 *   est_barra_desenha(c, W, alt, &b, &dados)  desenha a barra inteira (estilo Brisa ou anos90) e preenche b.z[] com as
 *                                zonas de toque de cada item em px reais (≥ 36 px de largura)
 *   est_barra_item_em(&b, x)     item sob o x (px reais) ou -1
 */
#define EST_DOCK_PADRAO_ARQ "/usr/share/estacao/tela-inicial"
static __attribute__((unused)) void est_dock_le(char *out, size_t n) {
    const char *v = conf_le_itf("dock", NULL); out[0] = 0;
    if (v) { snprintf(out, n, "%s", v); return; }
    const char *e = getenv("EST_TELA_INICIAL"); FILE *f = fopen(e && *e ? e : EST_DOCK_PADRAO_ARQ, "r"); char l[128];
    while (f && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n \t#")] = 0; if (!l[0]) continue;
        size_t k = strlen(out); snprintf(out + k, n - k, "%s%s", k ? "," : "", l);
    }
    if (f) fclose(f);
}
static __attribute__((unused)) int est_dock_tem(const char *base) {
    char l[800], k[90]; l[0] = ','; est_dock_le(l + 1, sizeof l - 2); strcat(l, ","); snprintf(k, sizeof k, ",%s,", base);
    return strstr(l, k) != NULL;
}
static __attribute__((unused)) void est_dock_grava_(const char *v) {
    const char *itf = est_interface(); char k[48];
    if (!strcmp(itf, "completa") || !strcmp(itf, "classica") || !strcmp(itf, "sobmedida")) snprintf(k, sizeof k, "dock@%s", itf);
    else snprintf(k, sizeof k, "dock");
    conf_grava(k, v);
}
static __attribute__((unused)) int est_dock_alterna(const char *base) {
    char velho[800], novo[800] = ""; int tinha = 0; est_dock_le(velho, sizeof velho);
    for (char *s = NULL, *t = strtok_r(velho, ",", &s); t; t = strtok_r(NULL, ",", &s)) {
        if (!strcmp(t, base)) { tinha = 1; continue; }
        size_t k = strlen(novo); snprintf(novo + k, sizeof novo - k, "%s%s", k ? "," : "", t);
    }
    if (!tinha) { size_t k = strlen(novo); snprintf(novo + k, sizeof novo - k, "%s%s", k ? "," : "", base); }
    est_dock_grava_(novo); return !tinha;
}
static __attribute__((unused)) int est_dock_move(const char *base, int delta) {
    char velho[800], it[24][64]; int n = 0, p = -1; est_dock_le(velho, sizeof velho);
    for (char *s = NULL, *t = strtok_r(velho, ",", &s); t && n < 24; t = strtok_r(NULL, ",", &s)) { if (!strcmp(t, base)) p = n; snprintf(it[n++], 64, "%s", t); }
    int q = p + delta; if (p < 0 || q < 0 || q >= n) return 0;
    char tmp[64]; memcpy(tmp, it[p], 64); memcpy(it[p], it[q], 64); memcpy(it[q], tmp, 64);
    char novo[800] = ""; for (int i = 0; i < n; i++) { size_t k = strlen(novo); snprintf(novo + k, sizeof novo - k, "%s%s", i ? "," : "", it[i]); }
    est_dock_grava_(novo); return 1;
}
static __attribute__((unused)) void est_casca_avisa(void) {
    if (getenv("EST_SEM_AVISO_CASCA")) return;   /* testes: não incomodar a casca de verdade */
    est_executa("killall -q -HUP lancador brisa-classica brisa-sobmedida");
}
/* ---- dock: posição, alinhamento e célula ---- */
enum { EST_DOCK_BAIXO, EST_DOCK_CIMA, EST_DOCK_ESQ, EST_DOCK_DIR };
typedef struct { int pos, esticado, cel, esp, pad; int x, y, w, h; int filas, por_fila; } EstDock;
static __attribute__((unused)) void est_dock_cfg(EstDock *dk, int cel_padrao) {
    const char *p = conf_le_itf("dock_pos", "baixo"), *a = conf_le_itf("dock_alinha", "centro");
    memset(dk, 0, sizeof *dk);
    dk->pos = !strcmp(p, "cima") ? EST_DOCK_CIMA : !strcmp(p, "esquerda") ? EST_DOCK_ESQ : !strcmp(p, "direita") ? EST_DOCK_DIR : EST_DOCK_BAIXO;
    dk->esticado = !strcmp(a, "esticado");
    dk->cel = conf_le_itf_int("dock_cel", cel_padrao);
    if (dk->cel < 40) dk->cel = 40;
    if (dk->cel > 128) dk->cel = 128;
    if (dk->pos != EST_DOCK_CIMA && dk->cel < EST_ALVO_BAIXO) dk->cel = EST_ALVO_BAIXO;   /* faixa de baixo (deriva do toque): o dock de lado também chega nela */
    dk->esp = dk->cel >= 80 ? 8 : 4; dk->pad = dk->cel >= 80 ? 14 : 6;
}
/* cel[i] = {x, y, w, h} de cada atalho; topo = altura da barra; devolve o nº de células posicionadas */
static __attribute__((unused)) int est_dock_layout(EstDock *dk, int n, int W, int H, int topo, int cel[][4]) {
    int vert = dk->pos == EST_DOCK_ESQ || dk->pos == EST_DOCK_DIR, c = dk->cel, e = dk->esp, p = dk->pad;
    if (vert && W < H && c > 80) c = 80;   /* de lado no retrato: no máximo 80 px */
    int comp = vert ? H - topo - 24 : W - 24;               /* comprimento disponível */
    int fundo = vert ? W / 2 : (H - topo) / 2, minc = dk->pos == EST_DOCK_CIMA ? 40 : EST_ALVO_BAIXO;   /* o dock ocupa no máximo meia tela */
    int max_n, nn = n > 0 ? n : 1, por, filas, larg, prof;
    for (;;) {   /* muitos apps com célula grande: encolhe a célula até caber */
        max_n = (comp - 2 * p + e) / (c + e); if (max_n < 1) max_n = 1;
        por = nn < max_n ? nn : max_n; filas = (nn + por - 1) / por;
        larg = por * c + (por - 1) * e + 2 * p; prof = filas * c + (filas - 1) * e + 2 * p - (c >= 80 ? 6 : 0);
        if (prof <= fundo || c - 8 < minc) break;
        c -= 8; if (c < 80) { e = 4; p = 6; }
    }
    dk->por_fila = por; dk->filas = filas;
    int marg = c >= 80 ? 18 : 8;
    if (!vert) {
        dk->w = dk->esticado ? W : larg; dk->h = prof;
        dk->x = dk->esticado ? 0 : (W - larg) / 2;
        dk->y = dk->pos == EST_DOCK_CIMA ? topo + (dk->esticado ? 0 : 8) : H - prof - (dk->esticado ? 0 : marg);
    } else {
        dk->h = dk->esticado ? H - topo : larg; dk->w = prof;
        dk->y = dk->esticado ? topo : topo + (H - topo - larg) / 2;
        dk->x = dk->pos == EST_DOCK_ESQ ? (dk->esticado ? 0 : 8) : W - prof - (dk->esticado ? 0 : 8);
    }
    int ini = dk->esticado ? ((vert ? dk->h : dk->w) - (larg - 2 * p)) / 2 : p;   /* esticado: atalhos centrados no vidro */
    for (int i = 0; i < n; i++) {
        int k = i % por, f = i / por, a = ini + k * (c + e), b = p + f * (c + e);
        int hc = c >= 80 ? c - 6 : c;
        if (!vert) { cel[i][0] = dk->x + a; cel[i][1] = dk->y + b; cel[i][2] = c; cel[i][3] = hc; }
        else { cel[i][0] = dk->x + b; cel[i][1] = dk->y + a; cel[i][2] = c; cel[i][3] = hc; }
    }
    dk->cel = c; return n;
}
/* ---- grade da tela inicial ---- */
typedef struct { int curto, longo, cols, filas, cw, ch, x0, y0, nomes, recusou; } EstGrade;
static __attribute__((unused)) int est_grade_cabe(int C, int L, int W, int H, int topo) {
    if (C < 3 || L < 5 || C > 10 || L > 16 || C > L) return 0;
    for (int o = 0; o < 2; o++) {   /* esta orientação e a outra */
        int w = o ? H : W, h = (o ? W : H) - topo, cols = w >= h ? L : C, filas = w >= h ? C : L;
        if (w / cols < 40 || h / filas < 40) return 0;
    }
    return 1;
}
static __attribute__((unused)) void est_grade_layout(EstGrade *g, int W, int H, int topo) {
    memset(g, 0, sizeof *g); int C = 4, L = 7; const char *v = conf_le_itf("grade", "4x7");
    if (sscanf(v, "%dx%d", &C, &L) != 2 || !est_grade_cabe(C, L, W, H, topo)) { g->recusou = strcmp(v, "4x7") != 0; C = 4; L = 7; }
    g->curto = C; g->longo = L;
    int h = H - topo, pais = W >= h; g->cols = pais ? L : C; g->filas = pais ? C : L;
    g->cw = W / g->cols; g->ch = h / g->filas;
    while (g->ch < EST_ALVO_BAIXO && g->filas > 3 && h - (g->filas - 1) * g->ch < EST_ALVO_BAIXO) { g->filas--; g->ch = h / g->filas; }
    g->x0 = (W - g->cols * g->cw) / 2; g->y0 = topo;
    const char *nm = conf_le_itf("grade_nomes", "auto");
    g->nomes = !strcmp(nm, "sempre") ? 1 : !strcmp(nm, "nunca") ? 0 : g->ch >= 64;
}
/* ---- barra superior configurável ---- */
enum { EB_MENU, EB_RELOGIO, EB_DATA, EB_AVISOS, EB_TEMP, EB_WIFI, EB_VOLUME, EB_BATERIA, EB_TECLADO, EB_VPN, EB_MEMORIA, EB_N };
static __attribute__((unused)) const char *EB_ID[EB_N] = {"menu", "relogio", "data", "avisos", "temperatura", "wifi", "volume", "bateria", "teclado", "vpn", "memoria"};
typedef struct { int item, x0, x1; } EstBarraZona;
typedef struct {
    int zona[3][EB_N], nzona[3];   /* itens de cada zona (esquerda, centro, direita), na ordem da esquerda para a direita */
    int tem[EB_N];                 /* o item está em alguma zona (ler o dado só se tem) */
    EstBarraZona z[EB_N]; int nz;  /* zonas de toque do último desenho (px reais) */
} EstBarra;
typedef struct {
    time_t agora; char data_txt[48]; int bateria, carregando, cheia, tomada, wifi, vpn, avisos, temp_ok, temp, volume, vol_osd, teclado, ram_mb, cpu;
} EstBarraDados;
static __attribute__((unused)) const char *est_barra_padrao(const char *casca, int zona) {
    if (!strcmp(casca, "sobmedida")) return zona == 0 ? "menu,relogio,data" : zona == 1 ? "" : "volume,wifi,bateria,teclado";
    if (!strcmp(casca, "classica")) return zona == 0 ? "menu,relogio,data,teclado" : zona == 1 ? "" : "memoria,vpn,wifi,bateria";
    return zona == 0 ? "menu,relogio,data,teclado" : zona == 1 ? "" : "memoria,avisos,vpn,wifi,bateria";
}
static __attribute__((unused)) int est_barra_item_id(const char *s) { for (int i = 0; i < EB_N; i++) if (!strcmp(s, EB_ID[i])) return i; return -1; }
static __attribute__((unused)) void est_barra_le(EstBarra *b, const char *casca) {
    static const char *K[3] = {"barra_esq", "barra_centro", "barra_dir"};
    memset(b, 0, sizeof *b);
    for (int z = 0; z < 3; z++) {
        char v[200]; snprintf(v, sizeof v, "%s", conf_le_itf(K[z], est_barra_padrao(casca, z)));
        for (char *s = NULL, *t = strtok_r(v, ",", &s); t; t = strtok_r(NULL, ",", &s)) {
            int i = est_barra_item_id(t); if (i < 0 || b->tem[i]) continue;   /* item repetido: vale o 1º */
            b->zona[z][b->nzona[z]++] = i; b->tem[i] = 1;
        }
    }
}
static __attribute__((unused)) int est_barra_item_em(const EstBarra *b, int x) {
    for (int i = 0; i < b->nz; i++) if (x >= b->z[i].x0 && x < b->z[i].x1) return b->z[i].item;
    return -1;
}
/* largura lógica de um item (0 = não aparece agora: avisos sem nada novo, VPN desligada, sem temperatura…) */
static __attribute__((unused)) double est_barra_mede_(cairo_t *c, int it, const EstBarraDados *d, char *txt, size_t nt) {
    static const char *dia[] = {"dom", "seg", "ter", "qua", "qui", "sex", "sáb"};
    static const char *mes[] = {"jan", "fev", "mar", "abr", "mai", "jun", "jul", "ago", "set", "out", "nov", "dez"};
    struct tm tm; localtime_r(&d->agora, &tm); cairo_text_extents_t te; txt[0] = 0;
    switch (it) {
    case EB_MENU: return 42;
    case EB_TECLADO: return 42;
    case EB_RELOGIO: strftime(txt, nt, "%H:%M", &tm); cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 12); break;
    case EB_DATA:   /* a casca põe a data traduzida em d->data_txt; sem ela, em português */
        if (d->data_txt[0]) snprintf(txt, nt, "%s", d->data_txt); else snprintf(txt, nt, "%s, %d %s", dia[tm.tm_wday], tm.tm_mday, mes[tm.tm_mon]);
        cairo_select_font_face(c, "DejaVu Sans", 0, 0); cairo_set_font_size(c, 11); break;
    case EB_AVISOS: if (d->avisos <= 0) return 0; snprintf(txt, nt, "%d", d->avisos > 99 ? 99 : d->avisos); cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11); cairo_text_extents(c, txt, &te); return te.x_advance + 20;
    case EB_TEMP: if (!d->temp_ok) return 0; snprintf(txt, nt, "%d°", d->temp); cairo_select_font_face(c, "DejaVu Sans", 0, 0); cairo_set_font_size(c, 11); break;
    case EB_WIFI: return 20;
    case EB_VOLUME: if (d->volume < 0) return 0; snprintf(txt, nt, "%d%%", d->volume); cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11); cairo_text_extents(c, txt, &te); return te.x_advance + 18;
    case EB_BATERIA: if (d->bateria < 0) return 0; snprintf(txt, nt, "%d%%", d->bateria); cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11); cairo_text_extents(c, txt, &te); return te.x_advance + 22;
    case EB_VPN: if (!d->vpn) return 0; cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 10); cairo_text_extents(c, "VPN", &te); return te.x_advance + 16;
    case EB_MEMORIA: if (d->ram_mb <= 0 && d->cpu < 0) return 0; snprintf(txt, nt, d->cpu >= 0 ? "RAM %dM  CPU %d%%" : "RAM %dM", d->ram_mb, d->cpu); cairo_select_font_face(c, "DejaVu Sans", 0, 0); cairo_set_font_size(c, 11); break;
    }
    if (!txt[0]) return 0;
    cairo_text_extents(c, txt, &te); return te.x_advance;
}
static __attribute__((unused)) void est_barra_item_(cairo_t *c, int it, double x, double w, double L, const EstBarraDados *d, const char *txt, int c98) {
    const char *c_txt = c98 ? T.texto : "#ffffff", *c_txt2 = c98 ? T.texto2 : "#b9d0e8", *c_ok = c98 ? T.ok : "#7ee081",
               *c_per = c98 ? T.perigo : "#ff6b6b", *c_apag = c98 ? "#808080" : "#5b7894", *c_niv = c98 ? T.texto2 : "#e8eff6";
    double base = L - 5;
    switch (it) {
    case EB_MENU:
        if (c98) est_botao98(c, x, 1, 40, L - 3, "", NULL, 10, 0, 0);
        else { est_cor(c, T.destaque, 1); est_ret(c, x, 1, 40, L - 2, 5); cairo_fill(c); }
        est_cor(c, c_txt, 1);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { cairo_rectangle(c, x + 12 + j * 6, 3.5 + i * 5, 4, 3.5); cairo_fill(c); }
        break;
    case EB_TECLADO:
        if (c98) est_botao98(c, x, 1, 40, L - 3, "", NULL, 10, 0, d->teclado != 0);
        else { est_cor(c, d->teclado ? "#2e9e5b" : "#2d5a87", 1); est_ret(c, x, 1, 40, L - 2, 5); cairo_fill(c); }
        est_cor(c, c_txt, 1); cairo_set_line_width(c, 1.1); est_ret(c, x + 9, 4.5, 22, 11, 2); cairo_stroke(c);
        for (int i = 0; i < 4; i++) { cairo_rectangle(c, x + 12 + i * 4.5, 7, 2.5, 2); cairo_fill(c); }
        cairo_rectangle(c, x + 14, 11, 12, 2); cairo_fill(c);
        break;
    case EB_RELOGIO: cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 12); est_cor(c, c_txt, 1); cairo_move_to(c, x, base); cairo_show_text(c, txt); break;
    case EB_DATA: cairo_select_font_face(c, "DejaVu Sans", 0, 0); cairo_set_font_size(c, 11); est_cor(c, c_txt2, 1); cairo_move_to(c, x, base); cairo_show_text(c, txt); break;
    case EB_TEMP: cairo_select_font_face(c, "DejaVu Sans", 0, 0); cairo_set_font_size(c, 11); est_cor(c, c_txt2, 1); cairo_move_to(c, x, base); cairo_show_text(c, txt); break;
    case EB_MEMORIA: cairo_select_font_face(c, "DejaVu Sans", 0, 0); cairo_set_font_size(c, 11); est_cor(c, d->cpu > 80 ? (c98 ? T.perigo : "#ffb36b") : c_txt2, 1); cairo_move_to(c, x, base); cairo_show_text(c, txt); break;
    case EB_AVISOS:
        est_glifo(c, "sino", x + 7, L / 2.0, 13, c98 ? T.destaque : "#ffd84a", 1);
        cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11); est_cor(c, c98 ? T.destaque : "#ffd84a", 1);
        cairo_move_to(c, x + 17, base); cairo_show_text(c, txt); break;
    case EB_VOLUME: {
        double cx = x + 6, cy = L / 2.0; est_cor(c, d->vol_osd ? (c98 ? T.destaque : "#ffe08a") : c_txt, 1);
        cairo_move_to(c, cx - 5, cy - 2.5); cairo_line_to(c, cx - 2, cy - 2.5); cairo_line_to(c, cx + 2, cy - 6); cairo_line_to(c, cx + 2, cy + 6);
        cairo_line_to(c, cx - 2, cy + 2.5); cairo_line_to(c, cx - 5, cy + 2.5); cairo_close_path(c); cairo_fill(c);
        cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11); cairo_move_to(c, x + 15, base); cairo_show_text(c, txt); break; }
    case EB_BATERIA: {
        double bx = x; int cap = d->bateria;
        est_cor(c, c_txt, 1); cairo_set_line_width(c, 1.2); est_ret(c, bx, 4, 16, 10, 2); cairo_stroke(c);
        cairo_rectangle(c, bx + 16, 7, 2, 4); cairo_fill(c);
        est_cor(c, d->carregando ? c_ok : cap < 20 ? c_per : c_niv, 1); cairo_rectangle(c, bx + 2, 6, 12.0 * cap / 100, 6); cairo_fill(c);
        if (d->tomada && !d->carregando && !c98) {
            est_cor(c, "#1f3b57", 1); cairo_rectangle(c, bx + 3, 5, 11, 8); cairo_fill(c);
            est_cor(c, "#ffd84a", 1); cairo_rectangle(c, bx + 5, 6.5, 4, 5); cairo_fill(c);
            cairo_rectangle(c, bx + 9, 7.2, 3, 1.2); cairo_fill(c); cairo_rectangle(c, bx + 9, 9.8, 3, 1.2); cairo_fill(c);
            cairo_rectangle(c, bx + 3, 8.5, 2, 1.2); cairo_fill(c);
        }
        if (d->carregando) {
            if (!c98) { est_cor(c, "#1f3b57", 1); cairo_set_line_width(c, 3);
                cairo_move_to(c, bx + 9, 3); cairo_line_to(c, bx + 6, 10); cairo_line_to(c, bx + 10, 9); cairo_line_to(c, bx + 7, 16); cairo_stroke(c); }
            est_cor(c, "#ffd84a", 1); cairo_move_to(c, bx + 10, 2); cairo_line_to(c, bx + 5, 10); cairo_line_to(c, bx + 9, 10);
            cairo_line_to(c, bx + 6, 17); cairo_line_to(c, bx + 12, 8); cairo_line_to(c, bx + 8, 8); cairo_close_path(c); cairo_fill(c);
        }
        cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 11); est_cor(c, c_txt, 1);
        cairo_move_to(c, bx + 22, base); cairo_show_text(c, txt); break; }
    case EB_WIFI: {
        int q = d->wifi; double cx = x + 10, cy = L - 3;
        for (int i = 0; i < 4; i++) {
            est_cor(c, q >= 0 && i < q ? c_txt : c_apag, 1);
            if (i == 0) { cairo_arc(c, cx, cy - 1, 1.6, 0, 2 * M_PI); cairo_fill(c); continue; }
            cairo_set_line_width(c, 1.6); cairo_new_sub_path(c); cairo_arc(c, cx, cy, 3.6 * i + 1, -M_PI * 0.75, -M_PI * 0.25); cairo_stroke(c);
        }
        if (q < 0) { est_cor(c, c_per, 1); cairo_set_line_width(c, 1.8); cairo_move_to(c, cx + 3, cy - 9); cairo_line_to(c, cx + 9, cy - 3);
            cairo_move_to(c, cx + 9, cy - 9); cairo_line_to(c, cx + 3, cy - 3); cairo_stroke(c); }
        break; }
    case EB_VPN: {
        double lx = x + 5; est_cor(c, c_ok, 1); cairo_set_line_width(c, 1.5);
        cairo_rectangle(c, lx - 5, 8, 10, 8); cairo_fill(c); cairo_new_sub_path(c); cairo_arc(c, lx, 8, 3.5, M_PI, 0); cairo_stroke(c);
        cairo_select_font_face(c, "DejaVu Sans", 0, CAIRO_FONT_WEIGHT_BOLD); cairo_set_font_size(c, 10); cairo_move_to(c, x + 14, base); cairo_show_text(c, "VPN"); break; }
    }
    (void)w; cairo_new_path(c);
}
/* desenha a barra: W e alt em px reais; a escala lógica é alt/20 (a barra de 29 px da Completa = 1,45) */
static __attribute__((unused)) void est_barra_desenha(cairo_t *c, int W, int alt, EstBarra *b, const EstBarraDados *d) {
    double esc = alt / 20.0, L = 20, Wl = W / esc; int c98 = EST_98;
    cairo_save(c); cairo_scale(c, esc, esc);
    if (c98) {
        est_cor(c, T.fundo1, 1); cairo_rectangle(c, 0, 0, Wl, L); cairo_fill(c);
        est_cor(c, EST_REL.luz2, 1); cairo_rectangle(c, 0, 0, Wl, 1 / esc); cairo_fill(c);
        est_cor(c, EST_REL.sombra2, 1); cairo_rectangle(c, 0, L - 2 / esc, Wl, 1 / esc); cairo_fill(c);
        est_cor(c, EST_REL.sombra, 1); cairo_rectangle(c, 0, L - 1 / esc, Wl, 1 / esc); cairo_fill(c);
    } else { est_cor(c, T.barra, 1); cairo_rectangle(c, 0, 0, Wl, L); cairo_fill(c); }
    char txt[EB_N][48]; double w[EB_N]; const double ESP = 8;
    for (int i = 0; i < EB_N; i++) w[i] = b->tem[i] ? est_barra_mede_(c, i, d, txt[i], sizeof txt[i]) : 0;
    /* larguras de cada zona; o que não couber sai do fim da zona (direita: sai o da ponta esquerda, o "último" lido de fora) */
    int n[3]; double tot[3];
    for (int z = 0; z < 3; z++) { n[z] = b->nzona[z]; }
    for (int volta = 0; volta < 40; volta++) {
        for (int z = 0; z < 3; z++) { tot[z] = 0; int vis = 0; for (int k = 0; k < n[z]; k++) { int it = b->zona[z][z == 2 ? b->nzona[2] - n[2] + k : k]; if (w[it] > 0) { tot[z] += w[it] + (vis ? ESP : 0); vis++; } } }
        double e1 = 2 + tot[0], c0 = (Wl - tot[1]) / 2, c1 = c0 + tot[1], d0 = Wl - 6 - tot[2];
        int ok = tot[1] > 0 ? (e1 + 6 <= c0 && c1 + 6 <= d0) : (e1 + 6 <= d0);
        if (ok) break;
        if (n[1] > 0 && tot[1] > 0 && (e1 + 6 > c0 || c1 + 6 > d0)) n[1]--;
        else if (n[2] > 0 && n[2] >= n[0]) n[2]--;
        else if (n[0] > 0) n[0]--;
        else break;
    }
    b->nz = 0;
    for (int z = 0; z < 3; z++) {
        double x = z == 0 ? 2 : z == 1 ? (Wl - tot[1]) / 2 : Wl - 6 - tot[2];
        for (int k = 0; k < n[z]; k++) {
            int it = b->zona[z][z == 2 ? b->nzona[2] - n[2] + k : k]; if (w[it] <= 0) continue;
            est_barra_item_(c, it, x, w[it], L, d, txt[it], c98);
            int x0 = (int)((x - 4) * esc), x1 = (int)((x + w[it] + 4) * esc);
            if (x1 - x0 < EST_ALVO_MIN) { int m = (x0 + x1) / 2; x0 = m - EST_ALVO_MIN / 2; x1 = m + EST_ALVO_MIN / 2; }
            if (it == EB_MENU && x0 > 0 && x < 4) x0 = 0;
            if (b->nz < EB_N) { b->z[b->nz].item = it; b->z[b->nz].x0 = x0 < 0 ? 0 : x0; b->z[b->nz].x1 = x1 > W ? W : x1; b->nz++; }
            x += w[it] + ESP;
        }
    }
    /* zonas vizinhas não se sobrepõem: corta no meio */
    for (int i = 0; i < b->nz; i++) for (int j = 0; j < b->nz; j++)
        if (i != j && b->z[i].x0 < b->z[j].x0 && b->z[i].x1 > b->z[j].x0) { int m = (b->z[i].x1 + b->z[j].x0) / 2; b->z[i].x1 = m; b->z[j].x0 = m; }
    cairo_restore(c);
}
/* ==== Dock: segurar um ícone (25/12/2026, Configurações 3.2, docs/36 §23) ====
 * Na tela inicial (Completa e Clássica, cairo), segurar um app do dock abre a pílula do menu de texto (est_barra) junto
 * do ícone: [◀] [Tirar da dock] [▶] (▲/▼ no dock de lado). Só aparece a seta que dá para usar. Mover mantém a pílula
 * aberta no mesmo app (na posição nova); Tirar fecha. Toque fora fecha. Pôr na dock continua pelo Menu/gaveta.
 *   est_dock_menu_desenha(c, base, i, n, x, y, w, h, W, H, vert, topo)  desenha junto da célula (x, y, w, h) do app i
 *                                de n e registra as zonas EST_DM_ESQ/TIRA/DIR (zona()); devolve 1 se desenhou
 *   est_dock_menu_acao(base, z)  faz a ação da zona z (est_dock_move/est_dock_alterna) e avisa as outras cascas;
 *                                devolve 1 = mexeu (a casca relê o dock), e *fechar = 1 se a pílula deve sumir
 * EST_DOCK_MENU_LOG=<arq>: o teste anota a ação ("move -1 base") além de fazer. */
enum { EST_DM_ESQ = 9400, EST_DM_TIRA = 9401, EST_DM_DIR = 9402 };
#ifdef _X11_XLIB_H_   /* est_barra (menu de texto) só existe com o Xlib */
static __attribute__((unused)) int est_dock_menu_desenha(cairo_t *c, const char *base, int i, int n, double x, double y, double w, double h,
                                                        int W, int H, int vert, int topo) {
    (void)base;
    const char *rot[3], *cor[3] = {NULL, NULL, NULL}; int id[3], k = 0;
    if (i > 0) { rot[k] = vert ? "▲" : "◀"; id[k++] = EST_DM_ESQ; }
    rot[k] = EST_TR("Tirar da dock"); id[k++] = EST_DM_TIRA;
    if (i < n - 1) { rot[k] = vert ? "▼" : "▶"; id[k++] = EST_DM_DIR; }
    double mw, mh; est_barra(NULL, c, 0, 0, W - 16, k, rot, cor, id, -1, &mw, &mh);
    double mx, my;
    if (!vert) { mx = x + w / 2 - mw / 2; my = y - mh - 10; if (my < topo + 4) my = y + h + 10; }   /* acima do ícone; dock no alto: abaixo */
    else { my = y + h / 2 - mh / 2; mx = x + w + 10; if (mx + mw > W - 4) mx = x - mw - 10; }        /* ao lado, para dentro da tela */
    if (mx < 4) mx = 4;
    if (mx + mw > W - 4) mx = W - 4 - mw;
    if (my < topo + 4) my = topo + 4;
    if (my + mh > H - 4) my = H - 4 - mh;
    est_barra(c, c, mx, my, W - 16, k, rot, cor, id, -1, NULL, NULL);
    return 1;
}
#endif
static __attribute__((unused)) int est_dock_menu_acao(const char *base, int z, int *fechar) {
    int mexeu = 0; *fechar = 0;
    const char *lg = getenv("EST_DOCK_MENU_LOG");
    if (z == EST_DM_ESQ || z == EST_DM_DIR) mexeu = est_dock_move(base, z == EST_DM_ESQ ? -1 : 1);
    else if (z == EST_DM_TIRA) { if (est_dock_tem(base)) { est_dock_alterna(base); mexeu = 1; } *fechar = 1; }
    else { *fechar = 1; return 0; }
    if (lg && *lg) { FILE *f = fopen(lg, "a"); if (f) { fprintf(f, "%s %s %d\n", z == EST_DM_TIRA ? "tira" : z == EST_DM_ESQ ? "move-1" : "move+1", base, mexeu); fclose(f); } }
    if (mexeu) est_casca_avisa();
    return mexeu;
}
/* ==== Lista suspensa e ordem do dock (25/12/2026 noite, Configurações → Tela inicial, docs/36 §24) — SÓ ACRÉSCIMOS ====
 * est_lista_*: caixa flutuante simples. Tocar num campo abre a lista das opções junto dele; tocar numa opção fecha e
 * devolve o índice; tocar fora fecha sem mudar nada. Itens de 48 px (× fonte; alvo ≥ 36 sem a folga), ✓ e realce no atual, ícone opcional
 * (nome do est_glifo, ou "cat:<Categoria>" = est_icone_categoria). Rola arrastando dentro quando não cabe na janela.
 *   static EstLista l;
 *   est_lista_abre(&l, n, rotulos, icones_ou_NULL, sel, ax, ay, aw, ah)   (ax..ah = o campo, px da janela; copia os textos)
 *   no desenho, POR ÚLTIMO: est_lista_desenha(c, &l, W, H)   zona() EST_LISTA_FORA na janela toda + EST_LISTA_Z0 + i
 *   no toque (toque curto): r = est_lista_toque(&l, z)   r >= 0 escolheu r (fechou); -1 fechou sem escolher; -2 não estava aberta
 *   arrasto: est_lista_aperta(&l, y) no aperto; est_lista_arrasta(&l, y) no movimento (1 = rolou: redesenhar)
 * est_dock_ordem(de, para): leva o app da posição de para a posição para (as outras deslizam) e grava (dock@<interface>).
 * est_ordem_move(it, n, de, para): o mesmo numa lista em memória (char it[][64]). */
enum { EST_LISTA_FORA = 9500, EST_LISTA_Z0 = 9510 };
#define EST_LISTA_MAX 48
typedef struct {
    int aberta, n, sel; char rot[EST_LISTA_MAX][64], ico[EST_LISTA_MAX][48];
    double x, y, w, h, ih, rol, rol_max, y_ap, rol_ap;
    double bx, by, bw, bh;   /* a caixa do último desenho */
} EstLista;
static __attribute__((unused)) void est_lista_abre(EstLista *l, int n, const char *const *rot, const char *const *ico, int sel,
                                                  double ax, double ay, double aw, double ah) {
    memset(l, 0, sizeof *l); if (n > EST_LISTA_MAX) n = EST_LISTA_MAX;
    for (int i = 0; i < n; i++) { snprintf(l->rot[i], 64, "%s", rot[i] ? rot[i] : ""); snprintf(l->ico[i], 48, "%s", ico && ico[i] ? ico[i] : ""); }
    l->n = n; l->sel = sel; l->aberta = 1;
    l->x = ax; l->y = ay; l->w = aw; l->h = ah;   /* o campo; a caixa é calculada no desenho (precisa de W, H e do cairo) */
    l->rol = -1;                                  /* 1º desenho: rola até o atual */
}
static __attribute__((unused)) void est_lista_fecha(EstLista *l) { l->aberta = 0; }
/* caixa: junto do campo (embaixo; sem espaço, em cima; sem nenhum, a janela toda), alinhada à direita do campo */
static __attribute__((unused)) void est_lista_caixa_(cairo_t *c, EstLista *l, int W, int H, double *bx, double *by, double *bw, double *bh) {
    double ef = EST_FONTE > 1 ? EST_FONTE : 1; l->ih = 48 * ef;
    double tw = 0; int tem_ico = 0;
    for (int i = 0; i < l->n; i++) { double m = est_mede(c, l->rot[i], 14, i == l->sel); if (m > tw) tw = m; if (l->ico[i][0]) tem_ico = 1; }
    double w = tw + 58 + (tem_ico ? 34 * ef : 0); if (w < l->w) w = l->w; if (w < 180) w = 180; if (w > W - 16) w = W - 16;
    double h = l->n * l->ih + 12, cab = H - 16; if (h > cab) h = cab;
    double abaixo = H - 8 - (l->y + l->h + 4), acima = l->y - 4 - 8, y;
    if (h <= abaixo) y = l->y + l->h + 4; else if (h <= acima) y = l->y - 4 - h;
    else if (abaixo >= acima) { y = H - 8 - h; } else y = 8;
    if (y < 8) y = 8;
    double x = l->x + l->w - w; if (x + w > W - 8) x = W - 8 - w; if (x < 8) x = 8;
    *bx = x; *by = y; *bw = w; *bh = h;
    l->rol_max = l->n * l->ih + 12 - h; if (l->rol_max < 0) l->rol_max = 0;
    if (l->rol < 0) { double alvo = l->sel >= 0 ? (l->sel + 0.5) * l->ih - h / 2 : 0; l->rol = alvo; }
    if (l->rol > l->rol_max) l->rol = l->rol_max;
    if (l->rol < 0) l->rol = 0;
}
static __attribute__((unused)) void est_lista_desenha(cairo_t *c, EstLista *l, int W, int H) {
    if (!l->aberta) return;
    double x, y, w, h; est_lista_caixa_(c, l, W, H, &x, &y, &w, &h); l->bx = x; l->by = y; l->bw = w; l->bh = h;
    zona(-6, -6, W, H, EST_LISTA_FORA);   /* tocar fora fecha (o zona() soma 6 px de cada lado) */
    est_cor(c, "#000000", T.escuro ? 0.30 : 0.14); cairo_rectangle(c, 0, 0, W, H); cairo_fill(c);   /* véu: o resto fica para trás */
    if (EST_98) { est_cor(c, T.cartao, 1); cairo_rectangle(c, x, y, w, h); cairo_fill(c); est_relevo3d(c, x, y, w, h, 0); }
    else {
        est_cor(c, T.sombra, T.escuro ? 0.5 : 0.22); est_ret(c, x + 2, y + 5, w, h, 14); cairo_fill(c);
        est_cor(c, T.cartao, 1); est_ret(c, x, y, w, h, 14); cairo_fill(c);
        est_cor(c, T.texto2, 0.25); cairo_set_line_width(c, 1); est_ret(c, x + 0.5, y + 0.5, w - 1, h - 1, 14); cairo_stroke(c);
    }
    double ef = EST_FONTE > 1 ? EST_FONTE : 1;
    cairo_save(c); cairo_rectangle(c, x, y + 4, w, h - 8); cairo_clip(c);
    for (int i = 0; i < l->n; i++) {
        double iy = y + 6 + i * l->ih - l->rol; if (iy + l->ih < y || iy > y + h) continue;
        int sel = i == l->sel; double tx = x + 18;
        if (sel) { est_cor(c, T.destaque, T.escuro ? 0.30 : 0.14); est_ret(c, x + 6, iy + 2, w - 12, l->ih - 4, 10); cairo_fill(c); }
        if (i > 0 && !sel && i - 1 != l->sel) { est_cor(c, T.texto2, 0.15); cairo_rectangle(c, x + 16, iy, w - 32, 1); cairo_fill(c); }
        if (l->ico[i][0]) {
            double ic = 22 * ef, cx = tx + ic / 2, cy = iy + l->ih / 2;
            if (!strncmp(l->ico[i], "cat:", 4)) est_icone_categoria(c, l->ico[i] + 4, cx, cy, ic, 0);
            else est_glifo(c, l->ico[i], cx, cy, ic, sel ? T.destaque : T.texto2, 1);
            tx += ic + 12;
        }
        est_cor(c, sel ? T.destaque : T.texto, 1); est_rotulo(c, l->rot[i], tx, iy + l->ih / 2 + 5 * EST_FONTE, x + w - tx - 40, 14, sel, 0);
        if (sel) est_glifo(c, "check", x + w - 24, iy + l->ih / 2, 18, T.destaque, 1);
        double zy0 = iy < y + 4 ? y + 4 : iy, zy1 = iy + l->ih > y + h - 4 ? y + h - 4 : iy + l->ih;
        if (zy1 - zy0 >= EST_ALVO_MIN + 12) zona(x + 6, zy0 + 6, w - 12, zy1 - zy0 - 12, EST_LISTA_Z0 + i);   /* o zona() devolve os 6 px: alvo = a linha; meia linha cortada na borda não vale */
    }
    cairo_restore(c);
    if (l->rol_max > 0) {   /* indicador de rolagem */
        double area = h - 16, alt = area * h / (h + l->rol_max); if (alt < 24) alt = 24;
        est_cor(c, T.texto2, 0.4); est_ret(c, x + w - 6, y + 8 + (area - alt) * l->rol / l->rol_max, 3, alt, 1.5); cairo_fill(c);
    }
}
static __attribute__((unused)) int est_lista_toque(EstLista *l, int z) {
    if (!l->aberta) return -2;
    if (z >= EST_LISTA_Z0 && z < EST_LISTA_Z0 + l->n) { l->aberta = 0; return z - EST_LISTA_Z0; }
    l->aberta = 0; return -1;
}
static __attribute__((unused)) void est_lista_aperta(EstLista *l, int y) { l->y_ap = y; l->rol_ap = l->rol; }
static __attribute__((unused)) int est_lista_arrasta(EstLista *l, int y) {
    if (!l->aberta || l->rol_max <= 0) return 0;
    double r = l->rol_ap - (y - l->y_ap); if (r < 0) r = 0; if (r > l->rol_max) r = l->rol_max;
    if (r == l->rol) return 0;
    l->rol = r; return 1;
}
static __attribute__((unused)) int est_ordem_move(char it[][64], int n, int de, int para) {
    if (de < 0 || de >= n || para < 0 || para >= n || de == para) return 0;
    char t[64]; memcpy(t, it[de], 64);
    if (de < para) memmove(it[de], it[de + 1], (size_t)(para - de) * 64); else memmove(it[para + 1], it[para], (size_t)(de - para) * 64);
    memcpy(it[para], t, 64); return 1;
}
static __attribute__((unused)) int est_dock_ordem(int de, int para) {
    char velho[800], it[24][64]; int n = 0; est_dock_le(velho, sizeof velho);
    for (char *s = NULL, *t = strtok_r(velho, ",", &s); t && n < 24; t = strtok_r(NULL, ",", &s)) snprintf(it[n++], 64, "%s", t);
    if (!est_ordem_move(it, n, de, para)) return 0;
    char novo[800] = ""; for (int i = 0; i < n; i++) { size_t k = strlen(novo); snprintf(novo + k, sizeof novo - k, "%s%s", i ? "," : "", it[i]); }
    est_dock_grava_(novo); return 1;
}
#endif
