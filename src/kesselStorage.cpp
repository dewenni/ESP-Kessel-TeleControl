#include <kesselStorage.h>
#include <esp_log.h>
#include <nvs.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <new>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr char tag[] = "KESSEL";
#ifndef KESSEL_STORAGE_DIR
#define KESSEL_STORAGE_DIR "/littlefs"
#endif
constexpr char tempFile[] = KESSEL_STORAGE_DIR "/kessel.tmp";
constexpr char reportFile[] = KESSEL_STORAGE_DIR "/kessel-report.bin";
constexpr uint32_t magic = 0x01414b46; // FKA, format 1
struct Page {
  uint32_t format, cleared, number, length;
};
struct Entry {
  uint64_t acknowledged;
  uint32_t sequence, receivedAt;
  uint16_t length;
  uint8_t pending, slot;
  uint32_t reserved;
};
static_assert(sizeof(Page) == 16 && sizeof(Entry) == 24);
constexpr size_t maxBytes = sizeof(Page) + 10 * (sizeof(Entry) + KESSEL_SMS_SIZE);
static_assert(maxBytes < 4096);

void pageName(char *name, size_t page) {
  if (page == KESSEL_RECORD_LIMIT / 10) strcpy(name, reportFile);
  else snprintf(name, 64, KESSEL_STORAGE_DIR "/kessel-%02u.bin", static_cast<unsigned>(page));
}

// Close and read back the replacement before publishing it. A failed write
// leaves the old page, including its delivery and acknowledgement bits, intact.
bool replaceFile(const char *name, const uint8_t *bytes, size_t length) {
  FILE *file = fopen(tempFile, "wb");
  if (!file) return false;
  bool ok = fwrite(bytes, 1, length, file) == length && !fflush(file) && !fsync(fileno(file));
  if (fclose(file)) ok = false;
  if (ok) {
    file = fopen(tempFile, "rb");
    ok = file != nullptr;
    if (file) {
      uint8_t check[128];
      while (ok && length) {
        const size_t n = std::min(length, sizeof(check));
        ok = fread(check, 1, n, file) == n && !memcmp(check, bytes, n);
        bytes += n;
        length -= n;
      }
      ok = ok && fgetc(file) == EOF && !ferror(file);
      if (fclose(file)) ok = false;
    }
  }
  if (ok && !rename(tempFile, name)) return true;
  remove(tempFile);
  return false;
}

bool copyText(KesselRecord &record, const char *text, size_t length) {
  if (!length || length >= KESSEL_SMS_SIZE || memchr(text, 0, length)) return false;
  record.text.reset(new (std::nothrow) char[length + 1]);
  if (!record.text) return false;
  memcpy(record.text.get(), text, length);
  record.text[length] = 0;
  return true;
}

// Losing a matching clearance while keeping an older alarm would make
// the dashboard and Home Assistant report another outage or backwater.
bool needsClearance(const KesselRecord *const *history, size_t count,
                    std::string_view station, std::string_view alarm) {
  while (count) {
    const char *cursor = history[--count]->text.get();
    if (kesselStationName(cursor) != station) continue;
    KesselEvent event;
    bool found = false, active = false;
    while (nextKesselEvent(cursor, event)) {
      if (event.id == alarm) found = active = true;
      if (kesselClearedAlarm(event.id) == alarm) { found = true; active = false; }
    }
    if (found) return active;
  }
  return false;
}
}

KesselRecord *KesselStorage::replacement() const {
  KesselRecord *pending = nullptr;
  for (size_t i = 0; i < count; ++i) {
    const auto &r = *ordered[i];
    const KesselSms sms(r.text.get(), r.acknowledged);
    const bool keep = std::any_of(sms.begin(), sms.end(), [&](const KesselEvent &event) {
      if (kesselIsAlarm(event.id)) return !(sms.acknowledged & (uint64_t{1} << event.index));
      const auto alarm = kesselClearedAlarm(event.id);
      return !alarm.empty() && !sms.station.empty() && needsClearance(ordered, i, sms.station, alarm);
    });
    if (keep) continue;
    if (!r.pending) return ordered[i];
    if (!pending) pending = ordered[i];
  }
  return pending;
}

bool KesselStorage::savePage(size_t page) {
  const size_t first = page * perPage;
  const size_t end = page == reportPage ? first + 1 : first + perPage;
  size_t length = sizeof(Page);
  for (size_t i = first; i < end; ++i) {
    if (slots[i].sequence) length += sizeof(Entry) + strlen(slots[i].text.get());
  }
  std::unique_ptr<uint8_t[]> bytes(new (std::nothrow) uint8_t[length]);
  if (!bytes) return false;
  const Page header{magic, cleared, static_cast<uint32_t>(page), static_cast<uint32_t>(length)};
  memcpy(bytes.get(), &header, sizeof(header));
  auto *cursor = bytes.get() + sizeof(header);
  for (size_t i = first; i < end; ++i) {
    const auto &r = slots[i];
    if (!r.sequence) continue;
    const auto n = static_cast<uint16_t>(strlen(r.text.get()));
    const Entry e{r.acknowledged, r.sequence, r.receivedAt, n, r.pending, static_cast<uint8_t>(i), 0};
    memcpy(cursor, &e, sizeof(e));
    cursor += sizeof(e);
    memcpy(cursor, r.text.get(), n);
    cursor += n;
  }
  char name[64];
  pageName(name, page);
  return replaceFile(name, bytes.get(), length);
}

bool KesselStorage::readPage(size_t page) {
  char name[64];
  pageName(name, page);
  FILE *file = fopen(name, "rb");
  if (!file) return page != reportPage && errno == ENOENT;
  Page header{};
  bool ok = fread(&header, sizeof(header), 1, file) == 1 && header.format == magic &&
            header.number == page && header.length >= sizeof(header) && header.length <= maxBytes;
  if (ok && page == reportPage) cleared = header.cleared;
  if (ok && header.cleared != cleared) {
    // Deletion was committed before an old page could be unlinked.
    fclose(file);
    return header.cleared < cleared;
  }
  size_t offset = sizeof(header);
  while (ok && offset < header.length) {
    Entry e{};
    char text[KESSEL_SMS_SIZE];
    ok = fread(&e, sizeof(e), 1, file) == 1 && e.slot <= KESSEL_RECORD_LIMIT &&
         e.slot / perPage == page && !slots[e.slot].sequence && e.sequence &&
         (page == reportPage || e.sequence > cleared) && e.length < sizeof(text) &&
         fread(text, 1, e.length, file) == e.length && copyText(slots[e.slot], text, e.length);
    if (!ok) break;
    auto &r = slots[e.slot];
    r.sequence = e.sequence;
    r.receivedAt = e.receivedAt;
    r.acknowledged = e.acknowledged;
    r.pending = e.pending;
    offset += sizeof(e) + e.length;
  }
  ok = ok && offset == header.length && fgetc(file) == EOF && !ferror(file);
  fclose(file);
  return ok;
}

bool KesselStorage::migrate() {
  // The old layouts had three padding bytes after text and, since v2, an
  // aligned 64-bit acknowledgement mask. Never depend on the host ABI here.
  nvs_handle_t handle{};
  const auto opened = nvs_open("kessel", NVS_READONLY, &handle);
  if (opened != ESP_OK && opened != ESP_ERR_NVS_NOT_FOUND) return false;
  bool ok = true;
  size_t used = 0;
  uint32_t imported = 0;
  if (opened == ESP_OK) {
    for (unsigned i = 0; i < 24; ++i) {
      char key[12];
      snprintf(key, sizeof(key), "sms%02u", i);
      uint8_t raw[344]{};
      size_t length = sizeof(raw);
      const auto result = nvs_get_blob(handle, key, raw, &length);
      if (result == ESP_ERR_NVS_NOT_FOUND) continue;
      KesselRecord record{};
      memcpy(&record.sequence, raw, 4);
      memcpy(&record.receivedAt, raw + 4, 4);
      record.pending = raw[8];
      if (length == sizeof(raw)) memcpy(&record.acknowledged, raw + 336, 8);
      const char *text = reinterpret_cast<const char *>(raw + 9);
      if (result != ESP_OK || (length != 332 && length != sizeof(raw)) || !record.sequence ||
          (record.sequence - 1) % 24 != i || !copyText(record, text, strnlen(text, KESSEL_SMS_SIZE))) {
        ESP_LOGE(tag, "Cannot migrate NVS slot %u", i);
        ok = false;
        break;
      }
      imported |= 1U << i;
      if (KesselSms(text).statistics()) {
        auto &report = slots[KESSEL_RECORD_LIMIT];
        if (record.sequence > report.sequence) std::swap(record, report);
        if (record.pending) ++lostDeliveries;
      } else {
        slots[used++] = std::move(record);
      }
    }
    nvs_close(handle);
  }
  if (!ok) return false;
  for (size_t page = 0; page * perPage < used; ++page) {
    if (!savePage(page)) return false;
  }
  // The report page is the commit point. Until it exists a restart retries
  // the import from NVS. A later restart must never replay stale NVS data.
  if (!savePage(reportPage)) return false;
  if (imported && nvs_open("kessel", NVS_READWRITE, &handle) == ESP_OK) {
    for (unsigned i = 0; i < 24; ++i) {
      if (!(imported & (1U << i))) continue;
      char key[12];
      snprintf(key, sizeof(key), "sms%02u", i);
      if (nvs_erase_key(handle, key) != ESP_OK) ESP_LOGW(tag, "NVS cleanup failed for %s", key);
    }
    if (nvs_commit(handle) != ESP_OK) ESP_LOGW(tag, "NVS cleanup failed");
    nvs_close(handle);
  }
  return true;
}

void KesselStorage::indexRecords() {
  count = 0;
  last = cleared;
  for (auto &r : slots) {
    if (!r.sequence) continue;
    last = std::max(last, r.sequence);
    if (&r != &slots[KESSEL_RECORD_LIMIT]) ordered[count++] = &r;
  }
  std::sort(ordered, ordered + count, [](const auto *a, const auto *b) { return a->sequence < b->sequence; });
  full = count == KESSEL_RECORD_LIMIT && !replacement();
}

bool KesselStorage::begin() {
  struct stat info{};
  if (stat(reportFile, &info) == 0) {
    if (!readPage(reportPage)) return false;
    for (size_t i = 0; i < reportPage; ++i) if (!readPage(i)) return false;
  } else if (errno != ENOENT || !migrate()) {
    return false;
  }
  indexRecords();
  ready = true;
  return true;
}

const KesselRecord *KesselStorage::find(uint32_t sequence) const {
  if (!sequence) return nullptr;
  for (const auto &r : slots) if (r.sequence == sequence) return &r;
  return nullptr;
}

KesselRecord *KesselStorage::lookup(uint32_t sequence) {
  return const_cast<KesselRecord *>(find(sequence));
}

const KesselRecord *KesselStorage::after(uint32_t sequence) const {
  const auto next = std::upper_bound(ordered, ordered + count, sequence,
                                     [](uint32_t id, const auto *r) { return id < r->sequence; });
  const auto *stats = report();
  if (stats && stats->sequence > sequence && (next == ordered + count || stats->sequence < (*next)->sequence)) return stats;
  return next == ordered + count ? nullptr : *next;
}

const KesselRecord *KesselStorage::nextPending(KesselDelivery destination) const {
  if (!ready) return nullptr;
  const KesselRecord *first = report();
  if (first && !(first->pending & destination)) first = nullptr;
  for (size_t i = 0; i < count; ++i) {
    if (first && first->sequence < ordered[i]->sequence) break;
    if (ordered[i]->pending & destination) return ordered[i];
  }
  return first;
}

bool KesselStorage::store(const char *text, uint32_t receivedAt, uint8_t pending) {
  if (!ready || last == UINT32_MAX) return false;
  const bool stats = KesselSms(text).statistics();
  auto *target = &slots[KESSEL_RECORD_LIMIT];
  if (!stats) {
    if (full) return false;
    target = nullptr;
    for (size_t i = 0; i < KESSEL_RECORD_LIMIT; ++i) {
      if (!slots[i].sequence) { target = &slots[i]; break; }
    }
    if (!target) target = replacement();
    if (!target) return false;
  }
  KesselRecord record{};
  record.sequence = last + 1;
  record.receivedAt = receivedAt;
  record.pending = pending;
  if (!copyText(record, text, strlen(text))) { failed = true; return false; }
  std::swap(record, *target);
  failed = !savePage((target - slots) / perPage);
  if (failed) {
    std::swap(record, *target);
    return false;
  }
  if (record.pending) {
    ++lostDeliveries;
    ESP_LOGW(tag, "Undelivered SMS #%lu replaced", static_cast<unsigned long>(record.sequence));
  }
  indexRecords();
  return true;
}

bool KesselStorage::delivered(uint32_t sequence, KesselDelivery destination) {
  if (!ready) return false;
  auto *record = lookup(sequence);
  if (!record || !(record->pending & destination)) return true;
  record->pending &= ~destination;
  failed = !savePage((record - slots) / perPage);
  if (failed) record->pending |= destination;
  return !failed;
}

bool KesselStorage::acknowledge(uint32_t sequence, uint8_t index) {
  if (!ready) return false;
  auto *record = lookup(sequence);
  if (!record) return false;
  const uint64_t bit = kesselAlarmBit(record->text.get(), index);
  if (!bit) return false;
  if (record->acknowledged & bit) return true;
  record->acknowledged |= bit;
  failed = !savePage((record - slots) / perPage);
  if (failed) record->acknowledged &= ~bit;
  else if (full) full = !replacement();
  return !failed;
}

bool KesselStorage::clear(uint32_t expectedLastEvent) {
  if (!ready || !count || ordered[count - 1]->sequence != expectedLastEvent) return false;
  const auto previous = cleared;
  cleared = last;
  failed = !savePage(reportPage);
  if (failed) { cleared = previous; return false; }
  for (size_t i = 0; i < count; ++i) *ordered[i] = {};
  count = 0;
  full = false;
  for (size_t i = 0; i < reportPage; ++i) {
    char name[64];
    pageName(name, i);
    if (remove(name) && errno != ENOENT) ESP_LOGW(tag, "Old SMS page %u retained", unsigned(i));
  }
  return true;
}
