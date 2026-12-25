#!/usr/bin/env python3
"""icone-avisos.py (24/12): ícone do app "Avisos" (sino com selo de não lidos; desenho próprio, regra dos ícones de 19/12).
O .desktop não tinha ícone e o Menu mostrava a engrenagem padrão. 128 e 32 px em buildroot-ext/package/brisa-avisos/extra/."""
import os, sys, math, cairo
from importlib.machinery import SourceFileLoader
L = SourceFileLoader('il', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'icones-loja.py')).load_module()
D = os.path.join(L.PROJ, 'buildroot-ext', 'package', 'brisa-avisos', 'extra')
def cor(c, h, a=1.0):
    v = int(h.lstrip('#'), 16); c.set_source_rgba((v >> 16 & 255)/255, (v >> 8 & 255)/255, (v & 255)/255, a)
def desenha(c):
    L.fundo(c, '#f2a33a', '#c8691c')
    # sino
    c.new_path(); c.move_to(64, 24)
    c.curve_to(42, 24, 38, 44, 38, 60); c.line_to(38, 76); c.line_to(28, 88); c.line_to(100, 88); c.line_to(90, 76)
    c.line_to(90, 60); c.curve_to(90, 44, 86, 24, 64, 24); c.close_path(); cor(c, '#ffffff', 0.97); c.fill()
    L.circ(c, 64, 22, 6, '#ffffff')                                 # argola
    L.circ(c, 64, 97, 9, '#ffffff')                                 # badalo
    c.set_line_width(4); cor(c, '#c8691c', 0.55); c.move_to(34, 88); c.line_to(94, 88); c.stroke()
    # selo de não lidos
    L.circ(c, 94, 34, 15, '#d93025'); c.set_line_width(4); cor(c, '#ffffff'); c.arc(94, 34, 15, 0, 2*math.pi); c.stroke()
    c.select_font_face("DejaVu Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(18)
    e = c.text_extents("3"); c.move_to(94 - e.width/2 - e.x_bearing, 34 + e.height/2); cor(c, '#ffffff'); c.show_text("3")
for tam, arq in ((128, 'avisos.png'), (32, '32/avisos.png')):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, tam, tam); c = cairo.Context(s); c.scale(tam / 128, tam / 128)
    desenha(c); s.write_to_png(os.path.join(D, arq)); print(os.path.join(D, arq))
