#pragma once

#include "protocol.h"
#include "clock_display.h"
#include "anti_poisoning.h"
#include <string>

namespace nixiesync {

// USB commands are assembled here and sent only by the existing host worker.
// References for field positions: NIX labs nix_plus a3ceed6 and 4581371.
struct Controls : Protocol {
  enum Op : uint8_t { NONE, TUBES, RGB, AUTO, DATE, TEMP, SHOW, CLEAR,
                      START, PAUSE, RESUME, STOP, BEEP, FORMAT, SAMPLE, LIVE, VIEW, ANTI };
  struct Request {
    Op op = NONE;
    FormatRequest format{};
    unsigned session = 0;
    int64_t at = 0;
    uint32_t seconds = 0;
    uint32_t viewer = 0;
    uint8_t view_mode = 0;
    AntiPoisoning::Command anti{};
    uint8_t digits[6]{};
    uint8_t dot = 0, duration = 0;
    bool on = false;
    uint8_t level = 0, r = 0, g = 0, b = 0, effect = 0;
  };
  // @ + eight hex digits identifying one tab + 0 (closed), 1 (live) or 2 (fast).
  static bool parse_view(const char *s, Request &q) {
    if (strlen(s) != 10 || s[0] != '@' || s[9] < '0' || s[9] > '2') return false;
    uint32_t token = 0;
    for (int i = 1; i <= 8; ++i) {
      char c = s[i];
      if (c >= '0' && c <= '9') token = token * 16 + (c - '0');
      else if (c >= 'a' && c <= 'f') token = token * 16 + (c - 'a' + 10);
      else return false;
    }
    if (!token) return false;
    q.op = VIEW;
    q.viewer = token;
    q.view_mode = s[9] - '0';
    return true;
  }
  struct Reading {
    int temperature = 0;
    uint16_t mv = 0, on_time = 0;
    bool night = false, valid = false;
    uint8_t level = 0, red = 0, green = 0, blue = 0;
    uint8_t static_dim = 0, cycle_dim = 0;
    uint8_t peak() const { return std::max(red, std::max(green, blue)); }
    float led_brightness(bool cycling) const {
      // The dimmer and colour channels have different resolutions. Do not
      // multiply in another dimming correction. When the active dimmer is
      // unavailable, estimate the level from the measured colour alone.
      const uint8_t dim = cycling ? cycle_dim : static_dim;
      return dim && dim <= 31 ? dim / 31.0f : peak() / 255.0f;
    }
  };
  struct Lamps {
    bool known = false;
    uint8_t presets[3]{}, shift = 0, cycle = 0, led_options = 0;
  };
  static const char *title(Op op) {
    switch (op) {
      case FORMAT: return "Time format";
      case TUBES: return "Display";
      case RGB: return "Backlight";
      case AUTO: return "Restore lighting";
      case DATE: return "Date";
      case TEMP: return "Temperature";
      case SHOW: return "Show number";
      case CLEAR: return "Clear override";
      case START: return "Start timer";
      case PAUSE: return "Pause timer";
      case RESUME: return "Resume timer";
      case STOP: return "Stop timer";
      case BEEP: return "Buzzer";
      case SAMPLE: return "Refresh";
      case LIVE: return "Live readings";
      case ANTI: return "Anti-poisoning";
      default: return "Control";
    }
  }
  // Accept seconds, MM:SS or HH:MM:SS. Never turn a parse error into Stop.
  static bool parse_timer(const std::string &s, Request &q) {
    if (s.empty() || s.size() > 8) return false;
    unsigned total = 0, field = 0, digits = 0, count = 0;
    for (size_t i = 0; i <= s.size(); ++i) {
      char c = i == s.size() ? ':' : s[i];
      if (c == ':') {
        if (!digits || count >= 3 || (count && (field > 59 || digits > 2))) return false;
        if ((count || i < s.size()) && digits > 2) return false;
        total = total * 60 + field;
        field = digits = 0;
        ++count;
      } else if (c >= '0' && c <= '9') {
        field = 10 * field + unsigned(c - '0');
        ++digits;
      } else return false;
    }
    if (!total || total > 359999) return false;
    q.seconds = total;
    return true;
  }
  // Right align integers. The usable decimal separator precedes the last two tubes.
  static bool parse_number(const std::string &s, int duration, Request &q) {
    if (s.empty() || s.size() > 7 || duration < 0 || duration > 254 || duration == 1)
      return false;
    size_t split = s.find('.');
    bool fixed = split != std::string::npos;
    size_t whole = fixed ? split : s.size();
    size_t fraction = fixed ? s.size() - split - 1 : 0;
    const size_t width = fixed ? 4 : 6;
    if (whole > width || (fixed && (fraction < 1 || fraction > 2))) return false;
    memset(q.digits, 255, 6);
    if (fixed) {
      if (whole == 0) q.digits[3] = 0;
      q.digits[4] = q.digits[5] = 0;
    }
    for (size_t i=0; i<s.size(); ++i) {
      if (i == split) continue;
      if (s[i] < '0' || s[i] > '9') return false;
      size_t slot = i < whole ? width - whole + i : 4 + (i - split - 1);
      q.digits[slot] = s[i] - '0';
    }
    q.dot = fixed ? 0x80 : 0;
    q.duration = duration ? uint8_t(duration) : 255;
    return true;
  }
  static uint8_t quantise(float v, int steps) {
    return v <= 0.0f ? 0 : v >= 1.0f ? uint8_t(steps) : uint8_t(v * steps + 0.5f);
  }
  static uint8_t channel(float v) {
    uint8_t result = quantise(v,31);
    return result == 0 && v > 0.001f ? 1 : result;
  }
  static uint16_t word(const uint8_t *p) { return (uint16_t(p[0]) << 8) | p[1]; }
  static bool measurements(const uint8_t *p, Reading &out) {
    if (p[0] != 0x11 || p[1] != 0 || !nix_valid_packet(p) || p[41] > 1) return false;
    Reading v;
    // Keep the clock's measured mV and signed millidegrees. Its firmware
    // already applies calibration as it warms up.
    v.mv = word(p+8);
    v.temperature = int(word(p+20)) * ((p[59] & 1) ? -1 : 1);
    v.night = p[41] == 0;
    v.on_time = word(p+33);
    // Midpoints between the NIX6's eight native brightness steps.
    const uint16_t edges[] = {3250,5500,9500,15000,20000,24000,28750};
    for (auto cutoff : edges) if (v.on_time > cutoff) ++v.level;
    // Live GRB bytes use the full byte range. Only requests use 5-bit RGB.
    v.green = p[48]; v.red = p[49]; v.blue = p[50];
    v.static_dim = p[51]; v.cycle_dim = p[52];
    v.valid = true;
    out = v;
    return true;
  }
  static bool lighting(const uint8_t *p, Lamps &v) {
    if (p[0] != 9 || p[1] != 0 || !nix_valid_packet(p)) return false;
    memcpy(v.presets, p+6, 3);
    v.shift = p[13] >> 6;
    v.led_options = p[16];
    v.cycle = (p[16] & 8) && (p[16] & 7) < 6 ? 1 + (p[16] & 7) : 0;
    v.known = true;
    return true;
  }
  // Save flags stay clear. 0x08 group A mode 1 forces a RAM colour.
  // Group E mode 3 overrides tube brightness, mode 5 returns to clock control.
  static bool lights(const Request &q, const Lamps &v, const Request &manual, uint8_t *p) {
    if (q.op != RGB && q.op != TUBES && q.op != AUTO) return false;
    memset(p,0,64);
    p[0] = 8;
    p[19] = 255;
    if (q.op == AUTO) {
      p[20] = 5;
    } else {
      if (q.op == TUBES) {
        if (q.level > 7 || !q.on) return false;
        p[19] = q.level;
        p[20] = 3;
      }
      const Request &color = q.op == RGB ? q : manual;
      if (color.op == RGB && color.on && color.effect) {
        if (color.effect > 6 || !v.known || color.level < 1 || color.level > 31) return false;
        for (int i=0; i<3; ++i) {
          uint8_t preset = v.presets[i] & 7;
          p[6+i] = uint8_t((color.level << 3) | (preset ? preset : 4));
        }
        p[16] = 8 | (color.effect - 1);
        p[17] = 128 | v.shift;
      } else if (color.op == RGB) {
        if ((color.r | color.g | color.b) > 31) return false;
        if (color.on) { p[2]=color.g; p[3]=color.r; p[4]=color.b; }
        p[5]=1;
        p[17]=128;
      } else {
        // Preserve the clock's currently configured preset bytes when dimming.
        if (!v.known) return false;
        memcpy(p+6, v.presets, 3);
        p[16] = v.led_options;
      }
    }
    finish(p);
    return true;
  }
  static bool feature(const Request &q, uint8_t *p) {
    memset(p,0,64);
    // An out-of-range counter leaves a running timer untouched on other actions.
    p[0] = 0x20;
    p[1] = 255;
    switch (q.op) {
      case TUBES: p[16] = q.on ? 3 : 2; break;
      case TEMP: p[17] = 1; break;
      case DATE: p[17] = 2; break;
      case CLEAR: p[39] = 1; break;
      case SHOW:
        if (q.duration < 2) return false;
        memcpy(p+32, q.digits, 6);
        p[38] = q.dot;
        p[39] = q.duration;
        break;
      case START: case STOP:
        if (q.op == START && (q.seconds == 0 || q.seconds > 359999)) return false;
        put32(p+1, q.op == START ? q.seconds : 0);
        p[5]=10;
        p[39]=1;
        break;
      case PAUSE: p[5]=12; break;
      case RESUME: p[5]=8; break;
      case BEEP:
        p[0]=0x12; p[1]=0;
        p[7]=0x67; p[8]=0xD0; // Single 2 kHz test beep at volume 3 of 7.
        p[9]=10; p[10]=1;
        break;
      default: return false;
    }
    finish(p);
    return true;
  }
};

}  // namespace nixiesync
