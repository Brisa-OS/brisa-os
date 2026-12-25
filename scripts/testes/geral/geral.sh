#!/bin/bash
# geral.sh — teste geral do sistema inteiro (24/12/2026), parte do notebook: espera a regressão A (regressao-tablet.sh, já
# lançada no tablet) terminar e roda, em sequência, cada um dentro da trava do tablet:
#   texto-apps com os binários da imagem · casca-toque (USA_IMAGEM=1) · f3-sobmedida (imagem) · lancador-teste ·
#   interface-teste · retro-teste · teste-usb.sh (notebook no cabo) · capturas reais · repouso. Logs em logs/geral-2016/.
set -u
P="$(cd "$(dirname "$0")/../../.." && pwd)"; T="$P/scripts/ssh-tablet.sh"; G="$P/scripts/testes/geral"; L="$P/logs/geral-2016"; mkdir -p "$L"
log() { echo "[$(date +%H:%M:%S)] $*" | tee -a "$L/geral.log"; }
gpu() { "$T" 'dmesg | grep -cE "lima.*(job timeout|page fault)"' 2>/dev/null | tail -1; }
reinicia_se_gpu() {
  if [ "$(gpu)" != 0 ]; then
    log "GPU lima com erro: salvo o dmesg e reinicio o tablet"; mkdir -p "$P/logs/travamentos"
    "$T" 'dmesg | tail -200' > "$P/logs/travamentos/geral-2016-$(date +%H%M).txt"; "$T" 'reboot' ; sleep 90
    until "$T" 'true' 2>/dev/null; do sleep 10; done; sleep 40
  fi
}
until "$T" 'test -f /tmp/geral/FIM' 2>/dev/null; do sleep 30; done
"$T" 'cat /tmp/geral/resumo.tsv' > "$L/regressao-a.tsv"; "$T" 'cd /tmp/geral && tar cf - *.txt *.out *.conf-diff 2>/dev/null' | (mkdir -p "$L/a" && tar -C "$L/a" -xf -)
log "regressão A: $(wc -l < "$L/regressao-a.tsv") testes"
reinicia_se_gpu
log "texto-apps (imagem)"; timeout 1200 "$G/texto-apps-imagem.sh" > "$L/texto-apps-imagem.out" 2>&1; reinicia_se_gpu
log "casca-toque (imagem)"; USA_IMAGEM=1 timeout 1200 "$P/scripts/testes/casca-toque/casca-toque-tablet.sh" > "$L/casca-toque.out" 2>&1
cp -r "$P/logs/teste-casca-toque-tablet" "$L/casca-toque" 2>/dev/null; reinicia_se_gpu
log "f3-sobmedida (imagem)"; timeout 1700 "$G/f3-sobmedida-imagem.sh" > "$L/f3-sobmedida.out" 2>&1; reinicia_se_gpu
"$T" 'mkdir -p /tmp/geral-b; cat > /tmp/geral-b/b.sh' < "$G/geral-b-tablet.sh"
log "lancador-teste"; "$T" 'rm -f /tmp/geral-b/resumo.txt; flock /tmp/tablet-teste.lock timeout 700 sh /tmp/geral-b/b.sh /tmp/geral-b lancador 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- </dev/null >/tmp/geral-b/b1.out 2>&1; cat /tmp/geral-b/resumo.txt' >> "$L/b.txt"; reinicia_se_gpu
for t in interface-teste retro-teste; do
  log "$t"; "$T" "flock /tmp/tablet-teste.lock timeout 1500 sh -c 'DISPLAY=:0 $t' 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- </dev/null >/tmp/geral-b/$t.out 2>&1; md5sum /mnt/sd/estacao.conf; grep RESUMO /tmp/$t.txt | tail -1"  >> "$L/b.txt"
  "$T" "cat /tmp/$t.txt" > "$L/$t.txt" 2>/dev/null; "$T" "cat /tmp/sobmedida-teste.txt" > "$L/sobmedida-teste-via-interface.txt" 2>/dev/null; reinicia_se_gpu
done
log "teste-usb.sh"; timeout 1200 "$P/scripts/teste-usb.sh" > "$L/teste-usb.out" 2>&1; reinicia_se_gpu
log "capturas e repouso"; "$T" 'rm -rf /tmp/geral-b/cap; flock /tmp/tablet-teste.lock timeout 2400 sh /tmp/geral-b/b.sh /tmp/geral-b capturas repouso 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- </dev/null >/tmp/geral-b/b2.out 2>&1; cat /tmp/geral-b/resumo.txt' >> "$L/b.txt"
rm -rf "$L/cap"; mkdir -p "$L/cap"; "$T" 'cd /tmp/geral-b/cap && tar cf - .' | tar -C "$L/cap" -xf -
"$T" 'md5sum /mnt/sd/estacao.conf; sed -n "s/^interface=//p;s/^usb_padrao=//p" /mnt/sd/estacao.conf; VOLUME_SEM_AVISO=1 volume 25 >/dev/null 2>&1; echo volume 25' >> "$L/b.txt"
log "fim"
