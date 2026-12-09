#!/bin/sh
# 16-nas-backup.sh — RODAR NO NAS (openmediavault), como root:
#   sh 16-nas-backup.sh /caminho/da/pasta/de/backups
# Cria no site nginx "loja-a13" (porta 8088, o mesmo da loja) a pasta /backup/ com ESCRITA
# (WebDAV: PUT) protegida por senha. O tablet envia com "backup enviar" (curl -T).
# - A pasta de backups deve ficar FORA da pasta do projeto (tem PSK do Wi-Fi e arquivos pessoais;
#   o projeto vai para o GitHub). Ex.: /srv/<disco>/Backups/tablet-ainol
# - Usuário: "tablet"; a senha é digitada aqui (não fica no projeto). No tablet, a mesma senha vai
#   no "Configurar backup" (fica só no cartão SD, /mnt/sd/backup.conf).
# - Não mexe no painel do OMV nem no FortiGate (a porta 8088 já é liberada para o tablet).
set -e
DEST="$1"
[ -n "$DEST" ] || { echo "uso: sh $0 /caminho/da/pasta/de/backups"; exit 1; }
[ "$(id -u)" = 0 ] || { echo "rode como root"; exit 1; }
SITE=""
for f in /etc/nginx/sites-enabled/loja-a13 /etc/nginx/sites-enabled/loja-a13.conf /etc/nginx/conf.d/loja-a13.conf; do
  [ -f "$f" ] && SITE=$(readlink -f "$f") && break
done
[ -n "$SITE" ] || { echo "não achei o site loja-a13 do nginx"; ls /etc/nginx/sites-enabled/; exit 1; }
echo "Site: $SITE"
nginx -V 2>&1 | grep -q http_dav_module || { echo "este nginx não tem o módulo WebDAV (http_dav_module)"; exit 1; }
if grep -q 'location /backup/' "$SITE"; then echo "o site já tem /backup/ — nada a fazer"; exit 0; fi

mkdir -p "$DEST"; chown www-data:www-data "$DEST"; chmod 700 "$DEST"
SENHAS=/etc/nginx/loja-a13-backup.htpasswd
printf "Senha para o usuário 'tablet': "; stty -echo; read -r S1; stty echo; echo
printf "Repita: "; stty -echo; read -r S2; stty echo; echo
[ -n "$S1" ] && [ "$S1" = "$S2" ] || { echo "senhas vazias ou diferentes"; exit 1; }
printf 'tablet:%s\n' "$(printf '%s' "$S1" | openssl passwd -apr1 -stdin)" > $SENHAS
S1=""; S2=""
chown root:www-data $SENHAS; chmod 640 $SENHAS

cp "$SITE" "$SITE.antes-backup.$(date +%Y%m%d%H%M)"
# acrescenta o location antes da última "}" do server
python3 - "$SITE" "$DEST" "$SENHAS" <<'EOF'
import sys
site, dest, senhas = sys.argv[1:]
s = open(site).read()
bloco = '''
    # backup do tablet (16-nas-backup.sh): escrita por WebDAV, com senha
    location /backup/ {
        alias %s/;
        autoindex on;
        dav_methods PUT DELETE MKCOL;
        create_full_put_path on;
        dav_access user:rw;
        client_max_body_size 1024m;
        auth_basic "Backup do tablet";
        auth_basic_user_file %s;
    }
''' % (dest.rstrip('/'), senhas)
i = s.rstrip().rfind('}')
open(site, 'w').write(s[:i] + bloco + s[i:])
EOF
if nginx -t; then systemctl reload nginx; echo "OK: http://<NAS>:8088/backup/ pronto (usuário tablet)"
else echo "configuração inválida: voltando a anterior"; cp "$(ls -t "$SITE".antes-backup.* | head -1)" "$SITE"; nginx -t && systemctl reload nginx; exit 1; fi
