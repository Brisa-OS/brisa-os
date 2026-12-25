# vpn (F6, fork C): 0 = campos preenchidos + mensagem longa; 1 = editando (usuário); 2 = certificado próprio.
TELAS="0 1 2"
previa_app() { VPN_TELA=$tl VPN_PNG=$p VPN_W=$W VPN_H=$H "$B/vpn"; }
