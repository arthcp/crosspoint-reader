"""Compile the device adapter against a fake OTA API. No device or simulator needed."""
import os
from pathlib import Path
import subprocess
import tempfile

source = Path(__file__).resolve().parents[2] / "src/platform/TrialBoot.cpp"
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    (path / "Logging.h").write_text("#define LOG_INF(...) ((void)0)\n")
    (path / "Arduino.h").write_text("""
struct Restart {};
struct Device { void restart() { throw Restart{}; } };
inline Device ESP;
inline void delay(unsigned) {}
""")
    (path / "esp_partition.h").write_text("""
#pragma once
#include <cstring>
#include <cstdint>
struct esp_partition_t { unsigned size = 8192, erase_size = 4096; };
constexpr int ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_DATA_OTA = 0;
inline esp_partition_t metadata;
inline int nonempty = -1, readFailure = -1;
inline auto esp_partition_find_first(int, int, const char*) { return &metadata; }
inline int esp_partition_read(const esp_partition_t*, size_t offset, void* dest, size_t size) {
  const int slot = offset / 4096;
  std::memset(dest, 255, size);
  if (slot == nonempty) static_cast<unsigned char*>(dest)[0] = 4;
  return slot == readFailure ? 1 : 0;
}
""")
    (path / "esp_ota_ops.h").write_text("""
#include <esp_partition.h>
struct Partition { unsigned address; int subtype = 16; };
enum esp_ota_img_states_t { ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID };
constexpr int ESP_OK = 0, ESP_ERR_NOT_FOUND = 5, ESP_PARTITION_SUBTYPE_APP_FACTORY = 0;
inline Partition app0{0x10000}, app1{0x780000};
inline Partition* running = &app1;
inline Partition* selected = &app1;
inline esp_ota_img_states_t current = ESP_OTA_IMG_PENDING_VERIFY;
inline int readError = 0, writeError = 0, marks = 0;
inline bool lostWrite = false, failOnce = false;
inline Partition* esp_ota_get_running_partition() { return running; }
inline Partition* esp_ota_get_boot_partition() { return selected; }
inline int esp_ota_get_state_partition(const Partition*, esp_ota_img_states_t* out) {
  if (failOnce) { failOnce = false; return ESP_ERR_NOT_FOUND; }
  *out = current;
  return readError;
}
inline int esp_ota_mark_app_valid_cancel_rollback() {
  marks++;
  if (!writeError && !lostWrite) current = ESP_OTA_IMG_VALID;
  return writeError;
}
""")
    (path / "check.cpp").write_text("""
#include <cassert>
#include <Arduino.h>
#include <esp_ota_ops.h>
#include "TrialBoot.h"

extern "C" bool verifyRollbackLater();

int main() {
  using namespace trial_boot;
  assert(verifyRollbackLater() && state() == State::Pending);
  try { restart(); } catch (Restart&) {}
  assert(marks == 0 && state() == State::Pending);
  running = nullptr;
  assert(state() == State::Unavailable && !confirm());
  running = &app1;
  selected = nullptr;
  assert(!confirm());
  selected = &app0;
  assert(!confirm());
  selected = &app1;
  failOnce = true;
  assert(state() == State::Pending);
  readError = ESP_ERR_NOT_FOUND;
  for (int i = 0; i < 2; ++i) {
    nonempty = i;
    assert(state() == State::Unavailable && !confirm());
    nonempty = -1;
    readFailure = i;
    assert(state() == State::Unavailable && !confirm());
    readFailure = -1;
  }
  assert(state() == State::Normal && !confirm());
  selected = nullptr;
  assert(state() == State::Unavailable && !confirm());
  selected = &app1;
  readError = 1;
  assert(state() == State::Unavailable && !confirm());
  running->subtype = ESP_PARTITION_SUBTYPE_APP_FACTORY;
  assert(state() == State::Normal && !confirm());
  running->subtype = 17;
  readError = 0;
  current = ESP_OTA_IMG_VALID;
  assert(state() == State::Normal && !confirm() && marks == 0);
  current = ESP_OTA_IMG_PENDING_VERIFY;
  writeError = 1;
  assert(!confirm() && state() == State::Pending && marks == 1);
  writeError = 0;
  lostWrite = true;
  assert(!confirm() && state() == State::Pending && marks == 2);
  lostWrite = false;
  assert(confirm() && state() == State::Normal && marks == 3);
  assert(!confirm() && marks == 3);
}
""")
    subprocess.run([os.getenv("CXX", "c++"), "-std=c++20", "-DFREEINK_DEVICE_X3=1",
                    "-I", path, "-I", source.parent, "-I", source.parent.parent, source, path / "check.cpp",
                    "-o", path / "check"], check=True)
    subprocess.run([path / "check"], check=True, timeout=5)
print("PASS deferred hook, reset, slot mismatch, read and write failures, readback and one-time acceptance")
