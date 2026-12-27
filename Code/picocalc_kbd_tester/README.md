# PicoCalc Keyboard Tester

This keyboard tester runs on the Pico. For the STM32 keyboard firmware, see the [motherboard BIOS](../picocalc_keyboard/README.md).

## Building

From the repository root, initialise the required header library and build the test UF2.

```sh
git submodule update --init Code/picocalc_kbd_tester/uthash
cd Code/picocalc_kbd_tester
mkdir build
cd build
export PICO_SDK_PATH=/where/pico-sdk/is
cmake ..
make  
```


