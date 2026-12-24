#!/bin/bash
# 03s-build-servidor.sh — roda o build do Buildroot (scripts/03) no servidor de build SERVIDOR-CASA (docs/32).
# Roda NO NOTEBOOK (que alcança o tablet e tem o gh). Desde 21/12 o servidor monta o NAS (/mnt/nas/Embarcado) e lê
# o projeto direto dele (FONTE=nas, padrão); FONTE=notebook faz o rsync a partir do notebook. O servidor não alcança o tablet.
#
# Uso: scripts/03s-build-servidor.sh [comando] [args do make]
#   (sem comando) = sobe + build + espera + busca      (o que se usa no dia a dia)
#   sobe       espelha o projeto no servidor (/srv/build/proj): buildroot-ext, projetos, privado/overlay, scripts,
#              loja (catálogo + pacotes citados nele + ícones) e build/linux-<V>/rootfs.cpio.uboot (guarda de tamanho do 03)
#   build      lança o 03 numa unidade transitória do systemd (sobrevive à queda do SSH), sob
#              flock /srv/build/build.lock, com taskset 12 CPUs, nice 10, ionice -c3, BR2_JLEVEL=12, ccache em /srv/build/ccache
#   espera     acompanha o build até o fim (pode ser interrompido e chamado de novo: o build continua lá)
#   estado     unidade ativa, trava e fim do log
#   busca      traz o log, as imagens (build/linux-<V>), target/etc/estacao-* e vmlinux/zImage para $RET
#              PUBLICAR=1: imagens para $PROJ/build/linux-<V> e a loja (catálogo + pacotes dele + ícones) para $PROJ/loja
#              [só depois da virada; versões antigas de pacotes não são apagadas do NAS, como no fluxo atual]
#   publica    roda o scripts/16 com TARGET/KBUILD do $RET (depois de "busca" com PUBLICAR=1)
#              (22/12) a cópia do PUBLICAR=1 e o 16 usam a trava de publicação ~/build/ainol-a13/publica.lock (a mesma do
#              16 no notebook): nunca duas publicações ao mesmo tempo
#   legal-info gera o legal-info (código-fonte e licenças) no servidor, sob a trava de build do servidor; depois:
#              LEGAL_INFO=$SRV:/srv/build/br-out-weston/legal-info scripts/17-publica-github.sh fontes
#   vigia-estado  uma linha "dono assinatura log" no formato do estado_build do vigia-frentes.sh
#   dirclean <pkg>...  scripts/dirclean.sh no servidor (WORK=/srv/build)
# Variáveis repassadas ao 03: VERTENTE LOJA TAMANHO_OK PUBLICO KVER FRAG BR_TAG
# Log: logs/03s-servidor-<unidade>.log (cópia do log completo do servidor, trazida no "busca")
# O corpo fica entre { ... exit; }: o bash lê o bloco inteiro antes de rodar, então editar este arquivo durante um
# "espera" longo não quebra a execução (21/12: o espera em andamento morreu com "syntax error" depois de uma edição).
{
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SRV=${SRV:-admin@192.168.21.22}
W=/srv/build; P=$W/proj
V=${VERTENTE:-leve}
RET=${RET:-$HOME/build/servidor-retorno}       # fora de ~/build/ainol-a13 (build do notebook)
PUBLOCK=${PUBLOCK:-$HOME/build/ainol-a13/publica.lock}   # trava de publicação (a mesma do scripts/16)
SSH="ssh -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=30 $SRV"
r() { timeout "${2:-120}" $SSH "$1"; }
msg() { echo "== $(date +%H:%M:%S) $*"; }
cd "$PROJ"

# loja dirigida pelo catálogo (docs/30, 21/12): metadados + pacotes citados no loja.json; nunca a listagem da pasta
# (um pacote órfão preso no CIFS, EBUSY, derrubava o rsync)
lista_loja() {
  printf '%s\n' loja.json loja.lista loja-en.lista adicionados.json retirados.lista
  python3 -c 'import json,sys; [print("pacotes/"+a["arquivo"]) for a in json.load(open(sys.argv[1]))["apps"]]' "$1"
}

# espelha <origem: pasta do projeto> <destino rsync: /srv/build/proj ou host:/srv/build/proj>
espelha() {
  cd "$1" || return 1
  # 23/12: --exclude ".__smb*" = arquivo apagado ainda aberto no CIFS (script trocado com mv enquanto roda): some no meio do rsync
  local d=$2 o=(-a --delete --info=stats0 --exclude ".__smb*") V=${3:-leve}
  rsync "${o[@]}" buildroot-ext/ "$d/buildroot-ext/" &&
  rsync "${o[@]}" --exclude "servidor/" --exclude "coletor/" --exclude "docs/" --exclude ".git/" projetos/ "$d/projetos/" &&
  rsync "${o[@]}" --exclude "*.log" scripts/ "$d/scripts/" &&
  { [ ! -d privado/overlay ] || rsync "${o[@]}" privado/overlay/ "$d/privado/overlay/"; } &&
  { [ ! -d privado/fundos ] || rsync "${o[@]}" --exclude lista.txt privado/fundos/ "$d/privado/fundos/"; } &&
  lista_loja loja/loja.json > /tmp/03s-loja.lista &&
  rsync -a --info=stats0 --files-from=/tmp/03s-loja.lista loja/ "$d/loja/" &&
  rsync "${o[@]}" loja/icones/ "$d/loja/icones/" &&
  { [ ! -f "build/linux-$V/rootfs.cpio.uboot" ] || rsync -t "build/linux-$V/rootfs.cpio.uboot" "$d/build/linux-$V/"; }
}

# FONTE=nas (padrão, 21/12): o servidor lê o projeto do NAS montado em /mnt/nas/Embarcado (fstab, automount) e o
# espelha em /srv/build/proj (o build nunca roda sobre o CIFS). FONTE=notebook: rsync do notebook (como antes da 445).
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"
fonte() {
  [ -n "${FONTE:-}" ] && { echo "$FONTE"; return; }
  r "test -f '$NASP/CLAUDE.md'" 60 && echo nas || echo notebook
}

sobe() {
  local F; F=$(fonte)
  msg "espelhando o projeto em $SRV:$P (fonte: $F)"
  r "mkdir -p $P/build/linux-$V $P/logs $P/privado $W/ccache $W/tmp $W/logs" || return 1
  if [ "$F" = nas ]; then
    r "$(declare -f lista_loja espelha); espelha '$NASP' '$P' '$V'" 1200
  else
    ( espelha "$PROJ" "$SRV:$P" "$V" )
  fi || { echo "ERRO no espelhamento (fonte $F)"; return 1; }
  r "chmod 700 $P/privado" && msg "espelho pronto"
}

build() {
  local U=brisa-build-$(date +%Y%m%d-%H%M%S) env="" k
  # (22/12) SEM TMPDIR: o configure do dbus grava o $TMPDIR no session.conf da imagem (unix:tmpdir=/srv/build/tmp, que
  # não existe no tablet). O build usa o /tmp do servidor, como o notebook.
  for k in VERTENTE LOJA TAMANHO_OK PUBLICO KVER FRAG BR_TAG; do [ -n "${!k+x}" ] && env+=" --setenv=$k=${!k}"; done
  # FRAG é caminho do notebook: traduz para o espelho
  [ -n "${FRAG:-}" ] && env="${env//--setenv=FRAG=$PROJ/--setenv=FRAG=$P}"
  r "sudo systemd-run --unit=$U --uid=admin --gid=admin --collect -p WorkingDirectory=$P \
      --setenv=HOME=/home/admin --setenv=WORK=$W --setenv=OUT=$W/br-out-weston --setenv=BR2_CCACHE_DIR=$W/ccache \
      $env \
      /bin/bash -c 'exec >$W/logs/$U.log 2>&1; echo \"== \$(date \"+%d/%m %H:%M:%S\") $U: aguardando $W/build.lock\"; \
        t0=\$(date +%s); taskset -c 0-11 nice -n 10 ionice -c3 flock $W/build.lock bash $P/scripts/03-build-linux.sh BR2_JLEVEL=12 $*; \
        rc=\$?; echo \"== fim rc=\$rc em \$(( (\$(date +%s)-t0)/60 )) min\"; echo \$rc > $W/logs/$U.fim'" 60 ||
    { echo "ERRO: systemd-run falhou"; return 1; }
  echo "$U" > /tmp/03s-unidade; r "echo $U > $W/logs/atual"
  msg "build lançado: unidade $U (log $W/logs/$U.log)"
  sleep 60   # regra do docs/30: confirmar que está vivo e o log crescendo
  r "systemctl is-active $U; wc -c < $W/logs/$U.log" || true
}

unidade() { cat /tmp/03s-unidade 2>/dev/null || r "cat $W/logs/atual" 30; }

estado() {
  local U; U=$(unidade)
  r "echo unidade $U: \$(systemctl is-active $U 2>/dev/null); cat $W/logs/$U.fim 2>/dev/null | sed 's/^/rc=/';
     echo trava: \$(grep -c \"FLOCK.*:\$(stat -c %i $W/build.lock 2>/dev/null) \" /proc/locks) processo/s na trava; uptime;
     tail -n ${1:-5} $W/logs/$U.log" 60
}

espera() {
  local U t=0; U=$(unidade)
  msg "esperando $U"
  while :; do
    s=$(r "cat $W/logs/$U.fim 2>/dev/null || echo rodando; tail -1 $W/logs/$U.log | cut -c1-150" 60) || { sleep 60; continue; }
    case "$s" in rodando*) ;; *) msg "terminou: rc=$(head -1 <<<"$s")"; [ "$(head -1 <<<"$s")" = 0 ]; return ;; esac
    t=$((t+1)); [ $((t % 5)) = 0 ] && msg "$(tail -1 <<<"$s")"
    sleep 60
  done
}

busca() {
  local U; U=$(unidade)
  rsync -t "$SRV:$W/logs/$U.log" "logs/03s-servidor-$U.log" && msg "log em logs/03s-servidor-$U.log"
  [ "$(r "cat $W/logs/$U.fim" 30)" = 0 ] || { echo "ERRO: o build $U não terminou com sucesso; nada trazido"; return 1; }
  mkdir -p "$RET/target/etc" "$RET/kbuild/arch/arm/boot" "$RET/linux-$V"
  local K; K=$(r "ls -d $W/br-out-weston/build/linux-[0-9]* | head -1" 30)
  rsync -t "$SRV:$W/br-out-weston/target/etc/estacao-*" "$RET/target/etc/" &&
  rsync -t "$SRV:$K/vmlinux" "$RET/kbuild/" && rsync -t "$SRV:$K/arch/arm/boot/zImage" "$RET/kbuild/arch/arm/boot/" &&
  rsync -rt --delete "$SRV:$P/build/linux-$V/" "$RET/linux-$V/" || { echo "ERRO ao trazer as imagens"; return 1; }
  msg "imagens do build $(cat "$RET/target/etc/estacao-build") em $RET"
  if [ "${PUBLICAR:-0}" = 1 ]; then
    exec 8>"$PUBLOCK"; flock 8 || return 1   # não mexe em build/ e loja/ do NAS durante uma publicação (16)
    if [ "$(fonte)" = nas ]; then
      # direto do servidor para o NAS montado. CIFS: sem dono/permissão; -c compara conteúdo (mtime no CIFS não é confiável)
      r "cd $P && rsync -rtc --no-perms build/linux-$V/ '$NASP/build/linux-$V/' &&
         $(declare -f lista_loja); lista_loja loja/loja.json > /tmp/03s-loja.lista &&
         rsync -rt --no-perms --info=stats1 --files-from=/tmp/03s-loja.lista loja/ '$NASP/loja/' | tail -3 &&
         rsync -rt --no-perms loja/icones/ '$NASP/loja/icones/'" 1800
    else
      rsync -rtc --no-perms "$RET/linux-$V/" "build/linux-$V/" &&
      rsync -t "$SRV:$P/loja/loja.json" "$RET/loja.json" && lista_loja "$RET/loja.json" > /tmp/03s-loja.lista &&
      rsync -rt --no-perms --info=stats1 --files-from=/tmp/03s-loja.lista "$SRV:$P/loja/" loja/ | tail -3 &&
      rsync -rt --no-perms "$SRV:$P/loja/icones/" loja/icones/
    fi && msg "imagens em build/linux-$V e loja/ atualizadas no NAS (próximo: scripts/03s-build-servidor.sh publica)"
    local rc=$?; exec 8>&-; return $rc
  fi
}

# legal-info no servidor (22/12): unidade transitória como o build, na mesma trava do servidor; espera terminar
legal_info() {
  local U=brisa-legal-$(date +%Y%m%d-%H%M%S)
  r "sudo systemd-run --unit=$U --uid=admin --gid=admin --collect -p WorkingDirectory=$W/buildroot \
      --setenv=HOME=/home/admin \
      /bin/bash -c 'exec >$W/logs/$U.log 2>&1; taskset -c 0-11 nice -n 10 ionice -c3 flock $W/build.lock \
        make O=$W/br-out-weston legal-info; echo \$? > $W/logs/$U.fim'" 60 || return 1
  msg "legal-info lançado: unidade $U (log $W/logs/$U.log)"
  while ! r "test -f $W/logs/$U.fim" 30; do sleep 60; done
  local rc; rc=$(r "cat $W/logs/$U.fim; tail -3 $W/logs/$U.log >&2; du -sh --exclude=host-sources $W/br-out-weston/legal-info >&2" 60)
  msg "legal-info: rc=$rc (próximo: LEGAL_INFO=$SRV:$W/br-out-weston/legal-info scripts/17-publica-github.sh fontes)"
  [ "$rc" = 0 ]
}

case "${1:-tudo}" in
  sobe) sobe ;;
  build) shift; build "$@" ;;
  espera) espera ;;
  estado) shift; estado "${1:-5}" ;;
  busca) busca ;;
  publica) TARGET="$RET/target" KBUILD="$RET/kbuild" L="$PROJ/build/linux-$V" scripts/16-publica-sistema.sh ;;
  vigia-estado)
    # dono = PID da unidade ativa (0 = nenhum build); assinatura = mtime:tamanho do log
    # (22/12) sem nenhum "make" rodando no servidor = 0 (a unidade está na fila da trava: não é build parado; regra do vigia)
    r 'U=$(cat /srv/build/logs/atual 2>/dev/null); p=$(systemctl show -p MainPID --value "$U" 2>/dev/null)
       pgrep -x make >/dev/null || p=0
       echo "${p:-0} $(stat -c %Y:%s /srv/build/logs/$U.log 2>/dev/null) srv:/srv/build/logs/$U.log"' 30 || echo "0 - -" ;;
  dirclean) shift; r "cd $P && WORK=$W scripts/dirclean.sh $*" 600 ;;
  legal-info) legal_info ;;
  tudo|-*|[A-Z]*=*)
    [ "${1:-tudo}" = tudo ] && shift || true
    L="logs/03s-build-servidor-$(date +%Y%m%d-%H%M%S).log"
    { sobe && build "$@" && espera && busca; } 2>&1 | tee "$L"; exit "${PIPESTATUS[0]}" ;;
  *) sed -n '2,/^{$/p' "$0" | sed '$d'; exit 1 ;;
esac
exit
}
