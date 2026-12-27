# MicroPython for PicoCalc

These standalone MicroPython images include `main.py` and the
[PicoCalc drivers](https://github.com/zenodante/PicoCalc-micropython-driver).
Choose the file for your module.

- [Pico 1](micropython_pico.uf2)
- [Pico 2](micropython_pico2.uf2)
- [Pico 2 W](micropython_pico2w.uf2)

Back up your programs and internal files first. Direct USB installation
can replace the Pico bootloader and bypass SD backups.

1. Put the Pico in **BOOTSEL** mode and copy the matching UF2 to its USB drive.
2. Wait for the upload to finish, then unplug the Pico's Micro-USB cable.
3. Power on the PicoCalc. The Python terminal starts automatically.

## Developing with Thonny

Use Thonny if you want to change the scripts. Choose the MicroPython
interpreter and your Pico's serial port. Upload your own `main.py` and
support files to the root of the Pico's filesystem. Save a copy of the
original startup script before replacing it. The driver repository above
also covers custom builds.

![interpreter](https://github.com/clockworkpi/PicoCalc/blob/master/wiki/micropython_thonny_config.png)

![micropython](https://github.com/clockworkpi/PicoCalc/blob/master/wiki/micropython_thonny.png)



