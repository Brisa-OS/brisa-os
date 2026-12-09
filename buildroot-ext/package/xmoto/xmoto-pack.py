#!/usr/bin/env python3
# xmoto-pack.py SAIDA DIR_DADOS: gera o xmoto.bin (formato XBI3) igual ao "xmoto --pack",
# para o cross-compile (o binário ARM não roda no notebook). Formato em src/common/Packager.cpp.
import hashlib, struct, sys
saida, base = sys.argv[1], sys.argv[2]
def md5(p):
    h = hashlib.md5()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(65536), b''): h.update(b)
    return h.hexdigest().encode()
lst = base + '/package.lst'; nomes = []
with open(lst, 'rb') as f:
    for linha in f:
        s = linha.decode('latin-1').rstrip('\t \n\r').lstrip('\t ')
        if s: nomes.append(s)
falhas = 0
with open(saida, 'wb') as out:
    out.write(b'XBI3'); s = md5(lst); out.write(bytes([len(s)]) + s)
    for n in nomes:
        p = base + '/' + n
        try: dados = open(p, 'rb').read()
        except OSError: print('!!! FAILED TO ADD', n); falhas += 1; continue
        nb = n.encode('latin-1'); m = md5(p)
        out.write(bytes([len(nb)]) + nb + bytes([len(m)]) + m + struct.pack('<i', len(dados)) + dados)
print(f'xmoto-pack: {len(nomes) - falhas} arquivos em {saida} ({falhas} faltando)')
