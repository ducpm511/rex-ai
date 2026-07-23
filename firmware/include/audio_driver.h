#ifndef AUDIO_DRIVER_H
#define AUDIO_DRIVER_H

#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>
#include "config.h"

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

    bool writeReg(uint8_t reg, uint8_t val) {
        Wire.beginTransmission(ES8311_I2C_ADDR);
        Wire.write(reg);
        Wire.write(val);
        return Wire.endTransmission() == 0;
    }

    // Khởi tạo ES8311 cho 16kHz, MCLK=4.096MHz (256×Fs), I2S 16-bit, mic analog
    bool initES8311() {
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
        writeReg(0x16, 0x04); // Mic gain 24dB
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

        WAVHeader header;
        header.subchunk2Size = recordedBytes;
        header.chunkSize = 36 + recordedBytes;

        memcpy(wavStart, &header, 44);
        outSize = recordedBytes + 44;
        return wavStart;
    }
};

#endif // AUDIO_DRIVER_H
