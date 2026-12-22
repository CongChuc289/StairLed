#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <DNSServer.h>
#include "ChipAuth.h"
#include "74HC595.h"
#include "WS2812B.h"
#include "webpage.h"

// Bật/tắt log chi tiết từng bậc trên Serial (0: Tối ưu chạy 24/7 không nghẽn UART TX; 1: Debug từng bậc)
#define ENABLE_VERBOSE_LOG 1
#if ENABLE_VERBOSE_LOG
  #define VLOG_PRINTLN(x)   Serial.println(x)
  #define VLOG_PRINTF(...)  Serial.printf_P(__VA_ARGS__)
#else
  #define VLOG_PRINTLN(x)   do {} while (0)
  #define VLOG_PRINTF(...)  do {} while (0)
#endif

// Ngưỡng tự phục hồi RAM 24/7 (nếu heap bị phân mảnh quá nặng từ thiết bị ngoài spam mạng)
#define HEAP_MIN_FREE_BYTES  8192U
#define HEAP_MIN_MAX_BLOCK   4096U
#define HEAP_MAX_FRAG_PCT    75U

// Thông tin mạng WiFi Access Point (Cố định phần mềm, không đổi qua web)
const char* AP_SSID = "StairLed_CTECK_C001";
const char* AP_PASS = "12345678";

// Cổng DNS cho Captive Portal
const byte DNS_PORT = 53;
DNSServer dnsServer;

// Web Server cổng 80
ESP8266WebServer server(80);

// Quản lý khởi động lại an toàn (Non-blocking Deferred Restart)
bool should_restart = false;
unsigned long restart_start_time = 0;

// Quản lý trạng thái máy FSM cầu thang
StairState stair_state = STATE_IDLE;
StairState next_off_state = STATE_OFF_UP; // Lưu hướng tắt dự kiến sau khi giữ sáng (HOLD)

int16_t step_idx = 0;
int16_t step_idx2 = 0;
int16_t fade_step = 0; // Biến đếm bước tắt dồn độc lập (1 -> N)
unsigned long last_step_time = 0;
unsigned long hold_start_time = 0;

// Bộ đệm đọc cảm biến với chống nhiễu (Debounce)
bool ss1_current = false;
bool ss2_current = false;
bool ss1_last_stable = false;
bool ss2_last_stable = false;
unsigned long ss1_last_debounce_time = 0;
unsigned long ss2_last_debounce_time = 0;
const unsigned long DEBOUNCE_DELAY_MS = 30; // 30ms lọc sạch nhiễu xung cảm biến

bool event_ss1_trigger = false;
bool event_ss2_trigger = false;

// Đọc nút nhấn vật lý BT1, BT2
bool bt1_last = HIGH;
bool bt2_last = HIGH;

// Biến quản lý chế độ Demo non-blocking
unsigned long demo_last_time = 0;
int16_t demo_step = 0;
uint8_t demo_phase = 0; // 0: Sáng dồn (t0), 1: Giữ sáng (t2), 2: Tắt dồn (t1), 3: Nghỉ
bool demo_flag = false;

// Khai báo hàm
void handleSensorInputs();
void handlePhysicalButtons();
void updateStairStateMachine();
void runDemoEffects();
void setupWebServer();

// Helper tìm chính xác key JSON nằm trong ngoặc kép "key" (tránh nhầm "mode" với "ws_mode" hoặc "ws_b" với "ws_brightness")
const char* findJsonKey(const char* json, const char* key) {
  if (!json || !key) return NULL;
  size_t klen = strlen(key);
  const char* p = json;
  while ((p = strstr(p, key)) != NULL) {
    bool left_ok = (p > json && *(p - 1) == '\"');
    bool right_ok = (*(p + klen) == '\"');
    if (left_ok && right_ok) {
      return p + klen + 1;
    }
    p++;
  }
  return NULL;
}

// Helper trích xuất JSON độc lập không dùng cấp phát động String (Zero-allocation, chống tràn bộ nhớ)
int getJsonInt(const char* json, const char* key, int default_val) {
  const char* p = findJsonKey(json, key);
  if (!p) return default_val;
  p = strchr(p, ':');
  if (!p) return default_val;
  p++;
  while (*p == ' ' || *p == '\t' || *p == '\"') {
    p++;
  }
  if (*p == '-' || (*p >= '0' && *p <= '9')) {
    return (int)strtol(p, NULL, 10);
  }
  return default_val;
}

bool getJsonStr(const char* json, const char* key, char* out_buf, size_t max_len) {
  if (!out_buf || max_len == 0) return false;
  out_buf[0] = '\0';
  const char* p = findJsonKey(json, key);
  if (!p) return false;
  p = strchr(p, ':');
  if (!p) return false;
  p++;
  p = strchr(p, '\"');
  if (!p) return false;
  p++;
  const char* end_quote = strchr(p, '\"');
  if (!end_quote) return false;
  size_t len = (size_t)(end_quote - p);
  if (len >= max_len) len = max_len - 1;
  memcpy(out_buf, p, len);
  out_buf[len] = '\0';
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println(F("\n=========================================="));
  Serial.println(F("  SMART STAIR LED CONTROLLER (STABLE 24/7)"));
  Serial.println(F("=========================================="));

  // Khóa ngay các chân điều khiển LED trước khi xác thực phần cứng (chống nháy LED khi khởi động)
  pinMode(PIN_OE, OUTPUT);
  digitalWrite(PIN_OE, OE_ACTIVE_LOW ? HIGH : LOW);
  pinMode(PIN_LAT, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_DATA, OUTPUT);
  digitalWrite(PIN_LAT, LOW);
  digitalWrite(PIN_CLK, LOW);
  digitalWrite(PIN_DATA, LOW);
  pinMode(LED_3Day, OUTPUT);
  digitalWrite(LED_3Day, LOW);

  // Cấu hình chân nút bấm & cảm biến tiệm cận
  pinMode(PIN_SS1, INPUT_PULLUP);
  pinMode(PIN_SS2, INPUT_PULLUP);

  // XÁC THỰC ĐỊA CHỈ MAC & CHIP_ID MỘT LẦN KHI KHỞI ĐỘNG (GIỐNG LedPhaoHoa)
  // Thực hiện TRƯỚC khi bật Timer1 BCM & WiFi -> nếu sai MAC/Chip_ID thì dừng vĩnh viễn!
  chipAuthMask = verifyChipAuthAtBoot();
  if (chipAuthMask != 0xFFU) {
    Serial.println(F("[AUTH] Khoi dong that bai! Sai dia chi MAC hoac Chip ID."));
    WiFi.mode(WIFI_OFF);
    WiFi.forceSleepBegin();
    while (true) {
      ESP.wdtFeed();
      yield();
      delay(1000);
    }
  }
  Serial.println(F("[AUTH] Xac thuc MAC + Chip ID thanh cong!"));

  // Khởi tạo EEPROM và nạp cấu hình
  eeprom_init_and_load();

  // Khởi tạo phần cứng 74HC595 + PWM chân OE (GPIO5)
  shift595_init();

  // Khởi tạo LED chạy viền WS2812B / tương tự trên chân LED_3Day (GPIO13)
  ws2812_init();

  // Tối ưu hóa WiFi SoftAP hoạt động liên tục 24/7:
  // - Vô hiệu hóa việc tự động ghi cấu hình WiFi vào Flash & tắt chế độ STA thừa
  // - Tắt Sleep mode để SoftAP ổn định tuyệt đối, không rớt kết nối
  // - Giới hạn tối đa 3 client đồng thời để khóa trần bộ nhớ lwIP TCP buffer (chống tràn RAM)
  WiFi.persistent(false);
  WiFi.setAutoConnect(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_AP);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);

  IPAddress apIP(192, 168, 4, 1);
  IPAddress netMsk(255, 255, 255, 0);
  WiFi.softAPConfig(apIP, apIP, netMsk);
  WiFi.softAP(AP_SSID, AP_PASS, 1, 0, 3);
  Serial.print(F("[WIFI] Access Point SSID: "));
  Serial.println(AP_SSID);
  Serial.print(F("[WIFI] IP Address: "));
  Serial.println(WiFi.softAPIP());
  Serial.printf_P(PSTR("[WIFI] Khởi động thành công! Free Heap: %u B | Max Block: %u B | Frag: %u%%\n"),
                  ESP.getFreeHeap(), ESP.getMaxFreeBlockSize(), ESP.getHeapFragmentation());

  // Đặt TTL DNS ngắn (60s) để bộ đệm DNS Captive Portal luôn gọn nhẹ
  dnsServer.setTTL(60);
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(DNS_PORT, "*", apIP);
  Serial.println(F("[DNS] Captive Portal DNS Server ready"));

  // Thiết lập Web Server
  setupWebServer();
  server.begin();
  Serial.println(F("[WEB] Server port 80 ready!"));

  // Hiệu ứng khởi động nhẹ cho 74HC595 & dải LED viền WS2812B
  for (uint8_t i = 0; i < 3; i++) {
    for (uint8_t b = 0; b < 4 && b < config.number_step; b++) {
      shift595_set_pin(b, true, false);
    }
    shift595_update(true);
    delay(70);
    shift595_clear_all(true);
    delay(70);
  }
  ws2812_startup_effect();
}

void loop() {
  // Xử lý Captive Portal DNS
  dnsServer.processNextRequest();

  // Xử lý yêu cầu HTTP từ Web (Non-blocking)
  server.handleClient();

  // Khởi động lại an toàn sau khi đã gửi xong phản hồi HTTP cho client
  if (should_restart && (millis() - restart_start_time >= 500)) {
    Serial.println(F("[SYSTEM] Khởi động lại vi điều khiển..."));
    shift595_timer_pause();
    WiFi.softAPdisconnect(true);
    delay(50);
    ESP.restart();
  }

  // Đọc và chống dội cảm biến tiệm cận
  handleSensorInputs();

  // Khôi phục độ sáng OE khi chuyển giữa các chế độ hoạt động
  static uint8_t prev_loop_mode = 0;
  if (prev_loop_mode != config.mode) {
    prev_loop_mode = config.mode;
    shift595_set_custom_fade_ms(0);
    if (config.mode != MODE_BREATHING_OE && config.mode != MODE_NHAP_NHAY) {
      shift595_set_brightness_pct(config.step_brightness);
    }
    if (config.mode == MODE_SMART_SENSOR) {
      stair_state = STATE_IDLE;
      fade_step = 0;
      shift595_clear_all(false);
    }
  }

  // Xử lý logic LED bậc cầu thang theo chế độ cấu hình
  if (config.mode == MODE_SMART_SENSOR) {
    shift595_set_custom_fade_ms(0); // Dùng đúng config.fade_time cho cảm biến cầu thang
    updateStairStateMachine();
  } else {
    runDemoEffects();
  }

  // Cập nhật động cơ sáng dần yếu->mạnh & tắt dần mạnh->yếu 128 mức (Timer1 BCM + PWM chân OE)
  shift595_fade_engine_update();

  // Cập nhật LED chạy viền WS2812B (đồng bộ cầu thang hoặc hiệu ứng chạy viền độc lập)
  WsSyncContext ws_ctx;
  ws_ctx.run_mode = config.mode;
  ws_ctx.stair_state = stair_state;
  ws_ctx.step_idx = step_idx;
  ws_ctx.step_idx2 = step_idx2;
  ws_ctx.fade_step = fade_step;
  ws_ctx.last_step_time = last_step_time;
  ws_ctx.t0 = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 150;
  ws_ctx.t1 = (config.t1 >= 20 && config.t1 <= 5000) ? config.t1 : 150;
  ws_ctx.num_steps = (config.number_step >= 1 && config.number_step <= MAX_STEPS) ? config.number_step : 25;
  ws2812_update_effects(ws_ctx);

  // Giám sát sức khỏe RAM 24/7 (không bị tràn mốc 49.7 ngày & tự phục hồi an toàn nếu heap bị phân mảnh)
  static unsigned long last_health_check = 0;
  static uint32_t uptime_minutes = 0;
  static uint8_t low_heap_strikes = 0;
  static uint8_t health_tick = 0;
  unsigned long now = millis();
  if (now - last_health_check >= 30000UL) {
    last_health_check = now;
    health_tick++;

    uint32_t free_heap = ESP.getFreeHeap();
    uint32_t max_block = ESP.getMaxFreeBlockSize();
    uint8_t  frag      = ESP.getHeapFragmentation();

    if (health_tick >= 2) {
      health_tick = 0;
      uptime_minutes++;
      Serial.printf_P(PSTR("[SYS 24/7] Uptime: %lu min | Free Heap: %u B | Max Block: %u B | Frag: %u%% | Clients: %u\n"),
                      (unsigned long)uptime_minutes, (unsigned int)free_heap, (unsigned int)max_block,
                      frag, WiFi.softAPgetStationNum());
    }

    if (free_heap < HEAP_MIN_FREE_BYTES || max_block < HEAP_MIN_MAX_BLOCK || frag > HEAP_MAX_FRAG_PCT) {
      if (low_heap_strikes < 255) low_heap_strikes++;
      // Chỉ tự khởi động lại khi lỗi RAM kéo dài >= 90s VÀ cầu thang đang ở trạng thái CHỜ (không ảnh hưởng người đi)
      if (low_heap_strikes >= 3 && (stair_state == STATE_IDLE || config.mode != MODE_SMART_SENSOR)) {
        Serial.println(F("[SYS 24/7] Phát hiện RAM thấp/phân mảnh kéo dài -> Tự khởi động lại sạch bộ nhớ!"));
        shift595_timer_pause();
        WiFi.softAPdisconnect(true);
        delay(30);
        ESP.restart();
      }
    } else {
      low_heap_strikes = 0;
    }
  }

  // Nuôi Watchdog phần mềm/phần cứng & nhường CPU cho stack TCP/IP nền ESP8266
  ESP.wdtFeed();
  yield();
}

// ====================================================================
// 1. XỬ LÝ CẢM BIẾN TIỆM CẬN (SS1 - DƯỚI, SS2 - TRÊN)
//    Mức tín hiệu cố định phần cứng: Tín hiệu 1 (HIGH) khi có người
// ====================================================================
void handleSensorInputs() {
  // Mức tín hiệu khi có người chỉnh riêng từng cảm biến trong 74HC595.h (SS1_ACTIVE_LEVEL / SS2_ACTIVE_LEVEL)
  bool reading1 = (digitalRead(PIN_SS1) == SS1_ACTIVE_LEVEL);
  bool reading2 = (digitalRead(PIN_SS2) == SS2_ACTIVE_LEVEL);

  unsigned long now = millis();

  // Debounce SS1 (Cảm biến dưới)
  static bool last_raw1 = false;
  if (reading1 != last_raw1) {
    ss1_last_debounce_time = now;
    last_raw1 = reading1;
  }
  if ((now - ss1_last_debounce_time) > DEBOUNCE_DELAY_MS) {
    if (reading1 != ss1_last_stable) {
      ss1_last_stable = reading1;
      if (ss1_last_stable) {
        event_ss1_trigger = true;
        VLOG_PRINTLN(F("[SENSOR] -> SS1 (DƯỚI) PHÁT HIỆN NGƯỜI!"));
      }
    }
  }
  ss1_current = ss1_last_stable;

  // Debounce SS2 (Cảm biến trên)
  static bool last_raw2 = false;
  if (reading2 != last_raw2) {
    ss2_last_debounce_time = now;
    last_raw2 = reading2;
  }
  if ((now - ss2_last_debounce_time) > DEBOUNCE_DELAY_MS) {
    if (reading2 != ss2_last_stable) {
      ss2_last_stable = reading2;
      if (ss2_last_stable) {
        event_ss2_trigger = true;
        VLOG_PRINTLN(F("[SENSOR] -> SS2 (TRÊN) PHÁT HIỆN NGƯỜI!"));
      }
    }
  }
  ss2_current = ss2_last_stable;
}

// ====================================================================
// 3. MÁY TRẠNG THÁI FSM ĐIỀU KHIỂN CẦU THANG (KỊCH BẢN 1 ĐẾN 6)
// ====================================================================
void cancelFadeOffAndRunUp() {
  uint8_t N = config.number_step;
  if (N == 0 || N > MAX_STEPS) N = MAX_STEPS;
  uint16_t t0 = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 150;
  shift595_set_brightness_pct(config.step_brightness);
  stair_state = STATE_RUN_UP;
  step_idx = 0;
  fade_step = 0;
  // Giữ nguyên trạng thái các LED đang sáng, bật bậc 1 (tự động sáng mượt yếu->mạnh)
  shift595_set_pin(step_idx, true);
  last_step_time = millis();
  next_off_state = STATE_OFF_UP;
  VLOG_PRINTF(PSTR("[FSM] -> HỦY TẮT DẦN: Người mới đi lên -> Sáng mượt yếu->mạnh từ dưới lên (Bậc 1/%u, t0=%ums)\n"), N, t0);
}

void cancelFadeOffAndRunDown() {
  uint8_t N = config.number_step;
  if (N == 0 || N > MAX_STEPS) N = MAX_STEPS;
  uint16_t t0 = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 150;
  shift595_set_brightness_pct(config.step_brightness);
  stair_state = STATE_RUN_DOWN;
  step_idx = N - 1;
  fade_step = 0;
  shift595_set_pin(step_idx, true);
  last_step_time = millis();
  next_off_state = STATE_OFF_DOWN;
  VLOG_PRINTF(PSTR("[FSM] -> HỦY TẮT DẦN: Người mới đi xuống -> Sáng mượt yếu->mạnh từ trên xuống (Bậc %u/%u, t0=%ums)\n"), N, N, t0);
}

void cancelFadeOffAndRunBoth() {
  uint8_t N = config.number_step;
  if (N == 0 || N > MAX_STEPS) N = MAX_STEPS;
  uint16_t t0 = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 150;
  shift595_set_brightness_pct(config.step_brightness);
  stair_state = STATE_RUN_BOTH;
  step_idx = 0;
  step_idx2 = N - 1;
  fade_step = 0;
  shift595_set_pin(step_idx, true, false);
  shift595_set_pin(step_idx2, true, true);
  last_step_time = millis();
  next_off_state = STATE_OFF_BOTH;
  VLOG_PRINTF(PSTR("[FSM] -> HỦY TẮT DẦN: Cả 2 hướng cùng đi -> Sáng mượt yếu->mạnh 2 đầu vào giữa (t0=%ums)\n"), t0);
}

void updateStairStateMachine() {
  unsigned long now = millis();
  uint8_t N = config.number_step;
  if (N == 0 || N > MAX_STEPS) N = MAX_STEPS;

  uint16_t t0 = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 150;
  uint16_t t1 = (config.t1 >= 20 && config.t1 <= 5000) ? config.t1 : 150;
  uint16_t t2 = (config.t2 >= 500 && config.t2 <= 60000) ? config.t2 : 5000;

  bool trig1 = event_ss1_trigger;
  bool trig2 = event_ss2_trigger;
  event_ss1_trigger = false;
  event_ss2_trigger = false;

  switch (stair_state) {
    // -------------------------------------------------------------
    // TRẠNG THÁI CHỜ: KHÔNG CÓ NGƯỜI
    // -------------------------------------------------------------
    case STATE_IDLE: {
      if (trig1 && trig2) {
        VLOG_PRINTLN(F("[FSM] -> KÍCH HOẠT TRƯỜNG HỢP 3: Cả 2 cảm biến cùng phát hiện!"));
        shift595_set_brightness_pct(config.step_brightness);
        stair_state = STATE_RUN_BOTH;
        step_idx = 0;
        step_idx2 = N - 1;
        fade_step = 0;
        shift595_clear_all(false);
        shift595_set_pin(step_idx, true, false);
        shift595_set_pin(step_idx2, true, true);
        last_step_time = now;
        next_off_state = STATE_OFF_BOTH;
      } else if (trig1) {
        VLOG_PRINTLN(F("[FSM] -> KÍCH HOẠT TRƯỜNG HỢP 1: Đi từ dưới lên!"));
        shift595_set_brightness_pct(config.step_brightness);
        stair_state = STATE_RUN_UP;
        step_idx = 0;
        fade_step = 0;
        shift595_clear_all(false);
        shift595_set_pin(step_idx, true);
        VLOG_PRINTF(PSTR("[FSM] -> Bậc 1/%u sáng dần yếu->mạnh (t0=%ums, fade=%ums)\n"), N, t0, config.fade_time);
        last_step_time = now;
        next_off_state = STATE_OFF_UP;
      } else if (trig2) {
        VLOG_PRINTLN(F("[FSM] -> KÍCH HOẠT TRƯỜNG HỢP 2: Đi từ trên xuống!"));
        shift595_set_brightness_pct(config.step_brightness);
        stair_state = STATE_RUN_DOWN;
        step_idx = N - 1;
        fade_step = 0;
        shift595_clear_all(false);
        shift595_set_pin(step_idx, true);
        VLOG_PRINTF(PSTR("[FSM] -> Bậc %u/%u sáng dần yếu->mạnh (t0=%ums, fade=%ums)\n"), N, N, t0, config.fade_time);
        last_step_time = now;
        next_off_state = STATE_OFF_DOWN;
      }
      break;
    }

    // -------------------------------------------------------------
    // TRƯỜNG HỢP 1: SÁNG DỒN MƯỢT YẾU->MẠNH TỪ DƯỚI LÊN (1 -> N, giãn cách t0)
    // -------------------------------------------------------------
    case STATE_RUN_UP: {
      if (trig2) {
        VLOG_PRINTLN(F("[FSM] -> Đang sáng dồn lên thì SS2 (TRÊN) phát hiện người -> Chuyển sang sáng 2 đầu vào giữa!"));
        stair_state = STATE_RUN_BOTH;
        step_idx2 = N - 1;
        shift595_set_pin(step_idx2, true);
        next_off_state = STATE_OFF_BOTH;
        if (step_idx >= step_idx2) {
          shift595_set_all(true);
          stair_state = STATE_HOLD;
          hold_start_time = now;
          VLOG_PRINTLN(F("[FSM] -> Hai luồng sáng chạm nhau -> Chuyển sang GIỮ SÁNG t2 (HOLD)"));
        }
        break;
      }

      if (now - last_step_time >= t0) {
        last_step_time = now;
        step_idx++;
        if (step_idx < N) {
          shift595_set_pin(step_idx, true);
          VLOG_PRINTF(PSTR("[FSM] -> Bậc %u/%u sáng dần yếu->mạnh (t0=%ums)\n"), step_idx + 1, N, t0);
        } else {
          shift595_set_all(true);
          stair_state = STATE_HOLD;
          hold_start_time = now;
          next_off_state = STATE_OFF_UP;
          VLOG_PRINTF(PSTR("[FSM] -> Sáng đủ %u bậc đi lên -> Chuyển sang GIỮ SÁNG t2=%ums (HOLD)\n"), N, t2);
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // TRƯỜNG HỢP 2: SÁNG DỒN MƯỢT YẾU->MẠNH TỪ TRÊN XUỐNG (N -> 1, giãn cách t0)
    // -------------------------------------------------------------
    case STATE_RUN_DOWN: {
      if (trig1) {
        VLOG_PRINTLN(F("[FSM] -> Đang sáng dồn xuống thì SS1 (DƯỚI) phát hiện người -> Chuyển sang sáng 2 đầu vào giữa!"));
        stair_state = STATE_RUN_BOTH;
        step_idx2 = step_idx;
        step_idx = 0;
        shift595_set_pin(step_idx, true);
        next_off_state = STATE_OFF_BOTH;
        if (step_idx >= step_idx2) {
          shift595_set_all(true);
          stair_state = STATE_HOLD;
          hold_start_time = now;
          VLOG_PRINTLN(F("[FSM] -> Hai luồng sáng chạm nhau -> Chuyển sang GIỮ SÁNG t2 (HOLD)"));
        }
        break;
      }

      if (now - last_step_time >= t0) {
        last_step_time = now;
        step_idx--;
        if (step_idx >= 0) {
          shift595_set_pin(step_idx, true);
          VLOG_PRINTF(PSTR("[FSM] -> Bậc %u/%u sáng dần yếu->mạnh (t0=%ums)\n"), step_idx + 1, N, t0);
        } else {
          shift595_set_all(true);
          stair_state = STATE_HOLD;
          hold_start_time = now;
          next_off_state = STATE_OFF_DOWN;
          VLOG_PRINTF(PSTR("[FSM] -> Sáng đủ %u bậc đi xuống -> Chuyển sang GIỮ SÁNG t2=%ums (HOLD)\n"), N, t2);
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // TRƯỜNG HỢP 3: SÁNG DỒN MƯỢT YẾU->MẠNH TỪ 2 ĐẦU VÀO TRUNG TÂM
    // -------------------------------------------------------------
    case STATE_RUN_BOTH: {
      if (now - last_step_time >= t0) {
        last_step_time = now;
        step_idx++;
        step_idx2--;

        if (step_idx < N) shift595_set_pin(step_idx, true, false);
        if (step_idx2 >= 0) shift595_set_pin(step_idx2, true, false);
        shift595_update();

        if (step_idx >= step_idx2) {
          shift595_set_all(true);
          stair_state = STATE_HOLD;
          hold_start_time = now;
          next_off_state = STATE_OFF_BOTH;
          VLOG_PRINTLN(F("[FSM] -> Sáng chạm LED trung tâm -> Chuyển sang GIỮ SÁNG t2 (HOLD)"));
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // TRẠNG THÁI GIỮ SÁNG TOÀN BỘ (HOLD) TRONG THỜI GIAN t2
    // -------------------------------------------------------------
    case STATE_HOLD: {
      if ((next_off_state == STATE_OFF_UP && trig1) ||
          (next_off_state == STATE_OFF_DOWN && trig2) ||
          (trig1 && trig2)) {
        hold_start_time = now;
        VLOG_PRINTLN(F("[FSM] -> Có người mới bước vào lối vào khi đang giữ sáng -> Gia hạn thêm thời gian t2!"));
        if (trig1 && trig2) {
          next_off_state = STATE_OFF_BOTH;
        }
      }

      if (now - hold_start_time >= t2) {
        stair_state = next_off_state;
        last_step_time = now;
        fade_step = 0;

        shift595_set_all(true);

        if (stair_state == STATE_OFF_UP) {
          VLOG_PRINTLN(F("[FSM] -> Hết t2: Bắt đầu TẮT MƯỢT MẠNH->YẾU TỪ DƯỚI LÊN (1 -> N)"));
        } else if (stair_state == STATE_OFF_DOWN) {
          VLOG_PRINTLN(F("[FSM] -> Hết t2: Bắt đầu TẮT MƯỢT MẠNH->YẾU TỪ TRÊN XUỐNG (N -> 1)"));
        } else {
          VLOG_PRINTLN(F("[FSM] -> Hết t2: Bắt đầu TẮT MƯỢT MẠNH->YẾU TỪ 2 PHÍA VÀO GIỮA"));
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // TRƯỜNG HỢP 4: TẮT MƯỢT MẠNH->YẾU TỪ DƯỚI LÊN (1 -> N, giãn cách t1)
    // -------------------------------------------------------------
    case STATE_OFF_UP: {
      if (trig1 && trig2) {
        cancelFadeOffAndRunBoth();
        break;
      } else if (trig1) {
        cancelFadeOffAndRunUp();
        break;
      } else if (trig2) {
        cancelFadeOffAndRunDown();
        break;
      }

      if (now - last_step_time >= t1) {
        last_step_time = now;
        fade_step++;

        if (fade_step <= N) {
          // Đưa bậc tương ứng về mục tiêu OFF -> tự động tắt dần từ mạnh->yếu mượt mà trong fade_time
          shift595_set_pin(fade_step - 1, false);

          if (fade_step < N) {
            VLOG_PRINTF(PSTR("[FSM] -> Bậc %u/%u tắt dần mạnh->yếu (t1=%ums, còn %u bậc)\n"), fade_step, N, t1, N - fade_step);
          } else {
            shift595_set_all(false);
            stair_state = STATE_IDLE;
            fade_step = 0;
            VLOG_PRINTF(PSTR("[FSM] -> Bậc %u/%u (bậc cuối) tắt dần mạnh->yếu -> Trở về trạng thái CHỜ (IDLE)\n"), N, N);
          }
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // TRƯỜNG HỢP 5: TẮT MƯỢT MẠNH->YẾU TỪ TRÊN XUỐNG (N -> 1, giãn cách t1)
    // -------------------------------------------------------------
    case STATE_OFF_DOWN: {
      if (trig1 && trig2) {
        cancelFadeOffAndRunBoth();
        break;
      } else if (trig1) {
        cancelFadeOffAndRunUp();
        break;
      } else if (trig2) {
        cancelFadeOffAndRunDown();
        break;
      }

      if (now - last_step_time >= t1) {
        last_step_time = now;
        fade_step++;

        if (fade_step <= N) {
          shift595_set_pin(N - fade_step, false);

          if (fade_step < N) {
            VLOG_PRINTF(PSTR("[FSM] -> Bậc %u/%u tắt dần mạnh->yếu (t1=%ums, còn %u bậc)\n"), N - fade_step + 1, N, t1, N - fade_step);
          } else {
            shift595_set_all(false);
            stair_state = STATE_IDLE;
            fade_step = 0;
            VLOG_PRINTF(PSTR("[FSM] -> Bậc 1/%u (bậc cuối) tắt dần mạnh->yếu -> Trở về trạng thái CHỜ (IDLE)\n"), N);
          }
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // TRƯỜNG HỢP 6: TẮT MƯỢT MẠNH->YẾU TỪ 2 PHÍA VÀO GIỮA
    // -------------------------------------------------------------
    case STATE_OFF_BOTH: {
      if (trig1 && trig2) {
        cancelFadeOffAndRunBoth();
        break;
      } else if (trig1) {
        cancelFadeOffAndRunUp();
        break;
      } else if (trig2) {
        cancelFadeOffAndRunDown();
        break;
      }

      if (now - last_step_time >= t1) {
        last_step_time = now;
        fade_step++;

        int16_t left_bit = fade_step - 1;
        int16_t right_bit = N - fade_step;

        if (left_bit <= right_bit) {
          shift595_set_pin(left_bit, false, false);
          shift595_set_pin(right_bit, false, false);
          shift595_update();

          if (left_bit < right_bit) {
            VLOG_PRINTF(PSTR("[FSM] -> Bậc %u và bậc %u tắt dần mạnh->yếu (t1=%ums)\n"), left_bit + 1, right_bit + 1, t1);
          } else {
            VLOG_PRINTF(PSTR("[FSM] -> Bậc tâm %u tắt dần mạnh->yếu (t1=%ums)\n"), left_bit + 1, t1);
          }
          if ((right_bit - left_bit) <= 1) {
            shift595_set_all(false);
            stair_state = STATE_IDLE;
            fade_step = 0;
            VLOG_PRINTLN(F("[FSM] -> Hoàn tất tắt mượt 2 phía vào giữa -> Trở về trạng thái CHỜ (IDLE)"));
          }
        } else {
          shift595_set_all(false);
          stair_state = STATE_IDLE;
          fade_step = 0;
          VLOG_PRINTLN(F("[FSM] -> Hoàn tất tắt mượt 2 phía vào giữa -> Trở về trạng thái CHỜ (IDLE)"));
        }
      }
      break;
    }
  }
}

// ====================================================================
// 4. HIỆU ỨNG DEMO (KHI KHÔNG DÙNG CẢM BIẾN TỰ ĐỘNG) - NON-BLOCKING
// ====================================================================
void runDemoEffects() {
  unsigned long now = millis();
  uint8_t N = config.number_step;
  if (N == 0 || N > MAX_STEPS) N = 25;

  static uint8_t last_demo_mode = 0;
  if (config.mode != last_demo_mode) {
    last_demo_mode = config.mode;
    demo_phase = 0;
    demo_step = 0;
    demo_last_time = now;
    demo_flag = false;
    shift595_clear_all();
    // Khôi phục độ sáng chân OE theo cấu hình khi đổi chế độ (trừ chế độ Thở tự điều khiển OE)
    if (config.mode != MODE_BREATHING_OE) {
      shift595_set_brightness_pct(config.step_brightness);
    }
  }

  uint16_t t0 = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 150;
  uint16_t t1 = (config.t1 >= 20 && config.t1 <= 5000) ? config.t1 : 150;
  uint16_t t2 = (config.t2 >= 500 && config.t2 <= 60000) ? config.t2 : 5000;

  switch (config.mode) {
    case MODE_ALL_ON:
      shift595_set_all(true);
      break;

    case MODE_ALL_OFF:
      shift595_set_all(false);
      break;

    // -------------------------------------------------------------
    // CHẾ ĐỘ 3: XẾP HÌNH TỪ DƯỚI LÊN (Bắn từ chân thang lên đỉnh đọng lại)
    // -------------------------------------------------------------
    case MODE_XEP_HINH_LEN: {
      static uint8_t stacked_count = 0; // Số bậc đã được xếp cố định ở đỉnh (0 -> N)
      static int16_t drop_idx = 0;      // Vị trí viên gạch đang di chuyển
      static uint8_t xep_sub_phase = 0; // 0: Xếp gạch, 1: Giữ sáng, 2: Dỡ gạch, 3: Nghỉ

      static uint8_t last_xep_mode = 0;
      if (last_xep_mode != config.mode) {
        last_xep_mode = config.mode;
        stacked_count = 0;
        drop_idx = 0;
        xep_sub_phase = 0;
        demo_last_time = now;
        shift595_clear_all();
      }

      uint16_t stack_speed   = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 40;
      uint16_t unstack_speed = (config.t1 >= 20 && config.t1 <= 5000) ? config.t1 : 60;
      uint16_t hold_full_time= (config.t2 >= 500 && config.t2 <= 60000) ? config.t2 : 2000;

      if (xep_sub_phase == 0) {
        // Giai đoạn xếp gạch (tốc độ theo t0)
        if (now - demo_last_time >= stack_speed) {
          demo_last_time = now;

          memset(led_buffer, 0, sizeof(led_buffer));
          for (uint8_t i = N - stacked_count; i < N; i++) {
            led_buffer[i / 8] |= (1 << (i % 8));
          }
          if (drop_idx < (int16_t)(N - stacked_count)) {
            led_buffer[drop_idx / 8] |= (1 << (drop_idx % 8));
          }
          shift595_update();

          if (drop_idx >= (int16_t)(N - stacked_count - 1)) {
            stacked_count++;
            drop_idx = 0;

            if (stacked_count >= N) {
              shift595_set_all(true);
              xep_sub_phase = 1;
              demo_last_time = now;
            }
          } else {
            drop_idx++;
          }
        }
      } else if (xep_sub_phase == 1) {
        if (now - demo_last_time >= hold_full_time) {
          xep_sub_phase = 2;
          drop_idx = 0;
          demo_last_time = now;
        }
      } else if (xep_sub_phase == 2) {
        if (now - demo_last_time >= unstack_speed) {
          demo_last_time = now;
          drop_idx++;
          if (drop_idx <= N) {
            shift595_set_pin(drop_idx - 1, false);
          }
          if (drop_idx >= N) {
            shift595_clear_all();
            xep_sub_phase = 3;
            demo_last_time = now;
          }
        }
      } else if (xep_sub_phase == 3) {
        if (now - demo_last_time >= 600) {
          stacked_count = 0;
          drop_idx = 0;
          xep_sub_phase = 0;
          demo_last_time = now;
          shift595_clear_all();
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 4: XẾP HÌNH TỪ TRÊN XUỐNG (Rơi từ đỉnh xuống đáy đọng lại)
    // -------------------------------------------------------------
    case MODE_XEP_HINH_XUONG: {
      static uint8_t stacked_count = 0; // Số bậc đã đọng ở đáy (0 -> N)
      static int16_t drop_idx = 0;      // Vị trí viên gạch đang rơi từ đỉnh xuống
      static uint8_t xep_sub_phase = 0; // 0: Xếp gạch, 1: Giữ sáng, 2: Dỡ gạch, 3: Nghỉ

      static uint8_t last_xep_mode = 0;
      if (last_xep_mode != config.mode) {
        last_xep_mode = config.mode;
        stacked_count = 0;
        drop_idx = N - 1;
        xep_sub_phase = 0;
        demo_last_time = now;
        shift595_clear_all();
      }

      uint16_t stack_speed   = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 40;
      uint16_t unstack_speed = (config.t1 >= 20 && config.t1 <= 5000) ? config.t1 : 60;
      uint16_t hold_full_time= (config.t2 >= 500 && config.t2 <= 60000) ? config.t2 : 2000;

      if (xep_sub_phase == 0) {
        // Viên gạch rơi từ đỉnh N-1 xuống đáy
        if (now - demo_last_time >= stack_speed) {
          demo_last_time = now;

          memset(led_buffer, 0, sizeof(led_buffer));
          // Các bậc đã cố định ở đáy: từ 0 đến stacked_count - 1
          for (uint8_t i = 0; i < stacked_count && i < N; i++) {
            led_buffer[i / 8] |= (1 << (i % 8));
          }
          // Viên gạch đang rơi
          if (drop_idx >= (int16_t)stacked_count && drop_idx < (int16_t)N) {
            led_buffer[drop_idx / 8] |= (1 << (drop_idx % 8));
          }
          shift595_update();

          if (drop_idx <= (int16_t)stacked_count) {
            stacked_count++;
            drop_idx = N - 1; // Viên tiếp theo rơi lại từ đỉnh

            if (stacked_count >= N) {
              shift595_set_all(true);
              xep_sub_phase = 1;
              demo_last_time = now;
            }
          } else {
            drop_idx--;
          }
        }
      } else if (xep_sub_phase == 1) {
        if (now - demo_last_time >= hold_full_time) {
          xep_sub_phase = 2;
          drop_idx = 0;
          demo_last_time = now;
        }
      } else if (xep_sub_phase == 2) {
        // Dỡ gạch từ đỉnh xuống đáy theo unstack_speed
        if (now - demo_last_time >= unstack_speed) {
          demo_last_time = now;
          drop_idx++;
          if (drop_idx <= N) {
            shift595_set_pin(N - drop_idx, false);
          }
          if (drop_idx >= N) {
            shift595_clear_all();
            xep_sub_phase = 3;
            demo_last_time = now;
          }
        }
      } else if (xep_sub_phase == 3) {
        if (now - demo_last_time >= 600) {
          stacked_count = 0;
          drop_idx = N - 1;
          xep_sub_phase = 0;
          demo_last_time = now;
          shift595_clear_all();
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 5: SAO BĂNG TỪ DƯỚI LÊN (Chỉnh được số LED meteor_leds)
    // -------------------------------------------------------------
    case MODE_SAO_BANG_LEN: {
      uint16_t meteor_speed = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 45;
      const uint16_t METEOR_PAUSE = 450;
      uint8_t tail_len = (config.meteor_leds >= 1 && config.meteor_leds <= 15) ? config.meteor_leds : 5;

      if (demo_phase == 0) {
        if (now - demo_last_time >= meteor_speed) {
          demo_last_time = now;
          demo_step++;

          if (demo_step < N + tail_len) {
            memset(led_buffer, 0, sizeof(led_buffer));
            for (uint8_t k = 0; k < tail_len; k++) {
              int pos = demo_step - k;
              if (pos >= 0 && pos < N) {
                led_buffer[pos / 8] |= (1 << (pos % 8));
              }
            }
            shift595_update();
          } else {
            shift595_set_all(false);
            demo_phase = 1;
            demo_last_time = now;
          }
        }
      } else {
        if (now - demo_last_time >= METEOR_PAUSE) {
          demo_phase = 0;
          demo_step = 0;
          demo_last_time = now;
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 6: SAO BĂNG TỪ TRÊN XUỐNG (Chỉnh được số LED meteor_leds)
    // -------------------------------------------------------------
    case MODE_SAO_BANG_XUONG: {
      uint16_t meteor_speed = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 45;
      const uint16_t METEOR_PAUSE = 450;
      uint8_t tail_len = (config.meteor_leds >= 1 && config.meteor_leds <= 15) ? config.meteor_leds : 5;

      if (demo_phase == 0) {
        if (now - demo_last_time >= meteor_speed) {
          demo_last_time = now;
          demo_step++;

          if (demo_step < N + tail_len) {
            memset(led_buffer, 0, sizeof(led_buffer));
            for (uint8_t k = 0; k < tail_len; k++) {
              int pos = (N - 1 - demo_step) + k;
              if (pos >= 0 && pos < N) {
                led_buffer[pos / 8] |= (1 << (pos % 8));
              }
            }
            shift595_update();
          } else {
            shift595_set_all(false);
            demo_phase = 1;
            demo_last_time = now;
          }
        }
      } else {
        if (now - demo_last_time >= METEOR_PAUSE) {
          demo_phase = 0;
          demo_step = 0;
          demo_last_time = now;
        }
      }
      break;
    }

    case MODE_NHAP_NHAY: {
      // Chớp nháy đồng bộ toàn bộ bậc (khi bật oe_fade sẽ nhịp sáng/tắt êm dịu qua PWM chân OE)
      if (config.oe_fade) {
        shift595_set_all(true);
        uint8_t max_oe = shift595_pct_to_raw(config.step_brightness);
        if (now - demo_last_time >= 14) {
          demo_last_time = now;
          if (!demo_flag) {
            demo_step += 8;
            if (demo_step >= max_oe) { demo_step = max_oe; demo_flag = true; }
          } else {
            demo_step -= 8;
            if (demo_step <= 0) { demo_step = 0; demo_flag = false; }
          }
          shift595_set_brightness_raw((uint8_t)demo_step);
        }
      } else {
        if (now - demo_last_time >= 350) {
          demo_last_time = now;
          demo_flag = !demo_flag;
          shift595_set_all(demo_flag);
        }
      }
      break;
    }

    case MODE_SO_LE: {
      // Hiệu ứng sáng, tắt so le chẵn - lẻ (tự động chuyển mượt 128 mức khi bật oe_fade)
      uint16_t rate = (t0 < 100) ? 250 : (uint16_t)(t0 * 2);
      if (now - demo_last_time >= rate) {
        demo_last_time = now;
        demo_flag = !demo_flag;
        memset(led_buffer, 0, sizeof(led_buffer));
        for (uint8_t i = 0; i < N; i++) {
          bool on = demo_flag ? (i % 2 == 0) : (i % 2 != 0);
          if (on) {
            led_buffer[i / 8] |= (1 << (i % 8));
          }
        }
        shift595_update();
      }
      break;
    }

    case MODE_AUTO_DEMO: {
      // Chế độ 10: Chạy tuần hoàn toàn bộ các chế độ theo thứ tự:
      //   1. Mode 3: Xếp hình từ dưới lên (1 lần)
      //   2. Mode 6: Sao Băng từ trên xuống (5 lần)
      //   3. Mode 4: Xếp hình từ trên xuống (1 lần)
      //   4. Mode 5: Sao Băng từ dưới lên (5 lần)
      //   5. Mode 7: Chớp nháy đồng bộ (5 lần)
      //   6. Mode 8: Sáng, tắt so le chẵn lẻ (10 lần)
      //   -> Lặp lại từ bước 1
      static uint8_t auto_sub = 0;
      static uint8_t auto_cnt = 0;
      static uint8_t xep_sub_phase = 0;
      static uint8_t stacked_count = 0;
      static int16_t drop_idx = 0;

      static uint8_t last_check_mode = 0;
      if (last_check_mode != config.mode) {
        last_check_mode = config.mode;
        auto_sub = 0;
        auto_cnt = 0;
        xep_sub_phase = 0;
        stacked_count = 0;
        drop_idx = 0;
        demo_phase = 0;
        demo_step = 0;
        demo_last_time = now;
        demo_flag = false;
        shift595_clear_all();
      }

      switch (auto_sub) {
        // --- 1. Mode 3: Xếp hình từ dưới lên (Chạy 1 lần) ---
        case 0: {
          uint16_t xep_speed = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 40;
          uint16_t unstack_speed = (config.t1 >= 20 && config.t1 <= 5000) ? config.t1 : 60;
          uint16_t hold_full_time = (config.t2 >= 500 && config.t2 <= 3000) ? config.t2 : 1200;

          if (xep_sub_phase == 0) {
            if (now - demo_last_time >= xep_speed) {
              demo_last_time = now;
              memset(led_buffer, 0, sizeof(led_buffer));
              for (uint8_t i = N - stacked_count; i < N; i++) {
                led_buffer[i / 8] |= (1 << (i % 8));
              }
              if (drop_idx < (int16_t)(N - stacked_count)) {
                led_buffer[drop_idx / 8] |= (1 << (drop_idx % 8));
              }
              shift595_update();

              if (drop_idx >= (int16_t)(N - stacked_count - 1)) {
                stacked_count++;
                drop_idx = 0;
                if (stacked_count >= N) {
                  shift595_set_all(true);
                  xep_sub_phase = 1;
                  demo_last_time = now;
                }
              } else {
                drop_idx++;
              }
            }
          } else if (xep_sub_phase == 1) {
            if (now - demo_last_time >= hold_full_time) {
              xep_sub_phase = 2;
              drop_idx = 0;
              demo_last_time = now;
            }
          } else if (xep_sub_phase == 2) {
            if (now - demo_last_time >= unstack_speed) {
              demo_last_time = now;
              drop_idx++;
              if (drop_idx <= N) {
                shift595_set_pin(drop_idx - 1, false);
              }
              if (drop_idx >= N) {
                shift595_clear_all();
                xep_sub_phase = 3;
                demo_last_time = now;
              }
            }
          } else if (xep_sub_phase == 3) {
            if (now - demo_last_time >= 400) {
              auto_cnt++;
              stacked_count = 0;
              drop_idx = 0;
              xep_sub_phase = 0;
              demo_last_time = now;
              shift595_clear_all();

              if (auto_cnt >= 1) {
                auto_sub = 1; // Chuyển sang Mode 6: Sao Băng từ trên xuống (5 lần)
                auto_cnt = 0;
                demo_phase = 0;
                demo_step = 0;
              }
            }
          }
          break;
        }

        // --- 2. Mode 6: Sao Băng từ trên xuống (Chạy 5 lần) ---
        case 1: {
          uint16_t meteor_speed = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 45;
          const uint16_t METEOR_PAUSE = 400;
          uint8_t tail_len = (config.meteor_leds >= 1 && config.meteor_leds <= 15) ? config.meteor_leds : 5;

          if (demo_phase == 0) {
            if (now - demo_last_time >= meteor_speed) {
              demo_last_time = now;
              demo_step++;

              if (demo_step < N + tail_len) {
                memset(led_buffer, 0, sizeof(led_buffer));
                for (uint8_t k = 0; k < tail_len; k++) {
                  int pos = (N - 1 - demo_step) + k;
                  if (pos >= 0 && pos < N) {
                    led_buffer[pos / 8] |= (1 << (pos % 8));
                  }
                }
                shift595_update();
              } else {
                shift595_set_all(false);
                demo_phase = 1;
                demo_last_time = now;
              }
            }
          } else {
            if (now - demo_last_time >= METEOR_PAUSE) {
              auto_cnt++;
              demo_phase = 0;
              demo_step = 0;
              demo_last_time = now;

              if (auto_cnt >= 5) {
                auto_sub = 2; // Chuyển sang Mode 4: Xếp hình từ trên xuống (1 lần)
                auto_cnt = 0;
                drop_idx = N - 1;
                stacked_count = 0;
                xep_sub_phase = 0;
              }
            }
          }
          break;
        }

        // --- 3. Mode 4: Xếp hình từ trên xuống (Chạy 1 lần) ---
        case 2: {
          uint16_t xep_speed = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 40;
          uint16_t unstack_speed = (config.t1 >= 20 && config.t1 <= 5000) ? config.t1 : 60;
          uint16_t hold_full_time = (config.t2 >= 500 && config.t2 <= 3000) ? config.t2 : 1200;

          if (xep_sub_phase == 0) {
            if (now - demo_last_time >= xep_speed) {
              demo_last_time = now;
              memset(led_buffer, 0, sizeof(led_buffer));
              for (uint8_t i = 0; i < stacked_count && i < N; i++) {
                led_buffer[i / 8] |= (1 << (i % 8));
              }
              if (drop_idx >= (int16_t)stacked_count && drop_idx < (int16_t)N) {
                led_buffer[drop_idx / 8] |= (1 << (drop_idx % 8));
              }
              shift595_update();

              if (drop_idx <= (int16_t)stacked_count) {
                stacked_count++;
                drop_idx = N - 1;
                if (stacked_count >= N) {
                  shift595_set_all(true);
                  xep_sub_phase = 1;
                  demo_last_time = now;
                }
              } else {
                drop_idx--;
              }
            }
          } else if (xep_sub_phase == 1) {
            if (now - demo_last_time >= hold_full_time) {
              xep_sub_phase = 2;
              drop_idx = 0;
              demo_last_time = now;
            }
          } else if (xep_sub_phase == 2) {
            if (now - demo_last_time >= unstack_speed) {
              demo_last_time = now;
              drop_idx++;
              if (drop_idx <= N) {
                shift595_set_pin(N - drop_idx, false);
              }
              if (drop_idx >= N) {
                shift595_clear_all();
                xep_sub_phase = 3;
                demo_last_time = now;
              }
            }
          } else if (xep_sub_phase == 3) {
            if (now - demo_last_time >= 400) {
              auto_cnt++;
              stacked_count = 0;
              drop_idx = N - 1;
              xep_sub_phase = 0;
              demo_last_time = now;
              shift595_clear_all();

              if (auto_cnt >= 1) {
                auto_sub = 3; // Chuyển sang Mode 5: Sao Băng từ dưới lên (5 lần)
                auto_cnt = 0;
                demo_phase = 0;
                demo_step = 0;
              }
            }
          }
          break;
        }

        // --- 4. Mode 5: Sao Băng từ dưới lên (Chạy 5 lần) ---
        case 3: {
          uint16_t meteor_speed = (config.t0 >= 20 && config.t0 <= 5000) ? config.t0 : 45;
          const uint16_t METEOR_PAUSE = 400;
          uint8_t tail_len = (config.meteor_leds >= 1 && config.meteor_leds <= 15) ? config.meteor_leds : 5;

          if (demo_phase == 0) {
            if (now - demo_last_time >= meteor_speed) {
              demo_last_time = now;
              demo_step++;

              if (demo_step < N + tail_len) {
                memset(led_buffer, 0, sizeof(led_buffer));
                for (uint8_t k = 0; k < tail_len; k++) {
                  int pos = demo_step - k;
                  if (pos >= 0 && pos < N) {
                    led_buffer[pos / 8] |= (1 << (pos % 8));
                  }
                }
                shift595_update();
              } else {
                shift595_set_all(false);
                demo_phase = 1;
                demo_last_time = now;
              }
            }
          } else {
            if (now - demo_last_time >= METEOR_PAUSE) {
              auto_cnt++;
              demo_phase = 0;
              demo_step = 0;
              demo_last_time = now;

              if (auto_cnt >= 5) {
                auto_sub = 4; // Chuyển sang Mode 7: Chớp nháy đồng bộ (5 lần)
                auto_cnt = 0;
                demo_flag = false;
              }
            }
          }
          break;
        }

        // --- 5. Mode 7: Chớp nháy đồng bộ (Chớp nháy 5 lần) ---
        case 4: {
          if (now - demo_last_time >= 350) {
            demo_last_time = now;
            demo_flag = !demo_flag;
            shift595_set_all(demo_flag);
            auto_cnt++;

            if (auto_cnt >= 10) { // 5 chu kỳ Bật - Tắt đầy đủ
              shift595_set_all(false);
              auto_sub = 5; // Chuyển sang Mode 8: So le chẵn lẻ (10 lần)
              auto_cnt = 0;
              demo_flag = false;
              demo_last_time = now;
            }
          }
          break;
        }

        // --- 6. Mode 8: Sáng, tắt so le chẵn lẻ (Chạy 10 lần) ---
        case 5: {
          uint16_t rate = (t0 < 100) ? 250 : (t0 > 400 ? 400 : t0 * 2);
          if (now - demo_last_time >= rate) {
            demo_last_time = now;
            demo_flag = !demo_flag;
            memset(led_buffer, 0, sizeof(led_buffer));
            for (uint8_t i = 0; i < N; i++) {
              bool on = demo_flag ? (i % 2 == 0) : (i % 2 != 0);
              if (on) {
                led_buffer[i / 8] |= (1 << (i % 8));
              }
            }
            shift595_update();
            auto_cnt++;

            if (auto_cnt >= 20) { // 10 chu kỳ đổi bên chẵn/lẻ đầy đủ (20 nhịp)
              shift595_set_all(false);
              auto_sub = 6; // Chuyển sang Mode 11: Hô hấp tăng giảm độ sáng PWM chân OE (3 chu kỳ)
              auto_cnt = 0;
              demo_phase = 0;
              demo_step = 0;
              demo_last_time = now;
              demo_flag = true;
            }
          }
          break;
        }

        // --- 7. Mode 11: Hô hấp / Tăng giảm độ sáng mượt qua chân OE (3 chu kỳ) ---
        case 6: {
          shift595_set_all(true);
          uint8_t max_raw = shift595_pct_to_raw(config.step_brightness);
          if (max_raw < 20) max_raw = 20;
          if (now - demo_last_time >= 16) {
            demo_last_time = now;
            if (demo_flag) {
              demo_step += 4;
              if (demo_step >= max_raw) {
                demo_step = max_raw;
                demo_flag = false;
              }
            } else {
              demo_step -= 4;
              if (demo_step <= 4) {
                demo_step = 4;
                demo_flag = true;
                auto_cnt++;
              }
            }
            shift595_set_brightness_raw((uint8_t)demo_step);

            if (auto_cnt >= 3) {
              shift595_set_brightness_pct(config.step_brightness);
              shift595_clear_all();
              auto_sub = 7; // Chuyển sang Mode 12: Hai đầu chạy vào giữa & tỏa ra (3 lần)
              auto_cnt = 0;
              demo_phase = 0;
              demo_step = 0;
              demo_last_time = now;
            }
          }
          break;
        }

        // --- 8. Mode 12: Hai đầu chạy vào giữa & tỏa ngược ra (3 lần) ---
        case 7: {
          uint16_t spd = (t0 >= 20 && t0 <= 5000) ? t0 : 80;
          int16_t half = (N + 1) / 2;
          if (now - demo_last_time >= spd) {
            demo_last_time = now;
            if (demo_phase == 0) {
              if (demo_step < half) {
                shift595_set_pin(demo_step, true, false);
                shift595_set_pin(N - 1 - demo_step, true, true);
                demo_step++;
              } else {
                demo_phase = 1;
                demo_step = half - 1;
              }
            } else {
              if (demo_step >= 0) {
                shift595_set_pin(demo_step, false, false);
                shift595_set_pin(N - 1 - demo_step, false, true);
                demo_step--;
              } else {
                demo_phase = 0;
                demo_step = 0;
                auto_cnt++;
                if (auto_cnt >= 3) {
                  shift595_clear_all();
                  auto_sub = 8; // Chuyển sang Mode 15: Dội qua lại lên - xuống (3 lần)
                  auto_cnt = 0;
                  demo_step = 0;
                  demo_flag = true;
                }
              }
            }
          }
          break;
        }

        // --- 9. Mode 15: Vệt sáng dội qua lại lên - xuống (3 lần) ---
        case 8: {
          uint16_t spd = (t0 >= 20 && t0 <= 5000) ? t0 : 50;
          uint8_t bar_len = (config.meteor_leds >= 1 && config.meteor_leds <= 15) ? config.meteor_leds : 4;
          if (bar_len > N) bar_len = N;
          if (now - demo_last_time >= spd) {
            demo_last_time = now;
            memset(led_buffer, 0, sizeof(led_buffer));
            for (uint8_t k = 0; k < bar_len; k++) {
              int16_t p = demo_step + k;
              if (p >= 0 && p < N) {
                led_buffer[p / 8] |= (1 << (p % 8));
              }
            }
            shift595_update();

            if (demo_flag) {
              demo_step++;
              if (demo_step >= (int16_t)(N - bar_len)) {
                demo_step = (int16_t)(N - bar_len);
                demo_flag = false;
              }
            } else {
              demo_step--;
              if (demo_step <= 0) {
                demo_step = 0;
                demo_flag = true;
                auto_cnt++;
                if (auto_cnt >= 3) {
                  // Quay lại từ đầu: Mode 3 Xếp hình từ dưới lên
                  shift595_clear_all();
                  auto_sub = 0;
                  auto_cnt = 0;
                  xep_sub_phase = 0;
                  stacked_count = 0;
                  drop_idx = 0;
                  demo_phase = 0;
                  demo_step = 0;
                  demo_last_time = now;
                  demo_flag = false;
                }
              }
            }
          }
          break;
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 11: HÔ HẤP / TĂNG GIẢM ĐỘ SÁNG MƯỢT BẰNG PWM CHÂN OE
    // -------------------------------------------------------------
    case MODE_BREATHING_OE: {
      shift595_set_all(true);
      uint8_t max_raw = shift595_pct_to_raw(config.step_brightness);
      if (max_raw < 15) max_raw = 15;

      // Điều chỉnh tốc độ thở dựa theo t0 (20ms..1000ms -> interval 6ms..45ms)
      uint16_t breath_ms = (t0 < 40) ? 8 : ((t0 > 800) ? 40 : (uint16_t)(t0 / 12 + 5));
      if (now - demo_last_time >= breath_ms) {
        demo_last_time = now;
        if (demo_phase == 0) {
          demo_step += 3;
          if (demo_step >= max_raw) {
            demo_step = max_raw;
            demo_phase = 1;
          }
        } else {
          demo_step -= 3;
          if (demo_step <= 3) {
            demo_step = 3;
            demo_phase = 0;
          }
        }
        shift595_set_brightness_raw((uint8_t)demo_step);
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 12: HAI ĐẦU CHẠY VÀO GIỮA & TỎA NGƯỢC RA HAI ĐẦU
    // -------------------------------------------------------------
    case MODE_CENTER_MEET: {
      int16_t half = (N + 1) / 2;
      if (demo_phase == 0) {
        // Sáng dồn từ 2 đầu vào tâm theo t0
        if (now - demo_last_time >= t0) {
          demo_last_time = now;
          if (demo_step < half) {
            shift595_set_pin(demo_step, true, false);
            shift595_set_pin(N - 1 - demo_step, true, true);
            demo_step++;
          } else {
            demo_phase = 1;
            demo_last_time = now;
          }
        }
      } else if (demo_phase == 1) {
        // Giữ sáng ngắn ở giữa chu kỳ
        uint16_t pause_ms = (t2 > 2000) ? 1000 : (t2 / 2);
        if (now - demo_last_time >= pause_ms) {
          demo_phase = 2;
          demo_step = half - 1;
          demo_last_time = now;
        }
      } else if (demo_phase == 2) {
        // Tắt tỏa ra từ tâm về 2 đầu theo t1
        if (now - demo_last_time >= t1) {
          demo_last_time = now;
          if (demo_step >= 0) {
            shift595_set_pin(demo_step, false, false);
            shift595_set_pin(N - 1 - demo_step, false, true);
            demo_step--;
          } else {
            demo_phase = 3;
            demo_last_time = now;
          }
        }
      } else {
        if (now - demo_last_time >= 400) {
          demo_phase = 0;
          demo_step = 0;
          demo_last_time = now;
        }
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 13: SÓNG LED CHẠY ĐUỔI LIÊN TỤC (WAVE CHASE)
    // -------------------------------------------------------------
    case MODE_WAVE_CHASE: {
      uint8_t block_len = (config.meteor_leds >= 1 && config.meteor_leds <= 15) ? config.meteor_leds : 4;
      uint8_t period_len = block_len * 2;
      if (period_len < 2) period_len = 2;

      if (now - demo_last_time >= t0) {
        demo_last_time = now;
        memset(led_buffer, 0, sizeof(led_buffer));
        for (uint8_t i = 0; i < N; i++) {
          uint8_t mod = (uint8_t)((i + period_len - (demo_step % period_len)) % period_len);
          if (mod < block_len) {
            led_buffer[i / 8] |= (1 << (i % 8));
          }
        }
        shift595_update();
        demo_step = (demo_step + 1) % period_len;
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 14: LẤP LÁNH NGẪU NHIÊN (RANDOM SPARKLE)
    // -------------------------------------------------------------
    case MODE_RANDOM_SPARKLE: {
      if (now - demo_last_time >= t0) {
        demo_last_time = now;
        // Đảo ngẫu nhiên 2-3 bậc mỗi nhịp, giữ tỷ lệ sáng khoảng 35-55%
        uint8_t toggles = (N >= 16) ? 3 : 2;
        for (uint8_t k = 0; k < toggles; k++) {
          uint8_t idx = (uint8_t)random(N);
          bool cur = shift595_get_pin(idx);
          shift595_set_pin(idx, !cur, false);
        }
        shift595_update();
      }
      break;
    }

    // -------------------------------------------------------------
    // CHẾ ĐỘ 15: VỆT SÁNG DỘI QUA LẠI LÊN - XUỐNG (BOUNCE SCANNER)
    // -------------------------------------------------------------
    case MODE_BOUNCE_SCANNER: {
      uint8_t bar_len = (config.meteor_leds >= 1 && config.meteor_leds <= 15) ? config.meteor_leds : 5;
      if (bar_len > N) bar_len = N;
      if (bar_len < 1) bar_len = 1;

      if (now - demo_last_time >= t0) {
        demo_last_time = now;
        memset(led_buffer, 0, sizeof(led_buffer));
        for (uint8_t k = 0; k < bar_len; k++) {
          int16_t p = demo_step + k;
          if (p >= 0 && p < N) {
            led_buffer[p / 8] |= (1 << (p % 8));
          }
        }
        shift595_update();

        if (!demo_flag) {
          demo_step++;
          if (demo_step >= (int16_t)(N - bar_len)) {
            demo_step = (int16_t)(N - bar_len);
            demo_flag = true;
          }
        } else {
          demo_step--;
          if (demo_step <= 0) {
            demo_step = 0;
            demo_flag = false;
          }
        }
      }
      break;
    }
  }
}

// ====================================================================
// 5. CÁC ĐƯỜNG DẪN WEB SERVER & CAPTIVE PORTAL
// ====================================================================

// Kiểm tra xem chuỗi host có phải là địa chỉ IP không (loại bỏ port nếu có) - Zero-allocation
bool isIpAddress(const char* str) {
  if (!str) return false;
  while (*str && *str != ':') {
    if (*str != '.' && (*str < '0' || *str > '9')) {
      return false;
    }
    str++;
  }
  return true;
}

// Bộ đệm tĩnh dùng chung cho phản hồi JSON API -> 0 bytes Stack, 0 cấp phát Heap động!
static char api_json_buf[400];

// Xử lý Captive Portal chuyển hướng tự động khi kết nối vào mạng WiFi (Zero-allocation)
bool handleCaptivePortal() {
  const String& host = server.hostHeader();
  const char* host_c = host.c_str();
  // Nếu host không phải địa chỉ IP 192.168.4.1 của ESP
  if (!isIpAddress(host_c) && strstr_P(host_c, PSTR("192.168.4.1")) == NULL) {
    server.sendHeader(F("Location"), F("http://192.168.4.1/"), true);
    server.sendHeader(F("Connection"), F("close"));
    server.send_P(302, PSTR("text/plain"), PSTR(""));
    return true;
  }
  return false;
}

void handleRoot() {
  server.sendHeader(F("Cache-Control"), F("no-cache, no-store, must-revalidate"));
  server.sendHeader(F("Pragma"), F("no-cache"));
  server.sendHeader(F("Expires"), F("-1"));
  server.sendHeader(F("Connection"), F("close"));
  server.send_P(200, PSTR("text/html; charset=utf-8"), webpage);
}

// Tự động chuyển hướng hoặc mở ngay webpage khi người dùng nhập địa chỉ IP hoặc đường dẫn bất kỳ
void handleNotFound() {
  if (handleCaptivePortal()) {
    return;
  }

  const String& uriStr = server.uri();
  const char* uri = uriStr.c_str();
  // Xử lý các probe endpoint kiểm tra kết nối mạng của Android, iOS, Windows -> Phản hồi 302 gọn nhẹ
  if (strstr_P(uri, PSTR("generate_204")) || strstr_P(uri, PSTR("gen_204")) ||
      strstr_P(uri, PSTR("hotspot-detect")) || strstr_P(uri, PSTR("canonical")) ||
      strstr_P(uri, PSTR("connecttest")) || strstr_P(uri, PSTR("ncsi"))) {
    server.sendHeader(F("Location"), F("http://192.168.4.1/"), true);
    server.sendHeader(F("Connection"), F("close"));
    server.send_P(302, PSTR("text/plain"), PSTR(""));
    return;
  }

  // Tự động mở webpage cho tất cả các request không khớp
  handleRoot();
}

void handleApiGetConfig() {
  bool authOk = (getChipAuthMask() == 0xFFU);
  // Dùng static buffer + sendContent (0 byte stack, 0 byte copy String trên Heap)
  int len = snprintf_P(api_json_buf, sizeof(api_json_buf),
    PSTR("{\"chipAuth\":%s,\"mode\":%u,\"number_step\":%u,\"t0\":%u,\"t1\":%u,\"t2\":%u,\"meteor_leds\":%u,"
         "\"step_brightness\":%u,\"oe_fade\":%u,\"fade_time\":%u,"
         "\"ws_mode\":%u,\"ws_num_leds\":%u,\"ws_color_order\":%u,\"ws_brightness\":%u,"
         "\"ws_speed\":%u,\"ws_r\":%u,\"ws_g\":%u,\"ws_b\":%u,"
         "\"t0_step_on\":%u,\"t0_step_off\":%u,\"t1_hold\":%u,"
         "\"free_heap\":%u,\"max_block\":%u,\"heap_frag\":%u}"),
    authOk ? "true" : "false",
    config.mode, config.number_step, config.t0, config.t1, config.t2, config.meteor_leds,
    config.step_brightness, config.oe_fade, config.fade_time,
    config.ws_mode, config.ws_num_leds, config.ws_color_order, config.ws_brightness,
    config.ws_speed, config.ws_r, config.ws_g, config.ws_b,
    config.t0, config.t1, config.t2,
    (unsigned int)ESP.getFreeHeap(), (unsigned int)ESP.getMaxFreeBlockSize(), ESP.getHeapFragmentation()
  );
  if (len < 0) len = 0;
  if ((size_t)len >= sizeof(api_json_buf)) len = (int)(sizeof(api_json_buf) - 1);

  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.sendHeader(F("Connection"), F("close"));
  server.setContentLength((size_t)len);
  server.send_P(200, PSTR("application/json"), PSTR(""));
  server.sendContent(api_json_buf, (size_t)len);
}

// Áp dụng các tham số cấu hình từ chuỗi JSON vào RAM và phần cứng tức thì (không ghi Flash)
void applyConfigFromJson(const char* body) {
  int mode = getJsonInt(body, "mode", -1);
  if (mode >= 1 && mode <= MAX_RUN_MODE) config.mode = (uint8_t)mode;

  int steps = getJsonInt(body, "number_step", -1);
  if (steps >= 1 && steps <= MAX_STEPS) config.number_step = (uint8_t)steps;

  // t0: Thời gian sáng từng bậc
  int t0_val = getJsonInt(body, "t0", -1);
  if (t0_val < 0) t0_val = getJsonInt(body, "t0_step_on", -1);
  if (t0_val >= 20 && t0_val <= 5000) config.t0 = (uint16_t)t0_val;

  // t1: Thời gian tắt từng bậc
  int t1_val = getJsonInt(body, "t1", -1);
  if (t1_val < 0) t1_val = getJsonInt(body, "t0_step_off", -1);
  if (t1_val >= 20 && t1_val <= 5000) config.t1 = (uint16_t)t1_val;

  // t2: Thời gian sáng sau khi rời cầu thang
  int t2_val = getJsonInt(body, "t2", -1);
  if (t2_val < 0) t2_val = getJsonInt(body, "t1_hold", -1);
  if (t2_val >= 500 && t2_val <= 60000) config.t2 = (uint16_t)t2_val;

  // meteor_leds: Số LED sao băng / khối sóng
  int ml = getJsonInt(body, "meteor_leds", -1);
  if (ml >= 1 && ml <= 15) config.meteor_leds = (uint8_t)ml;

  // Điều khiển PWM chân OE (độ sáng LED bậc cầu thang & Soft Fade)
  int sb = getJsonInt(body, "step_brightness", -1);
  if (sb >= 5 && sb <= 100) {
    config.step_brightness = (uint8_t)sb;
    if (config.mode != MODE_BREATHING_OE) {
      shift595_set_brightness_pct(config.step_brightness);
    }
  }
  int of = getJsonInt(body, "oe_fade", -1);
  if (of == 0 || of == 1) {
    config.oe_fade = (uint8_t)of;
    if (config.oe_fade == 0) {
      shift595_update(true);
      if (config.mode != MODE_BREATHING_OE) {
        shift595_set_brightness_pct(config.step_brightness);
      }
    }
  }
  int ft = getJsonInt(body, "fade_time", -1);
  if (ft >= 100 && ft <= 1500) config.fade_time = (uint16_t)ft;

  // Điều khiển LED chạy viền WS2812B / tương tự
  int wm = getJsonInt(body, "ws_mode", -1);
  if (wm >= 0 && wm <= MAX_WS_MODE) config.ws_mode = (uint8_t)wm;

  int wn = getJsonInt(body, "ws_num_leds", -1);
  if (wn >= 1 && wn <= MAX_WS_LEDS) config.ws_num_leds = (uint16_t)wn;

  int wo = getJsonInt(body, "ws_color_order", -1);
  if (wo >= 0 && wo <= WS_ORDER_RBG) config.ws_color_order = (uint8_t)wo;

  int wb = getJsonInt(body, "ws_brightness", -1);
  if (wb >= 0 && wb <= 255) config.ws_brightness = (uint8_t)wb;

  int ws = getJsonInt(body, "ws_speed", -1);
  if (ws >= 10 && ws <= 100) config.ws_speed = (uint8_t)ws;

  int wr = getJsonInt(body, "ws_r", -1);
  if (wr >= 0 && wr <= 255) config.ws_r = (uint8_t)wr;

  int wg = getJsonInt(body, "ws_g", -1);
  if (wg >= 0 && wg <= 255) config.ws_g = (uint8_t)wg;

  int wb_col = getJsonInt(body, "ws_b", -1);
  if (wb_col >= 0 && wb_col <= 255) config.ws_b = (uint8_t)wb_col;
}

// API chỉnh trực tiếp độ sáng OE / màu & hiệu ứng WS2812B thời gian thực (không ghi Flash, không cấp phát String thừa)
void handleApiLive() {
  if (getChipAuthMask() == 0x00U) {
    server.sendHeader(F("Connection"), F("close"));
    server.send_P(403, PSTR("application/json"), PSTR("{\"status\":\"unauthorized_chip\"}"));
    return;
  }
  if (server.hasArg(F("plain"))) {
    const String& bodyRef = server.arg(F("plain"));
    if (bodyRef.length() <= 512) {
      applyConfigFromJson(bodyRef.c_str());
    }
  }
  server.sendHeader(F("Connection"), F("close"));
  server.send_P(200, PSTR("application/json"), PSTR("{\"success\":true}"));
}

void handleApiPostConfig() {
  if (getChipAuthMask() == 0x00U) {
    server.sendHeader(F("Connection"), F("close"));
    server.send_P(403, PSTR("application/json"), PSTR("{\"status\":\"unauthorized_chip\"}"));
    return;
  }
  bool shouldReboot = false;

  if (server.hasArg(F("plain"))) {
    const String& bodyRef = server.arg(F("plain"));
    if (bodyRef.length() > 512) {
      server.sendHeader(F("Connection"), F("close"));
      server.send_P(413, PSTR("application/json"), PSTR("{\"success\":false}"));
      return;
    }
    const char* body = bodyRef.c_str();
    applyConfigFromJson(body);

    int rb = getJsonInt(body, "reboot", 1);
    if (rb == 1) shouldReboot = true;

    eeprom_save();
    server.sendHeader(F("Connection"), F("close"));
    if (shouldReboot) {
      server.send_P(200, PSTR("application/json"), PSTR("{\"success\":true,\"reboot\":true}"));
      should_restart = true;
      restart_start_time = millis();
    } else {
      server.send_P(200, PSTR("application/json"), PSTR("{\"success\":true,\"reboot\":false}"));
    }
    return;
  }

  // Fallback URL-encoded duyệt 1 vòng không cấp phát String tạm (Zero-allocation)
  shouldReboot = true;
  int argc = server.args();
  for (int i = 0; i < argc; i++) {
    const char* k = server.argName(i).c_str();
    int v = atoi(server.arg(i).c_str());
    if (strcmp_P(k, PSTR("mode")) == 0 && v >= 1 && v <= MAX_RUN_MODE) config.mode = (uint8_t)v;
    else if (strcmp_P(k, PSTR("number_step")) == 0 && v >= 1 && v <= MAX_STEPS) config.number_step = (uint8_t)v;
    else if (strcmp_P(k, PSTR("meteor_leds")) == 0 && v >= 1 && v <= 15) config.meteor_leds = (uint8_t)v;
    else if ((strcmp_P(k, PSTR("t0")) == 0 || strcmp_P(k, PSTR("t0_step_on")) == 0) && v >= 20 && v <= 5000) config.t0 = (uint16_t)v;
    else if ((strcmp_P(k, PSTR("t1")) == 0 || strcmp_P(k, PSTR("t0_step_off")) == 0) && v >= 20 && v <= 5000) config.t1 = (uint16_t)v;
    else if ((strcmp_P(k, PSTR("t2")) == 0 || strcmp_P(k, PSTR("t1_hold")) == 0) && v >= 500 && v <= 60000) config.t2 = (uint16_t)v;
    else if (strcmp_P(k, PSTR("step_brightness")) == 0 && v >= 5 && v <= 100) {
      config.step_brightness = (uint8_t)v;
      shift595_set_brightness_pct(config.step_brightness);
    }
    else if (strcmp_P(k, PSTR("oe_fade")) == 0 && (v == 0 || v == 1)) config.oe_fade = (uint8_t)v;
    else if (strcmp_P(k, PSTR("fade_time")) == 0 && v >= 100 && v <= 1500) config.fade_time = (uint16_t)v;
    else if (strcmp_P(k, PSTR("ws_mode")) == 0 && v >= 0 && v <= MAX_WS_MODE) config.ws_mode = (uint8_t)v;
    else if (strcmp_P(k, PSTR("ws_num_leds")) == 0 && v >= 1 && v <= MAX_WS_LEDS) config.ws_num_leds = (uint16_t)v;
    else if (strcmp_P(k, PSTR("ws_color_order")) == 0 && v >= 0 && v <= WS_ORDER_RBG) config.ws_color_order = (uint8_t)v;
    else if (strcmp_P(k, PSTR("ws_brightness")) == 0 && v >= 0 && v <= 255) config.ws_brightness = (uint8_t)v;
    else if (strcmp_P(k, PSTR("ws_speed")) == 0 && v >= 10 && v <= 100) config.ws_speed = (uint8_t)v;
    else if (strcmp_P(k, PSTR("reboot")) == 0) shouldReboot = (v == 1);
  }

  eeprom_save();
  server.sendHeader(F("Connection"), F("close"));
  if (shouldReboot) {
    server.send_P(200, PSTR("application/json"), PSTR("{\"success\":true,\"reboot\":true}"));
    should_restart = true;
    restart_start_time = millis();
  } else {
    server.send_P(200, PSTR("application/json"), PSTR("{\"success\":true,\"reboot\":false}"));
  }
}

void handleApiTrigger() {
  if (getChipAuthMask() == 0x00U) {
    server.sendHeader(F("Connection"), F("close"));
    server.send_P(403, PSTR("application/json"), PSTR("{\"status\":\"unauthorized_chip\"}"));
    return;
  }
  if (server.hasArg(F("plain"))) {
    const String& bodyRef = server.arg(F("plain"));
    if (bodyRef.length() <= 128) {
      char action[16];
      if (getJsonStr(bodyRef.c_str(), "action", action, sizeof(action))) {
        if (strcmp_P(action, PSTR("up")) == 0) {
          if (config.mode != MODE_SMART_SENSOR) config.mode = MODE_SMART_SENSOR;
          event_ss1_trigger = true;
        } else if (strcmp_P(action, PSTR("down")) == 0) {
          if (config.mode != MODE_SMART_SENSOR) config.mode = MODE_SMART_SENSOR;
          event_ss2_trigger = true;
        } else if (strcmp_P(action, PSTR("both")) == 0) {
          if (config.mode != MODE_SMART_SENSOR) config.mode = MODE_SMART_SENSOR;
          event_ss1_trigger = true;
          event_ss2_trigger = true;
        } else if (strcmp_P(action, PSTR("off")) == 0) {
          stair_state = STATE_IDLE;
          fade_step = 0;
          shift595_set_all(false);
          shift595_set_brightness_pct(config.step_brightness);
          if (config.ws_mode == WS_MODE_SYNC_SOLID || config.ws_mode == WS_MODE_SYNC_RAINBOW) {
            ws2812_clear(true);
          }
        }
      }
    }
  }
  server.sendHeader(F("Connection"), F("close"));
  server.send_P(200, PSTR("application/json"), PSTR("{\"success\":true}"));
}

void handleApiReboot() {
  server.sendHeader(F("Connection"), F("close"));
  server.send_P(200, PSTR("application/json"), PSTR("{\"success\":true}"));
  should_restart = true;
  restart_start_time = millis();
}

void setupWebServer() {
  // Bỏ qua favicon và đóng socket ngay để không giữ bộ đệm TCP thừa
  server.on(F("/favicon.ico"), HTTP_GET, []() {
    server.sendHeader(F("Connection"), F("close"));
    server.send_P(204, PSTR("text/plain"), PSTR(""));
  });

  // Trang chủ & các đường dẫn alias
  server.on(F("/"), HTTP_GET, handleRoot);
  server.on(F("/index.html"), HTTP_GET, handleRoot);
  server.on(F("/config"), HTTP_GET, handleRoot);
  server.on(F("/Config"), HTTP_GET, handleRoot);
  server.on(F("/login"), HTTP_GET, handleRoot);

  // Web API
  server.on(F("/api/config"), HTTP_GET, handleApiGetConfig);
  server.on(F("/api/config"), HTTP_POST, handleApiPostConfig);
  server.on(F("/api/live"), HTTP_POST, handleApiLive);
  server.on(F("/api/trigger"), HTTP_POST, handleApiTrigger);
  server.on(F("/api/reboot"), HTTP_POST, handleApiReboot);

  // Tương thích ngược đường dẫn cũ
  server.on(F("/sendweb"), HTTP_GET, handleApiGetConfig);
  server.on(F("/Config"), HTTP_POST, handleApiPostConfig);

  // Tự động mở webpage hoặc chuyển hướng Captive Portal cho tất cả request không khớp
  server.onNotFound(handleNotFound);
}
