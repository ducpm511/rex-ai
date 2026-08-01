// ============================================================
// Rex AI — Test Servo SG90 (Standalone)
// Board: ES3C28P (ESP32-S3 + 2.8" LCD)
// Nạp: pio run -e servo_test -t upload
// ============================================================
// Servo trái: IO2 (GPIO 2)  |  Servo phải: IO3 (GPIO 3)
// ============================================================
// LỆNH (gõ xong nhấn Enter):
//   L90  → Servo trái quay 90°     R45  → Servo phải quay 45°
//   B0   → Cả 2 về 0°             B180 → Cả 2 tới 180°
//   1    → Quét (sweep)            2    → Vẫy tay (wave)
//   3    → Vỗ tay (clap)          4    → Nhún vai (shrug)
//   0    → Reset về 0°            ?    → Hiện menu
// ============================================================

#include <Arduino.h>
#include <ESP32Servo.h>

// ---- Cấu hình chân Servo ----
#define SERVO_LEFT_PIN   2   // IO2 trên board
#define SERVO_RIGHT_PIN  3   // IO3 trên board

// ---- SG90 Specifications ----
#define SERVO_MIN_US     500   // Pulse width tối thiểu (μs) → 0°
#define SERVO_MAX_US     2400  // Pulse width tối đa (μs)   → 180°
#define SERVO_FREQ_HZ    50    // Tần số PWM chuẩn cho servo

Servo servoLeft;
Servo servoRight;

// ---- Buffer nhập lệnh (chờ Enter mới xử lý) ----
String inputBuffer = "";

// ---- Hàm tiện ích ----

void printHelp() {
    Serial.println(F(""));
    Serial.println(F("========= SERVO TEST - MENU ========="));
    Serial.println(F("  L<goc>  Trai   (VD: L90 L0 L180)"));
    Serial.println(F("  R<goc>  Phai   (VD: R45 R0 R180)"));
    Serial.println(F("  B<goc>  Ca 2   (VD: B90 B0 B180)"));
    Serial.println(F("  1       Quet (sweep 0-180-0)"));
    Serial.println(F("  2       Vay tay (wave)"));
    Serial.println(F("  3       Vo tay (clap)"));
    Serial.println(F("  4       Nhun vai (shrug)"));
    Serial.println(F("  0       Reset ve 0 do"));
    Serial.println(F("  ?       Hien menu nay"));
    Serial.println(F("====================================="));
    Serial.println(F("  Go xong nhan Enter!"));
    Serial.println(F(""));
}

void setServoAngle(Servo& srv, const char* name, int angle) {
    angle = constrain(angle, 0, 180);
    srv.write(angle);
    Serial.printf("  >> %s -> %d do\n", name, angle);
}

// ---- Các hành động test ----

void actionSweep() {
    Serial.println(F("[1] Quet 0 -> 180 -> 0"));
    for (int a = 0; a <= 180; a += 5) {
        servoLeft.write(a);
        servoRight.write(a);
        delay(30);
    }
    delay(300);
    for (int a = 180; a >= 0; a -= 5) {
        servoLeft.write(a);
        servoRight.write(a);
        delay(30);
    }
    Serial.println(F("  >> Xong."));
}

void actionWave() {
    Serial.println(F("[2] Vay tay"));
    for (int i = 0; i < 3; i++) {
        servoLeft.write(90);
        servoRight.write(90);
        delay(300);
        servoLeft.write(30);
        servoRight.write(30);
        delay(300);
    }
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("  >> Xong."));
}

void actionClap() {
    Serial.println(F("[3] Vo tay"));
    servoLeft.write(90);
    servoRight.write(90);
    delay(300);
    for (int i = 0; i < 3; i++) {
        servoLeft.write(60);
        servoRight.write(60);
        delay(200);
        servoLeft.write(90);
        servoRight.write(90);
        delay(200);
    }
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("  >> Xong."));
}

void actionShrug() {
    Serial.println(F("[4] Nhun vai"));
    servoLeft.write(45);
    servoRight.write(45);
    delay(600);
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("  >> Xong."));
}

void actionReset() {
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("[0] Reset -> ca 2 ve 0 do."));
}

// ---- Xử lý lệnh ----

void processCommand(String cmd) {
    // Lọc chỉ giữ ASCII in được (bỏ \r \n null v.v.)
    String c = "";
    for (unsigned int i = 0; i < cmd.length(); i++) {
        char ch = cmd.charAt(i);
        if (ch >= 32 && ch <= 126) c += ch;
    }
    c.toUpperCase();
    if (c.length() == 0) return;

    Serial.printf("\n> %s\n", c.c_str());

    // Lệnh số: 0-4
    if (c == "0")      { actionReset(); }
    else if (c == "1") { actionSweep(); }
    else if (c == "2") { actionWave(); }
    else if (c == "3") { actionClap(); }
    else if (c == "4") { actionShrug(); }
    else if (c == "?") { printHelp(); }
    // Lệnh chữ + số: L R B
    else if (c.startsWith("L")) {
        int angle = c.substring(1).toInt();
        setServoAngle(servoLeft, "Trai(IO2)", angle);
    }
    else if (c.startsWith("R")) {
        int angle = c.substring(1).toInt();
        setServoAngle(servoRight, "Phai(IO3)", angle);
    }
    else if (c.startsWith("B")) {
        int angle = c.substring(1).toInt();
        setServoAngle(servoLeft, "Trai(IO2)", angle);
        setServoAngle(servoRight, "Phai(IO3)", angle);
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

    // Về vị trí 0° ban đầu
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("\n  Vi tri ban dau: 0 do"));

    // Auto-test
    Serial.println(F("\nAuto-test: Sweep..."));
    delay(500);
    actionSweep();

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
            // Nhận Enter → xử lý lệnh
            if (inputBuffer.length() > 0) {
                processCommand(inputBuffer);
                inputBuffer = "";
            }
        } else {
            // Tích lũy ký tự vào buffer
            inputBuffer += c;
        }
    }
    delay(10);
}
