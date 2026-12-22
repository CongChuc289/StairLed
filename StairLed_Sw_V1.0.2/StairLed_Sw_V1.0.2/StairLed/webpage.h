#ifndef _WEBPAGE_H
#define _WEBPAGE_H

#include <Arduino.h>

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1, user-scalable=no">
  <title>Cài Đặt LED Cầu Thang</title>
  <style>
    :root {
      --primary: #2563eb;
      --success: #10b981;
      --warning: #f59e0b;
      --danger: #ef4444;
      --bg: #0f172a;
      --card-bg: #1e293b;
      --text: #f8fafc;
      --text-muted: #94a3b8;
      --border: #334155;
    }
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
      background: var(--bg);
      color: var(--text);
      line-height: 1.5;
      padding: 16px;
      min-height: 100vh;
    }
    .container { max-width: 560px; margin: 0 auto; }
    header {
      text-align: center;
      margin-bottom: 18px;
      padding-bottom: 12px;
      border-bottom: 1px solid var(--border);
    }
    header h1 { font-size: 20px; color: #38bdf8; margin-bottom: 4px; }

    .card {
      background: var(--card-bg);
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 18px;
      margin-bottom: 16px;
      box-shadow: 0 4px 6px -1px rgba(0,0,0,0.25);
    }
    .card-title {
      font-size: 14px;
      font-weight: 700;
      color: #e2e8f0;
      margin-bottom: 14px;
      text-transform: uppercase;
      letter-spacing: 0.5px;
      display: flex;
      justify-content: space-between;
      align-items: center;
    }
    .live-badge {
      font-size: 11px;
      font-weight: 600;
      text-transform: none;
      letter-spacing: 0;
      background: rgba(16, 185, 129, 0.16);
      color: #34d399;
      border: 1px solid rgba(16, 185, 129, 0.35);
      padding: 2px 8px;
      border-radius: 99px;
    }

    .btn-group {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
    }
    button, .btn {
      display: inline-flex;
      align-items: center;
      justify-content: center;
      gap: 6px;
      padding: 12px 14px;
      border-radius: 8px;
      border: none;
      font-size: 13px;
      font-weight: 600;
      cursor: pointer;
      transition: all 0.15s ease;
      color: white;
      background: #334155;
      text-align: center;
    }
    button:hover { filter: brightness(1.15); }
    button:active { transform: scale(0.98); }
    .btn-primary { background: var(--primary); }
    .btn-warning { background: var(--warning); color: #0f172a; }
    .btn-danger { background: var(--danger); }
    .btn-success { background: linear-gradient(135deg, #10b981 0%, #059669 100%); }
    .btn-outline { background: #0f172a; border: 1px solid var(--border); color: #cbd5e1; }

    .form-group { margin-bottom: 15px; }
    .form-group:last-child { margin-bottom: 0; }
    .form-label {
      display: flex;
      justify-content: space-between;
      align-items: center;
      font-size: 13px;
      font-weight: 500;
      margin-bottom: 6px;
      color: #cbd5e1;
    }
    .form-val {
      color: #38bdf8;
      font-weight: 600;
      font-family: monospace;
    }

    /* Bộ chỉnh số dạng ( - số + ) tiện dụng trên điện thoại */
    .stepper {
      display: flex;
      align-items: center;
      background: #0f172a;
      border: 1px solid var(--border);
      border-radius: 10px;
      overflow: hidden;
      height: 44px;
    }
    .step-btn {
      width: 54px;
      height: 100%;
      border: none;
      border-radius: 0;
      background: #273549;
      color: #38bdf8;
      font-size: 22px;
      font-weight: 700;
      cursor: pointer;
      padding: 0;
      flex-shrink: 0;
      user-select: none;
      -webkit-user-select: none;
      touch-action: manipulation;
    }
    .step-btn:hover { background: #334155; filter: none; }
    .step-btn:active { background: var(--primary); color: #ffffff; transform: none; }
    .step-mid {
      flex: 1;
      display: flex;
      align-items: center;
      justify-content: center;
      gap: 4px;
      padding: 0 8px;
    }
    .step-input {
      width: 84px;
      background: transparent;
      border: none;
      color: #f8fafc;
      font-size: 16px;
      font-weight: 700;
      font-family: monospace;
      text-align: center;
      outline: none;
      -moz-appearance: textfield;
    }
    .step-input::-webkit-inner-spin-button,
    .step-input::-webkit-outer-spin-button {
      -webkit-appearance: none;
      margin: 0;
    }
    .step-unit {
      font-size: 13px;
      color: var(--text-muted);
      font-weight: 600;
    }

    /* Thanh chọn nhanh dải màu cầu vồng (Hue) */
    #ws_hue {
      width: 100%;
      height: 12px;
      border-radius: 6px;
      outline: none;
      -webkit-appearance: none;
      background: linear-gradient(90deg, #ff0000, #ffff00, #00ff00, #00ffff, #0000ff, #ff00ff, #ff0000);
    }
    #ws_hue::-webkit-slider-thumb {
      -webkit-appearance: none;
      width: 24px;
      height: 24px;
      border-radius: 50%;
      background: #ffffff;
      cursor: pointer;
      box-shadow: 0 0 6px rgba(0, 0, 0, 0.55);
      border: 3px solid #38bdf8;
    }

    select {
      width: 100%;
      padding: 10px 12px;
      background: #0f172a;
      border: 1px solid var(--border);
      border-radius: 8px;
      color: white;
      font-size: 14px;
      outline: none;
    }
    select:focus { border-color: #38bdf8; }

    .switch-row {
      display: flex;
      justify-content: space-between;
      align-items: center;
      gap: 12px;
      background: #0f172a;
      border: 1px solid var(--border);
      border-radius: 8px;
      padding: 10px 12px;
      font-size: 13px;
      color: #cbd5e1;
    }
    .switch {
      position: relative;
      display: inline-block;
      width: 44px;
      height: 24px;
      flex-shrink: 0;
    }
    .switch input { opacity: 0; width: 0; height: 0; }
    .slider-sw {
      position: absolute;
      cursor: pointer;
      top: 0; left: 0; right: 0; bottom: 0;
      background-color: #334155;
      transition: .25s;
      border-radius: 24px;
    }
    .slider-sw:before {
      position: absolute;
      content: "";
      height: 18px;
      width: 18px;
      left: 3px;
      bottom: 3px;
      background-color: white;
      transition: .25s;
      border-radius: 50%;
    }
    .switch input:checked + .slider-sw { background-color: #10b981; }
    .switch input:checked + .slider-sw:before { transform: translateX(20px); }

    /* Hộp chọn màu LED viền gọn gàng (chỉ giữ chọn nhanh + dải màu Hue) */
    .color-box {
      background: #0f172a;
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 12px;
    }
    .color-preview-bar {
      display: flex;
      align-items: center;
      gap: 10px;
      margin-bottom: 12px;
    }
    .color-preview-chip {
      flex: 1;
      height: 36px;
      border-radius: 8px;
      border: 1px solid rgba(255,255,255,0.25);
      display: flex;
      align-items: center;
      justify-content: center;
      font-size: 12px;
      font-weight: 700;
      font-family: monospace;
      color: #0f172a;
    }
    input[type="color"] {
      width: 48px;
      height: 36px;
      border: 1px solid var(--border);
      border-radius: 8px;
      background: #1e293b;
      cursor: pointer;
      padding: 2px;
      flex-shrink: 0;
    }
    .swatch-grid {
      display: grid;
      grid-template-columns: repeat(6, 1fr);
      gap: 8px;
      margin-bottom: 12px;
    }
    .swatch {
      height: 30px;
      border-radius: 8px;
      border: 2px solid rgba(255,255,255,0.2);
      cursor: pointer;
      transition: transform 0.12s, border-color 0.12s;
    }
    .swatch:hover, .swatch:active { transform: scale(1.08); border-color: #fff; }
    .hue-head {
      display: flex;
      justify-content: space-between;
      font-size: 12px;
      color: var(--text-muted);
      margin-bottom: 6px;
    }

    .toast {
      position: fixed;
      bottom: 20px;
      left: 50%;
      transform: translateX(-50%) translateY(100px);
      background: rgba(16, 185, 129, 0.95);
      color: white;
      padding: 10px 20px;
      border-radius: 8px;
      font-size: 14px;
      font-weight: 500;
      box-shadow: 0 4px 12px rgba(0,0,0,0.3);
      transition: transform 0.3s ease;
      z-index: 1000;
      pointer-events: none;
    }
    .toast.show { transform: translateX(-50%) translateY(0); }
    .toast.error { background: var(--danger); }

    .reboot-overlay {
      display: none;
      position: fixed;
      top: 0; left: 0; right: 0; bottom: 0;
      background: rgba(15, 23, 42, 0.92);
      backdrop-filter: blur(5px);
      z-index: 2000;
      align-items: center;
      justify-content: center;
      padding: 20px;
    }
    .reboot-overlay.active { display: flex; }
    .reboot-box {
      background: var(--card-bg);
      border: 1px solid var(--border);
      border-radius: 16px;
      padding: 28px 24px;
      text-align: center;
      max-width: 380px;
      width: 100%;
      box-shadow: 0 10px 25px rgba(0, 0, 0, 0.5);
    }
    .spinner {
      width: 48px;
      height: 48px;
      border: 4px solid rgba(56, 189, 248, 0.2);
      border-top-color: #38bdf8;
      border-radius: 50%;
      animation: spin 1s linear infinite;
      margin: 0 auto 16px;
    }
    @keyframes spin { to { transform: rotate(360deg); } }
    .reboot-box h3 { font-size: 17px; color: #38bdf8; margin-bottom: 8px; }
    .reboot-box p { font-size: 13px; color: var(--text-muted); margin-bottom: 18px; line-height: 1.5; }
    .countdown-circle {
      display: inline-block;
      font-size: 24px;
      font-weight: 700;
      color: #10b981;
      background: #0f172a;
      border: 2px solid #10b981;
      width: 56px;
      height: 56px;
      line-height: 52px;
      border-radius: 50%;
      margin: 0 auto;
    }

    footer {
      text-align: center;
      font-size: 12px;
      color: var(--text-muted);
      margin-top: 16px;
      padding-bottom: 12px;
      line-height: 1.6;
    }
  </style>
</head>
<body>
  <div class="container">
    <header>
      <h1>LED CẦU THANG THÔNG MINH</h1>
    </header>

    <!-- Thẻ 1: Nút Test mô phỏng các kịch bản -->
    <div class="card">
      <div class="card-title"><span>🧪 Test Cảm Biến</span></div>
      <div class="btn-group">
        <button type="button" class="btn btn-primary" onclick="triggerTest('up')">⬆ Đi từ dưới lên</button>
        <button type="button" class="btn btn-primary" onclick="triggerTest('down')">⬇ Đi từ trên xuống</button>
        <button type="button" class="btn btn-warning" onclick="triggerTest('both')">↕ Cả 2 cùng đi</button>
        <button type="button" class="btn btn-danger" onclick="triggerTest('off')">⏹ Tắt hết</button>
      </div>
    </div>

    <form id="config-form" onsubmit="saveConfig(event, false)">

      <!-- Thẻ 2: Điều khiển độ sáng & chuyển bậc mượt PWM chân OE -->
      <div class="card">
        <div class="card-title">
          <span>☀ Độ Sáng &amp; Chuyển Bậc Mượt (PWM OE)</span>
          <span class="live-badge">Chỉnh trực tiếp</span>
        </div>

        <div class="form-group">
          <div class="form-label">
            <span>Độ sáng LED bậc cầu thang (5 - 100%):</span>
          </div>
          <div class="stepper">
            <button type="button" class="step-btn" data-id="step_brightness" data-dir="-1">−</button>
            <div class="step-mid">
              <input type="number" class="step-input" id="step_brightness" name="step_brightness" min="5" max="100" step="5" value="100" data-live="1">
              <span class="step-unit">%</span>
            </div>
            <button type="button" class="step-btn" data-id="step_brightness" data-dir="1">+</button>
          </div>
        </div>

        <div class="form-group">
          <div class="switch-row">
            <span>Sáng dần yếu → mạnh &amp; Tắt dần mạnh → yếu mỗi bậc (128 mức mượt)</span>
            <label class="switch">
              <input type="checkbox" id="oe_fade" checked onchange="updateFadeField(); sendLiveUpdate();">
              <span class="slider-sw"></span>
            </label>
          </div>
        </div>

        <div class="form-group" id="group-fade_time">
          <div class="form-label">
            <span>Độ mềm mại sáng/tắt từng bậc (100 - 1500 ms):</span>
          </div>
          <div class="stepper">
            <button type="button" class="step-btn" data-id="fade_time" data-dir="-1">−</button>
            <div class="step-mid">
              <input type="number" class="step-input" id="fade_time" name="fade_time" min="100" max="1500" step="50" value="500" data-live="1">
              <span class="step-unit">ms</span>
            </div>
            <button type="button" class="step-btn" data-id="fade_time" data-dir="1">+</button>
          </div>
        </div>
      </div>

      <!-- Thẻ 3: Cấu hình chế độ & thông số bậc cầu thang -->
      <div class="card">
        <div class="card-title"><span>⚙ Hiệu Ứng &amp; Thông Số Bậc Cầu Thang</span></div>

        <div class="form-group">
          <label class="form-label">Chế độ hoạt động</label>
          <select id="mode" name="mode" onchange="updateVisibleFields(); sendLiveUpdate();">
            <option value="1">1. Cảm biến thông minh (Tự động)</option>
            <option value="2">2. Bật toàn bộ LED (Kiểm tra đèn)</option>
            <option value="3">3. Xếp hình từ dưới lên</option>
            <option value="4">4. Xếp hình từ trên xuống</option>
            <option value="5">5. Sao Băng từ dưới lên</option>
            <option value="6">6. Sao Băng từ trên xuống</option>
            <option value="7">7. Chớp nháy / Nhịp dịu đồng bộ</option>
            <option value="8">8. Sáng, tắt so le chẵn lẻ</option>
            <option value="9">9. Tắt toàn bộ LED</option>
            <option value="10">10. Hô hấp / Tăng giảm sáng mượt (PWM OE)</option>
            <option value="11">11. Hai đầu chạy vào giữa &amp; tỏa ra</option>
            <option value="12">12. Sóng LED chạy đuổi liên tục</option>
            <option value="13">13. Lấp lánh ngẫu nhiên</option>
            <option value="14">14. Vệt sáng dội qua lại lên - xuống</option>
            <option value="15">15. Chạy toàn bộ các chế độ (Auto Demo)</option>
          </select>
        </div>

        <div id="settings-group">
          <div class="form-group" id="group-number_step">
            <div class="form-label">
              <span>Số bậc cầu thang (1 - 27 bậc):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="number_step" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="number_step" name="number_step" min="1" max="27" step="1" value="25" data-live="0">
                <span class="step-unit">bậc</span>
              </div>
              <button type="button" class="step-btn" data-id="number_step" data-dir="1">+</button>
            </div>
          </div>

          <div class="form-group" id="group-meteor_leds" style="display: none;">
            <div class="form-label">
              <span>Độ dài vệt sáng / sóng LED (1 - 15 LED):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="meteor_leds" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="meteor_leds" name="meteor_leds" min="1" max="15" step="1" value="5" data-live="1">
                <span class="step-unit">LED</span>
              </div>
              <button type="button" class="step-btn" data-id="meteor_leds" data-dir="1">+</button>
            </div>
          </div>

          <div class="form-group" id="group-t0">
            <div class="form-label">
              <span>Thời gian sáng mượt từng bậc / Tốc độ t0 (20 - 1000 ms):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="t0" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="t0" name="t0" min="20" max="1000" step="10" value="180" data-live="1">
                <span class="step-unit">ms</span>
              </div>
              <button type="button" class="step-btn" data-id="t0" data-dir="1">+</button>
            </div>
          </div>

          <div class="form-group" id="group-t1">
            <div class="form-label">
              <span>Thời gian tắt mượt từng bậc t1 (20 - 1000 ms):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="t1" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="t1" name="t1" min="20" max="1000" step="10" value="180" data-live="1">
                <span class="step-unit">ms</span>
              </div>
              <button type="button" class="step-btn" data-id="t1" data-dir="1">+</button>
            </div>
          </div>

          <div class="form-group" id="group-t2">
            <div class="form-label">
              <span>Thời gian sáng sau khi rời cầu thang t2 (0.5 - 30.0 s):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="t2_sec" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="t2_sec" min="0.5" max="30.0" step="0.5" value="5.0" data-dec="1" data-live="0">
                <span class="step-unit">giây</span>
              </div>
              <button type="button" class="step-btn" data-id="t2_sec" data-dir="1">+</button>
            </div>
          </div>
        </div>

        <div id="mode-notice" style="display: none; padding: 12px 14px; background: rgba(56, 189, 248, 0.1); border: 1px solid rgba(56, 189, 248, 0.25); border-radius: 8px; margin-bottom: 6px; font-size: 13px; color: #93c5fd; line-height: 1.5; text-align: center;"></div>
      </div>

      <!-- Thẻ 4: Cấu hình LED chạy viền -->
      <div class="card">
        <div class="card-title">
          <span>🌈 Cấu Hình LED Chạy Viền</span>
          <span class="live-badge">Chỉnh màu trực tiếp</span>
        </div>

        <div id="ws-top-settings" style="margin-bottom: 15px;">
          <div class="form-group">
            <label class="form-label">Loại chip LED / Thứ tự màu</label>
            <select id="ws_color_order" name="ws_color_order" onchange="sendLiveUpdate()">
              <option value="0">GRB — WS2812B / SK6812 / WS2813 / WS2815</option>
              <option value="1">RGB — WS2811 / UCS1903 / SM16703</option>
              <option value="2">BRG — Dây LED 12V WS2811 (hệ BRG)</option>
              <option value="3">RBG — Biến thể RBG khác</option>
            </select>
          </div>

          <div class="form-group">
            <div class="form-label">
              <span>Số mắt LED chạy viền (1 - 300 LED):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="ws_num_leds" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="ws_num_leds" name="ws_num_leds" min="1" max="300" step="1" value="60" data-live="1">
                <span class="step-unit">LED</span>
              </div>
              <button type="button" class="step-btn" data-id="ws_num_leds" data-dir="1">+</button>
            </div>
          </div>

          <div class="form-group">
            <div class="form-label">
              <span>Độ sáng LED chạy viền (0 - 100%):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="ws_brightness_pct" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="ws_brightness_pct" min="0" max="100" step="5" value="78" data-live="1">
                <span class="step-unit">%</span>
              </div>
              <button type="button" class="step-btn" data-id="ws_brightness_pct" data-dir="1">+</button>
            </div>
          </div>

          <div class="form-group" id="group-ws_speed">
            <div class="form-label">
              <span>Tốc độ hiệu ứng viền (10 - 100):</span>
            </div>
            <div class="stepper">
              <button type="button" class="step-btn" data-id="ws_speed" data-dir="-1">−</button>
              <div class="step-mid">
                <input type="number" class="step-input" id="ws_speed" name="ws_speed" min="10" max="100" step="5" value="50" data-live="1">
                <span class="step-unit">mức</span>
              </div>
              <button type="button" class="step-btn" data-id="ws_speed" data-dir="1">+</button>
            </div>
          </div>
        </div>

        <div class="form-group">
          <label class="form-label">Hiệu ứng LED chạy viền</label>
          <select id="ws_mode" name="ws_mode" onchange="updateWsFields(); sendLiveUpdate();">
            <option value="0">0. Tắt LED chạy viền</option>
            <option value="1">1. Đồng bộ cầu thang (Màu tùy chọn - chạy mượt)</option>
            <option value="2">2. Đồng bộ cầu thang (Cầu vồng - chạy mượt)</option>
            <option value="3">3. Sáng tĩnh 1 màu tùy chọn</option>
            <option value="4">4. Thở dịu dàng theo màu tùy chọn</option>
            <option value="5">5. Sao băng chạy viền (Màu tùy chọn)</option>
            <option value="6">6. Sao băng cầu vồng RGB chạy viền</option>
            <option value="7">7. Sóng màu chạy đuổi (Màu tùy chọn)</option>
            <option value="8">8. Hai đầu gặp nhau &amp; tỏa ra (Màu tùy chọn)</option>
            <option value="9">9. Lấp lánh sao đêm (Màu tùy chọn)</option>
            <option value="10">10. Chạy viền cầu vồng liên tục</option>
            <option value="11">11. Lửa ấm / Hoàng hôn chảy viền</option>
            <option value="12">12. Tự động chuyển tuần hoàn các hiệu ứng viền</option>
          </select>
        </div>

        <!-- Bộ chọn màu sắc LED viền (chỉ giữ chọn nhanh + thanh dải màu Hue) -->
        <div class="form-group" id="group-ws_color">
          <div class="form-label">
            <span>🎨 Chọn màu sắc LED chạy viền:</span>
            <span class="form-val" id="val-ws_color">#FFB432</span>
          </div>
          <div class="color-box">
            <div class="color-preview-bar">
              <div class="color-preview-chip" id="ws-color-preview" style="background:#ffb432;">#FFB432</div>
              <input type="color" id="ws_color" value="#ffb432" title="Chọn màu" oninput="onColorInputChange()">
            </div>

            <!-- 12 màu chọn nhanh 1 chạm -->
            <div class="swatch-grid">
              <div class="swatch" style="background:#ffb432" title="Vàng ấm" onclick="setRgbColor(255,180,50)"></div>
              <div class="swatch" style="background:#ffe4b5" title="Trắng ấm" onclick="setRgbColor(255,228,181)"></div>
              <div class="swatch" style="background:#ffffff" title="Trắng tinh" onclick="setRgbColor(255,255,255)"></div>
              <div class="swatch" style="background:#ef4444" title="Đỏ" onclick="setRgbColor(255,20,20)"></div>
              <div class="swatch" style="background:#f97316" title="Cam" onclick="setRgbColor(255,100,0)"></div>
              <div class="swatch" style="background:#facc15" title="Vàng tươi" onclick="setRgbColor(255,220,0)"></div>
              <div class="swatch" style="background:#22c55e" title="Xanh lá" onclick="setRgbColor(0,235,60)"></div>
              <div class="swatch" style="background:#14b8a6" title="Xanh ngọc" onclick="setRgbColor(0,220,180)"></div>
              <div class="swatch" style="background:#38bdf8" title="Xanh băng" onclick="setRgbColor(30,190,255)"></div>
              <div class="swatch" style="background:#2563eb" title="Xanh dương" onclick="setRgbColor(20,80,255)"></div>
              <div class="swatch" style="background:#a855f7" title="Tím" onclick="setRgbColor(180,40,255)"></div>
              <div class="swatch" style="background:#ec4899" title="Hồng" onclick="setRgbColor(255,30,150)"></div>
            </div>

            <!-- Thanh chọn nhanh dải màu (Hue 0..360) -->
            <div>
              <div class="hue-head">
                <span>Thanh chọn nhanh dải màu:</span>
                <span id="val-ws_hue" style="color:#38bdf8;font-family:monospace;">38°</span>
              </div>
              <input type="range" id="ws_hue" min="0" max="360" value="38" oninput="onHueSlide()">
            </div>
          </div>
        </div>
      </div>

      <!-- Nút Lưu cấu hình -->
      <div class="card">
        <button type="submit" id="btn-save-now" class="btn btn-success" style="width: 100%; padding: 14px; font-size: 14px; font-weight: 700; letter-spacing: 0.4px; margin-bottom: 10px;">
          💾 LƯU CẤU HÌNH VÀO BỘ NHỚ
        </button>
        <button type="button" id="btn-save-reboot" class="btn btn-outline" onclick="saveConfig(event, true)" style="width: 100%; padding: 11px; font-size: 13px;">
          🔄 Lưu cấu hình &amp; Khởi động lại thiết bị
        </button>
      </div>

    </form>

    <footer>
      <div id="ram-status" style="color:#34d399;font-family:monospace;font-size:11px;margin-bottom:4px;">RAM: đang tải...</div>
      <div>Hệ thống điều khiển LED cầu thang make by congchuc289@gmail.com</div>
    </footer>
  </div>

  <div id="toast" class="toast">Cấu hình thành công!</div>

  <div id="reboot-modal" class="reboot-overlay">
    <div class="reboot-box">
      <div class="spinner"></div>
      <h3>Đang lưu &amp; Khởi động lại</h3>
      <p>Cấu hình đã được lưu thành công!<br>Thiết bị đang khởi động lại để áp dụng cài đặt mới.</p>
      <div class="countdown-circle" id="countdown-val">5</div>
    </div>
  </div>

  <script>
    let liveTimer = null;
    let liveInFlight = false;
    let liveDirty = false;
    let curWsR = 255, curWsG = 180, curWsB = 50;

    function showToast(msg, isError = false) {
      const t = document.getElementById('toast');
      t.innerText = msg;
      t.className = 'toast show' + (isError ? ' error' : '');
      setTimeout(() => { t.className = 'toast'; }, 2400);
    }

    function clampStepInput(el) {
      const min = parseFloat(el.min);
      const max = parseFloat(el.max);
      const dec = parseInt(el.dataset.dec || '0');
      let v = parseFloat(el.value);
      if (isNaN(v)) v = min;
      if (v < min) v = min;
      if (v > max) v = max;
      el.value = dec > 0 ? v.toFixed(dec) : String(Math.round(v));
      return parseFloat(el.value);
    }

    function adjustStepper(id, dir) {
      const el = document.getElementById(id);
      if (!el) return;
      const min = parseFloat(el.min);
      const max = parseFloat(el.max);
      const step = parseFloat(el.step) || 1;
      const dec = parseInt(el.dataset.dec || '0');
      let v = parseFloat(el.value);
      if (isNaN(v)) v = min;
      v = Math.min(max, Math.max(min, v + dir * step));
      el.value = dec > 0 ? v.toFixed(dec) : String(Math.round(v));
      if (el.dataset.live === '1') sendLiveUpdate();
    }

    // Gắn sự kiện bấm & nhấn giữ (auto-repeat) cho toàn bộ nút ( - số + )
    function initSteppers() {
      let holdTimeout = null;
      let holdInterval = null;
      const stopHold = () => {
        if (holdTimeout) { clearTimeout(holdTimeout); holdTimeout = null; }
        if (holdInterval) { clearInterval(holdInterval); holdInterval = null; }
      };

      document.querySelectorAll('.step-btn').forEach(btn => {
        const id = btn.dataset.id;
        const dir = parseInt(btn.dataset.dir);
        const startHold = (e) => {
          e.preventDefault();
          stopHold();
          adjustStepper(id, dir);
          holdTimeout = setTimeout(() => {
            holdInterval = setInterval(() => adjustStepper(id, dir), 85);
          }, 360);
        };
        btn.addEventListener('pointerdown', startHold);
        btn.addEventListener('pointerup', stopHold);
        btn.addEventListener('pointerleave', stopHold);
        btn.addEventListener('pointercancel', stopHold);
      });

      document.querySelectorAll('.step-input').forEach(inp => {
        inp.addEventListener('change', () => {
          clampStepInput(inp);
          if (inp.dataset.live === '1') sendLiveUpdate();
        });
      });
    }

    function rgbToHex(r, g, b) {
      return '#' + [r, g, b].map(x => Math.max(0, Math.min(255, parseInt(x) || 0)).toString(16).padStart(2, '0')).join('');
    }

    function hexToRgb(hex) {
      const m = /^#?([a-f\d]{2})([a-f\d]{2})([a-f\d]{2})$/i.exec(hex);
      return m ? { r: parseInt(m[1], 16), g: parseInt(m[2], 16), b: parseInt(m[3], 16) } : { r: 255, g: 180, b: 50 };
    }

    function hslToRgb(h) {
      const s = 1, l = 0.5;
      const c = (1 - Math.abs(2 * l - 1)) * s;
      const x = c * (1 - Math.abs((h / 60) % 2 - 1));
      const m = l - c / 2;
      let r = 0, g = 0, b = 0;
      if (h < 60) { r = c; g = x; }
      else if (h < 120) { r = x; g = c; }
      else if (h < 180) { g = c; b = x; }
      else if (h < 240) { g = x; b = c; }
      else if (h < 300) { r = x; b = c; }
      else { r = c; b = x; }
      return {
        r: Math.round((r + m) * 255),
        g: Math.round((g + m) * 255),
        b: Math.round((b + m) * 255)
      };
    }

    function rgbToHue(r, g, b) {
      r /= 255; g /= 255; b /= 255;
      const mx = Math.max(r, g, b), mn = Math.min(r, g, b), d = mx - mn;
      if (d === 0) return 0;
      let h = 0;
      if (mx === r) h = ((g - b) / d) % 6;
      else if (mx === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h = Math.round(h * 60);
      return h < 0 ? h + 360 : h;
    }

    function syncColorUI(r, g, b, skipHue) {
      curWsR = Math.max(0, Math.min(255, parseInt(r) || 0));
      curWsG = Math.max(0, Math.min(255, parseInt(g) || 0));
      curWsB = Math.max(0, Math.min(255, parseInt(b) || 0));
      const hex = rgbToHex(curWsR, curWsG, curWsB);
      document.getElementById('ws_color').value = hex;
      document.getElementById('val-ws_color').innerText = hex.toUpperCase();

      const preview = document.getElementById('ws-color-preview');
      preview.style.background = `rgb(${curWsR},${curWsG},${curWsB})`;
      preview.innerText = hex.toUpperCase();
      const luma = 0.299 * curWsR + 0.587 * curWsG + 0.114 * curWsB;
      preview.style.color = luma > 135 ? '#0f172a' : '#f8fafc';
      preview.style.textShadow = luma > 135 ? 'none' : '0 1px 2px rgba(0,0,0,0.8)';

      if (!skipHue) {
        const hue = rgbToHue(curWsR, curWsG, curWsB);
        document.getElementById('ws_hue').value = hue;
        document.getElementById('val-ws_hue').innerText = hue + '°';
      }
    }

    function setRgbColor(r, g, b) {
      syncColorUI(r, g, b, false);
      sendLiveUpdate();
    }

    function onColorInputChange() {
      const rgb = hexToRgb(document.getElementById('ws_color').value);
      syncColorUI(rgb.r, rgb.g, rgb.b, false);
      sendLiveUpdate();
    }

    function onHueSlide() {
      const h = parseInt(document.getElementById('ws_hue').value);
      document.getElementById('val-ws_hue').innerText = h + '°';
      const rgb = hslToRgb(h);
      syncColorUI(rgb.r, rgb.g, rgb.b, true);
      sendLiveUpdate();
    }

    function updateVisibleFields() {
      const mode = parseInt(document.getElementById('mode').value);
      const settingsGroup = document.getElementById('settings-group');
      const meteorGroup = document.getElementById('group-meteor_leds');
      const notice = document.getElementById('mode-notice');

      if (mode === 2) {
        settingsGroup.style.display = 'none';
        notice.style.display = 'block';
        notice.innerHTML = '💡 <strong>Chế độ Kiểm tra LED:</strong> Toàn bộ các bậc LED luôn sáng. Bạn có thể bấm nút <strong>− / +</strong> ở mục <strong>Độ sáng LED bậc cầu thang</strong> phía trên để kiểm tra băm xung PWM.';
      } else if (mode === 9) {
        settingsGroup.style.display = 'none';
        notice.style.display = 'block';
        notice.innerHTML = '🌑 <strong>Chế độ Tắt toàn bộ LED:</strong> Cả LED bậc cầu thang và LED chạy viền đều tắt.';
      } else {
        settingsGroup.style.display = 'block';
        notice.style.display = 'none';
        if (mode === 5 || mode === 6 || mode === 12 || mode === 14) {
          meteorGroup.style.display = 'block';
        } else {
          meteorGroup.style.display = 'none';
        }
      }
    }

    function updateFadeField() {
      document.getElementById('group-fade_time').style.display =
        document.getElementById('oe_fade').checked ? 'block' : 'none';
    }

    function updateWsFields() {
      const wm = parseInt(document.getElementById('ws_mode').value);
      const show = (wm !== 0);
      document.getElementById('ws-top-settings').style.display = show ? 'block' : 'none';
      document.getElementById('group-ws_color').style.display = show ? 'block' : 'none';
      document.getElementById('group-ws_speed').style.display = (wm >= 4) ? 'block' : 'none';
    }

    function collectPayload(rebootFlag) {
      const t2Sec = clampStepInput(document.getElementById('t2_sec'));
      const wsBrightPct = clampStepInput(document.getElementById('ws_brightness_pct'));
      return {
        mode: parseInt(document.getElementById('mode').value),
        number_step: Math.round(clampStepInput(document.getElementById('number_step'))),
        meteor_leds: Math.round(clampStepInput(document.getElementById('meteor_leds'))),
        t0: Math.round(clampStepInput(document.getElementById('t0'))),
        t1: Math.round(clampStepInput(document.getElementById('t1'))),
        t2: Math.round(t2Sec * 1000),
        step_brightness: Math.round(clampStepInput(document.getElementById('step_brightness'))),
        oe_fade: document.getElementById('oe_fade').checked ? 1 : 0,
        fade_time: Math.round(clampStepInput(document.getElementById('fade_time'))),
        ws_mode: parseInt(document.getElementById('ws_mode').value),
        ws_num_leds: Math.round(clampStepInput(document.getElementById('ws_num_leds'))),
        ws_color_order: parseInt(document.getElementById('ws_color_order').value),
        ws_brightness: Math.round((wsBrightPct * 255) / 100),
        ws_speed: Math.round(clampStepInput(document.getElementById('ws_speed'))),
        ws_r: curWsR,
        ws_g: curWsG,
        ws_b: curWsB,
        reboot: rebootFlag ? 1 : 0
      };
    }

    // Đảm bảo tối đa chỉ 1 kết nối HTTP /api/live đang mở tới ESP8266 -> Tránh nghẽn socket & tràn RAM
    function flushLiveUpdate() {
      if (liveInFlight) {
        liveDirty = true;
        return;
      }
      liveInFlight = true;
      liveDirty = false;
      fetch('/api/live', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(collectPayload(false))
      })
      .catch(() => {})
      .finally(() => {
        liveInFlight = false;
        if (liveDirty) {
          liveDirty = false;
          setTimeout(flushLiveUpdate, 60);
        }
      });
    }

    function sendLiveUpdate() {
      if (liveTimer) clearTimeout(liveTimer);
      liveTimer = setTimeout(flushLiveUpdate, 120);
    }

    function loadConfig() {
      fetch('/api/config')
        .then(r => r.json())
        .then(cfg => {
          document.getElementById('mode').value = cfg.mode || 1;
          document.getElementById('number_step').value = cfg.number_step || 25;
          document.getElementById('meteor_leds').value = cfg.meteor_leds || 5;
          document.getElementById('t0').value = cfg.t0 || cfg.t0_step_on || 180;
          document.getElementById('t1').value = cfg.t1 || cfg.t0_step_off || 180;
          const t2Ms = cfg.t2 || cfg.t1_hold || 5000;
          document.getElementById('t2_sec').value = (t2Ms / 1000).toFixed(1);

          document.getElementById('step_brightness').value = (cfg.step_brightness !== undefined) ? cfg.step_brightness : 100;
          document.getElementById('oe_fade').checked = (cfg.oe_fade === undefined) ? true : (cfg.oe_fade == 1);
          document.getElementById('fade_time').value = cfg.fade_time || 500;

          document.getElementById('ws_mode').value = (cfg.ws_mode !== undefined) ? cfg.ws_mode : 1;
          document.getElementById('ws_num_leds').value = cfg.ws_num_leds || 60;
          document.getElementById('ws_color_order').value = (cfg.ws_color_order !== undefined) ? cfg.ws_color_order : 0;
          const wsB = (cfg.ws_brightness !== undefined) ? cfg.ws_brightness : 200;
          document.getElementById('ws_brightness_pct').value = Math.round((wsB / 255) * 100);
          document.getElementById('ws_speed').value = cfg.ws_speed || 50;

          syncColorUI(
            (cfg.ws_r !== undefined) ? cfg.ws_r : 255,
            (cfg.ws_g !== undefined) ? cfg.ws_g : 180,
            (cfg.ws_b !== undefined) ? cfg.ws_b : 50,
            false
          );

          updateFadeField();
          updateVisibleFields();
          updateWsFields();
          const ramEl = document.getElementById('ram-status');
          if (ramEl && cfg.free_heap !== undefined) {
            const kb = (cfg.free_heap / 1024).toFixed(1);
            ramEl.innerText = `RAM trống: ${kb} KB (${cfg.free_heap} B) | Phân mảnh: ${cfg.heap_frag || 0}%`;
          }
        })
        .catch(err => console.error("Lỗi tải config:", err));
    }

    function startRebootCountdown(seconds) {
      const modal = document.getElementById('reboot-modal');
      const countEl = document.getElementById('countdown-val');
      modal.classList.add('active');
      let remain = seconds;
      countEl.innerText = remain;

      const timer = setInterval(() => {
        remain--;
        if (remain > 0) {
          countEl.innerText = remain;
        } else {
          clearInterval(timer);
          countEl.innerText = "...";
          window.location.reload();
        }
      }, 1000);
    }

    function saveConfig(e, withReboot) {
      if (e) e.preventDefault();
      const saveBtn = document.getElementById('btn-save-now');
      saveBtn.disabled = true;

      fetch('/api/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(collectPayload(withReboot))
      })
      .then(r => r.json())
      .then(res => {
        if (res.success) {
          if (withReboot) {
            startRebootCountdown(5);
          } else {
            showToast("✅ Đã lưu cấu hình vào bộ nhớ thành công!");
            saveBtn.disabled = false;
          }
        } else {
          showToast("Lỗi khi lưu cấu hình!", true);
          saveBtn.disabled = false;
        }
      })
      .catch(() => {
        if (withReboot) {
          startRebootCountdown(5);
        } else {
          showToast("Không kết nối được tới ESP!", true);
          saveBtn.disabled = false;
        }
      });
    }

    function triggerTest(action) {
      fetch('/api/trigger', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: action })
      }).then(r => r.json()).then(() => {
        showToast("Đã kích hoạt lệnh test: " + action);
      }).catch(() => {});
    }

    initSteppers();
    loadConfig();
  </script>
</body>
</html>
)rawliteral";

#endif // _WEBPAGE_H
