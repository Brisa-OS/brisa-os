#!/usr/bin/env python3
"""usb-janela-teste.py (24/12, A14): janela de teste no notebook para o modo "Teclado e touchpad" do tablet.
Abre uma janela grande (Xwayland, DISPLAY), espera o FOCO (só então grava "pronto" no arquivo de estado: sem foco o
texto iria para outra janela do Alan, então o teste não manda nada) e registra o que chega: texto, cliques, roda e
movimento do ponteiro. Fecha sozinha depois de PRAZO s ou ao receber F12 (o tablet manda no fim).
  usb-janela-teste.py ESTADO [PRAZO]
ESTADO: linhas "pronto", "foco 0/1", "texto <repr>", "clique N", "roda N", "mov dx dy" (soma desde o pronto).
"""
import sys, time, tkinter as tk

est = sys.argv[1]; prazo = float(sys.argv[2]) if len(sys.argv) > 2 else 60
r = tk.Tk(); r.title("Brisa: teste do teclado e touchpad pelo cabo (não digite aqui)")
r.geometry("%dx%d+0+0" % (r.winfo_screenwidth(), r.winfo_screenheight()))
r.attributes("-fullscreen", True)
txt = []; ev = {"foco": 0, "clique": [], "roda": 0, "x0": None, "y0": None, "x": 0, "y": 0}
lbl = tk.Label(r, text="Teste do tablet (Brisa A14): aguarde, a janela fecha sozinha.", font=("DejaVu Sans", 20))
lbl.pack(expand=True, fill="both")
def grava(extra=""):
    with open(est, "w") as f:
        if ev["foco"]: f.write("pronto\n")
        f.write("foco %d\ntexto %r\nclique %s\nroda %d\nmov %d %d\n%s" % (ev["foco"], "".join(txt),
                ",".join(map(str, ev["clique"])), ev["roda"], ev["x"], ev["y"], extra))
def tecla(e):
    if e.keysym == "F12": grava("fim\n"); r.after(100, r.destroy); return
    if e.keysym == "Return": txt.append("\n")
    elif e.char and e.char.isprintable(): txt.append(e.char)
    grava()
def foco(v):
    ev["foco"] = v; grava()
def mov(e):
    if not ev["foco"]: return
    if ev["x0"] is None: ev["x0"], ev["y0"] = e.x_root, e.y_root
    ev["x"], ev["y"] = e.x_root - ev["x0"], e.y_root - ev["y0"]; grava()
def clique(e): ev["clique"].append(e.num); grava()
def roda(e):
    ev["roda"] += 1 if e.num == 4 else -1; grava()
r.bind("<Key>", tecla); r.bind("<FocusIn>", lambda e: foco(1)); r.bind("<FocusOut>", lambda e: foco(0))
r.bind("<Motion>", mov); r.bind("<Button-1>", clique); r.bind("<Button-3>", clique)
r.bind("<Button-4>", roda); r.bind("<Button-5>", roda)
r.after(int(prazo * 1000), r.destroy); r.after(300, lambda: (r.focus_force(), grava()))
grava(); r.mainloop()
