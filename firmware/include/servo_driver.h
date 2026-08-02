#ifndef SERVO_DRIVER_H
#define SERVO_DRIVER_H

#include <ESP32Servo.h>
#include "config.h"

class ServoDriver {
private:
    Servo servoLeft;
    Servo servoRight;

    int curLeft = SERVO_LEFT_INIT;
    int curRight = SERVO_RIGHT_INIT;

    // Ghi góc có giới hạn an toàn
    void writeLeftSafe(int angle) {
        curLeft = constrain(angle, SERVO_LEFT_MIN, SERVO_LEFT_MAX);
        servoLeft.write(curLeft);
    }

    void writeRightSafe(int angle) {
        curRight = constrain(angle, SERVO_RIGHT_MIN, SERVO_RIGHT_MAX);
        servoRight.write(curRight);
    }

    void writeBothSafe(int leftAngle, int rightAngle) {
        writeLeftSafe(leftAngle);
        writeRightSafe(rightAngle);
    }

    // Quét góc mượt (sweep)
    void sweepLeftSafe(int target, int stepDelay) {
        int step = (target > curLeft) ? 1 : -1;
        while (curLeft != target) {
            writeLeftSafe(curLeft + step);
            delay(stepDelay);
        }
    }

    void sweepRightSafe(int target, int stepDelay) {
        int step = (target > curRight) ? 1 : -1;
        while (curRight != target) {
            writeRightSafe(curRight + step);
            delay(stepDelay);
        }
    }

    // Trạng thái nhảy múa không chặn (Non-blocking dancing state)
    bool isDancing = false;
    unsigned long lastDanceUpdate = 0;
    int danceStep = 0;

    bool isDancingTrend = false;

public:
    void init() {
        ESP32PWM::allocateTimer(0);
        ESP32PWM::allocateTimer(1);
        servoLeft.setPeriodHertz(50);
        servoRight.setPeriodHertz(50);
        
        servoLeft.attach(SERVO_LEFT_PIN, 500, 2400);
        servoRight.attach(SERVO_RIGHT_PIN, 500, 2400);

        resetPosition();
    }

    void resetPosition() {
        writeBothSafe(SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
    }

    void startDance() {
        isDancing = true;
        danceStep = 0;
        lastDanceUpdate = millis();
    }

    void stopDance() {
        isDancing = false;
        resetPosition();
    }

    void startDanceTrend() {
        isDancingTrend = true;
    }

    void stopDanceTrend() {
        isDancingTrend = false;
        resetPosition();
    }

    void updateTrend(unsigned long elapsed) {
        if (!isDancingTrend) return;
        
        // 1. Dừng lần 1 (2.5s - 3.5s): Đỉnh trái (100), đáy phải (65)
        if (elapsed >= 2500 && elapsed < 3500) {
            writeBothSafe(100, 65);
            return;
        }
        
        // 2. Dừng lần 2 (5.5s - 6.5s): Đáy trái (55), đỉnh phải (110)
        if (elapsed >= 5500 && elapsed < 6500) {
            writeBothSafe(55, 110);
            return;
        }
        
        // 3. Thời gian nhảy thực tế (loại bỏ các khoảng dừng để nhịp liên tục)
        unsigned long activeTime = elapsed;
        if (elapsed >= 3500 && elapsed < 5500) {
            activeTime -= 1000; // bù khoảng dừng lần 1 (1s)
        } else if (elapsed >= 6500) {
            activeTime -= 2000; // bù cả hai khoảng dừng (2s)
        }
        
        // Nhịp quét chậm lại một xíu: 200ms mỗi bước
        int step = (activeTime / 200) % 2;
        if (step == 0) {
            writeBothSafe(70, 110);
        } else {
            writeBothSafe(55, 80);
        }
    }

    void update() {
        if (!isDancing) return;
        if (millis() - lastDanceUpdate >= 500) { // Mỗi 500ms chuyển động tay trái/phải so le
            lastDanceUpdate = millis();
            if (danceStep == 0) {
                // Nhấc tay trái lên (95), tay phải hạ xuống (80)
                writeBothSafe(95, 80);
                danceStep = 1;
            } else {
                // Tay trái hạ xuống (70), tay phải nhấc lên (110)
                writeBothSafe(70, 110);
                danceStep = 0;
            }
        }
    }

    void executeAction(const String& action) {
        if (action == "wave_left") {
            for (int i = 0; i < 2; i++) {
                writeLeftSafe(100);
                delay(300);
                writeLeftSafe(70);
                delay(300);
            }
            writeLeftSafe(SERVO_LEFT_INIT);
        }
        else if (action == "wave_right") {
            for (int i = 0; i < 2; i++) {
                writeRightSafe(100);
                delay(300);
                writeRightSafe(75); // An toàn cho tay phải (min 65)
                delay(300);
            }
            writeRightSafe(SERVO_RIGHT_INIT);
        }
        else if (action == "wave_both") {
            for (int i = 0; i < 2; i++) {
                writeBothSafe(100, 100);
                delay(300);
                writeBothSafe(70, 75); // An toàn cho cả 2 bên
                delay(300);
            }
            resetPosition();
        }
        else if (action == "raise_both") {
            writeBothSafe(100, 100);
            delay(1500);
            resetPosition();
        }
        else if (action == "clap") {
            writeBothSafe(100, 100);
            delay(300);
            for (int i = 0; i < 3; i++) {
                writeBothSafe(75, 75);
                delay(200);
                writeBothSafe(95, 95);
                delay(200);
            }
            resetPosition();
        }
        else if (action == "shrug") {
            writeBothSafe(75, 75);
            delay(400);
            resetPosition();
        }
        else if (action == "wave_hello") {
            writeLeftSafe(SERVO_LEFT_INIT);
            // 110 -> 65: Quét chậm (10ms)
            sweepRightSafe(65, 10);
            delay(150);
            // Lắc 2 lần: Quét nhanh (5ms)
            for (int i = 0; i < 2; i++) {
                sweepRightSafe(80, 5);
                delay(150);
                sweepRightSafe(65, 5);
                delay(150);
            }
            // 65 -> 110: Quét chậm (10ms) về vị trí mặc định mới
            sweepRightSafe(SERVO_RIGHT_INIT, 10);
        }
        else if (action == "exercise") {
            writeBothSafe(80, 90);
            delay(500);
            writeBothSafe(105, 65);
            delay(500);
            writeBothSafe(80, 90);
            delay(500);
            writeBothSafe(105, 110);
            delay(500);
            writeBothSafe(80, 90);
            delay(500);
            writeBothSafe(55, 65);
            delay(500);
            writeBothSafe(80, 90);
            delay(500);
            writeBothSafe(55, 110);
        }
        else if (action == "cheer") {
            for (int i = 0; i < 3; i++) {
                writeBothSafe(105, 65);
                delay(250);
                writeBothSafe(70, 100);
                delay(250);
            }
            writeBothSafe(SERVO_LEFT_INIT, SERVO_RIGHT_INIT);
        }
        else if (action == "cute") {
            for (int i = 0; i < 3; i++) {
                writeBothSafe(70, 80);
                delay(300);
                writeBothSafe(55, 110);
                delay(300);
            }
        }
        else if (action == "penguin") {
            writeLeftSafe(55);
            writeRightSafe(80);
            delay(500);
            for (int i = 0; i < 3; i++) {
                writeBothSafe(70, 110);
                delay(500);
                writeBothSafe(55, 80);
                delay(500);
            }
            writeBothSafe(55, 110);
        }
        else { // "none"
            resetPosition();
        }
    }
};

#endif // SERVO_DRIVER_H
