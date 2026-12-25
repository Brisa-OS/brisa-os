#!/usr/bin/env python3
"""Loja de aplicativos: integração com o Buildroot (chamado pelo 03-build-linux.sh).

  loja.py fragmento RECEITAS                    -> linhas do defconfig (stdout)
  loja.py excluir BASE.json NOVO.json RECEITAS  -> pacotes que saem da imagem (stdout)
  loja.py empacotar OUT RECEITAS LOJA           -> LOJA/pacotes/*.tar.gz, loja.lista, loja.json, icones/
  loja.py verificar OUT RECEITAS                -> só confere as bibliotecas (NEEDED) de apps e imagem; erro = sai com 1
  loja.py orfaos ARQ-LISTA INFO.json            -> pacotes que saíram da config mas deixaram arquivos no target
  loja.py cortina RECEITAS                      -> só confere os ícones de cortina (CORTINA="1"); não precisa do build

Ideia: os apps das receitas são compilados no MESMO build da imagem (mesmo toolchain e
bibliotecas), mas tudo o que só eles usam é tirado da imagem pelo post-fakeroot.sh
(lista em OUT/loja-excluir.txt) e empacotado aqui a partir do OUT/target.
"""
import re
import hashlib, json, os, shlex, sys, tarfile, time

def receitas(d):
    r = {}
    if not os.path.isdir(d):
        return r
    for f in sorted(os.listdir(d)):
        if not f.endswith('.receita'):
            continue
        v = {}
        for l in open(os.path.join(d, f), encoding='utf-8'):
            l = l.strip()
            if l and not l.startswith('#') and '=' in l:
                k, x = l.split('=', 1)
                v[k.strip()] = shlex.split(x)[0] if x.strip() else ''
        v['ID'] = f[:-8]
        v['_DIR'] = d
        v.setdefault('REV', '1')
        r[v['ID']] = v
    return r

# pacotes cujas "dependências" no Buildroot são só de ORDEM de compilação: o busybox.mk lista nmap,
# lsof, whois, tcpdump etc. para compilar depois deles. Para estes, vale a lista da configuração base.
SO_ORDEM = {'busybox'}
# idiomas além do português nas receitas (NOME_en, DESCRICAO_en; 15/12, docs/19-idiomas.md)
IDIOMAS = ('en',)

def fecho(info, raizes, base=None):
    """todas as dependências (recursivas) de raizes. Com base: os pacotes de SO_ORDEM usam as
    dependências da configuração base (28/11: sem isso, ativar um app da loja puxava o nmap para a
    imagem). Os demais usam as dependências reais do build — usar a base para todos tirou da imagem o
    libwayland que o Mesa (com Wayland pelo weston.fragment) exige, e o X não subiu (28/11)."""
    vis, pilha = set(), list(raizes)
    while pilha:
        p = pilha.pop()
        if p in vis or p not in info:
            continue
        vis.add(p)
        fonte = base if base is not None and p in SO_ORDEM and p in base else info
        pilha.extend(fonte[p].get('dependencies', []))
    return vis

def alvo(info):
    return {k for k, v in info.items() if v.get('type') == 'target'}

def pacotes_de(v):
    return v['PACOTE'].split()          # PACOTE pode ter vários (ex.: "stress-ng xapp_x11perf memtester")

def cmd_fragmento(d):
    for v in receitas(d).values():
        for pk in pacotes_de(v):
            print('BR2_PACKAGE_%s=y' % pk.upper().replace('-', '_'))
        for c in v.get('CONFIG', '').split():
            print(c)

def cmd_excluir(base_json, novo_json, d):
    base, novo = json.load(open(base_json)), json.load(open(novo_json))
    manter = fecho(novo, alvo(base) & set(novo), base)   # a imagem base e tudo de que ela precisa
    fora = sorted(alvo(novo) - manter)
    for v in receitas(d).values():
        for pk in pacotes_de(v):
            if pk not in fora:
                print('AVISO: %s (%s) já faz parte da imagem; o pacote da loja seria redundante'
                      % (v['ID'], pk), file=sys.stderr)
    print('loja: %d pacote(s) exclusivo(s) (saem da imagem): %s' % (len(fora), ' '.join(fora)), file=sys.stderr)
    print('\n'.join(fora))

# o que não vai para o tablet (cabeçalhos, estáticos, docs, traduções que não sejam pt)
def util(p):
    if p.startswith(('usr/include/', 'usr/share/man/', 'usr/share/doc/', 'usr/share/info/',
                     'usr/share/gtk-doc/', 'usr/share/aclocal/', 'usr/lib/pkgconfig/',
                     'usr/share/pkgconfig/', 'usr/lib/cmake/', 'usr/share/applications/',
                     'etc/init.d/')):   # serviço de boot nunca vem da loja (o app inicia o que precisar)
        return False
    if p.endswith(('.a', '.la', '.h')):
        return False
    if p.startswith('usr/share/locale/') and not p.startswith(('usr/share/locale/pt/', 'usr/share/locale/pt_BR/')):
        return False
    return True

def icone(v, target, tam):
    import gi
    gi.require_version('GdkPixbuf', '2.0')
    from gi.repository import GdkPixbuf
    for c in v.get('ICONE', '').split():
        p = os.path.join(target, c[5:]) if c.startswith('alvo:') else (c if c.startswith('/') else os.path.join(v['_DIR'], c))
        if os.path.isfile(p):
            try:
                pb = GdkPixbuf.Pixbuf.new_from_file_at_scale(p, tam, tam, True)
                if pb.get_width() != tam or pb.get_height() != tam:   # centra em tela quadrada transparente
                    q = GdkPixbuf.Pixbuf.new(GdkPixbuf.Colorspace.RGB, True, 8, tam, tam); q.fill(0)
                    pb.copy_area(0, 0, pb.get_width(), pb.get_height(), q,
                                 (tam - pb.get_width()) // 2, (tam - pb.get_height()) // 2)
                    pb = q
                return pb.save_to_bufferv('png', [], [])[1]
            except Exception as e:
                print('  ícone %s falhou: %s' % (p, e), file=sys.stderr)
    return None

# apps que já garantem instância única sozinhos (estacao.h est_ja_aberto/est_unico)
PROPRIOS_UNICOS = {'painel', 'calculadora', 'sobre', 'vpn-fortinet', 'imagens', 'tocador', 'videos', 'controle',
                   'arquivos', 'configuracoes', 'loja', 'unico'}

def janela_de(v):
    """nome (classe ou título) da janela do app, para o "unico" (instância única); None = não embrulhar"""
    if v.get('UNICO', '1') == '0':
        return None
    if v.get('JANELA'):
        return v['JANELA']
    pal = v['EXEC'].split()
    while pal and pal[0] in ('com-teclado', 'navegador-padrao'):
        pal = pal[1:]
    if pal and pal[0] == 'jogar':          # jogar PERFIL COMANDO...
        pal = pal[2:]
    if not pal:
        return None
    if pal[0] == 'xterm':                 # app de terminal: o título (-T) ou o programa depois do -e
        if '-T' in pal:
            return pal[pal.index('-T') + 1]
        if '-e' in pal and pal.index('-e') + 1 < len(pal):
            return os.path.basename(pal[pal.index('-e') + 1])
        return None
    base = os.path.basename(pal[0])
    return None if base in PROPRIOS_UNICOS else base

def add_bytes(tf, nome, dados, modo=0o644):
    ti = tarfile.TarInfo(nome); ti.size = len(dados); ti.mode = modo; ti.mtime = int(time.time())
    import io
    tf.addfile(ti, io.BytesIO(dados))

def raiz_root(ti):
    ti.uid = ti.gid = 0; ti.uname = ti.gname = 'root'
    return ti

def _needed(readelf, caminho):
    """NEEDED de um ELF (lista vazia se não for ELF dinâmico)"""
    import subprocess
    try:
        with open(caminho, 'rb') as fh:
            if fh.read(4) != b'\x7fELF':
                return None
    except OSError:
        return None
    r = subprocess.run([readelf, '-d', caminho], capture_output=True, text=True)
    return [l.split('[', 1)[1].split(']', 1)[0] for l in r.stdout.splitlines() if '(NEEDED)' in l]

def _libs_de(arqs):
    """nomes de biblioteca oferecidos por uma lista de arquivos (só lib/ e usr/lib/, onde o ld.so procura)"""
    return {os.path.basename(f) for f in arqs if os.path.dirname(f) in ('lib', 'usr/lib')}

# arquivos que o post-fakeroot.sh troca por links do BusyBox na imagem (o target ainda tem o binário do pacote da loja)
BUSYBOX_RELINK = {'usr/sbin/' + a for a in ('i2cget', 'i2cset', 'i2cdump', 'i2cdetect', 'i2ctransfer')}

def verificar(out, recs, pac, comp, bib_de_pk, bibs, arqs_de, fora, arquivos):
    """02/12: o DOSBox e o RetroArch quebraram no tablet porque o configure deles achou no staging bibliotecas
    que o .mk não declara (SDL_net, libass): a loja não as levava como dependência e, quando a bib saiu do tablet
    (ou nunca existiu), o app não abria. Aqui, TODO ELF de TODO app tem de ter cada NEEDED resolvido pela imagem,
    pelo próprio pacote ou por uma bib-* declarada; e nenhum ELF da imagem pode depender de algo que foi para a loja.
    Devolve a lista de problemas (vazia = ok)."""
    import glob
    readelf = (glob.glob(os.path.join(out, 'host', 'bin', '*-linux-*readelf')) or ['readelf'])[0]
    target = os.path.join(out, 'target')
    excl = {f for pk in fora for f in arquivos.get(pk, [])}
    imagem = []
    for raiz in ('lib', 'usr/lib'):
        b = os.path.join(target, raiz)
        if os.path.isdir(b):
            imagem += [raiz + '/' + n for n in os.listdir(b)]
    libs_img = _libs_de(f for f in imagem if f not in excl)
    problemas = []
    for i in sorted(recs):
        proprios = [x for x in pac[i] if x not in comp]
        deps = sorted({bib_de_pk[x] for x in pac[i] if x in comp})
        meus = arqs_de(proprios)
        disp = libs_img | _libs_de(meus) | {l for b in deps for l in _libs_de(arqs_de(bibs[b]))}
        raiz_extra = os.path.join(recs[i]['_DIR'], i, 'raiz')
        # os ELFs das bibs também (o binário do retroarch mora na bib-retroarch): têm de resolver com o que o app leva
        elfs = [os.path.join(target, f) for f in meus + [x for b in deps for x in arqs_de(bibs[b])]]
        if os.path.isdir(raiz_extra):
            elfs += [os.path.join(b, f) for b, _, fs in os.walk(raiz_extra) for f in fs]
        for c in elfs:
            if os.path.islink(c):
                continue
            for n in (_needed(readelf, c) or []):
                if n not in disp:
                    problemas.append('%s: %s precisa de %s (fora da imagem, do pacote e das bibs %s)'
                                     % (i, os.path.relpath(c, target) if c.startswith(target) else c, n, deps or '-'))
    # comandos (03/12): o dos-jogos e o retroarch-sistema chamavam o "painel" (que mora na bib-painel, da loja) sem
    # declará-lo → "painel: not found" no tablet. Todo comando que só existe num pacote da loja e aparece no Exec ou
    # num script do app (ou das bibs dele) tem de vir de um pacote do próprio app (PACOTE ou dependência).
    BIN = ('bin/', 'sbin/', 'usr/bin/', 'usr/sbin/', 'usr/games/')
    na_imagem = {os.path.basename(f) for pk, fs in arquivos.items() if pk not in fora for f in fs if f.startswith(BIN)}
    cmd_loja = {}
    for pk in fora:
        for f in arquivos.get(pk, []):
            b = os.path.basename(f)
            if f.startswith(BIN) and b not in na_imagem and len(b) > 2:
                cmd_loja.setdefault(b, set()).add(pk)
    import re
    for i in sorted(recs):
        tem = set(pac[i])
        deps = sorted({bib_de_pk[x] for x in pac[i] if x in comp})
        textos = [('Exec', recs[i].get('EXEC', ''))]
        # só o que é nosso (pacotes de buildroot-ext/package + raiz da receita): scripts de terceiros (git, mc)
        # chamam programas opcionais (lynx, mpg123...) que não são dependência de verdade
        locais = set(os.listdir(os.path.join(recs[i]['_DIR'], '..', '..', 'package')))
        cand = [os.path.join(target, f) for f in arqs_de([x for x in pac[i] if x in locais])]
        raiz_extra = os.path.join(recs[i]['_DIR'], i, 'raiz')
        if os.path.isdir(raiz_extra):
            cand += [os.path.join(b, f) for b, _, fs in os.walk(raiz_extra) for f in fs]
        for c in cand:
            if os.path.islink(c) or not os.path.isfile(c):
                continue
            with open(c, 'rb') as fh:
                ini = fh.read(64).split(b'\n')[0]
                # só shell (perl/python dão falso positivo: palavras como "offset" viram "comando")
                if not (ini.startswith(b'#!') and (ini.endswith((b'/sh', b'/bash', b' sh', b' bash')))) and not c.endswith(('.desktop', '.painel')):
                    continue
                fh.seek(0)
                textos.append((os.path.relpath(c, target) if c.startswith(target) else os.path.relpath(c, recs[i]['_DIR']),
                               fh.read(200000).decode('utf-8', 'replace')))
        vistos = set()
        for onde, t in textos:
            for l in t.splitlines():
                if l.lstrip().startswith('#'):
                    continue
                # palavras em posição de comando: início da linha ou depois de ; | & ` $( ! e de exec/then/do/else,
                # pulando VAR=valor e os embrulhos da estação (jogar PERFIL, com-teclado, unico JANELA)
                for trecho in re.split(r"[;|&`!]|\$\(|\(\(", l):
                    pal = [w.strip("'\"{}") for w in trecho.split()]
                    while pal and (pal[0] in ('exec', 'then', 'do', 'else', 'elif', 'if', 'while', 'until', 'time', 'nohup', 'env', 'com-teclado', '{', '}') or re.match(r'^[A-Za-z_][A-Za-z0-9_]*=', pal[0])):
                        pal = pal[1:]
                    if pal and pal[0] in ('jogar', 'unico'):
                        pal = pal[2:]
                    if pal and pal[0] in cmd_loja and not (cmd_loja[pal[0]] & tem) and (onde, pal[0]) not in vistos:
                        vistos.add((onde, pal[0]))
                        problemas.append('%s: %s chama "%s", que vem de %s (da loja), sem declarar no PACOTE'
                                         % (i, onde, pal[0], '/'.join(sorted(cmd_loja[pal[0]]))))
    # a própria imagem: nada pode depender de biblioteca que só existe na loja
    todos_excl = _libs_de(excl)
    for pk, fs in sorted(arquivos.items()):
        if pk in fora:
            continue
        for f in fs:
            c = os.path.join(target, f)
            if f in BUSYBOX_RELINK or not os.path.isfile(c) or os.path.islink(c) or not (f.startswith(('bin/', 'sbin/', 'usr/bin/', 'usr/sbin/', 'lib/', 'usr/lib/', 'usr/libexec/'))):
                continue
            for n in (_needed(readelf, c) or []):
                if n not in libs_img and n in todos_excl:
                    problemas.append('IMAGEM (%s): %s precisa de %s, que foi para a loja' % (pk, f, n))
    return problemas

# Limite do Exec (03/12): lançador e menu iniciar das imagens até a 0.9 guardam o comando em 256 bytes e o
# Arquivos ("Abrir com") em 200; Exec maior era cortado (aspa aberta → "unterminated quoted string": os 6
# emuladores não abriam). As imagens novas aceitam 1024, mas o tablet pode estar numa imagem antiga.
EXEC_MAX = 190
def checa_exec(recs, d):
    """lista de problemas nos Exec dos atalhos: tamanho acima de EXEC_MAX ou erro de sintaxe do sh"""
    import glob, subprocess
    exes = []
    for i, v in recs.items():
        if v.get('SEM_DESKTOP') != '1':
            j = janela_de(v)
            exes.append((i, ("unico '%s' %s" % (j, v['EXEC'])) if j else v['EXEC']))
        if v.get('CORTINA_EXEC'):
            exes.append(('%s (CORTINA_EXEC)' % i, v['CORTINA_EXEC']))
        for f in glob.glob(os.path.join(d, i, 'raiz', 'usr', 'share', 'applications', '*.desktop')):
            for l in open(f, encoding='utf-8', errors='replace'):
                if l.startswith(('Exec=', 'X-Cortina-Exec=')):
                    exes.append(('%s (%s)' % (i, os.path.basename(f)), l.split('=', 1)[1].rstrip('\n').split('%')[0]))
    prob = []
    for i, e in exes:
        if len(e.encode()) > EXEC_MAX:
            prob.append('%s: Exec com %d bytes (máximo %d): mova o comando para um script' % (i, len(e.encode()), EXEC_MAX))
        if subprocess.run(['sh', '-n', '-c', e], capture_output=True).returncode != 0:
            prob.append('%s: Exec com erro de sintaxe do sh: %s' % (i, e))
    return prob

# Ícone de cortina (24/12, docs/36 §10.3): receita com CORTINA="1" leva <id>/raiz/usr/share/estacao/cortina/<id>.png,
# 48×48, branco com alfa, ≤ 4 KB (a casca pinta a cor do tema sobre o alfa). Gerador: scripts/icones-cortina.py.
# Leitura do PNG só com a biblioteca padrão (o build do servidor não precisa de cairo/PIL no Python).
import struct, zlib
def _le_png(caminho):
    """(largura, altura, tipo de cor, [linhas de bytes RGBA/GA]) de um PNG de 8 bits sem entrelaçamento"""
    b = open(caminho, 'rb').read()
    if b[:8] != b'\x89PNG\r\n\x1a\n': raise ValueError('não é PNG')
    p, idat, ihdr = 8, b'', None
    while p < len(b):
        n, t = struct.unpack('>I4s', b[p:p + 8]); dado = b[p + 8:p + 8 + n]; p += 12 + n
        if t == b'IHDR': ihdr = struct.unpack('>IIBBBBB', dado)
        elif t == b'IDAT': idat += dado
    w, h, prof, tipo, _, _, entr = ihdr
    if prof != 8 or entr or tipo not in (4, 6): return w, h, tipo, None
    bpp = 4 if tipo == 6 else 2; cru = zlib.decompress(idat); linhas, ant = [], bytearray(w * bpp)
    for y in range(h):
        f = cru[y * (w * bpp + 1)]; l = bytearray(cru[y * (w * bpp + 1) + 1:(y + 1) * (w * bpp + 1)])
        for x in range(len(l)):
            a = l[x - bpp] if x >= bpp else 0; up = ant[x]; ul = ant[x - bpp] if x >= bpp else 0
            if f == 1: l[x] = (l[x] + a) & 255
            elif f == 2: l[x] = (l[x] + up) & 255
            elif f == 3: l[x] = (l[x] + (a + up) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(up - ul), abs(a - ul), abs(a + up - 2 * ul)
                l[x] = (l[x] + (a if pa <= pb and pa <= pc else up if pb <= pc else ul)) & 255
        linhas.append(bytes(l)); ant = l
    return w, h, tipo, linhas

def confere_png_cortina(caminho):
    """lista de problemas: 48×48, ≤ 4 KB, branco com alfa (todo pixel visível é branco)"""
    prob = []
    if os.path.getsize(caminho) > 4096: prob.append('%d bytes (máximo 4096)' % os.path.getsize(caminho))
    try: w, h, tipo, linhas = _le_png(caminho)
    except Exception as e: return prob + ['ilegível (%s)' % e]
    if (w, h) != (48, 48): prob.append('%d×%d (tem de ser 48×48)' % (w, h))
    if linhas is None: return prob + ['formato de cor %d sem alfa de 8 bits (use RGBA ou cinza+alfa)' % tipo]
    bpp = 4 if tipo == 6 else 2; vis = 0
    for l in linhas:
        for x in range(0, len(l), bpp):
            if l[x + bpp - 1]:
                vis += 1
                if any(v < 250 for v in l[x:x + bpp - 1]):
                    return prob + ['tem pixel colorido (o ícone de cortina é só branco com alfa)']
    if not vis: prob.append('transparente por inteiro')
    return prob

def checa_cortina(recs, d):
    """lista de problemas das receitas com CORTINA="1": falta o PNG, ou ele não é 48×48 / branco com alfa / ≤ 4 KB;
    nome curto da cortina com mais de 10 caracteres"""
    prob = []
    for i, v in sorted(recs.items()):
        if v.get('CORTINA') != '1':
            continue
        png = os.path.join(d, i, 'raiz', 'usr', 'share', 'estacao', 'cortina', i + '.png')
        if not os.path.isfile(png):
            prob.append('%s: CORTINA="1" sem o ícone %s (scripts/icones-cortina.py)' % (i, os.path.relpath(png, d)))
        else:
            prob += ['%s: ícone de cortina: %s' % (i, x) for x in confere_png_cortina(png)]
        for k in ['CORTINA_NOME'] + ['CORTINA_NOME_' + lg for lg in IDIOMAS]:
            if len(v.get(k, '')) > 10:
                prob.append('%s: %s "%s" passa de 10 caracteres' % (i, k, v[k]))
    return prob

def cmd_empacotar(out, d, loja, so_verificar=False):
    """Gera os pacotes da loja e o catálogo.
    Bibliotecas compartilhadas (28/11): pacote do Buildroot usado por 2+ apps sai dos pacotes dos apps e vai para um pacote "bib-*" (agrupado pelo conjunto de apps
    que o usam). O app lista as bibliotecas na coluna "depende"; o lojactl instala/remove junto.
    Assinatura: hash do conteúdo (nomes + bytes, sem datas): muda só quando algo muda de verdade,
    inclusive uma dependência — é o que a atualização automática compara."""
    from collections import defaultdict
    novo = json.load(open(os.path.join(out, 'loja-info.json')))
    fora = set(open(os.path.join(out, 'loja-excluir.txt')).read().split())
    target = os.path.join(out, 'target')
    arquivos = {}
    for l in open(os.path.join(out, 'build', 'packages-file-list.txt')):
        pk, _, f = l.rstrip('\n').partition(',')
        arquivos.setdefault(pk, []).append(f[2:] if f.startswith('./') else f)
    if not so_verificar:
        os.makedirs(os.path.join(loja, 'pacotes'), exist_ok=True)
        os.makedirs(os.path.join(loja, 'icones'), exist_ok=True)
    recs = receitas(d)
    prob = checa_exec(recs, d) + checa_cortina(recs, d)
    if prob:
        for x in prob:
            print('loja: ERRO no atalho: ' + x, file=sys.stderr)
        sys.exit(1)
    for lg in IDIOMAS:   # só AVISO: sem tradução o app aparece em português
        sem = sorted(i for i, v in recs.items() if not v.get('NOME_' + lg) or not v.get('DESCRICAO_' + lg))
        if sem:
            print('loja: AVISO: %d receita(s) sem NOME_%s/DESCRICAO_%s (aparecem em português): %s'
                  % (len(sem), lg, lg, ' '.join(sem)), file=sys.stderr)
    pac = {i: sorted((set(pacotes_de(v)) | (fecho(novo, pacotes_de(v)) & fora)) & alvo(novo)) for i, v in recs.items()}
    uso = defaultdict(set)
    for i, ps in pac.items():
        for pk in ps:
            uso[pk].add(i)
    comp = {pk for pk, u in uso.items() if len(u) >= 2}   # 2+ apps: biblioteca (o app pode ser só atalho + menu)
    def arqs(pks):
        return sorted({f for pk in pks for f in arquivos.get(pk, [])
                       if util(f) and os.path.lexists(os.path.join(target, f))})
    def tam_pk(pk):
        return sum(os.path.getsize(os.path.join(target, f)) for f in arqs([pk]) if not os.path.islink(os.path.join(target, f)))
    grupos = defaultdict(list)
    for pk in sorted(comp):
        grupos[frozenset(uso[pk])].append(pk)
    bibs = {}            # id -> lista de pacotes do Buildroot
    bib_de_pk = {}
    for usuarios, pks in sorted(grupos.items(), key=lambda g: sorted(g[1])):
        nome = 'bib-' + max(pks, key=tam_pk)
        bibs[nome] = pks
        for pk in pks:
            bib_de_pk[pk] = nome

    def monta(i, lista, raiz_extra, extras):
        """escreve o .tar.gz; devolve (nome_arq, kb, assinatura) — nome_arq sem a versão definida aqui"""
        h = hashlib.sha256(); kb = 0
        entradas = []
        for f in lista:
            pth = os.path.join(target, f)
            h.update(f.encode() + b'\0')
            if os.path.islink(pth):
                h.update(b'L' + os.readlink(pth).encode())
            elif os.path.isfile(pth):
                with open(pth, 'rb') as fh:
                    h.update(hashlib.sha256(fh.read()).digest())
                kb += os.path.getsize(pth)
            entradas.append(('t', f, pth))
        if raiz_extra and os.path.isdir(raiz_extra):
            for base, _, fs in sorted(os.walk(raiz_extra)):
                for f in sorted(fs):
                    pth = os.path.join(base, f); rel = os.path.relpath(pth, raiz_extra)
                    with open(pth, 'rb') as fh:
                        h.update(rel.encode() + b'\0' + hashlib.sha256(fh.read()).digest())
                    kb += os.path.getsize(pth)
                    entradas.append(('r', rel, pth))
        for nome_e, dados, modo in extras:
            h.update(nome_e.encode() + b'\0' + hashlib.sha256(dados).digest())
            entradas.append(('b', nome_e, (dados, modo)))
        return entradas, kb, h.hexdigest()[:16]

    def grava(caminho, entradas):
        with tarfile.open(caminho, 'w:gz', compresslevel=9) as tf:
            for tipo, nome_e, src in entradas:
                if tipo == 't':
                    tf.add(src, arcname=nome_e, recursive=False, filter=raiz_root)
                elif tipo == 'r':
                    ti = tf.gettarinfo(src, arcname=nome_e); raiz_root(ti)
                    ti.mode = 0o755 if nome_e.startswith('usr/bin/') else 0o644
                    with open(src, 'rb') as fh:
                        tf.addfile(ti, fh)
                else:
                    add_bytes(tf, nome_e, src[0], src[1])

    probs = verificar(out, recs, pac, comp, bib_de_pk, bibs, arqs, fora, arquivos)
    # 12/12: o etr saiu só com o script (os arquivos do jogo tinham sumido do target, o stamp dizia "instalado")
    for i, v in recs.items():
        for pk in pacotes_de(v):
            if arquivos.get(pk) and not arqs([pk]):
                probs.append('%s: o pacote %s não tem nenhum arquivo no target (make %s-reinstall)' % (i, pk, pk))
        # 22/12: receita que sairia VAZIA (21/12: o senhas saiu "0 arquivos" porque o Config.in dele não estava no
        # buildroot-ext/Config.in, então o pacote nem foi compilado e não havia o que conferir acima)
        if not arqs(list(pacotes_de(v))) and not os.path.isdir(os.path.join(v['_DIR'], i, 'raiz')):
            probs.append('%s: a receita não teria nenhum arquivo (o pacote %s foi compilado? confira o "source" no '
                         'buildroot-ext/Config.in e o BR2_PACKAGE_ na config)' % (i, ' '.join(pacotes_de(v))))
    for p_ in probs:
        print('loja: ERRO de dependência: ' + p_, file=sys.stderr)
    if probs:
        print('loja: %d problema(s) de dependência: declare no PACOTE da receita ou no .mk (ou desligue a opção) '
              'antes de publicar. Nada foi publicado.' % len(probs), file=sys.stderr)
        sys.exit(1)
    print('loja: dependências conferidas (bibliotecas dos ELFs e comandos chamados pelos atalhos e scripts)')
    if so_verificar:
        return
    catalogo = []; atuais = set()
    # 18/12: pacote com o mesmo conteúdo (assinatura) e o mesmo arquivo do catálogo anterior não é regravado: antes
    # os ~100 .tar.gz iam de novo para o NAS a cada build, e um arquivo "preso" no CIFS (EBUSY) derrubava o build.
    anteriores = {}
    try:
        for e_ in json.load(open(os.path.join(loja, 'loja.json'))).get('apps', []):
            anteriores[e_.get('arquivo')] = e_
    except (OSError, ValueError):
        pass
    br_dirs = [os.path.join(os.path.dirname(os.path.abspath(d)), '..'), os.path.join(os.path.dirname(os.path.abspath(d))),
               os.path.expanduser('~/build/ainol-a13/buildroot'),
               os.path.join(os.environ.get('WORK', '/nao-existe'), 'buildroot')]   # 22/12: servidor (WORK=/srv/build); sem ele o "site" vinha do download
    br_dirs = [x for x in (os.path.normpath(y) for y in br_dirs) if os.path.isdir(os.path.join(x, 'package'))]
    def extras_info(pk0, rec=None):
        lic, site, dev, comp = origem_pk(out, novo, pk0, br_dirs)
        if rec and dev.startswith('projeto ') and not rec.get('DESENVOLVEDOR'):
            dev = 'Projeto %s (código aberto), empacotado pelo Brisa OS' % rec.get('NOME', pk0)
        if rec:
            dev = rec.get('DESENVOLVEDOR') or dev
            site = rec.get('SITE') or site
        return dict(licenca=lic, site=site, desenvolvedor=dev, compilado=comp)
    def publica(i, ver, nome, categoria, descricao, lista, raiz_extra, extras, pacotes, depende, ico72=None, info=None):
        entradas, kb, ass = monta(i, lista, raiz_extra, extras)
        nome_arq = '%s-%s.tar.gz' % (i, ver)
        caminho = os.path.join(loja, 'pacotes', nome_arq)
        ant = anteriores.get(nome_arq)
        if ant and ant.get('assinatura') == ass and ant.get('sha256') and os.path.exists(caminho):
            if ico72:
                open(os.path.join(loja, 'icones', i + '.png'), 'wb').write(ico72)
            atuais.add(nome_arq)
            catalogo.append(dict(id=i, versao=ver, nome=nome, categoria=categoria, bytes=ant['bytes'],
                                 kb_instalado=(kb + 1023) // 1024, sha256=ant['sha256'], arquivo=nome_arq, descricao=descricao,
                                 pacotes=pacotes, depende=','.join(depende) or '-', assinatura=ass,
                                 empacotado=ant.get('empacotado') or int(os.path.getmtime(caminho)), **(info or {})))
            return
        grava(caminho, entradas)
        if ico72:
            open(os.path.join(loja, 'icones', i + '.png'), 'wb').write(ico72)
        atuais.add(nome_arq)
        sha = hashlib.sha256(open(caminho, 'rb').read()).hexdigest()
        tam = os.path.getsize(caminho)
        catalogo.append(dict(id=i, versao=ver, nome=nome, categoria=categoria, bytes=tam,
                             kb_instalado=(kb + 1023) // 1024, sha256=sha, arquivo=nome_arq, descricao=descricao,
                             pacotes=pacotes, depende=','.join(depende) or '-', assinatura=ass,
                             empacotado=int(time.time()), **(info or {})))
        print('loja: %-12s %-14s %4d arquivos, %6.1f MB instalado, %5.1f MB baixado (%s)%s'
              % (i, ver, len(lista), kb / 1048576, tam / 1048576, ' '.join(pacotes),
                 ' + ' + ' '.join(depende) if depende else ''))

    for b, pks in bibs.items():
        pk0 = b[4:]
        vb = novo.get(pk0, {}).get('version', '0')
        if len(vb) > 16:      # versão = hash do git (ex.: sdl_mixer): encurta
            vb = vb[:8]
        publica(b, vb, 'Bibliotecas: ' + ', '.join(pks), 'Bibliotecas',
                'Usadas por: ' + ', '.join(sorted(uso[pks[0]])), arqs(pks), None, [], pks, [], info=extras_info(pk0))
    for i, v in recs.items():
        pks = pacotes_de(v); pk = pks[0]
        proprios = [x for x in pac[i] if x not in comp]
        depende = sorted({bib_de_pk[x] for x in pac[i] if x in comp})
        vp = novo.get(pk, {}).get('version', '0')
        if len(vp) > 16:      # versão = hash do git (ex.: nsnake): o app da Loja guarda só 31 caracteres e
            vp = vp[:8]       # não via a revisão nova (12/12); encurta como nas bibliotecas
        ver = '%s-%s' % (vp, v['REV'])
        ico72, ico32 = icone(v, target, 72), icone(v, target, 32)
        # regra do Alan (19/12, docs/10): todo app tem ícone de verdade; sem ícone só com justificativa (SEM_ICONE="motivo")
        if not ico72 and not v.get('SEM_ICONE'):
            print('AVISO: %s sem ícone (ICONE ausente ou ilegível; regra em docs/10-guia-de-apps.md)' % i, file=sys.stderr)
        extras = []
        if v.get('SEM_DESKTOP') != '1':   # SEM_DESKTOP=1: os .desktop vêm prontos em <id>/raiz
            j = janela_de(v)   # instância única (28/11): o atalho passa pelo "unico"
            exe = ("unico '%s' %s" % (j, v['EXEC'])) if j else v['EXEC']
            desk = ('[Desktop Entry]\nType=Application\nName=%s\nComment=%s\nExec=%s\nX-Categoria=%s\n'
                    % (v['NOME'], v['DESCRICAO'], exe, v['CATEGORIA']))
            # outros idiomas (15/12, docs/19-idiomas.md): NOME_en/DESCRICAO_en → Name[en]/Comment[en] (o lançador e o
            # menu preferem Name[<idioma>]); a X-Categoria continua em português (é a chave; o menu traduz)
            for lg in IDIOMAS:
                if v.get('NOME_' + lg):
                    desk += 'Name[%s]=%s\n' % (lg, v['NOME_' + lg])
                if v.get('DESCRICAO_' + lg):
                    desk += 'Comment[%s]=%s\n' % (lg, v['DESCRICAO_' + lg])
            if v.get('CORTINA') == '1':   # 24/12 (docs/36 §10.3): pode entrar na cortina; ícone em raiz/.../cortina/<id>.png
                desk += 'X-Cortina=1\n'
                if v.get('CORTINA_NOME'):
                    desk += 'X-Cortina-Nome=%s\n' % v['CORTINA_NOME']
                for lg in IDIOMAS:
                    if v.get('CORTINA_NOME_' + lg):
                        desk += 'X-Cortina-Nome[%s]=%s\n' % (lg, v['CORTINA_NOME_' + lg])
                if v.get('CORTINA_EXEC'):
                    desk += 'X-Cortina-Exec=%s\n' % v['CORTINA_EXEC']
            desk = desk.encode()
            extras.append(('usr/share/applications/loja-%s.desktop' % i, desk, 0o644))
        if ico72:
            extras.append(('usr/share/estacao/icones/loja-%s.png' % i, ico72, 0o644))
        if ico32:
            extras.append(('usr/share/estacao/icones/32/loja-%s.png' % i, ico32, 0o644))
        publica(i, ver, v['NOME'], v['CATEGORIA'], v['DESCRICAO'], arqs(proprios), os.path.join(d, i, 'raiz'),
                extras, proprios, depende, ico72, info=extras_info(pk, v))
        for lg in IDIOMAS:   # nome/descrição traduzidos: só no loja.json e na loja-<lg>.lista (a loja.lista não muda)
            if v.get('NOME_' + lg):
                catalogo[-1]['nome_' + lg] = v['NOME_' + lg]
            if v.get('DESCRICAO_' + lg):
                catalogo[-1]['descricao_' + lg] = v['DESCRICAO_' + lg]
    for velho in os.listdir(os.path.join(loja, 'pacotes')):   # versões antigas e bibliotecas que saíram
        if velho.endswith('.tar.gz') and velho not in atuais:
            try:   # 19/12: o CIFS do NAS às vezes prende um arquivo (EBUSY/EIO no openttd); pacote velho que fica não faz mal
                os.remove(os.path.join(loja, 'pacotes', velho))
            except OSError as e:
                print(f'AVISO: não consegui apagar o pacote velho {velho} ({e.strerror}); fica para a próxima', file=sys.stderr)
    # data em que cada app entrou no catálogo (aba "Novos" da loja): fica registrada em adicionados.json
    reg_arq = os.path.join(loja, 'adicionados.json')
    reg = json.load(open(reg_arq)) if os.path.exists(reg_arq) else {}
    agora = int(time.time())
    for a in catalogo:
        a['adicionado'] = reg.setdefault(a['id'], agora)
    json.dump(reg, open(reg_arq, 'w'), indent=1, sort_keys=True)
    catalogo.sort(key=lambda a: (a['categoria'], a['nome']))
    with open(os.path.join(loja, 'loja.lista'), 'w', encoding='utf-8') as f:
        for a in catalogo:
            f.write('\t'.join(str(a.get(k, '-')).replace('\t', ' ') for k in
                    ('id', 'versao', 'nome', 'categoria', 'bytes', 'kb_instalado', 'sha256', 'arquivo', 'descricao',
                     'adicionado', 'depende', 'assinatura',
                     # 19/12 (Loja 3.1, tela de detalhes): colunas novas só no FIM (lojactl antigo lê até a 12)
                     'licenca', 'site', 'desenvolvedor', 'compilado', 'empacotado')) + '\n')
    # loja-<lg>.lista (15/12): id<TAB>nome<TAB>descrição no idioma lg, lida pelo app Loja (3.1+) quando idioma=lg.
    # Arquivo à parte para não mudar as colunas da loja.lista (imagens antigas leem colunas fixas, ex.: $12 no lojactl).
    for lg in IDIOMAS:
        with open(os.path.join(loja, 'loja-%s.lista' % lg), 'w', encoding='utf-8') as f:
            for a in catalogo:
                if a.get('nome_' + lg) or a.get('descricao_' + lg):
                    f.write('%s\t%s\t%s\n' % (a['id'], a.get('nome_' + lg, '').replace('\t', ' '),
                                               a.get('descricao_' + lg, '').replace('\t', ' ')))
    json.dump(dict(nome='Loja Brisa', versao=3, gerado=time.strftime('%Y-%m-%dT%H:%M:%S%z'), apps=catalogo),
              open(os.path.join(loja, 'loja.json'), 'w', encoding='utf-8'), ensure_ascii=False, indent=2)
    print('loja: catálogo com %d apps em %s' % (len(catalogo), loja))

def origem_pk(out, info, pk, br_dirs):
    """19/12 (Loja 3.1, tela de detalhes): licença, site do projeto, desenvolvedor e data de compilação de um pacote.
    Nossos pacotes (SITE_METHOD local, dentro do buildroot-ext/projetos) = "Brisa OS"; os de terceiros = site do projeto
    (última URL do help do Config.in do Buildroot; senão o servidor do download)."""
    e = info.get(pk, {}) or {}
    lic = (e.get('licenses') or '-').replace('\t', ' ')
    uris = [u for dl in e.get('downloads', []) for u in dl.get('uris', [])]
    local = any(u.startswith('local+') for u in uris) or not uris
    site = ''
    for bd in br_dirs:
        ci = os.path.join(bd, 'package', pk, 'Config.in')
        if os.path.exists(ci):
            for l in open(ci, encoding='utf-8', errors='replace'):
                l = l.strip()
                if l.startswith('http://') or l.startswith('https://'):
                    site = l.split()[0]
            break
    if not site and not local:
        u = next((u for u in uris if 'sources.buildroot.net' not in u), '')
        u = u.split('+', 1)[-1]
        m = re.match(r'(https?://[^/]+)', u)
        site = m.group(1) if m else ''
        # servidor de download → site do projeto (downloads.scummvm.org → www.scummvm.org; sourceforge → página do projeto)
        if 'sourceforge.net' in site:
            site = 'https://sourceforge.net/projects/%s' % pk
        else:
            site = re.sub(r'^(https?://)(downloads?|cdn|dl|files|ftp|mirrors?)\.', r'https://www.', site)
    dev = 'Brisa OS' if local else ('projeto %s' % pk)
    comp = 0
    sd = e.get('stamp_dir') or e.get('build_dir') or ''
    for st in ('.stamp_target_installed', '.stamp_built'):
        f = os.path.join(out, sd, st)
        if sd and os.path.exists(f):
            comp = int(os.path.getmtime(f)); break
    return lic, site or '-', dev, comp

def cmd_orfaos(lista, info_json):
    """pacotes com arquivos no target que não estão mais na configuração (o Buildroot não apaga)"""
    atuais = set(json.load(open(info_json)))
    instalados = {l.split(',', 1)[0] for l in open(lista) if ',' in l}
    orf = sorted(instalados - atuais)
    print('órfãos (saem da imagem): %s' % ' '.join(orf), file=sys.stderr)
    print('\n'.join(orf))

def cmd_cortina(d):
    prob = checa_cortina(receitas(d), d)
    for x in prob:
        print('loja: ERRO na cortina: ' + x, file=sys.stderr)
    n = sum(1 for v in receitas(d).values() if v.get('CORTINA') == '1')
    print('loja: %d receita(s) com CORTINA="1", %d problema(s)' % (n, len(prob)))
    sys.exit(1 if prob else 0)

if __name__ == '__main__':
    c, a = sys.argv[1], sys.argv[2:]
    {'fragmento': cmd_fragmento, 'excluir': cmd_excluir, 'empacotar': cmd_empacotar, 'verificar': lambda o, r: cmd_empacotar(o, r, None, True), 'orfaos': cmd_orfaos, 'cortina': cmd_cortina}[c](*a)
