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

void processServerResponse(Stream& body) {
    // Parse TRỰC TIẾP từ stream HTTP thay vì http.getString():
    // response chứa audio_base64 ~100KB+, board KHÔNG có PSRAM nên đọc vào
    // String sẽ bị thiếu/cụt -> lỗi InvalidInput. Filter giúp ArduinoJson
    // đọc-và-bỏ-qua audio_base64 ngay trên stream, chỉ giữ các trường cần.
    JsonDocument filter;
    filter["transcript"] = true;
    filter["answer"] = true;
    filter["emotion"] = true;
    filter["action"] = true;

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, body, DeserializationOption::Filter(filter));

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

// ============================================================
// Stream wrapper giải mã HTTP chunked transfer-encoding NGAY TRÊN
// đường truyền — để ArduinoJson parse response mà không cần nạp
// ~100KB vào String (board không có PSRAM).
// ============================================================
class ChunkedStream : public Stream {
private:
    Stream& src;
    long chunkRemaining = 0;
    bool done = false;

    bool readChunkHeader() {
        String line = src.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) { // CRLF kết thúc chunk trước đó
            line = src.readStringUntil('\n');
            line.trim();
        }
        long size = strtol(line.c_str(), nullptr, 16);
        if (size <= 0) { done = true; return false; }
        chunkRemaining = size;
        return true;
    }

public:
    ChunkedStream(Stream& s) : src(s) { setTimeout(30000); }
    int read() override {
        if (done) return -1;
        if (chunkRemaining == 0 && !readChunkHeader()) return -1;
        int c = src.read();
        if (c >= 0) chunkRemaining--;
        return c;
    }
    int peek() override {
        if (done) return -1;
        if (chunkRemaining == 0 && !readChunkHeader()) return -1;
        return src.peek();
    }
    int available() override { return done ? 0 : src.available(); }
    size_t write(uint8_t) override { return 0; }
};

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

    // Gửi qua raw socket SSL + ghi chunked 1024B (cách này đã được kiểm chứng
    // tránh triệt để lỗi stream write -10 của HTTPClient với payload lớn)
    WiFiClientSecure client;
    client.setInsecure(); // Tắt kiểm tra SSL cert
    client.setTimeout(30000);

    Serial.println("🌐 Đang kết nối HTTPS tới Server Render...");
    if (!client.connect(SERVER_HOST, 443)) {
        Serial.println("❌ Kết nối HTTPS thất bại!");
        display.drawFace("sad");
        display.showStatusText("Loi ket noi SSL!", TFT_RED);
        currentState = STATE_IDLE;
        return;
    }

    String boundary = "------------------------RexAIBoundary";
    String head = "--" + boundary + "\r\n";
    head += "Content-Disposition: form-data; name=\"file\"; filename=\"voice.wav\"\r\n";
    head += "Content-Type: audio/wav\r\n\r\n";
    String tail = "\r\n--" + boundary + "--\r\n";

    size_t totalLen = head.length() + wavSize + tail.length();

    // 1. Gửi HTTP Headers trực tiếp qua socket SSL
    client.print("POST " SERVER_PATH " HTTP/1.1\r\n");
    client.print("Host: " SERVER_HOST "\r\n");
    client.print("User-Agent: ESP32-S3\r\n");
    client.print("Content-Type: multipart/form-data; boundary=" + boundary + "\r\n");
    client.print("Content-Length: " + String(totalLen) + "\r\n");
    client.print("Connection: close\r\n\r\n");

    // 2. Gửi Multipart Head
    client.print(head);

    // 3. Stream WAV theo từng chunk 1024B kèm delay xả TCP socket buffer
    size_t sent = 0;
    while (sent < wavSize && client.connected()) {
        size_t chunkSize = (wavSize - sent > 1024) ? 1024 : (wavSize - sent);
        client.write(wavData + sent, chunkSize);
        sent += chunkSize;
        delay(1);
    }

    // 4. Gửi Multipart Tail
    client.print(tail);

    Serial.println("📩 Đang chờ phản hồi từ Server...");

    // 5. Chờ dữ liệu về (server Render có thể mất vài giây khi mới thức dậy)
    unsigned long startWait = millis();
    while (client.connected() && !client.available() && millis() - startWait < 30000) {
        delay(50);
    }

    // 6. Đọc status line + headers (từng dòng nhỏ, không tốn RAM)
    String statusLine = client.readStringUntil('\n');
    int statusCode = 0;
    int spacePos = statusLine.indexOf(' ');
    if (spacePos > 0) statusCode = statusLine.substring(spacePos + 1).toInt();

    bool isChunked = false;
    while (true) {
        String line = client.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) break; // dòng trống = hết headers
        line.toLowerCase();
        if (line.startsWith("transfer-encoding:") && line.indexOf("chunked") >= 0) {
            isChunked = true;
        }
    }

    Serial.printf("📩 HTTP Status: %d (chunked: %s)\n", statusCode, isChunked ? "yes" : "no");

    // 7. Parse JSON TRỰC TIẾP từ stream (giải mã chunked nếu cần)
    if (statusCode == 200) {
        if (isChunked) {
            ChunkedStream body(client);
            processServerResponse(body);
        } else {
            processServerResponse(client);
        }
    } else {
        Serial.printf("❌ HTTP POST Lỗi: %d\n", statusCode);
        display.drawFace("sad");
        display.showStatusText("Loi gui Audio!", TFT_RED);
        delay(2000);
        display.drawFace("neutral");
        display.showStatusText("Cham man hinh / Nhan BOOT de noi!", TFT_GREEN);
        currentState = STATE_IDLE;
    }

    client.stop(); // Giải phóng hoàn toàn kết nối SSL socket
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
