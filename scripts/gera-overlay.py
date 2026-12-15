#!/usr/bin/env python3
"""gera-overlay.py PASTA — overlays de toque do RetroArch no estilo do Brisa Controle (14/12, docs/17).

O RetroArch desenha o overlay pela GPU no mesmo quadro do jogo (custo ~0) e lê o multitoque pelo driver udev.
Sai em PASTA: <modelo>.png (800x480, fundo transparente) + <modelo>.cfg (zonas de toque em pixels da imagem).
Modelos: atari (direcional + 1 tiro), dois (B A), quatro (Y X B A + L R), gba (B A + L R), pce (II I), megadrive (A B C). Todos têm SELECT/START, menu (≡) e sair (✕).
"""
import sys, os, math, cairo

W, H = 800, 480
PASTA = sys.argv[1] if len(sys.argv) > 1 else '.'
os.makedirs(PASTA, exist_ok=True)

def hexrgb(h):
    v = int(h.lstrip('#'), 16)
    return ((v >> 16) & 255) / 255, ((v >> 8) & 255) / 255, (v & 255) / 255

FUNDO = '#0e151d'

def ret(c, x, y, w, h, r):
    c.new_sub_path(); c.arc(x + w - r, y + r, r, -math.pi / 2, 0); c.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
    c.arc(x + r, y + h - r, r, math.pi / 2, math.pi); c.arc(x + r, y + r, r, math.pi, 3 * math.pi / 2); c.close_path()

def texto(c, t, x, y, tam, cor):
    c.select_font_face('DejaVu Sans', cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(tam)
    e = c.text_extents(t); c.set_source_rgb(*hexrgb(cor))
    c.move_to(x - e.width / 2 - e.x_bearing, y - e.height / 2 - e.y_bearing); c.show_text(t); c.new_path()

def circulo(c, x, y, r, cor, rot, tam=None):
    c.new_path(); c.arc(x, y, r, 0, 2 * math.pi); c.set_source_rgba(*hexrgb(FUNDO), 0.55); c.fill_preserve()
    c.set_source_rgb(*hexrgb(cor)); c.set_line_width(3); c.stroke()
    texto(c, rot, x, y, tam or r * 0.8, cor)

def pilula(c, x, y, w, h, cor, rot):
    c.new_path(); ret(c, x - w / 2, y - h / 2, w, h, h / 2); c.set_source_rgba(*hexrgb(FUNDO), 0.55); c.fill_preserve()
    c.set_source_rgb(*hexrgb(cor)); c.set_line_width(2.5); c.stroke()
    texto(c, rot, x, y, h * 0.42, cor)

def direcional(c, x, y, a):
    """cruz de direção com lado total a (px)"""
    b = a / 3
    c.new_path()
    for (dx, dy, w, h) in ((-b / 2, -a / 2, b, a), (-a / 2, -b / 2, a, b)):
        ret(c, x + dx, y + dy, w, h, 8)
    c.set_source_rgba(*hexrgb(FUNDO), 0.55); c.fill()
    # contorno: retângulos sobrepostos (cada braço)
    c.set_source_rgb(*hexrgb('#c8d3df')); c.set_line_width(2.5)
    for (dx, dy, w, h) in ((-b / 2, -a / 2, b, a), (-a / 2, -b / 2, a, b)):
        ret(c, x + dx, y + dy, w, h, 8); c.stroke()
    c.arc(x, y, b * 0.42, 0, 2 * math.pi); c.set_source_rgba(*hexrgb(FUNDO), 0.9); c.fill()
    s = b * 0.28
    for ang in (0, 90, 180, 270):   # setinhas
        r = math.radians(ang); cx, cy = x + math.cos(r) * a * 0.36, y + math.sin(r) * a * 0.36
        c.move_to(cx + math.cos(r) * s, cy + math.sin(r) * s)
        c.line_to(cx + math.cos(r + 2.3) * s, cy + math.sin(r + 2.3) * s)
        c.line_to(cx + math.cos(r - 2.3) * s, cy + math.sin(r - 2.3) * s); c.close_path()
        c.set_source_rgb(*hexrgb('#c8d3df')); c.fill()

def gera(nome, botoes, extras_l_r):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H); c = cairo.Context(s)
    descs = []
    # direcional: área de 8 direções (diagonal = duas setas), maior que o desenho (bordas do touch são imprecisas)
    DX, DY, DA = 112, 352, 180
    direcional(c, DX, DY, DA)
    descs.append('dpad_area,%d,%d,rect,%d,%d' % (DX, DY, DA / 2 + 22, DA / 2 + 22))
    # botões da direita: (nome retroarch, rótulo, cor, x, y, raio)
    for (k, rot, cor, x, y, r) in botoes:
        circulo(c, x, y, r, cor, rot, min(r * 0.8, 1.7 * r / max(1, len(rot))))
        descs.append('%s,%d,%d,radial,%d,%d' % (k, x, y, r + 12, r + 12))
    if extras_l_r:
        for (k, rot, x) in (('l', 'L', 70), ('r', 'R', 730)):
            pilula(c, x, 118, 96, 44, '#e0a030', rot)
            descs.append('%s,%d,%d,rect,%d,%d' % (k, x, 118, 56, 30))
    sel, sta = {'atari': ('SELECT', 'RESET'), 'pce': ('SELECT', 'RUN'), 'megadrive': ('MODE', 'START')}.get(nome, ('SELECT', 'START'))
    for (k, rot, x) in (('select', sel, 330), ('start', sta, 470)):
        pilula(c, x, 452, 112, 40, '#c8d3df', rot)
        descs.append('%s,%d,%d,rect,%d,%d' % (k, x, 452, 64, 30))
    # menu do RetroArch (salvar/carregar estado) e sair, nos cantos de cima
    circulo(c, 30, 30, 22, '#c8d3df', '≡', 26)
    descs.append('menu_toggle,30,30,radial,34,34')
    c.new_path(); c.arc(770, 30, 22, 0, 2 * math.pi); c.set_source_rgba(*hexrgb('#d93b3b'), 0.9); c.fill()
    texto(c, '✕', 770, 30, 24, '#ffffff')
    descs.append('exit_emulator,770,30,radial,34,34')
    s.write_to_png(os.path.join(PASTA, nome + '.png'))
    with open(os.path.join(PASTA, nome + '.cfg'), 'w') as f:
        f.write('# Overlay de toque "%s" do Brisa (gerado por scripts/gera-overlay.py)\n' % nome)
        f.write('overlays = 1\noverlay0_overlay = "%s.png"\noverlay0_full_screen = true\noverlay0_normalized = false\n' % nome)
        f.write('overlay0_descs = %d\n' % len(descs))
        for i, d in enumerate(descs):
            f.write('overlay0_desc%d = "%s"\n' % (i, d))

# cores no padrão do controle: A vermelho, B amarelo, X azul, Y verde
gera('atari', [('b', 'FOGO', '#e05555', 690, 356, 62)], False)
gera('dois', [('b', 'B', '#e0b040', 625, 380, 46), ('a', 'A', '#e05555', 728, 318, 46)], False)
gera('quatro', [('y', 'Y', '#4caf50', 612, 352, 38), ('x', 'X', '#5b8def', 681, 286, 38),
                ('a', 'A', '#e05555', 750, 352, 38), ('b', 'B', '#e0b040', 681, 418, 38)], True)
# 15/12: modelos por console (nomes da direita = botões do RetroPad que cada núcleo usa)
gera('gba', [('b', 'B', '#e0b040', 625, 380, 46), ('a', 'A', '#e05555', 728, 318, 46)], True)          # gpsp
gera('pce', [('b', 'II', '#e0b040', 625, 380, 46), ('a', 'I', '#e05555', 728, 318, 46)], False)        # pce_fast: I = A, II = B
gera('megadrive', [('y', 'A', '#5b8def', 582, 408, 40), ('b', 'B', '#e0b040', 670, 366, 40),        # picodrive: A = Y,
                   ('a', 'C', '#e05555', 752, 318, 40)], False)                                        # B = B, C = A
# Quake (tyrquake): R2 atira, L2 pula, X e A = passo para o lado (o d-pad anda e vira)
gera('quake', [('x', '◀', '#5b8def', 612, 352, 38), ('l2', 'PULO', '#4caf50', 681, 286, 38),
               ('a', '▶', '#5b8def', 750, 352, 38), ('r2', 'FOGO', '#e05555', 681, 418, 42)], False)
print('overlays em', PASTA)
