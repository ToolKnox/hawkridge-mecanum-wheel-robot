// Mecanum Wheel Robot firmware - all control logic, hardware-free (host-tested in host-tests/).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
//
// Written from docs/firmware-spec.md only. The .ino maps this logic to pins, ADC, LEDC, Wi-Fi, web server and NVS.
// Units: wheel speeds are milli-percent (100000 = 100 %), times are uint32_t milliseconds compared with elapsed()
// so they stay correct across the millis() wrap.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"

namespace mw {

enum State { IDLE, ARMED, DRIVE, TEST, LOW_BATT };
enum WheelId { FL = 0, FR = 1, RL = 2, RR = 3 };
enum Src { SRC_CONSOLE, SRC_WEB };
enum SaveBits { SAVE_SETTINGS = 1, SAVE_WIFI = 2 };
enum TestKind { T_NONE, T_WHEEL, T_DRIVE, T_PATTERN };

static const char* const WHEEL_NAMES[4] = {"FL", "FR", "RL", "RR"};

inline const char* stateName(State s) {
  switch (s) {
    case IDLE: return "IDLE";
    case ARMED: return "ARMED";
    case DRIVE: return "DRIVE";
    case TEST: return "TEST";
    default: return "LOW_BATT";
  }
}

inline bool elapsed(uint32_t now, uint32_t start, uint32_t interval) { return (uint32_t)(now - start) >= interval; }

inline int32_t iabs(int32_t v) { return v < 0 ? -v : v; }

// ---------------------------------------------------------------- drive math (spec section 5)

// Raw mixing for rollers in an X seen from above, in percent (may exceed 100).
inline void mixRaw(int32_t f, int32_t r, int32_t t, int32_t out[4]) {
  out[FL] = f + r + t;
  out[FR] = f - r - t;
  out[RL] = f - r + t;
  out[RR] = f + r - t;
}

// Mixing -> normalise by the largest wheel -> speed limit -> trims. Result in milli-percent.
inline void wheelTargets(int32_t f, int32_t r, int32_t t, int32_t speedPct, const uint8_t trim[4], int32_t out[4]) {
  int32_t raw[4];
  mixRaw(f, r, t, raw);
  int32_t m = 0;
  for (int i = 0; i < 4; i++)
    if (iabs(raw[i]) > m) m = iabs(raw[i]);
  for (int i = 0; i < 4; i++) {
    int64_t v = (int64_t)raw[i] * 1000;
    if (m > 100) v = v * 100 / m;
    v = v * speedPct / 100;
    v = v * trim[i] / 100;
    out[i] = (int32_t)v;
  }
}

inline int32_t towards(int32_t cur, int32_t target, int32_t step) {
  if (cur < target) return cur + step >= target ? target : cur + step;
  if (cur > target) return cur - step <= target ? target : cur - step;
  return cur;
}

// One ramp step: growing magnitude moves by `up`, shrinking by `down`; a sign change first shrinks to exactly 0.
inline int32_t rampStep(int32_t cur, int32_t target, int32_t up, int32_t down) {
  if ((cur > 0 && target < 0) || (cur < 0 && target > 0)) return towards(cur, 0, down);
  return towards(cur, target, iabs(target) > iabs(cur) ? up : down);
}

// Duty limit that keeps the motor voltage at V_MOTOR_MAX_MV; 0 when the reading is a fault (or USB only).
inline uint16_t dutyMaxFor(uint32_t vbatMv) {
  if (vbatMv < VBAT_FAULT_MV) return 0;
  uint32_t d = (uint32_t)DUTY_FULL * V_MOTOR_MAX_MV / vbatMv;
  return (uint16_t)(d > DUTY_FULL ? DUTY_FULL : d);
}

// Signed duty for a wheel speed in milli-percent, rounded.
inline int16_t dutyOf(int32_t milliPct, uint16_t dutyMax) {
  int32_t d = (int32_t)(((int64_t)iabs(milliPct) * dutyMax + 50000) / 100000);
  return (int16_t)(milliPct < 0 ? -d : d);
}

inline uint32_t vbatFromPin(uint32_t pinMv) { return pinMv * VBAT_DIV_NUM / VBAT_DIV_DEN; }

// Strict integer parse: optional '-', 1..6 digits, nothing else.
inline bool parseInt(const char* s, int32_t& out) {
  if (!s) return false;
  bool neg = false;
  if (*s == '-') { neg = true; s++; }
  int n = 0;
  int32_t v = 0;
  for (; *s; s++, n++) {
    if (*s < '0' || *s > '9' || n >= 6) return false;
    v = v * 10 + (*s - '0');
  }
  if (n == 0) return false;
  out = neg ? -v : v;
  return true;
}

inline bool validPassword(const char* p) {
  size_t n = strlen(p);
  if (n < 8 || n > 63) return false;
  for (size_t i = 0; i < n; i++)
    if (p[i] < 0x20 || p[i] > 0x7e) return false;
  return true;
}

// Value of `key` in "a=1&b=2" (no URL decoding: the page sends plain integers and hex).
inline bool queryArg(const char* q, const char* key, char* out, size_t outLen) {
  size_t kl = strlen(key);
  const char* p = q;
  while (p && *p) {
    const char* amp = strchr(p, '&');
    size_t len = amp ? (size_t)(amp - p) : strlen(p);
    if (len > kl && strncmp(p, key, kl) == 0 && p[kl] == '=') {
      size_t vl = len - kl - 1;
      if (vl >= outLen) return false;
      memcpy(out, p + kl + 1, vl);
      out[vl] = 0;
      return true;
    }
    p = amp ? amp + 1 : nullptr;
  }
  return false;
}

// ---------------------------------------------------------------- settings (spec section 10)

struct Settings {
  uint8_t speed = SPEED_PCT_DEF;
  uint16_t accel = ACCEL_PCT_S_DEF;
  uint16_t decel = DECEL_PCT_S_DEF;
  uint8_t trim[4] = {TRIM_DEF, TRIM_DEF, TRIM_DEF, TRIM_DEF};
  uint8_t inv[4] = {INV_DEF, INV_DEF, INV_DEF, INV_DEF};
};

struct SettingDef {
  const char* name;
  int32_t lo, hi;
};
static const SettingDef SETTING_DEFS[] = {
    {"speed", 20, 100},    {"accel", 50, 2000},  {"decel", 50, 4000},  {"trim_fl", 80, 100},
    {"trim_fr", 80, 100},  {"trim_rl", 80, 100}, {"trim_rr", 80, 100}, {"inv_fl", 0, 1},
    {"inv_fr", 0, 1},      {"inv_rl", 0, 1},     {"inv_rr", 0, 1},
};
static const int SETTING_COUNT = (int)(sizeof(SETTING_DEFS) / sizeof(SETTING_DEFS[0]));

inline int32_t settingGet(const Settings& s, int i) {
  if (i == 0) return s.speed;
  if (i == 1) return s.accel;
  if (i == 2) return s.decel;
  if (i < 7) return s.trim[i - 3];
  return s.inv[i - 7];
}

inline void settingPut(Settings& s, int i, int32_t v) {
  if (i == 0) s.speed = (uint8_t)v;
  else if (i == 1) s.accel = (uint16_t)v;
  else if (i == 2) s.decel = (uint16_t)v;
  else if (i < 7) s.trim[i - 3] = (uint8_t)v;
  else s.inv[i - 7] = (uint8_t)v;
}

inline bool settingsValid(const Settings& s) {
  for (int i = 0; i < SETTING_COUNT; i++) {
    int32_t v = settingGet(s, i);
    if (v < SETTING_DEFS[i].lo || v > SETTING_DEFS[i].hi) return false;
  }
  return true;
}

// ---------------------------------------------------------------- robot

struct Inputs {
  uint16_t vbatPinMv = 0;  // ADC reading at GPIO1 in mV
};

struct Outputs {
  int16_t duty[4] = {0, 0, 0, 0};  // signed duty per wheel after INV (0 = coast)
  bool brake[4] = {false, false, false, false};
  bool stby = false;
  uint8_t r = 0, g = 0, b = 0;
};

class Robot {
 public:
  void begin(uint32_t now) {
    state_ = IDLE;
    lastTick_ = now;
    vbatInit_ = false;
    strcpy(reason_, "boot");
  }

  // ---- control step (call every LOOP_MS)
  Outputs tick(uint32_t now, const Inputs& in) {
    uint32_t dt = vbatInit_ ? (uint32_t)(now - lastTick_) : LOOP_MS;
    if (dt > 4 * LOOP_MS) dt = 4 * LOOP_MS;
    lastTick_ = now;
    sampleVbat(now, in.vbatPinMv);
    dutyMax_ = dutyMaxFor(vbatMv_);

    // Priority (spec section 4): stop request > low battery > link timeout > state logic.
    bool low = vbatMv_ >= VBAT_FAULT_MV && vbatMv_ < VBAT_LOW_RUN_MV;
    if (!low) lowActive_ = false;
    else if (!lowActive_) { lowActive_ = true; lowSince_ = now; }
    bool lowDue = (bootLow_ || (lowActive_ && elapsed(now, lowSince_, VBAT_LOW_FILTER_MS))) && state_ != LOW_BATT;
    bool linkDue = (state_ == ARMED || state_ == DRIVE) && elapsed(now, lastCmdT_, CMD_TIMEOUT_MS);
    bool faultDue = (state_ == DRIVE || state_ == TEST) && dutyMax_ == 0;
    const char* why = stopReq_ ? "stop" : lowDue ? "lowbatt" : linkDue ? "link" : faultDue ? "vbat" : nullptr;
    stopReq_ = false;
    bootLow_ = false;
    if (why) {
      if (strcmp(why, "lowbatt") == 0) stopNow(now, why, LOW_BATT);
      else if (state_ != LOW_BATT) stopNow(now, why, IDLE);
    }

    if (!braking_) runState(now, dt);
    rollCps(now);
    return outputs(now);
  }

  // ---- arming and driving (spec section 6)
  const char* arm(uint32_t now, uint32_t rnd) {
    if (state_ != IDLE) return "ERR busy";
    if (dutyMax_ == 0) return "ERR vbat";
    snprintf(token_, sizeof(token_), "%08lx", (unsigned long)rnd);
    haveSeq_ = false;
    cmd_[0] = cmd_[1] = cmd_[2] = 0;
    lastCmdT_ = now;
    state_ = ARMED;
    strcpy(reason_, "none");
    return token_;
  }

  const char* drive(uint32_t now, const char* f, const char* r, const char* t, const char* seq, const char* tok) {
    if (state_ != ARMED && state_ != DRIVE) return "ERR disarmed";
    if (!tok || strcmp(tok, token_) != 0) return "ERR token";
    int32_t v[3], s;
    const char* a[3] = {f, r, t};
    for (int i = 0; i < 3; i++)
      if (!parseInt(a[i], v[i]) || v[i] < -100 || v[i] > 100) return "ERR range";
    if (!parseInt(seq, s) || s < 0 || s > 65535) return "ERR range";
    if (haveSeq_) {
      uint16_t d = (uint16_t)((uint16_t)s - lastSeq_);
      if (d == 0 || d >= 32768) return "ERR seq";  // repeated or older: ignored, timeout not refreshed
    }
    haveSeq_ = true;
    lastSeq_ = (uint16_t)s;
    lastCmdT_ = now;
    for (int i = 0; i < 3; i++) cmd_[i] = v[i];
    cmdCount_++;
    return "OK";
  }

  const char* disarm(uint32_t now, const char* tok) {
    if (state_ != ARMED && state_ != DRIVE) return "ERR disarmed";
    if (!tok || strcmp(token_, tok) != 0) return "ERR token";
    stopNow(now, "disarm", IDLE);
    return "OK";
  }

  // Accepted from anyone in every state; acted on first thing in the next tick (no ramp).
  const char* stop() {
    stopReq_ = true;
    return "OK";
  }

  // ---- console (spec section 9): feed characters, read reply()
  void feed(uint32_t now, char c) {
    if (c == '\n' || c == '\r') {
      if (over_) setReply("ERR ?");
      else if (lineLen_ > 0) { line_[lineLen_] = 0; command(now, line_, SRC_CONSOLE); }
      memset(line_, 0, sizeof(line_));  // the line may hold the Wi-Fi password
      lineLen_ = 0;
      over_ = false;
      return;
    }
    if (over_) return;
    if (lineLen_ >= CONSOLE_LINE_MAX) { over_ = true; memset(line_, 0, sizeof(line_)); lineLen_ = 0; return; }
    line_[lineLen_++] = c;
  }

  // One command line from the console or from the web page (/api/cmd); the reply is also left in reply().
  const char* command(uint32_t now, const char* line, Src src) {
    char buf[CONSOLE_LINE_MAX + 1];
    if (strlen(line) > CONSOLE_LINE_MAX) return setReply("ERR ?");
    strcpy(buf, line);
    char* argv[6];
    int argc = 0;
    // "wifi <password>": the password is the rest of the line (it may contain spaces)
    if (strncmp(buf, "wifi ", 5) == 0) {
      const char* r = wifiCmd(buf + 5, src);
      memset(buf, 0, sizeof(buf));
      return r;
    }
    for (char* p = strtok(buf, " "); p && argc < 6; p = strtok(nullptr, " ")) argv[argc++] = p;
    if (argc == 0) return setReply("ERR ?");
    const char* c = argv[0];
    if (strcmp(c, "help") == 0 && argc == 1)
      return setReply("help status stop wheel drive pattern set get save wifi");
    if (strcmp(c, "status") == 0 && argc == 1) return setReply(statusLine());
    if (strcmp(c, "stop") == 0 && argc == 1) return setReply(stop());
    if (strcmp(c, "get") == 0 && argc == 1) return setReply(getLine());
    if (state_ != IDLE) {
      if (isCommand(c)) return setReply("ERR busy");
      return setReply("ERR ?");
    }
    if (strcmp(c, "wheel") == 0 && argc == 4) return setReply(wheelCmd(now, argv[1], argv[2], argv[3]));
    if (strcmp(c, "drive") == 0 && argc == 5) return setReply(driveTest(now, argv[1], argv[2], argv[3], argv[4]));
    if (strcmp(c, "pattern") == 0 && argc == 2 && strcmp(argv[1], "square") == 0) return setReply(patternCmd(now));
    if (strcmp(c, "set") == 0 && argc == 3) return setReply(setCmd(argv[1], argv[2]));
    if (strcmp(c, "save") == 0 && argc == 1) {
      saveBits_ |= SAVE_SETTINGS;
      return setReply("OK");
    }
    if (isCommand(c)) return setReply("ERR range");
    return setReply("ERR ?");
  }

  // ---- web API (spec section 8); returns a JSON object
  const char* api(uint32_t now, const char* path, const char* query, const char* body, uint32_t rnd) {
    if (!query) query = "";
    if (!body) body = "";
    if (strcmp(path, "/api/status") == 0) return json(statusJson());
    if (strcmp(path, "/api/arm") == 0) {
      const char* r = arm(now, rnd);
      if (r == token_) { snprintf(json_, sizeof(json_), "{\"token\":\"%s\"}", token_); return json_; }
      return replyJson(r);
    }
    char a[5][12];
    if (strcmp(path, "/api/drive") == 0) {
      const char* keys[5] = {"f", "r", "t", "s", "k"};
      for (int i = 0; i < 5; i++)
        if (!queryArg(query, keys[i], a[i], sizeof(a[i]))) a[i][0] = 0;
      return replyJson(drive(now, a[0], a[1], a[2], a[3], a[4]));
    }
    if (strcmp(path, "/api/disarm") == 0) {
      if (!queryArg(query, "k", a[0], sizeof(a[0]))) a[0][0] = 0;
      return replyJson(disarm(now, a[0]));
    }
    if (strcmp(path, "/api/stop") == 0) return replyJson(stop());
    if (strcmp(path, "/api/cmd") == 0) {
      replyJson(command(now, body, SRC_WEB));
      clearReply();  // web replies go back to the page, not to the console
      return json_;
    }
    if (strcmp(path, "/api/set") == 0) {
      const char* eq = strchr(body, '=');
      char line[CONSOLE_LINE_MAX + 1];
      if (!eq || eq == body || strlen(body) + 4 > CONSOLE_LINE_MAX || strchr(body, ' ')) return replyJson("ERR ?");
      snprintf(line, sizeof(line), "set %.*s %s", (int)(eq - body), body, eq + 1);
      replyJson(command(now, line, SRC_WEB));
      clearReply();
      return json_;
    }
    return replyJson("ERR ?");
  }

  // ---- stored settings
  bool loadSettings(const Settings& s) {
    if (!settingsValid(s)) return false;
    set_ = s;
    return true;
  }
  bool loadWifi(const char* p) {
    if (!p || !validPassword(p)) return false;
    strcpy(wifi_, p);
    return true;
  }
  uint8_t takeSave() {
    uint8_t b = saveBits_;
    saveBits_ = 0;
    return b;
  }

  // ---- accessors
  State state() const { return state_; }
  uint32_t vbatMv() const { return vbatMv_; }
  uint16_t dutyMax() const { return dutyMax_; }
  const Settings& settings() const { return set_; }
  const char* reason() const { return reason_; }
  const char* wifiPassword() const { return wifi_; }
  const char* token() const { return token_; }
  int32_t wheel(int i) const { return cur_[i]; }
  uint32_t cmdsPerSecond() const { return cps_; }
  const char* reply() const { return reply_[0] ? reply_ : nullptr; }
  void clearReply() { reply_[0] = 0; }
  const char* event() const { return event_[0] ? event_ : nullptr; }
  void clearEvent() { event_[0] = 0; }

 private:
  void sampleVbat(uint32_t now, uint16_t pinMv) {
    uint32_t mv = vbatFromPin(pinMv);
    if (!vbatInit_) {
      vbatInit_ = true;
      vbatF8_ = mv * 8;
      vbatMv_ = mv;
      lastVbatT_ = now;
      bootLow_ = mv >= VBAT_FAULT_MV && mv < VBAT_LOW_BOOT_MV;
      return;
    }
    if (!elapsed(now, lastVbatT_, VBAT_PERIOD_MS)) return;
    lastVbatT_ = now;
    vbatF8_ = vbatF8_ + mv - vbatF8_ / 8;  // exponential filter, alpha = 1/8
    vbatMv_ = vbatF8_ / 8;
  }

  void stopNow(uint32_t now, const char* why, State next) {
    bool moving = false;
    for (int i = 0; i < 4; i++) {
      if (cur_[i] != 0) moving = true;
      cur_[i] = 0;
    }
    if (moving) {
      braking_ = true;
      brakeT0_ = now;
    }
    state_ = next;
    token_[0] = 0;
    cmd_[0] = cmd_[1] = cmd_[2] = 0;
    test_ = T_NONE;
    snprintf(reason_, sizeof(reason_), "%s", why);
    snprintf(event_, sizeof(event_), "STOPPED %s", why);
  }

  void runState(uint32_t now, uint32_t dt) {
    int32_t target[4] = {0, 0, 0, 0};
    bool nonZero = cmd_[0] || cmd_[1] || cmd_[2];
    if (state_ == ARMED && nonZero) state_ = DRIVE;
    if (state_ == DRIVE) {
      wheelTargets(cmd_[0], cmd_[1], cmd_[2], set_.speed, set_.trim, target);
    } else if (state_ == TEST) {
      if (elapsed(now, testT0_, testMs_)) {
        stopNow(now, "test", IDLE);
        return;
      }
      if (test_ == T_WHEEL) {
        target[testWheel_] = testCmd_[0] * 1000;
      } else if (test_ == T_DRIVE) {
        wheelTargets(testCmd_[0], testCmd_[1], testCmd_[2], set_.speed, set_.trim, target);
      } else {
        static const int8_t LEG[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};  // forward, right, back, left
        uint32_t leg = (uint32_t)(now - testT0_) / PATTERN_LEG_MS;
        if (leg > 3) leg = 3;
        wheelTargets(LEG[leg][0] * PATTERN_PCT, LEG[leg][1] * PATTERN_PCT, 0, set_.speed, set_.trim, target);
      }
    } else {
      for (int i = 0; i < 4; i++) cur_[i] = 0;
      return;
    }
    int32_t up = (int32_t)set_.accel * (int32_t)dt;  // %/s x ms = milli-percent
    int32_t down = (int32_t)set_.decel * (int32_t)dt;
    bool allZero = true;
    for (int i = 0; i < 4; i++) {
      cur_[i] = rampStep(cur_[i], target[i], up, down);
      if (cur_[i] != 0) allZero = false;
    }
    if (state_ == DRIVE && !nonZero && allZero) state_ = ARMED;
  }

  Outputs outputs(uint32_t now) {
    Outputs o;
    if (braking_ && elapsed(now, brakeT0_, BRAKE_MS)) braking_ = false;
    if (braking_) {
      for (int i = 0; i < 4; i++) o.brake[i] = true;
      o.stby = true;
    } else {
      bool motors = state_ == DRIVE || state_ == TEST;
      bool any = false;
      for (int i = 0; i < 4 && motors; i++) {
        int16_t d = dutyOf(cur_[i], dutyMax_);
        o.duty[i] = set_.inv[i] ? (int16_t)-d : d;
        if (d != 0) any = true;
      }
      o.stby = motors && any;
    }
    colour(now, o);
    return o;
  }

  void colour(uint32_t now, Outputs& o) {
    switch (state_) {
      case IDLE: {
        uint32_t ph = now % 1000;  // breathing, 1 Hz
        uint8_t lvl = (uint8_t)(ph < 500 ? ph * 255 / 500 : (1000 - ph) * 255 / 500);
        o.b = lvl;
        if (!wifi_[0]) o.r = o.g = lvl;  // white: no Wi-Fi password set yet
        break;
      }
      case ARMED: o.g = 255; break;
      case DRIVE: o.g = (now % 250) < 125 ? 255 : 0; break;
      case TEST: o.g = o.b = 255; break;
      default: o.r = (now % 125) < 63 ? 255 : 0; break;
    }
  }

  void rollCps(uint32_t now) {
    if (elapsed(now, cpsT0_, 1000)) {
      cps_ = cmdCount_;
      cmdCount_ = 0;
      cpsT0_ = now;
    }
  }

  static bool isCommand(const char* c) {
    static const char* const CMDS[] = {"wheel", "drive", "pattern", "set", "save", "wifi"};
    for (const char* k : CMDS)
      if (strcmp(c, k) == 0) return true;
    return false;
  }

  bool benchReady(const char*& err) {
    if (dutyMax_ == 0) { err = "ERR vbat"; return false; }
    return true;
  }

  void startTest(uint32_t now, TestKind k, uint32_t ms) {
    test_ = k;
    testT0_ = now;
    testMs_ = ms;
    state_ = TEST;
    strcpy(reason_, "none");
    for (int i = 0; i < 4; i++) cur_[i] = 0;
  }

  const char* wheelCmd(uint32_t now, const char* w, const char* pct, const char* ms) {
    int idx = -1;
    for (int i = 0; i < 4; i++)
      if (strcmp(w, WHEEL_NAMES[i]) == 0 || (strlen(w) == 2 && tolow(w[0]) == tolow(WHEEL_NAMES[i][0]) &&
                                              tolow(w[1]) == tolow(WHEEL_NAMES[i][1])))
        idx = i;
    int32_t p, t;
    if (idx < 0 || !parseInt(pct, p) || !parseInt(ms, t) || p < -100 || p > 100 || t < 1 || t > WHEEL_TEST_MAX_MS)
      return "ERR range";
    const char* err;
    if (!benchReady(err)) return err;
    testWheel_ = idx;
    testCmd_[0] = p;
    startTest(now, T_WHEEL, (uint32_t)t);
    return "OK";
  }

  const char* driveTest(uint32_t now, const char* f, const char* r, const char* t, const char* ms) {
    int32_t v[3], m;
    const char* a[3] = {f, r, t};
    for (int i = 0; i < 3; i++)
      if (!parseInt(a[i], v[i]) || v[i] < -100 || v[i] > 100) return "ERR range";
    if (!parseInt(ms, m) || m < 1 || m > DRIVE_TEST_MAX_MS) return "ERR range";
    const char* err;
    if (!benchReady(err)) return err;
    for (int i = 0; i < 3; i++) testCmd_[i] = v[i];
    startTest(now, T_DRIVE, (uint32_t)m);
    return "OK";
  }

  const char* patternCmd(uint32_t now) {
    const char* err;
    if (!benchReady(err)) return err;
    startTest(now, T_PATTERN, 4u * PATTERN_LEG_MS);
    return "OK";
  }

  const char* setCmd(const char* name, const char* val) {
    for (int i = 0; i < SETTING_COUNT; i++) {
      if (strcmp(name, SETTING_DEFS[i].name) != 0) continue;
      int32_t v;
      if (!parseInt(val, v) || v < SETTING_DEFS[i].lo || v > SETTING_DEFS[i].hi) return "ERR range";
      settingPut(set_, i, v);
      return "OK";
    }
    return "ERR ?";
  }

  const char* wifiCmd(const char* arg, Src src) {
    if (src != SRC_CONSOLE) return setReply("ERR ?");  // the password is set on the USB console only
    if (state_ != IDLE) return setReply("ERR busy");
    if (strcmp(arg, "off") == 0) {
      memset(wifi_, 0, sizeof(wifi_));
      saveBits_ |= SAVE_WIFI;
      return setReply("OK");
    }
    if (!validPassword(arg)) return setReply("ERR len");
    strcpy(wifi_, arg);
    saveBits_ |= SAVE_WIFI;
    return setReply("OK");
  }

  const char* statusLine() {
    snprintf(status_, sizeof(status_), "state=%s vbat=%lu.%02lu duty_max=%u speed=%u armed=%d reason=%s",
             stateName(state_), (unsigned long)(vbatMv_ / 1000), (unsigned long)((vbatMv_ % 1000) / 10),
             (unsigned)dutyMax_, (unsigned)set_.speed, (state_ == ARMED || state_ == DRIVE) ? 1 : 0, reason_);
    return status_;
  }

  const char* getLine() {
    snprintf(status_, sizeof(status_), "speed=%u accel=%u decel=%u trim=%u,%u,%u,%u inv=%u,%u,%u,%u",
             (unsigned)set_.speed, (unsigned)set_.accel, (unsigned)set_.decel, (unsigned)set_.trim[0],
             (unsigned)set_.trim[1], (unsigned)set_.trim[2], (unsigned)set_.trim[3], (unsigned)set_.inv[0],
             (unsigned)set_.inv[1], (unsigned)set_.inv[2], (unsigned)set_.inv[3]);
    return status_;
  }

  const char* statusJson() {
    int w = snprintf(json_, sizeof(json_),
                     "{\"state\":\"%s\",\"vbat\":\"%lu.%02lu\",\"duty_max\":%u,\"armed\":%d,\"reason\":\"%s\","
                     "\"cps\":%lu,\"wheels\":[%ld,%ld,%ld,%ld],\"set\":{",
                     stateName(state_), (unsigned long)(vbatMv_ / 1000), (unsigned long)((vbatMv_ % 1000) / 10),
                     (unsigned)dutyMax_, (state_ == ARMED || state_ == DRIVE) ? 1 : 0, reason_, (unsigned long)cps_,
                     (long)(cur_[0] / 1000), (long)(cur_[1] / 1000), (long)(cur_[2] / 1000), (long)(cur_[3] / 1000));
    for (int i = 0; i < SETTING_COUNT && w > 0 && w < (int)sizeof(json_); i++)
      w += snprintf(json_ + w, sizeof(json_) - w, "%s\"%s\":%ld", i ? "," : "", SETTING_DEFS[i].name,
                    (long)settingGet(set_, i));
    if (w > 0 && w < (int)sizeof(json_) - 3) {
      json_[w++] = '}';
      json_[w++] = '}';
      json_[w] = 0;
    }
    return json_;
  }

  const char* json(const char* s) { return s; }
  const char* replyJson(const char* r) {
    snprintf(json_, sizeof(json_), "{\"reply\":\"%s\"}", r);
    return json_;
  }
  const char* setReply(const char* r) {
    if (r != reply_) snprintf(reply_, sizeof(reply_), "%s", r);
    return reply_;
  }
  static char tolow(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

  State state_ = IDLE;
  Settings set_;
  char wifi_[64] = {0};
  int32_t cur_[4] = {0, 0, 0, 0};
  int32_t cmd_[3] = {0, 0, 0};
  char token_[9] = {0};
  bool haveSeq_ = false;
  uint16_t lastSeq_ = 0;
  uint32_t lastCmdT_ = 0;
  bool stopReq_ = false;
  bool braking_ = false;
  uint32_t brakeT0_ = 0;
  TestKind test_ = T_NONE;
  int testWheel_ = 0;
  int32_t testCmd_[3] = {0, 0, 0};
  uint32_t testT0_ = 0, testMs_ = 0;
  bool vbatInit_ = false, bootLow_ = false, lowActive_ = false;
  uint32_t vbatF8_ = 0, vbatMv_ = 0, lastVbatT_ = 0, lowSince_ = 0;
  uint16_t dutyMax_ = 0;
  uint32_t lastTick_ = 0;
  uint32_t cmdCount_ = 0, cps_ = 0, cpsT0_ = 0;
  char line_[CONSOLE_LINE_MAX + 1] = {0};
  int lineLen_ = 0;
  bool over_ = false;
  uint8_t saveBits_ = 0;
  char reason_[12] = "boot";
  char reply_[128] = {0};
  char event_[32] = {0};
  char status_[120] = {0};
  char json_[420] = {0};
};

}  // namespace mw
