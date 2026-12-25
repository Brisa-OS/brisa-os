/*
 * bloqueio-tela — Brisa Bloqueio com PIN (C7 do docs/28, 21/12/2026, alpha 0.1).
 * Ao apagar a tela (standby-tela → energia apagada → "bloqueio-tela --ao-apagar"), se houver PIN, sobe uma tela de
 * bloqueio por cima de tudo (janela override-redirect em tela cheia, com o teclado e o ponteiro do X presos): ao
 * acordar, relógio + teclado numérico grande pedem o PIN. Sem PIN configurado não faz nada (padrão: DESLIGADO).
 *
 *   bloqueio-tela --ao-apagar | --trava   trava agora (só se houver PIN; uma instância só)
 *   bloqueio-tela --definir               define ou troca o PIN (pede o atual antes, se houver) — Configurações
 *   bloqueio-tela --remover               desliga o bloqueio (pede o PIN atual) — Configurações
 *   bloqueio-tela --estado                "ligado" ou "desligado"
 *   bloqueio-tela --entrada               TELA DE ENTRADA (22/12, docs/34 F3 + docs/21): no início da sessão, se a
 *                                         chave tela_entrada=1 OU houver PIN. Relógio, data, nome do tablet e a escolha
 *                                         da interface (Clássica/Completa/Sob Medida "em breve"/Retrô). Com PIN: teclado
 *                                         numérico (a interface só muda depois do PIN certo); sem PIN: botão "Entrar".
 *                                         Ao acordar (--ao-apagar) a tela só aparece com PIN (igual a antes), já com a escolha.
 *   bloqueio-tela --desliga               RECUPERAÇÃO por SSH (dono do tablet): apaga o PIN, desliga a tela de entrada
 *                                         (tela_entrada=0) e fecha a tela já aberta, sem pedir nada:
 *                                         scripts/ssh-tablet.sh 'bloqueio-tela --desliga'
 *
 * PIN: 4 a 8 números, guardado SÓ como hash: /root/.estacao/pin = "v1 <iterações> <sal hex> <hash hex>" (600), com
 * SHA-256 iterado (50 000 voltas, sal aleatório de 16 bytes do /dev/urandom). Errou 5 vezes: espera 30 s (10 → 60 s,
 * 15 → 120 s... até 5 min); a contagem fica em /root/.estacao/pin-falhas (matar o app ou reiniciar não zera).
 * Leveza: parado, só acorda na virada do minuto (relógio) ou a cada 1 s durante a espera.
 * Interface escolhida: aplicada com "brisa-interface trocar <id>" depois de fechar a tela (PIN certo ou Entrar).
 * Teste: BLOQUEIO_DIR=<pasta> (no lugar de /root/.estacao), BLOQUEIO_ESTADO=<arquivo> (estado + zonas),
 *        BLOQUEIO_PID=<arquivo> (no lugar de /tmp/bloqueio-tela.pid).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <time.h>
#include "estacao.h"
#include "idioma.h"
#include "texto-util.h"
#include "sha256.h"

#define ITER 50000
static char DIRB[300], PINARQ[340], FALHAS[340], PIDARQ[300];
static Display *d; static Window win, raiz; static int W = 800, H = 480, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static volatile sig_atomic_t sair;

enum { M_TRAVA, M_DEFINIR, M_REMOVER };
enum { P_ATUAL, P_NOVO, P_CONFIRMA, P_FEITO };
static int modo, passo;
static char dig[12]; static int nd;
static char novo_pin[12];
static char msg[200]; static int msg_erro;
static int falhas; static time_t espera_ate;
static int presos;   /* teclado e ponteiro presos (trava) */
enum { Z_DIG = 100, Z_APAGA = 110, Z_OK = 111, Z_ENTRAR = 112, Z_CANCELA = 120, Z_FUNDO = 90, Z_IF = 130 };
/* tela de entrada: escolha da interface (só na trava: --entrada e --ao-apagar) */
static int entrada;               /* aberta pelo --entrada */
#define NIF 4
static const char *IF_ID[NIF] = {"classica", "completa", "sobmedida", "retro"};
static const char *IF_NOME[NIF] = {N_("Clássica"), N_("Completa"), N_("Sob Medida"), N_("Retrô")};
static int if_disp[NIF], if_atual = 1, if_esc = 1, com_seletor;
static int sem_pin_trava;         /* entrada sem PIN: botão Entrar no lugar do teclado */
static int le_cmd(const char *cmd, char *o, int n) {   /* 1ª linha da saída de um comando curto */
    FILE *p = popen(cmd, "r"); o[0] = 0; if (!p) return 0;
    if (!fgets(o, n, p)) o[0] = 0;
    pclose(p); o[strcspn(o, "\r\n")] = 0; return o[0] != 0;
}
static void le_interfaces(void) {
    char l[64]; com_seletor = 0;
    signal(SIGCHLD, SIG_DFL);   /* popen precisa colher o filho */
    FILE *p = popen("brisa-interface lista 2>/dev/null", "r");
    if (p) {
        while (fgets(l, sizeof l, p)) for (int i = 0; i < NIF; i++) { size_t n = strlen(IF_ID[i]); if (!strncmp(l, IF_ID[i], n) && l[n] == '|') { if_disp[i] = l[n + 1] == '1'; com_seletor = 1; } }
        pclose(p);
    }
    if (le_cmd("brisa-interface atual 2>/dev/null", l, sizeof l)) for (int i = 0; i < NIF; i++) if (!strcmp(l, IF_ID[i])) if_atual = i;
    signal(SIGCHLD, SIG_IGN);
    if_esc = if_atual;
}
static void aplica_interface(void) {   /* depois de fechar a janela */
    if (!com_seletor || if_esc == if_atual || !if_disp[if_esc]) return;
    char c[80]; snprintf(c, sizeof c, "brisa-interface trocar %s >/dev/null 2>&1", IF_ID[if_esc]);
    signal(SIGCHLD, SIG_DFL); if (system(c) != 0) fprintf(stderr, "bloqueio-tela: falhou: %s\n", c); signal(SIGCHLD, SIG_IGN);
}

/* ---------------------------------------------------------------- PIN */
static void hexa(const uint8_t *b, int n, char *o) { for (int i = 0; i < n; i++) sprintf(o + 2 * i, "%02x", b[i]); o[2 * n] = 0; }
static int dehex(const char *s, uint8_t *b, int n) {
    for (int i = 0; i < n; i++) { unsigned v; if (sscanf(s + 2 * i, "%2x", &v) != 1) return 0; b[i] = (uint8_t)v; }
    return 1;
}
static void deriva(const uint8_t sal[16], const char *pin, int iter, uint8_t out[32]) {
    Sha256 s; size_t lp = strlen(pin);
    sha256_ini(&s); sha256_poe(&s, sal, 16); sha256_poe(&s, pin, lp); sha256_fim(&s, out);
    for (int i = 0; i < iter; i++) { sha256_ini(&s); sha256_poe(&s, out, 32); sha256_poe(&s, sal, 16); sha256_poe(&s, pin, lp); sha256_fim(&s, out); }
    memset(&s, 0, sizeof s);
}
static int tem_pin(void) { struct stat st; return stat(PINARQ, &st) == 0 && st.st_size > 0; }
static int confere_pin(const char *pin) {
    FILE *f = fopen(PINARQ, "r"); if (!f) return 0;
    char v[8], sh[64], hh[96]; int it = 0, ok = 0;
    if (fscanf(f, "%7s %d %40s %80s", v, &it, sh, hh) == 4 && !strcmp(v, "v1") && it > 0 && strlen(sh) == 32 && strlen(hh) == 64) {
        uint8_t sal[16], h[32], c[32];
        if (dehex(sh, sal, 16) && dehex(hh, h, 32)) {
            deriva(sal, pin, it, c);
            unsigned dif = 0; for (int i = 0; i < 32; i++) dif |= h[i] ^ c[i];   /* comparação em tempo constante */
            ok = dif == 0;
        }
    }
    fclose(f); return ok;
}
static int grava_pin(const char *pin) {
    uint8_t sal[16], h[32]; int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0 || read(fd, sal, 16) != 16) { if (fd >= 0) close(fd); return 0; }
    close(fd);
    deriva(sal, pin, ITER, h);
    char sh[40], hh[70], tmp[360]; hexa(sal, 16, sh); hexa(h, 32, hh);
    tu_mkdir_p(DIRB); chmod(DIRB, 0700);
    snprintf(tmp, sizeof tmp, "%s.novo", PINARQ);
    int o = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (o < 0) return 0;
    char l[200]; int n = snprintf(l, sizeof l, "v1 %d %s %s\n", ITER, sh, hh);
    int ok = write(o, l, n) == n; fsync(o); close(o);
    memset(h, 0, sizeof h);
    return ok && rename(tmp, PINARQ) == 0;
}
/* ---- tentativas erradas (persistentes) ---- */
static void le_falhas(void) {
    falhas = 0; espera_ate = 0; long fim = 0;
    FILE *f = fopen(FALHAS, "r"); if (f) { if (fscanf(f, "%d %ld", &falhas, &fim) < 1) falhas = 0; fclose(f); }
    espera_ate = (time_t)fim;
}
static void grava_falhas(void) {
    if (!falhas) { unlink(FALHAS); return; }
    tu_mkdir_p(DIRB); FILE *f = fopen(FALHAS, "w"); if (f) { fprintf(f, "%d %ld\n", falhas, (long)espera_ate); fclose(f); }
}
static int espera_seg(void) { time_t a = time(NULL); return espera_ate > a ? (int)(espera_ate - a) : 0; }
static void errou(void) {
    falhas++;
    if (falhas % 5 == 0) {
        int s = 30 << (falhas / 5 - 1); if (s > 300 || s <= 0) s = 300;
        espera_ate = time(NULL) + s;
    }
    grava_falhas();
}

/* ---------------------------------------------------------------- desenho */
static double kx0, ky0, kw, kh, gap = 12;   /* teclado numérico */
static void layout(void) {
    if (W > H) { double ax = W * 0.47, aw = W - ax - 18, ay = 14, ah = H - 28; kw = (aw - 2 * gap) / 3; kh = (ah - 3 * gap) / 4; kx0 = ax; ky0 = ay; }
    else { double ay = H * 0.40, ah = H - ay - 18, aw = W - 36; kw = (aw - 2 * gap) / 3; kh = (ah - 3 * gap) / 4; if (kh > 110) kh = 110; if (com_seletor && modo == M_TRAVA && kh > 92) kh = 92; kx0 = 18; ky0 = H - 18 - 4 * kh - 3 * gap; }
}
static const char *titulo(void) {
    if (modo == M_TRAVA) return sem_pin_trava ? _("Escolha a interface e toque em Entrar") : _("Digite o PIN");
    if (passo == P_ATUAL) return _("Digite o PIN atual");
    if (passo == P_NOVO) return _("Novo PIN (4 a 8 números)");
    if (passo == P_CONFIRMA) return _("Repita o novo PIN");
    return modo == M_REMOVER ? _("Bloqueio desligado") : _("PIN guardado");
}
static double geo_pin[7];   /* título x0 x1 y, bolinhas bx by r, n (estado: pin_geo) */
static void desenha(void) {
    if (!cr) return;
    cairo_push_group(cr); zonas_limpa(); tema_carrega();
    int trava = modo == M_TRAVA;
    const char *ctxt = trava ? "#e6eef6" : T.texto, *ctxt2 = trava ? "#9fb3c8" : T.texto2;
    if (trava) {
        cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, H);
        cairo_pattern_add_color_stop_rgb(g, 0, 0.10, 0.15, 0.22); cairo_pattern_add_color_stop_rgb(g, 1, 0.03, 0.05, 0.08);
        cairo_set_source(cr, g); cairo_paint(cr); cairo_pattern_destroy(g);
    } else est_fundo(cr, W, H);
    zona(0, 0, W, H, Z_FUNDO);
    layout();
    int esp = espera_seg();
    /* lado do texto: paisagem = metade esquerda; retrato = em cima */
    double cx = W > H ? W * 0.235 : W / 2.0, y;
    if (trava) {
        time_t t = time(NULL); struct tm a; localtime_r(&t, &a); char hm[16], dt[64];
        strftime(hm, sizeof hm, "%H:%M", &a);
        static const char *DIAS[] = {N_("domingo"), N_("segunda-feira"), N_("terça-feira"), N_("quarta-feira"), N_("quinta-feira"), N_("sexta-feira"), N_("sábado")};
        snprintf(dt, sizeof dt, "%s, %02d/%02d", _(DIAS[a.tm_wday]), a.tm_mday, a.tm_mon + 1);
        y = W > H ? H * 0.27 : H * 0.10;
        /* F6 (24/12): o relógio grande fica no tamanho de referência acima de 100% (é mostrador, não texto corrido:
           crescendo, cobria a data e o nome do tablet) */
        est_cor(cr, ctxt, 1); est_texto(cr, hm, cx, y, EST_FONTE > 1 ? 58 / EST_FONTE : 58, 1, 1, 0);
        est_cor(cr, ctxt2, 1); est_texto(cr, dt, cx, y + 34, 16, 0, 1, W > H ? W * 0.44 : W - 40);
        if (entrada) {   /* tela de entrada: nome do tablet */
            char nome[64]; snprintf(nome, sizeof nome, "%s", conf_le("nome_tablet", ""));
            if (!nome[0] && gethostname(nome, sizeof nome) != 0) nome[0] = 0;
            nome[sizeof nome - 1] = 0;
            if (nome[0]) { est_cor(cr, ctxt2, 0.85); est_texto(cr, nome, cx, y - 66, 15, 1, 1, W > H ? W * 0.44 : W - 40); }
        }
        y += W > H ? 110 : 86;
        if (!sem_pin_trava) est_glifo(cr, "chave", cx, y - 32, 26, ctxt2, 1);
    } else {
        y = W > H ? H * 0.30 : H * 0.12;
        est_glifo(cr, "chave", cx, y - 34, 34, T.destaque, 1);
    }
    est_cor(cr, ctxt, 1); double tadv = est_texto(cr, titulo(), cx, y, 19, 1, 1, W > H ? W * 0.44 : W - 40);
    /* bolinhas dos números digitados */
    int nb = nd > 4 ? nd : 4; double r = 9, sp = 28, bx = cx - (nb - 1) * sp / 2, by = y + 36;
    geo_pin[0] = cx - tadv / 2; geo_pin[1] = cx + tadv / 2; geo_pin[2] = y; geo_pin[3] = bx; geo_pin[4] = by; geo_pin[5] = r;
    geo_pin[6] = (passo != P_FEITO && !sem_pin_trava) ? nb : 0;
    if (passo != P_FEITO && !sem_pin_trava)
        for (int i = 0; i < nb; i++) {
            /* 23/12: new_path antes do arco — o ponto corrente deixado pelo texto ("Digite o PIN") virava um risco do fim
               da palavra até a 1ª bolinha (caderno IF, Alan). O est_texto também limpa o caminho agora. */
            cairo_new_path(cr); cairo_arc(cr, bx + i * sp, by, r, 0, 2 * M_PI);
            if (i < nd) { est_cor(cr, trava ? "#ffffff" : T.destaque, 1); cairo_fill(cr); }
            else { est_cor(cr, ctxt2, 0.8); cairo_set_line_width(cr, 2); cairo_stroke(cr); }
        }
    /* mensagem (erro em vermelho) e espera */
    char m2[200] = "";
    if (esp > 0) snprintf(m2, sizeof m2, _("Muitas tentativas. Espere %d s."), esp);
    else snprintf(m2, sizeof m2, "%s", msg);
    if (m2[0]) { est_cor(cr, esp > 0 || msg_erro ? "#ff8a80" : (trava ? "#a5d6a7" : T.ok), 1); est_texto(cr, m2, cx, by + 40, 14.5, 1, 1, W > H ? W * 0.44 : W - 30); }
    if (!trava && passo != P_FEITO) {   /* Cancelar (o ✕ da barra também fecha) */
        double cw = 160, ch = 48, ccx = cx - cw / 2, ccy = by + 62;
        if (W <= H) ccy = ky0 - ch - 14;
        est_pilula(cr, ccx, ccy, cw, ch, _("Cancelar"), T.texto2, 1, 15); zona(ccx, ccy, cw, ch, Z_CANCELA);
    }
    /* escolha da interface (trava/entrada): 2x2 na metade esquerda (paisagem) ou uma linha acima do teclado (retrato) */
    if (modo == M_TRAVA && com_seletor) {
        double sw2, sh2 = 48, sg = 8, sx, sy; int col = W > H ? 2 : 4;
        if (W > H) { sw2 = (W * 0.44 - sg) / 2; sx = cx - sw2 - sg / 2; sy = H - 14 - 2 * sh2 - sg; }
        else { sw2 = (W - 36 - 3 * sg) / 4; sx = 18; sy = (sem_pin_trava ? H * 0.52 : ky0) - sh2 - 14; }
        est_cor(cr, ctxt2, 1); est_texto(cr, _("Interface"), W > H ? cx : W / 2.0, sy - 8, 13, 1, 1, 0);
        for (int i = 0; i < NIF; i++) {
            double x = sx + (i % col) * (sw2 + sg), yy = sy + (i / col) * (sh2 + sg);
            int sel = i == if_esc;
            est_cor(cr, sel ? "#2f6fd6" : "#ffffff", sel ? 1 : (if_disp[i] ? 0.12 : 0.05)); est_ret(cr, x, yy, sw2, sh2, 12); cairo_fill(cr);
            if (i == if_atual && !sel) { est_cor(cr, "#9fb3c8", 0.9); cairo_set_line_width(cr, 2); est_ret(cr, x + 1, yy + 1, sw2 - 2, sh2 - 2, 11); cairo_stroke(cr); }
            char rot[64]; snprintf(rot, sizeof rot, "%s%s", sel ? "✓ " : "", _(IF_NOME[i]));
            est_cor(cr, if_disp[i] ? "#ffffff" : "#9fb3c8", if_disp[i] ? 1 : 0.7);
            if (if_disp[i]) est_texto(cr, rot, x + sw2 / 2, yy + sh2 / 2 + 5, 14, sel, 1, sw2 - 8);
            else { est_texto(cr, rot, x + sw2 / 2, yy + sh2 / 2 - 1, 12.5, 0, 1, sw2 - 8); est_texto(cr, _("em breve"), x + sw2 / 2, yy + sh2 / 2 + 14, 10.5, 0, 1, sw2 - 8); }
            if (if_disp[i]) zona(x, yy, sw2, sh2, Z_IF + i);
        }
    }
    if (modo == M_TRAVA && sem_pin_trava) {   /* entrada sem PIN: botão grande */
        double bw, bh = 96, bx2, by2;
        if (W > H) { bw = W - W * 0.47 - 40; bx2 = W * 0.47 + 10; by2 = H / 2.0 - bh / 2; }
        else { bw = W - 60; bx2 = 30; by2 = H - 40 - bh; }
        est_cor(cr, T.ok, 1); est_ret(cr, bx2, by2, bw, bh, 22); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); est_texto(cr, _("Entrar"), bx2 + bw / 2, by2 + bh / 2 + 10, 28, 1, 1, bw - 20);
        zona(bx2, by2, bw, bh, Z_ENTRAR);
    }
    /* teclado numérico */
    if (passo != P_FEITO && !sem_pin_trava)
        for (int k = 0; k < 12; k++) {
            int col = k % 3, lin = k / 3; double x = kx0 + col * (kw + gap), yy = ky0 + lin * (kh + gap);
            int id; char rot[8];
            if (k < 9) { id = Z_DIG + k + 1; snprintf(rot, sizeof rot, "%d", k + 1); }
            else if (k == 9) { id = Z_APAGA; snprintf(rot, sizeof rot, "⌫"); }
            else if (k == 10) { id = Z_DIG; snprintf(rot, sizeof rot, "0"); }
            else { id = Z_OK; snprintf(rot, sizeof rot, "OK"); }
            double al = esp > 0 ? 0.35 : 1;
            if (id == Z_OK) est_cor(cr, T.ok, al);
            else if (trava) est_cor(cr, "#ffffff", 0.10 * al + (esp > 0 ? 0 : 0.02));
            else est_cor(cr, T.cartao, al);
            est_ret(cr, x, yy, kw, kh, 18); cairo_fill(cr);
            est_cor(cr, id == Z_OK ? "#ffffff" : ctxt, al);
            est_texto(cr, rot, x + kw / 2, yy + kh / 2 + (id == Z_OK ? 8 : 11), id == Z_OK ? 22 : 30, id != Z_APAGA, 1, kw - 10);
            zona(x, yy, kw, kh, id);
        }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); if (d) XFlush(d);
    if (tu_estado_abre("BLOQUEIO_ESTADO")) {
        int ox = 0, oy = 0; Window ch; if (d) XTranslateCoordinates(d, win, raiz, 0, 0, &ox, &oy, &ch);
        static const char *MN[] = {"trava", "definir", "remover"}, *PN[] = {"atual", "novo", "confirma", "feito"};
        fprintf(tu_est_f, "origem=%d %d\nW=%d\nH=%d\ntela=%s\npasso=%s\ndigitos=%d\nmsg=%s\nerro=%d\nfalhas=%d\nespera=%d\npresos=%d\npin=%d\n",
                ox, oy, W, H, MN[modo], PN[passo], nd, msg, msg_erro, falhas, esp, presos, tem_pin());
        /* 23/12: geometria do título e das bolinhas (o teste confere que não há risco entre eles) */
        fprintf(tu_est_f, "pin_geo=%.0f %.0f %.0f %.0f %.0f %.0f %.0f\n", geo_pin[0], geo_pin[1], geo_pin[2], geo_pin[3], geo_pin[4], geo_pin[5], geo_pin[6]);
        fprintf(tu_est_f, "entrada=%d\nseletor=%d\nentrar=%d\ninterface_atual=%s\ninterface_escolhida=%s\n", entrada, com_seletor && modo == M_TRAVA,
                sem_pin_trava, IF_ID[if_atual], IF_ID[if_esc]);
        tu_estado_fecha();
    }
}

/* ---------------------------------------------------------------- ações */
static int acabou;   /* 1 = sair (desbloqueou, guardou, cancelou) */
static int aplicar;  /* 1 = PIN certo ou Entrar: aplicar a interface escolhida */
static double fim_em;   /* passo FEITO: fecha sozinho */
static double agora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void limpa_dig(void) { memset(dig, 0, sizeof dig); nd = 0; }
static void ok(void) {
    if (espera_seg() > 0) return;
    msg_erro = 0;
    if (modo == M_TRAVA || passo == P_ATUAL) {
        if (!nd) return;
        snprintf(msg, sizeof msg, "%s", _("Conferindo…")); desenha();
        if (confere_pin(dig)) {
            falhas = 0; espera_ate = 0; grava_falhas(); limpa_dig(); msg[0] = 0;
            if (modo == M_TRAVA) { aplicar = 1; acabou = 1; return; }
            if (modo == M_REMOVER) {
                unlink(PINARQ); passo = P_FEITO; snprintf(msg, sizeof msg, "%s", _("O tablet não pede mais o PIN.")); fim_em = agora() + 1.5; return;
            }
            passo = P_NOVO; return;
        }
        errou(); limpa_dig();
        snprintf(msg, sizeof msg, _n("PIN errado (%d tentativa)", "PIN errado (%d tentativas)", falhas), falhas); msg_erro = 1;
        return;
    }
    if (passo == P_NOVO) {
        if (nd < 4 || nd > 8) { snprintf(msg, sizeof msg, "%s", _("O PIN precisa ter de 4 a 8 números.")); msg_erro = 1; limpa_dig(); return; }
        snprintf(novo_pin, sizeof novo_pin, "%s", dig); limpa_dig(); msg[0] = 0; passo = P_CONFIRMA; return;
    }
    if (passo == P_CONFIRMA) {
        if (strcmp(dig, novo_pin)) { snprintf(msg, sizeof msg, "%s", _("Os PINs não conferem. Comece de novo.")); msg_erro = 1; limpa_dig(); memset(novo_pin, 0, sizeof novo_pin); passo = P_NOVO; return; }
        snprintf(msg, sizeof msg, "%s", _("Guardando…")); desenha();
        int g = grava_pin(novo_pin); limpa_dig(); memset(novo_pin, 0, sizeof novo_pin);
        if (!g) { snprintf(msg, sizeof msg, _("Não consegui guardar o PIN: %s"), strerror(errno)); msg_erro = 1; passo = P_NOVO; return; }
        passo = P_FEITO; snprintf(msg, sizeof msg, "%s", _("O tablet vai pedir o PIN ao acordar.")); fim_em = agora() + 1.5;
    }
}
static void tecla(int id) {
    if (passo == P_FEITO) return;
    if (id >= Z_IF && id < Z_IF + NIF) { if (if_disp[id - Z_IF]) if_esc = id - Z_IF; return; }   /* escolher não precisa de PIN; aplicar, sim */
    if (id == Z_ENTRAR) { if (sem_pin_trava) { aplicar = 1; acabou = 1; } return; }
    if (id == Z_CANCELA) { acabou = 1; return; }
    if (espera_seg() > 0) return;
    if (id >= Z_DIG && id <= Z_DIG + 9) { if (nd < 8) { dig[nd++] = '0' + (id - Z_DIG); dig[nd] = 0; } if (!msg_erro || nd == 1) { msg[0] = 0; msg_erro = 0; } }
    else if (id == Z_APAGA) { if (nd) dig[--nd] = 0; }
    else if (id == Z_OK) ok();
}

/* ---------------------------------------------------------------- janela */
static void prende(void) {   /* teclado e ponteiro: tenta por até 3 s (a cortina ou um menu podem estar com o ponteiro) */
    for (int i = 0; i < 30 && presos != 3; i++) {
        if (!(presos & 1) && XGrabKeyboard(d, win, True, GrabModeAsync, GrabModeAsync, CurrentTime) == GrabSuccess) presos |= 1;
        if (!(presos & 2) && XGrabPointer(d, win, False, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, win, None, CurrentTime) == GrabSuccess) presos |= 2;
        if (presos != 3) usleep(100000);
    }
}
static int roda_janela(void) {
    if (!getenv("DISPLAY")) setenv("DISPLAY", ":0", 1);
    if (!getenv("XAUTHORITY") && access("/root/.Xauthority", R_OK) == 0) setenv("XAUTHORITY", "/root/.Xauthority", 1);
    if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "bloqueio-tela: sem DISPLAY\n"); return 1; }
    tema_carrega(); idioma_inicia("bloqueio");
    scr = DefaultScreen(d); raiz = RootWindow(d, scr);
    if (modo != M_TRAVA && est_ja_aberto(d, "bloqueio-tela-conf")) return 0;
    XWindowAttributes ra; XGetWindowAttributes(d, raiz, &ra); W = ra.width; H = ra.height;
    if (modo == M_TRAVA) le_interfaces();
    if (modo == M_TRAVA) {
        XSetWindowAttributes at; at.override_redirect = True; at.background_pixel = BlackPixel(d, scr);
        win = XCreateWindow(d, raiz, 0, 0, W, H, 0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel, &at);
        XClassHint ch = {"bloqueio-tela", "bloqueio-tela"}; XSetClassHint(d, win, &ch); XStoreName(d, win, "bloqueio-tela");
        XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | KeyPressMask | VisibilityChangeMask);
        XSelectInput(d, raiz, StructureNotifyMask);   /* giro da tela */
    } else {
        win = XCreateSimpleWindow(d, raiz, 0, 0, W, H, 0, 0, BlackPixel(d, scr));
        est_janela_app(d, win, _("Bloqueio da tela"), "bloqueio-tela-conf");
        XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | KeyPressMask | StructureNotifyMask);
    }
    { long pid = getpid(); XChangeProperty(d, win, XInternAtom(d, "_NET_WM_PID", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1); }
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    if (modo == M_TRAVA) {
        XSync(d, False); usleep(150000); XRaiseWindow(d, win);   /* o Matchbox reempilha as janelas dele depois */
        prende(); XSetInputFocus(d, win, RevertToParent, CurrentTime);
    } else est_foca(d, win);
    desenha();
    int alvo = -1; XEvent e;
    while (!sair && !acabou) {
        while (!XPending(d) && !sair && !acabou) {
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs);
            struct timeval tv, *ptv = NULL;
            if (passo == P_FEITO) { double f = fim_em - agora(); if (f <= 0) { acabou = 1; break; } tv.tv_sec = (long)f; tv.tv_usec = (long)((f - (long)f) * 1e6); ptv = &tv; }
            else if (espera_seg() > 0) { tv.tv_sec = 1; tv.tv_usec = 0; ptv = &tv; }
            else if (modo == M_TRAVA) { time_t t = time(NULL); tv.tv_sec = 60 - t % 60; tv.tv_usec = 50000; ptv = &tv; }   /* relógio */
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, ptv) == 0) desenha();
            if (modo == M_TRAVA && presos != 3) prende();
        }
        if (sair || acabou) break;
        XNextEvent(d, &e);
        if (modo != M_TRAVA && est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == VisibilityNotify && e.xvisibility.state != VisibilityUnobscured) XRaiseWindow(d, win);
        else if (e.type == ConfigureNotify) {
            if (modo == M_TRAVA && e.xconfigure.window == raiz) {
                if (e.xconfigure.width != W || e.xconfigure.height != H) {
                    W = e.xconfigure.width; H = e.xconfigure.height; XMoveResizeWindow(d, win, 0, 0, W, H); cairo_xlib_surface_set_size(sup, W, H); XRaiseWindow(d, win); desenha();
                }
            } else if (e.xconfigure.window == win && (e.xconfigure.width != W || e.xconfigure.height != H)) {
                W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
            }
        } else if (e.type == KeyPress) {
            KeySym ks = XLookupKeysym(&e.xkey, 0);
            if (ks >= XK_0 && ks <= XK_9) tecla(Z_DIG + (int)(ks - XK_0));
            else if (ks >= XK_KP_0 && ks <= XK_KP_9) tecla(Z_DIG + (int)(ks - XK_KP_0));
            else if (ks == XK_BackSpace) tecla(Z_APAGA);
            else if (ks == XK_Return || ks == XK_KP_Enter) tecla(sem_pin_trava ? Z_ENTRAR : Z_OK);
            else if (ks == XK_Escape && modo != M_TRAVA) acabou = 1;
            if (!acabou) desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            alvo = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo != Z_FUNDO && alvo >= 0 && espera_seg() <= 0) { est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (alvo >= 0 && alvo != Z_FUNDO && (alvo != Z_CANCELA || z == alvo)) tecla(alvo);   /* tecla: vale a do apertar (o dedo deriva ao soltar) */
            alvo = -1; if (!acabou) desenha();
        }
    }
    limpa_dig(); memset(novo_pin, 0, sizeof novo_pin);
    if (presos & 1) XUngrabKeyboard(d, CurrentTime);
    if (presos & 2) XUngrabPointer(d, CurrentTime);
    XDestroyWindow(d, win); XCloseDisplay(d);
    if (modo == M_TRAVA && aplicar && !sair) aplica_interface();
    return 0;
}

/* ---------------------------------------------------------------- principal */
static void ao_term(int s) { (void)s; sair = 1; }
static int pid_vivo(void) {
    FILE *f = fopen(PIDARQ, "r"); int p = 0; if (!f) return 0;
    if (fscanf(f, "%d", &p) != 1) p = 0;
    fclose(f);
    return p > 1 && p != getpid() && kill(p, 0) == 0 ? p : 0;
}
int main(int argc, char **argv) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6 (24/12): rótulos com limite → curta/piso/"…" */
    const char *e = getenv("BLOQUEIO_DIR");
    snprintf(DIRB, sizeof DIRB, "%s", e && *e ? e : "/root/.estacao");
    snprintf(PINARQ, sizeof PINARQ, "%s/pin", DIRB); snprintf(FALHAS, sizeof FALHAS, "%s/pin-falhas", DIRB);
    e = getenv("BLOQUEIO_PID"); snprintf(PIDARQ, sizeof PIDARQ, "%s", e && *e ? e : "/tmp/bloqueio-tela.pid");
    const char *c = argc > 1 ? argv[1] : "--definir";
    struct sigaction sg; memset(&sg, 0, sizeof sg); sg.sa_handler = ao_term; sigaction(SIGTERM, &sg, NULL);
    signal(SIGCHLD, SIG_IGN);
    if (!strcmp(c, "--estado")) { printf("%s\n", tem_pin() ? "ligado" : "desligado"); return 0; }
    if (!strcmp(c, "--desliga")) {   /* recuperação por SSH */
        unlink(PINARQ); unlink(FALHAS);
        if (strcmp(conf_le("tela_entrada", "0"), "0")) conf_grava("tela_entrada", "0");
        int p = pid_vivo(); if (p) kill(p, SIGTERM);
        printf("bloqueio-tela: PIN apagado e tela de entrada desligada%s.\n", p ? "; tela aberta fechada" : "");
        return 0;
    }
    if (!strcmp(c, "--estado-entrada")) { printf("%s\n", strcmp(conf_le("tela_entrada", "0"), "0") ? "ligada" : "desligada"); return 0; }
    if (!strcmp(c, "--liga-entrada") || !strcmp(c, "--desliga-entrada")) { conf_grava("tela_entrada", c[2] == 'l' ? "1" : "0"); return 0; }
    if (!strcmp(c, "--entrada") || !strcmp(c, "--ao-apagar") || !strcmp(c, "--trava")) {
        entrada = !strcmp(c, "--entrada");
        int liga = entrada && strcmp(conf_le("tela_entrada", "0"), "0");
        if (!tem_pin() && !liga) return 0;
        sem_pin_trava = !tem_pin();
        if (pid_vivo()) return 0;   /* já travado */
        setsid(); signal(SIGHUP, SIG_IGN); signal(SIGINT, SIG_IGN);
        FILE *f = fopen(PIDARQ, "w"); if (f) { fprintf(f, "%d\n", (int)getpid()); fclose(f); }
        modo = M_TRAVA; le_falhas();
        int r = roda_janela();
        int p = 0; f = fopen(PIDARQ, "r"); if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); }
        if (p == getpid()) unlink(PIDARQ);
        return r;
    }
    if (!strcmp(c, "--definir")) { modo = M_DEFINIR; passo = tem_pin() ? P_ATUAL : P_NOVO; le_falhas(); return roda_janela(); }
    if (!strcmp(c, "--remover")) { if (!tem_pin()) { printf("desligado\n"); return 0; } modo = M_REMOVER; passo = P_ATUAL; le_falhas(); return roda_janela(); }
    if (!strcmp(c, "--png") && argc > 2) {   /* prévia no PC: --png arq [trava|novo|atual] [W H] */
        tema_carrega(); idioma_inicia("bloqueio");
        int ent = argc > 3 && !strcmp(argv[3], "entrada");
        modo = argc > 3 && (!strcmp(argv[3], "trava") || ent) ? M_TRAVA : M_DEFINIR;
        if (modo == M_TRAVA) { com_seletor = 1; if_disp[0] = if_disp[1] = if_disp[3] = 1; entrada = 1; sem_pin_trava = ent; if_esc = 3; } passo = argc > 3 && !strcmp(argv[3], "atual") ? P_ATUAL : P_NOVO;
        if (argc > 5) { W = atoi(argv[4]); H = atoi(argv[5]); }
        nd = sem_pin_trava ? 0 : 2; if (!sem_pin_trava) snprintf(msg, sizeof msg, "%s", modo == M_TRAVA ? _("PIN errado (1 tentativa)") : ""); msg_erro = 1;
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        desenha(); cairo_surface_write_to_png(sup, argv[2]); return 0;
    }
    fprintf(stderr, "uso: bloqueio-tela --ao-apagar | --trava | --definir | --remover | --estado | --desliga\n");
    return 1;
}
