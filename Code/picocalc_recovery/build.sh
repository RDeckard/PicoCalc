#!/usr/bin/env bash
# Build the resident and the F4 update. No programming or serial I/O.
set -euo pipefail
cd "$(dirname "$0")"
: "${ARDUINO_DIRECTORIES_DATA:=$HOME/.arduino15}"
export ARDUINO_DIRECTORIES_DATA
export STM="$ARDUINO_DIRECTORIES_DATA/packages/STMicroelectronics"
export CORE="$STM/hardware/stm32/2.12.0"
export PATH="$STM/tools/xpack-arm-none-eabi-gcc/14.2.1-1.1/bin:$PATH"
d=$(mktemp -d)
trap 'rm -rf -- "$d"' EXIT
bash build-resident.sh
arduino-cli compile --fqbn STMicroelectronics:stm32:GenF1:pnum=GENERIC_F103R8TX,upload_method=serialMethod \
    --build-property build.flash_offset=0x4000 --build-property upload.maximum_size=64512 \
    --build-path "$d/app" ../picocalc_keyboard
cp "$d/app/picocalc_keyboard.ino.bin" out/app.bin
cp "$d/app/picocalc_keyboard.ino.elf" out/app.elf
arm-none-eabi-nm out/app.elf > "$d/symbols"
grep -E '^20000c00 [bB] .*maintenanceContext' "$d/symbols"
# Declare first-boot confirmation and warm-entry support before computing the CRC.
python3 -c 'from struct import pack; magic=0x324d4350; open("out/app.bin","ab").write(pack("<IIII",0x334d4350,0xccb2bcaf,magic,magic^0xffffffff))'
python3 -B package.py out
