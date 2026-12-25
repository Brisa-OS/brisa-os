#!/bin/sh
# tablet-roda.sh — roda NO TABLET (BusyBox sh) as prévias do texto-apps (F6, 24/12) com os binários de /tmp/f6/bin.
# Chamado pelo texto-apps-tablet.sh (notebook), dentro da trava /tmp/tablet-teste.lock. Só escreve em /tmp/f6:
# EST_CONF próprio (o /mnt/sd/estacao.conf não é lido nem gravado), RELOGIO_DIR/NOTAS_DIR/... em /tmp/f6/fx.
#   sh /tmp/f6/tablet-roda.sh "app1 app2 ..."
F=/tmp/f6; B=$F/bin; X=$F/fx; O=$F/out; AQ=$F
rm -rf "$O" "$X"; mkdir -p "$O" "$X"
: > "$O/tempos.txt"; : > "$O/previas.log"
export HOME=$F/home; mkdir -p "$HOME"
export ESTACAO_IDIOMAS=$F/idiomas   # curtos.txt novos (os da imagem ainda não têm as curtas da F6)
fixtures() {
  mkdir -p $X/notas $X/contatos $X/avisos $X/gravacoes $X/arq/Documentos $X/arq/Fotos
  printf 'Lista de compras para o Natal da família\nArroz, feijão, farofa, peru, panetone e uva-passa (sem uva-passa no arroz).\n' > "$X/notas/Lista de compras para o Natal da família.txt"
  printf 'Ideias\nTablet: dock configurável.\n' > "$X/notas/Ideias.txt"
  printf 'BEGIN:VCARD\nVERSION:3.0\nFN:Maria Aparecida dos Santos Oliveira\nTEL;TYPE=CELL:+55 11 98765-4321\nEMAIL:maria.aparecida.santos@exemplo.com.br\nEND:VCARD\n' > "$X/contatos/maria.vcf"
  printf 'BEGIN:VCARD\nVERSION:3.0\nFN:João\nTEL:1234\nEND:VCARD\n' > "$X/contatos/joao.vcf"
  mkdir -p $X/loja/cache $X/loja/instalados; cp -r /mnt/sd/loja/cache/loja*.lista /mnt/sd/loja/cache/icones $X/loja/cache/ 2>/dev/null
  cp /mnt/sd/loja/instalados/*.versao $X/loja/instalados/ 2>/dev/null   # cópia: a prévia da Loja não toca a loja de verdade
  echo texto > "$X/arq/um nome de arquivo bem comprido para testar a quebra.txt"; echo x > "$X/arq/Fotos/praia.jpg"
  for f in $AQ/apps/*.sh; do [ -f "$f" ] && ( . "$f"; if type fixture_app >/dev/null 2>&1; then fixture_app; fi ) >/dev/null 2>&1; done
}
telas() {
  if [ -f "$AQ/apps/$1.sh" ]; then ( . "$AQ/apps/$1.sh"; echo "${TELAS:-0}" ); return; fi
  case $1 in notas) echo "0 1";; contatos) echo "0 1 2";; calendario) echo "mes form";; loja) echo "0 1 det";; backup) echo "0 1 2";; teclado) echo "0 1";; *) echo 0;; esac
}
previa() {   # app tela W H png
  a=$1; tl=$2; W=$3; H=$4; p=$5
  ( cd /tmp
    if [ -f "$AQ/apps/$a.sh" ]; then . "$AQ/apps/$a.sh"; previa_app; exit; fi
    case $a in
      notas) NOTAS_DIR=$X/notas NOTAS_TELA=$tl NOTAS_PNG=$p NOTAS_W=$W NOTAS_H=$H "$B/notas" ;;
      contatos) CONTATOS_DIR=$X/contatos CONTATOS_TELA=$tl CONTATOS_PNG=$p CONTATOS_W=$W CONTATOS_H=$H "$B/contatos" ;;
      calendario) [ "$tl" = form ] && export CAL_FORM=1; HOME=$X CAL_DATA=2026-12-23 CAL_PNG=$p CAL_W=$W CAL_H=$H "$B/calendario" ;;
      arquivos) ARQ_DIR=$X/arq ARQ_PNG=$p ARQ_W=$W ARQ_H=$H "$B/arquivos" ;;
      loja) if [ "$tl" = det ]; then export LOJA_DET=doom; else export LOJA_ABA=$tl; fi
            LOJA_BASE=$X/loja LOJA_PNG=$p LOJA_W=$W LOJA_H=$H "$B/loja" ;;
      backup) mkdir -p $F/bk; BACKUP_TELA=$tl BACKUP_TMP=$F/bk BACKUP_PNG=$p BACKUP_W=$W BACKUP_H=$H "$B/backup" ;;
      teclado) TECLADO_CAMADA=$tl TECLADO_PNG=$p TECLADO_W=$W TECLADO_H=$((H + 62)) "$B/teclado" ;;
      *) echo "sem receita de prévia: $a" ;;
    esac ) >> "$O/previas.log" 2>&1
}
fixtures
for cb in f80-paisagem:80:800:418 f140-paisagem:140:800:418 f80-retrato:80:480:738 f140-retrato:140:480:738 padrao-paisagem:100:800:418; do
  IFS=: read nome fonte W H <<EOF
$cb
EOF
  d=$O/novo/$nome; mkdir -p $d
  printf 'interface=completa\ntema=claro\nfonte=%s\nconf3=1\n' "$fonte" > $F/estacao.conf
  export EST_CONF=$F/estacao.conf EST_INTERFACE=completa
  if [ "$W" -lt 600 ]; then export EST_ROTACAO=direita; else export EST_ROTACAO=normal; fi
  for app in $1; do
    [ -x "$B/$app" ] || continue
    for tl in $(telas $app); do
      lg=$d/$app-$tl.log; rm -f $lg
      case $nome in padrao*) lgv= ;; *) lgv=$lg ;; esac
      read t0 _ < /proc/uptime
      EST_TEXTO_LOG=$lgv previa $app $tl $W $H $d/$app-$tl.png
      read t1 _ < /proc/uptime
      echo "novo $nome $app $tl $(echo "$t0 $t1" | awk '{printf "%d", ($2-$1)*1000}')" >> $O/tempos.txt
    done
  done
done
echo "tablet-roda: pronto ($(ls $O/novo/f80-paisagem/*.log 2>/dev/null | wc -l) prévias por combinação)"
