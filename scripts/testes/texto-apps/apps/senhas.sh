# senhas (F6, fork C): no servidor o OpenSSL 3.0 não tem Argon2 → libargon2 (mesmo caminho KDBX_LIBARGON2 do kdbx.c).
# A prévia cria um cofre de exemplo só na memória (nada é gravado).
TELAS="0 1 2 3 4 5"
CC_EXTRA="-DKDBX_LIBARGON2 -largon2 -lcrypto -lexpat -lz"
previa_app() { SENHAS_COFRE=/tmp/fx/senhas/nao-existe.kdbx SENHAS_TELA=$tl SENHAS_PNG=$p SENHAS_W=$W SENHAS_H=$H "$B/senhas"; }
