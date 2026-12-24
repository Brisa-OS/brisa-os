#!/usr/bin/env python3
"""gera-tema-retro.py — desenha as imagens do tema "Brisa Retrô" do IceWM (22/12/2026, interface Retrô, docs/34).
Arte própria (cairo), no espírito das barras de tarefas dos anos 90 (bisel cinza, título azul), ajustada para toque:
botões de janela de 48x40, botão Iniciar de 40 px de altura. Nada copiado de outros temas.
Uso: scripts/gera-tema-retro.py <pasta do tema>   (gera *.png e taskbar/*.png)"""
import cairo, math, os, sys

FACE = (0.765, 0.780, 0.796)      # cinza claro do bisel
LUZ = (1, 1, 1)
SOMBRA = (0.45, 0.47, 0.50)
ESCURO = (0.10, 0.11, 0.13)
AZUL = (0.04, 0.24, 0.42)          # título ativo / logo

def bisel(c, x, y, w, h, apertado=False):
    c.set_source_rgb(*FACE); c.rectangle(x, y, w, h); c.fill()
    a, b = (ESCURO, LUZ) if apertado else (LUZ, ESCURO)
    c.set_line_width(2)
    c.set_source_rgb(*a); c.move_to(x + 1, y + h - 1); c.line_to(x + 1, y + 1); c.line_to(x + w - 1, y + 1); c.stroke()
    c.set_source_rgb(*b); c.move_to(x + 1, y + h - 1); c.line_to(x + w - 1, y + h - 1); c.line_to(x + w - 1, y + 1); c.stroke()
    c.set_line_width(1)
    c.set_source_rgb(*(SOMBRA if not apertado else FACE)); c.move_to(x + 3, y + h - 2.5); c.line_to(x + w - 2.5, y + h - 2.5); c.line_to(x + w - 2.5, y + 3); c.stroke()

def glifo(c, nome, cx, cy, s):
    c.set_source_rgb(*ESCURO); c.set_line_width(3.2); c.set_line_cap(cairo.LINE_CAP_SQUARE)
    if nome == "close":
        c.move_to(cx - s, cy - s); c.line_to(cx + s, cy + s); c.move_to(cx + s, cy - s); c.line_to(cx - s, cy + s); c.stroke()
    elif nome == "minimize":
        c.rectangle(cx - s, cy + s - 3, 2 * s, 3.5); c.fill()
    elif nome == "maximize":
        c.set_line_width(2); c.rectangle(cx - s, cy - s, 2 * s, 2 * s); c.stroke(); c.rectangle(cx - s, cy - s, 2 * s, 4); c.fill()
    elif nome == "restore":
        c.set_line_width(2); t = s * 0.75
        c.rectangle(cx - s + 4, cy - s, 2 * t, 2 * t); c.stroke(); c.rectangle(cx - s + 4, cy - s, 2 * t, 3); c.fill()
        c.set_source_rgb(*FACE); c.rectangle(cx - s, cy - s + 5, 2 * t, 2 * t); c.fill()
        c.set_source_rgb(*ESCURO); c.rectangle(cx - s, cy - s + 5, 2 * t, 2 * t); c.stroke(); c.rectangle(cx - s, cy - s + 5, 2 * t, 3); c.fill()

def botao(pasta, nome, w=48, h=40):
    # um estado só (o IceWM, no visual "win95", desenha o bisel do botão e põe a imagem por cima, deslocada ao apertar)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h); c = cairo.Context(s)
    c.set_source_rgb(*FACE); c.rectangle(0, 0, w, h); c.fill()
    glifo(c, nome, w / 2, h / 2, 8)
    s.write_to_png(os.path.join(pasta, nome + ".png"))

def logo(c, x, y, t):
    """marca da Brisa: quadrado azul com três ondas de vento (desenho próprio)"""
    c.set_source_rgb(*AZUL); r = t * 0.18
    c.new_sub_path(); c.arc(x + t - r, y + r, r, -math.pi / 2, 0); c.arc(x + t - r, y + t - r, r, 0, math.pi / 2)
    c.arc(x + r, y + t - r, r, math.pi / 2, math.pi); c.arc(x + r, y + r, r, math.pi, 1.5 * math.pi); c.close_path(); c.fill()
    c.set_line_width(t * 0.09); c.set_line_cap(cairo.LINE_CAP_ROUND)
    for i, (cor, dx) in enumerate((((0.55, 0.85, 1.0), 0.0), ((1, 1, 1), 0.12), ((0.99, 0.80, 0.30), 0.04))):
        c.set_source_rgb(*cor); yy = y + t * (0.30 + 0.20 * i)
        c.move_to(x + t * (0.18 + dx), yy); c.curve_to(x + t * 0.45, yy - t * 0.12, x + t * 0.60, yy + t * 0.12, x + t * 0.84, yy - t * 0.02); c.stroke()

def iniciar(pasta, rotulo, arq, h=40):
    c0 = cairo.Context(cairo.ImageSurface(cairo.FORMAT_ARGB32, 1, 1))
    c0.select_font_face("DejaVu Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c0.set_font_size(17)
    w = int(10 + 30 + 8 + c0.text_extents(rotulo).x_advance + 12)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h); c = cairo.Context(s)
    logo(c, 9, (h - 28) / 2, 28)
    c.select_font_face("DejaVu Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(17)
    c.set_source_rgb(*ESCURO); c.move_to(9 + 28 + 8, h / 2 + 6); c.show_text(rotulo)
    s.write_to_png(os.path.join(pasta, "taskbar", arq))

def area_de_trabalho(pasta, t=32):
    """24/12 (retorno do Alan: "monitor que não faz nada"): botão "Mostrar a área de trabalho" do IceWM (minimiza tudo;
    de novo, volta). Desenho novo: a área de trabalho verde-azulada com dois ícones e uma janela descendo (seta), para não
    parecer um monitor."""
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, t, t); c = cairo.Context(s)
    c.set_source_rgb(0.12, 0.48, 0.48); c.rectangle(2, 3, t - 4, t - 6); c.fill()
    c.set_source_rgb(*ESCURO); c.set_line_width(2); c.rectangle(2, 3, t - 4, t - 6); c.stroke()
    for (x, y) in ((6, 7), (6, 16)):   # dois ícones da área de trabalho
        c.set_source_rgb(1, 1, 1); c.rectangle(x, y, 6, 6); c.fill()
    # janela (título azul) sendo recolhida, com a seta para baixo
    c.set_source_rgb(*FACE); c.rectangle(15, 6, 13, 10); c.fill()
    c.set_source_rgb(*AZUL); c.rectangle(15, 6, 13, 3); c.fill()
    c.set_source_rgb(*ESCURO); c.set_line_width(1); c.rectangle(15.5, 6.5, 12, 9); c.stroke()
    c.set_source_rgb(1, 1, 1); c.set_line_width(2.4); c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.move_to(21.5, 18); c.line_to(21.5, 25); c.stroke(); c.move_to(18, 22); c.line_to(21.5, 25.5); c.line_to(25, 22); c.stroke()
    s.write_to_png(os.path.join(pasta, "taskbar", "desktop.png"))

if __name__ == "__main__":
    p = sys.argv[1]; os.makedirs(os.path.join(p, "taskbar"), exist_ok=True)
    for n in ("close", "maximize", "minimize", "restore"): botao(p, n)
    iniciar(p, "Iniciar", "start.png"); iniciar(p, "Start", "start-en.png")
    area_de_trabalho(p)
    # logo solto (ícone da interface nas Configurações e na tela de entrada)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 48, 48); logo(cairo.Context(s), 2, 2, 44); s.write_to_png(os.path.join(p, "logo.png"))

def icone_teclado(arq, t=48):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, t, t); c = cairo.Context(s)
    c.set_source_rgb(*FACE); c.rectangle(3, 11, t - 6, t - 22); c.fill()
    c.set_source_rgb(*ESCURO); c.set_line_width(2); c.rectangle(3, 11, t - 6, t - 22); c.stroke()
    for lin in range(2):
        for col in range(6):
            c.rectangle(8 + col * 6.2, 16 + lin * 6.5, 4.4, 4.2); c.fill()
    c.rectangle(14, 30, t - 28, 4); c.fill()
    s.write_to_png(arq)

def icone_energia(arq, t=48):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, t, t); c = cairo.Context(s)
    c.set_source_rgb(0.70, 0.12, 0.12); c.arc(t / 2, t / 2, t / 2 - 3, 0, 2 * math.pi); c.fill()
    c.set_source_rgb(1, 1, 1); c.set_line_width(4); c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.arc(t / 2, t / 2 + 1, t * 0.25, -math.pi * 0.32, math.pi * 1.32); c.stroke()
    c.move_to(t / 2, t * 0.18); c.line_to(t / 2, t * 0.48); c.stroke()
    s.write_to_png(arq)

if __name__ == "__main__":
    ic = os.path.join(sys.argv[1], "..", "..", "icones"); os.makedirs(ic, exist_ok=True)
    icone_teclado(os.path.join(ic, "teclado.png")); icone_energia(os.path.join(ic, "menu-energia.png"))
