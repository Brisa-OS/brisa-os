#!/bin/bash
# vigia-frentes.sh — premissa do Alan (20/12): nada pode ficar parado sem aviso.
#   parado > 15 min  -> ALERTA (o Claude avisa o Alan)
#   parado > 30 min  -> REINICIO: mata o processo travado, salva os logs em
#                       logs/travamentos/<data>/ para análise (docs/30-aprendizado.md)
# Vigia: (1) a trava de testes do tablet (/tmp/tablet-teste.lock) e (2) o build
# do Buildroot no notebook (~/build/ainol-a13/build.lock + logs/build-*.log).
# "Parado" = o mesmo dono da trava e nenhum sinal de progresso (arquivos de
# log/relatório em /tmp do tablet sem mudar e carga < 0,5; no build, o log sem crescer).
# Uso: scripts/vigia-frentes.sh [intervalo_s]   (rodar em segundo plano, saída = eventos)
cd "$(dirname "$0")/.." || exit 1
INT=${1:-60}; AVISO=${AVISO_MIN:-15}; REINICIA=${REINICIA_MIN:-30}
T=scripts/ssh-tablet.sh
declare -A desde avisado
agora() { date +%s; }
evento() { echo "$(date '+%H:%M') $*"; }

estado_tablet() {
  # imprime: dono_pid assinatura carga
  timeout 40 $T '
    ino=$(stat -c %i /tmp/tablet-teste.lock 2>/dev/null)
    dono=$(grep "FLOCK.*:$ino " /proc/locks 2>/dev/null | grep -v -- "->" | awk "{print \$5}" | head -1)
    ass=$(ls -l --full-time /tmp/*.log /tmp/*.txt /tmp/*.out /tmp/*.fim /tmp/jogos-teste 2>/dev/null | grep -v vigia | md5sum | cut -c1-8)
    read c _ < /proc/loadavg
    g=$(dmesg | grep -c "job timeout")
    echo "${dono:-0} $ass $c $g"' 2>/dev/null
}

salva_e_mata_tablet() {
  local dono=$1 dir=logs/travamentos/$(date +%Y%m%d-%H%M)-tablet
  mkdir -p "$dir"
  timeout 60 $T "
    echo '== dono da trava: $dono'; cat /proc/$dono/cmdline 2>/dev/null | tr '\0' ' '; echo
    echo '== processos'; ps -o pid,ppid,stat,args
    echo '== /proc/locks'; cat /proc/locks
    echo '== carga'; cat /proc/loadavg; free -m
    echo '== dmesg'; dmesg | tail -30
    for f in \$(ls -t /tmp/*.log /tmp/*.txt /tmp/*.out 2>/dev/null | head -8); do echo \"== \$f\"; tail -40 \$f; done
  " > "$dir/estado.txt" 2>&1
  # mata o dono e todos os descendentes (o fd da trava é herdado pelos filhos)
  timeout 60 $T "
    mata() { for p in \$(grep -l \"^[0-9]* ([^)]*) [A-Z] \$1 \" /proc/[0-9]*/stat 2>/dev/null | cut -d/ -f3); do mata \$p; done; kill \$1 2>/dev/null; }
    mata $dono; sleep 3
    ino=\$(stat -c %i /tmp/tablet-teste.lock)
    for p in \$(grep \"FLOCK.*:\$ino \" /proc/locks | grep -v -- '->' | awk '{print \$5}'); do kill -9 \$p; done
    echo liberado" >> "$dir/estado.txt" 2>&1
  echo "$dir"
}

estado_build() {
  local dono log
  dono=$(pgrep -f "flock .*build.lock" | head -1)
  [ -z "$dono" ] && { echo "0 - "; return; }
  log=$(ls -t logs/build-*.log 2>/dev/null | head -1)
  echo "$dono $(stat -c %Y:%s "$log" 2>/dev/null) $log"
}

evento "vigia-frentes: aviso ${AVISO} min, reinício ${REINICIA} min, a cada ${INT} s"
declare -A ultimo
while :; do
  t=$(agora)
  # --- tablet ---
  read dono ass carga gpu <<<"$(estado_tablet)"
  if [ -n "$gpu" ] && [ "$gpu" -gt "${ultimo[gpu]:-$gpu}" ]; then
    if [ -z "${avisado[gpu]}" ]; then
      # Alan (20/12): problema claro -> reiniciar sozinho, sem esperar ninguém
      dir=logs/travamentos/$(date +%Y%m%d-%H%M)-gpu; mkdir -p "$dir"
      timeout 60 $T 'dmesg | grep -B8 -m2 -E "page fault|job timeout"; ps -o pid,stat,args; cat /proc/locks' > "$dir/estado.txt" 2>&1
      timeout 30 $T 'sync; (sleep 1; reboot) >/dev/null 2>&1 &' >/dev/null 2>&1
      evento "REINICIO GPU: lima travada ($gpu job timeout) — tablet reiniciado automaticamente, logs em $dir"
      avisado[gpu]=1
    fi
  fi
  # contador caiu = tablet reiniciado: rearma o alerta
  if [ -n "$gpu" ] && [ -n "${ultimo[gpu]}" ] && [ "$gpu" -lt "${ultimo[gpu]}" ]; then unset 'avisado[gpu]'; evento "OK GPU: contador zerado (reinício)"; fi
  [ -n "$gpu" ] && ultimo[gpu]=$gpu
  if [ -n "$dono" ] && [ "$dono" != 0 ]; then
    parado=0
    if [ "$ass" = "${ultimo[tab_ass]}" ] && [ "$dono" = "${ultimo[tab_dono]}" ] && awk "BEGIN{exit !($carga < 0.5)}"; then parado=1; fi
    if [ $parado = 1 ]; then
      : "${desde[tab]:=$t}"
      min=$(( (t - ${desde[tab]}) / 60 ))
      if [ $min -ge $REINICIA ]; then
        dir=$(salva_e_mata_tablet "$dono")
        evento "REINICIO tablet: trava parada ${min} min (dono $dono) — processo morto, logs em $dir"
        unset 'desde[tab]' 'avisado[tab]'
      elif [ $min -ge $AVISO ] && [ -z "${avisado[tab]}" ]; then
        evento "ALERTA tablet: teste parado há ${min} min (dono da trava $dono, carga $carga)"
        avisado[tab]=1
      fi
    else
      [ -n "${avisado[tab]}" ] && evento "OK tablet: voltou a andar"
      unset 'desde[tab]' 'avisado[tab]'
    fi
    ultimo[tab_ass]=$ass; ultimo[tab_dono]=$dono
  else
    unset 'desde[tab]' 'avisado[tab]'
  fi
  # --- build ---
  read bdono bass blog <<<"$(estado_build)"
  if [ "$bdono" != 0 ] && [ -n "$bdono" ]; then
    if [ "$bass" = "${ultimo[b_ass]}" ]; then
      : "${desde[b]:=$t}"; min=$(( (t - ${desde[b]}) / 60 ))
      if [ $min -ge $REINICIA ]; then
        dir=logs/travamentos/$(date +%Y%m%d-%H%M)-build; mkdir -p "$dir"
        { ps -o pid,ppid,etime,args --forest -g "$(ps -o sid= -p "$bdono")"; tail -80 "$blog"; } > "$dir/estado.txt" 2>&1
        pkill -TERM -s "$(ps -o sid= -p "$bdono" | tr -d ' ')" 2>/dev/null
        evento "REINICIO build: log sem crescer há ${min} min — build interrompido, logs em $dir (relançar o 03)"
        unset 'desde[b]' 'avisado[b]'
      elif [ $min -ge $AVISO ] && [ -z "${avisado[b]}" ]; then
        evento "ALERTA build: log $blog sem crescer há ${min} min"; avisado[b]=1
      fi
    else
      [ -n "${avisado[b]}" ] && evento "OK build: voltou a andar"
      unset 'desde[b]' 'avisado[b]'
    fi
    ultimo[b_ass]=$bass
  fi
  # --- ociosidade: nenhum log novo em logs/ (recursivo), sem trava no tablet e sem build ---
  rec=$(find logs -newermt "-${AVISO} minutes" -type f 2>/dev/null | head -1)
  if [ -z "$rec" ] && { [ -z "$dono" ] || [ "$dono" = 0 ]; } && { [ -z "$bdono" ] || [ "$bdono" = 0 ]; }; then
    [ -z "${avisado[ocioso]}" ] && evento "ALERTA ocioso: nada rodando e nenhum log novo há ${AVISO} min — conferir as frentes"
    avisado[ocioso]=1
  else
    [ -n "${avisado[ocioso]}" ] && evento "OK ocioso: atividade voltou"
    unset 'avisado[ocioso]'
  fi
  sleep "$INT"
done
