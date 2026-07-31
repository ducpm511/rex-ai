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
#define COL_HEART  0xC1C5      // Đỏ tươi (mắt trái tim)
#define COL_WATER  0x2D5C      // Xanh nước (giọt mồ hôi)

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

    // ===================== HÀM HỖ TRỢ VẼ MẶT =====================

    // Mắt tròn: lòng trắng + tròng xanh + điểm sáng
    void drawRoundEye(int cx, int cy, int R, int ir, int hl) {
        tft.fillCircle(cx, cy, R, COL_EYE_BG);
        tft.fillCircle(cx, cy, ir, COL_IRIS);
        tft.fillCircle(cx - hl / 2, cy - hl / 2, hl, COL_HILITE);
    }

    // Trái tim (mắt love): 2 thùy tròn + đáy nhọn
    void drawHeart(int cx, int cy, int s, uint16_t color) {
        tft.fillCircle(cx - s / 2, cy - s / 3, s / 2, color);
        tft.fillCircle(cx + s / 2, cy - s / 3, s / 2, color);
        tft.fillTriangle(cx - s, cy - s / 3, cx + s, cy - s / 3, cx, cy + s, color);
    }

    // Mắt nhắm cười hình vòng cung ∩
    void drawArcEye(int cx, int cy, int R, int thick) {
        tft.fillCircle(cx, cy, R, COL_EYE_BG);
        tft.fillCircle(cx, cy, R - thick, COL_BG);
        tft.fillRect(cx - R - 1, cy, 2 * R + 3, R + 2, COL_BG); // bỏ nửa dưới -> ∩
    }

    // Miệng cười hở (nửa dưới hình ellipse)
    void drawOpenSmile(int cx, int cy, int rx, int ry) {
        tft.fillEllipse(cx, cy, rx, ry, COL_MOUTH);
        tft.fillRect(cx - rx - 1, cy - ry - 1, 2 * rx + 3, ry + 1, COL_BG);
    }

    // ----------- Vẽ các biểu cảm khuôn mặt (khớp 9 ảnh thiết kế) -----------
    void drawFace(const String& emotion) {
        tft.fillScreen(COL_BG);

        if (emotion == "love") {
            // Mắt trái tim đỏ + nụ cười hở
            drawHeart(eyeLx, eyeY, 28, COL_HEART);
            drawHeart(eyeRx, eyeY, 28, COL_HEART);
            tft.fillCircle(eyeLx - 14, eyeY - 8, 4, COL_HILITE);
            tft.fillCircle(eyeRx - 14, eyeY - 8, 4, COL_HILITE);
            drawOpenSmile(mouthCx, mouthCy, 24, 17);
        }
        else if (emotion == "happy") {
            // Mắt nhắm cười ∩ + miệng cười hở to
            drawArcEye(eyeLx, eyeY, 27, 7);
            drawArcEye(eyeRx, eyeY, 27, 7);
            drawOpenSmile(mouthCx, mouthCy, 32, 24);
        }
        else if (emotion == "thinking") {
            // Mắt xanh + 1 chân mày nhướn (tò mò) + miệng ngang nhỏ
            drawRoundEye(eyeLx, eyeY, 28, 17, 7);
            drawRoundEye(eyeRx, eyeY, 28, 17, 7);
            tft.drawWideLine(eyeLx - 18, eyeY - 34, eyeLx + 14, eyeY - 40, 5, COL_MOUTH, COL_BG);
            tft.drawWideLine(eyeRx - 16, eyeY - 46, eyeRx + 18, eyeY - 36, 5, COL_MOUTH, COL_BG);
            tft.fillRoundRect(mouthCx - 18, mouthCy, 36, 6, 3, COL_MOUTH);
        }
        else if (emotion == "tired") {
            // Mắt gạch ngang — — + miệng chữ nhật dài + giọt mồ hôi
            tft.fillRoundRect(eyeLx - 26, eyeY - 4, 52, 9, 4, COL_EYE_BG);
            tft.fillRoundRect(eyeRx - 26, eyeY - 4, 52, 9, 4, COL_EYE_BG);
            tft.fillRoundRect(mouthCx - 50, mouthCy - 4, 100, 15, 6, COL_MOUTH);
            int sx = 258, sy = 40; // giọt mồ hôi góc phải trên
            tft.fillCircle(sx, sy + 8, 8, COL_WATER);
            tft.fillTriangle(sx - 8, sy + 8, sx + 8, sy + 8, sx, sy - 8, COL_WATER);
            tft.fillCircle(sx - 3, sy + 6, 2, COL_HILITE);
        }
        else if (emotion == "excited") {
            // Mắt to long lanh + miệng cười hở nhỏ
            drawRoundEye(eyeLx, eyeY, 38, 24, 11);
            drawRoundEye(eyeRx, eyeY, 38, 24, 11);
            tft.fillCircle(eyeLx + 12, eyeY + 8, 4, COL_HILITE);
            tft.fillCircle(eyeRx + 12, eyeY + 8, 4, COL_HILITE);
            drawOpenSmile(mouthCx, mouthCy, 20, 15);
        }
        else if (emotion == "angry") {
            // Mắt xanh + chân mày chau gắt + miệng há tức giận
            drawRoundEye(eyeLx, eyeY, 26, 16, 6);
            drawRoundEye(eyeRx, eyeY, 26, 16, 6);
            tft.drawWideLine(eyeLx - 18, eyeY - 40, eyeLx + 20, eyeY - 26, 6, COL_MOUTH, COL_BG);
            tft.drawWideLine(eyeRx + 18, eyeY - 40, eyeRx - 20, eyeY - 26, 6, COL_MOUTH, COL_BG);
            drawOpenSmile(mouthCx, mouthCy + 2, 34, 24); // miệng há
        }
        else if (emotion == "surprised") {
            // Mắt chấm tròn trắng + miệng chữ nhật (sững sờ)
            tft.fillCircle(eyeLx, eyeY, 15, COL_EYE_BG);
            tft.fillCircle(eyeRx, eyeY, 15, COL_EYE_BG);
            tft.fillRoundRect(mouthCx - 18, mouthCy - 10, 36, 26, 6, COL_MOUTH);
        }
        else if (emotion == "sad") {
            // Mắt xanh mí sụp (nhìn xuống) + chân mày xếch buồn + miệng mếu
            drawRoundEye(eyeLx, eyeY, 28, 17, 7);
            drawRoundEye(eyeRx, eyeY, 28, 17, 7);
            tft.fillRect(eyeLx - 30, eyeY - 32, 60, 24, COL_BG); // mí che nửa trên
            tft.fillRect(eyeRx - 30, eyeY - 32, 60, 24, COL_BG);
            tft.drawWideLine(eyeLx - 18, eyeY - 30, eyeLx + 20, eyeY - 40, 5, COL_MOUTH, COL_BG);
            tft.drawWideLine(eyeRx + 18, eyeY - 30, eyeRx - 20, eyeY - 40, 5, COL_MOUTH, COL_BG);
            tft.fillEllipse(mouthCx, mouthCy + 16, 30, 18, COL_MOUTH);
            tft.fillEllipse(mouthCx, mouthCy + 28, 32, 18, COL_BG);
        }
        else { // "neutral" hoặc mặc định — mắt xanh dịu + cười nhẹ
            drawRoundEye(eyeLx, eyeY, 30, 18, 8);
            drawRoundEye(eyeRx, eyeY, 30, 18, 8);
            tft.fillEllipse(mouthCx, mouthCy + 6, 30, 18, COL_MOUTH);
            tft.fillEllipse(mouthCx, mouthCy - 4, 32, 16, COL_BG);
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
