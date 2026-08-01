// ============================================================
// Rex AI — Test Servo SG90 (Standalone, không cần WiFi/Audio/Display)
// Board: ES3C28P (ESP32-S3 + 2.8" LCD)
// Nạp: pio run -e servo_test -t upload
// Monitor: pio run -e servo_test -t monitor (115200 baud)
// ============================================================
// Chân servo trên board:
//   Servo trái  : IO2 (GPIO 2)
//   Servo phải  : IO3 (GPIO 3)
// ============================================================
// Lệnh Serial (gửi qua Serial Monitor):
//   L90   → Servo trái quay tới 90°
//   R45   → Servo phải quay tới 45°
//   B0    → Cả 2 servo về 0°
//   B180  → Cả 2 servo tới 180°
//   SWEEP → Quét 0°→180°→0° cả 2 servo
//   WAVE  → Vẫy cả 2 tay
//   CLAP  → Vỗ tay
//   SHRUG → Nhún vai
//   RESET → Về vị trí 0°
//   HELP  → Hiện danh sách lệnh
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

// ---- Hàm tiện ích ----

void printHelp() {
    Serial.println(F(""));
    Serial.println(F("╔══════════════════════════════════════════════╗"));
    Serial.println(F("║       🤖 Rex AI — Servo SG90 Test CLI       ║"));
    Serial.println(F("╠══════════════════════════════════════════════╣"));
    Serial.println(F("║  L<angle>  Servo trái  (VD: L90, L0, L180)  ║"));
    Serial.println(F("║  R<angle>  Servo phải  (VD: R45, R0, R180)  ║"));
    Serial.println(F("║  B<angle>  Cả 2 servo  (VD: B90, B0, B180)  ║"));
    Serial.println(F("║  SWEEP     Quét 0° → 180° → 0°              ║"));
    Serial.println(F("║  WAVE      Vẫy cả 2 tay                     ║"));
    Serial.println(F("║  CLAP      Vỗ tay                           ║"));
    Serial.println(F("║  SHRUG     Nhún vai                         ║"));
    Serial.println(F("║  RESET     Về vị trí 0°                     ║"));
    Serial.println(F("║  HELP      Hiện menu này                    ║"));
    Serial.println(F("╚══════════════════════════════════════════════╝"));
    Serial.println(F(""));
}

void setServoAngle(Servo& srv, const char* name, int angle) {
    angle = constrain(angle, 0, 180);
    srv.write(angle);
    Serial.printf("  ✅ %s → %d°\n", name, angle);
}

// ---- Các hành động test ----

void actionSweep() {
    Serial.println(F("🔄 SWEEP: Quét 0° → 180° → 0°"));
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
    Serial.println(F("  ✅ SWEEP hoàn tất."));
}

void actionWave() {
    Serial.println(F("👋 WAVE: Vẫy cả 2 tay"));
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
    Serial.println(F("  ✅ WAVE hoàn tất."));
}

void actionClap() {
    Serial.println(F("👏 CLAP: Vỗ tay"));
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
    Serial.println(F("  ✅ CLAP hoàn tất."));
}

void actionShrug() {
    Serial.println(F("🤷 SHRUG: Nhún vai"));
    servoLeft.write(45);
    servoRight.write(45);
    delay(600);
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("  ✅ SHRUG hoàn tất."));
}

void actionReset() {
    Serial.println(F("🔁 RESET: Về vị trí 0°"));
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("  ✅ Cả 2 servo đã về 0°."));
}

// ---- Xử lý lệnh Serial ----

void processCommand(String cmd) {
    cmd.trim();
    // Loại bỏ ký tự ẩn (\r, \n, null) mà Serial Monitor có thể gửi kèm
    String clean = "";
    for (unsigned int i = 0; i < cmd.length(); i++) {
        char c = cmd.charAt(i);
        if (c >= 32 && c <= 126) clean += c;  // chỉ giữ ASCII in được
    }
    clean.toUpperCase();

    if (clean.length() == 0) return;

    Serial.printf("\n📨 Lệnh: \"%s\"\n", clean.c_str());

    if (clean == "SWEEP") {
        actionSweep();
    }
    else if (clean == "WAVE") {
        actionWave();
    }
    else if (clean == "CLAP") {
        actionClap();
    }
    else if (clean == "SHRUG") {
        actionShrug();
    }
    else if (clean == "RESET") {
        actionReset();
    }
    else if (clean == "HELP") {
        printHelp();
    }
    else if (clean.startsWith("L")) {
        int angle = clean.substring(1).toInt();
        setServoAngle(servoLeft, "Servo Trái (IO2)", angle);
    }
    else if (clean.startsWith("R")) {
        int angle = clean.substring(1).toInt();
        setServoAngle(servoRight, "Servo Phải (IO3)", angle);
    }
    else if (clean.startsWith("B")) {
        int angle = clean.substring(1).toInt();
        setServoAngle(servoLeft, "Servo Trái (IO2)", angle);
        setServoAngle(servoRight, "Servo Phải (IO3)", angle);
    }
    else {
        Serial.println(F("  ⚠️ Lệnh không hợp lệ! Gõ HELP để xem danh sách."));
    }
}

// ============================================================
// SETUP
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println(F("\n"));
    Serial.println(F("╔══════════════════════════════════════════════╗"));
    Serial.println(F("║    🤖 Rex AI — Servo SG90 Test Program      ║"));
    Serial.println(F("║    Board: ES3C28P (ESP32-S3)                 ║"));
    Serial.println(F("╚══════════════════════════════════════════════╝"));
    Serial.println(F(""));

    // Cấp phát PWM timer cho ESP32Servo
    ESP32PWM::allocateTimer(0);
    ESP32PWM::allocateTimer(1);

    // Khởi tạo Servo trái (IO2)
    servoLeft.setPeriodHertz(SERVO_FREQ_HZ);
    if (servoLeft.attach(SERVO_LEFT_PIN, SERVO_MIN_US, SERVO_MAX_US)) {
        Serial.printf("  ✅ Servo Trái  : GPIO %d — Attached OK\n", SERVO_LEFT_PIN);
    } else {
        Serial.printf("  ❌ Servo Trái  : GPIO %d — Attach FAILED!\n", SERVO_LEFT_PIN);
    }

    // Khởi tạo Servo phải (IO3)
    servoRight.setPeriodHertz(SERVO_FREQ_HZ);
    if (servoRight.attach(SERVO_RIGHT_PIN, SERVO_MIN_US, SERVO_MAX_US)) {
        Serial.printf("  ✅ Servo Phải  : GPIO %d — Attached OK\n", SERVO_RIGHT_PIN);
    } else {
        Serial.printf("  ❌ Servo Phải  : GPIO %d — Attach FAILED!\n", SERVO_RIGHT_PIN);
    }

    // Về vị trí 0° ban đầu
    servoLeft.write(0);
    servoRight.write(0);
    Serial.println(F("\n  📍 Vị trí ban đầu: 0° (cả 2 servo)"));

    // Auto-test: sweep 1 lần để xác nhận servo hoạt động
    Serial.println(F("\n🧪 Auto-test: Sweep 0° → 180° → 0°..."));
    delay(500);
    actionSweep();

    Serial.println(F("\n✅ Khởi tạo hoàn tất! Gõ HELP để xem lệnh.\n"));
    printHelp();
}

// ============================================================
// LOOP — Đọc lệnh từ Serial
// ============================================================
void loop() {
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        processCommand(cmd);
    }
    delay(10);
}
