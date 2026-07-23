#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================
// CẤU HÌNH MẠNG & SERVER
// ============================================================
#define WIFI_SSID     "CodeSpace"
#define WIFI_PASSWORD "CodeSpace2024"

// Server API Endpoint (Đổi IP máy tính cá nhân khi test local)
// Ví dụ: "http://192.168.1.10:8000/ask-audio"
#define SERVER_URL    "https://rex-ai-mlc3.onrender.com/ask-audio"

// ============================================================
// CẤU HÌNH NGOẠI VI (PINOUT)
#define BUTTON_PIN         0   // Nút bấm Push-to-talk (mặc định nút BOOT trên ESP32)

// Cảm ứng FT6336G (I2C trên ES3C28P)
#define TOUCH_SDA          16
#define TOUCH_SCL          15
#define TOUCH_RST          18
#define TOUCH_INT          17
#define FT6336_ADDR        0x38

// Servo (Cánh tay)
#define SERVO_LEFT_PIN     1   // Servo tay trái
#define SERVO_RIGHT_PIN    2   // Servo tay phải

// I2S Microphone (INMP441 - Thu âm)
#define I2S_MIC_SCK        42  // Serial Clock
#define I2S_MIC_WS         41  // Word Select (L/R)
#define I2S_MIC_SD         40  // Serial Data

// I2S Amplifier (MAX98357A - Phát loa)
#define I2S_AMP_BCLK       5   // Bit Clock (tránh trùng GPIO 17 cảm ứng)
#define I2S_AMP_LRC        6   // Left/Right Clock (tránh trùng GPIO 18 cảm ứng)
#define I2S_AMP_DIN        7   // Data In

// ============================================================
// CẤU HÌNH BỘ NHỚ & ÂM THANH
// ============================================================
#define SAMPLE_RATE        16000  // 16kHz Mono 16-bit
#define RECORD_TIME_MAX_SEC 10    // Tối đa 10 giây thu âm

// Trạng thái Robot (State Machine)
enum RobotState {
    STATE_IDLE,
    STATE_RECORDING,
    STATE_PROCESSING,
    STATE_SPEAKING
};

#endif // CONFIG_H
