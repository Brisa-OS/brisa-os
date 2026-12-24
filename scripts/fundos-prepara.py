#!/usr/bin/env python3
"""fundos-prepara.py — gera o pacote "Planos de fundo" (23/12/2026, docs/34 §10) a partir de uma lista PRIVADA.
Uso: python3 -I scripts/fundos-prepara.py privado/fundos/lista.txt privado/fundos/imagens
lista.txt (fora do GitHub, como as imagens): uma linha por imagem, campos separados por TAB:
    arquivo de saída (NN-nome)   caminho da origem (só leitura)   nome   crédito   foco_x (0–1, centro do recorte retrato)
Saída: <NN-nome>.jpg (800×480, recorte "cover") e <NN-nome>-retrato.jpg (480×800), JPEG progressivo com a qualidade
ajustada até ~ALVO KB; creditos.txt (arquivo<TAB>nome<TAB>crédito; a 1ª linha é o padrão: link padrao.jpg no .mk).
A origem nunca é alterada. As imagens resultantes vão SÓ para o pacote da loja no NAS (privado): nunca GitHub/imagem."""
import os, sys, io
from PIL import Image
Image.MAX_IMAGE_PIXELS = 200_000_000   # as do Hubble passam de 90 Mpx
ALVO = int(os.environ.get('ALVO_KB', '42')) * 1024

def recorta(im, w, h, fx):
    iw, ih = im.size; esc = max(w / iw, h / ih)
    cw, ch = min(w / esc, iw), min(h / esc, ih)
    x0 = min(max(fx * iw - cw / 2, 0), iw - cw); y0 = max((ih - ch) / 2, 0)
    return im.resize((w, h), Image.LANCZOS, box=(x0, y0, x0 + cw, y0 + ch))

def grava(im, caminho):
    q = 82
    while True:
        b = io.BytesIO(); im.save(b, 'JPEG', quality=q, optimize=True, progressive=True, subsampling=2)
        if b.tell() <= ALVO or q <= 40: break
        q -= 4
    open(caminho, 'wb').write(b.getvalue()); return b.tell(), q

lista, saida = sys.argv[1], sys.argv[2]
os.makedirs(saida, exist_ok=True)
cred = []; primeiro = None; total = 0
for l in open(lista, encoding='utf-8'):
    l = l.rstrip('\n')
    if not l.strip() or l.startswith('#'): continue
    nome_arq, origem, nome, credito, fx = (l.split('\t') + ['', '', '', '0.5'])[:5]
    im = Image.open(origem); im.draft('RGB', (1600, 1600)); im = im.convert('RGB')
    a, qa = grava(recorta(im, 800, 480, 0.5), os.path.join(saida, nome_arq + '.jpg'))
    b, qb = grava(recorta(im, 480, 800, float(fx or 0.5)), os.path.join(saida, nome_arq + '-retrato.jpg'))
    total += a + b; cred.append('%s.jpg\t%s\t%s' % (nome_arq, nome, credito)); primeiro = primeiro or nome_arq
    print('%-28s paisagem %3d KB (q%d)  retrato %3d KB (q%d)' % (nome_arq, a // 1024, qa, b // 1024, qb))
open(os.path.join(saida, 'creditos.txt'), 'w', encoding='utf-8').write('\n'.join(cred) + '\n')
print('total %d KB em %d imagens (padrão = %s: o brisa-fundos.mk cria o link padrao.jpg para a 1ª linha)' % (total // 1024, len(cred), primeiro))
