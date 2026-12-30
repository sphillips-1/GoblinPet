#pragma once
#include "rival_revision.h"
#include <nvs.h>

namespace rival_revision {
// Separate from gameplay, identity, Wi-Fi and OTA storage.
struct NvsStore {
  Read read(uint8_t *out, size_t size) {
    nvs_handle_t handle;
    esp_err_t e=nvs_open("gv-rival-rev",NVS_READONLY,&handle);
    if (e==ESP_ERR_NVS_NOT_FOUND) return Read::Missing;
    if (e!=ESP_OK) return Read::Error;
    size_t actual=0;
    e=nvs_get_blob(handle,"reserve-v1",nullptr,&actual);
    if (e==ESP_ERR_NVS_NOT_FOUND) { nvs_close(handle); return Read::Missing; }
    if (e!=ESP_OK || actual!=size) { nvs_close(handle); return Read::Error; }
    e=nvs_get_blob(handle,"reserve-v1",out,&actual);
    nvs_close(handle);
    return e==ESP_OK && actual==size ? Read::Present : Read::Error;
  }
  bool write(const uint8_t *data, size_t size) {
    nvs_handle_t handle;
    if (nvs_open("gv-rival-rev",NVS_READWRITE,&handle)!=ESP_OK) return false;
    esp_err_t e=nvs_set_blob(handle,"reserve-v1",data,size);
    if (e==ESP_OK) e=nvs_commit(handle);
    nvs_close(handle);
    return e==ESP_OK;
  }
};
} // namespace rival_revision
