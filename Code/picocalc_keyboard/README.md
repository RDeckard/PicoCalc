# picocalc stm32 keyboard
 * STM32F103R8T6

## LCD backlight

Press `Alt+,` to dim the LCD backlight. Repeat to turn it off.
Press `Alt+.` to turn it back on at level 16. Host firmware can also
turn the backlight off by writing zero to `REG_ID_BKL`.
 
## Standby

With compatible host firmware, tap ON/OFF to wake the PicoCalc from
standby. Other keys cannot wake it. Holding ON/OFF shuts it down and
discards unsaved work.

On battery, the front light blinks once a second in standby. Green
means over 20% charge and yellow means 2–20%. Rapid yellow flashes
warn of 1% or less. While charging, green stays on and yellow blinks.

### Host firmware

For GP9 wake or I²C polling, request zero for both backlights. Use the
[standby protocol](standby.h) only if I²C register `0x0f` returns `0f d0`.

## Libraries
* https://github.com/stm32duino/Arduino_Core_STM32/
* https://github.com/cuu/XPowersLib.git branch: stm32f103r8t6

To learn how to compile and flash, please visit [wiki](https://github.com/clockworkpi/PicoCalc/wiki/Setting-Up-Arduino-Development-for-PicoCalc-keyboard)

## Software shutdown

In one I²C write to address `0x1f`, send `0x8e` followed by the delay
in seconds. The controller waits at least two seconds and ignores
further shutdown requests during the countdown.
