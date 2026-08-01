// ============================================================
// Rex AI — Test Servo SG90 (Standalone)
// Board: ES3C28P (ESP32-S3 + 2.8" LCD)
// Nạp: pio run -e servo_test -t upload
// ============================================================
// Giới hạn an toàn (theo thiết kế phần cơ của Robot):
//   - Servo Trái: 65° đến 110°
//   - Servo Phải: 55° đến 105°
// ============================================================
// CHẾ ĐỘ DÒ GÓC / TINH CHỈNH TIỆN LỢI (Go xong nhan Enter):
//   L    → Chọn servo TRAI làm mục tiêu điều khiển
//   R    → Chọn servo PHAI làm mục tiêu điều khiển
//   B    → Chọn CẢ 2 servo làm mục tiêu điều khiển
//
//   <số> → Quay servo mục tiêu đến góc đó (tự động giới hạn theo vùng an toàn)
//   +    → Tăng góc servo mục tiêu thêm 5 độ
//   -    → Giảm góc servo mục tiêu đi 5 độ
//   ]    → Tăng góc servo mục tiêu thêm 1 độ (tinh chỉnh)
//   [    → Giảm góc servo mục tiêu đi 1 độ (tinh chỉnh)
//
// CÁC LỆNH KHÁC:
//   L90  → Servo trái quay 90° (tự chọn mục tiêu Trái)
//   R45  → Servo phải quay 45° (tự chọn mục tiêu Phải)
//   B90  → Cả 2 về 90° (tự chọn mục tiêu Cả 2)
//   1    → Quét an toàn (sweep trong vùng giới hạn)
//   2    → Vẫy tay an toàn (wave)
//   3    → Vỗ tay an toàn (clap)
//   4    → Nhún vai an toàn (shrug)
//   0    → Reset cả 2 về vị trí ban đầu (90 độ)
//   ?    → Hiện menu lệnh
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

// ---- Trạng thái dò góc ----
char activeTarget = 'B';     // 'L' (Trái), 'R' (Phải), 'B' (Cả 2)
int currentLeftAngle = SERVO_LEFT_INIT;    // Góc hiện tại của servo trái
int currentRightAngle = SERVO_RIGHT_INIT;  // Góc hiện tại của servo phải

// ---- Buffer nhập lệnh (chờ Enter mới xử lý) ----
String inputBuffer = "";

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
    Serial.println(F("========= SERVO TEST - MENU ========="));
    Serial.printf("  [MUC TIEU HIEN TAI: %s] | Trai: %d° (An toan: %d-%d) | Phai: %d° (An toan: %d-%d)\n", 
                  (activeTarget == 'L') ? "TRAI (IO2)" : (activeTarget == 'R') ? "PHAI (IO3)" : "CA 2 (B)",
                  currentLeftAngle, SERVO_LEFT_MIN, SERVO_LEFT_MAX,
                  currentRightAngle, SERVO_RIGHT_MIN, SERVO_RIGHT_MAX);
    Serial.println(F("-------------------------------------"));
    Serial.println(F("  L       -> Chuyen muc tieu sang servo TRAI"));
    Serial.println(F("  R       -> Chuyen muc tieu sang servo PHAI"));
    Serial.println(F("  B       -> Chuyen muc tieu sang CA 2 servo"));
    Serial.println(F("  <goc>   -> Quay muc tieu den goc do (tu gioi han an toan)"));
    Serial.println(F("  + / -   -> Tang / Giam nhanh 5 do"));
    Serial.println(F("  ] / [   -> Tang / Giam tinh chinh 1 do"));
    Serial.println(F("-------------------------------------"));
    Serial.println(F("  L<goc> R<goc> -> Set doc lap 2 ben (VD: L90 R90)"));
    Serial.println(F("  <gocL>,<gocP> -> Nhap nhanh 2 goc cach nhau dau phay (VD: 90,90)"));
    Serial.println(F("  L<goc>  -> Quay servo Trai (VD: L80)"));
    Serial.println(F("  R<goc>  -> Quay servo Phai (VD: R80)"));
    Serial.println(F("  B<goc>  -> Quay ca 2 ve cung 1 goc (VD: B90)"));
    Serial.println(F("  1 / 2   -> Quet (sweep) / Vay tay (wave) an toan"));
    Serial.println(F("  3 / 4   -> Vo tay (clap) / Nhun vai (shrug) an toan"));
    Serial.println(F("  0       -> Reset ca 2 ve goc ban dau (90 do)"));
    Serial.println(F("  ?       -> Hien menu nay"));
    Serial.println(F("====================================="));
    Serial.println(F(""));
}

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

void writeBoth(int angle) {
    writeLeft(angle);
    writeRight(angle);
}

void writeActive(int angle) {
    if (activeTarget == 'L') writeLeft(angle);
    else if (activeTarget == 'R') writeRight(angle);
    else writeBoth(angle);
}

void adjustActive(int step) {
    if (activeTarget == 'L') {
        writeLeft(currentLeftAngle + step);
    } else if (activeTarget == 'R') {
        writeRight(currentRightAngle + step);
    } else {
        int targetL = currentLeftAngle + step;
        int targetR = currentRightAngle + step;
        writeLeft(targetL);
        writeRight(targetR);
    }
}

// ---- Các hành động test an toan ----

void actionSweep() {
    Serial.println(F("[1] Quet trong vung an toan"));
    
    // Quét tay trái
    Serial.println(F("  Quet Trai..."));
    for (int a = SERVO_LEFT_MIN; a <= SERVO_LEFT_MAX; a += 5) {
        servoLeft.write(a);
        delay(30);
    }
    delay(200);
    for (int a = SERVO_LEFT_MAX; a >= SERVO_LEFT_MIN; a -= 5) {
        servoLeft.write(a);
        delay(30);
    }
    
    // Quét tay phải
    Serial.println(F("  Quet Phai..."));
    for (int a = SERVO_RIGHT_MIN; a <= SERVO_RIGHT_MAX; a += 5) {
        servoRight.write(a);
        delay(30);
    }
    delay(200);
    for (int a = SERVO_RIGHT_MAX; a >= SERVO_RIGHT_MIN; a -= 5) {
        servoRight.write(a);
        delay(30);
    }

    // Đưa cả hai về ban đầu
    writeLeft(SERVO_LEFT_INIT);
    writeRight(SERVO_RIGHT_INIT);
    Serial.println(F("  >> Xong."));
}

void actionWave() {
    Serial.println(F("[2] Vay tay an toan"));
    for (int i = 0; i < 3; i++) {
        writeBoth(100);
        delay(300);
        writeLeft(70);
        writeRight(75); // Tay phải tối thiểu là 65, nên dùng 75
        delay(300);
    }
    writeLeft(SERVO_LEFT_INIT);
    writeRight(SERVO_RIGHT_INIT);
    Serial.println(F("  >> Xong."));
}

void actionClap() {
    Serial.println(F("[3] Vo tay an toan"));
    writeBoth(100);
    delay(300);
    for (int i = 0; i < 3; i++) {
        writeLeft(75);
        writeRight(75);
        delay(200);
        writeLeft(95);
        writeRight(95);
        delay(200);
    }
    writeLeft(SERVO_LEFT_INIT);
    writeRight(SERVO_RIGHT_INIT);
    Serial.println(F("  >> Xong."));
}

void actionShrug() {
    Serial.println(F("[4] Nhun vai an toan"));
    writeLeft(75);
    writeRight(75);
    delay(600);
    writeLeft(SERVO_LEFT_INIT);
    writeRight(SERVO_RIGHT_INIT);
    Serial.println(F("  >> Xong."));
}

void actionReset() {
    writeLeft(SERVO_LEFT_INIT);
    writeRight(SERVO_RIGHT_INIT);
    Serial.printf("[0] Reset -> ve goc khoi tao: L=%d, R=%d\n", SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
}

// ---- Xử lý lệnh ----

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

    // A. Set doc lap: L<goc> R<goc> (VD: L90 R90)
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

    // B. Set doc lap bang dau phay: <gocL>,<gocP> (VD: 90,90)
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

    // 1. Chuyển đổi mục tiêu điều khiển nhanh
    if (c == "L") {
        activeTarget = 'L';
        Serial.printf("  >> Muc tieu: TRAI (IO2) | Goc hien tai: %d do\n", currentLeftAngle);
        return;
    }
    if (c == "R") {
        activeTarget = 'R';
        Serial.printf("  >> Muc tieu: PHAI (IO3) | Goc hien tai: %d do\n", currentRightAngle);
        return;
    }
    if (c == "B") {
        activeTarget = 'B';
        Serial.printf("  >> Muc tieu: CA 2 | Goc: Trai=%d, Phai=%d\n", currentLeftAngle, currentRightAngle);
        return;
    }

    // 2. Tinh chỉnh tăng/giảm góc (+/- hoặc [/])
    if (c == "+") {
        adjustActive(5);
        return;
    }
    if (c == "-") {
        adjustActive(-5);
        return;
    }
    if (c == "]") {
        adjustActive(1);
        return;
    }
    if (c == "[") {
        adjustActive(-1);
        return;
    }

    // 3. Nhập số góc trực tiếp (VD: "90" -> quay servo mục tiêu hiện tại đến 90)
    bool isNumeric = true;
    for (unsigned int i = 0; i < c.length(); i++) {
        if (!isDigit(c.charAt(i))) {
            isNumeric = false;
            break;
        }
    }
    if (isNumeric && c.length() > 0) {
        int angle = c.toInt();
        writeActive(angle);
        return;
    }

    // 4. Các lệnh preset cũ & Điều khiển gán trực tiếp (L<goc>, R<goc>, B<goc>)
    if (c == "0")      { actionReset(); }
    else if (c == "1") { actionSweep(); }
    else if (c == "2") { actionWave(); }
    else if (c == "3") { actionClap(); }
    else if (c == "4") { actionShrug(); }
    else if (c == "?") { printHelp(); }
    else if (c.startsWith("L")) {
        activeTarget = 'L';
        int angle = c.substring(1).toInt();
        writeLeft(angle);
    }
    else if (c.startsWith("R")) {
        activeTarget = 'R';
        int angle = c.substring(1).toInt();
        writeRight(angle);
    }
    else if (c.startsWith("B")) {
        activeTarget = 'B';
        int angle = c.substring(1).toInt();
        writeBoth(angle);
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

    Serial.println(F("\n=== Rex AI - Servo SG90 Test ==="));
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

    // Về vị trí khởi tạo ban đầu (90 độ)
    writeLeft(SERVO_LEFT_INIT);
    writeRight(SERVO_RIGHT_INIT);
    Serial.printf("\n  Vi tri khoi dau an toan: Trai=%d, Phai=%d\n", SERVO_LEFT_INIT, SERVO_RIGHT_INIT);

    // Bỏ auto-test quét lúc khởi động theo yêu cầu để giữ yên góc 110 và 55
    delay(100);

    Serial.println(F("\nSan sang! Go ? de xem menu.\n"));
    printHelp();
}

// ============================================================
// LOOP — Đọc từng ký tự, chờ Enter mới xử lý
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
