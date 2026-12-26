#pragma once
// Only images linked for the F4 loader participate. The ordinary RD3
// standalone build retains its original behaviour and register map.
#if VECT_TAB_OFFSET == 0x4000
static volatile uint8_t maintenanceRequested;

static bool maintenancePresent() {
  const volatile uint32_t *gate = (const volatile uint32_t *)0x08000200u;
  const uint32_t entry = gate[1];
  return gate[0] == 0x314d4350u && (entry & 1u) &&
         entry >= 0x08000208u && entry < 0x08004000u;
}

// The second entry is optional. Old residents and old menus retain the
// original physical-confirmation protocol at 0x08000200.
static bool maintenanceSession() {
  const volatile uint32_t *ext = (const volatile uint32_t *)0x08000208u;
  return ext[0] == 0x324d4350u && (ext[1] & 1u) &&
         ext[1] >= 0x08000211u && ext[1] < 0x08004000u;
}

// V3 adds a third entry. Its code executes without a resident RAM context.
// The .noinit lighting cookie and the two earlier entries keep their ABI.
static bool trialResident() {
  const volatile uint32_t *ext = (const volatile uint32_t *)0x08000210u;
  return ext[0] == 0x334d4350u && (ext[1] & 1u) &&
         ext[1] >= 0x08000219u && ext[1] < 0x08004000u;
}

static bool biosReady;
static __attribute__((noinline,used)) void acknowledgeStartup() {
  if (biosReady || !pmu_online || !keycb_start || !millis()) return;
  if (trialResident()) {
    // Only the resident can commit a pending boot. A wire command cannot.
    const volatile uint32_t *ext = (const volatile uint32_t *)0x08000210u;
    noInterrupts();
    bool ok = ((uint32_t (*)())ext[1])() == 0x334f4b00u;
    interrupts();
    if (!ok) return;
  }
  biosReady = true;
}

static void feedIfReady() {
  if (biosReady) IWDG->KR = 0xaaaa; // a reload never starts an idle watchdog
}

// Only the resident reboots on completion/cancellation. The regular reset
// register explicitly opts out. Never write a boot request to flash or to
// the SD. The one-shot survives SYSRESETREQ, never an ordinary power cycle.
// Align away from the resident's small .bss. The offline build checks the
// address and the resident limit for this board. A lost cookie loses only
// the light levels (e.g. the first update or a cold recovery).
static volatile uint32_t maintenanceContext[2]
    __attribute__((section(".noinit"),aligned(1024)));
static volatile bool returnToMenu;
static volatile uint32_t menuStart;

static void rememberMaintenance(bool update) {
  uint32_t tag = update ? (0xf4010000u | uint32_t(reg_get_value(REG_ID_BKL)) << 8 |
                           reg_get_value(REG_ID_BK2)) : 0x7e510000u;
  maintenanceContext[0] = tag;
  maintenanceContext[1] = ~tag;
  __DSB();
}

static bool resumeMaintenance() {
  const bool softwareReset = (RCC->CSR & RCC_CSR_SFTRSTF) != 0;
  const bool inPlace = (RCC->CSR & 0xfe000000u) == 0;
  __HAL_RCC_CLEAR_RESET_FLAGS();
  const uint32_t tag = maintenanceContext[0];
  const bool valid = maintenanceContext[1] == ~tag;
  maintenanceContext[0] = maintenanceContext[1] = 0;
  const bool warm = inPlace && valid && (tag >> 16) == 0xfa02 && maintenanceSession();
  if (!warm && (!softwareReset || (valid && tag == 0x7e510000u) || !maintenancePresent()))
    return false;
  returnToMenu = !warm; // No synthetic key when the Pico is still running.
  if (warm || (valid && (tag >> 16) == 0xf401)) {
    const uint8_t lcd = tag >> 8, kbd = tag;
    if (lcd >= LCD_BACKLIGHT_STEP && lcd <= 240 && lcd % LCD_BACKLIGHT_STEP == 0 &&
        kbd <= 240 && kbd % KBD_BACKLIGHT_STEP == 0) {
      reg_set_value(REG_ID_BKL, lcd);
      reg_set_value(REG_ID_BK2, kbd);
    }
  }
  return warm;
}

// Stage3 samples the FIFO for 500 ms. Allow the physical matrix to settle
// first. Yield to a real boot key and never enqueue a later keystroke.
static bool maintenanceMenuKey(const fifo_item &item, uint32_t now) {
  if (!returnToMenu) return false;
  const uint32_t age = now - menuStart;
  const uint8_t key = item.key;
  if (age >= 450 || (item.state == KEY_STATE_PRESSED &&
      (key == KEY_F3 || key == KEY_DOWN || key == KEY_F1 || key == KEY_UP || key == KEY_F5))) {
    returnToMenu = false;
    return false;
  }
  if (age < 80 || item.state != KEY_STATE_IDLE) return false;
  returnToMenu = false;
  return true;
}

// Never leave the application in the middle of a Wire callback. Keep
// PICO_EN asserted across the handover, including on battery power.
__attribute__((noinline,used)) static void maintenancePoll() {
  if (!maintenanceRequested) return;
  noInterrupts();
  if ((!biosReady && trialResident()) || !maintenancePresent() || poweroff_delay_s || !pmu_online ||
      pmu_flag || shutdownPending() || standbyState != ST_READY) {
    maintenanceRequested = false;
  } else if (!(I2C1->SR2 & I2C_SR2_BUSY)) {
    const volatile uint32_t *gate = (const volatile uint32_t *)0x08000200u;
    if (maintenanceRequested == 2) {
      if (maintenanceSession()) {
        const uint32_t levels = (uint32_t(reg_get_value(REG_ID_BKL)) << 8) |
                                reg_get_value(REG_ID_BK2);
        ((void (*)(uint32_t))gate[3])(levels);
      }
      maintenanceRequested = 0;
      interrupts();
      return;
    }
    rememberMaintenance(true);
    ((void (*)())gate[1])();
    NVIC_SystemReset();
  }
  interrupts();
}
#elif VECT_TAB_OFFSET != 0
#error Unsupported PicoCalc vector offset
#endif
