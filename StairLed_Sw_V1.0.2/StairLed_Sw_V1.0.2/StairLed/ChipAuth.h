#ifndef _CHIP_AUTH_H
#define _CHIP_AUTH_H

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>

// =========================================================================================
// BẢO MẬT FIRMWARE THEO ĐỊA CHỈ MAC & CHIP_ID (GIỐNG 100% PROJECT LedPhaoHoa)
// =========================================================================================
// - ENABLE_CHIP_AUTH = 1: Xác thực MAC + Chip ID bằng chữ ký 64-bit ARX-12 + CRC32 ngay trong setup().
// - 3 lớp bảo vệ tối ưu (0 chuỗi ASCII thừa, 0 Heap, < 5µs khi khởi động):
//     1. Khóa cứng biên dịch (nếu điền MAC thật vào CHECK_MAC hoặc CHECK_CHIP_ID != 0): phân tích constexpr.
//     2. Khóa mật mã 32-byte nhúng trực tiếp trong mã chương trình (EMBEDDED_AUTH_SLOT / "LPH_AUTH"):
//        ReadFile_ESP8266 tự ký MAC + Chip ID + ARX-12 + CRC32 ngay trong .bin -> không thể sửa bằng Hex Editor,
//        dump Flash hay xóa trắng sector 0x3FA000 vẫn bị khóa cứng trên chip khác!
//     3. Tự khóa lần đầu khởi động (AUTO_LOCK_FIRST_BOOT = 1) tại sector 0x3FA000:
//        Khi nạp trực tiếp từ Arduino IDE lên chip mới (cả slot .bin và 0x3FA000 trống 0xFF) -> chip tự ký & chạy ngay!
#define ENABLE_CHIP_AUTH        1
#define AUTO_LOCK_FIRST_BOOT    1

// (Tùy chọn khóa cứng 1 chip trong code — để nguyên "XX:XX:XX:XX:XX:XX" khi nạp từ Arduino IDE hoặc ReadFile_ESP8266)
#define CHECK_MAC               "XX:XX:XX:XX:XX:XX"
#define CHECK_CHIP_ID           0x00000000UL

// [QUAN TRỌNG] 4 KHÓA BÍ MẬT NÀY PHẢI TRÙNG KHỚP 100% VỚI chip_security.py TRONG ReadFile_ESP8266!
// Hãy đổi 4 số hex này sang bộ số bí mật riêng của bạn (đồng bộ với tool nạp) trước khi sản xuất hàng loạt.
#define AUTH_KEY_0              0x7A3E91D5UL
#define AUTH_KEY_1              0xC4B28F61UL
#define AUTH_KEY_2              0x39E714A9UL
#define AUTH_KEY_3              0xD85C62F3UL
#define CHIP_AUTH_MAGIC         0x4C48504CUL  // "LPHL"
#define CHIP_AUTH_OFFSET        0x6000UL      // Sector 0x3FA000 trên Flash 4MB (ngay dưới EEPROM 0x3FB000)

// Bản ghi xác thực phần cứng 32 byte (dùng chung cho cả slot nhúng trong .bin và sector 0x3FA000)
struct __attribute__((packed)) ChipAuthRecord {
  uint32_t magic;
  uint16_t version;
  uint16_t flags;
  uint32_t chipId;
  uint8_t  mac[6];
  uint16_t reserved;
  uint32_t sigHi;
  uint32_t sigLo;
  uint32_t crc32;
};

// Slot chữ ký mật mã 40 byte nhúng trực tiếp trong mã chương trình (PROGMEM / .irom0.text):
// Tag cố định "LPH_AUTH" giúp ReadFile_ESP8266 định vị & ký đè 32-byte MAC + Chip ID + ARX-12 + CRC32.
struct __attribute__((packed)) EmbeddedAuthSlot {
  char           tag[8];
  ChipAuthRecord rec;
};

// Phân tích CHECK_MAC tại thời điểm biên dịch (constexpr): 0 byte chuỗi ASCII, 0 Stack khi chạy
constexpr uint8_t authHexNibble(char c) {
  return (c >= '0' && c <= '9') ? (uint8_t)(c - '0')
       : (c >= 'a' && c <= 'f') ? (uint8_t)(c - 'a' + 10)
       : (c >= 'A' && c <= 'F') ? (uint8_t)(c - 'A' + 10) : 0xFFU;
}
constexpr bool authIsStaticMacValid(const char* s) {
  return s[0] && s[1] && s[2] == ':' && s[3] && s[4] && s[5] == ':' &&
         s[6] && s[7] && s[8] == ':' && s[9] && s[10] && s[11] == ':' &&
         s[12] && s[13] && s[14] == ':' && s[15] && s[16] && s[17] == '\0' &&
         authHexNibble(s[0]) <= 15U && authHexNibble(s[1]) <= 15U &&
         authHexNibble(s[3]) <= 15U && authHexNibble(s[4]) <= 15U &&
         authHexNibble(s[6]) <= 15U && authHexNibble(s[7]) <= 15U &&
         authHexNibble(s[9]) <= 15U && authHexNibble(s[10]) <= 15U &&
         authHexNibble(s[12]) <= 15U && authHexNibble(s[13]) <= 15U &&
         authHexNibble(s[15]) <= 15U && authHexNibble(s[16]) <= 15U;
}
constexpr uint8_t authHexByte(const char* s, uint8_t idx) {
  return (uint8_t)((authHexNibble(s[idx]) << 4) | authHexNibble(s[idx + 1]));
}

extern uint8_t chipAuthMask;

uint32_t calcAuthCRC32(const uint8_t* data, size_t len);
void computeChipSignature(uint32_t chipId, const uint8_t mac[6], uint32_t& outHi, uint32_t& outLo);
bool loadChipAuthSector(ChipAuthRecord& outRec);
bool saveChipAuthSector(const ChipAuthRecord& rec);
bool isAuthRecordBlank(const ChipAuthRecord& rec);
bool isAuthRecordForThisChip(const ChipAuthRecord& rec, uint32_t realChipId, const uint8_t realMac[6]);
uint8_t verifyChipAuthAtBoot(void);

inline uint8_t getChipAuthMask(void) {
  return chipAuthMask;
}

#endif // _CHIP_AUTH_H
