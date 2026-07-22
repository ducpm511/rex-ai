#ifndef AUDIO_DRIVER_H
#define AUDIO_DRIVER_H

#include <Arduino.h>
#include <driver/i2s.h>
#include "config.h"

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
    uint8_t* pcmBuffer = nullptr;
    size_t recordedBytes = 0;
    size_t maxBufferSize = SAMPLE_RATE * 2 * RECORD_TIME_MAX_SEC; // ~320KB cho 10s

public:
    void init() {
        // Cấp phát bộ nhớ PSRAM cho Buffer âm thanh (Fallback sang DRAM nếu không có PSRAM)
        if (psramFound()) {
            pcmBuffer = (uint8_t*)ps_malloc(maxBufferSize + 44);
            if (pcmBuffer) {
                Serial.println("✅ Đã cấp phát PSRAM Buffer cho Âm thanh (320KB)");
            }
        }
        
        if (!pcmBuffer) {
            // Nếu PSRAM không có hoặc lỗi, dùng 64KB Internal RAM đủ cho 2 giây thu âm
            maxBufferSize = SAMPLE_RATE * 2 * 2; // 64KB
            pcmBuffer = (uint8_t*)malloc(maxBufferSize + 44);
            if (pcmBuffer) {
                Serial.println("⚠️  PSRAM chưa bật -> Đã fallback dùng Internal DRAM (64KB - 2s thu âm)");
            } else {
                Serial.println("❌ Lỗi: Không thể cấp phát bộ nhớ cho âm thanh!");
            }
        }

        initI2SMic();
    }

    void initI2SMic() {
        i2s_config_t i2s_config = {
            .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
            .sample_rate = SAMPLE_RATE,
            .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
            .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
            .communication_format = I2S_COMM_FORMAT_STAND_I2S,
            .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
            .dma_buf_count = 8,
            .dma_buf_len = 512,
            .use_apll = false
        };

        i2s_pin_config_t pin_config = {
            .bck_io_num = I2S_MIC_SCK,
            .ws_io_num = I2S_MIC_WS,
            .data_out_num = I2S_PIN_NO_CHANGE,
            .data_in_num = I2S_MIC_SD
        };

        i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
        i2s_set_pin(I2S_NUM_0, &pin_config);
    }

    void startRecording() {
        recordedBytes = 0;
        Serial.println("🎤 Bắt đầu thu âm...");
    }

    void recordChunk() {
        if (!pcmBuffer || recordedBytes >= maxBufferSize) return;

        size_t bytesRead = 0;
        i2s_read(I2S_NUM_0, pcmBuffer + 44 + recordedBytes, 1024, &bytesRead, portMAX_DELAY);
        recordedBytes += bytesRead;
    }

    uint8_t* finalizeWAV(size_t& outSize) {
        if (!pcmBuffer) {
            outSize = 0;
            return nullptr;
        }
        Serial.printf("🎤 Thu âm hoàn tất: %d bytes\n", recordedBytes);
        
        WAVHeader header;
        header.subchunk2Size = recordedBytes;
        header.chunkSize = 36 + recordedBytes;

        memcpy(pcmBuffer, &header, 44);
        outSize = recordedBytes + 44;
        return pcmBuffer;
    }
};

#endif // AUDIO_DRIVER_H
