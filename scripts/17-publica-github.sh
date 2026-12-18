#!/bin/bash
# 17-publica-github.sh (09/12): publica o Brisa no GitHub.
#
#   scripts/17-publica-github.sh codigo [repo...]      exporta, limpa e envia o código (todos os repos de
#                                                      scripts/github/repos.conf, ou só os pedidos)
#   scripts/17-publica-github.sh estavel <pasta> <tag> versão estável a partir de releases/<pasta> (ex.: beta-0.7)
#   scripts/17-publica-github.sh instavel              versão instável (pré-lançamento "instavel") com build/linux-leve
#   scripts/17-publica-github.sh loja                  apps compilados da loja (release "pacotes" do brisa-loja)
#   scripts/17-publica-github.sh fontes                código-fonte e licenças de terceiros (make legal-info)
#
# Segurança: a exportação copia só os caminhos do repos.conf, nunca leva root/.ssh/authorized_keys, aplica as
# trocas de privado/github-sanitiza.sed (rede de casa, MAC, nomes) e BARRA o envio se algum padrão de
# privado/github-proibidos.txt sobrar na cópia. A pasta privado/ nunca é exportada. Repositórios novos nascem
# privados (torná-los públicos é decisão do autor, no site).
# Cópias de trabalho (git) no disco local: $GH_TRABALHO (padrão ~/build/ainol-a13/github).
# ENSAIO=1: exporta e confere numa pasta local, sem criar nem enviar nada (use com GH_TRABALHO=/tmp/...).
set -euo pipefail
P="$(cd "$(dirname "$0")/.." && pwd)"
DONO=${GH_DONO:-Brisa-OS}   # organização do projeto (09/12); os commits seguem com a conta do autor
W=${GH_TRABALHO:-$HOME/build/ainol-a13/github}
CONF="$P/scripts/github/repos.conf"; MOD="$P/scripts/github"
SAN="$P/privado/github-sanitiza.sed"; PROIB="$P/privado/github-proibidos.txt"
export GIT_AUTHOR_NAME="Alan Grossi" GIT_COMMITTER_NAME="Alan Grossi"   # autor (com o Claude como coautor nos commits)
export GIT_AUTHOR_EMAIL="296018867+$DONO@users.noreply.github.com"   # e-mail "noreply" do GitHub (privacidade)
export GIT_COMMITTER_EMAIL="$GIT_AUTHOR_EMAIL"
[ -f "$SAN" ] && [ -f "$PROIB" ] || { echo "faltam $SAN / $PROIB (pasta privada)"; exit 1; }
mkdir -p "$W"
TOPICOS="brisa-os allwinner-a13 sun5i ainol-novo7 tablet buildroot embedded-linux touchscreen cortex-a8 pt-br"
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
  # 15/12: README próprio do programa = README.md / README.en.md exportados na raiz do repositório (ex.: dentro do
  # pacote, com "@P/<pacote>=>."). Têm prioridade sobre o modelo; o scripts/github/README-<repo>.md continua vencendo.
  # Os marcadores @HARDWARE@, @AUTORES@ e @DONO@ valem também neles. Repositórios sem README exportado: nada muda.
  local proprio="" proprio_en=""
  [ -f "$5/README.md" ] && proprio=1; [ -f "$5/README.en.md" ] && proprio_en=1
  if [ -f "$MOD/README-$1.md" ]; then cp "$MOD/README-$1.md" "$5/README.md"
  elif [ -n "$proprio" ]; then :
  else sed -e "s|@NOME@|$2|g" -e "s|@DESC@|$3|g" -e "s|@REPO@|$1|g" -e "s|@DONO@|$DONO|g" -e "s|@LIC@|$4|g" \
      "$MOD/README-programa.modelo" > "$5/README.md"; fi
  # blocos comuns a todos os repositórios: hardware e autores
  sed -i -e "/^@HARDWARE@$/{r $MOD/hardware.md" -e "d}" -e "/^@AUTORES@$/{r $MOD/autores.md" -e "d}" "$5/README.md"
  sed -i "s|@DONO@|$DONO|g" "$5/README.md"
  # 12/12: versão em inglês (README.en.md), padrão de todos os repositórios
  if [ -f "$MOD/README-$1.en.md" ]; then cp "$MOD/README-$1.en.md" "$5/README.en.md"
  elif [ -n "$proprio_en" ]; then :
  else
    local en; en=$(awk -F' [|] ' -v r="$1" '$1 == r {print $2}' "$MOD/repos-en.conf")
    sed -e "s|@NOME@|$2|g" -e "s|@DESC_EN@|${en:-$3}|g" -e "s|@REPO@|$1|g" -e "s|@DONO@|$DONO|g" -e "s|@LIC@|$4|g" \
      "$MOD/README-programa.en.modelo" > "$5/README.en.md"
  fi
  sed -i -e "/^@HARDWARE@$/{r $MOD/hardware.en.md" -e "d}" -e "/^@AUTORES@$/{r $MOD/autores.en.md" -e "d}" "$5/README.en.md"
  sed -i "s|@DONO@|$DONO|g" "$5/README.en.md"
  cp "$MOD/autores.md" "$5/AUTORES.md"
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
  if [ -z "${ENSAIO:-}" ]; then   # mesma vitrine em todos: descrição com o hardware, página do projeto e tópicos
    sufixo=" · Brisa OS para o tablet Ainol Novo 7 Rainbow (Allwinner A13)"; [ "$repo" = brisa-os ] && sufixo=""
    gh repo edit "$DONO/$repo" --description "$desc$sufixo" \
      --homepage "https://github.com/$DONO/brisa-os" $(for t in $TOPICOS; do printf -- '--add-topic %s ' "$t"; done) >/dev/null || true
  fi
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
    { echo "> **Hardware:** tablet Ainol Novo 7 Rainbow — Allwinner A13 (Cortex-A8, Mali-400), 512 MB de RAM, NAND de 4 GB, tela 800×480. Não serve para outros aparelhos."; echo
      echo "> **Imagem pública:** a mesma imagem testada, sem a chave SSH do autor; a loja aponta para o GitHub (a loja pelo GitHub precisa do \`lojactl\` com HTTPS, que entrou depois desta versão: até a próxima estável, use a versão instável ou uma loja própria). Código-fonte de terceiros: versão \`fontes\`."; echo
      cat "$R/LEIA-ME.md"; } > "$T/LEIA-ME.md"
    # imagem pública: a mesma imagem testada, sem a chave SSH e o loja.conf do autor (scripts/18)
    python3 -I "$P/scripts/18-imagem-publica.py" "$T/linux_rootfs.cpio.uboot" "$T/pub.cpio.uboot" && mv "$T/pub.cpio.uboot" "$T/linux_rootfs.cpio.uboot"
    limpa_e_confere "$T"
    ( cd "$T" && sha256sum $(ls | grep -v -e '^LEIA-ME.md$' -e '^SHA256SUMS$') > SHA256SUMS )
    sobe_release brisa-os "$TAG" "Brisa ${TAG#beta-} beta (estável)" "$T/LEIA-ME.md" 0 "$T"/* ;;
  instavel)
    B="$P/build/linux-leve"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
    BUILD=$(sed -n 's/^build=//p' "$P/loja/sistema/manifesto.txt" 2>/dev/null)   # o último publicado pelo 16
    for f in zImage sun5i-a13-ainol-novo7.dtb rootfs.cpio.uboot boot-fel.scr u-boot-sunxi-with-spl.bin sunxi-spl.bin SHA256SUMS; do cp "$B/$f" "$T/"; done
    # sem o sdcard.img: ele leva a imagem do autor dentro (a pública é só o rootfs.cpio.uboot abaixo)
    python3 -I "$P/scripts/18-imagem-publica.py" "$T/rootfs.cpio.uboot" "$T/pub.cpio.uboot" && mv "$T/pub.cpio.uboot" "$T/rootfs.cpio.uboot"
    ( cd "$T" && sha256sum $(ls | grep -v SHA256SUMS) > SHA256SUMS )
    sed "s|@BUILD@|${BUILD:-?}|g; s|@DATA@|$(date '+%d/%m/%Y %H:%M')|g" "$MOD/notas-instavel.md" > "$T/notas.md"
    limpa_e_confere "$T"
    sobe_release brisa-os instavel "Brisa — instável (build ${BUILD:-?})" "$T/notas.md" 1 $(ls "$T"/* | grep -v notas.md) ;;
  loja)   # incremental: sobe só os pacotes que faltam, troca catálogo/ícones e apaga os que saíram da loja
    L="$P/loja"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; R="$DONO/brisa-loja"
    cp "$L/loja.lista" "$L/loja.json" "$T/"; ( cd "$L/icones" && tar -cf "$T/icones.tar" . )
    for f in "$L"/loja-??.lista; do [ -f "$f" ] && cp "$f" "$T/"; done   # nome/descrição traduzidos (15/12, docs/19)
    sed "s|@DATA@|$(date '+%d/%m/%Y %H:%M')|g" "$MOD/notas-loja.md" > "$T/notas.md"
    limpa_e_confere "$T"
    if ! gh release view pacotes -R "$R" >/dev/null 2>&1; then
      gh release create pacotes -R "$R" --target main --title "Apps compilados da loja" -F "$T/notas.md" --latest >/dev/null; fi
    gh release view pacotes -R "$R" --json assets --jq '.assets[].name' | sort > "$T/no-github"
    ( cd "$L/pacotes" && ls *.tar.gz ) | sort > "$T/local"
    # sobe o que falta E o que mudou de conteúdo com o mesmo nome (pacote recompilado sem subir a versão): compara o
    # SHA256 do catálogo local com o do catálogo que está no GitHub (09/12: só o nome deixava pacote velho lá)
    curl -fsSL -o "$T/lista-gh" "https://github.com/$R/releases/download/pacotes/loja.lista" 2>/dev/null || : > "$T/lista-gh"
    { comm -13 "$T/no-github" "$T/local"
      awk -F'\t' 'NR==FNR {gh[$8]=$7; next} ($8 in gh) && gh[$8] != $7 {print $8}' "$T/lista-gh" "$L/loja.lista"
      # e pelo tamanho no GitHub (pega também um catálogo trocado sem os pacotes)
      gh release view pacotes -R "$R" --json assets --jq '.assets[] | "\(.name) \(.size)"' > "$T/tam-gh"
      ( cd "$L/pacotes" && stat -c '%n %s' *.tar.gz ) | awk 'NR==FNR {t[$1]=$2; next} ($1 in t) && t[$1] != $2 {print $1}' "$T/tam-gh" -
    } | sort -u > "$T/subir"
    xargs -a "$T/subir" -r -I{} gh release delete-asset pacotes {} -R "$R" --yes 2>/dev/null || true
    comm -23 "$T/no-github" "$T/local" | grep -E '\.tar\.gz$|^icone-' | grep -v -F -x -f <(cd "$L/icones" && ls | sed 's/^/icone-/') > "$T/apagar" || true
    echo "loja: $(wc -l < "$T/subir") pacotes novos ou mudados, $(wc -l < "$T/apagar") retirados"
    while IFS= read -r a; do gh release delete-asset pacotes "$a" -R "$R" --yes; done < "$T/apagar"
    [ -s "$T/subir" ] && ( cd "$L/pacotes" && xargs -a "$T/subir" -n 8 gh release upload pacotes -R "$R" --clobber )   # --clobber: o delete-asset acima às vezes ainda não valeu (HTTP 422 "already exists", 15/12)
    # ícones avulsos (icone-<id>.png: o lojactl baixa um por um): os que faltam e os de apps com pacote novo
    mkdir -p "$T/ic"; for f in "$L"/icones/*.png; do cp "$f" "$T/ic/icone-$(basename "$f")"; done
    ( cd "$T/ic" && ls ) | sort > "$T/ic-local"; grep '^icone-' "$T/no-github" > "$T/ic-gh" || true
    { comm -23 "$T/ic-local" "$T/ic-gh"
      awk -F'\t' 'NR==FNR {sobe[$1]=1; next} ($8 in sobe) {print "icone-" $1 ".png"}' "$T/subir" "$L/loja.lista"; } \
      | sort -u | while IFS= read -r i; do [ -f "$T/ic/$i" ] && echo "$T/ic/$i"; done > "$T/ic-subir"
    [ -s "$T/ic-subir" ] && xargs -a "$T/ic-subir" -n 10 gh release upload pacotes -R "$R" --clobber
    echo "loja: $(wc -l < "$T/ic-subir") ícones enviados"
    [ -f "$L/retirados.lista" ] && cp "$L/retirados.lista" "$T/" || : > "$T/retirados.lista"
    gh release upload pacotes -R "$R" --clobber "$T/loja.lista" "$T/loja.json" "$T/icones.tar" "$T/retirados.lista" $(ls "$T"/loja-??.lista 2>/dev/null)
    gh release edit pacotes -R "$R" --title "Apps compilados da loja ($(date +%d/%m/%Y))" -F "$T/notas.md" >/dev/null
    echo "https://github.com/$R/releases/tag/pacotes" ;;
  fontes)   # código-fonte e licenças de todos os pacotes (make legal-info), exigência da GPL para os binários
    LI=${LEGAL_INFO:-$HOME/build/ainol-a13/br-out-weston/legal-info}; [ -f "$LI/manifest.csv" ] || { echo "rode antes: make O=... legal-info"; exit 1; }
    T=$(mktemp -d -p "$HOME/build/ainol-a13"); trap 'rm -rf "$T"' EXIT
    cp "$LI/manifest.csv" "$T/manifesto-pacotes.csv"; [ -f "$LI/host-manifest.csv" ] && cp "$LI/host-manifest.csv" "$T/manifesto-host.csv"
    ( cd "$(dirname "$LI")" && tar -cf - --exclude host-sources --exclude host-licenses "$(basename "$LI")" ) | split -b 1900M -d - "$T/fontes.tar.parte-"
    { echo "> **Hardware:** tablet Ainol Novo 7 Rainbow — Allwinner A13. Fontes do Brisa OS."; echo
      echo "Código-fonte, patches e licenças de **todos os pacotes de terceiros** das imagens e dos apps da loja,"
      echo "gerados pelo Buildroot (\`make legal-info\`) em $(date +%d/%m/%Y). A lista com versão e licença de cada"
      echo "pacote está em \`manifesto-pacotes.csv\`."; echo
      echo "Para juntar as partes: \`cat fontes.tar.parte-* | tar -xf -\`"; } > "$T/notas.md"
    sobe_release brisa-os fontes "Código-fonte de terceiros ($(date +%d/%m/%Y))" "$T/notas.md" 1 "$T"/manifesto-*.csv "$T"/fontes.tar.parte-* ;;
  *) sed -n '2,15s/^# \{0,1\}//p' "$0"; exit 1 ;;
esac
