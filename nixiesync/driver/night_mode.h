#pragma once

#include "clock_display.h"

namespace nixiesync {

// The clock runs night detection. The bridge only edits its saved preferences.
struct NightMode : Protocol {
  static constexpr uint8_t AUTO_MASK = 0x30;
  static constexpr uint8_t UNSET = 96;
  static constexpr size_t WIDTH = 13;

  // Dashboard fields are menu indices. Times are quarter-hour slots, with
  // 96 denoting an unconfigured time. The threshold is in steps of 10 mV.
  struct Settings {
    uint8_t levels = 0, threshold = 0, scheduled = 0;
    uint8_t start = UNSET, end = UNSET, autoscale = 0;

    void format(char *s) const {
      if (scheduled > 1 || start > UNSET || end > UNSET) { s[0]=0; return; }
      snprintf(s, WIDTH+1, "%u%u%u%03u%u%02u%02u%u%u",
        unsigned((levels >> 3) & 7), unsigned(levels & 7), unsigned(levels >> 6),
        unsigned(threshold), unsigned(scheduled), unsigned(start), unsigned(end),
        unsigned((autoscale >> 5) & 1), unsigned((autoscale >> 4) & 1));
    }
    bool parse(const char *s) {
      for (size_t i = 0; i < WIDTH; ++i)
        if (s[i] < '0' || s[i] > '9') return false;
      if (s[0] > '7' || s[1] > '7' || s[2] > '3' || s[6] > '1' ||
          s[11] > '1' || s[12] > '1') return false;
      const auto two = [&](int i) { return (s[i]-'0')*10 + (s[i+1]-'0'); };
      int value = 100*(s[3]-'0') + two(4);
      if (value > 255 || two(7) > UNSET || two(9) > UNSET) return false;
      levels = ((s[0]-'0') << 3) | (s[1]-'0') | ((s[2]-'0') << 6);
      threshold = value;
      scheduled = s[6]-'0';
      start = two(7);
      end = two(9);
      autoscale = ((s[11]-'0') << 5) | ((s[12]-'0') << 4);
      return true;
    }
    bool same_schedule(const Settings &b) const {
      return scheduled == b.scheduled && start == b.start && end == b.end;
    }
    bool same_detection(const Settings &b) const {
      return same_schedule(b) && threshold == b.threshold && autoscale == b.autoscale;
    }
    bool operator==(const Settings &b) const {
      return levels == b.levels && same_detection(b);
    }
    bool valid_edit(const Settings &old) const {
      if (threshold != old.threshold && (!threshold || scheduled)) return false;
      if (same_schedule(old)) return true;  // Preserve unusual existing values.
      if (!scheduled) return start == old.start && end == old.end;
      return start < UNSET && end < UNSET && start != end;
    }
  };

  struct Command {
    char action = 0;
    uint32_t id = 0, session = 0;
    Settings expected{}, desired{};
    bool parse(const char *s) {
      const size_t n = strlen(s);
      if (n < 10 || s[0] != 'N' || !FormatRequest::hex8(s+2,id)) return false;
      action = s[1];
      if (action == 'R') return n == 10;
      if (n < 18 || !FormatRequest::hex8(s+10,session)) return false;
      if (action == 'M') return n == 18;
      return action == 'A' && n == 18 + 2*WIDTH &&
             expected.parse(s+18) && desired.parse(s+18+WIDTH) && desired.valid_edit(expected);
    }
  };

  // Keep the exact original bytes for a settings-only edit and readback.
  // Only the fields represented by Settings may change.
  struct Snapshot {
    uint8_t options[7]{}, presets[3]{}, led_options = 0, misc = 0;
    Settings values{};

    template<class USB> bool read(USB &bus) {
      uint8_t p[NIX_FRAME];
      if (!bus.read_command(NIX_READ,p) || p[0]!=NIX_READ || p[1] || !nix_valid_packet(p)) return false;
      memcpy(options,p+9,7);
      if (bus.gone || !bus.read_command(9,p) || p[0]!=9 || p[1] || !nix_valid_packet(p)) return false;
      memcpy(presets,p+6,3);
      misc = p[13];
      led_options = p[16];
      values.levels = p[10];
      values.threshold = options[2];
      values.scheduled = (options[3] & options[4]) >> 7;
      values.start = std::min<uint8_t>(options[3] & 127, UNSET);
      values.end = std::min<uint8_t>(options[4] & 127, UNSET);
      values.autoscale = options[5] & AUTO_MASK;
      return true;
    }

    void set_detection(const Settings &target) {
      if (!values.same_schedule(target)) {
        if (target.scheduled) {
          options[3] = 128 | target.start;
          options[4] = 128 | target.end;
        } else {
          // Keep the stored clock times when switching back to the light sensor.
          options[3] &= 127;
          options[4] &= 127;
        }
      }
      options[2] = target.threshold;
      options[5] = (options[5] & ~AUTO_MASK) | target.autoscale;
    }
    // Compare only bits outside the edit. A missing requested change is
    // reported separately from damage to unrelated settings.
    bool unexpected(const Snapshot &before, const Snapshot &wanted) const {
      for (unsigned i=0; i<7; ++i) {
        if ((options[i]^before.options[i]) & ~(wanted.options[i]^before.options[i])) return true;
      }
      return memcmp(presets,before.presets,3) || misc!=before.misc ||
             led_options!=before.led_options ||
             ((values.levels^before.values.levels) & ~(wanted.values.levels^before.values.levels));
    }
  };

  struct State {
    Settings current{};
    uint32_t id = 0;
    int measured_mv = -1;
    bool known = false, ok = false, detection_saved = false;
    const char *message = "";

    void format(char *out, size_t size, unsigned session) const {
      char values[WIDTH+1]{};
      if (known) current.format(values);
      const int n = snprintf(out,size,
        R"({"id":"%08x","session":"%08x","values":"%s","mv":%d,"ok":%d,"message":"%s%s"})",
        unsigned(id),session,values,measured_mv,int(ok),
        detection_saved && !ok ? "Detection saved. " : "",message);
      if (size && (n < 0 || size_t(n) >= size)) out[0] = 0;
    }
    bool result(bool success, const char *detail) {
      message = detail;
      ok = success;
      return success;
    }
    template<class USB> bool read(USB &bus, Snapshot &s) {
      known = !bus.gone && s.read(bus);
      if (known) current = s.values;
      return known;
    }

    template<class USB> bool save(USB &bus, Snapshot &before, const Snapshot &wanted,
                                  uint8_t *tx, uint8_t required, bool &blocked) {
      uint8_t reply[NIX_FRAME];
      finish(tx);
      // Never replay a write. A missing acknowledgement can follow a successful save.
      const bool ack = bus.exchange(tx,reply);
      const uint8_t rejected = bus.rejected;
      Snapshot after;
      if (!read(bus,after))
        return result(false,"No verified readback. Reopen the panel to check the clock.");
      if (after.unexpected(before,wanted)) {
        blocked = true;
        return result(false,"Other settings changed. Clock writes paused.");
      }
      if (rejected) return result(false,rejection(rejected));
      if (!ack) return result(false,"No confirmed reply. Review the current values.");
      if (save_error(reply)) return result(false,"Clock reported a settings save error.");
      if ((reply[2] & required) != required || (tx[0]==NIX_SET && (reply[2] & 1)))
        return result(false,"Save unconfirmed. Review the current values.");
      if (memcmp(after.options,wanted.options,7) || current.levels != wanted.values.levels)
        return result(false,"Settings did not match. Review the current values.");
      before = after;
      return true;
    }

    // The optional GRB triplet represents an active temporary bridge colour.
    // It must never be stored as a new custom colour.
    template<class USB> bool execute(USB &bus, const Command &cmd, unsigned session, bool &blocked,
                                    const uint8_t *manual = nullptr) {
      *this = State{};
      id = cmd.id;
      if (cmd.action != 'R' && cmd.session != session) return result(false,"Clock connection changed.");
      if (cmd.action == 'M') {
        uint8_t p[NIX_FRAME];
        if (bus.gone || !bus.read_command(0x11,p) || p[0]!=0x11 || p[1] || !nix_valid_packet(p) || p[41]>1)
          return result(false,"Light reading unavailable. No settings changed.");
        measured_mv = word(p+8);
        return result(true,"");
      }
      Snapshot before;
      if (!read(bus,before)) return result(false,"Could not read both settings groups. No changes sent.");
      if (cmd.action == 'R') return result(true,"");
      if (cmd.action != 'A' || !cmd.desired.valid_edit(cmd.expected))
        return result(false,"Invalid night settings.");
      if (blocked) return result(false,"Clock writes are paused.");
      if (!(cmd.expected == current))
        return result(false,"Settings changed on the clock. Review the refreshed values.");
      const auto &target = cmd.desired;
      if (current == target) return result(true,"Settings already match.");

      if (!current.same_detection(target)) {
        Snapshot wanted = before;
        wanted.set_detection(target);
        uint8_t tx[NIX_FRAME]{};
        tx[0] = NIX_SET;
        memset(tx+2,255,7);  // The RTC is not part of a night-mode change.
        memcpy(tx+9,wanted.options,7);
        uint8_t required = current.threshold != target.threshold ? 4 : 0;
        if (current.autoscale != target.autoscale || !current.same_schedule(target)) required |= 2;
        if (!save(bus,before,wanted,tx,required,blocked)) return false;
        detection_saved = true;
      }
      if (current.levels != target.levels) {
        Snapshot wanted = before;
        wanted.values.levels = target.levels;
        uint8_t tx[NIX_FRAME]{};
        tx[0] = 8;
        memcpy(tx+6,before.presets,3);
        tx[10] = target.levels;
        tx[11] = 1;  // Save only display levels and night LED dimming.
        tx[16] = before.led_options;
        tx[19] = 255;
        if (manual && !(before.led_options & 128)) {
          memcpy(tx+2,manual,3);
          tx[5] = 1;
        }
        if (!save(bus,before,wanted,tx,4,blocked)) return false;
      }
      if (!(current == target)) return result(false,"Could not verify all settings.");
      return result(true,"Brightness and night settings verified.");
    }
  };
};

}  // namespace nixiesync
