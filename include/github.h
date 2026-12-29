#pragma once
#include <GithubReleaseOTA.h>

// Retain only the selected GitHub asset ID between check and confirmation.
struct GithubReleaseInfo {
  char tag[32]{};
  char url[128]{};
  int assetId = 0;
};

bool ghGetLatestRelease(GithubReleaseInfo &info);
int ghStartOtaUpdate(const GithubReleaseInfo &info, void (*progress)(int));
