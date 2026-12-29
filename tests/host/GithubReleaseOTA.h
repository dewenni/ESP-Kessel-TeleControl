#pragma once

#include <cassert>
#include <cstring>
#include <vector>

constexpr int OTA_SUCCESS = 0;
constexpr int OTA_NULL_URL = 1;
constexpr int FLASH_TYPE_FIRMWARE = 0;

struct GithubReleaseAsset {
  const char *name;
  int id;
};

struct GithubRelease {
  const char *tag_name = nullptr;
  const char *html_url = nullptr;
  std::vector<GithubReleaseAsset> assets;
};

inline GithubRelease mockRelease;
inline int flashedId = 0;

class GithubReleaseOTA {
  void (*progress)(int) = nullptr;

public:
  GithubReleaseOTA(const char *owner, const char *repo) {
    assert(!strcmp(owner, "dewenni") && !strcmp(repo, "ESP-Kessel-TeleControl"));
  }
  GithubRelease getLatestReleaseMetadata() { return mockRelease; }
  void freeRelease(GithubRelease &release) { release = {}; }
  void setProgressCallback(void (*callback)(int)) { progress = callback; }
  int flashByAssetId(int id, int type) {
    assert(type == FLASH_TYPE_FIRMWARE);
    flashedId = id;
    if (progress) progress(50);
    return OTA_SUCCESS;
  }
};
