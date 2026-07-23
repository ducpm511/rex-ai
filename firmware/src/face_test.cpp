/*
  ============================================================
  FACE TEST — Port 1:1 từ rex_face.ino (bản đã chạy tốt trên Arduino IDE)
  ============================================================
  Mục đích: nạp bằng env [face_test] để kiểm tra RIÊNG màn hình + cảm ứng
  trong PlatformIO, không dính dáng gì tới WiFi / Audio / Servo.

  Nạp:   pio run -e face_test -t upload
  - Nếu mặt hiển thị sắc nét như bên Arduino IDE  -> cấu hình TFT trong
    platformio.ini ĐÚNG, lỗi nằm ở code tích hợp (main.cpp).
  - Nếu màn hình vẫn trắng/đen                    -> cấu hình pin/driver
    KHÁC với User_Setup.h bên Arduino IDE, cần lấy file đó để đối chiếu.

  Khác biệt duy nhất so với rex_face.ino: thêm #include <Arduino.h>
  và khai báo prototype (bắt buộc với file .cpp).
*/

#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <Wire.h>

TFT_eSPI tft = TFT_eSPI();

// ---- Chân cảm ứng FT6336G (I2C) ----
#define TOUCH_SDA 16
#define TOUCH_SCL 15
#define TOUCH_RST 18
#define TOUCH_INT 17
#define FT6336_ADDR 0x38

// ---- Màu sắc ----
#define COL_BG     TFT_BLACK
#define COL_EYE_BG 0xE71C   // xám trắng nhạt (nền mắt)
#define COL_IRIS   0x10D2   // xanh dương đậm (tròng mắt)
#define COL_HILITE TFT_WHITE
#define COL_MOUTH  0xE71C

// ---- Vị trí khuôn mặt (màn hình xoay ngang 320x240) ----
const int eyeY  = 82;
const int eyeLx = 100, eyeRx = 220;
const int eyeR   = 44;
const int irisR  = 26;
const int hiliteR = 9;

const int mouthCx = 160, mouthCy = 172;

unsigned long lastBlink = 0;
unsigned long blinkInterval = 3500;
bool isBlinking = false;

// ---- Prototypes (file .cpp cần khai báo trước) ----
void drawFace();
void drawEye(int cx, int cy);
void drawMouth();
void blink();
void happyReaction();
bool readTouch(int16_t &x, int16_t &y);

void setup() {
  Serial.begin(115200);

  pinMode(45, OUTPUT);
  digitalWrite(45, HIGH); // bật đèn nền

  tft.init();
  tft.setRotation(1);     // xoay ngang -> 320x240
  tft.fillScreen(COL_BG);

  // Reset cảm ứng
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, LOW);
  delay(20);
  digitalWrite(TOUCH_RST, HIGH);
  delay(50);
  Wire.begin(TOUCH_SDA, TOUCH_SCL);

  randomSeed(analogRead(9));
  drawFace();
  lastBlink = millis();
}

void loop() {
  // Chớp mắt định kỳ
  if (!isBlinking && millis() - lastBlink > blinkInterval) {
    blink();
    lastBlink = millis();
    blinkInterval = random(2500, 5000);
  }

  // Kiểm tra chạm -> phản ứng vui vẻ
  int16_t tx, ty;
  if (readTouch(tx, ty)) {
    Serial.printf("Cham tai: %d, %d\n", tx, ty);
    happyReaction();
  }
}

// ----------- Vẽ toàn bộ khuôn mặt -----------
void drawFace() {
  tft.fillScreen(COL_BG);
  drawEye(eyeLx, eyeY);
  drawEye(eyeRx, eyeY);
  drawMouth();
}

void drawEye(int cx, int cy) {
  tft.fillCircle(cx, cy, eyeR, COL_EYE_BG);
  tft.fillCircle(cx, cy, irisR, COL_IRIS);
  tft.fillCircle(cx - irisR / 2, cy - irisR / 2, hiliteR, COL_HILITE);
}

void drawMouth() {
  // 2 ellipse chồng nhau tạo lưỡi liềm
  tft.fillEllipse(mouthCx, mouthCy + 12, 50, 26, COL_MOUTH);
  tft.fillEllipse(mouthCx, mouthCy - 8,  52, 26, COL_BG);
}

// ----------- Hiệu ứng chớp mắt -----------
void blink() {
  isBlinking = true;
  tft.fillRoundRect(eyeLx - eyeR, eyeY - 6, eyeR * 2, 12, 6, COL_BG);
  tft.fillRoundRect(eyeRx - eyeR, eyeY - 6, eyeR * 2, 12, 6, COL_BG);
  tft.fillRoundRect(eyeLx - eyeR, eyeY - 3, eyeR * 2, 6, 3, COL_EYE_BG);
  tft.fillRoundRect(eyeRx - eyeR, eyeY - 3, eyeR * 2, 6, 3, COL_EYE_BG);
  delay(150);
  drawEye(eyeLx, eyeY);
  drawEye(eyeRx, eyeY);
  isBlinking = false;
}

// ----------- Phản ứng vui vẻ khi chạm màn hình -----------
void happyReaction() {
  tft.fillCircle(eyeLx, eyeY, eyeR, COL_BG);
  tft.fillCircle(eyeRx, eyeY, eyeR, COL_BG);
  tft.fillEllipse(eyeLx, eyeY + 12, eyeR - 4, eyeR - 18, COL_EYE_BG);
  tft.fillEllipse(eyeRx, eyeY + 12, eyeR - 4, eyeR - 18, COL_EYE_BG);
  delay(400);
  drawEye(eyeLx, eyeY);
  drawEye(eyeRx, eyeY);
}

// ----------- Đọc toạ độ chạm từ FT6336G qua I2C -----------
bool readTouch(int16_t &x, int16_t &y) {
  Wire.beginTransmission(FT6336_ADDR);
  Wire.write(0x02); // thanh ghi số điểm chạm
  if (Wire.endTransmission(false) != 0) return false;
  Wire.requestFrom(FT6336_ADDR, 1);
  if (!Wire.available()) return false;
  uint8_t touchPoints = Wire.read();
  if (touchPoints == 0) return false;

  Wire.beginTransmission(FT6336_ADDR);
  Wire.write(0x03); // thanh ghi XH của điểm chạm 1
  if (Wire.endTransmission(false) != 0) return false;
  Wire.requestFrom(FT6336_ADDR, 4);
  if (Wire.available() < 4) return false;
  uint8_t xh = Wire.read();
  uint8_t xl = Wire.read();
  uint8_t yh = Wire.read();
  uint8_t yl = Wire.read();

  x = ((xh & 0x0F) << 8) | xl;
  y = ((yh & 0x0F) << 8) | yl;
  return true;
}
