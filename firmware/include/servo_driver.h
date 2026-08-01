#ifndef SERVO_DRIVER_H
#define SERVO_DRIVER_H

#include <ESP32Servo.h>
#include "config.h"

class ServoDriver {
private:
    Servo servoLeft;
    Servo servoRight;

    // Ghi góc có giới hạn an toàn
    void writeLeftSafe(int angle) {
        int safeAngle = constrain(angle, SERVO_LEFT_MIN, SERVO_LEFT_MAX);
        servoLeft.write(safeAngle);
    }

    void writeRightSafe(int angle) {
        int safeAngle = constrain(angle, SERVO_RIGHT_MIN, SERVO_RIGHT_MAX);
        servoRight.write(safeAngle);
    }

    void writeBothSafe(int leftAngle, int rightAngle) {
        writeLeftSafe(leftAngle);
        writeRightSafe(rightAngle);
    }

    // Trạng thái nhảy múa không chặn (Non-blocking dancing state)
    bool isDancing = false;
    unsigned long lastDanceUpdate = 0;
    int danceStep = 0;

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
            writeRightSafe(65);
            delay(300);
            for (int i = 0; i < 3; i++) {
                writeRightSafe(80);
                delay(300);
                writeRightSafe(65);
                delay(300);
            }
            writeRightSafe(130);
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
