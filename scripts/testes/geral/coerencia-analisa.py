#!/usr/bin/env python3
"""coerencia-analisa.py — relatório automático de coerência visual (teste geral, 24/12/2026).
  coerencia-analisa.py OUT DESTINO_PNG
Lê, para cada combinação OUT/<comb>/ e tela <nome>: <nome>.png, <nome>.coer (shim: textos com família/tamanho/cor,
preenchimentos, cantos, ícones), <nome>.zon (alvos de toque) e <nome>.log|.txt (EST_TEXTO_LOG). As cores do tema de cada
combinação vêm do paleta-dump (OUT/<comb>/paleta.txt). Tipos de problema:
  cor      texto ou área grande (≥ 1500 px²) com cor fora do tema (T, relevo, preto/branco; sombras pretas com alfa)
  familia  texto com família diferente da configurada (Mono é aceito)
  tamanho  texto que não acompanha a fonte configurada (80/140 contra 100, mesma tela, mesmo texto)
  cabecalho altura do cabeçalho (faixa do topo na cor da barra) diferente da mais comum entre os apps
  raio     raio dominante dos cantos diferente do mais comum
  alvo     alvo de toque < 36 px; < 56 px na faixa física de baixo
  texto    fora da janela, sobreposto, encolhido abaixo do piso (regras do texto-apps; "…" e abreviação aceitos)
  icone    ícone pedido e não achado
  idioma   pt e en misturados na mesma tela
Saída: relatório (stdout), OUT/coerencia-detalhes.txt, OUT/coerencia.tsv e folhas de contato em DESTINO_PNG."""
import os, sys, re, glob, collections, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "texto-apps"))
import analisa as TA

O, DEST = sys.argv[1], sys.argv[2]
os.makedirs(DEST, exist_ok=True)
COMBS = ["p100", "r100", "p80", "r80", "p140", "r140", "pcond", "pen", "ren", "pclaro", "pclassica", "pretro"]
FONTE = {"p80": 80, "r80": 80, "p140": 140, "r140": 140}
IDENT = {  # cores de identidade de propósito (ícones das seções das Configurações, ícones vetoriais dos apps)
    "2d6cdf", "3fa34d", "e0a32e", "c2410c", "0f8b8d", "d94f8a", "16a394", "b45309", "e07a2e", "5b7894"}
FIXTURE = re.compile(r"Natal|feijão|Maria Aparecida|Prima da Joana|Comprar presentes|operadora|orçamento|Ideias|Tablet: dock|"
                     r"Atualização do sistema disponível|um nome de arquivo|praia|João|Casa e família|Lista de compras|Pinhais|Paraná|"
                     r"São Paulo|Curitiba|Brasil|exemplo\.com|\.txt|\.jpg|\.pdf|\.epub|\.mp3|\.ogg|/|Música|Previsão do tempo|Uma canção|"
                     r"Lembrar de comprar|Laranjeiras|Bairro|Botâni|Reunião|Memórias Póstumas|Mônica|Projeto DOOM|Cientistas|Governo|programa|"
                     r"espécie|Tablet antigo|economia estimad|públicas|painéis|pve2|Monitor de recursos|20261224|na conta de luz|"
                     r"Configurações$|I2C|Dólar|Peso argentino|Português|Brasília|Text looks like")
PT_RX = re.compile(r"[ãõçÃÕÇáéíóúâêôÁÉÍÓÚÂÊÔ]|\b(de|para|com|não|Abrir|Fechar|Salvar|Cancelar|Voltar|Toque|Nenhum|Nenhuma|"
                   r"Configurações|Ajustes|Novo|Nova|Buscar|Apagar|Editar|Sair|Ligar|Desligar|Carregando|Erro|Sem|Hoje|Ontem)\b")
EN_RX = re.compile(r"\b(Settings|Cancel|Save|Open|Close|Back|Loading|Error|Search|Delete|Edit|Done|Next|Play|Pause|Name|"
                   r"Password|Connect|Disconnect|Update|Install|None|Yes|Today|Yesterday|New|Remove|Add|Show|Hide|Start|Stop|Empty|"
                   r"Refresh|Retry|Tap|Hold|Options|About|Help|Exit|Quit|Off|On)\b")
EN_OK = re.compile(r"Wi-Fi|VPN|NAS|USB|YouTube|Brisa|SSH|VNC|QR|HTTP|PIN|MTP|DOOM|Heroes|Monitor|NetBox|Proxmox|Linux|Fortinet|OK")

def hexrgb(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def perto(a, pal, tol=10):
    ra = hexrgb(a); return any(sum(abs(x - y) for x, y in zip(ra, hexrgb(p))) <= tol for p in pal)

def le_paleta(comb):
    p = {}
    for l in open(f"{O}/{comb}/paleta.txt"):
        if "=" in l: k, v = l.strip().split("=", 1); p[k] = v
    p["cores"] = set(p["cores"].split(",")) | {"000000", "ffffff"}
    p["barra"] = p["cores"] and open(f"{O}/{comb}/paleta.txt").read().split("cores=")[1].split(",")[6]
    return p

def le_coer(arq):
    T, R, A, I = [], [], [], []
    if not os.path.exists(arq): return T, R, A, I
    for l in open(arq, encoding="utf-8", errors="replace"):
        l = l.rstrip("\n"); k = l[:1]
        try:
            if k == "T":
                _, fam, tam, cor, alfa, x, y, s = l.split(" ", 7); T.append(dict(fam=fam, tam=float(tam), cor=cor, a=float(alfa), x=float(x), y=float(y), s=s))
            elif k == "R":
                _, cor, a, x, y, w, h = l.split(" "); R.append(dict(cor=cor, a=float(a), x=float(x), y=float(y), w=float(w), h=float(h)))
            elif k == "A": A.append(round(float(l.split()[1])))
            elif k == "I": _, st, f = l.split(" ", 2); I.append((st, f))
        except ValueError: pass
    return T, R, A, I

def le_zon(arq):
    Z = []
    if os.path.exists(arq):
        for l in open(arq):
            p = l.split()
            if len(p) == 6: Z.append(tuple(float(v) for v in p[1:5]) + (int(p[5]),))
    return Z

def telas(comb):
    return sorted(os.path.basename(p)[:-4] for p in glob.glob(f"{O}/{comb}/*.png") if not p.endswith("-marcado.png"))
def app_de(n):
    if n.startswith(("configuracoes-", "menu-", "casca-", "cortina-")): return n
    return n.rsplit("-", 1)[0]

PROB = collections.defaultdict(list)   # tipo -> [(comb, tela, detalhe)]
def anota(tipo, comb, tela, det): PROB[tipo].append((comb, tela, det))

dims = {}
cab = collections.defaultdict(dict)   # comb -> tela -> altura
raios = collections.defaultdict(collections.Counter)  # app -> Counter (p100)
sizes = {}   # (comb, tela) -> {texto: tam}
for comb in COMBS:
    if not os.path.isdir(f"{O}/{comb}"): continue
    pal = le_paleta(comb); face = pal["face"].replace(" ", "_")
    W, H = (800, 418) if comb[0] == "p" else (480, 738)
    for t in telas(comb):
        app = app_de(t)
        try:
            from PIL import Image
            W, H = Image.open(f"{O}/{comb}/{t}.png").size
        except Exception: pass
        dims[(comb, t)] = (W, H)
        T, R, A, I = le_coer(f"{O}/{comb}/{t}.coer")
        # cores
        ruins = collections.Counter()
        for x in T:
            if x["cor"] != "pat" and not perto(x["cor"], pal["cores"]) and x["cor"] not in IDENT: ruins[("texto", x["cor"], x["s"][:24])] += 1
        for r in R:
            if r["cor"] == "pat" or r["w"] * r["h"] < 1500 or r["w"] >= W * 3: continue
            if r["cor"] == "000000" or r["a"] < 0.5: continue
            if not perto(r["cor"], pal["cores"]) and r["cor"] not in IDENT: ruins[("área", r["cor"], f"{r['w']:.0f}x{r['h']:.0f}")] += 1
        for (k, c, ex), n in ruins.items(): anota("cor", comb, t, f"{k} #{c} «{ex}» ×{n}")
        # família
        fams = collections.Counter(x["fam"] for x in T if "Mono" not in x["fam"] and x["fam"] != face and x["fam"] != "?")
        for f, n in fams.items(): anota("familia", comb, t, f"{f} ×{n} (configurada: {face})")
        # tamanhos (para comparar entre combinações)
        d = {}
        for x in T:
            if not FIXTURE.search(x["s"]) and len(x["s"]) > 2: d.setdefault(x["s"], x["tam"])
        sizes[(comb, t)] = d
        # cabeçalho: faixa no topo, largura toda, na cor da barra
        hb = None
        for r in R:
            if r["y"] <= 1 and r["x"] <= 1 and r["w"] >= W - 2 and 30 <= r["h"] <= 140 and r["a"] >= 0.99 and r["cor"] == pal["barra"].lstrip("#"):
                hb = r["h"]; break
        if hb: cab[comb][t] = hb
        if comb == "p100": raios[app].update(a for a in A if 3 <= a <= 40)
        # alvos
        port = comb[0] == "r"; ruimz = collections.Counter()
        for (x, y, w, h, i) in le_zon(f"{O}/{comb}/{t}.zon"):
            if w <= 0 or h <= 0 or w > W * 1.5 or h > H * 1.5: continue
            w += 12; h += 12; x -= 6; y -= 6
            faixa = (x + w / 2 > W - 160) if port else (y + h / 2 > H - 160)
            perp = w if port else h
            if min(w, h) < 36: ruimz[f"<36 ({w:.0f}x{h:.0f})"] += 1
            elif faixa and perp < 56: ruimz[f"<56 na faixa ({w:.0f}x{h:.0f})"] += 1
        for k, n in ruimz.items(): anota("alvo", comb, t, f"{k} ×{n}")
        # texto (regras do texto-apps)
        lg = f"{O}/{comb}/{t}.log" if os.path.exists(f"{O}/{comb}/{t}.log") else f"{O}/{comb}/{t}.txt"
        if os.path.exists(lg):
            n, det, ruim, cx = TA.avalia(lg, W, TA.conhecidos(app))
            if t.startswith("cortina-"):   # a cortina é um painel opaco sobre a casca: o que é da casca por baixo não conta
                fundo = {b["s"] for b in TA.le(lg.replace("cortina-", "casca-"))} if os.path.exists(lg.replace("cortina-", "casca-")) else set()
                det = [x for x in det if not (x.startswith("sobre") and any(f"«{f[:18]}»" in x for f in fundo))]
            for dd in det: anota("texto", comb, t, dd)
            if ruim: TA.marca(f"{O}/{comb}/{t}.png", f"{O}/{comb}/{t}-marcado.png", cx, ruim)
        # ícones
        for st, f in set(I):
            if st == "FALTA": anota("icone", comb, t, f)
        # idioma
        txts = [x["s"] for x in T if not FIXTURE.search(x["s"])]
        if comb in ("pen", "ren"):
            pt = sorted({s for s in txts if PT_RX.search(s)})
            if pt: anota("idioma", comb, t, "pt na tela em inglês: " + " | ".join(s[:30] for s in pt[:6]) + (f" (+{len(pt) - 6})" if len(pt) > 6 else ""))
        else:
            en = sorted({s for s in txts if EN_RX.search(EN_OK.sub("", s)) and not PT_RX.search(s)})
            if en: anota("idioma", comb, t, "en na tela em português: " + " | ".join(s[:30] for s in en[:6]))

# tamanho: o mesmo texto em 80/140 deve escalar (± 6%) em relação ao 100 da mesma orientação (números grandes: decisão F6)
for comb, f in FONTE.items():
    base = "p100" if comb[0] == "p" else "r100"
    for (c, t), d in sizes.items():
        if c != comb or (base, t) not in sizes: continue
        b = sizes[(base, t)]; fixos = []
        for s, tam in d.items():
            if s in b and b[s] > 0:
                r = tam / b[s]; esp = f / 100
                if f > 100 and r < 1.02 and not re.fullmatch(r"[\d:.,%°º +−-]+[a-zA-Z°%]*", s): fixos.append(s)
                if f < 100 and r > 0.99 and False: fixos.append(s)   # abaixo de 100 as métricas ficam (decisão F2): não conta
        if fixos: anota("tamanho", comb, t, f"{len(fixos)} texto(s) não crescem a {f}%: " + " | ".join(x[:22] for x in fixos[:5]))

# cabeçalho: moda por combinação; divergentes
cab_res = {}
for comb, d in cab.items():
    apps = {}
    for t, h in d.items(): apps.setdefault(app_de(t), h)
    if not apps: continue
    moda = collections.Counter(apps.values()).most_common(1)[0][0]; cab_res[comb] = (moda, apps)
    for a, h in sorted(apps.items()):
        if abs(h - moda) > 4: anota("cabecalho", comb, a, f"{h:.0f} px (mais comum: {moda:.0f})")
# raio: moda por app; divergentes da moda geral
rmoda = {a: c.most_common(1)[0][0] for a, c in raios.items() if c}
geral = collections.Counter(rmoda.values())
comuns = {r for r, n in geral.most_common(3)}
for a, r in sorted(rmoda.items()):
    if r not in comuns: anota("raio", "p100", a, f"raio dominante {r} px (comuns: {sorted(comuns)})")

fx = collections.defaultdict(set)
for c, t, d in PROB["cor"]:
    m = re.search(r"(texto|área) #([0-9a-f]{6}) «(.*?)»", d)
    if m and c in ("p100", "pclaro"): fx[(app_de(t), m.group(1), m.group(2))].add((c, m.group(3)))
for (a, k, cor), v in sorted(fx.items()):
    if {c for c, _ in v} == {"p100", "pclaro"}: anota("cor-fixa", "p100+pclaro", a, f"{k} #{cor} «{sorted(v)[0][1]}»")
# ---- saída ----
TIPOS = ["cor", "cor-fixa", "familia", "tamanho", "cabecalho", "raio", "alvo", "texto", "icone", "idioma"]
ntelas = len(dims)
print(f"COERÊNCIA — {ntelas} prévias em {len([c for c in COMBS if os.path.isdir(f'{O}/{c}')])} combinações")
print(f"{'tipo':10} {'ocorr.':>6} {'telas':>6} {'apps':>5}")
tsv = open(f"{O}/coerencia.tsv", "w")
for tp in TIPOS:
    L = PROB[tp]; tl = {(c, t) for c, t, _ in L}; ap = {app_de(t) for _, t, _ in L}
    print(f"{tp:10} {len(L):6} {len(tl):6} {len(ap):5}")
    for c, t, d in L: tsv.write(f"{tp}\t{c}\t{t}\t{d}\n")
print("\nCabeçalho (altura mais comum por combinação):", {c: int(m) for c, (m, _) in cab_res.items()})
print("Raio dominante dos cantos (p100):", dict(sorted(geral.items())))
with open(f"{O}/coerencia-detalhes.txt", "w") as f:
    for tp in TIPOS:
        f.write(f"\n=== {tp} ({len(PROB[tp])})\n")
        por = collections.defaultdict(list)
        for c, t, d in PROB[tp]: por[(app_de(t), d)].append(c)
        for (a, d), cs in sorted(por.items()): f.write(f"{a:24} {d}  [{','.join(sorted(set(cs)))}]\n")
# resumo por app (para o relatório)
print("\nPor app (ocorrências, todas as combinações):")
pa = collections.defaultdict(collections.Counter)
for tp in TIPOS:
    for c, t, d in PROB[tp]: pa[app_de(t)][tp] += 1
for a in sorted(pa, key=lambda a: -sum(pa[a].values()))[:40]:
    print(f"  {a:24} " + " ".join(f"{k}={v}" for k, v in pa[a].most_common()))

# ---- folhas de contato ----
try:
    from PIL import Image, ImageDraw, ImageFont
    fnt = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 12)
except Exception:
    sys.exit(0)
GRUPOS = collections.OrderedDict([
    ("interfaces", lambda t: t.startswith(("casca-", "cortina-", "menu-"))),
    ("configuracoes", lambda t: t.startswith("configuracoes-")),
    ("produtividade", lambda t: app_de(t) in {"notas", "tarefas", "contatos", "calendario", "relogio", "calculadora", "conversor", "arquivos", "senhas", "copiados", "livros", "galeria", "tocador", "videos", "gravador", "teclado"}),
    ("rede-servicos", lambda t: app_de(t) in {"tempo", "radio", "noticias", "monitor", "yt", "tela", "vnc", "vnc-servidor", "heroes-remoto", "ponte", "vpn", "backup", "compartilhar", "qr", "loja"}),
    ("sistema", lambda t: app_de(t) in {"sobre", "armazenamento", "alternador", "bloqueio", "avisos", "aviso-janela", "painel", "calibrador", "usb-aviso", "camera", "pergunta"}),
])
ruins = {(c, t) for tp in TIPOS for c, t, _ in PROB[tp] if tp in ("texto", "familia", "idioma", "icone")}
for comb in COMBS:
    if not os.path.isdir(f"{O}/{comb}"): continue
    ts = telas(comb)
    for g, f in GRUPOS.items():
        sel = [t for t in ts if f(t)]
        if not sel: continue
        esc = 0.36 if comb[0] == "p" else 0.30
        ims = []
        for t in sel:
            p = f"{O}/{comb}/{t}-marcado.png" if os.path.exists(f"{O}/{comb}/{t}-marcado.png") else f"{O}/{comb}/{t}.png"
            try: im = Image.open(p).convert("RGB")
            except Exception: continue
            im = im.resize((max(1, int(im.width * esc)), max(1, int(im.height * esc))))
            ims.append((t, im))
        if not ims: continue
        cw = max(i.width for _, i in ims) + 8; chh = max(i.height for _, i in ims) + 22
        cols = 6 if comb[0] == "p" else 8; rows = (len(ims) + cols - 1) // cols
        folha = Image.new("RGB", (cols * cw + 8, rows * chh + 30), (40, 40, 40)); dr = ImageDraw.Draw(folha)
        dr.text((8, 6), f"{g} — {comb} (vermelho = texto fora/sobreposto/miúdo, família, idioma ou ícone; ver coerencia-detalhes.txt)", fill=(255, 255, 255), font=fnt)
        for k, (t, im) in enumerate(ims):
            x = 8 + (k % cols) * cw; y = 28 + (k // cols) * chh
            folha.paste(im, (x, y)); cor = (255, 90, 90) if (comb, t) in ruins else (220, 220, 220)
            dr.text((x, y + im.height + 3), t[:34], fill=cor, font=fnt)
        folha.save(f"{DEST}/{g}-{comb}.png", optimize=True)
print(f"\nFolhas de contato em {DEST}")
