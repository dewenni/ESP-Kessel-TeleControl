#include <kesselStorage.h>
#include <nvs.h>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
constexpr char report[] = "von: RUECKSTAU Netz 00010.4h Netzausf. 00186.8h R.stau 0000.0h R.Stau 0000x Klappe 0008x";
constexpr char newer[] = "von: RUECKSTAU Netz 00012.7h Netzausf. 00190.0h R.stau 0000.1h R.Stau 0001x Klappe 0010x";
constexpr char alarm[] = "von: A E:072(Motor)E:072(Motor)E:074(Rueckstau)";
constexpr char info[] = "von: A E:010(Logbuch gelesen)";

void legacy(uint32_t id, const char *text, uint8_t pending = 0, uint64_t ack = 0, size_t length = 344) {
  char key[12];
  snprintf(key, sizeof(key), "sms%02u", unsigned((id - 1) % 24));
  auto &blob = nvs[key];
  blob.assign(length, 0);
  uint32_t timestamp = id + 1000;
  memcpy(blob.data(), &id, 4);
  memcpy(blob.data() + 4, &timestamp, 4);
  blob[8] = pending;
  memcpy(blob.data() + 9, text, strlen(text) + 1);
  if (length == 344) memcpy(blob.data() + 336, &ack, 8);
}

int main() {
  // Always operate in a fresh directory, even when the binary is run manually.
  assert(fs::create_directory("storage-test"));
  fs::current_path("storage-test");
  std::ofstream("config.json") << "keep";
  nvs["other"] = {1};
  legacy(23, report);
  legacy(24, info, KESSEL_MQTT, 0, 332);
  legacy(25, alarm, KESSEL_PUSHOVER, 2);
  legacy(26, newer, KESSEL_MQTT);
  // Interrupt a migration before it can commit.
  fs::create_directory("kessel.tmp");
  assert(!KesselStorage().begin() && nvs.size() == 5);
  fs::remove("kessel.tmp");
  {
    KesselStorage store;
    assert(store.begin() && nvs.size() == 1 && nvs.count("other"));
    assert(store.size() == 2 && store.latest() == 26);
    assert(store.at(0)->sequence == 24 && store.at(1)->sequence == 25);
    assert(store.find(24)->receivedAt == 1024 && store.find(25)->acknowledged == 2);
    assert(store.report()->sequence == 26 && !store.find(23));
    assert(store.nextPending(KESSEL_MQTT)->sequence == 24);
    assert(store.delivered(24, KESSEL_MQTT));
    assert(store.nextPending(KESSEL_MQTT)->sequence == 26);
    assert(store.nextPending(KESSEL_PUSHOVER)->sequence == 25);
    assert(store.acknowledge(25, 2));
    assert(store.store(report, 1027, 0) && store.size() == 2 && store.lost() == 1);
    assert(store.store("von: A Netz 00012.0h", 1028, 0) && store.size() == 3);
    assert(store.report()->sequence == 27);
    fs::create_directory("kessel.tmp");
    assert(!store.store(info, 1029, 0) && store.latest() == 28 && store.writeError());
    assert(!store.delivered(25, KESSEL_PUSHOVER) && store.find(25)->pending == KESSEL_PUSHOVER);
    assert(!store.acknowledge(25, 0) && store.find(25)->acknowledged == 6);
    assert(!store.clear(28) && store.size() == 3);
    fs::remove("kessel.tmp");
  }
  {
    KesselStorage store;
    assert(store.begin() && store.size() == 3 && store.latest() == 28);
    assert(store.find(25)->acknowledged == 6 && !store.find(24)->pending);
    assert(store.report()->sequence == 27 && !strcmp(store.report()->text.get(), report));
    assert(!store.clear(25)); // confirmation became stale
    fs::copy_file("kessel-00.bin", "old-page");
    assert(store.clear(28) && !store.size() && !store.nextPending(KESSEL_PUSHOVER));
    assert(store.latest() == 28 && store.report()->sequence == 27);
    fs::rename("old-page", "kessel-00.bin"); // power loss during cleanup
  }
  {
    KesselStorage store;
    assert(store.begin() && !store.size() && store.latest() == 28);
    assert(store.store(alarm, 1, 0) && store.latest() == 29);
    for (unsigned i = 0; i < 110; ++i) assert(store.store(report, 2, 0));
    assert(store.size() == 1 && store.latest() == 139 && store.report()->sequence == 139);
    assert(store.after(0)->sequence == 29 && store.after(29)->sequence == 139 && !store.after(139));
    const std::string longest(KESSEL_SMS_SIZE - 1, 'x');
    for (unsigned i = 0; i < 99; ++i) assert(store.store(longest.c_str(), i, 0));
    assert(store.size() == 100 && store.store(info, 4, 0));
    assert(store.at(0)->sequence == 29 && !store.find(140));
    assert(store.acknowledge(29, 0) && store.store(info, 5, 0) && store.find(29));
    assert(store.acknowledge(29, 2) && store.store(info, 6, 0) && !store.find(29));
  }
  {
    KesselStorage store;
    assert(store.begin() && store.size() == 100 && store.report()->sequence == 139);
    for (unsigned i = 1; i < 100; ++i) assert(store.at(i)->sequence > store.at(i - 1)->sequence);
    for (unsigned i = 0; i < 100; ++i) assert(store.store(alarm, i, 0));
    assert(store.blocked() && !store.store(info, 0, 0));
    KesselStorage restart;
    assert(restart.begin() && restart.blocked());
    assert(store.store(newer, 1, 0));
    assert(store.size() == 100 && store.clear(store.at(99)->sequence));
    assert(!store.blocked() && store.store(info, 2, 0));
  }
  KesselStorage finalStore;
  assert(finalStore.begin() && finalStore.size() == 1 && !strcmp(finalStore.report()->text.get(), newer));
  assert(fs::file_size("config.json") == 4);
  const uint32_t first = finalStore.latest();
  for (unsigned i = 1; i < 100; ++i) assert(finalStore.store(info, i, KESSEL_MQTT));
  assert(finalStore.store(info, 1, KESSEL_MQTT) && !finalStore.find(first));
  assert(finalStore.lost() == 0 && finalStore.store(info, 2, 0) && finalStore.lost() == 1);
  assert(finalStore.store(info, 3, 0) && finalStore.lost() == 1);
  assert(finalStore.nextPending(KESSEL_MQTT)->sequence == first + 2);

  assert(finalStore.clear(finalStore.latest()));
  assert(finalStore.store("von: A E:019(Off)E:074(Backwater)", 1, 0));
  const uint32_t outage = finalStore.latest();
  assert(finalStore.store("von: A E:042(On)", 2, 0));
  assert(finalStore.store("von: A E:083(Clear)", 3, 0));
  assert(finalStore.store("von: B E:042(On)", 4, 0));
  for (unsigned i = 0; i < 97; ++i) assert(finalStore.store(info, i, 0));
  assert(finalStore.find(outage) && finalStore.find(outage + 1) && finalStore.find(outage + 2));
  assert(!finalStore.find(outage + 3));
  assert(finalStore.acknowledge(outage, 0) && finalStore.acknowledge(outage, 1));
  assert(finalStore.store(info, 0, 0) && !finalStore.find(outage));
  assert(finalStore.store(info, 0, 0) && !finalStore.find(outage + 1));

  // Import a full, wrapped NVS ring across several files. The newest report
  // has a lower NVS slot number than the older one.
  fs::create_directory("wrapped");
  fs::current_path("wrapped");
  for (uint32_t id = 13; id <= 36; ++id) legacy(id, id == 23 || id == 25 ? report : info);
  KesselStorage imported;
  assert(imported.begin() && imported.size() == 22 && imported.report()->sequence == 25);
  assert(imported.at(0)->sequence == 13 && imported.at(21)->sequence == 36);
  assert(nvs.size() == 1 && nvs.count("other"));
  KesselStorage loaded;
  assert(loaded.begin() && loaded.size() == 22 && loaded.latest() == 36);
  assert(loaded.after(22)->sequence == 24 && loaded.after(24)->sequence == 25 && loaded.after(25)->sequence == 26);
  assert(loaded.store(info, 100, 0) && loaded.latest() == 37);
  assert(loaded.store(newer, 101, KESSEL_MQTT) && loaded.clear(37));
  assert(loaded.nextPending(KESSEL_MQTT)->sequence == 38);
  KesselStorage cleared;
  assert(cleared.begin() && !cleared.size() && cleared.report()->sequence == 38);
  assert(cleared.nextPending(KESSEL_MQTT)->sequence == 38);
}
