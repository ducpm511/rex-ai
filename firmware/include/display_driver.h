#ifndef DISPLAY_DRIVER_H
#define DISPLAY_DRIVER_H

#include <SPI.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include "config.h"

// ---- Màu sắc khuôn mặt ----
#define COL_BG     TFT_BLACK   // Nền đen tuyền
#define COL_EYE_BG TFT_WHITE   // Mắt trắng
#define COL_IRIS   0x1C9F      // Con ngươi xanh dương sáng
#define COL_HILITE TFT_WHITE   // Điểm sáng highlight
#define COL_MOUTH  TFT_WHITE   // Miệng trắng

class DisplayDriver {
private:
    TFT_eSPI tft = TFT_eSPI();

    // ---- Vị trí khuôn mặt (Màn hình 320x240) ----
    const int eyeY  = 82;
    const int eyeLx = 100, eyeRx = 220;
    const int eyeR   = 44;
    const int irisR  = 26;
    const int hiliteR = 9;

    const int mouthCx = 160, mouthCy = 172;

public:
    void init() {
        // 1. Bật đèn nền màn hình (GPIO 45 trên ES3C28P)
        pinMode(45, OUTPUT);
        digitalWrite(45, HIGH);

        // 2. Khởi tạo TFT
        tft.init();
        // Panel ILI9341V cần bật inversion để màu chuẩn (đen tuyền, trắng sáng).
        // Nếu sau khi nạp mà màu bị ĐẢO NGƯỢC (nền trắng, mắt đen) thì đổi thành false.
        tft.invertDisplay(true);
        tft.setRotation(1); // Xoay ngang (320x240)
        tft.fillScreen(COL_BG);

        // 3. Khởi tạo & Reset Cảm ứng FT6336G qua I2C
        pinMode(TOUCH_RST, OUTPUT);
        digitalWrite(TOUCH_RST, LOW);
        delay(20);
        digitalWrite(TOUCH_RST, HIGH);
        delay(50);
        Wire.begin(TOUCH_SDA, TOUCH_SCL);

        // 4. Vẽ mặt mặc định
        drawFace("neutral");
    }

    // ----------- Đọc toạ độ chạm từ FT6336G qua I2C -----------
    bool readTouch(int16_t &x, int16_t &y) {
        Wire.beginTransmission(FT6336_ADDR);
        Wire.write(0x02); // Thanh ghi số điểm chạm
        if (Wire.endTransmission(false) != 0) return false;
        Wire.requestFrom((uint8_t)FT6336_ADDR, (uint8_t)1);
        if (!Wire.available()) return false;
        uint8_t touchPoints = Wire.read();
        if (touchPoints == 0) return false;

        Wire.beginTransmission(FT6336_ADDR);
        Wire.write(0x03); // Thanh ghi XH của điểm chạm 1
        if (Wire.endTransmission(false) != 0) return false;
        Wire.requestFrom((uint8_t)FT6336_ADDR, (uint8_t)4);
        if (Wire.available() < 4) return false;
        uint8_t xh = Wire.read();
        uint8_t xl = Wire.read();
        uint8_t yh = Wire.read();
        uint8_t yl = Wire.read();

        x = ((xh & 0x0F) << 8) | xl;
        y = ((yh & 0x0F) << 8) | yl;
        return true;
    }

    bool isTouched() {
        int16_t tx, ty;
        return readTouch(tx, ty);
    }

    // ----------- Vẽ một con mắt -----------
    void drawEye(int cx, int cy, int offsetX = 0, int offsetY = 0) {
        tft.fillCircle(cx, cy, eyeR, COL_EYE_BG);
        tft.fillCircle(cx + offsetX, cy + offsetY, irisR, COL_IRIS);
        tft.fillCircle(cx + offsetX - irisR / 2, cy + offsetY - irisR / 2, hiliteR, COL_HILITE);
    }

    // ----------- Vẽ miệng nụ cười lưỡi liềm -----------
    void drawMouth() {
        tft.fillEllipse(mouthCx, mouthCy + 12, 50, 26, COL_MOUTH);
        tft.fillEllipse(mouthCx, mouthCy - 8,  52, 26, COL_BG);
    }

    // ----------- Vẽ các biểu cảm khuôn mặt -----------
    void drawFace(const String& emotion) {
        tft.fillScreen(COL_BG);

        if (emotion == "happy") {
            // Mắt cong híp cười
            tft.fillEllipse(eyeLx, eyeY + 12, eyeR - 4, eyeR - 18, COL_EYE_BG);
            tft.fillEllipse(eyeRx, eyeY + 12, eyeR - 4, eyeR - 18, COL_EYE_BG);
            // Miệng cười rộng
            tft.fillEllipse(mouthCx, mouthCy + 10, 56, 30, COL_MOUTH);
            tft.fillEllipse(mouthCx, mouthCy - 6,  58, 30, COL_BG);
        }
        else if (emotion == "thinking") {
            // Nòng đen mắt nhìn lên góc
            drawEye(eyeLx, eyeY, 8, -12);
            drawEye(eyeRx, eyeY, 8, -12);
            // Miệng nằm ngang
            tft.fillRect(mouthCx - 30, mouthCy, 60, 6, COL_MOUTH);
        }
        else if (emotion == "surprised") {
            // Mắt to tròn mở to
            tft.fillCircle(eyeLx, eyeY, eyeR + 4, COL_EYE_BG);
            tft.fillCircle(eyeRx, eyeY, eyeR + 4, COL_EYE_BG);
            tft.fillCircle(eyeLx, eyeY, irisR, COL_IRIS);
            tft.fillCircle(eyeRx, eyeY, irisR, COL_IRIS);
            tft.fillCircle(eyeLx - 8, eyeY - 8, hiliteR, COL_HILITE);
            tft.fillCircle(eyeRx - 8, eyeY - 8, hiliteR, COL_HILITE);
            // Miệng hình tròn chữ O
            tft.fillCircle(mouthCx, mouthCy + 5, 20, COL_MOUTH);
            tft.fillCircle(mouthCx, mouthCy + 5, 12, COL_BG);
        }
        else if (emotion == "sad") {
            // Mắt buồn với mi rủ
            drawEye(eyeLx, eyeY);
            drawEye(eyeRx, eyeY);
            tft.fillTriangle(eyeLx - eyeR, eyeY - eyeR, eyeLx + eyeR, eyeY - eyeR, eyeLx, eyeY - 10, COL_BG);
            tft.fillTriangle(eyeRx - eyeR, eyeY - eyeR, eyeRx + eyeR, eyeY - eyeR, eyeRx, eyeY - 10, COL_BG);
            // Miệng mếu uốn cong xuống
            tft.fillEllipse(mouthCx, mouthCy + 10, 48, 24, COL_BG);
            tft.fillEllipse(mouthCx, mouthCy + 16, 46, 22, COL_MOUTH);
        }
        else { // "neutral" hoặc mặc định
            drawEye(eyeLx, eyeY);
            drawEye(eyeRx, eyeY);
            drawMouth();
        }
    }

    // ----------- Hiệu ứng chớp mắt -----------
    void blink() {
        tft.fillRoundRect(eyeLx - eyeR, eyeY - 6, eyeR * 2, 12, 6, COL_BG);
        tft.fillRoundRect(eyeRx - eyeR, eyeY - 6, eyeR * 2, 12, 6, COL_BG);
        tft.fillRoundRect(eyeLx - eyeR, eyeY - 3, eyeR * 2, 6, 3, COL_EYE_BG);
        tft.fillRoundRect(eyeRx - eyeR, eyeY - 3, eyeR * 2, 6, 3, COL_EYE_BG);
        delay(150);
        drawEye(eyeLx, eyeY);
        drawEye(eyeRx, eyeY);
    }

    // ----------- Phản ứng vui vẻ khi chạm ----------
    void happyReaction() {
        drawFace("happy");
        delay(400);
        drawFace("neutral");
    }

    // ----------- Thanh trạng thái chữ phía dưới -----------
    void showStatusText(const char* text, uint16_t color = TFT_WHITE) {
        tft.fillRect(0, 215, 320, 25, COL_BG);
        tft.setTextColor(color, COL_BG);
        tft.setTextDatum(TC_DATUM);
        tft.drawString(text, 160, 220, 2);
    }
};

#endif // DISPLAY_DRIVER_H
