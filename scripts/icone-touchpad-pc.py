#!/usr/bin/env python3
"""icone-touchpad-pc.py (24/12, A14): ícone do app "Teclado e touchpad" (desenho próprio, regra dos ícones de 19/12),
128 e 32 px em buildroot-ext/package/brisa-usb/extra/. Usa as utilidades do icones-loja.py."""
import os, sys, cairo
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from importlib.machinery import SourceFileLoader
L = SourceFileLoader('il', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'icones-loja.py')).load_module()
D = os.path.join(L.PROJ, 'buildroot-ext', 'package', 'brisa-usb', 'extra')
def desenha(c):
    L.fundo(c, '#2fb3a0', '#14776b')
    L.caixa(c, 20, 18, 88, 34, 6, '#ffffff', 0.95)                 # teclado
    for lin in range(3):
        for col in range(8 - (lin == 2) * 2):
            x = 25 + col * 10.4 + (lin == 2) * 10.4; L.caixa(c, x, 22 + lin * 9.5, 8, 7, 1.5, '#14776b', 0.85)
    L.caixa(c, 30, 60, 68, 48, 9, '#ffffff', 0.95)                 # touchpad
    L.caixa(c, 34, 64, 60, 28, 6, '#cfeee9')
    L.caixa(c, 34, 95, 29, 9, 3, '#14776b', 0.8); L.caixa(c, 65, 95, 29, 9, 3, '#14776b', 0.8)
    L.linha(c, [(52, 84), (62, 74), (72, 79)], '#14776b', 3.5)     # rastro do dedo
    L.circ(c, 72, 79, 4.5, '#14776b')
for tam, arq in ((128, 'touchpad-pc.png'), (32, '32/touchpad-pc.png')):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, tam, tam); c = cairo.Context(s); c.scale(tam / 128, tam / 128)
    desenha(c); s.write_to_png(os.path.join(D, arq)); print(os.path.join(D, arq))
