// Mecanum Wheel Robot firmware - pin map (docs/firmware-spec.md section 1 == cad/wiring.py PINS).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
#pragma once
#include "config.h"

#define PIN_VBAT 1    // divider 33 k / 10 k from the switched battery, ADC1_CH0
#define PIN_RGB RGB_PIN

// Front TB6612FNG: A = front-left (FL), B = front-right (FR)
#define PIN_F_AIN1 4
#define PIN_F_AIN2 5
#define PIN_F_PWMA 6
#define PIN_F_BIN1 7
#define PIN_F_BIN2 15
#define PIN_F_PWMB 16
// Rear TB6612FNG: A = rear-left (RL), B = rear-right (RR)
#define PIN_R_AIN1 17
#define PIN_R_AIN2 18
#define PIN_R_PWMA 8
#define PIN_R_BIN1 9
#define PIN_R_BIN2 10
#define PIN_R_PWMB 11
// STBY of both drivers (LOW = both bridges off)
#define PIN_STBY 12

// Wheel order FL, FR, RL, RR: IN1, IN2, PWM
static const int WHEEL_PINS[4][3] = {
    {PIN_F_AIN1, PIN_F_AIN2, PIN_F_PWMA},
    {PIN_F_BIN1, PIN_F_BIN2, PIN_F_PWMB},
    {PIN_R_AIN1, PIN_R_AIN2, PIN_R_PWMA},
    {PIN_R_BIN1, PIN_R_BIN2, PIN_R_PWMB},
};
