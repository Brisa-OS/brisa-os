#!/bin/sh
# sistema-teste.sh — teste automático das pendências de sistema de 22/12/2026 (frente "sistema"; docs/08, docs/13 SI*).
# Roda no tablet (BusyBox, de /tmp/sist) ou no PC (BusyBox do servidor no PATH). Tudo numa área isolada ($T); do sistema
# de verdade só o volume do amplificador é mexido (e devolvido a 25% no fim, no tablet).
#   B=<pasta com os arquivos a testar>  (S96audio aviso despertador lojactl backup-nas-motor guarda-bateria vigia-boot)
#   ESPELHO=<url> : lojactl com um espelho de teste (PC); sem ele, o espelho de verdade da loja (tablet), só leitura
# Relatório: /tmp/sistema-teste.txt (PASSOU/FALHOU por passo + RESUMO).
B=${B:-/tmp/sist}
T=/tmp/sistema-teste; R=/tmp/sistema-teste.txt
rm -rf "$T"; mkdir -p "$T/bin" "$T/av" "$T/rel"
: > "$R"; ok=0; falha=0
passo() {   # id desc resultado(0=ok) detalhe
  if [ "$3" = 0 ]; then st=PASSOU; ok=$((ok + 1)); else st=FALHOU; falha=$((falha + 1)); fi
  printf '%-5s %-7s %s — %s\n' "$1" "$st" "$2" "$4" | tee -a "$R"
}
echo "sistema-teste — $(date '+%d/%m/%Y %H:%M:%S') — $(cat /etc/estacao-build 2>/dev/null || uname -n)" | tee -a "$R"
export PATH="$T/bin:$B:$PATH"
[ -n "$IDIOMA_SH" ] || IDIOMA_SH=/usr/lib/estacao/idioma.sh; export IDIOMA_SH

# ---------------- volume lembrado (S96audio) ----------------
REAL_AMIXER=1
if ! command -v amixer >/dev/null 2>&1; then   # PC: amixer de mentira
  REAL_AMIXER=0
  cat > "$T/bin/amixer" <<'EOF'
#!/bin/sh
F=/tmp/sistema-teste/amixer.v; v=$(cat $F 2>/dev/null || echo 40)
for a; do case $a in *%) v=${a%\%} ;; esac; done
echo $v > $F; echo "  Mono: 16 [$v%] [-47.00dB]"
EOF
  chmod +x "$T/bin/amixer"
fi
vol() { amixer -c0 get 'Power Amplifier' 2>/dev/null | sed -n 's/.*\[\([0-9]*\)%\].*/\1/p' | head -1; }
V0=$(vol)
export VOLUME_ARQ=$T/volume
r=$(sh "$B/S96audio" ler); [ "$r" = 50 ]; passo SI1 "sem arquivo de volume: padrão 50%" $? "ler=$r"
echo 30 > "$VOLUME_ARQ"; sh "$B/S96audio" start; r=$(vol); [ "$r" = 30 ]; passo SI2 "boot (start) restaura o volume salvo" $? "salvo 30 → amixer $r"
# 23/12: o stop NÃO grava mais (o arquivo é só do comando "volume"; o volume do alarme virava o lembrado). volume-alarme-teste.sh
amixer -c0 -q set 'Power Amplifier' 35% >/dev/null; sh "$B/S96audio" stop; r=$(cat "$VOLUME_ARQ"); [ "$r" = 30 ]; passo SI3 "desligar (stop) não grava o amixer" $? "amixer 35 → arquivo $r"
echo abc > "$VOLUME_ARQ"; a=$(sh "$B/S96audio" ler); echo 150 > "$VOLUME_ARQ"; b=$(sh "$B/S96audio" ler)
[ "$a" = 50 ] && [ "$b" = 50 ]; passo SI4 "arquivo estragado (texto, > 100): volta ao padrão" $? "abc→$a 150→$b"
unset VOLUME_ARQ
if [ $REAL_AMIXER = 1 ]; then amixer -c0 -q set 'Power Amplifier' 25%; else amixer -q set 'Power Amplifier' "${V0:-40}%" >/dev/null; fi

# ---------------- aviso: forma nova, forma antiga (janela da carga) e quem avisa ----------------
export AVISOS_DIR=$T/av AVISOS_BIN=$T/bin/avisos-falso
printf '#!/bin/sh\nexit 0\n' > "$T/bin/avisos-falso"; chmod +x "$T/bin/avisos-falso"
printf '#!/bin/sh\necho "$#|$1|$2|$3" >> %s/janela.log\n' "$T" > "$T/bin/aviso-janela"; chmod +x "$T/bin/aviso-janela"
sh "$B/aviso" -q "olá, ação" ; n=$(sh "$B/aviso" --nao-lidos); l=$(cut -f3,5 "$T/av/avisos.txt" | tail -1)
[ "$n" = 1 ] && [ "$l" = "$(printf 'sistema\tolá, ação')" ]; passo SI5 "aviso novo: registra e conta não lidos" $? "não lidos=$n «$l»"
DISPLAY= sh "$B/aviso" "Bateria muito baixa" "Restam 9%." 60; sleep 1
l=$(cut -f5 "$T/av/avisos.txt" | tail -1); j=$(cat "$T/janela.log" 2>/dev/null)
[ "$l" = "Bateria muito baixa: Restam 9%." ] && [ "$j" = "3|Bateria muito baixa|Restam 9%.|60" ]; passo SI6 "forma antiga (Título Texto segundos): janela + central" $? "central «$l» janela «$j»"
sh "$B/aviso" -q "texto" 5; l=$(cut -f5 "$T/av/avisos.txt" | tail -1); nj=$(wc -l < "$T/janela.log")
[ "$l" = "texto 5" ] && [ "$nj" = 1 ]; passo SI7 "forma nova com 3 argumentos e opção não vira a antiga" $? "«$l» janelas=$nj"
g=$(grep -c 'aviso-janela "\$tit"' "$B/guarda-bateria"); h=$(grep -c 'aviso -o bateria -a -q' "$B/guarda-bateria"); sh -n "$B/guarda-bateria"; s1=$?
[ "$g" = 2 ] && [ "$h" = 2 ] && [ $s1 = 0 ] && sh -n "$B/vigia-boot" && grep -q 'aviso-janela' "$B/vigia-boot"
passo SI8 "guarda da bateria e vigia-boot: janela (aviso-janela) + central" $? "janela=$g central=$h sintaxe=$s1"
# backup: falha e sucesso viram aviso (destino local de teste)
mkdir -p "$T/sd/root/Documentos" "$T/destino"; echo oi > "$T/sd/root/Documentos/a.txt"
printf "TIPO='arquivos'\nITENS=''\n" > "$T/sd/backup.conf"
n0=$(wc -l < "$T/av/avisos.txt")
BACKUP_SD=$T/sd BACKUP_CONF=$T/sd/backup.conf BACKUP_TESTE_DIR=$T/destino sh "$B/backup-nas-motor" enviar > "$T/bk1.out" 2>&1
l1=$(tail -1 "$T/av/avisos.txt" | cut -f3,4,5)
printf "TIPO='arquivos'\nITENS='documentos'\n" > "$T/sd/backup.conf"
BACKUP_SD=$T/sd BACKUP_CONF=$T/sd/backup.conf BACKUP_TESTE_DIR=$T/destino sh "$B/backup-nas-motor" enviar > "$T/bk2.out" 2>&1
l2=$(tail -1 "$T/av/avisos.txt" | cut -f3,4,5); n1=$(wc -l < "$T/av/avisos.txt")
case "$l1" in "backup	alerta	Backup falhou: "*) a=0 ;; *) a=1 ;; esac
case "$l2" in "backup	info	backup enviado"*) b=0 ;; *) b=1 ;; esac
[ $a = 0 ] && [ $b = 0 ] && [ $((n1 - n0)) = 2 ]; passo SI9 "backup: falha (alerta) e sucesso viram aviso" $? "«$l1» / «$l2» ($(tail -1 "$T/bk2.out"))"

# ---------------- despertador: alarme perdido com o tablet desligado ----------------
agora=$(date +%s); hora=$(date -d "@$((agora - 3600))" +%H:%M 2>/dev/null)
printf '1\t%s\t0\t1\tReunião\n' "$hora" > "$T/rel/alarmes.txt"
touch -d "@$((agora - 3 * 3600))" "$T/rel/alarmes.txt" 2>/dev/null || touch -d "$(date -d "@$((agora - 3 * 3600))" '+%Y-%m-%d %H:%M:%S')" "$T/rel/alarmes.txt"
printf '#!/bin/sh\necho "$*" >> %s/desp.log\n' "$T" > "$T/bin/aviso-desp"; chmod +x "$T/bin/aviso-desp"
DR() { RELOGIO_DIR=$T/rel DESP_TRAVA=$T/desp.lock DESP_AVISO=$T/bin/aviso-desp DESP_BOOT=$((agora - 600)) timeout 10 "$B/despertador" > "$T/desp.out" 2>&1; }
DR; l=$(cat "$T/desp.log" 2>/dev/null); at=$(cut -f4 "$T/rel/alarmes.txt")
[ "$l" = "-o alarme -q Alarme perdido: $hora · Reunião (o tablet estava desligado)" ] && [ "$at" = 0 ]
passo SI10 "alarme que caiu com o tablet desligado vira aviso (uma vez: desliga)" $? "«$l» ativo=$at"
printf '1\t%s\t31\t1\tDiário\n' "$hora" > "$T/rel/alarmes.txt"; touch -d "@$((agora - 3 * 3600))" "$T/rel/alarmes.txt" 2>/dev/null
: > "$T/desp.log"; DR; DR; n=$(grep -c . "$T/desp.log")
passo SI11 "não repete no próximo boot (já tratado)" "$([ "$n" = 0 ] && echo 0 || echo 1)" "avisos novos=$n (o tratado guarda a hora do 1º)"
rm -f "$T/rel/alarmes-tratado"; printf '1\t%s\t127\t1\tNovo\n' "$hora" > "$T/rel/alarmes.txt"; : > "$T/desp.log"; DR; n=$(grep -c . "$T/desp.log")
passo SI12 "alarme criado depois da hora não conta como perdido" "$([ "$n" = 0 ] && echo 0 || echo 1)" "avisos=$n"

# ---------------- lojactl: .versao com assinatura igual, chmod em lote, aviso do auto ----------------
L=$T/loja; S=$T/sis; mkdir -p "$S"
export LOJA_BASE=$L LOJA_SISTEMA=$S LOJA_TRAVA=$T/loja.trava LOJA_PROG=$T/loja-prog
if [ -n "$ESPELHO" ]; then
  echo "ESPELHOS=\"$ESPELHO\"" > "$T/loja.conf"
  # o lojactl lê /etc/loja.conf e /mnt/sd/loja.conf; no PC: cópia com os caminhos trocados
  sed "s|/etc/loja.conf|$T/loja.conf|g; s|/mnt/sd/loja.conf|$T/nada.conf|g" "$B/lojactl" > "$T/bin/lojactl-t"
else
  cp "$B/lojactl" "$T/bin/lojactl-t"
fi
chmod +x "$T/bin/lojactl-t"
LJ() { sh "$T/bin/lojactl-t" "$@"; }
LJ atualizar > "$T/lj1.out" 2>&1; r=$?
LISTA=$L/cache/loja.lista
[ $r = 0 ] && [ -s "$LISTA" ]; passo SI13 "lojactl baixa o catálogo na área de teste" $? "$(tail -1 "$T/lj1.out")"
# app pequeno do catálogo: no PC o "teste"; no tablet o menor app que não é biblioteca
if [ -n "$ESPELHO" ]; then APP=teste; else APP=$(awk -F'\t' '$4!="Bibliotecas" && $11=="-" {print $5"\t"$1}' "$LISTA" | sort -n | head -1 | cut -f2); fi
f0=$(sed -n 's/^processes //p' /proc/stat)
LJ instalar "$APP" > "$T/lj2.out" 2>&1; r=$?
f1=$(sed -n 's/^processes //p' /proc/stat); nf=$(wc -l < "$L/instalados/$APP.lista" 2>/dev/null)
ruins=$(find "$L/raiz" -mindepth 1 -type d ! -perm 755 2>/dev/null | wc -l); lk=$(find "$S" -type l | wc -l)
[ $r = 0 ] && [ "$ruins" = 0 ] && [ "$lk" -ge 1 ]; passo SI14 "instalar: pastas 755 sem varrer a raiz, links no sistema" $? "$APP: $nf arquivos, $lk links, pastas fora de 755=$ruins, $((f1 - f0)) processos no total"
# a versão do catálogo muda, a assinatura não: a instalada passa a ser a do catálogo (antes ficava a velha para sempre)
cv=$(awk -F'\t' -v id="$APP" '$1==id {print $2}' "$LISTA")
echo "0.0-velha" > "$L/instalados/$APP.versao"
LJ atualizar > "$T/lj3.out" 2>&1; v=$(cat "$L/instalados/$APP.versao"); p=$(LJ pendentes)
[ "$v" = "$cv" ] && [ -z "$p" ]; passo SI15 "assinatura igual e REV nova: .versao vira a do catálogo, nada pendente" $? "versão=$v (catálogo $cv) pendentes=«$p»"
# ativar do boot (S06loja): com a marca em dia não confere arquivo por arquivo; app instalado/removido mantém a marca
rm -f "$S/var/lib/loja-ativado"; a1=$(LJ ativar); a2=$(LJ ativar); rm -f "$S/usr/bin/teste-loja" "$S"/usr/bin/* 2>/dev/null
a3=$(LJ ativar); a4=$(LJ ativar --tudo); lk2=$(find "$S" -type l | wc -l)
case "$a1|$a2|$a3|$a4" in "loja: 1 pacote(s) ativado(s)|loja: links em dia"*"|loja: links em dia"*"|loja: 1 pacote(s) ativado(s)") a=0 ;; *) a=1 ;; esac
[ $a = 0 ] && [ "$lk2" -ge 1 ]; passo SI17 "boot: ativar pula a conferência quando nada mudou; --tudo confere" $? "«$a1» / «$a2» / «$a3» / «$a4»; links=$lk2"
if [ -n "$ESPELHO" ]; then
  # conteúdo novo no espelho (o servidor de teste troca a assinatura): auto atualiza e avisa a central
  : > "$T/av/avisos.txt"; echo 0 > "$T/av/avisos.lido"
  curl -s "${ESPELHO%/}/troca" > /dev/null
  LJ auto > "$T/lj4.out" 2>&1; l=$(cut -f3,5 "$T/av/avisos.txt" | tail -1)
  case "$l" in "loja	Loja: apps atualizados: "*) a=0 ;; *) a=1 ;; esac
  passo SI16 "atualização automática avisa a central (sem balão)" $a "«$l» ($(tail -1 "$T/lj4.out"))"
fi
unset LOJA_BASE LOJA_SISTEMA LOJA_TRAVA LOJA_PROG AVISOS_DIR AVISOS_BIN

tot=$((ok + falha)); pc=0; [ $tot -gt 0 ] && pc=$((100 * ok / tot))
echo "" | tee -a "$R"; echo "RESUMO: $ok de $tot passaram ($pc%), $falha falharam." | tee -a "$R"
[ $falha = 0 ]
