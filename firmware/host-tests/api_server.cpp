// Host build of the robot's web API for testing the joystick page in a desktop browser (no board).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
//
// Reads requests on stdin, one per line: "<path>\t<query>\t<body>", and answers each with one JSON line. Between
// requests the control step runs every 5 ms on the wall clock, so link timeouts and ramps behave as on the board.
// Extra paths for tests: "/host/pack" with query "mv=<pack mV>" sets the simulated battery.
// Started by serve_page.py; see firmware/README.md.
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

#include <string>

#include "mecanum_logic.h"

static uint32_t ms() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

int main() {
  mw::Robot robot;
  mw::Inputs in;
  uint32_t packMv = 7400;
  in.vbatPinMv = (uint16_t)((packMv * 10 + 42) / 43);
  uint32_t now = ms();
  robot.begin(now);
  robot.tick(now, in);
  std::string buf;
  uint32_t seed = 0x5eed1234u;
  for (;;) {
    uint32_t t = ms();
    while ((int32_t)(t - now) >= LOOP_MS) {
      now += LOOP_MS;
      robot.tick(now, in);
      if (robot.event()) { fprintf(stderr, "event %s\n", robot.event()); robot.clearEvent(); }
    }
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(0, &fds);
    timeval tv = {0, 2000};
    if (select(1, &fds, nullptr, nullptr, &tv) <= 0) continue;
    char c[512];
    ssize_t n = read(0, c, sizeof(c));
    if (n <= 0) return 0;
    buf.append(c, (size_t)n);
    size_t nl;
    while ((nl = buf.find('\n')) != std::string::npos) {
      std::string line = buf.substr(0, nl);
      buf.erase(0, nl + 1);
      size_t a = line.find('\t'), b = line.find('\t', a == std::string::npos ? 0 : a + 1);
      if (a == std::string::npos || b == std::string::npos) { printf("{\"reply\":\"ERR ?\"}\n"); fflush(stdout); continue; }
      std::string path = line.substr(0, a), query = line.substr(a + 1, b - a - 1), body = line.substr(b + 1);
      if (path == "/host/pack") {
        char v[12];
        int32_t mv;
        if (mw::queryArg(query.c_str(), "mv", v, sizeof(v)) && mw::parseInt(v, mv) && mv >= 0) {
          packMv = (uint32_t)mv;
          in.vbatPinMv = (uint16_t)((packMv * 10 + 42) / 43);
        }
        printf("{\"reply\":\"OK\"}\n");
      } else {
        seed = seed * 1664525u + 1013904223u;
        printf("%s\n", robot.api(now, path.c_str(), query.c_str(), body.c_str(), seed));
      }
      fflush(stdout);
    }
  }
}
