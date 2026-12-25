#!/bin/bash
# 17-publica-github.sh (09/12): publica o Brisa no GitHub.
#
#   scripts/17-publica-github.sh codigo [repo...]      exporta, limpa e envia o código (todos os repos de
#                                                      scripts/github/repos.conf, ou só os pedidos)
#   scripts/17-publica-github.sh estavel <pasta> <tag> versão estável a partir de releases/<pasta> (ex.: beta-0.7)
#   scripts/17-publica-github.sh instavel              versão instável (pré-lançamento "instavel") com build/linux-leve; ROTULO=alfa muda o título
#   scripts/17-publica-github.sh loja                  apps compilados da loja (release "pacotes" do brisa-loja)
#   scripts/17-publica-github.sh fontes                código-fonte e licenças de terceiros (make legal-info)
#   scripts/17-publica-github.sh vitrine [repo...]     só a vitrine: descrição em inglês, tópicos e página (sem enviar código)
#
# Idioma (24/12, correção do Alan): português é a língua principal e o inglês a opção, em todas as páginas:
# README.md = português, README.en.md = inglês, seletor "🇧🇷 Português · 🇺🇸 English" no topo dos dois (leia_me).
# Descrição no GitHub = "português · inglês" (até 350; inglês e tópicos de scripts/github/repos-en.conf).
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
TOPICOS="brisa-os linux embedded-linux buildroot allwinner-a13 sun5i tablet touchscreen lightweight cortex-a8 ainol-novo7 pt-br"
EN_CONF="$P/scripts/github/repos-en.conf"
en_campo() { awk -F' [|] ' -v r="$1" -v n="$2" '$1 == r {print $n; exit}' "$EN_CONF" | sed 's/[[:space:]]*$//'; }   # $1 repo, $2 campo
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

uso() {   # 24/12 (fase 2): seção "Como usar" do scripts/github/uso.conf ("repo | português | inglês") no lugar de @USO@
  local t; t=$(awk -F' [|] ' -v r="$1" -v n="$3" '$1 == r {print $n; exit}' "$MOD/uso.conf" 2>/dev/null)
  grep -q '^@USO@$' "$2" || return 0
  if [ -n "$t" ]; then printf '## %s\n\n%s\n' "$4" "$t" | sed 's/ ;; /\n- /g' > "$2.uso"; sed -i -e "/^@USO@$/{r $2.uso" -e "d}" "$2"; rm -f "$2.uso"
  else sed -i '/^@USO@$/d' "$2"; fi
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
    local en; en=$(en_campo "$1" 2)
    sed -e "s|@NOME@|$2|g" -e "s|@DESC_EN@|${en:-$3}|g" -e "s|@REPO@|$1|g" -e "s|@DONO@|$DONO|g" -e "s|@LIC@|$4|g" \
      "$MOD/README-programa.en.modelo" > "$5/README.en.md"
  fi
  sed -i -e "/^@HARDWARE@$/{r $MOD/hardware.en.md" -e "d}" -e "/^@AUTORES@$/{r $MOD/autores.en.md" -e "d}" "$5/README.en.md"
  sed -i "s|@DONO@|$DONO|g" "$5/README.en.md"
  uso "$1" "$5/README.md" 2 "Como usar"; uso "$1" "$5/README.en.md" 3 "How to use"
  cp "$MOD/autores.md" "$5/AUTORES.md"
  # 24/12 (correção do Alan): PORTUGUÊS é a língua principal, o inglês é opção em todas as páginas.
  # README.md = português, README.en.md = inglês; no topo dos dois, o mesmo seletor "🇧🇷 Português · 🇺🇸 English"
  # (o idioma da página sem link, o outro com link). Qualquer seletor antigo (das linhas do topo) é trocado por este.
  seletor "$5/README.md" '🇧🇷 Português · [🇺🇸 English](README.en.md)'
  seletor "$5/README.en.md" '[🇧🇷 Português](README.md) · 🇺🇸 English'
  sed -i -e 's|(README\.pt-BR\.md)|(README.md)|g' "$5/README.md" "$5/README.en.md"
  # 24/12 (fase 2): print do app (docs/tela.png, mapeado no repos.conf a partir de docs/imagens/) logo abaixo do título
  if [ -f "$5/docs/tela.png" ]; then
    grep -q 'docs/tela\.png' "$5/README.md" || sed -i '0,/^# /{/^# /a\
\
<p align="center"><img src="docs/tela.png" width="80%" alt="Captura de tela no tablet"></p>
}' "$5/README.md"
    grep -q 'docs/tela\.png' "$5/README.en.md" || sed -i '0,/^# /{/^# /a\
\
<p align="center"><img src="docs/tela.png" width="80%" alt="Screenshot on the tablet"></p>
}' "$5/README.en.md"
  fi
}

seletor() {   # $1 arquivo, $2 linha do seletor: tira o seletor antigo (até a 3ª linha) e põe o novo na 1ª
  local f=$1 t; t=$(mktemp)
  awk 'NR <= 3 && /🇺🇸/ && /🇧🇷/ {pula = 1; next} pula && /^[[:space:]]*$/ {pula = 0; next} {pula = 0; print}' "$f" > "$t"
  { printf '%s\n\n' "$2"; cat "$t"; } > "$f"; rm -f "$t"
}

vitrine() {   # $1 repo, $2 descrição em português (reserva): descrição em inglês, página e tópicos no GitHub
  # 24/12 (correção do Alan): descrição = português · inglês (campo único, até 350); português curto do repos-en.conf
  # (5º campo) quando o longo não cabe; se ainda assim não couber, fica só o português
  local en topx desc pag t n=0 ptc; en=$(en_campo "$1" 2); topx=$(en_campo "$1" 3); ptc=$(en_campo "$1" 5)
  desc="$2${en:+ · $en}"; [ ${#desc} -gt 350 ] && [ -n "$ptc" ] && desc="$ptc${en:+ · $en}"
  [ ${#desc} -gt 350 ] && desc="${ptc:-$2}"
  pag="https://github.com/$DONO/brisa-os"; [ "$1" = brisa-os ] && pag="https://github.com/$DONO/brisa-os/releases/latest"
  gh repo edit "$DONO/$1" --description "${desc:0:350}" --homepage "$pag" >/dev/null || { echo "   (vitrine: falhou a descrição)"; return 0; }
  local args=()   # tópicos: os comuns + os do repositório, sem repetir, no máximo 20 (limite do GitHub)
  for t in $TOPICOS $topx; do
    case " ${args[*]} " in *" names[]=$t "*) continue ;; esac
    [ $n -ge 20 ] && break; args+=(-f "names[]=$t"); n=$((n+1)); done
  gh api -X PUT "repos/$DONO/$1/topics" "${args[@]}" --jq '"   vitrine: " + (.names | length | tostring) + " tópicos"' || echo "   (vitrine: falharam os tópicos)"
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
    case "$par" in '!'*) continue ;; esac   # exclusões: aplicadas depois da cópia (abaixo)
    o=${par%%=>*}; d=${par#*=>}
    o=${o/#@P/buildroot-ext/package}; o=${o/#@O/buildroot-ext/board/ainol-novo7/rootfs_overlay}
    [ -e "$P/$o" ] || { echo "   (falta $o, pulado)"; continue; }
    if [ -d "$P/$o" ]; then mkdir -p "$D/$d"; rsync -a --exclude authorized_keys --exclude __pycache__ \
         --exclude '*.pyc' --exclude '*.o' --exclude '*.swp' --exclude .claude "$P/$o/" "$D/$d/"
    else mkdir -p "$(dirname "$D/$d")"; cp -a "$P/$o" "$D/$d"; fi
  done
  # 24/12: "!caminho" no repos.conf = caminho (no destino) que NÃO vai para o GitHub (ex.: diário de uma instância
  # real, com a rede de casa). O arquivo continua no projeto; só sai da exportação.
  for par in $caminhos; do
    case "$par" in '!'*) x=${par#!}; case "$x" in ''|/*|*..*) echo "   (exclusão inválida: $par)"; continue ;; esac
      [ -e "$D/$x" ] && rm -rf "${D:?}/$x" && echo "   fora do export: $x" ;; esac
  done
  leia_me "$repo" "$nome" "$desc" "$lic" "$D"; licenca "$lic" "$D"
  [ -z "${ENSAIO:-}" ] && vitrine "$repo" "$desc"   # mesma vitrine em todos (24/12: em inglês, repos-en.conf)
  [ "$repo" = brisa-os ] && cp "$MOD/gitignore-brisa-os" "$D/.gitignore"
  # 24/12 (decisão do Alan): docs/ e CLAUDE.md fora do GitHub. O brisa-os leva no lugar o GUIA.md/GUIDE.en.md
  # (genéricos, gera-guia.py); o sem-docs.py move as imagens de qualquer docs/ para imagens/, ajusta os links e barra
  # o envio se sobrar algum docs/ ou CLAUDE.md.
  if [ "$repo" = brisa-os ]; then python3 "$MOD/gera-guia.py" "$D"; fi
  python3 "$MOD/sem-docs.py" "$D" "$repo"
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
  vitrine)
    shift
    linhas | while IFS= read -r l; do
      IFS='|' read -r r _ d _ <<< "$l"; r=$(apara "$r"); d=$(apara "$d")
      if [ $# -gt 0 ]; then case " $* " in *" $r "*) ;; *) continue ;; esac; fi
      echo "== $r"; vitrine "$r" "$d"
    done ;;
  estavel)
    R="$P/releases/${2:?pasta em releases/}"; TAG=${3:?tag}; T=$(mktemp -d)
    trap 'rm -rf "$T"' EXIT
    # arquivos com nomes únicos (pasta_sub_arquivo); fora o buildroot-ext.tar.gz (o código está no repositório)
    ( cd "$R" && find linux uboot seletor config -type f ! -name 'buildroot-ext.tar.gz' ) | while IFS= read -r f; do
      cp "$R/$f" "$T/$(echo "$f" | tr '/' '_')"; done
    { sed "s|@VERSAO@|${TAG#beta-} beta|g" "$MOD/notas-estavel.md"   # 24/12: cabeçalho com banner, tabela e inglês
      echo "> **Hardware:** tablet Ainol Novo 7 Rainbow — Allwinner A13 (Cortex-A8, Mali-400), 512 MB de RAM, NAND de 4 GB, tela 800×480. Não serve para outros aparelhos."; echo
      echo "> **Imagem pública:** a mesma imagem testada, sem a chave SSH do autor; a loja aponta para o GitHub (a loja pelo GitHub precisa do \`lojactl\` com HTTPS, que entrou depois desta versão: até a próxima estável, use a versão instável ou uma loja própria). Código-fonte de terceiros: versão \`fontes\`."; echo
      cat "$R/LEIA-ME.md"; } > "$T/LEIA-ME.md"
    # imagem pública: a mesma imagem testada, sem a chave SSH e o loja.conf do autor (scripts/18)
    python3 -I "$P/scripts/18-imagem-publica.py" "$T/linux_rootfs.cpio.uboot" "$T/pub.cpio.uboot" && mv "$T/pub.cpio.uboot" "$T/linux_rootfs.cpio.uboot" \
      || { echo "ERRO: a imagem pública não foi gerada (scripts/18); nada enviado"; exit 1; }   # 20/12: antes subia a imagem SEM limpar
    limpa_e_confere "$T"
    ( cd "$T" && sha256sum $(ls | grep -v -e '^LEIA-ME.md$' -e '^SHA256SUMS$') > SHA256SUMS )
    sobe_release brisa-os "$TAG" "Brisa ${TAG#beta-} beta (estável)" "$T/LEIA-ME.md" 0 "$T"/* ;;
  instavel)
    B="$P/build/linux-leve"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
    BUILD=$(sed -n 's/^build=//p' "$P/loja/sistema/manifesto.txt" 2>/dev/null)   # o último publicado pelo 16
    for f in zImage sun5i-a13-ainol-novo7.dtb rootfs.cpio.uboot boot-fel.scr u-boot-sunxi-with-spl.bin sunxi-spl.bin SHA256SUMS; do cp "$B/$f" "$T/"; done
    # sem o sdcard.img: ele leva a imagem do autor dentro (a pública é só o rootfs.cpio.uboot abaixo)
    python3 -I "$P/scripts/18-imagem-publica.py" "$T/rootfs.cpio.uboot" "$T/pub.cpio.uboot" && mv "$T/pub.cpio.uboot" "$T/rootfs.cpio.uboot" \
      || { echo "ERRO: a imagem pública não foi gerada (scripts/18); nada enviado"; exit 1; }   # 20/12: antes subia a imagem SEM limpar
    ( cd "$T" && sha256sum $(ls | grep -v SHA256SUMS) > SHA256SUMS )
    sed "s|@BUILD@|${BUILD:-?}|g; s|@DATA@|$(date '+%d/%m/%Y %H:%M')|g" "$MOD/notas-instavel.md" > "$T/notas.md"
    limpa_e_confere "$T"
    sobe_release brisa-os instavel "Brisa — ${ROTULO:-instável} (build ${BUILD:-?})" "$T/notas.md" 1 $(ls "$T"/* | grep -v notas.md) ;;
  loja)   # incremental: sobe só os pacotes que faltam, troca catálogo/ícones e apaga os que saíram da loja
    L="$P/loja"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; R="$DONO/brisa-loja"
    cp "$L/loja.lista" "$L/loja.json" "$T/"
    for f in "$L"/loja-??.lista; do [ -f "$f" ] && cp "$f" "$T/"; done   # nome/descrição traduzidos (15/12, docs/19)
    # apps PRIVADOS (23/12: "fundos", imagens sem licença clara): só no NAS. Saem do catálogo, dos ícones e dos pacotes
    # do espelho (lista em privado/loja-privados.txt, um id por linha)
    grep -v '^[[:space:]]*#' "$P/privado/loja-privados.txt" 2>/dev/null | grep -v '^[[:space:]]*$' > "$T/privados" || : > "$T/privados"
    if [ -s "$T/privados" ]; then
      for f in "$T"/loja.lista "$T"/loja-??.lista; do [ -f "$f" ] && awk -F'\t' 'NR==FNR {p[$1]=1; next} !($1 in p)' "$T/privados" "$f" > "$f.f" && mv "$f.f" "$f"; done
      python3 -c 'import json,sys; j=json.load(open(sys.argv[1])); p=set(open(sys.argv[2]).read().split()); j["apps"]=[a for a in j["apps"] if a.get("id") not in p]; json.dump(j, open(sys.argv[1],"w"), ensure_ascii=False, indent=1)' "$T/loja.json" "$T/privados"
      echo "loja: privados fora do GitHub: $(tr '\n' ' ' < "$T/privados")"
    fi
    ( cd "$L/icones" && tar -cf "$T/icones.tar" $(ls | grep -v -x -F -f <(sed 's/$/.png/' "$T/privados") | sed 's|^|./|') )
    sed "s|@DATA@|$(date '+%d/%m/%Y %H:%M')|g" "$MOD/notas-loja.md" > "$T/notas.md"
    limpa_e_confere "$T"
    if ! gh release view pacotes -R "$R" >/dev/null 2>&1; then
      gh release create pacotes -R "$R" --target main --title "Apps compilados da loja" -F "$T/notas.md" --latest >/dev/null; fi
    gh release view pacotes -R "$R" --json assets --jq '.assets[].name' | sort > "$T/no-github"
    # só os pacotes do catálogo (21/12: um órfão antigo, openttd-15.3-3, preso com EBUSY no CIFS travava o espelho inteiro)
    cut -f8 "$T/loja.lista" | grep '\.tar\.gz$' | sort -u > "$T/local"   # (catálogo já sem os privados)
    # sobe o que falta E o que mudou de conteúdo com o mesmo nome (pacote recompilado sem subir a versão): compara o
    # SHA256 do catálogo local com o do catálogo que está no GitHub (09/12: só o nome deixava pacote velho lá)
    curl -fsSL -o "$T/lista-gh" "https://github.com/$R/releases/download/pacotes/loja.lista" 2>/dev/null || : > "$T/lista-gh"
    { comm -13 "$T/no-github" "$T/local"
      awk -F'\t' 'NR==FNR {gh[$8]=$7; next} ($8 in gh) && gh[$8] != $7 {print $8}' "$T/lista-gh" "$T/loja.lista"
      # e pelo tamanho no GitHub (pega também um catálogo trocado sem os pacotes)
      gh release view pacotes -R "$R" --json assets --jq '.assets[] | "\(.name) \(.size)"' > "$T/tam-gh"
      ( cd "$L/pacotes" && xargs -a "$T/local" stat -c '%n %s' ) | awk 'NR==FNR {t[$1]=$2; next} ($1 in t) && t[$1] != $2 {print $1}' "$T/tam-gh" -
    } | sort -u > "$T/subir"
    xargs -a "$T/subir" -r -I{} gh release delete-asset pacotes {} -R "$R" --yes 2>/dev/null || true
    comm -23 "$T/no-github" "$T/local" | grep -E '\.tar\.gz$|^icone-' | grep -v -F -x -f <(cd "$L/icones" && ls | sed 's/^/icone-/') > "$T/apagar" || true
    echo "loja: $(wc -l < "$T/subir") pacotes novos ou mudados, $(wc -l < "$T/apagar") retirados"
    while IFS= read -r a; do gh release delete-asset pacotes "$a" -R "$R" --yes; done < "$T/apagar"
    [ -s "$T/subir" ] && ( cd "$L/pacotes" && xargs -a "$T/subir" -n 8 gh release upload pacotes -R "$R" --clobber )   # --clobber: o delete-asset acima às vezes ainda não valeu (HTTP 422 "already exists", 15/12)
    # ícones avulsos (icone-<id>.png: o lojactl baixa um por um): os que faltam e os de apps com pacote novo
    mkdir -p "$T/ic"; for f in "$L"/icones/*.png; do grep -q -x -F "$(basename "$f" .png)" "$T/privados" || cp "$f" "$T/ic/icone-$(basename "$f")"; done
    ( cd "$T/ic" && ls ) | sort > "$T/ic-local"; grep '^icone-' "$T/no-github" > "$T/ic-gh" || true
    { comm -23 "$T/ic-local" "$T/ic-gh"
      awk -F'\t' 'NR==FNR {sobe[$1]=1; next} ($8 in sobe) {print "icone-" $1 ".png"}' "$T/subir" "$T/loja.lista"; } \
      | sort -u | while IFS= read -r i; do [ -f "$T/ic/$i" ] && echo "$T/ic/$i"; done > "$T/ic-subir"
    [ -s "$T/ic-subir" ] && xargs -a "$T/ic-subir" -n 10 gh release upload pacotes -R "$R" --clobber
    echo "loja: $(wc -l < "$T/ic-subir") ícones enviados"
    [ -f "$L/retirados.lista" ] && cp "$L/retirados.lista" "$T/" || : > "$T/retirados.lista"
    gh release upload pacotes -R "$R" --clobber "$T/loja.lista" "$T/loja.json" "$T/icones.tar" "$T/retirados.lista" $(ls "$T"/loja-??.lista 2>/dev/null)
    gh release edit pacotes -R "$R" --title "Apps compilados da loja ($(date +%d/%m/%Y))" -F "$T/notas.md" >/dev/null
    echo "https://github.com/$R/releases/tag/pacotes" ;;
  fontes)   # código-fonte e licenças de todos os pacotes (make legal-info), exigência da GPL para os binários
    # (22/12, virada) o legal-info é gerado no servidor de build: "scripts/03s-build-servidor.sh legal-info" e depois
    # LEGAL_INFO=admin@192.168.21.22:/srv/build/br-out-weston/legal-info (host:caminho). O tar vem pelo ssh direto
    # para o split: no notebook só fica uma cópia (as partes), sem trazer a pasta inteira.
    LI=${LEGAL_INFO:-$HOME/build/ainol-a13/br-out-weston/legal-info}
    T=$(mktemp -d -p "$HOME/build"); trap 'rm -rf "$T"' EXIT
    case "$LI" in
      *:/*) LH=${LI%%:/*}; LP=/${LI#*:/}; LSSH="ssh -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=30 $LH"
        $LSSH "test -f '$LP/manifest.csv'" || { echo "rode antes: scripts/03s-build-servidor.sh legal-info"; exit 1; }
        scp -q "$LH:$LP/manifest.csv" "$T/manifesto-pacotes.csv"; scp -q "$LH:$LP/host-manifest.csv" "$T/manifesto-host.csv" 2>/dev/null || true
        $LSSH "cd '$(dirname "$LP")' && tar -cf - --exclude host-sources --exclude host-licenses '$(basename "$LP")'" | split -b 1900M -d - "$T/fontes.tar.parte-"
        [ "${PIPESTATUS[0]}" = 0 ] || { echo "ERRO ao trazer o legal-info de $LH"; exit 1; } ;;
      *) [ -f "$LI/manifest.csv" ] || { echo "rode antes: make O=... legal-info"; exit 1; }
        cp "$LI/manifest.csv" "$T/manifesto-pacotes.csv"; [ -f "$LI/host-manifest.csv" ] && cp "$LI/host-manifest.csv" "$T/manifesto-host.csv"
        ( cd "$(dirname "$LI")" && tar -cf - --exclude host-sources --exclude host-licenses "$(basename "$LI")" ) | split -b 1900M -d - "$T/fontes.tar.parte-" ;;
    esac
    [ -n "${ENSAIO:-}" ] && { ls -l "$T"; du -sh "$T"; echo "ENSAIO: nada enviado"; exit 0; }
    { echo "> **Hardware:** tablet Ainol Novo 7 Rainbow — Allwinner A13. Fontes do Brisa OS."; echo
      echo "Código-fonte, patches e licenças de **todos os pacotes de terceiros** das imagens e dos apps da loja,"
      echo "gerados pelo Buildroot (\`make legal-info\`) em $(date +%d/%m/%Y). A lista com versão e licença de cada"
      echo "pacote está em \`manifesto-pacotes.csv\`."; echo
      echo "Para juntar as partes: \`cat fontes.tar.parte-* | tar -xf -\`"; } > "$T/notas.md"
    sobe_release brisa-os fontes "Código-fonte de terceiros ($(date +%d/%m/%Y))" "$T/notas.md" 1 "$T"/manifesto-*.csv "$T"/fontes.tar.parte-* ;;
  *) sed -n '2,15s/^# \{0,1\}//p' "$0"; exit 1 ;;
esac
