#pragma once

#include "protocol.h"
#include <cstdio>

namespace nixiesync {

// Decode the replies already used for display power and sensor polling.
struct DeviceDetails {
  bool valid = false;
  uint16_t serial = 0, events = 0, log_erases = 0, settings_erases = 0;
  uint8_t boot = 0, last_event = 0, uid[20]{};
  uint8_t supply = 0, blanking = 0, throttle = 0, previous = 0;

  // Called only after checking the NIX6 model, application mode and CRC.
  void observe(const uint8_t *p) {
    serial = Protocol::word(p+3);
    events = Protocol::word(p+9);
    boot = p[11];
    memcpy(uid, p+24, sizeof(uid));
    log_erases = Protocol::word(p+49);
    settings_erases = Protocol::word(p+51);
    last_event = p[46];
    supply = p[8];
    blanking = p[44];
    throttle = p[45];
    previous = p[47];
    valid = true;
  }

  // Separate slow-changing identifiers from the high-speed measurement stream.
  void json(char *buf, size_t size, const char *hw, const char *fw) const {
    if (!valid) { buf[0] = 0; return; }
    static constexpr char digits[] = "0123456789ABCDEF";
    char id[41]{};
    for (size_t i = 0; i < sizeof(uid); ++i) {
      id[2*i] = digits[uid[i] >> 4];
      id[2*i + 1] = digits[uid[i] & 15];
    }
    const int n = snprintf(buf, size,
        R"({"serial":%u,"hardware":"%s","firmware":"%s","boot":"v%u.%u",)"
        R"("logErases":%u,"settingsErases":%u,"uid":"%s","events":%u,"last":%u})",
        unsigned(serial), hw, fw, 1u + (boot >> 6), unsigned(boot & 63),
        unsigned(log_erases), unsigned(settings_erases), id, unsigned(events), unsigned(last_event));
    if (n < 0 || size_t(n) >= size) buf[0] = 0;
  }
};

struct MeterSample {
  int temperature = 0;
  uint16_t mv = 0, on_time = 0;
  bool night = false, valid = false;
  uint8_t level = 0, red = 0, green = 0, blue = 0;
  uint8_t static_dim = 0, cycle_dim = 0;
  uint16_t hv = 0, target = 0, drive = 0, current = 0, gate = 0;
  uint16_t usb = 0, maximum = 0, minimum = 0, cpu = 0, reference = 0;
  uint16_t threshold = 0, compensation = 0, display_period = 0, colon = 0;
  uint32_t loop = 0, loop_max = 0;
  uint8_t buttons = 0, warmup = 0, trim = 0, div = 0, fdiv = 0, osc = 0, extra = 0;
  int8_t temp_cal = 0, final_cal = 0;

  // The caller validates the measurement reply before replacing a sample.
  void observe(const uint8_t *p) {
    hv = Protocol::word(p+2);
    target = Protocol::word(p+4);
    drive = Protocol::word(p+6);
    mv = Protocol::word(p+8);
    current = Protocol::word(p+10);
    gate = Protocol::word(p+12);
    usb = Protocol::word(p+14);
    cpu = Protocol::word(p+16);
    reference = Protocol::word(p+18);
    // Temperature is already corrected by the clock. Calibration is for
    // display only and must never be added to the reading a second time.
    temperature = int(Protocol::word(p+20)) * ((p[59] & 1) ? -1 : 1);
    buttons = p[22];
    loop = Protocol::be32(p+23);
    loop_max = Protocol::be32(p+27);
    threshold = Protocol::word(p+31);
    on_time = Protocol::word(p+33);
    // On the NIX6 this counter includes the on-time.
    display_period = Protocol::word(p+35);
    colon = Protocol::word(p+37);
    compensation = (uint16_t(p[47]) << 8) | p[39];
    warmup = p[40];
    night = p[41] == 0;
    temp_cal = int8_t(p[42]);
    final_cal = int8_t(p[43]);
    trim = p[44]; div = p[45]; fdiv = p[46];
    green = p[48]; red = p[49]; blue = p[50];
    static_dim = p[51]; cycle_dim = p[52]; extra = p[53];
    maximum = Protocol::word(p+54);
    minimum = Protocol::word(p+56);
    osc = p[58];
    valid = true;
  }

  // Keep the original fields intact. Group related integers so one web
  // event can carry an entire measurement, even at ten samples per second.
  void json(char *buf, size_t size, unsigned seq, unsigned period,
            unsigned shown_level, int power, const DeviceDetails &d) const {
    char panel[24] = "null";
    if (d.valid) {
      snprintf(panel, sizeof(panel), "[%u,%u,%u,%u]", unsigned(d.supply),
               unsigned(d.blanking), unsigned(d.throttle), unsigned(d.previous));
    }
    const int n = snprintf(buf, size,
        R"({"seq":%u,"period":%u,"temp":%d,"mv":%u,"night":%d,)"
        R"("onTime":%u,"level":%u,"power":%d,"r":%u,"g":%u,"b":%u,)"
        R"("hv":[%u,%u,%u,%u,%u],"rail":[%u,%u,%u,%u,%u],"als":[%u,%u],)"
        R"("loop":[%u,%u],"cal":[%d,%d],"warm":%u,"buttons":%u,)"
        R"("rtc":[%u,%u,%u,%u],"display":[%u,%u,%u,%u,%u],"panel":%s})",
        seq, period, temperature, unsigned(mv), int(night),
        unsigned(on_time), shown_level, power, unsigned(red), unsigned(green), unsigned(blue),
        unsigned(hv), unsigned(target), unsigned(drive), unsigned(current), unsigned(gate),
        unsigned(usb), unsigned(maximum), unsigned(minimum), unsigned(cpu), unsigned(reference),
        unsigned(threshold), unsigned(compensation), unsigned(loop), unsigned(loop_max),
        int(temp_cal), int(final_cal), unsigned(warmup), unsigned(buttons),
        unsigned(trim), unsigned(div), unsigned(fdiv), unsigned(osc),
        unsigned(extra), unsigned(colon), unsigned(display_period), unsigned(static_dim),
        unsigned(cycle_dim), panel);
    if (n < 0 || size_t(n) >= size) buf[0] = 0;
  }
};

}  // namespace nixiesync
