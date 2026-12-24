#!/usr/bin/env bash
# teste-a6-tablet.sh [backup|sobre|tudo] (23/12/2026) — rodada no TABLET do Brisa Backup 3.0 (backup-nas-teste) e do
# Sobre 3.0 com a aba Testes (sobre-teste, A6), ao vivo de /tmp/brisa-a6 (Fluxo 1: nada em /usr nem na NAND; os dados
# do teste ficam em /tmp/<app>-teste). Binários de scripts/a6-compila-arm.sh (toolchain do Buildroot, no servidor).
# Roda sob a trava /tmp/tablet-teste.lock com prazo, em segundo plano (sobrevive a queda do SSH); traz relatórios e
# capturas para logs/teste-a6-tablet-AAAAMMDD-HHMM/. Base: teste-notas-tarefas-tablet.sh.
main() {
set -e
QUAL=${1:-tudo}; APPS="backup-nas sobre"; [ "$QUAL" = backup ] && APPS=backup-nas; [ "$QUAL" = sobre ] && APPS=sobre
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; SSH="$PROJ/scripts/ssh-tablet.sh"; PKG="$PROJ/buildroot-ext/package"
"$PROJ/scripts/a6-compila-arm.sh" > /dev/null
T=$(mktemp -d); cp "$PROJ"/logs/a6-arm/* $T/
mkdir -p $T/idiomas/en; cp "$PKG/comum/idiomas/en.txt" $T/idiomas/en/comum.txt
cp "$PKG/sobre/idiomas/en.txt" $T/idiomas/en/sobre.txt; cp "$PKG/backup-nas/idiomas/en.txt" $T/idiomas/en/backup-nas.txt
( cd $T && tar cf a6.tar backup-nas backup-nas-motor backup-nas-teste sobre sobre-gpu sobre-teste idiomas )
ss() { local i; for i in 1 2 3 4 5 6; do timeout 60 "$SSH" -o ServerAliveInterval=10 -o ServerAliveCountMax=3 "$@" && return 0; sleep 10; done; return 1; }
m=$(md5sum < $T/a6.tar | cut -d' ' -f1)
for i in 1 2 3 4 5; do
  ss 'rm -rf /tmp/brisa-a6; mkdir -p /tmp/brisa-a6; cat > /tmp/brisa-a6/b.tar' < $T/a6.tar
  [ "$(ss 'md5sum < /tmp/brisa-a6/b.tar' | cut -d' ' -f1)" = "$m" ] && break
  echo "cópia não confere (md5), de novo"
done
rm -rf $T
D=/tmp/brisa-a6
ENVS="DISPLAY=:0 ESTACAO_IDIOMAS=$D/idiomas BACKUP_BIN=$D/backup-nas BACKUP_MOTOR=$D/backup-nas-motor SOBRE_BIN=$D/sobre SOBRE_GPU_BIN=$D/sobre-gpu"
CMD="cd $D && tar xf b.tar && rm -f b.tar; chmod +x $D/*; for a in $APPS; do echo \"== \$a \$(date +%T)\"; $ENVS timeout 900 $D/\$a-teste; done; echo FIM"
ss "[ -f /tmp/brisa-a6.pid ] && kill -0 \$(cat /tmp/brisa-a6.pid) 2>/dev/null && { echo 'já está rodando'; exit 1; }; setsid nohup flock /tmp/tablet-teste.lock timeout 2400 sh -c '$CMD' > /tmp/brisa-a6.out 2>&1 < /dev/null 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- & echo \$! > /tmp/brisa-a6.pid; echo iniciado"
while sleep 20; do
  timeout 60 "$SSH" 'kill -0 $(cat /tmp/brisa-a6.pid) 2>/dev/null && echo roda || echo fim' > "$PROJ/logs/.a6-estado" 2>/dev/null || continue
  grep -q fim "$PROJ/logs/.a6-estado" && break
done
L="$PROJ/logs/teste-a6-tablet-$(date +%Y%m%d-%H%M)"; mkdir -p "$L"
LST="brisa-a6.out"; for a in $APPS; do LST="$LST $a-teste.txt $a-teste/*.png"; done
for i in 1 2 3 4 5 6; do
  ss "cd /tmp && tar cf /tmp/brisa-a6-rel.tar $LST 2>/dev/null; md5sum < /tmp/brisa-a6-rel.tar" > "$L/.md5" || continue
  ss 'cat /tmp/brisa-a6-rel.tar' > "$L/r.tar" || continue
  [ "$(md5sum < "$L/r.tar" | cut -d' ' -f1)" = "$(cut -d' ' -f1 < "$L/.md5")" ] && break
done
tar xf "$L/r.tar" -C "$L" && rm -f "$L/r.tar" "$L/.md5"
echo "== quem segura /tmp/tablet-teste.lock:"; ss 'for d in /proc/[0-9]*; do ls -l $d/fd 2>/dev/null | grep -q tablet-teste.lock && echo "${d#/proc/} $(cat $d/comm)"; done; echo fim' || true
for a in $APPS; do echo "== $a"; grep -E "FALHOU|PULADO|RESUMO" "$L/$a-teste.txt" || true; done
echo "relatórios: $L"
}
main "$@"; exit
