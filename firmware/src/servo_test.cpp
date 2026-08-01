// ============================================================
// Rex AI — Test Cử động Đặc biệt SG90 (Standalone)
// Board: ES3C28P (ESP32-S3 + 2.8" LCD)
// Nạp: pio run -e servo_test -t upload
// ============================================================
// Giới hạn an toàn (theo thiết kế phần cơ của Robot):
//   - Tay Trái (IO2): 45° đến 105° (Mặc định duỗi thẳng: 55°)
//   - Tay Phải (IO3): 65° đến 130° (Mặc định duỗi thẳng: 110°)
// ============================================================
// DANH SÁCH LỆNH TEST (Gõ xong nhấn Enter):
//   1 -> Chào hỏi (wave_hello) - Lắc 2 lần
//   2 -> Tập thể dục (exercise)
//   3 -> Cổ vũ / Năng động (cheer)
//   4 -> Làm nũng / Bị chọc ghẹo (cute)
//   5 -> Bắt chước chim cánh cụt (penguin)
//   6 -> Quét kiểm tra góc (sweep)
//   0 -> Reset về vị trí duỗi thẳng ban đầu (Trái 55, Phải 110)
//   ? -> Hiện lại menu này
//
// LỆNH NHẬP GÓC TỰ DO ĐỂ DÒ GÓC:
//   L<goc>        → Xoay tay TRÁI (VD: L90)
//   R<goc>        → Xoay tay PHẢI (VD: R80)
//   B<goc>        → Xoay CẢ 2 tay cùng góc (VD: B90)
//   L<gocL> R<gocR> → Xoay độc lập cả 2 tay (VD: L90 R80)
//   <gocL>,<gocR>   → Nhập nhanh 2 góc cách nhau dấu phẩy (VD: 90,80)
// ============================================================

#include <Arduino.h>
#include <ESP32Servo.h>
#include "config.h"  // Lấy cấu hình chân & giới hạn từ file config gốc

// ---- SG90 Specifications ----
#define SERVO_MIN_US     500   // Pulse width tối thiểu (μs) → 0°
#define SERVO_MAX_US     2400  // Pulse width tối đa (μs)   → 180°
#define SERVO_FREQ_HZ    50    // Tần số PWM chuẩn cho servo

Servo servoLeft;
Servo servoRight;

// ---- Trạng thái góc ----
int currentLeftAngle = SERVO_LEFT_INIT;    // Góc hiện tại của servo trái
int currentRightAngle = SERVO_RIGHT_INIT;  // Góc hiện tại của servo phải

// ---- Buffer nhập lệnh (chờ Enter mới xử lý) ----
String inputBuffer = "";

// ---- Ghi góc có giới hạn an toàn ----
void writeLeft(int angle) {
    currentLeftAngle = constrain(angle, SERVO_LEFT_MIN, SERVO_LEFT_MAX);
    servoLeft.write(currentLeftAngle);
    Serial.printf("  >> Trai (IO2) -> %d do %s\n", currentLeftAngle, 
                  (angle != currentLeftAngle) ? "(Da gioi han an toan)" : "");
}

void writeRight(int angle) {
    currentRightAngle = constrain(angle, SERVO_RIGHT_MIN, SERVO_RIGHT_MAX);
    servoRight.write(currentRightAngle);
    Serial.printf("  >> Phai (IO3) -> %d do %s\n", currentRightAngle, 
                  (angle != currentRightAngle) ? "(Da gioi han an toan)" : "");
}

void writeBoth(int leftAngle, int rightAngle) {
    writeLeft(leftAngle);
    writeRight(rightAngle);
}

// Quét góc mượt (sweep)
void sweepLeft(int target, int stepDelay) {
    int step = (target > currentLeftAngle) ? 1 : -1;
    while (currentLeftAngle != target) {
        writeLeft(currentLeftAngle + step);
        delay(stepDelay);
    }
}

void sweepRight(int target, int stepDelay) {
    int step = (target > currentRightAngle) ? 1 : -1;
    while (currentRightAngle != target) {
        writeRight(currentRightAngle + step);
        delay(stepDelay);
    }
}

// ---- Hàm tiện ích ----

int parseAngleAfterChar(const String& str, char prefix) {
    int idx = str.indexOf(prefix);
    if (idx < 0) return -1;
    String valStr = "";
    for (unsigned int i = idx + 1; i < str.length(); i++) {
        char ch = str.charAt(i);
        if (isDigit(ch)) {
            valStr += ch;
        } else if (valStr.length() > 0) {
            break;
        }
    }
    if (valStr.length() > 0) return valStr.toInt();
    return -1;
}

void printHelp() {
    Serial.println(F(""));
    Serial.println(F("======= REX AI - SERVO ACTION TESTER ======="));
    Serial.printf("  [TRANG THAI] | Trai: %d° | Phai: %d°\n", currentLeftAngle, currentRightAngle);
    Serial.println(F("--------------------------------------------"));
    Serial.println(F("  1  -> Chào hỏi (wave_hello) - Lac 2 lan"));
    Serial.println(F("  2  -> Tập thể dục (exercise)"));
    Serial.println(F("  3  -> Cổ vũ / Năng động (cheer)"));
    Serial.println(F("  4  -> Làm nũng / Bị chọc ghẹo (cute)"));
    Serial.println(F("  5  -> Bắt chước chim cánh cụt (penguin)"));
    Serial.println(F("  6  -> Quét kiểm tra góc (sweep)"));
    Serial.println(F("  0  -> Reset cả 2 về tư thế duỗi thẳng nghỉ (55, 110)"));
    Serial.println(F("--------------------------------------------"));
    Serial.println(F("  L<goc> R<goc> -> Set doc lap 2 ben (VD: L90 R80)"));
    Serial.println(F("  <gocL>,<gocP> -> Nhap nhanh 2 goc cach nhau dau phay (VD: 90,80)"));
    Serial.println(F("  L<goc>  -> Quay servo Trai (VD: L90)"));
    Serial.println(F("  R<goc>  -> Quay servo Phai (VD: R80)"));
    Serial.println(F("  B<goc>  -> Quay ca 2 ve cung 1 goc (VD: B90)"));
    Serial.println(F("  ?  -> Hiện lại menu này"));
    Serial.println(F("============================================"));
    Serial.println(F("  Go lenh xong nhan Enter!"));
    Serial.println(F(""));
}

// ---- Các hành động test chi tiết ----

// 1. Chào hỏi (2 lần lắc quét mượt)
void actionWaveHello() {
    Serial.println(F("\n[1] Hanh dong: CHAO HOI (wave_hello)"));
    writeLeft(SERVO_LEFT_INIT);
    // 110 -> 65: Quét chậm (10ms)
    sweepRight(65, 10);
    delay(150);
    // Lắc 2 lần: Quét nhanh (5ms)
    for (int i = 0; i < 2; i++) {
        sweepRight(80, 5);
        delay(150);
        sweepRight(65, 5);
        delay(150);
    }
    // 65 -> 110: Quét chậm (10ms) về vị trí mặc định
    sweepRight(SERVO_RIGHT_INIT, 10);
    Serial.println(F("  >> Hoan thanh."));
}

// 2. Tập thể dục
void actionExercise() {
    Serial.println(F("\n[2] Hanh dong: TAP THE DUC (exercise)"));
    writeBoth(80, 90);
    delay(500);
    writeBoth(105, 65);
    delay(500);
    writeBoth(80, 90);
    delay(500);
    writeBoth(105, 110);
    delay(500);
    writeBoth(80, 90);
    delay(500);
    writeBoth(55, 65);
    delay(500);
    writeBoth(80, 90);
    delay(500);
    writeBoth(55, 110);
    Serial.println(F("  >> Hoan thanh."));
}

// 3. Cổ vũ / Năng động
void actionCheer() {
    Serial.println(F("\n[3] Hanh dong: CO VU / NANG DONG (cheer)"));
    for (int i = 0; i < 3; i++) {
        writeBoth(105, 65);
        delay(250);
        writeBoth(70, 100);
        delay(250);
    }
    writeBoth(SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
    Serial.println(F("  >> Hoan thanh."));
}

// 4. Làm nũng / Bị chọc ghẹo
void actionCute() {
    Serial.println(F("\n[4] Hanh dong: LAM NUNG / BI CHOC GHEO (cute)"));
    for (int i = 0; i < 3; i++) {
        writeBoth(70, 80);
        delay(300);
        writeBoth(55, 110);
        delay(300);
    }
    Serial.println(F("  >> Hoan thanh."));
}

// 5. Bắt chước chim cánh cụt
void actionPenguin() {
    Serial.println(F("\n[5] Hanh dong: CHIM CANH CUT (penguin)"));
    writeLeft(55);
    writeRight(80);
    delay(500);
    for (int i = 0; i < 3; i++) {
        writeBoth(70, 110);
        delay(500);
        writeBoth(55, 80);
        delay(500);
    }
    writeBoth(55, 110);
    Serial.println(F("  >> Hoan thanh."));
}

// 6. Quét kiểm tra góc an toàn
void actionSweep() {
    Serial.println(F("\n[6] Hanh dong: QUET GOC AN TOAN (sweep)"));
    
    // Quét tay trái
    Serial.println(F("  Quet Trai..."));
    for (int a = SERVO_LEFT_MIN; a <= SERVO_LEFT_MAX; a += 5) {
        writeLeft(a);
        delay(30);
    }
    delay(200);
    for (int a = SERVO_LEFT_MAX; a >= SERVO_LEFT_MIN; a -= 5) {
        writeLeft(a);
        delay(30);
    }
    
    // Quét tay phải
    Serial.println(F("  Quet Phai..."));
    for (int a = SERVO_RIGHT_MIN; a <= SERVO_RIGHT_MAX; a += 5) {
        writeRight(a);
        delay(30);
    }
    delay(200);
    for (int a = SERVO_RIGHT_MAX; a >= SERVO_RIGHT_MIN; a -= 5) {
        writeRight(a);
        delay(30);
    }

    // Đưa cả hai về ban đầu
    writeBoth(SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
    Serial.println(F("  >> Hoan thanh."));
}

// 0. Reset về vị trí ban đầu
void actionReset() {
    Serial.println(F("\n[0] Hanh dong: RESET POSITION"));
    writeBoth(SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
    Serial.printf("  >> Reset xong: Trai=%d, Phai=%d\n", SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
}

// ---- Xử lý lệnh từ Serial Monitor ----

void processCommand(String cmd) {
    String c = "";
    for (unsigned int i = 0; i < cmd.length(); i++) {
        char ch = cmd.charAt(i);
        if (ch >= 32 && ch <= 126) c += ch;
    }
    c.trim();
    c.toUpperCase();
    if (c.length() == 0) return;

    Serial.printf("\n> %s\n", c.c_str());

    // --- A. Lệch/Dò góc: L<gocL> R<gocR> ---
    int lIdx = c.indexOf('L');
    int rIdx = c.indexOf('R');
    if (lIdx >= 0 && rIdx >= 0) {
        int lVal = parseAngleAfterChar(c, 'L');
        int rVal = parseAngleAfterChar(c, 'R');
        if (lVal >= 0 && rVal >= 0) {
            writeLeft(lVal);
            writeRight(rVal);
            return;
        }
    }

    // --- B. Lệch/Dò góc bằng dấu phẩy: <gocL>,<gocR> ---
    int commaIdx = c.indexOf(',');
    if (commaIdx >= 0) {
        String first = c.substring(0, commaIdx);
        String second = c.substring(commaIdx + 1);
        first.trim();
        second.trim();
        bool isNum1 = (first.length() > 0);
        for (unsigned int i = 0; i < first.length(); i++) {
            if (!isDigit(first.charAt(i))) { isNum1 = false; break; }
        }
        bool isNum2 = (second.length() > 0);
        for (unsigned int i = 0; i < second.length(); i++) {
            if (!isDigit(second.charAt(i))) { isNum2 = false; break; }
        }
        if (isNum1 && isNum2) {
            writeLeft(first.toInt());
            writeRight(second.toInt());
            return;
        }
    }

    // --- C. Phím nóng test hành động preset hoặc lệnh lẻ ---
    if (c == "1")      { actionWaveHello(); }
    else if (c == "2") { actionExercise(); }
    else if (c == "3") { actionCheer(); }
    else if (c == "4") { actionCute(); }
    else if (c == "5") { actionPenguin(); }
    else if (c == "6") { actionSweep(); }
    else if (c == "0") { actionReset(); }
    else if (c == "?") { printHelp(); }
    else if (c.startsWith("L")) {
        int angle = c.substring(1).toInt();
        writeLeft(angle);
    }
    else if (c.startsWith("R")) {
        int angle = c.substring(1).toInt();
        writeRight(angle);
    }
    else if (c.startsWith("B")) {
        int angle = c.substring(1).toInt();
        writeBoth(angle, angle);
    }
    else {
        Serial.println(F("  ?? Lenh sai. Go ? de xem menu."));
    }
}

// ============================================================
// SETUP
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println(F("\n=== Rex AI - Servo Custom Actions Tester ==="));
    Serial.println(F("Board: ES3C28P (ESP32-S3)\n"));

    // Cấp phát PWM timer cho ESP32Servo
    ESP32PWM::allocateTimer(0);
    ESP32PWM::allocateTimer(1);

    // Khởi tạo Servo trái (IO2)
    servoLeft.setPeriodHertz(SERVO_FREQ_HZ);
    if (servoLeft.attach(SERVO_LEFT_PIN, SERVO_MIN_US, SERVO_MAX_US)) {
        Serial.printf("  Trai  GPIO %d: OK\n", SERVO_LEFT_PIN);
    } else {
        Serial.printf("  Trai  GPIO %d: LOI!\n", SERVO_LEFT_PIN);
    }

    // Khởi tạo Servo phải (IO3)
    servoRight.setPeriodHertz(SERVO_FREQ_HZ);
    if (servoRight.attach(SERVO_RIGHT_PIN, SERVO_MIN_US, SERVO_MAX_US)) {
        Serial.printf("  Phai  GPIO %d: OK\n", SERVO_RIGHT_PIN);
    } else {
        Serial.printf("  Phai  GPIO %d: LOI!\n", SERVO_RIGHT_PIN);
    }

    // Về vị trí duỗi thẳng ban đầu (Trái 55, Phải 110)
    writeBoth(SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
    Serial.printf("\n  Khoi dong an toan (duoi thang): Trai=%d, Phai=%d\n", SERVO_LEFT_INIT, SERVO_RIGHT_INIT);

    Serial.println(F("\nSan sang! Go ? de xem menu.\n"));
    printHelp();
}

// ============================================================
// LOOP — Đọc lệnh từ Serial Monitor
// ============================================================
void loop() {
    while (Serial.available()) {
        char c = Serial.read();

        if (c == '\n' || c == '\r') {
            if (inputBuffer.length() > 0) {
                processCommand(inputBuffer);
                inputBuffer = "";
            }
        } else {
            inputBuffer += c;
        }
    }
    delay(10);
}
