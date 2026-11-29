// QEMU smoke test only (see esphome_idf_qemu.yaml): never part of the firmware for real hardware.
//
// QEMU emulates no Wi-Fi radio: starting the Wi-Fi driver fails an assert in the PHY initialization and restarts the
// chip. The test build links every call to `esp_wifi_start()` to this stub instead (`-Wl,--wrap=esp_wifi_start`), so
// the driver never starts and the Wi-Fi never connects, as with an access point out of reach. The firmware keeps its
// Wi-Fi code paths, and the API is reached through the emulated Ethernet.

#pragma once

#include <esp_err.h>
#include <esp_log.h>

extern "C" esp_err_t __wrap_esp_wifi_start(void) {
  ESP_LOGW("qemu", "Wi-Fi start skipped (QEMU emulates no Wi-Fi)");
  return ESP_OK;
}  // __wrap_esp_wifi_start
