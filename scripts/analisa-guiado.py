#!/usr/bin/env python3
"""Analisa logs/touch/guiadoNN.txt (t0 na 1ª linha; depois 'tempo X|Y|S valor').
Janelas de 5 s: SE, SD, ID, IE, centro, solto. Mostra por janela: amostras, slots
distintos, mediana e dispersão de X/Y do slot 0."""
import sys, statistics as st
f = sys.argv[1]; L = open(f).read().split("\n")
t0 = float(L[0]); nomes = ["sup.esq", "sup.dir", "inf.dir", "inf.esq", "centro", "solto"]
jan = {i: {"x": [], "y": [], "slots": set(), "n": 0} for i in range(6)}
slot = 0; x = None
for l in L[1:]:
    p = l.split()
    if len(p) != 3: continue
    t, k, v = float(p[0]), p[1], int(p[2]); i = int((t - t0) // 5)
    if not 0 <= i < 6: continue
    if k == "S": slot = v; continue
    jan[i]["slots"].add(slot); jan[i]["n"] += 1
    if slot == 0: jan[i]["x" if k == "X" else "y"].append(v)
print(f"{'posição':9} {'eventos':>7} {'slots':>5}   mediana(X,Y)    desvio(X,Y)")
for i in range(6):
    j = jan[i]; xs, ys = j["x"], j["y"]
    if xs and ys:
        print(f"{nomes[i]:9} {j['n']:7d} {len(j['slots']):5d}   ({st.median(xs):4.0f},{st.median(ys):4.0f})   ({st.pstdev(xs):5.0f},{st.pstdev(ys):5.0f})")
    else:
        print(f"{nomes[i]:9} {j['n']:7d} {len(j['slots']):5d}   -")
