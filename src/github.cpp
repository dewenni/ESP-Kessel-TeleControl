#include <github.h>
#include <cstdio>
#include <cstring>

namespace {
constexpr char owner[] = "dewenni";
constexpr char repo[] = "ESP-Kessel-TeleControl";
GithubReleaseOTA github(owner, repo);

// The release workflow and scripts/checkVersion.py use vX.Y.Z.
bool validTag(const char *tag) {
  if (!tag || *tag++ != 'v') return false;
  for (int i = 0; i < 3; ++i) {
    if (i && *tag++ != '.') return false;
    const size_t digits = strspn(tag, "0123456789");
    if (!digits) return false;
    tag += digits;
  }
  return !*tag;
}
}

bool ghGetLatestRelease(GithubReleaseInfo &info) {
  info = {};
  auto release = github.getLatestReleaseMetadata();
  if (!validTag(release.tag_name) || strlen(release.tag_name) >= sizeof(info.tag) || !release.html_url) {
    github.freeRelease(release);
    return false;
  }
  strcpy(info.tag, release.tag_name);
  snprintf(info.url, sizeof(info.url), "https://github.com/%s/%s/releases/tag/%s", owner, repo, info.tag);

  // The target matches the PlatformIO release profile, including S3 and C3.
  char expected[96];
  snprintf(expected, sizeof(expected), CONFIG_IDF_TARGET "_kessel_telecontrol_ota_%s.bin", info.tag);
  for (const auto &asset : release.assets) {
    if (asset.name && strcmp(asset.name, expected) == 0 && asset.id > 0) {
      info.assetId = asset.id;
      break;
    }
  }
  github.freeRelease(release);
  return true;
}

int ghStartOtaUpdate(const GithubReleaseInfo &info, void (*progress)(int)) {
  if (info.assetId <= 0) return OTA_NULL_URL;
  github.setProgressCallback(progress);
  return github.flashByAssetId(info.assetId, FLASH_TYPE_FIRMWARE);
}
