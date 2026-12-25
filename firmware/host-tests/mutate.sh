#!/bin/bash
# Mutation check for mecanum_logic.h: each mutant changes one rule with sed; the host tests must fail for every one.
# Usage: host-tests/mutate.sh [workdir]   (default: ${TMPDIR:-/tmp}/mecanum-mut; nothing is written next to the sources)
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$HERE/../mecanum
W=${1:-${TMPDIR:-/tmp}/mecanum-mut}
mkdir -p "$W"
cp "$SRC/config.h" "$W/config.h"

esc() { printf '%s' "$1" | sed -e 's/[]\/$*.^[]/\\&/g'; }
escr() { printf '%s' "$1" | sed -e 's/[\/&]/\\&/g'; }

killed=0
total=0
mut() {  # name, exact text, replacement
  local name=$1 a=$2 b=$3 n
  total=$((total + 1))
  n=$(grep -cF -- "$a" "$SRC/mecanum_logic.h")
  if [ "$n" != 1 ]; then
    echo "$name: PATTERN FOUND $n TIMES (script error)"
    return
  fi
  sed -e "s/$(esc "$a")/$(escr "$b")/" "$SRC/mecanum_logic.h" > "$W/mecanum_logic.h"
  if cmp -s "$SRC/mecanum_logic.h" "$W/mecanum_logic.h"; then
    echo "$name: NOT APPLIED (script error)"
    return
  fi
  if ! g++ -std=c++11 -O1 -I"$W" -o "$W/t" "$HERE/test_mecanum_logic.cpp" -lm 2> "$W/cc.log"; then
    echo "$name: killed (does not compile)"
    killed=$((killed + 1))
    return
  fi
  local res last
  res=$(timeout 120 "$W/t")
  local rc=$?
  last=$(printf '%s\n' "$res" | tail -1)
  if [ $rc -ne 0 ]; then
    echo "$name: killed ($last)"
    killed=$((killed + 1))
  else
    echo "$name: SURVIVED ($last)"
  fi
}

mut "mixing sign FR strafe" "out[FR] = f - r - t;" "out[FR] = f + r - t;"
mut "mixing sign RL turn" "out[RL] = f - r + t;" "out[RL] = f - r - t;"
mut "normalise by sum" "if (iabs(raw[i]) > m) m = iabs(raw[i]);" "m += iabs(raw[i]);"
mut "no normalisation" "if (m > 100) v = v * 100 / m;" "if (false) v = v * 100 / m;"
mut "speed limit ignored" "v = v * speedPct / 100;" "v = v * 100 / 100;"
mut "trims ignored" "v = v * trim[i] / 100;" "v = v * 100 / 100;"
mut "ramp skipped on sign change" "if ((cur > 0 && target < 0) || (cur < 0 && target > 0)) return towards(cur, 0, down);" "if (false) return towards(cur, 0, down);"
mut "accel and decel swapped" "iabs(target) > iabs(cur) ? up : down" "iabs(target) > iabs(cur) ? down : up"
mut "timeout > instead of >=" "elapsed(now, lastCmdT_, CMD_TIMEOUT_MS)" "elapsed(now, lastCmdT_, CMD_TIMEOUT_MS + 1)"
mut "millis wrap unsafe" "return (uint32_t)(now - start) >= interval;" "return now >= start + interval;"
mut "older seq accepted" "if (d == 0 || d >= 32768) return \"ERR seq\";" "if (d == 0) return \"ERR seq\";"
mut "repeated seq accepted" "if (d == 0 || d >= 32768) return \"ERR seq\";" "if (d >= 32768) return \"ERR seq\";"
mut "drive token not checked" "if (!tok || strcmp(tok, token_) != 0) return \"ERR token\";" "if (!tok) return \"ERR token\";"
mut "disarm token not checked" "if (!tok || strcmp(token_, tok) != 0) return \"ERR token\";" "if (!tok) return \"ERR token\";"
mut "duty cap inverted" "uint32_t d = (uint32_t)DUTY_FULL * V_MOTOR_MAX_MV / vbatMv;" "uint32_t d = (uint32_t)DUTY_FULL * vbatMv / V_MOTOR_MAX_MV;"
mut "no duty cap" "uint32_t d = (uint32_t)DUTY_FULL * V_MOTOR_MAX_MV / vbatMv;" "uint32_t d = (uint32_t)DUTY_FULL;"
mut "supply fault full duty" "if (vbatMv < VBAT_FAULT_MV) return 0;" "if (vbatMv < VBAT_FAULT_MV) return DUTY_FULL;"
mut "stop priority below link timeout" "const char* why = stopReq_ ? \"stop\" : lowDue ? \"lowbatt\" : linkDue ? \"link\"" "const char* why = linkDue ? \"link\" : stopReq_ ? \"stop\" : lowDue ? \"lowbatt\""
mut "no 2 s low-battery hold" "(lowActive_ && elapsed(now, lowSince_, VBAT_LOW_FILTER_MS))" "(lowActive_)"
mut "boot low battery ignored" "bootLow_ = mv >= VBAT_FAULT_MV && mv < VBAT_LOW_BOOT_MV;" "bootLow_ = false;"
mut "USB only counts as low" "bool low = vbatMv_ >= VBAT_FAULT_MV && vbatMv_ < VBAT_LOW_RUN_MV;" "bool low = vbatMv_ < VBAT_LOW_RUN_MV;"
mut "no VBAT filter" "vbatF8_ = vbatF8_ + mv - vbatF8_ / 8;" "vbatF8_ = mv * 8;"
mut "second client can arm" "if (state_ != IDLE) return \"ERR busy\";" "if (state_ == LOW_BATT) return \"ERR busy\";"
mut "stop coasts without brake" "braking_ = true;" "braking_ = false;"
mut "brake without STBY" "o.stby = true;" "o.stby = false;"
mut "STBY always high" "o.stby = motors && any;" "o.stby = true;"
mut "motor inversion ignored" "o.duty[i] = set_.inv[i] ? (int16_t)-d : d;" "o.duty[i] = d;"
mut "wheel test 2000 ms" "t > WHEEL_TEST_MAX_MS" "t > DRIVE_TEST_MAX_MS"
mut "test runs twice as long" "if (elapsed(now, testT0_, testMs_)) {" "if (elapsed(now, testT0_, testMs_ * 2)) {"
mut "pattern strafes left first" "{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}" "{{1, 0}, {0, -1}, {-1, 0}, {0, 1}}"
mut "busy states accept" "if (state_ != IDLE) {" "if (false) {"
mut "web may set wifi" "if (src != SRC_CONSOLE) return setReply(\"ERR ?\");" "if (false) return setReply(\"ERR ?\");"
mut "64-character password" "if (n < 8 || n > 63) return false;" "if (n < 8 || n > 64) return false;"
mut "over-long line truncated" "if (lineLen_ >= CONSOLE_LINE_MAX) { over_ = true;" "if (lineLen_ >= CONSOLE_LINE_MAX) { over_ = false;"

echo "$killed/$total mutants killed"
[ "$killed" = "$total" ]
