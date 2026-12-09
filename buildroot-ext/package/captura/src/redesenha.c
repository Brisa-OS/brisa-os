/*
 * redesenha: força todas as janelas a se redesenharem (como o xrefresh). Mapeia e destrói uma janela
 * transparente (fundo None) do tamanho da tela: ao sumir, o X manda Expose para tudo o que estava
 * embaixo. Usado pelo "teclado" ao fechar: o NetSurf crescia de volta mas deixava uma faixa vazia (28/11).
 */
#include <X11/Xlib.h>
#include <unistd.h>
int main(void) {
    Display *d = XOpenDisplay(NULL); if (!d) return 1;
    int s = DefaultScreen(d);
    XSetWindowAttributes a; a.override_redirect = True; a.background_pixmap = None;
    Window w = XCreateWindow(d, RootWindow(d, s), 0, 0, DisplayWidth(d, s), DisplayHeight(d, s), 0, CopyFromParent,
                             InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixmap, &a);
    XMapRaised(d, w); XSync(d, False); usleep(20000);
    XDestroyWindow(d, w); XSync(d, False); XCloseDisplay(d);
    return 0;
}
