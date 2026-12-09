#!/usr/bin/env bash
# Fase 1 + Fase 2: contato via FEL, backups e teste de DRAM.
# SOMENTE RAM. Não grava NAND nem microSD. Não usa sudo (regra udev 0666 para 1f3a:efe8).
#
# Uso: scripts/02-fel-contato-e-dram.sh [--espera MIN] [--sem-uboot]
#   --espera MIN  minutos aguardando a placa aparecer em FEL (padrão 30)
#   --sem-uboot   não carrega o U-Boot completo no final
#   --variante vN usa build/uboot-variantes/vN (ver 09-build-spl-variantes.sh)
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
UB="$PROJ/build/uboot"
BK="$PROJ/backups"
ESPERA=30; CARREGA_UBOOT=1; SPL=""
while [ $# -gt 0 ]; do
  case "$1" in
    --espera) ESPERA="$2"; shift 2;;
    --sem-uboot) CARREGA_UBOOT=0; shift;;
    --variante) UB="$PROJ/build/uboot-variantes/$2"; shift 2;;
    *) echo "opção desconhecida: $1"; exit 2;;
  esac
done
mkdir -p "$PROJ/logs" "$BK"
TS="$(date +%Y%m%d-%H%M%S)"
LOG="$PROJ/logs/02-fel-dram-$TS.log"
exec > >(tee "$LOG") 2>&1
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
FALHAS=0
passo() { echo; echo "=== [$(date +%T)] $*"; }
fel() { sunxi-fel "$@"; }

[ -f "$UB/sunxi-spl.bin" ] || { echo "Falta $UB/sunxi-spl.bin: rode scripts/01-build-uboot.sh"; exit 1; }

passo "Aguardando placa em FEL (1f3a:efe8) por até $ESPERA min"
fim=$(( $(date +%s) + ESPERA*60 ))
until timeout 3 sunxi-fel version >/dev/null 2>&1; do
  [ "$(date +%s)" -ge "$fim" ] && { echo "TIMEOUT: placa não apareceu em FEL."; exit 3; }
  sleep 2
done
lsusb -d 1f3a:efe8

# ---------------- Fase 1 ----------------
passo "sunxi-fel version"
VER="$(fel version 2>&1)"; echo "$VER"
echo "$VER" | grep -q "A13\|00162500" || { echo "ATENÇÃO: SoC não reconhecido como A13 (esperado 0x1625). Abortando."; exit 4; }

passo "SID (ID único do chip)"
fel sid | tee "$BK/sid-$TS.txt"

passo "Dump da SRAM A1/A2 (0x0000-0x7FFF)"
fel read 0x0 0x8000 "$BK/sram-$TS.bin" && ls -l "$BK/sram-$TS.bin"

# ---------------- Fase 2 ----------------
passo "SPL ($UB): inicializa AXP209 + DRAM"; cat "$UB/params.txt" 2>/dev/null; echo
if ! fel -v spl "$UB/sunxi-spl.bin"; then
  echo "FALHA: SPL não retornou. DRAM/PMIC não inicializou."; exit 5
fi

passo "Leitura dos registradores do controlador DRAM (0x01c01000)"
fel hexdump 0x01c01000 0x40 || true

# Teste: blocos aleatórios de 256 KiB espalhados pelos 512 MiB.
# Grava TODOS primeiro e só depois lê: se houver aliasing (RAM menor que 512 MiB
# ou linha de endereço quebrada), um bloco sobrescreve outro e a comparação falha.
BLK=$((256*1024))
OFFS=(0x00000000 0x00100000 0x01000000 0x04000000 0x08000000 0x0FF00000
      0x10000000 0x10100000 0x14000000 0x18000000 0x1C000000 0x1FFC0000)
# 0x40000000 é a base da DRAM no A13. Evitar a região onde o SPL/FEL roda? SPL está na SRAM; DRAM livre.
passo "Gerando ${#OFFS[@]} padrões aleatórios de $((BLK/1024)) KiB"
for i in "${!OFFS[@]}"; do head -c $BLK /dev/urandom > "$TMP/p$i.bin"; done
# também padrões fixos que pegam bits de dado travados
python3 -c "import sys;sys.stdout.buffer.write(bytes([0x55,0xAA,0x00,0xFF])*($BLK//4))" > "$TMP/fixo.bin"

passo "Escrevendo padrões"
for i in "${!OFFS[@]}"; do
  a=$(printf "0x%08x" $((0x40000000 + OFFS[i])))
  fel write "$a" "$TMP/p$i.bin" || { echo "erro de escrita em $a"; FALHAS=$((FALHAS+1)); }
done

passo "Lendo e comparando"
for i in "${!OFFS[@]}"; do
  a=$(printf "0x%08x" $((0x40000000 + OFFS[i])))
  fel read "$a" $BLK "$TMP/r$i.bin"
  if cmp -s "$TMP/p$i.bin" "$TMP/r$i.bin"; then
    echo "OK    $a"
  else
    n=$(cmp -l "$TMP/p$i.bin" "$TMP/r$i.bin" 2>/dev/null | wc -l)
    echo "FALHA $a  ($n bytes diferentes)"; FALHAS=$((FALHAS+1))
    cmp -l "$TMP/p$i.bin" "$TMP/r$i.bin" | head -5
  fi
done

passo "Padrão fixo 55/AA/00/FF em 0x50000000"
fel write 0x50000000 "$TMP/fixo.bin" && fel read 0x50000000 $BLK "$TMP/rfixo.bin"
if cmp -s "$TMP/fixo.bin" "$TMP/rfixo.bin"; then echo "OK"; else echo "FALHA padrão fixo"; FALHAS=$((FALHAS+1)); fi

echo
if [ "$FALHAS" -eq 0 ]; then
  echo "########## RESULTADO: DRAM OK (512 MiB, sem aliasing, sem bits travados) ##########"
else
  echo "########## RESULTADO: DRAM COM $FALHAS FALHA(S) ##########"
  exit 6
fi

if [ "$CARREGA_UBOOT" -eq 1 ]; then
  passo "Carregando U-Boot completo via FEL (o LCD deve mostrar o console com 'DRAM: 512 MiB')"
  fel uboot "$UB/u-boot-sunxi-with-spl.bin" || echo "aviso: sunxi-fel uboot retornou erro (normal se a placa sair do FEL)"
  echo "Após isso a placa sai do FEL. Para repetir, desligar/religar (cai em FEL de novo sem SO)."
fi
echo "== fim. Log: $LOG"
