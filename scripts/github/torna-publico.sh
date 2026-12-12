#!/bin/bash
# Torna o projeto público (decisão do autor): página de entrada pública (.github) + todos os repositórios da Brisa-OS.
set -euo pipefail
cd "$(dirname "$0")/../.."
REPO=.github scripts/github/publica-perfil.sh
for r in $(gh repo list Brisa-OS --limit 60 --json name --jq '.[].name' | grep -v '^\.github'); do
  # pela API (o gh 2.45 não tem --accept-visibility-change-consequences)
  gh api -X PATCH "repos/Brisa-OS/$r" -f visibility=public --jq '"público: " + .name'
done
gh repo list Brisa-OS --limit 60 --json name,visibility --jq 'group_by(.visibility)[] | "\(.[0].visibility): \(length)"'
