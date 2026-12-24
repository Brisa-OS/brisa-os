#!/usr/bin/env python3
"""icones-c-noite.py — ícones 128x128 das ferramentas C6 (Gravador) e C15 (Contatos) da loja (21/12/2026).
Desenhos próprios no estilo da Estação, com as utilidades do icones-loja.py (sem mexer nele: outras frentes o editam).
  scripts/icones-c-noite.py [id ...]   grava em buildroot-ext/loja/receitas[-pendentes]/<id>/icone.png
"""
import importlib.util, math, os, sys
import cairo

AQUI = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('icones_loja', os.path.join(AQUI, 'icones-loja.py'))
il = importlib.util.module_from_spec(spec); spec.loader.exec_module(il)
fundo, caixa, circ, linha, poli, cor, ret = il.fundo, il.caixa, il.circ, il.linha, il.poli, il.cor, il.ret

def d_contatos(c):   # Brisa Contatos: cartão de agenda com pessoa e linhas
    fundo(c, '#5c9df5', '#1f5fbf')
    caixa(c, 22, 18, 84, 94, 12, '#ffffff')
    for y in (34, 58, 82): caixa(c, 14, y, 14, 8, 4, '#ffca28')   # argolas da agenda
    circ(c, 64, 50, 15, '#2d6cdf')
    c.arc(64, 92, 26, math.pi, 2 * math.pi); cor(c, '#2d6cdf'); c.fill()
    caixa(c, 40, 96, 48, 6, 3, '#9fb3c8')

def d_gravador(c):   # Brisa Gravador: microfone com ondas e ponto vermelho de gravação
    fundo(c, '#ef5350', '#a5161c')
    caixa(c, 50, 20, 28, 52, 14, '#ffffff')
    for y in (34, 44, 54): caixa(c, 56, y, 16, 3, 1.5, '#e0e0e0')
    c.new_sub_path(); c.arc(64, 56, 24, 0, math.pi); cor(c, '#ffffff'); c.set_line_width(6); c.set_line_cap(cairo.LINE_CAP_ROUND); c.stroke()
    linha(c, [(64, 80), (64, 96)], '#ffffff', 6); linha(c, [(50, 98), (78, 98)], '#ffffff', 6)
    for k, r in enumerate((34, 44)):
        for s in (-1, 1):
            c.new_sub_path(); a0 = -0.45 if s > 0 else math.pi - 0.45
            c.arc(64, 48, r, a0, a0 + 0.9); cor(c, '#ffffff', 0.75 - 0.25 * k); c.set_line_width(4); c.stroke()
    circ(c, 100, 100, 11, '#ffffff'); circ(c, 100, 100, 7.5, '#d32f2f')

DESENHOS = {'contatos': d_contatos, 'gravador': d_gravador}

def gera(i):
    rec = os.path.join(os.path.dirname(AQUI), 'buildroot-ext', 'loja')
    base = os.path.join(rec, 'receitas-pendentes') if os.path.exists(os.path.join(rec, 'receitas-pendentes', i + '.receita')) else os.path.join(rec, 'receitas')
    saida = os.path.join(base, i, 'icone.png'); os.makedirs(os.path.dirname(saida), exist_ok=True)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 128, 128); c = cairo.Context(s); DESENHOS[i](c); s.write_to_png(saida)
    print('  ' + saida)

if __name__ == '__main__':
    for i in sys.argv[1:] or list(DESENHOS): gera(i)
