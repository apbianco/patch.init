// Persistent QSPI NOR Flash storage layer for patch.Init() applications.
//
// Partitioning & safety guarantees:
// - All records live inside the first 256 KB of the 8 MB external QSPI flash
//   (0x90000000 .. 0x9003FFFF), which libDaisy's Daisy Bootloader leaves
//   untouched when flashing BOOT_SRAM apps starting at 0x90040000 (and which
//   internal-flash BOOT_NONE DFU updates never touch).
// - Starts at offset 0x010000 (64 KB) to avoid colliding with stock libDaisy
//   PersistentStorage examples that default to offset 0x000000.
// - Every partition is 4 KB-sector aligned (IS25LP064A minimum erase unit) and
//   verified at compile time for alignment, non-overlap, and bounds.
// - Supports A/B sector ping-pong with a monotonic sequence counter, header-last
//   writes, IEEE CRC32 validation, and unchanged-payload skip to minimize flash
//   wear and survive unexpected power loss mid-write.
// - Note: QSPI writes work in BOOT_NONE (internal flash) and BOOT_SRAM, but are
//   blocked by libDaisy when executing directly from QSPI (BOOT_QSPI).

#ifndef STORAGE_H
#define STORAGE_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "sys/dma.h"
#include "util.h"

namespace nvram {

// IS25LP064A minimum sector erase size and bootloader-safe QSPI region bounds.
constexpr uint32_t kSectorSize = 0x1000;   // 4 KB
constexpr uint32_t kSafeBase   = 0x010000; // 64 KB (above default offset 0)
constexpr uint32_t kSafeLimit  = 0x040000; // 256 KB (below 0x90040000 app area)

// Fixed 8-byte ASCII tag (up to 7 printable chars + trailing NUL).
constexpr size_t kTagSize = 8;

// Partition descriptor in the repo-wide QSPI storage map.
struct SlotConfig {
  const char *tag;          // Up to 7 ASCII chars (stored zero-padded in 8B)
  uint32_t    offset;       // Start byte offset in QSPI (4 KB aligned)
  uint32_t    sector_bytes; // Size of one copy in bytes (multiple of 4 KB)
  bool        ab_redundant; // true = 2 copies (A/B ping-pong), false = 1 copy

  constexpr uint32_t TotalBytes() const {
    return ab_redundant ? (sector_bytes * 2U) : sector_bytes;
  }

  constexpr uint32_t EndOffset() const {
    return offset + TotalBytes();
  }

  constexpr uint32_t BankOffset(int bank) const {
    return offset + ((ab_redundant && bank == 1) ? sector_bytes : 0U);
  }
};

// ============================================================================
// Repo-wide QSPI Partition Map (0x010000 .. 0x03FFFF = 192 KB safe zone)
// ============================================================================
// Add new applications at the end using the previous slot's EndOffset().
// Never shift existing offsets once flashed to hardware.

// Shared 1V/oct per-semitone tuning table (C0..B5) used by GCCA and GCCA-2.
constexpr SlotConfig kSlotTune       = { "TUNE",   0x010000, 0x1000, true }; // 8 KB  (0x010000..0x011FFF)
// GCCA application-specific settings.
constexpr SlotConfig kSlotGcca       = { "GCCA",   0x012000, 0x1000, true }; // 8 KB  (0x012000..0x013FFF)
// GCCA-2 application-specific settings.
constexpr SlotConfig kSlotGcca2      = { "GCCA-2", 0x014000, 0x1000, true }; // 8 KB  (0x014000..0x015FFF)
// CVRecorder recorded sequence & settings (32 KB per A/B copy).
constexpr SlotConfig kSlotCvRecorder = { "CVREC",  0x016000, 0x8000, true }; // 64 KB (0x016000..0x025FFF)
// Free space remaining below kSafeLimit: 0x026000 .. 0x03FFFF (104 KB = 26 sectors).

constexpr bool IsValidSlot(const SlotConfig &s) {
  return (s.offset >= kSafeBase) &&
         ((s.offset % kSectorSize) == 0) &&
         (s.sector_bytes >= kSectorSize) &&
         ((s.sector_bytes % kSectorSize) == 0) &&
         (s.EndOffset() <= kSafeLimit);
}

static_assert(IsValidSlot(kSlotTune),       "kSlotTune alignment/bounds invalid");
static_assert(IsValidSlot(kSlotGcca),       "kSlotGcca alignment/bounds invalid");
static_assert(IsValidSlot(kSlotGcca2),      "kSlotGcca2 alignment/bounds invalid");
static_assert(IsValidSlot(kSlotCvRecorder), "kSlotCvRecorder alignment/bounds invalid");
static_assert(kSlotTune.EndOffset()  <= kSlotGcca.offset,       "kSlotTune overlaps kSlotGcca");
static_assert(kSlotGcca.EndOffset()  <= kSlotGcca2.offset,      "kSlotGcca overlaps kSlotGcca2");
static_assert(kSlotGcca2.EndOffset() <= kSlotCvRecorder.offset, "kSlotGcca2 overlaps kSlotCvRecorder");

// ============================================================================
// Shared Payload Definitions
// ============================================================================

// Shared 1V/oct per-semitone tuning trim table across C0..B5 (6 octaves * 12).
constexpr size_t   kSharedTuneNoteCount = 72;
constexpr uint16_t kTuneTableVersion    = 1;

struct TuneTableData {
  float semitone_tune_v[kSharedTuneNoteCount];
};

static_assert(std::is_trivially_copyable<TuneTableData>::value,
              "TuneTableData must be trivially copyable");

// ============================================================================
// Self-Describing On-Flash Record Header (20 bytes, 4-byte aligned)
// ============================================================================

struct RecordHeader {
  char     tag[kTagSize]; // Zero-padded ASCII tag (max 7 chars + NUL)
  uint16_t version;       // Schema version
  uint16_t payload_size;  // Payload byte length (sizeof(T))
  uint32_t seq;           // Monotonic write counter (1, 2, ...) for A/B selection
  uint32_t crc32;         // IEEE CRC32 over header[0..15] + payload bytes

  RecordHeader()
    : tag{}, version(0), payload_size(0), seq(0), crc32(0) {}

  RecordHeader(const char *tag_str, uint16_t ver, uint16_t size,
               uint32_t sequence = 0, uint32_t crc = 0)
    : tag{}, version(ver), payload_size(size), seq(sequence), crc32(crc) {
    SetTag(tag_str);
  }

  void SetTag(const char *tag_str) {
    std::memset(tag, 0, sizeof(tag));
    if (tag_str != nullptr) {
      for (size_t i = 0; i < (kTagSize - 1) && tag_str[i] != '\0'; ++i) {
        tag[i] = tag_str[i];
      }
    }
  }

  // Sanitize an unvalidated header read from raw flash so GetTag() is always
  // a safe printable NUL-terminated string.
  void SanitizeTag() {
    bool hit_nul = false;
    for (size_t i = 0; i < kTagSize - 1; ++i) {
      if (hit_nul || tag[i] == '\0') {
        tag[i] = '\0';
        hit_nul = true;
      } else if (tag[i] < 0x20 || tag[i] > 0x7E) {
        tag[i] = '?';
      }
    }
    tag[kTagSize - 1] = '\0';
  }

  // Copy a sanitized NUL-terminated tag into caller-provided storage.
  void CopyTag(char out[kTagSize + 1]) const {
    size_t i = 0;
    for (; i < kTagSize && tag[i] != '\0'; ++i) {
      char c = tag[i];
      out[i] = (c >= 0x20 && c <= 0x7E) ? c : '?';
    }
    out[i] = '\0';
  }

  bool MatchesTag(const char *expected) const {
    char expected_buf[kTagSize] = {};
    if (expected != nullptr) {
      for (size_t i = 0; i < (kTagSize - 1) && expected[i] != '\0'; ++i) {
        expected_buf[i] = expected[i];
      }
    }
    return std::memcmp(tag, expected_buf, kTagSize) == 0;
  }

  bool IsErased() const {
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(this);
    for (size_t i = 0; i < sizeof(RecordHeader); ++i) {
      if (bytes[i] != 0xFF) {
        return false;
      }
    }
    return true;
  }

  const char *GetTag() const { return tag; }
  uint16_t    GetVersion() const { return version; }
  uint16_t    GetPayloadSize() const { return payload_size; }
  uint32_t    GetSequence() const { return seq; }
  uint32_t    GetCrc32() const { return crc32; }
};

static_assert(sizeof(RecordHeader) == 20, "RecordHeader must remain 20 bytes");
static_assert(offsetof(RecordHeader, crc32) == 16,
              "RecordHeader::crc32 must be at byte offset 16 with no padding");
static_assert(std::is_trivially_copyable<RecordHeader>::value,
              "RecordHeader must be trivially copyable");

enum class LoadStatus {
  NOT_LOADED,
  LOADED,
  EMPTY,
  TAG_MISMATCH,
  VERSION_MISMATCH,
  CORRUPT,
};

enum class SaveStatus {
  SAVED,
  UNCHANGED,
  ERROR,
};

inline const char *LoadStatusToString(LoadStatus status) {
  switch (status) {
  case LoadStatus::NOT_LOADED:       return "not loaded";
  case LoadStatus::LOADED:           return "loaded";
  case LoadStatus::EMPTY:            return "empty";
  case LoadStatus::TAG_MISMATCH:     return "tag mismatch";
  case LoadStatus::VERSION_MISMATCH: return "version mismatch";
  case LoadStatus::CORRUPT:          return "corrupt";
  }
  return "unknown";
}

// Standard IEEE 802.3 CRC-32 (reflected polynomial 0xEDB88320).
inline uint32_t Crc32Update(uint32_t crc, const uint8_t *data, size_t len) {
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 1U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
    }
  }
  return crc;
}

inline uint32_t ComputeRecordCrc32(const RecordHeader &header,
                                   const uint8_t *payload,
                                   size_t payload_size) {
  uint32_t crc = 0xFFFFFFFFU;
  crc = Crc32Update(crc,
                    reinterpret_cast<const uint8_t *>(&header),
                    offsetof(RecordHeader, crc32));
  crc = Crc32Update(crc, payload, payload_size);
  return ~crc;
}

// Non-template storage engine shared across all StorageSlot<T> and
// VariableStorageSlot instances to avoid duplicating QSPI/CRC logic in Flash.
class StorageSlotBase {
 public:
  StorageSlotBase(const SlotConfig &slot, uint16_t version,
                  size_t payload_size, bool variable_length = false)
    : slot_(slot),
      version_(version),
      payload_size_(payload_size),
      variable_length_(variable_length),
      header_(slot.tag, version, static_cast<uint16_t>(payload_size), 0, 0),
      load_status_(LoadStatus::NOT_LOADED),
      active_bank_(-1) {}

  const SlotConfig   &GetSlotConfig() const { return slot_; }
  const RecordHeader &GetHeader() const { return header_; }
  LoadStatus          GetLoadStatus() const { return load_status_; }
  bool                IsLoaded() const { return load_status_ == LoadStatus::LOADED; }
  size_t              GetMaxPayloadBytes() const { return payload_size_; }

  uint32_t GetActiveOffset() const {
    return (active_bank_ >= 0) ? slot_.BankOffset(active_bank_) : slot_.offset;
  }

  char GetActiveBankChar() const {
    if (active_bank_ == 0) {
      return 'A';
    }
    if (active_bank_ == 1) {
      return 'B';
    }
    return '-';
  }

  // Emit a concise boot/status summary identifying the app, slot tag, schema
  // version, sequence number, active A/B bank, QSPI offset, and CRC32.
  void LogStatus(const char *app_name) const {
    const char *app = (app_name != nullptr) ? app_name : "APP";
    if (load_status_ == LoadStatus::LOADED) {
      LOG_INFO("%s: read storage [%s] v%u seq=%lu bank=%c @0x%06lX (%uB, crc=0x%08lX)",
               app,
               header_.GetTag(),
               static_cast<unsigned int>(header_.GetVersion()),
               static_cast<unsigned long>(header_.GetSequence()),
               GetActiveBankChar(),
               static_cast<unsigned long>(GetActiveOffset()),
               static_cast<unsigned int>(header_.GetPayloadSize()),
               static_cast<unsigned long>(header_.GetCrc32()));
    } else if (load_status_ == LoadStatus::EMPTY) {
      LOG_INFO("%s: storage [%s] empty @0x%06lX (using defaults)",
               app,
               slot_.tag,
               static_cast<unsigned long>(slot_.offset));
    } else {
      LOG_WARN("%s: storage [%s] %s (found [%s] v%u) @0x%06lX (using defaults)",
               app,
               slot_.tag,
               LoadStatusToString(load_status_),
               header_.GetTag(),
               static_cast<unsigned int>(header_.GetVersion()),
               static_cast<unsigned long>(slot_.offset));
    }
  }

 protected:
  LoadStatus LoadRaw(void *out_payload, const void *default_payload,
                     size_t *out_bytes = nullptr) {
    QSPIHandle &qspi = GetHardware()->qspi;
    int num_banks = slot_.ab_redundant ? 2 : 1;

    int best_bank = -1;
    RecordHeader best_header;
    LoadStatus fallback_status = LoadStatus::EMPTY;
    RecordHeader fallback_header(slot_.tag, version_,
                                 variable_length_ ? 0U : static_cast<uint16_t>(payload_size_),
                                 0, 0);

    for (int bank = 0; bank < num_banks; ++bank) {
      uint32_t offset = slot_.BankOffset(bank);
      RecordHeader hdr;
      LoadStatus bank_status = InspectBank(qspi, offset, &hdr);
      if (bank_status == LoadStatus::LOADED) {
        if (best_bank < 0 ||
            static_cast<int32_t>(hdr.GetSequence() - best_header.GetSequence()) > 0) {
          best_bank = bank;
          best_header = hdr;
        }
      } else if (bank_status != LoadStatus::EMPTY &&
                 fallback_status == LoadStatus::EMPTY) {
        fallback_status = bank_status;
        fallback_header = hdr;
        fallback_header.SanitizeTag();
      }
    }

    if (best_bank >= 0) {
      uint32_t offset = slot_.BankOffset(best_bank);
      size_t rec_payload_size = best_header.GetPayloadSize();
      const uint8_t *flash_bytes =
          ReadMappedBytes(qspi, offset, sizeof(RecordHeader) + rec_payload_size);
      std::memcpy(out_payload, flash_bytes + sizeof(RecordHeader), rec_payload_size);
      if (out_bytes != nullptr) {
        *out_bytes = rec_payload_size;
      }
      header_ = best_header;
      active_bank_ = best_bank;
      load_status_ = LoadStatus::LOADED;
      return load_status_;
    }

    if (default_payload != nullptr) {
      std::memcpy(out_payload, default_payload, payload_size_);
    }
    if (out_bytes != nullptr) {
      *out_bytes = 0;
    }
    header_ = fallback_header;
    active_bank_ = -1;
    load_status_ = fallback_status;
    return load_status_;
  }

  SaveStatus SaveRaw(const void *payload, size_t actual_size) {
    if (actual_size == 0 || actual_size > payload_size_ ||
        sizeof(RecordHeader) + actual_size > slot_.sector_bytes) {
      return SaveStatus::ERROR;
    }

    QSPIHandle &qspi = GetHardware()->qspi;
    const uint8_t *payload_bytes = reinterpret_cast<const uint8_t *>(payload);
    size_t total_bytes = sizeof(RecordHeader) + actual_size;

    // Skip erase/write if the currently active flash copy already matches.
    if (active_bank_ >= 0 && header_.GetPayloadSize() == actual_size) {
      uint32_t cur_offset = slot_.BankOffset(active_bank_);
      const uint8_t *cur_flash = ReadMappedBytes(qspi, cur_offset, total_bytes);
      if (std::memcmp(cur_flash + sizeof(RecordHeader),
                      payload_bytes, actual_size) == 0) {
        return SaveStatus::UNCHANGED;
      }
    }

    // Write to the inactive A/B bank so power loss never corrupts the previous copy.
    int target_bank = (slot_.ab_redundant && active_bank_ == 0) ? 1 : 0;
    uint32_t target_offset = slot_.BankOffset(target_bank);
    uint32_t next_seq = (active_bank_ >= 0) ? (header_.GetSequence() + 1U) : 1U;
    if (next_seq == 0U) {
      next_seq = 1U;
    }

    RecordHeader new_header(slot_.tag, version_,
                            static_cast<uint16_t>(actual_size), next_seq, 0);
    new_header.crc32 = ComputeRecordCrc32(new_header, payload_bytes, actual_size);

    if (qspi.Erase(target_offset, target_offset + static_cast<uint32_t>(total_bytes)) !=
        QSPIHandle::Result::OK) {
      return SaveStatus::ERROR;
    }

    // Commit payload first and header last (header bytes stay 0xFF until the
    // payload is fully written, avoiding half-written records on power loss).
    if (qspi.Write(target_offset + static_cast<uint32_t>(sizeof(RecordHeader)),
                   static_cast<uint32_t>(actual_size),
                   const_cast<uint8_t *>(payload_bytes)) != QSPIHandle::Result::OK) {
      return SaveStatus::ERROR;
    }
    if (qspi.Write(target_offset,
                   static_cast<uint32_t>(sizeof(RecordHeader)),
                   reinterpret_cast<uint8_t *>(&new_header)) != QSPIHandle::Result::OK) {
      return SaveStatus::ERROR;
    }

    // Read back and verify the written bank (catches BOOT_QSPI write blocks or
    // QSPI hardware errors immediately).
    RecordHeader verify_hdr;
    if (InspectBank(qspi, target_offset, &verify_hdr) != LoadStatus::LOADED ||
        verify_hdr.GetSequence() != new_header.GetSequence() ||
        verify_hdr.GetPayloadSize() != new_header.GetPayloadSize() ||
        verify_hdr.GetCrc32() != new_header.GetCrc32()) {
      return SaveStatus::ERROR;
    }

    header_ = verify_hdr;
    active_bank_ = target_bank;
    load_status_ = LoadStatus::LOADED;
    return SaveStatus::SAVED;
  }

 private:
  static const uint8_t *ReadMappedBytes(QSPIHandle &qspi,
                                        uint32_t offset,
                                        size_t len) {
    uint8_t *ptr = reinterpret_cast<uint8_t *>(qspi.GetData(offset));
    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U) {
      dsy_dma_invalidate_cache_for_buffer(ptr, len);
    }
    return ptr;
  }

  LoadStatus InspectBank(QSPIHandle &qspi,
                         uint32_t offset,
                         RecordHeader *out_hdr) const {
    const uint8_t *hdr_bytes = ReadMappedBytes(qspi, offset, sizeof(RecordHeader));
    std::memcpy(out_hdr, hdr_bytes, sizeof(RecordHeader));

    if (out_hdr->IsErased()) {
      return LoadStatus::EMPTY;
    }
    if (!out_hdr->MatchesTag(slot_.tag)) {
      return LoadStatus::TAG_MISMATCH;
    }
    if (out_hdr->GetVersion() != version_) {
      return LoadStatus::VERSION_MISMATCH;
    }
    size_t rec_payload_size = out_hdr->GetPayloadSize();
    if (variable_length_) {
      if (rec_payload_size == 0 ||
          rec_payload_size > payload_size_ ||
          sizeof(RecordHeader) + rec_payload_size > slot_.sector_bytes) {
        return LoadStatus::CORRUPT;
      }
    } else if (rec_payload_size != payload_size_) {
      return LoadStatus::CORRUPT;
    }
    const uint8_t *bytes =
        ReadMappedBytes(qspi, offset, sizeof(RecordHeader) + rec_payload_size);
    uint32_t expected_crc = ComputeRecordCrc32(*out_hdr,
                                               bytes + sizeof(RecordHeader),
                                               rec_payload_size);
    if (expected_crc != out_hdr->GetCrc32()) {
      return LoadStatus::CORRUPT;
    }
    return LoadStatus::LOADED;
  }

  SlotConfig   slot_;
  uint16_t     version_;
  size_t       payload_size_;
  bool         variable_length_;
  RecordHeader header_;
  LoadStatus   load_status_;
  int          active_bank_;
};

// Typed persistent storage handle for a fixed-size struct T.
template <typename T>
class StorageSlot : public StorageSlotBase {
  static_assert(std::is_trivially_copyable<T>::value,
                "Persistent payload T must be trivially copyable");
  static_assert(sizeof(T) <= 0xFFFFU,
                "Persistent payload T must fit in uint16_t payload_size");

 public:
  StorageSlot(const SlotConfig &slot, uint16_t version)
    : StorageSlotBase(slot, version, sizeof(T), /* variable_length= */false) {}

  LoadStatus Load(T *out, const T &defaults) {
    if (sizeof(RecordHeader) + sizeof(T) > GetSlotConfig().sector_bytes) {
      std::memcpy(out, &defaults, sizeof(T));
      return LoadStatus::CORRUPT;
    }
    return LoadRaw(out, &defaults);
  }

  SaveStatus Save(const T &data) {
    if (sizeof(RecordHeader) + sizeof(T) > GetSlotConfig().sector_bytes) {
      return SaveStatus::ERROR;
    }
    return SaveRaw(&data, sizeof(T));
  }
};

// Persistent storage handle for variable-length payloads (such as recorded
// sample buffers) up to max_payload_bytes within a single slot copy.
class VariableStorageSlot : public StorageSlotBase {
 public:
  VariableStorageSlot(const SlotConfig &slot, uint16_t version,
                      size_t max_payload_bytes)
    : StorageSlotBase(slot, version, max_payload_bytes,
                      /* variable_length= */true) {}

  LoadStatus Load(void *out_buf, size_t buf_capacity, size_t *out_bytes) {
    if (out_bytes != nullptr) {
      *out_bytes = 0;
    }
    if (out_buf == nullptr || buf_capacity < GetMaxPayloadBytes() ||
        sizeof(RecordHeader) + GetMaxPayloadBytes() > GetSlotConfig().sector_bytes) {
      return LoadStatus::CORRUPT;
    }
    return LoadRaw(out_buf, nullptr, out_bytes);
  }

  SaveStatus Save(const void *data, size_t size_bytes) {
    if (data == nullptr || size_bytes == 0 ||
        size_bytes > GetMaxPayloadBytes() ||
        sizeof(RecordHeader) + size_bytes > GetSlotConfig().sector_bytes) {
      return SaveStatus::ERROR;
    }
    return SaveRaw(data, size_bytes);
  }
};

}  // namespace nvram

#endif  // STORAGE_H
