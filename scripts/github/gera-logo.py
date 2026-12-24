#!/usr/bin/env python3
# gera-logo.py (24/12): logo do Brisa OS (avatar da organização) e "social preview" de cada repositório (pycairo).
#   gera-logo.py <pasta-saida> [repos-en.conf]
# Saída: <pasta>/logo-org-500.png (500×500), <pasta>/logo-org.svg e, com o repos-en.conf, <pasta>/social/<repo>.png
# (1280×640: logo + nome + frase em inglês). Mesmas cores do banner (scripts/gera-banner.py): azul-noite → azul,
# traços de vento azul-claros. O upload (avatar e social preview) é feito pelo Alan no navegador.
import cairo, math, os, sys

AZUL_NOITE, AZUL, CEU = (.035, .09, .19), (.07, .25, .58), (.12, .55, .9)
VENTO = (.62, .88, 1.0)

def rrect(c, x, y, w, h, r):
    c.new_sub_path(); c.arc(x+w-r, y+r, r, -math.pi/2, 0); c.arc(x+w-r, y+h-r, r, 0, math.pi/2)
    c.arc(x+r, y+h-r, r, math.pi/2, math.pi); c.arc(x+r, y+r, r, math.pi, 1.5*math.pi); c.close_path()

def fundo(c, x, y, w, h):
    g = cairo.LinearGradient(x, y, x+w, y+h)
    g.add_color_stop_rgb(0, *AZUL_NOITE); g.add_color_stop_rgb(.55, *AZUL); g.add_color_stop_rgb(1, *CEU)
    c.set_source(g)

def marca(c, cx, cy, s):
    """Três rajadas de vento com a ponta enrolada, numa caixa de ~s×s centrada em (cx, cy)."""
    c.save(); c.translate(cx - s/2, cy - s/2); c.scale(s/100, s/100)
    c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    # (y da linha, início x, fim x antes da volta, raio da volta, espessura, opacidade)
    rajadas = [(32, 6, 58, 9, 8.5, 1.0), (58, 14, 80, 9.5, 8.5, 1.0), (84, 6, 46, 8, 8.5, .85)]
    for i, (y, x0, x1, r, lw, a) in enumerate(rajadas):
        c.new_path(); c.move_to(x0, y)
        # linha que ondula de leve (brisa), terminando numa volta para cima (o "caracol" do vento)
        c.curve_to(x0 + (x1-x0)*.35, y - 3.5, x0 + (x1-x0)*.7, y + 3.5, x1, y)
        c.arc_negative(x1, y - r, r, math.pi/2, -math.pi*1.05)   # volta por cima e enrola para dentro
        c.set_line_width(lw)
        c.set_source_rgba(*(VENTO if i != 1 else (1, 1, 1)), a); c.stroke()
    c.restore()

def logo(c, n):
    rrect(c, 0, 0, n, n, n*.22); fundo(c, 0, 0, n, n); c.fill()
    # brilho suave no alto (dá volume sem pesar em tamanho pequeno)
    g = cairo.RadialGradient(n*.25, n*.15, 0, n*.25, n*.15, n*.8)
    g.add_color_stop_rgba(0, 1, 1, 1, .16); g.add_color_stop_rgba(1, 1, 1, 1, 0)
    rrect(c, 0, 0, n, n, n*.22); c.set_source(g); c.fill()
    marca(c, n*.5, n*.52, n*.68)

def gera_logo(pasta):
    for tipo in ("png", "svg"):
        s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 500, 500) if tipo == "png" else \
            cairo.SVGSurface(os.path.join(pasta, "logo-org.svg"), 500, 500)
        c = cairo.Context(s); c.set_antialias(cairo.ANTIALIAS_BEST); logo(c, 500)
        if tipo == "png": s.write_to_png(os.path.join(pasta, "logo-org-500.png"))
        s.finish()
    # prévia em tamanho de avatar pequeno (conferência de legibilidade; não é para upload)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 40, 40); c = cairo.Context(s); logo(c, 40)
    s.write_to_png(os.path.join(pasta, "logo-org-40-previa.png"))

def quebra(c, texto, largura):
    linhas, atual = [], ""
    for p in texto.split():
        t = (atual + " " + p).strip()
        if c.text_extents(t).x_advance > largura and atual: linhas.append(atual); atual = p
        else: atual = t
    if atual: linhas.append(atual)
    return linhas

def social(pasta, repo, nome, frase):
    W, H = 1280, 640
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H); c = cairo.Context(s); c.set_antialias(cairo.ANTIALIAS_BEST)
    fundo(c, 0, 0, W, H); c.paint()
    for k in range(9):   # ondas de brisa no fundo, como no banner
        y0 = 40 + k*72; c.move_to(-20, y0)
        for x in range(-20, W+40, 40): c.line_to(x, y0 + 30*math.sin(x/190 + k*.8) + 12*math.sin(x/67 + k))
        c.set_source_rgba(1, 1, 1, .03 + .012*(k % 3)); c.set_line_width(2 + k % 3); c.stroke()
    c.save(); c.translate(90, 150); logo(c, 240); c.restore()
    x = 390
    c.select_font_face("Fira Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
    c.set_font_size(30); c.set_source_rgb(*VENTO); c.move_to(x, 205); c.show_text("FREE SOFTWARE · GPL" if nome == "Brisa OS" else "BRISA OS")
    tam = 76
    c.select_font_face("Fira Sans ExtraBold"); c.set_font_size(tam)
    while c.text_extents(nome).x_advance > W - x - 70 and tam > 40: tam -= 4; c.set_font_size(tam)
    c.set_source_rgb(1, 1, 1); c.move_to(x, 205 + tam + 10); c.show_text(nome)
    c.select_font_face("Fira Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL); c.set_font_size(30)
    c.set_source_rgb(.85, .93, 1)
    y = 205 + tam + 70
    linhas = quebra(c, frase, W - x - 70)
    for sep in (":", ";", " ("):   # frase longa: fica a primeira parte (antes de ":", ";" ou parênteses)
        if len(linhas) <= 3: break
        if sep in frase: frase = frase.split(sep)[0]; linhas = quebra(c, frase, W - x - 70)
    if len(linhas) > 3: linhas = linhas[:3]; linhas[2] += "…"
    for l in linhas: c.move_to(x, y); c.show_text(l); y += 42
    c.select_font_face("Fira Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(22)
    c.set_source_rgba(1, 1, 1, .7); c.move_to(90, H - 60)
    c.show_text("Lightweight, touch-first Linux for old tablets  ·  github.com/Brisa-OS/" + repo)
    s.write_to_png(os.path.join(pasta, "social", repo + ".png"))

if __name__ == "__main__":
    pasta = sys.argv[1]; os.makedirs(os.path.join(pasta, "social"), exist_ok=True)
    gera_logo(pasta)
    if len(sys.argv) > 2:
        for l in open(sys.argv[2], encoding="utf-8"):
            if not l.strip() or l.lstrip().startswith("#"): continue
            campos = [x.strip() for x in l.split("|")]
            if len(campos) < 4: continue
            repo, frase, _, nome = campos[:4]
            social(pasta, repo, nome, frase)
