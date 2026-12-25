#!/bin/sh
# $1 = TARGET_DIR
set -e
BOARD="$(dirname "$0")"
install -D -m 0644 "$BOARD/extlinux.conf" "$1/boot/extlinux/extlinux.conf"
# candidatos do touch: espelha o overlay (o Buildroot não remove arquivos antigos do target)
rsync -a --delete "$BOARD/rootfs_overlay/lib/firmware/silead/cand/" "$1/lib/firmware/silead/cand/"
# firmware padrão do touch (link criado aqui porque o NAS não suporta symlink)
ln -sfn cand/16-hero-q8-v2.6-A13_gslX680-GSL1680E_FW.fw "$1/lib/firmware/silead/gsl1680-ainol-novo7.fw"
# só UM getty no console USB (linha antiga minha sobrava no target) e sem o S40xorg do
# Buildroot (sobe um X sem gerenciador = tela preta; a sessão é o S99estacao)
sed -i '/ttyGS0::respawn:\/sbin\/getty -n -l \/bin\/sh -L ttyGS0 115200/d' "$1/etc/inittab"
rm -f "$1/etc/init.d/S40xorg"
# 23/12: o S38usbrede (só num build de teste) virou S01usb + usb-modo; o Buildroot não tira do target o que saiu do overlay
rm -f "$1/etc/init.d/S38usbrede"
# lançador: só os apps de verdade (tira os .desktop internos dos applets do Matchbox)
rm -f "$1"/usr/share/applications/mb-applet-*.desktop "$1"/usr/share/applications/mb-show-desktop.desktop "$1"/usr/share/applications/mb-launcher-term.desktop
[ -f "$1/usr/share/applications/htop.desktop" ] && sed -i 's|^Exec=.*|Exec=xterm -fa DejaVuSansMono -fs 11 -e htop|; s|^Name=.*|Name=Monitor (htop)|' "$1/usr/share/applications/htop.desktop"
# SSH (autorizado pelo Alan em 24/11/2026): chave pública do PC dele; dropbear exige permissões restritas
chmod 700 "$1/root/.ssh" 2>/dev/null; chmod 600 "$1/root/.ssh/authorized_keys" 2>/dev/null
# SEM o wpa_supplicant.conf padrão do Buildroot: ele conecta em QUALQUER rede aberta, e a
# associação do MT7601 (TX a 20-30 dBm) trava a placa (24/11/2026). O Wi-Fi só sobe com config
# explícita (gravada no microSD ou enviada pelo console).
rm -f "$1/etc/wpa_supplicant.conf"
# ALFA 0.2: fora o matchbox-keyboard antigo (o pacote saiu do defconfig, mas os arquivos ficavam
# no target) e o applet de teclado do painel. O teclado é o xvkbd, pelo botão flutuante "Teclado".
rm -f "$1/usr/bin/matchbox-keyboard" "$1/usr/bin/mb-applet-kbd-wrapper.sh" "$1/usr/share/pixmaps/matchbox-keyboard.png"
rm -rf "$1/usr/share/matchbox-keyboard" "$1/usr/lib/libmatchbox-keyboard"*
rm -f "$1/usr/share/applications/inputmethods/matchbox-keyboard.desktop"
# ALFA 0.7: calculadora própria substitui o xcalc (o pacote saiu da loja; arquivos velhos ficavam no target)
rm -f "$1/usr/bin/xcalc" "$1/usr/share/X11/app-defaults/XCalc" "$1/usr/share/X11/app-defaults/XCalc-color"
# botões flutuantes saíram da tela inicial (o botoes-tela continua para a barra da Música)
# 24/12 (docs/34 §13): o Xlib não aceitava o LANG=C.UTF-8 ("Locale not supported by C library or Xlib", no IceWM):
# a limpeza de idiomas do Buildroot (BR2_ENABLE_LOCALE_WHITELIST="C en_US") apaga /usr/share/X11/locale/en_US.UTF-8 e o
# locale.alias, e o IceWM caía no locale C: todo título com acento era cortado no 1º acento ("Código QR" → "C",
# "Relógio" → "Rel"). Só o mapa do UTF-8 (XLC_LOCALE + XI18N_OBJS, ~4 KB; sem a tabela Compose de 450 KB).
XL="$1/usr/share/X11/locale"; XS=$(ls -d "$BUILD_DIR"/xlib_libX11-[0-9]*/nls/en_US.UTF-8 2>/dev/null | head -1)
if [ -d "$XL" ] && [ -n "$XS" ]; then
  mkdir -p "$XL/en_US.UTF-8"; install -m 0644 "$XS/XLC_LOCALE" "$XS/XI18N_OBJS" "$XL/en_US.UTF-8/"
  printf 'C/XLC_LOCALE: C\nen_US.UTF-8/XLC_LOCALE: en_US.UTF-8\nen_US.UTF-8/XLC_LOCALE: C.UTF-8\n' > "$XL/locale.dir"
  printf 'C.UTF-8: en_US.UTF-8\nC.utf8: en_US.UTF-8\nen_US.utf8: en_US.UTF-8\n' > "$XL/locale.alias"
fi
# identidade do build para a atualização pela rede (29/11): id do build e kernel exigido (o sistema só
# é aceito por um tablet com o mesmo kernel; kernel novo ainda vai pelo cabo)
date +%Y%m%d-%H%M > "$1/etc/estacao-build"
U=$(ls "$BUILD_DIR"/linux-*/include/generated/utsversion.h 2>/dev/null | head -1)
[ -n "$U" ] && sed -n 's/^#define UTS_VERSION "\(.*\)"/\1/p' "$U" > "$1/etc/estacao-kernel"
# kernel pela rede (19/12, docs/20): o seletor de boot viaja dentro do sistema; "atualiza-sistema seletor" o instala
install -D -m 0755 "$BOARD/seletor/init" "$1/usr/lib/estacao/seletor-init"
# idiomas (15/12, docs/19-idiomas.md): função de shell e catálogos comuns da Brisa Base (package/comum);
# cada app instala o próprio catálogo no .mk (/usr/share/estacao/idiomas/<código>/<app>.txt)
COMUM="$BOARD/../../package/comum"
install -D -m 0644 "$COMUM/idioma.sh" "$1/usr/lib/estacao/idioma.sh"
for f in "$COMUM"/idiomas/*.txt; do
  [ -f "$f" ] && install -D -m 0644 "$f" "$1/usr/share/estacao/idiomas/$(basename "$f" .txt)/comum.txt"
done
# 24/12 (docs/36 §8.4): abreviações por idioma para o est_rotulo (package/comum/curtos/<código>.txt)
for f in "$COMUM"/curtos/*.txt; do
  [ -f "$f" ] && install -D -m 0644 "$f" "$1/usr/share/estacao/idiomas/$(basename "$f" .txt)/curtos.txt"
done
