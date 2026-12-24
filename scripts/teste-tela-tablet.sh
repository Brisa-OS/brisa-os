#!/usr/bin/env bash
# teste-tela-tablet.sh [fases] (23/12/2026) — rodada no TABLET do Navegador Brisa (tela 0.8: R1 campo local, R4 modo
# página, R2 modo leitura, R3 despacho), ao vivo de /tmp/brisa-tela (Fluxo 1: nada em /usr nem na NAND). Compila no
# servidor com a toolchain do Buildroot (Makefile do cliente), roda o tela-teste sob a trava /tmp/tablet-teste.lock com
# prazo, em segundo plano (sobrevive a queda do SSH), e traz relatório e capturas para logs/teste-tela-tablet-AAAAMMDD-HHMM/.
# Usa o servidor de produção (/mnt/sd/tela.conf) e as páginas de teste servidas por ele (precisa do servidor 0.8 no ar).
# fases: r1,r4,r2,r3 (padrão: todas). Base: teste-a6-tablet.sh.
main() {
set -e
FASES=${1:-r1,r4,r2,r3}
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-tela-arm; O=/srv/build/br-out-weston
ssh "$SRV" "mkdir -p $R"
rsync -a --delete "$PROJ/projetos/brisa-tela/cliente/" "$SRV:$R/cliente/"
rsync -a --delete "$PROJ/buildroot-ext/package/comum/" "$SRV:$R/comum/"
ssh "$SRV" "set -e; cd $R/cliente; export PATH=$O/host/bin:\$PATH PKG_CONFIG_SYSROOT_DIR=$O/staging PKG_CONFIG_LIBDIR=$O/staging/usr/lib/pkgconfig:$O/staging/usr/share/pkgconfig
make -s clean; make -s CC=arm-linux-gcc PKG_CONFIG=pkg-config COMUM=../comum CFLAGS='-O2 -Wno-format-truncation' 2>&1 | grep -E 'error' || true
file tela | cut -c1-60; tar cf ../tela-arm.tar tela tela-teste despacho-teste"
T=$(mktemp -d); scp -q "$SRV:$R/tela-arm.tar" $T/t.tar
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/t.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/brisa-tela; mkdir -p /tmp/brisa-tela; cat > /tmp/brisa-tela/b.tar' < $T/t.tar
  [ "$(ss 'md5sum < /tmp/brisa-tela/b.tar' | cut -d' ' -f1)" = "$m" ] && break
  echo "cópia não confere (md5), de novo"
done
rm -rf $T
D=/tmp/brisa-tela
CMD="cd $D && tar xf b.tar && rm -f b.tar; chmod +x $D/*; echo \"== despacho \$(date +%T)\"; $D/despacho-teste > /tmp/despacho-teste.txt; tail -1 /tmp/despacho-teste.txt; for p in /proc/[0-9]*; do [ \"\$(cat \$p/comm 2>/dev/null)\" = tela ] && kill \${p#/proc/}; done; sleep 1; echo \"== tela \$(date +%T)\"; DISPLAY=:0 TELA_BIN=$D/tela timeout 1500 $D/tela-teste $FASES; echo FIM"
ss "[ -f /tmp/brisa-tela.pid ] && kill -0 \$(cat /tmp/brisa-tela.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock timeout 1800 sh -c '$CMD' > /tmp/brisa-tela.out 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- & echo \$! > /tmp/brisa-tela.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/brisa-tela.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.tela-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.tela-estado" && break
done
L="$PROJ/logs/teste-tela-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/brisa-tela-rel.tar brisa-tela.out despacho-teste.txt tela-teste.txt tela-teste/*.png tela.log 2>/dev/null; md5sum < /tmp/brisa-tela-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/brisa-tela-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar" "$L/.md5"
# senha nunca no log: confere
grep -n "segredo\|teste-falso" "$L/tela.log" 2>/dev/null && echo "ATENÇÃO: segredo no log" || true
grep -E "FALHOU|PULADO|RESUMO" "$L/tela-teste.txt" "$L/despacho-teste.txt" || true
echo "relatórios: $L"
}
main "$@"; exit
