#!/usr/bin/env bash
# Trilha A: Linux leve (Buildroot) para microSD + initramfs para teste via FEL.
# Build em disco local; imagens copiadas para build/linux/.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$HOME/build/ainol-a13}"
BR_TAG="${BR_TAG:-2024.02.6}"
OUT="${OUT:-$WORK/br-out-weston}"
# VERTENTE=leve (padrão: Xorg+Matchbox+GPU, sem Weston na imagem) | mobile (com a sessão Weston).
# As duas saem do MESMO build (disco pequeno): na leve, o que só o Weston usa sai da imagem.
VERTENTE="${VERTENTE:-leve}"
DEST="${DEST:-$PROJ/build/linux-$VERTENTE}"
KVER="${KVER-6.12.119}"   # padrão desde a BETA 0.2; KVER= (vazio) volta ao 6.1 do defconfig
# KVER=6.12.x  troca a versão do kernel (DTS em allwinner/ a partir do 6.5)
mkdir -p "$WORK" "$PROJ/logs"
LOG="$PROJ/logs/03-build-linux-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1
echo "== Buildroot $BR_TAG, saída $OUT"
if [ ! -d "$WORK/buildroot/.git" ]; then
  git clone --depth 1 --branch "$BR_TAG" https://gitlab.com/buildroot.org/buildroot.git "$WORK/buildroot"
fi
# idiomas (15/12, docs/19-idiomas.md): confere os catálogos de tradução; só AVISA (nunca interrompe o build)
if ! python3 "$PROJ/scripts/idioma.py" verificar > "/tmp/idioma-verificar.$$" 2>&1; then
  echo "== AVISO (idiomas): catálogos com problema, o build segue (textos podem sair em português):"; cat "/tmp/idioma-verificar.$$"
else
  tail -1 "/tmp/idioma-verificar.$$" | sed 's/^/== idiomas: /'
fi
rm -f "/tmp/idioma-verificar.$$"
# external no disco local (o NAS CIFS não lida bem com os symlinks/timestamps do build)
EXT="$WORK/buildroot-ext${KVER:+-k${KVER%.*}}"; EXT="${EXT//./}"
rsync -a --delete "$PROJ/buildroot-ext/" "$EXT/"
# projetos à parte (docs/14): só o código dos clientes entra no build (o tela.mk aponta para $EXT/../projetos/...)
[ -d "$PROJ/projetos" ] && rsync -a --delete --exclude "servidor/" --exclude "coletor/" --exclude "docs/" "$PROJ/projetos/" "$WORK/projetos/"
# kernel >= 6.5: DTS do sunxi mudou para arch/arm/boot/dts/allwinner/
[ -n "${KVER:-}" ] && sed -i 's|#include "sun5i-a13-q8-tablet.dts"|#include "allwinner/sun5i-a13-q8-tablet.dts"|' "$EXT/board/ainol-novo7/sun5i-a13-ainol-novo7.dts"
cd "$WORK/buildroot"
make O="$OUT" BR2_EXTERNAL="$EXT" ainol_novo7_defconfig
# FRAG=arquivo: acrescenta opções ao defconfig (ex.: buildroot-ext/configs/weston.fragment)
FRAG="${FRAG-$PROJ/buildroot-ext/configs/gpu.fragment}"  # padrão: GPU (Mesa/lima) para as duas vertentes
if [ -n "${FRAG:-}" ]; then cat "$FRAG" >> "$OUT/.config"; make O="$OUT" olddefconfig; fi
if [ -n "${KVER:-}" ]; then
  sed -i -e "s|^BR2_LINUX_KERNEL_CUSTOM_VERSION_VALUE=.*|BR2_LINUX_KERNEL_CUSTOM_VERSION_VALUE=\"$KVER\"|" \
         -e 's|^BR2_LINUX_KERNEL_INTREE_DTS_NAME=.*|BR2_LINUX_KERNEL_INTREE_DTS_NAME="allwinner/sun5i-a13-q8-tablet"|' "$OUT/.config"
  make O="$OUT" olddefconfig
fi
# Overlay privado (09/12): o que é só da casa do autor (chave SSH, loja.conf com o NAS, brisa-local.conf) fica em
# privado/overlay/ (fora do GitHub) e entra por cima do overlay público. PUBLICO=1 compila sem ele. A imagem
# publicada no GitHub sai deste mesmo build, sem esses arquivos (scripts/18-imagem-publica.py).
if [ "${PUBLICO:-0}" != 1 ] && [ -d "$PROJ/privado/overlay" ]; then
  rsync -a --delete "$PROJ/privado/overlay/" "$WORK/privado-overlay/"
  sed -i "s|^BR2_ROOTFS_OVERLAY=.*|BR2_ROOTFS_OVERLAY=\"$EXT/board/ainol-novo7/rootfs_overlay $WORK/privado-overlay\"|" "$OUT/.config"
  make O="$OUT" olddefconfig
  echo "== overlay privado: $(cd "$WORK/privado-overlay" && find . -type f | tr '\n' ' ')"
else
  rm -f "$OUT/target/root/.ssh/authorized_keys" "$OUT/target/etc/brisa-local.conf"   # o Buildroot não apaga sozinho
fi
# Planos de fundo (23/12, docs/34 §10): imagens sem licença clara ficam em privado/fundos (fora do GitHub) e entram só
# no pacote da loja brisa-fundos (SITE = $WORK/privado-fundos). PUBLICO=1 ou sem a pasta: pasta vazia (pacote vazio).
mkdir -p "$WORK/privado-fundos" "$WORK/.vazio"
if [ "${PUBLICO:-0}" != 1 ] && [ -d "$PROJ/privado/fundos/imagens" ]; then
  rsync -a --delete --exclude lista.txt "$PROJ/privado/fundos/" "$WORK/privado-fundos/"
else
  rsync -a --delete "$WORK/.vazio/" "$WORK/privado-fundos/"
fi
# Vertentes: o Weston é sempre compilado; na leve, os pacotes que só ele usa saem da imagem
make -s --no-print-directory O="$OUT" show-info > "$OUT/vertente-sem-weston.json"
cat "$PROJ/buildroot-ext/configs/weston.fragment" >> "$OUT/.config"; make O="$OUT" olddefconfig
make -s --no-print-directory O="$OUT" show-info > "$OUT/vertente-com-weston.json"
if [ "$VERTENTE" = leve ]; then
  python3 "$PROJ/scripts/loja.py" excluir "$OUT/vertente-sem-weston.json" "$OUT/vertente-com-weston.json" /nao-existe 2>&1 > "$OUT/vertente-excluir.txt" | sed 's/^loja:/vertente leve:/'
else
  : > "$OUT/vertente-excluir.txt"
fi
echo "== vertente $VERTENTE -> $DEST"
# Loja de aplicativos (LOJA=0 desliga): os apps das receitas entram no build, mas saem da imagem
# (post-fakeroot.sh) e viram pacotes em loja/ (scripts/loja.py)
if [ "${LOJA:-1}" = 1 ]; then
  make -s --no-print-directory O="$OUT" show-info > "$OUT/loja-info-base.json"
  python3 "$PROJ/scripts/loja.py" fragmento "$EXT/loja/receitas" >> "$OUT/.config"
  make O="$OUT" olddefconfig
  make -s --no-print-directory O="$OUT" show-info > "$OUT/loja-info.json"
  python3 "$PROJ/scripts/loja.py" excluir "$OUT/loja-info-base.json" "$OUT/loja-info.json" "$EXT/loja/receitas" > "$OUT/loja-excluir.txt"
else
  : > "$OUT/loja-excluir.txt"
fi
# pacotes que saíram da config mas deixaram arquivos no target (o Buildroot não apaga): fora da imagem
INFO="$OUT/loja-info.json"; [ -f "$INFO" ] && [ "${LOJA:-1}" = 1 ] || INFO="$OUT/vertente-com-weston.json"
[ -f "$OUT/build/packages-file-list.txt" ] && python3 "$PROJ/scripts/loja.py" orfaos "$OUT/build/packages-file-list.txt" "$INFO" > "$OUT/orfaos-excluir.txt"
# pacotes locais (buildroot-ext/package): o Buildroot não percebe mudança no código-fonte deles,
# então sempre recompila (segundos cada)
# Recompila do zero: os pacotes com código nosso (SITE_METHOD local) sempre; os baixados (jogos, núcleos, dados)
# só quando algo na pasta do pacote mudou desde a última instalação. Antes do dirclean apaga do target o que o
# pacote instalou: reinstalar por cima deixa arquivos idênticos que o Buildroot não atribui ao pacote, e aí a
# loja não os leva e eles vazam para a imagem (08/12: dados do XMoto/OpenTTD/Cave Story/Brogue na imagem de 64 MB).
for p in $(ls "$EXT/package"); do
  mk=$(ls "$EXT/package/$p"/*.mk 2>/dev/null | head -1 || true); [ -n "$mk" ] || continue
  d=$(ls -d "$OUT/build/$p"-[0-9a-f]* "$OUT/build/$p-custom" 2>/dev/null | head -1 || true)
  if ! grep -q "SITE_METHOD *= *local" "$mk" && [ -n "$d" ] && [ -f "$d/.stamp_target_installed" ] \
     && [ -z "$(find "$EXT/package/$p" -newer "$d/.stamp_target_installed" -print -quit)" ]; then continue; fi
  if [ -n "$d" ] && [ -f "$d/.files-list.txt" ]; then
    sed 's/^[^,]*,//' "$d/.files-list.txt" | while IFS= read -r f; do rm -f "$OUT/target/$f"; done
  fi
  LIMPAR="${LIMPAR:-} $p-dirclean"
done
# 18/12: um make só para todos os dirclean (antes: um make por pacote, ~15 s de leitura dos .mk cada = ~10 min)
[ -n "${LIMPAR:-}" ] && { make -s O="$OUT" $LIMPAR >/dev/null 2>&1 || true; }
make O="$OUT" -j"$(nproc)" ${1:-}
# DTS próprio mudou? O Buildroot não recompila o DTB sozinho (armadilha conhecida). Compila SÓ o DTB no kernel já
# construído (19/12): não religa o vmlinux, então a versão do kernel (e a compatibilidade com o K0 da NAND) não muda.
KD=$(ls -d "$OUT"/build/linux-[0-9]* 2>/dev/null | head -1 || true)
DTS="$EXT/board/ainol-novo7/sun5i-a13-ainol-novo7.dts"
if [ -n "$KD" ] && [ -f "$KD/vmlinux" ] && ! cmp -s "$DTS" "$KD/arch/arm/boot/dts/sun5i-a13-ainol-novo7.dts"; then
  cp -f "$DTS" "$KD/arch/arm/boot/dts/"
  CROSS=$(ls "$OUT"/host/bin/arm-*linux*-gcc | head -1); CROSS="${CROSS%gcc}"
  make -C "$KD" ARCH=arm CROSS_COMPILE="$CROSS" sun5i-a13-ainol-novo7.dtb
  for d in "$OUT/images" "$OUT/target/boot"; do [ -d "$d" ] && cp -f "$KD/arch/arm/boot/dts/sun5i-a13-ainol-novo7.dtb" "$d/"; done
  echo "== DTB recompilado (DTS mudou; kernel intacto: $(sed -n 's/^#define UTS_VERSION "\(.*\)"/\1/p' "$KD/include/generated/utsversion.h"))"
fi
# 23/12: opção do linux.fragment com nome errado (ex.: USB_G_CDC_COMPOSITE, que no 6.12 se chama USB_CDC_COMPOSITE) é
# ignorada calada pelo kconfig: o kernel saiu SEM gadget USB (sem console). Toda linha CONFIG_X=y|m do fragmento tem de
# estar no .config do kernel; senão aborta (código 5) antes de empacotar/publicar.
if [ -n "$KD" ] && [ -f "$KD/.config" ]; then
  FALTA=$(grep -E '^CONFIG_[A-Z0-9_]+=[ym]$' "$EXT/board/ainol-novo7/linux.fragment" | while read -r l; do grep -qx "$l" "$KD/.config" || echo "$l"; done)
  if [ -n "$FALTA" ]; then echo "### ERRO: opções do linux.fragment fora do .config do kernel (nome errado ou dependência):"; echo "$FALTA"; exit 5; fi
fi
[ "${LOJA:-1}" = 1 ] && python3 "$PROJ/scripts/loja.py" empacotar "$OUT" "$EXT/loja/receitas" "$PROJ/loja"
# apps aposentados (receitas movidas para receitas-fora): o lojactl remove dos tablets ao atualizar o catálogo (29/11)
[ "${LOJA:-1}" = 1 ] && for r in "$EXT"/loja/receitas-fora/*.receita; do [ -f "$r" ] && basename "$r" .receita; done > "$PROJ/loja/retirados.lista"
I="$OUT/images"
ls -l "$I"
# Guarda contra vazamento de apps da loja na imagem (diretriz do Alan, 15/12): a imagem não pode crescer mais de
# 2 MB em relação à anterior sem explicação. Crescimento esperado (pacote novo no sistema base): TAMANHO_OK=1.
if [ -f "$DEST/rootfs.cpio.uboot" ] && [ "${TAMANHO_OK:-0}" != 1 ]; then
  a=$(stat -c %s "$DEST/rootfs.cpio.uboot"); n=$(stat -c %s "$I/rootfs.cpio.uboot")
  if [ $((n - a)) -gt $((2*1024*1024)) ]; then
    echo "### ERRO: a imagem cresceu $(( (n-a)/1024/1024 )) MB ($a -> $n bytes): app da loja vazou para a imagem?"
    echo "### Veja os maiores diretórios novos em $OUT/target (ex.: usr/share/<jogo>) e use scripts/dirclean.sh."
    echo "### Se o crescimento é esperado: TAMANHO_OK=1 scripts/03-build-linux.sh"
    exit 4
  fi
fi
mkdir -p "$DEST"; cp -v "$I"/{sdcard.img,zImage,sun5i-a13-ainol-novo7.dtb,rootfs.cpio.uboot,boot-fel.scr,u-boot-sunxi-with-spl.bin,sunxi-spl.bin} "$DEST/"
( cd "$DEST" && sha256sum * > SHA256SUMS )
echo "== OK"
