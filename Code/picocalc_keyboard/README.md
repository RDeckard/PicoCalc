# PicoCalc motherboard BIOS 1.9 RD7

This version targets an installed [recovery loader](../picocalc_recovery/README.md).
Use F4 and the packaged BIOS for updates. Flashing the sketch directly at the
start of flash would overwrite the recovery loader.

## LCD backlight

Press `Alt+,` to dim the LCD backlight. Repeat to turn it off.
Press `Alt+.` to turn it back on at level 16. Host firmware can also
turn the backlight off by writing zero to `REG_ID_BKL`.

## Standby

With compatible host firmware, tap ON/OFF to wake the PicoCalc from
standby. Other keys cannot wake it.

Save your work before shutting down. Hold ON/OFF to request shutdown
and release the button as soon as shutdown starts. A registered OS can
save selected changes, even from standby. An older OS may lose power
immediately. A continuing press can trigger a hardware cutoff.

On battery, the front light blinks once a second in standby. Green
means over 20% charge and yellow means 2–20%. Rapid yellow flashes
warn of 1% or less. While charging, green stays on and yellow blinks.

### Host firmware

For GP9 wake or I²C polling, request zero for both backlights. Use the
[standby protocol](standby.h) only if I²C register `0x0f` returns `0f d0`.

For [coordinated shutdown](shutdown.h), probe register `0x14` separately.
Only `14 D8`, `14 D9` and `14 DA` identify an available session. On OS
startup, clear any previous registration with `94 64`. Register with
`94 61` and renew every two seconds while awake. After acknowledging a
wake, poll `0x14` for `14 DA`. Once writes are complete send `94 62` to
power off, or `94 63` to cancel on failure. The BIOS can force shutdown
after five seconds. Hardware protections may act earlier.

## Libraries
* https://github.com/stm32duino/Arduino_Core_STM32/
* https://github.com/cuu/XPowersLib.git branch: stm32f103r8t6

## Software shutdown

Finish saving before requesting software shutdown. In one I²C write to address `0x1f`, send `0x8e` followed by the delay
in seconds. The controller waits at least two seconds and ignores
further shutdown requests during the countdown.
