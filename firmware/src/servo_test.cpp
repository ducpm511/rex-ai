// ============================================================
// Rex AI — Test Cử động Đặc biệt SG90 (Standalone)
// Board: ES3C28P (ESP32-S3 + 2.8" LCD)
// Nạp: pio run -e servo_test -t upload
// ============================================================
// Giới hạn an toàn (theo thiết kế phần cơ của Robot):
//   - Tay Trái (IO2): 45° đến 105° (Mặc định duỗi thẳng: 55°)
//   - Tay Phải (IO3): 65° đến 130° (Mặc định duỗi thẳng: 110°)
// ============================================================
// DANH SÁCH PHÍM TEST HÀNH ĐỘNG (Gõ xong nhấn Enter):
//   1 -> Chào hỏi (wave_hello)
//   2 -> Tập thể dục (exercise)
//   3 -> Cổ vũ / Năng động (cheer)
//   4 -> Làm nũng / Bị chọc ghẹo (cute)
//   5 -> Bắt chước chim cánh cụt (penguin)
//   6 -> Quét kiểm tra góc (sweep)
//   0 -> Reset về vị trí duỗi thẳng ban đầu (Trái 55, Phải 110)
//   ? -> Hiện lại menu này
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

// ---- Hàm tiện ích ----

void printHelp() {
    Serial.println(F(""));
    Serial.println(F("======= REX AI - SERVO ACTION TESTER ======="));
    Serial.printf("  [TRANG THAI] | Trai: %d° | Phai: %d°\n", currentLeftAngle, currentRightAngle);
    Serial.println(F("--------------------------------------------"));
    Serial.println(F("  1  -> Chào hỏi (wave_hello)"));
    Serial.println(F("  2  -> Tập thể dục (exercise)"));
    Serial.println(F("  3  -> Cổ vũ / Năng động (cheer)"));
    Serial.println(F("  4  -> Làm nũng / Bị chọc ghẹo (cute)"));
    Serial.println(F("  5  -> Bắt chước chim cánh cụt (penguin)"));
    Serial.println(F("  6  -> Quét kiểm tra góc (sweep)"));
    Serial.println(F("  0  -> Reset cả 2 về tư thế duỗi thẳng nghỉ (55, 110)"));
    Serial.println(F("  ?  -> Hiện lại menu này"));
    Serial.println(F("============================================"));
    Serial.println(F("  Go số xong nhan Enter!"));
    Serial.println(F(""));
}

// ---- Các hành động test chi tiết ----

// 1. Chào hỏi
void actionWaveHello() {
    Serial.println(F("\n[1] Hanh dong: CHAO HOI (wave_hello)"));
    writeLeft(SERVO_LEFT_INIT);
    writeRight(65);
    delay(300);
    for (int i = 0; i < 3; i++) {
        writeRight(80);
        delay(300);
        writeRight(65);
        delay(300);
    }
    writeRight(130);
    Serial.println(F("  >> Hoan thanh."));
}

// 2. Tập thể dục
void actionExercise() {
    Serial.println(F("\n[2] Hanh dong: TAP THE DUC (exercise)"));
    // Bước 1: Trái 80, Phải 90
    writeBoth(80, 90);
    delay(500);
    // Bước 2: Trái 105, Phải 65
    writeBoth(105, 65);
    delay(500);
    // Bước 3: Trái 80, Phải 90
    writeBoth(80, 90);
    delay(500);
    // Bước 4: Trái 105, Phải 110
    writeBoth(105, 110);
    delay(500);
    // Bước 5: Trái 80, Phải 90
    writeBoth(80, 90);
    delay(500);
    // Bước 6: Trái 55, Phải 65
    writeBoth(55, 65);
    delay(500);
    // Bước 7: Trái 80, Phải 90
    writeBoth(80, 90);
    delay(500);
    // Bước 8: Trái 55, Phải 110 (về vị trí mặc định)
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

    if (c == "1")      { actionWaveHello(); }
    else if (c == "2") { actionExercise(); }
    else if (c == "3") { actionCheer(); }
    else if (c == "4") { actionCute(); }
    else if (c == "5") { actionPenguin(); }
    else if (c == "6") { actionSweep(); }
    else if (c == "0") { actionReset(); }
    else if (c == "?") { printHelp(); }
    else {
        Serial.println(F("  ?? Phím không hợp lệ. Gõ ? rồi Enter để xem menu."));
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
