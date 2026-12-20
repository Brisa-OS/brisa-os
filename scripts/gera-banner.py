#!/usr/bin/env python3
# Banner do Brisa OS (PNG + SVG) com pycairo. Uso: banner.py <saida-sem-ext> <pt|en> <inicio.png> <retrato.png>
import cairo, math, sys
saida, lang, img_l, img_p = sys.argv[1:5]
W, H = 1280, 420
T = {
 'pt': ("Um tablet de 2012 virou um PDA moderno.",
        "1 núcleo a 1 GHz · 512 MB de RAM · sistema de ~35 MB",
        ["Feito para o dedo", "Atualiza pela rede", "95 apps na loja", "Jogos clássicos"]),
 'en': ("A 2012 tablet turned into a modern PDA.",
        "1 core at 1 GHz · 512 MB RAM · a ~35 MB system",
        ["Made for fingers", "Updates over the air", "95 store apps", "Classic games"]),
}[lang]

def rrect(c, x, y, w, h, r):
    c.new_sub_path(); c.arc(x+w-r, y+r, r, -math.pi/2, 0); c.arc(x+w-r, y+h-r, r, 0, math.pi/2)
    c.arc(x+r, y+h-r, r, math.pi/2, math.pi); c.arc(x+r, y+r, r, math.pi, 1.5*math.pi); c.close_path()

def tablet(c, png, cx, cy, ang, escala, borda=20):
    im = cairo.ImageSurface.create_from_png(png); iw, ih = im.get_width(), im.get_height()
    sw, sh = iw*escala, ih*escala; bw, bh = sw+2*borda, sh+2*borda
    c.save(); c.translate(cx, cy); c.rotate(ang)
    for i in range(14, 0, -1):            # sombra suave
        c.set_source_rgba(0, 0, 0, 0.022); rrect(c, -bw/2+10-i, -bh/2+18-i, bw+2*i, bh+2*i, 26+i); c.fill()
    g = cairo.LinearGradient(0, -bh/2, 0, bh/2); g.add_color_stop_rgb(0, .16, .17, .2); g.add_color_stop_rgb(1, .05, .05, .07)
    c.set_source(g); rrect(c, -bw/2, -bh/2, bw, bh, 26); c.fill()
    c.set_source_rgba(1, 1, 1, .10); c.set_line_width(1.5); rrect(c, -bw/2+1, -bh/2+1, bw-2, bh-2, 25); c.stroke()
    c.save(); rrect(c, -sw/2, -sh/2, sw, sh, 6); c.clip()
    c.translate(-sw/2, -sh/2); c.scale(escala, escala); c.set_source_surface(im, 0, 0)
    c.get_source().set_filter(cairo.FILTER_BEST); c.paint(); c.restore()
    g = cairo.LinearGradient(-sw/2, -sh/2, sw/2, sh/2)   # reflexo
    g.add_color_stop_rgba(0, 1, 1, 1, .10); g.add_color_stop_rgba(.45, 1, 1, 1, 0)
    c.set_source(g); rrect(c, -sw/2, -sh/2, sw, sh, 6); c.fill()
    c.restore()

def desenha(c):
    g = cairo.LinearGradient(0, 0, W, H)
    g.add_color_stop_rgb(0, .035, .09, .19); g.add_color_stop_rgb(.55, .07, .25, .58); g.add_color_stop_rgb(1, .12, .55, .9)
    c.set_source(g); c.paint()
    for k in range(7):                    # ondas de "brisa"
        y0 = 70 + k*52; c.move_to(-20, y0)
        for x in range(-20, W+40, 40):
            c.line_to(x, y0 + 26*math.sin(x/170 + k*.8) + 12*math.sin(x/61 + k))
        c.set_source_rgba(1, 1, 1, .035 + .012*(k % 3)); c.set_line_width(2 + k % 3); c.stroke()
    # marca: três traços de vento (com a ponta enrolada)
    c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_source_rgb(.55, .85, 1); c.set_line_width(6)
    for (x0, y0, l) in [(62, 78, 58), (62, 100, 76), (62, 122, 44)]:
        c.move_to(x0, y0); c.line_to(x0+l, y0)
        c.curve_to(x0+l+16, y0, x0+l+16, y0-20, x0+l+2, y0-18); c.stroke()
    c.select_font_face("Fira Sans ExtraBold"); c.set_font_size(84); c.set_source_rgb(1, 1, 1)
    c.move_to(168, 128); c.show_text("Brisa OS")
    c.select_font_face("Fira Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
    c.set_font_size(30); c.set_source_rgb(1, 1, 1); c.move_to(62, 204); c.show_text(T[0])
    c.select_font_face("Fira Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL)
    c.set_font_size(21); c.set_source_rgb(.8, .9, 1); c.move_to(62, 246); c.show_text(T[1])
    x, y = 60, 290
    for i, t in enumerate(T[2]):
        c.select_font_face("Fira Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(16)
        w = c.text_extents(t).x_advance + 32
        if x + w > 745: x, y = 60, y + 50
        c.set_source_rgba(1, 1, 1, .14); rrect(c, x, y, w, 38, 19); c.fill()
        c.set_source_rgba(1, 1, 1, .35); c.set_line_width(1); rrect(c, x+.5, y+.5, w-1, 37, 18.5); c.stroke()
        c.set_source_rgb(1, 1, 1); c.move_to(x+16, y+25); c.show_text(t); x += w + 12
    tablet(c, img_l, 975, 196, -0.045, 0.5, 16)
    tablet(c, img_p, 1196, 250, 0.06, 0.33, 11)

for tipo in ("png", "svg"):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H) if tipo == "png" else cairo.SVGSurface(saida + ".svg", W, H)
    c = cairo.Context(s); c.set_antialias(cairo.ANTIALIAS_BEST); desenha(c)
    if tipo == "png": s.write_to_png(saida + ".png")
    s.finish()
