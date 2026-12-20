#!/bin/bash
# build 2 (corsixth REV 4) → verifica-loja → 16 → 18
cd "/media/intel-nas-dados/Embarcados/Tablets/Ainol Novo 7 Rainbow"
# (sem pgrep -f: casava com as próprias shells de espera e travava; a trava do build basta)
L=logs/build-$(date +%Y%m%d-%H%M)-corsix-tick.log
echo "BUILD $L"
flock ~/build/ainol-a13/build.lock scripts/03-build-linux.sh > "$L" 2>&1; r=$?
echo "BUILD fim $r"; tail -2 "$L"; [ $r = 0 ] || exit 1
python3 scripts/verifica-loja.py 2>&1 | tail -3
scripts/16-publica-sistema.sh 2>&1 | tail -4; echo "16 fim ${PIPESTATUS[0]}"
scripts/18-atualiza-tablet-rede.sh 2>&1 | tail -12; echo "18 fim ${PIPESTATUS[0]}"
