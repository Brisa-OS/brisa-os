#!/usr/bin/env python3
"""gera-icone-masmorra.py TILES.png SAIDA.png — ícone 128x128 do Brisa Masmorra (15/12), no estilo da Estação
(quadrado arredondado colorido, como o gera-icone.py), com o cavaleiro e a espada da arte Kenney "Tiny Dungeon"
(CC0) ampliados sem borrar. Ex.: gera-icone-masmorra.py buildroot-ext/package/masmorra/src/tiles.png \
        buildroot-ext/loja/receitas/masmorra/icone.png"""
import sys, math, cairo
folha, saida = sys.argv[1], sys.argv[2]
t = cairo.ImageSurface.create_from_png(folha)
s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 128, 128); c = cairo.Context(s)
def ret(x, y, w, h, r):
    c.new_sub_path(); c.arc(x+w-r, y+r, r, -math.pi/2, 0); c.arc(x+w-r, y+h-r, r, 0, math.pi/2)
    c.arc(x+r, y+h-r, r, math.pi/2, math.pi); c.arc(x+r, y+r, r, math.pi, 3*math.pi/2); c.close_path()
ret(4, 4, 120, 120, 24)
g = cairo.LinearGradient(0, 4, 0, 124); g.add_color_stop_rgb(0, 0x5b/255, 0x3a/255, 0x8c/255); g.add_color_stop_rgb(1, 0x2e/255, 0x1d/255, 0x4f/255)
c.set_source(g); c.fill()
def tile(i, x, y, tam):
    c.save(); c.translate(x, y); c.scale(tam / 16, tam / 16)
    c.set_source_surface(t, -(i % 12) * 16, -(i // 12) * 16); c.get_source().set_filter(cairo.FILTER_NEAREST)
    c.rectangle(0, 0, 16, 16); c.fill(); c.restore()
c.set_source_rgba(0, 0, 0, 0.28)   # sombra no chão
c.save(); c.translate(64, 106); c.scale(1, 0.22); c.arc(0, 0, 40, 0, 2 * math.pi); c.restore(); c.fill()
tile(97, 16, 22, 80)    # cavaleiro (5x)
tile(104, 70, 44, 48)   # espada (3x)
s.write_to_png(saida)
