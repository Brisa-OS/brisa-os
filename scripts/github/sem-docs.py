#!/usr/bin/env python3
"""sem-docs.py <pasta exportada> <repo> (24/12, decisão do Alan): nada do docs/ nem o CLAUDE.md vai para o GitHub.
- apaga o CLAUDE.md (em qualquer nível) e toda pasta docs/; as IMAGENS de um docs/ vão para imagens/ ao lado;
- reescreve os links dos .md/.yml/.html: imagem docs/(imagens/)x.png -> imagens/x.png; documentos conhecidos do brisa-os ->
  GUIA.md / GUIDE.en.md / CHANGELOG (relativo no próprio brisa-os, URL completa nos outros); outro link para docs/*.md vira texto;
- confere no fim: sobrou docs/ ou CLAUDE.md -> sai com 1 (o 17 barra o envio)."""
import os, re, shutil, sys
D, REPO = sys.argv[1], sys.argv[2]
IMG = ('.png', '.jpg', '.jpeg', '.gif', '.svg', '.webp')
for raiz, dirs, arqs in os.walk(D, topdown=True):
    dirs[:] = [d for d in dirs if d != '.git']
    if 'CLAUDE.md' in arqs: os.remove(os.path.join(raiz, 'CLAUDE.md'))
    if 'docs' in dirs:
        doc = os.path.join(raiz, 'docs'); dest = os.path.join(raiz, 'imagens')
        for r2, _, a2 in os.walk(doc):
            for a in a2:
                if a.lower().endswith(IMG):
                    os.makedirs(dest, exist_ok=True); shutil.move(os.path.join(r2, a), os.path.join(dest, a))
        shutil.rmtree(doc); dirs.remove('docs')
OS = 'https://github.com/Brisa-OS/brisa-os/blob/main/'
GUIA = {'15-compatibilidade.md': 'GUIA.md#compatibilidade', '16-portar-para-outra-placa.md': 'GUIA.md#portar-para-outro-tablet',
        'en/compatibility.md': 'GUIDE.en.md#compatibility', 'en/porting.md': 'GUIDE.en.md#porting-to-another-tablet',
        '01-hardware.md': 'GUIA.md#hardware', '11-nand-interna.md': 'GUIA.md#nand-interna', '10-guia-de-apps.md': 'GUIA.md#criar-um-app',
        '19-idiomas.md': 'GUIA.md#idiomas', '09-estado-do-projeto.md': 'CHANGELOG.md', '03-diagnostico-e-achados.md': 'CHANGELOG.md',
        '28-cronograma.md': 'README.md#roteiro'}
def alvo(caminho, en):
    g = GUIA.get(caminho)
    if g and en and g.startswith('GUIA.md'): g = {'#compatibilidade': 'GUIDE.en.md#compatibility'}.get(g[7:], 'GUIDE.en.md' + {'#hardware': '#hardware', '#nand-interna': '#internal-nand', '#criar-um-app': '#writing-an-app', '#idiomas': '#languages', '#portar-para-outro-tablet': '#porting-to-another-tablet'}.get(g[7:], ''))
    if g and en and g == 'CHANGELOG.md': g = 'CHANGELOG.en.md'
    if g and en and g == 'README.md#roteiro': g = 'README.en.md#roadmap'
    return g
def reescreve(t, en):
    t = re.sub(r'https://raw\.githubusercontent\.com/Brisa-OS/brisa-os/main/docs/imagens/', 'https://raw.githubusercontent.com/Brisa-OS/brisa-os/main/imagens/', t)
    t = re.sub(r'(?<![\w/.-])(\./)?docs/(?:imagens/)?([\w.@-]+\.(?:png|jpe?g|gif|svg|webp))', r'imagens/\2', t)
    def link(m):
        texto, url = m.group(1), m.group(2)
        mm = re.match(r'(?:https://github\.com/Brisa-OS/brisa-os/blob/main/|\.?\.?/?)docs/([^)#\s]+)(#[^)\s]*)?$', url)
        if not mm: return m.group(0)
        g = alvo(mm.group(1), en); externo = url.startswith('http') or REPO != 'brisa-os'
        if g: return f'[{texto}]({OS + g if externo else g})'
        return texto.strip('`') if texto.startswith('`') else texto
    return re.sub(r'\[([^\]]*)\]\(([^)\s]+)\)', link, t)
for raiz, dirs, arqs in os.walk(D):
    dirs[:] = [d for d in dirs if d != '.git']
    for a in arqs:
        if a.endswith(('.md', '.yml', '.html')):
            p = os.path.join(raiz, a); t = open(p, encoding='utf-8', errors='surrogateescape').read()
            n = reescreve(t, a.endswith('.en.md') or '/en/' in p)
            if n != t: open(p, 'w', encoding='utf-8', errors='surrogateescape').write(n)
sobra = [os.path.join(r, x) for r, ds, fs in os.walk(D) if '.git' not in r for x in ds + fs if x in ('docs', 'CLAUDE.md')]
if sobra: print('   SOBROU (barrado):', *sobra[:5]); sys.exit(1)
