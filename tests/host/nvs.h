#pragma once
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using nvs_handle_t = int;
enum { ESP_OK, ESP_ERR_NVS_NOT_FOUND, NVS_READONLY, NVS_READWRITE };
inline std::map<std::string, std::vector<uint8_t>> nvs;
inline int nvs_open(const char *name, int mode, int *handle) {
  assert(!strcmp(name, "kessel"));
  *handle = mode;
  return nvs.empty() ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
inline int nvs_get_blob(int handle, const char *key, void *dest, size_t *size) {
  assert(handle == NVS_READONLY);
  if (!nvs.count(key)) return ESP_ERR_NVS_NOT_FOUND;
  assert(nvs[key].size() <= *size);
  *size = nvs[key].size();
  memcpy(dest, nvs[key].data(), *size);
  return ESP_OK;
}
inline int nvs_erase_key(int handle, const char *key) {
  assert(handle == NVS_READWRITE);
  return nvs.erase(key) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}
inline int nvs_commit(int) { return ESP_OK; }
inline void nvs_close(int) {}
