#!/bin/bash
# reescreve.sh <repo...>: histórico → 1 commit órfão limpo; tags das Releases movidas para o commit novo (PATCH git/refs)
# Uso só com autorização do Alan (reescreve o histórico público). 24/12: barrado pelo controle de permissões, aguardando OK.
set -euo pipefail
W=~/build/ainol-a13/github
for r in "$@"; do
  cd "$W/$r"; echo "== $r"
  git diff --quiet && git diff --cached --quiet || { echo "   sujo, pulado"; continue; }
  git checkout -q --orphan limpo; git add -A
  git commit -q -m "Brisa: publicação inicial (histórico limpo, 24/12/2026)" -m "Sem docs/ nem CLAUDE.md (decisão de 24/12)." -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
  git branch -M limpo main; git push -q -f origin main
  novo=$(git rev-parse HEAD)
  for t in $(gh api repos/Brisa-OS/$r/tags -q '.[].name'); do
    gh api -X PATCH repos/Brisa-OS/$r/git/refs/tags/$t -f sha=$novo -F force=true >/dev/null && echo "   tag $t → ${novo:0:10}"
  done
  git tag -l | xargs -r git tag -d >/dev/null; git reflog expire --expire=now --all; git gc -q --prune=now
  echo "   commits: $(git rev-list --count --all)"
done
