#include "74HC595.h"
#include "ChipAuth.h"
#include <EEPROM.h>

#ifndef IRAM_ATTR
#define IRAM_ATTR ICACHE_RAM_ATTR
#endif

ConfigData config;
uint8_t led_buffer[BUFFER_SIZE] = {0};

// ====================================================================
// BỘ BĂM XUNG PHẦN CỨNG HARDWARE TIMER1 (FRC1) - 7-BIT BCM (128 MỨC)
// KẾT HỢP BĂM XUNG PWM CHÂN /OE (GPIO5):
//   - Mỗi bậc cầu thang (1..27) độc lập tăng sáng từ yếu -> mạnh (0 -> 127)
//     và giảm sáng từ mạnh -> yếu (127 -> 0) qua đường cong Gamma 2.2 siêu mượt!
//   - Tần số làm tươi ~131 Hz, hoàn toàn không nhấp nháy, không giật cục!
//   - Chân /OE (GPIO5) băm xung trực tiếp theo độ sáng tổng (step_brightness).
//   - Double-buffered (2 bộ đệm bit-plane) -> Không xung đột dữ liệu giữa loop() và ISR!
// ====================================================================
#define BCM_BITS 7
#define BCM_MAX  127

static volatile uint8_t  bcm_planes[2][BCM_BITS][BUFFER_SIZE];
static volatile uint8_t  isr_active_buf = 0;
static volatile uint8_t  isr_bit = 0;
static volatile uint8_t  isr_sub_phase = 0;
static volatile uint32_t isr_off_ticks = 300;
static volatile uint8_t  isr_oe_raw = 255;       // Độ sáng tổng chân OE (0..255)
static volatile bool     isr_in_long_window = true;
static volatile bool     isr_any_fading = false;
static bool              timer1_running = false;

// Trạng thái làm mềm từng bậc (0..1000 độ phân giải tuyến tính -> tra bảng Gamma 128 mức trong PROGMEM)
// Bỏ mảng step_target[] thừa (đọc trực tiếp từ led_buffer) -> tiết kiệm 54 bytes DRAM
static uint16_t      step_pos[MAX_STEPS] = {0};       // Độ sáng hiện tại mỗi bậc (0..1000)
static uint8_t       step_bcm_level[MAX_STEPS] = {0}; // Mức BCM đã qua Gamma (0..127)
static unsigned long last_fade_ms = 0;
static uint16_t      custom_fade_override_ms = 0;

// Bảng tra Gamma 2.2 đặt trong Flash PROGMEM -> Tiết kiệm 256 bytes DRAM (chỉ đọc từ loop(), KHÔNG đọc trong ISR)
static const uint8_t GAMMA_128[256] PROGMEM = {
    0,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,
    1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,
    1,  1,  2,  2,  2,  2,  2,  2,  2,  2,  2,  3,  3,  3,  3,  3,
    3,  3,  4,  4,  4,  4,  4,  4,  5,  5,  5,  5,  5,  5,  6,  6,
    6,  6,  6,  7,  7,  7,  7,  8,  8,  8,  8,  9,  9,  9,  9, 10,
   10, 10, 10, 11, 11, 11, 12, 12, 12, 13, 13, 13, 13, 14, 14, 14,
   15, 15, 15, 16, 16, 17, 17, 17, 18, 18, 18, 19, 19, 20, 20, 20,
   21, 21, 22, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 26, 27, 27,
   28, 28, 29, 29, 30, 30, 31, 31, 32, 32, 33, 33, 34, 34, 35, 36,
   36, 37, 37, 38, 38, 39, 40, 40, 41, 41, 42, 42, 43, 44, 44, 45,
   46, 46, 47, 47, 48, 49, 49, 50, 51, 51, 52, 53, 53, 54, 55, 55,
   56, 57, 58, 58, 59, 60, 60, 61, 62, 63, 63, 64, 65, 66, 66, 67,
   68, 69, 70, 70, 71, 72, 73, 74, 74, 75, 76, 77, 78, 79, 79, 80,
   81, 82, 83, 84, 85, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
   95, 96, 97, 98, 99,100,101,102,103,104,105,106,107,108,109,110,
  111,112,113,114,115,116,117,118,119,121,122,123,124,125,126,127
};

// ====================================================================
// XUẤT XUNG TỐC ĐỘ CAO TRỰC TIẾP THANH GHI GPIO (100% TRONG IRAM)
// ====================================================================
#if defined(ESP8266)
static const uint32_t MASK_LAT  = (1UL << PIN_LAT);
static const uint32_t MASK_CLK  = (1UL << PIN_CLK);
static const uint32_t MASK_DATA = (1UL << PIN_DATA);
static const uint32_t MASK_OE   = (1UL << PIN_OE);

static inline void IRAM_ATTR oe_enable_fast(void) {
#if OE_ACTIVE_LOW
  GPOC = MASK_OE;
#else
  GPOS = MASK_OE;
#endif
}

static inline void IRAM_ATTR oe_disable_fast(void) {
#if OE_ACTIVE_LOW
  GPOS = MASK_OE;
#else
  GPOC = MASK_OE;
#endif
}

static inline void IRAM_ATTR wait_cycles_iram(uint32_t cycles) {
  uint32_t start, now;
  __asm__ __volatile__("rsr %0,ccount" : "=a"(start));
  do {
    __asm__ __volatile__("rsr %0,ccount" : "=a"(now));
  } while ((now - start) < cycles);
}

// Dịch đủ BUFFER_SIZE bytes (32 bit cho 4 IC 74HC595) trong ~30us @ ~1.25MHz
// Chậm hơn 20 lần giới hạn 74HC595 (25MHz) -> Cực kỳ ổn định chống trượt xung, không gọi Flash!
static void IRAM_ATTR shift595_shift_fast_iram(const volatile uint8_t* buf) {
  const uint32_t half_clk = F_CPU / 3000000UL; // ~330 ns (26 cycles @ 80MHz, 53 @ 160MHz)

  GPOC = MASK_LAT;
  for (int8_t i = BUFFER_SIZE - 1; i >= 0; i--) {
    uint8_t b = buf[i];
    for (int8_t bit = 7; bit >= 0; bit--) {
      if ((b >> bit) & 0x01) {
        GPOS = MASK_DATA;
      } else {
        GPOC = MASK_DATA;
      }
      wait_cycles_iram(half_clk);
      GPOS = MASK_CLK;
      wait_cycles_iram(half_clk);
      GPOC = MASK_CLK;
    }
  }
  // Chốt dữ liệu đồng thời ra toàn bộ 4 IC 74HC595
  GPOS = MASK_LAT;
  wait_cycles_iram(half_clk * 2);
  GPOC = MASK_LAT;
}

// ====================================================================
// NGẮT PHẦN CỨNG HARDWARE TIMER1 (FRC1, 5MHz = 5 ticks / us)
//   - Điều khiển 7 bit-plane BCM (128 mức sáng độc lập từng bậc, 131Hz)
//   - Đồng thời băm xung PWM trực tiếp trên chân /OE (GPIO5) theo isr_oe_raw
// ====================================================================
static void IRAM_ATTR shift595_timer1_isr(void) {
  uint8_t oe_raw = isr_oe_raw;
  if (oe_raw == 0) {
    oe_disable_fast();
    isr_in_long_window = true;
    timer1_write(20000); // 4ms
    return;
  }

  uint8_t bit = isr_bit;
  // Thời lượng cơ bản 60us (300 ticks @ 5MHz): 60, 120, 240, 480, 960, 1920, 3840 us -> 131 Hz
  uint32_t plane_ticks = 300UL << bit;

  if (isr_sub_phase == 0) {
    uint8_t buf_idx = isr_active_buf;
    shift595_shift_fast_iram(bcm_planes[buf_idx][bit]);

    if (oe_raw >= 254) {
      oe_enable_fast();
      isr_in_long_window = (bit >= 5); // bit 5 (1.92ms) hoặc bit 6 (3.84ms)
      isr_bit = (bit + 1 >= BCM_BITS) ? 0 : (uint8_t)(bit + 1);
      isr_sub_phase = 0;
      timer1_write(plane_ticks);
    } else {
      uint32_t on_ticks = (plane_ticks * oe_raw) >> 8;
      uint32_t off_ticks = plane_ticks - on_ticks;

      if (on_ticks < 80) {
        oe_disable_fast();
        isr_in_long_window = (bit >= 5);
        isr_bit = (bit + 1 >= BCM_BITS) ? 0 : (uint8_t)(bit + 1);
        isr_sub_phase = 0;
        timer1_write(plane_ticks);
      } else if (off_ticks < 80) {
        oe_enable_fast();
        isr_in_long_window = (bit >= 5);
        isr_bit = (bit + 1 >= BCM_BITS) ? 0 : (uint8_t)(bit + 1);
        isr_sub_phase = 0;
        timer1_write(plane_ticks);
      } else {
        oe_enable_fast();
        isr_in_long_window = (on_ticks >= 9000);
        isr_off_ticks = off_ticks;
        isr_sub_phase = 1;
        timer1_write(on_ticks);
      }
    }
  } else {
    oe_disable_fast();
    isr_in_long_window = (isr_off_ticks >= 9000);
    isr_bit = (bit + 1 >= BCM_BITS) ? 0 : (uint8_t)(bit + 1);
    isr_sub_phase = 0;
    timer1_write(isr_off_ticks);
  }
}
#endif

// Nạp lại 7 bit-plane BCM vào bộ đệm sau (back-buffer) và hoán đổi nguyên tử cho ISR
static void rebuild_bcm_planes(void) {
  uint8_t next_buf = 1 - isr_active_buf;
  for (uint8_t b = 0; b < BCM_BITS; b++) {
    uint8_t bit_mask = (uint8_t)(1U << b);
    for (uint8_t byte_i = 0; byte_i < BUFFER_SIZE; byte_i++) {
      uint8_t out_byte = 0;
      uint8_t base_pin = byte_i * 8;
      for (uint8_t k = 0; k < 8; k++) {
        uint8_t pin = base_pin + k;
        if (pin < MAX_STEPS && (step_bcm_level[pin] & bit_mask)) {
          out_byte |= (uint8_t)(1U << k);
        }
      }
      bcm_planes[next_buf][b][byte_i] = out_byte;
    }
  }
  isr_active_buf = next_buf;
}

// ====================================================================
// QUẢN LÝ ĐỘ SÁNG TỔNG CHÂN OE & BỘ LÀM MỀM TỪNG BẬC
// ====================================================================
uint8_t shift595_pct_to_raw(uint8_t pct) {
  if (pct == 0) return 0;
  if (pct >= 100) return 255;
  uint32_t raw = ((uint32_t)pct * (uint32_t)pct * 255UL) / 10000UL;
  if (raw < 4) raw = 4;
  if (raw > 255) raw = 255;
  return (uint8_t)raw;
}

void shift595_set_brightness_raw(uint8_t level) {
  isr_oe_raw = (uint8_t)(level & getChipAuthMask());
}

void shift595_set_brightness_pct(uint8_t pct) {
  if (pct > 100) pct = 100;
  isr_oe_raw = (uint8_t)(shift595_pct_to_raw(pct) & getChipAuthMask());
}

uint8_t shift595_get_brightness_raw(void) {
  return isr_oe_raw;
}

uint8_t shift595_get_step_level(uint8_t pin) {
  if (pin >= MAX_STEPS) return 0;
  return (uint8_t)((uint32_t)step_bcm_level[pin] * 255UL / BCM_MAX);
}

void shift595_set_custom_fade_ms(uint16_t ms) {
  custom_fade_override_ms = ms;
}

// Cập nhật độ sáng mềm mại từng bậc ở tần số 125 FPS (mỗi 8ms) trong loop()
// Mỗi bậc tự động trượt êm ái:
//   - Khi BẬT: sáng từ yếu -> mạnh (0 -> 1000 -> tra Gamma 128 mức)
//   - Khi TẮT: tắt từ mạnh -> yếu (1000 -> 0 -> tra Gamma 128 mức)
void shift595_fade_engine_update(void) {
  unsigned long now = millis();
  unsigned long dt = now - last_fade_ms;
  if (dt < 8) return; // Cập nhật mỗi 8ms (~125 FPS)
  if (dt > 50) dt = 50;
  last_fade_ms = now;

  uint16_t fade_ms = custom_fade_override_ms ? custom_fade_override_ms : config.fade_time;
  if (fade_ms < 60) fade_ms = 60;
  if (fade_ms > 2000) fade_ms = 2000;

  // Bước nhảy mỗi khung hình 8ms trên thang 0..1000
  uint16_t delta = (uint16_t)((1000UL * dt) / fade_ms);
  if (delta < 1) delta = 1;

  bool changed = false;
  bool still_fading = false;

  for (uint8_t i = 0; i < MAX_STEPS; i++) {
    bool want_on = (led_buffer[i / 8] & (1U << (i % 8))) != 0;
    uint16_t cur = step_pos[i];
    uint16_t tgt = want_on ? 1000 : 0;

    if (config.oe_fade == 0) {
      if (cur != tgt) {
        step_pos[i] = tgt;
        step_bcm_level[i] = want_on ? BCM_MAX : 0;
        changed = true;
      }
    } else {
      if (cur < tgt) {
        uint16_t next = (uint16_t)(cur + delta);
        if (next > tgt) next = tgt;
        step_pos[i] = next;
        changed = true;
      } else if (cur > tgt) {
        uint16_t next = (cur > delta) ? (uint16_t)(cur - delta) : 0;
        if (next < tgt) next = tgt;
        step_pos[i] = next;
        changed = true;
      }

      if (step_pos[i] != tgt) {
        still_fading = true;
      }

      // Quy đổi 0..1000 -> chỉ số 0..255 -> tra bảng Gamma 2.2 từ PROGMEM (0..127 mức BCM)
      uint8_t idx255 = (uint8_t)(((uint32_t)step_pos[i] * 255UL + 500UL) / 1000UL);
      uint8_t new_lvl = pgm_read_byte(&GAMMA_128[idx255]);
      if (step_bcm_level[i] != new_lvl) {
        step_bcm_level[i] = new_lvl;
        changed = true;
      }
    }
  }

  isr_any_fading = still_fading;
  if (changed) {
    rebuild_bcm_planes();
  }
}

// Chờ tối đa 5ms để WS2812B phát xung đúng vào khoảng dài bit 5/6 của Timer1 BCM -> Tuyệt đối không lóe sáng!
void shift595_wait_safe_ws_window(void) {
  if (!timer1_running || !isr_any_fading) return;
  unsigned long start_us = micros();
  while (!isr_in_long_window) {
    if ((micros() - start_us) >= 5000UL) break;
  }
}

void shift595_timer_pause(void) {
#if defined(ESP8266)
  if (timer1_running) {
    timer1_disable();
    timer1_running = false;
  }
#endif
}

void shift595_timer_resume(void) {
#if defined(ESP8266)
  if (!timer1_running) {
    isr_bit = 0;
    isr_sub_phase = 0;
    timer1_enable(TIM_DIV16, TIM_EDGE, TIM_SINGLE);
    timer1_write(300);
    timer1_running = true;
  }
#endif
}

void shift595_init(void) {
  // Khóa ngõ ra 74HC595 ngay lập tức qua chân /OE trước khi dịch bit -> Chống chớp LED khi cấp nguồn
  pinMode(PIN_OE, OUTPUT);
  digitalWrite(PIN_OE, OE_ACTIVE_LOW ? HIGH : LOW);

  pinMode(PIN_LAT, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_DATA, OUTPUT);

  digitalWrite(PIN_LAT, LOW);
  digitalWrite(PIN_CLK, LOW);
  digitalWrite(PIN_DATA, LOW);

  memset(led_buffer, 0, sizeof(led_buffer));
  memset(step_pos, 0, sizeof(step_pos));
  memset(step_bcm_level, 0, sizeof(step_bcm_level));
  memset((void*)bcm_planes, 0, sizeof(bcm_planes));

  isr_active_buf = 0;
  isr_bit = 0;
  isr_sub_phase = 0;
  isr_oe_raw = (uint8_t)(shift595_pct_to_raw(config.step_brightness) & getChipAuthMask());
  last_fade_ms = millis();

#if defined(ESP8266)
  shift595_shift_fast_iram(bcm_planes[0][0]);
  timer1_isr_init();
  timer1_attachInterrupt(shift595_timer1_isr);
  timer1_enable(TIM_DIV16, TIM_EDGE, TIM_SINGLE);
  timer1_write(300);
  timer1_running = true;
#endif
}

// Khi gọi shift595_update(): nếu oe_fade == 0 sẽ áp dụng ngay lập tức; nếu oe_fade == 1 sẽ trượt mượt qua fade engine
void shift595_update(bool force) {
  if (config.oe_fade == 0 || force) {
    for (uint8_t i = 0; i < MAX_STEPS; i++) {
      bool want_on = (led_buffer[i / 8] & (1U << (i % 8))) != 0;
      step_pos[i] = want_on ? 1000 : 0;
      step_bcm_level[i] = want_on ? BCM_MAX : 0;
    }
    rebuild_bcm_planes();
  }
}

void shift595_set_pin(uint8_t pin, bool state, bool auto_update) {
  if (pin >= MAX_STEPS) return;
  uint8_t byte_idx = pin / 8;
  uint8_t bit_idx = pin % 8;

  if (state) {
    led_buffer[byte_idx] |= (uint8_t)(1U << bit_idx);
  } else {
    led_buffer[byte_idx] &= (uint8_t)~(1U << bit_idx);
  }

  if (auto_update && config.oe_fade == 0) {
    step_pos[pin] = state ? 1000 : 0;
    step_bcm_level[pin] = state ? BCM_MAX : 0;
    rebuild_bcm_planes();
  }
}

bool shift595_get_pin(uint8_t pin) {
  if (pin >= MAX_STEPS) return false;
  uint8_t byte_idx = pin / 8;
  uint8_t bit_idx = pin % 8;
  return (led_buffer[byte_idx] & (1U << bit_idx)) != 0;
}

void shift595_set_all(bool state) {
  if (!state) {
    memset(led_buffer, 0, sizeof(led_buffer));
  } else {
    memset(led_buffer, 0, sizeof(led_buffer));
    uint8_t N = config.number_step;
    if (N > MAX_STEPS) N = MAX_STEPS;
    for (uint8_t i = 0; i < N; i++) {
      led_buffer[i / 8] |= (uint8_t)(1U << (i % 8));
    }
  }
  shift595_update(false);
}

void shift595_clear_all(bool instant) {
  memset(led_buffer, 0, sizeof(led_buffer));
  shift595_update(instant);
}

void shift595_set_mask32(uint32_t mask, bool force) {
  memset(led_buffer, 0, sizeof(led_buffer));
  led_buffer[0] = mask & 0xFF;
  led_buffer[1] = (mask >> 8) & 0xFF;
  led_buffer[2] = (mask >> 16) & 0xFF;
  led_buffer[3] = (mask >> 24) & 0xFF;
  shift595_update(force);
}

// ====================================================================
// QUẢN LÝ EEPROM (Tạm dừng Timer1 an toàn trong lúc ghi SPI Flash)
// ====================================================================
void eeprom_reset_defaults(void) {
  config.magic = EEPROM_MAGIC;
  config.number_step = 25;             // Mặc định 25 bậc
  config.t0 = 150;                     // t0: Giãn cách sáng từng bậc (ms)
  config.t1 = 150;                     // t1: Giãn cách tắt từng bậc (ms)
  config.t2 = 5000;                    // t2: Thời gian giữ sáng sau khi rời cầu thang (ms)
  config.mode = MODE_SMART_SENSOR;     // Chế độ cảm biến thông minh
  config.meteor_leds = 5;              // Mặc định 5 LED sao băng

  // Mặc định PWM chân OE & độ mềm mại mỗi bậc
  config.step_brightness = 100;        // Độ sáng tổng 100%
  config.oe_fade = 1;                  // Bật sáng dần yếu->mạnh & tắt dần mạnh->yếu
  config.fade_time = 500;              // 500ms chuyển sáng/tắt siêu mềm mại cho từng bậc

  // Mặc định LED chạy viền WS2812B
  config.ws_mode = WS_MODE_SYNC_SOLID; // Đồng bộ mượt theo màu chọn
  config.ws_num_leds = 60;             // 60 mắt LED viền (1..300)
  config.ws_color_order = WS_ORDER_GRB;// WS2812B / SK6812 (GRB)
  config.ws_brightness = 200;          // ~78% độ sáng
  config.ws_speed = 50;                // Tốc độ trung bình
  config.ws_r = 255;                   // Vàng ấm (#FFB432)
  config.ws_g = 180;
  config.ws_b = 50;

  shift595_timer_pause();
  EEPROM.put(0, config);
  EEPROM.commit();
  shift595_timer_resume();
  Serial.println(F("[EEPROM] Đã khôi phục cấu hình mặc định (128 mức sáng/tắt mượt Timer1 BCM + OE PWM + WS2812B)!"));
}

void eeprom_init_and_load(void) {
  EEPROM.begin(sizeof(ConfigData) + 16);
  EEPROM.get(0, config);

  if (config.magic != EEPROM_MAGIC || config.number_step == 0 || config.number_step > MAX_STEPS) {
    Serial.println(F("[EEPROM] Dữ liệu chưa khởi tạo hoặc phiên bản cũ. Đang reset defaults..."));
    eeprom_reset_defaults();
  } else {
    bool need_re_save = false;
    if (config.number_step < 1 || config.number_step > MAX_STEPS) { config.number_step = 25; need_re_save = true; }
    if (config.t0 < 20 || config.t0 > 5000) { config.t0 = 150; need_re_save = true; }
    if (config.t1 < 20 || config.t1 > 5000) { config.t1 = 150; need_re_save = true; }
    if (config.t2 < 500 || config.t2 > 60000) { config.t2 = 5000; need_re_save = true; }
    if (config.mode < 1 || config.mode > MAX_RUN_MODE) { config.mode = MODE_SMART_SENSOR; need_re_save = true; }
    if (config.meteor_leds < 1 || config.meteor_leds > 15) { config.meteor_leds = 5; need_re_save = true; }
    if (config.step_brightness < 5 || config.step_brightness > 100) { config.step_brightness = 100; need_re_save = true; }
    if (config.oe_fade > 1) { config.oe_fade = 1; need_re_save = true; }
    if (config.fade_time < 100 || config.fade_time > 1500) { config.fade_time = 500; need_re_save = true; }
    if (config.ws_mode > MAX_WS_MODE) { config.ws_mode = WS_MODE_SYNC_SOLID; need_re_save = true; }
    if (config.ws_num_leds < 1 || config.ws_num_leds > MAX_WS_LEDS) { config.ws_num_leds = 60; need_re_save = true; }
    if (config.ws_color_order > WS_ORDER_RBG) { config.ws_color_order = WS_ORDER_GRB; need_re_save = true; }
    if (config.ws_speed < 10 || config.ws_speed > 100) { config.ws_speed = 50; need_re_save = true; }

    if (need_re_save) {
      eeprom_save();
    }
    Serial.println(F("[EEPROM] Nạp cấu hình thành công:"));
    Serial.printf_P(PSTR(" - Số bậc (N): %u | Độ sáng OE: %u%% | Sáng/tắt mềm: %u (fade=%ums)\n"),
                    config.number_step, config.step_brightness, config.oe_fade, config.fade_time);
    Serial.printf_P(PSTR(" - Thời gian: t0=%u ms, t1=%u ms, t2=%u ms | Mode: %u | Meteor: %u\n"),
                    config.t0, config.t1, config.t2, config.mode, config.meteor_leds);
    Serial.printf_P(PSTR(" - WS2812B: Mode=%u, LEDs=%u, Order=%u, Bright=%u, Speed=%u, RGB=(%u,%u,%u)\n"),
                    config.ws_mode, config.ws_num_leds, config.ws_color_order,
                    config.ws_brightness, config.ws_speed, config.ws_r, config.ws_g, config.ws_b);
  }
}

void eeprom_save(void) {
  ConfigData stored;
  EEPROM.get(0, stored);
  config.magic = EEPROM_MAGIC;

  if (memcmp(&stored, &config, sizeof(ConfigData)) != 0) {
    shift595_timer_pause();
    EEPROM.put(0, config);
    EEPROM.commit();
    shift595_timer_resume();
    Serial.println(F("[EEPROM] Đã lưu cấu hình mới vào Flash thành công!"));
  } else {
    Serial.println(F("[EEPROM] Cấu hình không thay đổi, bỏ qua ghi Flash."));
  }
}
