/*
 * brisa-teclado.c — Brisa Teclados 0.1 (19/12/2026): teclados virtuais leves (Xlib + cairo + XTest), app da loja.
 *   brisa-teclado completo   QWERTY completo e compacto (5 fileiras: números, letras, ç, Tab/Esc/Ctrl/setas)
 *   brisa-teclado numerico   só números e contas (teclas grandes)
 *   brisa-teclado letras     só letras, menor; "?123" mostra números e os símbolos principais (e acentos)
 * O sistema chama pelo script "teclado" quando Configurações → Toque e teclado → Modelo do teclado não é o padrão.
 * 0.1-4 (22/12): na Brisa Retrô (IceWM) fica acima da barra de tarefas (altura da janela "TaskBar"; decisão do Alan).
 *
 * Toque (pedido do Alan, 19/12):
 *  - zona morta de 6 px em volta de cada tecla (erro do touch ~13 px): toque fora do miolo não digita;
 *  - vale a posição do APERTO (a faixa de baixo do touch deriva 10–36 px até o soltar); a tecla sai ao soltar,
 *    salvo ⌫/Del/setas, que repetem segurando (regra do projeto);
 *  - a fileira de baixo é mais alta (o touch é menos preciso ali);
 *  - balão com a letra acima do dedo, para conferir antes de soltar.
 * Janela "dock" com strut: o gerenciador encolhe o app e o campo fica visível acima do teclado. Nunca pega o foco.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XTest.h>
#include <cairo/cairo-xlib.h>
#include <sys/select.h>
#include <sys/time.h>
#include <signal.h>
#include "estacao.h"
#include "idioma.h"   /* rótulos no idioma do sistema (19/12, docs/19 fase 5): só "Colar" muda */

#define MORTA 6          /* zona morta em volta de cada tecla (px) */
#define MAXT 80

typedef struct { const char *rot, *rot_m; KeySym ks, ks_m; double l; int esp; } Tecla;   /* l = largura relativa */
/* especiais */
enum { E_NADA, E_SHIFT, E_CAMADA, E_FECHA, E_CTRL, E_COLA, E_ABC, E_ACENTOS };

static Display *d; static Window win, raiz; static int scr, SW, SH, W, H;
static int BASE;   /* espaço livre embaixo: altura da barra de tarefas do IceWM (Brisa Retrô; 0 no Matchbox) */
static cairo_surface_t *sup; static cairo_t *cr;
static int modelo;       /* 0 completo, 1 numérico, 2 letras */
static int camada, shift, caps, ctrl;
static struct { double x, y, w, h; int linha, col; } geo[MAXT]; static const Tecla *tec[MAXT]; static int nt;
static int aperto = -1, repetiu; static struct timeval t_aperto, t_rep;
static int bal_x, bal_y;

#define K(r, R, ks, KS, l) {r, R, ks, KS, l, 0}
#define S(r, esp, l) {r, r, 0, 0, l, esp}
#define FIM {NULL, NULL, 0, 0, 0, 0}
/* ---------------- layouts (fileiras terminadas por FIM; layout terminado por fileira vazia) ---------------- */
static const Tecla COMPLETO[][15] = {
    {K("Esc","Esc",XK_Escape,XK_Escape,1), K("1","!",XK_1,XK_exclam,1), K("2","@",XK_2,XK_at,1), K("3","#",XK_3,XK_numbersign,1),
     K("4","$",XK_4,XK_dollar,1), K("5","%",XK_5,XK_percent,1), K("6","¨",XK_6,XK_diaeresis,1), K("7","&",XK_7,XK_ampersand,1),
     K("8","*",XK_8,XK_asterisk,1), K("9","(",XK_9,XK_parenleft,1), K("0",")",XK_0,XK_parenright,1), K("-","_",XK_minus,XK_underscore,1),
     K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.4), FIM},
    {K("Tab","Tab",XK_Tab,XK_Tab,1.3), K("q","Q",XK_q,XK_Q,1), K("w","W",XK_w,XK_W,1), K("e","E",XK_e,XK_E,1), K("r","R",XK_r,XK_R,1),
     K("t","T",XK_t,XK_T,1), K("y","Y",XK_y,XK_Y,1), K("u","U",XK_u,XK_U,1), K("i","I",XK_i,XK_I,1), K("o","O",XK_o,XK_O,1),
     K("p","P",XK_p,XK_P,1), K("/","?",XK_slash,XK_question,1), K("=","+",XK_equal,XK_plus,1.1), FIM},
    {S("Ctrl",E_CTRL,1.5), K("a","A",XK_a,XK_A,1), K("s","S",XK_s,XK_S,1), K("d","D",XK_d,XK_D,1), K("f","F",XK_f,XK_F,1),
     K("g","G",XK_g,XK_G,1), K("h","H",XK_h,XK_H,1), K("j","J",XK_j,XK_J,1), K("k","K",XK_k,XK_K,1), K("l","L",XK_l,XK_L,1),
     K("ç","Ç",XK_ccedilla,XK_Ccedilla,1), K("↵","↵",XK_Return,XK_Return,1.8), FIM},
    {S("⇧",E_SHIFT,1.6), K("z","Z",XK_z,XK_Z,1), K("x","X",XK_x,XK_X,1), K("c","C",XK_c,XK_C,1), K("v","V",XK_v,XK_V,1),
     K("b","B",XK_b,XK_B,1), K("n","N",XK_n,XK_N,1), K("m","M",XK_m,XK_M,1), K(",",";",XK_comma,XK_semicolon,1),
     K(".",":",XK_period,XK_colon,1), K("'","\"",XK_apostrophe,XK_quotedbl,1), K("↑","↑",XK_Up,XK_Up,1.2), FIM},
    {S("áç#",E_CAMADA,1.6), S("Colar",E_COLA,1.4), K(" "," ",XK_space,XK_space,5.2), K("Del","Del",XK_Delete,XK_Delete,1.1),
     K("←","←",XK_Left,XK_Left,1.1), K("↓","↓",XK_Down,XK_Down,1.1), K("→","→",XK_Right,XK_Right,1.1), S("✕",E_FECHA,1.1), FIM},
    {FIM}};
static const Tecla ACENTOS[][15] = {   /* camada "áç#" do completo e "?123" das letras: acentos e símbolos */
    {K("á","Á",XK_aacute,XK_Aacute,1), K("à","À",XK_agrave,XK_Agrave,1), K("â","Â",XK_acircumflex,XK_Acircumflex,1),
     K("ã","Ã",XK_atilde,XK_Atilde,1), K("é","É",XK_eacute,XK_Eacute,1), K("ê","Ê",XK_ecircumflex,XK_Ecircumflex,1),
     K("í","Í",XK_iacute,XK_Iacute,1), K("ó","Ó",XK_oacute,XK_Oacute,1), K("ô","Ô",XK_ocircumflex,XK_Ocircumflex,1),
     K("õ","Õ",XK_otilde,XK_Otilde,1), K("ú","Ú",XK_uacute,XK_Uacute,1), K("ç","Ç",XK_ccedilla,XK_Ccedilla,1), K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.3), FIM},
    {K("1","1",XK_1,XK_1,1), K("2","2",XK_2,XK_2,1), K("3","3",XK_3,XK_3,1), K("4","4",XK_4,XK_4,1), K("5","5",XK_5,XK_5,1),
     K("6","6",XK_6,XK_6,1), K("7","7",XK_7,XK_7,1), K("8","8",XK_8,XK_8,1), K("9","9",XK_9,XK_9,1), K("0","0",XK_0,XK_0,1), FIM},
    {K("@","@",XK_at,XK_at,1), K("#","#",XK_numbersign,XK_numbersign,1), K("$","$",XK_dollar,XK_dollar,1), K("%","%",XK_percent,XK_percent,1),
     K("&","&",XK_ampersand,XK_ampersand,1), K("*","*",XK_asterisk,XK_asterisk,1), K("-","-",XK_minus,XK_minus,1), K("+","+",XK_plus,XK_plus,1),
     K("(","(",XK_parenleft,XK_parenleft,1), K(")",")",XK_parenright,XK_parenright,1), K("↵","↵",XK_Return,XK_Return,1.6), FIM},
    {K("!","!",XK_exclam,XK_exclam,1), K("?","?",XK_question,XK_question,1), K(":",":",XK_colon,XK_colon,1), K(";",";",XK_semicolon,XK_semicolon,1),
     K("\"","\"",XK_quotedbl,XK_quotedbl,1), K("'","'",XK_apostrophe,XK_apostrophe,1), K("/","/",XK_slash,XK_slash,1), K("\\","\\",XK_backslash,XK_backslash,1),
     K("_","_",XK_underscore,XK_underscore,1), K("=","=",XK_equal,XK_equal,1), K("€","€",XK_EuroSign,XK_EuroSign,1), FIM},
    {S("abc",E_ABC,1.6), S("Colar",E_COLA,1.4), K(" "," ",XK_space,XK_space,4.6), K(",",",",XK_comma,XK_comma,1), K(".",".",XK_period,XK_period,1),
     K("←","←",XK_Left,XK_Left,1), K("→","→",XK_Right,XK_Right,1), S("✕",E_FECHA,1.1), FIM},
    {FIM}};
static const Tecla SIMB4[][15] = {   /* "?123" do modelo letras: números e símbolos principais */
    {K("1","1",XK_1,XK_1,1), K("2","2",XK_2,XK_2,1), K("3","3",XK_3,XK_3,1), K("4","4",XK_4,XK_4,1), K("5","5",XK_5,XK_5,1),
     K("6","6",XK_6,XK_6,1), K("7","7",XK_7,XK_7,1), K("8","8",XK_8,XK_8,1), K("9","9",XK_9,XK_9,1), K("0","0",XK_0,XK_0,1), FIM},
    {K("@","@",XK_at,XK_at,1), K("#","#",XK_numbersign,XK_numbersign,1), K("$","$",XK_dollar,XK_dollar,1), K("%","%",XK_percent,XK_percent,1),
     K("&","&",XK_ampersand,XK_ampersand,1), K("-","-",XK_minus,XK_minus,1), K("+","+",XK_plus,XK_plus,1), K("(","(",XK_parenleft,XK_parenleft,1),
     K(")",")",XK_parenright,XK_parenright,1), K("/","/",XK_slash,XK_slash,1), FIM},
    {S("áé",E_ACENTOS,1.5), K("!","!",XK_exclam,XK_exclam,1), K("?","?",XK_question,XK_question,1), K(":",":",XK_colon,XK_colon,1),
     K(";",";",XK_semicolon,XK_semicolon,1), K("\"","\"",XK_quotedbl,XK_quotedbl,1), K("'","'",XK_apostrophe,XK_apostrophe,1),
     K("*","*",XK_asterisk,XK_asterisk,1), K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.5), FIM},
    {S("abc",E_ABC,1.6), S("Colar",E_COLA,1.2), K(" "," ",XK_space,XK_space,3.8), K(",",",",XK_comma,XK_comma,1), K(".",".",XK_period,XK_period,1),
     K("↵","↵",XK_Return,XK_Return,1.4), S("✕",E_FECHA,1), FIM},
    {FIM}};
static const Tecla ACEN4[][15] = {   /* "áé" do modelo letras */
    {K("á","Á",XK_aacute,XK_Aacute,1), K("à","À",XK_agrave,XK_Agrave,1), K("â","Â",XK_acircumflex,XK_Acircumflex,1),
     K("ã","Ã",XK_atilde,XK_Atilde,1), K("é","É",XK_eacute,XK_Eacute,1), K("ê","Ê",XK_ecircumflex,XK_Ecircumflex,1), K("í","Í",XK_iacute,XK_Iacute,1), FIM},
    {K("ó","Ó",XK_oacute,XK_Oacute,1), K("ô","Ô",XK_ocircumflex,XK_Ocircumflex,1), K("õ","Õ",XK_otilde,XK_Otilde,1),
     K("ú","Ú",XK_uacute,XK_Uacute,1), K("ü","Ü",XK_udiaeresis,XK_Udiaeresis,1), K("ç","Ç",XK_ccedilla,XK_Ccedilla,1), K("ñ","Ñ",XK_ntilde,XK_Ntilde,1), FIM},
    {S("⇧",E_SHIFT,1.5), K("_","_",XK_underscore,XK_underscore,1), K("=","=",XK_equal,XK_equal,1), K("\\","\\",XK_backslash,XK_backslash,1),
     K("€","€",XK_EuroSign,XK_EuroSign,1), K("°","°",XK_degree,XK_degree,1), K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.5), FIM},
    {S("abc",E_ABC,1.6), S("?123",E_CAMADA,1.4), K(" "," ",XK_space,XK_space,3.6), K(",",",",XK_comma,XK_comma,1), K(".",".",XK_period,XK_period,1),
     K("↵","↵",XK_Return,XK_Return,1.4), S("✕",E_FECHA,1), FIM},
    {FIM}};
/* retrato (tela < 600 px de largura, 19/12): o completo de 14 teclas por fileira dava ~21 px úteis por tecla em 480 px.
   Em retrato: números + QWERTY com 10 por fileira (48 px), e Esc/Tab/setas/Del na camada "?123" */
static const Tecla COMPLETO_R[][15] = {
    {K("1","!",XK_1,XK_exclam,1), K("2","@",XK_2,XK_at,1), K("3","#",XK_3,XK_numbersign,1), K("4","$",XK_4,XK_dollar,1),
     K("5","%",XK_5,XK_percent,1), K("6","&",XK_6,XK_ampersand,1), K("7","*",XK_7,XK_asterisk,1), K("8","(",XK_8,XK_parenleft,1),
     K("9",")",XK_9,XK_parenright,1), K("0","-",XK_0,XK_minus,1), FIM},
    {K("q","Q",XK_q,XK_Q,1), K("w","W",XK_w,XK_W,1), K("e","E",XK_e,XK_E,1), K("r","R",XK_r,XK_R,1), K("t","T",XK_t,XK_T,1),
     K("y","Y",XK_y,XK_Y,1), K("u","U",XK_u,XK_U,1), K("i","I",XK_i,XK_I,1), K("o","O",XK_o,XK_O,1), K("p","P",XK_p,XK_P,1), FIM},
    {K("a","A",XK_a,XK_A,1), K("s","S",XK_s,XK_S,1), K("d","D",XK_d,XK_D,1), K("f","F",XK_f,XK_F,1), K("g","G",XK_g,XK_G,1),
     K("h","H",XK_h,XK_H,1), K("j","J",XK_j,XK_J,1), K("k","K",XK_k,XK_K,1), K("l","L",XK_l,XK_L,1), K("ç","Ç",XK_ccedilla,XK_Ccedilla,1), FIM},
    {S("⇧",E_SHIFT,1.5), K("z","Z",XK_z,XK_Z,1), K("x","X",XK_x,XK_X,1), K("c","C",XK_c,XK_C,1), K("v","V",XK_v,XK_V,1),
     K("b","B",XK_b,XK_B,1), K("n","N",XK_n,XK_N,1), K("m","M",XK_m,XK_M,1), K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.5), FIM},
    {S("?123",E_CAMADA,1.5), S("Ctrl",E_CTRL,1.1), K(" "," ",XK_space,XK_space,3), K(",",";",XK_comma,XK_semicolon,0.9),
     K(".",":",XK_period,XK_colon,0.9), K("↵","↵",XK_Return,XK_Return,1.4), S("✕",E_FECHA,1), FIM},
    {FIM}};
static const Tecla SIMB_R[][15] = {   /* "?123" do completo em retrato: símbolos + Esc/Tab/setas/Del */
    {K("@","@",XK_at,XK_at,1), K("#","#",XK_numbersign,XK_numbersign,1), K("$","$",XK_dollar,XK_dollar,1), K("%","%",XK_percent,XK_percent,1),
     K("&","&",XK_ampersand,XK_ampersand,1), K("-","-",XK_minus,XK_minus,1), K("+","+",XK_plus,XK_plus,1), K("(","(",XK_parenleft,XK_parenleft,1),
     K(")",")",XK_parenright,XK_parenright,1), K("/","/",XK_slash,XK_slash,1), FIM},
    {K("!","!",XK_exclam,XK_exclam,1), K("?","?",XK_question,XK_question,1), K(":",":",XK_colon,XK_colon,1), K(";",";",XK_semicolon,XK_semicolon,1),
     K("\"","\"",XK_quotedbl,XK_quotedbl,1), K("'","'",XK_apostrophe,XK_apostrophe,1), K("*","*",XK_asterisk,XK_asterisk,1),
     K("_","_",XK_underscore,XK_underscore,1), K("=","=",XK_equal,XK_equal,1), K("\\","\\",XK_backslash,XK_backslash,1), FIM},
    {K("Esc","Esc",XK_Escape,XK_Escape,1.2), K("Tab","Tab",XK_Tab,XK_Tab,1.2), K("←","←",XK_Left,XK_Left,1), K("↑","↑",XK_Up,XK_Up,1),
     K("↓","↓",XK_Down,XK_Down,1), K("→","→",XK_Right,XK_Right,1), K("Del","Del",XK_Delete,XK_Delete,1.1), K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.3), FIM},
    {S("áé",E_ACENTOS,1.2), S("abc",E_ABC,1.3), S("Colar",E_COLA,1.3), K(" "," ",XK_space,XK_space,2.6), K("↵","↵",XK_Return,XK_Return,1.3), S("✕",E_FECHA,1), FIM},
    {FIM}};
static const Tecla NUMERICO[][15] = {
    {K("7","7",XK_7,XK_7,1), K("8","8",XK_8,XK_8,1), K("9","9",XK_9,XK_9,1), K("/","/",XK_slash,XK_slash,0.8), K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.2), FIM},
    {K("4","4",XK_4,XK_4,1), K("5","5",XK_5,XK_5,1), K("6","6",XK_6,XK_6,1), K("*","*",XK_asterisk,XK_asterisk,0.8), K("-","-",XK_minus,XK_minus,1.2), FIM},
    {K("1","1",XK_1,XK_1,1), K("2","2",XK_2,XK_2,1), K("3","3",XK_3,XK_3,1), K("+","+",XK_plus,XK_plus,0.8), K("↵","↵",XK_Return,XK_Return,1.2), FIM},
    {K(",",",",XK_comma,XK_comma,0.8), K("0","0",XK_0,XK_0,1), K(".",".",XK_period,XK_period,0.8), K("←","←",XK_Left,XK_Left,0.6), K("→","→",XK_Right,XK_Right,0.6), S("✕",E_FECHA,1.2), FIM},   /* 19/12: setas de 0,4 davam 38 px em retrato */
    {FIM}};
static const Tecla LETRAS[][15] = {
    {K("q","Q",XK_q,XK_Q,1), K("w","W",XK_w,XK_W,1), K("e","E",XK_e,XK_E,1), K("r","R",XK_r,XK_R,1), K("t","T",XK_t,XK_T,1),
     K("y","Y",XK_y,XK_Y,1), K("u","U",XK_u,XK_U,1), K("i","I",XK_i,XK_I,1), K("o","O",XK_o,XK_O,1), K("p","P",XK_p,XK_P,1), FIM},
    {K("a","A",XK_a,XK_A,1), K("s","S",XK_s,XK_S,1), K("d","D",XK_d,XK_D,1), K("f","F",XK_f,XK_F,1), K("g","G",XK_g,XK_G,1),
     K("h","H",XK_h,XK_H,1), K("j","J",XK_j,XK_J,1), K("k","K",XK_k,XK_K,1), K("l","L",XK_l,XK_L,1), K("ç","Ç",XK_ccedilla,XK_Ccedilla,1), FIM},
    {S("⇧",E_SHIFT,1.5), K("z","Z",XK_z,XK_Z,1), K("x","X",XK_x,XK_X,1), K("c","C",XK_c,XK_C,1), K("v","V",XK_v,XK_V,1),
     K("b","B",XK_b,XK_B,1), K("n","N",XK_n,XK_N,1), K("m","M",XK_m,XK_M,1), K("⌫","⌫",XK_BackSpace,XK_BackSpace,1.5), FIM},
    {S("?123",E_CAMADA,1.6), K(",",",",XK_comma,XK_comma,1), K(" "," ",XK_space,XK_space,4.4), K(".",".",XK_period,XK_period,1),
     K("↵","↵",XK_Return,XK_Return,1.6), S("✕",E_FECHA,1), FIM},
    {FIM}};

static int retrato;   /* tela com menos de 600 px de largura */
static const Tecla (*layout_atual(void))[15] {
    if (modelo == 1) return NUMERICO;
    if (modelo == 2) return camada == 2 ? ACEN4 : camada == 1 ? SIMB4 : LETRAS;
    if (retrato) return camada == 2 ? ACEN4 : camada == 1 ? SIMB_R : COMPLETO_R;
    return camada ? ACENTOS : COMPLETO;
}
static int altura_modelo(void) {   /* retrato: mais altura (sobra tela) para teclas mais altas */
    if (retrato) return modelo == 0 ? 250 : modelo == 1 ? 240 : 200;
    return modelo == 0 ? 230 : modelo == 1 ? 200 : 168;
}

/* ---------------- envio de teclas (XTest; símbolo sem tecla no mapa: usa uma tecla livre) ---------------- */
static KeyCode livre;
static KeyCode codigo(KeySym ks, int *precisa_shift) {
    *precisa_shift = 0;
    KeyCode kc = XKeysymToKeycode(d, ks);
    if (kc) {
        if (XkbKeycodeToKeysym(d, kc, 0, 0) == ks) return kc;
        if (XkbKeycodeToKeysym(d, kc, 0, 1) == ks) { *precisa_shift = 1; return kc; }
    }
    if (!livre) {   /* acha um keycode sem símbolo */
        int mn, mx, per; XDisplayKeycodes(d, &mn, &mx);
        KeySym *m = XGetKeyboardMapping(d, mn, mx - mn + 1, &per);
        for (int k = mx; k >= mn && !livre; k--) { int vazio = 1; for (int j = 0; j < per; j++) if (m[(k - mn) * per + j]) vazio = 0; if (vazio) livre = k; }
        XFree(m); if (!livre) livre = mx;
    }
    KeySym par[2] = {ks, ks}; XChangeKeyboardMapping(d, livre, 2, par, 1); XSync(d, False);
    return livre;
}
static void envia(KeySym ks) {
    int sh; KeyCode kc = codigo(ks, &sh); if (!kc) return;
    KeyCode ksh = XKeysymToKeycode(d, XK_Shift_L), kct = XKeysymToKeycode(d, XK_Control_L);
    if (ctrl) XTestFakeKeyEvent(d, kct, True, 0);
    if (sh) XTestFakeKeyEvent(d, ksh, True, 0);
    XTestFakeKeyEvent(d, kc, True, 0); XTestFakeKeyEvent(d, kc, False, 0);
    if (sh) XTestFakeKeyEvent(d, ksh, False, 0);
    if (ctrl) XTestFakeKeyEvent(d, kct, False, 0);
    XFlush(d);
}
static void cola(void) {   /* Shift+Insert: o "Colar" do sistema (est_tecla_colar nos apps, primário no xterm) */
    KeyCode ksh = XKeysymToKeycode(d, XK_Shift_L), ki = XKeysymToKeycode(d, XK_Insert);
    XTestFakeKeyEvent(d, ksh, True, 0); XTestFakeKeyEvent(d, ki, True, 0); XTestFakeKeyEvent(d, ki, False, 0); XTestFakeKeyEvent(d, ksh, False, 0); XFlush(d);
}

/* ---------------- geometria e desenho ---------------- */
static void monta(void) {
    const Tecla (*L)[15] = layout_atual(); nt = 0;
    int nl = 0; while (L[nl][0].rot) nl++;
    double pad = 3, alt_util = H - 2 * pad, base = alt_util / (nl + 0.25);   /* a fileira de baixo ganha +25% */
    double y = pad;
    for (int r = 0; r < nl; r++) {
        double hr = r == nl - 1 ? base * 1.25 : base, soma = 0; int n = 0;
        while (L[r][n].rot) soma += L[r][n++].l;
        double uw = (W - 2 * pad) / soma, x = pad;
        for (int c = 0; c < n && nt < MAXT; c++) {
            double w = L[r][c].l * uw;
            geo[nt].x = x; geo[nt].y = y; geo[nt].w = w; geo[nt].h = hr; geo[nt].linha = r; geo[nt].col = c; tec[nt] = &L[r][c]; nt++;
            x += w;
        }
        y += hr;
    }
}
static int especial_ativo(const Tecla *t) {
    return (t->esp == E_SHIFT && (shift || caps)) || (t->esp == E_CTRL && ctrl) || (t->esp == E_CAMADA && camada == 1 && modelo == 0 && !retrato);
}
static void desenha(void) {
    tema_carrega(); idioma_confere();
    cairo_push_group(cr);
    est_cor(cr, T.escuro ? "#10171f" : "#d5dce4", 1); cairo_paint(cr);
    for (int i = 0; i < nt; i++) {
        const Tecla *t = tec[i]; double x = geo[i].x + 2, y = geo[i].y + 2, w = geo[i].w - 4, h = geo[i].h - 4;
        int esp = t->esp || t->ks == XK_BackSpace || t->ks == XK_Return || t->ks == XK_Tab || t->ks == XK_Escape;
        const char *fundo = i == aperto ? T.destaque : especial_ativo(t) ? T.destaque : esp ? (T.escuro ? "#2c3a48" : "#aebccb") : (T.escuro ? "#1f2a36" : "#ffffff");
        est_cor(cr, fundo, 1); est_ret(cr, x, y, w, h, 6); cairo_fill(cr);
        /* miolo que vale (fora dele é zona morta): um contorno discreto ajuda a mirar no centro */
        est_cor(cr, T.texto2, 0.10); est_ret(cr, geo[i].x + MORTA, geo[i].y + MORTA, geo[i].w - 2 * MORTA, geo[i].h - 2 * MORTA, 4); cairo_fill(cr);
        const char *r = (shift || caps) ? t->rot_m : t->rot;
        if (t->esp == E_SHIFT && caps) r = "⇪";
        if (t->esp == E_COLA) r = _("Colar");
        double tam = h * (strlen(r) > 3 ? 0.30 : 0.46); if (tam > 24) tam = 24;
        est_cor(cr, i == aperto || especial_ativo(t) ? "#ffffff" : T.texto, 1);
        if (t->ks == XK_space) { est_cor(cr, T.texto2, 0.6); cairo_rectangle(cr, x + w * 0.3, y + h * 0.62, w * 0.4, 2); cairo_fill(cr); }
        /* F6: a tecla não cresce com o texto; acima de 100% o rótulo fica no tamanho da tecla (curta/"…" se faltar) */
        else est_rotulo(cr, r, x + w / 2, y + h / 2 + tam * 0.36, w - 4, EST_FONTE > 1 ? tam / EST_FONTE : tam, 1, 1);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
}
/* balão acima do dedo: janela override-redirect pequena, fora do teclado (em cima do app) */
static Window bal; static cairo_surface_t *bsup;
static void balao(int i) {
    if (!bal) {
        XSetWindowAttributes a = {0}; a.override_redirect = True;
        bal = XCreateWindow(d, raiz, 0, 0, 64, 70, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect, &a);
        bsup = cairo_xlib_surface_create(d, bal, DefaultVisual(d, scr), 64, 70);
    }
    if (i < 0 || tec[i]->esp || tec[i]->ks == XK_space) { XUnmapWindow(d, bal); XFlush(d); return; }
    int x = (int)(geo[i].x + geo[i].w / 2) - 32, y = (SH - H - BASE) + (int)geo[i].y - 74; if (x < 0) x = 0; if (x > SW - 64) x = SW - 64;
    bal_x = x; bal_y = y; XMoveWindow(d, bal, x, y); XMapRaised(d, bal);
    cairo_t *c = cairo_create(bsup);
    est_cor(c, T.destaque, 1); cairo_paint(c);
    const char *r = (shift || caps) ? tec[i]->rot_m : tec[i]->rot;
    est_cor(c, "#ffffff", 1); est_rotulo(c, r, 32, 48, 60, 34, 1, 1);
    cairo_destroy(c); cairo_surface_flush(bsup); XFlush(d);
}
/* tecla sob o dedo: só o miolo (zona morta de MORTA px em volta) */
static int tecla_em(int x, int y) {
    for (int i = 0; i < nt; i++)
        if (x >= geo[i].x + MORTA && x < geo[i].x + geo[i].w - MORTA && y >= geo[i].y + MORTA && y < geo[i].y + geo[i].h - MORTA) return i;
    return -1;
}
static int repete(const Tecla *t) { return t->ks == XK_BackSpace || t->ks == XK_Delete || t->ks == XK_Left || t->ks == XK_Right || t->ks == XK_Up || t->ks == XK_Down; }
static long ms_desde(struct timeval *a) { struct timeval b; gettimeofday(&b, NULL); return (b.tv_sec - a->tv_sec) * 1000 + (b.tv_usec - a->tv_usec) / 1000; }

static void solta(int i) {
    const Tecla *t = tec[i];
    switch (t->esp) {
    case E_SHIFT: { static struct timeval ult; if (shift && ms_desde(&ult) < 400) { caps = 1; shift = 0; } else if (caps) { caps = 0; shift = 0; } else shift = !shift; gettimeofday(&ult, NULL); break; }
    case E_CTRL: ctrl = !ctrl; break;
    case E_CAMADA: camada = (modelo == 2 || retrato) ? 1 : !camada; monta(); break;
    case E_ACENTOS: camada = 2; monta(); break;
    case E_ABC: camada = 0; monta(); break;
    case E_COLA: cola(); break;
    case E_FECHA: est_executa("teclado fechar"); break;
    default:
        if (!repetiu) envia((shift || caps) ? t->ks_m : t->ks);
        if (shift && !caps && t->ks != XK_BackSpace) shift = 0;   /* shift vale para uma tecla */
        if (ctrl) ctrl = 0;
    }
}

/* Brisa Retrô (22/12, decisão do Alan): o teclado fica ACIMA da barra de tarefas do IceWM. Acha a janela de classe
   "TaskBar" (raiz → moldura → TaskBarFrame → TaskBar, até 3 níveis) e devolve a altura dela; sem IceWM, 0 (Matchbox:
   encaixa no fundo, como antes). */
static int barra_em(Window w, int nivel) {
    Window r, p, *f = NULL; unsigned n = 0; int alt = 0;
    if (!XQueryTree(d, w, &r, &p, &f, &n)) return 0;
    for (unsigned i = 0; i < n && !alt; i++) {
        XClassHint ch = {0};
        if (XGetClassHint(d, f[i], &ch)) {
            if (ch.res_class && !strcmp(ch.res_class, "TaskBar")) {
                XWindowAttributes a; if (XGetWindowAttributes(d, f[i], &a) && a.map_state == IsViewable && a.height < SH / 4) alt = a.height;
            }
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
        }
        if (!alt && nivel < 3) alt = barra_em(f[i], nivel + 1);
    }
    if (f) XFree(f);
    return alt;
}
static int altura_barra_icewm(void) { return barra_em(raiz, 1); }
static void define_dock(void) {
    Atom tipo = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False), dock = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False);
    XChangeProperty(d, win, tipo, XA_ATOM, 32, PropModeReplace, (unsigned char *)&dock, 1);
    long strut[12] = {0, 0, 0, H + BASE, 0, 0, 0, 0, 0, 0, 0, SW - 1};
    XChangeProperty(d, win, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 12);
    XChangeProperty(d, win, XInternAtom(d, "_NET_WM_STRUT", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)strut, 4);
    XWMHints h = {0}; h.flags = InputHint; h.input = False; XSetWMHints(d, win, &h);   /* nunca pega o foco */
    XClassHint ch = {"brisa-teclado", "brisa-teclado"}; XSetClassHint(d, win, &ch);
    XStoreName(d, win, "Teclado");
}

int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (docs/36 §18): est_texto/est_botao/est_pilula com limite → curta, piso 0,85×, "…" */
    const char *m = argc > 1 ? argv[1] : conf_le("teclado_modelo", "completo");
    modelo = !strcmp(m, "numerico") ? 1 : !strcmp(m, "letras") ? 2 : 0;
    if (getenv("TECLADO_PNG")) {   /* prévia sem X para conferir o layout: TECLADO_PNG=arquivo.png */
        tema_carrega(); idioma_inicia("brisa-teclado"); SW = W = getenv("TECLADO_W") ? atoi(getenv("TECLADO_W")) : 800; SH = getenv("TECLADO_H") ? atoi(getenv("TECLADO_H")) : 480; retrato = SW < 600; H = altura_modelo();
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup); camada = getenv("TECLADO_CAMADA") ? atoi(getenv("TECLADO_CAMADA")) : 0;
        monta(); desenha(); cairo_surface_write_to_png(sup, getenv("TECLADO_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    int ev, er, maj, mi; if (!XTestQueryExtension(d, &ev, &er, &maj, &mi)) { fprintf(stderr, "sem XTest\n"); return 1; }
    tema_carrega(); idioma_inicia("brisa-teclado");
    scr = DefaultScreen(d); raiz = RootWindow(d, scr); SW = DisplayWidth(d, scr); SH = DisplayHeight(d, scr);
    retrato = SW < 600; W = SW; H = altura_modelo(); BASE = altura_barra_icewm();
    win = XCreateSimpleWindow(d, raiz, 0, SH - H - BASE, W, H, 0, 0, BlackPixel(d, scr));
    define_dock();
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask);
    XMapRaised(d, win); XMoveWindow(d, win, 0, SH - H - BASE);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    monta();
    signal(SIGCHLD, SIG_IGN);
    XEvent e; int xf = ConnectionNumber(d);
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); FD_SET(xf, &fs);
            struct timeval tv = {0, 50000};
            select(xf + 1, &fs, NULL, NULL, aperto >= 0 && repete(tec[aperto]) ? &tv : NULL);
            if (aperto >= 0 && repete(tec[aperto])) {   /* repetição: 450 ms para começar, depois 70 ms */
                long t = ms_desde(&t_aperto);
                if (t > 450 && ms_desde(&t_rep) > 70) { envia(tec[aperto]->ks); repetiu = 1; gettimeofday(&t_rep, NULL); }
            }
        }
        XNextEvent(d, &e);
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H) && e.xconfigure.width > 100) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); monta(); desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            aperto = tecla_em(e.xbutton.x, e.xbutton.y); repetiu = 0; gettimeofday(&t_aperto, NULL); t_rep = t_aperto;
            if (aperto >= 0 && repete(tec[aperto])) { envia(tec[aperto]->ks); repetiu = 1; }   /* ⌫ apaga já no aperto */
            balao(aperto); desenha();
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int i = aperto; aperto = -1; balao(-1);
            /* vale a tecla do APERTO (a faixa de baixo deriva até o soltar); arrastar muito (> 60 px) cancela */
            if (i >= 0 && abs(e.xbutton.y - (int)(geo[i].y + geo[i].h / 2)) < 60 + (int)geo[i].h / 2) solta(i);
            desenha();
        }
    }
}
