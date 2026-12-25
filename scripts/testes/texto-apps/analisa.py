#!/usr/bin/env python3
"""analisa.py — relatório do texto-apps (F6, docs/36 §8.6). Lê os EST_TEXTO_LOG de out/<árvore>/<combinação>/<app>-<tela>.log.
  analisa.py OUT            → tabela app × (f80/f140 × paisagem/retrato) com PASSOU / PASSOU* / FALHOU e o custo
  analisa.py --compara OUT  → fonte 100 (paisagem e retrato) antes × novo, pixel a pixel
Regras (as mesmas do texto-teste das Configurações, mais o piso):
  - fora: caixa de texto além da largura da janela (x < -1 ou x + w > W + 1);
  - sobre: duas caixas se sobrepondo mais de 2 px nas duas direções;
  - miúdo: o est_texto antigo encolheu o texto abaixo do piso (0,85 × o tamanho, ≥ 9 px) — o est_rotulo abrevia/"…";
  - "…" e abreviação são aceitos (PASSOU*).
Saída também em OUT/relatorio-<árvore>.txt e capturas marcadas em OUT/<árvore>/<comb>/<app>-<tela>-marcado.png."""
import os, sys, re, glob, collections
COMBS = ["f80-paisagem", "f140-paisagem", "f80-retrato", "f140-retrato"]
LARG = {"paisagem": 800, "retrato": 480}

def le(lg):
    cx = []
    for l in open(lg, encoding="utf-8", errors="replace"):
        m = re.match(r"t (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) (\d) (\d) ([\d.]+) ([\d.]+) (.*)", l.rstrip("\n"))
        if m:
            x, y, w, h = map(float, m.group(1, 2, 3, 4))
            cx.append(dict(x=x, y=y, w=w, h=h, cortou=int(m.group(5)), abr=int(m.group(6)), tam=float(m.group(7)), piso=float(m.group(8)), s=m.group(9)))
    return cx

def sobre(a, b):
    ox = min(a["x"] + a["w"], b["x"] + b["w"]) - max(a["x"], b["x"])
    oy = min(a["y"] + a["h"], b["y"] + b["h"]) - max(a["y"], b["y"])
    return min(ox, oy) if ox > 2 and oy > 2 else 0

AQ = os.path.dirname(os.path.abspath(__file__))
def conhecidos(app):
    """apps/<app>.conhecido: "regra|regex do texto|motivo" (regra = fora, sobre ou miudo). Casou = "conhecido" (PASSOU*)."""
    L = []; p = f"{AQ}/apps/{app}.conhecido"
    if os.path.exists(p):
        for l in open(p, encoding="utf-8"):
            l = l.strip()
            if l and not l.startswith("#") and l.count("|") >= 2:
                rg, resto = l.split("|", 1); rx, mot = resto.rsplit("|", 1)   # o regex pode ter "|"; o motivo não
                try: L.append((rg.strip(), re.compile(rx), mot.strip()))
                except re.error as e: print(f"AVISO: {p}: regex ruim ({e})", file=sys.stderr)
    return L
def eh_conh(K, regra, *txts):
    return any(rg == regra and any(rx.search(t) for t in txts) for rg, rx, _ in K)

def avalia(lg, W, K=()):
    cx = []; cam = 0
    for b in le(lg):   # "⧉camada" = o app abriu um painel opaco por cima: o que veio antes não conta contra o que vem depois
        if b["s"] == "⧉camada": cam += 1; continue
        b["cam"] = cam; cx.append(b)
    ruim = set(); det = []; n = collections.Counter()
    # o mesmo texto desenhado 2x no mesmo lugar (sombra, relevo) não é sobreposição
    for i, a in enumerate(cx):
        if (a["x"] < -1 or a["x"] + a["w"] > W + 1) and eh_conh(K, "fora", a["s"]): n["conh"] += 1
        elif a["x"] < -1 or a["x"] + a["w"] > W + 1: n["fora"] += 1; ruim.add(i); det.append(f"fora«{a['s'][:28]}»")
        if a["cortou"]:
            if a["s"].endswith("…"): n["retic"] += 1
            elif eh_conh(K, "miudo", a["s"]): n["conh"] += 1
            else: n["miudo"] += 1; ruim.add(i); det.append(f"miúdo«{a['s'][:28]}» {a['tam']:.1f}<{a['piso']:.1f}")
        if a["abr"]: n["abrev"] += 1
        for j in range(i + 1, len(cx)):
            b = cx[j]
            if a["cam"] != b["cam"]: continue
            if a["s"] == b["s"] and abs(a["x"] - b["x"]) < 3 and abs(a["y"] - b["y"]) < 3: continue
            if sobre(a, b) > 0 and eh_conh(K, "sobre", a["s"], b["s"]): n["conh"] += 1
            elif sobre(a, b) > 0: n["sobre"] += 1; ruim |= {i, j}; det.append(f"sobre«{a['s'][:18]}»×«{b['s'][:18]}»")
    n["textos"] = len(cx)
    return n, det, ruim, cx

def marca(png, saida, cx, ruim):
    try:
        import cairo
    except ImportError:
        try:
            from PIL import Image, ImageDraw
        except ImportError:
            return
        im = Image.open(png).convert("RGB"); dr = ImageDraw.Draw(im)
        for i in ruim:
            c = cx[i]; dr.rectangle([c["x"] - 1, c["y"] - 1, c["x"] + max(c["w"], 4) + 1, c["y"] + c["h"] + 1], outline=(255, 0, 0), width=2)
        im.save(saida); return
    s = cairo.ImageSurface.create_from_png(png); c = cairo.Context(s); c.set_source_rgba(1, 0, 0, .9); c.set_line_width(2)
    for i in ruim:
        b = cx[i]; c.rectangle(b["x"] - 1, b["y"] - 1, max(b["w"], 4) + 2, b["h"] + 2); c.stroke()
    s.write_to_png(saida)

def relatorio(O, arv):
    base = f"{O}/{arv}"
    if not os.path.isdir(f"{base}/f80-paisagem"): return None
    apps = collections.OrderedDict()
    for lg in sorted(glob.glob(f"{base}/f80-paisagem/*.log")):
        app = os.path.basename(lg)[:-4].rsplit("-", 1)[0]; apps.setdefault(app, None)
    tempos = collections.defaultdict(list)
    if os.path.exists(f"{O}/tempos.txt"):
        for l in open(f"{O}/tempos.txt"):
            p = l.split()
            if len(p) == 5 and p[1].startswith("padrao"): tempos[(p[0], p[2])].append(int(p[4]))
    linhas = []; tot = collections.Counter(); detalhes = []
    for app in apps:
        res = []; K = conhecidos(app)
        for cb in COMBS:
            W = LARG[cb.split("-")[1]]; st = "PASSOU"; nn = collections.Counter(); dd = []
            logs = sorted(glob.glob(f"{base}/{cb}/{app}-*.log"))
            logs = [l for l in logs if os.path.basename(l)[:-4].rsplit("-", 1)[0] == app]
            if not logs: res.append("—"); continue
            for lg in logs:
                n, det, ruim, cx = avalia(lg, W, K); nn += n
                if det: dd.append(f"{os.path.basename(lg)[:-4]}: " + " ".join(det[:6]) + (f" (+{len(det) - 6})" if len(det) > 6 else ""))
                png = lg[:-4] + ".png"
                if ruim and os.path.exists(png): marca(png, lg[:-4] + "-marcado.png", cx, ruim)
                if n["textos"] == 0: dd.append(f"{os.path.basename(lg)[:-4]}: nenhum texto registrado (prévia falhou?)")
            if nn["fora"] or nn["sobre"] or nn["miudo"] or nn["textos"] == 0: st = "FALHOU"
            elif nn["retic"] or nn["abrev"] or nn["conh"]: st = "PASSOU*"
            tot[st] += 1; res.append(st)
            for x in dd: detalhes.append(f"  {cb:14s} {x}")
        ta = tempos.get(("antes", app)); tn = tempos.get(("novo", app))
        custo = (f"{sum(ta)/len(ta):.0f}→{sum(tn)/len(tn):.0f} ms" if ta and tn else f"{sum(tn)/len(tn):.0f} ms" if tn else "")
        linhas.append((app, res, custo))
    out = [f"texto-apps ({arv}) — fonte 80/140 × paisagem 800×418 / retrato 480×738; PASSOU* = com reticências, abreviação ou caso conhecido (aceitos)"]
    out.append(f"{'app':14s} " + " ".join(f"{c:14s}" for c in COMBS) + " custo da prévia (antes→novo)")
    for app, res, custo in linhas: out.append(f"{app:14s} " + " ".join(f"{r:14s}" for r in res) + " " + custo)
    n = sum(tot.values())
    out.append(f"\nRESUMO {arv}: {tot['PASSOU'] + tot['PASSOU*']}/{n} combinações passaram ({100.0 * (tot['PASSOU'] + tot['PASSOU*']) / max(n, 1):.0f}%); "
               f"{tot['PASSOU*']} com reticências/abreviação; {tot['FALHOU']} falharam; apps {len(linhas)}")
    kk = [(app, rg, mot) for app in apps for rg, _, mot in conhecidos(app)]
    if kk: out.append("\nConhecidos (apps/<app>.conhecido; contam como PASSOU*):"); out += [f"  {a:14s} {rg:6s} {m}" for a, rg, m in kk]
    if detalhes: out.append("\nDetalhes:"); out += detalhes
    txt = "\n".join(out); open(f"{O}/relatorio-{arv}.txt", "w").write(txt + "\n"); return txt

def compara(O):
    from PIL import Image, ImageChops
    tot = ok = 0; ruins = []
    for cb in ("padrao-paisagem", "padrao-retrato"):
        for a in sorted(glob.glob(f"{O}/antes/{cb}/*.png")):
            if a.endswith("-marcado.png"): continue
            b = a.replace("/antes/", "/novo/"); tot += 1
            if not os.path.exists(b): ruins.append(f"{cb}/{os.path.basename(a)}: falta no novo"); continue
            A, B = Image.open(a).convert("RGB"), Image.open(b).convert("RGB")
            if A.size != B.size: ruins.append(f"{cb}/{os.path.basename(a)}: tamanho {A.size} × {B.size}"); continue
            dif = ImageChops.difference(A, B); bb = dif.getbbox()
            if bb is None: ok += 1; continue
            npx = sum(1 for p in dif.convert("L").getdata() if p)
            ruins.append(f"{cb}/{os.path.basename(a)}: {npx} pixels diferentes em {bb}")
    print(f"fonte 100, antes × novo: {ok}/{tot} prévias idênticas")
    for r in ruins: print("  DIFERENTE:", r)

if __name__ == "__main__":
    if sys.argv[1] == "--compara": compara(sys.argv[2]); sys.exit(0)
    O = sys.argv[1]
    for arv in ("antes", "novo"):
        t = relatorio(O, arv)
        if t: print(t + "\n")
