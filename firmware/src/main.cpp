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

void playTTS(const char* text); // định nghĩa phía dưới (cần ChunkedStream)

// Câu cần phát loa — hoãn tới khi ĐÃ ĐÓNG kết nối SSL của /ask-audio,
// vì RAM không đủ cho 2 phiên TLS cùng lúc (esp-sha alloc fail)
String pendingTTS = "";
bool pendingMusic = false; // yêu cầu bắt đầu phát nhạc sau khi nói câu dẫn
unsigned long trendStartTime = 0;
bool isDancingTrend = false;

String savedAction = "none";
TaskHandle_t servoTaskHandle = NULL;
String taskAction = "";

void servoTask(void* pvParameters) {
    servo.executeAction(taskAction);
    servoTaskHandle = NULL;
    vTaskDelete(NULL);
}

void triggerServoAction(String action) {
    if (servoTaskHandle != NULL) {
        vTaskDelete(servoTaskHandle);
        servoTaskHandle = NULL;
    }
    taskAction = action;
    xTaskCreatePinnedToCore(
        servoTask,
        "ServoTask",
        3072,
        NULL,
        1,
        &servoTaskHandle,
        0 // Core 0
    );
}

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
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);            // tắt power-save -> WiFi ổn định hơn khi phát audio
    WiFi.setAutoReconnect(true);     // tự kết nối lại nếu rớt (BEACON_TIMEOUT...)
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

    Serial.printf("📝 Server nghe được: '%s'\n", transcript);
    Serial.printf("🤖 Response: Text='%s' | Emotion='%s' | Action='%s'\n", answer, emotion, action);

    // 1. Đổi khuôn mặt theo Emotion
    display.drawFace(String(emotion));
    display.showStatusText(answer, TFT_CYAN);

    // 2. Lưu hành động để múa song song khi bắt đầu nói
    savedAction = String(action);
    currentState = STATE_SPEAKING;
    if (savedAction == "play_music" || savedAction == "dance") {
        pendingMusic = true;   // sẽ bắt đầu phát SAU khi nói câu dẫn (dưới)
    }

    // 3. Ghi nhớ câu cần phát loa — sendAudioToServer sẽ phát SAU KHI
    // đóng kết nối SSL hiện tại (tránh 2 phiên TLS cùng lúc gây hết RAM)
    pendingTTS = answer;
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
    bool finished() { return done; }
};

// ============================================================
// Phát giọng nói: GET /tts?text=... -> tải MP3 thô vào buffer thu âm
// (đang rảnh sau khi gửi WAV) -> giải mã và phát qua loa ES8311
// ============================================================
String urlEncode(const char* s) {
    String out;
    char buf[5];
    while (*s) {
        uint8_t c = (uint8_t)*s++;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else {
            snprintf(buf, sizeof(buf), "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

void playTTS(const char* text) {
    if (WiFi.status() != WL_CONNECTED || !text || !text[0]) return;

    uint8_t* mp3Buf = audio.getBuffer();
    size_t cap = audio.getBufferCapacity();
    if (!mp3Buf || cap == 0) return;

    WiFiClientSecure secureClient;
    WiFiClient tcpClient;
    Client* clientPtr = nullptr;
    if (USE_SSL) {
        secureClient.setInsecure();
        secureClient.setTimeout(30000);
        clientPtr = &secureClient;
    } else {
        tcpClient.setTimeout(30000);
        clientPtr = &tcpClient;
    }
    Client& client = *clientPtr;

    if (!client.connect(SERVER_HOST, SERVER_PORT)) {
        Serial.println("❌ TTS: Kết nối Server thất bại!");
        return;
    }

    String path = String(SERVER_PATH_TTS) + "?text=" + urlEncode(text);
    client.print("GET " + path + " HTTP/1.1\r\n");
    client.print("Host: " SERVER_HOST "\r\n");
    client.print("User-Agent: ESP32-S3\r\n");
    client.print("Connection: close\r\n\r\n");

    unsigned long startWait = millis();
    while (client.connected() && !client.available() && millis() - startWait < 30000) {
        delay(50);
    }

    // Đọc status + headers
    String statusLine = client.readStringUntil('\n');
    int statusCode = 0;
    int spacePos = statusLine.indexOf(' ');
    if (spacePos > 0) statusCode = statusLine.substring(spacePos + 1).toInt();

    bool isChunked = false;
    long contentLen = -1;
    while (true) {
        String line = client.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) break;
        line.toLowerCase();
        if (line.startsWith("transfer-encoding:") && line.indexOf("chunked") >= 0) isChunked = true;
        if (line.startsWith("content-length:")) contentLen = line.substring(15).toInt();
    }

    if (statusCode != 200) {
        Serial.printf("❌ TTS: HTTP %d\n", statusCode);
        client.stop();
        return;
    }

    // Tải MP3 vào buffer
    size_t got = 0;
    if (isChunked) {
        ChunkedStream body(client);
        unsigned long lastData = millis();
        while (got < cap && millis() - lastData < 10000) {
            int c = body.read();
            if (c < 0) {
                if (body.finished()) break;
                delay(1);
                continue;
            }
            mp3Buf[got++] = (uint8_t)c;
            lastData = millis();
        }
    } else {
        size_t want = (contentLen > 0 && (size_t)contentLen < cap) ? (size_t)contentLen : cap;
        got = client.readBytes((char*)mp3Buf, want);
    }
    client.stop(); // Đóng SSL trước khi decode để giải phóng ~45KB RAM

    Serial.printf("🔊 TTS: tải về %u bytes MP3\n", (unsigned)got);
    if (got > 100) {
        if (savedAction != "none" && savedAction != "play_music") {
            triggerServoAction(savedAction);
        }
        audio.playMP3(mp3Buf, got);
    }
}

void sendAudioToServer(uint8_t* wavData, size_t wavSize) {
    if (!wavData || wavSize <= 44) {
        Serial.println("⚠️ Chưa thu âm được dữ liệu âm thanh!");
        currentState = STATE_IDLE;
        return;
    }

    // WiFi có thể vừa rớt (BEACON_TIMEOUT) -> thử kết nối lại tối đa ~8s
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("📶 WiFi rớt, đang kết nối lại...");
        display.showStatusText("Ket noi lai WiFi...", TFT_YELLOW);
        WiFi.reconnect();
        unsigned long t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) delay(200);
    }
    if (WiFi.status() != WL_CONNECTED) {
        display.showStatusText("Mat ket noi WiFi!", TFT_RED);
        currentState = STATE_IDLE;
        return;
    }

    display.showStatusText("Dang suy nghi...", TFT_YELLOW);
    display.drawFace("thinking");

    // Gửi qua raw socket (SSL hoặc TCP thường)
    WiFiClientSecure secureClient;
    WiFiClient tcpClient;
    Client* clientPtr = nullptr;
    if (USE_SSL) {
        secureClient.setInsecure();
        secureClient.setTimeout(30000);
        clientPtr = &secureClient;
        Serial.println("🌐 Đang kết nối HTTPS tới Server Render...");
    } else {
        tcpClient.setTimeout(30000);
        clientPtr = &tcpClient;
        Serial.println("🌐 Đang kết nối HTTP tới Server Local...");
    }
    Client& client = *clientPtr;

    if (!client.connect(SERVER_HOST, SERVER_PORT)) {
        Serial.println("❌ Kết nối Server thất bại!");
        display.drawFace("sad");
        display.showStatusText("Loi ket noi Server!", TFT_RED);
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
        client.stop(); // Đóng SSL /ask-audio TRƯỚC khi mở SSL /tts (RAM chỉ đủ 1 phiên TLS)

        // 8. Phát giọng nói qua loa (nếu có)
        if (pendingTTS.length() > 0 && pendingTTS != " ") {
            playTTS(pendingTTS.c_str());
            pendingTTS = "";
        } else if (pendingTTS == " ") {
            if (savedAction != "none" && savedAction != "play_music" && savedAction != "dance") {
                triggerServoAction(savedAction);
            }
            pendingTTS = "";
        }

        // 9. Nếu là lệnh phát nhạc -> bắt đầu phát nền (không chặn)
        if (pendingMusic) {
            pendingMusic = false;
            if (savedAction == "play_music") {
                if (audio.startMusic()) {
                    display.drawFace("excited");
                    display.showStatusText("Dang phat nhac - Cham: bai ke | BOOT: dung", TFT_CYAN);
                    servo.startDance(); // Kích hoạt vẫy tay khi hát nhạc
                    currentState = STATE_IDLE;
                    return; // loop() sẽ tự chạy musicLoop()
                } else {
                    display.showStatusText("Chua co nhac tren the SD!", TFT_YELLOW);
                }
            } 
            else if (savedAction == "dance") {
                if (audio.startMusicTrend()) {
                    display.drawFace("excited");
                    display.showStatusText("Dang nhay theo trend...", TFT_CYAN);
                    isDancingTrend = true;
                    servo.startDanceTrend();
                    trendStartTime = millis();
                    currentState = STATE_IDLE;
                    return;
                } else {
                    display.showStatusText("Thieu file /music/trend.mp3!", TFT_YELLOW);
                }
            }
        }

        delay(1000);
        display.drawFace("neutral");
        display.showStatusText("Cham man hinh / Nhan BOOT de noi!", TFT_GREEN);
        currentState = STATE_IDLE;
    } else {
        Serial.printf("❌ HTTP POST Lỗi: %d\n", statusCode);
        client.stop();
        display.drawFace("sad");
        display.showStatusText("Loi gui Audio!", TFT_RED);
        delay(2000);
        display.drawFace("neutral");
        display.showStatusText("Cham man hinh / Nhan BOOT de noi!", TFT_GREEN);
        currentState = STATE_IDLE;
    }
}

void loop() {
    // 0. ĐANG PHÁT NHẠC: nạp DMA + nhận điều khiển bằng CHẠM
    //    - Chạm nhanh       -> chuyển bài kế
    //    - Chạm giữ (~0.7s) -> dừng nhạc
    if (audio.isMusicPlaying()) {
        audio.musicLoop();
        if (isDancingTrend) {
            servo.updateTrend(millis() - trendStartTime);
        } else {
            servo.update(); // Cập nhật chuyển động vẫy tay không chặn (dancing)
        }

        if (display.isTouched()) {
            audio.nextMusic();
            isDancingTrend = false;
            servo.stopDanceTrend();
            servo.startDance();
            while (display.isTouched()) delay(10); // chờ nhả tay
        }
        if (digitalRead(BUTTON_PIN) == LOW) {
            audio.stopMusic();
            isDancingTrend = false;
            servo.stopDanceTrend();
            servo.stopDance(); // Dừng nhảy múa, trả tay về góc khởi đầu
            display.drawFace("neutral");
            display.showStatusText("Cham man hinh / Nhan BOOT de noi!", TFT_GREEN);
            while (digitalRead(BUTTON_PIN) == LOW) delay(10);
        }
        return; // không chớp mắt / thu âm khi đang phát nhạc
    }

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
