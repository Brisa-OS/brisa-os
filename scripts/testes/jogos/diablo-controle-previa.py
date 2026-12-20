#!/usr/bin/env python3
"""diablo-controle-previa.py (20/12/2026): desenha o controle virtual do DevilutionX (atual e proposto) sobre um print
800x480 do jogo, para o Alan escolher. Uso: diablo-controle-previa.py FUNDO.png SAIDA.png [atual|proposta]
Contas iguais às de Source/controls/touch/gamepad.cpp (caminho sem DPI: screenPixels = 480)."""
import math, sys
from PIL import Image, ImageDraw, ImageFont

W, H = 800, 480

def layout(proposta):
    sp = min(W, H)
    margin, dpad, pad, spacing = sp // 10, sp // 4, round(1.1 * sp / 10), (sp // 10) // 3
    bottom = H - margin
    if proposta:
        margin, dpad, pad, spacing = 8, sp * 5 // 24, sp // 10, 10
        bottom = H - 128 - 6
    area = round(math.sqrt(2) * (pad + spacing))
    right = W - margin - pad // 2
    left = right - area
    pb = (bottom - pad // 2) if proposta else (H - margin - pad // 2)
    top = pb - area
    dx = margin + dpad // 2
    dy = (bottom - pad - dpad // 2) if proposta else (H - margin - dpad // 2)
    r = dpad // 2
    off = round((r + spacing / 2 + pad / 2) / math.sqrt(2))
    c = [("direcional", dx, dy, r)]
    c.append(("parar", dx + off if proposta else dx - off, dy + off, pad // 2))
    c += [("ação", right, (top + pb) // 2, pad // 2), ("pegar", (left + right) // 2, top, pad // 2),
          ("magia", left, (top + pb) // 2, pad // 2), ("cancelar", (left + right) // 2, pb, pad // 2)]
    hy = dy - (dpad + pad + spacing) // 2
    c += [("vida", dx - (pad + spacing) // 2, hy, pad // 2), ("mana", dx + (pad + spacing) // 2, hy, pad // 2)]
    return c

fundo, saida = sys.argv[1], sys.argv[2]
qual = sys.argv[3] if len(sys.argv) > 3 else "proposta"
img = Image.open(fundo).convert("RGBA").resize((W, H))
cam = Image.new("RGBA", (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(cam)
try:
    f = ImageFont.truetype("DejaVuSans-Bold.ttf", 13)
except OSError:
    f = ImageFont.load_default()
d.rectangle([80, H - 128, 720, H - 1], outline=(255, 220, 0, 255), width=2)   # painel do Diablo 640x128
d.text((86, H - 128 - 16), "painel do Diablo", fill=(255, 220, 0, 255), font=f)
for nome, x, y, r in layout(qual == "proposta"):
    d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 255, 255, 70), outline=(255, 255, 255, 230), width=2)
    d.text((x - r + 4, y - 7), nome, fill=(255, 255, 255, 255), font=f)
d.text((10, 8), "ATUAL" if qual == "atual" else "PROPOSTA: controle acima do painel", fill=(255, 80, 80, 255), font=f)
Image.alpha_composite(img, cam).convert("RGB").save(saida)
