#ifndef DISPLAY_DRIVER_H
#define DISPLAY_DRIVER_H

#include <TFT_eSPI.h>
#include "config.h"

class DisplayDriver {
private:
    TFT_eSPI tft = TFT_eSPI();

public:
    void init() {
        // Bật tất cả các chân Backlight LED tiềm năng trên bo ESP32-S3
        int blPins[] = {15, 21, 38, 45, 4};
        for (int pin : blPins) {
            pinMode(pin, OUTPUT);
            digitalWrite(pin, HIGH);
        }

        tft.init();
        tft.setRotation(1); // Xoay ngang (320x240)
        tft.fillScreen(TFT_BLUE); // Tô nền xanh dương sáng test màn hình
        drawFace("neutral");
    }

    void drawFace(const String& emotion) {
        tft.fillScreen(TFT_BLACK);

        if (emotion == "happy") {
            // Mắt cong cười (Hình cầu vồng)
            tft.drawCircle(100, 100, 30, TFT_YELLOW);
            tft.drawCircle(220, 100, 30, TFT_YELLOW);
            tft.fillRect(70, 100, 65, 35, TFT_BLACK);
            tft.fillRect(190, 100, 65, 35, TFT_BLACK);
            
            // Miệng nụ cười to
            tft.drawCircle(160, 150, 45, TFT_CYAN);
            tft.fillRect(110, 100, 100, 50, TFT_BLACK);
        }
        else if (emotion == "thinking") {
            // Mắt 1 to 1 nhỏ (Nhướng mày suy nghĩ)
            tft.fillCircle(100, 90, 35, TFT_WHITE);
            tft.fillCircle(220, 110, 25, TFT_WHITE);
            
            // Nòng đen mắt nhìn lên trên
            tft.fillCircle(100, 80, 15, TFT_BLACK);
            tft.fillCircle(220, 100, 10, TFT_BLACK);
            
            // Miệng đường thẳng nằm ngang
            tft.fillRect(130, 170, 60, 8, TFT_WHITE);
        }
        else if (emotion == "surprised") {
            // Mắt to tròn kinh ngạc
            tft.fillCircle(90, 95, 40, TFT_CYAN);
            tft.fillCircle(230, 95, 40, TFT_CYAN);
            tft.fillCircle(90, 95, 18, TFT_BLACK);
            tft.fillCircle(230, 95, 18, TFT_BLACK);
            
            // Miệng hình tròn chữ O
            tft.fillCircle(160, 175, 22, TFT_MAGENTA);
        }
        else if (emotion == "sad") {
            // Mắt buồn (Có mi mắt che rủ xuống)
            tft.fillCircle(100, 100, 30, TFT_BLUE);
            tft.fillCircle(220, 100, 30, TFT_BLUE);
            tft.fillTriangle(60, 70, 140, 70, 100, 105, TFT_BLACK);
            tft.fillTriangle(180, 70, 260, 70, 220, 105, TFT_BLACK);
            
            // Miệng uốn cong xuống
            tft.drawCircle(160, 190, 40, TFT_WHITE);
            tft.fillRect(110, 190, 100, 45, TFT_BLACK);
        }
        else { // "neutral" hoặc mặc định
            // Mắt tròn bình thường
            tft.fillCircle(100, 100, 32, TFT_GREEN);
            tft.fillCircle(220, 100, 32, TFT_GREEN);
            tft.fillCircle(100, 100, 14, TFT_BLACK);
            tft.fillCircle(220, 100, 14, TFT_BLACK);
            
            // Miệng nụ cười nhẹ
            tft.drawCircle(160, 150, 30, TFT_WHITE);
            tft.fillRect(120, 120, 80, 30, TFT_BLACK);
        }
    }

    void showStatusText(const char* text, uint16_t color = TFT_WHITE) {
        tft.fillRect(0, 215, 320, 25, TFT_BLACK);
        tft.setTextColor(color, TFT_BLACK);
        tft.setTextDatum(TC_DATUM);
        tft.drawString(text, 160, 220, 2);
    }

    bool isTouched() {
#ifdef TOUCH_CS
        uint16_t touchX = 0, touchY = 0;
        return tft.getTouch(&touchX, &touchY, 200);
#else
        return false;
#endif
    }
};

#endif // DISPLAY_DRIVER_H
