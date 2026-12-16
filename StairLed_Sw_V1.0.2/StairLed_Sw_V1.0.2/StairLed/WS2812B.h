#ifndef _WS2812B_H
#define _WS2812B_H

#include <Arduino.h>
#include <stdint.h>
#include "74HC595.h"

// Ngữ cảnh đồng bộ giữa FSM bậc cầu thang (74HC595) và LED chạy viền (WS2812B)
struct WsSyncContext {
  uint8_t       run_mode;       // config.mode hiện tại
  StairState    stair_state;    // Trạng thái FSM hiện tại (khi run_mode == MODE_SMART_SENSOR)
  int16_t       step_idx;       // Bậc hiện tại của luồng 1
  int16_t       step_idx2;      // Bậc hiện tại của luồng 2 (khi chạy 2 chiều)
  int16_t       fade_step;      // Bước tắt dần hiện tại (0..N)
  unsigned long last_step_time; // Mốc thời gian bước trước (ms)
  uint16_t      t0;             // Thời gian sáng từng bậc (ms)
  uint16_t      t1;             // Thời gian tắt từng bậc (ms)
  uint8_t       num_steps;      // Số bậc cầu thang N
};

// Hàm khởi tạo và điều khiển cơ bản LED 3 dây (WS2812B / WS2811 / SK6812 / UCS1903 / tương tự)
void ws2812_init(void);
void ws2812_clear(bool show_now = true);
void ws2812_set_pixel(uint16_t idx, uint8_t r, uint8_t g, uint8_t b);
void ws2812_fill(uint8_t r, uint8_t g, uint8_t b);
void ws2812_show(bool force = false);

// Hiệu ứng khởi động nhẹ cho dải LED viền
void ws2812_startup_effect(void);

// Cập nhật hiệu ứng LED chạy viền non-blocking (gọi liên tục trong loop())
void ws2812_update_effects(const WsSyncContext& ctx);

// Reset trạng thái hiệu ứng khi đổi chế độ LED viền
void ws2812_reset_effect_state(void);

#endif // _WS2812B_H
