# PicoCalc motherboard recovery

The V4 recovery loader stays in the first 16 KiB of the STM32F103.
A compatible Pico SD menu uses F4 to update the [BIOS](../picocalc_keyboard/README.md)
over I²C. The Pico OS and the recovery loader stay in place.

## Update with F4

Use this procedure only if the motherboard already has a compatible
recovery loader. The F4 hint comes from the SD menu and cannot tell you
which loader is installed. For a stock board, see [First installation](#first-installation).

1. Save your work. Use the matching FAT32 card with `BOOT2040.UF2` (Pico 1)
   or `BOOT2350.UF2` (Pico 2 W) at the root. Copy a trusted
   [BIOS package](#offline-build) to `/UF2Loader/STM32/UPDATE.PCR`.
   Keep the rest of the folder intact. A CRC detects damage but cannot
   identify the publisher.
2. Charge above 20%, eject the card safely and insert it. Disconnect USB
   data and keep the power supply stable. Hold **F1** at startup to open
   the SD menu, then press **F4**.
3. Check **Current** and **Available**. For this build, expect **1.9 RD8**
   under **Available**. Press **Esc** to cancel or **Enter** to proceed.
   If the first screen says **Continue**, release Enter and press it again
   when prompted. **Reinstall** writes the same version again.
4. Leave the card and power connected through backup and programming.
   Wait for the menu or a restart instruction. To check the result, open
   F4 again, read **Current** and press **Esc**.

If you see `BIOS update unavailable`, check the recovery loader and SD
menu before retrying. Never substitute a raw BIN or a file from
[Bin/](../../Bin/) for the package.

## Recovery after an interruption

Start normally with the same card and stable power. V4 saves the previous
BIOS before replacing it. On supported **128 KiB** controllers it can
restore that copy automatically if the new BIOS is incomplete or fails
to confirm its first boot. On **64 KiB** controllers the SD menu keeps
the copies in `BIOS-A.BAK` and `BIOS-B.BAK` beside `UPDATE.PCR`.

If the menu shows **Recovery**, press **F4**. To enter manual recovery
on V4, hold **F1+F4** at power-on, release both keys, then press **F4**
in the menu. Check the version before pressing Enter. On 64 KiB boards
the menu prefers the latest valid SD backup. Without a backup selected,
it looks for `RESCUE.PCR` in the same folder and uses `UPDATE.PCR` if
the rescue file is absent. Leave the backups in place if verification fails.

## First installation

F4 cannot install or replace the recovery loader itself. This requires
direct access to the STM32, a verified backup of its full flash and
a board-specific installation and restore procedure. Identify the
controller and its actual flash capacity first. The Pico also needs a
compatible bootloader and SD menu. The build below creates separate
components. It does not produce a complete first-install image.

## Offline build

Use Linux with Bash, Python 3, Arduino CLI 1.6.1, the [STM32 core](https://github.com/stm32duino/Arduino_Core_STM32/)
2.12.0, CMSIS 6.2.0 and GNU Arm 14.2.1. Install the `stm32f103r8t6` branch
of [cuu/XPowersLib](https://github.com/cuu/XPowersLib/tree/stm32f103r8t6)
in your Arduino user library directory. From the repository root, run

```sh
cd Code/picocalc_recovery
bash build.sh
```

Only `out/UPDATE.PCR` goes on the SD card. The script also produces
`out/resident.bin` and `out/app.bin` for verification. The application
starts at `0x08004000` and has 47 KiB available before the metadata page.

To check I²C replies and power-off delays offline, run the linked BIOS
with Python 3, Unicorn 2 and pyelftools. This test simulates peripherals
and records requested delays. It does not measure physical timing.

```sh
python3 tests/test_keyboard.py
```

To test interruption handling on the host, supply a second package
(`next.PCR`) with a different version and first-boot confirmation support.
Run these commands in the same directory with a C11 compiler.

```sh
cc -std=c11 -O2 src/test_snapshot.c -o out/check
out/check out/UPDATE.PCR next.PCR
```
