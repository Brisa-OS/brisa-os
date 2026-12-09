#!/usr/bin/env python3
"""Converte imagem Android sparse (simg) em imagem raw. Uso: simg2img.py <in> <out>"""
import struct, sys
fi = open(sys.argv[1], "rb"); fo = open(sys.argv[2], "wb")
magic, maj, mnr, fhs, chs, bs, tb, tc, _ = struct.unpack("<IHHHHIIII", fi.read(28))
if magic != 0xED26FF3A: sys.exit("não é sparse")
fi.seek(fhs)
for _ in range(tc):
    t, _, n, tot = struct.unpack("<HHII", fi.read(12)); fi.seek(chs - 12, 1)
    if t == 0xCAC1:
        for _ in range(n): fo.write(fi.read(bs))
    elif t == 0xCAC2:
        v = fi.read(4); blk = v * (bs // 4)
        for _ in range(n): fo.write(blk)
    elif t == 0xCAC3:
        fo.seek(n * bs, 1)
    elif t == 0xCAC4:
        fi.read(4)
    else:
        sys.stderr.write("aviso: chunk inválido 0x%x; imagem truncada, parando aqui\n" % t); break
fo.truncate(tb * bs); fo.close()
