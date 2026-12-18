#!/usr/bin/env python3
"""Analisa quadros crus NV12_32L32 (saída do VPU cedrus) gravados em sequência num arquivo.

Uso: analisa-nv12-32l32.py ARQUIVO LARGURA ALTURA [saida.ppm]

Para cada quadro: conta, por posição de linha dentro do macrobloco (luma 0-15, croma 0-7),
quantas linhas de 16 bytes estão inteiramente zeradas. Os "riscos verdes" de 28/11 aparecem como
linhas 12-15 (luma) e 4-7 (croma) zeradas em todo macrobloco: as escritas atrasadas do deblocking.
Opcional: grava o 1º quadro desladrilhado como PPM (para ver a imagem).
"""
import sys

def main():
    arq, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    ppm = sys.argv[4] if len(sys.argv) > 4 else None
    tx = (w + 31) // 32
    ty = (h + 31) // 32
    tyuv = (ty + 1) // 2
    tam_y = tx * ty * 1024
    tam_q = tam_y + tx * tyuv * 1024
    dados = open(arq, 'rb').read()
    nq = len(dados) // tam_q
    print(f"{arq}: {len(dados)} bytes, {w}x{h}, ladrilhos {tx}x{ty} (UV {tx}x{tyuv}), {tam_q} bytes/quadro, {nq} quadros")
    if nq == 0:
        return 1

    def byte(plano, x, y):          # endereço do byte (x,y) num plano ladrilhado
        return plano + ((y // 32) * tx + (x // 32)) * 1024 + (y % 32) * 32 + (x % 32)

    total_ruim = 0
    for q in range(nq):
        base = q * tam_q
        zl = [0] * 16
        zc = [0] * 8
        nmb = 0
        for my in range(h // 16):
            for mx in range(w // 16):
                nmb += 1
                for r in range(16):
                    a = byte(base, mx * 16, my * 16 + r)
                    if not any(dados[a:a + 16]):
                        zl[r] += 1
                for r in range(8):
                    a = byte(base + tam_y, mx * 16, my * 8 + r)
                    if not any(dados[a:a + 16]):
                        zc[r] += 1
        ruim = sum(zl[12:16]) + sum(zc[4:8])
        total_ruim += ruim
        print(f"  quadro {q}: {nmb} macroblocos; linhas zeradas por posição no MB  luma={zl}  croma={zc}")
    # Uma cena escura pode ter linhas Y=0 legítimas; o defeito é o padrão "só 12-15/4-7 em quase todo MB".
    print("RESULTADO:", "riscos verdes PRESENTES (escritas do deblocking perdidas)" if total_ruim > nq * 10 else "sem o padrão de riscos verdes")

    if ppm:
        base = 0
        out = bytearray()
        for y in range(h):
            for x in range(w):
                Y = dados[byte(base, x, y)]
                ux = (x // 2) * 2
                U = dados[byte(base + tam_y, ux, y // 2)]
                V = dados[byte(base + tam_y, ux + 1, y // 2)]
                c = 1.1643 * (Y - 16)
                u, v = U - 128, V - 128
                for val in (c + 1.5958 * v, c - 0.39173 * u - 0.8129 * v, c + 2.017 * u):
                    out.append(max(0, min(255, int(val))))
        with open(ppm, 'wb') as f:
            f.write(f"P6 {w} {h} 255\n".encode() + out)
        print("imagem:", ppm)
    return 0

if __name__ == '__main__':
    sys.exit(main())
