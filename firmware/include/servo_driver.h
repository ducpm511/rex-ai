#ifndef SERVO_DRIVER_H
#define SERVO_DRIVER_H

#include <ESP32Servo.h>
#include "config.h"

class ServoDriver {
private:
    Servo servoLeft;
    Servo servoRight;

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
        servoLeft.write(0);
        servoRight.write(0);
    }

    void executeAction(const String& action) {
        if (action == "wave_left") {
            for (int i = 0; i < 2; i++) {
                servoLeft.write(90);
                delay(300);
                servoLeft.write(30);
                delay(300);
            }
            servoLeft.write(0);
        }
        else if (action == "wave_right") {
            for (int i = 0; i < 2; i++) {
                servoRight.write(90);
                delay(300);
                servoRight.write(30);
                delay(300);
            }
            servoRight.write(0);
        }
        else if (action == "wave_both") {
            for (int i = 0; i < 2; i++) {
                servoLeft.write(90);
                servoRight.write(90);
                delay(300);
                servoLeft.write(30);
                servoRight.write(30);
                delay(300);
            }
            resetPosition();
        }
        else if (action == "raise_both") {
            servoLeft.write(90);
            servoRight.write(90);
            delay(1500);
            resetPosition();
        }
        else if (action == "clap") {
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
            resetPosition();
        }
        else if (action == "shrug") {
            servoLeft.write(45);
            servoRight.write(45);
            delay(400);
            resetPosition();
        }
        else { // "none"
            resetPosition();
        }
    }
};

#endif // SERVO_DRIVER_H
