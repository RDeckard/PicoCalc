# PicoCalc motherboard BIOS 1.9 RD7

RD7 runs alongside the recovery loader on the motherboard STM32.
[Build and update it with F4](../picocalc_recovery/README.md). Uploading a
standalone sketch at the start of flash would overwrite the recovery loader.

## Backlights

Press `Alt+,` to dim the screen, down to off, and `Alt+.` to brighten it.
From off, the first step is 16. `Alt+Space` cycles the keyboard lighting
independently. Host firmware can turn off the screen by writing zero to
`REG_ID_BKL`.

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

### Software shutdown

Finish saving before requesting software shutdown. In one I²C write to
address `0x1f`, send `0x8e` followed by the delay in seconds. The controller
waits at least two seconds and ignores further shutdown requests during
the countdown.
