#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

#include "config.h"
#include "display_driver.h"
#include "servo_driver.h"
#include "audio_driver.h"

// Khởi tạo các Driver
DisplayDriver display;
ServoDriver servo;
AudioDriver audio;

RobotState currentState = STATE_IDLE;

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n🤖 Khởi động Rex AI Firmware...");

    // 1. Khởi tạo Màn hình & Servo & Audio
    display.init();
    servo.init();
    audio.init();

    display.showStatusText("Dang ket noi WiFi...", TFT_YELLOW);

    // 2. Kết nối WiFi
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    pinMode(BUTTON_PIN, INPUT_PULLUP);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\n✅ WiFi Connected: " + WiFi.localIP().toString());
        display.showStatusText("Cham man hinh de noi!", TFT_GREEN);
    } else {
        Serial.println("\n❌ WiFi Connection Failed!");
        display.showStatusText("Loi WiFi!", TFT_RED);
    }
}

void processServerResponse(const String& jsonPayload) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, jsonPayload);

    if (error) {
        Serial.print("Lỗi Parse JSON từ Server: ");
        Serial.println(error.c_str());
        display.drawFace("sad");
        display.showStatusText("Loi Server!", TFT_RED);
        return;
    }

    const char* transcript = doc["transcript"] | "";
    const char* answer = doc["answer"] | "Xin chào!";
    const char* emotion = doc["emotion"] | "neutral";
    const char* action = doc["action"] | "none";

    Serial.printf("🤖 Response: Text='%s' | Emotion='%s' | Action='%s'\n", answer, emotion, action);

    // 1. Đổi khuôn mặt theo Emotion
    display.drawFace(String(emotion));
    display.showStatusText(answer, TFT_CYAN);

    // 2. Chạy hành động Servo
    currentState = STATE_SPEAKING;
    servo.executeAction(String(action));

    delay(2000);
    display.drawFace("neutral");
    display.showStatusText("Cham man hinh de noi!", TFT_GREEN);
    currentState = STATE_IDLE;
}

void sendAudioToServer(uint8_t* wavData, size_t wavSize) {
    if (WiFi.status() != WL_CONNECTED) {
        display.showStatusText("Mat ket noi WiFi!", TFT_RED);
        currentState = STATE_IDLE;
        return;
    }

    display.showStatusText("Dang suy nghi...", TFT_YELLOW);
    display.drawFace("thinking");

    HTTPClient http;
    http.begin(SERVER_URL);
    
    // Gửi Multipart Form Data
    String boundary = "------------------------RexAIBoundary";
    http.addHeader("Content-Type", "multipart/form-data; boundary=" + boundary);

    String head = "--" + boundary + "\r\n";
    head += "Content-Disposition: form-data; name=\"file\"; filename=\"voice.wav\"\r\n";
    head += "Content-Type: audio/wav\r\n\r\n";

    String tail = "\r\n--" + boundary + "--\r\n";

    size_t totalLen = head.length() + wavSize + tail.length();

    uint8_t* payload = (uint8_t*)ps_malloc(totalLen);
    if (!payload) {
        Serial.println("Lỗi: Không đủ RAM ghép Multipart payload");
        currentState = STATE_IDLE;
        return;
    }

    memcpy(payload, head.c_str(), head.length());
    memcpy(payload + head.length(), wavData, wavSize);
    memcpy(payload + head.length() + wavSize, tail.c_str(), tail.length());

    int httpCode = http.POST(payload, totalLen);
    free(payload);

    if (httpCode == HTTP_CODE_OK) {
        String response = http.getString();
        processServerResponse(response);
    } else {
        Serial.printf("HTTP POST Lỗi: %d (%s)\n", httpCode, http.errorToString(httpCode).c_str());
        display.drawFace("sad");
        display.showStatusText("Loi gui Audio!", TFT_RED);
        delay(2000);
        display.drawFace("neutral");
        display.showStatusText("Cham man hinh de noi!", TFT_GREEN);
        currentState = STATE_IDLE;
    }

    http.end();
}

void loop() {
    // Hỗ trợ cả 2 cách: Chạm màn hình HOẶC Nhấn nút BOOT để nói
    bool isTriggered = (digitalRead(BUTTON_PIN) == LOW || display.isTouched());

    if (isTriggered && currentState == STATE_IDLE) {
        delay(50); // Debounce
        if (digitalRead(BUTTON_PIN) == LOW || display.isTouched()) {
            currentState = STATE_RECORDING;
            display.drawFace("surprised");
            display.showStatusText("Dang nghe...", TFT_RED);
            audio.startRecording();

            // Ấn/Chạm giữ để thu âm
            while (digitalRead(BUTTON_PIN) == LOW || display.isTouched()) {
                audio.recordChunk();
                delay(10);
            }

            // Người dùng nhả tay/thả nút -> Chuyển xử lý
            currentState = STATE_PROCESSING;
            size_t wavSize = 0;
            uint8_t* wavData = audio.finalizeWAV(wavSize);

            sendAudioToServer(wavData, wavSize);
        }
    }
}
