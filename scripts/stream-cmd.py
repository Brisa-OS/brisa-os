#!/usr/bin/env python3
"""Envia UM comando ao console e grava a saída em tempo real (sobrevive à placa morrer).
Uso: stream-cmd.py /dev/ttyACM0 saida.log 'comando' [marca_fim] [timeout_s]"""
import os, sys, time, select, termios
dev, out, cmd = sys.argv[1:4]; fim = sys.argv[4] if len(sys.argv) > 4 else "FIMTESTE"
tmax = float(sys.argv[5]) if len(sys.argv) > 5 else 600
fd = os.open(dev, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
a = termios.tcgetattr(fd); a[0] = a[1] = a[3] = 0; termios.tcsetattr(fd, termios.TCSANOW, a)
os.write(fd, cmd.encode() + b"\r")
buf = b""; t0 = time.time(); f = open(out, "ab")
while time.time() - t0 < tmax:
    try:
        r, _, _ = select.select([fd], [], [], 1)
        if r:
            d = os.read(fd, 4096); f.write(d); f.flush(); buf += d
            if fim.encode() in buf.split(cmd.encode())[-1]: break
    except OSError as e:
        f.write(f"\n### CONSOLE PERDIDO: {e}\n".encode()); break
f.close()
