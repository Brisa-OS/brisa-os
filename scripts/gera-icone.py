#!/usr/bin/env python3
"""gera-icone.py TEXTO COR SAIDA.png [TAMANHO_FONTE] — ícone 128x128 no estilo da Estação (29/11):
quadrado arredondado colorido com o texto em branco, negrito. Ex.: gera-icone.py DOOM '#b3261e' doom/icone.png"""
import sys, math, cairo
txt, cor, saida = sys.argv[1], sys.argv[2], sys.argv[3]
tam = float(sys.argv[4]) if len(sys.argv) > 4 else 0
s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 128, 128); c = cairo.Context(s)
def ret(x, y, w, h, r):
    c.new_sub_path(); c.arc(x+w-r, y+r, r, -math.pi/2, 0); c.arc(x+w-r, y+h-r, r, 0, math.pi/2)
    c.arc(x+r, y+h-r, r, math.pi/2, math.pi); c.arc(x+r, y+r, r, math.pi, 3*math.pi/2); c.close_path()
v = int(cor.lstrip('#'), 16); ret(4, 4, 120, 120, 24); c.set_source_rgb((v >> 16 & 255)/255, (v >> 8 & 255)/255, (v & 255)/255); c.fill()
c.select_font_face("DejaVu Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
t = tam or 56
while True:
    c.set_font_size(t); e = c.text_extents(txt)
    if e.x_advance <= 100 or t <= 14: break
    t -= 2
c.set_source_rgb(1, 1, 1); c.move_to(64 - e.x_advance/2 - e.x_bearing*0, 64 + e.height/2 - (e.height + e.y_bearing)); c.show_text(txt)
s.write_to_png(saida)
