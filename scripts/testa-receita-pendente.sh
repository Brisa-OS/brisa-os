#!/usr/bin/env bash
# testa-receita-pendente.sh ID — compila e empacota uma receita de buildroot-ext/loja/receitas-pendentes/ SEM publicar
# (20/12, F3.8 do Brisa Impérios: o Alan aprova antes de ir para a loja do NAS).
#   - roda sob a trava do build (~/build/ainol-a13/build.lock);
#   - liga o pacote só nesta passada (a .config é devolvida no fim; o próximo scripts/03 a refaz do defconfig);
#   - "loja.py verificar" com TODAS as receitas + a pendente (bibliotecas dos ELFs, comandos, Exec ≤ 190);
#   - empacota só a pendente em ~/build/ainol-a13/loja-pendente-ID/loja (nada vai para loja/ do projeto, que é o NAS);
#   - no fim tira do target o que o pacote instalou (scripts/dirclean.sh): nada vaza para a imagem.
# Aprovado: mover ID.receita e ID/ para buildroot-ext/loja/receitas/ e seguir o fluxo normal (03 → 16 → 18).
set -euo pipefail
ID=${1:?uso: testa-receita-pendente.sh ID}
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$HOME/build/ainol-a13}"
OUT="${OUT:-$WORK/br-out-weston}"
EXT="$WORK/buildroot-ext-k612"
T="$WORK/loja-pendente-$ID"
PEND="$PROJ/buildroot-ext/loja/receitas-pendentes"
[ -f "$PEND/$ID.receita" ] || { echo "sem $PEND/$ID.receita"; exit 2; }
PK=$(sed -n 's/^PACOTE="\([^" ]*\).*/\1/p' "$PEND/$ID.receita")   # 1º pacote = o do app (os outros já estão no build)
LOG="$PROJ/logs/testa-receita-$ID-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
exec 9> "$WORK/build.lock"
echo "== esperando a trava do build $(date +%T)"; flock -w 7200 9
echo "== trava ok $(date +%T); pacote $PK"
# código novo no external e nos projetos (sem --delete: quem limpa é o 03)
rsync -a "$PROJ/buildroot-ext/" "$EXT/"
rsync -a --exclude "servidor/" --exclude "coletor/" --exclude "docs/" "$PROJ/projetos/" "$WORK/projetos/"
# o loja.py acha os pacotes locais em <receitas>/../../package: monta essa árvore com um link para o external
R="$T/ext/loja/receitas"; SO="$T/ext/loja/so"
mkdir -p "$R" "$SO" "$T/out" "$T/loja"; ln -sfn "$EXT/package" "$T/ext/package"
cp -a "$EXT/loja/receitas/." "$R/"
cp -a "$PEND/$ID.receita" "$R/"; cp -a "$PEND/$ID.receita" "$SO/"
[ -d "$PEND/$ID" ] && { cp -a "$PEND/$ID" "$R/"; cp -a "$PEND/$ID" "$SO/"; }
cp -a "$OUT/.config" "$T/config.antes"
devolve() { cp -a "$T/config.antes" "$OUT/.config"; echo "== .config devolvida"; "$PROJ/scripts/dirclean.sh" "$PK"; }
trap devolve EXIT
cd "$WORK/buildroot"
python3 "$PROJ/scripts/loja.py" fragmento "$R" >> "$OUT/.config"
make -s O="$OUT" olddefconfig
grep -q "^BR2_PACKAGE_$(echo "$PK" | tr 'a-z-' 'A-Z_')=y" "$OUT/.config" || { echo "pacote $PK não ligou na .config"; exit 3; }
make -s --no-print-directory O="$OUT" show-info > "$T/out/loja-info.json"
python3 "$PROJ/scripts/loja.py" excluir "$OUT/loja-info-base.json" "$T/out/loja-info.json" "$R" > "$T/out/loja-excluir.txt"
"$PROJ/scripts/dirclean.sh" "$PK"
nice -n 15 make O="$OUT" "$PK" 2>&1 | tail -5
# a lista global de arquivos por pacote só é refeita no target-finalize: junta a do pacote novo numa cópia
ln -sfn "$OUT/target" "$T/out/target"
[ -L "$T/out/build" ] && rm -f "$T/out/build"   # rodada antiga deixou um link para o build de verdade
mkdir -p "$T/out/build"
for d in "$OUT"/build/*; do [ "$(basename "$d")" = packages-file-list.txt ] || ln -sfn "$d" "$T/out/build/"; done
{ grep -v "^$PK," "$OUT/build/packages-file-list.txt"; cat "$OUT"/build/"$PK"-*/.files-list.txt; } > "$T/out/build/packages-file-list.txt"
echo "== verificar (todas as receitas + $ID)"
python3 "$PROJ/scripts/loja.py" verificar "$T/out" "$R"
echo "== empacotar só $ID em $T/loja (fora do NAS)"
python3 "$PROJ/scripts/loja.py" empacotar "$T/out" "$SO" "$T/loja"
ls -la "$T/loja/pacotes"
cut -f1-6,11 "$T/loja/loja.lista" 2>/dev/null || true
echo "== fim $(date +%T): nada publicado; pacote em $T/loja"
