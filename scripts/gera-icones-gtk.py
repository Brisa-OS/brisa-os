#!/usr/bin/env python3
"""gera-icones-gtk.py DESTINO — ícones de ação do tema padrão (hicolor) desenhados em cairo (29/11).
O tablet só tem o hicolor vazio, e o GTK2 não lê SVG (sem librsvg): o NetSurf mostrava "folha com X" em todos
os botões. Gera PNG 16/24/32/48 em DESTINO/usr/share/icons/hicolor/NxN/actions/<nome>.png."""
import sys, os, math, cairo

COR = (0.29, 0.38, 0.47)       # cinza-azulado: legível em tema claro e escuro
VERM = (0.75, 0.25, 0.22)
VERDE = (0.18, 0.62, 0.36)

def seta(c, d):                 # d = -1 esquerda, +1 direita (a ponta fica do lado de d)
    c.move_to(0.5 - 0.3 * d, 0.5); c.line_to(0.5 + 0.3 * d, 0.5); c.stroke()
    c.move_to(0.5 + 0.05 * d, 0.25); c.line_to(0.5 + 0.3 * d, 0.5); c.line_to(0.5 + 0.05 * d, 0.75); c.stroke()
def casa(c):
    c.move_to(0.15, 0.5); c.line_to(0.5, 0.18); c.line_to(0.85, 0.5); c.stroke()
    c.move_to(0.27, 0.42); c.line_to(0.27, 0.82); c.line_to(0.73, 0.82); c.line_to(0.73, 0.42); c.stroke()
def recarrega(c):            # círculo aberto no alto à direita, ponta de seta cheia no fim
    c.arc(0.5, 0.5, 0.3, math.radians(-30), math.radians(270)); c.stroke()
    x, y = 0.5 + 0.3 * math.cos(math.radians(-30)), 0.5 + 0.3 * math.sin(math.radians(-30))
    c.move_to(x + 0.13, y - 0.02); c.line_to(x - 0.02, y + 0.16); c.line_to(x - 0.11, y - 0.12); c.close_path(); c.fill()
def xis(c, cor=None):
    if cor: c.set_source_rgb(*cor)
    c.move_to(0.25, 0.25); c.line_to(0.75, 0.75); c.move_to(0.75, 0.25); c.line_to(0.25, 0.75); c.stroke()
def para(c):
    c.set_source_rgb(*VERM); c.arc(0.5, 0.5, 0.36, 0, 2 * math.pi); c.fill()
    c.set_source_rgb(1, 1, 1); c.move_to(0.34, 0.34); c.line_to(0.66, 0.66); c.move_to(0.66, 0.34); c.line_to(0.34, 0.66); c.stroke()
def menu(c):
    for y in (0.3, 0.5, 0.7): c.move_to(0.2, y); c.line_to(0.8, y); c.stroke()
def mais(c):
    c.set_source_rgb(*VERDE); c.move_to(0.5, 0.2); c.line_to(0.5, 0.8); c.move_to(0.2, 0.5); c.line_to(0.8, 0.5); c.stroke()
def lupa(c):
    c.arc(0.42, 0.42, 0.22, 0, 2 * math.pi); c.stroke(); c.move_to(0.58, 0.58); c.line_to(0.82, 0.82); c.stroke()
def folha(c):
    c.move_to(0.25, 0.12); c.line_to(0.6, 0.12); c.line_to(0.78, 0.3); c.line_to(0.78, 0.88); c.line_to(0.25, 0.88); c.close_path(); c.stroke()
def linhas(c):
    for y in (0.4, 0.55, 0.7): c.move_to(0.35, y); c.line_to(0.68, y); c.stroke()
def disquete(c):
    c.rectangle(0.18, 0.18, 0.64, 0.64); c.stroke(); c.rectangle(0.32, 0.18, 0.36, 0.2); c.stroke(); c.rectangle(0.3, 0.55, 0.4, 0.27); c.stroke()
def pasta(c):
    c.move_to(0.12, 0.3); c.line_to(0.4, 0.3); c.line_to(0.46, 0.38); c.line_to(0.88, 0.38); c.line_to(0.88, 0.8); c.line_to(0.12, 0.8); c.close_path(); c.stroke()
def impressora(c):
    c.rectangle(0.3, 0.15, 0.4, 0.25); c.stroke(); c.rectangle(0.15, 0.4, 0.7, 0.3); c.stroke(); c.rectangle(0.3, 0.6, 0.4, 0.25); c.stroke()
def info(c):
    c.arc(0.5, 0.5, 0.36, 0, 2 * math.pi); c.stroke(); c.move_to(0.5, 0.45); c.line_to(0.5, 0.72); c.stroke()
    c.arc(0.5, 0.31, 0.04, 0, 2 * math.pi); c.fill()
def copia(c):
    c.rectangle(0.18, 0.18, 0.42, 0.5); c.stroke(); c.rectangle(0.4, 0.34, 0.42, 0.5); c.stroke()
def cola(c):
    c.rectangle(0.22, 0.2, 0.56, 0.66); c.stroke(); c.rectangle(0.38, 0.12, 0.24, 0.14); c.stroke()
def tesoura(c):
    c.arc(0.32, 0.72, 0.12, 0, 2 * math.pi); c.stroke(); c.arc(0.68, 0.72, 0.12, 0, 2 * math.pi); c.stroke()
    c.move_to(0.38, 0.62); c.line_to(0.7, 0.15); c.move_to(0.62, 0.62); c.line_to(0.3, 0.15); c.stroke()
def lixeira(c):
    c.move_to(0.2, 0.28); c.line_to(0.8, 0.28); c.stroke(); c.move_to(0.4, 0.28); c.line_to(0.42, 0.16); c.line_to(0.58, 0.16); c.line_to(0.6, 0.28); c.stroke()
    c.move_to(0.27, 0.28); c.line_to(0.32, 0.86); c.line_to(0.68, 0.86); c.line_to(0.73, 0.28); c.stroke()
def tudo(c):
    c.set_dash([0.08, 0.06]); c.rectangle(0.18, 0.18, 0.64, 0.64); c.stroke(); c.set_dash([])
def pula(c, d):
    seta(c, d); c.move_to(0.5 + 0.38 * d, 0.25); c.line_to(0.5 + 0.38 * d, 0.75); c.stroke()

ICONES = {
    "go-previous": lambda c: seta(c, -1), "go-next": lambda c: seta(c, 1), "go-home": casa,
    "view-refresh": recarrega, "process-stop": para, "open-menu": menu, "window-close": xis,
    "list-add": mais, "edit-find": lupa, "edit-clear": lambda c: xis(c, VERM), "edit-copy": copia, "edit-paste": cola,
    "edit-cut": tesoura, "edit-delete": lixeira, "edit-select-all": tudo, "document-save": disquete,
    "document-save-as": disquete, "document-open": pasta, "document-new": folha, "document-print": impressora,
    "help-about": info, "dialog-information": info, "media-skip-forward": lambda c: pula(c, 1),
    "media-skip-backward": lambda c: pula(c, -1), "text-html": lambda c: (folha(c), linhas(c)),
    "text-x-generic": lambda c: (folha(c), linhas(c)),
}
# NetSurf GTK2 (e outros apps GTK2) pedem os nomes antigos de stock (GTK_STOCK_REFRESH = "gtk-refresh"...):
# os mesmos desenhos com esses nomes (29/11: recarregar/parar e o menu continuavam "folha com X")
APELIDOS = {"gtk-refresh": "view-refresh", "gtk-stop": "process-stop", "gtk-justify-fill": "open-menu",
    "gtk-go-back": "go-previous", "gtk-go-forward": "go-next", "gtk-home": "go-home", "gtk-close": "window-close",
    "gtk-add": "list-add", "gtk-find": "edit-find", "gtk-clear": "edit-clear", "gtk-copy": "edit-copy",
    "gtk-paste": "edit-paste", "gtk-cut": "edit-cut", "gtk-delete": "edit-delete", "gtk-select-all": "edit-select-all",
    "gtk-save": "document-save", "gtk-save-as": "document-save-as", "gtk-open": "document-open", "gtk-new": "document-new",
    "gtk-print": "document-print", "gtk-about": "help-about", "gtk-info": "dialog-information",
    "gtk-media-next": "media-skip-forward", "gtk-media-previous": "media-skip-backward", "gtk-file": "text-x-generic"}
for novo, base in APELIDOS.items(): ICONES[novo] = ICONES[base]
dest = sys.argv[1]
for tam in (16, 24, 32, 48):
    d = os.path.join(dest, "usr/share/icons/hicolor/%dx%d/actions" % (tam, tam)); os.makedirs(d, exist_ok=True)
    for nome, f in ICONES.items():
        s = cairo.ImageSurface(cairo.FORMAT_ARGB32, tam, tam); c = cairo.Context(s)
        c.scale(tam, tam); c.set_line_width(max(1.6, tam / 11.0) / tam)
        c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_source_rgb(*COR)
        f(c); s.write_to_png(os.path.join(d, nome + ".png"))
print("%d ícones x 4 tamanhos em %s" % (len(ICONES), dest))
