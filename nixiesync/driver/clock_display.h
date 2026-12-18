#pragma once

#include "protocol.h"
#include <cstdio>

namespace nixiesync {

// An editable view of the NIX6 settings. Only expose fields used by the two
// forms. Other display, lighting and night settings come from the live read.
struct DisplayOptions {
  static constexpr uint8_t SECOND_MASK = 0x4b;
  uint8_t first = 0, second = 0;

  // Hour format, leading zero, date order, interval, date, temperature,
  // temperature unit, colon animation, key beep, volume.
  void to_form(char *s) const {
    s[0] = '0' + (first & 1);
    s[1] = '0' + ((first >> 1) & 1);
    s[2] = '0' + ((second >> 3) & 1);
    s[3] = '0' + ((first >> 3) & 3);
    s[4] = '0' + ((first >> 5) & 1);
    s[5] = '0' + ((second >> 6) & 1);
    s[6] = '0' + ((first >> 6) & 1);
    s[7] = '0' + (second & 3);
    s[8] = '0' + ((first >> 2) & 1);
    s[9] = '0' + (first >> 7);
    s[10] = 0;
  }
  bool parse(const char *s) {
    constexpr char limits[] = "1113111311";
    for (unsigned i = 0; i < 10; ++i)
      if (s[i] < '0' || s[i] > limits[i]) return false;
    first = (s[0]-'0') | ((s[1]-'0') << 1) | ((s[8]-'0') << 2) | ((s[3]-'0') << 3) |
            ((s[4]-'0') << 5) | ((s[6]-'0') << 6) | ((s[9]-'0') << 7);
    second = (s[7]-'0') | ((s[2]-'0') << 3) | ((s[5]-'0') << 6);
    return true;
  }
  bool matches(uint8_t a, uint8_t b) const {
    return a == first && (b & SECOND_MASK) == second;
  }
};

// Commands are absolute, so an old browser cannot accidentally toggle the
// format back. Each request is tied to the USB session that supplied the form.
struct FormatRequest {
  uint32_t id = 0, session = 0;
  bool twelve = false, batch = false;
  DisplayOptions expected{}, desired{};

  static bool hex8(const char *s, uint32_t &value) {
    value = 0;
    for (unsigned i = 0; i < 8; ++i) {
      char c = s[i];
      if (c >= '0' && c <= '9') value = value * 16 + (c - '0');
      else if (c >= 'a' && c <= 'f') value = value * 16 + (c - 'a' + 10);
      else return false;
    }
    return value != 0;
  }
  bool parse(const char *s) {
    // The overview still accepts a single, absolute 12/24 request.
    // A batch includes both the displayed baseline and the new selections.
    batch = s[0] == 'S';
    if (batch) {
      if (strlen(s) != 37 || !hex8(s+1,id) || !hex8(s+9,session) ||
          !expected.parse(s+17) || !desired.parse(s+27)) return false;
      const bool changed_screens = ((desired.first ^ expected.first) & 0x38) ||
                                   ((desired.second ^ expected.second) & 0x40);
      if (changed_screens && (desired.first & 0x18) &&
          !(desired.first & 0x20) && !(desired.second & 0x40)) return false;
      return true;
    }
    if (strlen(s) != 18 || (strncmp(s,"12",2) && strncmp(s,"24",2))) return false;
    twelve = s[0] == '1';
    return hex8(s+2, id) && hex8(s+10, session);
  }
};

// Only the worker accesses USB. The real-time clock always returns 24-hour
// calendar fields. Display format, zero padding and temperature unit are flags.
struct ClockDisplay : Protocol {
  static constexpr uint8_t HOUR_12 = 1, ZERO_PAD = 2, FAHRENHEIT = 64;
  char stamp[26]{};
  uint8_t flags = 0, flags2 = 0;
  bool known = false;
  uint32_t reply = 0;
  bool success = false;
  const char *detail = "";

  bool observe(const uint8_t *p) {
    known = false;
    stamp[0] = 0;
    if (!p || p[0] != NIX_READ || p[1] || !nix_valid_packet(p)) return false;
    flags = p[9];
    flags2 = p[10];
    known = true;
    // An unset or invalid RTC must never be normalised into a plausible date.
    static constexpr unsigned days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    const unsigned yr = p[5], mo = p[6], day = p[7];
    if (yr > 99 || !mo || mo > 12 || !day || day > days[mo-1] + (mo == 2 && yr % 4 == 0) ||
        p[2] > 23 || p[3] > 59 || p[4] > 59) return true;
    snprintf(stamp,sizeof(stamp),"%04u-%02u-%02u %02u:%02u:%02u",2000U+yr, mo, day,
             unsigned(p[2]),unsigned(p[3]),unsigned(p[4]));
    return true;
  }

  void json(char *out, size_t size, unsigned session, int power, bool blanked = false) const {
    char prefs[11]{};
    if (known) DisplayOptions{flags,flags2}.to_form(prefs);
    const int n = snprintf(out,size,
      R"({"session":"%08x","stamp":"%s","hours":%d,"pad":%d,"unit":"%s","power":%d,)"
      R"("blanked":%d,"prefs":"%s","id":"%08x","ok":%d,"message":"%s"})",
      session, stamp, !known ? 0 : (flags & HOUR_12) ? 12 : 24, int(bool(flags & ZERO_PAD)),
      !known ? "" : (flags & FAHRENHEIT) ? "F" : "C", power, int(blanked), prefs, unsigned(reply), int(success), detail);
    if (size && (n < 0 || size_t(n) >= size)) out[0] = 0;
  }

  bool result(bool ok, const char *message) {
    success = ok;
    detail = message;
    return ok;
  }

  template<class USB> bool change(USB &bus, const FormatRequest &q, unsigned session, bool &blocked) {
    reply = q.id;
    if (q.session != session) return result(false,"Clock connection changed.");
    if (blocked) return result(false,"Clock writes are paused.");
    uint8_t before[NIX_FRAME], tx[NIX_FRAME]{}, ack[NIX_FRAME], after[NIX_FRAME];
    if (!bus.read_command(NIX_READ,before) || !observe(before)) {
      observe(nullptr);
      return result(false,"Cannot read the clock. No change sent.");
    }
    if (q.batch && !q.expected.matches(flags,flags2))
      return result(false,"Settings changed on the clock. Review the latest values.");

    // 0x01, subcommand 0 with all RTC fields set to 0xff is settings only.
    // Keep all seven bytes, including options unknown to this bridge.
    tx[0] = NIX_SET;
    memset(tx+2, 0xff, 7);
    memcpy(tx+9, before+9, 7);
    if (q.batch) {
      tx[9] = q.desired.first;
      tx[10] = (tx[10] & ~DisplayOptions::SECOND_MASK) | q.desired.second;
    } else {
      tx[9] = (tx[9] & ~HOUR_12) | (q.twelve ? HOUR_12 : 0);
    }
    if (nix_options_match(before,tx)) return result(true,"Settings already match.");
    finish(tx);
    const bool received = bus.exchange(tx, ack);
    const uint8_t rejected = bus.rejected;
    // Never replay an ambiguous flash write. Inspect the actual result instead.
    if (bus.gone || !bus.read_command(NIX_READ,after) || !observe(after)) {
      observe(nullptr);
      return result(false,"Unable to verify the clock settings.");
    }
    // Check every bit we did not ask to change, including unknown options.
    for (unsigned i = 9; i <= 15; ++i) {
      const uint8_t changed = before[i] ^ after[i];
      const uint8_t requested = before[i] ^ tx[i];
      if (changed & ~requested) {
        blocked = true;
        return result(false,"Other options changed. Clock writes paused.");
      }
    }
    if (rejected) return result(false,rejection(rejected));
    if (received && save_error(ack)) return result(false,"Clock reported a settings save error.");
    if (!received || !(ack[2] & 2) || (ack[2] & 1))
      return result(false,"No settings-only confirmation. Check the clock.");
    if (!nix_options_match(tx,after)) return result(false,"Clock did not retain the settings.");
    return result(true,q.batch ? "Settings saved and verified." : "Clock format verified.");
  }
};

}  // namespace nixiesync
