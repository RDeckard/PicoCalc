# PicoCalc – A cost-effective portable MCU terminal 

This fork adds the [1.9 RD8 BIOS](Code/picocalc_keyboard/README.md) for the
PicoCalc motherboard. It controls the keyboard, backlights, standby and power.
The OS runs separately on the Raspberry Pi Pico.

## Can I update the BIOS with F4?

- **Compatible recovery loader already installed on the STM32** — use a
  [compatible SD menu](https://github.com/RDeckard/uf2loader#usb-access-and-bios-updates). Follow the [F4 update and recovery guide](Code/picocalc_recovery/README.md)
  to build or install `UPDATE.PCR`.
- **Stock or unknown motherboard** — F4 cannot install the recovery loader.
  Check the [first installation requirements](Code/picocalc_recovery/README.md#first-installation)
  before writing to the STM32.

[Bin/](Bin/) contains ClockworkPi's original firmware and SD files. Its
standalone BIOS images overwrite the recovery loader when flashed at the
start of STM32 memory. Keep them separate from RD8 updates.

![picocalc](wiki/PicoCalc.png)

## 📌 Features
- Supports the Raspberry Pi **Pico H**/**Pico WH** series and various compatible modules.
- **Expandable hardware** with SPI/I²C/UART for external peripherals.
- **MicroPython and C/C++ development** for the Raspberry Pi Pico.
- **Customizable keypad & UI**, allowing users to modify functionalities.
- **USB Type-C** for power and multifunctional design, default is Pico’s serial port.
- **Compatible with 3D-printed cases**, making it an ideal DIY project.

---
## 🛠 Development & Customization  

Use the **Raspberry Pi Pico SDK** to develop C/C++ applications for the Pico.
You can draw graphs, read external sensors over I²C or SPI, and customise the keyboard and user interface.

See [Code/](Code/README.md) for sample applications and [wiki/](wiki/) for development guides.

---

## 📢 Community & Support  
- Official website: [clockworkpi.com](https://www.clockworkpi.com/)
- Forum: [ClockworkPi Community](https://forum.clockworkpi.com/)
- GitHub Issues: [Report Bugs & Features](https://github.com/clockworkpi/PicoCalc/issues)
- Wiki: [Wiki](https://github.com/clockworkpi/PicoCalc/wiki)  


## ClockworkPi firmware and SD files

[Upstream releases](https://github.com/clockworkpi/PicoCalc/releases) include the original firmware and SD card files.

