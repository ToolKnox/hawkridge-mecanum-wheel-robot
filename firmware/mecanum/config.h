// Mecanum Wheel Robot firmware - constants (docs/firmware-spec.md section 10).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
// Values marked "setting" are defaults; they can be changed at run time with `set` and stored with `save`.
#pragma once

#define LOOP_MS 5                // control step, 200 Hz
#define V_MOTOR_MAX_MV 6000      // TT motors are 3-6 V parts: duty is capped to this voltage
#define VBAT_LOW_BOOT_MV 6600    // below this at boot -> LOW_BATT
#define VBAT_LOW_RUN_MV 6400     // below this for VBAT_LOW_FILTER_MS -> LOW_BATT
#define VBAT_LOW_FILTER_MS 2000
#define VBAT_FAULT_MV 4000       // below this: divider fault or USB only -> duty 0, arm and tests refused
#define VBAT_DIV_NUM 43          // VBAT = pin mV x 43 / 10 (33 k over 10 k)
#define VBAT_DIV_DEN 10
#define VBAT_PERIOD_MS 100       // VBAT sample period, filter alpha 1/8
#define CMD_TIMEOUT_MS 300       // no valid drive command for this long -> stop and disarm
#define CMD_PERIOD_MS 50         // the web page sends a drive command this often
#define BRAKE_MS 50              // stop = brake all four for this long, then coast and STBY LOW
#define WHEEL_TEST_MAX_MS 1000
#define DRIVE_TEST_MAX_MS 2000
#define PATTERN_LEG_MS 800
#define PATTERN_PCT 40
#define CONSOLE_LINE_MAX 72      // "wifi " + a 63-character password = 68
#define PWM_HZ 20000
#define PWM_BITS 10
#define DUTY_FULL 1023
#define RGB_PIN 38               // on-board RGB LED of the DevKitC-1 v1.1 (many clones: 48)
#define RGB_BRIGHT 40            // 0..255, the on-board LED is very bright

// settings (defaults; range in brackets)
#define SPEED_PCT_DEF 60         // [20..100]
#define ACCEL_PCT_S_DEF 300      // [50..2000]
#define DECEL_PCT_S_DEF 600      // [50..4000]
#define TRIM_DEF 100             // [80..100] per wheel
#define INV_DEF 0                // [0/1] per wheel
