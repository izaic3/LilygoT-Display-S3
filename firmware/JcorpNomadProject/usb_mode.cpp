// usb_mode.cpp
#include "boot_mode.h"      // for set_boot_mode()/MEDIA_MODE
#include <USB.h>
#include <USBMSC.h>
#include "NomadSD.h"
#include "NomadBoard.h"

// TinyUSB soft connect/disconnect (compiled into the prebuilt core lib).
// Used to re-enumerate once the disk is actually ready, see usb_setup().
extern "C" {
  bool tud_disconnect(void);
  bool tud_connect(void);
}

// USB Mass Storage Class (MSC) object
USBMSC msc;

// true once the host writes a sector this session. on exit it tells us the card
// changed and needs a rescan (read-only browsing doesnt)
static volatile bool s_usbWroteData = false;

// Callbacks.
// The host moves data in chunks of CFG_TUD_MSC_BUFSIZE (4KB = 8 sectors). Each chunk
// is one multi-sector SD command. 8 single-sector commands would spend more time on
// command overhead than on data.

static int32_t onWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) {
  uint32_t secSize = NomadSD.sectorSize();
  if (!secSize || offset != 0 || (bufsize % secSize) != 0) {
    return -1;  // disk error / partial-sector op we don't support
  }
  s_usbWroteData = true;
  if (!NomadSD.writeRAWMulti(buffer, lba, bufsize / secSize)) {
    return -1;
  }
  return bufsize;
}

static int32_t onRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize) {
  uint32_t secSize = NomadSD.sectorSize();
  if (!secSize || offset != 0 || (bufsize % secSize) != 0) {
    return -1;
  }
  if (!NomadSD.readRAWMulti((uint8_t *)buffer, lba, bufsize / secSize)) {
    return -1;
  }
  return bufsize;
}

static bool onStartStop(uint8_t power_condition, bool start, bool load_eject) {
  log_i("Start/Stop power: %u\tstart: %d\teject: %d",
        power_condition, start, load_eject);
  return true;
}

static void usbEventCallback(void*, esp_event_base_t event_base,
                             int32_t event_id, void*) {
  if (event_base == ARDUINO_USB_EVENTS) {
    switch (event_id) {
      case ARDUINO_USB_STOPPED_EVENT:
        // Host ejected the drive > switch back to Media on next boot
        if (s_usbWroteData) {
          set_needs_reindex_flag();
        }
        set_boot_mode(MEDIA_MODE);
        esp_restart();
        break;
      default:
        break;
    }
  }
}

// USB mode entry points

// 2026-11-27: The USB reader uses the same 1-bit SD bus as media mode.
bool usb_setup() {
  Serial.println(">>> USB mode: mounting SD & starting MSC");

  if (!NomadSD.setPins(NomadBoard::kSdClock, NomadBoard::kSdCommand, NomadBoard::kSdData0,
                       NomadBoard::kUnusedPin, NomadBoard::kUnusedPin, NomadBoard::kUnusedPin)) {
    return false;
  }
  // raw card init only: MSC shuttles sectors and the host interprets the filesystem, so
  // USB mode works whatever format the card holds, and can never trigger a
  // mount-failure auto-format like SD_MMC could
  if (!NomadSD.beginRaw(true, SDMMC_FREQ_DEFAULT) &&
      !NomadSD.beginRaw(true, NomadBoard::kSdFallbackKHz)) {
    Serial.println("ERROR: SD card init failed!");
    return false;
  }

  // Configure MSC
  msc.vendorID("ESP32");
  msc.productID("USB_MSC");
  msc.productRevision("1.0");
  msc.onRead(onRead);
  msc.onWrite(onWrite);
  msc.onStartStop(onStartStop);
  msc.mediaPresent(true);
  msc.begin(NomadSD.numSectors(), NomadSD.sectorSize());

  USB.begin();
  USB.onEvent(usbEventCallback);

  // With CDC-on-boot the USB stack enumerates before setup() runs, when this LUN has no
  // media, geometry or callbacks yet. The host sees an empty card reader and takes its
  // time re-polling, so drop off the bus and come back now that the disk is real.
  tud_disconnect();
  delay(150);
  tud_connect();

  Serial.println("USB Mass Storage ready, waiting for the host.");
  return true;
}

void usb_loop() {
  delay(25);  // feed WDT; button poll needs no more than this

  // Store "the computer changed the card" as soon as it happens. Pulling the stick out of
  // the computer is a power cut: neither the eject event nor the button below gets to run.
  static bool flagStored = false;
  if (s_usbWroteData && !flagStored) {
    set_needs_reindex_flag();
    flagStored = true;
  }

  // Wait for the button that entered USB mode to be released.
  static bool buttonReleased = false;
  if (digitalRead(NomadBoard::kActionButton) == HIGH) {
    buttonReleased = true;
  } else if (buttonReleased) {
    if (s_usbWroteData) {
      set_needs_reindex_flag();
    }
    set_boot_mode(MEDIA_MODE);
    esp_restart();
  }
}
