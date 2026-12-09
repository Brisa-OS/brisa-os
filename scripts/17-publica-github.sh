#!/bin/bash
# 17-publica-github.sh (09/12): publica o Brisa no GitHub.
#
#   scripts/17-publica-github.sh codigo [repo...]      exporta, limpa e envia o código (todos os repos de
#                                                      scripts/github/repos.conf, ou só os pedidos)
#   scripts/17-publica-github.sh estavel <pasta> <tag> versão estável a partir de releases/<pasta> (ex.: beta-0.7)
#   scripts/17-publica-github.sh instavel              versão instável (pré-lançamento "instavel") com build/linux-leve
#   scripts/17-publica-github.sh loja                  apps compilados da loja (release "pacotes" do brisa-loja)
#
# Segurança: a exportação copia só os caminhos do repos.conf, nunca leva root/.ssh/authorized_keys, aplica as
# trocas de privado/github-sanitiza.sed (rede de casa, MAC, nomes) e BARRA o envio se algum padrão de
# privado/github-proibidos.txt sobrar na cópia. A pasta privado/ nunca é exportada. Repositórios novos nascem
# privados (torná-los públicos é decisão do autor, no site).
# Cópias de trabalho (git) no disco local: $GH_TRABALHO (padrão ~/build/ainol-a13/github).
# ENSAIO=1: exporta e confere numa pasta local, sem criar nem enviar nada (use com GH_TRABALHO=/tmp/...).
set -euo pipefail
P="$(cd "$(dirname "$0")/.." && pwd)"
DONO=${GH_DONO:-themaxalan-dot}
W=${GH_TRABALHO:-$HOME/build/ainol-a13/github}
CONF="$P/scripts/github/repos.conf"; MOD="$P/scripts/github"
SAN="$P/privado/github-sanitiza.sed"; PROIB="$P/privado/github-proibidos.txt"
export GIT_AUTHOR_NAME="$DONO" GIT_COMMITTER_NAME="$DONO"
export GIT_AUTHOR_EMAIL="296018867+$DONO@users.noreply.github.com"   # e-mail "noreply" do GitHub (privacidade)
export GIT_COMMITTER_EMAIL="$GIT_AUTHOR_EMAIL"
[ -f "$SAN" ] && [ -f "$PROIB" ] || { echo "faltam $SAN / $PROIB (pasta privada)"; exit 1; }
mkdir -p "$W"
apara() { local s="$1"; s="${s#"${s%%[![:space:]]*}"}"; echo "${s%"${s##*[![:space:]]}"}"; }

limpa_e_confere() {   # $1 = pasta exportada
  ( cd "$1" && grep -rIl --exclude-dir=.git . 2>/dev/null | while IFS= read -r f; do sed -i -f "$SAN" "$f"; done )
  local achou; achou=$(cd "$1" && grep -rIlF -f "$PROIB" --exclude-dir=.git . 2>/dev/null || true)
  if [ -n "$achou" ]; then echo "BARRADO: padrões proibidos em $1:"; echo "$achou" | sed 's/^/   /'; return 1; fi
  if find "$1" -path "$1/.git" -prune -o -name authorized_keys -print | grep -q .; then echo "BARRADO: authorized_keys em $1"; return 1; fi
}

licenca() {   # $1 = GPL-2.0 | GPL-3.0 | MIT, $2 = destino
  case "$1" in
    GPL-2.0) cp /usr/share/common-licenses/GPL-2 "$2/LICENSE" ;;
    GPL-3.0) cp /usr/share/common-licenses/GPL-3 "$2/LICENSE" ;;
    MIT) cp "$MOD/LICENSE-MIT" "$2/LICENSE" ;;
  esac
}

leia_me() {   # $1 repo, $2 nome, $3 descrição, $4 licença, $5 destino
  if [ -f "$MOD/README-$1.md" ]; then cp "$MOD/README-$1.md" "$5/README.md"; return; fi
  sed -e "s|@NOME@|$2|g" -e "s|@DESC@|$3|g" -e "s|@REPO@|$1|g" -e "s|@DONO@|$DONO|g" -e "s|@LIC@|$4|g" \
      "$MOD/README-programa.modelo" > "$5/README.md"
}

prepara_repo() {   # $1 repo, $2 descrição → cópia de trabalho em $W/$1 (cria no GitHub, privado, se não existir)
  if [ -n "${ENSAIO:-}" ]; then mkdir -p "$W/$1"; [ -d "$W/$1/.git" ] || git -C "$W/$1" init -q -b main; return; fi
  if ! gh repo view "$DONO/$1" >/dev/null 2>&1; then
    gh repo create "$DONO/$1" --private --description "$2" >/dev/null; echo "   criado no GitHub (privado)"
  fi
  if [ ! -d "$W/$1/.git" ]; then
    mkdir -p "$W/$1"; ( cd "$W/$1" && git init -q -b main && git remote add origin "git@github.com:$DONO/$1.git" )
    ( cd "$W/$1" && git fetch -q origin main 2>/dev/null && git reset -q --soft FETCH_HEAD ) || true
  fi
}

exporta() {   # linha do repos.conf
  IFS='|' read -r repo nome desc lic caminhos <<< "$1"
  repo=$(apara "$repo"); nome=$(apara "$nome"); desc=$(apara "$desc"); lic=$(apara "$lic")
  echo "== $repo ($nome)"
  prepara_repo "$repo" "$desc"
  local D="$W/$repo"
  find "$D" -mindepth 1 -maxdepth 1 ! -name .git -exec rm -rf {} +
  for par in $caminhos; do
    o=${par%%=>*}; d=${par#*=>}
    o=${o/#@P/buildroot-ext/package}; o=${o/#@O/buildroot-ext/board/ainol-novo7/rootfs_overlay}
    [ -e "$P/$o" ] || { echo "   (falta $o, pulado)"; continue; }
    if [ -d "$P/$o" ]; then mkdir -p "$D/$d"; rsync -a --exclude authorized_keys --exclude __pycache__ \
         --exclude '*.pyc' --exclude '*.o' --exclude '*.swp' --exclude .claude "$P/$o/" "$D/$d/"
    else mkdir -p "$(dirname "$D/$d")"; cp -a "$P/$o" "$D/$d"; fi
  done
  leia_me "$repo" "$nome" "$desc" "$lic" "$D"; licenca "$lic" "$D"
  [ "$repo" = brisa-os ] && cp "$MOD/gitignore-brisa-os" "$D/.gitignore"
  limpa_e_confere "$D"
  ( cd "$D" && git add -A
    if git diff --cached --quiet; then echo "   sem mudanças"; else
      [ -n "${ENSAIO:-}" ] && { echo "   (ensaio: $(git diff --cached --name-only | wc -l) arquivos, não enviado)"; exit 0; }
      git commit -q -m "${MSG:-Sincroniza com o projeto ($(date +%d/%m/%Y))}" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
      git push -q -u origin main && echo "   enviado: https://github.com/$DONO/$repo"; fi )
}

linhas() { grep -v '^[[:space:]]*#' "$CONF" | grep -v '^[[:space:]]*$'; }

sobe_release() {   # $1 repo, $2 tag, $3 título, $4 notas (arquivo), $5 pré-lançamento (0/1), demais = arquivos
  local repo=$1 tag=$2 tit=$3 notas=$4 pre=$5; shift 5
  gh release view "$tag" -R "$DONO/$repo" >/dev/null 2>&1 && gh release delete "$tag" -R "$DONO/$repo" --yes --cleanup-tag
  if [ "$pre" = 1 ]; then gh release create "$tag" -R "$DONO/$repo" --target main --title "$tit" -F "$notas" --prerelease --latest=false "$@"
  else gh release create "$tag" -R "$DONO/$repo" --target main --title "$tit" -F "$notas" --latest "$@"; fi
}

case "${1:-}" in
  codigo)
    shift
    linhas | while IFS= read -r l; do
      r=$(apara "${l%%|*}")
      if [ $# -gt 0 ]; then case " $* " in *" $r "*) ;; *) continue ;; esac; fi
      exporta "$l"
    done ;;
  estavel)
    R="$P/releases/${2:?pasta em releases/}"; TAG=${3:?tag}; T=$(mktemp -d)
    trap 'rm -rf "$T"' EXIT
    # arquivos com nomes únicos (pasta_sub_arquivo); fora o buildroot-ext.tar.gz (o código está no repositório)
    ( cd "$R" && find linux uboot seletor config -type f ! -name 'buildroot-ext.tar.gz' ) | while IFS= read -r f; do
      cp "$R/$f" "$T/$(echo "$f" | tr '/' '_')"; done
    cp "$R/LEIA-ME.md" "$T/LEIA-ME.md"; cp "$R/SHA256SUMS" "$T/SHA256SUMS"
    limpa_e_confere "$T"
    sobe_release brisa-os "$TAG" "Brisa ${TAG#beta-} beta (estável)" "$T/LEIA-ME.md" 0 "$T"/* ;;
  instavel)
    B="$P/build/linux-leve"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
    BUILD=$(sed -n 's/^build=//p' "$P/loja/sistema/manifesto.txt" 2>/dev/null)   # o último publicado pelo 16
    for f in zImage sun5i-a13-ainol-novo7.dtb rootfs.cpio.uboot boot-fel.scr u-boot-sunxi-with-spl.bin sunxi-spl.bin SHA256SUMS; do cp "$B/$f" "$T/"; done
    [ -f "$B/sdcard.img" ] && gzip -c "$B/sdcard.img" > "$T/sdcard.img.gz"
    sed "s|@BUILD@|${BUILD:-?}|g; s|@DATA@|$(date '+%d/%m/%Y %H:%M')|g" "$MOD/notas-instavel.md" > "$T/notas.md"
    limpa_e_confere "$T"
    sobe_release brisa-os instavel "Brisa — instável (build ${BUILD:-?})" "$T/notas.md" 1 $(ls "$T"/* | grep -v notas.md) ;;
  loja)
    L="$P/loja"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
    cp "$L/loja.lista" "$L/loja.json" "$L/retirados.lista" "$T/" 2>/dev/null || true
    ( cd "$L/icones" && tar -cf "$T/icones.tar" . )
    sed "s|@DATA@|$(date '+%d/%m/%Y %H:%M')|g" "$MOD/notas-loja.md" > "$T/notas.md"
    limpa_e_confere "$T"
    ls "$L"/pacotes/*.tar.gz > "$T/.lista"
    sobe_release brisa-loja pacotes "Apps compilados da loja ($(date +%d/%m/%Y))" "$T/notas.md" 0 \
      "$T/loja.lista" "$T/loja.json" "$T/icones.tar" $(cat "$T/.lista") ;;
  *) sed -n '2,15s/^# \{0,1\}//p' "$0"; exit 1 ;;
esac
