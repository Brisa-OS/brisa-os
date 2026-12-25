#!/bin/bash
# previas-config3.sh — prévias "antes" das Configurações (2.2) e do Menu iniciar (3.0) para a proposta do docs/36
# (24/12/2026). Roda NO SERVIDOR (SERVIDOR-CASA), lendo o projeto do NAS montado; só modo PNG (sem X), nice 10,
# num namespace com /tmp próprio (o estacao.conf de teste não encosta em nada do servidor):
#   ssh admin@192.168.21.22 "bash '/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow/scripts/previas-config3.sh'"
# Saída: previas/config3/antes/ e previas/menu-clean/antes/ (no NAS).
# 24/12 (F2): "previas-config3.sh depois" = as Configurações 3.0 em previas/config3/depois/ (10 seções por nome, paisagem,
# retrato, inteira, Clássica, fonte 80/140, âncoras, Mais opções, seletor por interface, Replicar, nome do tablet).
set -u
MODO=${1:-antes}; [ "$MODO" = dentro ] && MODO=${2:-antes}
NASP="/mnt/nas/Embarcado/Tablets/Ainol Novo 7 Rainbow"; PK="$NASP/buildroot-ext/package"
R=/srv/build/brisa-config3; S=$R/src; B=$R/bin
OC="$NASP/previas/config3/$MODO"; OM="$NASP/previas/menu-clean/antes"; OK="$NASP/previas/cortina/antes"
if [ "${1:-}" != "dentro" ] && [ "${2:-}" != "dentro" ]; then
  mkdir -p "$S" "$B" "$OC" "$OM" "$OK" "$R/icones" "$R/apps"
  for p in comum configuracoes menu-iniciar lancador brisa-interfaces; do rsync -a --delete "$PK/$p/" "$S/$p/"; done
  for a in configuracoes:configuracoes/src/configuracoes.c menu-iniciar:menu-iniciar/src/menu-iniciar.c lancador:lancador/src/lancador.c brisa-classica:brisa-interfaces/src/brisa-classica.c; do
    nice -n 10 gcc -std=gnu99 -O2 -w -I"$S/comum" -o "$B/${a%%:*}" "$S/${a#*:}" \
      $(pkg-config --cflags --libs cairo cairo-xlib x11 imlib2) -lm || { echo "FALHOU ${a%%:*}"; exit 1; }
  done
  # apps e ícones: os .desktop do target do build do servidor + ícones do target e da loja
  T=/srv/build/br-out-weston/target
  rsync -aL --delete "$T/usr/share/applications/" "$R/apps/" 2>/dev/null
  cp -n "$T"/usr/share/estacao/icones/*.png "$R/icones/" 2>/dev/null; cp -n "$NASP"/loja/icones/*.png "$R/icones/" 2>/dev/null
  mkdir -p "$R/idiomas/pt" "$R/idiomas/en"; cp "$PK/comum/curtos/pt.txt" "$R/idiomas/pt/curtos.txt"; cp "$PK/comum/curtos/en.txt" "$R/idiomas/en/curtos.txt"
  exec sudo -n unshare -m sh -c "mount --make-rprivate /; mount -t tmpfs none /tmp; bash '$0' $MODO dentro"
fi
export ESTACAO_IDIOMAS=$R/idiomas
# ---- dentro do namespace (/tmp vazio: estacao.conf padrão = Completa, claro) ----
cd /tmp
if [ "$MODO" = depois ]; then
  SEC=(wifi energia tela aparencia inicio som toque seguranca apps sistema)
  conf() { printf '%s\n' "$@" > /tmp/estacao.conf; }
  png() { CONF_PNG="$1" CONF_W=$2 CONF_H=$3 CONF_SEC=$4 CONF_ROL=${5:-0} nice -n 10 "$B/configuracoes" 2>/dev/null; }
  rm -f "$OC"/*.png
  for i in "${!SEC[@]}"; do
    n=$(printf '%02d-%s' "$i" "${SEC[$i]}")
    conf "interface=completa"
    png "$OC/$n-paisagem.png" 800 414 "${SEC[$i]}"; png "$OC/$n-retrato.png" 480 734 "${SEC[$i]}"
    png "$OC/$n-inteira.png" 800 1700 "${SEC[$i]}"; CONF_MAIS=1 png "$OC/$n-inteira-mais.png" 800 2000 "${SEC[$i]}"
    conf "interface=classica"; png "$OC/$n-classica-inteira.png" 800 1700 "${SEC[$i]}"
    conf "interface=completa" "fonte=140"; png "$OC/$n-fonte140-paisagem.png" 800 414 "${SEC[$i]}"; png "$OC/$n-fonte140-retrato.png" 480 734 "${SEC[$i]}"
    conf "interface=completa" "fonte=80"; png "$OC/$n-fonte80-paisagem.png" 800 414 "${SEC[$i]}"
    conf "interface=completa" "tema=escuro"; png "$OC/$n-escuro-paisagem.png" 800 414 "${SEC[$i]}"
  done
  conf "interface=completa"
  png "$OC/link-energia-desligar.png" 800 414 "energia#desligar"; png "$OC/link-toque-calibrar.png" 800 414 "toque#calibrar"
  png "$OC/link-apps-loja.png" 800 414 "loja"; png "$OC/link-sistema-usb-retrato.png" 480 734 "usb"
  CONF_AJUSTA=classica png "$OC/aparencia-ajustando-classica.png" 800 1700 aparencia
  CONF_AJUSTA=classica png "$OC/inicio-ajustando-classica.png" 800 414 inicio
  CONF_REPLICAR=1 png "$OC/aparencia-replicar.png" 800 414 aparencia
  CONF_NOME=1 png "$OC/seguranca-nome.png" 800 414 seguranca
  conf "interface=completa" "estilo=anos90"; png "$OC/aparencia-anos90-paisagem.png" 800 414 aparencia
  conf "interface=completa" "idioma=en"; png "$OC/apps-en-paisagem.png" 800 414 apps
  ls "$OC" | wc -l; exit 0
fi
SEC=(tela energia som wifi toque hora padrao jogos sistema atualizacoes usb)
conf() { printf '%s\n' "$@" > /tmp/estacao.conf; }
png() { # png <arquivo> <W> <H> <sec> [rol]
  CONF_PNG="$1" CONF_W=$2 CONF_H=$3 CONF_SEC=$4 CONF_ROL=${5:-0} nice -n 10 "$B/configuracoes" 2>/dev/null; }
for i in "${!SEC[@]}"; do
  n=$(printf '%02d-%s' "$i" "${SEC[$i]}")
  conf "interface=completa"
  png "$OC/$n-paisagem.png" 800 414 "$i"
  png "$OC/$n-retrato.png" 480 734 "$i"
  png "$OC/$n-inteira.png" 800 1500 "$i"          # a seção inteira numa imagem (para contar as linhas)
  conf "interface=classica"; png "$OC/$n-classica-inteira.png" 800 1500 "$i"
done
conf "interface=completa" "luz_modo=2"; png "$OC/00-tela-luz-horario-inteira.png" 800 1700 0
conf "interface=completa" "fonte=125"; png "$OC/00-tela-fonte125-retrato.png" 480 734 0
png "$OC/04-toque-fonte125-retrato.png" 480 734 4
# ---- Menu iniciar 3.0 ----
export MENU_APPS=$R/apps MENU_ICONES=$R/icones MENU_RECENTES=/tmp/rec
printf '%s\n' arquivos navegador relogio calendario notas > /tmp/rec
conf "interface=completa" "favoritos=arquivos,loja-tela,relogio"
m() { MENU_PNG="$1" MENU_W=$2 MENU_H=$3 nice -n 10 "$B/menu-iniciar" 2>/dev/null; }
m "$OM/inicio-paisagem.png" 800 414
m "$OM/inicio-retrato.png" 480 734
m "$OM/inicio-inteira.png" 800 1400
MENU_CHIP=3 m "$OM/categoria-paisagem.png" 800 414
MENU_BUSCA=nav m "$OM/busca-paisagem.png" 800 414
MENU_FOCO=1 m "$OM/busca-foco-retrato.png" 480 734
conf "interface=classica"; m "$OM/inicio-classica-paisagem.png" 800 414
# ---- cortina (Completa = lancador, Clássica = brisa-classica; a da Sob Medida vem das prévias de docs/34 §11) ----
for o in 800x480 480x800; do w=${o%x*}; h=${o#*x}
  conf "interface=completa"; LANCADOR_PNG=/tmp/l.png LANCADOR_PAINEL="$OK/completa-$o.png" LANCADOR_W=$w LANCADOR_H=$h nice -n 10 "$B/lancador" 2>/dev/null
  conf "interface=completa" "tema=escuro"; LANCADOR_PNG=/tmp/l.png LANCADOR_PAINEL="$OK/completa-escuro-$o.png" LANCADOR_W=$w LANCADOR_H=$h nice -n 10 "$B/lancador" 2>/dev/null
  conf "interface=classica"; CLASSICA_PNG="$OK/classica-$o.png" CLASSICA_PAINEL=1 CLASSICA_W=$w CLASSICA_H=$h nice -n 10 "$B/brisa-classica" 2>/dev/null
done
cp "$NASP"/previas/sobmedida/cortina-*-foto.png "$OK/" 2>/dev/null
for f in "$OK"/cortina-*-foto.png; do [ -f "$f" ] && mv "$f" "$OK/sobmedida-$(basename "$f" | sed 's/^cortina-//')"; done
ls "$OC" | wc -l; ls "$OM" | wc -l; ls "$OK"
