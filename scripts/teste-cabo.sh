#!/bin/bash
# teste-cabo.sh (23/12) — teste automático da rede pelo cabo USB (gadget g_cdc: console ACM + CDC-ECM) com o Wi-Fi de reserva.
#   C1 notebook com 192.168.7.1 (perfil "brisa-cabo" do NetworkManager)   C2 ip-tablet.sh escolhe o cabo
#   C3 ssh-tablet.sh entra pelo cabo                                       C4 tablet: usb0 192.168.7.2/30, rota padrão no wlan0
#   C5 Wi-Fi funcionando junto (SSH pelo Wi-Fi e o NAS alcançável)        C6/C7 velocidade + CPU do tablet: cabo x Wi-Fi
#   C8 sem cabo (usb0 derrubado no tablet por 45 s) cai para o Wi-Fi sem travar   C9 console ttyACM0 responde
#   C10 cabo de volta: ip-tablet.sh volta a escolher o cabo
# Relatório: logs/teste-cabo-AAAAMMDD-HHMM.txt (PASSOU/FALHOU por passo). Não grava nada no tablet (só /tmp).
cd "$(dirname "$0")/.." || exit 1
R=logs/teste-cabo-$(date +%Y%m%d-%H%M).txt; : > "$R"
ok=0; n=0
p() { n=$((n+1)); if [ "$2" = 0 ]; then ok=$((ok+1)); echo "PASSOU $1 ${3:-}" | tee -a "$R"; else echo "FALHOU $1 ${3:-}" | tee -a "$R"; fi; }
info() { echo "       $*" | tee -a "$R"; }
S() { timeout "${2:-30}" scripts/ssh-tablet.sh "$1"; }
W() { TABLET_VIA=wifi timeout "${2:-30}" scripts/ssh-tablet.sh "$1"; }
rm -f /tmp/brisa-cabo-falhou

ip -4 -o addr show | grep -q ' 192\.168\.7\.1/'; p C1 $? "($(ip -4 -o addr show | awk '/192\.168\.7\.1\//{print $2}'))"
[ "$(scripts/ip-tablet.sh)" = 192.168.7.2 ]; p C2 $?
t0=$(date +%s%N); c=$(S 'echo $SSH_CLIENT' 15); t1=$(date +%s%N)
case "$c" in 192.168.7.1\ *) r=0 ;; *) r=1 ;; esac; p C3 $r "(SSH_CLIENT=$c; $(( (t1-t0)/1000000 )) ms)"
e=$(S 'ip -4 -o addr show usb0; ip route | grep "^default"' 15); info "$e"
echo "$e" | grep -q '192\.168\.7\.2/30' && echo "$e" | grep -q 'default.*wlan0'; p C4 $?
W 'wget -q -T 8 -O /dev/null http://192.168.10.30:8088/loja.lista' 20; p C5 $? "(SSH pelo Wi-Fi + NAS pela Wi-Fi do tablet)"

# velocidade: curl no tablet (até 60 s), CPU do tablet pelo delta de /proc/stat durante a transferência
MEDE='read l < /proc/stat; set -- $l; a=$(($2+$3+$4+$6+$7+$8)); t=$((a+$5))
s=$(curl -s -o /dev/null --max-time 60 -w "%{size_download} %{speed_download}" "$U")
read l < /proc/stat; set -- $l; b=$(($2+$3+$4+$6+$7+$8)); u=$((b+$5)); echo "$s $(( (b-a)*100/(u-t) ))"'
ARQ=$(sed -n 's/^arquivo=//p' loja/sistema/manifesto.txt)
TMPD=$(mktemp -d); cp "loja/sistema/$ARQ" "$TMPD/x.bin"   # serve de disco local: mede o cabo, não o CIFS do notebook
timeout 200 python3 -m http.server 48089 --bind 192.168.7.1 --directory "$TMPD" >/dev/null 2>&1 & HP=$!; sleep 1
m=$(S "U=http://192.168.7.1:48089/x.bin; $MEDE" 90); kill $HP 2>/dev/null; rm -rf "$TMPD"
set -- $m; [ "${1:-0}" -gt 1000000 ]; p C6 $? "(cabo: $(awk -v b="${1:-0}" -v s="${2:-0}" 'BEGIN{printf "%.1f MB em %.2f MB/s", b/1e6, s/1e6}'), CPU do tablet ${3:-?}%)"
m=$(W "U=http://192.168.10.30:8088/sistema/$ARQ; $MEDE" 90)
set -- $m; [ "${1:-0}" -gt 100000 ]; p C7 $? "(Wi-Fi/NAS: $(awk -v b="${1:-0}" -v s="${2:-0}" 'BEGIN{printf "%.1f MB em %.2f MB/s", b/1e6, s/1e6}'), CPU do tablet ${3:-?}%)"

# sem cabo: derruba o usb0 do tablet por 45 s (pelo Wi-Fi; volta sozinho)
W 'setsid sh -c "ip link set usb0 down; sleep 45; ip link set usb0 up" </dev/null >/dev/null 2>&1 &' 15; sleep 2
rm -f /tmp/brisa-cabo-falhou
t0=$(date +%s%N); c=$(S 'echo $SSH_CLIENT' 30); t1=$(date +%s%N); ms=$(( (t1-t0)/1000000 ))
case "$c" in 192.168.7.1\ *) r=1 ;; "") r=1 ;; *) [ $ms -lt 15000 ] && r=0 || r=1 ;; esac; p C8 $r "(SSH_CLIENT=$c; $ms ms com o usb0 fora)"
t0=$(date +%s%N); S true 30; t1=$(date +%s%N); info "2ª chamada sem cabo (marca de 30 s): $(( (t1-t0)/1000000 )) ms"

# console: um comando pelo ttyACM0 (a resposta 42 só aparece se a conta rodou no tablet)
# (23/12: a 1ª abertura depois do boot pode cair no respawn do shell do ttyGS0 e perder a linha: uma nova tentativa)
C=$(mktemp); t=1
for t in 1 2; do timeout 20 python3 scripts/stream-cmd.py /dev/ttyACM0 "$C" 'echo BRISA_$((40+2))' BRISA_42 10 >/dev/null 2>&1
  grep -q BRISA_42 "$C" && break; sleep 3; done
grep -q BRISA_42 "$C"; p C9 $? "(console /dev/ttyACM0, tentativa $t)"; rm -f "$C"

# cabo de volta
sleep 45; rm -f /tmp/brisa-cabo-falhou; v=""
for i in 1 2 3 4 5 6; do v=$(scripts/ip-tablet.sh); [ "$v" = 192.168.7.2 ] && break; rm -f /tmp/brisa-cabo-falhou; sleep 5; done
[ "$v" = 192.168.7.2 ]; p C10 $? "(usb0 de volta)"

echo "RESULTADO: $ok/$n" | tee -a "$R"
[ $ok = $n ]
