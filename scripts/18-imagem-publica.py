#!/usr/bin/env python3
"""18-imagem-publica.py (09/12): versão pública de um rootfs.cpio.uboot (a mesma imagem testada, sem o que é privado).

  scripts/18-imagem-publica.py ENTRADA.cpio.uboot SAIDA.cpio.uboot

O que muda, direto no cpio (sem extrair: donos, permissões e nós de dispositivo ficam intactos):
  - cada arquivo de privado/overlay/ sai da imagem; se o overlay público tem um arquivo com o mesmo caminho
    (ex.: etc/loja.conf), entra a versão pública;
  - root/.ssh/authorized_keys sai sempre (imagens anteriores à separação do overlay privado);
  - textos: as trocas de privado/github-sanitiza.sed; binários: só as trocas de mesmo tamanho de
    privado/github-binario.txt (ORIGINAL<TAB>TROCA);
  - no fim, nenhum padrão de privado/github-proibidos.txt pode sobrar em arquivo nenhum (senão, erro).
"""
import gzip, os, re, struct, sys, time, zlib

P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRIV = os.path.join(P, 'privado')
PUB = os.path.join(P, 'buildroot-ext/board/ainol-novo7/rootfs_overlay')
CHAVE = b'PRIVATE ' + b'KEY-----'   # escrito em duas partes: o próprio script não pode casar com o verificador


def uimage_ramdisk(dados):
    """Cabeçalho legado do U-Boot (64 bytes) = "mkimage -A arm -O linux -T ramdisk -C none -n ''" (22/12, virada para o
    servidor: o mkimage ficava no br-out-weston do notebook). Conferido byte a byte com o mkimage (SOURCE_DATE_EPOCH igual)."""
    t = int(os.environ.get('SOURCE_DATE_EPOCH', time.time()))
    h = struct.pack('>7I4B32s', 0x27051956, 0, t, len(dados), 0, 0, zlib.crc32(dados), 5, 2, 3, 0, b'')
    return h[:4] + struct.pack('>I', zlib.crc32(h)) + h[8:] + dados


def bre_para_re(pad):
    """BRE do sed → re do Python (20/12): no sed "\\(" "\\)" "\\{" "\\}" são grupo/repetição e "(" ")" "{" "}" literais;
    no Python é o contrário. Sem isso, uma regra com grupo (s/10\\.10\\.2\\.\\([0-9]\\)/.../) quebrava a imagem pública."""
    out, i = [], 0
    while i < len(pad):
        c = pad[i]
        if c == '\\' and i + 1 < len(pad):
            n = pad[i + 1]
            out.append(n if n in '(){}' else c + n); i += 2; continue
        out.append('\\' + c if c in '(){}' else c); i += 1
    return ''.join(out)


def regras_sed(arq):
    """s/PADRÃO/TROCA/g → (regex, troca) para o re do Python (o sed usa \\. \\/ e \\b, que o re entende)."""
    r = []
    for l in open(arq, encoding='utf-8'):
        l = l.rstrip('\n')
        if not l.startswith('s/'):
            continue
        partes = re.split(r'(?<!\\)/', l)          # s / padrão / troca / flags
        pad, troca = partes[1], partes[2].replace('\\/', '/')
        r.append((re.compile(bre_para_re(pad).encode()), troca.encode()))
    return r


def ler_cpio(dados):
    ents, i = [], 0
    while True:
        h = dados[i:i + 110]
        assert h[:6] == b'070701', 'cpio não é newc'
        campos = [int(h[6 + 8 * k:14 + 8 * k], 16) for k in range(13)]
        nsize, fsize = campos[11], campos[6]
        nome = dados[i + 110:i + 110 + nsize - 1].decode()
        j = (i + 110 + nsize + 3) & ~3
        conteudo = dados[j:j + fsize]
        i = (j + fsize + 3) & ~3
        ents.append([campos, nome, conteudo])
        if nome == 'TRAILER!!!':
            return ents


def gravar_cpio(ents):
    out = bytearray()
    for campos, nome, conteudo in ents:
        campos = list(campos); campos[6] = len(conteudo); campos[11] = len(nome.encode()) + 1
        out += b'070701' + b''.join(b'%08X' % c for c in campos)
        out += nome.encode() + b'\0'
        out += b'\0' * ((4 - len(out) % 4) % 4)
        out += conteudo
        out += b'\0' * ((4 - len(out) % 4) % 4)
    return bytes(out)


def main(entrada, saida):
    bruto = open(entrada, 'rb').read()
    assert bruto[:4] == b'\x27\x05\x19\x56', 'não é uma imagem U-Boot'
    ents = ler_cpio(gzip.decompress(bruto[64:]))
    privados = set()
    for raiz, _, arqs in os.walk(os.path.join(PRIV, 'overlay')):
        for a in arqs:
            privados.add(os.path.relpath(os.path.join(raiz, a), os.path.join(PRIV, 'overlay')))
    privados.add('root/.ssh/authorized_keys')
    sed = regras_sed(os.path.join(PRIV, 'github-sanitiza.sed'))
    binario = []
    bp = os.path.join(PRIV, 'github-binario.txt')
    if os.path.exists(bp):
        for l in open(bp, encoding='utf-8'):
            if '\t' in l and not l.startswith('#'):
                a, b = l.rstrip('\n').split('\t')
                assert len(a) == len(b), f'troca binária precisa do mesmo tamanho: {a} / {b}'
                binario.append((a.encode(), b.encode()))
    proibidos = [l.rstrip('\n').encode() for l in open(os.path.join(PRIV, 'github-proibidos.txt'), encoding='utf-8') if l.strip()]

    novas, tirados, trocados, mexidos = [], [], [], 0
    for e in ents:
        campos, nome, conteudo = e
        regular = (campos[1] & 0o170000) == 0o100000
        rel = nome[2:] if nome.startswith('./') else nome
        if regular and rel in privados:
            pub = os.path.join(PUB, rel)
            if os.path.isfile(pub):
                e[2] = open(pub, 'rb').read(); trocados.append(rel)
            else:
                tirados.append(rel); continue
        elif regular and conteudo:
            antes = conteudo
            if b'\0' not in conteudo:
                for rx, tr in sed:
                    conteudo = rx.sub(tr, conteudo)
            else:
                for a, b in binario:
                    conteudo = conteudo.replace(a, b)
            if conteudo != antes:
                e[2] = conteudo; mexidos += 1
        novas.append(e)
    # o padrão de chave privada vale só para textos (as bibliotecas de criptografia têm a frase como formato, não como chave)
    sobras = [(n, p.decode()) for c, n, d in novas for p in proibidos
              if p in d and not (p == CHAVE and b'\0' in d)]
    if sobras:
        for n, p in sobras:
            print(f'BARRADO: "{p}" em {n}')
        sys.exit(1)
    cpio = gravar_cpio(novas)
    tmp = saida + '.tmp'
    with open(tmp, 'wb') as f:
        f.write(uimage_ramdisk(gzip.compress(cpio, 9, mtime=0)))
    os.replace(tmp, saida)
    print(f'imagem pública: {saida}')
    print(f'  tirados: {", ".join(tirados) or "-"}')
    print(f'  versão pública no lugar: {", ".join(trocados) or "-"}')
    print(f'  arquivos com trocas de texto/binário: {mexidos}')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__); sys.exit(1)
    main(sys.argv[1], sys.argv[2])
