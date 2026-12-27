# PicoCalc motherboard BIOS 1.9 RD8

RD8 runs alongside the recovery loader on the motherboard STM32.
[Build and update it with F4](../picocalc_recovery/README.md). Uploading a
standalone sketch at the start of flash would overwrite the recovery loader.

## Backlights

A cold start sets the screen to 16 and the keyboard to off. The OS can
then restore its own settings. Press `Alt+,` to dim the screen all the
way to off. Press `Alt+.` to light it again at 16 or raise the level by
another step. `Alt+Space` cycles the keyboard lighting independently.

## Standby

With compatible host firmware, tap ON/OFF to wake the PicoCalc from
standby. Other keys cannot wake it. If the screen stays faintly lit in
standby after installing RD8, update the OS to a version that supports
turning off the backlight with register `29`.

Save your work before shutting down. Hold ON/OFF to request shutdown
and release the button as soon as shutdown starts. A registered OS can
save selected changes, even from standby. An older OS may lose power
immediately. A continuing press can trigger a hardware cutoff.

On battery, the front light blinks once a second in standby. Green
means over 20% charge and yellow means 2–20%. Rapid yellow flashes
warn of 1% or less. While charging, green stays on and yellow blinks.

### Host firmware

The BIOS uses I²C address `0x1f`. The byte pairs below are hexadecimal.
Read register `05` for the actual LCD level, including zero. Writing
`85 00` sets it to 16 (`05 10`) so an older OS can safely restore a saved zero.

To switch off only the screen, read `29`. On an exact `29 B0` reply,
send `A9 00` and expect `29 00`. Without that signature, use `85 00`
and check the result. RD7 reaches zero that way, while stock firmware
can stop at 16. Restore a visible level with `85` and the desired level.

For GP9 wake or I²C polling, switch off both backlights first (use
`8A 00` for the keyboard). Then read `0F`. Only `0F D0` indicates that
the [standby protocol](standby.h) is ready. If a light is still on,
RD8 returns `00 00` so the OS can poll for ON/OFF in the keyboard FIFO.

For [coordinated shutdown](shutdown.h), probe register `0x14` separately.
Only `14 D8`, `14 D9` and `14 DA` identify an available session. On OS
startup, clear any previous registration with `94 64`. Register with
`94 61` and renew every two seconds while awake. After acknowledging a
wake, poll `0x14` for `14 DA`. Once writes are complete send `94 62` to
power off, or `94 63` to cancel on failure. The BIOS can force shutdown
after five seconds. Hardware protections may act earlier.

### Software shutdown

Finish saving and close files before requesting software shutdown.
For a two-second delay, read `28` independently of the backlight probe.
Only after an exact `28 A2` reply, send `A8 02` once. The reply is
`28 02`. A lost reply can still mean the countdown has started. Keep
storage idle and never retry or send a second shutdown command.

For the legacy path, send `8E` followed by the delay in seconds. RD8
uses a minimum of six seconds and honors the last request received
before the countdown begins. A pending ON/OFF shutdown uses the
coordinated protocol above.
