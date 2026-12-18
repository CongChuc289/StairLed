#include "ChipAuth.h"
#include <ESP8266WiFi.h>

// Slot chữ ký mật mã 40 byte nhúng cố định trong Flash chương trình (PROGMEM)
// Tag "LPH_AUTH" khớp 100% với tool ký firmware ReadFile_ESP8266 / chip_security.py
static const EmbeddedAuthSlot EMBEDDED_AUTH_SLOT PROGMEM __attribute__((used)) = {
  {'L', 'P', 'H', '_', 'A', 'U', 'T', 'H'},
  {
    0xFFFFFFFFUL, 0xFFFFU, 0xFFFFU, 0xFFFFFFFFUL,
    {0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU},
    0xFFFFU, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL
  }
};

uint8_t chipAuthMask = 0x00U;

static inline uint32_t rotl32(uint32_t x, uint8_t r) {
  return (x << r) | (x >> (32U - r));
}

uint32_t calcAuthCRC32(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFFUL;
  for (size_t i = 0; i < len; i++) {
    crc ^= (uint32_t)data[i];
    for (uint8_t b = 0; b < 8; b++) {
      crc = (crc & 1UL) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
    }
  }
  return ~crc;
}

void computeChipSignature(uint32_t chipId, const uint8_t mac[6], uint32_t& outHi, uint32_t& outLo) {
  uint32_t m0 = (uint32_t)mac[0]
              | ((uint32_t)mac[1] << 8)
              | ((uint32_t)mac[2] << 16)
              | ((uint32_t)mac[3] << 24);
  uint32_t m1 = (uint32_t)mac[4]
              | ((uint32_t)mac[5] << 8)
              | ((chipId & 0xFFFFUL) << 16);

  uint32_t v0 = chipId ^ AUTH_KEY_0;
  uint32_t v1 = m0 ^ AUTH_KEY_1;
  uint32_t v2 = m1 ^ AUTH_KEY_2;
  uint32_t v3 = (rotl32(chipId, 11) ^ rotl32(m0, 7) ^ m1) ^ AUTH_KEY_3;

  for (uint8_t r = 0; r < 12; r++) {
    v0 += v1; v1 = rotl32(v1, 5)  ^ v0; v0 = rotl32(v0, 16);
    v2 += v3; v3 = rotl32(v3, 8)  ^ v2;
    v0 += v3; v3 = rotl32(v3, 7)  ^ v0;
    v2 += v1; v1 = rotl32(v1, 13) ^ v2; v2 = rotl32(v2, 16);
    v0 ^= (uint32_t)(r + 1U) * 0x9E3779B9UL;
  }
  outHi = v0 ^ v2;
  outLo = v1 ^ v3;
}

bool loadChipAuthSector(ChipAuthRecord& outRec) {
  memset(&outRec, 0, sizeof(outRec));
  uint32_t flashBytes = ESP.getFlashChipRealSize();
  if (flashBytes <= CHIP_AUTH_OFFSET) return false;
  uint32_t addr = flashBytes - CHIP_AUTH_OFFSET;
  return ESP.flashRead(addr, reinterpret_cast<uint32_t*>(&outRec), sizeof(ChipAuthRecord));
}

bool saveChipAuthSector(const ChipAuthRecord& rec) {
  uint32_t flashBytes = ESP.getFlashChipRealSize();
  if (flashBytes <= CHIP_AUTH_OFFSET) return false;
  uint32_t addr = flashBytes - CHIP_AUTH_OFFSET;
  if (!ESP.flashEraseSector(addr >> 12)) return false;
  alignas(4) ChipAuthRecord alignedRec = rec;
  return ESP.flashWrite(addr, reinterpret_cast<uint32_t*>(&alignedRec), sizeof(ChipAuthRecord));
}

bool isAuthRecordBlank(const ChipAuthRecord& rec) {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(&rec);
  uint8_t acc = 0xFFU;
  for (size_t i = 0; i < sizeof(ChipAuthRecord); i++) acc &= p[i];
  return (acc == 0xFFU);
}

bool isAuthRecordForThisChip(const ChipAuthRecord& rec, uint32_t realChipId, const uint8_t realMac[6]) {
  if (rec.magic != CHIP_AUTH_MAGIC || rec.version != 1U) return false;
  uint32_t calcCrc = calcAuthCRC32(reinterpret_cast<const uint8_t*>(&rec), offsetof(ChipAuthRecord, crc32));
  uint32_t expHi = 0, expLo = 0;
  computeChipSignature(realChipId, realMac, expHi, expLo);

  // So sánh thời gian hằng (constant-time) cho CRC32, Chip ID, 6 byte MAC và chữ ký 64-bit ARX-12
  uint32_t diff = (rec.crc32 ^ calcCrc)
                | (rec.chipId ^ realChipId)
                | (rec.sigHi ^ expHi)
                | (rec.sigLo ^ expLo);
  for (uint8_t i = 0; i < 6; i++) {
    diff |= (uint32_t)(rec.mac[i] ^ realMac[i]);
  }
  return (diff == 0UL);
}

uint8_t verifyChipAuthAtBoot(void) {
  #if ENABLE_CHIP_AUTH
    uint32_t realChipId = ESP.getChipId();
    uint8_t  realMac[6];
    WiFi.macAddress(realMac); // STA MAC khớp 100% với esptool esp.read_mac()

    // Lớp 1: Khóa cứng biên dịch (constexpr, tương thích cả C++11/14 Core 2.x và C++17 Core 3.x)
    constexpr bool HAS_STATIC_MAC = authIsStaticMacValid(CHECK_MAC);
    constexpr bool HAS_STATIC_ID  = (CHECK_CHIP_ID != 0x00000000UL);
    if (HAS_STATIC_MAC || HAS_STATIC_ID) {
      bool ok = true;
      if (HAS_STATIC_MAC) {
        const uint8_t targetMac[6] = {
          authHexByte(CHECK_MAC, 0),  authHexByte(CHECK_MAC, 3),  authHexByte(CHECK_MAC, 6),
          authHexByte(CHECK_MAC, 9),  authHexByte(CHECK_MAC, 12), authHexByte(CHECK_MAC, 15)
        };
        ok = ok && (memcmp(realMac, targetMac, 6) == 0);
      }
      if (HAS_STATIC_ID) {
        ok = ok && (realChipId == CHECK_CHIP_ID);
      }
      return ok ? 0xFFU : 0x00U;
    }

    // Lớp 2: Đọc slot chữ ký mật mã 32-byte nhúng trong mã .bin (EMBEDDED_AUTH_SLOT / "LPH_AUTH")
    // Dùng con trỏ volatile để trình biên dịch không tối ưu hóa tĩnh vùng PROGMEM này.
    alignas(4) ChipAuthRecord embedRec;
    const uint8_t* volatile slotPtr = reinterpret_cast<const uint8_t*>(&EMBEDDED_AUTH_SLOT.rec);
    uint8_t* dst = reinterpret_cast<uint8_t*>(&embedRec);
    for (size_t i = 0; i < sizeof(ChipAuthRecord); i++) {
      dst[i] = pgm_read_byte(slotPtr + i);
    }
    if (!isAuthRecordBlank(embedRec)) {
      // File .bin đã được ReadFile_ESP8266 ký cứng theo MAC + Chip ID -> bắt buộc phải khớp chính chip này!
      return isAuthRecordForThisChip(embedRec, realChipId, realMac) ? 0xFFU : 0x00U;
    }

    // Lớp 3: File gốc chưa ký (nạp từ Arduino IDE) -> xác thực hoặc tự khóa lần đầu tại sector 0x3FA000
    alignas(4) ChipAuthRecord sectorRec;
    if (!loadChipAuthSector(sectorRec)) return 0x00U;
    if (isAuthRecordForThisChip(sectorRec, realChipId, realMac)) return 0xFFU;

    #if AUTO_LOCK_FIRST_BOOT
      if (isAuthRecordBlank(sectorRec)) {
        alignas(4) ChipAuthRecord newRec;
        memset(&newRec, 0, sizeof(newRec));
        newRec.magic   = CHIP_AUTH_MAGIC;
        newRec.version = 1U;
        newRec.flags   = 1U; // 1 = Tự khóa lần đầu khi nạp từ Arduino IDE
        newRec.chipId  = realChipId;
        memcpy(newRec.mac, realMac, 6);
        uint32_t sigHi = 0, sigLo = 0;
        computeChipSignature(realChipId, realMac, sigHi, sigLo);
        newRec.sigHi = sigHi;
        newRec.sigLo = sigLo;
        newRec.crc32 = calcAuthCRC32(reinterpret_cast<const uint8_t*>(&newRec), offsetof(ChipAuthRecord, crc32));

        if (saveChipAuthSector(newRec) &&
            loadChipAuthSector(sectorRec) &&
            isAuthRecordForThisChip(sectorRec, realChipId, realMac)) {
          return 0xFFU;
        }
      }
    #endif

    return 0x00U;
  #else
    return 0xFFU;
  #endif
}
