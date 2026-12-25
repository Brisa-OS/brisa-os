#!/usr/bin/env python3
"""idioma.py — catálogos de tradução da Brisa (15/12; plano em docs/19-idiomas.md).

  idioma.py inventario                       textos visíveis por pacote (C e shell), marcados ou não (planejamento)
  idioma.py extrair PACOTE [LINGUA]          acrescenta em package/PACOTE/idiomas/LINGUA.txt (padrão: en) os textos
                                             marcados (_("..."), N_("..."), _n(...), t_var X "...", t "...") que
                                             ainda não estão lá, com a tradução vazia (ignorada no tablet)
             PACOTE também pode ser (15/12, fase 2):
               overlay/NOME                  scripts do rootfs_overlay com IDIOMA_APP=NOME → catálogo no overlay
                                             (usr/share/estacao/idiomas/LINGUA/NOME.txt)
               receita/ID/NOME               scripts da raiz da receita ID com IDIOMA_APP=NOME, ou, se NOME é
                                             "painel-X", o paineis/X.painel (título, aviso, grupos, rótulos,
                                             descrições e textos de $(pergunta "...")) → catálogo na raiz
  idioma.py verificar [LINGUA]               confere todos os catálogos: ERRO se o formato (%d, %s, {1}...) da
                                             tradução não bate com o original (no C isso derruba o app); AVISO
                                             para texto sem tradução e para texto que saiu do código (obsoleto)

Catálogo: uma linha por texto, "texto em português<TAB>tradução"; # comentário; escapes \\n \\t \\\\.
O português é a chave: texto sem tradução aparece em português, nunca some.
"""
import glob, os, re, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXT = os.path.join(RAIZ, 'buildroot-ext')
PKG = os.path.join(EXT, 'package')

LIT = r'"((?:[^"\\]|\\.)*)"'
RE_C = re.compile(r'(?<![A-Za-z0-9_])N?_\(\s*' + LIT + r'\s*\)')
RE_CN = re.compile(r'(?<![A-Za-z0-9_])_n\(\s*' + LIT + r'\s*,\s*' + LIT)
# t_var VAR "...", t "..." e, nos scripts que os definem traduzindo (15/12), msg/erro/ok "..."
RE_SH = re.compile(r'(?:^|[\s;(|&{])(?:t_var\s+\w+|t|msg|erro|ok|diz)\s+(?:"((?:[^"\\]|\\.)*)"|\'([^\']*)\')')
RE_FMT_C = re.compile(r'%(?:(\d+)\$)?[-+ #0\']*(?:\d+|\*)?(?:\.(?:\d+|\*))?(hh|h|ll|l|L|z|j|t)?([diouxXeEfgGcsp%])')
RE_FMT_SH = re.compile(r'\{(\d)\}')


def c_desescapa(s):
    return re.sub(r'\\(.)', lambda m: {'n': '\n', 't': '\t'}.get(m.group(1), m.group(1)), s)


def cat_escapa(s):
    return s.replace('\\', '\\\\').replace('\n', '\\n').replace('\t', '\\t')


def cat_desescapa(s):
    return re.sub(r'\\(.)', lambda m: {'n': '\n', 't': '\t'}.get(m.group(1), m.group(1)), s)


def textos_do_pacote(pk):
    """textos marcados no código do pacote: {texto: 'c'|'sh'}"""
    out = {}
    for f in sorted(glob.glob(os.path.join(PKG, pk, 'src', '*'))):
        if os.path.isdir(f):
            continue
        txt = open(f, encoding='utf-8', errors='ignore').read()
        if f.endswith(('.c', '.h')):
            for m in RE_C.finditer(txt):
                out.setdefault(c_desescapa(m.group(1)), 'c')
            for m in RE_CN.finditer(txt):
                out.setdefault(c_desescapa(m.group(1)), 'c')
                out.setdefault(c_desescapa(m.group(2)), 'c')
        elif txt.startswith('#!'):
            for ln in txt.split('\n'):
                if ln.lstrip().startswith('#'):
                    continue
                for m in RE_SH.finditer(ln):
                    s = m.group(1) if m.group(1) is not None else m.group(2)
                    if s and '$' not in s:
                        out.setdefault(s, 'sh')
    return out


OVERLAY = os.path.join(EXT, 'board', 'ainol-novo7', 'rootfs_overlay')
RECEITAS = os.path.join(EXT, 'loja', 'receitas')
CAT_REL = os.path.join('usr', 'share', 'estacao', 'idiomas')


def textos_shell(f, out):
    txt = open(f, encoding='utf-8', errors='ignore').read()
    for ln in txt.split('\n'):
        if ln.lstrip().startswith('#'):
            continue
        for m in RE_SH.finditer(ln):
            s = m.group(1) if m.group(1) is not None else m.group(2)
            if s and '$' not in s:
                out.setdefault(s.replace('\\"', '"') if m.group(1) is not None else s, 'sh')


def scripts_com(raiz, nome):
    """arquivos de texto em raiz que carregam o catálogo NOME (IDIOMA_APP=NOME)"""
    achados = []
    for base, _, fs in os.walk(raiz):
        for f in fs:
            p = os.path.join(base, f)
            try:
                txt = open(p, encoding='utf-8').read()
            except (UnicodeDecodeError, OSError):
                continue
            if txt.startswith('#!') and re.search(r'IDIOMA_APP=\$?\{?' + re.escape(nome) + r'(?![\w-])', txt):
                achados.append(p)
    return sorted(achados)


RE_PERG = re.compile(r'pergunta\s+"((?:[^"\\$]|\\.)*)"')


def textos_painel(f, out):
    for ln in open(f, encoding='utf-8'):
        ln = ln.rstrip('\r\n ')
        if not ln or ln.startswith('#'):
            continue
        if ln.startswith(('TITULO=', 'AVISO=')):
            out.setdefault(ln.split('=', 1)[1], 'c')
        elif ln.startswith('='):
            out.setdefault(ln[1:], 'c')
        elif ln.count('|') >= 2:
            rot, desc, cmd = ln.split('|', 2)
            out.setdefault(rot, 'c'); out.setdefault(desc, 'c')
            for m in RE_PERG.finditer(cmd):
                out.setdefault(m.group(1), 'sh')


def alvo_catalogo(spec, lingua):
    """spec → (arquivo do catálogo, {texto: tipo}, rótulo)"""
    p = spec.split('/')
    out = {}
    if p[0] == 'overlay' and len(p) == 2:
        for f in scripts_com(OVERLAY, p[1]):
            textos_shell(f, out)
        return os.path.join(OVERLAY, CAT_REL, lingua, p[1] + '.txt'), out
    if p[0] == 'receita' and len(p) == 3:
        raiz = os.path.join(RECEITAS, p[1], 'raiz')
        if p[2].startswith('painel-'):
            pf = os.path.join(raiz, 'usr', 'share', 'estacao', 'paineis', p[2][7:] + '.painel')
            if os.path.exists(pf):
                textos_painel(pf, out)
        for f in scripts_com(raiz, p[2]):
            textos_shell(f, out)
        return os.path.join(raiz, CAT_REL, lingua, p[2] + '.txt'), out
    return os.path.join(PKG, spec, 'idiomas', lingua + '.txt'), textos_do_pacote(spec)


def catalogos_extra(lingua):
    """[(spec, arquivo)] dos catálogos do overlay e das receitas"""
    r = []
    for a in sorted(glob.glob(os.path.join(OVERLAY, CAT_REL, lingua, '*.txt'))):
        r.append(('overlay/' + os.path.basename(a)[:-4], a))
    for a in sorted(glob.glob(os.path.join(RECEITAS, '*', 'raiz', CAT_REL, lingua, '*.txt'))):
        idr = os.path.relpath(a, RECEITAS).split(os.sep)[0]
        r.append(('receita/%s/%s' % (idr, os.path.basename(a)[:-4]), a))
    return r


def le_catalogo(arq):
    """[(chave, tradução, nº da linha)]"""
    pares = []
    if not os.path.exists(arq):
        return pares
    for n, ln in enumerate(open(arq, encoding='utf-8'), 1):
        ln = ln.rstrip('\r\n')
        if not ln or ln.startswith('#') or '\t' not in ln:
            continue
        k, v = ln.split('\t', 1)
        pares.append((cat_desescapa(k), cat_desescapa(v), n))
    return pares


def formato(s, tipo):
    if tipo == 'sh':
        return sorted(set(RE_FMT_SH.findall(s)))
    # tipo = tamanho + conversão (%ld ≠ %d ≠ %lld: no ARM de 32 bits o %lld errado desalinha os argumentos)
    specs = [(m.group(1), (m.group(2) or '') + m.group(3).replace('i', 'd')) for m in RE_FMT_C.finditer(s) if m.group(3) != '%']
    if any(p for p, _ in specs):          # posicionais (%1$s): a ordem pode mudar, os tipos por posição não
        return sorted((int(p or 0), t) for p, t in specs)
    return [t for _, t in specs]


def cmd_extrair(pk, lingua='en'):
    arq, textos = alvo_catalogo(pk, lingua)
    tem = {k for k, _, _ in le_catalogo(arq)}
    if pk != 'comum':   # textos que já estão no catálogo comum não se repetem no do app
        tem |= {k for k, _, _ in le_catalogo(os.path.join(PKG, 'comum', 'idiomas', lingua + '.txt'))}
    novos = [t for t in textos if t not in tem]
    if not novos:
        print('%s/%s: nada novo (%d textos marcados)' % (pk, lingua, len(textos)))
        return
    os.makedirs(os.path.dirname(arq), exist_ok=True)
    with open(arq, 'a', encoding='utf-8') as f:
        if not os.path.getsize(arq):
            f.write('# %s — catálogo "%s" (texto em português<TAB>tradução). scripts/idioma.py extrair/verificar.\n' % (pk, lingua))
        for t in novos:
            f.write(cat_escapa(t) + '\t\n')
    print('%s/%s: %d textos novos, sem tradução, no fim de %s' % (pk, lingua, len(novos), os.path.relpath(arq, RAIZ)))


def cmd_verificar(lingua='en'):
    erros = avisos = 0
    todos = [(a.split(os.sep)[-3], a) for a in sorted(glob.glob(os.path.join(PKG, '*', 'idiomas', lingua + '.txt')))]
    for spec, arq in todos + catalogos_extra(lingua):
        pk = spec
        textos = alvo_catalogo(spec, lingua)[1]
        pares = le_catalogo(arq)
        rel = os.path.relpath(arq, RAIZ)
        faltam = [k for k, v, _ in pares if not v]
        for k, v, n in pares:
            tipo = textos.get(k, 'sh' if RE_FMT_SH.search(k) else 'c')
            if v and formato(k, tipo) != formato(v, tipo):
                print('ERRO  %s:%d formato diferente: %r → %r' % (rel, n, k, v))
                erros += 1
        if pk != 'comum':
            chaves = {k for k, _, _ in pares}
            comum = {k for k, _, _ in le_catalogo(os.path.join(PKG, 'comum', 'idiomas', lingua + '.txt'))}
            sem = [t for t in textos if t not in chaves and t not in comum]   # o comum também vale para o app
            obsoletos = [k for k, _, _ in pares if k not in textos]
            if sem:
                print('AVISO %s: %d textos marcados fora do catálogo (rode "idioma.py extrair %s %s"): %s'
                      % (rel, len(sem), pk, lingua, ', '.join(repr(s) for s in sem[:5]) + (' ...' if len(sem) > 5 else '')))
                avisos += 1
            if obsoletos:
                print('AVISO %s: %d textos que não estão mais no código: %s'
                      % (rel, len(obsoletos), ', '.join(repr(s) for s in obsoletos[:5]) + (' ...' if len(obsoletos) > 5 else '')))
                avisos += 1
        if faltam:
            print('AVISO %s: %d textos sem tradução (aparecem em português)' % (rel, len(faltam)))
            avisos += 1
        print('ok    %s: %d traduzidos' % (rel, len(pares) - len(faltam)))
    e2 = cmd_curtos()
    erros += e2
    print('verificar %s: %d erro(s), %d aviso(s)' % (lingua, erros, avisos))
    return 1 if erros else 0


def cmd_curtos():
    """24/12 (docs/36 §8.4): cada abreviação do curtos.txt tem de ser mais curta que o texto (e a 2ª que a 1ª)"""
    erros = 0
    for arq in sorted(glob.glob(os.path.join(PKG, 'comum', 'curtos', '*.txt'))):
        rel = os.path.relpath(arq, RAIZ); n_ok = 0
        for n, ln in enumerate(open(arq, encoding='utf-8'), 1):
            ln = ln.rstrip('\r\n')
            if not ln or ln.startswith('#'):
                continue
            if '=' not in ln:
                print('ERRO  %s:%d sem "=": %r' % (rel, n, ln)); erros += 1; continue
            k, v = ln.split('=', 1); cs = [c for c in v.split('|') if c]
            ant = k
            for c in cs:
                if len(c) >= len(ant):
                    print('ERRO  %s:%d curta não é mais curta: %r → %r' % (rel, n, ant, c)); erros += 1
                ant = c
            n_ok += 1
        print('ok    %s: %d abreviações' % (rel, n_ok))
    return erros


# ---- inventário (heurístico: conta literais que parecem texto para o usuário) ----
EXCL_C = re.compile(r'fprintf\s*\(\s*stderr|est_executa|est_sistema|popen|exec[lv]p?\(|fopen|getenv|XInternAtom|'
                    r'est_glifo\(|est_ja_aberto|est_unico|est_wifi\(|access\(|opendir|conf_le|conf_grava|#include|'
                    r'est_icone|strn?cmp|est_cor\(|cairo_select_font_face|setenv|unlink|rename|mkdir|stat\(')


def parece_texto(s):
    if len(s) < 2 or s.startswith(('/', '#', '%s/', '-', '$')) or not re.search(r'[A-Za-zÀ-ÿ]', s):
        return False
    if re.fullmatch(r'[a-z0-9_.\-]+', s):
        return False
    return bool(re.search(r'[À-ÿ]', s) or ' ' in s or re.match(r'[A-ZÀ-Þ]', s))


def cmd_inventario():
    print('| Pacote | textos C | com formato | marcados (_) | textos shell |')
    print('|---|---:|---:|---:|---:|')
    tot = [0] * 4
    linhas = []
    for d in sorted(glob.glob(os.path.join(PKG, '*', 'src'))):
        pk = d.split(os.sep)[-2]
        vistos, nc, nf, nsh = set(), 0, 0, 0
        for f in sorted(glob.glob(d + '/*')):
            if os.path.isdir(f):
                continue
            txt = open(f, encoding='utf-8', errors='ignore').read()
            for ln in txt.split('\n'):
                if ln.strip().startswith(('/*', '*', '//', '#')) or (f.endswith('.c') and EXCL_C.search(ln)):
                    continue
                if not (f.endswith(('.c', '.h')) or (txt.startswith('#!') and re.search(r'\b(aviso|pergunta|echo|printf|t_var|t)\b', ln))):
                    continue
                for m in re.finditer(LIT, ln):
                    s = m.group(1)
                    if parece_texto(s) and s not in vistos:
                        vistos.add(s)
                        if f.endswith(('.c', '.h')):
                            nc += 1
                            nf += '%' in s
                        else:
                            nsh += 1
        marc = len(textos_do_pacote(pk))
        if nc or nsh:
            linhas.append((nc + nsh, '| %s | %d | %d | %d | %d |' % (pk, nc, nf, marc, nsh)))
            tot = [a + b for a, b in zip(tot, (nc, nf, marc, nsh))]
    for _, l in sorted(linhas, key=lambda x: -x[0]):
        print(l)
    print('| **total** | **%d** | **%d** | **%d** | **%d** |' % tuple(tot))


if __name__ == '__main__':
    a = sys.argv[1:]
    if not a or a[0] not in ('inventario', 'extrair', 'verificar'):
        print(__doc__)
        sys.exit(2)
    if a[0] == 'inventario':
        cmd_inventario()
    elif a[0] == 'extrair':
        cmd_extrair(a[1], *(a[2:3]))
    else:
        sys.exit(cmd_verificar(*(a[1:2])))
