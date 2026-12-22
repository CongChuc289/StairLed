#ifndef _74HC595_H
#define _74HC595_H

#include <Arduino.h>
#include <stdint.h>

// Định nghĩa chân kết nối phần cứng theo sơ đồ mạch ESP8266 (NodeMCU / WeMos D1)
#define PIN_LAT   0   // Chân Latch (ST_CP / RCLK) - GPIO0
#define PIN_CLK   2   // Chân Clock (SH_CP / SRCLK) - GPIO2
#define PIN_DATA  4   // Chân Data (DS / SER) - GPIO4
#define PIN_OE    5   // Chân Output Enable (/OE) - GPIO5 (PWM băm xung điều chỉnh độ sáng mượt)

#define PIN_SS1   12  // Cảm biến tiệm cận DƯỚI cầu thang - GPIO12
#define PIN_SS2   14  // Cảm biến tiệm cận TRÊN cầu thang - GPIO14

// Mức tín hiệu KHI CÓ NGƯỜI của từng cảm biến (chỉnh riêng từng cái):
//   LOW  : Cảm biến NPN thường mở (NPN-NO) nối thẳng vào chân ESP (kéo xuống GND khi có người)
//   HIGH : Cảm biến NPN thường đóng (NPN-NC), hoặc qua opto/transistor đảo mức, hoặc cảm biến PNP
#define SS1_ACTIVE_LEVEL  HIGH
#define SS2_ACTIVE_LEVEL  HIGH

#define LED_3Day  13  // Chân Data LED 3 dây (WS2812B / WS2811 / SK6812 / UCS1903) - GPIO13

// Cấu hình cực tính chân OE của 74HC595:
//   1: Active LOW (mặc định chuẩn 74HC595: OE=LOW cho phép sáng, OE=HIGH tắt ngõ ra)
//   0: Active HIGH (chỉ đổi sang 0 nếu mạch phần cứng có transistor đảo logic ở chân OE)
#define OE_ACTIVE_LOW 1

// Cấu hình số bậc cầu thang tối đa: Cố định tối đa 27 bậc
#define MAX_STEPS 27
#define BUFFER_SIZE ((MAX_STEPS + 7) / 8) // Số byte bộ đệm (27 bậc = 4 bytes / 4 IC 74HC595)

// Cấu hình LED chạy viền WS2812B tối đa
#define MAX_WS_LEDS 300

#define EEPROM_MAGIC 0x5975  // Mã nhận diện cấu hình EEPROM (v5: tối ưu RAM 24/7 & đóng gói struct gọn)

// Các chế độ hoạt động chính của LED bậc cầu thang (74HC595 + OE PWM)
// (Chế độ Tự động chạy toàn bộ nằm ở vị trí cuối cùng: Mode 15)
enum RunMode {
  MODE_SMART_SENSOR = 1,   // 1. Chế độ cảm biến thông minh tự động (Mặc định: Kịch bản 1 -> 6)
  MODE_ALL_ON,             // 2. Luôn sáng toàn bộ số bậc (Chế độ kiểm tra LED)
  MODE_XEP_HINH_LEN,       // 3. Demo: Xếp hình từ dưới lên (Bắn lên đỉnh đọng lại)
  MODE_XEP_HINH_XUONG,     // 4. Demo: Xếp hình từ trên xuống (Rơi xuống đáy đọng lại)
  MODE_SAO_BANG_LEN,       // 5. Demo: Sao băng từ dưới lên (chỉnh được số LED)
  MODE_SAO_BANG_XUONG,     // 6. Demo: Sao băng từ trên xuống (chỉnh được số LED)
  MODE_NHAP_NHAY,          // 7. Demo: Hiệu ứng chớp nháy / nhịp dịu đồng bộ
  MODE_SO_LE,              // 8. Demo: Hiệu ứng sáng tắt so le chẵn lẻ (chuyển mượt)
  MODE_ALL_OFF,            // 9. Tắt toàn bộ
  MODE_BREATHING_OE,       // 10. Hiệu ứng thở / tăng giảm độ sáng mượt bằng PWM chân OE
  MODE_CENTER_MEET,        // 11. Hai đầu chạy vào giữa & tỏa ngược ra hai đầu
  MODE_WAVE_CHASE,         // 12. Sóng LED chạy đuổi liên tục dọc cầu thang
  MODE_RANDOM_SPARKLE,     // 13. Lấp lánh ngẫu nhiên các bậc cầu thang
  MODE_BOUNCE_SCANNER,     // 14. Vệt sáng dội qua lại lên - xuống liên tục (Scanner)
  MODE_AUTO_DEMO           // 15. Chạy tuần hoàn toàn bộ các chế độ (Mode cuối cùng)
};

#define MAX_RUN_MODE MODE_AUTO_DEMO

// Các chế độ hiệu ứng cho LED chạy viền (WS2812B / WS2811 / SK6812 / tương tự)
// (Chế độ Tự động chuyển tuần hoàn các hiệu ứng viền nằm ở vị trí cuối cùng: Mode 12)
enum WsBorderMode {
  WS_MODE_OFF = 0,            // 0. Tắt LED chạy viền
  WS_MODE_SYNC_SOLID = 1,     // 1. Đồng bộ cầu thang (Màu tùy chọn, chạy mượt từng mắt LED)
  WS_MODE_SYNC_RAINBOW = 2,   // 2. Đồng bộ cầu thang (Cầu vồng chạy theo bậc cầu thang)
  WS_MODE_STATIC_SOLID = 3,   // 3. Sáng tĩnh 1 màu tùy chọn
  WS_MODE_STATIC_BREATHE = 4, // 4. Thở dịu dàng theo màu tùy chọn
  WS_MODE_METEOR_COLOR = 5,   // 5. Sao băng chạy viền theo màu tùy chọn (đuôi mờ mượt)
  WS_MODE_METEOR_RGB = 6,     // 6. Sao băng cầu vồng RGB chạy viền
  WS_MODE_COLOR_WAVE = 7,     // 7. Sóng màu chạy đuổi theo màu tùy chọn
  WS_MODE_DUAL_CONVERGE = 8,  // 8. Hai đầu gặp nhau & tỏa ra theo màu tùy chọn
  WS_MODE_SPARKLE = 9,        // 9. Lấp lánh sao đêm theo màu tùy chọn
  WS_MODE_RAINBOW_CHASE = 10, // 10. Chạy viền cầu vồng liên tục
  WS_MODE_FIRE_SUNSET = 11,   // 11. Chạy viền lửa ấm / hoàng hôn
  WS_MODE_AUTO_CYCLE = 12     // 12. Tự động chuyển tuần hoàn các hiệu ứng viền (Mode cuối cùng)
};

#define MAX_WS_MODE WS_MODE_AUTO_CYCLE

// Thứ tự màu của chip LED 3 dây (hỗ trợ WS2812B và các loại LED tương tự)
enum WsColorOrder {
  WS_ORDER_GRB = 0, // WS2812B, SK6812, WS2813, WS2815 (Phổ biến nhất)
  WS_ORDER_RGB = 1, // WS2811, UCS1903, SM16703
  WS_ORDER_BRG = 2, // Một số dây LED 12V WS2811 / UCS1903
  WS_ORDER_RBG = 3  // Biến thể khác
};

// Trạng thái máy hữu hạn FSM cho điều khiển LED cầu thang thông minh
enum StairState {
  STATE_IDLE = 0,        // Không có người, đèn tắt
  STATE_RUN_UP,          // Kịch bản 1: Đang sáng dần từ dưới lên (1 -> N)
  STATE_RUN_DOWN,        // Kịch bản 2: Đang sáng dần từ trên xuống (N -> 1)
  STATE_RUN_BOTH,        // Kịch bản 3: Đang sáng dần từ 2 phía vào giữa
  STATE_HOLD,            // Toàn bộ LED sáng, đang giữ sáng trong thời gian t2
  STATE_OFF_UP,          // Đang tắt dần từ dưới lên (1 -> N) với thời gian t1
  STATE_OFF_DOWN,        // Đang tắt dần từ trên xuống (N -> 1) với thời gian t1
  STATE_OFF_BOTH         // Đang tắt dần từ 2 phía vào giữa với thời gian t1
};

// Cấu trúc dữ liệu cấu hình lưu vào EEPROM (Sắp xếp uint16_t trước uint8_t để triệt tiêu byte đệm padding)
struct ConfigData {
  uint16_t magic;              // Magic number kiểm tra dữ liệu khởi tạo
  uint16_t t0;                 // Thời gian giãn cách bật từng bậc t0 (ms)
  uint16_t t1;                 // Thời gian giãn cách tắt từng bậc t1 (ms)
  uint16_t t2;                 // Thời gian sáng sau khi rời cầu thang t2 (ms)
  uint16_t fade_time;          // Thời gian chuyển mượt của mỗi bậc (100..1500 ms, mặc định 500ms)
  uint16_t ws_num_leds;        // Số mắt LED viền (1..MAX_WS_LEDS)
  uint8_t  number_step;        // Số bậc cầu thang (tương ứng số LED, 1 đến MAX_STEPS)
  uint8_t  mode;               // Chế độ hoạt động bậc cầu thang (RunMode: 1..15)
  uint8_t  meteor_leds;        // Số LED sao băng (vệt sáng, 1 đến 15 LED)
  uint8_t  step_brightness;    // Độ sáng tổng LED bậc cầu thang (5..100%) qua chân OE
  uint8_t  oe_fade;            // Bật/tắt sáng dần từ yếu->mạnh & tắt dần mạnh->yếu mỗi bậc (0/1)
  uint8_t  ws_mode;            // Chế độ hiệu ứng LED viền (WsBorderMode: 0..12)
  uint8_t  ws_color_order;     // Thứ tự màu chip LED (WsColorOrder: 0..3)
  uint8_t  ws_brightness;      // Độ sáng LED viền (0..255)
  uint8_t  ws_speed;           // Tốc độ chạy viền (10..100)
  uint8_t  ws_r;               // Màu chủ đạo - Red (0..255)
  uint8_t  ws_g;               // Màu chủ đạo - Green (0..255)
  uint8_t  ws_b;               // Màu chủ đạo - Blue (0..255)
};

extern ConfigData config;
extern uint8_t led_buffer[BUFFER_SIZE];

// Các hàm điều khiển 74HC595 hỗ trợ mở rộng số bậc tùy ý (Mức 1 sáng LED)
void shift595_init(void);
void shift595_update(bool force = false);
void shift595_set_pin(uint8_t pin, bool state, bool auto_update = true);
void shift595_set_all(bool state);
void shift595_clear_all(bool instant = false);
bool shift595_get_pin(uint8_t pin);
void shift595_set_mask32(uint32_t mask, bool force = false);

// Bộ làm mềm sáng dần (yếu -> mạnh) và tắt dần (mạnh -> yếu) 128 mức bằng Timer1 BCM + PWM chân OE
uint8_t shift595_pct_to_raw(uint8_t pct);
void shift595_set_brightness_raw(uint8_t level);   // Độ sáng tổng chân OE (0..255)
void shift595_set_brightness_pct(uint8_t pct);     // Độ sáng tổng chân OE (0..100%, có Gamma)
uint8_t shift595_get_brightness_raw(void);
uint8_t shift595_get_step_level(uint8_t pin);      // Trả về độ sáng tức thời 0..255 của bậc pin
void shift595_fade_engine_update(void);            // Gọi trong loop() để cập nhật mượt 125 FPS
void shift595_set_custom_fade_ms(uint16_t ms);     // Tùy chỉnh tốc độ fade tạm thời (0 = dùng config.fade_time)

// Đồng bộ an toàn giữa Timer1 BCM với WS2812B & ghi Flash EEPROM
void shift595_wait_safe_ws_window(void);
void shift595_timer_pause(void);
void shift595_timer_resume(void);

// Hàm cấu hình EEPROM
void eeprom_init_and_load(void);
void eeprom_save(void);
void eeprom_reset_defaults(void);

#endif // _74HC595_H
