#include <github.h>
#include <string_view>

int main() {
  constexpr std::string_view target = CONFIG_IDF_TARGET;
  const int expected = target == "esp32" ? 11 : target == "esp32s3" ? 12 : 13;
  constexpr char url[] = "https://github.com/dewenni/ESP-Kessel-TeleControl/releases/tag/v1.2.3";
  GithubReleaseInfo info;
  mockRelease = {"v1.2.3", url, {
    {CONFIG_IDF_TARGET "_kessel_telecontrol_flash_v1.2.3.bin", 1},
    {CONFIG_IDF_TARGET "_kessel_telecontrol_debug_v1.2.3.zip", 2},
    {CONFIG_IDF_TARGET "_kessel_telecontrol_ota_v1.2.2.bin", 3},
    {CONFIG_IDF_TARGET "_kessel_telecontrol_ota_v1.2.3.bin.old", 4},
    {CONFIG_IDF_TARGET "_kessel_telecontrol_ota_v1.2.3.bin", 0},
    {nullptr, 5},
    {"esp32s3_kessel_telecontrol_ota_v1.2.3.bin", 12},
    {"esp32c3_kessel_telecontrol_ota_v1.2.3.bin", 13},
    {"esp32_kessel_telecontrol_ota_v1.2.3.bin", 11},
  }};
  assert(ghGetLatestRelease(info));
  assert(!strcmp(info.tag, "v1.2.3") && !strcmp(info.url, url));
  assert(info.assetId == expected && !flashedId);
  static int progress;
  assert(ghStartOtaUpdate(info, [](int value) { progress = value; }) == OTA_SUCCESS);
  assert(flashedId == expected && progress == 50);

  // A second check without a matching image must invalidate the previous selection.
  flashedId = 0;
  auto &assets = mockRelease.assets;
  for (auto it = assets.begin(); it != assets.end(); ++it) {
    if (it->id == expected) {
      assets.erase(it);
      break;
    }
  }
  assert(ghGetLatestRelease(info) && !info.assetId);
  assert(ghStartOtaUpdate(info, nullptr) == OTA_NULL_URL && !flashedId);

  for (const char *tag : {"", "v2", "v1..3", "v1.2.3-rc1", "v1.2.3/extra", "v1.2.123456789012345678901234567890"}) {
    mockRelease.tag_name = tag;
    assert(!ghGetLatestRelease(info));
    assert(!info.tag[0] && !info.url[0] && !info.assetId);
  }
  mockRelease = {};
  assert(!ghGetLatestRelease(info) && !info.assetId);
}
