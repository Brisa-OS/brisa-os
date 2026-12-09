#!/usr/bin/env bash
# Extrai das imagens LiveSuit A13 do NAS: sys_config.fex, driver gslX680 e firmwares GSL
# (formato silead mainline), e verifica a presença de driver MT7601.
# Somente leitura no NAS; trabalho em disco local; resultados em build/firmwares/<slug>/.
# Requer: awimage (awutils, revisado e compilado; fonte e binário no NAS em ferramentas/awutils), 7z, debugfs.
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
TAB="$(cd "$PROJ/.." && pwd)"
A13="$TAB/2. Generic Firmware -  Por Processador/AllWinner A10 - A13 - A20/AllWinner A13"
WORK="${WORK:-$HOME/build/ainol-a13}/fw"
AWIMAGE="${AWIMAGE:-$(dirname "$0")/../ferramentas/awutils/awimage}"
RES="$PROJ/firmwares/extraidos"
mkdir -p "$WORK" "$RES" "$PROJ/logs"
LOG="$PROJ/logs/05-extrair-firmwares-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$LOG") 2>&1

# fonte|slug  (fonte = .img ou arquivo compactado contendo um .img)
FONTES=(
  "$A13/hero tab a13 q8 gsl 1680 ore v2.6 11-01-2013.img|hero-q8-v2.6"
  "$A13/t730-mainboard-v6.1 a13 gtide-t730-v1.0 gls1680-rtl8188ctv-kyt-053-v2.0-7660 wifi+bt+sim+2g+2cam bigm_2.img|t730-v6.1"
  "$A13/f761k-mainboard-v3.0.0/F761K-MAINBOARD-V3.0.0 WIFI+BT+SIM+2CAM.img|f761k-v3.0"
  "$A13/Allwinner A13 Generic/Allwinner_A13_Q8_v2.6_11012013.zip|q8-v2.6-generic"
  "$A13/A13+Q88+software+0309-gsl1680..20121108-Q8-V0709.rar|q88-0309-v0709"
  "$A13/A13_Q8_V6.6_20130625_OCOCCI_GSL1680_ARD10_rtl8188_2cam_siv121d_by_sassylinn.rar|q8-v6.6-ococci"
  "$A13/A13_Android_for_A13_allwinner_4.0.4_21102012_[TechKnowForum.net].7z|a13-404-techknow"
  "$A13/a13 ktf2227p.rar|a13-ktf2227p"
  "$TAB/730-Alphard-A13-touchgsl1680-7-inch-RTL8188.rar|alphard-730"
  "$TAB/Genesis GT-7200 SKMtek/GT7200_A702HW_A13_AAAAAAZAXXXA_RB1_V106_20120721.img|genesis-gt7200"
)

RESUMO="$RES/RESUMO.tsv"
[ -f "$RES/RESUMO.tsv" ] || printf "slug\tandroid\tctp_name\tctp_addr\tctp_max_xy\tgsl_ko\tfirmwares\tmt7601\twifi_ko\n" > "$RESUMO"

for item in "${FONTES[@]}"; do
  src="${item%|*}"; slug="${item##*|}"
  echo; echo "################ $slug"
  W="$WORK/$slug"; R="$RES/$slug"
  if [ -f "$R/.ok" ]; then echo "já processado"; continue; fi
  rm -rf "$W"; mkdir -p "$W/arq" "$W/out" "$R"
  [ -f "$src" ] || { echo "fonte ausente: $src"; continue; }
  sha256sum "$src" | awk '{print $1}' > "$R/fonte.sha256"; echo "$src" > "$R/fonte.txt"

  img="$src"
  case "$src" in
    *.img) ;;
    *.rar) if command -v unrar >/dev/null; then unrar x -o+ -inul "$src" "$W/arq/" || { echo "falha unrar"; continue; }
           else 7z x -y -o"$W/arq" "$src" >/dev/null || { echo "falha ao descompactar (7z sem codec RAR: instalar unrar)"; continue; }; fi
           img="$(find "$W/arq" -type f -size +50M -printf '%s %p\n' | sort -n | tail -1 | cut -d' ' -f2-)" ;;
    *) 7z x -y -o"$W/arq" "$src" >/dev/null || { echo "falha ao descompactar"; continue; }
       img="$(find "$W/arq" -type f -size +50M -printf '%s %p\n' | sort -n | tail -1 | cut -d' ' -f2-)" ;;
  esac
  [ -n "$img" ] && [ -f "$img" ] || { echo "nenhum .img"; continue; }

  # awimage grava o destino relativo ao cwd
  ( cd "$W/out" && "$AWIMAGE" -u "$img" dump >/dev/null 2>&1 )
  D="$W/out/dump"
  [ -d "$D" ] || { echo "awimage falhou"; continue; }

  cfg="$(ls "$D" | grep -E 'SYS_CONFIG100000$' | head -1)"
  [ -n "$cfg" ] && iconv -f gbk -t utf-8 -c "$D/$cfg" | tr -d '\r' > "$R/sys_config.fex"
  sec() { awk -v s="[$1]" '$0==s{p=1;next} /^\[/{p=0} p&&!/^;/&&NF' "$R/sys_config.fex" 2>/dev/null; }
  val() { sec "$1" | awk -F= -v k="$2" '{gsub(/[ \t]/,"",$1)} $1==k{sub(/^[ \t]+/,"",$2); print $2; exit}'; }
  sec ctp_para > "$R/ctp_para.txt"; sec lcd0_para > "$R/lcd0_para.txt"; sec dram_para > "$R/dram_para.txt"

  sys="$D/$(ls "$D" | grep -E '^RFSFAT16_SYSTEM_0+$' | head -1)"
  boot="$D/$(ls "$D" | grep -E '^RFSFAT16_BOOT_0+$' | head -1)"
  android="?"
  if [ -f "$sys" ] && file "$sys" | grep -q "Android sparse"; then
    python3 -I "$PROJ/scripts/simg2img.py" "$sys" "$W/system.raw" && sys="$W/system.raw"
  fi
  if [ -f "$sys" ]; then
    debugfs -c -R "cat /build.prop" "$sys" 2>/dev/null > "$R/build.prop"
    android="$(grep -m1 '^ro.build.version.release=' "$R/build.prop" | cut -d= -f2)"
    debugfs -c -R "ls -p /vendor/modules" "$sys" 2>/dev/null | awk -F/ '$6!=""{print $6}' > "$R/vendor_modules.txt"
    debugfs -c -R "ls -p /system/lib/modules" "$sys" 2>/dev/null | awk -F/ '$6!=""{print $6}' >> "$R/vendor_modules.txt"
  fi
  # ramdisk do boot.img (alguns firmwares põem os .ko de touch nele)
  if [ -f "$boot" ]; then
    python3 -I - "$boot" "$W/ramdisk.cpio.gz" <<'PY'
import struct,sys
d=open(sys.argv[1],'rb').read()
if d[:8]==b'ANDROID!':
    ks,ka,rs,ra=struct.unpack_from('<IIII',d,8); ps=struct.unpack_from('<I',d,36)[0]
    o=ps+((ks+ps-1)//ps)*ps; open(sys.argv[2],'wb').write(d[o:o+rs])
PY
    mkdir -p "$W/ramdisk"
    ( cd "$W/ramdisk" && zcat "$W/ramdisk.cpio.gz" 2>/dev/null | cpio -id --no-absolute-filenames --quiet 2>/dev/null )
    find "$W/ramdisk" -name '*.ko' -printf 'ramdisk:%P\n' >> "$R/vendor_modules.txt"
  fi

  gslko=""; fws=""
  while read -r m; do
    case "$m" in
      ramdisk:*) p="$W/ramdisk/${m#ramdisk:}"; cp "$p" "$R/" ;;
      *) for dir in /vendor/modules /system/lib/modules; do
           debugfs -c -R "dump $dir/$m $W/mod.tmp" "$sys" >/dev/null 2>&1 && [ -s "$W/mod.tmp" ] && mv "$W/mod.tmp" "$R/$m" && break
         done ;;
    esac
    b="$(basename "${m#ramdisk:}")"
    gslko="$gslko $b"
    out="$(python3 -I "$PROJ/scripts/gsl_extract.py" "$R/$b" "$R/fw" "$slug-${b%.ko}" 2>&1)" && \
      fws="$fws $(echo "$out" | awk '{print $1}' | tr '\n' ' ')"
    echo "$out"
  done < <(grep -iE 'gsl' "$R/vendor_modules.txt" 2>/dev/null | sort -u)

  mt="não"; wk="$(grep -iE '8188|8192|7601|mt7|rt5370|bcm|ar6|esp|8723' "$R/vendor_modules.txt" 2>/dev/null | sed 's/^ramdisk://' | tr '\n' ' ')"
  grep -qi 7601 "$R/vendor_modules.txt" 2>/dev/null && mt="SIM"

  printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" "$slug" "$android" "$(val ctp_para ctp_name)" "$(val ctp_para ctp_twi_addr)" \
    "$(val ctp_para ctp_screen_max_x)x$(val ctp_para ctp_screen_max_y)" "${gslko# }" "${fws# }" "$mt" "$wk" | tee -a "$RESUMO"
  touch "$R/.ok"
  rm -rf "$W"   # libera disco (imagens descompactadas têm centenas de MB)
done
( cd "$RES" && find . -name '*.fw' -exec sha256sum {} + | sort > SHA256SUMS-fw )
echo; echo "== Resumo: $RESUMO"; column -t -s$'\t' "$RESUMO"
