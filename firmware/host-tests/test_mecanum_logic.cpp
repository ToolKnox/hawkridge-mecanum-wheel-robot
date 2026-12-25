// Host unit tests for mecanum_logic.h (native g++, no board). docs/firmware-spec.md section 11.
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "mecanum_logic.h"

using namespace mw;

static int checks = 0, failed = 0;
#define CHECK(c)                                                         \
  do {                                                                   \
    checks++;                                                            \
    if (!(c)) {                                                          \
      failed++;                                                          \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                \
    }                                                                    \
  } while (0)
#define CHECK_STR(a, b)                                                                     \
  do {                                                                                      \
    checks++;                                                                               \
    std::string _a = (a), _b = (b);                                                         \
    if (_a != _b) {                                                                         \
      failed++;                                                                             \
      printf("FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); \
    }                                                                                       \
  } while (0)

static int sgn(int32_t v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
static uint16_t pinFor(uint32_t packMv) { return (uint16_t)((packMv * 10 + 42) / 43); }  // round up the divider

// A robot with a clock and a battery; step() runs the 5 ms loop and keeps the last outputs.
struct Sim {
  Robot r;
  uint32_t now;
  uint32_t packMv = 7400;
  Outputs o;
  std::vector<std::string> events;
  explicit Sim(uint32_t t0 = 1000, uint32_t pack = 7400) : now(t0), packMv(pack) {
    r.begin(now);
    tick();
  }
  void tick() {
    Inputs in;
    in.vbatPinMv = pinFor(packMv);
    o = r.tick(now, in);
    if (r.event()) { events.push_back(r.event()); r.clearEvent(); }
  }
  void step(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += LOOP_MS) {
      now += LOOP_MS;
      tick();
    }
  }
  std::string arm(uint32_t rnd = 0x1234abcd) { return r.arm(now, rnd); }
  std::string drive(int f, int ri, int t, int seq, const char* tok = nullptr) {
    char a[3][12], s[12];
    snprintf(a[0], 12, "%d", f);
    snprintf(a[1], 12, "%d", ri);
    snprintf(a[2], 12, "%d", t);
    snprintf(s, 12, "%d", seq);
    return r.drive(now, a[0], a[1], a[2], s, tok ? tok : r.token());
  }
  std::string cmd(const char* line, Src src = SRC_CONSOLE) {
    std::string s = r.command(now, line, src);
    r.clearReply();
    return s;
  }
  std::string console(const std::string& bytes) {
    std::string out;
    for (char c : bytes) {
      r.feed(now, c);
      if (r.reply()) { out += r.reply(); out += "\n"; r.clearReply(); }
    }
    return out;
  }
  bool motorsOff() const {
    for (int i = 0; i < 4; i++)
      if (o.duty[i] != 0 || o.brake[i]) return false;
    return !o.stby;
  }
  bool anyDuty() const {
    for (int i = 0; i < 4; i++)
      if (o.duty[i] != 0) return true;
    return false;
  }
};

// ---------------------------------------------------------------- 2. mixing

// Independent reference: each wheel's rim speed from its side (px: -1 left, +1 right) and roller hand
// (h: +1 for FL/RR, -1 for FR/RL in the X layout); clockwise turn drives the left side forwards.
static void reference(double f, double r, double t, double speed, const uint8_t trim[4], double out[4]) {
  const int px[4] = {-1, +1, -1, +1};
  const int h[4] = {+1, -1, -1, +1};
  double m = 0;
  for (int i = 0; i < 4; i++) {
    out[i] = f + h[i] * r - px[i] * t;
    m = fmax(m, fabs(out[i]));
  }
  for (int i = 0; i < 4; i++) {
    if (m > 100) out[i] = out[i] * 100.0 / m;
    out[i] = out[i] * speed / 100.0 * trim[i] / 100.0 * 1000.0;
  }
}

static void test_mixing() {
  const uint8_t full[4] = {100, 100, 100, 100};
  int32_t w[4];
  wheelTargets(100, 0, 0, 100, full, w);  // forward: + + + +
  CHECK(sgn(w[FL]) == 1 && sgn(w[FR]) == 1 && sgn(w[RL]) == 1 && sgn(w[RR]) == 1);
  CHECK(w[FL] == 100000 && w[RR] == 100000);
  wheelTargets(0, 100, 0, 100, full, w);  // strafe right: + - - +
  CHECK(sgn(w[FL]) == 1 && sgn(w[FR]) == -1 && sgn(w[RL]) == -1 && sgn(w[RR]) == 1);
  wheelTargets(0, 0, 100, 100, full, w);  // clockwise: + - + -
  CHECK(sgn(w[FL]) == 1 && sgn(w[FR]) == -1 && sgn(w[RL]) == 1 && sgn(w[RR]) == -1);
  wheelTargets(-100, 0, 0, 100, full, w);
  CHECK(w[FL] == -100000 && w[FR] == -100000 && w[RL] == -100000 && w[RR] == -100000);
  // diagonal forward-right: only FL and RR turn, at full speed after normalisation
  wheelTargets(100, 100, 0, 100, full, w);
  CHECK(w[FL] == 100000 && w[RR] == 100000 && w[FR] == 0 && w[RL] == 0);
  wheelTargets(100, -100, 0, 100, full, w);  // forward-left: only FR and RL
  CHECK(w[FR] == 100000 && w[RL] == 100000 && w[FL] == 0 && w[RR] == 0);
  // normalisation keeps the ratios and caps at 100
  wheelTargets(100, 50, 50, 100, full, w);  // raw FL 200, FR 0, RL 100, RR 100
  CHECK(w[FL] == 100000 && w[FR] == 0 && w[RL] == 50000 && w[RR] == 50000);
  wheelTargets(60, 30, 0, 100, full, w);  // raw 90, 30, 30, 90: no scaling below 100
  CHECK(w[FL] == 90000 && w[FR] == 30000 && w[RL] == 30000 && w[RR] == 90000);
  wheelTargets(100, 100, 100, 100, full, w);  // raw 300, -100, 100, 100 -> 100, -33.3, 33.3, 33.3
  CHECK(w[FL] == 100000 && w[FR] == -33333 && w[RL] == 33333 && w[RR] == 33333);
  // speed limit and trims
  wheelTargets(100, 0, 0, 60, full, w);
  CHECK(w[FL] == 60000 && w[RR] == 60000);
  const uint8_t trim[4] = {100, 90, 100, 80};
  wheelTargets(100, 0, 0, 50, trim, w);
  CHECK(w[FL] == 50000 && w[FR] == 45000 && w[RL] == 50000 && w[RR] == 40000);
  // random commands against the reference
  srand(12345);
  int n = 0;
  for (int k = 0; k < 400; k++) {
    int f = rand() % 201 - 100, r = rand() % 201 - 100, t = rand() % 201 - 100;
    int speed = 20 + rand() % 81;
    uint8_t tr[4];
    for (int i = 0; i < 4; i++) tr[i] = (uint8_t)(80 + rand() % 21);
    double ref[4];
    reference(f, r, t, speed, tr, ref);
    wheelTargets(f, r, t, speed, tr, w);
    bool ok = true;
    for (int i = 0; i < 4; i++)
      if (fabs(ref[i] - w[i]) > 3.0) ok = false;
    CHECK(ok);
    n++;
  }
  CHECK(n >= 20);
}

// ---------------------------------------------------------------- 3. ramp

static void test_ramp() {
  CHECK(rampStep(0, 100000, 1500, 3000) == 1500);
  CHECK(rampStep(99000, 100000, 1500, 3000) == 100000);
  CHECK(rampStep(50000, 0, 1500, 3000) == 47000);
  CHECK(rampStep(2000, -50000, 1500, 3000) == 0);       // sign change stops at 0 first
  CHECK(rampStep(0, -50000, 1500, 3000) == -1500);      // then grows at the accel rate
  CHECK(rampStep(-2000, 50000, 1500, 3000) == 0);

  // rise time 0 -> 100 % at 300 %/s: 333 ms, within one 5 ms loop
  Sim s;
  s.cmd("set speed 100");
  {
    std::string armed = s.arm();  // sequenced: arm() sets the token that is compared next
    CHECK(armed == std::string(s.r.token()));
  }
  int seq = 1;
  uint32_t t0 = s.now, reached = 0;
  for (int k = 0; k < 120 && !reached; k++) {
    s.drive(100, 0, 0, seq++);
    s.step(LOOP_MS);
    if (s.r.wheel(FL) == 100000) reached = s.now - t0;
  }
  CHECK(reached >= 333 - LOOP_MS && reached <= 333 + LOOP_MS);
  CHECK(s.r.state() == DRIVE);
  // reversing passes through exactly 0, the shrink at 600 %/s and the growth at 300 %/s
  bool sawZero = false;
  int32_t prev = s.r.wheel(FL);
  int32_t firstNeg = 0;
  for (int k = 0; k < 120; k++) {
    s.drive(-100, 0, 0, seq++);
    s.step(LOOP_MS);
    int32_t c = s.r.wheel(FL);
    if (prev > 0) CHECK(prev - c <= 3000);
    if (c == 0) sawZero = true;
    if (prev == 0 && c < 0) firstNeg = c;
    prev = c;
  }
  CHECK(sawZero);
  CHECK(firstNeg == -1500);
  CHECK(s.r.wheel(FL) == -100000);
  // a stop request skips the ramp: brake at the next tick, then coast with STBY LOW after 50 ms
  s.r.stop();
  s.step(LOOP_MS);
  CHECK(s.o.brake[0] && s.o.brake[3] && s.o.stby);
  CHECK(s.r.wheel(FL) == 0 && s.r.state() == IDLE);
  s.step(BRAKE_MS - LOOP_MS);
  CHECK(s.o.brake[0] && s.o.stby);  // 45 ms after the stop: still braking
  s.step(LOOP_MS);
  CHECK(s.motorsOff());  // 50 ms: coast, STBY LOW
  CHECK_STR(s.r.reason(), "stop");
  // a link timeout also skips the ramp
  Sim l;
  l.cmd("set speed 100");
  l.arm();
  seq = 1;
  for (int k = 0; k < 80; k++) { l.drive(100, 0, 0, seq++); l.step(LOOP_MS); }
  CHECK(l.r.wheel(RR) == 100000);
  l.step(CMD_TIMEOUT_MS);
  CHECK(l.r.wheel(RR) == 0 && l.o.brake[3]);
  // back to centre: the wheels ramp down, then the state is ARMED again
  Sim c;
  c.arm();
  seq = 1;
  for (int k = 0; k < 40; k++) { c.drive(0, 50, 0, seq++); c.step(LOOP_MS); }
  CHECK(c.r.state() == DRIVE && c.r.wheel(FR) == -30000);
  c.drive(0, 0, 0, seq++);
  c.step(LOOP_MS);
  CHECK(c.r.wheel(FR) == -27000);
  for (int k = 0; k < 20; k++) { c.drive(0, 0, 0, seq++); c.step(LOOP_MS); }
  CHECK(c.r.state() == ARMED && c.motorsOff());
}

// ---------------------------------------------------------------- 4. safety

static void test_safe_states() {
  Sim s;
  CHECK(s.r.state() == IDLE && s.motorsOff());
  s.step(3000);
  CHECK(s.motorsOff());
  CHECK_STR(s.r.reason(), "boot");
  // armed with zero commands: no output
  s.arm();
  int seq = 1;
  for (int k = 0; k < 40; k++) { s.drive(0, 0, 0, seq++); s.step(10); CHECK(s.motorsOff()); }
  CHECK(s.r.state() == ARMED);
  // non-zero command: STBY high and duty
  s.drive(50, 0, 0, seq++);
  s.step(LOOP_MS);
  CHECK(s.r.state() == DRIVE && s.o.stby && s.anyDuty());
  // stop without a token, in every state
  s.r.stop();
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE);
  s.step(100);
  CHECK(s.motorsOff());
  CHECK(std::string(s.r.stop()) == "OK");
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE);
  s.arm();
  s.r.stop();
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE && std::string(s.r.reason()) == "stop");
  CHECK(s.cmd("pattern square") == "OK" && s.r.state() == TEST);
  s.step(200);
  CHECK(s.anyDuty());
  CHECK(s.cmd("stop") == "OK");
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE && s.o.brake[0]);
  // the token is cleared on disarm/stop: an old token cannot drive
  std::string tok = s.arm();
  s.r.stop();
  s.step(LOOP_MS);
  CHECK(s.drive(50, 0, 0, 1, tok.c_str()) == "ERR disarmed");
}

static void test_timeout_and_tokens() {
  Sim s;
  std::string tok = s.arm(0xdeadbeef);
  CHECK(tok == "deadbeef");
  CHECK(std::string(s.r.arm(s.now, 1)) == "ERR busy");  // a second client cannot arm
  s.step(CMD_TIMEOUT_MS - LOOP_MS);
  CHECK(s.r.state() == ARMED);
  s.step(LOOP_MS);  // ARMED with no command also times out
  CHECK(s.r.state() == IDLE && std::string(s.r.reason()) == "link");
  CHECK(s.events.size() == 1 && s.events[0] == "STOPPED link");

  // exactly 300 ms after the last valid command; 299 ms still driving (1 ms steps)
  Sim d;
  d.arm();
  d.drive(40, 0, 0, 1);
  for (int i = 0; i < 100; i++) { d.now += 1; d.tick(); }
  CHECK(d.r.state() == DRIVE);
  CHECK(d.drive(40, 0, 0, 2) == "OK");
  uint32_t last = d.now;
  while (d.now - last < 299) { d.now += 1; d.tick(); }
  CHECK(d.r.state() == DRIVE && d.anyDuty());
  // stale seq, repeated seq, wrong token and bad values do not refresh the timeout
  CHECK(d.drive(40, 0, 0, 2) == "ERR seq");
  CHECK(d.drive(40, 0, 0, 1) == "ERR seq");
  CHECK(d.drive(40, 0, 0, 3, "00000000") == "ERR token");
  CHECK(d.drive(101, 0, 0, 3) == "ERR range");
  CHECK(d.drive(0, -101, 0, 3) == "ERR range");
  CHECK(std::string(d.r.drive(d.now, "4x", "0", "0", "3", d.r.token())) == "ERR range");
  CHECK(std::string(d.r.drive(d.now, "", "0", "0", "3", d.r.token())) == "ERR range");
  CHECK(std::string(d.r.drive(d.now, "1", "0", "0", "70000", d.r.token())) == "ERR range");
  d.now += 1;
  d.tick();
  CHECK(d.r.state() == IDLE && std::string(d.r.reason()) == "link");
  CHECK(d.o.brake[0]);

  // seq wraps mod 65536: 65535 -> 0 is newer; an older seq after the wrap is ignored
  Sim w;
  w.arm();
  CHECK(w.drive(10, 0, 0, 65535) == "OK");
  CHECK(w.drive(10, 0, 0, 0) == "OK");
  CHECK(w.drive(10, 0, 0, 65530) == "ERR seq");
  CHECK(w.drive(10, 0, 0, 5) == "OK");
  // disarm needs the token
  CHECK(std::string(w.r.disarm(w.now, "nope")) == "ERR token");
  CHECK(std::string(w.r.disarm(w.now, w.r.token())) == "OK");
  CHECK(w.r.state() == IDLE && std::string(w.r.reason()) == "disarm");

  // priority: a stop request in the same loop as a link timeout is reported as "stop"
  Sim p;
  p.arm();
  p.drive(30, 0, 0, 1);
  p.step(CMD_TIMEOUT_MS - LOOP_MS);
  p.r.stop();
  p.step(LOOP_MS);
  CHECK(std::string(p.r.reason()) == "stop");
  // low battery outranks the link timeout
  Sim q(1000, 7400);
  q.arm();
  q.drive(30, 0, 0, 1);
  q.packMv = 6000;
  for (int i = 0; i < 40 && q.r.state() != IDLE && q.r.state() != LOW_BATT; i++) { q.drive(30, 0, 0, 2 + i); q.step(100); }
  CHECK(q.r.state() == LOW_BATT);
}

static void test_bench() {
  Sim s;
  CHECK(s.cmd("wheel FL 30 1000") == "OK");
  CHECK(s.r.state() == TEST);
  s.step(100);
  CHECK(s.o.duty[FL] > 0 && s.o.duty[FR] == 0 && s.o.duty[RL] == 0 && s.o.duty[RR] == 0 && s.o.stby);
  CHECK(s.r.wheel(FL) == 30000);  // wheel test ignores speed limit and trims
  s.step(1000 - 100 - LOOP_MS);
  CHECK(s.r.state() == TEST);
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE && s.o.brake[FL] && std::string(s.r.reason()) == "test");
  s.step(BRAKE_MS);
  CHECK(s.motorsOff());
  CHECK(s.cmd("wheel FL 30 1001") == "ERR range");
  CHECK(s.cmd("wheel FL 101 100") == "ERR range");
  CHECK(s.cmd("wheel FL -101 100") == "ERR range");
  CHECK(s.cmd("wheel XX 30 100") == "ERR range");
  CHECK(s.cmd("wheel FL 30 0") == "ERR range");
  CHECK(s.cmd("wheel rr -30 10") == "OK");
  s.step(5);
  CHECK(s.o.duty[RR] < 0);
  s.step(50);
  CHECK(s.cmd("drive 50 0 0 2001") == "ERR range");
  CHECK(s.cmd("drive 50 0 0 2000") == "OK");
  CHECK(s.cmd("drive 50 0 0 100") == "ERR busy");  // bench commands only in IDLE
  CHECK(s.cmd("set speed 80") == "ERR busy");
  CHECK(s.cmd("status").find("state=TEST") == 0);
  s.step(1000);
  CHECK(s.r.wheel(FL) == 30000 && s.r.wheel(RR) == 30000);  // 50 % x speed 60
  s.step(1000);
  CHECK(s.r.state() == IDLE);
  // pattern: forward, right, back, left, 800 ms each at 40 %, then stop; under 4 s
  s.step(100);
  CHECK(s.cmd("set speed 100") == "OK");
  CHECK(s.cmd("pattern square") == "OK");
  uint32_t t0 = s.now;
  s.step(400);
  CHECK(s.r.wheel(FL) == 40000 && s.r.wheel(FR) == 40000);
  s.step(800);
  CHECK(s.r.wheel(FL) == 40000 && s.r.wheel(FR) == -40000 && s.r.wheel(RL) == -40000 && s.r.wheel(RR) == 40000);
  s.step(800);
  CHECK(s.r.wheel(FL) == -40000 && s.r.wheel(RR) == -40000);
  s.step(800);
  CHECK(s.r.wheel(FL) == -40000 && s.r.wheel(FR) == 40000);
  while (s.r.state() == TEST) s.step(LOOP_MS);
  CHECK(s.now - t0 == 4 * PATTERN_LEG_MS && s.now - t0 < 4000);
  // no bench and no arming on USB only (VBAT reads under 4.0 V)
  Sim u(1000, 0);
  CHECK(u.r.dutyMax() == 0 && u.r.state() == IDLE);
  CHECK(u.cmd("wheel FL 30 100") == "ERR vbat");
  CHECK(u.cmd("drive 30 0 0 100") == "ERR vbat");
  CHECK(u.cmd("pattern square") == "ERR vbat");
  CHECK(u.arm() == "ERR vbat");
  u.step(3000);
  CHECK(u.r.state() == IDLE);  // USB only is not a low battery (the Wi-Fi password can be set)
  CHECK(u.cmd("wifi abcdefgh") == "OK");
  // pack switched off while driving: stop with reason vbat
  Sim v;
  v.arm();
  v.drive(50, 0, 0, 1);
  v.step(50);
  v.packMv = 0;
  int seq = 2;
  for (int k = 0; k < 400 && v.r.state() == DRIVE; k++) { v.drive(50, 0, 0, seq++); v.step(LOOP_MS); }
  CHECK(v.r.state() == IDLE && std::string(v.r.reason()) == "vbat");
}

static void test_battery() {
  CHECK(dutyMaxFor(6400) == 959);
  CHECK(dutyMaxFor(7400) == 829);
  CHECK(dutyMaxFor(8400) == 730);
  CHECK(dutyMaxFor(6000) == 1023);
  CHECK(dutyMaxFor(5000) == 1023);
  CHECK(dutyMaxFor(4000) == 1023);
  CHECK(dutyMaxFor(3999) == 0);
  CHECK(dutyOf(100000, 829) == 829 && dutyOf(-50000, 829) == -415 && dutyOf(0, 829) == 0);
  // the cap reaches the outputs: 100 % at 8.4 V is 730
  Sim s(1000, 8400);
  s.cmd("set speed 100");
  CHECK(s.cmd("wheel FR 100 1000") == "OK");
  s.step(500);
  CHECK(s.o.duty[FR] == dutyMaxFor(s.r.vbatMv()) && s.o.duty[FR] >= 729 && s.o.duty[FR] <= 731);
  // boot: 6.55 V -> LOW_BATT, 6.65 V -> IDLE
  Sim b1(1000, 6550), b2(1000, 6650);
  CHECK(b1.r.state() == LOW_BATT && b2.r.state() == IDLE);
  CHECK(b1.arm() == "ERR busy" && b1.cmd("wheel FL 30 100") == "ERR busy");
  b1.step(2000);
  CHECK(b1.motorsOff() && b1.o.r > 0 && b1.o.g == 0);
  // run: below 6.4 V for 2 s (filtered); a short dip is ignored
  Sim r(1000, 7400);
  r.packMv = 6000;
  r.step(400);
  r.packMv = 7400;
  r.step(3000);
  CHECK(r.r.state() == IDLE);
  r.packMv = 6300;
  uint32_t t0 = r.now;
  while (r.r.state() != LOW_BATT && r.now - t0 < 10000) r.step(LOOP_MS);
  uint32_t took = r.now - t0;
  CHECK(r.r.state() == LOW_BATT);
  CHECK(took >= 2000 && took < 4500);  // filter delay (7.4 -> 6.3 V: about 1.8 s) + 2 s hold
  r.packMv = 7400;
  r.step(5000);
  CHECK(r.r.state() == LOW_BATT);  // stays until reset
  CHECK(r.cmd("stop") == "OK");
  r.step(10);
  CHECK(r.r.state() == LOW_BATT);
  // VBAT filter: alpha 1/8 every 100 ms
  Sim f(1000, 8000);
  f.packMv = 7200;
  f.step(100);
  CHECK(f.r.vbatMv() >= 7890 && f.r.vbatMv() <= 7910);
  f.step(2000);
  CHECK(f.r.vbatMv() >= 7190 && f.r.vbatMv() <= 7260);
}

// ---------------------------------------------------------------- 5. parser and web rules

static void test_console() {
  Sim s;
  CHECK(s.console("help\n").find("wheel") != std::string::npos);
  CHECK(s.console("status\r\n") == "state=IDLE vbat=7.40 duty_max=829 speed=60 armed=0 reason=boot\n");
  CHECK(s.console("get\n") == "speed=60 accel=300 decel=600 trim=100,100,100,100 inv=0,0,0,0\n");
  CHECK(s.console("bogus\n") == "ERR ?\n");
  CHECK(s.console("\n\r\n") == "");  // empty lines are ignored
  CHECK(s.console("set speed 19\n") == "ERR range\n");
  CHECK(s.console("set speed 101\n") == "ERR range\n");
  CHECK(s.console("set speed -5\n") == "ERR range\n");
  CHECK(s.console("set speed 5a\n") == "ERR range\n");
  CHECK(s.console("set nope 5\n") == "ERR ?\n");
  CHECK(s.console("set accel 49\n") == "ERR range\n");
  CHECK(s.console("set accel 2000\n") == "OK\n");
  CHECK(s.console("set decel 4001\n") == "ERR range\n");
  CHECK(s.console("set trim_rr 79\n") == "ERR range\n");
  CHECK(s.console("set trim_rr 95\n") == "OK\n");
  CHECK(s.console("set inv_fr 2\n") == "ERR range\n");
  CHECK(s.console("set inv_fr 1\n") == "OK\n");
  CHECK(s.console("get\n") == "speed=60 accel=2000 decel=600 trim=100,100,100,95 inv=0,1,0,0\n");
  CHECK(s.r.takeSave() == 0);
  CHECK(s.console("save\n") == "OK\n");
  CHECK(s.r.takeSave() == SAVE_SETTINGS);
  // an inverted motor runs the other way
  CHECK(s.cmd("wheel FR 50 100") == "OK");
  s.step(50);
  CHECK(s.o.duty[FR] < 0);
  s.step(200);
  // 72 characters is the limit; longer lines give ERR ? and do nothing
  std::string ok72 = "set speed 80" + std::string(60, ' ');
  CHECK(ok72.size() == 72);
  CHECK(s.console(ok72 + "\n") == "OK\n");
  std::string long73 = "set speed 90" + std::string(61, ' ');
  CHECK(s.console(long73 + "\n") == "ERR ?\n");
  CHECK(s.r.settings().speed == 80);
  CHECK(s.console(std::string(200, 'x') + "\nstatus\n").find("ERR ?\nstate=IDLE") == 0);
  // busy: only help, status, get and stop outside IDLE
  s.arm();
  CHECK(s.console("set speed 50\n") == "ERR busy\n");
  CHECK(s.console("save\n") == "ERR busy\n");
  CHECK(s.console("wifi abcdefgh\n") == "ERR busy\n");
  CHECK(s.console("status\n").find("state=ARMED") == 0);
  CHECK(s.console("get\n").find("speed=80") == 0);
  CHECK(s.console("stop\n") == "OK\n");
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE);
}

static void test_wifi_password() {
  Sim s;
  CHECK(s.r.wifiPassword()[0] == 0);  // no default password
  CHECK(s.o.r > 0 || s.o.b == 0);     // white breathing while unset
  s.step(250);
  CHECK(s.o.r == s.o.b && s.o.b > 0);
  CHECK(s.console("wifi short\n") == "ERR len\n");
  CHECK(s.console("wifi " + std::string(64, 'a') + "\n") == "ERR len\n");
  CHECK(s.console("wifi abc\tdefgh\n") == "ERR len\n");
  CHECK(s.r.takeSave() == 0);
  std::string pw = "Secret pass 99";
  std::string out = s.console("wifi " + pw + "\n");
  CHECK(out == "OK\n");
  CHECK(std::string(s.r.wifiPassword()) == pw);
  CHECK(s.r.takeSave() == SAVE_WIFI);
  std::string p63(63, 'Q');
  CHECK(s.console("wifi " + p63 + "\n") == "OK\n");
  CHECK(std::string(s.r.wifiPassword()) == p63);
  s.step(250);
  CHECK(s.o.r == 0 && s.o.b > 0);  // blue breathing once a password is set
  // the password never appears in any reply, status or JSON
  std::string all = s.console("status\nget\nhelp\n");
  all += s.r.api(s.now, "/api/status", "", "", 0);
  CHECK(all.find(p63) == std::string::npos && all.find("QQQQ") == std::string::npos);
  // the web page cannot set or clear it
  std::string j = s.r.api(s.now, "/api/cmd", "", "wifi newpassword1", 0);
  CHECK(j == "{\"reply\":\"ERR ?\"}");
  j = s.r.api(s.now, "/api/cmd", "", "wifi off", 0);
  CHECK(j == "{\"reply\":\"ERR ?\"}" && std::string(s.r.wifiPassword()) == p63);
  CHECK(s.console("wifi off\n") == "OK\n" && s.r.wifiPassword()[0] == 0);
  // stored passwords are checked when loaded
  CHECK(!s.r.loadWifi("short") && s.r.loadWifi("longenough"));
}

static void test_web_api() {
  Sim s;
  std::string st = s.r.api(s.now, "/api/status", "", "", 0);
  CHECK(st.find("{\"state\":\"IDLE\",\"vbat\":\"7.40\",\"duty_max\":829,\"armed\":0,") == 0);
  CHECK(st.size() > 2 && st.substr(st.size() - 2) == "}}" && st.find("\"inv_rr\":0") != std::string::npos);
  std::string a = s.r.api(s.now, "/api/arm", "", "", 0x00c0ffee);
  CHECK(a == "{\"token\":\"00c0ffee\"}");
  CHECK(std::string(s.r.api(s.now, "/api/arm", "", "", 1)) == "{\"reply\":\"ERR busy\"}");
  CHECK(std::string(s.r.api(s.now, "/api/drive", "f=50&r=0&t=0&s=1&k=00c0ffee", "", 0)) == "{\"reply\":\"OK\"}");
  CHECK(std::string(s.r.api(s.now, "/api/drive", "f=50&r=0&t=0&s=2&k=11111111", "", 0)) ==
        "{\"reply\":\"ERR token\"}");
  CHECK(std::string(s.r.api(s.now, "/api/drive", "f=50&r=0&s=2&k=00c0ffee", "", 0)) == "{\"reply\":\"ERR range\"}");
  CHECK(std::string(s.r.api(s.now, "/api/drive", "f=-100&r=100&t=-100&s=2&k=00c0ffee", "", 0)) ==
        "{\"reply\":\"OK\"}");
  s.step(LOOP_MS);
  CHECK(s.r.state() == DRIVE);
  CHECK(std::string(s.r.api(s.now, "/api/set", "", "speed=80", 0)) == "{\"reply\":\"ERR busy\"}");
  CHECK(std::string(s.r.api(s.now, "/api/cmd", "", "pattern square", 0)) == "{\"reply\":\"ERR busy\"}");
  CHECK(std::string(s.r.api(s.now, "/api/disarm", "k=bad", "", 0)) == "{\"reply\":\"ERR token\"}");
  CHECK(std::string(s.r.api(s.now, "/api/stop", "", "", 0)) == "{\"reply\":\"OK\"}");  // no token
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE);
  CHECK(s.r.reply() == nullptr);  // web replies never reach the console
  CHECK(std::string(s.r.api(s.now, "/api/set", "", "speed=80", 0)) == "{\"reply\":\"OK\"}");
  CHECK(std::string(s.r.api(s.now, "/api/set", "", "speed=8000", 0)) == "{\"reply\":\"ERR range\"}");
  CHECK(std::string(s.r.api(s.now, "/api/set", "", "=5", 0)) == "{\"reply\":\"ERR ?\"}");
  CHECK(std::string(s.r.api(s.now, "/api/set", "", "speed 5", 0)) == "{\"reply\":\"ERR ?\"}");
  CHECK(std::string(s.r.api(s.now, "/api/cmd", "", "save", 0)) == "{\"reply\":\"OK\"}");
  CHECK(s.r.takeSave() == SAVE_SETTINGS);
  CHECK(std::string(s.r.api(s.now, "/api/cmd", "", std::string(80, 'x').c_str(), 0)) == "{\"reply\":\"ERR ?\"}");
  CHECK(std::string(s.r.api(s.now, "/api/nothing", "", "", 0)) == "{\"reply\":\"ERR ?\"}");
  CHECK(std::string(s.r.api(s.now, "/api/cmd", "", "wheel RL 20 300", 0)) == "{\"reply\":\"OK\"}");
  s.step(100);
  CHECK(s.o.duty[RL] > 0);
  // settings loaded from NVS are checked
  Settings bad;
  bad.speed = 0;
  CHECK(!s.r.loadSettings(bad));
  Settings good;
  good.decel = 1000;
  CHECK(s.r.loadSettings(good) && s.r.settings().decel == 1000);
  int32_t v;
  CHECK(parseInt("-100", v) && v == -100 && !parseInt("--1", v) && !parseInt("1234567", v) && !parseInt("-", v));
  char out[12];
  CHECK(queryArg("f=1&ff=2&k=abc", "ff", out, sizeof(out)) && std::string(out) == "2");
  CHECK(!queryArg("f=1", "k", out, sizeof(out)));
  CHECK(!queryArg("k=0123456789abcdef", "k", out, sizeof(out)));
}

static void test_colours() {
  Sim s;
  s.console("wifi password1\n");
  s.arm();
  s.step(LOOP_MS);
  CHECK(s.o.g == 255 && s.o.r == 0 && s.o.b == 0);  // ARMED green solid
  int seq = 1, on = 0;
  for (int k = 0; k < 50; k++) { s.drive(30, 0, 0, seq++); s.step(10); if (s.o.g) on++; }
  CHECK(on > 15 && on < 35);  // DRIVE blinks
  s.r.stop();
  s.step(300);
  CHECK(s.cmd("wheel FL 20 200") == "OK");
  s.step(10);
  CHECK(s.o.g == 255 && s.o.b == 255 && s.o.r == 0);  // TEST cyan
}

// ---------------------------------------------------------------- 6. millis() wrap

static void test_millis_wrap() {
  Sim s(0xFFFFFF00u);
  s.arm();
  int seq = 1;
  while (s.now >= 0xFFFFFF00u || s.now < 0x100u) {
    CHECK(s.drive(60, 0, 0, seq++) == "OK");
    s.step(20);
    CHECK(s.r.state() == DRIVE);
  }
  CHECK(s.now >= 0x100u && s.now < 0x200u && s.anyDuty());
  CHECK(s.drive(60, 0, 0, seq++) == "OK");
  uint32_t last = s.now;
  s.step(CMD_TIMEOUT_MS - LOOP_MS);
  CHECK(s.r.state() == DRIVE);
  s.step(LOOP_MS);
  CHECK(s.r.state() == IDLE && s.now - last == CMD_TIMEOUT_MS);
  // timeout that straddles the wrap
  Sim t(0xFFFFFF00u);
  t.arm();
  t.drive(30, 0, 0, 1);
  t.step(CMD_TIMEOUT_MS - LOOP_MS);
  CHECK(t.r.state() == DRIVE && t.now < 0x100u);
  t.step(LOOP_MS);
  CHECK(t.r.state() == IDLE);
  // a bench test and the low-battery hold across the wrap
  Sim b(0xFFFFFE00u);
  CHECK(b.cmd("wheel FL 30 1000") == "OK");
  b.step(995);
  CHECK(b.r.state() == TEST);
  b.step(LOOP_MS);
  CHECK(b.r.state() == IDLE);
  Sim l(0xFFFFF800u);
  l.packMv = 6000;
  l.step(1800);
  CHECK(l.r.state() == IDLE);
  l.step(1500);
  CHECK(l.r.state() == LOW_BATT);
}

int main() {
  test_mixing();
  test_ramp();
  test_safe_states();
  test_timeout_and_tokens();
  test_bench();
  test_battery();
  test_console();
  test_wifi_password();
  test_web_api();
  test_colours();
  test_millis_wrap();
  printf("%d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
