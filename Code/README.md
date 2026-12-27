# Code 

The [RD8 BIOS](picocalc_keyboard/README.md) and [V4 recovery loader](picocalc_recovery/README.md)
run on the STM32 motherboard controller. Use the recovery guide to build
them together.

## Raspberry Pi Pico software

The applications and patches below target the Pico. Before using USB
BOOTSEL, back up your programs and internal files. Writing a standalone
UF2 can replace the Pico bootloader and bypass SD backups.

We would like to thank the following open source projects:  

- PicoMite  
[PicoMite](https://geoffg.net/picomite.html) is a [BASIC](https://en.m.wikipedia.org/wiki/BASIC) language interpreter based on the Raspberry Pi Pico optimized version of [MMBasic](https://mmbasic.com/).

- FUZIX  
[FUZIX](https://www.fuzix.org/)  is a lightweight UNIX-like OS for 8-bit and small systems, designed for minimal resource usage.

- NES emulator  
[shapones](https://github.com/shapoco/shapones) is an NES emulator for programming study on pico.

- uLisp  
[uLisp](http://www.ulisp.com/) A version of the Lisp programming language for ARM-based boards.

- MP3Player   
A simple MP3 player based on [YAHAL](https://git.fh-aachen.de/Terstegge/YAHAL) which is a Yet Another Hardware Abstraction Library.


# Preparation

[Set up the Pico SDK on Linux](../wiki/Setting-Up-the-Pico-SDK-on-Linux-for-Pico-Development.md)

[Raspberry Pi Pico SDK documentation](https://www.raspberrypi.com/documentation/pico-sdk/)
