#!/usr/bin/env python3
"""icones-cortina.py (24/12, docs/36 §10.3): ícones de cortina dos programas da lista curada e dos botões de sistema novos.

  scripts/icones-cortina.py            gera todos os PNG (48×48, branco com alfa, ≤ 4 KB) no pacote de cada programa
  scripts/icones-cortina.py --folha    só a folha de contato previas/cortina/icones.png (fundo claro e escuro)
  scripts/icones-cortina.py --confere  confere os PNG gerados (48×48, só branco + alfa, ≤ 4 KB); sai com 1 se algum falhar

Estilo: o mesmo dos glifos da cortina de hoje (lancador.c, ico()): grade de 24 unidades centrada, traço branco de 2,2
com pontas e juntas redondas, cheios pontuais. Aqui a grade é desenhada em dobro (48 px): a casca reduz para o tamanho do
botão (24–28 px) e pinta a cor do tema sobre o alfa. Desenhos próprios (regra dos ícones de 19/12).

Onde cada PNG vai (empacotado com o próprio programa; desinstalou o app, o botão some):
  app da Loja   buildroot-ext/loja/receitas/<receita>/raiz/usr/share/estacao/cortina/<id>.png   (CORTINA="1" na receita)
  app da imagem buildroot-ext/package/<pkg>/extra/cortina/<id>.png → $(INSTALL) -D no .mk
  overlay       buildroot-ext/board/ainol-novo7/rootfs_overlay/usr/share/estacao/cortina/...      (Terminal, volume, usb-modo)
  sistema       .../usr/share/estacao/cortina/sistema/<id>.png  (botões de sistema novos; os de hoje são desenhados no código)
<id> do programa = nome do .desktop sem ".desktop" e sem o prefixo "loja-" (é o que vai no "app:<id>" da chave cortina=).
"""
import math, os, struct, sys, zlib
import cairo

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BR = os.path.join(PROJ, 'buildroot-ext')
REC = os.path.join(BR, 'loja', 'receitas')
PKG = os.path.join(BR, 'package')
OVL = os.path.join(BR, 'board', 'ainol-novo7', 'rootfs_overlay')
CORT = 'usr/share/estacao/cortina'

def loja(rec, ident=None): return os.path.join(REC, rec, 'raiz', CORT, (ident or rec) + '.png')
def pkg(p, ident): return os.path.join(PKG, p, 'extra', 'cortina', ident + '.png')
def ovl(ident): return os.path.join(OVL, CORT, ident + '.png')

# ------------------------------------------------------------------ primitivas (grade de 24, origem no centro)
LW = 2.2
def st(c): c.stroke()
def ret(c, x, y, w, h, r):
    r = min(r, w / 2, h / 2); c.new_sub_path()
    c.arc(x + w - r, y + r, r, -math.pi / 2, 0); c.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
    c.arc(x + r, y + h - r, r, math.pi / 2, math.pi); c.arc(x + r, y + r, r, math.pi, 3 * math.pi / 2); c.close_path()
def ln(c, *pts):
    c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]; c.stroke()
def ponto(c, x, y, r): c.new_sub_path(); c.arc(x, y, r, 0, 2 * math.pi); c.fill()
def arco(c, x, y, r, a0, a1): c.new_sub_path(); c.arc(x, y, r, a0, a1); c.stroke()
def limpa(c, desenho):   # apaga (alfa 0) o que o desenho cobrir: recortes dentro de cheios
    c.save(); c.set_operator(cairo.OPERATOR_CLEAR); desenho(); c.restore()

# ------------------------------------------------------------------ desenhos
def i_calculadora(c):
    ret(c, -8, -11, 16, 22, 3); st(c)
    ret(c, -4.5, -7.5, 9, 4, 1); c.fill()
    for i in range(3):
        for j in range(3):
            ponto(c, -4 + j * 4, 1 + i * 3.6, 1.35)
def i_relogio(c):   # despertador: mostrador, sinos, ponteiros, pés
    arco(c, 0, 1.5, 8.2, 0, 2 * math.pi)
    ln(c, (0, 1.5), (0, -3.5)); ln(c, (0, 1.5), (3.5, 3.5))
    arco(c, -8.5, -7.5, 3.2, math.pi * 0.95, math.pi * 1.75); arco(c, 8.5, -7.5, 3.2, math.pi * 1.25, math.pi * 2.05)
    ln(c, (-5.5, 8.5), (-7.5, 11)); ln(c, (5.5, 8.5), (7.5, 11))
def i_calendario(c):
    ret(c, -10, -8, 20, 18, 3); st(c)
    ln(c, (-10, -2.5), (10, -2.5)); ln(c, (-5, -11), (-5, -6)); ln(c, (5, -11), (5, -6))
    for i in range(2):
        for j in range(3):
            ponto(c, -5 + j * 5, 2 + i * 4, 1.3)
def i_notas(c):   # folha com dobra + linhas + "+" (nova nota)
    c.move_to(-8, -11); c.line_to(3, -11); c.line_to(8, -6); c.line_to(8, 11); c.line_to(-8, 11); c.close_path(); st(c)
    ln(c, (3, -11), (3, -6), (8, -6))
    ln(c, (-4, -3), (3, -3)); ln(c, (-4, 1.5), (4, 1.5)); ln(c, (-4, 6), (1, 6))
def i_tarefas(c):
    for k in range(3):
        y = -7 + k * 7
        ln(c, (-10, y), (-8, y + 2), (-4.5, y - 2))
        ln(c, (0, y), (10, y))
def i_gravador(c):   # microfone
    ret(c, -4, -11, 8, 13, 4); st(c)
    arco(c, 0, -2, 7.5, 0.1, math.pi - 0.1)
    ln(c, (0, 5.5), (0, 10)); ln(c, (-4.5, 10.5), (4.5, 10.5))
def i_qr(c):
    for (x, y) in ((-10.5, -10.5), (3.5, -10.5), (-10.5, 3.5)):
        ret(c, x + 1, y + 1, 5, 5, 1); st(c); c.rectangle(x + 2.6, y + 2.6, 1.8, 1.8); c.fill()
    for (x, y) in ((4, 4), (8, 4), (6, 6.5), (4, 9), (8, 9), (-0.5, -10), (-0.5, -5), (-0.5, 0), (-10, -0.5), (-5, -0.5)):
        c.rectangle(x - 1.1, y - 1.1, 2.2, 2.2); c.fill()
def i_compartilhar(c):
    a, b, d = (6.5, -7.5), (-6.5, 0), (6.5, 7.5)
    ln(c, a, b, d)
    for p in (a, b, d):
        ponto(c, p[0], p[1], 3.6)
def i_copiados(c):   # prancheta com linhas
    ret(c, -8, -9, 16, 20, 2.5); st(c)
    ret(c, -4, -11.5, 8, 4.5, 1.5); c.fill()
    ln(c, (-4, -1), (4, -1)); ln(c, (-4, 3.5), (4, 3.5)); ln(c, (-4, 8), (1, 8))
def i_senhas(c):   # chave
    arco(c, -5, -5, 5, 0, 2 * math.pi); ponto(c, -6.2, -6.2, 1.4)
    ln(c, (-1.5, -1.5), (9.5, 9.5)); ln(c, (5, 5), (7.8, 2.2)); ln(c, (8, 8), (10.3, 5.7))
def i_conversor(c):   # setas opostas
    ln(c, (-9, -4), (9, -4)); ln(c, (5, -8), (9, -4), (5, 0))
    ln(c, (9, 5), (-9, 5)); ln(c, (-5, 1), (-9, 5), (-5, 9))
def i_tempo(c):   # sol atrás da nuvem (nuvem = união de círculos: cheia e esvaziada por dentro, por cima do sol)
    arco(c, -3.5, -3, 5, 0, 2 * math.pi)
    for k in range(5):
        a = math.pi * (0.75 + k * 0.25)
        ln(c, (-3.5 + 7.8 * math.cos(a), -3 + 7.8 * math.sin(a)), (-3.5 + 10 * math.cos(a), -3 + 10 * math.sin(a)))
    def nuvem(d):
        for (x, y, r) in ((-4.5, 6, 4.2), (1.5, 2.5, 5.8), (7, 6, 4.2)):
            c.new_sub_path(); c.arc(x, y, max(r - d, 0.1), 0, 2 * math.pi); c.fill()
        c.rectangle(-4.5, 6, 11.5, 4.2 - d); c.fill()
    limpa(c, lambda: nuvem(-LW / 2)); nuvem(0); limpa(c, lambda: nuvem(LW))
def i_radio(c):
    ret(c, -11, -4, 22, 15, 3); st(c)
    ln(c, (-7, -4.5), (6, -11))
    arco(c, -4.5, 3.5, 3.6, 0, 2 * math.pi)
    ln(c, (3, 0.5), (7.5, 0.5)); ln(c, (3, 4), (7.5, 4)); ln(c, (3, 7.5), (7.5, 7.5))
def i_backup(c):   # disco + seta para cima
    ret(c, -11, 2, 22, 9, 2.5); st(c)
    ponto(c, 6.5, 6.5, 1.4); ln(c, (-7, 6.5), (0, 6.5))
    ln(c, (0, -2), (0, -11)); ln(c, (-4.5, -6.5), (0, -11), (4.5, -6.5))
def i_monitor(c):   # tela com pulso
    ret(c, -11, -9, 22, 15, 2.5); st(c)
    ln(c, (-8, -1.5), (-4, -1.5), (-2, -5.5), (1, 2.5), (3, -1.5), (8, -1.5))
    ln(c, (-4, 10.5), (4, 10.5)); ln(c, (0, 6), (0, 10.5))
def i_touchpad(c):
    ret(c, -10, -9, 20, 18, 3); st(c)
    ln(c, (-10, 3.5), (10, 3.5)); ln(c, (0, 3.5), (0, 9))
    ponto(c, -1.5, -3, 2)
def i_vnc_servidor(c):   # tela com ondas saindo (este tablet servindo a tela)
    ret(c, -11, -6, 15, 11, 2); st(c)
    ln(c, (-6.5, 9.5), (-0.5, 9.5)); ln(c, (-3.5, 5), (-3.5, 9.5))
    for k in (1, 2):
        arco(c, 4, -6, 3.5 * k + 1, -math.pi / 2 + 0.25, -0.25)
def i_terminal(c):
    ret(c, -11, -9, 22, 18, 3); st(c)
    ln(c, (-6, -3.5), (-2, 0), (-6, 3.5)); ln(c, (1, 4), (6.5, 4))
# --- sistema (novos)
def s_luz(c):   # pôr do sol: luz quente
    arco(c, 0, 3, 5.5, math.pi, 2 * math.pi)
    ln(c, (-11, 3), (11, 3)); ln(c, (-6.5, 7.5), (6.5, 7.5))
    for k in range(5):
        a = math.pi * (1.0 + 0.25 * k)
        ln(c, (8.5 * math.cos(a), 3 + 8.5 * math.sin(a)), (11 * math.cos(a), 3 + 11 * math.sin(a)))
def s_bloquear(c):   # aparelho com cadeado
    ret(c, -7, -11, 14, 22, 3); st(c)
    ret(c, -4.2, -0.5, 8.4, 6.5, 1); c.fill()
    arco(c, 0, -3, 3.1, math.pi, 2 * math.pi); ln(c, (-3.1, -3), (-3.1, -0.5)); ln(c, (3.1, -3), (3.1, -0.5))
    ln(c, (-2.5, 8), (2.5, 8))
def s_mudo(c):   # alto-falante (como o 101 do lancador.c) + X
    c.move_to(-10, -4); c.line_to(-5, -4); c.line_to(1, -9); c.line_to(1, 9); c.line_to(-5, 4); c.line_to(-10, 4); c.close_path(); c.fill()
    ln(c, (4.5, -4), (10.5, 4)); ln(c, (10.5, -4), (4.5, 4))
def s_usb(c):   # tridente do USB
    ln(c, (0, -9), (0, 9.5)); c.move_to(-3, -7); c.line_to(0, -11.5); c.line_to(3, -7); c.close_path(); c.fill()
    ln(c, (0, 4), (-6, -0.5), (-6, -4)); ponto(c, -6, -5.5, 2.2)
    ln(c, (0, 6.5), (6, 2), (6, -1)); c.rectangle(4, -4.5, 4, 4); c.fill()
    ponto(c, 0, 9.5, 2.5)
def s_desligar(c):
    arco(c, 0, 1, 9, -math.pi / 2 + 0.75, math.pi * 1.5 - 0.75)
    ln(c, (0, -11), (0, 0))

# (id, nome curto pt para a folha, desenho, destino)
PROGRAMAS = [
    ('calculadora', 'Calc.', i_calculadora, loja('calculadora')),
    ('relogio', 'Relógio', i_relogio, pkg('relogio', 'relogio')),
    ('calendario', 'Calendário', i_calendario, loja('calendario')),
    ('notas', 'Nova nota', i_notas, loja('notas')),
    ('tarefas', 'Tarefas', i_tarefas, loja('tarefas')),
    ('gravador', 'Gravador', i_gravador, loja('gravador')),
    ('qr', 'Código QR', i_qr, loja('qr')),
    ('compartilhar', 'Compart.', i_compartilhar, loja('compartilhar')),
    ('copiados', 'Copiados', i_copiados, pkg('brisa-texto', 'copiados')),
    ('senhas', 'Senhas', i_senhas, loja('senhas')),
    ('conversor', 'Conversor', i_conversor, loja('conversor')),
    ('tempo', 'Tempo', i_tempo, loja('tempo')),
    ('radio', 'Rádio', i_radio, loja('radio')),
    ('backup', 'Backup', i_backup, loja('backup')),
    ('brisa-monitor', 'Monitor', i_monitor, loja('brisa-monitor')),
    ('touchpad-pc', 'Touchpad', i_touchpad, pkg('brisa-usb', 'touchpad-pc')),
    ('vnc-servidor', 'VNC Serv.', i_vnc_servidor, loja('vnc-servidor')),
    ('xterm', 'Terminal', i_terminal, ovl('xterm')),
]
SISTEMA = [
    ('luz', 'Luz noturna', s_luz, pkg('luz-noturna', 'sistema/luz')),
    ('bloquear', 'Bloquear', s_bloquear, pkg('bloqueio-tela', 'sistema/bloquear')),
    ('mudo', 'Silenciar', s_mudo, ovl('sistema/mudo')),
    ('usb', 'Cabo USB', s_usb, ovl('sistema/usb')),
    ('desligar', 'Desligar', s_desligar, pkg('carga', 'sistema/desligar')),
]
TODOS = PROGRAMAS + SISTEMA

def superficie(desenho, tam=48):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, tam, tam); c = cairo.Context(s)
    c.translate(tam / 2, tam / 2); c.scale(tam / 24, tam / 24)
    c.set_source_rgb(1, 1, 1); c.set_line_width(LW)
    c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    desenho(c); s.flush(); return s

# conferência: a mesma regra do "loja.py verificar" (o código mora lá, só com a biblioteca padrão)
from importlib.machinery import SourceFileLoader
confere_png = SourceFileLoader('loja', os.path.join(PROJ, 'scripts', 'loja.py')).load_module().confere_png_cortina

# ------------------------------------------------------------------ folha de contato
def folha(saida):
    tam, cel_w, cel_h, marg = 48, 104, 104, 16
    linhas = [PROGRAMAS[:9], PROGRAMAS[9:], SISTEMA]
    temas = [('Claro (Completa)', '#d5e2ef', '#4a5d72', '#2d6cdf', '#1d3550'),
             ('Escuro', '#16212c', '#31475e', '#3b82f6', '#e6eef6'),
             ('Sob Medida', '#1f3b57', '#3a5570', '#2d6cdf', '#e6eef6')]
    W = marg * 2 + 9 * cel_w; bloco = 28 + len(linhas) * cel_h + 8; H = marg + len(temas) * (bloco + marg)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H); c = cairo.Context(s)
    c.set_source_rgb(1, 1, 1); c.paint()
    y0 = marg
    for nome_t, fundo, botao, dest, txt in temas:
        ret(c, marg / 2, y0, W - marg, bloco, 14); c.set_source_rgb(*hexrgb(fundo)); c.fill()
        c.select_font_face('DejaVu Sans', 0, 1); c.set_font_size(13); c.set_source_rgb(*hexrgb(txt))
        c.move_to(marg + 4, y0 + 20); c.show_text(nome_t + ' — programas (2 fileiras) e botões de sistema novos (3ª); destacado = ligado')
        for li, grupo in enumerate(linhas):
            for k, (ident, rot, desenho, _) in enumerate(grupo):
                cx = marg + k * cel_w + cel_w / 2; cy = y0 + 28 + li * cel_h + 34
                ligado = (li == 2 and k in (0, 2)) or (li == 0 and k == 1)
                c.new_path(); c.arc(cx, cy, 28, 0, 2 * math.pi); c.set_source_rgb(*hexrgb(dest if ligado else botao)); c.fill()
                ic = superficie(desenho, tam)
                c.save(); c.translate(cx - 13, cy - 13); c.scale(26 / tam, 26 / tam)   # tamanho do glifo na cortina (≈ 24–26 px)
                c.set_source_rgb(1, 1, 1); c.mask_surface(ic, 0, 0); c.restore()
                c.set_font_size(11.5); c.select_font_face('DejaVu Sans', 0, 0); e = c.text_extents(rot)
                c.set_source_rgb(*hexrgb(txt)); c.move_to(cx - e.x_advance / 2, cy + 46); c.show_text(rot)
        y0 += bloco + marg
    s.write_to_png(saida); return saida

def hexrgb(h):
    v = int(h.lstrip('#'), 16); return ((v >> 16 & 255) / 255, (v >> 8 & 255) / 255, (v & 255) / 255)

def gera():
    for ident, _, desenho, destino in TODOS:
        os.makedirs(os.path.dirname(destino), exist_ok=True)
        superficie(desenho).write_to_png(destino)
        print('%-14s %5d B  %s' % (ident, os.path.getsize(destino), os.path.relpath(destino, PROJ)))

def confere():
    ruins = 0
    for ident, _, _, destino in TODOS:
        p = confere_png(destino) if os.path.exists(destino) else ['não existe']
        if p: ruins += 1; print('FALHOU %s: %s' % (os.path.relpath(destino, PROJ), '; '.join(p)))
    print('%d de %d ícones conferidos sem problema' % (len(TODOS) - ruins, len(TODOS)))
    return ruins == 0

if __name__ == '__main__':
    a = sys.argv[1:]
    if '--confere' in a: sys.exit(0 if confere() else 1)
    if '--folha' not in a: gera()
    print(folha(os.path.join(PROJ, 'previas', 'cortina', 'icones.png')))
    if '--folha' not in a: sys.exit(0 if confere() else 1)
