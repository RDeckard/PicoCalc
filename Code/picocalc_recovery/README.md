# PicoCalc motherboard recovery

The STM32F103 runs the V4 resident in the first 16 KiB, then the
[RD7 BIOS](../picocalc_keyboard). A compatible Pico SD menu can replace the
BIOS over I²C. The resident remains installed during an F4 update.

Use F4 **only on a board already set up for this protocol**. Copy a trusted
UPDATE.PCR to /UF2Loader/STM32/ on the SD. Check the displayed versions,
keep power connected and follow the prompts. The CRC detects damaged data.
It does not authenticate the publisher. Installing the resident for the
first time is a separate hardware operation. Neither a stock board nor
a missing resident can be upgraded with F4 alone.

On supported 128 KiB parts the resident keeps the last valid BIOS in the
upper half before replacing the application. An unconfirmed first boot
can roll back locally. On a 64 KiB part keep the same SD and its previous
BIOS backup for recovery. Never erase the resident to update the application.

## Offline build

Use Bash, Python 3, Arduino CLI 1.6.1, the STM32 core 2.12.0, CMSIS 6.2.0
and GNU Arm 14.2.1. Install the stm32f103r8t6 branch of cuu/XPowersLib in
the Arduino user library directory. Run **bash build.sh** in this directory.
The application starts at 0x08004000. Its last page is reserved for metadata.
Only out/UPDATE.PCR is an F4 payload. The raw BIN files are for verification.

To check interruption handling, compile the host test with a C11 compiler.
Supply a confirmed trial-aware BIOS and a different trial-aware successor.

    cc -std=c11 -O2 src/test_snapshot.c -o out/check
    out/check out/UPDATE.PCR next.PCR
