#!/usr/bin/env python3
"""icones-loja.py — ícones 128x128 dos apps da loja (19/12/2026, regra do Alan: todo app tem ícone de verdade,
nunca só texto/letra numa caixa).

  scripts/icones-loja.py [id ...]     gera (ou só os ids dados) em buildroot-ext/loja/receitas/<id>/icone.png
  scripts/icones-loja.py --folha X.png  folha de contato para conferir

Duas fontes:
  OFICIAIS: ícone do próprio projeto, tirado do código-fonte que o Buildroot baixou (licença livre do projeto);
            escalado para 112 px no centro de 128 (como os ícones de tema).
  DESENHOS: pictogramas próprios (cairo) no estilo da Estação: quadrado arredondado com degradê + desenho.
"""
import glob, math, os, sys
import cairo

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REC = os.path.join(PROJ, 'buildroot-ext', 'loja', 'receitas')
B = os.environ.get('ICONES_BUILD') or os.path.expanduser('~/build/ainol-a13/br-out-weston/build')  # 22/12: no notebook não há mais build/; use o do servidor

def g1(pad):
    r = glob.glob(os.path.join(B, pad)); return r[0] if r else None

OFICIAIS = {   # id: (arquivo no fonte, origem/licença para o docs)
    'doom': ('chocolate-doom-*/data/doom.png', 'Chocolate Doom (GPL-2.0)'),
    'dosbox': ('dosbox-*/src/dosbox.ico', 'DOSBox (GPL-2.0)'),
    'xmoto': ('xmoto-*/extra/xmoto.png', 'X-Moto (GPL-2.0)'),
    'vim': ('vim-*/runtime/vimlogo.svg', 'Vim (licença Vim)'),
    'openttd': ('openttd-*/media/openttd.128.png', 'OpenTTD (GPL-2.0)'),
    'scummvm': ('scummvm-*/icons/scummvm.svg', 'ScummVM (GPL-3.0)'),
    'etr': ('etr-*/resources/etracericon.svg', 'Extreme Tux Racer (GPL-2.0)'),
    'flare': ('flare-engine-*/distribution/flare_logo_icon.png', 'Flare (GPL-3.0 / CC-BY-SA)'),
    'rocksndiamonds': ('rocksndiamonds-*/graphics/gfx_classic/icons/icon.png', "Rocks'n'Diamonds (GPL-2.0)"),
    'stella': ('stella-*/src/common/stella-128x128.png', 'Stella (GPL-2.0)'),
    'tyrian': ('opentyrian-c*/linux/icons/tyrian-128.png', 'OpenTyrian (GPL-2.0)'),
    'dinothawr': ('libretro-dinothawr-*/android/ic_launcher-web.png', 'Dinothawr (GPL-3.0)'),
}

# ---------------------------------------------------------------- utilidades de desenho
def rgb(h, a=1.0):
    v = int(h.lstrip('#'), 16); return ((v >> 16 & 255) / 255, (v >> 8 & 255) / 255, (v & 255) / 255, a)
def cor(c, h, a=1.0): c.set_source_rgba(*rgb(h, a))
def ret(c, x, y, w, h, r):
    r = min(r, w / 2, h / 2)
    c.new_sub_path(); c.arc(x + w - r, y + r, r, -math.pi / 2, 0); c.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
    c.arc(x + r, y + h - r, r, math.pi / 2, math.pi); c.arc(x + r, y + r, r, math.pi, 3 * math.pi / 2); c.close_path()
def fundo(c, c1, c2):
    ret(c, 4, 4, 120, 120, 24)
    g = cairo.LinearGradient(0, 4, 0, 124); g.add_color_stop_rgba(0, *rgb(c1)); g.add_color_stop_rgba(1, *rgb(c2))
    c.set_source(g); c.fill()
def circ(c, x, y, r, h, a=1.0): c.arc(x, y, r, 0, 2 * math.pi); cor(c, h, a); c.fill()
def caixa(c, x, y, w, h, r, hcor, a=1.0): ret(c, x, y, w, h, r); cor(c, hcor, a); c.fill()
def linha(c, pts, hcor, lw, fecha=False, cap=cairo.LINE_CAP_ROUND):
    c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]
    if fecha: c.close_path()
    cor(c, hcor); c.set_line_width(lw); c.set_line_cap(cap); c.set_line_join(cairo.LINE_JOIN_ROUND); c.stroke()
def poli(c, pts, hcor, a=1.0):
    c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]; c.close_path(); cor(c, hcor, a); c.fill()
def texto(c, t, x, y, tam, hcor, negrito=True):
    c.select_font_face('DejaVu Sans', 0, 1 if negrito else 0); c.set_font_size(tam); e = c.text_extents(t)
    c.move_to(x - e.x_advance / 2, y + e.height / 2 - (e.height + e.y_bearing)); cor(c, hcor); c.show_text(t)
def dpad(c, x, y, s, h):
    caixa(c, x - s / 2, y - s * 1.5, s, s * 3, s * .25, h); caixa(c, x - s * 1.5, y - s / 2, s * 3, s, s * .25, h)

# ---------------------------------------------------------------- pictogramas
def d_gameboy(c):
    fundo(c, '#7fa650', '#4e7a2c')
    caixa(c, 34, 14, 60, 100, 10, '#d9d6cf'); caixa(c, 42, 22, 44, 38, 4, '#56604a'); caixa(c, 47, 27, 34, 28, 2, '#9bbc0f')
    dpad(c, 52, 80, 7, '#2a2a2a'); circ(c, 76, 82, 5.5, '#9b1d4b'); circ(c, 86, 75, 5.5, '#9b1d4b')
    caixa(c, 50, 99, 9, 3, 1.5, '#777'); caixa(c, 64, 99, 9, 3, 1.5, '#777')
def d_gba(c):
    fundo(c, '#5a5fd0', '#2f2f8f')
    ret(c, 12, 38, 104, 54, 22); cor(c, '#8a7ef0'); c.fill(); caixa(c, 38, 44, 52, 40, 4, '#1c1c28'); caixa(c, 43, 48, 42, 32, 2, '#7fd1ff')
    dpad(c, 25, 65, 5.5, '#1c1c28'); circ(c, 101, 60, 5, '#1c1c28'); circ(c, 108, 70, 5, '#1c1c28')
def d_gbhack(c):
    fundo(c, '#6b4bb8', '#3a2470')
    caixa(c, 22, 22, 84, 84, 8, '#161022')
    for i, row in enumerate(['#####', '#.@.#', '#...#', '##+##']):
        for j, ch in enumerate(row):
            x, y = 30 + j * 14, 34 + i * 18
            if ch == '#': caixa(c, x, y - 6, 12, 14, 2, '#5e5a75')
            elif ch == '@': texto(c, '@', x + 6, y + 1, 16, '#ffd54a')
            elif ch == '+': caixa(c, x + 2, y - 6, 8, 14, 1, '#b07a3a')
            else: circ(c, x + 6, y + 1, 1.6, '#8a86a5')
    linha(c, [(84, 96), (104, 76)], '#e0e0e0', 4); linha(c, [(80, 90), (90, 100)], '#c9a227', 4)
def d_nes(c):
    fundo(c, '#c8312b', '#7d1712')
    caixa(c, 12, 40, 104, 48, 6, '#d8d8d8'); caixa(c, 16, 44, 96, 40, 4, '#2a2a2a'); caixa(c, 44, 52, 40, 24, 3, '#d8d8d8')
    dpad(c, 30, 64, 6, '#d8d8d8'); circ(c, 90, 68, 6.5, '#d02020'); circ(c, 104, 68, 6.5, '#d02020')
    caixa(c, 50, 64, 11, 4, 2, '#2a2a2a'); caixa(c, 66, 64, 11, 4, 2, '#2a2a2a')
def d_snes(c):
    fundo(c, '#7a7f8c', '#444955')
    c.arc(36, 64, 26, 0, 2 * math.pi); cor(c, '#d0d0d8'); c.fill(); c.arc(92, 64, 26, 0, 2 * math.pi); c.fill(); caixa(c, 36, 38, 56, 52, 0, '#d0d0d8')
    dpad(c, 34, 64, 6, '#3a3a40')
    circ(c, 92, 50, 6.5, '#2e7d32'); circ(c, 92, 78, 6.5, '#c62828'); circ(c, 78, 64, 6.5, '#1565c0'); circ(c, 106, 64, 6.5, '#f9a825')
    caixa(c, 52, 62, 9, 4, 2, '#6a6a72'); caixa(c, 65, 62, 9, 4, 2, '#6a6a72')
def d_megadrive(c):
    fundo(c, '#2b2b2b', '#0d0d0d')
    ret(c, 10, 42, 108, 46, 23); cor(c, '#3c3c3c'); c.fill(); dpad(c, 34, 65, 6, '#151515')
    for i, x in enumerate((78, 92, 106)): circ(c, x, 72 - i * 6, 6, '#1a1a1a'); circ(c, x, 72 - i * 6, 4, '#c62828')
    caixa(c, 54, 62, 12, 5, 2.5, '#c62828')
def d_pcengine(c):
    fundo(c, '#e0e0e0', '#a8a8a8')
    caixa(c, 18, 36, 92, 60, 8, '#f4f4f4'); caixa(c, 18, 74, 92, 22, 6, '#ff7a00')
    caixa(c, 30, 46, 68, 6, 3, '#555'); caixa(c, 30, 58, 30, 6, 3, '#bdbdbd'); circ(c, 92, 62, 4, '#2e7d32')
    caixa(c, 40, 30, 48, 10, 2, '#4a6fa5')
def d_doom_fd(cor1, cor2, num):
    def f(c):
        fundo(c, cor1, cor2)
        # crânio com chifres (demônio) — Freedoom
        poli(c, [(30, 46), (22, 18), (44, 36)], '#e8e2d0'); poli(c, [(98, 46), (106, 18), (84, 36)], '#e8e2d0')
        c.arc(64, 60, 32, 0, 2 * math.pi); cor(c, '#e8e2d0'); c.fill(); caixa(c, 44, 78, 40, 22, 6, '#e8e2d0')
        poli(c, [(42, 56), (58, 62), (46, 70)], '#1a0a0a'); poli(c, [(86, 56), (70, 62), (82, 70)], '#1a0a0a')
        poli(c, [(64, 70), (58, 80), (70, 80)], '#1a0a0a')
        for x in (52, 60, 68, 76): caixa(c, x - 2, 88, 4, 10, 1, '#1a0a0a')
        circ(c, 104, 104, 13, '#111'); texto(c, num, 104, 104, 16, '#ffcc33')
    return f
def d_heretic(c):
    fundo(c, '#2e5c2e', '#122812')
    poli(c, [(64, 14), (96, 30), (92, 74), (64, 108), (36, 74), (32, 30)], '#c9a227')   # escudo
    poli(c, [(64, 22), (88, 34), (85, 72), (64, 98), (43, 72), (40, 34)], '#1e3d1e')
    linha(c, [(64, 32), (64, 88)], '#e0e0d0', 6); linha(c, [(48, 50), (80, 50)], '#e0e0d0', 6)   # cruz/espada
    poli(c, [(58, 32), (64, 22), (70, 32)], '#e0e0d0')
def d_quake(c):
    fundo(c, '#6b4a2b', '#2e1d0f')
    c.arc(64, 60, 34, 0, 2 * math.pi); cor(c, '#c08a4a'); c.set_line_width(9); c.stroke()
    caixa(c, 60, 12, 8, 104, 4, '#c08a4a'); poli(c, [(56, 104), (72, 104), (64, 120)], '#c08a4a')
    circ(c, 64, 26, 9, '#2e1d0f'); circ(c, 64, 26, 5, '#c08a4a')
def d_wolf3d(c):
    fundo(c, '#2f4f7f', '#152740')
    for i in range(4):   # parede de pedra em perspectiva
        caixa(c, 10, 18 + i * 22, 50 - i * 6, 18, 2, '#5f6f86'); caixa(c, 68 + i * 6, 18 + i * 22, 50 - i * 6, 18, 2, '#5f6f86')
    poli(c, [(40, 108), (88, 108), (76, 86), (52, 86)], '#7a5a3a')
    caixa(c, 50, 52, 28, 30, 3, '#cc2222'); poli(c, [(64, 56), (74, 62), (64, 78), (54, 62)], '#f5d020')  # bandeira com emblema
def d_cavestory(c):
    fundo(c, '#3d5a80', '#1b2a40')
    c.arc(64, 118, 60, math.pi, 2 * math.pi); cor(c, '#6b5a45'); c.fill(); c.arc(64, 118, 44, math.pi, 2 * math.pi); cor(c, '#1b2a40'); c.fill()
    caixa(c, 50, 70, 28, 26, 4, '#f0c8a0'); caixa(c, 46, 60, 36, 12, 4, '#d32f2f'); caixa(c, 44, 68, 40, 5, 2, '#d32f2f')
    circ(c, 58, 82, 2.5, '#111'); circ(c, 70, 82, 2.5, '#111'); caixa(c, 52, 96, 24, 12, 3, '#e0e0e0')
def d_keen(c):
    fundo(c, '#2e7d32', '#14451a')
    c.arc(64, 64, 34, math.pi, 2 * math.pi); cor(c, '#f2c230'); c.fill(); caixa(c, 30, 62, 68, 8, 4, '#f2c230')   # capacete
    caixa(c, 60, 30, 8, 34, 3, '#c62828'); caixa(c, 26, 66, 76, 6, 3, '#c62828')
    caixa(c, 58, 74, 12, 34, 4, '#9e9e9e'); caixa(c, 46, 104, 36, 8, 4, '#616161')   # pula-pula
def d_duke(c):
    fundo(c, '#e65100', '#7a2500')
    c.arc(64, 64, 34, 0, 2 * math.pi); cor(c, '#ffd54a'); c.fill(); circ(c, 64, 64, 8, '#2b1a00')
    for k in range(3):
        a0 = -math.pi / 2 + k * 2 * math.pi / 3 - .5
        c.move_to(64, 64); c.arc(64, 64, 30, a0, a0 + 1.0); c.close_path(); cor(c, '#2b1a00'); c.fill()
    circ(c, 64, 64, 6, '#ffd54a')
def d_cosmo(c):
    fundo(c, '#1a237e', '#060a33')
    for x, y in ((20, 22), (104, 30), (96, 104), (24, 98), (110, 70)): circ(c, x, y, 2, '#ffffff')
    c.save(); c.translate(64, 66); c.scale(1, 1.15); c.arc(0, 0, 30, 0, 2 * math.pi); c.restore(); cor(c, '#43a047'); c.fill()
    circ(c, 52, 60, 9, '#ffffff'); circ(c, 76, 60, 9, '#ffffff'); circ(c, 54, 62, 4, '#111'); circ(c, 74, 62, 4, '#111')
    c.arc(64, 78, 10, 0.2, math.pi - 0.2); cor(c, '#111'); c.set_line_width(3); c.stroke()
    linha(c, [(50, 34), (44, 20)], '#43a047', 4); circ(c, 44, 19, 5, '#e53935'); linha(c, [(78, 34), (84, 20)], '#43a047', 4); circ(c, 84, 19, 5, '#e53935')
def d_bass(c):
    fundo(c, '#546e7a', '#1c2a31')
    for x, w, h in ((16, 18, 70), (36, 22, 92), (60, 16, 60), (78, 24, 100), (104, 12, 54)):
        caixa(c, x, 112 - h, w, h, 2, '#90a4ae')
        for yy in range(112 - h + 8, 106, 12): caixa(c, x + 4, yy, w - 8, 4, 1, '#ffd54a', .8)
    circ(c, 100, 28, 10, '#eceff1', .9)
def d_drascula(c):
    fundo(c, '#4a148c', '#1a0533')
    circ(c, 92, 34, 16, '#fff59d')
    c.move_to(64, 56)
    for p in ((44, 40), (30, 48), (20, 40), (24, 58), (40, 60), (52, 70), (64, 64), (76, 70), (88, 60), (104, 58), (108, 40), (98, 48), (84, 40)): c.line_to(*p)
    c.close_path(); cor(c, '#111'); c.fill()
    poli(c, [(52, 92), (58, 92), (55, 106)], '#fff'); poli(c, [(70, 92), (76, 92), (73, 106)], '#fff'); caixa(c, 44, 86, 40, 7, 3, '#b71c1c')
def d_fotaq(c):
    fundo(c, '#00897b', '#004d40')
    poli(c, [(14, 74), (114, 66), (114, 74), (14, 82)], '#ffffff')   # avião anfíbio
    poli(c, [(50, 40), (78, 40), (72, 76), (56, 76)], '#e0e0e0'); caixa(c, 26, 58, 76, 10, 5, '#ffca28')
    poli(c, [(14, 74), (8, 58), (22, 70)], '#ffca28'); circ(c, 100, 70, 5, '#90a4ae')
    for x in (30, 52, 74, 96): poli(c, [(x - 10, 116), (x, 92), (x + 10, 116)], '#2e7d32')
def d_lure(c):
    fundo(c, '#795548', '#3e2723')
    caixa(c, 40, 40, 48, 76, 2, '#bcaaa4')
    for x in (40, 52, 64, 76): caixa(c, x, 32, 10, 12, 1, '#bcaaa4')
    poli(c, [(56, 116), (56, 92), (64, 84), (72, 92), (72, 116)], '#3e2723'); caixa(c, 58, 56, 12, 16, 6, '#ffb300')
    linha(c, [(96, 30), (96, 70)], '#d7ccc8', 3); poli(c, [(96, 30), (116, 36), (96, 42)], '#c62828')
def d_libbet(c):
    fundo(c, '#ad1457', '#5c0a2e')
    for i in range(4):
        for j in range(4):
            caixa(c, 22 + j * 22, 22 + i * 22, 19, 19, 3, '#f8bbd0' if (i * 4 + j) < 11 else '#4a0d24')
    circ(c, 98, 98, 12, '#ffeb3b'); circ(c, 94, 95, 2, '#111'); circ(c, 102, 95, 2, '#111')
def d_labirinth(c):
    fundo(c, '#00695c', '#003731')
    for r in (44, 32, 20):
        c.arc(64, 64, r, 0.4, 2 * math.pi - 0.4 + (r % 3)); cor(c, '#b2dfdb'); c.set_line_width(7); c.set_line_cap(cairo.LINE_CAP_ROUND); c.stroke()
    circ(c, 64, 64, 6, '#ffca28')
def d_ucity(c):
    fundo(c, '#29b6f6', '#0277bd')
    caixa(c, 8, 100, 112, 18, 0, '#43a047')
    for x, w, h, k in ((14, 20, 50, '#eceff1'), (36, 18, 72, '#cfd8dc'), (56, 24, 58, '#eceff1'), (82, 16, 80, '#b0bec5'), (100, 18, 44, '#eceff1')):
        caixa(c, x, 100 - h, w, h, 2, k)
        for yy in range(100 - h + 6, 96, 10): caixa(c, x + 4, yy, w - 8, 4, 1, '#0277bd', .5)
    circ(c, 26, 26, 10, '#ffeb3b')
def d_mrboom(c):
    fundo(c, '#d84315', '#7f1d06')
    circ(c, 60, 72, 32, '#1d1d1d'); circ(c, 50, 62, 8, '#555')
    caixa(c, 72, 36, 16, 12, 3, '#555'); linha(c, [(82, 38), (92, 26), (100, 28)], '#d7b98e', 4)
    for a in range(0, 360, 45):
        r = math.radians(a); linha(c, [(104 + 4 * math.cos(r), 24 + 4 * math.sin(r)), (104 + 11 * math.cos(r), 24 + 11 * math.sin(r))], '#ffeb3b', 3)
def d_nsnake(c):
    fundo(c, '#2e7d32', '#103d12')
    c.set_source_rgba(*rgb('#1b5e20')); [c.rectangle(16 + i * 16, 16, 1, 96) or c.rectangle(16, 16 + i * 16, 96, 1) for i in range(7)]; c.fill()
    linha(c, [(28, 96), (28, 60), (64, 60), (64, 32), (100, 32)], '#c5e1a5', 14)
    circ(c, 100, 32, 9, '#c5e1a5'); circ(c, 102, 29, 2, '#111'); circ(c, 96, 96, 7, '#e53935')
def d_puzzles(c):
    fundo(c, '#7e57c2', '#3f1f7a')
    c.move_to(30, 40); c.line_to(52, 40); c.arc(64, 40, 12, math.pi, 0); c.line_to(98, 40); c.line_to(98, 62)
    c.arc(98, 74, 12, -math.pi / 2, math.pi / 2); c.line_to(98, 98); c.line_to(30, 98); c.line_to(30, 82)
    c.arc_negative(30, 70, 12, math.pi / 2, -math.pi / 2); c.close_path(); cor(c, '#ffd54f'); c.fill()
def d_2048(c):
    fundo(c, '#bbada0', '#8f7a66')
    cores = [('2', '#eee4da', '#776e65'), ('4', '#ede0c8', '#776e65'), ('8', '#f2b179', '#fff'), ('16', '#f59563', '#fff'),
             ('32', '#f67c5f', '#fff'), ('64', '#f65e3b', '#fff'), ('128', '#edcf72', '#fff'), ('', '#cdc1b4', '#fff'), ('2048', '#edc22e', '#fff')]
    for k, (t, f, tc) in enumerate(cores):
        x, y = 18 + (k % 3) * 32, 18 + (k // 3) * 32; caixa(c, x, y, 28, 28, 4, f)
        if t: texto(c, t, x + 14, y + 14, 15 if len(t) < 3 else (11 if len(t) == 3 else 8.5), tc)
def d_git(c):
    fundo(c, '#f4f4f4', '#dcdcdc')
    c.save(); c.translate(64, 64); c.rotate(math.pi / 4); ret(c, -40, -40, 80, 80, 10); cor(c, '#f05133'); c.fill(); c.restore()
    linha(c, [(50, 34), (50, 94)], '#ffffff', 8); linha(c, [(50, 50), (80, 66)], '#ffffff', 8)
    circ(c, 50, 92, 9, '#ffffff'); circ(c, 50, 92, 4, '#f05133'); circ(c, 82, 68, 9, '#ffffff'); circ(c, 82, 68, 4, '#f05133')
def d_tmux(c):
    fundo(c, '#263238', '#0f171b')
    caixa(c, 14, 22, 100, 84, 6, '#37474f'); caixa(c, 18, 26, 92, 76, 3, '#101010')
    caixa(c, 63, 26, 2, 76, 0, '#43a047'); caixa(c, 65, 62, 45, 2, 0, '#43a047'); caixa(c, 18, 92, 92, 10, 0, '#43a047')
    texto(c, '$', 28, 40, 12, '#a5d6a7'); caixa(c, 36, 38, 18, 3, 1, '#a5d6a7'); caixa(c, 26, 48, 24, 3, 1, '#78909c'); caixa(c, 74, 38, 26, 3, 1, '#78909c'); caixa(c, 74, 74, 20, 3, 1, '#78909c')
def d_monitor(c):
    fundo(c, '#26a69a', '#00695c')
    caixa(c, 16, 24, 96, 66, 8, '#e0f2f1'); caixa(c, 22, 30, 84, 54, 4, '#0b2a26'); caixa(c, 56, 90, 16, 12, 0, '#e0f2f1'); caixa(c, 40, 100, 48, 8, 4, '#e0f2f1')
    linha(c, [(26, 60), (44, 60), (52, 44), (62, 74), (70, 52), (78, 60), (100, 60)], '#69f0ae', 4)
    circ(c, 98, 38, 4, '#69f0ae'); circ(c, 88, 38, 4, '#ffd54a'); circ(c, 78, 38, 4, '#ff5252')
def d_tela(c):
    fundo(c, '#1e88e5', '#0d47a1')
    caixa(c, 14, 26, 78, 56, 6, '#e3f2fd'); caixa(c, 19, 31, 68, 46, 3, '#0d47a1'); caixa(c, 46, 82, 14, 10, 0, '#e3f2fd'); caixa(c, 34, 90, 38, 6, 3, '#e3f2fd')
    c.arc(53, 54, 15, 0, 2 * math.pi); cor(c, '#90caf9'); c.set_line_width(3); c.stroke(); linha(c, [(38, 54), (68, 54)], '#90caf9', 2); c.save(); c.translate(53, 54); c.scale(.45, 1); c.arc(0, 0, 15, 0, 2 * math.pi); c.restore(); c.stroke()
    c.arc(100, 84, 18, 0, 2 * math.pi); cor(c, '#ffffff'); c.fill(); caixa(c, 92, 74, 16, 20, 3, '#1565c0'); caixa(c, 95, 77, 10, 13, 1, '#bbdefb')   # tablet que recebe
def d_heroes_remoto(c):   # Brisa Heroes Remoto (21/12): castelo do Heroes (ouro sobre vinho) + tablet que recebe, como o da Tela
    fundo(c, '#8e2430', '#3b0a10')
    ouro, ouro2 = '#f3c64b', '#b8860b'
    caixa(c, 22, 52, 64, 46, 2, ouro)                                   # muralha
    for x in (22, 38, 54, 70): caixa(c, x, 44, 10, 10, 1, ouro)        # ameias
    caixa(c, 40, 26, 28, 30, 2, ouro)                                   # torre
    for x in (40, 50, 60): caixa(c, x, 19, 8, 9, 1, ouro)
    poli(c, [(46, 98), (46, 80), (54, 72), (62, 80), (62, 98)], '#3b0a10')   # portão
    caixa(c, 50, 34, 8, 12, 4, '#3b0a10')                               # janela da torre
    linha(c, [(54, 19), (54, 6)], ouro2, 2); poli(c, [(54, 6), (68, 10), (54, 14)], '#ffffff')   # bandeira
    for r in (10, 17): c.arc(100, 60, r, math.pi * 1.15, math.pi * 1.6); cor(c, '#ffe9a8'); c.set_line_width(3); c.stroke()   # sinal
    c.arc(100, 90, 18, 0, 2 * math.pi); cor(c, '#ffffff'); c.fill(); caixa(c, 92, 80, 16, 20, 3, '#7a1c26'); caixa(c, 95, 83, 10, 13, 1, '#ffe9a8')   # tablet
def d_ponte(c):
    fundo(c, '#00838f', '#004950')
    caixa(c, 8, 70, 112, 8, 2, '#e0f7fa'); caixa(c, 28, 30, 8, 84, 2, '#e0f7fa'); caixa(c, 92, 30, 8, 84, 2, '#e0f7fa')
    c.move_to(8, 34); c.curve_to(20, 34, 26, 32, 32, 32); c.curve_to(48, 66, 80, 66, 96, 32); c.curve_to(102, 32, 108, 34, 120, 34)
    cor(c, '#e0f7fa'); c.set_line_width(3); c.stroke()
    for x in range(40, 92, 8): linha(c, [(x, 70), (x, 40 + abs(64 - x) * .7)], '#b2ebf2', 1.5)
    for x in (20, 46, 72, 98): c.move_to(x, 98); c.curve_to(x + 6, 92, x + 12, 104, x + 18, 98); cor(c, '#4dd0e1'); c.set_line_width(3); c.stroke()

def d_notas(c):   # Brisa Notas (21/12): folha com dobra, linhas e lápis
    fundo(c, '#ffca28', '#f08c00')
    poli(c, [(28, 18), (86, 18), (102, 34), (102, 110), (28, 110)], '#fffdf5')
    poli(c, [(86, 18), (86, 34), (102, 34)], '#f3d27a')
    caixa(c, 38, 34, 38, 6, 3, '#e08a00')
    for y in (52, 66, 80, 94): caixa(c, 38, y, 54 if y < 94 else 34, 4, 2, '#9fb3c8')
    c.save(); c.translate(84, 82); c.rotate(math.radians(40))
    caixa(c, -6, -34, 12, 46, 2, '#2d6cdf'); caixa(c, -6, -40, 12, 8, 2, '#ef9a9a')
    poli(c, [(-6, 12), (6, 12), (0, 24)], '#f5deb3'); poli(c, [(-2.2, 19.5), (2.2, 19.5), (0, 24)], '#37474f')
    c.restore()
def d_tarefas(c):   # Brisa Tarefas (21/12): cartão com três itens, dois com ✓
    fundo(c, '#43c37a', '#1b7a45')
    caixa(c, 18, 20, 92, 90, 12, '#ffffff')
    for k, y in enumerate((42, 66, 90)):
        if k < 2:
            c.arc(36, y, 9, 0, 2 * math.pi); cor(c, '#2e9e5b'); c.fill()
            linha(c, [(31, y), (35, y + 4), (42, y - 4)], '#ffffff', 3)
            caixa(c, 52, y - 2.5, 44, 5, 2.5, '#b0bec5')
        else:
            c.arc(36, y, 8, 0, 2 * math.pi); cor(c, '#78909c'); c.set_line_width(2.6); c.stroke()
            caixa(c, 52, y - 2.5, 48, 5, 2.5, '#455a64')

def d_senhas(c):   # Brisa Senhas (21/12): cadeado com asteriscos
    fundo(c, '#5c6bc0', '#283593')
    c.arc(64, 50, 22, math.pi, 2 * math.pi); c.set_line_width(10); cor(c, '#cfd8dc'); c.stroke()
    caixa(c, 32, 50, 64, 18, 4, '#cfd8dc')
    caixa(c, 26, 54, 76, 52, 12, '#ffc107')
    for k in range(4):
        x = 40 + k * 16
        for a in range(3):
            c.save(); c.translate(x, 80); c.rotate(a * math.pi / 3); caixa(c, -1.8, -7, 3.6, 14, 1.5, '#3e2723'); c.restore()
    caixa(c, 34, 94, 60, 4, 2, '#8d6e00')

# Brisa Info (21/12): Tempo, Rádio e podcasts, Notícias, Conversor
def d_tempo(c):   # sol atrás de uma nuvem, céu azul
    fundo(c, '#4fb3f6', '#1565c0')
    circ(c, 78, 48, 22, '#ffca28')
    for k in range(8):
        a = k * math.pi / 4; linha(c, [(78 + math.cos(a) * 29, 48 + math.sin(a) * 29), (78 + math.cos(a) * 37, 48 + math.sin(a) * 37)], '#ffca28', 5)
    for (x, y, r) in ((40, 84, 18), (62, 72, 24), (86, 86, 16)): circ(c, x, y + 3, r, '#90a4ae', 0.6)
    for (x, y, r) in ((40, 84, 18), (62, 72, 24), (86, 86, 16)): circ(c, x, y, r, '#ffffff')
    caixa(c, 24, 84, 76, 18, 9, '#ffffff')
def d_radio(c):   # rádio antigo com antena e ondas
    fundo(c, '#ff8a65', '#d84315')
    linha(c, [(40, 44), (88, 22)], '#fff3e0', 4)
    caixa(c, 20, 44, 88, 62, 12, '#fff3e0')
    c.arc(48, 75, 17, 0, 2 * math.pi); cor(c, '#5d4037'); c.fill()
    for r in (5, 10): c.arc(48, 75, r, 0, 2 * math.pi); cor(c, '#a1887f'); c.set_line_width(2); c.stroke()
    for y in (60, 72, 84): caixa(c, 72, y, 26, 5, 2.5, '#8d6e63')
    circ(c, 78, 96, 4, '#d84315'); circ(c, 92, 96, 4, '#5d4037')
def d_noticias(c):   # jornal dobrado com manchete e colunas
    fundo(c, '#90a4ae', '#455a64')
    caixa(c, 22, 24, 84, 82, 6, '#fafafa')
    caixa(c, 30, 32, 68, 10, 3, '#263238')
    caixa(c, 30, 48, 30, 24, 3, '#2d6cdf')
    for y in (48, 56, 64, 72): caixa(c, 66, y, 32, 4, 2, '#90a4ae')
    for y in (80, 88, 96): caixa(c, 30, y, 68, 4, 2, '#b0bec5')
def d_conversor(c):   # régua e moeda com setas de troca
    fundo(c, '#26c6da', '#00838f')
    c.save(); c.translate(48, 58); c.rotate(math.radians(-35))
    caixa(c, -36, -11, 72, 22, 4, '#fff8e1')
    for k in range(9): caixa(c, -32 + k * 8, -11, 2, 9 if k % 2 else 13, 1, '#6d4c41')
    c.restore()
    circ(c, 84, 84, 22, '#ffca28'); circ(c, 84, 84, 16, '#ffb300')
    texto(c, '$', 84, 84, 22, '#6d4c00')
    linha(c, [(24, 98), (58, 98)], '#ffffff', 4); poli(c, [(58, 91), (68, 98), (58, 105)], '#ffffff')
    linha(c, [(104, 30), (72, 30)], '#ffffff', 4); poli(c, [(72, 23), (62, 30), (72, 37)], '#ffffff')

DESENHOS = {
    'gameboy': d_gameboy, 'gba': d_gba, 'gbhack': d_gbhack, 'nes': d_nes, 'snes': d_snes, 'megadrive': d_megadrive,
    'pcengine': d_pcengine, 'freedoom1': d_doom_fd('#c62828', '#5c0d0d', '1'), 'freedoom2': d_doom_fd('#4e342e', '#1b0f0c', '2'),
    'heretic': d_heretic, 'quake': d_quake, 'wolf3d': d_wolf3d, 'cavestory': d_cavestory, 'dos-keen1': d_keen,
    'dos-duke1': d_duke, 'dos-cosmo1': d_cosmo, 'bass': d_bass, 'drascula': d_drascula, 'fotaq': d_fotaq, 'lure': d_lure,
    'libbet': d_libbet, 'labirinth': d_labirinth, 'ucity': d_ucity, 'mrboom': d_mrboom, 'nsnake': d_nsnake,
    'puzzles': d_puzzles, 'jogo2048': d_2048, 'git': d_git, 'tmux': d_tmux, 'brisa-monitor': d_monitor, 'tela': d_tela, 'heroes-remoto': d_heroes_remoto,
    'ponte': d_ponte, 'notas': d_notas, 'tarefas': d_tarefas, 'senhas': d_senhas,
}
DESENHOS.update({'tempo': d_tempo, 'radio': d_radio, 'noticias': d_noticias, 'conversor': d_conversor})   # Brisa Info (21/12)

def d_livros(c):   # Brisa Livros (21/12, C5): livro aberto com linhas e marcador
    fundo(c, '#5c8df6', '#2f4fb5')
    poli(c, [(14, 34), (62, 28), (62, 104), (14, 110)], '#ffffff'); poli(c, [(114, 34), (66, 28), (66, 104), (114, 110)], '#f3f6fb')
    poli(c, [(62, 28), (66, 28), (66, 104), (62, 104)], '#c5d3ea')
    for k in range(5):
        y = 44 + k * 12; linha(c, [(22, y + 2), (54, y - 2)], '#9fb3c8', 3); linha(c, [(74, y - 2), (106, y + 2)], '#9fb3c8', 3)
    poli(c, [(88, 30), (100, 31), (100, 58), (94, 52), (88, 58)], '#ef5350')
def d_compartilhar(c):   # Brisa Compartilhar (21/12, C4): celular e tablet com setas de troca
    fundo(c, '#26c6da', '#00838f')
    caixa(c, 12, 30, 62, 78, 8, '#263238'); caixa(c, 17, 35, 52, 66, 4, '#e0f7fa')
    caixa(c, 84, 46, 32, 58, 7, '#263238'); caixa(c, 88, 51, 24, 46, 3, '#e0f7fa')
    linha(c, [(40, 56), (98, 56)], '#ff7043', 5); poli(c, [(98, 48), (110, 56), (98, 64)], '#ff7043')
    linha(c, [(46, 80), (100, 80)], '#2e7d32', 5); poli(c, [(46, 72), (34, 80), (46, 88)], '#2e7d32')
def d_qr(c):   # Brisa QR (21/12, C12): QR code estilizado
    fundo(c, '#455a64', '#1c2a31')
    caixa(c, 16, 16, 96, 96, 10, '#ffffff')
    def olho(x, y):
        caixa(c, x, y, 26, 26, 3, '#111111'); caixa(c, x + 4, y + 4, 18, 18, 2, '#ffffff'); caixa(c, x + 8, y + 8, 10, 10, 1, '#111111')
    olho(24, 24); olho(78, 24); olho(24, 78)
    import random; r = random.Random(12)
    for i in range(9):
        for j in range(9):
            x, y = 24 + i * 9, 24 + j * 9
            if (i < 3 and j < 3) or (i > 5 and j < 3) or (i < 3 and j > 5): continue
            if r.random() < 0.5: caixa(c, x, y, 8, 8, 1, '#111111')
def d_copiados(c):   # Copiados (21/12, C13; ícone da imagem): prancheta com folhas empilhadas e relógio
    fundo(c, '#8e7cc3', '#4b3a8c')
    caixa(c, 30, 22, 60, 80, 8, '#d1c4e9'); caixa(c, 24, 28, 60, 80, 8, '#ede7f6'); caixa(c, 18, 34, 62, 80, 8, '#ffffff')
    caixa(c, 36, 28, 26, 12, 5, '#5e35b1')
    for y in (56, 70, 84, 98): caixa(c, 28, y, 40 if y < 98 else 26, 5, 2.5, '#b39ddb')
    circ(c, 92, 90, 22, '#ffffff'); c.arc(92, 90, 18, 0, 2 * math.pi); cor(c, '#5e35b1'); c.set_line_width(4); c.stroke()
    linha(c, [(92, 78), (92, 90), (101, 96)], '#5e35b1', 4)
DESENHOS.update({'livros': d_livros, 'compartilhar': d_compartilhar, 'qr': d_qr})   # C5/C4/C12 (21/12)

def d_fontes(c):   # Fontes extras (24/12, docs/36 §8.2): "Aa" em serifa e sem serifa sobre uma folha, com régua de corpo
    fundo(c, '#ff8a65', '#c2410c')
    caixa(c, 16, 20, 96, 88, 12, '#fff7ed')
    linha(c, [(24, 90), (104, 90)], '#fdba74', 3)
    c.select_font_face('DejaVu Serif', 0, 1); c.set_font_size(62); cor(c, '#7c2d12'); c.move_to(22, 88); c.show_text('A')
    c.select_font_face('DejaVu Sans', 0, 0); c.set_font_size(50); cor(c, '#ea580c'); c.move_to(68, 88); c.show_text('a')
    linha(c, [(26, 100), (102, 100)], '#c2410c', 4)
    for x in (26, 45, 64, 83, 102): linha(c, [(x, 96), (x, 104)], '#c2410c', 3)
DESENHOS.update({'fontes': d_fontes})

def d_temas(c):   # Temas (24/12, docs/36 §13/§21, F5): janela em relevo dos anos 90 (cinza, barra azul-marinho) + paleta
    fundo(c, '#7aa2d6', '#2c4f86')
    caixa(c, 18, 24, 84, 72, 0, '#c0c0c0')
    caixa(c, 18, 24, 84, 2, 0, '#ffffff'); caixa(c, 18, 24, 2, 72, 0, '#ffffff')
    caixa(c, 18, 94, 84, 2, 0, '#404040'); caixa(c, 100, 24, 2, 72, 0, '#404040')
    g = cairo.LinearGradient(22, 0, 98, 0); g.add_color_stop_rgba(0, *rgb('#000080')); g.add_color_stop_rgba(1, *rgb('#1084d0'))
    c.rectangle(22, 28, 76, 14); c.set_source(g); c.fill()
    caixa(c, 84, 30, 12, 10, 0, '#c0c0c0')
    caixa(c, 26, 50, 44, 14, 0, '#ffffff'); caixa(c, 26, 50, 44, 2, 0, '#808080'); caixa(c, 26, 50, 2, 14, 0, '#808080')
    caixa(c, 26, 72, 30, 16, 0, '#c0c0c0'); caixa(c, 26, 86, 30, 2, 0, '#404040'); caixa(c, 54, 72, 2, 16, 0, '#404040')
    circ(c, 94, 90, 22, '#fff7ed')
    for (x, y, h) in ((84, 82, '#c2410c'), (98, 78, '#2d6cdf'), (104, 92, '#2e9e5b'), (90, 98, '#e0a32e')): circ(c, x, y, 5, h)
DESENHOS.update({'temas': d_temas})

def oficial(arq):
    import gi
    gi.require_version('GdkPixbuf', '2.0'); gi.require_version('Gdk', '3.0')
    from gi.repository import GdkPixbuf, Gdk
    pb = GdkPixbuf.Pixbuf.new_from_file_at_scale(arq, 112, 112, True)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 128, 128); c = cairo.Context(s)
    Gdk.cairo_set_source_pixbuf(c, pb, (128 - pb.get_width()) / 2, (128 - pb.get_height()) / 2); c.paint()
    return s

def gera(i):
    pend = os.path.join(os.path.dirname(REC), 'receitas-pendentes')   # receita pendente (21/12): ícone na pasta dela
    base = pend if os.path.exists(os.path.join(pend, i + '.receita')) else REC
    saida = os.path.join(base, i, 'icone.png'); os.makedirs(os.path.dirname(saida), exist_ok=True)
    if i in OFICIAIS:
        a = g1(OFICIAIS[i][0])
        if not a: print('  %s: fonte não encontrado (%s)' % (i, OFICIAIS[i][0])); return False
        oficial(a).write_to_png(saida)
    else:
        s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 128, 128); c = cairo.Context(s); DESENHOS[i](c); s.write_to_png(saida)
    return True

if __name__ == '__main__':
    a = sys.argv[1:]
    if a and a[0] == '--folha':
        from PIL import Image, ImageDraw
        ids = sorted(list(OFICIAIS) + list(DESENHOS)); cols = 9; im = Image.new('RGB', (cols * 128, ((len(ids) + cols - 1) // cols) * 146), (40, 50, 62)); d = ImageDraw.Draw(im)
        for k, i in enumerate(ids):
            x, y = (k % cols) * 128, (k // cols) * 146; ic = Image.open(os.path.join(REC, i, 'icone.png')).convert('RGBA'); im.paste(ic, (x, y), ic)
            d.text((x + 4, y + 130), i + (' *' if i in OFICIAIS else ''), fill=(230, 230, 230))
        im.save(a[1]); sys.exit(0)
    ids = a or (list(OFICIAIS) + list(DESENHOS))
    ok = sum(gera(i) for i in ids); print('%d de %d ícones gerados' % (ok, len(ids)))
