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
    header p { font-size: 12px; color: var(--text-muted); }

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
    input[type="range"] {
      width: 100%;
      height: 6px;
      background: #334155;
      border-radius: 3px;
      outline: none;
      -webkit-appearance: none;
    }
    input[type="range"]::-webkit-slider-thumb {
      -webkit-appearance: none;
      width: 22px;
      height: 22px;
      border-radius: 50%;
      background: #38bdf8;
      cursor: pointer;
      box-shadow: 0 0 6px rgba(56, 189, 248, 0.5);
      border: 2px solid #f8fafc;
    }
    #ws_hue {
      height: 10px;
      border-radius: 6px;
      background: linear-gradient(90deg, #ff0000, #ffff00, #00ff00, #00ffff, #0000ff, #ff00ff, #ff0000);
    }
    #ws_r_sl { background: linear-gradient(90deg, #1e293b, #ef4444); }
    #ws_g_sl { background: linear-gradient(90deg, #1e293b, #22c55e); }
    #ws_b_sl { background: linear-gradient(90deg, #1e293b, #3b82f6); }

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

    /* Hộp chỉnh màu sắc LED viền trực quan (tương thích 100% Captive Portal iOS/Android) */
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
      text-shadow: 0 1px 2px rgba(255,255,255,0.65);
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
    .rgb-grid {
      display: grid;
      grid-template-columns: 1fr;
      gap: 8px;
      margin-top: 10px;
    }
    .rgb-item-head {
      display: flex;
      justify-content: space-between;
      font-size: 12px;
      color: var(--text-muted);
      margin-bottom: 4px;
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
            <span>Độ sáng LED bậc cầu thang (Chân OE):</span>
            <span class="form-val" id="val-step_brightness">100 %</span>
          </div>
          <input type="range" id="step_brightness" name="step_brightness" min="5" max="100" step="1" value="100"
                 oninput="updateRangeVal('step_brightness', ' %'); sendLiveUpdate();">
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
            <span>Độ mềm mại sáng/tắt từng bậc (Fade):</span>
            <span class="form-val" id="val-fade_time">500 ms</span>
          </div>
          <input type="range" id="fade_time" name="fade_time" min="100" max="1500" step="50" value="500"
                 oninput="updateRangeVal('fade_time', ' ms'); sendLiveUpdate();">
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
              <span>Số bậc cầu thang (tối đa 27 bậc):</span>
              <span class="form-val" id="val-number_step">25</span>
            </div>
            <input type="range" id="number_step" name="number_step" min="1" max="27" value="25" oninput="updateRangeVal('number_step', '')">
          </div>

          <div class="form-group" id="group-meteor_leds" style="display: none;">
            <div class="form-label">
              <span>Độ dài vệt sáng / sóng LED:</span>
              <span class="form-val" id="val-meteor_leds">5 LED</span>
            </div>
            <input type="range" id="meteor_leds" name="meteor_leds" min="1" max="15" value="5" oninput="updateRangeVal('meteor_leds', ' LED'); sendLiveUpdate();">
          </div>

          <div class="form-group" id="group-t0">
            <div class="form-label">
              <span>Thời gian sáng mượt từng bậc / Tốc độ (t0):</span>
              <span class="form-val" id="val-t0">180 ms</span>
            </div>
            <input type="range" id="t0" name="t0" min="20" max="1000" step="10" value="180" oninput="updateRangeVal('t0', ' ms'); sendLiveUpdate();">
          </div>

          <div class="form-group" id="group-t1">
            <div class="form-label">
              <span>Thời gian tắt mượt từng bậc (t1):</span>
              <span class="form-val" id="val-t1">180 ms</span>
            </div>
            <input type="range" id="t1" name="t1" min="20" max="1000" step="10" value="180" oninput="updateRangeVal('t1', ' ms'); sendLiveUpdate();">
          </div>

          <div class="form-group" id="group-t2">
            <div class="form-label">
              <span>Thời gian sáng sau khi rời cầu thang (t2):</span>
              <span class="form-val" id="val-t2">5.0 s</span>
            </div>
            <input type="range" id="t2" name="t2" min="500" max="30000" step="500" value="5000" oninput="updateHoldVal()">
          </div>
        </div>

        <div id="mode-notice" style="display: none; padding: 12px 14px; background: rgba(56, 189, 248, 0.1); border: 1px solid rgba(56, 189, 248, 0.25); border-radius: 8px; margin-bottom: 6px; font-size: 13px; color: #93c5fd; line-height: 1.5; text-align: center;"></div>
      </div>

      <!-- Thẻ 4: Cấu hình LED chạy viền WS2812B / tương tự -->
      <div class="card">
        <div class="card-title">
          <span>🌈 LED Chạy Viền (WS2812B / 3 Dây)</span>
          <span class="live-badge">Chỉnh màu trực tiếp</span>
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

        <div id="ws-settings-group">
          <!-- Bộ chọn màu sắc LED viền WS2812B -->
          <div class="form-group" id="group-ws_color">
            <div class="form-label">
              <span>🎨 Chỉnh màu sắc LED viền WS2812B:</span>
              <span class="form-val" id="val-ws_color">#FFB432</span>
            </div>
            <div class="color-box">
              <div class="color-preview-bar">
                <div class="color-preview-chip" id="ws-color-preview" style="background:#ffb432;">RGB(255, 180, 50)</div>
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

              <!-- Thanh kéo dải màu cầu vồng (Hue 0..360) -->
              <div style="margin-bottom: 10px;">
                <div class="rgb-item-head">
                  <span>Thanh chọn nhanh theo dải màu (Hue):</span>
                  <span id="val-ws_hue" style="color:#38bdf8;font-family:monospace;">38°</span>
                </div>
                <input type="range" id="ws_hue" min="0" max="360" value="38" oninput="onHueSlide()">
              </div>

              <!-- 3 thanh trượt R / G / B chi tiết -->
              <div class="rgb-grid">
                <div>
                  <div class="rgb-item-head"><span>Đỏ (Red):</span><span id="val-ws_r" style="color:#f87171;font-family:monospace;">255</span></div>
                  <input type="range" id="ws_r_sl" min="0" max="255" value="255" oninput="onRgbSliderChange()">
                </div>
                <div>
                  <div class="rgb-item-head"><span>Xanh lá (Green):</span><span id="val-ws_g" style="color:#4ade80;font-family:monospace;">180</span></div>
                  <input type="range" id="ws_g_sl" min="0" max="255" value="180" oninput="onRgbSliderChange()">
                </div>
                <div>
                  <div class="rgb-item-head"><span>Xanh dương (Blue):</span><span id="val-ws_b" style="color:#60a5fa;font-family:monospace;">50</span></div>
                  <input type="range" id="ws_b_sl" min="0" max="255" value="50" oninput="onRgbSliderChange()">
                </div>
              </div>
            </div>
          </div>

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
              <span class="form-val" id="val-ws_num_leds">60 LED</span>
            </div>
            <input type="range" id="ws_num_leds" name="ws_num_leds" min="1" max="300" step="1" value="60"
                   oninput="updateRangeVal('ws_num_leds', ' LED'); sendLiveUpdate();">
          </div>

          <div class="form-group">
            <div class="form-label">
              <span>Độ sáng LED chạy viền:</span>
              <span class="form-val" id="val-ws_brightness">78 %</span>
            </div>
            <input type="range" id="ws_brightness" name="ws_brightness" min="0" max="255" step="1" value="200"
                   oninput="updateWsBrightVal(); sendLiveUpdate();">
          </div>

          <div class="form-group" id="group-ws_speed">
            <div class="form-label">
              <span>Tốc độ hiệu ứng viền:</span>
              <span class="form-val" id="val-ws_speed">50</span>
            </div>
            <input type="range" id="ws_speed" name="ws_speed" min="10" max="100" step="5" value="50"
                   oninput="updateRangeVal('ws_speed', ''); sendLiveUpdate();">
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

    function showToast(msg, isError = false) {
      const t = document.getElementById('toast');
      t.innerText = msg;
      t.className = 'toast show' + (isError ? ' error' : '');
      setTimeout(() => { t.className = 'toast'; }, 2400);
    }

    function updateRangeVal(id, suffix) {
      document.getElementById('val-' + id).innerText = document.getElementById(id).value + suffix;
    }

    function updateHoldVal() {
      const ms = parseInt(document.getElementById('t2').value);
      document.getElementById('val-t2').innerText = (ms / 1000).toFixed(1) + ' s';
    }

    function updateWsBrightVal() {
      const v = parseInt(document.getElementById('ws_brightness').value);
      document.getElementById('val-ws_brightness').innerText = Math.round((v / 255) * 100) + ' %';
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
      r = Math.max(0, Math.min(255, parseInt(r) || 0));
      g = Math.max(0, Math.min(255, parseInt(g) || 0));
      b = Math.max(0, Math.min(255, parseInt(b) || 0));
      const hex = rgbToHex(r, g, b);
      document.getElementById('ws_color').value = hex;
      document.getElementById('ws_r_sl').value = r;
      document.getElementById('ws_g_sl').value = g;
      document.getElementById('ws_b_sl').value = b;
      document.getElementById('val-ws_r').innerText = r;
      document.getElementById('val-ws_g').innerText = g;
      document.getElementById('val-ws_b').innerText = b;
      document.getElementById('val-ws_color').innerText = hex.toUpperCase();

      const preview = document.getElementById('ws-color-preview');
      preview.style.background = `rgb(${r},${g},${b})`;
      preview.innerText = `RGB(${r}, ${g}, ${b})`;
      const luma = 0.299 * r + 0.587 * g + 0.114 * b;
      preview.style.color = luma > 135 ? '#0f172a' : '#f8fafc';
      preview.style.textShadow = luma > 135 ? 'none' : '0 1px 2px rgba(0,0,0,0.8)';

      if (!skipHue) {
        const hue = rgbToHue(r, g, b);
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

    function onRgbSliderChange() {
      syncColorUI(
        document.getElementById('ws_r_sl').value,
        document.getElementById('ws_g_sl').value,
        document.getElementById('ws_b_sl').value,
        false
      );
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
        notice.innerHTML = '💡 <strong>Chế độ Kiểm tra LED:</strong> Toàn bộ các bậc LED luôn sáng. Bạn có thể kéo thanh trượt <strong>Độ sáng chân OE</strong> ở trên để kiểm tra băm xung PWM.';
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
      document.getElementById('ws-settings-group').style.display = (wm === 0) ? 'none' : 'block';
      document.getElementById('group-ws_speed').style.display = (wm >= 4) ? 'block' : 'none';
    }

    function collectPayload(rebootFlag) {
      return {
        mode: parseInt(document.getElementById('mode').value),
        number_step: parseInt(document.getElementById('number_step').value),
        meteor_leds: parseInt(document.getElementById('meteor_leds').value),
        t0: parseInt(document.getElementById('t0').value),
        t1: parseInt(document.getElementById('t1').value),
        t2: parseInt(document.getElementById('t2').value),
        step_brightness: parseInt(document.getElementById('step_brightness').value),
        oe_fade: document.getElementById('oe_fade').checked ? 1 : 0,
        fade_time: parseInt(document.getElementById('fade_time').value),
        ws_mode: parseInt(document.getElementById('ws_mode').value),
        ws_num_leds: parseInt(document.getElementById('ws_num_leds').value),
        ws_color_order: parseInt(document.getElementById('ws_color_order').value),
        ws_brightness: parseInt(document.getElementById('ws_brightness').value),
        ws_speed: parseInt(document.getElementById('ws_speed').value),
        ws_r: parseInt(document.getElementById('ws_r_sl').value),
        ws_g: parseInt(document.getElementById('ws_g_sl').value),
        ws_b: parseInt(document.getElementById('ws_b_sl').value),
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
          document.getElementById('t2').value = cfg.t2 || cfg.t1_hold || 5000;

          document.getElementById('step_brightness').value = (cfg.step_brightness !== undefined) ? cfg.step_brightness : 100;
          document.getElementById('oe_fade').checked = (cfg.oe_fade === undefined) ? true : (cfg.oe_fade == 1);
          document.getElementById('fade_time').value = cfg.fade_time || 500;

          document.getElementById('ws_mode').value = (cfg.ws_mode !== undefined) ? cfg.ws_mode : 1;
          document.getElementById('ws_num_leds').value = cfg.ws_num_leds || 60;
          document.getElementById('ws_color_order').value = (cfg.ws_color_order !== undefined) ? cfg.ws_color_order : 0;
          document.getElementById('ws_brightness').value = (cfg.ws_brightness !== undefined) ? cfg.ws_brightness : 200;
          document.getElementById('ws_speed').value = cfg.ws_speed || 50;

          syncColorUI(
            (cfg.ws_r !== undefined) ? cfg.ws_r : 255,
            (cfg.ws_g !== undefined) ? cfg.ws_g : 180,
            (cfg.ws_b !== undefined) ? cfg.ws_b : 50,
            false
          );

          updateRangeVal('step_brightness', ' %');
          updateRangeVal('fade_time', ' ms');
          updateFadeField();
          updateRangeVal('number_step', '');
          updateRangeVal('meteor_leds', ' LED');
          updateRangeVal('t0', ' ms');
          updateRangeVal('t1', ' ms');
          updateHoldVal();
          updateRangeVal('ws_num_leds', ' LED');
          updateWsBrightVal();
          updateRangeVal('ws_speed', '');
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

    loadConfig();
  </script>
</body>
</html>
)rawliteral";

#endif // _WEBPAGE_H
