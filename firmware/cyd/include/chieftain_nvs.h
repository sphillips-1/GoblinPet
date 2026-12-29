#pragma once
#include <nvs.h>
#include "chieftain_activation.h"

// Raw NVS distinguishes NOT_FOUND from wrong type, invalid handle, size and
// other errors. Never truncate, erase or write provisioning namespaces.
class ChiefNvs final : public save_migration::Store {
  nvs_handle_t handle = 0;
  bool opened = false;
public:
  bool begin(const char *name) {
    opened = nvs_open(name, NVS_READWRITE, &handle) == ESP_OK;
    return opened;
  }
  save_migration::Read read(const char *key, uint8_t *data, size_t capacity, size_t &n) override {
    using save_migration::Read;
    n = 0;
    if (!opened) return Read::Error;
    esp_err_t result = nvs_get_blob(handle, key, nullptr, &n);
    if (result == ESP_ERR_NVS_NOT_FOUND) return Read::Missing;
    if (result != ESP_OK || n > capacity || !n) return Read::Error;
    size_t actual = n;
    return nvs_get_blob(handle, key, data, &actual) == ESP_OK && actual == n
      ? Read::Found : Read::Error;
  }
  bool write(const char *key, const uint8_t *data, size_t n) override {
    return opened && nvs_set_blob(handle, key, data, n) == ESP_OK && nvs_commit(handle) == ESP_OK;
  }
  ~ChiefNvs() override { if (opened) nvs_close(handle); }
};
