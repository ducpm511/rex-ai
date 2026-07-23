/*
  Khuôn mặt robot đơn giản cho màn hình ES3C28P (ESP32-S3 + ILI9341V + cảm ứng FT6336G)
  - Mắt tròn: nền xám nhạt, tròng mắt xanh dương, có điểm sáng highlight
  - Miệng cười: hình lưỡi liềm, tạo bằng 2 hình ellipse chồng lên nhau
  - Tự động chớp mắt định kỳ
  - Khi chạm màn hình -> mắt cong lại kiểu vui vẻ trong chốc lát

  Yêu cầu: thư viện TFT_eSPI đã được cấu hình theo file User_Setup.h đi kèm
*/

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
const int eyeY  = 82;    // [CŨ: 100] dịch lên 18px → bố cục cao hơn
const int eyeLx = 100, eyeRx = 220;
const int eyeR   = 44;   // [CŨ: 34] +10px (≈3.5mm) → mắt to hơn
const int irisR  = 26;   // [CŨ: 20] tăng tỉ lệ theo eyeR
const int hiliteR = 9;   // [CŨ: 7]  tăng tỉ lệ theo eyeR

const int mouthCx = 160, mouthCy = 172; // [CŨ: 190] dịch lên 18px

unsigned long lastBlink = 0;
unsigned long blinkInterval = 3500;
bool isBlinking = false;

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
  // Kỹ thuật: CẮT HÌNH (Subtraction) — 2 ellipse chồng nhau tạo lưỡi liềm
  // Ellipse 1 (dưới): phần miệng thấy được
  tft.fillEllipse(mouthCx, mouthCy + 12, 50, 26, COL_MOUTH);
  //                           [CŨ: +10,  68, 30]
  //                           → rx 68→50: miệng HẸP hơn
  //                           → offset +10→+12: dịch xuống thêm → DÀY hơn

  // Ellipse 2 (trên): cắt bớt phần trên bằng màu nền
  tft.fillEllipse(mouthCx, mouthCy - 8,  52, 26, COL_BG);
  //                           [CŨ: -18,  70, 38]
  //                           → offset -18→-8: cắt ÍT hơn → miệng DÀY hơn
  //                           → rx 70→52: khớp với ellipse dưới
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
  // Kỹ thuật: XOÁ VÙNG — tô lại bằng màu nền rồi vẽ hình mới
  tft.fillCircle(eyeLx, eyeY, eyeR, COL_BG);   // xoá mắt trái
  tft.fillCircle(eyeRx, eyeY, eyeR, COL_BG);   // xoá mắt phải
  // Kỹ thuật: CHỒNG LỚP — vẽ ellipse dẹt thay cho mắt tròn → kiểu cười híp
  tft.fillEllipse(eyeLx, eyeY + 12, eyeR - 4, eyeR - 18, COL_EYE_BG);
  tft.fillEllipse(eyeRx, eyeY + 12, eyeR - 4, eyeR - 18, COL_EYE_BG);
  //                          [CŨ: +10, -4, -14] → điều chỉnh tỉ lệ cho mắt to hơn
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