#include "TrialBoot.h"

#if FREEINK_DEVICE_X3
#include <Arduino.h>
#include <Logging.h>

#ifdef SIMULATOR
#include <cstdio>
#include <cstdlib>
#include <cstring>
#else
#include <esp_ota_ops.h>

#include "network/OtaBootSwitch.h"

// The shared X3/X4 image starts Arduino before runtime panel detection.
// Keep the loader's pending state intact until the user accepts the trial.
extern "C" bool verifyRollbackLater() { return true; }
#endif

namespace trial_boot {
#ifndef SIMULATOR
static bool emptyBootRecords() {
  const auto* data = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, nullptr);
  if (!data || data->erase_size < sizeof(ota_boot::SelectEntry) || data->size / data->erase_size < 2) return false;
  for (size_t i = 0; i < 2; ++i) {
    uint8_t record[sizeof(ota_boot::SelectEntry)];
    if (esp_partition_read(data, i * data->erase_size, record, sizeof(record)) != ESP_OK) return false;
    for (const auto byte : record) {
      if (byte != 0xff) return false;
    }
  }
  return true;
}
#endif

State state() {
#ifdef SIMULATOR
  const char* mode = std::getenv("CROSSPOINT_SIM_TRIAL_BOOT");
  if (!mode) return State::Normal;
  return std::strcmp(mode, "unavailable") == 0 ? State::Unavailable : State::Pending;
#else
  const auto* running = esp_ota_get_running_partition();
  if (!running) return State::Unavailable;
  if (running->subtype == ESP_PARTITION_SUBTYPE_APP_FACTORY) return State::Normal;

  // IDF reports NOT_FOUND both for untracked installs and for a failed metadata map.
  // Even a pending app can match the selected slot. Only blank records prove a fresh install.
  for (int attempt = 0; attempt < 2; ++attempt) {
    esp_ota_img_states_t image;
    const auto result = esp_ota_get_state_partition(running, &image);
    if (result == ESP_OK) return image == ESP_OTA_IMG_PENDING_VERIFY ? State::Pending : State::Normal;
    if (attempt == 0) {
      delay(20);
    } else if (result == ESP_ERR_NOT_FOUND) {
      const auto* selected = esp_ota_get_boot_partition();
      if (selected && selected->address == running->address && emptyBootRecords()) return State::Normal;
    }
  }
  return State::Unavailable;
#endif
}

bool confirm() {
#ifdef SIMULATOR
  const char* mode = std::getenv("CROSSPOINT_SIM_TRIAL_BOOT");
  return mode && std::strcmp(mode, "pending") == 0;
#else
  // IDF marks the selected record, so check it still identifies this app.
  const auto* running = esp_ota_get_running_partition();
  const auto* selected = esp_ota_get_boot_partition();
  if (!running || !selected || running->address != selected->address) return false;
  if (state() != State::Pending) return false;
  if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return false;
  esp_ota_img_states_t image;
  return esp_ota_get_state_partition(running, &image) == ESP_OK && image == ESP_OTA_IMG_VALID;
#endif
}

[[noreturn]] void restart() {
  // A reset while pending lets the bootloader choose the previous valid app.
  LOG_INF("TRIAL", "Restarting without confirmation");
#ifdef SIMULATOR
  // Match simulator_main and avoid destructing globals while the render task runs.
  std::fflush(nullptr);
  std::_Exit(0);
#else
  ESP.restart();
#endif
  for (;;) delay(100);
}
}  // namespace trial_boot
#endif
