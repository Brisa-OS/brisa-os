#!/bin/bash
# Perfil da organização Brisa-OS (página de entrada): REPO=.github-private (padrão, só membros veem) ou
# REPO=.github (público, quando o projeto abrir). Conteúdo: scripts/github/README-perfil-org.md → profile/README.md.
set -euo pipefail
P="$(cd "$(dirname "$0")/../.." && pwd)"; O=${GH_DONO:-Brisa-OS}; R=${REPO:-.github-private}; W=${GH_TRABALHO:-$HOME/build/ainol-a13/github}/$R
export GIT_AUTHOR_NAME="Alan Grossi" GIT_COMMITTER_NAME="Alan Grossi"
export GIT_AUTHOR_EMAIL="296018867+themaxalan-dot@users.noreply.github.com" GIT_COMMITTER_EMAIL="296018867+themaxalan-dot@users.noreply.github.com"
V=--private; [ "$R" = .github ] && V=--public
gh repo view "$O/$R" >/dev/null 2>&1 || gh repo create "$O/$R" $V --description "Página de entrada da organização Brisa-OS" >/dev/null
mkdir -p "$W/profile"; [ -d "$W/.git" ] || { git -C "$W" init -q -b main; git -C "$W" remote add origin "git@github.com:$O/$R.git"; }
cp "$P/scripts/github/README-perfil-org.md" "$W/profile/README.md"
cd "$W"; git add -A
git diff --cached --quiet || { git commit -q -m "Perfil da organização" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"; git push -q -u origin main; }
echo "perfil: https://github.com/$O"
