#!/usr/bin/env python3
"""Envia comandos a um console serial (U-Boot "=> " ou shell "# ") e imprime as respostas.
Uso: uconsole.py /dev/ttyACM0 [--prompt '=> '] [--timeout 5] "cmd1" "cmd2" ...
     uconsole.py /dev/ttyACM0 --arquivo comandos.txt
"""
import os, sys, time, termios, select, argparse

def abre(dev):
    fd = os.open(dev, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = 0; a[1] = 0; a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL; a[3] = 0
    a[4] = a[5] = termios.B115200; a[6][termios.VMIN] = 0; a[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, a); termios.tcflush(fd, termios.TCIOFLUSH)
    return fd

def le_ate(fd, prompt, tmax):
    buf = b""; fim = time.time() + tmax
    while time.time() < fim:
        r, _, _ = select.select([fd], [], [], 0.2)
        if r:
            try: buf += os.read(fd, 4096)
            except BlockingIOError: pass
            if buf.rstrip(b" ").endswith(prompt.rstrip().encode()): break
    return buf.decode(errors="replace")

def escreve(fd, b):
    fim = time.time() + 5
    while b and time.time() < fim:
        select.select([], [fd], [], 0.5)
        try: n = os.write(fd, b); b = b[n:]
        except BlockingIOError: time.sleep(0.05)

ap = argparse.ArgumentParser(); ap.parse_args = ap.parse_intermixed_args; ap.add_argument("dev"); ap.add_argument("cmds", nargs="*")
ap.add_argument("--prompt", default="=> "); ap.add_argument("--timeout", type=float, default=5)
ap.add_argument("--arquivo")
a = ap.parse_args()
cmds = a.cmds + ([l.rstrip("\n") for l in open(a.arquivo) if l.strip() and not l.startswith("#")] if a.arquivo else [])
fd = abre(a.dev)
escreve(fd, b"\r"); print(le_ate(fd, a.prompt, 3), end="")
for c in cmds:
    escreve(fd, c.encode() + b"\r")
    print(le_ate(fd, a.prompt, a.timeout), end="", flush=True)
print()
