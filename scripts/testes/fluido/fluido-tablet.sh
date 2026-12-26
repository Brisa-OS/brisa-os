#!/usr/bin/env bash
# fluido-tablet.sh [variantes] — 26/12/2026: fluidez das Configurações NO TABLET (C27–C30 do config-teste), ao vivo de /tmp.
#   variantes (padrão "imagem 31 novo"): imagem = /usr/bin/configuracoes; 31 = cópia de antes da 3.2; novo = /tmp/fluido;
#   "novo-sync" = novo com CONF_PERFIL_SYNC=1 (mede a espera do X por quadro); "completo" = config-teste inteiro com o novo
#   (paisagem); "retrato" = C27–C30 + C23–C26 em retrato; "f80"/"f140" = C23–C26 + C27–C30 com a fonte 80/140.
# Trava /tmp/tablet-teste.lock, prazo, fds 3–9 fechados; o config-teste usa um conf próprio. md5 do /mnt/sd/estacao.conf
# antes e depois (devolve se mudou), interface de volta, volume 25; usb_padrao não é tocado. Logs em logs/teste-fluido-tablet/.
set -euo pipefail
VAR=${*:-imagem 31 novo}
PROJ="$(cd "$(dirname "$0")/../../.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}; R=/srv/build/brisa-fluido
T="$PROJ/scripts/ssh-tablet.sh"; L=$PROJ/logs/teste-fluido-tablet; mkdir -p "$L"
S=/tmp/fluido
[ -n "${SEM_COMPILAR:-}" ] || ssh "$SRV" "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/testes/fluido/fluido-pc.sh' arm" | tail -1
scp -q "$SRV:$R/arm.tar" "$L/arm.tar"
"$T" "rm -rf $S; mkdir -p $S; cd $S && tar xf -" < "$L/arm.tar"
cat > "$L/roda.sh" <<EOS
#!/bin/sh
export DISPLAY=:0
S=$S
if dmesg | grep -qE "lima.*(job timeout|page fault)"; then echo "GPU lima com erro: não roda"; exit 3; fi
xdotool getdisplaygeometry >/dev/null || { echo "X não responde"; exit 3; }
REAL=/mnt/sd/estacao.conf; cp \$REAL \$S/estacao.conf.antes; M0=\$(md5sum < \$REAL); I0=\$(sed -n 's/^interface=//p' \$REAL)
echo "== build \$(cat /etc/estacao-build), interface \$I0, md5 \$M0, usb_padrao=\$(sed -n 's/^usb_padrao=//p' \$REAL)"
teclado fechar >/dev/null 2>&1 || true; pkill -x configuracoes 2>/dev/null || true; sleep 1
gira() { if [ \$1 = normal ]; then xrandr -o normal; xinput set-prop silead_ts "Coordinate Transformation Matrix" 1 0 0 0 1 0 0 0 1
         else xrandr -o right; xinput set-prop silead_ts "Coordinate Transformation Matrix" 0 1 0 -1 0 1 0 0 1; fi; sleep 3; }
tiques() { awk '{print \$14+\$15}' /proc/\$1/stat 2>/dev/null || echo -1; }
forks() { awk '/^processes/ {print \$2}' /proc/stat; }
roda() {   # nome bin [env...]
  n=\$1; b=\$2; shift 2
  env "\$@" CONF_BIN=\$b timeout 1500 \$S/config-teste > \$S/\$n.out 2>&1 || true
  cp /tmp/config-teste.txt \$S/\$n.txt 2>/dev/null || true
  echo "---- \$n"; grep -E "^C[0-9]|RESUMO|^      C" \$S/\$n.txt | cut -c1-900 || true
}
repouso() {   # nome bin
  cp \$REAL \$S/rep.conf
  EST_CONF=\$S/rep.conf EST_SEM_AVISO_CASCA=1 \$2 inicio < /dev/null > /dev/null 2>&1 & p=\$!; sleep 8
  t0=\$(tiques \$p); f0=\$(forks); xp=\$(pidof X || pidof Xorg); xp=\${xp%% *}; x0=\$(tiques \$xp); sleep 30; t1=\$(tiques \$p); f1=\$(forks); x1=\$(tiques \$xp)
  echo "repouso Tela inicial \$1: app \$((t1 - t0)) tiques, X \$((x1 - x0)) tiques, forks \$((f1 - f0)) em 30 s" | tee -a \$S/repouso.txt
  kill -TERM \$p; wait \$p 2>/dev/null || true; sleep 1
}
for v in $VAR; do
  case \$v in
    imagem) roda imagem /usr/bin/configuracoes CONF_TESTE_SO_FLUIDO=1 ;;
    31) roda v31 \$S/configuracoes-31 CONF_TESTE_SO_FLUIDO=1 ;;
    novo) roda novo \$S/configuracoes CONF_TESTE_SO_FLUIDO=1 ;;
    c27) roda c27 \$S/configuracoes CONF_TESTE_SO_FLUIDO=1 CONF_TESTE_SO="\${SO:-C27 C28 C29}" ;;
    c30) rm -f \$S/ev.log; roda c30 \$S/configuracoes CONF_TESTE_SO_FLUIDO=1 CONF_TESTE_SO=C30 CONF_EVLOG=\$S/ev.log; cat \$S/ev.log | head -80 ;;
    novo-sync) roda novo-sync \$S/configuracoes CONF_TESTE_SO_FLUIDO=1 CONF_PERFIL_SYNC=1 ;;
    imagem-sync) roda imagem-sync /usr/bin/configuracoes CONF_TESTE_SO_FLUIDO=1 CONF_PERFIL_SYNC=1 ;;
    repouso) repouso imagem /usr/bin/configuracoes; repouso novo \$S/configuracoes ;;
    completo) roda completo \$S/configuracoes ;;
    so) roda so \$S/configuracoes CONF_TESTE_SO="${SO:-}" CONF_EVLOG=\$S/ev.log ;;
    so-img) roda so-img /usr/bin/configuracoes CONF_TESTE_SO="${SO:-}" ;;
    f80) roda f80 \$S/configuracoes CONF_TESTE_SO_33=1 CONF_TESTE_FONTE=80; roda f80-fl \$S/configuracoes CONF_TESTE_SO_FLUIDO=1 CONF_TESTE_FONTE=80 ;;
    f140) roda f140 \$S/configuracoes CONF_TESTE_SO_33=1 CONF_TESTE_FONTE=140; roda f140-fl \$S/configuracoes CONF_TESTE_SO_FLUIDO=1 CONF_TESTE_FONTE=140 ;;
    retrato) gira direita; EST_ROTACAO=direita roda retrato \$S/configuracoes CONF_TESTE_SO_33=1; EST_ROTACAO=direita roda retrato-fl \$S/configuracoes CONF_TESTE_SO_FLUIDO=1; gira normal ;;
  esac
done
[ "\$(xrandr 2>/dev/null | grep -c ' right (')" = 0 ] || gira normal
pkill -x configuracoes 2>/dev/null || true
M1=\$(md5sum < \$REAL)
if [ "\$M0" != "\$M1" ]; then echo "!! o conf real MUDOU: devolvo o original"; diff \$S/estacao.conf.antes \$REAL || true; cp \$S/estacao.conf.antes \$REAL; else echo "== conf real intacto (md5 igual)"; fi
[ "\$(sed -n 's/^interface=//p' \$REAL)" = "\$I0" ] || { brisa-interface trocar \$I0 >/dev/null 2>&1 || true; }
VOLUME_SEM_AVISO=1 volume 25 >/dev/null 2>&1 || true
echo "== fim: interface \$(sed -n 's/^interface=//p' \$REAL), md5 \$(md5sum < \$REAL), usb_padrao=\$(sed -n 's/^usb_padrao=//p' \$REAL)"
EOS
"$T" "cat > $S/roda.sh" < "$L/roda.sh"
TAG=$(date +%H%M)
"$T" "timeout 5400 flock /tmp/tablet-teste.lock sh $S/roda.sh 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&- < /dev/null > $S/roda.out 2>&1; cat $S/roda.out" | tee "$L/resumo-$TAG.txt"
for c in imagem v31 novo novo-sync imagem-sync completo f80 f80-fl f140 f140-fl retrato retrato-fl repouso; do "$T" "cat $S/$c.txt 2>/dev/null" > "$L/$c-$TAG.txt" || true; [ -s "$L/$c-$TAG.txt" ] || rm -f "$L/$c-$TAG.txt"; done
