#!/usr/bin/env python3
"""Extrai tabelas de firmware do driver Android gslX680 (.ko ARM ELF32 LE)
e grava no formato do driver mainline `silead` (pares u32 LE {offset, val}).

Uso: gsl_extract.py <driver.ko> <dir_saida> [prefixo]
Saída: <dir_saida>/<prefixo>-<SIMBOLO>.fw  + resumo em stdout.
"""
import hashlib
import os
import struct
import sys


def secoes(d):
    (e_shoff,) = struct.unpack_from("<I", d, 0x20)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    sh = []
    for i in range(e_shnum):
        sh.append(struct.unpack_from("<IIIIIIIIII", d, e_shoff + i * e_shentsize))
    return sh


def simbolos(d, sh):
    for s in sh:
        if s[1] == 2:  # SHT_SYMTAB
            strtab = sh[s[6]]
            for off in range(s[4], s[4] + s[5], 16):
                st_name, st_value, st_size, st_info, _, st_shndx = struct.unpack_from("<IIIBBH", d, off)
                a = strtab[4] + st_name
                nome = d[a:d.index(b"\0", a)].decode(errors="replace")
                yield nome, st_value, st_size, st_info & 0xF, st_shndx


def valida(blob):
    """Heurística: firmware GSL = pares onde offset < 0x100 e a página (reg 0xf0) aparece."""
    n = len(blob) // 8
    pares = struct.unpack("<%dI" % (n * 2), blob[: n * 8])
    offs = pares[0::2]
    ok = sum(1 for o in offs if o < 0x100)
    paginas = sum(1 for o in offs if o == 0xF0)
    return n, ok / max(n, 1), paginas


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(2)
    ko, out = sys.argv[1], sys.argv[2]
    pref = sys.argv[3] if len(sys.argv) > 3 else os.path.splitext(os.path.basename(ko))[0]
    d = open(ko, "rb").read()
    if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 1:
        sys.exit("não é ELF32 little-endian: " + ko)
    sh = secoes(d)
    os.makedirs(out, exist_ok=True)
    achou = 0
    for nome, val, tam, tipo, shndx in simbolos(d, sh):
        if tipo != 1 or tam < 1024 or tam % 8 or not (0 < shndx < len(sh)):
            continue  # só OBJECTs grandes múltiplos de 8
        s = sh[shndx]
        if s[1] == 8:  # SHT_NOBITS (.bss)
            continue
        blob = d[s[4] + val: s[4] + val + tam]
        n, frac, pags = valida(blob)
        if frac < 0.95 or pags == 0:
            continue
        fn = os.path.join(out, "%s-%s.fw" % (pref, nome))
        open(fn, "wb").write(blob)
        achou += 1
        print("%-28s pares=%-5d paginas=%-4d sha256=%s  -> %s"
              % (nome, n, pags, hashlib.sha256(blob).hexdigest()[:16], fn))
    if not achou:
        # Fallback: tabelas static sem símbolo (ex.: .rodata). Procura sequências de pares
        # {offset<0x100 alinhado, val} e separa tabelas encostadas quando a página inicial se repete.
        shstr = sh[struct.unpack_from("<H", d, 0x32)[0]]
        for idx, s in enumerate(sh):
            nome_sec = d[shstr[4] + s[0]: d.index(b"\0", shstr[4] + s[0])].decode()
            if s[1] != 1 or (s[2] & 0x4) or s[5] < 1024:  # PROGBITS, não executável
                continue
            for al in (0, 4):  # a tabela pode não estar alinhada em 8 dentro da seção
                r = d[s[4] + al: s[4] + s[5]]
                n = len(r) // 8
                p = struct.unpack("<%dI" % (n * 2), r[: n * 8])
                i = 0
                while i < n:
                    if not (p[2 * i] == 0xF0):
                        i += 1
                        continue
                    j = i
                    while j < n and p[2 * j] < 0x100 and p[2 * j] % 4 == 0:
                        j += 1
                    if j - i >= 1000:
                        pg = [k for k in range(i, j) if p[2 * k] == 0xF0]
                        p0 = p[2 * pg[0] + 1]
                        cortes = [k for k in pg if p[2 * k + 1] == p0] + [j]
                        for t in range(len(cortes) - 1):
                            a, b = cortes[t], cortes[t + 1]
                            blob = r[a * 8: b * 8]
                            nn, frac, pags = valida(blob)
                            nm = "%s_TAB%d" % (nome_sec.strip("."), achou + 1)
                            fn = os.path.join(out, "%s-%s.fw" % (pref, nm))
                            open(fn, "wb").write(blob)
                            achou += 1
                            print("%-28s pares=%-5d paginas=%-4d sha256=%s  -> %s"
                                  % (nm, nn, pags, hashlib.sha256(blob).hexdigest()[:16], fn))
                    i = max(j, i + 1)
                if achou:
                    break
    if not achou:
        print("nenhuma tabela de firmware GSL encontrada em", ko)
        sys.exit(1)


if __name__ == "__main__":
    main()
