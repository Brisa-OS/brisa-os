#!/usr/bin/env bash
# entra-fel.sh — coloca o tablet em FEL agora que ele dá boot sozinho pela NAND (fase 4, 28/11).
# Reinicia o tablet (SSH; se não houver rede, pelo console USB do Linux), espera o U-Boot da NAND aparecer
# no USB (console ACM, id 1f3a:1010) durante o BOOTDELAY=3, interrompe a contagem e manda
# "nand erase 0 0x800000; reset" (sem SPL a ROM cai no FEL). Termina quando o sunxi-fel enxerga a placa.
# Uso: scripts/entra-fel.sh [--sem-reboot]   (cabo USB ligado ao notebook)
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
if [ "${1:-}" != "--sem-reboot" ]; then
  # método principal: apaga as cópias do SPL (partição "spl", mtd0) e reinicia: sem SPL a ROM cai no FEL;
  # o 14-grava-boot-nand.sh regrava o SPL. O UBI não é tocado. (A flag no AXP209 + "go 0xffff0020" travava.)
  if timeout 30 "$PROJ/scripts/ssh-tablet.sh" 'M=$(sed -n "s/^mtd\([0-9]*\):.*\"spl\"$/\1/p" /proc/mtd); [ -n "$M" ] && flash_erase -q /dev/mtd$M 0 0; sync; (sleep 1; reboot) >/dev/null 2>&1 &' >/dev/null 2>&1; then
    echo "SPL apagado e reboot pedido por SSH"
  elif [ -c /dev/ttyACM0 ]; then
    stty -F /dev/ttyACM0 115200 raw -echo 2>/dev/null; printf '\nM=$(sed -n "s/^mtd\\([0-9]*\\):.*\\"spl\\"$/\\1/p" /proc/mtd); flash_erase -q /dev/mtd$M 0 0; sync; (sleep 1; reboot) &\n' > /dev/ttyACM0; echo "SPL apagado + reboot pelo console USB"
  else
    echo "sem SSH e sem console USB: desligue e ligue o tablet (o script espera o U-Boot)"
  fi
fi
# U_BOOT_ANTIGO=1: o U-Boot na NAND ainda é o de console USB (sem flag): vai direto para a interrupção
[ -n "${U_BOOT_ANTIGO:-}" ] || for i in $(seq 25); do timeout 3 sunxi-fel version >/dev/null 2>&1 && { echo "== tablet em FEL"; sunxi-fel version; exit 0; }; sleep 1; done
echo "sem FEL pela flag: tentando interromper um U-Boot com console USB (versão antiga)"
python3 -I - <<'PYEOF'
import os, sys, time, glob, termios, subprocess
fim = time.time() + 120
def uboot_presente():
    return '1f3a:1010' in subprocess.run(['lsusb'], capture_output=True, text=True).stdout
# espera o U-Boot (console ACM do U-Boot = 1f3a:1010; o do Linux = 0525:a4a7) e insiste até o tty aceitar:
# na troca Linux -> U-Boot o nó antigo dá erro de E/S (28/11)
enviado = False
while time.time() < fim and not enviado:
    if not uboot_presente():
        time.sleep(0.2); continue
    for dev in sorted(glob.glob('/dev/ttyACM*')):
        try:
            fd = os.open(dev, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
            a = termios.tcgetattr(fd); a[0] = a[1] = a[3] = 0; termios.tcsetattr(fd, termios.TCSANOW, a)
            for _ in range(8):
                os.write(fd, b'\r'); time.sleep(0.1)
            # APAGAR_SPL=1: em vez de pular para o FEL (que trava se o U-Boot usa o USB), apaga as cópias do
            # SPL (0-8 MiB) e reinicia: sem SPL a ROM cai no FEL. O UBI não é tocado. (28/11)
            cmd = b'nand erase 0 0x800000; reset\r'   # o go 0xffff0020 trava o A13
            os.write(fd, cmd); time.sleep(0.3); os.close(fd)
            print('comando de FEL enviado ao U-Boot (' + dev + ')'); enviado = True; break
        except OSError:
            time.sleep(0.2)
if not enviado:
    print('U-Boot nao apareceu/aceitou no USB'); sys.exit(1)
PYEOF
for i in $(seq 20); do timeout 3 sunxi-fel version >/dev/null 2>&1 && { echo "== tablet em FEL"; sunxi-fel version; exit 0; }; sleep 1; done
echo "== não entrou em FEL"; exit 2
