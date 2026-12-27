"""Run the built STM32 I2C callbacks and software timers without hardware."""
from pathlib import Path
import sys

from elftools.elf.elffile import ELFFile
import unicorn as uc
from unicorn.arm_const import (
    UC_CPU_ARM_CORTEX_M3, UC_ARM_REG_LR, UC_ARM_REG_PC,
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP,
)

FLASH = 0x08000000
RAM = 0x20000000
RETURN = RAM + 0x1000


class Controller:
    def __init__(self, out):
        self.cpu = cpu = uc.Uc(uc.UC_ARCH_ARM, uc.UC_MODE_THUMB | uc.UC_MODE_MCLASS)
        cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
        cpu.mem_map(FLASH, 65536)
        cpu.mem_map(RAM, 20480)
        cpu.mem_map(0x40003000, 4096)  # IWDG reload during longer delays
        cpu.mem_write(FLASH, (out / 'resident.bin').read_bytes())
        with (out / 'app.elf').open('rb') as file:
            app = ELFFile(file)
            self.symbol = {s.name: s['st_value'] for s in app.get_section_by_name('.symtab').iter_symbols()}
            for segment in app.iter_segments():
                if segment['p_type'] == 'PT_LOAD' and segment['p_filesz']:
                    cpu.mem_write(segment['p_vaddr'], segment.data())

        self.stub('_ZN7TwoWire9availableEv', lambda *_: len(self.rx))
        self.stub('_ZN7TwoWire4readEv', lambda *_: self.rx.pop(0))
        self.stub('_ZN7TwoWire5writeEPKhj', self.transmit)
        self.stub('analogWriteFrequency', lambda *_: 0)
        self.stub('analogWrite', lambda pin, level, _: self.pwm.append((pin, level)))
        self.stub('delay', lambda ms, *_: self.events.append(ms))
        self.stub('_ZN14XPowersAXP21018shutdownEv', lambda *_: self.events.append('off'))

        # Start at the end of a normal boot. Exercise the real register
        # defaults and handlers with the PMU already available.
        self.call('_Z8reg_initv')
        for name in ('pmu_online', 'keycb_start', '_ZL9biosReady'):
            cpu.mem_write(self.symbol[name], b'\x01')
        self.initial = bytes(cpu.mem_read(RAM, 20480))
        self.reset()

    def reset(self):
        self.cpu.mem_write(RAM, self.initial)
        self.events = []
        self.pwm = []

    def stub(self, name, fn):
        def run(cpu, pc, size, data):
            result = fn(*(cpu.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2)))
            cpu.reg_write(UC_ARM_REG_R0, result or 0)
            cpu.reg_write(UC_ARM_REG_PC, cpu.reg_read(UC_ARM_REG_LR))

        addr = self.symbol[name] & ~1
        self.cpu.hook_add(uc.UC_HOOK_CODE, run, begin=addr, end=addr)

    def call(self, name, arg=0):
        self.cpu.reg_write(UC_ARM_REG_SP, RAM + 20480)
        self.cpu.reg_write(UC_ARM_REG_LR, RETURN | 1)
        self.cpu.reg_write(UC_ARM_REG_R0, arg & 0xffffffff)
        self.cpu.emu_start(self.symbol[name] | 1, RETURN, count=100000)
        assert self.cpu.reg_read(UC_ARM_REG_PC) == RETURN, name

    def transmit(self, wire, ptr, size):
        self.reply = bytes(self.cpu.mem_read(ptr, size))
        return size

    def exchange(self, frame, reply):
        self.rx = list(bytes.fromhex(frame))
        self.reply = None
        self.call('_Z12receiveEventi', len(self.rx))
        self.call('_Z12requestEventv')
        assert self.reply == bytes.fromhex(reply), (frame, self.reply, reply)


def test_lights(b):
    b.exchange('05', '05 10')
    b.exchange('0A', '0A 00')
    b.exchange('8A 60', '0A 60')
    b.call('_Z20lcd_backlight_updatei', -16)
    b.exchange('05', '05 00')
    b.exchange('29', '29 B0')
    b.exchange('05', '05 00')
    assert b.pwm == [(40, 96), (8, 0)]
    b.call('_Z20lcd_backlight_updatei', 16)
    b.exchange('05', '05 10')
    b.exchange('A9 00', '29 00')
    b.exchange('05', '05 00')
    b.exchange('0A', '0A 60')
    b.exchange('85 00', '05 10')
    b.exchange('8A 00', '0A 00')
    b.exchange('0F', '00 00')
    b.exchange('A9 00', '29 00')
    b.exchange('0F', '0F D0')
    b.exchange('85 F0', '05 F0')
    for bad in ('85', 'A8', 'A8 02 00', 'A8 00', 'A9', 'A9 01', 'A9 00 FF'):
        b.exchange('01', '00 19')
        b.exchange(bad, '00 00')
        b.exchange('05', '05 F0')
    b.call('_Z13check_pmu_intv')
    assert not b.events


def test_timers(b):
    for first in range(8):
        for last in range(8):
            b.reset()
            b.exchange(f'8E {first:02X}', '0E 01')
            b.exchange(f'8E {last:02X}', '0E 01')
            b.exchange('A8 02', '00 00')
            b.call('_Z13check_pmu_intv')
            assert b.events[-1] == 'off' and sum(b.events[:-1]) == max(last, 6) * 1000

    b.reset()
    b.exchange('28', '28 A2')
    b.call('_Z13check_pmu_intv')
    assert not b.events
    b.exchange('A8 02', '28 02')
    b.exchange('A8 02', '00 00')
    b.exchange('8E 07', '00 00')
    b.call('_Z13check_pmu_intv')
    assert b.events == [2000, 'off']

    for name, value in [('_ZL13shutdownState', 0xda), ('_ZL20maintenanceRequested', 2)]:
        b.reset()
        b.cpu.mem_write(b.symbol[name], bytes([value]))
        b.exchange('28', '00 00')
        b.exchange('A8 02', '00 00')
        b.call('_Z13check_pmu_intv')
        assert not b.events


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Run with assertions enabled')
    board = Controller(Path(sys.argv[1] if len(sys.argv) > 1 else 'out'))
    test_lights(board)
    test_timers(board)
    print('PASS STM32 backlights, standby readiness, malformed frames and power-off delays')
