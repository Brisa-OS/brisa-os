#!/usr/bin/env python3
"""Grava passivamente o que chega do console USB da placa (com horário), até a porta sumir."""
import os, sys, time, select, termios
dev, out = sys.argv[1], sys.argv[2]
fd = os.open(dev, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
# MODO RAW, SEM ECO: com eco, o que a placa manda volta para o shell dela como "digitado"
# e vira laço infinito (CPU 100% no tablet, 24/11/2026)
a = termios.tcgetattr(fd); a[0] = 0; a[1] = 0; a[3] = 0
a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
termios.tcsetattr(fd, termios.TCSANOW, a)
f = open(out, "a"); f.write(f"\n=== início {time.strftime('%F %T')}\n"); f.flush(); ult = time.time()
while True:
    try:
        r, _, _ = select.select([fd], [], [], 60)
        if r:
            d = os.read(fd, 4096)
            if not d: raise OSError("EOF")
            f.write(time.strftime("%T ") + d.decode(errors="replace")); f.flush(); ult = time.time()
        else:
            f.write(time.strftime("%T ") + f"(silêncio há {int(time.time()-ult)} s)\n"); f.flush()
    except OSError as e:
        f.write(time.strftime("%T ") + f"### PORTA PERDIDA: {e}\n"); f.flush(); break
