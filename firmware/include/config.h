#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================
// CẤU HÌNH MẠNG & SERVER
// ============================================================
#define WIFI_SSID     "CodeSpace"
#define WIFI_PASSWORD "CodeSpace2024"

// Bật true để chạy Server trên Máy tính cá nhân (Local), false để chạy trên Render (Cloud)
#define USE_LOCAL_SERVER   false

#if USE_LOCAL_SERVER
  #define SERVER_HOST       "192.168.1.169"
  #define SERVER_PORT       8000
  #define USE_SSL           false
  #define SERVER_URL        "http://192.168.1.169:8000/ask-audio"
#else
  #define SERVER_HOST       "rex-ai-mlc3.onrender.com"
//   #define SERVER_PORT       443
  #define USE_SSL           true
  #define SERVER_URL        "https://rex-ai-mlc3.onrender.com/ask-audio"

//   #define SERVER_URL    "https://rex-ai-mlc3.onrender.com/ask-audio"
//   #define SERVER_HOST   "rex-ai-mlc3.onrender.com"
#endif

#define SERVER_PATH       "/ask-audio"
#define SERVER_PATH_TTS   "/tts"

// ============================================================
// CẤU HÌNH NGOẠI VI (PINOUT)
#define BUTTON_PIN         0   // Nút bấm Push-to-talk (mặc định nút BOOT trên ESP32)

// Cảm ứng FT6336G (I2C trên ES3C28P)
#define TOUCH_SDA          16
#define TOUCH_SCL          15
#define TOUCH_RST          18
#define TOUCH_INT          17
#define FT6336_ADDR        0x38

// Servo (Cánh tay) — GPIO trống trên board: IO2, IO3, IO14, IO21
// ⚠️ KHÔNG dùng GPIO 1 (là chân AMP_EN bật/tắt amp loa trên board!)
#define SERVO_LEFT_PIN     2   // Servo tay trái  (cũ: 1 - trùng AMP_EN)
#define SERVO_RIGHT_PIN    3   // Servo tay phải  (cũ: 2)

// Vùng hoạt động an toàn & góc mặc định cho Servo
#define SERVO_LEFT_MIN     45
#define SERVO_LEFT_MAX     105
#define SERVO_LEFT_INIT    55

#define SERVO_RIGHT_MIN    65
#define SERVO_RIGHT_MAX    130
#define SERVO_RIGHT_INIT   110

// ============================================================
// AUDIO: Codec ES8311 TÍCH HỢP TRÊN BOARD (mic + loa qua 1 codec)
// Nguồn pin map: https://www.lcdwiki.com/2.8inch_ESP32-S3_Display
// ES8311 điều khiển qua I2C (chung bus với cảm ứng: SDA=16, SCL=15)
// ============================================================
#define ES8311_I2C_ADDR    0x18
#define I2S_MCLK           4   // Master Clock (BẮT BUỘC với ES8311)
#define I2S_BCLK           5   // Bit Clock
#define I2S_LRCK           7   // L/R Clock (Word Select)
// ⚠️ Chiều dữ liệu theo BSP header (esp32_s3_es3c28p.h):
//    BSP_I2S_DOUT=GPIO8 (ESP32 phát ra codec), BSP_I2S_DSIN=GPIO6 (ESP32 nhận từ codec)
#define I2S_DOUT           8   // ESP32 -> ES8311 (phát loa)
#define I2S_DIN            6   // ES8311 -> ESP32 (thu mic tích hợp)
#define AMP_EN_PIN         1   // Bật amp loa: LOW = bật, HIGH = tắt

// Thẻ nhớ TF/microSD (SDIO 4-bit theo BSP ES3C28P) — dùng cho phát nhạc
// Khi gắn thẻ SD, dùng thư viện SD_MMC với các chân dưới đây:
#define SD_CLK             38
#define SD_CMD             40
#define SD_D0              39
#define SD_D1              41
#define SD_D2              48
#define SD_D3              47

// ============================================================
// CẤU HÌNH BỘ NHỚ & ÂM THANH
// ============================================================
#define SAMPLE_RATE        16000  // 16kHz Mono 16-bit
// Buffer thu âm nằm ở SRAM nội (không PSRAM). Giữ NHỎ để chừa ~30KB RAM liền mạch
// cho bộ giải mã MP3 (libmad) khi phát TTS/nhạc — nếu không sẽ lỗi "Không giải mã được MP3".
#define RECORD_TIME_MAX_SEC 3     // Tối đa 3 giây (96KB)

// Trạng thái Robot (State Machine)
enum RobotState {
    STATE_IDLE,
    STATE_RECORDING,
    STATE_PROCESSING,
    STATE_SPEAKING
};

#endif // CONFIG_H
