/* fecha-janela <id> (23/12/2026): pede ao gerenciador de janelas para fechar a janela, como o ✕ do alternador
 * (_NET_CLOSE_WINDOW na raiz; o matchbox repassa WM_DELETE_WINDOW ao app). Para testes no PC (o xdotool do
 * servidor não tem windowquit). gcc -O2 -o fecha-janela fecha-janela.c -lX11 */
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "uso: fecha-janela <id>\n"); return 2; }
    Display *d = XOpenDisplay(NULL); if (!d) return 1;
    Window raiz = DefaultRootWindow(d), w = (Window)strtoul(argv[1], NULL, 0);
    XEvent e = {0}; e.xclient.type = ClientMessage; e.xclient.window = w;
    e.xclient.message_type = XInternAtom(d, "_NET_CLOSE_WINDOW", False);
    e.xclient.format = 32; e.xclient.data.l[0] = CurrentTime; e.xclient.data.l[1] = 2;
    XSendEvent(d, raiz, False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
    XSync(d, False); XCloseDisplay(d); return 0;
}
