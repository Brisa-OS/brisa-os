/*
 * area-transf 1.0: área de transferência única da Estação A13 (como o autocutsel, mas mínimo).
 * - O X tem duas "áreas": PRIMARY (o que se seleciona arrastando) e CLIPBOARD (Ctrl+C/Ctrl+Insert).
 *   No toque isso confunde: aqui as duas viram uma só. Selecionou → já está "copiado"; copiou num app
 *   GTK → a seleção também passa a ser esse texto.
 * - Guarda uma cópia do texto: colar funciona mesmo depois de fechar o app de onde se copiou.
 * - Colar: Shift+Insert (tecla "Colar" do teclado virtual) funciona no xterm, GTK e NetSurf.
 * Leve: dorme até o XFixes avisar que uma seleção mudou de dono.
 *   area-transf            (daemon; iniciado pelo .xinitrc)
 *   area-transf --mostra   escreve o texto guardado no stdout
 *   area-transf --copia    copia o stdin (menu "Copiar" dos campos dos nossos apps, 29/11): assume a CLIPBOARD,
 *                          entrega o texto ao daemon e sai (o daemon fica com ele, como num app que fechou)
 */
#include <time.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xfixes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static Display *d; static Window w;
static Atom PRIMARY_, CLIPBOARD, UTF8, TARGETS, PROP, TEXTO_ATOM;
static unsigned char *texto; static unsigned long ntexto;
#define MAXTEXTO (256 * 1024)

/* pede o texto da seleção sel ao dono atual; devolve 1 se pegou */
static int busca(Atom sel) {
    XConvertSelection(d, sel, UTF8, PROP, w, CurrentTime);
    XFlush(d);
    XEvent e;
    for (int i = 0; i < 100; i++) {   /* até ~1 s */
        if (XCheckTypedWindowEvent(d, w, SelectionNotify, &e)) {
            if (e.xselection.property == None) return 0;
            Atom tipo; int fmt; unsigned long n, resto; unsigned char *dados = NULL;
            if (XGetWindowProperty(d, w, PROP, 0, MAXTEXTO / 4, True, AnyPropertyType, &tipo, &fmt, &n, &resto, &dados) != Success || !dados) return 0;
            if (fmt == 8 && n > 0) {
                free(texto); texto = malloc(n + 1); memcpy(texto, dados, n); texto[n] = 0; ntexto = n;
                /* guarda também numa propriedade da janela raiz (para "area-transf --mostra") */
                XChangeProperty(d, DefaultRootWindow(d), TEXTO_ATOM, UTF8, 8, PropModeReplace, texto, ntexto);
            }
            XFree(dados);
            return fmt == 8 && n > 0;
        }
        usleep(10000);
    }
    return 0;
}
static void atende(XSelectionRequestEvent *r) {
    XSelectionEvent s = {0};
    s.type = SelectionNotify; s.requestor = r->requestor; s.selection = r->selection;
    s.target = r->target; s.time = r->time; s.property = None;
    Atom prop = r->property != None ? r->property : r->target;
    if (r->target == TARGETS) {
        Atom alvos[3] = {TARGETS, UTF8, XA_STRING};
        XChangeProperty(d, r->requestor, prop, XA_ATOM, 32, PropModeReplace, (unsigned char *)alvos, 3);
        s.property = prop;
    } else if ((r->target == UTF8 || r->target == XA_STRING) && texto) {
        XChangeProperty(d, r->requestor, prop, r->target, 8, PropModeReplace, texto, ntexto);
        s.property = prop;
    }
    XSendEvent(d, r->requestor, False, 0, (XEvent *)&s);
}
int main(int argc, char **argv) {
    if (!(d = XOpenDisplay(NULL))) return 1;
    PRIMARY_ = XA_PRIMARY; CLIPBOARD = XInternAtom(d, "CLIPBOARD", False);
    UTF8 = XInternAtom(d, "UTF8_STRING", False); TARGETS = XInternAtom(d, "TARGETS", False);
    PROP = XInternAtom(d, "_AREA_TRANSF", False); TEXTO_ATOM = XInternAtom(d, "_ESTACAO_AREA_TRANSF", False);
    if (argc > 1 && !strcmp(argv[1], "--mostra")) {
        Atom tipo; int fmt; unsigned long n, resto; unsigned char *dados = NULL;
        if (XGetWindowProperty(d, DefaultRootWindow(d), TEXTO_ATOM, 0, MAXTEXTO / 4, False, AnyPropertyType, &tipo, &fmt, &n, &resto, &dados) == Success && dados) {
            fwrite(dados, 1, n, stdout); XFree(dados);
        }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--copia")) {
        size_t cap = 4096, n = 0; texto = malloc(cap); int ch;
        while ((ch = getchar()) != EOF && n < MAXTEXTO) { if (n + 1 >= cap) texto = realloc(texto, cap *= 2); texto[n++] = ch; }
        while (n && (texto[n - 1] == '\n')) n--;
        texto[n] = 0; ntexto = n;
        w = XCreateSimpleWindow(d, DefaultRootWindow(d), -10, -10, 1, 1, 0, 0, 0);
        XChangeProperty(d, DefaultRootWindow(d), TEXTO_ATOM, UTF8, 8, PropModeReplace, texto, ntexto);
        XSetSelectionOwner(d, CLIPBOARD, w, CurrentTime); XSetSelectionOwner(d, PRIMARY_, w, CurrentTime); XFlush(d);
        /* atende os pedidos (o daemon busca o texto logo); sai 1 s depois do 1º pedido ou em 5 s */
        time_t ini = time(NULL), primeiro = 0; XEvent e;
        while (time(NULL) - ini < 5 && !(primeiro && time(NULL) - primeiro >= 1)) {
            while (XPending(d)) {
                XNextEvent(d, &e);
                if (e.type == SelectionRequest) { atende(&e.xselectionrequest); if (!primeiro) primeiro = time(NULL); }
                else if (e.type == SelectionClear && e.xselectionclear.selection == CLIPBOARD) return 0;
            }
            usleep(20000);
        }
        return 0;
    }
    int ev_base, err_base;
    if (!XFixesQueryExtension(d, &ev_base, &err_base)) { fprintf(stderr, "area-transf: sem XFixes\n"); return 1; }
    w = XCreateSimpleWindow(d, DefaultRootWindow(d), -10, -10, 1, 1, 0, 0, 0);
    XFixesSelectSelectionInput(d, DefaultRootWindow(d), PRIMARY_, XFixesSetSelectionOwnerNotifyMask);
    XFixesSelectSelectionInput(d, DefaultRootWindow(d), CLIPBOARD, XFixesSetSelectionOwnerNotifyMask);
    XEvent e;
    for (;;) {
        XNextEvent(d, &e);
        if (e.type == ev_base + XFixesSelectionNotify) {
            XFixesSelectionNotifyEvent *n = (XFixesSelectionNotifyEvent *)&e;
            if (n->owner == w) continue;                          /* fomos nós */
            if (n->owner == None) {   /* o app dono fechou: assumimos com o texto guardado */
                if (texto) XSetSelectionOwner(d, n->selection, w, CurrentTime);
                continue;
            }
            Atom outra = n->selection == PRIMARY_ ? CLIPBOARD : PRIMARY_;
            /* pega o texto do novo dono e assume a OUTRA seleção (CLIPBOARD também, se veio da
               PRIMARY: assim colar funciona mesmo depois que o app fechar) */
            if (busca(n->selection)) {
                XSetSelectionOwner(d, outra, w, CurrentTime);
                if (n->selection == CLIPBOARD) continue;
                /* a PRIMARY continua com o app (a seleção visível); se ele fechar, o XFixes avisa com
                   owner None e a CLIPBOARD (nossa) segue valendo */
            }
        } else if (e.type == SelectionRequest) {
            atende(&e.xselectionrequest);
        } else if (e.type == SelectionClear) {
            /* outro app assumiu uma seleção: o XFixes avisa e buscamos de novo */
        }
    }
}
