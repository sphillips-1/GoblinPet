#pragma once
#include <nvs.h>
#include <esp_timer.h>
#include <esp_sntp.h>
#include <atomic>
#include "chieftain_activation.h"

namespace chief_device {
class NvsStore final : public save_migration::Store {
  nvs_handle_t handle = 0;
public:
  bool begin(const char *name) { return nvs_open(name, NVS_READWRITE, &handle) == ESP_OK; }
  save_migration::Read read(const char *key, uint8_t *out, size_t capacity, size_t &size) override {
    size = 0;
    esp_err_t err = nvs_get_blob(handle, key, nullptr, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND) return save_migration::Read::Missing;
    if (err != ESP_OK || !size || size > capacity) return save_migration::Read::Error;
    return nvs_get_blob(handle, key, out, &size) == ESP_OK
      ? save_migration::Read::Found : save_migration::Read::Error;
  }
  bool write(const char *key, const uint8_t *data, size_t size) override {
    return nvs_set_blob(handle, key, data, size) == ESP_OK && nvs_commit(handle) == ESP_OK;
  }
};
// A plausible system timestamp alone is insufficient. Only an SNTP callback
// in this boot establishes trust. esp_timer is monotonic and 64-bit.
static std::atomic<bool> synchronized{false};
inline void onSync(struct timeval *) { synchronized.store(true); }
inline void configureClock() { sntp_set_time_sync_notification_cb(onSync); }
inline uint64_t mono() { return uint64_t(esp_timer_get_time()) / 1000000; }
inline uint64_t utc() {
  if (!synchronized.load()) return 0;
  time_t now = time(nullptr);
  return now > 1700000000 ? uint64_t(now) : 0;
}
}
