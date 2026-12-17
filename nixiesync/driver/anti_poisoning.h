#pragma once

#include "protocol.h"
#include <cstdio>

namespace nixiesync {

// Routine tube cycling only. The clock owns the schedule and executes the pattern.
// NIX App v2 USB format, zero-based offsets. 0x07 reads the night setting from
// byte 5. 0x06 sends it in byte 4. Byte 3 requests continuous operation.
struct AntiPoisoning : Protocol {
  struct Settings {
    uint8_t flags = 0, night = 0;
    bool known = false;

    bool enabled() const { return flags & 1; }
    bool operator==(const Settings &other) const {
      return known && other.known && flags == other.flags && night == other.night;
    }
    // The web form uses six menu indices, never arbitrary USB bytes.
    bool from_form(const char *p) {
      static constexpr char limits[] = "133122";
      for (unsigned i = 0; i < 6; ++i)
        if (p[i] < '0' || p[i] > limits[i]) return false;
      flags = (p[0]-'0') | ((p[1]-'0') << 1) | ((p[2]-'0') << 3) |
              ((p[3]-'0') << 5) | ((p[4]-'0') << 6);
      night = p[5]-'0';
      known = true;
      return true;
    }
    void to_form(char *out) const {
      if (!known) { out[0] = 0; return; }
      out[0] = '0' + (flags & 1);
      out[1] = '0' + ((flags >> 1) & 3);
      out[2] = '0' + ((flags >> 3) & 3);
      out[3] = '0' + ((flags >> 5) & 1);
      out[4] = '0' + (flags >> 6);
      out[5] = '0' + night;
      out[6] = 0;
    }
    bool decode(const uint8_t *reply) {
      known = false;
      if (reply[0] != 0x07 || !nix_valid_packet(reply)) return false;
      flags = reply[2];
      night = (reply[5] >> 2) & 3;
      known = (flags >> 6) < 3 && night < 3;
      return known;
    }
    bool encode(uint8_t *frame, bool continuous) const {
      if (!known || (flags >> 6) >= 3 || night >= 3 || (continuous && !enabled())) return false;
      memset(frame, 0, NIX_FRAME);
      frame[0] = 0x06;
      frame[2] = flags;
      frame[3] = continuous ? 1 : 0;
      frame[4] = night << 2;
      finish(frame);
      return true;
    }
  };

  // R reads, A applies settings, G starts a continuous run, S stops it.
  // The web command carries a request ID, the USB session for writes and
  // the form's original values for conflict detection on Apply and Run.
  struct Command {
    char action = 0;
    uint32_t id = 0, session = 0;
    Settings expected{}, desired{};
    static bool hex(const char *s, uint32_t &value) {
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
      size_t n = strlen(s);
      if (n < 10 || s[0] != '!' || !hex(s + 2, id)) return false;
      action = s[1];
      if (action == 'R') return n == 10;
      if (n < 18 || !hex(s + 10, session)) return false;
      if (action == 'S') return n == 18;
      if (n < 24 || !expected.from_form(s + 18)) return false;
      if (action == 'G') return n == 24;
      return action == 'A' && n == 30 && desired.from_form(s + 24);
    }
  };

  struct State {
    Settings current{};
    uint32_t id = 0;
    bool stop_pending = false, ok = false;
    const char *message = "";  // Fixed messages only, never input from the web.
    void format(char *dest, size_t len, unsigned session) const {
      char values[7];
      current.to_form(values);
      snprintf(dest, len,
        R"({"id":"%08x","session":"%08x","values":"%s","stop":%d,"ok":%d,"message":"%s"})",
        unsigned(id), session, values, int(stop_pending), int(ok), message);
    }
    bool result(bool success, const char *text) {
      ok = success;
      message = text;
      return success;
    }

    template<class USB> bool read(USB &bus) {
      current = Settings{};
      uint8_t reply[NIX_FRAME];
      return bus.read_command(0x07, reply) && current.decode(reply);
    }
    template<class USB> bool execute(USB &bus, const Command &cmd, unsigned session, bool blocked) {
      id = cmd.id;
      if (cmd.action == 'R') {
        if (!read(bus)) return result(false, "Could not read anti-poisoning settings.");
        return result(true, "");
      }
      if (session != cmd.session) return result(false, "USB connection changed. Reopen the panel.");
      if (blocked) return result(false, "Clock writes are paused.");
      const bool start = cmd.action == 'G', stop = cmd.action == 'S';
      if (!start && !stop && cmd.action != 'A') return result(false, "Invalid request.");
      if (stop_pending != stop)
        return result(false, stop ? "No pending manual run." : "Stop the manual run first.");

      // Re-read immediately before any write. Stop always uses the clock's
      // current settings, including changes made since the run was started.
      if (!read(bus)) return result(false, "Settings unavailable. No command sent.");
      if (!stop && !(cmd.expected == current))
        return result(false, "Settings changed on the clock. Review the refreshed values.");
      Settings target = cmd.action == 'A' ? cmd.desired : current;
      if (cmd.action == 'A' && current == target) return result(true, "Settings already match.");
      uint8_t tx[NIX_FRAME], rx[NIX_FRAME];
      if (!target.encode(tx, start)) return result(false, "Invalid anti-poisoning settings.");
      // One write per gesture. A lost reply could mean a run did start.
      const bool ack = bus.exchange(tx, rx);
      const uint8_t rejected = bus.rejected;
      if (start && !rejected) stop_pending = true;
      const bool accepted = ack && (rx[2] & 1);
      current = Settings{};
      const bool verified = !bus.gone && read(bus) && current == target;
      if (rejected) return result(false, rejected == 6 ? "Clock busy." : "Clock rejected the command.");
      if (!ack) return result(false, "No valid reply. The command was not repeated.");
      if (!verified) return result(false, "Could not verify the settings. Check the clock.");
      // 0x07 reports configuration, not a reliable continuous-run status.
      // Run and Stop use the same options with a different manual-run bit.
      if (start) return result(true, "Run Now acknowledged. Select Stop to finish.");
      if (stop) {
        stop_pending = false;
        return result(true, "Stop acknowledged.");
      }
      if (!accepted) return result(false, "The clock did not confirm applying the settings.");
      return result(true, "Anti-poisoning settings verified.");
    }
  };
};

}  // namespace nixiesync
