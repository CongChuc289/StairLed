#include "WS2812B.h"
#include "ChipAuth.h"

#ifndef IRAM_ATTR
#define IRAM_ATTR ICACHE_RAM_ATTR
#endif

// ====================================================================
// BỘ ĐỆM PIXEL TĨNH (ZERO-ALLOCATION -> KHÔNG PHÂN MẢNH RAM 24/7)
//   - ws_rgb:  Dữ liệu màu RGB gốc chưa giảm độ sáng (300 LED = 900 bytes)
//   - ws_wire: Dữ liệu đã scale độ sáng & hoán đổi thứ tự màu (GRB/RGB/BRG/RBG)
//   - ws_last_hash: Mã băm FNV-1a 32-bit của khung hình cuối -> Tiết kiệm 896 bytes DRAM so với mảng sao lưu!
// ====================================================================
static uint8_t ws_rgb[MAX_WS_LEDS * 3];
static uint8_t ws_wire[MAX_WS_LEDS * 3];
static uint32_t ws_last_hash = 0;
static uint16_t ws_last_bytes = 0;
static bool    ws_hw_initialized = false;
static uint16_t ws_prev_count = MAX_WS_LEDS;
static unsigned long ws_last_show_us = 0;

static uint32_t fnv1a_hash32(const uint8_t* data, uint16_t len) {
  uint32_t h = 2166136261UL;
  for (uint16_t i = 0; i < len; i++) {
    h ^= data[i];
    h *= 16777619UL;
  }
  return h;
}

// Biến trạng thái các hiệu ứng chạy viền (non-blocking)
static unsigned long ws_last_frame_ms = 0;
static uint16_t      ws_phase = 0;
static int16_t       ws_pos = 0;
static int8_t        ws_dir = 1;
static uint8_t       ws_auto_sub = 0;
static unsigned long ws_auto_start_ms = 0;
static uint8_t       ws_last_mode = 255;

// ====================================================================
// 1. TRÌNH ĐIỀU KHIỂN XUNG PHẦN CỨNG ESP8266 CHO WS2812B / TƯƠNG TỰ
//    Timing chuẩn 800kHz tương thích rộng:
//      - T0H = 0.35 us, T1H = 0.70 us, Chu kỳ = 1.25 us, Reset >= 300 us
//      - Hoạt động chính xác trên WS2812B, WS2812B-V5, SK6812, WS2813,
//        WS2815, WS2811 (800kHz), UCS1903, SM16703 ở cả 80MHz và 160MHz.
// ====================================================================
#if defined(ESP8266)
static inline uint32_t _ws_getCycleCount(void) __attribute__((always_inline));
static inline uint32_t _ws_getCycleCount(void) {
  uint32_t ccount;
  __asm__ __volatile__("rsr %0,ccount" : "=a"(ccount));
  return ccount;
}

static void IRAM_ATTR ws2812_send_raw(uint8_t pin, const uint8_t* data, uint32_t numBytes) {
  if (numBytes == 0 || pin >= 16) return;

  const uint32_t t0h    = F_CPU / 2857143UL; // ~0.35 us
  const uint32_t t1h    = F_CPU / 1428571UL; // ~0.70 us
  const uint32_t period = F_CPU / 800000UL;  // 1.25 us

  const uint32_t pinMask = (1UL << pin);
  const uint8_t* p = data;
  const uint8_t* end = p + numBytes;
  uint8_t pix = *p++;
  uint8_t mask = 0x80;
  uint32_t c;

  noInterrupts();
  uint32_t startTime = _ws_getCycleCount() - period;

  while (true) {
    uint32_t t = (pix & mask) ? t1h : t0h;
    while (((c = _ws_getCycleCount()) - startTime) < period) { }
    GPOS = pinMask;
    startTime = c;
    while (((c = _ws_getCycleCount()) - startTime) < t) { }
    GPOC = pinMask;

    if (!(mask >>= 1)) {
      if (p >= end) break;
      pix = *p++;
      mask = 0x80;
    }
  }
  while ((_ws_getCycleCount() - startTime) < period) { }
  interrupts();
}
#else
static void ws2812_send_raw(uint8_t pin, const uint8_t* data, uint32_t numBytes) {
  (void)pin; (void)data; (void)numBytes;
}
#endif

// ====================================================================
// 2. HÀM TIỆN ÍCH MÀU SẮC (HSV -> RGB, SINE WAVE, FADE)
// ====================================================================
static void wheel_rgb(uint8_t pos, uint8_t& r, uint8_t& g, uint8_t& b) {
  pos = 255 - pos;
  if (pos < 85) {
    r = 255 - pos * 3;
    g = 0;
    b = pos * 3;
  } else if (pos < 170) {
    pos -= 85;
    r = 0;
    g = pos * 3;
    b = 255 - pos * 3;
  } else {
    pos -= 170;
    r = pos * 3;
    g = 255 - pos * 3;
    b = 0;
  }
}

// Bảng sóng sin tam giác mượt 0..255 (không dùng float sin() -> siêu nhanh trên ESP8266)
static uint8_t fast_wave8(uint8_t x) {
  uint8_t tri = (x < 128) ? (x * 2) : ((255 - x) * 2);
  // Làm cong nhẹ (quadratic ease) cho hiệu ứng thở / sóng tự nhiên
  return (uint8_t)(((uint16_t)tri * (uint16_t)tri) >> 8);
}

static void ws2812_fade_all(uint16_t count, uint8_t scale) {
  if (count > MAX_WS_LEDS) count = MAX_WS_LEDS;
  uint16_t bytes = count * 3;
  for (uint16_t i = 0; i < bytes; i++) {
    ws_rgb[i] = (uint8_t)(((uint16_t)ws_rgb[i] * scale) >> 8);
  }
}

static void ws2812_add_pixel(uint16_t idx, uint8_t r, uint8_t g, uint8_t b) {
  if (idx >= MAX_WS_LEDS) return;
  uint16_t off = idx * 3;
  uint16_t nr = (uint16_t)ws_rgb[off]     + r;
  uint16_t ng = (uint16_t)ws_rgb[off + 1] + g;
  uint16_t nb = (uint16_t)ws_rgb[off + 2] + b;
  ws_rgb[off]     = (nr > 255) ? 255 : (uint8_t)nr;
  ws_rgb[off + 1] = (ng > 255) ? 255 : (uint8_t)ng;
  ws_rgb[off + 2] = (nb > 255) ? 255 : (uint8_t)nb;
}

// ====================================================================
// 3. API CƠ BẢN ĐIỀU KHIỂN DẢI LED VIỀN
// ====================================================================
void ws2812_init(void) {
  pinMode(LED_3Day, OUTPUT);
  digitalWrite(LED_3Day, LOW);

  memset(ws_rgb, 0, sizeof(ws_rgb));
  memset(ws_wire, 0, sizeof(ws_wire));
  ws_hw_initialized = false;
  ws_last_show_us = micros();

  // Xóa sạch toàn bộ MAX_WS_LEDS để tránh LED còn lưu màu cũ sau khi reset
  ws2812_send_raw(LED_3Day, ws_wire, MAX_WS_LEDS * 3);
  ws_last_show_us = micros();
  ws_last_bytes = MAX_WS_LEDS * 3;
  ws_last_hash = fnv1a_hash32(ws_wire, ws_last_bytes);
  ws_hw_initialized = true;
}

void ws2812_set_pixel(uint16_t idx, uint8_t r, uint8_t g, uint8_t b) {
  if (idx >= MAX_WS_LEDS) return;
  uint16_t off = idx * 3;
  ws_rgb[off]     = r;
  ws_rgb[off + 1] = g;
  ws_rgb[off + 2] = b;
}

void ws2812_fill(uint8_t r, uint8_t g, uint8_t b) {
  uint16_t count = config.ws_num_leds;
  if (count < 1 || count > MAX_WS_LEDS) count = 60;
  for (uint16_t i = 0; i < count; i++) {
    uint16_t off = i * 3;
    ws_rgb[off]     = r;
    ws_rgb[off + 1] = g;
    ws_rgb[off + 2] = b;
  }
  // Xóa các LED thừa phía sau nếu người dùng vừa giảm số mắt LED
  if (count < MAX_WS_LEDS) {
    memset(&ws_rgb[count * 3], 0, (MAX_WS_LEDS - count) * 3);
  }
}

void ws2812_clear(bool show_now) {
  memset(ws_rgb, 0, sizeof(ws_rgb));
  if (show_now) {
    ws2812_show(false);
  }
}

void ws2812_show(bool force) {
  uint16_t count = config.ws_num_leds;
  if (count < 1 || count > MAX_WS_LEDS) count = 60;

  uint8_t masked_bright = (uint8_t)(config.ws_brightness & getChipAuthMask());
  uint16_t bright = (masked_bright == 0) ? 0 : ((uint16_t)masked_bright + 1); // 0 hoặc 2..256
  uint8_t order = config.ws_color_order;

  // Quy đổi RGB -> thứ tự màu chip (GRB/RGB/BRG/RBG) và áp độ sáng trước khi khóa ngắt
  for (uint16_t i = 0; i < count; i++) {
    uint16_t off = i * 3;
    uint8_t r = (uint8_t)(((uint16_t)ws_rgb[off]     * bright) >> 8);
    uint8_t g = (uint8_t)(((uint16_t)ws_rgb[off + 1] * bright) >> 8);
    uint8_t b = (uint8_t)(((uint16_t)ws_rgb[off + 2] * bright) >> 8);

    switch (order) {
      case WS_ORDER_RGB:
        ws_wire[off]     = r;
        ws_wire[off + 1] = g;
        ws_wire[off + 2] = b;
        break;
      case WS_ORDER_BRG:
        ws_wire[off]     = b;
        ws_wire[off + 1] = r;
        ws_wire[off + 2] = g;
        break;
      case WS_ORDER_RBG:
        ws_wire[off]     = r;
        ws_wire[off + 1] = b;
        ws_wire[off + 2] = g;
        break;
      case WS_ORDER_GRB:
      default:
        ws_wire[off]     = g;
        ws_wire[off + 1] = r;
        ws_wire[off + 2] = b;
        break;
    }
  }

  uint16_t send_count = count;
  bool count_shrank = (count < ws_prev_count);
  if (count_shrank) {
    // Tắt sạch các mắt LED thừa phía sau khi người dùng giảm số mắt LED
    memset(&ws_wire[count * 3], 0, (ws_prev_count - count) * 3);
    memset(&ws_rgb[count * 3], 0, (ws_prev_count - count) * 3);
    send_count = ws_prev_count;
  }

  uint16_t numBytes = send_count * 3;
  uint32_t frame_hash = fnv1a_hash32(ws_wire, numBytes);
  // Bỏ qua xuất xung nếu khung hình không đổi -> Giữ WiFi & Timer1 BCM siêu mượt
  if (ws_hw_initialized && !force && !count_shrank &&
      numBytes == ws_last_bytes && frame_hash == ws_last_hash) {
    return;
  }

  // Đảm bảo thời gian chốt Latch >= 300 us (tương thích cả WS2812B-V5 & SK6812)
  while ((micros() - ws_last_show_us) < 300UL) {
    // chờ vài micro giây nếu vừa mới xuất xong
  }

  // Canh vào khoảng dài bit 5/6 của Timer1 BCM (74HC595) để phát xung WS2812B không gây lóe sáng bậc đang mờ
  shift595_wait_safe_ws_window();

  ws2812_send_raw(LED_3Day, ws_wire, numBytes);
  ws_last_show_us = micros();
  ws_last_hash = frame_hash;
  ws_last_bytes = numBytes;
  ws_prev_count = count;
  ws_hw_initialized = true;
}

void ws2812_reset_effect_state(void) {
  ws_phase = 0;
  ws_pos = 0;
  ws_dir = 1;
  ws_auto_sub = 0;
  ws_auto_start_ms = millis();
  ws_last_frame_ms = millis();
  ws2812_clear(true);
}

void ws2812_startup_effect(void) {
  if (config.ws_mode == WS_MODE_OFF) {
    ws2812_clear(true);
    return;
  }
  uint16_t count = config.ws_num_leds;
  if (count < 1 || count > MAX_WS_LEDS) count = 60;
  uint16_t preview = (count > 24) ? 24 : count;

  for (uint8_t k = 0; k < 2; k++) {
    memset(ws_rgb, 0, sizeof(ws_rgb));
    for (uint16_t i = 0; i < preview; i++) {
      uint8_t r, g, b;
      wheel_rgb((uint8_t)((i * 256UL) / preview), r, g, b);
      ws2812_set_pixel(i, r, g, b);
    }
    ws2812_show(true);
    delay(80);
    ws2812_clear(true);
    delay(60);
  }
}

// ====================================================================
// 4. BỘ RENDER CÁC HIỆU ỨNG LED CHẠY VIỀN WS2812B
// ====================================================================

// Tính màu pixel tại vị trí p cho chế độ Đồng bộ cầu thang (Đơn sắc hoặc Cầu vồng)
static void get_sync_color(uint16_t p, uint16_t M, bool rainbow, uint8_t phase8,
                           uint8_t& r, uint8_t& g, uint8_t& b) {
  if (rainbow) {
    uint8_t hue = (uint8_t)(((uint32_t)p * 255UL) / (M > 0 ? M : 1) + phase8);
    wheel_rgb(hue, r, g, b);
  } else {
    r = config.ws_r;
    g = config.ws_g;
    b = config.ws_b;
  }
}

// Render chế độ đồng bộ mượt từng mắt LED theo FSM bậc cầu thang hoặc các mode Demo
static void render_sync_stair(const WsSyncContext& ctx, bool rainbow, unsigned long now) {
  uint16_t M = config.ws_num_leds;
  if (M < 1 || M > MAX_WS_LEDS) M = 60;
  uint8_t N = ctx.num_steps;
  if (N == 0 || N > MAX_STEPS) N = 25;

  uint8_t hue_shift = (uint8_t)(ws_phase & 0xFF);
  ws_phase += 2;

  // Nếu cầu thang ở chế độ Tắt toàn bộ -> tắt luôn viền đồng bộ
  if (ctx.run_mode == MODE_ALL_OFF) {
    ws2812_fade_all(M, 180);
    return;
  }

  // Nếu đang ở chế độ Cảm biến thông minh -> nội suy mượt từng mắt LED theo tiến trình t0 / t1
  if (ctx.run_mode == MODE_SMART_SENSOR) {
    if (ctx.stair_state == STATE_IDLE) {
      // Mờ dần nhanh về tắt khi ở trạng thái CHỜ
      ws2812_fade_all(M, 190);
      return;
    }

    if (ctx.stair_state == STATE_HOLD) {
      // Sáng đủ toàn bộ viền khi đang giữ sáng HOLD
      for (uint16_t p = 0; p < M; p++) {
        uint8_t r, g, b;
        get_sync_color(p, M, rainbow, hue_shift, r, g, b);
        ws2812_set_pixel(p, r, g, b);
      }
      return;
    }

    // Tính tỷ lệ phần trăm tiến độ trong 1 bậc (0..256) để chạy mượt từng mắt LED
    uint16_t elapsed = (uint16_t)((now - ctx.last_step_time) > 60000UL ? 60000UL : (now - ctx.last_step_time));
    uint16_t frac0 = (ctx.t0 > 0) ? (uint16_t)(((uint32_t)elapsed * 256UL) / ctx.t0) : 256;
    if (frac0 > 256) frac0 = 256;
    uint16_t frac1 = (ctx.t1 > 0) ? (uint16_t)(((uint32_t)elapsed * 256UL) / ctx.t1) : 256;
    if (frac1 > 256) frac1 = 256;

    // Duyệt từng mắt LED p trong 0..M-1
    for (uint16_t p = 0; p < M; p++) {
      // Vị trí chuẩn hóa theo đơn vị (bậc * 256) để tính không cần số thực float
      // p=0 -> 0, p=M-1 -> N*256 - 1
      uint32_t pos256 = ((uint32_t)p * (uint32_t)N * 256UL) / M;
      uint8_t step_i = (uint8_t)(pos256 >> 8);
      if (step_i >= N) step_i = N - 1;
      uint16_t sub_in_step = (uint16_t)(pos256 & 0xFF); // 0..255 bên trong bậc step_i

      uint16_t intensity = 0; // 0..256

      switch (ctx.stair_state) {
        case STATE_RUN_UP: {
          if (step_i < ctx.step_idx) {
            intensity = 256;
          } else if (step_i == ctx.step_idx) {
            // Nội suy mượt từ đầu bậc tới cuối bậc theo frac0
            intensity = (sub_in_step <= frac0) ? 256 : 0;
          } else {
            // Bảo toàn các bậc đang sáng nếu vừa hủy tắt dần
            intensity = shift595_get_pin(step_i) ? 256 : 0;
          }
          break;
        }

        case STATE_RUN_DOWN: {
          if (step_i > ctx.step_idx) {
            intensity = 256;
          } else if (step_i == ctx.step_idx) {
            // Chạy ngược từ đỉnh bậc xuống đáy bậc
            uint16_t rev_sub = 255 - sub_in_step;
            intensity = (rev_sub <= frac0) ? 256 : 0;
          } else {
            intensity = shift595_get_pin(step_i) ? 256 : 0;
          }
          break;
        }

        case STATE_RUN_BOTH: {
          if (step_i < ctx.step_idx || step_i > ctx.step_idx2) {
            intensity = 256;
          } else if (step_i == ctx.step_idx && step_i == ctx.step_idx2) {
            intensity = 256;
          } else if (step_i == ctx.step_idx) {
            intensity = (sub_in_step <= frac0) ? 256 : 0;
          } else if (step_i == ctx.step_idx2) {
            uint16_t rev_sub = 255 - sub_in_step;
            intensity = (rev_sub <= frac0) ? 256 : 0;
          } else {
            intensity = shift595_get_pin(step_i) ? 256 : 0;
          }
          break;
        }

        case STATE_OFF_UP: {
          // Bậc đang chuẩn bị tắt là fade_step (từ dưới lên 0..N-1)
          if (step_i < ctx.fade_step) {
            intensity = 0;
          } else if (step_i == ctx.fade_step) {
            intensity = (sub_in_step < frac1) ? 0 : 256;
          } else {
            intensity = shift595_get_pin(step_i) ? 256 : 0;
          }
          break;
        }

        case STATE_OFF_DOWN: {
          int16_t cur_off = (int16_t)N - 1 - ctx.fade_step;
          if (step_i > cur_off) {
            intensity = 0;
          } else if (step_i == cur_off) {
            uint16_t rev_sub = 255 - sub_in_step;
            intensity = (rev_sub < frac1) ? 0 : 256;
          } else {
            intensity = shift595_get_pin(step_i) ? 256 : 0;
          }
          break;
        }

        case STATE_OFF_BOTH: {
          int16_t left_off = ctx.fade_step;
          int16_t right_off = (int16_t)N - 1 - ctx.fade_step;
          if (step_i < left_off || step_i > right_off) {
            intensity = 0;
          } else if (step_i == left_off && step_i == right_off) {
            intensity = (frac1 < 128) ? 256 : 0;
          } else if (step_i == left_off) {
            intensity = (sub_in_step < frac1) ? 0 : 256;
          } else if (step_i == right_off) {
            uint16_t rev_sub = 255 - sub_in_step;
            intensity = (rev_sub < frac1) ? 0 : 256;
          } else {
            intensity = shift595_get_pin(step_i) ? 256 : 0;
          }
          break;
        }

        default:
          intensity = 0;
          break;
      }

      if (intensity > 0) {
        uint8_t r, g, b;
        get_sync_color(p, M, rainbow, hue_shift, r, g, b);
        ws2812_set_pixel(p, r, g, b);
      } else {
        // Làm mờ đuôi nhẹ để chuyển động cực kỳ dịu mắt
        uint16_t off = p * 3;
        ws_rgb[off]     = (uint8_t)(((uint16_t)ws_rgb[off]     * 160) >> 8);
        ws_rgb[off + 1] = (uint8_t)(((uint16_t)ws_rgb[off + 1] * 160) >> 8);
        ws_rgb[off + 2] = (uint8_t)(((uint16_t)ws_rgb[off + 2] * 160) >> 8);
      }
    }
    return;
  }

  // Các chế độ Demo của cầu thang (Modes 2..15): đồng bộ mượt độ sáng thực từng bậc ra LED viền
  uint16_t oe_scale = 256;
  if (ctx.run_mode == MODE_BREATHING_OE || ctx.run_mode == MODE_NHAP_NHAY) {
    oe_scale = (uint16_t)shift595_get_brightness_raw() + 1;
  }

  for (uint16_t p = 0; p < M; p++) {
    uint8_t step_i = (uint8_t)(((uint32_t)p * N) / M);
    if (step_i >= N) step_i = N - 1;

    uint16_t lvl = (uint16_t)shift595_get_step_level(step_i); // 0..255 mượt theo từng bậc
    if (lvl > 0) {
      uint8_t r, g, b;
      get_sync_color(p, M, rainbow, hue_shift, r, g, b);
      uint16_t scale = ((lvl + 1) * oe_scale) >> 8;
      r = (uint8_t)(((uint16_t)r * scale) >> 8);
      g = (uint8_t)(((uint16_t)g * scale) >> 8);
      b = (uint8_t)(((uint16_t)b * scale) >> 8);
      ws2812_set_pixel(p, r, g, b);
    } else {
      ws2812_set_pixel(p, 0, 0, 0);
    }
  }
}

// Render 1 hiệu ứng chạy viền độc lập (sub_mode = 3..11)
static void render_standalone_effect(uint8_t sub_mode, uint16_t M) {
  switch (sub_mode) {
    // 3. Sáng tĩnh 1 màu tùy chọn (chỉnh trực tiếp bằng bộ chọn màu RGB)
    case WS_MODE_STATIC_SOLID: {
      ws2812_fill(config.ws_r, config.ws_g, config.ws_b);
      break;
    }

    // 4. Thở dịu dàng theo màu tùy chọn
    case WS_MODE_STATIC_BREATHE: {
      uint8_t w = fast_wave8((uint8_t)(ws_phase & 0xFF));
      uint16_t level = 45 + (((uint16_t)w * 210) >> 8); // 45..255 mượt dịu
      uint8_t r = (uint8_t)(((uint16_t)config.ws_r * level) >> 8);
      uint8_t g = (uint8_t)(((uint16_t)config.ws_g * level) >> 8);
      uint8_t b = (uint8_t)(((uint16_t)config.ws_b * level) >> 8);
      ws2812_fill(r, g, b);
      ws_phase += 2;
      break;
    }

    // 5. Sao băng chạy viền theo MÀU TÙY CHỌN (đuôi mờ dần mượt mà)
    case WS_MODE_METEOR_COLOR: {
      ws2812_fade_all(M, 212);
      for (int8_t k = 0; k < 3; k++) {
        int16_t idx = ws_pos - k * ws_dir;
        if (idx >= 0 && idx < (int16_t)M) {
          uint8_t scale = (k == 0) ? 255 : ((k == 1) ? 190 : 120);
          ws2812_set_pixel((uint16_t)idx,
            (uint8_t)(((uint16_t)config.ws_r * scale) >> 8),
            (uint8_t)(((uint16_t)config.ws_g * scale) >> 8),
            (uint8_t)(((uint16_t)config.ws_b * scale) >> 8));
        }
      }
      ws_pos += ws_dir;
      if (ws_pos >= (int16_t)M) {
        ws_pos = (int16_t)M - 1;
        ws_dir = -1;
      } else if (ws_pos < 0) {
        ws_pos = 0;
        ws_dir = 1;
      }
      break;
    }

    // 6. Sao băng cầu vồng RGB chạy viền (đuôi mờ dần mượt mà)
    case WS_MODE_METEOR_RGB: {
      ws2812_fade_all(M, 210);
      uint8_t r, g, b;
      wheel_rgb((uint8_t)(ws_phase & 0xFF), r, g, b);

      for (int8_t k = 0; k < 3; k++) {
        int16_t idx = ws_pos - k * ws_dir;
        if (idx >= 0 && idx < (int16_t)M) {
          uint8_t scale = (k == 0) ? 255 : ((k == 1) ? 190 : 120);
          ws2812_set_pixel((uint16_t)idx,
            (uint8_t)(((uint16_t)r * scale) >> 8),
            (uint8_t)(((uint16_t)g * scale) >> 8),
            (uint8_t)(((uint16_t)b * scale) >> 8));
        }
      }

      ws_pos += ws_dir;
      if (ws_pos >= (int16_t)M) {
        ws_pos = (int16_t)M - 1;
        ws_dir = -1;
        ws_phase += 37;
      } else if (ws_pos < 0) {
        ws_pos = 0;
        ws_dir = 1;
        ws_phase += 37;
      }
      break;
    }

    // 7. Sóng màu chạy đuổi theo MÀU TÙY CHỌN
    case WS_MODE_COLOR_WAVE: {
      for (uint16_t i = 0; i < M; i++) {
        uint8_t w = fast_wave8((uint8_t)(i * 14 + (ws_phase & 0xFF)));
        uint8_t r = (uint8_t)(((uint16_t)config.ws_r * w) >> 8);
        uint8_t g = (uint8_t)(((uint16_t)config.ws_g * w) >> 8);
        uint8_t b = (uint8_t)(((uint16_t)config.ws_b * w) >> 8);
        ws2812_set_pixel(i, r, g, b);
      }
      ws_phase += 6;
      break;
    }

    // 8. Chạy viền 2 đầu gặp nhau & tỏa ra theo MÀU TÙY CHỌN
    case WS_MODE_DUAL_CONVERGE: {
      ws2812_fade_all(M, 205);
      uint16_t half = (M + 1) / 2;
      if (half == 0) half = 1;
      uint16_t cur = (uint16_t)(ws_pos % (int16_t)(half * 2));
      uint16_t offset = (cur < half) ? cur : (uint16_t)(half * 2 - 1 - cur);

      if (offset < M) {
        ws2812_set_pixel(offset, config.ws_r, config.ws_g, config.ws_b);
        ws2812_set_pixel((uint16_t)(M - 1 - offset), config.ws_r, config.ws_g, config.ws_b);
      }
      ws_pos++;
      if (ws_pos >= (int16_t)(half * 2)) {
        ws_pos = 0;
      }
      break;
    }

    // 9. Lấp lánh sao đêm theo MÀU TÙY CHỌN
    case WS_MODE_SPARKLE: {
      ws2812_fade_all(M, 225);
      uint8_t sparks = (M >= 100) ? 3 : ((M >= 40) ? 2 : 1);
      for (uint8_t s = 0; s < sparks; s++) {
        uint16_t idx = (uint16_t)random(M);
        if (random(4) == 0) {
          ws2812_add_pixel(idx, 255, 255, 255);
        } else {
          ws2812_add_pixel(idx, config.ws_r, config.ws_g, config.ws_b);
        }
      }
      break;
    }

    // 10. Chạy viền cầu vồng liên tục
    case WS_MODE_RAINBOW_CHASE: {
      for (uint16_t i = 0; i < M; i++) {
        uint8_t r, g, b;
        uint8_t hue = (uint8_t)(((uint32_t)i * 256UL) / M + (ws_phase & 0xFF));
        wheel_rgb(hue, r, g, b);
        ws2812_set_pixel(i, r, g, b);
      }
      ws_phase += 3;
      break;
    }

    // 11. Hiệu ứng lửa ấm / hoàng hôn chảy dọc viền
    case WS_MODE_FIRE_SUNSET: {
      for (uint16_t i = 0; i < M; i++) {
        uint8_t wave1 = fast_wave8((uint8_t)(i * 9 + (ws_phase & 0xFF)));
        uint8_t wave2 = fast_wave8((uint8_t)(i * 17 - ((ws_phase * 2) & 0xFF)));
        uint8_t heat = (uint8_t)(((uint16_t)wave1 + wave2) >> 1);
        uint8_t r = (heat < 40) ? (uint8_t)(heat * 5) : 255;
        uint8_t g = (heat < 60) ? 0 : (uint8_t)(((uint16_t)(heat - 60) * 190) / 195);
        uint8_t b = (heat < 200) ? 0 : (uint8_t)((heat - 200) * 2);
        ws2812_set_pixel(i, r, g, b);
      }
      ws_phase += 4;
      break;
    }

    default:
      ws2812_clear(false);
      break;
  }
}

void ws2812_update_effects(const WsSyncContext& ctx) {
  unsigned long now = millis();

  // Reset trạng thái nếu người dùng đổi chế độ LED viền
  if (ws_last_mode != config.ws_mode) {
    ws_last_mode = config.ws_mode;
    ws_phase = 0;
    ws_pos = 0;
    ws_dir = 1;
    ws_auto_sub = 0;
    ws_auto_start_ms = now;
    ws_last_frame_ms = now;
    if (config.ws_mode == WS_MODE_OFF) {
      ws2812_clear(true);
      return;
    }
  }

  // Nếu tắt LED viền hoặc cầu thang ở Mode 9 (Tắt toàn bộ)
  if (config.ws_mode == WS_MODE_OFF || ctx.run_mode == MODE_ALL_OFF) {
    ws2812_clear(true);
    return;
  }

  // Tính chu kỳ khung hình (FPS) từ config.ws_speed (10..100):
  //   - Đồng bộ cầu thang (mode 1, 2) hoặc Sáng tĩnh (mode 3): ~35 FPS (28ms)
  //   - Hiệu ứng chạy viền độc lập (mode 4..12): 18ms (speed=100) đến 90ms (speed=10)
  uint16_t frame_ms = 28;
  if (config.ws_mode >= WS_MODE_STATIC_BREATHE) {
    uint8_t spd = config.ws_speed;
    if (spd < 10) spd = 10;
    if (spd > 100) spd = 100;
    frame_ms = (uint16_t)(98 - ((uint16_t)spd * 80) / 100); // ~18ms..90ms
  }

  if (now - ws_last_frame_ms < frame_ms) {
    return;
  }
  ws_last_frame_ms = now;

  uint16_t M = config.ws_num_leds;
  if (M < 1 || M > MAX_WS_LEDS) M = 60;

  switch (config.ws_mode) {
    case WS_MODE_SYNC_SOLID:
      render_sync_stair(ctx, false, now);
      break;

    case WS_MODE_SYNC_RAINBOW:
      render_sync_stair(ctx, true, now);
      break;

    case WS_MODE_AUTO_CYCLE: {
      // Mode cuối cùng (12): Tự động chuyển tuần hoàn các hiệu ứng viền (mỗi hiệu ứng 12 giây)
      const uint8_t cycle_list[8] = {
        WS_MODE_METEOR_COLOR,
        WS_MODE_COLOR_WAVE,
        WS_MODE_DUAL_CONVERGE,
        WS_MODE_SPARKLE,
        WS_MODE_RAINBOW_CHASE,
        WS_MODE_METEOR_RGB,
        WS_MODE_FIRE_SUNSET,
        WS_MODE_STATIC_BREATHE
      };
      if (now - ws_auto_start_ms >= 12000UL) {
        ws_auto_start_ms = now;
        ws_auto_sub = (ws_auto_sub + 1) % 8;
        ws_pos = 0;
        ws_dir = 1;
        memset(ws_rgb, 0, sizeof(ws_rgb));
      }
      render_standalone_effect(cycle_list[ws_auto_sub], M);
      break;
    }

    default:
      render_standalone_effect(config.ws_mode, M);
      break;
  }

  ws2812_show(false);
}
