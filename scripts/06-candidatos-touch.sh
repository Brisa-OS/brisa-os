#!/usr/bin/env bash
# Monta /lib/firmware/silead/cand/ no overlay do Buildroot com os firmwares GSL únicos
# (por sha256) extraídos em firmwares/extraidos/ e espelha em firmwares/touch-gsl1680/. Prioriza imagens cujo sys_config declara gsl1680.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
F="$PROJ/firmwares/extraidos"
T="$PROJ/firmwares/touch-gsl1680"
C="$PROJ/buildroot-ext/board/ainol-novo7/rootfs_overlay/lib/firmware/silead/cand"
rm -rf "$C" "$T"; mkdir -p "$C" "$T"
printf "candidato\tsha256\timagem_origem\tdriver_e_tabela\n" > "$T/ORIGEM.tsv"
( cd "$F" && find . -name '*.fw' ! -name '*_CFG.fw' -exec sha256sum {} + | sort > SHA256SUMS-fw )
# ordem: q8-v6.6-ococci (ctp gsl1680 @0x40) primeiro, depois alfabética
awk '{print $2}' "$F/SHA256SUMS-fw" | awk -F/ '{print ($2=="q8-v6.6-ococci"?"0":"1") "\t" $0}' | sort | cut -f2 > /tmp/.cand.$$
declare -A visto; i=0
while read -r f; do
  h=$(sha256sum "$F/$f" | cut -c1-64)
  [ -n "${visto[$h]:-}" ] && continue; visto[$h]=1
  i=$((i+1)); n=$(printf "%02d-%s" "$i" "$(basename "$f")")
  cp "$F/$f" "$C/$n"; cp "$F/$f" "$T/$n"; echo "$n"
  slug=$(echo "$f" | cut -d/ -f2); printf "%s\t%s\t%s\t%s\n" "$n" "$h" "$slug" "$(basename "$f" .fw | sed "s/^$slug-//")" >> "$T/ORIGEM.tsv"
done < /tmp/.cand.$$
rm -f /tmp/.cand.$$
( cd "$T" && sha256sum -- *.fw > SHA256SUMS )
echo "== $i candidatos em $C e $T"
