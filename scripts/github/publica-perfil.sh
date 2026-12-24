#!/bin/bash
# Perfil da organização Brisa-OS (página de entrada): REPO=.github-private (só membros veem) ou REPO=.github (público).
# Sem REPO: os dois. Conteúdo: scripts/github/README-perfil-org.md → profile/README.md (24/12, correção do Alan:
# português primeiro, inglês num bloco recolhível; descrições "português · inglês").
# Barra o envio se algum padrão de privado/github-proibidos.txt aparecer no README (mesma regra do scripts/17).
# ORG=1: também ajusta o perfil da organização (nome, descrição, blog, local; nunca e-mail nem dados pessoais).
set -euo pipefail
P="$(cd "$(dirname "$0")/../.." && pwd)"; O=${GH_DONO:-Brisa-OS}
SRC="$P/scripts/github/README-perfil-org.md"; PROIB="$P/privado/github-proibidos.txt"
[ -f "$PROIB" ] || { echo "falta $PROIB"; exit 1; }
if grep -n -F -f "$PROIB" "$SRC"; then echo "BARRADO: padrões proibidos no README do perfil"; exit 1; fi
export GIT_AUTHOR_NAME="Alan Grossi" GIT_COMMITTER_NAME="Alan Grossi"
export GIT_AUTHOR_EMAIL="296018867+themaxalan-dot@users.noreply.github.com" GIT_COMMITTER_EMAIL="296018867+themaxalan-dot@users.noreply.github.com"
DESC="Página de entrada do Brisa OS: Linux leve e feito para o toque para tablets antigos · Brisa OS landing page: lightweight, touch-first Linux for old tablets"
if [ -n "${ORG:-}" ]; then
  gh api -X PATCH "orgs/$O" -f name="Brisa OS" \
    -f description="Linux leve e feito para o toque para tablets antigos · Lightweight, touch-first Linux for old tablets: a 2012 tablet turned into a modern PDA" \
    -f blog="https://github.com/$O/brisa-os" -f location="Brazil" --jq '"organização: " + .name + " · " + .blog'
fi
for R in ${REPO:-.github .github-private}; do
  W=${GH_TRABALHO:-$HOME/build/ainol-a13/github}/$R
  V=--private; [ "$R" = .github ] && V=--public
  if [ -z "${ENSAIO:-}" ]; then
    if gh repo view "$O/$R" >/dev/null 2>&1; then gh repo edit "$O/$R" --description "$DESC" >/dev/null
    else gh repo create "$O/$R" $V --description "$DESC" >/dev/null; fi
  fi
  mkdir -p "$W/profile"; [ -d "$W/.git" ] || { git -C "$W" init -q -b main; git -C "$W" remote add origin "git@github.com:$O/$R.git"
    git -C "$W" fetch -q origin main 2>/dev/null && git -C "$W" reset -q --soft FETCH_HEAD || true; }
  cp "$SRC" "$W/profile/README.md"
  [ -n "${ENSAIO:-}" ] && { echo "ensaio: $W/profile/README.md (não enviado)"; continue; }
  ( cd "$W" && git add -A
    git diff --cached --quiet || { git commit -q -m "${MSG:-Perfil: português primeiro, inglês como opção}" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"; git push -q -u origin main; } )
  echo "perfil ($R): https://github.com/$O"
done
