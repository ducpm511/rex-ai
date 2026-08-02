#ifndef AUDIO_DRIVER_H
#define AUDIO_DRIVER_H

#include <Arduino.h>
#include <Wire.h>
#include <FS.h>
#include <SD_MMC.h>
#include <driver/i2s.h>
#include <AudioGenerator.h>
#include <AudioGeneratorMP3.h>
#include <AudioGeneratorWAV.h>
#include <AudioFileSource.h>
#include <AudioFileSourceID3.h>
#include <AudioFileSourcePROGMEM.h>
#include <AudioOutput.h>
#include "config.h"

// ============================================================
// Nguồn phát cho ESP8266Audio đọc từ file trên hệ thống tệp (SD_MMC).
// ESP8266Audio không có sẵn source cho SD_MMC (chỉ có SD qua SPI),
// nên tự bọc fs::File lại.
// ============================================================
class AudioFileSourceFSFile : public AudioFileSource {
private:
    File f;
public:
    // TỰ mở file bằng đường dẫn — sở hữu DUY NHẤT 1 File, KHÔNG copy đối tượng File
    // (copy File trên ESP32 làm 2 bản đè con trỏ đọc lên nhau -> pos=-1, read=0).
    AudioFileSourceFSFile(const char* path) { f = SD_MMC.open(path); }
    virtual ~AudioFileSourceFSFile() { if (f) f.close(); }
    // ĐỌC ĐỦ số byte yêu cầu (SD hay trả một phần). Nếu chỉ trả một phần,
    // bộ giải mã MP3 sẽ đói dữ liệu -> BUFLEN 3 lần -> dừng ngay (lỗi nhảy bài).
    virtual uint32_t read(void* data, uint32_t len) override {
        if (!f) return 0;
        uint8_t* p = (uint8_t*)data;
        uint32_t got = 0;
        while (got < len) {
            int n = f.read(p + got, len - got);
            if (n <= 0) break; // hết file hoặc lỗi
            got += (uint32_t)n;
        }
        return got;
    }
    virtual bool seek(int32_t pos, int dir) override {
        if (!f) return false;
        if (dir == SEEK_SET) return f.seek(pos);
        if (dir == SEEK_CUR) return f.seek(f.position() + pos);
        if (dir == SEEK_END) return f.seek(f.size() + pos);
        return false;
    }
    virtual bool close() override { if (f) f.close(); return true; }
    virtual bool isOpen() override { return (bool)f; }
    virtual uint32_t getSize() override { return f ? f.size() : 0; }
    virtual uint32_t getPos() override { return f ? f.position() : 0; }
};

// ============================================================
// AudioOutput tùy biến: đẩy mẫu PCM từ bộ giải mã MP3 (ESP8266Audio)
// vào driver I2S ĐANG CÓ SẴN (giữ nguyên MCLK cho ES8311).
// Các hệ số clock của ES8311 đã set theo tỉ lệ MCLK = 256×Fs nên khi
// đổi sample rate (24kHz của gTTS) chỉ cần i2s_set_clk, codec tự khớp.
// ============================================================
class ES8311Output : public AudioOutput {
public:
    ES8311Output() { hertz = 24000; bps = 16; channels = 2; }

    virtual bool SetRate(int hz) override {
        hertz = hz;
        i2s_set_clk(I2S_NUM_0, hz, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_STEREO);
        return true;
    }
    virtual bool SetBitsPerSample(int b) override { bps = b; return b == 16; }
    virtual bool SetChannels(int ch) override { channels = ch; return true; }

    virtual bool begin() override {
        i2s_set_clk(I2S_NUM_0, hertz, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_STEREO);
        i2s_zero_dma_buffer(I2S_NUM_0);
        return true;
    }

    virtual bool ConsumeSample(int16_t sample[2]) override {
        int16_t frame[2];
        frame[0] = sample[LEFTCHANNEL];
        frame[1] = (channels == 2) ? sample[RIGHTCHANNEL] : sample[LEFTCHANNEL];
        size_t written = 0;
        i2s_write(I2S_NUM_0, frame, 4, &written, 0);
        return written == 4; // false -> decoder sẽ thử lại mẫu này
    }

    virtual bool stop() override {
        i2s_zero_dma_buffer(I2S_NUM_0);
        return true;
    }
};

// ============================================================
// Nguồn đọc MP3 TRỰC TIẾP từ luồng mạng (WiFiClient) — vừa tải vừa phát,
// KHÔNG cần buffer lớn -> phát được câu TTS dài bất kỳ (không bị cắt cụt).
// ============================================================
class AudioFileSourceStream : public AudioFileSource {
private:
    Stream* s;
    uint32_t total;   // Content-Length (0 = không biết trước)
    uint32_t pos = 0;
public:
    AudioFileSourceStream(Stream* st, uint32_t totalLen) : s(st), total(totalLen) {}
    virtual uint32_t read(void* data, uint32_t len) override {
        if (!s) return 0;
        if (total > 0) {
            if (pos >= total) return 0;
            if (len > total - pos) len = total - pos;
        }
        uint8_t* p = (uint8_t*)data;
        uint32_t got = 0;
        unsigned long last = millis();
        while (got < len) {
            int n = s->readBytes(p + got, len - got);  // đọc bulk, chặn tới timeout stream
            if (n > 0) { got += (uint32_t)n; last = millis(); }
            else if (millis() - last > 4000) break;    // hết dữ liệu/timeout
        }
        pos += got;
        return got;
    }
    virtual bool seek(int32_t, int) override { return false; } // luồng mạng: không seek được
    virtual bool close() override { return true; }
    virtual bool isOpen() override { return s != nullptr; }
    virtual uint32_t getSize() override { return total; }
    virtual uint32_t getPos() override { return pos; }
};

// ============================================================
// AudioDriver cho board ES3C28P: codec ES8311 tích hợp
// - Mic tích hợp trên board -> ES8311 ADC -> I2S -> ESP32
// - ESP32 -> I2S -> ES8311 DAC -> amp (AMP_EN=GPIO1, LOW=bật) -> loa
// - ES8311 cấu hình qua I2C 0x18 (chung bus với cảm ứng FT6336G)
// - MCLK 256×Fs = 4.096MHz do ESP32 xuất ra GPIO4
// Trình tự thanh ghi lấy từ driver chính thức espressif/esp-bsp (es8311.c)
// ============================================================

// Struct tạo Header WAV 44-byte tiêu chuẩn cho PCM 16kHz 16bit Mono
struct WAVHeader {
    char chunkID[4] = {'R', 'I', 'F', 'F'};
    uint32_t chunkSize;
    char format[4] = {'W', 'A', 'V', 'E'};
    char subchunk1ID[4] = {'f', 'm', 't', ' '};
    uint32_t subchunk1Size = 16;
    uint16_t audioFormat = 1; // PCM
    uint16_t numChannels = 1;  // Mono
    uint32_t sampleRate = 16000;
    uint32_t byteRate = 16000 * 1 * 2;
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;
    char subchunk2ID[4] = {'d', 'a', 't', 'a'};
    uint32_t subchunk2Size;
};

class AudioDriver {
private:
    uint8_t* wavStart  = nullptr;   // [WAV header 44][PCM ...]
    size_t recordedBytes = 0;
    size_t maxBufferSize = SAMPLE_RATE * 2 * RECORD_TIME_MAX_SEC; // 160KB cho 5s
    bool sdReady = false;

    // ---- Trình phát nhạc nền KHÔNG CHẶN (điều khiển được dừng/chuyển bài) ----
    static const int MAX_TRACKS = 32;
    String playlist[MAX_TRACKS];
    int trackCount = 0;
    int curTrack = 0;
    bool musicPlaying = false;
    AudioGenerator* musicGen = nullptr;   // MP3 hoặc WAV tùy đuôi file
    AudioFileSourceFSFile* musicSrc = nullptr;
    ES8311Output* musicOut = nullptr;
    unsigned long trackStartMs = 0;
    int quickFails = 0; // đếm bài "hết" ngay tức thì (file lỗi) để tránh quay vòng vô hạn

    // Quét file .mp3 vào playlist (ưu tiên /music, không có thì thư mục gốc)
    void buildPlaylist() {
        trackCount = 0;
        const char* dir = "/music";
        File d = SD_MMC.open(dir);
        if (!d || !d.isDirectory()) { if (d) d.close(); dir = "/"; d = SD_MMC.open(dir); }
        if (!d || !d.isDirectory()) { if (d) d.close(); return; }
        for (File e = d.openNextFile(); e && trackCount < MAX_TRACKS; e = d.openNextFile()) {
            String name = e.name();
            String lower = name; lower.toLowerCase();
            if (!e.isDirectory() && (lower.endsWith(".mp3") || lower.endsWith(".wav"))) {
                String base = String(dir);
                if (!base.endsWith("/")) base += "/";
                playlist[trackCount++] = name.startsWith("/") ? name : (base + name);
            }
        }
        d.close();
    }

    void stopDecoder() {
        if (musicGen) { if (musicGen->isRunning()) musicGen->stop(); delete musicGen; musicGen = nullptr; }
        if (musicSrc) { delete musicSrc; musicSrc = nullptr; } // destructor tự đóng file
        if (musicOut) { delete musicOut; musicOut = nullptr; }
        musicPlaying = false;
    }

    void openTrack(int idx) {
        stopDecoder();
        if (idx < 0 || idx >= trackCount) return;

        // FSFile tự mở file (KHÔNG copy File -> tránh lỗi pos=-1)
        musicSrc = new AudioFileSourceFSFile(playlist[idx].c_str());
        if (!musicSrc->isOpen()) {
            Serial.printf("🎵 Không mở được %s\n", playlist[idx].c_str());
            stopDecoder();
            return;
        }
        Serial.printf("🎵 File %u bytes, heap tự do %u\n",
                      (unsigned)musicSrc->getSize(), (unsigned)ESP.getFreeHeap());

        // Nhảy qua thẻ ID3v2 (đọc & seek NGAY TRÊN nguồn mà decoder dùng)
        uint8_t hdr[10];
        if (musicSrc->read(hdr, 10) == 10 && hdr[0] == 'I' && hdr[1] == 'D' && hdr[2] == '3') {
            uint32_t sz = ((uint32_t)(hdr[6] & 0x7F) << 21) | ((uint32_t)(hdr[7] & 0x7F) << 14) |
                          ((uint32_t)(hdr[8] & 0x7F) << 7)  |  (uint32_t)(hdr[9] & 0x7F);
            musicSrc->seek(10 + sz, SEEK_SET);
            Serial.printf("🎵 Bỏ qua thẻ ID3v2: %u bytes\n", (unsigned)(10 + sz));
        } else {
            musicSrc->seek(0, SEEK_SET);
        }

        digitalWrite(AMP_EN_PIN, LOW); // bật amp
        delay(10);
        musicOut = new ES8311Output();

        // Chọn bộ phát theo đuôi file: .wav phát thô (bền), còn lại giải mã MP3
        String lower = playlist[idx]; lower.toLowerCase();
        bool isWav = lower.endsWith(".wav");
        musicGen = isWav ? (AudioGenerator*)new AudioGeneratorWAV()
                         : (AudioGenerator*)new AudioGeneratorMP3();

        if (musicGen->begin(musicSrc, musicOut)) {
            musicPlaying = true;
            trackStartMs = millis();
            Serial.printf("🎵 Đang phát [%d/%d] (%s): %s\n",
                          idx + 1, trackCount, isWav ? "WAV" : "MP3", playlist[idx].c_str());
        } else {
            Serial.println("❌ Không mở được bộ phát nhạc!");
            stopDecoder();
        }
    }

    bool writeReg(uint8_t reg, uint8_t val) {
        Wire.beginTransmission(ES8311_I2C_ADDR);
        Wire.write(reg);
        Wire.write(val);
        return Wire.endTransmission() == 0;
    }

    uint8_t readReg(uint8_t reg) {
        Wire.beginTransmission(ES8311_I2C_ADDR);
        Wire.write(reg);
        if (Wire.endTransmission(false) != 0) return 0xFF;
        Wire.requestFrom((uint8_t)ES8311_I2C_ADDR, (uint8_t)1);
        return Wire.available() ? Wire.read() : 0xFF;
    }

    // Khởi tạo ES8311 cho 16kHz, MCLK=4.096MHz (256×Fs), I2S 16-bit, mic analog
    bool initES8311() {
        // Kiểm tra chip ID (0xFD phải = 0x83, 0xFE phải = 0x11)
        uint8_t id1 = readReg(0xFD);
        uint8_t id2 = readReg(0xFE);
        Serial.printf("🔎 ES8311 Chip ID: %02X %02X (mong đợi: 83 11)\n", id1, id2);
        if (id1 != 0x83) return false;

        if (!writeReg(0x00, 0x1F)) return false; // Reset
        delay(20);
        writeReg(0x00, 0x00);
        writeReg(0x00, 0x80); // Power-on, chế độ slave

        // --- Clock (coeff cho mclk=4096000, rate=16000 từ es8311.c) ---
        writeReg(0x01, 0x3F); // Bật toàn bộ clock, MCLK từ chân MCLK
        writeReg(0x02, 0x00); // pre_div=1, pre_multi=x1
        writeReg(0x03, 0x10); // fs_mode=0, adc_osr=0x10
        writeReg(0x04, 0x10); // dac_osr=0x10
        writeReg(0x05, 0x00); // adc_div=1, dac_div=1
        writeReg(0x06, 0x03); // bclk_div=4
        writeReg(0x07, 0x00); // lrck_h
        writeReg(0x08, 0xFF); // lrck_l (chia 256)

        // --- Định dạng I2S chuẩn 16-bit ---
        writeReg(0x09, 0x0C); // SDP-In:  I2S, 16-bit
        writeReg(0x0A, 0x0C); // SDP-Out: I2S, 16-bit

        // --- Nguồn analog / ADC / DAC ---
        writeReg(0x0D, 0x01); // Bật nguồn analog
        writeReg(0x0E, 0x02); // Bật PGA + ADC modulator
        writeReg(0x12, 0x00); // Bật DAC
        writeReg(0x13, 0x10); // Bật output tới HP drive
        writeReg(0x1C, 0x6A); // ADC equalizer bypass, cancel DC offset
        writeReg(0x37, 0x08); // DAC equalizer bypass

        // --- Mic analog tích hợp ---
        writeReg(0x14, 0x1A); // Bật mic analog, max PGA gain
        writeReg(0x16, 0x06); // Mic gain 36dB (biên độ thu thực tế đang yếu nên tăng thêm)
        writeReg(0x17, 0xC8); // ADC volume 0dB

        // --- Âm lượng loa (dùng khi phát TTS sau này) ---
        writeReg(0x32, 0xBF); // DAC volume ~0dB

        Serial.println("✅ Codec ES8311 đã khởi tạo (16kHz, I2S 16-bit)");
        return true;
    }

    void initI2S() {
        i2s_config_t i2s_config = {
            .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_TX),
            .sample_rate = SAMPLE_RATE,
            .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
            .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
            .communication_format = I2S_COMM_FORMAT_STAND_I2S,
            .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
            .dma_buf_count = 8,
            .dma_buf_len = 512,
            .use_apll = false,
            .tx_desc_auto_clear = true,
            .fixed_mclk = 0,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256, // MCLK = 256×16k = 4.096MHz
            .bits_per_chan = I2S_BITS_PER_CHAN_DEFAULT
        };

        i2s_pin_config_t pin_config = {
            .mck_io_num = I2S_MCLK,
            .bck_io_num = I2S_BCLK,
            .ws_io_num = I2S_LRCK,
            .data_out_num = I2S_DOUT,
            .data_in_num = I2S_DIN
        };

        i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
        i2s_set_pin(I2S_NUM_0, &pin_config);
    }

public:
    void init() {
        // Tắt amp loa khi chưa phát (LOW = bật, HIGH = tắt)
        pinMode(AMP_EN_PIN, OUTPUT);
        digitalWrite(AMP_EN_PIN, HIGH);

        // Board KHÔNG có PSRAM -> cấp phát 1 lần từ SRAM nội (~160KB)
        wavStart = (uint8_t*)malloc(44 + maxBufferSize);
        if (!wavStart) {
            // Không đủ RAM -> giảm còn 3 giây
            maxBufferSize = SAMPLE_RATE * 2 * 3;
            wavStart = (uint8_t*)malloc(44 + maxBufferSize);
        }
        if (wavStart) {
            Serial.printf("✅ Buffer âm thanh: %u KB (%u giây thu âm)\n",
                          (unsigned)(maxBufferSize / 1024),
                          (unsigned)(maxBufferSize / (SAMPLE_RATE * 2)));
        } else {
            Serial.println("❌ Lỗi: Không thể cấp phát bộ nhớ cho âm thanh!");
        }

        // Wire.begin() đã được display.init() gọi (chung bus với cảm ứng)
        if (!initES8311()) {
            Serial.println("❌ Không tìm thấy codec ES8311 trên I2C 0x18!");
        }

        initI2S();
        initSD();
    }

    // Khởi tạo thẻ nhớ SD để phát nhạc.
    // Dùng chế độ 1-BIT (chỉ CLK/CMD/D0) — ổn định hơn 4-bit nhiều, đủ nhanh cho MP3.
    // (Đọc SD 4-bit dễ lỗi tín hiệu -> luồng byte sai -> libmad không giải mã được.)
    void initSD() {
        SD_MMC.setPins(SD_CLK, SD_CMD, SD_D0);
        if (SD_MMC.begin("/sdcard", true)) {   // true = chế độ 1-bit
            sdReady = true;
            Serial.printf("✅ Thẻ SD sẵn sàng - 1bit (%llu MB)\n",
                          SD_MMC.cardSize() / (1024ULL * 1024ULL));
        } else {
            Serial.println("⚠️  Chưa đọc được thẻ SD (kiểm tra: đã cắm thẻ? định dạng FAT32?)");
        }
    }

    void startRecording() {
        recordedBytes = 0;
        // Xả sạch dữ liệu cũ còn trong DMA
        i2s_zero_dma_buffer(I2S_NUM_0);
        Serial.println("🎤 Bắt đầu thu âm...");
    }

    void recordChunk() {
        if (!wavStart || recordedBytes >= maxBufferSize) return;

        size_t space = maxBufferSize - recordedBytes;
        size_t toRead = (space < 1024) ? space : 1024;

        size_t bytesRead = 0;
        i2s_read(I2S_NUM_0, wavStart + 44 + recordedBytes, toRead, &bytesRead, portMAX_DELAY);
        recordedBytes += bytesRead;
    }

    // Trả về con trỏ tới WAV hoàn chỉnh (header + PCM)
    uint8_t* finalizeWAV(size_t& outSize) {
        if (!wavStart) {
            outSize = 0;
            return nullptr;
        }
        Serial.printf("🎤 Thu âm hoàn tất: %u bytes\n", (unsigned)recordedBytes);

        // Debug: đo biên độ đỉnh để biết mic có thực sự thu được tiếng không
        int16_t* pcm = (int16_t*)(wavStart + 44);
        size_t sampleCount = recordedBytes / 2;
        int16_t peak = 0;
        for (size_t i = 0; i < sampleCount; i++) {
            int16_t v = (pcm[i] < 0) ? -pcm[i] : pcm[i];
            if (v > peak) peak = v;
        }
        Serial.printf("🎤 Biên độ đỉnh: %d/32767 %s\n", peak,
                      (peak < 500) ? "⚠️ QUÁ NHỎ - mic có thể chưa hoạt động!" : "✅");

        WAVHeader header;
        header.subchunk2Size = recordedBytes;
        header.chunkSize = 36 + recordedBytes;

        memcpy(wavStart, &header, 44);
        outSize = recordedBytes + 44;
        return wavStart;
    }

    // ----------- Truy cập buffer để tái sử dụng khi tải MP3 TTS -----------
    // (sau khi gửi WAV lên server xong, buffer thu âm rảnh -> chứa MP3 tải về)
    uint8_t* getBuffer() { return wavStart; }
    size_t getBufferCapacity() { return wavStart ? (44 + maxBufferSize) : 0; }

    // ----------- Phát MP3 (từ gTTS) qua ES8311 -> loa trên board -----------
    void playMP3(uint8_t* data, size_t len) {
        if (!data || len == 0) return;

        Serial.printf("🔊 Heap tự do trước khi phát: %u bytes\n", (unsigned)ESP.getFreeHeap());
        digitalWrite(AMP_EN_PIN, LOW); // Bật amp loa (LOW = bật)
        delay(20);

        AudioFileSourcePROGMEM file(data, len);
        AudioFileSourceID3 src(&file); // an toàn: bỏ qua thẻ ID3 nếu có
        ES8311Output out;
        AudioGeneratorMP3 mp3;

        Serial.printf("🔊 Đang phát MP3 (%u bytes)...\n", (unsigned)len);
        if (mp3.begin(&src, &out)) {
            while (mp3.isRunning()) {
                if (!mp3.loop()) mp3.stop();
            }
            Serial.println("🔊 Phát xong.");
        } else {
            Serial.println("❌ Không giải mã được MP3! (có thể thiếu RAM — xem heap ở trên)");
        }

        digitalWrite(AMP_EN_PIN, HIGH); // Tắt amp

        // Trả I2S về chế độ thu âm: 16kHz mono
        i2s_set_clk(I2S_NUM_0, SAMPLE_RATE, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_MONO);
    }

    // ----------- Phát MP3 STREAMING trực tiếp từ luồng mạng (TTS dài) -----------
    // Vừa tải vừa giải mã -> KHÔNG giới hạn độ dài câu nói. total = Content-Length.
    void playMP3Stream(Stream& s, uint32_t total) {
        Serial.printf("🔊 Stream TTS %u bytes, heap %u...\n",
                      (unsigned)total, (unsigned)ESP.getFreeHeap());
        digitalWrite(AMP_EN_PIN, LOW); // Bật amp
        delay(20);

        AudioFileSourceStream file(&s, total);
        AudioFileSourceID3 src(&file); // bỏ qua ID3 nếu có
        ES8311Output out;
        AudioGeneratorMP3 mp3;

        if (mp3.begin(&src, &out)) {
            while (mp3.isRunning()) {
                if (!mp3.loop()) mp3.stop();
            }
            Serial.println("🔊 Phát xong (stream).");
        } else {
            Serial.println("❌ Không giải mã được TTS MP3 (stream)!");
        }

        digitalWrite(AMP_EN_PIN, HIGH); // Tắt amp
        i2s_set_clk(I2S_NUM_0, SAMPLE_RATE, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_MONO);
    }

    // =========== TRÌNH PHÁT NHẠC NỀN (không chặn) ===========
    // Bắt đầu phát playlist từ bài đầu. Trả false nếu không có nhạc.
    bool startMusic() {
        if (!sdReady) {
            Serial.println("🎵 Thẻ SD chưa sẵn sàng — không phát được nhạc.");
            return false;
        }
        buildPlaylist();
        if (trackCount == 0) {
            Serial.println("🎵 Không tìm thấy file nhạc (.mp3/.wav) nào trên thẻ SD.");
            return false;
        }
        curTrack = 0;
        openTrack(curTrack);
        return musicPlaying;
    }

    bool startMusicTrend() {
        if (!sdReady) {
            Serial.println("🎵 Thẻ SD chưa sẵn sàng — không phát được nhạc trend.");
            return false;
        }
        // Xác định đường dẫn trend.mp3 (thử /music trước, rồi thư mục gốc)
        String trendPath = "";
        for (const char* p : {"/music/trend.mp3", "/trend.mp3"}) {
            File tf = SD_MMC.open(p);
            bool ok = tf && !tf.isDirectory();
            if (tf) tf.close();
            if (ok) { trendPath = p; break; }
        }
        if (trendPath.length() == 0) {
            // Fallback sang playlist thường nếu không có trend.mp3
            Serial.println("🎵 Không tìm thấy trend.mp3 -> phát playlist thường");
            return startMusic();
        }
        // Phát như playlist 1 bài (dùng openTrack: mở theo đường dẫn, bỏ ID3, đọc đủ byte)
        playlist[0] = trendPath;
        trackCount = 1;
        curTrack = 0;
        openTrack(0);
        return musicPlaying;
    }

    // Gọi liên tục trong loop() khi đang phát — nạp dữ liệu cho DMA.
    // Hết bài sẽ TỰ chuyển bài kế (lặp vòng playlist).
    void musicLoop() {
        if (!musicPlaying || !musicGen) return;
        if (!musicGen->loop()) {
            // Phân biệt HẾT BÀI THẬT (đã đọc gần hết file) với LỖI GIẢI MÃ
            // (dừng khi mới đọc được phần đầu). Nếu cả playlist đều lỗi -> dừng hẳn.
            uint32_t pos = musicSrc ? musicSrc->getPos() : 0;
            uint32_t sz  = musicSrc ? musicSrc->getSize() : 0;
            Serial.printf("⏭️ loop() dừng: đọc %u/%u byte sau %lu ms\n",
                          (unsigned)pos, (unsigned)sz, (unsigned long)(millis() - trackStartMs));
            // pos == 0xFFFFFFFF (-1) = lỗi đọc; pos < 80% file = dừng giữa chừng = lỗi
            bool earlyFail = (pos == 0xFFFFFFFFu) || (sz > 0 && pos < (sz / 5) * 4);
            if (earlyFail) {
                if (++quickFails >= trackCount) {
                    Serial.println("❌ Không giải mã được nhạc. Hãy encode lại file: mono, 22kHz, 96kbps.");
                    stopMusic();
                    return;
                }
            } else {
                quickFails = 0; // đã phát hết bài bình thường
            }
            curTrack = (curTrack + 1) % trackCount;
            openTrack(curTrack);
        }
    }

    // Chuyển sang bài kế tiếp
    void nextMusic() {
        if (!musicPlaying || trackCount == 0) return;
        curTrack = (curTrack + 1) % trackCount;
        openTrack(curTrack);
    }

    // Dừng hẳn, trả I2S về chế độ thu âm
    void stopMusic() {
        if (!musicPlaying) return;
        stopDecoder();
        digitalWrite(AMP_EN_PIN, HIGH);
        i2s_set_clk(I2S_NUM_0, SAMPLE_RATE, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_MONO);
        Serial.println("🎵 Đã dừng nhạc.");
    }

    bool isMusicPlaying() { return musicPlaying; }
};

#endif // AUDIO_DRIVER_H
