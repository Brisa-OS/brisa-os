#!/usr/bin/env python3
"""espelho-teste.py PORTA PASTA — espelho de loja de mentira para o sistema-teste.sh no PC (22/12/2026).
Serve loja.lista, icones/teste.png e pacotes/teste-<n>.tar.gz de um app "teste". GET /info/tempo responde como o Brisa Info (token "token-de-teste-22dez"). GET /troca gera um pacote com
conteúdo novo (assinatura nova), como quando a loja publica um app atualizado."""
import hashlib, http.server, io, os, sys, tarfile

PORTA, PASTA = int(sys.argv[1]), sys.argv[2]
os.makedirs(PASTA + "/pacotes", exist_ok=True); os.makedirs(PASTA + "/icones", exist_ok=True)
open(PASTA + "/icones/teste.png", "wb").write(b"\x89PNG\r\n\x1a\n")
geracao = [0]

def gera():
    n = geracao[0]
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz") as t:
        for nome, conteudo in (("usr/bin/teste-loja", b"#!/bin/sh\necho teste %d\n" % n),
                               ("usr/share/teste-loja/fundo/dado.txt", b"dado %d\n" % n)):
            i = tarfile.TarInfo("./" + nome); i.size = len(conteudo); i.mode = 0o755
            t.addfile(i, io.BytesIO(conteudo))
    dados = buf.getvalue(); arq = "teste-%d.tar.gz" % n
    open(PASTA + "/pacotes/" + arq, "wb").write(dados)
    sha = hashlib.sha256(dados).hexdigest(); ass = hashlib.sha256(b"conteudo %d" % n).hexdigest()[:16]
    linha = "\t".join(["teste", "1.%d-1" % n, "Teste", "Utilitários", str(len(dados)), "1", sha, arq,
                       "app de teste", "2026-12-22", "-", ass])
    open(PASTA + "/loja.lista", "w").write(linha + "\n")

class H(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **k): super().__init__(*a, directory=PASTA, **k)
    def log_message(self, *a): pass
    def do_GET(self):
        if self.path.startswith("/info/tempo"):   # Brisa Info de mentira (pedido de temperatura do lançador)
            if self.headers.get("X-Info-Token") != "token-de-teste-22dez":
                self.send_response(403); self.end_headers(); return
            corpo = "cidade=Cidade Teste\natualizado=%d\nagora=21\t2\t1\n" % __import__("time").time()
            self.send_response(200); self.send_header("Content-Type", "text/plain"); self.end_headers()
            self.wfile.write(corpo.encode()); return
        if self.path == "/troca":
            geracao[0] += 1; gera()
            self.send_response(200); self.end_headers(); self.wfile.write(b"ok\n"); return
        super().do_GET()

gera()
http.server.ThreadingHTTPServer(("127.0.0.1", PORTA), H).serve_forever()
