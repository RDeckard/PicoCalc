#!/bin/bash
set -euo pipefail
mkdir -p out
arm-none-eabi-gcc -Wall -Wextra -Werror -Wno-unused-parameter -fno-common -std=gnu11 \
 -mcpu=cortex-m3 -mthumb -Os -ffunction-sections -fdata-sections -ffreestanding -fno-builtin \
 -DSTM32F103xB "-I$CORE/system/Drivers/CMSIS/Device/ST/STM32F1xx/Include" \
 "-I$STM/tools/CMSIS/6.2.0/CMSIS/Core/Include" -nostdlib -T src/boot.ld \
 -Wl,--gc-sections,-Map,out/resident.map -Wl,--print-memory-usage \
 src/platform.c -o out/resident.elf
arm-none-eabi-objcopy -O binary --gap-fill 0xff out/resident.elf out/resident.bin
arm-none-eabi-size out/resident.elf
test "$(stat -c '%s' out/resident.bin)" -le 16384
