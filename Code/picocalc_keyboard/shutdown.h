#pragma once

// The F4 resident also uses register 0x14, but its response is 41 10.
// Only a running BIOS application returns the shutdown signature 14 D8..DB.
#if VECT_TAB_OFFSET != 0x4000
#error RD4 is an F4 application only
#endif

enum ShutdownState : uint8_t {
  SD_OFFLINE = 0xd8, SD_ONLINE, SD_PENDING, SD_READY
};
enum ShutdownCommand : uint8_t {
  SD_RENEW = 0x61, SD_COMMIT, SD_ABORT, SD_DISARM
};
static const uint8_t SD_REG = 0x14;
static const uint32_t SD_LEASE_MS = 8000;
static const uint32_t SD_LIMIT_MS = 5000;
static const uint32_t SD_REPLY_MS = 8;
static volatile ShutdownState shutdownState = SD_OFFLINE;
static volatile uint32_t shutdownLease, shutdownStart, shutdownReady;
static volatile bool shutdownProbed, shutdownReplied;
static volatile uint32_t shutdownProbe;
static int shutdownEnable = -1, shutdownTiming = -1;

static bool shutdownPending() {
  return shutdownState >= SD_PENDING;
}

// Called with IRQs masked or inside the Wire callback. Keep the lease alive
// during an armed wait. A wake returns it to the ordinary heartbeat rule.
static void shutdownExpire(uint32_t now) {
  if (shutdownProbed && now - shutdownProbe >= SD_LEASE_MS)
    shutdownProbed = false;
  if (shutdownState != SD_ONLINE) return;
  if (standbyState == ST_GPIO || standbyState == ST_BUS)
    shutdownLease = now;
  else if (now - shutdownLease >= SD_LEASE_MS)
    shutdownState = SD_OFFLINE;
}

// No I2C1 callback ever performs PMU I/O, waits, or changes PICO_EN.
static uint8_t shutdownRegister(bool write, uint8_t arg, uint32_t now) {
  if (!write) {
    // Record a capability probe separately from the visible session.
    shutdownProbed = true;
    shutdownProbe = now;
    return shutdownState;
  }
  if (shutdownState == SD_READY ||
      (shutdownState == SD_PENDING && now - shutdownStart >= SD_LIMIT_MS))
    return shutdownState;
  switch (arg) {
    case SD_RENEW:
      if (!shutdownPending() && (shutdownProbed || shutdownState == SD_ONLINE)) {
        shutdownLease = now;
        shutdownState = SD_ONLINE;
      }
      break;
    case SD_COMMIT:
      if (shutdownState == SD_PENDING) {
        shutdownReady = now;
        shutdownReplied = false;
        shutdownState = SD_READY;
      }
      break;
    case SD_ABORT:
      if (shutdownState == SD_PENDING) {
        shutdownLease = now;
        shutdownState = SD_ONLINE;
      }
      break;
    case SD_DISARM:
      // A new OS/menu must clear a previous session, including a request
      // inherited after a Pico-only reset. A committed cut is irreversible.
      standbyCancel();
      shutdownState = SD_OFFLINE;
      break;
  }
  return shutdownState;
}

static void shutdownCut() {
  digitalWrite(PA13, LOW);
  digitalWrite(PA14, LOW);
  PMU.setChargingLedMode(XPOWERS_CHG_LED_CTRL_CHG);
  PMU.shutdown();
}

// Never restart the deadline on a duplicate interrupt or heartbeat.
static void shutdownLongPress(uint32_t detected) {
  noInterrupts();
  const uint32_t now = millis();
  shutdownExpire(now);
  const bool legacy = shutdownState == SD_OFFLINE;
  if (shutdownState == SD_ONLINE) {
    shutdownStart = detected;
    shutdownState = SD_PENDING;
    standbyPress();
  }
  interrupts();
  if (legacy) shutdownCut();
}

// Poll in the foreground. Allow a short read slot for the final Wire reply.
// A lost read, stuck BUSY flag, or repeated command cannot hold power on.
static void shutdownPoll() {
  noInterrupts();
  const uint32_t now = millis();
  shutdownExpire(now);
  const bool cut = shutdownPending() &&
    (now - shutdownStart >= SD_LIMIT_MS ||
     (shutdownState == SD_READY &&
      (now - shutdownReady >= SD_REPLY_MS ||
       (shutdownReplied && !(I2C1->SR2 & I2C_SR2_BUSY)))));
  if (cut) shutdownState = SD_READY;
  interrupts();
  if (cut) shutdownCut();
}
