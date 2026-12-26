#!/usr/bin/env bash
# teste-usb.sh (24/12, A14 "modos de conexão USB") — teste automático com o NOTEBOOK do outro lado do cabo.
# Segura a trava de testes do tablet durante tudo (as trocas de modo derrubam a rede do cabo, que o 18 e outros testes
# usam) e fala com o tablet pelo Wi-Fi. Ao sair (mesmo com erro), o tablet volta para "rede".
#   U1 carga: só o ACM no lsusb (bcdDevice 1.10), console responde        U2 sem a rede do cabo, o ssh-tablet.sh cai no Wi-Fi
#   U3 arquivos: MTP no lsusb (1.20), armazenamentos Tablet e Cartão       U4 copiar um arquivo por MTP e trazer de volta (sha256)
#   U5 console no modo arquivos                                            U6 hid: teclado e mouse no /proc/bus/input (1.40)
#   U7 Caps Lock pelo HID acende e apaga o LED do notebook (ida e volta)   U8 texto pelo HID numa janela de teste (com foco)
#   U9 touchpad: movimento e clique na janela de teste                     U10 rede: ECM (1.30), SSH pelo cabo, ip-tablet.sh = cabo
#   U11 usb-teste no tablet (modos, app, aviso) ≥ 90%                       U12 fim: rede + console
#   U13 (25/12) estacao.conf do tablet igual ao do começo (md5) e usb_padrao devolvido; o trap devolve mesmo com erro
# Uso: scripts/teste-usb.sh [TABLET_PATH=/tmp/usb para testar binários avulsos]
# Relatório: logs/teste-usb-AAAAMMDD-HHMM.txt
cd "$(dirname "$0")/.." || exit 1
R=logs/teste-usb-$(date +%Y%m%d-%H%M).txt; : > "$R"
ok=0; n=0
p() { n=$((n+1)); if [ "$2" = 0 ]; then ok=$((ok+1)); echo "PASSOU $1 ${3:-}" | tee -a "$R"; else echo "FALHOU $1 ${3:-}" | tee -a "$R"; fi; }
info() { echo "       $*" | tee -a "$R"; }
PFX=${TABLET_PATH:+export PATH=$TABLET_PATH:\$PATH; }
W() { TABLET_VIA=wifi timeout "${2:-40}" scripts/ssh-tablet.sh "$PFX$1"; }
lsu() { lsusb -v -d 0525:a4a7 2>/dev/null; }
bcd() { lsu | sed -n 's/^ *bcdDevice *//p' | head -1; }
classes() { lsu | sed -n 's/^ *bInterfaceClass *\([0-9]*\).*/\1/p' | sort -un | tr '\n' ' '; }
espera_bcd() { for i in $(seq 1 30); do [ "$(bcd)" = "$1" ] && return 0; sleep 0.5; done; return 1; }
console() {
  local C; C=$(mktemp); local t
  for t in 1 2 3; do [ -e /dev/ttyACM0 ] && timeout 20 python3 scripts/stream-cmd.py /dev/ttyACM0 "$C" 'echo BRISA_$((40+2))' BRISA_42 10 >/dev/null 2>&1
    grep -q BRISA_42 "$C" && break; sleep 3; done
  grep -q BRISA_42 "$C"; local r=$?; rm -f "$C"; return $r
}
echo "teste-usb $(date '+%d/%m %H:%M') ${TABLET_PATH:+(binários de $TABLET_PATH)}" | tee -a "$R"

# 24/12: com a tela apagada o Wi-Fi cochila (wifi economia: estado=dormindo) e o teste, que troca o cabo de modo, ficava
# sem caminho nenhum. Pelo cabo (ainda em "rede"): acende a tela e espera o Wi-Fi; a inibição vem com a trava abaixo.
if ! W 'true' 10 >/dev/null 2>&1; then
  TABLET_VIA=cabo timeout 20 scripts/ssh-tablet.sh 'p=$(cat /tmp/standby-tela.pid 2>/dev/null); [ -n "$p" ] && kill -USR2 $p; inibe-tela ligar $$; sleep 1; wifi tela acesa >/dev/null 2>&1; sleep 25' >/dev/null 2>&1 &
  for i in $(seq 1 45); do W 'true' 5 >/dev/null 2>&1 && break; sleep 2; done
  W 'true' 10 >/dev/null 2>&1 || { echo "Wi-Fi do tablet fora do ar (o teste troca o modo do cabo e precisa dele)" | tee -a "$R"; exit 2; }
  info "Wi-Fi acordado pelo cabo"
fi

SEGID=$$   # 24/12: marca própria desta rodada (com um nome só, duas rodadas juntas viam a marca uma da outra e não se esperavam)
# trava de testes do tablet, segurada por um processo lá (prazo 15 min); ao soltar, ele volta o cabo para "rede"
W "rm -f /tmp/usb-teste.segura.$SEGID; setsid sh -c 'exec 3>&- 4>&- 5>&- 6>&- 7>&- 9>&-; timeout 900 flock /tmp/tablet-teste.lock sh -c \"echo \\\$\\\$ > /tmp/usb-teste.segura.$SEGID; n=0; while [ -e /tmp/usb-teste.segura.$SEGID ] && [ \\\$n -lt 900 ]; do sleep 1; n=\\\$((n+1)); done\"; ${PFX}usb-modo rede' </dev/null >/dev/null 2>&1 &" 15
for i in $(seq 1 120); do W "test -s /tmp/usb-teste.segura.$SEGID" 15 && break; sleep 5; done
W "test -s /tmp/usb-teste.segura.$SEGID" 15 || { echo "trava de testes do tablet ocupada há 10 min" | tee -a "$R"; exit 2; }
# 25/12 (usb_padrao virou "carga" sozinho): o conf do tablet como estava no começo (md5 e usb_padrao), devolvido no fim
C0=$(W 'md5sum < /mnt/sd/estacao.conf | cut -c1-32; usb-modo padrao' 15 | tr '\n' ' '); set -- $C0; MD0=$1; PAD0=${2:-rede}
info "conf do tablet no começo: md5 $MD0, usb_padrao=$PAD0"
devolve_conf() { [ -n "$MD0" ] && W "[ \"\$(usb-modo padrao)\" = $PAD0 ] || usb-modo padrao $PAD0" 15; }
solta() { devolve_conf; W "rm -f /tmp/usb-teste.segura.$SEGID" 15; }
trap solta EXIT
W "inibe-tela ligar \$(cat /tmp/usb-teste.segura.$SEGID)" 15   # tela acesa (e o Wi-Fi sem cochilar) enquanto a trava durar
info "build $(W 'cat /etc/estacao-build; uname -v' 15 | tr '\n' ' ')"

# ---- carga
W 'usb-modo carga' 20 >/dev/null; espera_bcd 1.10; b=$(bcd); c=$(classes)
[ "$b" = 1.10 ] && [ "$c" = "2 10 " ]; p U1a $? "(carga: bcdDevice $b, classes $c)"
console; p U1b $? "(console /dev/ttyACM0 no modo carga)"
rm -f /tmp/brisa-cabo-falhou; ip=$(scripts/ip-tablet.sh); m=$(timeout 30 scripts/ssh-tablet.sh 'cat /tmp/usb-modo' 2>/dev/null)
[ "$ip" != 192.168.7.2 ] && [ "$m" = carga ]; p U2 $? "(ip-tablet.sh → $ip, ssh-tablet.sh respondeu \"$m\")"

# ---- arquivos (MTP)
W 'usb-modo arquivos' 30 >/dev/null; espera_bcd 1.20; b=$(bcd)
lsu | grep -q "iInterface.*MTP"; r=$?; [ "$b" = 1.20 ] && [ $r = 0 ]; p U3a $? "(arquivos: bcdDevice $b, interface MTP)"
sleep 3
L=$(timeout 40 python3 scripts/usb-mtp.py lista 2>&1); info "$(echo "$L" | grep armazenamento | tr '\n' ';')"
echo "$L" | grep -q " Tablet " && echo "$L" | grep -q " Cartão "; p U3b $? "(libmtp: armazenamentos Tablet e Cartão)"
F=/tmp/usb-mtp-teste-$$.bin; head -c $((4 * 1024 * 1024)) /dev/urandom > $F; S0=$(sha256sum $F | cut -d' ' -f1)
t0=$(date +%s.%N); E=$(timeout 120 python3 scripts/usb-mtp.py envia $F "Cartão/Downloads" 2>&1); t1=$(date +%s.%N)
S1=$(echo "$E" | sed -n 's/^trazido //p'); S2=$(W "sha256sum /mnt/cartao/Downloads/${F##*/} | cut -d' ' -f1" 30)
seg=$(echo "$t1 - $t0" | bc); vel=$(echo "scale=2; 8 / $seg" | bc 2>/dev/null)
[ "$S1" = "$S0" ] && [ "$S2" = "$S0" ]; p U4 $? "(4 MB ida e volta por MTP em ${seg%.*} s ≈ ${vel} MB/s; no tablet ${S2:0:12}, de volta ${S1:0:12}, original ${S0:0:12})"
W "rm -f /mnt/cartao/Downloads/${F##*/}" 15; rm -f $F
gio mount -li 2>/dev/null | grep -q "activation_root=mtp://Brisa"; info "gio (gerenciador de arquivos): volume MTP $( [ $? = 0 ] && echo visível || echo 'não visível')"
console; p U5 $? "(console no modo arquivos)"

# ---- hid
W 'usb-modo hid' 20 >/dev/null; espera_bcd 1.40; sleep 2; b=$(bcd)
grep -q 'Name="Brisa Brisa OS (tablet) Keyboard"' /proc/bus/input/devices && grep -q 'Name="Brisa Brisa OS (tablet) Mouse"' /proc/bus/input/devices
p U6 $? "(hid: bcdDevice $b, teclado e mouse no notebook)"
IN=$(awk '/Name="Brisa Brisa OS \(tablet\) Keyboard"/{k=1} k&&/^S: Sysfs=/{sub(/.*\/input\//,""); print; exit}' /proc/bus/input/devices)
LED=/sys/class/leds/$IN::capslock/brightness; l0=$(cat $LED 2>/dev/null)
W 'touchpad-pc --tecla capslock' 15; sleep 1; l1=$(cat $LED 2>/dev/null)
W 'touchpad-pc --tecla capslock' 15; sleep 1; l2=$(cat $LED 2>/dev/null)
[ -n "$l0" ] && [ "$l1" != "$l0" ] && [ "$l2" = "$l0" ]; p U7 $? "(LED Caps Lock do notebook $l0 → $l1 → $l2, $IN)"
J=/tmp/usb-janela-$$.txt; DISPLAY=${DISPLAY:-:1} python3 scripts/usb-janela-teste.py $J 60 >/dev/null 2>&1 & JP=$!
for i in $(seq 1 20); do grep -q '^pronto' $J 2>/dev/null && break; sleep 0.5; done
if grep -q '^pronto' $J 2>/dev/null; then
  TXT='Brisa hid 123 /?ç áãê'
  W "touchpad-pc --texto '$TXT'" 30; sleep 1
  got=$(sed -n "s/^texto //p" $J)
  [ "$got" = "'$TXT'" ]; p U8 $? "(digitado no notebook: $got)"
  W 'touchpad-pc --move 60 0; touchpad-pc --move 60 0; touchpad-pc --move 0 40; touchpad-pc --clique' 30; sleep 1
  set -- $(sed -n 's/^mov //p' $J); cl=$(sed -n 's/^clique //p' $J)
  [ "${1:-0}" -gt 20 ] && [ "${2:-0}" -gt 5 ] && [ "$cl" = 1 ]; p U9 $? "(ponteiro Δ=${1:-?},${2:-?} px, cliques: ${cl:-nenhum})"
  W 'touchpad-pc --tecla F12' 15
else
  p U8 1 "(janela de teste sem foco: nada foi digitado, para não cair em outra janela)"; p U9 1 "(sem foco)"
fi
kill $JP 2>/dev/null; rm -f $J

# ---- rede
W 'usb-modo rede' 20 >/dev/null; espera_bcd 1.30; b=$(bcd)
for i in $(seq 1 30); do ping -c1 -W1 -q 192.168.7.2 >/dev/null 2>&1 && break; sleep 1; done
rm -f /tmp/brisa-cabo-falhou; ip=$(scripts/ip-tablet.sh); c=$(timeout 20 scripts/ssh-tablet.sh 'echo $SSH_CLIENT' 2>/dev/null)
[ "$b" = 1.30 ] && [ "$ip" = 192.168.7.2 ] && case "$c" in 192.168.7.1\ *) true ;; *) false ;; esac; p U10 $? "(rede: bcdDevice $b, ip-tablet.sh → $ip, SSH_CLIENT=$c)"

# ---- testes do próprio tablet (modos, app, aviso)
W 'usb-teste tudo > /tmp/usb-teste.out 2>&1' 400 >/dev/null
T=$(W 'cat /tmp/usb-teste.txt' 20); echo "$T" | sed 's/^/       tablet: /' | tee -a "$R" >/dev/null
pc=$(echo "$T" | sed -n 's/^RESULTADO .*(\([0-9]*\)%)/\1/p')
[ "${pc:-0}" -ge 90 ]; p U11 $? "(usb-teste no tablet: $(echo "$T" | grep ^RESULTADO))"

# ---- fim
W 'usb-modo rede' 20 >/dev/null; espera_bcd 1.30
console; r=$?; [ $r = 0 ] && [ "$(W 'cat /tmp/usb-modo' 15)" = rede ]; p U12 $? "(fim em rede, console ok)"
C1=$(W 'md5sum < /mnt/sd/estacao.conf | cut -c1-32; usb-modo padrao' 15 | tr '\n' ' '); set -- $C1
[ "$1" = "$MD0" ] && [ "${2:-}" = "$PAD0" ]; p U13 $? "(conf do tablet: md5 $MD0 → $1, usb_padrao $PAD0 → ${2:-?})"
echo "RESULTADO $ok/$n ($((ok * 100 / n))%)" | tee -a "$R"
