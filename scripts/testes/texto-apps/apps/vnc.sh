# vnc (F6b, 24/12): Brisa VNC (cliente) — formulário com recentes, formulário com erro, barra da sessão (sem libvncclient)
TELAS="form erro barra"
fixture_app() {
  mkdir -p $X/vnc/.estacao
  printf '192.168.0.20:1\nservidor-de-arquivos-do-escritorio.casa.lan:5901\n192.168.21.30\n' > $X/vnc/.estacao/vnc-enderecos
}
previa_app() { HOME=$X/vnc VNC_TELA=$tl VNC_PNG=$p VNC_W=$W VNC_H=$H "$B/vnc"; }
