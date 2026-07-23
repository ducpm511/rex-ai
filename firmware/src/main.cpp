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

unsigned long lastBlink = 0;
unsigned long blinkInterval = 3500;

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n🤖 Khởi động Rex AI Firmware (Board ES3C28P)...");

    // 1. Khởi tạo Màn hình (ILI9341V + FT6336G) & Servo & Audio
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
        display.showStatusText("Cham man hinh / Nhan BOOT de noi!", TFT_GREEN);
    } else {
        Serial.println("\n❌ WiFi Connection Failed!");
        display.showStatusText("Loi WiFi!", TFT_RED);
    }

    lastBlink = millis();
}

void processServerResponse(const String& jsonPayload) {
    // Dùng Filter để bỏ qua trường audio_base64 (tránh chiếm 100KB+ RAM gây lỗi NoMemory)
    JsonDocument filter;
    filter["transcript"] = true;
    filter["answer"] = true;
    filter["emotion"] = true;
    filter["action"] = true;

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, jsonPayload, DeserializationOption::Filter(filter));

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
    display.showStatusText("Cham man hinh / Nhan BOOT de noi!", TFT_GREEN);
    currentState = STATE_IDLE;
}

#include <WiFiClientSecure.h>

void sendAudioToServer(uint8_t* wavData, size_t wavSize) {
    if (!wavData || wavSize <= 44) {
        Serial.println("⚠️ Chưa thu âm được dữ liệu âm thanh!");
        currentState = STATE_IDLE;
        return;
    }

    if (WiFi.status() != WL_CONNECTED) {
        display.showStatusText("Mat ket noi WiFi!", TFT_RED);
        currentState = STATE_IDLE;
        return;
    }

    display.showStatusText("Dang suy nghi...", TFT_YELLOW);
    display.drawFace("thinking");

    WiFiClientSecure client;
    client.setInsecure(); // Tắt kiểm tra SSL cert để kết nối HTTPS cực nhanh và ổn định

    HTTPClient http;
    http.setTimeout(30000); // 30s timeout cho Render khi server vừa thức dậy từ sleep
    http.setReuse(false);

    if (!http.begin(client, SERVER_URL)) {
        Serial.println("❌ HTTPClient.begin thất bại!");
        display.drawFace("sad");
        display.showStatusText("Loi ket noi HTTPS!", TFT_RED);
        currentState = STATE_IDLE;
        return;
    }
    
    // Gửi Multipart Form Data
    String boundary = "------------------------RexAIBoundary";
    http.addHeader("Content-Type", "multipart/form-data; boundary=" + boundary);

    String head = "--" + boundary + "\r\n";
    head += "Content-Disposition: form-data; name=\"file\"; filename=\"voice.wav\"\r\n";
    head += "Content-Type: audio/wav\r\n\r\n";

    String tail = "\r\n--" + boundary + "--\r\n";

    size_t totalLen = head.length() + wavSize + tail.length();

    uint8_t* payload = (uint8_t*)malloc(totalLen);
    if (!payload) {
        Serial.println("Lỗi: Không đủ RAM ghép Multipart payload");
        currentState = STATE_IDLE;
        return;
    }

    memcpy(payload, head.c_str(), head.length());
    memcpy(payload + head.length(), wavData, wavSize);
    memcpy(payload + head.length() + wavSize, tail.c_str(), tail.length());

    // Gửi HTTP Header POST trước
    http.addHeader("Content-Length", String(totalLen));
    int httpCode = http.sendRequest("POST", (uint8_t*)nullptr, totalLen);

    // Stream dữ liệu 60KB theo từng chunk 1024 bytes kèm delay xả TCP socket buffer
    WiFiClient* stream = http.getStreamPtr();
    if (!stream) {
        Serial.println("❌ Lỗi: Không thể lấy stream pointer từ HTTPClient");
        free(payload);
        http.end();
        client.stop();
        display.drawFace("sad");
        display.showStatusText("Loi ket noi SSL!", TFT_RED);
        currentState = STATE_IDLE;
        return;
    }

    size_t offset = 0;
    int retry = 0;
    while (offset < totalLen && retry < 300) {
        size_t chunkSize = (totalLen - offset > 1024) ? 1024 : (totalLen - offset);
        size_t written = stream->write(payload + offset, chunkSize);
        if (written > 0) {
            offset += written;
            retry = 0;
        } else {
            retry++;
            delay(5); // Chờ 5ms để WiFi stack giải phóng TCP buffer
        }
    }
    free(payload);

    if (offset >= totalLen) {
        httpCode = http.getSize(); // Đọc HTTP response code từ server
        if (httpCode == HTTP_CODE_OK || httpCode > 0) {
            String response = http.getString();
            processServerResponse(response);
        } else {
            Serial.printf("HTTP POST Lỗi response code: %d\n", httpCode);
            display.drawFace("sad");
            display.showStatusText("Loi gui Audio!", TFT_RED);
            delay(2000);
            display.drawFace("neutral");
            display.showStatusText("Cham man hinh / Nhan BOOT de noi!", TFT_GREEN);
            currentState = STATE_IDLE;
        }
    } else {
        Serial.println("❌ Stream write quá thời gian cho phép!");
        display.drawFace("sad");
        display.showStatusText("Mat ket noi Server!", TFT_RED);
        currentState = STATE_IDLE;
    }

    http.end();
    client.stop(); // Giải phóng hoàn toàn SSL socket
}

void loop() {
    // 1. Chớp mắt định kỳ ở trạng thái IDLE
    if (currentState == STATE_IDLE && millis() - lastBlink > blinkInterval) {
        display.blink();
        lastBlink = millis();
        blinkInterval = random(2500, 5000);
    }

    // 2. Kích hoạt thu âm bằng Nút BOOT hoặc Chạm cảm ứng FT6336G
    bool isTriggered = (digitalRead(BUTTON_PIN) == LOW || display.isTouched());

    if (isTriggered && currentState == STATE_IDLE) {
        delay(50); // Debounce
        if (digitalRead(BUTTON_PIN) == LOW || display.isTouched()) {
            currentState = STATE_RECORDING;
            display.drawFace("surprised");
            display.showStatusText("Dang nghe...", TFT_RED);
            audio.startRecording();

            // Nhấn/Chạm giữ để thu âm
            while (digitalRead(BUTTON_PIN) == LOW || display.isTouched()) {
                audio.recordChunk();
                delay(10);
            }

            // Nhả nút/thả tay -> Chuyển xử lý
            currentState = STATE_PROCESSING;
            size_t wavSize = 0;
            uint8_t* wavData = audio.finalizeWAV(wavSize);

            sendAudioToServer(wavData, wavSize);
        }
    }
}
